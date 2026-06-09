#ifndef SLAVE_H
#define SLAVE_H

#include <stdint.h>
#include <stddef.h>  // for offsetof

// ── Holding Registers ────────────────────────────────────────────────────────
// holding_data0..7 are named individually (used as area boundary markers
// and referenced directly in app_main and setup_reg_data).
// holding_data_ext[1193] covers registers 8..1200.
// test_regs is kept at the end for HOLD_OFFSET size calculations.


void slave_task(void *pvParameters);

#pragma pack(push, 1)
typedef struct {
    float    holding_data0;
    float    holding_data1;
    float    holding_data2;
    float    holding_data3;
    float    holding_data4;   // used as MB_REG_HOLDING_START_AREA1 boundary
    float    holding_data5;
    float    holding_data6;
    float    holding_data7;
    float    holding_data_ext[1193];  // registers 8..1200
    uint16_t test_regs[8];            // used in size calculation
} holding_reg_params_t;
#pragma pack(pop)

// ── Input Registers ──────────────────────────────────────────────────────────
#pragma pack(push, 1)
typedef struct {
    float input_data0;
    float input_data1;
    float input_data2;
    float input_data3;
    float input_data4;   // used as MB_REG_INPUT_START_AREA1 boundary
    float input_data5;
    float input_data6;
    float input_data7;
} input_reg_params_t;
#pragma pack(pop)

// ── Coil Registers ───────────────────────────────────────────────────────────
#pragma pack(push, 1)
typedef struct {
    uint8_t coils_port0;
    uint8_t coils_port1;
} coil_reg_params_t;
#pragma pack(pop)

// ── Discrete Input Registers ─────────────────────────────────────────────────
#pragma pack(push, 1)
typedef struct {
    uint8_t discrete_input0 : 1;
    uint8_t discrete_input1 : 1;
    uint8_t discrete_input2 : 1;
    uint8_t discrete_input3 : 1;
    uint8_t discrete_input4 : 1;
    uint8_t discrete_input5 : 1;
    uint8_t discrete_input6 : 1;
    uint8_t discrete_input7 : 1;
} discrete_reg_params_t;
#pragma pack(pop)

// ── Global instances (defined in slave.c, declared here) ─────────────────────
extern holding_reg_params_t  holding_reg_params;
extern input_reg_params_t    input_reg_params;
extern coil_reg_params_t     coil_reg_params;
extern discrete_reg_params_t discrete_reg_params;

#endif // SLAVE_H