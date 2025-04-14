#ifndef MODBUS_H
#define MODBUS_H
#include "esp_modbus_master.h"
#include "modbus_params.h"  // for modbus parameters structures
#include "mbcontroller.h"
#include "sdkconfig.h"
#include <time.h>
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
enum { 
    // All coils
    CID_COIL_0 = 0, 
    CID_COIL_1,
    CID_COIL_2,  
    CID_COIL_3, 
    CID_COIL_4,
    CID_COIL_5,
    CID_COIL_6,
    CID_COIL_7,
    CID_COIL_8,
    CID_COIL_9,
    CID_COIL_10,
    CID_COIL_11,
    CID_COIL_12,
    CID_COIL_13,
    CID_COIL_14,
    CID_COIL_15,
    CID_COIL_16,
    CID_COIL_17,
    CID_COIL_18,
    CID_COIL_19,
    CID_COIL_20,
    CID_COIL_21,
    CID_COIL_22,
    CID_COIL_23, 
    CID_COIL_24,
    CID_COIL_25, 
    CID_COIL_26,
    CID_COIL_27,
    CID_COIL_28,
    CID_COIL_29,
    CID_COIL_30,
    CID_COIL_31,
    CID_COIL_32,
    CID_COIL_33,
    // ALL holding registers
    CID_HOLD_DATA_0,
    CID_HOLD_DATA_1,
    CID_HOLD_DATA_2,
    CID_HOLD_DATA_3,
    CID_HOLD_DATA_4,
    CID_HOLD_DATA_5,
    CID_HOLD_DATA_6,
    CID_HOLD_DATA_7,
    CID_HOLD_DATA_8,
    CID_HOLD_DATA_9,
    CID_HOLD_DATA_10,
    CID_HOLD_DATA_11,
    CID_HOLD_DATA_12,
    CID_HOLD_DATA_13,
    CID_HOLD_DATA_14,
    CID_HOLD_DATA_15,
    CID_HOLD_DATA_16,
    CID_HOLD_DATA_17,
    CID_HOLD_DATA_18,
    CID_HOLD_DATA_19,
    CID_HOLD_DATA_20,
    CID_HOLD_DATA_21,
    CID_HOLD_DATA_22,
    CID_HOLD_DATA_23,
    CID_HOLD_DATA_24,
    CID_HOLD_DATA_25,
    CID_HOLD_DATA_26,
    CID_HOLD_DATA_27,
    CID_HOLD_DATA_28,
    CID_HOLD_DATA_29,
    CID_HOLD_DATA_30,
    CID_HOLD_DATA_31,
    CID_HOLD_DATA_32,
    CID_HOLD_DATA_33,
    CID_HOLD_DATA_34,
    CID_HOLD_DATA_35,
    CID_HOLD_DATA_36,
    CID_HOLD_DATA_37,
    CID_HOLD_DATA_38,
    CID_HOLD_DATA_39,
    CID_HOLD_DATA_40,
    CID_HOLD_DATA_41,
    CID_HOLD_DATA_42,
    CID_HOLD_DATA_43,
    CID_HOLD_DATA_44,
    CID_HOLD_DATA_45,
    CID_HOLD_DATA_46,
    CID_HOLD_DATA_47,
    CID_HOLD_DATA_48,
    CID_HOLD_DATA_49,
    CID_HOLD_DATA_50,
    CID_HOLD_DATA_51,
    CID_HOLD_DATA_52,
    CID_HOLD_DATA_53,
    CID_HOLD_DATA_54,
    CID_HOLD_DATA_55,
    CID_HOLD_DATA_56,
    CID_HOLD_DATA_57,
    CID_HOLD_DATA_58,
    CID_HOLD_DATA_59,
    CID_HOLD_DATA_60,
    CID_HOLD_DATA_61,
    CID_HOLD_DATA_62,
    CID_HOLD_DATA_63,
    CID_HOLD_DATA_64,
    CID_HOLD_DATA_65,
    CID_HOLD_DATA_66,
    CID_HOLD_DATA_67,
    CID_HOLD_DATA_68,
    CID_HOLD_DATA_69,
    CID_HOLD_DATA_70,
    CID_HOLD_DATA_71,
    CID_HOLD_DATA_72,
    CID_HOLD_DATA_73,
    CID_HOLD_DATA_74,
    CID_HOLD_DATA_75,
    CID_HOLD_DATA_76,
    CID_HOLD_DATA_77,
    CID_HOLD_DATA_78,
    CID_HOLD_DATA_79,
    CID_HOLD_DATA_80,
    CID_HOLD_DATA_81,
    CID_HOLD_DATA_82,
    CID_HOLD_DATA_83,
    CID_HOLD_DATA_84,
    CID_HOLD_DATA_85,
    CID_HOLD_DATA_86,
    CID_HOLD_DATA_87,
    CID_HOLD_DATA_88,
    CID_HOLD_DATA_89,
    CID_HOLD_DATA_90,
    CID_HOLD_DATA_91,
    CID_HOLD_DATA_92,
    CID_HOLD_DATA_93,
    CID_HOLD_DATA_94,
    CID_HOLD_DATA_95,
    CID_HOLD_DATA_96,
    CID_COUNT
};

extern const mb_parameter_descriptor_t device_parameters[];
extern const uint16_t num_device_parameters;
float master_read_coil(uint16_t cid);
float master_read_holding_register(uint16_t cid);
esp_err_t master_write_holding_register_int(uint16_t cid, uint32_t value);
esp_err_t master_write_holding_register_float(uint16_t cid, float value);
esp_err_t master_write_coil(uint16_t cid, uint8_t value);
uint32_t master_read_holding_register_32U(uint16_t cid);
esp_err_t master_init(void);
float master_read_holding_register_float(uint16_t cid);
float master_read_holding_register_float_test(uint16_t cid);
extern volatile bool is_disconnected; 
extern volatile bool is_connected;
extern time_t start_time;
extern time_t current_time;

#endif // MODBUS_H
