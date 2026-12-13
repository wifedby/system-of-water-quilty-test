#ifndef HCSR_PORT_H
#define HCSR_PORT_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

void HCSR_PortInitialize(void);
void HCSR_PortPowerOff(void);
void HCSR_PortSetTransmit(void);
void HCSR_PortSetReceive(void);
void HCSR_PortSetDrainRelay(uint8_t enabled);
void HCSR_PortSetFillRelay(uint8_t enabled);
void HCSR_PortRelaysOff(void);
HAL_StatusTypeDef HCSR_PortStartReceive(uint8_t *data, uint16_t size);
HAL_StatusTypeDef HCSR_PortTransmit(const uint8_t *data,
                                    uint16_t size,
                                    uint32_t timeout_ms);
void HCSR_PortAbortReceive(void);
void HCSR_PortClearErrors(void);
uint16_t HCSR_PortGetReceiveRemaining(void);
uint32_t HCSR_PortGetError(void);

#ifdef __cplusplus
}
#endif

#endif /* HCSR_PORT_H */
