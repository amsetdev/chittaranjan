/**
 * @file slave.c
 * @brief Modbus RTU slave implementation with MQTT-to-register bridging.
 *
 * Implements the Modbus slave FreeRTOS task, MQTT telemetry/alert payload
 * parsing (both JSON and binary formats), NVS persistence of settable
 * registers, per-tank telemetry watchdog, and Modbus write-back publishing.
 */

#include <string.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/portmacro.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "cJSON.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "mbcontroller.h"

#include "slave.h"
#include "mqtt.h"

static const char *TAG = "SLAVE";

#define START_ADDR          1000
#define TANK_OFFSET         sizeof(tank_registers_t)
#define REGS_PER_TANK       (sizeof(tank_registers_t) / 2)  // 100 registers

// Modbus slave configuration — pulled from menuconfig (Kconfig)
#define MB_SLAVE_ADDR       CONFIG_MB_SLAVE_ADDR
#define MB_PORT_NUM         CONFIG_MB_UART_PORT_NUM
#define MB_DEV_SPEED        CONFIG_MB_UART_BAUD_RATE

// Event mask aliases missing from esp-modbus headers
#define MB_READ_MASK        (MB_EVENT_HOLDING_REG_RD | MB_EVENT_INPUT_REG_RD | \
                             MB_EVENT_COILS_RD       | MB_EVENT_DISCRETE_RD)
#define MB_READ_WRITE_MASK  (MB_READ_MASK | MB_EVENT_HOLDING_REG_WR | \
                             MB_EVENT_COILS_WR)

// ── Global register instances (declared extern in slave.h) ───────────────────
holding_reg_params_t  holding_reg_params  = {0};

// ── Critical-section lock shared between Modbus task and MQTT callback ───────
static portMUX_TYPE param_lock = portMUX_INITIALIZER_UNLOCKED;

// ── Per-tank telemetry watchdog ──────────────────────────────────────────────
#define TANK_TIMEOUT_MS     (5 * 60 * 1000)   // 5 minutes
#define WATCHDOG_CHECK_MS   (30 * 1000)        // check every 30 seconds

static TickType_t tank_last_rx[NUM_TANKS] = {0};  // last telemetry tick per tank

// ── NVS namespace for persisted settable registers ─────────────────────────
#define NVS_NAMESPACE   "tank_cfg"

/**
 * @brief Persist the settable register region of a tank to NVS.
 *
 * Saves the memory region from A1_almDELAY_TIME_S through AI3_A1_LL
 * as a binary blob under the key "tank_N" in the "tank_cfg" NVS namespace.
 *
 * @param[in] tank_idx Zero-based tank index (0 to NUM_TANKS-1).
 */
static void nvs_save_tank_settings(int tank_idx)
{
    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];
    const void *src = (const uint8_t *)t + TANK_NVS_OFFSET;

    char key[12];
    snprintf(key, sizeof(key), "tank_%d", tank_idx);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS open failed: %s", esp_err_to_name(err));
        return;
    }

    err = nvs_set_blob(h, key, src, TANK_NVS_SIZE);
    if (err == ESP_OK) {
        err = nvs_commit(h);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS save tank[%d] failed: %s", tank_idx, esp_err_to_name(err));
    } else {
        ESP_LOGI(TAG, "NVS saved tank[%d] settings (%u bytes)", tank_idx, (unsigned)TANK_NVS_SIZE);
    }
    nvs_close(h);
}

/**
 * @brief Load the settable register region of a tank from NVS.
 *
 * Reads the "tank_N" blob from the "tank_cfg" NVS namespace and copies it
 * into the in-memory tank register struct. If no blob is found, the
 * existing (zeroed) defaults are retained.
 *
 * @param[in] tank_idx Zero-based tank index (0 to NUM_TANKS-1).
 */
static void nvs_load_tank_settings(int tank_idx)
{
    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];
    void *dst = (uint8_t *)t + TANK_NVS_OFFSET;

    char key[12];
    snprintf(key, sizeof(key), "tank_%d", tank_idx);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS open for tank[%d]: %s (using defaults)", tank_idx, esp_err_to_name(err));
        return;
    }

    size_t len = TANK_NVS_SIZE;
    err = nvs_get_blob(h, key, dst, &len);
    if (err == ESP_OK && len == TANK_NVS_SIZE) {
        ESP_LOGI(TAG, "NVS loaded tank[%d] settings (%u bytes)", tank_idx, (unsigned)len);
    } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "NVS no saved data for tank[%d] (using defaults)", tank_idx);
    } else {
        ESP_LOGE(TAG, "NVS load tank[%d] failed: %s", tank_idx, esp_err_to_name(err));
    }
    nvs_close(h);
}

