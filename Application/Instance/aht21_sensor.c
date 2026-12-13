#include "aht21_sensor.h"

#include "aht21_port.h"

#include <stddef.h>
#include <string.h>

#define AHT20_STATUS_BUSY_BIT       0x80U
#define AHT20_STATUS_OTP_CRC_OK     0x10U
#define AHT20_STATUS_CAL_ENABLE     0x08U
#define AHT20_STATUS_CAL_VALID_MASK \
  (AHT20_STATUS_OTP_CRC_OK | AHT20_STATUS_CAL_ENABLE)

static volatile float aht21_temperature_c;
static volatile float aht21_humidity_rh;
static volatile AHT21_StatusTypeDef aht21_status;
static volatile uint32_t aht21_i2c_error;
static volatile uint32_t aht21_update_count;
static volatile uint8_t aht21_initialized;

static uint8_t AHT21_Crc8(const uint8_t *data, uint8_t length)
{
  uint8_t crc;
  uint8_t index;
  uint8_t bit;

  crc = 0xFFU;
  for (index = 0U; index < length; ++index)
  {
    crc ^= data[index];
    for (bit = 0U; bit < 8U; ++bit)
    {
      if ((crc & 0x80U) != 0U)
      {
        crc = (uint8_t)((crc << 1U) ^ 0x31U);
      }
      else
      {
        crc <<= 1U;
      }
    }
  }
  return crc;
}

static void AHT21_SetStatus(AHT21_StatusTypeDef status)
{
  aht21_status = status;
  aht21_i2c_error = AHT21_PortGetError();
  aht21_update_count++;
}

static HAL_StatusTypeDef AHT21_ReadStatusByte(uint8_t *status)
{
  return AHT21_PortReceive(status, 1U);
}

AHT21_StatusTypeDef AHT21_Init(void)
{
  uint8_t status_byte;

  /* Keep the last valid sample and a monotonic update counter across retries. */
  aht21_initialized = 0U;

  /* AHT21 requires at least 100 ms after power becomes stable. */
  HAL_Delay(100U);
  if ((AHT21_PortIsReady() != HAL_OK) ||
      (AHT21_ReadStatusByte(&status_byte) != HAL_OK))
  {
    AHT21_SetStatus(AHT21_STATUS_I2C_ERROR);
    return AHT21_STATUS_I2C_ERROR;
  }

  /* AHT20 is factory calibrated. Do not write undocumented calibration
     registers. Bit4 confirms OTP integrity and Bit3 enables calibrated data. */
  if ((status_byte & AHT20_STATUS_CAL_VALID_MASK) !=
      AHT20_STATUS_CAL_VALID_MASK)
  {
    AHT21_SetStatus(AHT21_STATUS_CAL_ERROR);
    return AHT21_STATUS_CAL_ERROR;
  }

  aht21_initialized = 1U;
  aht21_status = AHT21_STATUS_NONE;
  aht21_i2c_error = HAL_I2C_ERROR_NONE;
  aht21_update_count++;
  return AHT21_STATUS_NONE;
}

AHT21_StatusTypeDef AHT21_StartMeasurement(void)
{
  static const uint8_t command[3] = {0xACU, 0x33U, 0x00U};

  if (aht21_initialized == 0U)
  {
    AHT21_SetStatus(AHT21_STATUS_INIT_ERROR);
    return AHT21_STATUS_INIT_ERROR;
  }

  if (AHT21_PortTransmit(command, sizeof(command)) != HAL_OK)
  {
    AHT21_SetStatus(AHT21_STATUS_I2C_ERROR);
    return AHT21_STATUS_I2C_ERROR;
  }
  return AHT21_STATUS_NONE;
}

AHT21_StatusTypeDef AHT21_ReadMeasurement(void)
{
  uint8_t data[7];
  uint32_t raw_humidity;
  uint32_t raw_temperature;

  if (AHT21_PortReceive(data, sizeof(data)) != HAL_OK)
  {
    AHT21_SetStatus(AHT21_STATUS_I2C_ERROR);
    return AHT21_STATUS_I2C_ERROR;
  }

  if ((data[0] & AHT20_STATUS_BUSY_BIT) != 0U)
  {
    AHT21_SetStatus(AHT21_STATUS_BUSY);
    return AHT21_STATUS_BUSY;
  }
  /* Never convert raw ADC output as temperature/humidity. Validate the
     calibration-enable and OTP-integrity bits in every measurement frame. */
  if ((data[0] & AHT20_STATUS_CAL_VALID_MASK) !=
      AHT20_STATUS_CAL_VALID_MASK)
  {
    AHT21_SetStatus(AHT21_STATUS_CAL_ERROR);
    return AHT21_STATUS_CAL_ERROR;
  }
  if (AHT21_Crc8(data, 6U) != data[6])
  {
    AHT21_SetStatus(AHT21_STATUS_CRC_ERROR);
    return AHT21_STATUS_CRC_ERROR;
  }

  raw_humidity = ((uint32_t)data[1] << 12U) |
                 ((uint32_t)data[2] << 4U) |
                 ((uint32_t)data[3] >> 4U);
  raw_temperature = ((uint32_t)(data[3] & 0x0FU) << 16U) |
                    ((uint32_t)data[4] << 8U) |
                    (uint32_t)data[5];

  aht21_humidity_rh = ((float)raw_humidity * 100.0f) / 1048576.0f;
  aht21_temperature_c = ((float)raw_temperature * 200.0f) /
                        1048576.0f - 50.0f;
  aht21_status = AHT21_STATUS_VALID;
  aht21_i2c_error = HAL_I2C_ERROR_NONE;
  aht21_update_count++;
  return AHT21_STATUS_VALID;
}

void AHT21_GetSnapshot(AHT21_DataSnapshotTypeDef *snapshot)
{
  uint32_t primask;

  if (snapshot == NULL)
  {
    return;
  }

  primask = __get_PRIMASK();
  __disable_irq();
  snapshot->temperature_c = aht21_temperature_c;
  snapshot->humidity_rh = aht21_humidity_rh;
  snapshot->status = aht21_status;
  snapshot->i2c_error = aht21_i2c_error;
  snapshot->update_count = aht21_update_count;
  if (primask == 0U)
  {
    __enable_irq();
  }
}

void AHT21_FormatValue(float value, char *text)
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
