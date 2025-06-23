#include <stdio.h>
#include <string.h>
#include "esp_log.h"
#include <math.h>
#include <i2cdev.h> // Include the header file for i2c_dev_t
#include <ds3231.h> // Ensure this file is available in your project
#include "rtc_ds3231.h"
#include <stdbool.h>
#include <time.h>

#include "cJSON.h"
#include "json.h"
#include "mqtt.h"
#include "modbus.h"
#include "modbus_params.h"
#include "sd_card.h"
#include "wifi.h"
static const char *TAG = "json";

// Volatile string to hold the current coil states
volatile char coil_states[5] = "00000"; // 4 coils + null terminator

volatile bool is_fault = true;               // Flag to indicate a fault
// Previous string to compare coil states
static char previous_states[5] = "00000";

uint32_t preTemp = 0;
static uint8_t telemetry_size = 0;

void split_date_time(const char *input);

char* create_cnt(char *cnt_type,int i) {
    cJSON *root, *pc, *cnt;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Failed to create root JSON object");
        return NULL;
    }
    int num = 1234 + i;
    
    // Method 1: Using itoa (Integer to String)
    char str[10];  
    itoa(num, str, 10);  // Convert to base 10 string
    printf("itoa: %s\n", str);
    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "SIR68326");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", str);
    cJSON_AddNumberToObject(root, "ty", 3);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Failed to add 'pc' object");
        cJSON_Delete(root);
        return NULL;
    }

    cnt = cJSON_AddObjectToObject(pc, "m2m:cnt");
    if (!cnt) {
        ESP_LOGE(TAG, "Failed to add 'm2m:cnt' object");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(cnt, "rn", cnt_type);
    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    if (!json_string) {
        ESP_LOGE(TAG, "Failed to print JSON string");
    }
    cJSON_Delete(root);

    return json_string;
}

