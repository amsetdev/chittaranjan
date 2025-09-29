#include <stdio.h>
#include <string.h>
#include <time.h>
#include "json.h"
#include "mqtt.h"
#include "esp_log.h"
#include "rtc_ds3231.h"
#include "sd_card.h"
#include "modbus.h"
static const char *TAG = "json";

// List of devices
DeviceConfig devices[] = {
    { "08", "0420800003", "0420100003" },  // Pump control panel
    { "08", "0420800002", "0420100002" },  // Pump control panel            
    { "04", "0420400002", "0420100002" },  // Pump meter
    { "04", "0420400003", "0420100003" },  // Pump meter
    { "05", "0420500004", "0420200002" },  // Pump sensor   : oh_lvl
    { "05", "0420500003", "0420300002" }   // Pump sensor 2 : ug_lvl
};


// Schedule and Rule Flags 
bool restricted = false; // Flag to indicate restricted action
volatile char alert_1[] = "0000";
volatile char alert_pre_1[] = "0000";
bool alert_flag = false; // Flag to indicate if an alert needs to be sent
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
    cJSON_AddStringToObject(root, "to", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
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

char* create_devcnt_sub() {
    cJSON *root, *pc, *sub, *nu;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-ResourceId>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 23);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    sub = cJSON_AddObjectToObject(pc, "m2m:sub");
    if (!sub) {
        ESP_LOGE(TAG, "Error adding object 'm2m:sub'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    nu = cJSON_AddArrayToObject(sub, "nu");
    if (!nu) {
        ESP_LOGE(TAG, "Error adding array 'nu'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(nu, cJSON_CreateString("<registrarUrl>/oneM2M/req/irn/conn/json"));

    cJSON_AddNumberToObject(sub, "nct", 1);

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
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
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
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
    cJSON_AddStringToObject(root, "to", DEVTMCNT);              // ( Device to Cloud on “DEVTMCNT” container);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "m_timesync4634");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "msgTy", "04");                   // Message Type 04 - Time Sync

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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "vndID","68");
    cJSON_AddStringToObject(con, "msgTy", "04");
    cJSON_AddStringToObject(con, "imei","");
    cJSON_AddStringToObject(con, "cidFg","M");
    cJSON_AddStringToObject(con, "cid", "08:D1:F9:A1:9C:90");
    cJSON_AddStringToObject(con, "fwVer","1.0");
    cJSON_AddNumberToObject(con, "lat", 18.703747);
    cJSON_AddNumberToObject(con, "lng", 73.785453);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* connect_timesync_ack_response(char* dev_ID, char* acVal) {        // changes : to, devId
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);              // (device to Cloud on ACKCNT container);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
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

char* monitoring(char* msgTy, uint8_t *mon_offset, char* resId, char* astId, char* pstId, char* astTy) {  // changes : to, devId,astId
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", resId);                          // (Device to Cloud on MNTCNT container);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "monitoring-task");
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
    
    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", astId);
    cJSON_AddStringToObject(con, "pstID", pstId);
    cJSON_AddStringToObject(con, "vndID", VENDOR_ID);
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", msgTy);
    cJSON_AddStringToObject(con, "astTy", astTy);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    
    char* keys[] = {
        "voltR",    // Voltage ( R )
        "voltY",    // Voltage ( Y )
        "voltB",    // Voltage ( B )
        "volRY",    // Voltage ( R-Y )
        "volYB",    // Voltage ( Y-B )
        "volBR",    // Voltage ( R-B )
        "currR",    // Current ( R )
        "currY",    // Current ( Y )
        "currB",    // Current ( B )
        "kwR",      // Active Power ( KW ) ( R )
        "kwY",      // Active Power ( KW ) ( Y )
        "kwB",      // Active Power ( KW ) ( B )
        "kvarR",    // Apparent Power ( Kvar ) ( R )
        "kvarY",    // Apparent Power ( Kvar ) ( Y )
        "kvarB",    // Apparent Power ( Kvar ) ( B )
        "kvaR",     // Reactive Power ( Kva ) ( R )
        "kvaY",     // Reactive Power ( Kva ) ( Y )
        "kvaB",     // Reactive Power ( Kva ) ( B )
        "powFR",    // Power Factor ( R )
        "powFY",    // Power Factor ( Y )
        "powFB",    // Power Factor ( B )
        "powFT",    // Power Factor Total ( P.F )
        "freqY",    // Frequency
        "power",    // Total Active Power ( KW )
        "kvarT",    // Total Apparent Power ( KVAR Total )
        "kvaT",     // Total Reactive Power ( KVA Total )
        "eneCn",    // Energy ( kWH ) Total Active Power Import
        "eneEx",    // Energy ( kWH ) Total Active Power Export
        "rpLg",     // Import Reactive Energy ( KVAh Total )
        "rpLd",     // Export Reactive Energy ( KVAh Total )
        "thdVR",    // THD of Voltage ( R )
        "thdVY",    // THD of Voltage ( Y )
        "thdVB",    // THD of Voltage ( B )
        "thdCR",    // THD of Current ( R )
        "thdCY",    // THD of Current ( Y )
        "thdCB",    // THD of Current ( B )
        "currN",    // Neutral Current
        "iKVAh",    //Import KVAh iKVAh Value can be upto 2 decimal places.
        "eKVAh",      // 76 Export KVAh eKVAh
    };

    uint8_t size = (uint8_t)(sizeof(keys) / sizeof(keys[0]));
    printf("size is %d:",size);
    for(uint8_t i = 0 ; i < size; i++) {
        float val = master_read_holding_register_float_test(*mon_offset);
        cJSON_AddNumberToObject(con, keys[i], val);
        (*mon_offset)++;
    }
    cJSON_AddStringToObject(root, "rvi", "3");
    json_string = cJSON_Print(root);
    cJSON_Delete(root); 
    printf("mon_offset %d:",*mon_offset);
    return json_string;
}

char* sensor_values(char* ast_ID, char* pst_ID, uint8_t i) {
    cJSON *root, *pc, *cin, *con, *lbl, *senObj_item, *senObj;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", MNTCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "sensor-vlaues-task");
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
    uint8_t sensorIndx = (i == 0 ? 4 : 5);
    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", VENDOR_ID);
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", "01");                        // 01: Sensor Data
    cJSON_AddStringToObject(con, "astTy", devices[sensorIndx].assetType);        // Asset Type same of every sensor "05"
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
    cJSON_AddStringToObject(senObj_item, "ty", "01");                      // 01: LELVEL Sensor Type
    uint8_t level = ( i == 0 ? master_read_holding_register(OH_LEVEL) : master_read_holding_register(UG_LEVEL) );
    cJSON_AddNumberToObject(senObj_item, "val", level);
    cJSON_AddItemToArray(senObj, senObj_item);


    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* alert(char* atl_type, char* atl_val, char* resId) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", resId);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "alert-task");
    cJSON_AddNumberToObject(root, "ty", 4);
    char* ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot); // Free the ot string after use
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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[0].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[0].passetId);              
    cJSON_AddStringToObject(con, "vndID", VENDOR_ID);                       // Vendor ID same of every device 
    cJSON_AddStringToObject(con, "appID", APP_TYPE);                        // 04: 30/70 Lighting
    cJSON_AddStringToObject(con, "msgTy", "02");                            // 02: Alerts Data
    cJSON_AddStringToObject(con, "astTy", devices[0].assetType);            // Asset Type same of every device
    cJSON_AddStringToObject(con, "altTy", atl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt); // Free the dgt string after use
    cJSON_AddStringToObject(con, "altVal", atl_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* control_ack(char* ctl_type, char* ack_val ,char* msg_type, uint8_t pumpNo) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }
    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "control-ack-task");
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
    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[pumpNo].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[pumpNo].passetId);
    cJSON_AddStringToObject(con, "vndID", VENDOR_ID);
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", msg_type);
    cJSON_AddStringToObject(con, "astTy", devices[pumpNo].assetType);
    cJSON_AddStringToObject(con, "ctlTy", ctl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    cJSON_AddStringToObject(con, "ackVal", ack_val);
    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);
    return json_string;
}

