#ifndef FOUR_G_HANDLER_H
#define FOUR_G_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

/* Sends SEC sensor JSON records to the 4G module through USART3. */
void FourGHandler_Thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* FOUR_G_HANDLER_H */
