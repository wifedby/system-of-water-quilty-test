#include "aht21_port.h"

#include "i2c.h"

#define AHT21_I2C_TIMEOUT_MS  100U

HAL_StatusTypeDef AHT21_PortIsReady(void)
{
  return HAL_I2C_IsDeviceReady(&hi2c1,
                               AHT21_I2C_ADDRESS,
                               3U,
                               AHT21_I2C_TIMEOUT_MS);
}

HAL_StatusTypeDef AHT21_PortTransmit(const uint8_t *data, uint16_t size)
{
  return HAL_I2C_Master_Transmit(&hi2c1,
                                 AHT21_I2C_ADDRESS,
                                 (uint8_t *)data,
                                 size,
                                 AHT21_I2C_TIMEOUT_MS);
}

HAL_StatusTypeDef AHT21_PortReceive(uint8_t *data, uint16_t size)
{
  return HAL_I2C_Master_Receive(&hi2c1,
                                AHT21_I2C_ADDRESS,
                                data,
                                size,
                                AHT21_I2C_TIMEOUT_MS);
}

uint32_t AHT21_PortGetError(void)
{
  return HAL_I2C_GetError(&hi2c1);
}