char* create_cnt_sub(char* sub_type, char* nu, char* id, int i){
    cJSON *root, *pc, *sub, *enc, *net_array, *chty_array, *nu_array;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Failed to create root JSON object");
        return NULL;
    }
    int num = 5678 + i;
    
    // Method 1: Using itoa (Integer to String)
    char str[10];  
    itoa(num, str, 10);  // Convert to base 10 string
    printf("itoa: %s\n", str);
    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", id);
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", str);
    cJSON_AddNumberToObject(root, "ty", 23);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Failed to add 'pc' object");
        cJSON_Delete(root);
        return NULL;
    }

    sub = cJSON_AddObjectToObject(pc, "m2m:sub");
    if (!sub) {
        ESP_LOGE(TAG, "Failed to add 'm2m:sub' object");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(sub, "rn", sub_type);

    enc = cJSON_AddObjectToObject(sub, "enc");
    if (!enc) {
        ESP_LOGE(TAG, "Failed to add 'enc' object");
        cJSON_Delete(root);
        return NULL;
    }

    net_array = cJSON_AddArrayToObject(enc, "net");
    if (!net_array) {
        ESP_LOGE(TAG, "Failed to add 'net' array");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(net_array, cJSON_CreateNumber(3));

    chty_array = cJSON_AddArrayToObject(enc, "chty");
    if (!chty_array) {
        ESP_LOGE(TAG, "Failed to add 'chty' array");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(chty_array, cJSON_CreateNumber(4));

    cJSON_AddBoolToObject(sub, "eeno", true);

    nu_array = cJSON_AddArrayToObject(sub, "nu");
    if (!nu_array) {
        ESP_LOGE(TAG, "Failed to add 'nu' array");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(nu_array, cJSON_CreateString(nu));

    cJSON_AddNumberToObject(sub, "nct", 1);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    if (!json_string) {
        ESP_LOGE(TAG, "Failed to print JSON string");
    }

    cJSON_Delete(root);

    return json_string;
}

char* connect_timesync_payload(char* dev_ID) {   // chnages : to, devId
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15182");   // ( Device to Cloud on “DEVTMCNT” container);
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "m_timesync4634");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "msgTy", "04");
    char* ot = ot_stamp();
    // char ot_buffer[50];  // Adjust size as needed
    // snprintf(ot_buffer, sizeof(ot_buffer), "\"%s\"", ot_stamp());
    // cJSON_AddStringToObject(root, "ot", ot_buffer);

    cJSON_AddStringToObject(root, "ot", "");

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("DEVTMCNT"));
    cJSON_AddStringToObject(cin, "cnf", "irn:tsyn");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID","0422500004");
    cJSON_AddStringToObject(con, "vndID","68");
    cJSON_AddStringToObject(con, "msgTy","04");
    cJSON_AddStringToObject(con, "imei","");
    cJSON_AddStringToObject(con, "cidFg","M");
    cJSON_AddStringToObject(con, "cid","08:D1:F9:A1:9C:90");
    cJSON_AddStringToObject(con, "fwVer","1.0");
    cJSON_AddNumberToObject(con, "lat",18.703747);
    cJSON_AddNumberToObject(con, "lng",73.785453);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* connect_timesync_ack_response(char* dev_ID, char* acVal) {  // changes : to, devId
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");              // (device to Cloud on ACKCNT container);
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "m_timeresp7633");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));
    cJSON_AddStringToObject(lbl, "cnf", "irn:tsynR");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "0422500004");
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "msgTy", "04");
    cJSON_AddStringToObject(con, "ctlTy", "03");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ackval", acVal);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* monitoring(char* dev_ID, char* ast_ID, char* pst_ID) {  // changes : to, devId,astId
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15184");            // (Device to Cloud on MNTCNT container);
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "m_mntSIR68326");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("MNTCNT"));
    cJSON_AddStringToObject(cin, "cnf", "irn:mnt");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    
    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", "03");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", "04");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    
    char* keys[] = {
        "voltR",
        "voltY",
        "voltB",
        "volRY",
        "volYB",
        "volBR",
        "currR",
        "currY",
        "currB",
        "kwR",
        "kwY",
        "kwB",
        "kvarR",
        "kvarY",
        "kvarB",
        "kvaR",
        "kvaY",
        "kvaB",
        "powFR",
        "powFY",
        "powFB",
        "powFT",
        "freqY",
        "power",
        "kvarT",
        "kvaT",
        "eneCn",
        "eneEx",
        "rpLg",
        "rpLd",
        "thdVR",
        "thdVY",
        "thdVB",
        "thdCR",
        "thdCY",
        "thdCB",
        "currN"
    };

    //cJSON_AddNumberToObject(con, "iKVAh", 0.4);      //Import KVAh iKVAh Value can be upto 2 decimal places.
    //cJSON_AddNumberToObject(con, "eKVAh", 0.4);    // 76 Export KVAh eKVAh

    for(int i = 0 ; i < sizeof(keys) / sizeof(keys[0]); i++) {
        // float val = master_read_holding_register_float_Swap(i);
        float val = master_read_holding_register_float_test(i + 39);
        cJSON_AddNumberToObject(con, keys[i], val);
    }
    cJSON_AddStringToObject(root, "rvi", "3");
    json_string = cJSON_Print(root);
    cJSON_Delete(root);
    return json_string;
}

char* ext_monitoring(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type, uint8_t count, char* ty_values[], char* val_values[]) {
    cJSON *root, *pc, *cin, *con, *lbl, *extObj, *extObj_item;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R13911");//R12954
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "m_extmntSIR68326");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("MNTCNT"));
    cJSON_AddStringToObject(cin, "cnf", "irn:exMnt");


    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "0422500004");
    cJSON_AddStringToObject(con, "astID", "0421300001");
    cJSON_AddStringToObject(con, "pstID", "0420700003");
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", "13");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);

    extObj = cJSON_AddArrayToObject(con, "extObj");
    if (!extObj) {
        ESP_LOGE(TAG, "Failed to add 'extObj' array");
        cJSON_Delete(con);
        return NULL;
    }

    for (uint8_t i = 0; i < count; ++i) {
        extObj_item = cJSON_CreateObject();
        if (!extObj_item) {
            ESP_LOGE(TAG, "Failed to create 'extObj' item at index %zu", i);
            cJSON_Delete(con);
            return NULL;
        }
        cJSON_AddStringToObject(extObj_item, "ty", ty_values[i]);
        cJSON_AddStringToObject(extObj_item, "val", val_values[i]);
        cJSON_AddItemToArray(extObj, extObj_item);
    }

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sensor_values(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type) {
    cJSON *root, *pc, *cin, *con, *lbl, *senObj_item, *senObj;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R13911");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "ppppppppppppppppppppp");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("MNTCNT"));
    cJSON_AddStringToObject(cin, "cnf", "irn:smnt");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);

    senObj = cJSON_AddArrayToObject(con, "senObj");
    if (!senObj) {
        ESP_LOGE(TAG, "Failed to add 'extObj' array");
        cJSON_Delete(con);
        return NULL;
    }

    senObj_item = cJSON_CreateObject();
    if (!senObj_item) {
        ESP_LOGE(TAG, "Failed to create 'extObj' item");
        cJSON_Delete(con);
        return NULL;
    }
    cJSON_AddStringToObject(senObj_item, "ty", "01");
    float val = master_read_coil(12); // Read the value from the sensor
    cJSON_AddNumberToObject(senObj_item, "val", val);
    cJSON_AddItemToArray(senObj, senObj_item);


    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* alert(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* atl_type, char* atl_val) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15186");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "ALTCNTTTTTTTTTTT");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ALTCNT"));
    cJSON_AddStringToObject(cin, "cnf", "irn:alert");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "02");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "altTy", atl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "altVal", atl_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}
