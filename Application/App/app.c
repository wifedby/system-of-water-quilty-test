#include "app.h"

#include "aht21_handler.h"
#include "display_handler.h"
#include "hcsr_handler.h"
#include "sec_handler.h"

void App_Init(void)
{
  DisplayHandler_Init();
  SecHandler_Init();
  HCSRHandler_Init();
  AHT21Handler_Init();
}
