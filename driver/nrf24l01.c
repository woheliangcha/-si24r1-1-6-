#include "nrf24l01.h"
#include "stm32f10x_spi.h"
#include "stm32f10x_gpio.h"
#include "delay.h"

// ??????? SPI ??
extern SPI_TypeDef* NRF_SPI; 

// ?????
#define CE_LOW()   GPIO_ResetBits(NRF_CE_PORT, NRF_CE_PIN)
#define CE_HIGH()  GPIO_SetBits(NRF_CE_PORT, NRF_CE_PIN)
#define CSN_LOW()  GPIO_ResetBits(NRF_CSN_PORT, NRF_CSN_PIN)
#define CSN_HIGH() GPIO_SetBits(NRF_CSN_PORT, NRF_CSN_PIN)
// ================= ???? =================
// 1. ESP32 ????? (STM32 ?????)
// ???? ESP32 ???????????!
const uint8_t ADDR_ESP32[5] = {0xA5, 0xA5, 0xA5, 0xA5, 0xA5}; 

// 2. ??????? (STM32 ???????)
// ?????,??? Pipe0 ?????,????????????
const uint8_t ADDR_NODES[5] = {0x34, 0x43, 0x10, 0x10, 0x01};

// ================= ?? SPI ?? (????) =================
uint8_t nrf24l01_spi_transfer(uint8_t data) {
    while (SPI_I2S_GetFlagStatus(NRF_SPI, SPI_I2S_FLAG_TXE) == RESET);
    SPI_I2S_SendData(NRF_SPI, data);
    while (SPI_I2S_GetFlagStatus(NRF_SPI, SPI_I2S_FLAG_RXNE) == RESET);
    return SPI_I2S_ReceiveData(NRF_SPI);
}

void nrf24l01_write_reg(uint8_t reg, uint8_t value) {
    CSN_LOW();
    nrf24l01_spi_transfer(W_REGISTER | (reg & 0x1F));
    nrf24l01_spi_transfer(value);
    CSN_HIGH();
}

uint8_t nrf24l01_read_reg(uint8_t reg) {
    uint8_t value;
    CSN_LOW();
    nrf24l01_spi_transfer(R_REGISTER | (reg & 0x1F));
    value = nrf24l01_spi_transfer(0xFF);
    CSN_HIGH();
    return value;
}

void nrf24l01_write_buf(uint8_t reg, uint8_t *pBuf, uint8_t len) {
    CSN_LOW();
    nrf24l01_spi_transfer(W_REGISTER | reg);
    for (uint8_t i = 0; i < len; i++) {
        nrf24l01_spi_transfer(pBuf[i]);
    }
    CSN_HIGH();
}

void nrf24l01_read_buf(uint8_t reg, uint8_t *pBuf, uint8_t len) {
    CSN_LOW();
    nrf24l01_spi_transfer(R_REGISTER | reg);
    for (uint8_t i = 0; i < len; i++) {
        pBuf[i] = nrf24l01_spi_transfer(0xFF);
    }
    CSN_HIGH();
}

void nrf24l01_write_payload(uint8_t *data, uint8_t len) {
    CSN_LOW();
    nrf24l01_spi_transfer(W_TX_PAYLOAD);
    for (uint8_t i = 0; i < len; i++) {
        nrf24l01_spi_transfer(data[i]);
    }
    CSN_HIGH();
}

void nrf24l01_read_payload(uint8_t *data, uint8_t len) {
    CSN_LOW();
    nrf24l01_spi_transfer(R_RX_PAYLOAD);
    for (uint8_t i = 0; i < len; i++) {
        data[i] = nrf24l01_spi_transfer(0xFF);
    }
    CSN_HIGH();
}

// ================= ?? GPIO ??? =================
void nrf24l01_init(void) {
    GPIO_InitTypeDef GPIO_InitStructure;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA, ENABLE);

    // CE Pin
    GPIO_InitStructure.GPIO_Pin = NRF_CE_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(NRF_CE_PORT, &GPIO_InitStructure);

    // CSN Pin
    GPIO_InitStructure.GPIO_Pin = NRF_CSN_PIN;
    GPIO_Init(NRF_CSN_PORT, &GPIO_InitStructure);

    // IRQ Pin
    GPIO_InitStructure.GPIO_Pin = NRF_IRQ_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU;
    GPIO_Init(NRF_IRQ_PORT, &GPIO_InitStructure);

    CE_LOW();
    CSN_HIGH();
}

// ================= ??????? =================

// ????? (???????)
uint8_t nrf24l01_send_packet(uint8_t *data, uint8_t len) {
    uint8_t status;
    
    CE_LOW();
    // ???????
    nrf24l01_write_reg(CONFIG, 0x0E); // PTX, PWR_UP, CRC
    nrf24l01_write_payload(data, len);
    CE_HIGH();
    
    // Si24R1 ???? > 10us
    delay_us(15); 
    CE_LOW();

    // ?????????
    uint16_t timeout = 0;
    while (GPIO_ReadInputDataBit(NRF_IRQ_PORT, NRF_IRQ_PIN) != 0) {
        delay_us(10);
        if(timeout++ > 500) break; // 5ms ??
    }

    status = nrf24l01_read_reg(STATUS);
    
    // ??????
    nrf24l01_write_reg(STATUS, status);

    if (status & (1 << 5)) { // TX_DS: ???? (??ACK)
        return 1;
    }
    
    if (status & (1 << 4)) { // MAX_RT: ????????
        nrf24l01_spi_transfer(FLUSH_TX); // ??:?????TX FIFO
        return 0;
    }

    return 0; // ????
}