// char* control_ack(char* ot_tmp,char* cmd_ID, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val)
char* control_ack(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val,char* msg_type) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }
    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "ACKKkkkkkkkkkk");
    cJSON_AddNumberToObject(root, "ty", 4);
     char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    printf("6\n");
    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    printf("7\n");
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));
    printf("8\n");
    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    printf("9\n");
    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", msg_type);
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", ctl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ackVal", ack_val);
    printf("10\n");
    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    printf("11\n");
    cJSON_Delete(root);
    printf("12\n");
    return json_string;
}

char* schedule_resp(char* vnd_ID, char* ctl_type, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;
    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "SCHCNTTTTTTTTTT");
    cJSON_AddNumberToObject(root, "ty", 4);   
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");   // when i use vnd_ID it gives error (Guru meditatuion)
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", ctl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ackVal", ack_val);
    cJSON_AddStringToObject(root, "rvi", "3");
    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_done(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_id, char* sch_type, char* status) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "SCHCNTRRRRRRRR");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));
    // cJSON_AddStringToObject(cin, "cnf", "irn:schEx");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "schID", sch_id);
    cJSON_AddStringToObject(con, "schTy", sch_type);
    cJSON_AddStringToObject(con, "sts", status);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_reset_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "SCH_RESET_RESP");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2micin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", "05");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ackVal", ack_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_list_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_no, char* sch_id) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "SCH_LIST_RESP_GET");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));


    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "06");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", "06");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "schNo", sch_no);
    cJSON_AddStringToObject(con, "schId", sch_id);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* rule_executed_resp(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* rule_id, char* ast_IDA, int acVal, char* ruOut, char* act) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R15187");
    cJSON_AddStringToObject(root, "fr", "SIR68326");
    cJSON_AddStringToObject(root, "rqi", "RULE_EXECUTED_RESP");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2m:cin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'mim:cin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "lbl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("ACKCNT"));

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "07");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ruleID", rule_id);
    cJSON_AddStringToObject(con, "astIDA", ast_IDA);
    cJSON_AddNumberToObject(con, "acVal", acVal);
    cJSON_AddStringToObject(con, "ruOut", ruOut);
    cJSON_AddStringToObject(con, "act", act);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

void split_date_time(const char *input) {
    char dd[3];  // "26"
    char mm[3];  // "10"
    char yy[5];  // "2022"
    char hr[3];  // "07"
    char min[3];  // "15"
    char sec[3];  // "23"
    char wom[2];  // "4"

    // Copy parts of the input string to the corresponding parts
    strncpy(dd, input, 2);
    dd[2] = '\0';

    strncpy(mm, input + 2, 2);
    mm[2] = '\0';

    strncpy(yy, input + 4, 4);
    yy[4] = '\0';

    strncpy(hr, input + 8, 2);
    hr[2] = '\0';

    strncpy(min, input + 10, 2);
    min[2] = '\0';

    strncpy(sec, input + 12, 2);
    sec[2] = '\0';

    strncpy(wom, input + 14, 1);
    wom[1] = '\0';

    // Print the parts to verify
    printf("Part 1: %s\n", dd);
    printf("Part 2: %s\n", mm);
    printf("Part 3: %s\n", yy);
    printf("Part 4: %s\n", hr);
    printf("Part 5: %s\n", min);
    printf("Part 6: %s\n", sec);
    printf("Part 7: %s\n", hr);
}

