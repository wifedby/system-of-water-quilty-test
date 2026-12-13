#include "hcsr_port.h"

#include "usart.h"

/* U3_EN is inverted by optocoupler U24:
 * MCU low  -> U3_REDE high -> driver enabled (transmit)
 * MCU high -> U3_REDE low  -> receiver enabled (receive) */
void HCSR_PortSetTransmit(void)
{
  HAL_GPIO_WritePin(U3_EN_GPIO_Port, U3_EN_Pin, GPIO_PIN_RESET);
}

void HCSR_PortSetReceive(void)
{
  HAL_GPIO_WritePin(U3_EN_GPIO_Port, U3_EN_Pin, GPIO_PIN_SET);
}

static void HCSR_PortSetRelay(GPIO_TypeDef *port,
                              uint16_t pin,
                              uint8_t enabled)
{
  /* The schematic drives the EL817 LED from 3V3 and connects its cathode to
     the MCU pin: low = optocoupler on = relay energized. */
  HAL_GPIO_WritePin(port,
                    pin,
                    (enabled != 0U) ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

void HCSR_PortSetDrainRelay(uint8_t enabled)
{
  HCSR_PortSetRelay(K_CONTROL_1_GPIO_Port, K_CONTROL_1_Pin, enabled);
}

void HCSR_PortSetFillRelay(uint8_t enabled)
{
  HCSR_PortSetRelay(K_CONTROL_2_GPIO_Port, K_CONTROL_2_Pin, enabled);
}

void HCSR_PortRelaysOff(void)
{
  HCSR_PortSetDrainRelay(0U);
  HCSR_PortSetFillRelay(0U);
}

void HCSR_PortInitialize(void)
{
  /* CTRL_24V is active high. Keep the bus released while the sensor boots. */
  HCSR_PortSetReceive();
  HCSR_PortRelaysOff();
  HAL_GPIO_WritePin(CTRL_24V_GPIO_Port, CTRL_24V_Pin, GPIO_PIN_SET);
}

void HCSR_PortPowerOff(void)
{
  HCSR_PortSetReceive();
  HAL_GPIO_WritePin(CTRL_24V_GPIO_Port, CTRL_24V_Pin, GPIO_PIN_RESET);
}

HAL_StatusTypeDef HCSR_PortStartReceive(uint8_t *data, uint16_t size)
{
  return HAL_UART_Receive_IT(&huart4, data, size);
}

HAL_StatusTypeDef HCSR_PortTransmit(const uint8_t *data,
                                    uint16_t size,
                                    uint32_t timeout_ms)
{
  return HAL_UART_Transmit(&huart4,
                           (uint8_t *)data,
                           size,
                           timeout_ms);
}

void HCSR_PortAbortReceive(void)
{
  (void)HAL_UART_AbortReceive(&huart4);
}

void HCSR_PortClearErrors(void)
{
  __HAL_UART_CLEAR_OREFLAG(&huart4);
  __HAL_UART_CLEAR_FEFLAG(&huart4);
  __HAL_UART_CLEAR_NEFLAG(&huart4);
}

uint16_t HCSR_PortGetReceiveRemaining(void)
{
  return huart4.RxXferCount;
}

uint32_t HCSR_PortGetError(void)
{
  return huart4.ErrorCode;
}
