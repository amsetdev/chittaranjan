#ifndef SLAVE_H
#define SLAVE_H

#include <stdint.h>
#include <stddef.h>

// ════════════════════════════════════════════════════════════════════════════
// Register map — derived from FPUMP_OH_MODBUS_ADDRESS.xlsx
//
// 10 tanks × 100 registers each = 1000 total holding registers
// Tank N base offset = (N-1) × 100   (N = 1..10)
// Modbus FC03 start address = 0  (maps to H41001 in PLC notation)
//
// Within each 100-register tank block:
//
// OFF  H-REG  TYPE      SIGNAL(S)
//  0   +0     U16 BOOL  bit0=POWER_STS, bit1=PANEL_DOOR_OPN,
//                       bit2=A_LOD_OPN_FB,  bit3=A_LOD_CLS_FB,
//                       bit4=A_SUP_OPN_FB,  bit5=A_IN_SUP_CLS_FB,
//                       bit6=B_LOD_OPN_FB,  bit7=B_LOD_CLS_FB,
//                       bit8=B_SUP_OPN_FB,  bit9=B_SUP_CLS_FB
//  1   +1     U16 BOOL  bit0=A_LOD_OPN_CMD, bit1=A_LOD_CLS_CMD,
//                       bit2=A_SUP_OPN_CMD, bit3=A_SUP_CLS_CMD,
//                       bit4=B_LOD_OPN_CMD, bit5=B_LOD_CLS_CMD,
//                       bit6=B_SUP_OPN_CMD, bit7=B_SUP_CLS_CMD,
//                       bit8=A_LOAD_A_M,    bit9=A_SUP_A_M,
//                       bit10=B_LOAD_A_M,   bit11=B_SUP_A_M
//  2   +2     U16 BOOL  bit0=HRT_BIT_STS, bit1=RW_SWAP1, bit2=RW_SWAP2
//  3   +3     U16       (reserved)
//  4   +4     U16       (reserved)
//  5   +5     U16       (reserved)
//  6   +6     U16       (reserved)
//  7   +7     U16       bmA_LOD_VLV_STS    (WRD U16)
//  8   +8     U16       bmA_SUP_VLV_STS    (WRD U16)
//  9   +9     U16       bmB_LOD_VLV_STS    (WRD U16)
// 10   +10    U16       bmB_SUP_VLV_STS    (WRD U16)
// 11   +11    U16       almAI1_LVL_STS     (WRD U16)
// 12   +12    U16       almAI2_LVL_STS     (WRD U16)
// 13   +13    U16       almAI3_LVL_STS     (WRD U16)
// 14   +14    U16       almAI4_LVL_STS     (WRD U16)
// 15   +15,16 FLT32     AI0_A_LVL          (2 regs, CDAB)
// 17   +17,18 FLT32     AI1_B_LVL          (2 regs, CDAB)
// 19   +19,20 FLT32     AI2_SCALED         (2 regs, CDAB)
// 21   +21,22 FLT32     AI3_SCALED         (2 regs, CDAB)
// 23   +23    U16       (reserved)
// 24   +24    U16       (reserved)
// 25   +25    U16 BOOL  bit0=a_A_LOD_OPN_CMD, bit1=a_A_LOD_CLS_CMD,
//                       bit2=a_A_SUP_OPN_CMD, bit3=a_A_SUP_CLS_CMD,
//                       bit4=a_B_LOD_OPN_CMD, bit5=a_B_LOD_CLS_CMD,
//                       bit6=a_B_SUP_OPN_CMD, bit7=a_B_SUP_CLS_CMD,
//                       bit8=A_IN_SUP_EN_HR1, bit9=A_IN_SUP_EN_HR2,
//                       bit10=A_IN_SUP_EN_HR3,bit11=A_IN_SUP_EN_HR4,
//                       bit12=B_OP_SUP_EN_HR1,bit13=B_OP_SUP_EN_HR2,
//                       bit14=B_OP_SUP_EN_HR3,bit15=B_OP_SUP_EN_HR4
// 26   +26    U16       (reserved)
// 27   +27    U16       almDELAY_TIME_S    (WORD U16)
// 28   +28    U16       lvl_DELAY_TIME_S   (WORD U16)
// 29   +29    U16       A_SUP_H_START1     (WORD U16)
// 30   +30    U16       A_SUP_M_START1
// 31   +31    U16       A_SUP_H_START2
// 32   +32    U16       A_SUP_M_START2
// 33   +33    U16       A_SUP_H_START3
// 34   +34    U16       A_SUP_M_START3
// 35   +35    U16       A_SUP_H_START4
// 36   +36    U16       A_SUP_M_START4
// 37   +37    U16       B_SUP_H_START1
// 38   +38    U16       B_SUP_M_START1
// 39   +39    U16       B_SUP_H_START2
// 40   +40    U16       B_SUP_M_START2
// 41   +41    U16       B_SUP_H_START3
// 42   +42    U16       B_SUP_M_START3
// 43   +43    U16       B_SUP_H_START4
// 44   +44    U16       B_SUP_M_START4
// 45   +45    U16       A_SUP_H_STOP1
// 46   +46    U16       A_SUP_M_STOP1
// 47   +47    U16       A_SUP_H_STOP2
// 48   +48    U16       A_SUP_M_STOP2
// 49   +49    U16       A_SUP_H_STOP3
// 50   +50    U16       A_SUP_M_STOP3
// 51   +51    U16       A_SUP_H_STOP4
// 52   +52    U16       A_SUP_M_STOP4
// 53   +53    U16       B_SUP_H_STOP1
// 54   +54    U16       B_SUP_M_STOP1
// 55   +55    U16       B_SUP_H_STOP2
// 56   +56    U16       B_SUP_M_STOP2
// 57   +57    U16       B_SUP_H_STOP3
// 58   +58    U16       B_SUP_M_STOP3
// 59   +59    U16       B_SUP_H_STOP4
// 60   +60    U16       B_SUP_M_STOP4
// 61   +61    U16       (reserved)
// 62   +62,63 FLT32     AI0_HH             (2 regs, CDAB)
// 64   +64,65 FLT32     AI0_HL
// 66   +66,67 FLT32     AI0_LH
// 68   +68,69 FLT32     AI0_LL
// 70   +70,71 FLT32     AI1_HH
// 72   +72,73 FLT32     AI1_HL
// 74   +74,75 FLT32     AI1_LH
// 76   +76,77 FLT32     AI1_LL
// 78   +78,79 FLT32     AI2_HH
// 80   +80,81 FLT32     AI2_HL
// 82   +82,83 FLT32     AI2_LH
// 84   +84,85 FLT32     AI2_LL
// 86   +86,87 FLT32     AI3_HH
// 88   +88,89 FLT32     AI3_HL
// 90   +90,91 FLT32     AI3_LH
// 92   +92,93 FLT32     AI3_LL
// 94-99        U16       (reserved / spare)
// ════════════════════════════════════════════════════════════════════════════

