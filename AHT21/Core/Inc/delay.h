#ifndef __DELAY_H__
#define __DELAY_H__

#include "stm32f4xx_hal.h"

void dwt_delay_init(void);
void delay_us(uint32_t us);
void delay_ms(uint32_t ms);



#endif

