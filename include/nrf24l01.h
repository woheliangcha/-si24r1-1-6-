#ifndef __NRF24L01_H
#define __NRF24L01_H

#include "stm32f10x.h"

// ================= ?????? (????????) =================
#define NRF_CE_PIN     GPIO_Pin_2
#define NRF_CE_PORT    GPIOA
#define NRF_CSN_PIN    GPIO_Pin_4
#define NRF_CSN_PORT   GPIOA
#define NRF_IRQ_PIN    GPIO_Pin_1
#define NRF_IRQ_PORT   GPIOA

// ================= ????? (????) =================
#define CONFIG       0x00
#define EN_AA        0x01
#define EN_RXADDR    0x02
#define SETUP_AW     0x03
#define SETUP_RETR   0x04
#define RF_CH        0x05
#define RF_SETUP     0x06
#define STATUS       0x07
#define OBSERVE_TX   0x08
#define CD           0x09
#define RX_ADDR_P0   0x0A
#define RX_ADDR_P1   0x0B
#define RX_ADDR_P2   0x0C
#define RX_ADDR_P3   0x0D
#define RX_ADDR_P4   0x0E
#define RX_ADDR_P5   0x0F
#define TX_ADDR      0x10
#define RX_PW_P0     0x11
#define RX_PW_P1     0x12
#define RX_PW_P2     0x13
#define RX_PW_P3     0x14
#define RX_PW_P4     0x15
#define RX_PW_P5     0x16
#define FIFO_STATUS  0x17

// ??
#define R_REGISTER    0x00
#define W_REGISTER    0x20
#define R_RX_PAYLOAD  0x61
#define W_TX_PAYLOAD  0xA0
#define FLUSH_TX      0xE1
#define FLUSH_RX      0xE2
#define NOP           0xFF

// ================= ???? =================
void nrf24l01_init(void);
uint8_t nrf24l01_send_packet(uint8_t *data, uint8_t len);
uint8_t nrf24l01_receive_packet(uint8_t *data);
void NRF_Forward_To_ESP32(uint8_t *data_buffer);
// ???????
void nrf24l01_terminal_init(uint8_t node_id); // ???????
void nrf24l01_concentrator_init(void);        // ???????

// ????
void nrf24l01_write_reg(uint8_t reg, uint8_t value);
uint8_t nrf24l01_read_reg(uint8_t reg);
uint8_t nrf24l01_spi_transfer(uint8_t data);
void nrf24l01_write_buf(uint8_t reg, uint8_t *pBuf, uint8_t len);
void nrf24l01_read_payload(uint8_t *rx_buf, uint8_t len);
#endif
