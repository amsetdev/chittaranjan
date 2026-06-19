#ifndef MODBUS_H
#define MODBUS_H
#include "esp_modbus_master.h"
#include "modbus_params.h"  // for modbus parameters structures
#include "mbcontroller.h"
#include "sdkconfig.h"
#include <time.h>
#define MASTER_MAX_CIDS num_device_parameters 

#define OPTS_NO_LIMIT OPTS(0, 65535, 1)


#pragma pack(push, 1)
typedef struct {
    uint16_t holding_data[47];
    float holding_data_float[20];
} payload_t;
#pragma pack(pop)

extern payload_t payload;  // Declared here, defined in modbus.c

// Number of reading attempts of parameters from slave
#define MASTER_MAX_RETRY 30
// Timeout to update CID over Modbus
#define UPDATE_CIDS_TIMEOUT_MS          (400)
#define UPDATE_CIDS_TIMEOUT_TICS        (UPDATE_CIDS_TIMEOUT_MS / portTICK_PERIOD_MS)

// Timeout between polls
#define POLL_TIMEOUT_MS                 (1)
#define POLL_TIMEOUT_TICS               (POLL_TIMEOUT_MS / portTICK_PERIOD_MS)
#define HOLD_OFFSET(field) ((uint16_t)(offsetof(holding_reg_params_t1, field) + 1))
#define INPUT_OFFSET(field) ((uint16_t)(offsetof(input_reg_params_t, field) + 1))
#define COIL_OFFSET(field) ((uint16_t)(offsetof(coil_reg_params_t, field) + 1))

#define STR(fieldname) ((const char*)( fieldname ))
#define OPTS(min_val, max_val, step_val) { .opt1 = min_val, .opt2 = max_val, .opt3 = step_val }
float master_read_coil(uint16_t cid);
int32_t master_read_holding_register(uint16_t cid);
float master_read_input(uint16_t cid);
esp_err_t master_write_holding_register_int(uint16_t cid, uint32_t value);
esp_err_t master_write_holding_register_float(uint16_t cid, float value);
esp_err_t master_write_holding_register_int16(uint16_t cid, uint16_t value);
esp_err_t master_write_holding_register_int16_LE(uint16_t cid, uint16_t value);
esp_err_t master_write_holding_register_int16_BE(uint16_t cid, uint16_t value);
esp_err_t master_write_holding_register_float_LE(uint16_t cid, float value);
esp_err_t master_write_holding_register_float_BE(uint16_t cid, float value);
esp_err_t master_write_holding_register(uint16_t cid, uint32_t value);
void master_write_coil(uint16_t cid, uint8_t value);
uint32_t master_read_holding_register_32U(uint16_t cid);
esp_err_t master_init(void);
float master_read_holding_register_float(uint16_t cid);
float master_read_holding_register_float_test(uint16_t cid);
extern volatile bool is_disconnected; 
extern volatile bool is_connected;
extern time_t start_time;
extern time_t current_time;


#endif // MODBUS_H
