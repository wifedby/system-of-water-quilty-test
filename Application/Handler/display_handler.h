#ifndef DISPLAY_HANDLER_H
#define DISPLAY_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Initializes the display device and draws the application's static layout. */
void DisplayHandler_Init(void);

/* Reports an RTOS object-creation failure before the scheduler starts. */
void DisplayHandler_ShowTaskCreationError(void);

void DisplayHandler_Thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* DISPLAY_HANDLER_H */
