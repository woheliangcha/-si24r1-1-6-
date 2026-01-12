#include "stm32f10x.h"
#include "nrf24l01.h"
#include "protocol.h"  // ?????
#include "delay.h"
#include "usart.h"
#include "timer.h"
#include <stdio.h>
#include <string.h>
#include <math.h>    // ? core_cm4.h
// ================= [??] ?????? =================
// ? #define MAX_NODES 6 ????????:

#define MAX_NODES 6
volatile uint32_t g_tx_busy_cycles = 0; 
volatile uint32_t g_tx_total_pkts = 0;   // ????????
volatile uint32_t g_tx_max_rt_cnt = 0;   // ??????(MAX_RT)???
volatile uint32_t g_tx_retry_sum  = 0;   // ???????????? (?????)

// === ????Rx ???? ===
volatile uint32_t g_rx_fifo_full_cnt = 0; // ?? RX FIFO ????

// ???? CPU ?? (72MHz)
#define CPU_FREQ_MHZ  72.0f
// ?????
typedef struct {
    uint32_t last_seq;       // ????
    uint32_t total_recv;     // ????
    uint32_t total_lost;     // ????
    uint32_t pps_counter;    // PPS??
    uint8_t  first_pkt;      // ???????
} NodeStats_t;

// ?????? (??????0)
static NodeStats_t g_stats[MAX_NODES + 1]; 

/**
 * @brief ?????????,??????
 * @param rx_data: ????32??????
 */
void Stats_Update(uint8_t *rx_data) {
    volatile HighSpeedPacket_t *pPkt = (HighSpeedPacket_t*)rx_data;
    uint8_t id = pPkt->node_id;
    uint32_t seq = pPkt->seq_num;

    // ????ID
    if (id < 1 || id > MAX_NODES) return;

    NodeStats_t *p = &g_stats[id];
    
    // 1. ??
    p->total_recv++;
    p->pps_counter++;

    // 2. ???????
    if (p->first_pkt == 0) {
        p->first_pkt = 1;
        p->last_seq = seq;
        return;
    }

    // 3. ???? (?????????)
    if (seq > p->last_seq) {
        uint32_t diff = seq - p->last_seq;
        if (diff > 1) {
            p->total_lost += (diff - 1);
        }
    } else if (seq < p->last_seq) {
        // ????,???????,????,????
        p->last_seq = seq; 
        return; 
    }

    // 4. ????
    p->last_seq = seq;
}

/**
 * @brief ???????? (????????)
 */
void Stats_Print_Loop(void) {
    static uint32_t print_timer = 0;
    print_timer++;

    // ? 1? ???? (????????,200000???1?)
    if (print_timer > 200000) { 
        print_timer = 0;
        
        printf("\r\n| Node | PPS | Loss | Total Recv | Loss Rate |\r\n");
        printf("|------|-----|------|------------|-----------|\r\n");

        for (int i = 1; i <= MAX_NODES; i++) {
            // ??????? (??????)
            if (g_stats[i].total_recv > 0) {
                float rate = 0.0f;
                uint32_t total_expected = g_stats[i].total_recv + g_stats[i].total_lost;
                
                if (total_expected > 0) {
                    rate = (float)g_stats[i].total_lost / total_expected * 100.0f;
                }

                printf("|  %02d  | %3d | %4d | %10d | %6.2f%%   |\r\n", 
                       i, 
                       g_stats[i].pps_counter, 
                       g_stats[i].total_lost, 
                       g_stats[i].total_recv, 
                       rate);
                
                // ?? PPS,???????
                g_stats[i].pps_counter = 0;
            }
        }
        // ?? LED ??????
        if (GPIO_ReadOutputDataBit(GPIOC, GPIO_Pin_13))
            GPIO_ResetBits(GPIOC, GPIO_Pin_13);
        else
            GPIO_SetBits(GPIOC, GPIO_Pin_13);
    }
}
// ================= [??] ?????? =================
#define PI 3.1415926f

// ================= ????? =================
#define ROLE_TERMINAL      1
#define ROLE_CONCENTRATOR  2

