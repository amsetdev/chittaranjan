#include <string.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/portmacro.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "cJSON.h"
#include "mbcontroller.h"

#include "slave.h"
#include "mqtt.h"

static const char *TAG = "SLAVE";

#define START_ADDR          1001
#define TANK_OFFSET         sizeof(tank_registers_t)

// Modbus slave configuration
#define MB_SLAVE_ADDR       1               // RS485 slave address (1–247)
#define MB_PORT_NUM         UART_NUM_1      // UART port wired to the RS485 transceiver
#define MB_DEV_SPEED        MB_DEVICE_SPEED // 115200 baud (from esp_modbus_common.h)

// Event mask aliases missing from esp-modbus headers
#define MB_READ_MASK        (MB_EVENT_HOLDING_REG_RD | MB_EVENT_INPUT_REG_RD | \
                             MB_EVENT_COILS_RD       | MB_EVENT_DISCRETE_RD)
#define MB_READ_WRITE_MASK  (MB_READ_MASK | MB_EVENT_HOLDING_REG_WR | \
                             MB_EVENT_COILS_WR)

// ── Global register instances (declared extern in slave.h) ───────────────────
holding_reg_params_t  holding_reg_params  = {0};

// ── Critical-section lock shared between Modbus task and MQTT callback ───────
static portMUX_TYPE param_lock = portMUX_INITIALIZER_UNLOCKED;


// ═════════════════════════════════════════════════════════════════════════════
//  JSON → register helpers
// ═════════════════════════════════════════════════════════════════════════════

static bool get_u16(const cJSON *vals, const char *key, uint16_t *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(vals, key);
    if (!cJSON_IsNumber(item)) return false;
    *out = (uint16_t)item->valueint;
    return true;
}

static bool get_float(const cJSON *vals, const char *key, float *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(vals, key);
    if (!cJSON_IsNumber(item)) return false;
    *out = (float)item->valuedouble;
    return true;
}



// ═════════════════════════════════════════════════════════════════════════════
//  Map JSON "values" object → tank_registers_t fields
// ═════════════════════════════════════════════════════════════════════════════

