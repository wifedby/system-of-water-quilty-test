#ifndef AHT21_PORT_H
#define AHT21_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#define AHT21_I2C_ADDRESS  (0x38U << 1U)

HAL_StatusTypeDef AHT21_PortIsReady(void);
HAL_StatusTypeDef AHT21_PortTransmit(const uint8_t *data, uint16_t size);
HAL_StatusTypeDef AHT21_PortReceive(uint8_t *data, uint16_t size);
uint32_t AHT21_PortGetError(void);

#ifdef __cplusplus
}
#endif

#endif /* AHT21_PORT_H */
