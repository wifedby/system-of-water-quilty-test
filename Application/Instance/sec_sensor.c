#include "sec_sensor.h"
#include "usart.h"
#include <string.h>

#define SEC_UART_TIMEOUT_MS          1000U
#define SEC_RESPONSE_TIMEOUT_MS       300U
#define SEC_QUERY_INTERVAL_MS         200U

/* The optocoupler inverts U1_EN: high=receive, low=transmit. */
#define SEC_RS485_RECEIVE() \
  HAL_GPIO_WritePin(U1_EN_GPIO_Port, U1_EN_Pin, GPIO_PIN_SET)
#define SEC_RS485_TRANSMIT() \
  HAL_GPIO_WritePin(U1_EN_GPIO_Port, U1_EN_Pin, GPIO_PIN_RESET)

/* Exact command bytes required by the SEC sensor manual. */
static const uint8_t SEC_Commands[SEC_QUERY_COUNT][SEC_REQ_LEN] =
{
  {0x04, 0x03, 0x00, 0x00, 0x00, 0x02, 0xC4, 0x5E}, /* EC:  ms/cm */
  {0x04, 0x03, 0x00, 0x02, 0x00, 0x02, 0x65, 0x9E}, /* RES: Mohm cm */
  {0x04, 0x03, 0x00, 0x06, 0x00, 0x02, 0x24, 0x5F}, /* TDS: mg/L */
  {0x04, 0x03, 0x00, 0x08, 0x00, 0x02, 0x45, 0x9C}  /* SAL: PPM */
};

volatile uint8_t SEC_ResponseFrames[SEC_QUERY_COUNT][SEC_RESP_LEN];
volatile uint16_t SEC_RegisterData[SEC_QUERY_COUNT][SEC_REGISTER_NUM];
volatile float SEC_Values[SEC_QUERY_COUNT];
volatile SEC_StatusTypeDef SEC_ResponseStatus[SEC_QUERY_COUNT];
volatile uint8_t SEC_ReceivedLength[SEC_QUERY_COUNT];
volatile uint32_t SEC_LastUartError[SEC_QUERY_COUNT];

static uint8_t SEC_RxBuffer[SEC_RESP_LEN];
static volatile uint8_t SEC_CurrentQuery;
static volatile uint8_t SEC_ReceiveBusy;
static volatile uint8_t SEC_RequestPending;
static volatile uint8_t SEC_UpdatedMask;
static uint32_t SEC_ReceiveStartTick;
static uint32_t SEC_NextQueryTick;

static uint16_t SEC_ModbusCrc16(const uint8_t *data, uint16_t length)
{
  uint16_t crc;
  uint16_t position;
  uint8_t bit;

  crc = 0xFFFFU;
  for (position = 0U; position < length; ++position)
  {
    crc ^= data[position];
    for (bit = 0U; bit < 8U; ++bit)
    {
      if ((crc & 0x0001U) != 0U)
      {
        crc = (uint16_t)((crc >> 1U) ^ 0xA001U);
      }
      else
      {
        crc >>= 1U;
      }
    }
  }
  return crc;
}

static void SEC_SaveReceivedFrame(uint8_t query)
{
  uint16_t remaining;
  uint8_t index;

  remaining = huart2.RxXferCount;
  SEC_ReceivedLength[query] = (remaining <= SEC_RESP_LEN) ?
    (uint8_t)(SEC_RESP_LEN - remaining) : 0U;
  for (index = 0U; index < SEC_RESP_LEN; ++index)
  {
    SEC_ResponseFrames[query][index] = SEC_RxBuffer[index];
  }
}

