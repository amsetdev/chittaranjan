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

typedef struct {
    uint16_t            cid;                /*!< Characteristic cid */
    char          param_key[60];      /*!< The key (name) of the parameter */
    char          param_units[10];    /*!< The physical units of the parameter */
    uint8_t             mb_slave_addr;      /*!< Slave address of device in the Modbus segment */
    mb_param_type_t     mb_param_type;      /*!< Type of modbus parameter */
    uint16_t            mb_reg_start;       /*!< This is the Modbus register address. This is the 0-based value. */
    uint16_t            mb_size;            /*!< Size of mb parameter in registers */
    uint16_t            param_offset;       /*!< Offset of the parameter in the structure */
    mb_descr_type_t     param_type;         /*!< Float, U8, U16, U32, ASCII, etc. */
    mb_descr_size_t     param_size;         /*!< Number of bytes in the parameter */
    mb_parameter_opt_t  param_opts;         /*!< Parameter options used to check limits, etc. */
    mb_param_perms_t    access;             /*!< Access permissions based on mode */
} own_mb_parameter_descriptor_t;


bool is_data_stored();
void uart_init(void);
void send_uart(char* data, int len);
esp_err_t load_device_parameters(const char *namespace, const char *key, own_mb_parameter_descriptor_t **params,  uint16_t * count);
char *retrieve_combined_data_from_nvs(const char *namespace, const char *key);
void modbus_call(void *pvParameters);
extern char *combined_data;
extern size_t combined_len;
extern mb_parameter_descriptor_t *device_parameters; 
extern own_mb_parameter_descriptor_t *device_parameters_copy;
extern own_mb_parameter_descriptor_t *own_device_parameters;
extern uint16_t num_device_parameters;
#endif // UART_H