/**
 * @brief Dump current register values and compare with NVS-stored values for a tank.
 *
 * Logs all live telemetry registers (REG_1..4, valve/alarm statuses, float levels)
 * and all NVS-persisted settable registers (delay times, supply schedules, alarm
 * thresholds). Then reads the raw NVS blob and reports whether it matches the
 * in-memory state, including the byte offset of the first mismatch if any.
 *
 * @param[in] tank_idx Zero-based tank index (0 to NUM_TANKS-1).
 */
void debug_dump_tank(int tank_idx)
{
    if (tank_idx < 0 || tank_idx >= NUM_TANKS) {
        ESP_LOGE(TAG, "Invalid tank index: %d", tank_idx);
        return;
    }

    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];

    ESP_LOGI(TAG, "════════ TANK[%d] CURRENT REGISTER VALUES ════════", tank_idx);

    // Non-settable (live / telemetry)
    ESP_LOGI(TAG, "  [LIVE] REG_1=%u  REG_2=%u  REG_3=%u  REG_4=%u",
             t->REG_1, t->REG_2, t->REG_3, t->REG_4);
    ESP_LOGI(TAG, "  [LIVE] RW_SWAP3=%u", t->A1_RW_SWAP3);
    ESP_LOGI(TAG, "  [LIVE] bmA1A_LOD=%u  bmA1A_SUP=%u  bmA1B_LOD=%u  bmA1B_SUP=%u",
             t->bmA1A_LOD_VLV_STS, t->bmA1A_SUP_VLV_STS,
             t->bmA1B_LOD_VLV_STS, t->bmA1B_SUP_VLV_STS);
    ESP_LOGI(TAG, "  [LIVE] almAI1=%u  almAI2=%u  almAI3=%u  almAI4=%u",
             t->A1_almAI1_LVL_STS, t->A1_almAI2_LVL_STS,
             t->A1_almAI3_LVL_STS, t->A1_almAI4_LVL_STS);
    ESP_LOGI(TAG, "  [LIVE] AI0_LVL=%.2f  AI1_LVL=%.2f  AI2=%.2f  AI3=%.2f",
             t->AI0_A1A_LVL, t->AI1_A1B_LVL, t->AI2_SCALED_A1, t->AI3_SCALED_A1);

    // Settable (NVS-persisted)
    ESP_LOGI(TAG, "  [NVS] almDELAY=%u  lvlDELAY=%u",
             t->A1_almDELAY_TIME_S, t->A1_lvl_DELAY_TIME_S);
    ESP_LOGI(TAG, "  [NVS] A1A_SUP START: %u:%u  %u:%u  %u:%u  %u:%u",
             t->A1A_SUP_H_START1, t->A1A_SUP_M_START1,
             t->A1A_SUP_H_START2, t->A1A_SUP_M_START2,
             t->A1A_SUP_H_START3, t->A1A_SUP_M_START3,
             t->A1A_SUP_H_START4, t->A1A_SUP_M_START4);
    ESP_LOGI(TAG, "  [NVS] A1B_SUP START: %u:%u  %u:%u  %u:%u  %u:%u",
             t->A1B_SUP_H_START1, t->A1B_SUP_M_START1,
             t->A1B_SUP_H_START2, t->A1B_SUP_M_START2,
             t->A1B_SUP_H_START3, t->A1B_SUP_M_START3,
             t->A1B_SUP_H_START4, t->A1B_SUP_M_START4);
    ESP_LOGI(TAG, "  [NVS] A1A_SUP STOP:  %u:%u  %u:%u  %u:%u  %u:%u",
             t->A1A_SUP_H_STOP1, t->A1A_SUP_M_STOP1,
             t->A1A_SUP_H_STOP2, t->A1A_SUP_M_STOP2,
             t->A1A_SUP_H_STOP3, t->A1A_SUP_M_STOP3,
             t->A1A_SUP_H_STOP4, t->A1A_SUP_M_STOP4);
    ESP_LOGI(TAG, "  [NVS] A1B_SUP STOP:  %u:%u  %u:%u  %u:%u  %u:%u",
             t->A1B_SUP_H_STOP1, t->A1B_SUP_M_STOP1,
             t->A1B_SUP_H_STOP2, t->A1B_SUP_M_STOP2,
             t->A1B_SUP_H_STOP3, t->A1B_SUP_M_STOP3,
             t->A1B_SUP_H_STOP4, t->A1B_SUP_M_STOP4);
    ESP_LOGI(TAG, "  [NVS] AI0 HH=%.2f HL=%.2f LH=%.2f LL=%.2f",
             t->AI0_A1A_HH, t->AI0_A1A_HL, t->AI0_A1A_LH, t->AI0_A1A_LL);
    ESP_LOGI(TAG, "  [NVS] AI1 HH=%.2f HL=%.2f LH=%.2f LL=%.2f",
             t->AI1_A1B_HH, t->AI1_A1B_HL, t->AI1_A1B_LH, t->AI1_A1B_LL);
    ESP_LOGI(TAG, "  [NVS] AI2 HH=%.2f HL=%.2f LH=%.2f LL=%.2f",
             t->AI2_A1_HH, t->AI2_A1_HL, t->AI2_A1_LH, t->AI2_A1_LL);
    ESP_LOGI(TAG, "  [NVS] AI3 HH=%.2f HL=%.2f LH=%.2f LL=%.2f",
             t->AI3_A1_HH, t->AI3_A1_HL, t->AI3_A1_LH, t->AI3_A1_LL);

    // Now read NVS blob separately and compare
    uint8_t nvs_buf[TANK_NVS_SIZE] = {0};
    char key[12];
    snprintf(key, sizeof(key), "tank_%d", tank_idx);

    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "  [NVS RAW] No NVS data (namespace not found)");
        return;
    }

    size_t len = TANK_NVS_SIZE;
    err = nvs_get_blob(h, key, nvs_buf, &len);
    nvs_close(h);

    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "  [NVS RAW] No saved blob for tank[%d]", tank_idx);
        return;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "  [NVS RAW] Read error: %s", esp_err_to_name(err));
        return;
    }

    // Compare NVS blob with current in-memory settable region
    const uint8_t *mem = (const uint8_t *)t + TANK_NVS_OFFSET;
    if (memcmp(mem, nvs_buf, TANK_NVS_SIZE) == 0) {
        ESP_LOGI(TAG, "  [NVS RAW] NVS matches current registers ✓");
    } else {
        ESP_LOGW(TAG, "  [NVS RAW] NVS DIFFERS from current registers!");
        // Show first differing byte offset
        for (size_t i = 0; i < TANK_NVS_SIZE; i++) {
            if (mem[i] != nvs_buf[i]) {
                ESP_LOGW(TAG, "  [NVS RAW] First diff at byte %u: mem=0x%02X nvs=0x%02X",
                         (unsigned)i, mem[i], nvs_buf[i]);
                break;
            }
        }
    }
}