void wkdy_parse(char *week) {
    uint8_t len = strlen(week);
    for(int i = 0; i < len; i++) {
        if(week[i] == '1') {
            switch (i) {
            case 0:
            case 1:
                //code for enabling Sunday
                break;
            case 2:
                //code for enabling Monday
                break;
            case 3:
                //code for enabling Tuesday
                break;
            case 4:
                //code for enabling Wednesday
                break;
            case 5:
                //code for enabling Thursday
                break;
            case 6:
                //code for enabling Friday
                break;
            case 7:
                //code for enabling Saturday
                break;
            default:
                break;
            }
        }
    }
}

char* dgt_stamp(void) {
    struct tm raw_ts = getClock();
    // Allocate memory for the timestamp (DDMMYYYYHH24MISS)
    char *timestamp = (char *)malloc(70); // "DDMMYYYYHH24MISS\0" needs 15 bytes

    // if (timestamp == NULL) {
    //     printf("Memory allocation failed\n");
    //     return 1;
    // }
    raw_ts.tm_year = raw_ts.tm_year + 1900;
    // Format the timestamp as DDMMYYYYHH24MISS
    sprintf(timestamp, "%02d%02d%04d%02d%02d%02d", 
            raw_ts.tm_mday, raw_ts.tm_mon + 1, raw_ts.tm_year, raw_ts.tm_hour, raw_ts.tm_min, raw_ts.tm_sec);

    //printf("Timestamp: %s\n", timestamp);
    return timestamp;
}

char* ot_stamp(void) {
    struct tm raw_ts = getClock();
    // Allocate memory for the timestamp (DDMMYYYYHH24MISS)
    char *timestamp = (char *)malloc(70); // "DDMMYYYYHH24MISS\0" needs 15 bytes

    // if (timestamp == NULL) {
    //     printf("Memory allocation failed\n");
    //     return 1;
    // }
    raw_ts.tm_year = raw_ts.tm_year + 1900;

    // Format the timestamp as DDMMYYYYHH24MISS
    sprintf(timestamp, "%04d%02d%02dT%02d%02d%02d", 
            raw_ts.tm_year, raw_ts.tm_mon + 1, raw_ts.tm_mday, raw_ts.tm_hour, raw_ts.tm_min, raw_ts.tm_sec);

    printf("Timestamp in ot_stamp: %s\n", timestamp);
    return timestamp;
}