// !!!?????????????!!!
#define DEVICE_ROLE       ROLE_CONCENTRATOR

// ?????,?????? ID (1 ~ 6)
#define MY_NODE_ID     1
volatile uint8_t reg_RF_CH    = 0;  // ?? (????)
volatile uint8_t reg_RF_SETUP = 0;  // ?? & ?? (?? 1M/2M)
volatile uint8_t reg_SETUP_AW = 0;  // ???? (3/4/5??)
volatile uint8_t reg_CONFIG   = 0;  // CRC?? & ?
volatile uint8_t reg_RX_PW_P0 = 0;  // ????? (Payload)
volatile uint8_t reg_EN_AA    = 0;  // ???? (Auto-ACK)
volatile uint8_t reg_STATUS   = 0;  // ?? (TX_DS / MAX_RT)
volatile uint8_t reg_SETUO_RETR = 0;
// ???????? (????? main ??)
volatile uint8_t debug_config = 0;
volatile uint8_t debug_status = 0;
volatile uint8_t debug_fifo   = 0;
volatile uint32_t trap_cnt = 0;
typedef struct {
    HighSpeedPacket_t buffer[2];    // A/B ?????
    volatile uint8_t sample_idx;    // ??Buffer??????? (0 ~ 11)
    volatile uint8_t write_idx;     // ???????? Buffer ?? (0 ? 1)
    volatile uint8_t ready_idx;     // ?????????? Buffer ??
    volatile uint8_t has_data;      // ???:1????????
} PingPong_t;

volatile PingPong_t PP;  // ????????
uint16_t sim_counter = 0; // ??????????

// ================= ???? =================
SPI_TypeDef* NRF_SPI = SPI1; // ????,? nrf24l01.c ??
// === ?? DWT ??????? ===
#ifndef DWT_CTRL_CYCCNTENA_Msk
typedef struct
{
  __IO uint32_t CTRL;
  __IO uint32_t CYCCNT;
  __IO uint32_t CPICNT;
  __IO uint32_t EXCCNT;
  __IO uint32_t SLEEPCNT;
  __IO uint32_t LSUCNT;
  __IO uint32_t FOLDCNT;
  __IO uint32_t PCSR;
} DWT_Type;

