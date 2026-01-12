#ifndef __PROTOCOL_H
#define __PROTOCOL_H

#include <stdint.h>

#define PAYLOAD_WIDTH       32      // RF ???
#define SAMPLES_PER_PACKET  10      // <--- ??10??,?????????

// ================= ????? =================
#pragma pack(1)
typedef struct {
    uint8_t  node_id;       // [1 Byte] ??ID
    uint32_t seq_num;       // [4 Bytes] ???
    
    // --- ??:???? (4 Bytes) ---
    // ??:??100?????? 25.56? -> ? 2556
    int16_t  temperature;   // [2 Bytes] ?? (-327.68 ~ +327.67)
    uint16_t humidity;      // [2 Bytes] ?? (0 ~ 100.00%)
    
    // --- ?????? (20 Bytes) ---
    // 10???? * 2?? = 20??
    uint16_t sensor_data[SAMPLES_PER_PACKET]; 
    
    // --- ??/?? (1 Byte) ---
    // 1+4+2+2+20 = 29 Bytes??? 3 Bytes?
    uint8_t  padding[3];    
} HighSpeedPacket_t;
#pragma pack()

#endif