void write_response_int(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_holding_register(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_float(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_holding_register_float_test(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        telemetry_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void write_response_coil(int cid){
    cJSON *root = cJSON_CreateObject();
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }
    float val = master_read_coil(cid);

    cJSON_AddNumberToObject(root, device_parameters[cid].param_key, val);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        printf("JSON_DATA in json file %s\n", json_string);
        attribute_publish(json_string);
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");
    }
    cJSON_Delete(root);
}

void log_heap_info(const char *context) {
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_8BIT); // Default heap for most allocations
    ESP_LOGI(TAG, "Heap info at %s:", context);
    ESP_LOGI(TAG, "  Total free bytes: %d", info.total_free_bytes);
    ESP_LOGI(TAG, "  Largest free block: %d", info.largest_free_block);
    ESP_LOGI(TAG, "  Total allocated bytes: %d", info.total_allocated_bytes);
    ESP_LOGI(TAG, "  Minimum free bytes ever: %d", info.minimum_free_bytes);
}

void telemetry_json(uint64_t timestamp)
{
    cJSON *root = cJSON_CreateObject(); 
    if (!root)
    {
        ESP_LOGE(TAG, "Failed to create JSON object");
        return;
    }

    cJSON *values = cJSON_CreateObject();
    if(!values){
        ESP_LOGE(TAG, "Failed to create JSON object");
        cJSON_Delete(root);
        return;
    }
    cJSON_AddNumberToObject(root, "ts", timestamp);
    cJSON_AddItemToObject(root, "values", values);

    char *keysCoil[] = {
        "SLV_DLY_S_1",
        "SLV_DLY_S_2",
        "SLV_DLY_S_3",
        "SLV_DLY_S_4",
        "SLV_DLY_S_5",
        "SLV_DLY_S_6",
        "SLV_DLY_1",
        "SLV_DLY_2",
        "SLV_DLY_3",    
        "SLV_DLY_4",
        "SLV_DLY_5",
        "SLV_DLY_6",
        "OH_TNK_LVL_SNR",
        "UG_TNK_LVL_SNR",
        "LOW_LVL_OH_TNK_SET",
        "HIGH_LVL_OH_TNK_SET",
        "PMP_START_DELAY_SET",
        "PMP_STOP_DELAY_SET",
        "PMP_START_DELAY_OH",
        "PMP_STOP_DELAY_OH",
        "H_LVL_UG_TNK_SET",
        "LOW_LEVEL_UG_TANK_SET",
        "PMP_START_DELAY_UG",
        "PMP_STOP_DELAY_UG",
        "PUMP_1",   
        "PUMP_2",
        "LOW_LEVEL_BYPASS",
        "P_1_SCHEDULE",
        "P_2_SCHEDULE",
        "Instant ON CMD P1",
        "Instant OFF CMD P1",
        "Instant ON CMD P2",
        "Instant OFF CMD P2",
        "IFD_DOOR_OPEN",
        "PWR_OFF",
        "P1_TRIP",
        "P1_RUN",
        "P2_TRIP",
        "P2_RUN",
    };
    char *keysHoldings_16[] = {
        "V1_R",
        "V1_Y",
        "V1_B",
        "V1_RY",
        "V1_YB",
        "V1_RB",
        "I1_R",
        "I1_Y",
        "I1_B",
        "Ac_P1_R",
        "Ac_P1_Y",
        "Ac_P1_B",
        "Ap_P1_R",
        "Ap_P1_Y",
        "Ap_P1_B",
        "Re_P1_R",
        "Re_P1_Y",
        "Re_P1_B",
        "PF1_R",
        "PF1_Y",
        "PF1_B",
        "PF1_TOT",
        "F1",
        "TOT_Ac_P1",
        "TOT_Ap_P1",
        "TOT_R_P1",
        "E_TOT_Ac_IMPORT1",
        "E_TOT_Ac_EXPORT1",
        "RE_IMPORT1",
        "RE_EXPORT1",
        "TOT_HD_VR1",
        "TOT_HD_VY1",
        "TOT_HD_VB1",
        "TOT_HD_IR1",
        "TOT_HD_IY1",
        "TOT_HD_IB1",
        "Nutral_Cur1",
        "V2_R",
        "V2_Y",
        "V2_B",
        "V2_RY",
        "V2_YB",
        "V2_RB",
        "I2_R",
        "I2_Y",
        "I2_B",
        "Ac_P2_R",
        "Ac_P2_Y",
        "Ac_P2_B",
        "Ap_P2_R",
        "Ap_P2_Y",
        "Ap_P2_B",
        "R_P2_R",
        "R_P2_Y",
        "R_P2_B",
        "PF2_R",
        "PF2_Y",
        "PF2_B",
        "PF2_TOT",
        "F2",
        "TOT_Ac_P2",
        "TOT_Ap_P2",
        "TOT_R_P2",
        "E_TOT_Ac_IMPORT2",
        "E_TOT_Ac_EXPORT2",
        "RE_IMPORT2",
        "RE_EXPORT2",
        "TOT_HD_VR2",
        "TOT_HD_VY2",
        "TOT_HD_VB2",
        "TOT_HD_IR2",
        "TOT_HD_IY2",
        "TOT_HD_IB2",
        "Nutral_Cur2",
    };
    // char *keysHoldings_32[] = {

    // };
    size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
    bool valuesCoil[sizeOfCoil];

    size_t sizeOfHoldings_16 = sizeof(keysHoldings_16) / sizeof(keysHoldings_16[0]);
    float valuesHoldings_16[sizeOfHoldings_16];
    
    for (size_t i = 0; i < sizeOfCoil; i++)
    {   
        valuesCoil[i] = master_read_coil(i);
    }
    
    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {   
        float val = master_read_holding_register(sizeOfCoil + i); 
        valuesHoldings_16[i] = val;
    }    
      
    // Add key-value pairs to the "values" object
    for (size_t i = 0; i < sizeOfCoil; i++)
    {
        cJSON_AddBoolToObject(values, keysCoil[i], valuesCoil[i]);
    }
    for (size_t i = 0; i < sizeOfHoldings_16; i++)
    {
        cJSON_AddNumberToObject(values, keysHoldings_16[i], valuesHoldings_16[i]);
    } 

    telemetry_size = sizeOfCoil + sizeOfHoldings_16;

    cJSON_AddBoolToObject(values, "isFault", is_fault);

    char *json_string = cJSON_Print(root);
    if (json_string)
    {
        // printf("JSON_DATA in json file %s\n", json_string);
        if(!wifi_connected || !mqtt_connected){
            char filename[32];  // Increased size to accommodate full uint64_t
            snprintf(filename, sizeof(filename), "tel_%lld.json", timestamp);
            printf("filename %s\n", filename);
            create_file(filename,json_string);
        }else{
            printf("JSON_DATA in json file %s\n", json_string);
            telemetry_publish(json_string);
        }
    }
    else
    {
        ESP_LOGE(TAG, "Failed to create JSON string");

    }
    ESP_LOGI(TAG, "After freeing, Free Heap: %" PRIu32 "\n", esp_get_free_heap_size());
    log_heap_info("after processing");
    cJSON_Delete(root);
}

bool fault_check() {
    // Read coil states once
   
    ESP_LOGI(TAG, "Free heap after coil read: %ld bytes", esp_get_free_heap_size());

    if (strcmp(coil_states, previous_states) != 0) {  // Change detected
        cJSON *root = cJSON_CreateObject();
        if (!root) {
            ESP_LOGE(TAG, "Failed to create JSON object");
            return true;
        }

        // Define Modbus Coil Names
        const char *keysCoil[] = {
            "SLV_DLY_S_1",
            "SLV_DLY_S_2",
            "SLV_DLY_S_3",
            "SLV_DLY_S_4",
            "SLV_DLY_S_5",
            "SLV_DLY_S_6",
            "SLV_DLY_1",
            "SLV_DLY_2",
            "SLV_DLY_3",    
            "SLV_DLY_4",
            "SLV_DLY_5",
            "SLV_DLY_6",
            "OH_TNK_LVL_SNR",
            "UG_TNK_LVL_SNR",
            "LOW_LVL_OH_TNK_SET",
            "HIGH_LVL_OH_TNK_SET",
            "PMP_START_DELAY_SET",
            "PMP_STOP_DELAY_SET",
            "PMP_START_DELAY_OH",
            "PMP_STOP_DELAY_OH",
            "H_LVL_UG_TNK_SET",
            "LOW_LEVEL_UG_TANK_SET",
            "PMP_START_DELAY_UG",
            "PMP_STOP_DELAY_UG",
            "PUMP_1",   
            "PUMP_2",
            "LOW_LEVEL_BYPASS",
            "P_1_SCHEDULE",
            "P_2_SCHEDULE",
            "Instant ON CMD P1",
            "Instant OFF CMD P1",
            "Instant ON CMD P2",
            "Instant OFF CMD P2",
            "IFD_DOOR_OPEN",
            "PWR_OFF",
            "P1_TRIP",
            "P1_RUN",
            "P2_TRIP",
            "P2_RUN",
        };
        
        size_t sizeOfCoil = sizeof(keysCoil) / sizeof(keysCoil[0]);
        bool valuesCoil[sizeOfCoil];

        // Read coils only once
        for (size_t i = 0; i < sizeOfCoil; i++) {
            valuesCoil[i] = (coil_states[i] == '1');  // Use stored values
        }

        ESP_LOGI(TAG, "Free heap before JSON build: %ld bytes", esp_get_free_heap_size());

        // Add data to JSON object
        for (size_t i = 0; i < sizeOfCoil; ++i) {
            cJSON_AddBoolToObject(root, keysCoil[i], valuesCoil[i]);
        }
        cJSON_AddBoolToObject(root, "isFault", is_fault);
        cJSON_AddStringToObject(root, "faultMessage", coil_states);
        cJSON_AddStringToObject(root, "previousStates", previous_states);

        // Generate JSON string
        char *json_string = cJSON_PrintUnformatted(root);
        if (json_string) {
            telemetry_publish(json_string); 
        } else {
            ESP_LOGE(TAG, "Failed to create JSON string");
        }

        cJSON_Delete(root);  // Free JSON object

        ESP_LOGI(TAG, "Free heap after JSON publish: %ld bytes", esp_get_free_heap_size());
        // Store previous states safely
        strncpy(previous_states, coil_states, sizeof(previous_states) - 1);
        previous_states[sizeof(previous_states) - 1] = '\0';  
        return true;
    }else{
        return false;
    }
}