static void update_tank_registers(int tank_idx, const cJSON *values)
{
    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];

    portENTER_CRITICAL(&param_lock);

    // ── Integer registers ─────────────────────────────────────────────────────
    get_u16(values, "REG_1",               &t->REG_1);
    get_u16(values, "REG_2",               &t->REG_2);
    get_u16(values, "REG_3",               &t->REG_3);
    get_u16(values, "bmA1A_LOD_VLV_STS",   &t->bmA1A_LOD_VLV_STS);
    get_u16(values, "bmA1A_SUP_VLV_STS",   &t->bmA1A_SUP_VLV_STS);
    get_u16(values, "bmA1B_LOD_VLV_STS",   &t->bmA1B_LOD_VLV_STS);
    get_u16(values, "bmA1B_SUP_VLV_STS",   &t->bmA1B_SUP_VLV_STS);
    get_u16(values, "A1_almAI1_LVL_STS",   &t->A1_almAI1_LVL_STS);
    get_u16(values, "A1_almAI2_LVL_STS",   &t->A1_almAI2_LVL_STS);
    get_u16(values, "A1_almAI3_LVL_STS",   &t->A1_almAI3_LVL_STS);
    get_u16(values, "A1_almAI4_LVL_STS",   &t->A1_almAI4_LVL_STS);
    get_u16(values, "REG_4",               &t->REG_4);
    get_u16(values, "A1_almDELAY_TIME_S",  &t->A1_almDELAY_TIME_S);
    get_u16(values, "A1_lvl_DELAY_TIME_S", &t->A1_lvl_DELAY_TIME_S);
    get_u16(values, "A1A_SUP_H_START1",    &t->A1A_SUP_H_START1);
    get_u16(values, "A1A_SUP_M_START1",    &t->A1A_SUP_M_START1);
    get_u16(values, "A1A_SUP_H_START2",    &t->A1A_SUP_H_START2);
    get_u16(values, "A1A_SUP_M_START2",    &t->A1A_SUP_M_START2);
    get_u16(values, "A1A_SUP_H_START3",    &t->A1A_SUP_H_START3);
    get_u16(values, "A1A_SUP_M_START3",    &t->A1A_SUP_M_START3);
    get_u16(values, "A1A_SUP_H_START4",    &t->A1A_SUP_H_START4);
    get_u16(values, "A1A_SUP_M_START4",    &t->A1A_SUP_M_START4);
    get_u16(values, "A1B_SUP_H_START1",    &t->A1B_SUP_H_START1);
    get_u16(values, "A1B_SUP_M_START1",    &t->A1B_SUP_M_START1);
    get_u16(values, "A1B_SUP_H_START2",    &t->A1B_SUP_H_START2);
    get_u16(values, "A1B_SUP_M_START2",    &t->A1B_SUP_M_START2);
    get_u16(values, "A1B_SUP_H_START3",    &t->A1B_SUP_H_START3);
    get_u16(values, "A1B_SUP_M_START3",    &t->A1B_SUP_M_START3);
    get_u16(values, "A1B_SUP_H_START4",    &t->A1B_SUP_H_START4);
    get_u16(values, "A1B_SUP_M_START4",    &t->A1B_SUP_M_START4);
    get_u16(values, "A1A_SUP_H_STOP1",     &t->A1A_SUP_H_STOP1);
    get_u16(values, "A1A_SUP_M_STOP1",     &t->A1A_SUP_M_STOP1);
    get_u16(values, "A1A_SUP_H_STOP2",     &t->A1A_SUP_H_STOP2);
    get_u16(values, "A1A_SUP_M_STOP2",     &t->A1A_SUP_M_STOP2);
    get_u16(values, "A1A_SUP_H_STOP3",     &t->A1A_SUP_H_STOP3);
    get_u16(values, "A1A_SUP_M_STOP3",     &t->A1A_SUP_M_STOP3);
    get_u16(values, "A1A_SUP_H_STOP4",     &t->A1A_SUP_H_STOP4);
    get_u16(values, "A1A_SUP_M_STOP4",     &t->A1A_SUP_M_STOP4);
    get_u16(values, "A1B_SUP_H_STOP1",     &t->A1B_SUP_H_STOP1);
    get_u16(values, "A1B_SUP_M_STOP1",     &t->A1B_SUP_M_STOP1);
    get_u16(values, "A1B_SUP_H_STOP2",     &t->A1B_SUP_H_STOP2);
    get_u16(values, "A1B_SUP_M_STOP2",     &t->A1B_SUP_M_STOP2);
    get_u16(values, "A1B_SUP_H_STOP3",     &t->A1B_SUP_H_STOP3);
    get_u16(values, "A1B_SUP_M_STOP3",     &t->A1B_SUP_M_STOP3);
    get_u16(values, "A1B_SUP_H_STOP4",     &t->A1B_SUP_H_STOP4);
    get_u16(values, "A1B_SUP_M_STOP4",     &t->A1B_SUP_M_STOP4);

    // ── Float alarm thresholds ────────────────────────────────────────────────
    get_float(values, "AI0_A1A_HH",  &t->AI0_A1A_HH);
    get_float(values, "AI0_A1A_HL",  &t->AI0_A1A_HL);
    get_float(values, "AI0_A1A_LH",  &t->AI0_A1A_LH);
    get_float(values, "AI0_A1A_LL",  &t->AI0_A1A_LL);
    get_float(values, "AI1_A1B_HH",  &t->AI1_A1B_HH);
    get_float(values, "AI1_A1B_HL",  &t->AI1_A1B_HL);
    get_float(values, "AI1_A1B_LH",  &t->AI1_A1B_LH);
    get_float(values, "AI1_A1B_LL",  &t->AI1_A1B_LL);
    get_float(values, "AI2_A1_HH",   &t->AI2_A1_HH);
    get_float(values, "AI2_A1_HL",   &t->AI2_A1_HL);
    get_float(values, "AI2_A1_LH",   &t->AI2_A1_LH);
    get_float(values, "AI2_A1_LL",   &t->AI2_A1_LL);
    get_float(values, "AI3_A1_HH",   &t->AI3_A1_HH);
    get_float(values, "AI3_A1_HL",   &t->AI3_A1_HL);
    get_float(values, "AI3_A1_LH",   &t->AI3_A1_LH);
    get_float(values, "AI3_A1_LL",   &t->AI3_A1_LL);

    // ── Float live levels ─────────────────────────────────────────────────────
    get_float(values, "AI0_A1A_LVL",   &t->AI0_A1A_LVL);
    get_float(values, "AI1_A1B_LVL",   &t->AI1_A1B_LVL);
    get_float(values, "AI2_SCALED_A1", &t->AI2_SCALED_A1);
    get_float(values, "AI3_SCALED_A1", &t->AI3_SCALED_A1);

    portEXIT_CRITICAL(&param_lock);

    ESP_LOGI(TAG, "Tank[%d] registers updated from MQTT", tank_idx);
}


