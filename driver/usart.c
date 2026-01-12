#include "usart.h"

// ????:??? USART1 (PA9=TX, PA10=RX)
void usart1_init(uint32_t baudrate)
{
    GPIO_InitTypeDef GPIO_InitStructure;
    USART_InitTypeDef USART_InitStructure;

    // 1. ?? GPIOA ? USART1 ???
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_USART1, ENABLE);

    // 2. ?? PA9 (USART1_TX) ???????
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_9;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 3. ?? PA10 (USART1_RX) ?????
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_10;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // 4. ?? USART1 ?????
    USART_InitStructure.USART_BaudRate = baudrate; // ?????
    USART_InitStructure.USART_WordLength = USART_WordLength_8b; // 8???
    USART_InitStructure.USART_StopBits = USART_StopBits_1; // 1????
    USART_InitStructure.USART_Parity = USART_Parity_No; // ???
    USART_InitStructure.USART_HardwareFlowControl = USART_HardwareFlowControl_None; // ?????
    USART_InitStructure.USART_Mode = USART_Mode_Rx | USART_Mode_Tx; // ????
    USART_Init(USART1, &USART_InitStructure);

    // 5. ?? USART1
    USART_Cmd(USART1, ENABLE);
}

// ?? printf ??????!
// Keil MDK ?,printf ????? fputc ?????????
int fputc(int ch, FILE *f)
{
    // ??? ch ??? USART1
    USART_SendData(USART1, (uint8_t)ch);

    // ?????? (???????????)
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);

    return ch;
}
// ?? usart.c ??,?????????????

// ???????
void usart_send_string(char* str)
{
    while (*str) // ??????????? '\0' ?
    {
        // ??????
        USART_SendData(USART1, *str);
        // ??????
        while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET);
        // ?????????
        str++;
    }
}
