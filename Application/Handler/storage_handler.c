#include "storage_handler.h"

#include "cmsis_os.h"
#include "fatfs.h"
#include "diskio.h"
#include "sec_sensor.h"
#include "tcp_client.h"

#include <stdio.h>
#include <string.h>

#define STORAGE_DIRECTORY             "0:/test"
#define STORAGE_FILE_PATH             "0:/test/sd.csv"
#define STORAGE_WRITE_PERIOD_MS       1000U
#define STORAGE_RETRY_PERIOD_MS       3000U
#define STORAGE_ONLINE_POLL_MS         500U
#define STORAGE_OFFLINE_CONFIRM_MS    3000U

volatile StorageStateTypeDef StorageState = STORAGE_STATE_NOT_READY;
volatile uint8_t StorageLastFatFsResult = 0xFFU;
volatile uint8_t StorageLastDiskStatus = STA_NOINIT;
volatile uint32_t StorageWriteCount;

static uint8_t Storage_NetworkIsOnline(void)
{
  return (TCP_ClientState == TCP_CLIENT_STATE_ONLINE) ? 1U : 0U;
}

static uint8_t Storage_AllValuesAreValid(
    const SEC_DataSnapshotTypeDef *snapshot)
{
  uint8_t query;

  for (query = 0U; query < (uint8_t)SEC_QUERY_COUNT; ++query)
  {
    if (snapshot->status[query] != SEC_STATUS_VALID)
    {
      return 0U;
    }
  }
  return 1U;
}

static FRESULT Storage_WriteText(FIL *file, const char *text)
{
  UINT requested;
  UINT written;
  FRESULT result;

  requested = (UINT)strlen(text);
  written = 0U;
  result = f_write(file, text, requested, &written);
  if ((result != FR_OK) || (written != requested))
  {
    return (result != FR_OK) ? result : FR_DISK_ERR;
  }
  return FR_OK;
}

static FRESULT Storage_OpenLog(FIL *file)
{
  FRESULT result;

  result = f_mount(&USERFatFS, USERPath, 1U);
  StorageLastFatFsResult = (uint8_t)result;
  StorageLastDiskStatus = disk_status(0U);
  if (result != FR_OK)
  {
    return result;
  }

  result = f_mkdir(STORAGE_DIRECTORY);
  StorageLastFatFsResult = (uint8_t)result;
  if ((result != FR_OK) && (result != FR_EXIST))
  {
    return result;
  }

  result = f_open(file,
                  STORAGE_FILE_PATH,
                  FA_OPEN_ALWAYS | FA_WRITE);
  StorageLastFatFsResult = (uint8_t)result;
  if (result != FR_OK)
  {
    return result;
  }

  result = f_lseek(file, f_size(file));
  StorageLastFatFsResult = (uint8_t)result;
  if (result != FR_OK)
  {
    (void)f_close(file);
    return result;
  }

  if (f_size(file) == 0U)
  {
    result = Storage_WriteText(
        file,
        "sequence,tick_ms,EC,RES,TDS,SAL\r\n");
    StorageLastFatFsResult = (uint8_t)result;
    if (result == FR_OK)
    {
      result = f_sync(file);
      StorageLastFatFsResult = (uint8_t)result;
    }
  }
  if (result != FR_OK)
  {
    (void)f_close(file);
  }
  return result;
}

void StorageHandler_Thread(void *argument)
{
  SEC_DataSnapshotTypeDef snapshot;
  FIL file;
  FRESULT result;
  FRESULT close_result;
  char values[SEC_QUERY_COUNT][12];
  char line[128];
  uint32_t sequence;
  uint8_t file_open;

  (void)argument;
  sequence = 0U;
  file_open = 0U;

  for (;;)
  {
    /* Keep FatFs inactive while TCP is online. The task remains blocked so
       there is no repeated task allocation/deallocation at link changes. */
    while (Storage_NetworkIsOnline() != 0U)
    {
      StorageState = STORAGE_STATE_IDLE_ONLINE;
      osDelay(STORAGE_ONLINE_POLL_MS);
    }

    /* Ignore short transitions during boot or a TCP reconnect attempt. */
    StorageState = STORAGE_STATE_NOT_READY;
    osDelay(STORAGE_OFFLINE_CONFIRM_MS);
    if (Storage_NetworkIsOnline() != 0U)
    {
      continue;
    }

    file_open = 0U;
    result = Storage_OpenLog(&file);
    if (result == FR_OK)
    {
      file_open = 1U;
      StorageState = STORAGE_STATE_MOUNTED;
    }

    while ((result == FR_OK) &&
           (Storage_NetworkIsOnline() == 0U))
    {
      SEC_GetSnapshot(&snapshot);
      if (Storage_AllValuesAreValid(&snapshot) != 0U)
      {
        SEC_FormatValue(snapshot.values[SEC_QUERY_EC],
                        values[SEC_QUERY_EC]);
        SEC_FormatValue(snapshot.values[SEC_QUERY_RES],
                        values[SEC_QUERY_RES]);
        SEC_FormatValue(snapshot.values[SEC_QUERY_TDS],
                        values[SEC_QUERY_TDS]);
        SEC_FormatValue(snapshot.values[SEC_QUERY_SAL],
                        values[SEC_QUERY_SAL]);

        ++sequence;
        (void)snprintf(line,
                       sizeof(line),
                       "%lu,%lu,%s,%s,%s,%s\r\n",
                       (unsigned long)sequence,
                       (unsigned long)HAL_GetTick(),
                       values[SEC_QUERY_EC],
                       values[SEC_QUERY_RES],
                       values[SEC_QUERY_TDS],
                       values[SEC_QUERY_SAL]);

        StorageState = STORAGE_STATE_WRITING;
        result = Storage_WriteText(&file, line);
        StorageLastFatFsResult = (uint8_t)result;
        if (result == FR_OK)
        {
          result = f_sync(&file);
          StorageLastFatFsResult = (uint8_t)result;
        }
        if (result == FR_OK)
        {
          ++StorageWriteCount;
          StorageState = STORAGE_STATE_MOUNTED;
        }
      }
      osDelay(STORAGE_WRITE_PERIOD_MS);
    }

    /* Network recovery or an SD error both end the current logging session. */
    if (file_open != 0U)
    {
      close_result = f_sync(&file);
      if ((result == FR_OK) && (close_result != FR_OK))
      {
        result = close_result;
      }
      close_result = f_close(&file);
      if ((result == FR_OK) && (close_result != FR_OK))
      {
        result = close_result;
      }
      file_open = 0U;
    }
    (void)f_mount(NULL, USERPath, 0U);
    StorageLastFatFsResult = (uint8_t)result;
    StorageLastDiskStatus = disk_status(0U);

    if (result != FR_OK)
    {
      StorageState = STORAGE_STATE_ERROR;
      osDelay(STORAGE_RETRY_PERIOD_MS);
    }
    else
    {
      StorageState = STORAGE_STATE_IDLE_ONLINE;
    }
  }
}