// ═════════════════════════════════════════════════════════════════════════════
//  Initial register setup (called once before mbc_slave_start)
// ═════════════════════════════════════════════════════════════════════════════

static void setup_reg_data(void)
{
    memset(&holding_reg_params, 0, sizeof(holding_reg_params));
    ESP_LOGI(TAG, "Holding registers zeroed — waiting for MQTT data");
}


// ═════════════════════════════════════════════════════════════════════════════
//  Topic → tank index resolver
//  "telemetry/tank_1" → 0,  "telemetry/tank_2" → 1, etc.
// ═════════════════════════════════════════════════════════════════════════════

static int topic_to_tank_index(const char *topic, int topic_len)
{
    // Expected format: telemetry/tank_N  (N = 1..10)
    const char prefix[] = "telemetry/tank_";
    int prefix_len = (int)sizeof(prefix) - 1;

    if (topic_len <= prefix_len) return -1;
    if (memcmp(topic, prefix, prefix_len) != 0) return -1;

    // Parse the number after the prefix
    char num_buf[4] = {0};
    int  num_len    = topic_len - prefix_len;
    if (num_len > 2) return -1;                  // >10 tanks not supported
    memcpy(num_buf, topic + prefix_len, num_len);
    int n = atoi(num_buf);
    if (n < 1 || n > NUM_TANKS) return -1;
    return n - 1;   // zero-based
}

// ═════════════════════════════════════════════════════════════════════════════
//  mqtt_data_received  (overrides weak default in mqtt.c)
// ═════════════════════════════════════════════════════════════════════════════

void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len)
{
    ESP_LOGI(TAG, "MQTT RX topic:%.*s  len=%d", topic_len, topic, data_len);

    // ── Resolve tank index from topic ─────────────────────────────────────────
    int tank_idx = topic_to_tank_index(topic, topic_len);
    if (tank_idx < 0) {
        ESP_LOGW(TAG, "Unknown topic — ignoring");
        return;
    }

    // ── Parse JSON ────────────────────────────────────────────────────────────
    cJSON *root = cJSON_ParseWithLength(data, (size_t)data_len);
    if (!root) {
        const char *err = cJSON_GetErrorPtr();
        ESP_LOGE(TAG, "JSON parse error near: %.30s", err ? err : "?");
        return;
    }

    // ── Extract timestamp (optional) ──────────────────────────────────────────
    cJSON *ts_item = cJSON_GetObjectItemCaseSensitive(root, "ts");
    if (cJSON_IsNumber(ts_item)) {
        ESP_LOGI(TAG, "Payload timestamp: %lld ms", (long long)ts_item->valuedouble);
    }

    // ── Extract values object ─────────────────────────────────────────────────
    cJSON *values = cJSON_GetObjectItemCaseSensitive(root, "values");
    if (!cJSON_IsObject(values)) {
        ESP_LOGE(TAG, "No 'values' object in payload");
        cJSON_Delete(root);
        return;
    }

    // ── Write registers ───────────────────────────────────────────────────────
    update_tank_registers(tank_idx, values);

    // ── Always free cJSON tree to avoid heap leak ─────────────────────────────
    cJSON_Delete(root);
}