// ═════════════════════════════════════════════════════════════════════════════
//  Float word-swap: store float as big-endian word order for Modbus
//  ESP32 (LE): [LO_word] [HI_word]  →  Modbus (BE): [HI_word] [LO_word]
// ═════════════════════════════════════════════════════════════════════════════

/**
 * @brief Store a float in big-endian word order for Modbus compatibility.
 *
 * ESP32 stores floats as [LO_word][HI_word] (little-endian). Modbus expects
 * [HI_word][LO_word]. This function swaps the two 16-bit words.
 *
 * @param[out] dst Pointer to the destination float (will contain swapped words).
 * @param[in]  val The native float value to store.
 */
static void store_float_be(float *dst, float val)
{
    uint16_t words[2];
    memcpy(words, &val, 4);
    uint16_t tmp = words[0];
    words[0] = words[1];
    words[1] = tmp;
    memcpy(dst, words, 4);
}

// ═════════════════════════════════════════════════════════════════════════════
//  JSON → register helpers
// ═════════════════════════════════════════════════════════════════════════════

/**
 * @brief Extract a uint16 value from a cJSON object by key.
 *
 * @param[in]  vals cJSON object containing numeric fields.
 * @param[in]  key  JSON key name to look up.
 * @param[out] out  Pointer to store the extracted uint16 value.
 * @return true if the key was found and is a number, false otherwise.
 */
static bool get_u16(const cJSON *vals, const char *key, uint16_t *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(vals, key);
    if (!cJSON_IsNumber(item)) return false;
    *out = (uint16_t)item->valueint;
    return true;
}

/**
 * @brief Extract a float value from a cJSON object and store in BE word order.
 *
 * @param[in]  vals cJSON object containing numeric fields.
 * @param[in]  key  JSON key name to look up.
 * @param[out] out  Pointer to store the float in Modbus BE word order.
 * @return true if the key was found and is a number, false otherwise.
 */
static bool get_float(const cJSON *vals, const char *key, float *out)
{
    const cJSON *item = cJSON_GetObjectItemCaseSensitive(vals, key);
    if (!cJSON_IsNumber(item)) return false;
    store_float_be(out, (float)item->valuedouble);
    return true;
}



// ═════════════════════════════════════════════════════════════════════════════
//  Binary payload → tank_registers_t
//  Layout: 46 × uint16 (LE) then 20 × float (LE), no padding — 172 bytes
// ═════════════════════════════════════════════════════════════════════════════