char* schedule_resp(char* ctl_type, char* ack_val, uint8_t pumpIdx) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;
    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "Schedule-response-task");
    cJSON_AddNumberToObject(root, "ty", 4);   
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot); // Free the ot string after use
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
    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[pumpIdx].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[pumpIdx].passetId);
    cJSON_AddStringToObject(con, "vndID", "68");   // when i use vnd_ID it gives error (Guru meditatuion)
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", devices[pumpIdx].assetType);
    cJSON_AddStringToObject(con, "ctlTy", ctl_type);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt); // Free the dgt string after use
    cJSON_AddStringToObject(con, "ackVal", ack_val);
    cJSON_AddStringToObject(root, "rvi", "3");
    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_done(char* sch_id, char* sch_type, char* status, uint8_t sensorIdx) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "schedule-done-task");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot); // Free the ot string after use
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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[sensorIdx].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[sensorIdx].passetId);
    cJSON_AddStringToObject(con, "vndID", "68");                                // Vendor ID same of every device
    cJSON_AddStringToObject(con, "appID", APP_TYPE);                            // 04: 30/70 Lighting
    cJSON_AddStringToObject(con, "msgTy", "05");                                // for schedule executed msg type is 05 for each device
    cJSON_AddStringToObject(con, "astTy", devices[sensorIdx].assetType);                // Asset Type same of every device
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt); // Free the dgt string after use
    cJSON_AddStringToObject(con, "schID", sch_id);
    cJSON_AddStringToObject(con, "schTy", sch_type);
    cJSON_AddStringToObject(con, "sts", status);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_reset_resp( char* ack_val, uint8_t sensorIdx) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "SCH_RESET_RESP");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot); // Free the ot string after use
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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[sensorIdx].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[sensorIdx].passetId);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", devices[sensorIdx].assetType);
    cJSON_AddStringToObject(con, "ctlTy", "05");
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt); // Free the dgt string after use
    cJSON_AddStringToObject(con, "ackVal", ack_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_list_resp( char* sch_no, char* sch_id, uint8_t pumpIdx) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "SCH_LIST_RESP_GET");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot); // Free the ot string after use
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

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[pumpIdx].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[pumpIdx].passetId);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", "06");                                                // 06: Get Existing Schedule List Response
    cJSON_AddStringToObject(con, "astTy", devices[pumpIdx].assetType);
    cJSON_AddStringToObject(con, "ctlTy", "06");                                                // 06: Get Existing Schedule List
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt); // Free the dgt string after use
    cJSON_AddStringToObject(con, "schNo", sch_no);
    cJSON_AddStringToObject(con, "schId", sch_id);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