static uint8_t SEC_DecodeFloat(const uint8_t *data, float *value)
{
  uint32_t bits;
  float decoded;

#if SEC_FLOAT_BYTE_ORDER == SEC_FLOAT_ORDER_ABCD
  bits = ((uint32_t)data[0] << 24U) | ((uint32_t)data[1] << 16U) |
         ((uint32_t)data[2] << 8U)  |  (uint32_t)data[3];
#elif SEC_FLOAT_BYTE_ORDER == SEC_FLOAT_ORDER_CDAB
  bits = ((uint32_t)data[2] << 24U) | ((uint32_t)data[3] << 16U) |
         ((uint32_t)data[0] << 8U)  |  (uint32_t)data[1];
#elif SEC_FLOAT_BYTE_ORDER == SEC_FLOAT_ORDER_BADC
  bits = ((uint32_t)data[1] << 24U) | ((uint32_t)data[0] << 16U) |
         ((uint32_t)data[3] << 8U)  |  (uint32_t)data[2];
#elif SEC_FLOAT_BYTE_ORDER == SEC_FLOAT_ORDER_DCBA
  bits = ((uint32_t)data[3] << 24U) | ((uint32_t)data[2] << 16U) |
         ((uint32_t)data[1] << 8U)  |  (uint32_t)data[0];
#else
#error "Unsupported SEC_FLOAT_BYTE_ORDER"
#endif

  if ((bits & 0x7F800000UL) == 0x7F800000UL)
  {
    return 0U;
  }

  memcpy(&decoded, &bits, sizeof(decoded));
  *value = decoded;
  return 1U;
}

static void SEC_ScheduleNextQuery(uint8_t advance)
{
  if (advance != 0U)
  {
    SEC_CurrentQuery++;
    if (SEC_CurrentQuery >= (uint8_t)SEC_QUERY_COUNT)
    {
      SEC_CurrentQuery = (uint8_t)SEC_QUERY_EC;
    }
  }

  SEC_NextQueryTick = HAL_GetTick() + SEC_QUERY_INTERVAL_MS;
  SEC_RequestPending = 1U;
}

static void SEC_SendCurrentRequest(void)
{
  HAL_StatusTypeDef status;
  uint8_t query;

  query = SEC_CurrentQuery;
  SEC_RequestPending = 0U;
  /* Keep the last result visible until the current request completes. */

  /* Prepare RX before TX, but keep the UART receiver off during transmission. */
  CLEAR_BIT(huart2.Instance->CR1, USART_CR1_RE);
  HAL_UART_AbortReceive(&huart2);
  __HAL_UART_CLEAR_OREFLAG(&huart2);
  memset(SEC_RxBuffer, 0, sizeof(SEC_RxBuffer));

  SEC_RS485_TRANSMIT();
  /* Allow the optocoupler and RS485 direction signal to settle. */
  HAL_Delay(10U);

  SEC_ReceiveBusy = 1U;
  status = HAL_UART_Receive_IT(&huart2, SEC_RxBuffer, SEC_RESP_LEN);
  if (status != HAL_OK)
  {
    HAL_UART_AbortReceive(&huart2);
    SEC_ReceiveBusy = 0U;
    SET_BIT(huart2.Instance->CR1, USART_CR1_RE);
    SEC_RS485_RECEIVE();
    SEC_ResponseStatus[query] = SEC_STATUS_UART_ERROR;
    SEC_UpdatedMask |= (uint8_t)(1U << query);
    SEC_ScheduleNextQuery(0U);
    return;
  }

  status = HAL_UART_Transmit(&huart2,
                             (uint8_t *)SEC_Commands[query],
                             SEC_REQ_LEN,
                             SEC_UART_TIMEOUT_MS);

  /* Blocking transmit returns after TC, including the last stop bit. */
  SEC_ReceiveStartTick = HAL_GetTick();
  SET_BIT(huart2.Instance->CR1, USART_CR1_RE);
  SEC_RS485_RECEIVE();

  if (status != HAL_OK)
  {
    SEC_LastUartError[query] = huart2.ErrorCode;
    SEC_SaveReceivedFrame(query);
    HAL_UART_AbortReceive(&huart2);
    SEC_ReceiveBusy = 0U;
    SEC_ResponseStatus[query] = SEC_STATUS_UART_ERROR;
    SEC_UpdatedMask |= (uint8_t)(1U << query);
    SEC_ScheduleNextQuery(0U);
    return;
  }

}

