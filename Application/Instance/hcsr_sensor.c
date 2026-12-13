#include "hcsr_sensor.h"

#include "hcsr_port.h"

#include <stddef.h>
#include <string.h>

#define HCSR_POWER_UP_DELAY_MS       1000U
#define HCSR_RESPONSE_TIMEOUT_MS      300U
#define HCSR_QUERY_INTERVAL_MS       1000U
#define HCSR_DIRECTION_SETTLE_MS        1U
#define HCSR_UART_TIMEOUT_MS          100U
#define HCSR_WATER_DENSITY_KG_M3   1000.0f
#define HCSR_GRAVITY_M_S2             9.8f

/* Slave 0x01, function 0x03, holding register 0x0004, one register. */
static const uint8_t hcsr_request[HCSR_REQUEST_LENGTH] =
  {0x01U, 0x03U, 0x00U, 0x04U, 0x00U, 0x01U, 0xC5U, 0xCBU};

static uint8_t hcsr_rx_buffer[HCSR_RESPONSE_LENGTH];
static volatile uint8_t hcsr_response_frame[HCSR_RESPONSE_LENGTH];
static volatile uint8_t hcsr_receive_busy;
static volatile uint8_t hcsr_request_pending;
static volatile uint8_t hcsr_received_length;
static volatile uint16_t hcsr_raw_pressure;
static volatile float hcsr_pressure_kpa;
static volatile float hcsr_level_cm;
static volatile HCSR_StatusTypeDef hcsr_status;
static volatile uint32_t hcsr_uart_error;
static volatile uint32_t hcsr_update_count;
static uint32_t hcsr_receive_start_tick;
static uint32_t hcsr_next_query_tick;

static uint16_t HCSR_ModbusCrc16(const uint8_t *data, uint16_t length)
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

static void HCSR_SaveReceivedFrame(void)
{
  uint16_t remaining;
  uint8_t index;

  remaining = HCSR_PortGetReceiveRemaining();
  hcsr_received_length = (remaining <= HCSR_RESPONSE_LENGTH) ?
    (uint8_t)(HCSR_RESPONSE_LENGTH - remaining) : 0U;
  for (index = 0U; index < HCSR_RESPONSE_LENGTH; ++index)
  {
    hcsr_response_frame[index] = hcsr_rx_buffer[index];
  }
}

static void HCSR_ScheduleNextQuery(void)
{
  hcsr_next_query_tick = HAL_GetTick() + HCSR_QUERY_INTERVAL_MS;
  hcsr_request_pending = 1U;
}

static void HCSR_SetFailure(HCSR_StatusTypeDef status, uint32_t uart_error)
{
  hcsr_status = status;
  hcsr_uart_error = uart_error;
  hcsr_update_count++;
  HCSR_ScheduleNextQuery();
}

static void HCSR_SendRequest(void)
{
  HAL_StatusTypeDef receive_status;
  HAL_StatusTypeDef transmit_status;

  hcsr_request_pending = 0U;
  HCSR_PortAbortReceive();
  HCSR_PortClearErrors();
  memset(hcsr_rx_buffer, 0, sizeof(hcsr_rx_buffer));

  HCSR_PortSetTransmit();
  HAL_Delay(HCSR_DIRECTION_SETTLE_MS);

  hcsr_receive_busy = 1U;
  receive_status = HCSR_PortStartReceive(hcsr_rx_buffer,
                                         HCSR_RESPONSE_LENGTH);
  if (receive_status != HAL_OK)
  {
    hcsr_receive_busy = 0U;
    HCSR_PortSetReceive();
    HCSR_SetFailure(HCSR_STATUS_UART_ERROR, HCSR_PortGetError());
    return;
  }

  transmit_status = HCSR_PortTransmit(hcsr_request,
                                      HCSR_REQUEST_LENGTH,
                                      HCSR_UART_TIMEOUT_MS);
  hcsr_receive_start_tick = HAL_GetTick();
  HCSR_PortSetReceive();

  if (transmit_status != HAL_OK)
  {
    HCSR_SaveReceivedFrame();
    HCSR_PortAbortReceive();
    hcsr_receive_busy = 0U;
    HCSR_SetFailure(HCSR_STATUS_UART_ERROR, HCSR_PortGetError());
  }
}