/**
 * Complete rule_executed_resp function
 */
char* rule_executed_resp(RuleExecutionResponse *rule_response, uint8_t sensorIdx) {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", ACKCNT);
    cJSON_AddStringToObject(root, "fr", DEVICE_AE_ID);
    cJSON_AddStringToObject(root, "rqi", "RULE_EXECUTED_RESP");
    cJSON_AddNumberToObject(root, "ty", 4);
    char *ot = ot_stamp();
    cJSON_AddStringToObject(root, "ot", ot);
    free(ot);
    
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

    cJSON_AddStringToObject(cin, "cnf", "irn:ruleER");

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", DEVICE_ID);
    cJSON_AddStringToObject(con, "astID", devices[sensorIdx].assetId);
    cJSON_AddStringToObject(con, "pstID", devices[sensorIdx].passetId);
    cJSON_AddStringToObject(con, "vndID", VENDOR_ID);
    cJSON_AddStringToObject(con, "appID", APP_TYPE);
    cJSON_AddStringToObject(con, "msgTy", "07");
    cJSON_AddStringToObject(con, "astTy", devices[sensorIdx].assetType);
    char* dgt = dgt_stamp();
    cJSON_AddStringToObject(con, "dgt", dgt);
    free(dgt);
    
    cJSON_AddStringToObject(con, "ruleID", rule_response->ruleID);
    cJSON_AddStringToObject(con, "astIDA", rule_response->astIDA);
    cJSON_AddNumberToObject(con, "acVal", rule_response->acVal);
    cJSON_AddStringToObject(con, "ruOut", rule_response->ruOut);  // RULE OUTCOME
    cJSON_AddStringToObject(con, "act", rule_response->act);      // ACTION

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
    raw_ts.tm_sec = 0;
    // Allocate memory for the timestamp (DDMMYYYYHH24MISS)
    char *timestamp = (char *)malloc(70); // "DDMMYYYYHH24MISS\0" needs 15 bytes

    if (timestamp == NULL) {
        printf("Memory allocation failed\n");
        return NULL;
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
        return NULL;
    }
    raw_ts.tm_year = raw_ts.tm_year + 1900;
    // Format the timestamp as DDMMYYYYHH24MISS
    sprintf(timestamp, "%04d%02d%02dT%02d%02d%02d", 
            raw_ts.tm_year, raw_ts.tm_mon + 1, raw_ts.tm_mday, raw_ts.tm_hour, raw_ts.tm_min, raw_ts.tm_sec);

    printf("Timestamp in ot_stamp: %s\n", timestamp);
    return timestamp;
}


