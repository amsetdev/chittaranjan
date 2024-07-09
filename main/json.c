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


