#include <stdio.h>
#include <string.h>
#include <time.h>
#include "json.h"
#include "mqtt.h"
#include "esp_log.h"
#include "rtc_ds3231.h"
#include "modbus.h"
static const char *TAG = "json";

// Schedule and Rule Flags 
bool restricted = false; // Flag to indicate restricted action
volatile char alert_1[] = "000";
volatile char alert_pre_1[] = "000";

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
    cJSON_AddStringToObject(root, "to", "R39443");            // (Device to Cloud on MNTCNT container);
    cJSON_AddStringToObject(root, "fr", "SIR6879c");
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
        // ENERGY METER 1
        "em1_voltR",    // Voltage ( R )
        "em1_voltY",    // Voltage ( Y )
        "em1_voltB",    // Voltage ( B )
        "em1_volRY",    // Voltage ( R-Y )
        "em1_volYB",    // Voltage ( Y-B )
        "em1_volRB",    // Voltage ( R-B )
        "em1_currR",    // Current ( R )
        "em1_currY",    // Current ( Y )
        "em1_currB",    // Current ( B )
        "em1_kwR",      // Active Power ( KW ) ( R )
        "em1_kwY",      // Active Power ( KW ) ( Y )
        "em1_kwB",      // Active Power ( KW ) ( B )
        "em1_kvarR",    // Apparent Power ( Kvar ) ( R )
        "em1_kvarY",    // Apparent Power ( Kvar ) ( Y )
        "em1_kvarB",    // Apparent Power ( Kvar ) ( B )
        "em1_kvaR",     // Reactive Power ( Kva ) ( R )
        "em1_kvaY",     // Reactive Power ( Kva ) ( Y )
        "em1_kvaB",     // Reactive Power ( Kva ) ( B )
        "em1_powFR",    // Power Factor ( R )
        "em1_powFY",    // Power Factor ( Y )
        "em1_powFB",    // Power Factor ( B )
        "em1_powFT",    // Power Factor Total ( P.F )
        "em1_freqY",    // Frequency
        "em1_power",    // Total Active Power ( KW )
        "em1_kvarT",    // Total Apparent Power ( KVAR Total )
        "em1_kvaT",     // Total Reactive Power ( KVA Total )
        "em1_eneCn",    // Energy ( kWH ) Total Active Power Import
        "em1_eneEx",    // Energy ( kWH ) Total Active Power Export
        "em1_rpLg",     // Import Reactive Energy ( KVAh Total )
        "em1_rpLd",     // Export Reactive Energy ( KVAh Total )
        "em1_thdVR",    // THD of Voltage ( R )
        "em1_thdVY",    // THD of Voltage ( Y )
        "em1_thdVB",    // THD of Voltage ( B )
        "em1_thdCR",    // THD of Current ( R )
        "em1_thdCY",    // THD of Current ( Y )
        "em1_thdCB",    // THD of Current ( B )
        "em1_currN",    // Neutral Current

        // ENERGY METER 2
        "em2_voltR",    // Voltage ( R )
        "em2_voltY",    // Voltage ( Y )
        "em2_voltB",    // Voltage ( B )
        "em2_volRY",    // Voltage ( R-Y )
        "em2_volYB",    // Voltage ( Y-B )
        "em2_volRB",    // Voltage ( R-B )
        "em2_currR",    // Current ( R )
        "em2_currY",    // Current ( Y )
        "em2_currB",    // Current ( B )
        "em2_kwR",      // Active Power ( KW ) ( R )
        "em2_kwY",      // Active Power ( KW ) ( Y )
        "em2_kwB",      // Active Power ( KW ) ( B )
        "em2_kvarR",    // Apparent Power ( Kvar ) ( R )
        "em2_kvarY",    // Apparent Power ( Kvar ) ( Y )
        "em2_kvarB",    // Apparent Power ( Kvar ) ( B )
        "em2_kvaR",     // Reactive Power ( Kva ) ( R )
        "em2_kvaY",     // Reactive Power ( Kva ) ( Y )
        "em2_kvaB",     // Reactive Power ( Kva ) ( B )
        "em2_powFR",    // Power Factor ( R )
        "em2_powFY",    // Power Factor ( Y )
        "em2_powFB",    // Power Factor ( B )
        "em2_powFT",    // Power Factor Total ( P.F )
        "em2_freqY",    // Frequency
        "em2_power",    // Total Active Power ( KW )
        "em2_kvarT",    // Total Apparent Power ( KVAR Total )
        "em2_kvaT",     // Total Reactive Power ( KVA Total )
        "em2_eneCn",    // Energy ( kWH ) Total Active Power Import
        "em2_eneEx",    // Energy ( kWH ) Total Active Power Export
        "em2_rpLg",     // Import Reactive Energy ( KVAh Total )
        "em2_rpLd",     // Export Reactive Energy ( KVAh Total )
        "em2_thdVR",    // THD of Voltage ( R )
        "em2_thdVY",    // THD of Voltage ( Y )
        "em2_thdVB",    // THD of Voltage ( B )
        "em2_thdCR",    // THD of Current ( R )
        "em2_thdCY",    // THD of Current ( Y )
        "em2_thdCB",    // THD of Current ( B )
        "em2_currN"     // Neutral Current
    };


    // cJSON_AddNumberToObject(con, "iKVAh", 0.4);      //Import KVAh iKVAh Value can be upto 2 decimal places.
    // cJSON_AddNumberToObject(con, "eKVAh", 0.4);    // 76 Export KVAh eKVAh

    for(int i = 0 ; i < sizeof(keys) / sizeof(keys[0]); i++) {
        // float val = master_read_holding_register_float_Swap(i);
        float val = master_read_holding_register_float_test(i + 8);
        cJSON_AddNumberToObject(con, keys[i], val);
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

char* alert(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* atl_type, char* atl_val) {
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

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);              
    cJSON_AddStringToObject(con, "vndID", "68");                // Vendor ID same of every device 
    cJSON_AddStringToObject(con, "appID", "04");                // 04: 30/70 Lighting
    cJSON_AddStringToObject(con, "msgTy", "02");                // 02: Alerts Data
    cJSON_AddStringToObject(con, "astTy", ast_type);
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

char* control_ack(char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type,char* msg_type, char* ack_val) {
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
    free(dgt); // Free the dgt string after use
   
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
    free(dgt); // Free the dgt string after use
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
    cJSON_AddStringToObject(root, "rqi", "schedule-executed");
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

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");                                // Vendor ID same of every device
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "05");                                // for schedule executed msg type is 05 for each device
    cJSON_AddStringToObject(con, "astTy", ast_type);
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
    free(dgt); // Free the dgt string after use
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

    cJSON_AddStringToObject(con, "devID", dev_ID);
    cJSON_AddStringToObject(con, "astID", ast_ID);
    cJSON_AddStringToObject(con, "pstID", pst_ID);
    cJSON_AddStringToObject(con, "vndID", "68");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "06");                                                // 06: Get Existing Schedule List Response
    cJSON_AddStringToObject(con, "astTy", ast_type);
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
    free(ot); // Free the ot string after use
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
    free(dgt); // Free the dgt string after use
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