#define DWT_BASE        (0xE0001000UL)
#define DWT             ((DWT_Type *) DWT_BASE)
#define DWT_CTRL_CYCCNTENA_Pos  0
#define DWT_CTRL_CYCCNTENA_Msk  (1UL << DWT_CTRL_CYCCNTENA_Pos)
#endif
const uint8_t ADDR_FOR_ESP32[5] = {0xA5, 0xA5, 0xA5, 0xA5, 0xA5};
const uint8_t RX_NODE_ADDR1[5] = {0x11, 0x22, 0x33, 0x44, 0x01};
void NRF_Forward_To_ESP32(uint8_t *data_buffer) 
{   
    // === ???????? (?? Tx Duty) ===
    uint32_t start_tick = DWT->CYCCNT;
    
    g_tx_total_pkts++; // ?????

    nrf24l01_spi_transfer(FLUSH_TX);
    uint8_t config_reg;
    
    GPIO_ResetBits(NRF_CE_PORT, NRF_CE_PIN); 
    
    // 1. ????
    nrf24l01_write_buf(TX_ADDR, (uint8_t*)ADDR_FOR_ESP32, 5);
    nrf24l01_write_buf(RX_ADDR_P0, (uint8_t*)ADDR_FOR_ESP32, 5); 
    
    // 2. ????
    nrf24l01_write_buf(W_TX_PAYLOAD, data_buffer, 32);
    
    // 3. ?????? (????!)
    // ???? 0x00 (???),???????????
    // ?? 0x15: ?????? 500us (?4?=1),???? 5 ? (?4?=5)
    // ?? ESP32 ? ACK ?,????????,?? 0x25 (750us)
    nrf24l01_write_reg(SETUP_RETR, 0x15); 
    
    // 4. ? TX ??
    config_reg = nrf24l01_read_reg(CONFIG);
    config_reg &= 0xFE; 
    nrf24l01_write_reg(CONFIG, config_reg);
    
    // 5. ????
    GPIO_SetBits(NRF_CE_PORT, NRF_CE_PIN);   
    delay_us(20);                            
    GPIO_ResetBits(NRF_CE_PORT, NRF_CE_PIN); 
    
    // 6. ???? (??: ???? TX_DS ? MAX_RT)
    // Bit 5 = TX_DS (??), Bit 4 = MAX_RT (??)
    uint8_t status = 0;
    uint16_t timeout = 1000; // ??????,???????
    
    do {
        status = nrf24l01_read_reg(STATUS);
        delay_us(5);
        timeout--;
    } while( !(status & 0x30) && timeout > 0 ); // ?? Bit 5 ? Bit 4 ??
    
    // === ?????????? ===
    
    // ??????? (OBSERVE_TX),?4?? ARC_CNT (????)
    uint8_t observe = nrf24l01_read_reg(OBSERVE_TX);
    uint8_t retries = observe & 0x0F;
    
    if (status & 0x10) { 
        // -> ??? MAX_RT (????????????)
        g_tx_max_rt_cnt++;      // ????
        g_tx_retry_sum += 5;    // ????,?????5? (?? SETUP_RETR ???)
        
        // ?? MAX_RT ??
        nrf24l01_write_reg(STATUS, 0x10);
        // ?? Flush TX,????????
        nrf24l01_spi_transfer(FLUSH_TX);
    } 
    else if (status & 0x20) {
        // -> ??? TX_DS (????)
        g_tx_retry_sum += retries; // ???????????
        
        // ?? TX_DS ??
        nrf24l01_write_reg(STATUS, 0x20);
    }
    else {
        // -> ??? (????)
        nrf24l01_spi_transfer(FLUSH_TX);
    }

    // ===============================================
    //               ??????
    // ===============================================
    
    nrf24l01_write_buf(RX_ADDR_P0, (uint8_t*)RX_NODE_ADDR1, 5);
    nrf24l01_write_reg(SETUP_RETR, 0x1A); // ??????????
    
    config_reg |= 0x01; 
    nrf24l01_write_reg(CONFIG, config_reg);
    GPIO_SetBits(NRF_CE_PORT, NRF_CE_PIN); 
    
    // === ??????????? (?? Tx Duty) ===
    uint32_t end_tick = DWT->CYCCNT;
    if (end_tick >= start_tick) {
        g_tx_busy_cycles += (end_tick - start_tick);
    } else {
        g_tx_busy_cycles += (0xFFFFFFFF - start_tick + end_tick);
    }
}
int main(void) {
    // 1. ????????
    SystemInit();
    delay_init();
    
    // 2. ????? (????????)
    // ????? usart.c ?? printf
    usart1_init(115200); 
    printf("\r\n=== System Start ===\r\n");
		CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk; // ?? TRACE
    DWT->CYCCNT = 0;                                  // ??
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;              // ?????

    // 3. ??? SPI1 ?? (????????)
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_SPI1 | RCC_APB2Periph_GPIOA | RCC_APB2Periph_GPIOC, ENABLE);
    
    // GPIO ?? (SCK=PA5, MISO=PA6, MOSI=PA7)
    GPIO_InitTypeDef GPIO_InitStructure;
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_5 | GPIO_Pin_7;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_AF_PP;
    GPIO_InitStructure.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_6;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_IPU; // MISO ????
    GPIO_Init(GPIOA, &GPIO_InitStructure);

    // LED ?? (PC13)
    GPIO_InitStructure.GPIO_Pin = GPIO_Pin_13;
    GPIO_InitStructure.GPIO_Mode = GPIO_Mode_Out_PP;
    GPIO_Init(GPIOC, &GPIO_InitStructure);

    // SPI ??
    SPI_InitTypeDef SPI_InitStructure;
    SPI_InitStructure.SPI_Direction = SPI_Direction_2Lines_FullDuplex;
    SPI_InitStructure.SPI_Mode = SPI_Mode_Master;
    SPI_InitStructure.SPI_DataSize = SPI_DataSize_8b;
    SPI_InitStructure.SPI_CPOL = SPI_CPOL_Low;
    SPI_InitStructure.SPI_CPHA = SPI_CPHA_1Edge;
    SPI_InitStructure.SPI_NSS = SPI_NSS_Soft;
    SPI_InitStructure.SPI_BaudRatePrescaler = SPI_BaudRatePrescaler_8; // 72M/8 = 9MHz (NRF max 10MHz)
    SPI_InitStructure.SPI_FirstBit = SPI_FirstBit_MSB;
    SPI_InitStructure.SPI_CRCPolynomial = 7;
    SPI_Init(SPI1, &SPI_InitStructure);
    SPI_Cmd(SPI1, ENABLE);

    // 4. ??? NRF ?? (GPIO)
    nrf24l01_init();
    
    // 5. ??????????
