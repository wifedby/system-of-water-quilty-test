#ifndef HCSR_SENSOR_H
#define HCSR_SENSOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define HCSR_REQUEST_LENGTH   8U
#define HCSR_RESPONSE_LENGTH  7U

typedef enum
{
  HCSR_STATUS_NONE = 0,
  HCSR_STATUS_VALID,
  HCSR_STATUS_FRAME_ERROR,
  HCSR_STATUS_CRC_ERROR,
  HCSR_STATUS_TIMEOUT,
  HCSR_STATUS_UART_ERROR
} HCSR_StatusTypeDef;

typedef struct
{
  uint16_t raw_pressure;
  float pressure_kpa;
  float level_cm;
  HCSR_StatusTypeDef status;
  uint8_t received_length;
  uint32_t uart_error;
  uint32_t update_count;
} HCSR_DataSnapshotTypeDef;

void HCSR_Init(void);
void HCSR_Process(void);
void HCSR_OnUartRxComplete(void);
void HCSR_OnUartError(void);
void HCSR_GetSnapshot(HCSR_DataSnapshotTypeDef *snapshot);
void HCSR_FormatValue(float value, char *text);

#ifdef __cplusplus
}
#endif

#endif /* HCSR_SENSOR_H */