static uint8_t start_operation(uint16_t paramNo){
    uint8_t isPumpRunning = (paramNo == PUMP1_SCH ? PUMP1_RUNNING : PUMP2_RUNNING);
    bool val = master_read_coil(isPumpRunning);
    if(val){
        return 2;
    }else{
        master_write_holding_register_int(paramNo,1);
        bool val = master_read_coil(isPumpRunning);
        if(val) return 1;
        else return 2;
    }
}                        

static bool stop_operation(uint8_t paramNo){
    uint8_t isPumpRunning = (paramNo == PUMP1_SCH ? PUMP1_RUNNING : PUMP2_RUNNING);
    bool val = master_read_coil(isPumpRunning);
    if(!val){
        return 2;
    }else{
        master_write_holding_register_int(paramNo,0);
        bool val = master_read_coil(isPumpRunning);
        if(!val) return 0;
        else return 2;
    }
}

void timebase_running(Schedule *sch, uint8_t pumpIdx) {
    char *json_send;
    char sch_type[5];
    char sch_id[5];
    char status[5];
    struct tm raw_ts = getClock();
    uint8_t pumpNo = pumpIdx == PUMP1_SCH ? PUMP1_CONTROL_IDX : PUMP2_CONTROL_IDX;

    snprintf(sch_type, sizeof(sch_type), "%d", sch->schTy);
    snprintf(sch_id,   sizeof(sch_id),   "%d", sch->schID);

    time_t sch_start_time = (time_t)(sch->tmpS / 1000);
    time_t sch_end_time = (time_t)(sch->tmpE / 1000);
    struct tm start_tm, end_tm;
    localtime_r(&sch_start_time, &start_tm);  // thread-safe
    localtime_r(&sch_end_time,   &end_tm);

    if(raw_ts.tm_mday < start_tm.tm_mday){
        printf("Schedule day not reached yet\n");
        return;
    }
    printf("end_time: %lld\n", sch->tmpE);
    printf("start_time: %lld\n", sch->tmpS);

    // Reset execution flags if current minute has moved past schedule minute
    if (raw_ts.tm_min - start_tm.tm_min > 2)
        sch->startExecuted = false;

    if (raw_ts.tm_min - end_tm.tm_min > 2)
        sch->endExecuted = false;
        
    printf("is restricted: %d\n", restricted);
    if (restricted) return; // If restricted, skip to next schedule



    if ( !sch->startExecuted && start_tm.tm_hour == raw_ts.tm_hour &&
    ((raw_ts.tm_min - start_tm.tm_min) >=0 && (raw_ts.tm_min - start_tm.tm_min) < 2))
    {
        uint8_t val = start_operation(pumpIdx);
        printf("Start operation returned: %d\n", val);
        if(val == 1) {
            snprintf(status,   sizeof(status),   "%d", val);
            json_send = schedule_done(sch_id, sch_type, status, pumpNo);
            printf("Schedule Started\n");
            if(json_send != NULL) {
                publish_json(json_send);
            } else {
                printf("Failed to create schedule done JSON\n");
            }
        } else {
            printf("No action performed in start operation\n");
        }
        sch->startExecuted= true; // Mark this schedule as executed
    }
    if (!sch->endExecuted && end_tm.tm_hour == raw_ts.tm_hour &&
    ((raw_ts.tm_min - end_tm.tm_min) >=0 && (raw_ts.tm_min - end_tm.tm_min) < 2))
    {
        uint8_t val = stop_operation(pumpIdx);
        if(val == 0) {
            snprintf(status,   sizeof(status),   "%d", val);
            printf("Start operation returned: %d\n", val);
            json_send = schedule_done(sch_id, sch_type, status, pumpNo);
            if(json_send != NULL) {
                publish_json(json_send);
                printf("Schedule Stopped\n");
            } else {
                printf("Failed to create schedule done JSON\n");
            }
        } else {
            printf("No action performed in stop operation\n");
        }
        sch->endExecuted = true; // Mark this schedule as executed
    }
}

