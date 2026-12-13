#ifndef STORAGE_HANDLER_H
#define STORAGE_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

typedef enum
{
  STORAGE_STATE_NOT_READY = 0,
  STORAGE_STATE_IDLE_ONLINE,
  STORAGE_STATE_MOUNTED,
  STORAGE_STATE_WRITING,
  STORAGE_STATE_ERROR
} StorageStateTypeDef;

extern volatile StorageStateTypeDef StorageState;
extern volatile uint8_t StorageLastFatFsResult;
extern volatile uint8_t StorageLastDiskStatus;
extern volatile uint32_t StorageWriteCount;

void StorageHandler_Thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* STORAGE_HANDLER_H */
