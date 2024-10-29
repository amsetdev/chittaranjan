#include <math.h>
#include "string.h"
#include "esp_log.h"
#include "modbus_params.h"  // for modbus parameters structures
#include "mbcontroller.h"
#include "sdkconfig.h"

#define MB_PORT_NUM     1   // Assuming UART1 is being used for Modbus
#define MB_DEV_SPEED    19200  // The communication speed of the UART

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

#define HOLD_OFFSET(field) ((uint16_t)(offsetof(holding_reg_params_t, field) + 1))
#define INPUT_OFFSET(field) ((uint16_t)(offsetof(input_reg_params_t, field) + 1))
#define COIL_OFFSET(field) ((uint16_t)(offsetof(coil_reg_params_t, field) + 1))

#define STR(fieldname) ((const char*)( fieldname ))
#define OPTS(min_val, max_val, step_val) { .opt1 = min_val, .opt2 = max_val, .opt3 = step_val }
// #define OPTS_NO_LIMIT { .opt1 = 0, .opt2 = 0, .opt3 = 0 }

static const char *TAG = "MASTER_TEST";

// Enumeration of all supported CIDs for device (used in parameter definition table)
enum {
    CID_INPUT_DATA_0 = 0,
    CID_HOLD_DATA_0,  
    CID_HOLD_DATA_1,    
    CID_COIL_0,     
    CID_COUNT
};

const mb_parameter_descriptor_t device_parameters[] = {
    { CID_INPUT_DATA_0, STR("Length"), STR("cm"), 1, MB_PARAM_INPUT, 770, 2,
      INPUT_OFFSET(input_data0), PARAM_TYPE_FLOAT, 4, OPTS_NO_LIMIT, PAR_PERMS_READ_WRITE_TRIGGER },
    { CID_HOLD_DATA_0, STR("Len"), STR("cm"), 1, MB_PARAM_HOLDING, 775, 2,
      HOLD_OFFSET(holding_data0), PARAM_TYPE_FLOAT, 4, OPTS_NO_LIMIT, PAR_PERMS_READ_WRITE_TRIGGER },
    { CID_HOLD_DATA_1, STR("sending data"), STR("words.."), 1, MB_PARAM_HOLDING, 780, 2,  
      HOLD_OFFSET(holding_data1), PARAM_TYPE_FLOAT, 4, OPTS_NO_LIMIT, PAR_PERMS_READ_WRITE_TRIGGER },
    { CID_COIL_0, STR("Coil_0"), STR("state"), 1, MB_PARAM_COIL, 522, 1,  
      0, PARAM_TYPE_U8, 1, OPTS_NO_LIMIT, PAR_PERMS_READ_WRITE_TRIGGER }
};

// Calculate number of parameters in the table
const uint16_t num_device_parameters = (sizeof(device_parameters)/sizeof(device_parameters[0]));

// The function to get a pointer to parameter storage (instance) according to the parameter description table
static void* master_get_param_data(const mb_parameter_descriptor_t* param_descriptor)
{
    assert(param_descriptor != NULL);
    void* instance_ptr = NULL;
    if (param_descriptor->param_offset != 0 || param_descriptor->mb_param_type == MB_PARAM_COIL) {
        switch(param_descriptor->mb_param_type) {
            case MB_PARAM_HOLDING:
                instance_ptr = ((void*)&holding_reg_params + param_descriptor->param_offset - 1);
                break;
            case MB_PARAM_INPUT:
                instance_ptr = ((void*)&input_reg_params + param_descriptor->param_offset - 1);
                break;
            case MB_PARAM_COIL:
                instance_ptr = malloc(1);  // Allocate 1 byte for the coil
                break;
            default:
                instance_ptr = NULL;
                break;
        }
    } else {
        ESP_LOGE(TAG, "Wrong parameter offset for CID #%u", (unsigned)param_descriptor->cid);
        assert(instance_ptr != NULL);
    }
    return instance_ptr;
}