void no_action(Schedule *sch, uint8_t pumpIdx ) {
    char *json_send;
    char sch_type[5];
    char sch_id[5];
    char status[5];
    struct tm raw_ts = getClock();
    
    uint8_t pumpNo = pumpIdx == PUMP1_SCH ? PUMP1_CONTROL_IDX : PUMP2_CONTROL_IDX;
    
    snprintf(sch_type, sizeof(sch_type), "%d", sch->schTy);
    snprintf(sch_id,   sizeof(sch_id),   "%d", sch->schID);
    snprintf(status,   sizeof(status),   "%d", sch->sts);

    time_t sch_start_time = (time_t)(sch->tmpS / 1000);
    time_t sch_end_time = (time_t)(sch->tmpE / 1000);
    struct tm start_tm, end_tm;
    localtime_r(&sch_start_time, &start_tm);  // thread-safe
    localtime_r(&sch_end_time,   &end_tm);

    if(raw_ts.tm_mday < start_tm.tm_mday){
        printf("Schedule day not reached yet\n");
        return;
    }

    printf("end_time: %lld\n", sch->tmpE);
    printf("start_time: %lld\n", sch->tmpS);

    // Reset execution flags if current minute has moved past schedule minute
    if (raw_ts.tm_min - start_tm.tm_min > 2)
        sch->startExecuted = false;

    if (raw_ts.tm_min - end_tm.tm_min > 2)
        sch->endExecuted = false;

    printf("is restricted: %d\n", restricted);
    if (restricted) return; // If restricted, skip to next schedule


    if (!sch->endExecuted && end_tm.tm_hour == raw_ts.tm_hour &&
    ((raw_ts.tm_min - end_tm.tm_min) >=0 && (raw_ts.tm_min - end_tm.tm_min) < 2))
    {
        uint8_t val = stop_operation(pumpIdx);
        if(val == 0) {
            snprintf(status,   sizeof(status),   "%d", val);
            json_send = schedule_done(sch_id, sch_type, status, pumpNo);
            if(json_send != NULL) {
                publish_json(json_send);
            } else {
                printf("Failed to create schedule done JSON\n");
            }
        } else {
            printf("No action performed in stop operation\n");
        }
        sch->endExecuted = true; // Mark this schedule as executed
    }
}


