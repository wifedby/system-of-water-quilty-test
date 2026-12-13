#ifndef SEC_HANDLER_H
#define SEC_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Initializes the SEC sensor instance before the scheduler starts. */
void SecHandler_Init(void);

void SecHandler_Thread(void *argument);
void SecHandler_OnUartRxComplete(void);
void SecHandler_OnUartError(void);

#ifdef __cplusplus
}
#endif

#endif /* SENSOR_HANDLER_H */
