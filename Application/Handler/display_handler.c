#include "display_handler.h"

#include "aht21_sensor.h"
#include "cmsis_os.h"
#include "hcsr_sensor.h"
#include "LCD.h"
#include "sec_sensor.h"
#include "storage_handler.h"
#include "tcp_client.h"

#include <stdio.h>

static const uint16_t display_row_y[SEC_QUERY_COUNT] =
  {35U, 60U, 85U, 110U};
static const uint16_t display_row_color[SEC_QUERY_COUNT] =
  {YELLOW, WHITE, GREEN, CYAN};

#define DISPLAY_PRESSURE_Y    140U
#define DISPLAY_LEVEL_Y       165U
#define DISPLAY_TEMPERATURE_Y 195U
#define DISPLAY_HUMIDITY_Y    220U
#define DISPLAY_NETWORK_Y     250U
#define DISPLAY_STORAGE_Y     275U
#define DISPLAY_ERROR_Y       295U

void DisplayHandler_Init(void)
{
  LCD_DeviceInit();
  LCD_Fill(0U, 0U, LCD_W, LCD_H, NAVY);

  LCD_Fill(0U, 0U, LCD_W, 8U, CYAN);
  LCD_Fill(0U, LCD_H - 8U, LCD_W, LCD_H, CYAN);

  LCD_ShowString(54U, 12U, (const uint8_t *)"SENSOR DATA",
                 WHITE, NAVY, 16U, 0U);

  LCD_ShowString(8U, display_row_y[SEC_QUERY_EC], (const uint8_t *)"EC:",
                 YELLOW, NAVY, 16U, 0U);
  LCD_ShowString(168U, display_row_y[SEC_QUERY_EC],
                 (const uint8_t *)"MS/CM",
                 YELLOW, NAVY, 16U, 0U);

  LCD_ShowString(8U, display_row_y[SEC_QUERY_RES], (const uint8_t *)"RES:",
                 WHITE, NAVY, 16U, 0U);
  LCD_ShowString(156U, display_row_y[SEC_QUERY_RES],
                 (const uint8_t *)"MOHM CM",
                 WHITE, NAVY, 16U, 0U);

  LCD_ShowString(8U, display_row_y[SEC_QUERY_TDS], (const uint8_t *)"TDS:",
                 GREEN, NAVY, 16U, 0U);
  LCD_ShowString(180U, display_row_y[SEC_QUERY_TDS],
                 (const uint8_t *)"MG/L",
                 GREEN, NAVY, 16U, 0U);

  LCD_ShowString(8U, display_row_y[SEC_QUERY_SAL], (const uint8_t *)"SAL:",
                 CYAN, NAVY, 16U, 0U);
  LCD_ShowString(192U, display_row_y[SEC_QUERY_SAL],
                 (const uint8_t *)"PPM",
                 CYAN, NAVY, 16U, 0U);

  LCD_ShowString(64U, display_row_y[SEC_QUERY_EC],
                 (const uint8_t *)"--", YELLOW, NAVY, 16U, 0U);
  LCD_ShowString(64U, display_row_y[SEC_QUERY_RES],
                 (const uint8_t *)"--", WHITE, NAVY, 16U, 0U);
  LCD_ShowString(64U, display_row_y[SEC_QUERY_TDS],
                 (const uint8_t *)"--", GREEN, NAVY, 16U, 0U);
  LCD_ShowString(64U, display_row_y[SEC_QUERY_SAL],
                 (const uint8_t *)"--", CYAN, NAVY, 16U, 0U);

  LCD_ShowString(8U, DISPLAY_PRESSURE_Y, (const uint8_t *)"PRES:",
                 MAGENTA, NAVY, 16U, 0U);
  LCD_ShowString(192U, DISPLAY_PRESSURE_Y, (const uint8_t *)"KPA",
                 MAGENTA, NAVY, 16U, 0U);

  LCD_ShowString(8U, DISPLAY_LEVEL_Y, (const uint8_t *)"LEVEL:",
                 YELLOW, NAVY, 16U, 0U);
  LCD_ShowString(204U, DISPLAY_LEVEL_Y, (const uint8_t *)"CM",
                 YELLOW, NAVY, 16U, 0U);

  LCD_ShowString(72U, DISPLAY_PRESSURE_Y, (const uint8_t *)"--",
                 MAGENTA, NAVY, 16U, 0U);
  LCD_ShowString(84U, DISPLAY_LEVEL_Y, (const uint8_t *)"--",
                 YELLOW, NAVY, 16U, 0U);

  LCD_ShowString(8U, DISPLAY_TEMPERATURE_Y, (const uint8_t *)"TEMP:",
                 RED, NAVY, 16U, 0U);
  LCD_ShowString(216U, DISPLAY_TEMPERATURE_Y, (const uint8_t *)"C",
                 RED, NAVY, 16U, 0U);
  LCD_ShowString(72U, DISPLAY_TEMPERATURE_Y, (const uint8_t *)"--",
                 RED, NAVY, 16U, 0U);

  LCD_ShowString(8U, DISPLAY_HUMIDITY_Y, (const uint8_t *)"HUMI:",
                 WHITE, NAVY, 16U, 0U);
  LCD_ShowString(204U, DISPLAY_HUMIDITY_Y, (const uint8_t *)"RH",
                 WHITE, NAVY, 16U, 0U);
  LCD_ShowString(72U, DISPLAY_HUMIDITY_Y, (const uint8_t *)"--",
                 WHITE, NAVY, 16U, 0U);

  LCD_ShowString(8U, DISPLAY_NETWORK_Y, (const uint8_t *)"NET:",
                 WHITE, NAVY, 16U, 0U);
  LCD_ShowString(64U, DISPLAY_NETWORK_Y, (const uint8_t *)"INIT",
                 WHITE, NAVY, 16U, 0U);
}