#if (DEVICE_ROLE == ROLE_TERMINAL)
    printf("Mode: High Speed Terminal (ID: %d)\r\n", MY_NODE_ID);
    
    // 1. NRF ???
    nrf24l01_terminal_init(MY_NODE_ID);
    
    // 2. ??????
    PP.write_idx = 0;
    PP.sample_idx = 0;
    PP.has_data = 0;
    
    // 3. ?? 500Hz ??? (??????!)
    TIM2_Init(MY_NODE_ID);
    
    // ????
    delay_ms(MY_NODE_ID * 200);

    while(1) {
        // --- ?????? ---
            reg_RF_CH    = nrf24l01_read_reg(0x05); // RF_CH
            reg_RF_SETUP = nrf24l01_read_reg(0x06); // RF_SETUP
            reg_SETUP_AW = nrf24l01_read_reg(0x03); // SETUP_AW
            reg_CONFIG   = nrf24l01_read_reg(0x00); // CONFIG
            reg_RX_PW_P0 = nrf24l01_read_reg(0x11); // RX_PW_P0
            reg_EN_AA    = nrf24l01_read_reg(0x01); // EN_AA
            reg_STATUS   = nrf24l01_read_reg(0x07); // STATUS
						reg_SETUO_RETR = nrf24l01_read_reg(0x04);
						debug_fifo=nrf24l01_read_reg(0x17);
        // ???????? Buffer
        if (PP.has_data == 1) {
            
            // ????? Buffer ???
            HighSpeedPacket_t *pSend = &PP.buffer[PP.ready_idx];
            
            // ?? (??? 1-2ms)
            uint8_t ret = nrf24l01_send_packet((uint8_t*)pSend, 32);
            nrf24l01_spi_transfer(0xE1);
            // ????
            if(ret == 1) {
                GPIO_ResetBits(GPIOC, GPIO_Pin_13); // ???
                // ?????,????????????? printf ??????
                // printf("S:%d OK\r\n", pSend->seq_num); 
            } else {
							nrf24l01_write_reg(0x07, 0x70); // ?? MAX_RT
                  // FLUSH_TX
                GPIO_SetBits(GPIOC, GPIO_Pin_13);   // ?
                // printf("S:%d Fail\r\n", pSend->seq_num);
            }
            
            // ?????,??????
            PP.has_data = 0;
        }
        
        // ?????????????????,????
    }

