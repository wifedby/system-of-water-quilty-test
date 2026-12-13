#include "delay.h"




void dwt_delay_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;     // ʹŜ DWT ģࠩ
    DWT->CYCCNT = 0;                                     // ȥ£݆˽Ƿ
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;                 // ʹŜ cycle counter
}
void delay_us(uint32_t us)
{
    uint32_t start = DWT->CYCCNT;
    uint32_t ticks = us * (SystemCoreClock / 1000000);

    while ((DWT->CYCCNT - start) < ticks);
}

void delay_ms(uint32_t ms)
{
    while (ms--)
    {
        delay_us(1000);
    }
}