// ═════════════════════════════════════════════════════════════════════════════
//  slave_task  — Modbus slave main loop
// ═════════════════════════════════════════════════════════════════════════════
void slave_task(void *pvParameters)
{
    mb_param_info_t reg_info;
    mb_communication_info_t comm_info;
    mb_register_area_descriptor_t reg_area;

    esp_log_level_set(TAG, ESP_LOG_INFO);
    void* mbc_slave_handler = NULL;

    ESP_ERROR_CHECK(mbc_slave_init(MB_PORT_SERIAL_SLAVE, &mbc_slave_handler));

#if CONFIG_MB_COMM_MODE_ASCII
    comm_info.mode = MB_MODE_ASCII;
#elif CONFIG_MB_COMM_MODE_RTU
    comm_info.mode = MB_MODE_RTU;
#endif
    comm_info.slave_addr = MB_SLAVE_ADDR;
    comm_info.port = MB_PORT_NUM;
    comm_info.baudrate = MB_DEV_SPEED;
    comm_info.parity = MB_PARITY_NONE;
    ESP_ERROR_CHECK(mbc_slave_setup((void*)&comm_info));

    reg_area.type = MB_PARAM_HOLDING;
    reg_area.start_offset = START_ADDR;
    reg_area.address = (void*)&holding_reg_params;
    reg_area.size = sizeof(holding_reg_params);
    ESP_ERROR_CHECK(mbc_slave_set_descriptor(reg_area));

    setup_reg_data();

    ESP_ERROR_CHECK(mbc_slave_start());

    ESP_ERROR_CHECK(uart_set_pin(MB_PORT_NUM, CONFIG_MB_UART_TXD,
                            CONFIG_MB_UART_RXD, CONFIG_MB_UART_RTS,
                            UART_PIN_NO_CHANGE));
    ESP_ERROR_CHECK(uart_set_mode(MB_PORT_NUM, UART_MODE_RS485_HALF_DUPLEX));

    ESP_LOGI(TAG, "Modbus slave stack initialized.");
    ESP_LOGI(TAG, "Start modbus test...");

    while (1) {
        (void)mbc_slave_check_event(MB_READ_WRITE_MASK);
        ESP_ERROR_CHECK_WITHOUT_ABORT(mbc_slave_get_param_info(&reg_info, MB_PAR_INFO_TOUT));
        const char* rw_str = (reg_info.type & MB_READ_MASK) ? "READ" : "WRITE";

        if (reg_info.type & (MB_EVENT_HOLDING_REG_WR | MB_EVENT_HOLDING_REG_RD)) {
            ESP_LOGI(TAG, "HOLDING %s (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            rw_str, reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);

            // if (reg_info.address == (uint8_t*)&holding_reg_params.holding_data0) {  // OLD
            if (reg_info.address == (uint8_t*)&holding_reg_params.tanks[0].REG_1) {
                portENTER_CRITICAL(&param_lock);
                holding_reg_params.tanks[0].REG_1 += (uint16_t)1;
                portEXIT_CRITICAL(&param_lock);
            }
        } else if (reg_info.type & MB_EVENT_INPUT_REG_RD) {
            ESP_LOGI(TAG, "INPUT READ (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp, (unsigned)reg_info.mb_offset,
                            (unsigned)reg_info.type, (uint32_t)reg_info.address,
                            (unsigned)reg_info.size);
        } else if (reg_info.type & MB_EVENT_DISCRETE_RD) {
            ESP_LOGI(TAG, "DISCRETE READ (%" PRIu32 " us): ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp, (unsigned)reg_info.mb_offset,
                            (unsigned)reg_info.type, (uint32_t)reg_info.address,
                            (unsigned)reg_info.size);
        } else if (reg_info.type & (MB_EVENT_COILS_RD | MB_EVENT_COILS_WR)) {
            ESP_LOGI(TAG, "COILS %s (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            rw_str, reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);
        }
    }

    // Never reached
    ESP_ERROR_CHECK(mbc_slave_destroy());
}