#define BINARY_HEADER_SIZE  8     // 8-byte timestamp header
#define BINARY_DATA_SIZE    174   // 47*2 + 20*4
#define BINARY_PAYLOAD_SIZE (BINARY_HEADER_SIZE + BINARY_DATA_SIZE)  // 182

#define BINARY_ALERT_SIZE   18    // 9*2 
#define BINARY_ALERT_PAYLOAD_SIZE (BINARY_HEADER_SIZE + BINARY_ALERT_SIZE)  // 26

/**
 * @brief Update alert status registers for a tank from a binary MQTT payload.
 *
 * Expects an 8-byte timestamp header followed by 9 x uint16 alert registers
 * (REG_1, valve statuses, and alarm level statuses). Updates are performed
 * inside a critical section to avoid races with the Modbus slave task.
 *
 * @param[in] tank_idx Zero-based tank index.
 * @param[in] bin      Pointer to the raw binary payload.
 * @param[in] len      Length of the payload in bytes.
 */
static void update_alert_from_binary(int tank_idx, const uint8_t *bin, int len)
{
    if (len < BINARY_ALERT_PAYLOAD_SIZE) {
        ESP_LOGE(TAG, "Alert binary payload too short: %d (expected %d)", len, BINARY_ALERT_PAYLOAD_SIZE);
        return;
    }

    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];
    const uint8_t *p = bin + BINARY_HEADER_SIZE;  // skip 8-byte timestamp header

    portENTER_CRITICAL(&param_lock);

    // ── Alert status registers (9 × uint16) ─────────────────────────────────
    #define RD_ALERT_U16(dst) do { memcpy(&(dst), p, 2); p += 2; } while(0)
    RD_ALERT_U16(t->REG_1);

    RD_ALERT_U16(t->bmA1A_LOD_VLV_STS);
    RD_ALERT_U16(t->bmA1A_SUP_VLV_STS);
    RD_ALERT_U16(t->bmA1B_LOD_VLV_STS);
    RD_ALERT_U16(t->bmA1B_SUP_VLV_STS);
    RD_ALERT_U16(t->A1_almAI1_LVL_STS);
    RD_ALERT_U16(t->A1_almAI2_LVL_STS);
    RD_ALERT_U16(t->A1_almAI3_LVL_STS);
    RD_ALERT_U16(t->A1_almAI4_LVL_STS);

    portEXIT_CRITICAL(&param_lock);
    #undef RD_ALERT_U16

    ESP_LOGI(TAG, "Tank[%d] updated from binary (%d bytes)", tank_idx, len);
    ESP_LOGI(TAG, "  REG_1=%u REG_2=%u REG_3=%u REG_4=%u RW_SWAP3=%u",
             t->REG_1, t->REG_2, t->REG_3, t->REG_4, t->A1_RW_SWAP3);
    ESP_LOGI(TAG, "  bmA1A_LOD=%u bmA1A_SUP=%u bmA1B_LOD=%u bmA1B_SUP=%u",
             t->bmA1A_LOD_VLV_STS, t->bmA1A_SUP_VLV_STS,
             t->bmA1B_LOD_VLV_STS, t->bmA1B_SUP_VLV_STS);
    ESP_LOGI(TAG, "  almAI1=%u almAI2=%u almAI3=%u almAI4=%u",
             t->A1_almAI1_LVL_STS, t->A1_almAI2_LVL_STS,
             t->A1_almAI3_LVL_STS, t->A1_almAI4_LVL_STS);
}

/**
 * @brief Update all tank registers from a binary MQTT telemetry payload.
 *
 * Expects an 8-byte timestamp header followed by 47 x uint16 integer registers
 * and 20 x float values (16 alarm thresholds + 4 live levels). Floats are
 * word-swapped to big-endian order for Modbus. Updates are performed inside
 * a critical section.
 *
 * @param[in] tank_idx Zero-based tank index.
 * @param[in] bin      Pointer to the raw binary payload (min 182 bytes).
 * @param[in] len      Length of the payload in bytes.
 */
