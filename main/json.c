#include "json.h"
#include "cJSON.h"
#include "esp_log.h"
#include <stdio.h>

static const char *TAG = "json";

char* create_json()
{
    cJSON *root = cJSON_CreateObject();
    if (root == NULL) {
        ESP_LOGE(TAG, "Failed to create JSON root");
        return NULL;
    }

    cJSON_AddStringToObject(root, "name", "ESP32");
    cJSON_AddNumberToObject(root, "cores", 2);
    cJSON_AddNumberToObject(root, "clock_speed_mhz", 240);
    cJSON_AddBoolToObject(root, "wifi", true);
    cJSON_AddBoolToObject(root, "bluetooth", true);

    char *json_string = cJSON_Print(root);
    if (json_string == NULL) {
        ESP_LOGE(TAG, "Failed to print JSON string");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_Delete(root);
    return json_string;
}

// --------------------onem2m----------------------

char* create_cnt(char *cnt_type) {
    cJSON *root, *pc, *cnt;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 3);

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cnt = cJSON_AddObjectToObject(pc, "m2m:cnt");
    if (!cnt) {
        ESP_LOGE(TAG, "Error adding object 'm2m:cnt'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddStringToObject(cnt, "rn", cnt_type);

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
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

char* create_cnt_sub(char* sub_type) {
    cJSON *root, *pc, *sub, *enc, *net, *nu;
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

    cJSON_AddStringToObject(sub, "rn", sub_type);

    enc = cJSON_AddObjectToObject(sub, "enc");
    if (!enc) {
        ESP_LOGE(TAG, "Error adding object 'enc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    net = cJSON_AddArrayToObject(enc, "net");
    if (!net) {
        ESP_LOGE(TAG, "Error adding array 'net'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(net, cJSON_CreateNumber(3));

    nu = cJSON_AddArrayToObject(sub, "nu");
    if (!nu) {
        ESP_LOGE(TAG, "Error adding array 'nu'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(nu, cJSON_CreateString("<registrarUrl>/oneM2M/req/irn/json"));

    cJSON_AddNumberToObject(sub, "nct", 1);

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* connect_timesync_payload() {
    cJSON *root, *pc, *cin, *con, *b1b;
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
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "msgTy", "<String value>");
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

    b1b = cJSON_AddArrayToObject(cin, "1b1");
    if (!b1b) {
        ESP_LOGE(TAG, "Error adding array '1b1'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(b1b, cJSON_CreateString("DEVTMCNT"));

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "<String value>");
    cJSON_AddStringToObject(con, "vndID", "<String value>");
    cJSON_AddStringToObject(con, "msgTy", "<String value>");
    cJSON_AddStringToObject(con, "imei", "<String value>");
    cJSON_AddStringToObject(con, "cidFg", "<String value>");
    cJSON_AddStringToObject(con, "cid", "<String value>");
    cJSON_AddStringToObject(con, "fwver", "<String value>");
    cJSON_AddStringToObject(con, "lat", "<decimal value>");
    cJSON_AddStringToObject(con, "Ing", "<decimal value>");

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* connect_timesync_ack_response() {
    cJSON *root, *pc, *cin, *con, *b1b;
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
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "<devTm>");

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

    b1b = cJSON_AddArrayToObject(cin, "1b1");
    if (!b1b) {
        ESP_LOGE(TAG, "Error adding array '1b1'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(b1b, cJSON_CreateString("ACKCNT"));

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "<String Value>");
    cJSON_AddStringToObject(con, "vndID", "<String Value>");
    cJSON_AddStringToObject(con, "msgTy", "<String Value>");
    cJSON_AddStringToObject(con, "dgt", "<String Value>");
    cJSON_AddStringToObject(con, "serTm", "<String Value>");
    cJSON_AddStringToObject(con, "ackval", "<String Value>");

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* monitoring() {
    cJSON *root, *pc, *cin, *con, *lbl;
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
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "<devTm>");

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

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddNumberToObject(con, "voltR", 238.45);
    cJSON_AddNumberToObject(con, "voltY", 240.34);
    cJSON_AddNumberToObject(con, "voltB", 238.52);
    cJSON_AddNumberToObject(con, "volRY", 240.45);
    cJSON_AddNumberToObject(con, "volYB", 240.23);
    cJSON_AddNumberToObject(con, "volBR", 240.65);
    cJSON_AddNumberToObject(con, "currR", 12.12);
    cJSON_AddNumberToObject(con, "currY", 3.45);
    cJSON_AddNumberToObject(con, "currB", 10.23);
    cJSON_AddNumberToObject(con, "powFR", 1);
    cJSON_AddNumberToObject(con, "powFY", 0.4);
    cJSON_AddNumberToObject(con, "powFB", -0.3);
    cJSON_AddNumberToObject(con, "eneCn", 123);
    cJSON_AddNumberToObject(con, "power", 22);
    cJSON_AddNumberToObject(con, "freqY", 50);

    cJSON_AddStringToObject(pc, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* ext_monitoring() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "container-ResourceId>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddNumberToObject(pc, "m2m:cin", 1);

    lbl = cJSON_AddArrayToObject(pc, "lbl");
    if (!Thi) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("MNTCNT"));

    con = cJSON_AddObjectToObject(pc, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sensor_values() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 2);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<anique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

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

    con = cJSON_AddObjectToObject(cin, "con");
    if (!con) {
        ESP_LOGE(TAG, "Error adding object 'con'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", "D4");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddNumberToObject(con, "senVal", 4);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* control_ack() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rgi", "cunique-Request-Identifier");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "ast10", "3360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "endio", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgty", "03");
    cJSON_AddStringToObject(con, "astty", "04");
    cJSON_AddStringToObject(con, "ctlTy", "01");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddStringToObject(con, "ackVal", "1");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_resp() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2micin");
    if (!cin) {
        ESP_LOGE(TAG, "Error adding object 'm2micin'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    lbl = cJSON_AddArrayToObject(cin, "Ibl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'Ibl'.\n");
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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "patID", "0360100001");
    cJSON_AddStringToObject(con, "vadID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "ctlTy", "04");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddStringToObject(con, "ackVal", "1");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_done() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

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

    lbl = cJSON_AddArrayToObject(cin, "Ibl");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array 'Ibl'.\n");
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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "ast ID", "0360400001");
    cJSON_AddStringToObject(con, "pat ID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddStringToObject(con, "schID", "1");
    cJSON_AddStringToObject(con, "schTy", "2");
    cJSON_AddStringToObject(con, "sts", "1");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_reset_resp() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rgi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

    pc = cJSON_AddObjectToObject(root, "pc");
    if (!pc) {
        ESP_LOGE(TAG, "Error adding object 'pc'.\n");
        cJSON_Delete(root);
        return NULL;
    }

    cin = cJSON_AddObjectToObject(pc, "m2micin");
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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400002");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", "05");
    cJSON_AddStringToObject(con, "ctlTy", "02");
    cJSON_AddStringToObject(con, "cgt", "26102022075135");
    cJSON_AddStringToObject(con, "ackVal", "1");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_list_resp() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rgi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", "20141003T112032");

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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "06");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "ctlTy", "06");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddStringToObject(con, "schNo", "3");
    cJSON_AddStringToObject(con, "schId", "1-2-3");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* reset_resp() {
    cJSON *root, *pc, *cin, *con, *lbl;
    char *json_string = NULL;

    root = cJSON_CreateObject();
    if (!root) {
        ESP_LOGE(TAG, "Error creating cJSON object.\n");
        return NULL;
    }

    cJSON_AddNumberToObject(root, "op", 1);
    cJSON_AddStringToObject(root, "to", "<container-Resourceld>");
    cJSON_AddStringToObject(root, "fr", "<DEVICE-AE-ID>");
    cJSON_AddStringToObject(root, "rqi", "<unique-Request-Identifier>");
    cJSON_AddNumberToObject(root, "tc", 4);
    cJSON_AddStringToObject(root, "ct", "20141003T112032");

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

    cJSON_AddStringToObject(con, "devID", "0362200001");
    cJSON_AddStringToObject(con, "astID", "0360400001");
    cJSON_AddStringToObject(con, "pstID", "0360100001");
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", "01");
    cJSON_AddStringToObject(con, "msgTy", "07");
    cJSON_AddStringToObject(con, "astTy", "04");
    cJSON_AddStringToObject(con, "dgt", "26102022075135");
    cJSON_AddStringToObject(con, "ruleID", "1");
    cJSON_AddStringToObject(con, "astIDA", "0360100001");
    cJSON_AddNumberToObject(con, "acval", 100);
    cJSON_AddStringToObject(con, "ruCut", "1");
    cJSON_AddStringToObject(con, "act", "1");

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

void process_json(char *rec_data) {
    cJSON *root = cJSON_Parse(rec_data);
    if (root == NULL) {
        ESP_LOGE(TAG, "Error before: [%s]\n", cJSON_GetErrorPtr());
        return;
    }

    cJSON *pc = cJSON_GetObjectItem(root, "pc");
    cJSON *mim_cin = cJSON_GetObjectItem(pc, "mim:cin");
    cJSON *con = cJSON_GetObjectItem(mim_cin, "con");
    cJSON *devID = cJSON_GetObjectItem(con, "devID");
    if (cJSON_IsString(devID)) printf("devID: %s\n", devID->valuestring);
}