#define NUM_TANKS               10
#define REGS_PER_TANK           100
#define TOTAL_HOLDING_REGS      (NUM_TANKS * REGS_PER_TANK)  // 1000

// ── Within-tank register offsets ─────────────────────────────────────────────
#define OFF_STATUS_BITS         0    // U16  bit-packed status
#define OFF_CMD_BITS            1    // U16  bit-packed commands
#define OFF_CTRL_BITS           2    // U16  heartbeat / swap bits
#define OFF_BM_A_LOD_VLV        7    // U16  valve bitmask
#define OFF_BM_A_SUP_VLV        8
#define OFF_BM_B_LOD_VLV        9
#define OFF_BM_B_SUP_VLV        10
#define OFF_ALM_AI1_STS         11   // U16  alarm status
#define OFF_ALM_AI2_STS         12
#define OFF_ALM_AI3_STS         13
#define OFF_ALM_AI4_STS         14
#define OFF_AI0_LVL             15   // FLT32 (2 regs)
#define OFF_AI1_LVL             17   // FLT32 (2 regs)
#define OFF_AI2_SCALED          19   // FLT32 (2 regs)
#define OFF_AI3_SCALED          21   // FLT32 (2 regs)
#define OFF_WRITE_CMD_BITS      25   // U16  bit-packed write commands + enable
#define OFF_ALM_DELAY_S         27   // U16  alarm delay seconds
#define OFF_LVL_DELAY_S         28   // U16  level delay seconds
#define OFF_A_SUP_H_START1      29   // U16  supply schedule (hours/minutes)
#define OFF_A_SUP_M_START1      30
#define OFF_A_SUP_H_START2      31
#define OFF_A_SUP_M_START2      32
#define OFF_A_SUP_H_START3      33
#define OFF_A_SUP_M_START3      34
#define OFF_A_SUP_H_START4      35
#define OFF_A_SUP_M_START4      36
#define OFF_B_SUP_H_START1      37
#define OFF_B_SUP_M_START1      38
#define OFF_B_SUP_H_START2      39
#define OFF_B_SUP_M_START2      40
#define OFF_B_SUP_H_START3      41
#define OFF_B_SUP_M_START3      42
#define OFF_B_SUP_H_START4      43
#define OFF_B_SUP_M_START4      44
#define OFF_A_SUP_H_STOP1       45
#define OFF_A_SUP_M_STOP1       46
#define OFF_A_SUP_H_STOP2       47
#define OFF_A_SUP_M_STOP2       48
#define OFF_A_SUP_H_STOP3       49
#define OFF_A_SUP_M_STOP3       50
#define OFF_A_SUP_H_STOP4       51
#define OFF_A_SUP_M_STOP4       52
#define OFF_B_SUP_H_STOP1       53
#define OFF_B_SUP_M_STOP1       54
#define OFF_B_SUP_H_STOP2       55
#define OFF_B_SUP_M_STOP2       56
#define OFF_B_SUP_H_STOP3       57
#define OFF_B_SUP_M_STOP3       58
#define OFF_B_SUP_H_STOP4       59
#define OFF_B_SUP_M_STOP4       60
#define OFF_AI0_HH              62   // FLT32 (2 regs)
#define OFF_AI0_HL              64
#define OFF_AI0_LH              66
#define OFF_AI0_LL              68
#define OFF_AI1_HH              70
#define OFF_AI1_HL              72
#define OFF_AI1_LH              74
#define OFF_AI1_LL              76
#define OFF_AI2_HH              78
#define OFF_AI2_HL              80
#define OFF_AI2_LH              82
#define OFF_AI2_LL              84
#define OFF_AI3_HH              86
#define OFF_AI3_HL              88
#define OFF_AI3_LH              90
#define OFF_AI3_LL              92
// offsets 3-6, 23-24, 26, 61, 94-99 = reserved zeros

