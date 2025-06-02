#include <stdio.h>
#include <string.h>
#include <time.h>

#include "json.h"
#include "mqtt.h"
#include "esp_log.h"
#include "rtc_ds3231.h"
#include "modbus.h"
static const char *TAG = "json";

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
    cJSON_AddStringToObject(root, "to", "SIR6879c");
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
// char* create_devcnt_sub() {
//     cJSON *root, *pc, *sub, *nu;
//     char *json_string = NULL;

//     root = cJSON_CreateObject();
//     if (!root) {
//         ESP_LOGE(TAG, "Error creating cJSON object.\n");
//         return NULL;
//     }

//     cJSON_AddNumberToObject(root, "op", 1);
//     cJSON_AddStringToObject(root, "to", "<container-ResourceId>");
//     cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
//     cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
//     cJSON_AddNumberToObject(root, "ty", 23);

//     pc = cJSON_AddObjectToObject(root, "pc");
//     if (!pc) {
//         ESP_LOGE(TAG, "Error adding object 'pc'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }

//     sub = cJSON_AddObjectToObject(pc, "m2m:sub");
//     if (!sub) {
//         ESP_LOGE(TAG, "Error adding object 'm2m:sub'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }

//     nu = cJSON_AddArrayToObject(sub, "nu");
//     if (!nu) {
//         ESP_LOGE(TAG, "Error adding array 'nu'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }
//     cJSON_AddItemToArray(nu, cJSON_CreateString("<registrarUrl>/oneM2M/req/irn/conn/json"));

//     cJSON_AddNumberToObject(sub, "nct", 1);

//     cJSON_AddStringToObject(pc, "rvi", "3");

//     json_string = cJSON_Print(root);
//     cJSON_Delete(root);

//     return json_string;
// }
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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

    cJSON_AddStringToObject(con, "devID","0422500005");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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

    cJSON_AddStringToObject(con, "devID", "0422500005");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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

    cJSON_AddStringToObject(con, "devID", "0422500003");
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

char* sensor_values(char* dev_ID, char* ast_ID, char* pst_ID, char* ast_type, uint8_t count, char* ty_values[], float val_values[]) {
    cJSON *root, *pc, *cin, *con, *lbl, *senObj_item, *senObj;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "R13911");
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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

    for (uint8_t i = 0; i < count; ++i) {
        senObj_item = cJSON_CreateObject();
        if (!senObj_item) {
            ESP_LOGE(TAG, "Failed to create 'extObj' item at index %zu", i);
            cJSON_Delete(con);
            return NULL;
        }
        cJSON_AddStringToObject(senObj_item, "ty", ty_values[i]);
        cJSON_AddNumberToObject(senObj_item, "val", val_values[i]);
        cJSON_AddItemToArray(senObj, senObj_item);
    }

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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(con, "msgTy", msg_type);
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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

    if (timestamp == NULL) {
        printf("Memory allocation failed\n");
        return 1;
    }
    raw_ts.tm_year = raw_ts.tm_year + 1900;
    // Format the timestamp as DDMMYYYYHH24MISS
    sprintf(timestamp, "%02d%02d%04d%02d%02d%02d", 
            raw_ts.tm_mday, raw_ts.tm_mon + 1, raw_ts.tm_year, raw_ts.tm_hour, raw_ts.tm_min, raw_ts.tm_sec);

    printf("Timestamp in dgt_stamp: %s\n", timestamp);
    return timestamp;
}

char* ot_stamp(void) {
    struct tm raw_ts = getClock();
    // Allocate memory for the timestamp (DDMMYYYYHH24MISS)
    char *timestamp = (char *)malloc(70); // "DDMMYYYYHH24MISS\0" needs 15 bytes

    if (timestamp == NULL) {
        printf("Memory allocation failed\n");
        return 1;
    }
    raw_ts.tm_year = raw_ts.tm_year + 1900;
    // Format the timestamp as DDMMYYYYHH24MISS
    sprintf(timestamp, "%04d%02d%02dT%02d%02d%02d", 
            raw_ts.tm_year, raw_ts.tm_mon + 1, raw_ts.tm_mday, raw_ts.tm_hour, raw_ts.tm_min, raw_ts.tm_sec);

    printf("Timestamp in ot_stamp: %s\n", timestamp);
    return timestamp;
}