static bool start_operation(){
    uint8_t value = master_read_holding_register(82);
    if (value == 0)
    {
        master_write_holding_register_int(82,1);
    }
    bool val = master_read_coil(7);
    return val;
}                        

static bool stop_operation(){
    uint8_t value = master_read_holding_register(82);
    if (value == 1)
    {
        master_write_holding_register_int(82,0);
    }
    bool val = master_read_coil(7);
    return val;
}

void schedule_write(uint64_t tms, uint64_t tme, uint64_t timestamp) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500005";
    char *pst_ID = "0421100002";
    char *app_ID = "04";
    char *ast_type = "04";
    char *sch_type = "1";
    char *sch_id = "1";
    char *status = "1";

    
    printf("tms: %lld\n", tms);
    printf("tme: %lld\n", tme);
    printf("timestamp: %lld\n", timestamp);

    if (restricted) return; // If restricted, skip to next schedule

    if (tms - timestamp <= 5000)
    {
        bool val = start_operation();
        if(val) {
            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
            publish_json(json_send);
        } else {
            printf("Failed to start operation\n");
        }
    }
    if (tme - timestamp <= 5000)
    {
        bool val = stop_operation();
        if(!val) {
            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
            publish_json(json_send);
        } else {
            printf("Failed to stop operation\n");
        }
    }
}

void schedule_write_1(uint64_t tms, uint64_t tme, uint64_t timestamp) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500005";
    char *pst_ID = "0421100002";
    char *app_ID = "04";
    char *ast_type = "04";
    char *sch_type = "1";
    char *sch_id = "1";
    char *status = "1";

    
    printf("tms: %lld\n", tms);
    printf("tme: %lld\n", tme);
    printf("timestamp: %lld\n", timestamp);

    if (restricted) return; // If restricted, skip to next schedule
    if (tms - timestamp <= 5000)
    {
        start_operation();
        json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
        publish_json(json_send);
    }
}

void control_panel_alert() {
    // Read coil states once
    alert_1[0] = master_read_coil(2) ? '1' : '0';              //   ifd_open
    alert_1[1] = master_read_coil(3) ? '1' : '0';              //   pwr_off
    alert_1[2] = master_read_coil(6) ? '1' : '0';              //   L70_trip


    char *json_send;                
    char *dev_ID = "0422500005";                   
    char *pst_ID = "0421100002";     
    char *ast_ID[] = {"0421500002","0421600002"};   // 0421500002: Switch Room Meter, 0421600002: Switch Room Control Panel
    char *app_ID = "04";                            // 04: 30/70 Lighting
    char *ast_type[] = {"15","16"};                 // 15: Switch Room Meter, 16: Switch Room Control Panel
    char *atl_val = NULL;                            // Always "1" because we send alert only when the value is 
    char *atl_type = NULL;                                 // Alert Type        

    
    if (strcmp((const char*) alert_1, (const char*) alert_pre_1) != 0) {  
        // Change detected
        alert_flag = 1;
        if(alert_flag == 1) {
            for (uint8_t i = 0; i < 3; i++) {
                if (alert_1[i] != alert_pre_1[i]) {
                    if (alert_1[i] == '0') {
                        atl_val = "0";
                    } else if (alert_1[i] == '1') {
                        atl_val = "1";
                    }

                    if (i == 0) {
                        atl_type = "09";
                        printf("Alert string: %s\n", alert_1);
                    } else if (i == 1) {
                        atl_type = "02";
                        printf("Alert string: %s\n", alert_1);
                    } else if (i == 2) {
                        atl_type = "06";
                        printf("Alert string: %s\n", alert_1);
                    }

                    json_send = alert(dev_ID, ast_ID[1], pst_ID, app_ID, ast_type[1], atl_type, atl_val);
                    publish_json(json_send);
                    free(json_send);
                }
            }
        }
        strncpy((char*) alert_pre_1, (const char*) alert_1, sizeof(4) - 1);
        alert_pre_1[sizeof(4) - 1] = '\0';  
    }
    alert_flag = 0; // Reset alert flag after sending alerts

}

 