// ── Holding register flat array ───────────────────────────────────────────────
// All 1000 registers stored as uint16.
// Float32 values occupy 2 consecutive registers in CDAB byte order:
//   reg[offset]   = high 16 bits of float
//   reg[offset+1] = low  16 bits of float
#pragma pack(push, 1)
typedef struct {
    uint16_t reg[TOTAL_HOLDING_REGS];  // [tank_index * 100 + within_tank_offset]
    uint16_t test_regs[8];             // size sentinel used by mbc_slave_set_descriptor
} holding_reg_params_t;
#pragma pack(pop)

// ── Other register types ──────────────────────────────────────────────────────
#pragma pack(push, 1)
typedef struct {
    float input_data0; float input_data1; float input_data2; float input_data3;
    float input_data4; float input_data5; float input_data6; float input_data7;
} input_reg_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct { uint8_t coils_port0; uint8_t coils_port1; } coil_reg_params_t;
#pragma pack(pop)

#pragma pack(push, 1)
typedef struct {
    uint8_t discrete_input0:1; uint8_t discrete_input1:1;
    uint8_t discrete_input2:1; uint8_t discrete_input3:1;
    uint8_t discrete_input4:1; uint8_t discrete_input5:1;
    uint8_t discrete_input6:1; uint8_t discrete_input7:1;
} discrete_reg_params_t;
#pragma pack(pop)

// ── Global instances (defined in slave.c) ────────────────────────────────────
extern holding_reg_params_t  holding_reg_params;
extern input_reg_params_t    input_reg_params;
extern coil_reg_params_t     coil_reg_params;
extern discrete_reg_params_t discrete_reg_params;

// ── Access helpers ────────────────────────────────────────────────────────────
// t = tank index 0..9,  off = within-tank offset
#define TANK_REG(t, off)   (holding_reg_params.reg[(t) * REGS_PER_TANK + (off)])

// Float32 CDAB encode/decode
static inline float reg_to_float_cdab(uint16_t hi, uint16_t lo) {
    uint32_t raw = ((uint32_t)hi << 16) | (uint32_t)lo;
    float v; __builtin_memcpy(&v, &raw, 4); return v;
}
static inline void float_to_reg_cdab(float f, uint16_t *hi, uint16_t *lo) {
    uint32_t raw; __builtin_memcpy(&raw, &f, 4);
    *hi = (uint16_t)(raw >> 16); *lo = (uint16_t)(raw & 0xFFFF);
}
#define TANK_GET_FLOAT(t, off) \
    reg_to_float_cdab(TANK_REG(t, off), TANK_REG(t, (off)+1))
#define TANK_SET_FLOAT(t, off, fval) \
    float_to_reg_cdab((fval), &TANK_REG(t, off), &TANK_REG(t, (off)+1))

// Bit helpers
#define TANK_GET_BIT(t, off, bit)   ((TANK_REG(t, off) >> (bit)) & 0x01u)
#define TANK_SET_BIT(t, off, bit)   (TANK_REG(t, off) |=  (1u << (bit)))
#define TANK_CLR_BIT(t, off, bit)   (TANK_REG(t, off) &= ~(1u << (bit)))

// HOLD_OFFSET / INPUT_OFFSET required by slave.c
#define HOLD_OFFSET(field)  ((uint16_t)(offsetof(holding_reg_params_t, field) >> 1))
#define INPUT_OFFSET(field) ((uint16_t)(offsetof(input_reg_params_t,   field) >> 1))

void slave_task(void *pvParameters);

#endif // SLAVE_H