void SEC_Init(void)
{
  uint8_t query;
  uint8_t index;

  /* Release the RS485 bus and start in receive mode. */
  SEC_RS485_RECEIVE();

  for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
  {
    SEC_ResponseStatus[query] = SEC_STATUS_NONE;
    SEC_ReceivedLength[query] = 0U;
    SEC_LastUartError[query] = HAL_UART_ERROR_NONE;
    SEC_Values[query] = 0.0f;
    for (index = 0U; index < SEC_RESP_LEN; ++index)
    {
      SEC_ResponseFrames[query][index] = 0U;
    }
    for (index = 0U; index < SEC_REGISTER_NUM; ++index)
    {
      SEC_RegisterData[query][index] = 0U;
    }
  }

  SEC_CurrentQuery = (uint8_t)SEC_QUERY_EC;
  SEC_ReceiveBusy = 0U;
  SEC_RequestPending = 1U;
  SEC_UpdatedMask = 0U;
  SEC_NextQueryTick = HAL_GetTick();
}

uint8_t SEC_TakeUpdatedMask(void)
{
  uint32_t primask;
  uint8_t mask;

  primask = __get_PRIMASK();
  __disable_irq();
  mask = SEC_UpdatedMask;
  SEC_UpdatedMask = 0U;
  if (primask == 0U)
  {
    __enable_irq();
  }
  return mask;
}

void SEC_GetSnapshot(SEC_DataSnapshotTypeDef *snapshot)
{
  uint32_t primask;
  uint8_t query;

  if (snapshot == NULL)
  {
    return;
  }

  /* Values are written by the UART ISR. Copy all four values and their
     states atomically so LCD and Ethernet always use a coherent snapshot. */
  primask = __get_PRIMASK();
  __disable_irq();
  for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
  {
    snapshot->values[query] = SEC_Values[query];
    snapshot->status[query] = SEC_ResponseStatus[query];
  }
  if (primask == 0U)
  {
    __enable_irq();
  }
}

void SEC_FormatValue(float value, char *text)
{
  char reversed[8];
  uint32_t scaled;
  uint32_t integer_part;
  uint32_t fraction_part;
  uint8_t negative;
  uint8_t count;
  uint8_t index;

  if (text == NULL)
  {
    return;
  }

  negative = 0U;
  if (value < 0.0f)
  {
    negative = 1U;
    value = -value;
  }

  if (value > 9999.99f)
  {
    strcpy(text, "OVER");
    return;
  }

  scaled = (uint32_t)(value * 100.0f + 0.5f);
  integer_part = scaled / 100U;
  fraction_part = scaled % 100U;
  index = 0U;

  if (negative != 0U)
  {
    text[index++] = '-';
  }

  count = 0U;
  do
  {
    reversed[count++] = (char)('0' + (integer_part % 10U));
    integer_part /= 10U;
  } while (integer_part != 0U);

  while (count != 0U)
  {
    text[index++] = reversed[--count];
  }

  text[index++] = '.';
  text[index++] = (char)('0' + (fraction_part / 10U));
  text[index++] = (char)('0' + (fraction_part % 10U));
  text[index] = '\0';
}

