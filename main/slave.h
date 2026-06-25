#ifndef SLAVE_H
#define SLAVE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>   // bool — used by get_u16/get_float helpers in slave.c
#include <stdlib.h>    // atoi — used by topic_to_tank_index in slave.c

#define NUM_TANKS               10

#pragma pack(push, 1)
typedef struct {
    /* Address 1000-1002 */
    uint16_t    REG_1;                  // addr 1000  (offset 0)
    uint16_t    REG_2;                  // addr 1001  (offset 1)
    uint16_t    REG_3;                  // addr 1002  (offset 2)
    /* gap 1003-1006 */
    uint16_t    _pad1[4];
    /* Address 1007-1014 */
    uint16_t    bmA1A_LOD_VLV_STS;      // addr 1007  (offset 7)
    uint16_t    bmA1A_SUP_VLV_STS;      // addr 1008  (offset 8)
    uint16_t    bmA1B_LOD_VLV_STS;      // addr 1009  (offset 9)
    uint16_t    bmA1B_SUP_VLV_STS;      // addr 1010  (offset 10)
    uint16_t    A1_almAI1_LVL_STS;      // addr 1011  (offset 11)
    uint16_t    A1_almAI2_LVL_STS;      // addr 1012  (offset 12)
    uint16_t    A1_almAI3_LVL_STS;      // addr 1013  (offset 13)
    uint16_t    A1_almAI4_LVL_STS;      // addr 1014  (offset 14)
    /* Address 1015-1022 (floats = 2 regs each) */
    float       AI0_A1A_LVL;            // addr 1015-1016  (offset 15)
    float       AI1_A1B_LVL;            // addr 1017-1018  (offset 17)
    float       AI2_SCALED_A1;          // addr 1019-1020  (offset 19)
    float       AI3_SCALED_A1;          // addr 1021-1022  (offset 21)
    /* gap 1023-1024 */
    uint16_t    _pad2[2];
    /* Address 1025 */
    uint16_t    REG_4;                  // addr 1025  (offset 25)
    /* Address 1026 */
    uint16_t    A1_RW_SWAP3;            // addr 1026  (offset 26)
    /* Address 1027-1028 */
    uint16_t    A1_almDELAY_TIME_S;     // addr 1027  (offset 27)
    uint16_t    A1_lvl_DELAY_TIME_S;    // addr 1028  (offset 28)
    /* Address 1029-1036 (A1A SUP START) */
    uint16_t    A1A_SUP_H_START1;       // addr 1029  (offset 29)
    uint16_t    A1A_SUP_M_START1;       // addr 1030  (offset 30)
    uint16_t    A1A_SUP_H_START2;       // addr 1031  (offset 31)
    uint16_t    A1A_SUP_M_START2;       // addr 1032  (offset 32)
    uint16_t    A1A_SUP_H_START3;       // addr 1033  (offset 33)
    uint16_t    A1A_SUP_M_START3;       // addr 1034  (offset 34)
    uint16_t    A1A_SUP_H_START4;       // addr 1035  (offset 35)
    uint16_t    A1A_SUP_M_START4;       // addr 1036  (offset 36)
    /* Address 1037-1044 (A1B SUP START) */
    uint16_t    A1B_SUP_H_START1;       // addr 1037  (offset 37)
    uint16_t    A1B_SUP_M_START1;       // addr 1038  (offset 38)
    uint16_t    A1B_SUP_H_START2;       // addr 1039  (offset 39)
    uint16_t    A1B_SUP_M_START2;       // addr 1040  (offset 40)
    uint16_t    A1B_SUP_H_START3;       // addr 1041  (offset 41)
    uint16_t    A1B_SUP_M_START3;       // addr 1042  (offset 42)
    uint16_t    A1B_SUP_H_START4;       // addr 1043  (offset 43)
    uint16_t    A1B_SUP_M_START4;       // addr 1044  (offset 44)
    /* Address 1045-1052 (A1A SUP STOP) */
    uint16_t    A1A_SUP_H_STOP1;        // addr 1045  (offset 45)
    uint16_t    A1A_SUP_M_STOP1;        // addr 1046  (offset 46)
    uint16_t    A1A_SUP_H_STOP2;        // addr 1047  (offset 47)
    uint16_t    A1A_SUP_M_STOP2;        // addr 1048  (offset 48)
    uint16_t    A1A_SUP_H_STOP3;        // addr 1049  (offset 49)
    uint16_t    A1A_SUP_M_STOP3;        // addr 1050  (offset 50)
    uint16_t    A1A_SUP_H_STOP4;        // addr 1051  (offset 51)
    uint16_t    A1A_SUP_M_STOP4;        // addr 1052  (offset 52)
    /* Address 1053-1060 (A1B SUP STOP) */
    uint16_t    A1B_SUP_H_STOP1;        // addr 1053  (offset 53)
    uint16_t    A1B_SUP_M_STOP1;        // addr 1054  (offset 54)
    uint16_t    A1B_SUP_H_STOP2;        // addr 1055  (offset 55)
    uint16_t    A1B_SUP_M_STOP2;        // addr 1056  (offset 56)
    uint16_t    A1B_SUP_H_STOP3;        // addr 1057  (offset 57)
    uint16_t    A1B_SUP_M_STOP3;        // addr 1058  (offset 58)
    uint16_t    A1B_SUP_H_STOP4;        // addr 1059  (offset 59)
    uint16_t    A1B_SUP_M_STOP4;        // addr 1060  (offset 60)
    /* gap 1061 */
    uint16_t    _pad4;
    /* Address 1062-1093 (float alarm thresholds, 2 regs each) */
    float       AI0_A1A_HH;             // addr 1062-1063  (offset 62)
    float       AI0_A1A_HL;             // addr 1064-1065  (offset 64)
    float       AI0_A1A_LH;             // addr 1066-1067  (offset 66)
    float       AI0_A1A_LL;             // addr 1068-1069  (offset 68)
    float       AI1_A1B_HH;             // addr 1070-1071  (offset 70)
    float       AI1_A1B_HL;             // addr 1072-1073  (offset 72)
    float       AI1_A1B_LH;             // addr 1074-1075  (offset 74)
    float       AI1_A1B_LL;             // addr 1076-1077  (offset 76)
    float       AI2_A1_HH;              // addr 1078-1079  (offset 78)
    float       AI2_A1_HL;              // addr 1080-1081  (offset 80)
    float       AI2_A1_LH;              // addr 1082-1083  (offset 82)
    float       AI2_A1_LL;              // addr 1084-1085  (offset 84)
    float       AI3_A1_HH;              // addr 1086-1087  (offset 86)
    float       AI3_A1_HL;              // addr 1088-1089  (offset 88)
    float       AI3_A1_LH;              // addr 1090-1091  (offset 90)
    float       AI3_A1_LL;              // addr 1092-1093  (offset 92)
    /* pad to 100 registers per tank (master uses tank offset of 100) */
    uint16_t    _pad_end[6];            // addr 1094-1099
} tank_registers_t;


