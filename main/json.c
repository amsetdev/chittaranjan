#include "json.h"
#include "cJSON.h"
#include "esp_log.h"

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

// char* create_altcnt_sub() {
//     cJSON *root, *pc, *sub, *enc, *net, *nu;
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
//     cJSON_AddStringToObject(sub, "rn", "ALTSUB");

//     enc = cJSON_AddObjectToObject(sub, "enc");
//     if (!enc) {
//         ESP_LOGE(TAG, "Error adding object 'enc'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }

//     net = cJSON_AddArrayToObject(enc, "net");
//     if (!net) {
//         ESP_LOGE(TAG, "Error adding array 'net'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }
//     cJSON_AddItemToArray(net, cJSON_CreateNumber(3));

//     nu = cJSON_AddArrayToObject(sub, "nu");
//     if (!nu) {
//         ESP_LOGE(TAG, "Error adding array 'nu'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }
//     cJSON_AddItemToArray(nu, cJSON_CreateString("<registrarUrl>/oneM2M/req/irn/json"));

//     cJSON_AddNumberToObject(sub, "nct", 1);

//     cJSON_AddStringToObject(pc, "rvi", "3");

//     json_string = cJSON_Print(root);
//     cJSON_Delete(root);

//     return json_string;
// }

// char* create_ackcnt_sub() {
//     cJSON *root, *pc, *sub, *enc, *net, *nu;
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

//     cJSON_AddStringToObject(sub, "rn", "ACKSUB");

//     enc = cJSON_AddObjectToObject(sub, "enc");
//     if (!enc) {
//         ESP_LOGE(TAG, "Error adding object 'enc'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }

//     net = cJSON_AddArrayToObject(enc, "net");
//     if (!net) {
//         ESP_LOGE(TAG, "Error adding array 'net'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }
//     cJSON_AddItemToArray(net, cJSON_CreateNumber(3));

//     nu = cJSON_AddArrayToObject(sub, "nu");
//     if (!nu) {
//         ESP_LOGE(TAG, "Error adding array 'nu'.\n");
//         cJSON_Delete(root);
//         return NULL;
//     }

//     cJSON_AddItemToArray(nu, cJSON_CreateString("<registrarUrl>/oneM2M/req/irn/json"));

//     cJSON_AddNumberToObject(sub, "nct", 1);

//     cJSON_AddStringToObject(pc, "rvi", "3");

//     json_string = cJSON_Print(root);
//     cJSON_Delete(root);

//     return json_string;
// }
