#include "timer.h"

// ??? TIM2 ? 2ms (500Hz) ??

void TIM2_Init(u8 node_id) {
    TIM_TimeBaseInitTypeDef  TIM_TimeBaseStructure;
    NVIC_InitTypeDef NVIC_InitStructure;

    RCC_APB1PeriphClockCmd(RCC_APB1Periph_TIM2, ENABLE);

    // ????? 35 (2MHz, 0.5us)
    TIM_TimeBaseStructure.TIM_Prescaler = 35; 
    
    // === ?????:??????????? ===
    // ?? 19000,??ID?? 400 (200us) ???
    // Node 1 = 19400 (9.7ms)
    // Node 6 = 21400 (10.7ms)
    // ?????????????,??????!
    TIM_TimeBaseStructure.TIM_Period = 19000 + (node_id * 400); 
    
    TIM_TimeBaseStructure.TIM_ClockDivision = TIM_CKD_DIV1; 
    TIM_TimeBaseStructure.TIM_CounterMode = TIM_CounterMode_Up; 
    TIM_TimeBaseInit(TIM2, &TIM_TimeBaseStructure);
 
    TIM_ClearFlag(TIM2, TIM_FLAG_Update);
    TIM_ITConfig(TIM2, TIM_IT_Update, ENABLE);
 
    NVIC_InitStructure.NVIC_IRQChannel = TIM2_IRQn; 
    NVIC_InitStructure.NVIC_IRQChannelPreemptionPriority = 0; 
    NVIC_InitStructure.NVIC_IRQChannelSubPriority = 1; 
    NVIC_InitStructure.NVIC_IRQChannelCmd = ENABLE; 
    NVIC_Init(&NVIC_InitStructure);
 
    TIM_Cmd(TIM2, ENABLE); 
}