void DisplayHandler_ShowTaskCreationError(void)
{
  LCD_ShowString(8U, DISPLAY_ERROR_Y, (const uint8_t *)"RTOS TASK ERROR",
                 RED, NAVY, 16U, 0U);
}

static void DisplayHandler_DrawValue(uint8_t query,
                                     const SEC_DataSnapshotTypeDef *snapshot)
{
  char value_text[12];
  const uint8_t *display_text;

  if ((query >= (uint8_t)SEC_QUERY_COUNT) || (snapshot == NULL))
  {
    return;
  }

  switch (snapshot->status[query])
  {
    case SEC_STATUS_VALID:
      SEC_FormatValue(snapshot->values[query], value_text);
      display_text = (const uint8_t *)value_text;
      break;
    case SEC_STATUS_TIMEOUT:
      display_text = (const uint8_t *)"TIMEOUT";
      break;
    case SEC_STATUS_FRAME_ERROR:
      display_text = (const uint8_t *)"FRAME ERR";
      break;
    case SEC_STATUS_CRC_ERROR:
      display_text = (const uint8_t *)"CRC ERR";
      break;
    case SEC_STATUS_VALUE_ERROR:
      display_text = (const uint8_t *)"VALUE ERR";
      break;
    case SEC_STATUS_UART_ERROR:
      display_text = (const uint8_t *)"UART ERR";
      break;
    default:
      display_text = (const uint8_t *)"--";
      break;
  }

  LCD_Fill(64U, display_row_y[query], 152U,
           (uint16_t)(display_row_y[query] + 16U), NAVY);
  LCD_ShowString(64U, display_row_y[query], display_text,
                 display_row_color[query], NAVY, 16U, 0U);
}

static const uint8_t *DisplayHandler_HcsrErrorText(HCSR_StatusTypeDef status)
{
  switch (status)
  {
    case HCSR_STATUS_FRAME_ERROR:
      return (const uint8_t *)"FRAME ERR";
    case HCSR_STATUS_CRC_ERROR:
      return (const uint8_t *)"CRC ERR";
    case HCSR_STATUS_TIMEOUT:
      return (const uint8_t *)"TIMEOUT";
    case HCSR_STATUS_UART_ERROR:
      return (const uint8_t *)"UART ERR";
    default:
      return (const uint8_t *)"--";
  }
}