void SEC_Process(void)
{
  uint32_t now;
  uint32_t primask;

  now = HAL_GetTick();
  if ((SEC_ReceiveBusy != 0U) &&
      ((uint32_t)(now - SEC_ReceiveStartTick) >= SEC_RESPONSE_TIMEOUT_MS))
  {
    /* Prevent an RX callback from advancing the query during timeout cleanup. */
    primask = __get_PRIMASK();
    __disable_irq();
    if (SEC_ReceiveBusy != 0U)
    {
      SEC_SaveReceivedFrame(SEC_CurrentQuery);
      SEC_LastUartError[SEC_CurrentQuery] = huart2.ErrorCode;
      HAL_UART_AbortReceive(&huart2);
      SEC_ReceiveBusy = 0U;
      SEC_RS485_RECEIVE();
      SEC_ResponseStatus[SEC_CurrentQuery] = SEC_STATUS_TIMEOUT;
      SEC_UpdatedMask |= (uint8_t)(1U << SEC_CurrentQuery);
      SEC_ScheduleNextQuery(1U);
    }
    if (primask == 0U)
    {
      __enable_irq();
    }
  }

  if ((SEC_ReceiveBusy == 0U) &&
      (SEC_RequestPending != 0U) &&
      ((int32_t)(now - SEC_NextQueryTick) >= 0))
  {
    SEC_SendCurrentRequest();
  }
}

void SEC_OnUartRxComplete(void)
{
  float decoded;
  uint16_t calculated_crc;
  uint16_t received_crc;
  uint8_t query;

  if (SEC_ReceiveBusy == 0U)
  {
    return;
  }

  query = SEC_CurrentQuery;
  SEC_ReceiveBusy = 0U;
  SEC_RS485_RECEIVE();

  SEC_SaveReceivedFrame(query);
  SEC_LastUartError[query] = huart2.ErrorCode;

  /* Validate the Modbus frame before exposing its register values. The
     previous implementation checked the header only, which allowed a noisy
     RS-485 frame to become a plausible but incorrect sensor value. */
  calculated_crc = SEC_ModbusCrc16(SEC_RxBuffer, 7U);
  received_crc = (uint16_t)SEC_RxBuffer[7] |
                 ((uint16_t)SEC_RxBuffer[8] << 8U);
  if (calculated_crc != received_crc)
  {
    SEC_ResponseStatus[query] = SEC_STATUS_CRC_ERROR;
  }
  else if ((SEC_RxBuffer[0] == 0x04U) &&
           (SEC_RxBuffer[1] == 0x03U) &&
           (SEC_RxBuffer[2] == 0x04U))
  {
    SEC_RegisterData[query][0] =
      (uint16_t)(((uint16_t)SEC_RxBuffer[3] << 8) | SEC_RxBuffer[4]);
    SEC_RegisterData[query][1] =
      (uint16_t)(((uint16_t)SEC_RxBuffer[5] << 8) | SEC_RxBuffer[6]);
    if (SEC_DecodeFloat(&SEC_RxBuffer[3], &decoded) != 0U)
    {
      SEC_Values[query] = decoded;
      SEC_ResponseStatus[query] = SEC_STATUS_VALID;
    }
    else
    {
      SEC_ResponseStatus[query] = SEC_STATUS_VALUE_ERROR;
    }
  }
  else
  {
    SEC_ResponseStatus[query] = SEC_STATUS_FRAME_ERROR;
  }

  /* Raw response CRC bytes remain available at indexes 7 and 8. */
  SEC_UpdatedMask |= (uint8_t)(1U << query);
  SEC_ScheduleNextQuery(1U);
}

void SEC_OnUartError(void)
{
  if (SEC_ReceiveBusy == 0U)
  {
    return;
  }

  /* Save diagnostics before HAL abort resets the remaining-byte counter. */
  SEC_SaveReceivedFrame(SEC_CurrentQuery);
  SEC_LastUartError[SEC_CurrentQuery] = huart2.ErrorCode;
  HAL_UART_AbortReceive(&huart2);
  __HAL_UART_CLEAR_OREFLAG(&huart2);
  SEC_ReceiveBusy = 0U;
  SEC_RS485_RECEIVE();
  SEC_ResponseStatus[SEC_CurrentQuery] = SEC_STATUS_UART_ERROR;
  SEC_UpdatedMask |= (uint8_t)(1U << SEC_CurrentQuery);
  SEC_ScheduleNextQuery(0U);
}