void restricted_sch(Schedule *sch) {
    char *json_send;
    char sch_type[5];
    char sch_id[5];
    char status[5];
    struct tm raw_ts = getClock();
    
    
    snprintf(sch_type, sizeof(sch_type), "%d", sch->schTy);
    snprintf(sch_id,   sizeof(sch_id),   "%d", sch->schID);
    snprintf(status,   sizeof(status),   "%d", sch->sts);

    time_t sch_start_time = (time_t)(sch->tmpS / 1000);
    time_t sch_end_time = (time_t)(sch->tmpE / 1000);
    struct tm start_tm, end_tm;
    localtime_r(&sch_start_time, &start_tm);  // thread-safe
    localtime_r(&sch_end_time,   &end_tm);

    if(raw_ts.tm_mday < start_tm.tm_mday){
        printf("Schedule day not reached yet\n");
        return;
    }

    printf("end_time: %lld\n", sch->tmpE);
    printf("start_time: %lld\n", sch->tmpS);

    // Reset execution flags if current minute has moved past schedule minute
    if (raw_ts.tm_min - start_tm.tm_min > 2)
        sch->startExecuted = false;

    if (raw_ts.tm_min - end_tm.tm_min > 2)
        sch->endExecuted = false;


    if ( !sch->startExecuted && start_tm.tm_hour == raw_ts.tm_hour &&
    ((raw_ts.tm_min - start_tm.tm_min) >=0 && (raw_ts.tm_min - start_tm.tm_min) < 2))
    {
        sch->startExecuted= true; // Mark this schedule as executed
        restricted = true;
    }
    if (!sch->endExecuted && end_tm.tm_hour == raw_ts.tm_hour &&
    ((raw_ts.tm_min - end_tm.tm_min) >=0 && (raw_ts.tm_min - end_tm.tm_min) < 2))
    {
        sch->endExecuted = true; // Mark this schedule as executed
        restricted = false;
    }
}


// Separate function for alert handling
static void send_or_save_alert(const char* alert_type, const char* alert_value, bool save_to_file) {
    char* resId = mqtt_connected ? ALTCNT : ALTBUFCNT;
    char* json_send = alert(alert_type, alert_value, resId);
    
    if (json_send == NULL) {
        ESP_LOGE(TAG, "Failed to create alert JSON string");
        return;
    }

    if (save_to_file) {
        char filename[32];
        char* dgt = dgt_stamp();
        snprintf(filename, sizeof(filename), "alt_%s.json", dgt);
        create_file(filename, json_send);
    } else {
        publish_json(json_send);
    }

    free(json_send);
}

void control_panel_alert(){
    // Read coil states once

    alert_1[0] = master_read_coil(IFD_OPEN) ? '1' : '0';              //   ifd_open
    alert_1[1] = master_read_coil(PWR_OFF) ? '1' : '0';              //   pwr_off
    alert_1[2] = master_read_coil(PUMP1_TRIP) ? '1' : '0';              //   P1_trip 
    alert_1[3] = master_read_coil(PUMP2_TRIP) ? '1' : '0';              //   P2_trip

    char *json_send;                
    char *atl_val = NULL;                                       // Always "1" because we send alert only when the value is 
    char *atl_type = NULL;                                      // Alert Type        
    const char* alert_types[] = {"09", "02", "06", "06"};
    uint8_t size = (uint8_t)sizeof(alert_pre_1);
    if (strcmp((const char*) alert_1, (const char*) alert_pre_1) != 0) {  
        // Change detected
        printf("Alert state changed: %s == %s\n", alert_1, alert_pre_1);
        alert_flag = 1;
            for (uint8_t i = 0; i < size; i++) {
                if (alert_1[i] != alert_pre_1[i]) {
                    char* atl_val = (alert_1[i] == '1') ? "1" : "0";
                    printf("Alert string: %s\n", alert_1);
                    send_or_save_alert(alert_types[i], atl_val, (!mqtt_connected && !isRestarting));
                }
            }
        strncpy((char*) alert_pre_1, (const char*) alert_1, size - 1);
        alert_pre_1[size - 1] = '\0';  
    }
    alert_flag = 0; // Reset alert flag after sending alerts
}