static void update_tank_from_binary(int tank_idx, const uint8_t *bin, int len)
{
    if (len < BINARY_PAYLOAD_SIZE) {
        ESP_LOGE(TAG, "Binary payload too short: %d (expected %d)", len, BINARY_PAYLOAD_SIZE);
        return;
    }

    tank_registers_t *t = &holding_reg_params.tanks[tank_idx];
    const uint8_t *p = bin + BINARY_HEADER_SIZE;  // skip 8-byte timestamp header

    // ── Helper macros ──────────────────────────────────────────────────────────
    #define RD_U16(dst) do { memcpy(&(dst), p, 2); p += 2; } while(0)
    #define RD_F32(dst) do {                                    \
        float _tmp; memcpy(&_tmp, p, 4); p += 4;               \
        store_float_be(&(dst), _tmp);                           \
    } while(0)

    portENTER_CRITICAL(&param_lock);

    // ── Integer registers (46 × uint16, same order as JSON keys) ──────────────
    RD_U16(t->REG_1);
    RD_U16(t->REG_2);
    RD_U16(t->REG_3);
    RD_U16(t->bmA1A_LOD_VLV_STS);
    RD_U16(t->bmA1A_SUP_VLV_STS);
    RD_U16(t->bmA1B_LOD_VLV_STS);
    RD_U16(t->bmA1B_SUP_VLV_STS);
    RD_U16(t->A1_almAI1_LVL_STS);
    RD_U16(t->A1_almAI2_LVL_STS);
    RD_U16(t->A1_almAI3_LVL_STS);
    RD_U16(t->A1_almAI4_LVL_STS);
    RD_U16(t->REG_4);
    RD_U16(t->A1_RW_SWAP3);
    RD_U16(t->A1_almDELAY_TIME_S);
    RD_U16(t->A1_lvl_DELAY_TIME_S);
    RD_U16(t->A1A_SUP_H_START1);
    RD_U16(t->A1A_SUP_M_START1);
    RD_U16(t->A1A_SUP_H_START2);
    RD_U16(t->A1A_SUP_M_START2);
    RD_U16(t->A1A_SUP_H_START3);
    RD_U16(t->A1A_SUP_M_START3);
    RD_U16(t->A1A_SUP_H_START4);
    RD_U16(t->A1A_SUP_M_START4);
    RD_U16(t->A1B_SUP_H_START1);
    RD_U16(t->A1B_SUP_M_START1);
    RD_U16(t->A1B_SUP_H_START2);
    RD_U16(t->A1B_SUP_M_START2);
    RD_U16(t->A1B_SUP_H_START3);
    RD_U16(t->A1B_SUP_M_START3);
    RD_U16(t->A1B_SUP_H_START4);
    RD_U16(t->A1B_SUP_M_START4);
    RD_U16(t->A1A_SUP_H_STOP1);
    RD_U16(t->A1A_SUP_M_STOP1);
    RD_U16(t->A1A_SUP_H_STOP2);
    RD_U16(t->A1A_SUP_M_STOP2);
    RD_U16(t->A1A_SUP_H_STOP3);
    RD_U16(t->A1A_SUP_M_STOP3);
    RD_U16(t->A1A_SUP_H_STOP4);
    RD_U16(t->A1A_SUP_M_STOP4);
    RD_U16(t->A1B_SUP_H_STOP1);
    RD_U16(t->A1B_SUP_M_STOP1);
    RD_U16(t->A1B_SUP_H_STOP2);
    RD_U16(t->A1B_SUP_M_STOP2);
    RD_U16(t->A1B_SUP_H_STOP3);
    RD_U16(t->A1B_SUP_M_STOP3);
    RD_U16(t->A1B_SUP_H_STOP4);
    RD_U16(t->A1B_SUP_M_STOP4);

    // ── Float alarm thresholds (16 × float) ───────────────────────────────────
    RD_F32(t->AI0_A1A_HH);
    RD_F32(t->AI0_A1A_HL);
    RD_F32(t->AI0_A1A_LH);
    RD_F32(t->AI0_A1A_LL);
    RD_F32(t->AI1_A1B_HH);
    RD_F32(t->AI1_A1B_HL);
    RD_F32(t->AI1_A1B_LH);
    RD_F32(t->AI1_A1B_LL);
    RD_F32(t->AI2_A1_HH);
    RD_F32(t->AI2_A1_HL);
    RD_F32(t->AI2_A1_LH);
    RD_F32(t->AI2_A1_LL);
    RD_F32(t->AI3_A1_HH);
    RD_F32(t->AI3_A1_HL);
    RD_F32(t->AI3_A1_LH);
    RD_F32(t->AI3_A1_LL);

    // ── Float live levels (4 × float) ─────────────────────────────────────────
    RD_F32(t->AI0_A1A_LVL);
    RD_F32(t->AI1_A1B_LVL);
    RD_F32(t->AI2_SCALED_A1);
    RD_F32(t->AI3_SCALED_A1);

    portEXIT_CRITICAL(&param_lock);

    #undef RD_U16
    #undef RD_F32

    ESP_LOGI(TAG, "Tank[%d] updated from binary (%d bytes)", tank_idx, len);
    ESP_LOGI(TAG, "  REG_1=%u REG_2=%u REG_3=%u REG_4=%u RW_SWAP3=%u",
             t->REG_1, t->REG_2, t->REG_3, t->REG_4, t->A1_RW_SWAP3);
    ESP_LOGI(TAG, "  bmA1A_LOD=%u bmA1A_SUP=%u bmA1B_LOD=%u bmA1B_SUP=%u",
             t->bmA1A_LOD_VLV_STS, t->bmA1A_SUP_VLV_STS,
             t->bmA1B_LOD_VLV_STS, t->bmA1B_SUP_VLV_STS);
    ESP_LOGI(TAG, "  almAI1=%u almAI2=%u almAI3=%u almAI4=%u",
             t->A1_almAI1_LVL_STS, t->A1_almAI2_LVL_STS,
             t->A1_almAI3_LVL_STS, t->A1_almAI4_LVL_STS);
    ESP_LOGI(TAG, "  almDELAY=%u lvlDELAY=%u",
             t->A1_almDELAY_TIME_S, t->A1_lvl_DELAY_TIME_S);
    ESP_LOGI(TAG, "  AI0_LVL=%.2f AI1_LVL=%.2f AI2=%.2f AI3=%.2f",
             t->AI0_A1A_LVL, t->AI1_A1B_LVL, t->AI2_SCALED_A1, t->AI3_SCALED_A1);
    ESP_LOGI(TAG, "  AI0_HH=%.2f AI0_HL=%.2f AI0_LH=%.2f AI0_LL=%.2f",
             t->AI0_A1A_HH, t->AI0_A1A_HL, t->AI0_A1A_LH, t->AI0_A1A_LL);
    ESP_LOGI(TAG, "  AI1_HH=%.2f AI1_HL=%.2f AI1_LH=%.2f AI1_LL=%.2f",
             t->AI1_A1B_HH, t->AI1_A1B_HL, t->AI1_A1B_LH, t->AI1_A1B_LL);
    ESP_LOGI(TAG, "  AI2_HH=%.2f AI2_HL=%.2f AI2_LH=%.2f AI2_LL=%.2f",
             t->AI2_A1_HH, t->AI2_A1_HL, t->AI2_A1_LH, t->AI2_A1_LL);
    ESP_LOGI(TAG, "  AI3_HH=%.2f AI3_HL=%.2f AI3_LH=%.2f AI3_LL=%.2f",
             t->AI3_A1_HH, t->AI3_A1_HL, t->AI3_A1_LH, t->AI3_A1_LL);
}

