#ifndef AHT21_HANDLER_H
#define AHT21_HANDLER_H

#ifdef __cplusplus
extern "C" {
#endif

void AHT21Handler_Init(void);
void AHT21Handler_Thread(void *argument);

#ifdef __cplusplus
}
#endif

#endif /* AHT21_HANDLER_H */