#elif (DEVICE_ROLE == ROLE_CONCENTRATOR)
    // ==========================================
    //            ?????? (???)
    // ==========================================
    printf("Role: CONCENTRATOR (Statistics Mode)\r\n");
    
    // ?????
    nrf24l01_concentrator_init();
    
    // --- ???????? ---
    typedef struct {
        uint32_t last_seq;      // ????Seq
        uint32_t recv_count;    // ???? (PPS)
        uint32_t loss_count;    // ????
    } NodeStats_t;

    // ???? Node ID 1~6
    static NodeStats_t stats[7]; 
    memset(stats, 0, sizeof(stats));

    uint8_t rx_data[32];
    uint8_t status, pipe_num;
    uint32_t loop_cnt = 0;

    printf("Cleaning NRF Status...\r\n");

    // 1. ?? CE
    GPIO_ResetBits(GPIOA, GPIO_Pin_4); 
    delay_ms(10); 

    // 2. ???? FIFO (??????OK?)
    for(int i=0; i<3; i++) {
        nrf24l01_write_reg(0x07, 0x70); // ????
        nrf24l01_spi_transfer(0xE1);    // FLUSH_TX
        nrf24l01_spi_transfer(0xE2);    // FLUSH_RX
        delay_ms(2);
    }
    
    // 3. ????
    uint8_t check_status = nrf24l01_read_reg(0x07);
    printf("Status after clean: 0x%02X\r\n", check_status);

    // 4. ?? CE, ????
    GPIO_SetBits(GPIOA, GPIO_Pin_4); 
    delay_ms(10); 

    while(1) {
        // ============================================================
        // ??? 1?Rx ???? (?????)
        // ============================================================
        // ??????,?? FIFO ????? (Bit 1 = RX_FULL)
        if (nrf24l01_read_reg(0x17) & 0x02) {
             g_rx_fifo_full_cnt++; // ???:CPU?????
        }

        // --- 1. ???? ---
        status = nrf24l01_read_reg(0x07); 
        uint8_t fifo_status = nrf24l01_read_reg(0x17);
        
        // ??? RX_DR ??,?? FIFO ???? (RX_EMPTY=0)
        if ((status & (1 << 6)) || ((fifo_status & 0x01) == 0)) { 
            
            pipe_num = (status >> 1) & 0x07;
            
            // ????
            nrf24l01_read_payload(rx_data, 32); 
            
            // ?? RX_DR ????
            nrf24l01_write_reg(0x07, 0x40); 

            // ============================================================
            // ??????????? FLUSH_RX !
            // ============================================================
            // ???:nrf24l01_spi_transfer(0xE2);  <-- ???????!
            // ??:?? FIFO ????2??,???1?? Flush,?2?????!
            // ???????? Flush,????? Flush Rx?
            
            Stats_Update(rx_data); // ??????

            // --- 2. ??????? ---
            HighSpeedPacket_t *pPkt = (HighSpeedPacket_t*)rx_data;
            uint8_t id = pPkt->node_id;

            if (id >= 1 && id <= 6) {
                // ??????? (Skip Check)
                if (stats[id].recv_count > 0) {
                    uint32_t diff = pPkt->seq_num - stats[id].last_seq;
                    if (diff > 1) {
                        stats[id].loss_count += (diff - 1);
                    }
                }
                stats[id].last_seq = pPkt->seq_num;
                stats[id].recv_count++;

                // ========================================================
                // ??? 2??????????
                // ========================================================
                uint32_t start_tick = DWT->CYCCNT;
                
                // ????!??????
                // ??:???????????? g_tx_max_rt_cnt++ ?????
                 NRF_Forward_To_ESP32(rx_data); 
                
                uint32_t end_tick = DWT->CYCCNT;
                
                // ?? CPU ??
                if (end_tick >= start_tick) {
                    g_tx_busy_cycles += (end_tick - start_tick);
                } else {
                    g_tx_busy_cycles += (0xFFFFFFFF - start_tick + end_tick);
                }
            }
        }
        
        // ??? Stats_Print_Loop() ?????????,???? printf ??
        // Stats_Print_Loop(); 

        // --- 3. ???? (1???) ---
        loop_cnt++;
        if (loop_cnt > 200000) { 
            loop_cnt = 0;
            
            // --- A. ???? (Tx Duty) ---
            float tx_time_ms = g_tx_busy_cycles / (72000.0f); // 72MHz?????????
            float tx_duty = (tx_time_ms / 1000.0f) * 100.0f;  // ?? 200000 ????? 1000ms

            // --- B. ?????? (Link Quality) ---
            float avg_retries = 0.0f;
            if (g_tx_total_pkts > 0) {
                avg_retries = (float)g_tx_retry_sum / (float)g_tx_total_pkts;
            }

            printf("\r\n=== RF DIAGNOSTICS REPORT ===\r\n");
            
            // 1. ???? (Tx Duty)
            printf("[Load] Tx Duty:       %5.2f %%  (Time spent TX)\r\n", tx_duty);
            
            // 2. ???? (Link Quality) - ??? g_tx_max_rt_cnt ???!
            printf("[Link] Pkts Sent:     %d\r\n", g_tx_total_pkts);
            printf("[Link] Drop (MAX_RT): %d      <-- Lost to ESP32\r\n", g_tx_max_rt_cnt);
            printf("[Link] Avg Retries:   %5.2f   (0=Perfect, >3=Bad)\r\n", avg_retries);
            
            // 3. ???? (Rx FIFO)
            printf("[Rx]   FIFO Full:     %d      <-- MCU Too Slow\r\n", g_rx_fifo_full_cnt);

            // 4. ???? (PPS)
            for(int i=1; i<=6; i++) {
                if(stats[i].recv_count > 0) {
                     printf("Node %d: PPS=%d, Loss=%d\r\n", i, stats[i].recv_count, stats[i].loss_count);
                     stats[i].recv_count = 0; 
                }
            }

            // --- ?????? ---
            if (tx_duty > 50.0f) {
                if (avg_retries > 4.0f || g_tx_max_rt_cnt > 10) 
                    printf(">> FAIL: High Duty caused by Retries. Check ESP32/Interference.\r\n");
                else 
                    printf(">> FAIL: High Duty caused by Data Volume. Too many packets.\r\n");
            } else if (g_rx_fifo_full_cnt > 10) {
                printf(">> FAIL: RX Blocking. MCU can't read FIFO fast enough.\r\n");
            } else {
                printf(">> OK: System Healthy.\r\n");
            }

            // ?????
            g_tx_busy_cycles = 0;
            g_tx_total_pkts = 0;
            g_tx_max_rt_cnt = 0;
            g_tx_retry_sum = 0;
            g_rx_fifo_full_cnt = 0;
            
            // LED ??
            if (GPIO_ReadOutputDataBit(GPIOC, GPIO_Pin_13))
                GPIO_ResetBits(GPIOC, GPIO_Pin_13);
            else
                GPIO_SetBits(GPIOC, GPIO_Pin_13);
        }
    }