// ═════════════════════════════════════════════════════════════════════════════
//  Map JSON "values" object → tank_registers_t fields
// ═════════════════════════════════════════════════════════════════════════════

/**
 * @brief Update tank registers from a parsed JSON "values" object.
 *
 * Maps each JSON key to its corresponding tank_registers_t field.
 * Integer fields use get_u16(), float fields use get_float() which
 * stores in BE word order. Updates are performed inside a critical section.
 *
 * @param[in] tank_idx Zero-based tank index.
 * @param[in] values   cJSON object containing register key-value pairs.
 */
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
    get_u16(values, "A1_RW_SWAP3",         &t->A1_RW_SWAP3);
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

/**
 * @brief Initialize the holding register block and restore NVS-persisted settings.
 *
 * Zeros all registers, then loads saved settable values from NVS for each tank.
 * Called once during slave_task() before mbc_slave_start().
 */
static void setup_reg_data(void)
{
    memset(&holding_reg_params, 0, sizeof(holding_reg_params));

    // Restore persisted settable values from NVS for each tank
    for (int i = 0; i < NUM_TANKS; i++) {
        nvs_load_tank_settings(i);
    }
    ESP_LOGI(TAG, "Holding registers initialized (settable values restored from NVS)");
}


// ═════════════════════════════════════════════════════════════════════════════
//  Topic parser — resolves topic type and tank index
//  "telemetry/tank_1" → TOPIC_TELEMETRY, idx 0
//  "alerts/tank_1"    → TOPIC_ALERT,     idx 0
// ═════════════════════════════════════════════════════════════════════════════

typedef enum { TOPIC_UNKNOWN, TOPIC_TELEMETRY, TOPIC_ALERT } topic_type_t;

/**
 * @brief Parse an MQTT topic string to determine type and tank index.
 *
 * Recognizes topics of the form "telemetry/tank_N" and "alerts/tank_N"
 * where N is 1..NUM_TANKS. Returns the topic type and sets tank_idx
 * to the zero-based index.
 *
 * @param[in]  topic     Topic string (not necessarily null-terminated).
 * @param[in]  topic_len Length of the topic string.
 * @param[out] tank_idx  Receives the zero-based tank index on success.
 * @return TOPIC_TELEMETRY, TOPIC_ALERT, or TOPIC_UNKNOWN.
 */
