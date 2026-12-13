#include "aht21_handler.h"

#include "aht21_sensor.h"
#include "cmsis_os.h"

void AHT21Handler_Init(void)
{
  (void)AHT21_Init();
}

void AHT21Handler_Thread(void *argument)
{
  AHT21_StatusTypeDef status;

  (void)argument;

  for (;;)
  {
    status = AHT21_StartMeasurement();
    if (status == AHT21_STATUS_NONE)
    {
      osDelay(100U);
      (void)AHT21_ReadMeasurement();
      osDelay(900U);
    }
    else
    {
      /* Recover automatically if the device was absent during startup. */
      (void)AHT21_Init();
      osDelay(1000U);
    }
  }
}