esp_err_t instant_control_pump1(bool turn_on, char* ctl_val, char* msg_type) {
    uint8_t coil_id = turn_on ? PUMP1_ON : PUMP1_OFF;  // p1_on : p1_off
    
    // Check if pump is tripped
    if (master_read_coil(PUMP1_TRIP)) {  // p1_trip
        printf("Warning: Pump1 is tripped! Cannot control pump.\n");
        
        // Create response for no action case
        char* ack_val = master_read_coil(PUMP1_RUNNING) ? "1" : "0";
        char* json_resp = control_ack(ctl_val, ack_val, msg_type, PUMP1_CONTROL_IDX);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
        return ESP_FAIL;
    }
    
    // Send pulse to control relay
    esp_err_t res = master_write_coil(coil_id, 0);
    if (res == ESP_OK) {
        res = master_write_coil(coil_id, 1);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
        // Read pump status
        char* ack_val = master_read_coil(PUMP1_RUNNING) ? "1" : "0";
        printf("Pump1 status: %s & ctl type : %s\n", ack_val, ctl_val);
        
        char* json_resp = control_ack(ctl_val, ack_val, msg_type, PUMP1_CONTROL_IDX);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
    }
    
    return res;
}

esp_err_t instant_control_pump2(bool turn_on, char* ctl_val, char* msg_type) {
    uint8_t coil_id = turn_on ? PUMP2_ON : PUMP2_OFF;  // p2_on : p2_off
    
    // Check if pump is tripped
    if (master_read_coil(PUMP2_TRIP)) {  // p2_trip
        printf("Warning: Pump2 is tripped! Cannot control pump.\n");
        
        // Create response for no action case
        char* ack_val = master_read_coil(PUMP2_RUNNING) ? "1" : "0";
        char* json_resp = control_ack(ctl_val, ack_val, msg_type, PUMP2_CONTROL_IDX);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
        return ESP_FAIL;
    }
    
    // Send pulse to control relay
    esp_err_t res = master_write_coil(coil_id, 0);
    if (res == ESP_OK) {
        res = master_write_coil(coil_id, 1);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
        // Read pump status
        char* ack_val = master_read_coil(PUMP2_RUNNING) ? "1" : "0";
        printf("Pump2 status: %s\n", ack_val);
        
        char* json_resp = control_ack(ctl_val, ack_val, msg_type, PUMP2_CONTROL_IDX);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
    }
    
    return res;
}


static void print_rules(Rules *rules, size_t count) {
    if (count == 0) {
        printf("No rules found.\n");
        return;
    }

    for (size_t i = 0; i < count; i++) {
        printf("---- Rule %zu ----\n", i);
        printf("ID        : %d\n", rules[i].id);
        printf("Asset ID  : %s\n", rules[i].astID);
        printf("ValH      : %f\n", rules[i].valH);
        printf("ValL      : %f\n", rules[i].valL);
        printf("AstIDH    : %s\n", rules[i].astIDH);
        printf("ActH      : %d\n", rules[i].actH);
        printf("AstIDL    : %s\n", rules[i].astIDL);
        printf("ActL      : %d\n", rules[i].actL);
    }
}

static void print_schedules(Schedule *schedules, size_t count) {
    if (count == 0) {
        printf("No schedules found.\n");
        return;
    }

    for (size_t i = 0; i < count; i++) {
        printf("---- Schedule %zu ----\n", i);
        printf("SchID     : %d\n", schedules[i].schID);
        printf("Status    : %d\n", schedules[i].sts);
        printf("Type      : %d\n", schedules[i].schTy);
        printf("Weekday   : %s\n", schedules[i].wkdy);
        printf("Day Wkdy  : %d\n", schedules[i].dwkdy);
        printf("StartTime : %lld\n", (long long)schedules[i].tmpS);
        printf("EndTime   : %lld\n", (long long)schedules[i].tmpE);
        printf("StartExec : %d\n", schedules[i].startExecuted);
        printf("EndExec   : %d\n", schedules[i].endExecuted);
    }
}

void load_rule_schedule_once(void) {
    for (uint8_t i = 0; i < 4; i++) {
            if( i == 0 || i ==1 ){
                load_nvs(mappings[i].namespace, mappings[i].namespace, mappings[i].arr_ptr, sizeof(Rules), mappings[i].count_ptr);
                print_rules(*mappings[i].arr_ptr, *mappings[i].count_ptr);
            }else{
                load_nvs(mappings[i].namespace, mappings[i].namespace, mappings[i].arr_ptr, sizeof(Schedule), mappings[i].count_ptr);
                print_schedules(*mappings[i].arr_ptr, *mappings[i].count_ptr);
            }
    }
}