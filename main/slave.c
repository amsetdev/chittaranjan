#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "esp_err.h"
#include "mbcontroller.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "wifi.h"
#include "slave.h"
#include "mqtt.h"

#define MB_PORT_NUM     (CONFIG_MB_UART_PORT_NUM)
#define MB_SLAVE_ADDR   (CONFIG_MB_SLAVE_ADDR)
#define MB_DEV_SPEED    (CONFIG_MB_UART_BAUD_RATE)

#define MB_PAR_INFO_GET_TOUT    (10)
#define MB_READ_MASK   (MB_EVENT_INPUT_REG_RD | MB_EVENT_HOLDING_REG_RD \
                       | MB_EVENT_DISCRETE_RD | MB_EVENT_COILS_RD)
#define MB_WRITE_MASK  (MB_EVENT_HOLDING_REG_WR | MB_EVENT_COILS_WR)
#define MB_READ_WRITE_MASK  (MB_READ_MASK | MB_WRITE_MASK)

static const char *TAG = "SLAVE_TEST";
static portMUX_TYPE param_lock = portMUX_INITIALIZER_UNLOCKED;

holding_reg_params_t  holding_reg_params  = {0};
input_reg_params_t    input_reg_params    = {0};
coil_reg_params_t     coil_reg_params     = {0};
discrete_reg_params_t discrete_reg_params = {0};

