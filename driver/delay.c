#include "delay.h"

static uint32_t fac_us = 0;
static uint16_t fac_ms = 0;

void delay_init(void)
{
    // ?? SysTick ?? HCLK/8 ????? (72MHz / 8 = 9MHz)
    SysTick_CLKSourceConfig(SysTick_CLKSource_HCLK_Div8);
    fac_us = 72 / 8;
    fac_ms = (uint16_t)fac_us * 1000;
    
    // ?? SysTick ???
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk;
}

void delay_us(uint32_t nus)
{
    uint32_t temp;
    SysTick->LOAD = nus * fac_us; // ????
    SysTick->VAL = 0x00;          // ?????
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk; // ????
    do
    {
        temp = SysTick->CTRL;
    } while ((temp & 0x01) && !(temp & (1 << 16))); // ??????
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk; // ?????
    SysTick->VAL = 0x00;                       // ?????
}

void delay_ms(uint16_t nms)
{
    uint32_t temp;
    SysTick->LOAD = (uint32_t)nms * fac_ms; // ???? (ms)
    SysTick->VAL = 0x00;                    // ?????
    SysTick->CTRL |= SysTick_CTRL_ENABLE_Msk; // ????
    do
    {
        temp = SysTick->CTRL;
    } while ((temp & 0x01) && !(temp & (1 << 16))); // ??????
    SysTick->CTRL &= ~SysTick_CTRL_ENABLE_Msk; // ?????
    SysTick->VAL = 0x00;                       // ?????
}
