#ifndef SLAVE_H
#define SLAVE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>   // bool — used by get_u16/get_float helpers in slave.c
#include <stdlib.h>    // atoi — used by topic_to_tank_index in slave.c

#define NUM_TANKS               10
typedef struct {
    /* Address 1001-1003 */
    uint16_t    REG_1;                  // addr 1001  (holding_data0)
    uint16_t    REG_2;                  // addr 1002  (holding_data1)
    uint16_t    REG_3;                  // addr 1003  (holding_data2)
    /* gap 1004-1007 */
    uint16_t    _pad1[4];
    /* Address 1008-1015 */
    uint16_t    bmA1A_LOD_VLV_STS;      // addr 1008  (holding_data3)
    uint16_t    bmA1A_SUP_VLV_STS;      // addr 1009  (holding_data4)
    uint16_t    bmA1B_LOD_VLV_STS;      // addr 1010  (holding_data5)
    uint16_t    bmA1B_SUP_VLV_STS;      // addr 1011  (holding_data6)
    uint16_t    A1_almAI1_LVL_STS;      // addr 1012  (holding_data7)
    uint16_t    A1_almAI2_LVL_STS;      // addr 1013  (holding_data8)
    uint16_t    A1_almAI3_LVL_STS;      // addr 1014  (holding_data9)
    uint16_t    A1_almAI4_LVL_STS;      // addr 1015  (holding_data10)
    /* Address 1016-1023 (floats = 2 regs each) */
    float       AI0_A1A_LVL;            // addr 1016-1017  (holding_data63)
    float       AI1_A1B_LVL;            // addr 1018-1019  (holding_data64)
    float       AI2_SCALED_A1;          // addr 1020-1021  (holding_data65)
    float       AI3_SCALED_A1;          // addr 1022-1023  (holding_data66)
    /* gap 1024-1025 */
    uint16_t    _pad2[2];
    /* Address 1026 */
    uint16_t    REG_4;                  // addr 1026  (holding_data11)
    /* gap 1027 */
    uint16_t    _pad3;
    /* Address 1028-1029 */
    uint16_t    A1_almDELAY_TIME_S;     // addr 1028  (holding_data12)
    uint16_t    A1_lvl_DELAY_TIME_S;    // addr 1029  (holding_data13)
    /* Address 1030-1037 (A1A SUP START) */
    uint16_t    A1A_SUP_H_START1;       // addr 1030  (holding_data14)
    uint16_t    A1A_SUP_M_START1;       // addr 1031  (holding_data15)
    uint16_t    A1A_SUP_H_START2;       // addr 1032  (holding_data16)
    uint16_t    A1A_SUP_M_START2;       // addr 1033  (holding_data17)
    uint16_t    A1A_SUP_H_START3;       // addr 1034  (holding_data18)
    uint16_t    A1A_SUP_M_START3;       // addr 1035  (holding_data19)
    uint16_t    A1A_SUP_H_START4;       // addr 1036  (holding_data20)
    uint16_t    A1A_SUP_M_START4;       // addr 1037  (holding_data21)
    /* Address 1038-1045 (A1B SUP START) */
    uint16_t    A1B_SUP_H_START1;       // addr 1038  (holding_data22)
    uint16_t    A1B_SUP_M_START1;       // addr 1039  (holding_data23)
    uint16_t    A1B_SUP_H_START2;       // addr 1040  (holding_data24)
    uint16_t    A1B_SUP_M_START2;       // addr 1041  (holding_data25)
    uint16_t    A1B_SUP_H_START3;       // addr 1042  (holding_data26)
    uint16_t    A1B_SUP_M_START3;       // addr 1043  (holding_data27)
    uint16_t    A1B_SUP_H_START4;       // addr 1044  (holding_data28)
    uint16_t    A1B_SUP_M_START4;       // addr 1045  (holding_data29)
    /* Address 1046-1053 (A1A SUP STOP) */
    uint16_t    A1A_SUP_H_STOP1;        // addr 1046  (holding_data30)
    uint16_t    A1A_SUP_M_STOP1;        // addr 1047  (holding_data31)
    uint16_t    A1A_SUP_H_STOP2;        // addr 1048  (holding_data32)
    uint16_t    A1A_SUP_M_STOP2;        // addr 1049  (holding_data33)
    uint16_t    A1A_SUP_H_STOP3;        // addr 1050  (holding_data34)
    uint16_t    A1A_SUP_M_STOP3;        // addr 1051  (holding_data35)
    uint16_t    A1A_SUP_H_STOP4;        // addr 1052  (holding_data36)
    uint16_t    A1A_SUP_M_STOP4;        // addr 1053  (holding_data37)
    /* Address 1054-1061 (A1B SUP STOP) */
    uint16_t    A1B_SUP_H_STOP1;        // addr 1054  (holding_data38)
    uint16_t    A1B_SUP_M_STOP1;        // addr 1055  (holding_data39)
    uint16_t    A1B_SUP_H_STOP2;        // addr 1056  (holding_data40)
    uint16_t    A1B_SUP_M_STOP2;        // addr 1057  (holding_data41)
    uint16_t    A1B_SUP_H_STOP3;        // addr 1058  (holding_data42)
    uint16_t    A1B_SUP_M_STOP3;        // addr 1059  (holding_data43)
    uint16_t    A1B_SUP_H_STOP4;        // addr 1060  (holding_data44)
    uint16_t    A1B_SUP_M_STOP4;        // addr 1061  (holding_data45)
    /* gap 1062 */
    uint16_t    _pad4;
    /* Address 1063-1094 (float alarm thresholds, 2 regs each) */
    float       AI0_A1A_HH;             // addr 1063-1064  (holding_data47)
    float       AI0_A1A_HL;             // addr 1065-1066  (holding_data48)
    float       AI0_A1A_LH;             // addr 1067-1068  (holding_data49)
    float       AI0_A1A_LL;             // addr 1069-1070  (holding_data50)
    float       AI1_A1B_HH;             // addr 1071-1072  (holding_data51)
    float       AI1_A1B_HL;             // addr 1073-1074  (holding_data52)
    float       AI1_A1B_LH;             // addr 1075-1076  (holding_data53)
    float       AI1_A1B_LL;             // addr 1077-1078  (holding_data54)
    float       AI2_A1_HH;              // addr 1079-1080  (holding_data55)
    float       AI2_A1_HL;              // addr 1081-1082  (holding_data56)
    float       AI2_A1_LH;              // addr 1083-1084  (holding_data57)
    float       AI2_A1_LL;              // addr 1085-1086  (holding_data58)
    float       AI3_A1_HH;              // addr 1087-1088  (holding_data59)
    float       AI3_A1_HL;              // addr 1089-1090  (holding_data60)
    float       AI3_A1_LH;              // addr 1091-1092  (holding_data61)
    float       AI3_A1_LL;              // addr 1093-1094  (holding_data62)
} tank_registers_t;