static topic_type_t parse_topic(const char *topic, int topic_len, int *tank_idx)
{
    const char tele_prefix[]  = "telemetry/tank_";
    const char alert_prefix[] = "alerts/tank_";
    const char *num_start = NULL;
    int num_len = 0;
    topic_type_t type = TOPIC_UNKNOWN;

    int tele_len  = (int)sizeof(tele_prefix) - 1;
    int alert_len = (int)sizeof(alert_prefix) - 1;

    if (topic_len > tele_len && memcmp(topic, tele_prefix, tele_len) == 0) {
        num_start = topic + tele_len;
        num_len   = topic_len - tele_len;
        type      = TOPIC_TELEMETRY;
    } else if (topic_len > alert_len && memcmp(topic, alert_prefix, alert_len) == 0) {
        num_start = topic + alert_len;
        num_len   = topic_len - alert_len;
        type      = TOPIC_ALERT;
    } else {
        return TOPIC_UNKNOWN;
    }

    if (num_len > 2) return TOPIC_UNKNOWN;   // >10 tanks not supported
    char num_buf[4] = {0};
    memcpy(num_buf, num_start, num_len);
    int n = atoi(num_buf);
    if (n < 1 || n > NUM_TANKS) return TOPIC_UNKNOWN;
    *tank_idx = n - 1;   // zero-based
    return type;
}

// ═════════════════════════════════════════════════════════════════════════════
//  mqtt_data_received  (overrides weak default in mqtt.c)
// ═════════════════════════════════════════════════════════════════════════════

/**
 * @brief MQTT data received callback (overrides weak default in mqtt.c).
 *
 * Dispatches incoming MQTT messages based on topic type:
 * - Alert topics: updates alert status registers via binary parser.
 * - Telemetry topics: auto-detects JSON (starts with '{') or binary format
 *   and updates all tank registers accordingly.
 *
 * After a telemetry update, persists settable values to NVS and records
 * the reception timestamp for the per-tank watchdog.
 *
 * @param[in] topic     Topic string (not null-terminated).
 * @param[in] topic_len Length of the topic string.
 * @param[in] data      Null-terminated payload buffer.
 * @param[in] data_len  Payload length in bytes.
 */
void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len)
{
    ESP_LOGI(TAG, "MQTT RX topic:%.*s  len=%d", topic_len, topic, data_len);

    // ── Resolve topic type and tank index ────────────────────────────────────
    int tank_idx = -1;
    topic_type_t ttype = parse_topic(topic, topic_len, &tank_idx);
    if (ttype == TOPIC_UNKNOWN) {
        ESP_LOGW(TAG, "Unknown topic — ignoring");
        return;
    }

    // ── Alert topic → update alert registers only ────────────────────────────
    if (ttype == TOPIC_ALERT) {
        update_alert_from_binary(tank_idx, (const uint8_t *)data, data_len);
        return;
    }

    // ── Telemetry: detect format — JSON starts with '{', otherwise binary ────
    if (data_len > 0 && data[0] == '{') {
        // ── JSON path ────────────────────────────────────────────────────────
        cJSON *root = cJSON_ParseWithLength(data, (size_t)data_len);
        if (!root) {
            const char *err = cJSON_GetErrorPtr();
            ESP_LOGE(TAG, "JSON parse error near: %.30s", err ? err : "?");
            return;
        }

        cJSON *ts_item = cJSON_GetObjectItemCaseSensitive(root, "ts");
        if (cJSON_IsNumber(ts_item)) {
            ESP_LOGI(TAG, "Payload timestamp: %lld ms", (long long)ts_item->valuedouble);
        }

        cJSON *values = cJSON_GetObjectItemCaseSensitive(root, "values");
        if (!cJSON_IsObject(values)) {
            ESP_LOGE(TAG, "No 'values' object in payload");
            cJSON_Delete(root);
            return;
        }

        update_tank_registers(tank_idx, values);
        cJSON_Delete(root);
    } else {
        // ── Binary path ──────────────────────────────────────────────────────
        update_tank_from_binary(tank_idx, (const uint8_t *)data, data_len);
    }

    // ── Persist settable values to NVS ─────────────────────────────────────
    nvs_save_tank_settings(tank_idx);

    // ── Record telemetry reception time & clear heartbeat timeout bit ─────
    tank_last_rx[tank_idx] = xTaskGetTickCount();
    holding_reg_params.tanks[tank_idx].REG_3 &= ~(1 << 8);
}

