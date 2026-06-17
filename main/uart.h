#ifndef UART_H
#define UART_H

#include <stddef.h>
#include "esp_modbus_master.h"
#define MASTER_MAX_CIDS num_device_parameters 

#define OPTS_NO_LIMIT OPTS(0, 65535, 1)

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

// Compact struct for NVS storage - only label and address are stored
// Register type, size, offset etc. are rebuilt from counts on boot
typedef struct {
    char     label[60];     /*!< Parameter label/name */
    uint16_t address;       /*!< Modbus register address */
} nvs_param_entry_t;


bool is_data_stored();
int find_cid_by_address(uint16_t address);
void uart_init(void);
void erase_nvs_flash();
void send_uart(char* data, int len);
esp_err_t load_device_parameters(const char *namespace, const char *key, nvs_param_entry_t **entries, uint16_t *count);
void rebuild_params_from_nvs(nvs_param_entry_t *entries, uint16_t count);
void modbus_call(uint64_t timestamp);
void modbus_call_struct(uint64_t timestamp);
extern char *combined_data;
extern size_t combined_len;
extern mb_parameter_descriptor_t *device_parameters;
extern uint16_t num_device_parameters;
extern uint8_t alert_count;
extern uint8_t coils_num;
extern uint8_t holding_arr[3];
extern uint8_t input_arr[3];
#endif // UART_H