// ════════════════════════════════════════════════════════════════════════════
//  Register struct definitions
// ════════════════════════════════════════════════════════════════════════════

// Holding registers — flat uint16 array, written by cloud MQTT → cJSON parser
#pragma pack(push, 1)
typedef struct {
    tank_registers_t tanks[NUM_TANKS];   // 10 tanks × 100 regs each = 1000 total
} holding_reg_params_t;
#pragma pack(pop)

extern holding_reg_params_t  holding_reg_params;

// Raw register read/write — t = tank index 0..9, off = within-tank offset
#define TANK_REG(t, off)   (holding_reg_params.tanks[(t)].reg[(off)])

// Float32 CDAB encode/decode
// CDAB layout:  reg[off]   = high 16 bits of float
//               reg[off+1] = low  16 bits of float
static inline float reg_to_float_cdab(uint16_t hi, uint16_t lo) {
    uint32_t raw = ((uint32_t)hi << 16) | (uint32_t)lo;
    float v;
    __builtin_memcpy(&v, &raw, 4);
    return v;
}

static inline void float_to_reg_cdab(float f, uint16_t *hi, uint16_t *lo) {
    uint32_t raw;
    __builtin_memcpy(&raw, &f, 4);
    *hi = (uint16_t)(raw >> 16);
    *lo = (uint16_t)(raw & 0xFFFFu);
}

// Read float (2 regs) at within-tank offset
#define TANK_GET_FLOAT(t, off) \
    reg_to_float_cdab(TANK_REG(t, off), TANK_REG(t, (off) + 1))

// Write float (2 regs) at within-tank offset
#define TANK_SET_FLOAT(t, off, fval) \
    float_to_reg_cdab((fval), &TANK_REG(t, (off)), &TANK_REG(t, (off) + 1))

// Bit-level helpers on a U16 register
#define TANK_GET_BIT(t, off, bit)   ((TANK_REG(t, off) >>  (bit)) & 0x01u)
#define TANK_SET_BIT(t, off, bit)   (TANK_REG(t, off) |=  (1u << (bit)))
#define TANK_CLR_BIT(t, off, bit)   (TANK_REG(t, off) &= ~(1u << (bit)))

// Byte-offset helpers used by mbc_slave_set_descriptor to set area sizes
// Divide by 2 because Modbus counts in 16-bit words, not bytes
#define HOLD_OFFSET(field)  ((uint16_t)(offsetof(holding_reg_params_t, field) >> 1))
#define INPUT_OFFSET(field) ((uint16_t)(offsetof(input_reg_params_t,   field) >> 1))

// ════════════════════════════════════════════════════════════════════════════
//  Public API — implemented in slave.c
// ════════════════════════════════════════════════════════════════════════════

/**
 * @brief  FreeRTOS task — runs the Modbus slave service loop.
 *         Holding registers are updated live by mqtt_data_received()
 *         so the Modbus master always reads the latest cloud values.
 */
void slave_task(void *pvParameters);

#endif // SLAVE_H