#ifndef __SEC_SENSOR_H
#define __SEC_SENSOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"

#define SEC_REQ_LEN       8U
#define SEC_RESP_LEN      9U
#define SEC_REGISTER_NUM  2U

#define SEC_FLOAT_ORDER_ABCD  0U
#define SEC_FLOAT_ORDER_CDAB  1U
#define SEC_FLOAT_ORDER_BADC  2U
#define SEC_FLOAT_ORDER_DCBA  3U

/* Default: response data bytes A B C D form one IEEE-754 float. */
#define SEC_FLOAT_BYTE_ORDER  SEC_FLOAT_ORDER_ABCD

typedef enum
{
  SEC_QUERY_EC = 0,
  SEC_QUERY_RES,
  SEC_QUERY_TDS,
  SEC_QUERY_SAL,
  SEC_QUERY_COUNT
} SEC_QueryTypeDef;



typedef enum
{
  SEC_STATUS_NONE = 0,
  SEC_STATUS_VALID,
  SEC_STATUS_FRAME_ERROR,
  SEC_STATUS_CRC_ERROR,
  SEC_STATUS_VALUE_ERROR,
  SEC_STATUS_TIMEOUT,
  SEC_STATUS_UART_ERROR
} SEC_StatusTypeDef;

typedef struct
{
  float values[SEC_QUERY_COUNT];
  SEC_StatusTypeDef status[SEC_QUERY_COUNT];
} SEC_DataSnapshotTypeDef;

extern volatile uint8_t SEC_ResponseFrames[SEC_QUERY_COUNT][SEC_RESP_LEN];
extern volatile uint16_t SEC_RegisterData[SEC_QUERY_COUNT][SEC_REGISTER_NUM];
extern volatile float SEC_Values[SEC_QUERY_COUNT];
extern volatile SEC_StatusTypeDef SEC_ResponseStatus[SEC_QUERY_COUNT];
/* Last finished attempt: received byte count and HAL UART error flags. */
extern volatile uint8_t SEC_ReceivedLength[SEC_QUERY_COUNT];
extern volatile uint32_t SEC_LastUartError[SEC_QUERY_COUNT];

void SEC_Init(void);
void SEC_Process(void);
void SEC_OnUartRxComplete(void);
void SEC_OnUartError(void);
uint8_t SEC_TakeUpdatedMask(void);
void SEC_GetSnapshot(SEC_DataSnapshotTypeDef *snapshot);
void SEC_FormatValue(float value, char *text);

#ifdef __cplusplus
}
#endif

#endif /* __SEC_SENSOR_H */