// ─────────────────────────────────────────────────────────────────────────────
// Dummy initialisation — all 1000 holding register addresses
// Each tank t (0-based) uses registers [t*100 .. t*100+99]
// ─────────────────────────────────────────────────────────────────────────────
static void setup_reg_data(void)
{
    for (int t = 0; t < NUM_TANKS; t++) {

        // ── OFF 0  U16 BOOL  Status bits ─────────────────────────────────
        // bit0=POWER_STS=1, bit1=PANEL_DOOR_OPN=0, bit2=A_LOD_OPN_FB=1,
        // bit3=A_LOD_CLS_FB=0, bit4=A_SUP_OPN_FB=1, bit5=A_IN_SUP_CLS_FB=0,
        // bit6=B_LOD_OPN_FB=1, bit7=B_LOD_CLS_FB=0,
        // bit8=B_SUP_OPN_FB=1, bit9=B_SUP_CLS_FB=0
        TANK_REG(t, 0) = 0x0155;  // 0b0000000101010101

        // ── OFF 1  U16 BOOL  Command bits ────────────────────────────────
        // bit0=A_LOD_OPN_CMD=0, bit1=A_LOD_CLS_CMD=0,
        // bit2=A_SUP_OPN_CMD=0, bit3=A_SUP_CLS_CMD=0,
        // bit4=B_LOD_OPN_CMD=0, bit5=B_LOD_CLS_CMD=0,
        // bit6=B_SUP_OPN_CMD=0, bit7=B_SUP_CLS_CMD=0,
        // bit8=A_LOAD_A_M=1,    bit9=A_SUP_A_M=1,
        // bit10=B_LOAD_A_M=1,   bit11=B_SUP_A_M=1
        TANK_REG(t, 1) = 0x0F00;  // all A/M bits set, command bits clear

        // ── OFF 2  U16 BOOL  Control/heartbeat bits ───────────────────────
        // bit0=HRT_BIT_STS=1, bit1=RW_SWAP1=0, bit2=RW_SWAP2=0
        TANK_REG(t, 2) = 0x0001;

        // ── OFF 3-6  reserved ─────────────────────────────────────────────
        TANK_REG(t, 3) = 0x0000;
        TANK_REG(t, 4) = 0x0000;
        TANK_REG(t, 5) = 0x0000;
        TANK_REG(t, 6) = 0x0000;

        // ── OFF 7   U16  bmA_LOD_VLV_STS  (WRD U16) ─────────────────────
        TANK_REG(t, 7) = (uint16_t)(0x00AA + t * 0x0011);

        // ── OFF 8   U16  bmA_SUP_VLV_STS  (WRD U16) ─────────────────────
        TANK_REG(t, 8) = (uint16_t)(0x0055 + t * 0x0011);

        // ── OFF 9   U16  bmB_LOD_VLV_STS  (WRD U16) ─────────────────────
        TANK_REG(t, 9) = (uint16_t)(0x00AA + t * 0x0011);

        // ── OFF 10  U16  bmB_SUP_VLV_STS  (WRD U16) ─────────────────────
        TANK_REG(t, 10) = (uint16_t)(0x0055 + t * 0x0011);

        // ── OFF 11  U16  almAI1_LVL_STS   (WRD U16) ─────────────────────
        TANK_REG(t, 11) = 0x0000;   // no alarms

        // ── OFF 12  U16  almAI2_LVL_STS   (WRD U16) ─────────────────────
        TANK_REG(t, 12) = 0x0000;

        // ── OFF 13  U16  almAI3_LVL_STS   (WRD U16) ─────────────────────
        TANK_REG(t, 13) = 0x0000;

        // ── OFF 14  U16  almAI4_LVL_STS   (WRD U16) ─────────────────────
        TANK_REG(t, 14) = 0x0000;

        // ── OFF 15,16  FLT32  AI0_A_LVL (CDAB) ───────────────────────────
        TANK_SET_FLOAT(t, 15, (float)(t + 1) * 10.5f);   // 10.5, 21.0 ... 105.0

        // ── OFF 17,18  FLT32  AI1_B_LVL (CDAB) ───────────────────────────
        TANK_SET_FLOAT(t, 17, (float)(t + 1) * 12.3f);

        // ── OFF 19,20  FLT32  AI2_SCALED (CDAB) ──────────────────────────
        TANK_SET_FLOAT(t, 19, (float)(t + 1) * 5.75f);

        // ── OFF 21,22  FLT32  AI3_SCALED (CDAB) ──────────────────────────
        TANK_SET_FLOAT(t, 21, (float)(t + 1) * 7.25f);

        // ── OFF 23,24  reserved ───────────────────────────────────────────
        TANK_REG(t, 23) = 0x0000;
        TANK_REG(t, 24) = 0x0000;

        // ── OFF 25  U16 BOOL  Write cmd + enable bits ─────────────────────
        // bit0=a_A_LOD_OPN_CMD=0 ... bit7=a_B_SUP_CLS_CMD=0
        // bit8=A_IN_SUP_EN_HR1=1, bit9=A_IN_SUP_EN_HR2=1,
        // bit10=A_IN_SUP_EN_HR3=1, bit11=A_IN_SUP_EN_HR4=1,
        // bit12=B_OP_SUP_EN_HR1=1, bit13=B_OP_SUP_EN_HR2=1,
        // bit14=B_OP_SUP_EN_HR3=1, bit15=B_OP_SUP_EN_HR4=1
        TANK_REG(t, 25) = 0xFF00;  // all schedule enable bits ON, cmds OFF

        // ── OFF 26  reserved ──────────────────────────────────────────────
        TANK_REG(t, 26) = 0x0000;

        // ── OFF 27  U16  almDELAY_TIME_S  (WORD U16) ─────────────────────
        TANK_REG(t, 27) = 30;      // 30 seconds alarm delay

        // ── OFF 28  U16  lvl_DELAY_TIME_S (WORD U16) ─────────────────────
        TANK_REG(t, 28) = 10;      // 10 seconds level delay

        // ── OFF 29  U16  A_SUP_H_START1   (WORD U16) ─────────────────────
        TANK_REG(t, 29) = 6;       // 06:00

        // ── OFF 30  U16  A_SUP_M_START1   (WORD U16) ─────────────────────
        TANK_REG(t, 30) = 0;

        // ── OFF 31  U16  A_SUP_H_START2   (WORD U16) ─────────────────────
        TANK_REG(t, 31) = 9;       // 09:00

        // ── OFF 32  U16  A_SUP_M_START2   (WORD U16) ─────────────────────
        TANK_REG(t, 32) = 0;

        // ── OFF 33  U16  A_SUP_H_START3   (WORD U16) ─────────────────────
        TANK_REG(t, 33) = 12;      // 12:00

        // ── OFF 34  U16  A_SUP_M_START3   (WORD U16) ─────────────────────
        TANK_REG(t, 34) = 0;

        // ── OFF 35  U16  A_SUP_H_START4   (WORD U16) ─────────────────────
        TANK_REG(t, 35) = 15;      // 15:00

        // ── OFF 36  U16  A_SUP_M_START4   (WORD U16) ─────────────────────
        TANK_REG(t, 36) = 0;

        // ── OFF 37  U16  B_SUP_H_START1   (WORD U16) ─────────────────────
        TANK_REG(t, 37) = 7;       // 07:00

        // ── OFF 38  U16  B_SUP_M_START1   (WORD U16) ─────────────────────
        TANK_REG(t, 38) = 30;      // 07:30

        // ── OFF 39  U16  B_SUP_H_START2   (WORD U16) ─────────────────────
        TANK_REG(t, 39) = 10;      // 10:30

        // ── OFF 40  U16  B_SUP_M_START2   (WORD U16) ─────────────────────
        TANK_REG(t, 40) = 30;

        // ── OFF 41  U16  B_SUP_H_START3   (WORD U16) ─────────────────────
        TANK_REG(t, 41) = 13;      // 13:30

        // ── OFF 42  U16  B_SUP_M_START3   (WORD U16) ─────────────────────
        TANK_REG(t, 42) = 30;

        // ── OFF 43  U16  B_SUP_H_START4   (WORD U16) ─────────────────────
        TANK_REG(t, 43) = 16;      // 16:30

        // ── OFF 44  U16  B_SUP_M_START4   (WORD U16) ─────────────────────
        TANK_REG(t, 44) = 30;

        // ── OFF 45  U16  A_SUP_H_STOP1    (WORD U16) ─────────────────────
        TANK_REG(t, 45) = 7;       // 07:00

        // ── OFF 46  U16  A_SUP_M_STOP1    (WORD U16) ─────────────────────
        TANK_REG(t, 46) = 0;

        // ── OFF 47  U16  A_SUP_H_STOP2    (WORD U16) ─────────────────────
        TANK_REG(t, 47) = 10;

        // ── OFF 48  U16  A_SUP_M_STOP2    (WORD U16) ─────────────────────
        TANK_REG(t, 48) = 0;

        // ── OFF 49  U16  A_SUP_H_STOP3    (WORD U16) ─────────────────────
        TANK_REG(t, 49) = 13;

        // ── OFF 50  U16  A_SUP_M_STOP3    (WORD U16) ─────────────────────
        TANK_REG(t, 50) = 0;

        // ── OFF 51  U16  A_SUP_H_STOP4    (WORD U16) ─────────────────────
        TANK_REG(t, 51) = 16;

        // ── OFF 52  U16  A_SUP_M_STOP4    (WORD U16) ─────────────────────
        TANK_REG(t, 52) = 0;

        // ── OFF 53  U16  B_SUP_H_STOP1    (WORD U16) ─────────────────────
        TANK_REG(t, 53) = 8;

        // ── OFF 54  U16  B_SUP_M_STOP1    (WORD U16) ─────────────────────
        TANK_REG(t, 54) = 30;

        // ── OFF 55  U16  B_SUP_H_STOP2    (WORD U16) ─────────────────────
        TANK_REG(t, 55) = 11;

        // ── OFF 56  U16  B_SUP_M_STOP2    (WORD U16) ─────────────────────
        TANK_REG(t, 56) = 30;

        // ── OFF 57  U16  B_SUP_H_STOP3    (WORD U16) ─────────────────────
        TANK_REG(t, 57) = 14;

        // ── OFF 58  U16  B_SUP_M_STOP3    (WORD U16) ─────────────────────
        TANK_REG(t, 58) = 30;

        // ── OFF 59  U16  B_SUP_H_STOP4    (WORD U16) ─────────────────────
        TANK_REG(t, 59) = 17;

        // ── OFF 60  U16  B_SUP_M_STOP4    (WORD U16) ─────────────────────
        TANK_REG(t, 60) = 30;

        // ── OFF 61  reserved ──────────────────────────────────────────────
        TANK_REG(t, 61) = 0x0000;

        // ── OFF 62,63  FLT32  AI0_HH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 62, (float)(t + 1) * 100.0f + 90.0f);  // e.g. 190.0

        // ── OFF 64,65  FLT32  AI0_HL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 64, (float)(t + 1) * 100.0f + 70.0f);

        // ── OFF 66,67  FLT32  AI0_LH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 66, (float)(t + 1) * 100.0f + 30.0f);

        // ── OFF 68,69  FLT32  AI0_LL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 68, (float)(t + 1) * 100.0f + 10.0f);

        // ── OFF 70,71  FLT32  AI1_HH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 70, (float)(t + 1) * 100.0f + 90.0f);

        // ── OFF 72,73  FLT32  AI1_HL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 72, (float)(t + 1) * 100.0f + 70.0f);

        // ── OFF 74,75  FLT32  AI1_LH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 74, (float)(t + 1) * 100.0f + 30.0f);

        // ── OFF 76,77  FLT32  AI1_LL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 76, (float)(t + 1) * 100.0f + 10.0f);

        // ── OFF 78,79  FLT32  AI2_HH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 78, (float)(t + 1) * 100.0f + 90.0f);

        // ── OFF 80,81  FLT32  AI2_HL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 80, (float)(t + 1) * 100.0f + 70.0f);

        // ── OFF 82,83  FLT32  AI2_LH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 82, (float)(t + 1) * 100.0f + 30.0f);

        // ── OFF 84,85  FLT32  AI2_LL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 84, (float)(t + 1) * 100.0f + 10.0f);

        // ── OFF 86,87  FLT32  AI3_HH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 86, (float)(t + 1) * 100.0f + 90.0f);

        // ── OFF 88,89  FLT32  AI3_HL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 88, (float)(t + 1) * 100.0f + 70.0f);

        // ── OFF 90,91  FLT32  AI3_LH (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 90, (float)(t + 1) * 100.0f + 30.0f);

        // ── OFF 92,93  FLT32  AI3_LL (CDAB) ──────────────────────────────
        TANK_SET_FLOAT(t, 92, (float)(t + 1) * 100.0f + 10.0f);

        // ── OFF 94-99  reserved zeros ─────────────────────────────────────
        TANK_REG(t, 94) = 0x0000;
        TANK_REG(t, 95) = 0x0000;
        TANK_REG(t, 96) = 0x0000;
        TANK_REG(t, 97) = 0x0000;
        TANK_REG(t, 98) = 0x0000;
        TANK_REG(t, 99) = 0x0000;

    } // end for each tank

    // ── Discrete inputs ────────────────────────────────────────────────────
    discrete_reg_params.discrete_input0 = 1;
    discrete_reg_params.discrete_input1 = 0;
    discrete_reg_params.discrete_input2 = 1;
    discrete_reg_params.discrete_input3 = 0;
    discrete_reg_params.discrete_input4 = 1;
    discrete_reg_params.discrete_input5 = 0;
    discrete_reg_params.discrete_input6 = 1;
    discrete_reg_params.discrete_input7 = 0;

    // ── Coils ──────────────────────────────────────────────────────────────
    coil_reg_params.coils_port0 = 0x55;
    coil_reg_params.coils_port1 = 0xAA;

    // ── Input registers ────────────────────────────────────────────────────
    input_reg_params.input_data0 = 1.12f;
    input_reg_params.input_data1 = 2.34f;
    input_reg_params.input_data2 = 3.56f;
    input_reg_params.input_data3 = 4.78f;
    input_reg_params.input_data4 = 5.90f;
    input_reg_params.input_data5 = 6.12f;
    input_reg_params.input_data6 = 7.34f;
    input_reg_params.input_data7 = 8.56f;
}