static void DisplayHandler_DrawHcsr(
  const HCSR_DataSnapshotTypeDef *snapshot)
{
  char pressure_text[16];
  char level_text[16];
  const uint8_t *pressure_display;
  const uint8_t *level_display;

  if (snapshot == NULL)
  {
    return;
  }

  if (snapshot->status == HCSR_STATUS_VALID)
  {
    HCSR_FormatValue(snapshot->pressure_kpa, pressure_text);
    HCSR_FormatValue(snapshot->level_cm, level_text);
    pressure_display = (const uint8_t *)pressure_text;
    level_display = (const uint8_t *)level_text;
  }
  else
  {
    pressure_display = DisplayHandler_HcsrErrorText(snapshot->status);
    level_display = pressure_display;
  }

  LCD_Fill(72U, DISPLAY_PRESSURE_Y, 188U,
           DISPLAY_PRESSURE_Y + 16U, NAVY);
  LCD_ShowString(72U, DISPLAY_PRESSURE_Y, pressure_display,
                 MAGENTA, NAVY, 16U, 0U);

  LCD_Fill(84U, DISPLAY_LEVEL_Y, 200U,
           DISPLAY_LEVEL_Y + 16U, NAVY);
  LCD_ShowString(84U, DISPLAY_LEVEL_Y, level_display,
                 YELLOW, NAVY, 16U, 0U);
}

static const uint8_t *DisplayHandler_Aht21ErrorText(
  AHT21_StatusTypeDef status)
{
  switch (status)
  {
    case AHT21_STATUS_I2C_ERROR:
      return (const uint8_t *)"I2C ERR";
    case AHT21_STATUS_CRC_ERROR:
      return (const uint8_t *)"CRC ERR";
    case AHT21_STATUS_BUSY:
      return (const uint8_t *)"BUSY";
    case AHT21_STATUS_CAL_ERROR:
      return (const uint8_t *)"CAL ERR";
    case AHT21_STATUS_INIT_ERROR:
      return (const uint8_t *)"INIT ERR";
    default:
      return (const uint8_t *)"--";
  }
}

static void DisplayHandler_DrawAht21(
  const AHT21_DataSnapshotTypeDef *snapshot)
{
  char temperature_text[16];
  char humidity_text[16];
  const uint8_t *temperature_display;
  const uint8_t *humidity_display;

  if (snapshot == NULL)
  {
    return;
  }

  if (snapshot->status == AHT21_STATUS_VALID)
  {
    AHT21_FormatValue(snapshot->temperature_c, temperature_text);
    AHT21_FormatValue(snapshot->humidity_rh, humidity_text);
    temperature_display = (const uint8_t *)temperature_text;
    humidity_display = (const uint8_t *)humidity_text;
  }
  else
  {
    temperature_display = DisplayHandler_Aht21ErrorText(snapshot->status);
    humidity_display = temperature_display;
  }

  LCD_Fill(72U, DISPLAY_TEMPERATURE_Y, 204U,
           DISPLAY_TEMPERATURE_Y + 16U, NAVY);
  LCD_ShowString(72U, DISPLAY_TEMPERATURE_Y, temperature_display,
                 RED, NAVY, 16U, 0U);

  LCD_Fill(72U, DISPLAY_HUMIDITY_Y, 200U,
           DISPLAY_HUMIDITY_Y + 16U, NAVY);
  LCD_ShowString(72U, DISPLAY_HUMIDITY_Y, humidity_display,
                 WHITE, NAVY, 16U, 0U);
}