// ?????
uint8_t nrf24l01_receive_packet(uint8_t *data) {
    uint8_t status = nrf24l01_read_reg(STATUS);

    if (status & (1 << 6)) { // RX_DR: ????
        // ????
        nrf24l01_read_payload(data, 32);
        
        // ??????
        nrf24l01_write_reg(STATUS, (1<<6)); 
        
        return 1;
    }
    return 0;
}

// ================= ????:1?????? =================

// ????????? (Pipe 1 ??)
const uint8_t COMM_ADDR[5] = {0x11, 0x22, 0x33, 0x44, 0x01};

/**
 * @brief ???????
 * @param node_id: ??ID (1-6),???????,?????
 */
void nrf24l01_terminal_init(uint8_t node_id) {
    CE_LOW();
    
    // 1. ??????
    nrf24l01_write_buf(TX_ADDR, (uint8_t*)COMM_ADDR, 5);
    
    // 2. ??:?? Pipe0 ????? TX ???? (???? ACK)
    nrf24l01_write_buf(RX_ADDR_P0, (uint8_t*)COMM_ADDR, 5);

    // 3. ?????
    nrf24l01_write_reg(EN_AA, 0x01);       // ?? Pipe0 ????
    nrf24l01_write_reg(EN_RXADDR, 0x01);   // ?? Pipe0
    nrf24l01_write_reg(SETUP_RETR, 0x00);  // 500us??, 10?
    nrf24l01_write_reg(RF_CH, 76);
    nrf24l01_write_reg(SETUP_AW, 0x03); // ????5????	// ?????? 76 ?? (0x4C)
    nrf24l01_write_reg(RF_SETUP, 0x0F);    // 2Mbps, 0dBm
    nrf24l01_write_reg(RX_PW_P0, 32);      // ?? 32 ??

    // 4. ????
    nrf24l01_write_reg(STATUS, 0x70);
    nrf24l01_spi_transfer(FLUSH_TX);
    nrf24l01_spi_transfer(FLUSH_RX);
    
    // 5. ?? Standby ?? (????)
    nrf24l01_write_reg(CONFIG, 0x0E);      // PTX, PWR_UP, CRC
    
    // 6. ??????? (ID??????)
    delay_ms(100 + (node_id * 50));
}

/**
 * @brief ???????
 * ???????????
 */
// ??????? (Pipe 1)


// ?????????? (??????? COMM_ADDR ????)
 uint8_t RX_NODE_ADDR[5] = {0x11, 0x22, 0x33, 0x44, 0x01};

void nrf24l01_concentrator_init(void) {
    // ... GPIO ??????? ...
    GPIO_InitTypeDef GPIO_InitStructure;
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOB, ENABLE);
    GPIO_InitStructure.GPIO_Pin = NRF_CE_PIN;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(NRF_CE_PORT, &GPIO_InitStructure);
    GPIO_InitStructure.GPIO_Pin = NRF_CSN_PIN;
    GPIO_Init(NRF_CSN_PORT, &GPIO_InitStructure);

    CE_LOW();
    CSN_HIGH();
    delay_ms(10);

    // --- ?? NRF ---
    nrf24l01_write_reg(EN_RXADDR, 0x01);   // ??????? Pipe 0 (????)
    nrf24l01_write_reg(EN_AA, 0x01);       // ?? Auto-ACK
    nrf24l01_write_reg(SETUP_AW, 0x03);    // 5????
    
    // ??????????!(?? 1?6 ????)
    nrf24l01_write_reg(SETUP_RETR, 0x00); 
    
    nrf24l01_write_reg(RF_CH, 0x4C);       // Channel 76
    nrf24l01_write_reg(RF_SETUP, 0x0F);    // 2Mbps
    nrf24l01_write_reg(RX_PW_P0, 32);      // Pipe0 ???? 32

    // --- ???? ---
    // ???????????? Pipe 0
    nrf24l01_write_buf(RX_ADDR_P0, (uint8_t*)RX_NODE_ADDR, 5);
    
    // TX_ADDR ??????,???????
    nrf24l01_write_buf(TX_ADDR, (uint8_t*)RX_NODE_ADDR, 5);

    // --- ?? ---
    nrf24l01_write_reg(CONFIG, 0x0F); // PRX, CRC, PWR_UP
    
    nrf24l01_write_reg(STATUS, 0x70);
    nrf24l01_spi_transfer(FLUSH_TX);
    nrf24l01_spi_transfer(FLUSH_RX);

    CE_HIGH(); // ?? CE ????
}
// ============================================================
// ????:NRF_Forward_To_ESP32
// ????:?????????? ESP32,?????????????
// ????:data_buffer - ??????32????
// ============================================================
// ESP32 ??