bool master_read_coil(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    bool coil_value = false;  // Default to false, representing either 0 or an error state

    ESP_LOGI(TAG, "Start reading coil for CID: %u...", cid);

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_COIL) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        uint8_t type = 0;
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            coil_value = (*(uint8_t*)temp_data_ptr != 0);  // Convert the coil value to bool
            ESP_LOGI(TAG, "Coil CID #%u (%s) value = %u read successfully.",
                    param_descriptor->cid,
                    param_descriptor->param_key,
                    coil_value);
        } else {
            ESP_LOGE(TAG, "Characteristic #%u (%s) read failed, err = 0x%x (%s).",
                    param_descriptor->cid,
                    param_descriptor->param_key,
                    (int)err,
                    (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    return coil_value;
}

float master_read_holding_register(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    float value = NAN;  // Default to NAN to indicate an error if read fails

    ESP_LOGI(TAG, "Start reading holding register for CID: %u...", cid);

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        uint8_t type = 0;
        ESP_LOGI(TAG, "check = %s", (char*)param_descriptor->param_key);
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            uint16_t raw_value = *(uint16_t*)temp_data_ptr;
            ESP_LOGI(TAG, "Raw value = %u", raw_value);
            value = (float)raw_value;  // Convert raw value to float
            ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = %f read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);
            
            // Check if value is within the expected range
            if ((value > param_descriptor->param_opts.max) || (value < param_descriptor->param_opts.min)) {
                ESP_LOGW(TAG, "Value is out of range: %f", value);
                return NAN;  // Return NAN if the value is out of range
            }
        } else {
            ESP_LOGE(TAG, "Characteristic #%u (%s) read failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    return value;
}

void master_write_holding_register(uint16_t cid, uint32_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Start writing holding register for CID: %u with value: 0x%" PRIx32, cid, value);

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);
        uint8_t type = 0;

        ESP_LOGI(TAG, "Writing holding register for CID #%u.", param_descriptor->cid);
        
        if (*(uint32_t*)temp_data_ptr != value) {
            // Initialize the data memory space
            memset((void*)temp_data_ptr, 0xAA, param_descriptor->param_size);  // Initialize with 0xAA
            *(uint32_t*)temp_data_ptr = value;  // Set the data to be written

            // Write the data to the holding register
            err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                           (uint8_t*)temp_data_ptr, &type);
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = (0x%" PRIx32 "), write successful.",
                         param_descriptor->cid,
                         param_descriptor->param_key,
                         param_descriptor->param_units,
                         *(uint32_t*)temp_data_ptr);
            } else {
                ESP_LOGE(TAG, "Characteristic #%u (%s) write failed, err = 0x%x (%s).",
                         param_descriptor->cid,
                         param_descriptor->param_key,
                         (int)err,
                         (char*)esp_err_to_name(err));
            }
        } else {
            ESP_LOGI(TAG, "Value already set to 0x%" PRIx32 ", no need to write.", value);
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);  // Timeout between polls
}

void master_write_coil(uint16_t cid, uint8_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    uint8_t type = 0;  // Initialize type as the expected uint8_t* for the function call

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL)) {
        if (param_descriptor->mb_param_type == MB_PARAM_COIL) {
            uint8_t coil_value = value; // Ensure that the value is stored as a uint8_t

            // Write the value to the coil
            err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key, &coil_value, &type);
            if (err == ESP_OK) {
                ESP_LOGI(TAG, "Successfully wrote value %u to coil CID #%u.", coil_value, cid);
            } else {
                ESP_LOGE(TAG, "Failed to write value to coil CID #%u, err = 0x%x (%s).",
                         cid, (int)err, esp_err_to_name(err));
            }
        } else {
            ESP_LOGE(TAG, "CID #%u is not a coil parameter.", cid);
        }
    } else {
        ESP_LOGE(TAG, "Could not get CID info for CID #%u, err = 0x%x (%s).",
                 cid, (int)err, esp_err_to_name(err));
    }
}

float master_read_input_register(uint16_t cid) {
    esp_err_t err = ESP_OK;
    float value = NAN;  // Default to NAN to indicate an error if read fails
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    bool alarm_state = false;

    ESP_LOGI(TAG, "Start reading input register for CID: %u...", cid);

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_INPUT) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        uint8_t type = 0;
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            uint16_t raw_value = *(uint16_t*)temp_data_ptr;
            ESP_LOGI(TAG, "Raw value = %u", raw_value);
            value = (float)raw_value;  // Convert raw value to float
            ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = %f read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);

            // Check if value is within the expected range
            if ((value > param_descriptor->param_opts.max) || (value < param_descriptor->param_opts.min)) {
                ESP_LOGW(TAG, "Value is out of range: %f", value);
                alarm_state = true;  // Set alarm if value is out of range
                return NAN;  // Return NAN if the value is out of range
            }
        } else {
            ESP_LOGE(TAG, "Characteristic #%u (%s) read failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    if (alarm_state) {
        ESP_LOGI(TAG, "Alarm triggered by CID #%u.", param_descriptor->cid);
    }

    return value;
}

esp_err_t master_init(void) {
    mb_communication_info_t comm = {
        .port = MB_PORT_NUM,
        .mode = MB_MODE_RTU,
        .baudrate = MB_DEV_SPEED,
        .parity = MB_PARITY_NONE
    };
    void* master_handler = NULL;

    esp_err_t err = mbc_master_init(MB_PORT_SERIAL_MASTER, &master_handler);
    if (master_handler == NULL || err != ESP_OK) {
        ESP_LOGE(TAG, "Modbus master initialization failed.");
        return ESP_ERR_INVALID_STATE;
    }

    err = mbc_master_setup((void*)&comm);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Modbus master setup failed.");
        return ESP_ERR_INVALID_STATE;
    }

    err = uart_set_pin(MB_PORT_NUM, 17, 16, 22, UART_PIN_NO_CHANGE);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set UART pins.");
        return ESP_ERR_INVALID_STATE;
    }

    err = mbc_master_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Modbus master start failed.");
        return ESP_ERR_INVALID_STATE;
    }

    err = uart_set_mode(MB_PORT_NUM, UART_MODE_RS485_HALF_DUPLEX);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set UART mode to Half Duplex.");
        return ESP_ERR_INVALID_STATE;
    }

    vTaskDelay(5);

    err = mbc_master_set_descriptor(&device_parameters[0], num_device_parameters);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to set Modbus descriptor.");
        return ESP_ERR_INVALID_STATE;
    }

    ESP_LOGI(TAG, "Modbus master stack initialized successfully.");
    return err;
}