// ════════════════════════════════════════════════════════════════════════════
//  Register struct definitions
// ════════════════════════════════════════════════════════════════════════════

// Holding registers — written by cloud MQTT → cJSON parser
typedef struct {
    tank_registers_t tanks[NUM_TANKS];   // 10 tanks × 94 regs each
} holding_reg_params_t;
#pragma pack(pop)

extern holding_reg_params_t  holding_reg_params;

// Byte-offset helper used by mbc_slave_set_descriptor
#define HOLD_OFFSET(field)  ((uint16_t)(offsetof(holding_reg_params_t, field) >> 1))

// ════════════════════════════════════════════════════════════════════════════
//  NVS-persisted "settable" region: A1_almDELAY_TIME_S → AI3_A1_LL
// ════════════════════════════════════════════════════════════════════════════

// Byte offset of the settable region within tank_registers_t
#define TANK_NVS_OFFSET  offsetof(tank_registers_t, A1_almDELAY_TIME_S)
// Size in bytes: from A1_almDELAY_TIME_S through AI3_A1_LL (inclusive)
#define TANK_NVS_SIZE    (offsetof(tank_registers_t, _pad_end) - TANK_NVS_OFFSET)

// ════════════════════════════════════════════════════════════════════════════
//  Public API — implemented in slave.c
// ════════════════════════════════════════════════════════════════════════════

void slave_task(void *pvParameters);
void debug_dump_tank(int tank_idx);

#endif // SLAVE_H