#endif
}
// ??????
// ?????????????????????
static float current_angle = 0.0f;

void TIM2_IRQHandler(void) {
    if (TIM_GetITStatus(TIM2, TIM_IT_Update) != RESET) {
//        GPIOC->ODR ^= GPIO_Pin_13;
        HighSpeedPacket_t *pPkt = &PP.buffer[PP.write_idx];
        
        // 1. ???? (????)
        if (PP.sample_idx == 0) {
            pPkt->node_id = MY_NODE_ID;
            static uint32_t global_seq_cnt = 0;
            pPkt->seq_num = global_seq_cnt++;
            
            // ?????????,?????????
            pPkt->temperature = 2500; 
            pPkt->humidity    = 6000;
        }
        
        // 2. === ????:??????? ===
        
        // A. ?? ID ???? (??)
        // ID=1, step=0.05; ID=6, step=0.3. ID?????
        float step_size = 0.01f * MY_NODE_ID; 
        
        // B. ????
        current_angle += step_size;
        if(current_angle > 2 * PI) current_angle -= 2 * PI; // ????
        
        // C. ????? (-1.0 ~ +1.0)
        float sin_val = sin(current_angle);
        
        // D. ??? 0~4095 (???12???)
        // ??? 2048,?? 2000 => ?? [48, 4048]
        uint16_t wave_data = (uint16_t)(2048.0f + 2000.0f * sin_val);
        
        // E. ????
        pPkt->sensor_data[PP.sample_idx] = wave_data;
        
        // ===================================
        
        // 3. ???? (????)
        PP.sample_idx++;
        
        if (PP.sample_idx >= SAMPLES_PER_PACKET) { // ?? buffer??? SAMPLES_PER_PACKET
            PP.ready_idx = PP.write_idx;
            PP.has_data = 1;
            PP.write_idx = !PP.write_idx;
            PP.sample_idx = 0;
        }
        
        TIM_ClearITPendingBit(TIM2, TIM_IT_Update);
    }
}
