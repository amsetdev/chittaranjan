#include <stdio.h>
#include <string.h>

#include "json.h"
#include "mqtt.h"
#include "esp_log.h"

static const char *TAG = "json";

void split_date_time(const char *input);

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

    lbl = cJSON_AddArrayToObject(cin, "1b1");
    if (!lbl) {
        ESP_LOGE(TAG, "Error adding array '1b1'.\n");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddItemToArray(lbl, cJSON_CreateString("DEVTMCNT"));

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
    cJSON_AddStringToObject(con, "fwVer", "<String value>");
    cJSON_AddStringToObject(con, "lat", "<decimal value>");
    cJSON_AddStringToObject(con, "lng", "<decimal value>");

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

    b1b = cJSON_AddArrayToObject(cin, "lbl");
    if (!b1b) {
        ESP_LOGE(TAG, "Error adding array 'lbl'.\n");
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
    cJSON_AddStringToObject(con, "ctlTy", "<String Value>");
    cJSON_AddStringToObject(con, "dgt", "<String Value>");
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

    cin = cJSON_AddNumberToObject(pc, "m2m:cin", 1);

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

char* alert(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* atl_type, char* atl_val) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "msgTy", "01");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "altTy", atl_type);
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "altVal", atl_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* control_ack(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ctl_type, char* ast_type, char* ack_val) {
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
    cJSON_AddStringToObject(root, "rgi", "<unique-Request-Identifier");
    cJSON_AddNumberToObject(root, "ty", 4);
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", ctl_type);
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "ackVal", ack_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_resp(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", "04");
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "ackVal", ack_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* schedule_done(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_id, char* sch_type, char* status) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "schID", sch_id);
    cJSON_AddStringToObject(con, "schTy", sch_type);
    cJSON_AddStringToObject(con, "sts", status);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_reset_resp(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* ack_val) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "03");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", "05");
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "ackVal", ack_val);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* sch_list_resp(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* sch_no, char* sch_id) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "vndID", "11");
    cJSON_AddStringToObject(con, "appID", app_ID);
    cJSON_AddStringToObject(con, "msgTy", "06");
    cJSON_AddStringToObject(con, "astTy", ast_type);
    cJSON_AddStringToObject(con, "ctlTy", "06");
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
    cJSON_AddStringToObject(con, "schNo", sch_no);
    cJSON_AddStringToObject(con, "schId", sch_id);

    cJSON_AddStringToObject(root, "rvi", "3");

    json_string = cJSON_Print(root);
    cJSON_Delete(root);

    return json_string;
}

char* rule_executed_resp(char* ot_tmp, char* dev_ID, char* ast_ID, char* pst_ID, char* app_ID, char* ast_type, char* rule_id, char* ast_IDA, int acVal, char* ruOut, char* act) {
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
    cJSON_AddStringToObject(root, "ot", ot_tmp);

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
    cJSON_AddStringToObject(con, "dgt", ot_tmp);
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
    //Read timestamp from PLC and convert to string if required
    char* hh, mm, ss, dd, mm, yyyy;
    strcat(yyyy, mm);
    strcat(yyyy,dd);
    strcat(yyyy,hh);
    strcat(yyyy,mm);
    strcat(yyyy,ss);
    return yyyy;
}
