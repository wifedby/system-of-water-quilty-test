#ifndef APP_FREERTOS_H
#define APP_FREERTOS_H

#include "cmsis_os.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Creates application tasks that do not depend on the network stack. */
void AppRtos_CreateTasks(osThreadId_t bootstrap_task_handle);

/* Creates network tasks after CubeMX has initialized LwIP, then supervises. */
void AppRtos_DefaultTask(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* APP_FREERTOS_H */
