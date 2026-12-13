#ifndef AHT21_SENSOR_H
#define AHT21_SENSOR_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

typedef enum
{
  AHT21_STATUS_NONE = 0,
  AHT21_STATUS_VALID,
  AHT21_STATUS_I2C_ERROR,
  AHT21_STATUS_CRC_ERROR,
  AHT21_STATUS_BUSY,
  AHT21_STATUS_CAL_ERROR,
  AHT21_STATUS_INIT_ERROR
} AHT21_StatusTypeDef;

typedef struct
{
  float temperature_c;
  float humidity_rh;
  AHT21_StatusTypeDef status;
  uint32_t i2c_error;
  uint32_t update_count;
} AHT21_DataSnapshotTypeDef;

AHT21_StatusTypeDef AHT21_Init(void);
AHT21_StatusTypeDef AHT21_StartMeasurement(void);
AHT21_StatusTypeDef AHT21_ReadMeasurement(void);
void AHT21_GetSnapshot(AHT21_DataSnapshotTypeDef *snapshot);
void AHT21_FormatValue(float value, char *text);

#ifdef __cplusplus
}
#endif

#endif /* AHT21_SENSOR_H */