// ═════════════════════════════════════════════════════════════════════════════
//  Per-tank telemetry watchdog task
//  Checks every 30 s — if a tank hasn't received data in 5 min, set REG_3 bit 8
// ═════════════════════════════════════════════════════════════════════════════

/**
 * @brief Per-tank telemetry watchdog FreeRTOS task.
 *
 * Runs indefinitely, checking every WATCHDOG_CHECK_MS (30 s). If a tank
 * has not received telemetry data within TANK_TIMEOUT_MS (5 min), sets
 * bit 8 of that tank's REG_3 to indicate a communication timeout.
 *
 * @param[in] pvParameters Unused.
 */
static void tank_watchdog_task(void *pvParameters)
{
    const TickType_t timeout_ticks = pdMS_TO_TICKS(TANK_TIMEOUT_MS);
    const TickType_t check_ticks  = pdMS_TO_TICKS(WATCHDOG_CHECK_MS);

    for (;;) {
        vTaskDelay(check_ticks);
        TickType_t now = xTaskGetTickCount();

        for (int i = 0; i < NUM_TANKS; i++) {
            TickType_t last = tank_last_rx[i];
            // If never received (0) or timed out, set bit 8
            if (last == 0 || (now - last) >= timeout_ticks) {
                holding_reg_params.tanks[i].REG_3 |= (1 << 8);
            }
        }
    }
}

/**
 * @brief Modbus slave main FreeRTOS task.
 *
 * Performs the following initialization:
 * -# Initializes the esp-modbus serial slave controller.
 * -# Configures communication parameters (RTU/ASCII, address, baud rate).
 * -# Registers the holding register area (10 tanks x 100 regs at addr 1000).
 * -# Restores NVS-persisted settings and starts the Modbus stack.
 * -# Configures UART pins for RS485 half-duplex operation.
 * -# Starts the per-tank telemetry watchdog task.
 *
 * Then enters an infinite loop waiting for Modbus events. On holding register
 * writes from the master, publishes a write-back command via MQTT and persists
 * the settable region to NVS if affected.
 *
 * @param[in] pvParameters Unused (pass NULL).
 */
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

    // Start per-tank telemetry watchdog (checks every 30 s, 5 min timeout)
    xTaskCreate(tank_watchdog_task, "tank_wd", 2048, NULL, 5, NULL);

    while (1) {
        (void)mbc_slave_check_event(MB_READ_WRITE_MASK);
        ESP_ERROR_CHECK_WITHOUT_ABORT(mbc_slave_get_param_info(&reg_info, MB_PAR_INFO_TOUT));

        // ── Check WRITE first (exclusively) to avoid mixing with READ events ──
        if (reg_info.type & MB_EVENT_HOLDING_REG_WR) {
            ESP_LOGI(TAG, "HOLDING WRITE (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);

            int relative   = (int)reg_info.mb_offset - START_ADDR;
            int tank_idx   = relative / (int)REGS_PER_TANK;
            int field_off  = relative % (int)REGS_PER_TANK;

            // reg_info.size is always register count (FC06=1, FC16=N)
            size_t num_bytes = reg_info.size * 2;

            if (tank_idx >= 0 && tank_idx < NUM_TANKS) {
                ESP_LOGI(TAG, "WRITE-BACK: tank=%d field_offset=%d regs=%u (%zu bytes)",
                         tank_idx, field_off, (unsigned)reg_info.size, num_bytes);
                publish_command(tank_idx, (uint16_t)field_off,
                               reg_info.address, num_bytes);

                // If the write touches the settable region, persist to NVS
                int nvs_start_reg = (int)(TANK_NVS_OFFSET / 2);
                int nvs_end_reg   = (int)((TANK_NVS_OFFSET + TANK_NVS_SIZE) / 2);
                int write_end     = field_off + (int)reg_info.size;
                if (field_off < nvs_end_reg && write_end > nvs_start_reg) {
                    nvs_save_tank_settings(tank_idx);
                }
            }

        } else if (reg_info.type & MB_EVENT_HOLDING_REG_RD) {
            ESP_LOGI(TAG, "HOLDING READ (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);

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
            const char* rw_str = (reg_info.type & MB_EVENT_COILS_RD) ? "READ" : "WRITE";
            ESP_LOGI(TAG, "COILS %s (%" PRIu32 " us), ADDR:%u, TYPE:%u, INST_ADDR:0x%" PRIx32 ", SIZE:%u",
                            rw_str, reg_info.time_stamp,
                            (unsigned)reg_info.mb_offset, (unsigned)reg_info.type,
                            (uint32_t)reg_info.address, (unsigned)reg_info.size);
        }
    }

    // Never reached
    ESP_ERROR_CHECK(mbc_slave_destroy());
}