void HCSR_Init(void)
{
  uint8_t index;

  HCSR_PortInitialize();
  for (index = 0U; index < HCSR_RESPONSE_LENGTH; ++index)
  {
    hcsr_rx_buffer[index] = 0U;
    hcsr_response_frame[index] = 0U;
  }

  hcsr_receive_busy = 0U;
  hcsr_request_pending = 1U;
  hcsr_received_length = 0U;
  hcsr_raw_pressure = 0U;
  hcsr_pressure_kpa = 0.0f;
  hcsr_level_cm = 0.0f;
  hcsr_status = HCSR_STATUS_NONE;
  hcsr_uart_error = HAL_UART_ERROR_NONE;
  hcsr_update_count = 0U;
  hcsr_next_query_tick = HAL_GetTick() + HCSR_POWER_UP_DELAY_MS;
}

void HCSR_Process(void)
{
  uint32_t now;
  uint32_t primask;

  now = HAL_GetTick();
  if ((hcsr_receive_busy != 0U) &&
      ((uint32_t)(now - hcsr_receive_start_tick) >=
       HCSR_RESPONSE_TIMEOUT_MS))
  {
    primask = __get_PRIMASK();
    __disable_irq();
    if (hcsr_receive_busy != 0U)
    {
      HCSR_SaveReceivedFrame();
      hcsr_uart_error = HCSR_PortGetError();
      HCSR_PortAbortReceive();
      hcsr_receive_busy = 0U;
      HCSR_PortSetReceive();
      HCSR_SetFailure(HCSR_STATUS_TIMEOUT, hcsr_uart_error);
    }
    if (primask == 0U)
    {
      __enable_irq();
    }
  }

  if ((hcsr_receive_busy == 0U) &&
      (hcsr_request_pending != 0U) &&
      ((int32_t)(now - hcsr_next_query_tick) >= 0))
  {
    HCSR_SendRequest();
  }
}

void HCSR_OnUartRxComplete(void)
{
  uint16_t calculated_crc;
  uint16_t received_crc;
  uint16_t raw_pressure;

  if (hcsr_receive_busy == 0U)
  {
    return;
  }

  hcsr_receive_busy = 0U;
  HCSR_PortSetReceive();
  HCSR_SaveReceivedFrame();
  hcsr_uart_error = HCSR_PortGetError();

  if ((hcsr_rx_buffer[0] != 0x01U) ||
      (hcsr_rx_buffer[1] != 0x03U) ||
      (hcsr_rx_buffer[2] != 0x02U))
  {
    HCSR_SetFailure(HCSR_STATUS_FRAME_ERROR, hcsr_uart_error);
    return;
  }

  calculated_crc = HCSR_ModbusCrc16(hcsr_rx_buffer, 5U);
  received_crc = (uint16_t)hcsr_rx_buffer[5] |
                 ((uint16_t)hcsr_rx_buffer[6] << 8U);
  if (calculated_crc != received_crc)
  {
    HCSR_SetFailure(HCSR_STATUS_CRC_ERROR, hcsr_uart_error);
    return;
  }

  raw_pressure = (uint16_t)(((uint16_t)hcsr_rx_buffer[3] << 8U) |
                            hcsr_rx_buffer[4]);
  hcsr_raw_pressure = raw_pressure;
  hcsr_pressure_kpa = (float)raw_pressure / 10.0f;
  hcsr_level_cm = (hcsr_pressure_kpa * 1000.0f * 100.0f) /
                  (HCSR_WATER_DENSITY_KG_M3 * HCSR_GRAVITY_M_S2);
  hcsr_status = HCSR_STATUS_VALID;
  hcsr_update_count++;
  HCSR_ScheduleNextQuery();
}

void HCSR_OnUartError(void)
{
  if (hcsr_receive_busy == 0U)
  {
    return;
  }

  HCSR_SaveReceivedFrame();
  hcsr_uart_error = HCSR_PortGetError();
  HCSR_PortAbortReceive();
  HCSR_PortClearErrors();
  hcsr_receive_busy = 0U;
  HCSR_PortSetReceive();
  HCSR_SetFailure(HCSR_STATUS_UART_ERROR, hcsr_uart_error);
}

void HCSR_GetSnapshot(HCSR_DataSnapshotTypeDef *snapshot)
{
  uint32_t primask;

  if (snapshot == NULL)
  {
    return;
  }

  primask = __get_PRIMASK();
  __disable_irq();
  snapshot->raw_pressure = hcsr_raw_pressure;
  snapshot->pressure_kpa = hcsr_pressure_kpa;
  snapshot->level_cm = hcsr_level_cm;
  snapshot->status = hcsr_status;
  snapshot->received_length = hcsr_received_length;
  snapshot->uart_error = hcsr_uart_error;
  snapshot->update_count = hcsr_update_count;
  if (primask == 0U)
  {
    __enable_irq();
  }
}

void HCSR_FormatValue(float value, char *text)
{
  char reversed[10];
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
  if (value > 999999.99f)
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
