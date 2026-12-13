#include "four_g_handler.h"

#include "aht21_sensor.h"
#include "cmsis_os.h"
#include "hcsr_sensor.h"
#include "sec_sensor.h"
#include "usart.h"

#include <stdio.h>

static const char *FourGHandler_JsonValue(float value,
                                          SEC_StatusTypeDef status,
                                          char *text)
{
  if ((status != SEC_STATUS_VALID) ||
      (value > 9999.99f) || (value < -9999.99f))
  {
    return "null";
  }

  SEC_FormatValue(value, text);
  return text;
}

static const char *FourGHandler_HcsrJsonValue(
  float value,
  HCSR_StatusTypeDef status,
  char *text)
{
  if ((status != HCSR_STATUS_VALID) ||
      (value > 999999.99f) || (value < -999999.99f))
  {
    return "null";
  }

  HCSR_FormatValue(value, text);
  return text;
}

static const char *FourGHandler_Aht21JsonValue(
  float value,
  AHT21_StatusTypeDef status,
  char *text)
{
  if ((status != AHT21_STATUS_VALID) ||
      (value > 999999.99f) || (value < -999999.99f))
  {
    return "null";
  }

  AHT21_FormatValue(value, text);
  return text;
}

void FourGHandler_Thread(void *argument)
{
  SEC_DataSnapshotTypeDef snapshot;
  HCSR_DataSnapshotTypeDef hcsr_snapshot;
  AHT21_DataSnapshotTypeDef aht21_snapshot;
  char number_text[SEC_QUERY_COUNT][12];
  char pressure_text[16];
  char level_text[16];
  char temperature_text[16];
  char humidity_text[16];
  const char *json_value[SEC_QUERY_COUNT];
  const char *json_pressure;
  const char *json_level;
  const char *json_temperature;
  const char *json_humidity;
  char json[256];
  int json_length;
  uint8_t query;

  (void)argument;

  for (;;)
  {
    SEC_GetSnapshot(&snapshot);
    HCSR_GetSnapshot(&hcsr_snapshot);
    AHT21_GetSnapshot(&aht21_snapshot);
    for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
    {
      json_value[query] =
        FourGHandler_JsonValue(snapshot.values[query],
                               snapshot.status[query],
                               number_text[query]);
    }

    json_pressure = FourGHandler_HcsrJsonValue(hcsr_snapshot.pressure_kpa,
                                               hcsr_snapshot.status,
                                               pressure_text);
    json_level = FourGHandler_HcsrJsonValue(hcsr_snapshot.level_cm,
                                            hcsr_snapshot.status,
                                            level_text);
    json_temperature =
      FourGHandler_Aht21JsonValue(aht21_snapshot.temperature_c,
                                  aht21_snapshot.status,
                                  temperature_text);
    json_humidity = FourGHandler_Aht21JsonValue(aht21_snapshot.humidity_rh,
                                                aht21_snapshot.status,
                                                humidity_text);

    json_length = snprintf(json,
                           sizeof(json),
                           "{\"EC\":%s,\"RES\":%s,\"TDS\":%s,\"SAL\":%s,"
                           "\"PRESSURE_KPA\":%s,\"LEVEL_CM\":%s,"
                           "\"TEMPERATURE_C\":%s,\"HUMIDITY_RH\":%s}\r\n",
                           json_value[SEC_QUERY_EC],
                           json_value[SEC_QUERY_RES],
                           json_value[SEC_QUERY_TDS],
                           json_value[SEC_QUERY_SAL],
                           json_pressure,
                           json_level,
                           json_temperature,
                           json_humidity);

    if ((json_length > 0) && ((size_t)json_length < sizeof(json)))
    {
      (void)HAL_UART_Transmit(&huart3,
                              (uint8_t *)json,
                              (uint16_t)json_length,
                              200U);
    }

    osDelay(1000U);
  }
}
