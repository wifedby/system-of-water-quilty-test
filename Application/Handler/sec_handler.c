#include "sec_handler.h"

#include "cmsis_os.h"
#include "sec_sensor.h"

void SecHandler_Init(void)
{
  SEC_Init();
}

void SecHandler_Thread(void *argument)
{
  (void)argument;

  for (;;)
  {
    SEC_Process();
    osDelay(5U);
  }
}

void SecHandler_OnUartRxComplete(void)
{
  SEC_OnUartRxComplete();
}

void SecHandler_OnUartError(void)
{
  SEC_OnUartError();
}
