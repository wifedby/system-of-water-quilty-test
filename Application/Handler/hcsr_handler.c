#include "hcsr_handler.h"

#include "cmsis_os.h"
#include "hcsr_port.h"
#include "hcsr_sensor.h"

static uint8_t hcsr_drain_relay_on;
static uint8_t hcsr_fill_relay_on;

static void HCSRHandler_ApplyRelayPolicy(void)
{
  HCSR_DataSnapshotTypeDef snapshot;

#if HCSR_RELAY_CONTROL_ENABLE
  HCSR_GetSnapshot(&snapshot);

  if (snapshot.status != HCSR_STATUS_VALID)
  {
    /* A stale or invalid level must never keep an actuator running. */
    if ((hcsr_drain_relay_on != 0U) || (hcsr_fill_relay_on != 0U))
    {
      HCSR_PortRelaysOff();
      hcsr_drain_relay_on = 0U;
      hcsr_fill_relay_on = 0U;
    }
    return;
  }

  if (snapshot.level_cm >= HCSR_RELAY_HIGH_LEVEL_CM)
  {
    /* Break-before-make: never energize drain and fill together. */
    if (hcsr_fill_relay_on != 0U)
    {
      HCSR_PortSetFillRelay(0U);
      hcsr_fill_relay_on = 0U;
    }
    if (hcsr_drain_relay_on == 0U)
    {
      HCSR_PortSetDrainRelay(1U);
      hcsr_drain_relay_on = 1U;
    }
  }
  else if (snapshot.level_cm <= HCSR_RELAY_LOW_LEVEL_CM)
  {
    /* Break-before-make: never energize drain and fill together. */
    if (hcsr_drain_relay_on != 0U)
    {
      HCSR_PortSetDrainRelay(0U);
      hcsr_drain_relay_on = 0U;
    }
    if (hcsr_fill_relay_on == 0U)
    {
      HCSR_PortSetFillRelay(1U);
      hcsr_fill_relay_on = 1U;
    }
  }
#else
  HCSR_PortRelaysOff();
#endif
}

void HCSRHandler_Init(void)
{
  hcsr_drain_relay_on = 0U;
  hcsr_fill_relay_on = 0U;
  HCSR_Init();
  HCSR_PortRelaysOff();
}

void HCSRHandler_Thread(void *argument)
{
  (void)argument;

  for (;;)
  {
    HCSR_Process();
    HCSRHandler_ApplyRelayPolicy();
    osDelay(5U);
  }
}

void HCSRHandler_OnUartRxComplete(void)
{
  HCSR_OnUartRxComplete();
}

void HCSRHandler_OnUartError(void)
{
  HCSR_OnUartError();
}