// ─────────────────────────────────────────────────────────────────────────────
// MQTT receive callback
// ─────────────────────────────────────────────────────────────────────────────
void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len)
{
    char topic_str[64] = {0};
    char data_str[256] = {0};
    snprintf(topic_str, sizeof(topic_str), "%.*s", topic_len, topic);
    snprintf(data_str,  sizeof(data_str),  "%.*s", data_len,  data);
    ESP_LOGI(TAG, "MQTT RX topic:%s data:%s", topic_str, data_str);

    if (strstr(data_str, "reset")) {
        ESP_LOGW(TAG, "Reset via MQTT");
        esp_restart();
    }
    if (strstr(data_str, "status")) {
        for (int t = 0; t < NUM_TANKS; t++) {
            ESP_LOGI(TAG, "Tank%d: STATUS=0x%04X AI0_LVL=%.2f AI0_HH=%.2f AI0_LL=%.2f",
                t + 1,
                TANK_REG(t, 0),
                TANK_GET_FLOAT(t, 15),
                TANK_GET_FLOAT(t, 62),
                TANK_GET_FLOAT(t, 68));
        }
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Slave task
// ─────────────────────────────────────────────────────────────────────────────
void slave_task(void *pvParameters)
{
    mb_param_info_t reg_info;
    mb_communication_info_t comm_info;
    mb_register_area_descriptor_t reg_area;

    esp_log_level_set(TAG, ESP_LOG_INFO);
    void *mbc_slave_handler = NULL;

    ESP_ERROR_CHECK(mbc_slave_init(MB_PORT_SERIAL_SLAVE, &mbc_slave_handler));

#if CONFIG_MB_COMM_MODE_ASCII
    comm_info.mode = MB_MODE_ASCII;
#elif CONFIG_MB_COMM_MODE_RTU
    comm_info.mode = MB_MODE_RTU;
#endif
    comm_info.slave_addr = MB_SLAVE_ADDR;
    comm_info.port       = MB_PORT_NUM;
    comm_info.baudrate   = MB_DEV_SPEED;
    comm_info.parity     = MB_PARITY_NONE;
    ESP_ERROR_CHECK(mbc_slave_setup((void *)&comm_info));

    // 1000 holding registers for all 10 tanks
    reg_area.type         = MB_PARAM_HOLDING;
    reg_area.start_offset = 0x0000;
    reg_area.address      = (void *)&holding_reg_params.reg[0];
    reg_area.size         = TOTAL_HOLDING_REGS * sizeof(uint16_t);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type         = MB_PARAM_INPUT;
    reg_area.start_offset = 0x0000;
    reg_area.address      = (void *)&input_reg_params;
    reg_area.size         = sizeof(input_reg_params_t);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type         = MB_PARAM_COIL;
    reg_area.start_offset = 0x0000;
    reg_area.address      = (void *)&coil_reg_params;
    reg_area.size         = sizeof(coil_reg_params);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    reg_area.type         = MB_PARAM_DISCRETE;
    reg_area.start_offset = 0x0000;
    reg_area.address      = (void *)&discrete_reg_params;
    reg_area.size         = sizeof(discrete_reg_params);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    setup_reg_data();

    ESP_ERROR_CHECK(mbc_slave_start());
    ESP_ERROR_CHECK(uart_set_pin(MB_PORT_NUM, CONFIG_MB_UART_TXD,
                                 CONFIG_MB_UART_RXD, CONFIG_MB_UART_RTS,
                                 UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_set_mode(MB_PORT_NUM, UART_MODE_RS485_HALF_DUPLEX));

    ESP_LOGI(TAG, "Slave ready — addr:%d  1000 regs (10 tanks x 100)", MB_SLAVE_ADDR);
    ESP_LOGI(TAG, "QModMaster: SlaveAddr=%d FC03 StartAddr=0 NumRegs=100 Format=U16/Float ByteOrder=CDAB", MB_SLAVE_ADDR);

    while (1) {
    (void)mbc_slave_check_event(MB_READ_WRITE_MASK);
    ESP_ERROR_CHECK_WITHOUT_ABORT(
        mbc_slave_get_param_info(&reg_info, MB_PAR_INFO_GET_TOUT));

    const char *rw = (reg_info.type & MB_READ_MASK) ? "RD" : "WR";

    if (reg_info.type & (MB_EVENT_HOLDING_REG_WR | MB_EVENT_HOLDING_REG_RD)) {
        // ── Read shared data atomically ───────────────────────────────
        portENTER_CRITICAL(&param_lock);
        unsigned addr = (unsigned)reg_info.mb_offset;
        int tank      = (int)(addr / REGS_PER_TANK);
        int off       = (int)(addr % REGS_PER_TANK);
        uint16_t val  = (addr < TOTAL_HOLDING_REGS) ? TANK_REG(tank, off) : 0;
        portEXIT_CRITICAL(&param_lock);

        // ── Log outside critical section ──────────────────────────────
        ESP_LOGI(TAG, "HOLD %s addr:%u tank:%d off:%d val:0x%04X sz:%u",
                 rw, addr, tank + 1, off, val, (unsigned)reg_info.size);

    } else if (reg_info.type & MB_EVENT_INPUT_REG_RD) {
        ESP_LOGI(TAG, "INPUT RD addr:%u sz:%u",
                 (unsigned)reg_info.mb_offset, (unsigned)reg_info.size);

    } else if (reg_info.type & MB_EVENT_DISCRETE_RD) {
        ESP_LOGI(TAG, "DISCRETE RD addr:%u sz:%u",
                 (unsigned)reg_info.mb_offset, (unsigned)reg_info.size);

    } else if (reg_info.type & (MB_EVENT_COILS_RD | MB_EVENT_COILS_WR)) {
        ESP_LOGI(TAG, "COILS %s addr:%u sz:%u",
                 rw, (unsigned)reg_info.mb_offset, (unsigned)reg_info.size);
    }
}
}
