#ifndef __USART_H
#define __USART_H

#include "stm32f10x.h"
#include <stdio.h> // ????,?? printf ???

// ????:??? USART1
void usart1_init(uint32_t baudrate);
void usart_send_string(char* str);
#endif