void DisplayHandler_Thread(void *argument)
{
  SEC_DataSnapshotTypeDef snapshot;
  HCSR_DataSnapshotTypeDef hcsr_snapshot;
  AHT21_DataSnapshotTypeDef aht21_snapshot;
  TCP_ClientStateTypeDef network_state;
  TCP_ClientStateTypeDef last_network_state;
  StorageStateTypeDef storage_state;
  StorageStateTypeDef last_storage_state;
  const uint8_t *network_text;
  char storage_text[24];
  uint16_t storage_color;
  uint32_t last_hcsr_update_count;
  uint32_t last_aht21_update_count;
  uint8_t last_fatfs_result;
  uint8_t updated_mask;
  uint8_t query;

  (void)argument;

  SEC_GetSnapshot(&snapshot);
  for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
  {
    DisplayHandler_DrawValue(query, &snapshot);
  }
  HCSR_GetSnapshot(&hcsr_snapshot);
  DisplayHandler_DrawHcsr(&hcsr_snapshot);
  last_hcsr_update_count = hcsr_snapshot.update_count;
  AHT21_GetSnapshot(&aht21_snapshot);
  DisplayHandler_DrawAht21(&aht21_snapshot);
  last_aht21_update_count = aht21_snapshot.update_count;
  last_network_state = (TCP_ClientStateTypeDef)0xFF;
  last_storage_state = (StorageStateTypeDef)0xFF;
  last_fatfs_result = 0xFFU;

  for (;;)
  {
    updated_mask = SEC_TakeUpdatedMask();
    if (updated_mask != 0U)
    {
      SEC_GetSnapshot(&snapshot);
      for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
      {
        if ((updated_mask & (uint8_t)(1U << query)) != 0U)
        {
          DisplayHandler_DrawValue(query, &snapshot);
        }
      }
    }

    HCSR_GetSnapshot(&hcsr_snapshot);
    if (hcsr_snapshot.update_count != last_hcsr_update_count)
    {
      DisplayHandler_DrawHcsr(&hcsr_snapshot);
      last_hcsr_update_count = hcsr_snapshot.update_count;
    }

    AHT21_GetSnapshot(&aht21_snapshot);
    if (aht21_snapshot.update_count != last_aht21_update_count)
    {
      DisplayHandler_DrawAht21(&aht21_snapshot);
      last_aht21_update_count = aht21_snapshot.update_count;
    }

    network_state = TCP_ClientState;
    if (network_state != last_network_state)
    {
      switch (network_state)
      {
        case TCP_CLIENT_STATE_CONNECTING:
          network_text = (const uint8_t *)"CONNECTING";
          break;
        case TCP_CLIENT_STATE_ONLINE:
          network_text = (const uint8_t *)"ONLINE";
          break;
        case TCP_CLIENT_STATE_ERROR:
          network_text = (const uint8_t *)"TCP ERROR";
          break;
        case TCP_CLIENT_STATE_TASK_ERROR:
          network_text = (const uint8_t *)"TASK ERROR";
          break;
        default:
          network_text = (const uint8_t *)"WAIT LINK";
          break;
      }
      LCD_Fill(64U, DISPLAY_NETWORK_Y, 228U,
               DISPLAY_NETWORK_Y + 16U, NAVY);
      LCD_ShowString(64U, DISPLAY_NETWORK_Y, network_text,
                     WHITE, NAVY, 16U, 0U);
      last_network_state = network_state;
    }

    storage_state = StorageState;
    if ((storage_state != last_storage_state) ||
        (StorageLastFatFsResult != last_fatfs_result))
    {
      storage_color = WHITE;
      switch (storage_state)
      {
        case STORAGE_STATE_IDLE_ONLINE:
          (void)snprintf(storage_text, sizeof(storage_text), "SD:IDLE");
          break;
        case STORAGE_STATE_MOUNTED:
          (void)snprintf(storage_text, sizeof(storage_text), "SD:LOGGING");
          storage_color = GREEN;
          break;
        case STORAGE_STATE_WRITING:
          (void)snprintf(storage_text, sizeof(storage_text), "SD:WRITE");
          storage_color = GREEN;
          break;
        case STORAGE_STATE_ERROR:
          (void)snprintf(storage_text,
                         sizeof(storage_text),
                         "SD:ERROR F%02u",
                         (unsigned int)StorageLastFatFsResult);
          storage_color = RED;
          break;
        default:
          (void)snprintf(storage_text, sizeof(storage_text), "SD:INIT");
          storage_color = YELLOW;
          break;
      }

      LCD_Fill(8U, DISPLAY_STORAGE_Y, 232U,
               DISPLAY_STORAGE_Y + 16U, NAVY);
      LCD_ShowString(8U, DISPLAY_STORAGE_Y,
                     (const uint8_t *)storage_text,
                     storage_color, NAVY, 16U, 0U);
      last_storage_state = storage_state;
      last_fatfs_result = StorageLastFatFsResult;
    }
    osDelay(20U);
  }
}
