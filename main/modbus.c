#include <math.h>
#include "string.h"
#include "esp_log.h"
#include "modbus_params.h"  // for modbus parameters structures
#include "mbcontroller.h"
#include "sdkconfig.h"
#include <time.h>
#include "modbus.h"
#include "uart.h"
#include "cJSON.h"
#include <inttypes.h>  // Include for PRIu32
holding_reg_params_t1 holding_reg_params1;
// input_reg_params_t input_reg_params;
payload_t payload = {0};  // Global instance of the payload structure

#define MB_PORT_NUM     1   // Assuming UART1 is being used for Modbus
#define MB_DEV_SPEED    9600 // The communication speed of the UART

static const char *TAG = "MASTER_TEST";
// modbus.c (actual definition)
volatile bool  is_disconnected = false;
volatile bool is_connected = false;
 
time_t start_time = 0;
time_t current_time = 0;
static inline float IEEE(uint32_t data){
    printf("IN Ieee\n");
    union{
    uint32_t raw;  // 32-bit raw IEEE 754 binary representation
    float value;   // Corresponding float value
    }IEEE754Converter;
    // onverter converter;  // Instantiate the union
    IEEE754Converter.raw = data;        // Assign raw binary data
    printf("data in float: %f \n",IEEE754Converter.value);
    return IEEE754Converter.value;      // Return the float representation
}
typedef union sw {
    float f; // Interpret as float
    uint32_t u32; // Interpret as 32-bit unsigned integer
    struct {
        uint16_t u161; // Upper 16 bits
        uint16_t u162; // Lower 16 bits
    };
} sw;

