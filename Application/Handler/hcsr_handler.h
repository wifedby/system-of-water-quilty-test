#ifndef HCSR_HANDLER_H
#define HCSR_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Adjust these two values to the actual tank geometry. The gap is deliberate:
   it prevents relay chatter when the level is near one threshold. */
#define HCSR_RELAY_CONTROL_ENABLE  1U
#define HCSR_RELAY_LOW_LEVEL_CM    (20.0f)
#define HCSR_RELAY_HIGH_LEVEL_CM   (80.0f)

void HCSRHandler_Init(void);
void HCSRHandler_Thread(void *argument);
void HCSRHandler_OnUartRxComplete(void);
void HCSRHandler_OnUartError(void);

#ifdef __cplusplus
}
#endif

#endif /* HCSR_HANDLER_H */