// The function to get a pointer to parameter storage (instance) according to the parameter description table
static void* master_get_param_data(const mb_parameter_descriptor_t* param_descriptor)
{
    assert(param_descriptor != NULL);
    void* instance_ptr = NULL;
    if (param_descriptor->param_offset != 0 || param_descriptor->mb_param_type == MB_PARAM_COIL) {
        switch(param_descriptor->mb_param_type) {
            case MB_PARAM_HOLDING:
                instance_ptr = ((void*)&holding_reg_params1 + param_descriptor->param_offset - 1);
                break;
            // case MB_PARAM_INPUT:
            //     instance_ptr = ((void*)&input_reg_params + param_descriptor->param_offset - 1);
            //     break;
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

float master_read_coil(uint16_t cid) {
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
            ESP_LOGE(TAG, "Characteristic #%u (%s) (%u) read failed, err = 0x%x (%s).",
                    param_descriptor->cid,
                    param_descriptor->param_key,
                    param_descriptor->mb_reg_start,
                    (int)err,
                    (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    return coil_value;
}
int32_t master_read_holding_register(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    int32_t value = INT32_MIN;  // Default to INT32_MIN to indicate an error if read fails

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
            // Modbus stack delivers data in native LE byte order
            int16_t raw_value = *(int16_t*)temp_data_ptr;
            ESP_LOGI(TAG, "Raw value = %d", raw_value);
            value = (int32_t)raw_value;  // Convert to int32_t (sign extends automatically)
            ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = %d read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);
            
            // Check if value is within the expected range
            // if ((value > (int32_t)param_descriptor->param_opts.max) || (value < (int32_t)param_descriptor->param_opts.min)) {
            //     ESP_LOGW(TAG, "Value is out of range: %d", value);
            //     return INT32_MIN;  // Return INT32_MIN if the value is out of range
            // }
        } else {
            ESP_LOGE(TAG, "Characteristic #%u (%s) (%u) read failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->mb_reg_start,
                     (int)err,
                     (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    return value;
}

float master_read_holding_register_float(uint16_t cid) {
    
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    float value = 0;  // Default to NAN to indicate an error if read fails

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        // Ensure enough space for two registers (32-bit float)
        uint16_t temp_data[2] = {0};
        void* temp_data_ptr = (void*)temp_data;

        ESP_LOGI(TAG, "Start reading holding register for CID: %u (%s)...", cid, param_descriptor->param_key);
        uint8_t type = 0;
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key, (uint8_t*)temp_data_ptr, &type);
        printf("before error\n");
        if (err == ESP_OK) {
            // Modbus stack returns BE word order: temp_data[0]=high, temp_data[1]=low
            uint32_t raw_value = ((uint32_t)temp_data[0] << 16) | temp_data[1];
            value = IEEE(raw_value);  // Interpret as float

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
            printf("In error\n");
            ESP_LOGE(TAG, "Characteristic #%u (%s) (%u) read failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->mb_reg_start,
                     (int)err,
                     (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }
    printf("value at fun: %f\n",value);
    return value;
}

float master_read_holding_register_float_test(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    float value = NAN;  // Default to NaN to indicate an error

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err == ESP_OK) && param_descriptor != NULL && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        uint16_t temp_data[2] = {0};  // Array to hold two 16-bit registers
        void* temp_data_ptr = (void*)temp_data;

        ESP_LOGI(TAG, "Reading holding register for CID: %u (%s)...", cid, param_descriptor->param_key);

        uint8_t type = 0;
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key, (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            // Modbus stack returns BE word order: temp_data[0]=high, temp_data[1]=low
            sw v32;
            v32.u32 = ((uint32_t)temp_data[0] << 16) | temp_data[1];
            printf("Raw data: temp_data[0] = 0x%04X, temp_data[1] = 0x%04X\n", temp_data[0], temp_data[1]);
            printf("value v32 .f : %f",v32.f);
            value = v32.f;
            // v32.u32=(v32.u32>>16) | (v32.u32<<16);
            // v32.u161 = (v32.u161>>8) | (v32.u161<<8);
            // v32.u162 = (v32.u162>>8) | (v32.u162<<8);
            // // Recombine swapped words for Little-Endian devices
            // v32.u32 = (v32.u32 >> 16) | (v32.u32 << 16);
            // float vlu1 = v32.f;
            // printf("value vlu1: %f",vlu1);

            ESP_LOGI(TAG, "Characteristic #%u %s (%s): value = %f read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);

            // Check if value is within the expected range
            if (value < param_descriptor->param_opts.min || value > param_descriptor->param_opts.max) {
                ESP_LOGW(TAG, "Value out of range: %f (expected: [%f, %f])",
                    value, (float)param_descriptor->param_opts.min, (float)param_descriptor->param_opts.max);
                return NAN;
            }
        } else {
            ESP_LOGE(TAG, "Failed to read characteristic #%u (%s), err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid or missing parameter descriptor for CID: %u", cid);
    }

    ESP_LOGI(TAG, "Final value for CID: %u is %f", cid, value);
    return value;
}   

esp_err_t master_write_holding_register(uint16_t cid, uint32_t value) {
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
        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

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

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

void master_write_coil(uint16_t cid, uint8_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    uint8_t type = 0;  // Initialize type as the expected uint8_t* for the function call

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL)) {
        if (param_descriptor->mb_param_type == MB_PARAM_COIL) {
            uint8_t coil_value = value;
            ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                     param_descriptor->mb_slave_addr,
                     param_descriptor->mb_reg_start,
                     param_descriptor->mb_reg_start);

            // Write the value to the coil
            err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key, &coil_value, &type);
            if (err == ESP_OK) {
                // ESP_LOGI(TAG, "Successfully wrote value %u to coil CID #%u.", coil_value, cid);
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

// float master_read_input_register(uint16_t cid) {
//     esp_err_t err = ESP_OK;
//     float value = NAN;  // Default to NAN to indicate an error if read fails
//     const mb_parameter_descriptor_t* param_descriptor = NULL;
//     bool alarm_state = false;

//     ESP_LOGI(TAG, "Start reading input register for CID: %u...", cid);

//     // Get parameter descriptor for the provided CID
//     err = mbc_master_get_cid_info(cid, &param_descriptor);

//     if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_INPUT) {
//         void* temp_data_ptr = master_get_param_data(param_descriptor);
//         assert(temp_data_ptr);

//         uint8_t type = 0;
//         err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key,
//                                        (uint8_t*)temp_data_ptr, &type);

//         if (err == ESP_OK) {
//             uint16_t raw_value = *(uint16_t*)temp_data_ptr;
//             ESP_LOGI(TAG, "Raw value = %u", raw_value);
//             value = (float)raw_value;  // Convert raw value to float
//             ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = %f read successfully.",
//                      param_descriptor->cid,
//                      param_descriptor->param_key,
//                      param_descriptor->param_units,
//                      value);

//             // Check if value is within the expected range
//             if ((value > param_descriptor->param_opts.max) || (value < param_descriptor->param_opts.min)) {
//                 ESP_LOGW(TAG, "Value is out of range: %f", value);
//                 alarm_state = true;  // Set alarm if value is out of range
//                 return NAN;  // Return NAN if the value is out of range
//             }
//         } else {
//             ESP_LOGE(TAG, "Characteristic #%u (%s) (%u) read failed, err = 0x%x (%s).",
//                      param_descriptor->cid,
//                      param_descriptor->param_key,
//                      param_descriptor->mb_reg_start,
//                      (int)err,
//                      (char*)esp_err_to_name(err));
//         }
//     } else {
//         ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
//     }

//     if (alarm_state) {
//         ESP_LOGI(TAG, "Alarm triggered by CID #%u.", param_descriptor->cid);
//     }

//     return value;
// }

esp_err_t master_write_holding_register_int16(uint16_t cid, uint16_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Start writing 16-bit holding register for CID: %u with value: 0x%" PRIx16, cid, value);

    // Get parameter descriptor
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        ESP_LOGI(TAG, "Writing to holding register for CID #%u.", param_descriptor->cid);
        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        // Clear buffer, then write value in native LE byte order
        memset(temp_data_ptr, 0, param_descriptor->param_size);
        *(uint16_t*)temp_data_ptr = value;

        uint8_t type = 0; // Not used but required

        // Write to Modbus register
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            ESP_LOGI(TAG, "CID #%u %s (%s) value = 0x%" PRIx16 " write successful.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     *(uint16_t*)temp_data_ptr);
        } else {
            ESP_LOGE(TAG, "Write failed for CID #%u (%s), err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid descriptor or not holding type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

esp_err_t master_write_holding_register_int16_LE(uint16_t cid, uint16_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Write INT16 LE CID: %u value: 0x%04X", cid, value);

    err = mbc_master_get_cid_info(cid, &param_descriptor);
    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        memset(temp_data_ptr, 0, param_descriptor->param_size);
        uint8_t *buf = (uint8_t *)temp_data_ptr;
        buf[0] = (uint8_t)(value & 0xFF);         // LSB first
        buf[1] = (uint8_t)((value >> 8) & 0xFF);  // MSB second

        uint8_t type = 0;
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "  CID #%u %s write LE 0x%04X successful.", param_descriptor->cid, param_descriptor->param_key, value);
        } else {
            ESP_LOGE(TAG, "  CID #%u write LE failed, err = 0x%x (%s).", param_descriptor->cid, (int)err, esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid descriptor or not holding type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

esp_err_t master_write_holding_register_int16_BE(uint16_t cid, uint16_t value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Write INT16 BE CID: %u value: 0x%04X", cid, value);

    err = mbc_master_get_cid_info(cid, &param_descriptor);
    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        memset(temp_data_ptr, 0, param_descriptor->param_size);
        uint8_t *buf = (uint8_t *)temp_data_ptr;
        buf[0] = (uint8_t)((value >> 8) & 0xFF);  // MSB first
        buf[1] = (uint8_t)(value & 0xFF);          // LSB second

        uint8_t type = 0;
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "  CID #%u %s write BE 0x%04X successful.", param_descriptor->cid, param_descriptor->param_key, value);
        } else {
            ESP_LOGE(TAG, "  CID #%u write BE failed, err = 0x%x (%s).", param_descriptor->cid, (int)err, esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid descriptor or not holding type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

uint32_t master_read_holding_register_32U(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    uint32_t value = NAN;  // Default to NaN to indicate an error

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err == ESP_OK) && param_descriptor != NULL && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        uint16_t temp_data[2] = {0};  // Array to hold two 16-bit registers
        void* temp_data_ptr = (void*)temp_data;

        ESP_LOGI(TAG, "Reading holding register for CID: %u (%s)...", cid, param_descriptor->param_key);

        uint8_t type = 0;
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key, (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            // Use union for byte and word swapping
            value = ((uint32_t)temp_data[1] << 16) | temp_data[0];

            ESP_LOGI(TAG, "Characteristic #%u %s (%s): value = %"PRIu32" 32U read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);

            // Check if value is within the expected range   this should be comment for calculating cummmm
            // if (value < param_descriptor->param_opts.min || value > param_descriptor->param_opts.max) {
            //     ESP_LOGW(TAG, "Value out of range: %"PRIu32" (expected: [%f, %f])",
            //         value, (float)param_descriptor->param_opts.min, (float)param_descriptor->param_opts.max);
            //     return NAN;
            // }
        } else {
            ESP_LOGE(TAG, "Failed to read characteristic #%u (%s), err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid or missing parameter descriptor for CID: %u", cid);
    }

    ESP_LOGI(TAG, "Final value for CID: %u is %"PRIu32"", cid, value);
    return value;
}   



float master_read_input(uint16_t cid) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;
    float value = 0;  // Default to 0; you can also use NAN to indicate errors

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_INPUT) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        uint8_t type = 0;
        ESP_LOGI(TAG, "Reading Input Register: %s", (char*)param_descriptor->param_key);
        err = mbc_master_get_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);

        if (err == ESP_OK) {
            uint16_t raw_value = *(uint16_t*)temp_data_ptr;
            ESP_LOGI(TAG, "Raw value = %u", raw_value);
            value = (float)raw_value;

            ESP_LOGI(TAG, "Input Register #%u %s (%s) value = %f read successfully.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);

            // Validate range if available
            if ((value > param_descriptor->param_opts.max) || (value < param_descriptor->param_opts.min)) {
                ESP_LOGW(TAG, "Value is out of range: %f", value);
                return NAN;
            }
        } else {
            ESP_LOGE(TAG, "Input Register #%u (%s) read failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    return value;
}

esp_err_t master_write_holding_register_float(uint16_t cid, float value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Start writing holding register for CID: %u with value: %f", cid, value);

    // Get parameter descriptor for the provided CID
    err = mbc_master_get_cid_info(cid, &param_descriptor);

    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);
        uint8_t type = 0;

        ESP_LOGI(TAG, "Writing holding register for CID #%u.", param_descriptor->cid);
        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        // Store float in native format — mbc_master_set_parameter handles wire byte order
        memset(temp_data_ptr, 0, param_descriptor->param_size);
        *(float*)temp_data_ptr = value;

        // Write the data to the holding register
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "Characteristic #%u %s (%s) value = (%f), write successful.",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     param_descriptor->param_units,
                     value);
        } else {
            ESP_LOGE(TAG, "Characteristic #%u (%s) write failed, err = 0x%x (%s).",
                     param_descriptor->cid,
                     param_descriptor->param_key,
                     (int)err,
                     (char*)esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

esp_err_t master_write_holding_register_float_LE(uint16_t cid, float value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Write FLOAT LE CID: %u value: %f", cid, value);
    
    err = mbc_master_get_cid_info(cid, &param_descriptor);
    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        // LE: copy float bytes as-is from ESP32 native memory [B0, B1, B2, B3]
        // Wire: Word1=[B0,B1], Word2=[B2,B3]  (LSB word first)
        memset(temp_data_ptr, 0, param_descriptor->param_size);
        uint8_t raw[4];
        memcpy(raw, &value, sizeof(float));
        uint8_t *buf = (uint8_t *)temp_data_ptr;
        buf[0] = raw[2];
        buf[1] = raw[3];
        buf[2] = raw[0];
        buf[3] = raw[1];

        uint8_t type = 0;
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "  CID #%u %s write FLOAT LE %f successful.", param_descriptor->cid, param_descriptor->param_key, value);
        } else {
            ESP_LOGE(TAG, "  CID #%u write FLOAT LE failed, err = 0x%x (%s).", param_descriptor->cid, (int)err, esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid descriptor or not holding type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

esp_err_t master_write_holding_register_float_BE(uint16_t cid, float value) {
    esp_err_t err = ESP_OK;
    const mb_parameter_descriptor_t* param_descriptor = NULL;

    ESP_LOGI(TAG, "Write FLOAT BE CID: %u value: %f", cid, value);

    err = mbc_master_get_cid_info(cid, &param_descriptor);
    if ((err != ESP_ERR_NOT_FOUND) && (param_descriptor != NULL) && param_descriptor->mb_param_type == MB_PARAM_HOLDING) {
        void* temp_data_ptr = master_get_param_data(param_descriptor);
        assert(temp_data_ptr);

        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        // BE: reverse all 4 bytes [B3, B2, B1, B0]
        // Wire: Word1=[B3,B2], Word2=[B1,B0]  (MSB word first — standard Modbus)
        memset(temp_data_ptr, 0, param_descriptor->param_size);
        uint8_t raw[4];
        memcpy(raw, &value, sizeof(float));
        uint8_t *buf = (uint8_t *)temp_data_ptr;
        buf[0] = raw[3];
        buf[1] = raw[2];
        buf[2] = raw[1];
        buf[3] = raw[0];

        uint8_t type = 0;
        err = mbc_master_set_parameter(cid, (char*)param_descriptor->param_key,
                                       (uint8_t*)temp_data_ptr, &type);
        if (err == ESP_OK) {
            ESP_LOGI(TAG, "  CID #%u %s write FLOAT BE %f successful.", param_descriptor->cid, param_descriptor->param_key, value);
        } else {
            ESP_LOGE(TAG, "  CID #%u write FLOAT BE failed, err = 0x%x (%s).", param_descriptor->cid, (int)err, esp_err_to_name(err));
        }
    } else {
        ESP_LOGE(TAG, "Invalid descriptor or not holding type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);
    return err;
}

esp_err_t master_write_holding_register_int(uint16_t cid, uint32_t value) {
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
        ESP_LOGI(TAG, "  -> slave_addr=%u, mb_reg_start=0x%04X (%u)",
                 param_descriptor->mb_slave_addr,
                 param_descriptor->mb_reg_start,
                 param_descriptor->mb_reg_start);

        // if (*(uint32_t*)temp_data_ptr != value) {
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
        // } else {
            ESP_LOGI(TAG, "Value already set to 0x%" PRIx32 ", no need to write.", value);
        // }
    } else {
        ESP_LOGE(TAG, "Parameter descriptor not found or invalid type for CID: %u", cid);
    }

    vTaskDelay(POLL_TIMEOUT_TICS);  // Timeout between polls
    return err;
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

    err = uart_set_pin(MB_PORT_NUM, 17, 16, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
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
