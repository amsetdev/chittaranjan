#include <stdio.h>
#include <sys/param.h>
#include <string.h>
#include <inttypes.h>
#include <time.h>
#include <sys/time.h>
#include "mqtt.h"
#include "json.h"
#include <time.h>
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_ota_ops.h"
#include "cJSON.h"
#include "modbus.h"
#include "nvs_flash.h"
#include "rtc_ds3231.h"
#include "sd_card.h"
static const char *TAG = "mqtt";
#define MQTT_BUFFER_SIZE 4096  // Adjust as needed

static char mqtt_buffer[MQTT_BUFFER_SIZE]; // Buffer to hold MQTT data
static int mqtt_len = 0; // Track received data length
bool mqtt_connected = false; // Flag to indicate MQTT connection status
uint8_t last_sent_minute = 0,last_sent_minute_sen = 0 ;
uint8_t reconntect = 0;
uint8_t pumpFreq;
uint8_t sensorFreq;
volatile bool isRestarting = false;
esp_mqtt_client_handle_t client; //= event->client;
TaskHandle_t rule_check_handle = NULL;
TaskHandle_t sch_check_handle = NULL;
extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_cert_pem_end[] asm("_binary_client_crt_end");
extern const uint8_t private_key_pem_start[] asm("_binary_private_key_start");
extern const uint8_t private_key_pem_end[] asm("_binary_private_key_end");
extern const uint8_t ca_cert_pem_start[] asm("_binary_ca_crt_start");
extern const uint8_t ca_cert_pem_end[] asm("_binary_ca_crt_end");

void publish_json (char *json_resp);
void publish_sd_card_data(void *pvParameters);
char* cnt_name[7] = {"DEVTMCNT", "MNTCNT", "ALTCNT", "ACKCNT", "MNTBUFCNT", "ALTBUFCNT", "ACKBUFCNT"};
char* sub_name[7] = {"DEVTMSUB", "MNTSUB", "ALTSUB", "ACKSUB", "MNTBUFSUB", "ALTBUFSUB", "ACKBUFSUB"};
char topic_1[128], topic_2[128], topic_3[128], topic_4[128], topic_5[128], mqtt_url[128];  // enough buffer for your topic

char* irId[7] = {
    DEVTMCNT,
    MNTCNT,
    ALTCNT,
    ACKCNT,
    MNTBUFCNT,
    ALTBUFCNT,
    ACKBUFCNT
};

Rules* rule_arr_A = NULL;
Rules* rule_arr_B = NULL;
size_t rule_count_A = 0;
size_t rule_count_B = 0;

Schedule* sch_arr_A = NULL;
Schedule* sch_arr_B = NULL;
size_t sch_count_A = 0;
size_t sch_count_B = 0;


nvs_map_t mappings[] = {
    { "rules_A", (void **)&rule_arr_A, &rule_count_A },
    { "rules_B", (void **)&rule_arr_B, &rule_count_B },
    { "sch_A",   (void **)&sch_arr_A,  &sch_count_A  },
    { "sch_B",   (void **)&sch_arr_B,  &sch_count_B  }
};

char* nu[7] = {
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irn/conn/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irn/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irn/alt/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irn/ack/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irnbuf/mnt/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irnbuf/alt/json",
    "mqtts://ccsp.railsaver.gov.in/oneM2M/req/irnbuf/ack/json"
};
bool cs_flag = 0;


char *cnt_json;
char *rec_json;
char *alert_type = "01";
char *ack_val;

uint32_t sensor_tp = 1000;
uint32_t ext_monitoring1_tp = 1000;
uint32_t monitoring1_tp = 2000;
uint32_t check_tp = 1000;
uint32_t json_len;

cJSON *devID, *astID, *pstID, *vndID, *appID, *dgt, *msgTy;
cJSON *con, *serTm, *ctlTy, *astTy, *ttl, *ctlVal, *min, *max, *unt, *cmdID;
//schedule
cJSON *schID, *wkdy, *tmpS, *tmpE, *sch_Ty, *dwk_Dy;
//rule
cJSON *ruleID, *valH, *valL, *astIDH, *actH, *astDL, *actL, *sts;

char *dev_ID, *pst_ID, *ast_ID, *app_ID, *msg_type, *tmstp , *vnd_ID , *schTy;
char *label, *ctl_type, *ser_time, *ctl_Val, *ast_type, *cmd_ID;
//schedule
char *weekday, *time_start, *time_end , *dwkdy;
char *sch_id = "1-2-3";
char *sch_no = "3";
//rule
char *status, *rule_ID, *ast_DH, *act_H, *ast_DL, *act_L;

char *json_resp;

bool is_rule_sch_loaded = false;            // Flag to check if rules are loaded from NVS
size_t rule_count = 0;                      // Assume we need space for 5 rules
size_t sch_count = 0;                       // Assume we need space for 5 schedules
Rules *rule_arr = NULL;                     // Dynamic array for rules
Schedule *sch_arr = NULL;

// Function to convert "DD-MM-YYYY HH:MM:SS" to milliseconds
uint64_t convert_to_milliseconds(const char *time_str) {
    struct tm tm_time = {0};
    time_t epoch_time;
    char formatted_time[20];  // Buffer for reformatted time

    // Reformat "DDMMYYYYHHMMSS" → "DD-MM-YYYY HH:MM:SS"
    snprintf(formatted_time, sizeof(formatted_time), 
    "%2.2s-%2.2s-%4.4s %2.2s:%2.2s:%2.2s",
    time_str, time_str + 2, time_str + 4,                                           // DD-MM-YYYY
    time_str + 8, time_str + 10, time_str + 12);                                    // HH:MM:SS

    // Convert formatted time
    if (strptime(formatted_time, "%d-%m-%Y %H:%M:%S", &tm_time) == NULL) {
    printf("Failed to parse time: %s\n", formatted_time);
    return 0;
    }

    epoch_time = mktime(&tm_time);
    if (epoch_time == -1) {
        printf("Failed to convert time: %s\n", formatted_time);
        return 0;
    }

    printf("Converted time in milli: %lld\n", (uint64_t)epoch_time);

    return (uint64_t)epoch_time * 1000;                                              // Convert to milliseconds
}

// Modular frequency save function
bool save_frequency(freq_type_t freq_type, uint8_t freq) {
    esp_err_t err;
    nvs_handle_t my_nvs_handle;
    const char* namespace_name = (freq_type == FREQ_TYPE_PUMP) ? "pumpFreq" : "sensorFreq";
    const char* key_name = (freq_type == FREQ_TYPE_PUMP) ? "pumpFreq" : "sensorFreq";
    const char* type_name = (freq_type == FREQ_TYPE_PUMP) ? "pump" : "sensor";

    // Open NVS namespace
    err = nvs_open(namespace_name, NVS_READWRITE, &my_nvs_handle);
    if (err != ESP_OK) {
        printf("Error (%s) opening NVS handle for %s frequency!\n", esp_err_to_name(err), type_name);
        return false;
    }

    // Store frequency
    err = nvs_set_u8(my_nvs_handle, key_name, freq);
    if (err == ESP_OK) {
        printf("%s frequency %d stored successfully!\n", type_name, freq);
    } else {
        printf("Error storing %s frequency: %s\n", type_name, esp_err_to_name(err));
        nvs_close(my_nvs_handle);
        return false;
    }

    // Commit and close
    err = nvs_commit(my_nvs_handle);
    nvs_close(my_nvs_handle);

    if (err != ESP_OK) {
        printf("Error committing %s frequency to NVS: %s\n", type_name, esp_err_to_name(err));
        return false;
    }

    return true;
}

// Modular frequency load function
uint8_t load_frequency(freq_type_t freq_type) {
    esp_err_t err;
    nvs_handle_t my_nvs_handle;
    const char* namespace_name = (freq_type == FREQ_TYPE_PUMP) ? "pumpFreq" : "sensorFreq";
    const char* key_name = (freq_type == FREQ_TYPE_PUMP) ? "pumpFreq" : "sensorFreq";
    const char* type_name = (freq_type == FREQ_TYPE_PUMP) ? "pump" : "sensor";
    uint8_t default_freq = (freq_type == FREQ_TYPE_PUMP) ? 5 : 2;
    uint8_t frequency = default_freq;

    err = nvs_open(namespace_name, NVS_READWRITE, &my_nvs_handle);
    if (err != ESP_OK) {
        printf("Error (%s) opening NVS handle for %s frequency read!\n", esp_err_to_name(err), type_name);
        return frequency;
    }

    err = nvs_get_u8(my_nvs_handle, key_name, &frequency);
    if (err == ESP_OK) {
        printf("Loaded %s frequency = %"PRIu8"\n", type_name, frequency);
    } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        printf("No stored %s frequency found, using default (%d)\n", type_name, default_freq);
        frequency = default_freq;
    } else {
        printf("Error reading %s frequency: %s\n", type_name, esp_err_to_name(err));
    }

    nvs_close(my_nvs_handle);
    return frequency;
}

// Helper function to determine frequency type based on asset type
freq_type_t get_frequency_type_from_asset(const char* astTy) {
    if (strcmp(astTy, "04") == 0) {
        return FREQ_TYPE_PUMP;    // Pump meter
    } else if (strcmp(astTy, "05") == 0) {
        return FREQ_TYPE_SENSOR;  // Pump sensor
    }
    return FREQ_TYPE_PUMP; // Default fallback
}


bool store_nvs(const char *namespace, const char *key, void *data, size_t element, size_t count) {
    esp_err_t err;
    nvs_handle_t my_nvs_handle;
    // Open NVS in the given namespace
    err = nvs_open(namespace, NVS_READWRITE, &my_nvs_handle);
    if (err != ESP_OK) {
        printf("Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return false;
    }

    // Store blob
    err = nvs_set_blob(my_nvs_handle, key, data, element * count);
    if (err != ESP_OK) {
        printf("Error storing data: %s\n", esp_err_to_name(err));
        nvs_close(my_nvs_handle);
        return false;
    }

    // Commit changes
    err = nvs_commit(my_nvs_handle);
    nvs_close(my_nvs_handle);
    if (err != ESP_OK) {
        printf("Error committing NVS data: %s\n", esp_err_to_name(err));
        return false;
    }

    printf("Data stored successfully in %s namespace!\n", namespace);

    // Reload after store (if needed)
    for (size_t i = 0; i < sizeof(mappings)/sizeof(mappings[0]); i++) {
        if (strcmp(namespace, mappings[i].namespace) == 0) {
            load_nvs(namespace, key, mappings[i].arr_ptr, element, mappings[i].count_ptr);
            break;
        }
    }

    return true;
}

void load_nvs(const char *namespace, const char *key, void** arr, size_t element_size, size_t *count) {
    esp_err_t err;
    nvs_handle_t my_nvs_handle;
    size_t required_size = 0;
    void *data = NULL;

    // Open the NVS storage
    err = nvs_open(namespace, NVS_READWRITE, &my_nvs_handle);
    if (err != ESP_OK) {
        printf("Error opening NVS: %s\n", esp_err_to_name(err));
        return;
    }

    // Get the size of the stored blob
    err = nvs_get_blob(my_nvs_handle, key, NULL, &required_size);
    if (err == ESP_ERR_NVS_NOT_FOUND || required_size == 0) {
        printf("No stored data found for %s:%s\n", namespace, key);
        nvs_close(my_nvs_handle);
        *count = 0;
        return;
    }

    // Allocate memory based on the stored data size
    data = malloc(required_size);
    if (!data) {
        printf("Memory allocation failed!\n");
        nvs_close(my_nvs_handle);
        return;
    }

    // Read the stored data
    err = nvs_get_blob(my_nvs_handle, key, data, &required_size);
    if (err == ESP_OK) {
        *count = required_size / element_size;  // Calculate number of elements
        printf("Loaded %zu elements from NVS (%s:%s)\n", *count, namespace, key);
        // Free old memory if arr is already allocated
        if (*arr) {
            printf("Freeing valid heap memory at %p\n", *arr);
            free(*arr);
            *arr = NULL;  // Avoid dangling pointers
        } else {
            printf("Skipping free: Pointer is invalid or corrupted!\n");
        }
        // Allocate memory correctly and copy data
        *arr = malloc(required_size);
        if (*arr) {
            memcpy(*arr, data, required_size);
        } else {
            printf("Memory allocation failed for arr\n");
        }
    } else {
        printf("Failed to load data: %s\n", esp_err_to_name(err));
        data = NULL;
        *count = 0;
    }
    free(data);
    nvs_close(my_nvs_handle);
    return;
}

// static bool add_rule(char* id, float valH, float valL, 
//                      char* astIDH, char* actH, char* astIDL, char* actL, char* ast_ID) {
//     Rules rule = {
//         .id   = (uint8_t)atoi(id),
//         .valH = valH,
//         .valL = valL,
//         .actH = (uint16_t)atoi(actH),
//         .actL = (uint16_t)atoi(actL),
//     };

//     // Copy astID, astIDH, and astIDL safely using strlcpy
//     strlcpy(rule.astID,  ast_ID,  sizeof(rule.astID));
//     strlcpy(rule.astIDH, astIDH,  sizeof(rule.astIDH));
//     strlcpy(rule.astIDL, astIDL,  sizeof(rule.astIDL));

//     // Reallocate rule_arr to increase size by one Rules element
//     Rules* temp = realloc(rule_arr, (rule_count + 1) * sizeof(Rules));
//     if (temp == NULL) {
//         printf("Memory allocation failed\n");
//         return false;
//     }
//     rule_arr = temp;

//     // Add the new rule
//     rule_arr[rule_count] = rule;
//     rule_count++;

//     // Store in NVS
//     if (store_nvs("rules", "rules", rule_arr, sizeof(Rules), rule_count)) {
//         is_rule_sch_loaded = true;  // for consistency with add_schedule
//         return true;
//     } else {
//         return false;
//     }
// }


static bool add_rule(char* id, float valH, float valL, 
                     char* astIDH, char* actH, char* astIDL, char* actL, char* ast_ID) {
    
    Rules rule = {
        .id   = (uint8_t)atoi(id),
        .valH = valH,
        .valL = valL,
        .actH = (uint16_t)atoi(actH),
        .actL = (uint16_t)atoi(actL),
    };

    strlcpy(rule.astID,  ast_ID,  sizeof(rule.astID));
    strlcpy(rule.astIDH, astIDH,  sizeof(rule.astIDH));
    strlcpy(rule.astIDL, astIDL,  sizeof(rule.astIDL));

    // Choose correct array and counter based on ast_ID
    Rules** target_arr;
    size_t* target_count;
    const char* nvs_key;

    if (strcmp(ast_ID, devices[OH_SENSOR_IDX].assetId) == 0) {
        target_arr = &rule_arr_A;
        target_count = &rule_count_A;
        nvs_key = "rules_A";
    } else if (strcmp(ast_ID, devices[UG_SENSOR_IDX].assetId) == 0) {
        target_arr = &rule_arr_B;
        target_count = &rule_count_B;
        nvs_key = "rules_B";
    } else {
        printf("Unknown ast_ID: %s\n", ast_ID);
        return false;
    }

    // Reallocate the appropriate rule array
    Rules* temp = realloc(*target_arr, (*target_count + 1) * sizeof(Rules));
    if (temp == NULL) {
        printf("Memory allocation failed for ast_ID %s\n", ast_ID);
        return false;
    }

    *target_arr = temp;
    (*target_arr)[*target_count] = rule;
    (*target_count)++;

    // Store in NVS
    if (store_nvs(nvs_key, nvs_key, *target_arr, sizeof(Rules), *target_count)) {
        is_rule_sch_loaded = true;
        return true;
    } else {
        printf("Failed to store rules for ast_ID %s\n", ast_ID);
        return false;
    }
}


// static bool add_schedule(char* schID, char* sts, char* schTy, char* wkdy, char* dwkdy, 
//                          char* tmpS, char* tmpE, char* astId) {
    
    
//     Schedule sch = {
//         .schID = (uint8_t)atoi(schID),
//         .sts   = (uint8_t)atoi(sts),
//         .schTy = (uint8_t)atoi(schTy),
//         .dwkdy = (uint8_t)atoi(dwkdy),
//         .tmpS  = convert_to_milliseconds(tmpS),  // Convert start time to milliseconds
//         .tmpE  = convert_to_milliseconds(tmpE),  // Convert end time to milliseconds
//         .startExecuted = false,
//         .endExecuted   = false
//     };

//     // Safe copies using strlcpy
//     strlcpy(sch.wkdy,  wkdy,  sizeof(sch.wkdy));
//     strlcpy(sch.astId, astId, sizeof(sch.astId));

//     // Reallocate schedule array
//     Schedule* temp = realloc(sch_arr, (sch_count + 1) * sizeof(Schedule));  
//     if (temp == NULL) {
//         printf("Memory allocation failed\n");
//         return false;
//     }
//     sch_arr = temp;

//     // Add the new schedule
//     sch_arr[sch_count] = sch;
//     sch_count++;

//     // Store in NVS
//     if (store_nvs("schedules", "schedules", sch_arr, sizeof(Schedule), sch_count)) {
//         is_rule_sch_loaded = true;
//         return true;
//     } else {
//         return false;
//     }
// }


static bool add_schedule(char* schID, char* sts, char* schTy, char* wkdy, char* dwkdy, 
                         char* tmpS, char* tmpE, char* astId) {

    Schedule sch = {
        .schID = (uint8_t)atoi(schID),
        .sts   = (uint8_t)atoi(sts),
        .schTy = (uint8_t)atoi(schTy),
        .dwkdy = (uint8_t)atoi(dwkdy),
        .tmpS  = convert_to_milliseconds(tmpS),
        .tmpE  = convert_to_milliseconds(tmpE),
        .startExecuted = false,
        .endExecuted   = false
    };

    strlcpy(sch.wkdy,  wkdy,  sizeof(sch.wkdy));
    strlcpy(sch.astId, astId, sizeof(sch.astId));

    // Choose correct array and counter based on astId
    Schedule** target_arr;
    size_t* target_count;
    const char* nvs_key;

    if (strcmp(astId, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
        target_arr = &sch_arr_A;
        target_count = &sch_count_A;
        nvs_key = "schedules_A";
    } else if (strcmp(astId, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
        target_arr = &sch_arr_B;
        target_count = &sch_count_B;
        nvs_key = "schedules_B";
    } else {
        printf("Unknown astId: %s\n", astId);
        return false;
    }

    // Reallocate the appropriate array
    Schedule* temp = realloc(*target_arr, (*target_count + 1) * sizeof(Schedule));
    if (temp == NULL) {
        printf("Memory allocation failed for astId %s\n", astId);
        return false;
    }

    *target_arr = temp;
    (*target_arr)[*target_count] = sch;
    (*target_count)++;

    // Store to NVS
    if (store_nvs(nvs_key, nvs_key, *target_arr, sizeof(Schedule), *target_count)) {
        is_rule_sch_loaded = true;
        return true;
    } else {
        printf("Failed to store to NVS for astId %s\n", astId);
        return false;
    }
}


esp_err_t clear_nvs_namespace(const char* nvs_namespace) {
    esp_err_t err;
    nvs_handle_t handle;

    // Open the NVS namespace
    err = nvs_open(nvs_namespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        printf("Error opening NVS namespace '%s': %s\n", nvs_namespace, esp_err_to_name(err));
        return err;
    }

    // Erase the entire namespace
    err = nvs_erase_all(handle);
    if (err != ESP_OK) {
        printf("Error erasing namespace '%s': %s\n", nvs_namespace, esp_err_to_name(err));
        nvs_close(handle);
        return err;
    } else {
        printf("Namespace '%s' erased\n", nvs_namespace);
    }

    // Commit the change
    err = nvs_commit(handle);
    if (err != ESP_OK) {
        printf("Error committing NVS changes for '%s': %s\n", nvs_namespace, esp_err_to_name(err));
        nvs_close(handle);
        return err;
    }

    // Close the nvs handle
    nvs_close(handle);

    // Clear in-memory copies: find mapping and free/reset
    size_t mappings_count = sizeof(mappings) / sizeof(mappings[0]);
    for (size_t i = 0; i < mappings_count; i++) {
        if (strcmp(nvs_namespace, mappings[i].namespace) == 0) {
            if (*mappings[i].arr_ptr) {
                free(*mappings[i].arr_ptr);
                *mappings[i].arr_ptr = NULL;
            }
            *mappings[i].count_ptr = 0;
            break;
        }
    }

    // Suspend the checker tasks ONLY if their handle is valid (non-NULL).
    // Also check that the arrays really are NULL (double-safe).
    if (sch_arr_A == NULL && sch_arr_B == NULL) {
        if (sch_check_handle != NULL) {
            vTaskSuspend(sch_check_handle);
            // Optionally set to NULL so you don't suspend it again accidentally:
            // sch_check_handle = NULL;
        } else {
            // Don't suspend caller by accident; log instead.
            ESP_LOGW(TAG, "sch_check_handle NULL — not suspending other task");
        }
    }

    if (rule_arr_A == NULL && rule_arr_B == NULL) {
        if (rule_check_handle != NULL) {
            vTaskSuspend(rule_check_handle);
            // rule_check_handle = NULL;
        } else {
            ESP_LOGW(TAG, "rule_check_handle NULL — not suspending other task");
        }
    }

    return ESP_OK;
}

// Usage in your code
// bool clear_rules(const char* namespace) {
//     esp_err_t err = clear_nvs_namespace(namespace); // Wipes all keys in "rules" namespace
//     if(err == ESP_OK) {
//         return true;
//     }
//     return false;
// }

// bool clear_schedules() {
//     esp_err_t err = clear_nvs_namespace("schedules"); // Wipes all keys in "schedules" namespace
//     if(err == ESP_OK) {
//         return true;
//     }
//     return false;
// }

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        mqtt_connected = true;
        snprintf(topic_2, sizeof(topic_2), "/oneM2M/resp/%s/CSE001/json", DEVICE_AE_ID);
        msg_id = esp_mqtt_client_subscribe(client, topic_2, 1);
        if(msg_id < 0) {
            ESP_LOGE(TAG, "Failed to subscribe to topic_2: %s", topic_2);
        }
        else{
            ESP_LOGI(TAG, "subscribe successful, msg_id=%d", msg_id);
        }
        snprintf(topic_1, sizeof(topic_1),  "/oneM2M/req/CSE001/%s/json", DEVICE_AE_ID);
        msg_id = esp_mqtt_client_subscribe(client, topic_1, 1);
        if(msg_id < 0) {
            ESP_LOGE(TAG, "Failed to subscribe to topic_1: %s", topic_1);
        }
        else{
            ESP_LOGI(TAG, "subscribe successful, msg_id=%d", msg_id);
        }


        // if(cs_flag == 0) {
        //     for(int i = 0; i < 7; i++) {
        //         printf("cnt_name: %s , %d\n", cnt_name[i],i);
        //         cnt_json = create_cnt(cnt_name[i],i);
        //         if (cnt_json == NULL) {
        //             ESP_LOGE(TAG, "Failed to create JSON string");
        //             return;
        //         }else{
        //             ESP_LOGI(TAG, "container created: %s", cnt_name[i]);
        //         }
        //         publish_json(cnt_json);
        //     }


        //     for(int i = 0; i < 7; i++) {
        //         printf("sub_name: %s , %d\n", sub_name[i],i);
        //         cnt_json = create_cnt_sub(sub_name[i],nu[i], irId[i],i);
        //         if (cnt_json == NULL) {
        //             ESP_LOGE(TAG, "Failed to create JSON string");
        //             return;
        //         }else{
        //             ESP_LOGI(TAG, "subscription created: %s", sub_name[i]);
        //         }
        //         publish_json(cnt_json);
        //     }

        //     cs_flag = 1;
        // }
        
        cnt_json = connect_timesync_payload(dev_ID);
        publish_json(cnt_json);
        reconntect = 0;
        // xTaskCreate(publish_sd_card_data, "publish_sd_card_data", 7168, "/sdcard", 7, NULL);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        mqtt_connected = false;
        reconntect++;
        printf("Reconnection attempt: %d\n", reconntect);
        if(reconntect > 10) {
            ESP_LOGI(TAG, "Rebooting after 5 failed reconnect attempts...");
            struct tm time = getClock();
            if(time.tm_min % 5 != 0 && (time.tm_sec > 15 && time.tm_sec < 45)) {
                isRestarting = true;
                reconntect = 0;
                esp_restart();
            }
        }
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_UNSUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_PUBLISHED:
        ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
        break;

    case MQTT_EVENT_DATA:
        
        ESP_LOGI(TAG, "MQTT_EVENT_DATA");
        printf("TOPIC from ccsp=%.*s\r\n", event->topic_len, event->topic);
            
        printf("DATA from ccsp=%.*s\r\n", event->data_len, event->data);
        ESP_LOGI(TAG, );
        // Parse JSON data
        // Allocate a buffer with room for a null terminator
        // Allocate a buffer with room for a null terminator

        ESP_LOGI(TAG, "MQTT Data Received: Current Offset: %d, Total Length: %d", 
            event->current_data_offset, event->total_data_len);

        // Ensure we don't exceed buffer size
        if (event->current_data_offset + event->data_len >= MQTT_BUFFER_SIZE) {
            ESP_LOGE(TAG, "MQTT buffer overflow. Message too large!");
            mqtt_len = 0; // Reset buffer
            return;
        }

        // Append received data to buffer
        memcpy(mqtt_buffer + event->current_data_offset, event->data, event->data_len);
        mqtt_len = event->current_data_offset + event->data_len;

        // Check if we've received the full message
        if (mqtt_len != event->total_data_len) {
            return; // Wait for more data
        }

        mqtt_buffer[mqtt_len] = '\0'; // Null-terminate for safety

        // Parse JSON data
        cJSON *root = cJSON_Parse(mqtt_buffer);
        if (root == NULL) {
            ESP_LOGE(TAG, "JSON Parse Error: [%s]", cJSON_GetErrorPtr());
            return;
        }

        // Check if "rsc" exists in the JSON
        cJSON *rsc = cJSON_GetObjectItem(root, "rsc");
        if (rsc && cJSON_IsNumber(rsc)) {
            printf("Received rsc: %d\n", rsc->valueint);

            if (rsc->valueint >= 4000 && rsc->valueint < 7000) {
                printf("Invalid response with rsc: %d\n", rsc->valueint);
                cJSON_Delete(root);
                return;  // Exit function properly
            }else{
                printf("Valid response with rsc: %d\n", rsc->valueint);
                cJSON_Delete(root);
                return;  // Exit function properly
            }
        }

        // Navigate JSON structure
        cJSON *pc = cJSON_GetObjectItem(root, "pc");
        if (!pc) {
            ESP_LOGE(TAG, "Missing 'pc' in JSON");
            cJSON_Delete(root);
            return;
        }

        cJSON *m2m_sgn = cJSON_GetObjectItem(pc, "m2m:sgn");
        if (!m2m_sgn) {
            // ESP_LOGE(TAG, "Missing 'm2m:sgn' in JSON");
            cJSON_Delete(root);
            return;
        }

        cJSON *nev = cJSON_GetObjectItem(m2m_sgn, "nev");
        if (!nev) {
            ESP_LOGE(TAG, "Missing 'nev' in JSON");
            cJSON_Delete(root);
            return;
        }

        cJSON *rep = cJSON_GetObjectItem(nev, "rep");
        if (!rep) {
            ESP_LOGE(TAG, "Missing 'rep' in JSON");
            cJSON_Delete(root);
            return;
        }

        cJSON *m2m_cin = cJSON_GetObjectItem(rep, "m2m:cin");
        if (!m2m_cin) {
            ESP_LOGE(TAG, "Missing 'm2m:cin' in JSON");
            cJSON_Delete(root);
            return;
        }

        cJSON *lbl = cJSON_GetObjectItem(m2m_cin, "lbl");
        if (!lbl || !cJSON_IsArray(lbl)) {
            ESP_LOGE(TAG, "'lbl' is missing or not an array");
            cJSON_Delete(root);
            return;
        }

        // Get first label from the array
        cJSON *first_label = cJSON_GetArrayItem(lbl, 0);
        
        if (first_label && cJSON_IsString(first_label)) {
            ESP_LOGI(TAG, "Label: %s", first_label->valuestring);
            label = first_label->valuestring;
        } else {
            ESP_LOGE(TAG, "Invalid or missing label in 'lbl' array");
        }

        if(strcmp(label, "TMSYNCNT") == 0) {
            printf("in timesync\n");
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            msgTy = cJSON_GetObjectItem(con, "msgTy");
            msg_type = msgTy->valuestring;
            if(strcmp(msg_type, "04") == 0) {
                devID = cJSON_GetObjectItem(con, "devID");
                dev_ID = devID->valuestring;
                serTm = cJSON_GetObjectItem(con, "serTm");
                ser_time = serTm->valuestring;
                split_date_time(ser_time);
                //set date and time via modbus or on board rtc
                json_resp = connect_timesync_ack_response(dev_ID, "1");
                publish_json(json_resp);
            }
        }
        else if(strcmp(label, "CTRLCNT") == 0) {
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            devID = cJSON_GetObjectItem(con, "devID");
            dev_ID = devID->valuestring;
            astID = cJSON_GetObjectItem(con, "astID");
            ast_ID = astID->valuestring;
            pstID = cJSON_GetObjectItem(con, "pstID");
            pst_ID = pstID->valuestring;
            appID = cJSON_GetObjectItem(con, "appID");
            app_ID = appID->valuestring;
            ctlTy = cJSON_GetObjectItem(con, "ctlTy");
            ctl_type = ctlTy->valuestring;
            astTy = cJSON_GetObjectItem(con, "astTy");
            ast_type = astTy->valuestring;
            char *msg_type = "03";                                                  // 03: Control Ack (On/Off, Publish) Data  
            ctlVal = cJSON_GetObjectItem(con, "ctlVal");
            char *ctl_Val = ctlVal->valuestring;

            if(strcmp(ctl_type, "01") == 0) {
                // relay control
                        // Check which pump to control
                printf("ctl value is :%s ", ctl_type);
                if(strcmp(ctl_Val, "1") == 0){
                    if (strcmp(ast_ID, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
                        instant_control_pump1(true, ctl_type, msg_type);
                    } 
                    else if (strcmp(ast_ID, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
                        instant_control_pump2(true, ctl_type, msg_type);
                    }
                } 
                else if (strcmp(ctl_Val, "0") == 0)
                {
                    if (strcmp(ast_ID, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
                        instant_control_pump1(false, ctl_type, msg_type);
                    } 
                    else if (strcmp(ast_ID, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
                        instant_control_pump2(false, ctl_type, msg_type);
                    }
                }
                
            }
            
            else if(strcmp(ctl_type, "02") == 0) {
                //sensor calibration command via modbus
                min = cJSON_GetObjectItem(con, "min");
                max = cJSON_GetObjectItem(con, "max");
                unt = cJSON_GetObjectItem(con, "meters");
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                char* ack_val = "1";
                // json_resp = control_ack(ctl_type, ack_val, msg_type);
                // publish_json(json_resp);
            }
            
            else if(strcmp(ctl_type, "05") == 0) {
                //reset schedule via modbus
                //send reset modbus command
                // 16: Switch Room control panel 
                // printf("Reset schedules command received\n");
                printf("in schedule reset\n");
                bool pumpIdx = strcmp(ast_ID , devices[PUMP1_CONTROL_IDX].assetId) == 0 ? PUMP1_CONTROL_IDX : PUMP2_CONTROL_IDX;
                const char* namespace = pumpIdx == PUMP1_CONTROL_IDX ? "sch_A" : "sch_B";
                bool schClered = clear_nvs_namespace(namespace) == ESP_OK ? true : false;
                if(schClered){
                    char* ack_val = "1";
                    json_resp = sch_reset_resp(ack_val, pumpIdx);
                    publish_json(json_resp);
                }
                else{
                    char* ack_val = "0";
                    json_resp = sch_reset_resp(ack_val, pumpIdx);
                    publish_json(json_resp);
                }
            }
            
            else if(strcmp(ctl_type, "06") == 0) {
                // get existing schedule list for the asset
                printf("in schedule list\n");

                // Pick which array to use based on ast_ID
                uint8_t pumpIdx = strcmp(ast_ID , devices[PUMP1_CONTROL_IDX].assetId) == 0 ? PUMP1_CONTROL_IDX : PUMP2_CONTROL_IDX;
                Schedule* sch_arr = (pumpIdx == PUMP1_CONTROL_IDX) ? sch_arr_A : sch_arr_B;
                size_t sch_count  = (pumpIdx == PUMP1_CONTROL_IDX) ? sch_count_A : sch_count_B;

                char *sch_no = NULL;
                char *sch_id = NULL;

                if(sch_arr == NULL || sch_count == 0) {
                    sch_no = "0";
                    sch_id = "";
                } else {
                    uint8_t schNo = 0;
                    // count schedules for this ast_ID
                    for(size_t i = 0; i < sch_count; i++) {
                        if(strcmp(ast_ID, sch_arr[i].astId) == 0) {
                            schNo++;
                        }
                    }

                    char temp[8];
                    snprintf(temp, sizeof(temp), "%d", schNo);
                    sch_no = strdup(temp); // duplicate string for safe return

                    // Allocate memory for concatenated IDs ("1-2-3...")
                    // Worst case: 4 chars per ID + 1 hyphen
                    sch_id = malloc(schNo * 6);
                    if (sch_id == NULL) {
                        ESP_LOGE(TAG, "Memory allocation failed for sch_id");
                        return;
                    }
                    sch_id[0] = '\0';

                    uint8_t idAdded = 0;
                    for (size_t i = 0; i < sch_count; i++) {
                        if(strcmp(ast_ID, sch_arr[i].astId) == 0) {
                            snprintf(temp, sizeof(temp), "%d", sch_arr[i].schID);
                            if (idAdded > 0) {
                                strcat(sch_id, "-");
                            }
                            strcat(sch_id, temp);
                            idAdded++;
                        }
                    }
                }

                json_resp = sch_list_resp(sch_no, sch_id, pumpIdx);
                publish_json(json_resp);

                // free if allocated
                if (sch_no && sch_no[0] != '0') free(sch_no);
                if (sch_id && strlen(sch_id) > 0) free(sch_id);
            }
            
            else if(strcmp(ctl_type, "08") == 0) {
                //reset rule
                //rest rules via modbus
                uint8_t sensorIdx = (strcmp(ast_ID , devices[OH_SENSOR_IDX].assetId) == 0) ? OH_SENSOR_IDX : UG_SENSOR_IDX;
                const char* namespace = (sensorIdx == OH_SENSOR_IDX) ? "rules_A" : "rules_B";
                bool rulesClered = clear_nvs_namespace(namespace) == ESP_OK ? true : false;
                printf("sensorIdx:%d , oh_sensor_idx: %d\n",sensorIdx, OH_SENSOR_IDX);
                if(rulesClered){
                    char* ack_val = "1";
                    json_resp = control_ack(ctl_type, ack_val, msg_type, sensorIdx);
                    publish_json(json_resp);
                }
                else{
                    char* ack_val = "0";
                    json_resp = control_ack(ctl_type, ack_val, msg_type, sensorIdx);
                    publish_json(json_resp);
                }
            }
            
            else if(strcmp(ctl_type, "09") == 0) {
                    // Get existing asset frequency (for both pump meters and sensors)
                    ttl = cJSON_GetObjectItem(con, "ttl");
                    ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                    
                    // Determine asset index based on asset type
                    uint8_t assetIdx = (strcmp(ast_type, "04") == 0 ? 2 : 5);
                    
                    // Validate ast_type exists
                    if (ast_type == NULL) { 
                        printf("Error: astTy is not a valid string\n"); 
                        char *ack_val = "0"; // Indicate failure 
                        json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx); 
                        publish_json(json_resp); 
                        return; 
                    }
                    
                    // Determine which type of frequency to load based on asset type
                    freq_type_t freq_type = get_frequency_type_from_asset(ast_type);
                    const char* asset_name = (freq_type == FREQ_TYPE_PUMP) ? "pump meter" : "pump sensor";
                    
                    // Load the appropriate frequency
                    uint32_t freq = load_frequency(freq_type);
                    
                    // Convert frequency from minutes to seconds for response
                    char freqstr[6];
                    snprintf(freqstr, sizeof(freqstr), "%" PRIu32, freq * 60);
                    
                    // Send successful response with frequency value
                    json_resp = control_ack(ctl_type, freqstr, msg_type, assetIdx);
                    publish_json(json_resp);
                    
                    printf("Retrieved %s frequency: %" PRIu32 " seconds (%" PRIu32 " minutes)\n", 
                        asset_name, freq * 60, freq);
            }
            
            else if(strcmp(ctl_type, "10") == 0) { 
                // Change asset frequency (for both pump meters and sensors)
                ttl = cJSON_GetObjectItem(con, "ttl"); 

                uint8_t assetIdx = (strcmp(ast_type , "04") == 0 ? 2 : 5);
                if (ctl_Val == NULL) { 
                    printf("Error: ctlVal is not a valid string\n"); 
                    char *ack_val = "0"; // Indicate failure 
                    json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx); 
                    publish_json(json_resp); 
                    return; 
                }

                if (ast_type == NULL) { 
                    printf("Error: astTy is not a valid string\n"); 
                    char *ack_val = "0"; // Indicate failure 
                    json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx); 
                    publish_json(json_resp); 
                    return; 
                } 

                // Convert the string to a number 
                char *endptr; 
                uint8_t freTemp = (uint8_t) strtoul(ctl_Val, &endptr, 10); 
                if (endptr == ctl_Val || *endptr != '\0') { 
                    printf("Error: Invalid number in ctlVal: %s\n", ctl_Val); 
                    char *ack_val = "0"; // Indicate failure 
                    json_resp = control_ack(ctl_type, ack_val, msg_type , assetIdx); 
                    publish_json(json_resp); 
                    return; 
                }

                // Validate minimum frequency (60 seconds)
                if(freTemp < 60) { 
                    char *ack_val = "0"; // Indicate failure 
                    json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx); 
                    publish_json(json_resp); 
                    ESP_LOGE("FREQUENCY","Error: Frequency must be at least 60 seconds for astTy %s\n", ast_type); 
                    return; 
                }

                // Convert to minutes
                uint8_t frequency = freTemp / 60; 
                
                // Determine which type of frequency to save based on asset type
                freq_type_t freq_type = get_frequency_type_from_asset(ast_type);
                const char* asset_name = (freq_type == FREQ_TYPE_PUMP) ? "pump meter" : "pump sensor";

                // Save the appropriate frequency
                if(save_frequency(freq_type, frequency)){ 
                    char* ack_val = "1"; 
                    json_resp = control_ack(ctl_type, ack_val, msg_type , assetIdx); 
                    publish_json(json_resp); 
                    printf("%s frequency updated to: %"PRIu8" minutes\n", asset_name, load_frequency(freq_type)); 
                } else { 
                    char *ack_val = "0"; // Indicate failure 
                    json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx); 
                    publish_json(json_resp); 
                    ESP_LOGE("FREQUENCY", "Failed to save %s frequency\n", asset_name);
                    return; 
                } 
                printf("New %s frequency saved: %"PRIu8" minutes\n", asset_name, frequency); 
            }
            
            else if(strcmp(ctl_type, "11") == 0) {
                //change asset scan time
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                char* ack_val = "1";
                uint8_t assetIdx = (strcmp(ast_type , "04") == 0 ? 2 : 5);
                json_resp = control_ack(ctl_type, ack_val, msg_type, assetIdx);
                publish_json(json_resp);
            }
        }        
        else if(strcmp(label, "SCHCNT") == 0) {
            ESP_LOGI(TAG, "label: %s\n", label);
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            devID = cJSON_GetObjectItem(con, "devID");
            dev_ID = devID->valuestring;
            astID = cJSON_GetObjectItem(con, "astID");
            ast_ID = astID->valuestring;
            pstID = cJSON_GetObjectItem(con, "pstID");
            pst_ID = pstID->valuestring;
            appID = cJSON_GetObjectItem(con, "appID");
            app_ID = appID->valuestring;
            astTy = cJSON_GetObjectItem(con, "astTy");
            ast_type = astTy->valuestring;
            schID = cJSON_GetObjectItem(con, "schID");
            sch_id = schID->valuestring;
            sts = cJSON_GetObjectItem(con, "sts");
            status = sts->valuestring;
            wkdy = cJSON_GetObjectItem(con, "wkdy");
            weekday = wkdy->valuestring;
            tmpS = cJSON_GetObjectItem(con, "tmpS");
            time_start = tmpS->valuestring;
            tmpE = cJSON_GetObjectItem(con, "tmpE");
            time_end = tmpE->valuestring;
            vndID = cJSON_GetObjectItem(con, "vndID");
            vnd_ID = vndID->valuestring;
            ctlTy = cJSON_GetObjectItem(con, "ctlTy");
            ctl_type = ctlTy->valuestring;
            sch_Ty = cJSON_GetObjectItem(con, "schTy");
            schTy = sch_Ty->valuestring;
            dwk_Dy = cJSON_GetObjectItem(con, "dwkdy");
            dwkdy = dwk_Dy->valuestring;

            //set schedule via modbus
            uint8_t pumpIdx = strcmp(ast_ID , devices[PUMP1_CONTROL_IDX].assetId) == 0 ? PUMP1_CONTROL_IDX : PUMP2_CONTROL_IDX;

            if(add_schedule(sch_id, status, schTy, weekday, dwkdy, time_start, time_end, ast_ID)){
                char* ack_val = "1";
                json_resp = schedule_resp(ctl_type, ack_val, pumpIdx);
            }
            else{   
                char* ack_val = "0";
                json_resp = schedule_resp(ctl_type, ack_val, pumpIdx);
            }
            publish_json(json_resp);
            
            if(sch_arr_A == 1 || sch_arr_B == 1){
                vTaskResume(sch_check_handle); // Resume schedule check task
            }
        }

        else if(strcmp(label, "RULECNT") == 0) {
            ESP_LOGI(TAG, "label: %s\n", label);
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            devID = cJSON_GetObjectItem(con, "devID");
            dev_ID = devID->valuestring;
            astID = cJSON_GetObjectItem(con, "astID");
            ast_ID = astID->valuestring;
            pstID = cJSON_GetObjectItem(con, "pstID");
            pst_ID = pstID->valuestring;
            appID = cJSON_GetObjectItem(con, "appID");
            app_ID = appID->valuestring;
            ctlTy = cJSON_GetObjectItem(con, "ctlTy");
            ctl_type = ctlTy->valuestring;
            astTy = cJSON_GetObjectItem(con, "astTy");
            ast_type = astTy->valuestring;
            ruleID = cJSON_GetObjectItem(con, "ruleID");
            rule_ID = ruleID->valuestring;
            valH = cJSON_GetObjectItem(con, "valH");
            float val_H = valH->valuedouble;
            valL = cJSON_GetObjectItem(con, "valL");
            float val_L = valL->valuedouble;
            astIDH = cJSON_GetObjectItem(con, "astIDH");
            ast_DH = astIDH->valuestring;
            actH = cJSON_GetObjectItem(con, "actH");
            act_H = actH->valuestring;
            astDL = cJSON_GetObjectItem(con, "astIDL");
            ast_DL = astDL->valuestring;
            actL = cJSON_GetObjectItem(con, "actL");
            act_L = actL->valuestring;
            //send rule via modbus
            char* msg_type = "07";

            uint8_t sensorIdx = strcmp(ast_ID , devices[OH_SENSOR_IDX].assetId) == 0 ? OH_SENSOR_IDX : UG_SENSOR_IDX;

            if(add_rule(rule_ID,val_H,val_L,ast_DH,act_H,ast_DL,act_L, ast_ID)){
                char* ack_val = "1";
                json_resp = control_ack(ctl_type, ack_val , msg_type, sensorIdx);
            }
            else{   
                char* ack_val = "0";
                json_resp = control_ack(ctl_type, ack_val, msg_type, sensorIdx);
            }
            publish_json(json_resp);
            if(rule_count_A == 1 || rule_count_B == 1){
                printf("\nstarting rule\n");
                vTaskResume(rule_check_handle); // Resume schedule check task
            }           
            
        }
        cJSON_Delete(root);

        // json_len = event->data_len;
        // rec_json = event->data;
        // ESP_LOGE(TAG, "recd_data: %s\n", event->data);
        // if (strncmp(event->data, "send binary please", event->data_len) == 0) {
        //     ESP_LOGI(TAG, "Sending the binary");
        //     // send_binary(client);
        // }
        // process_json(rec_json);
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
            ESP_LOGI(TAG, "Last error code reported from esp-tls: 0x%x", event->error_handle->esp_tls_last_esp_err);
            ESP_LOGI(TAG, "Last tls stack error number: 0x%x", event->error_handle->esp_tls_stack_err);
            ESP_LOGI(TAG, "Last captured errno : %d (%s)",  event->error_handle->esp_transport_sock_errno,
                     strerror(event->error_handle->esp_transport_sock_errno));
        } else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
            ESP_LOGI(TAG, "Connection refused error: 0x%x", event->error_handle->connect_return_code);
        } else {
            ESP_LOGW(TAG, "Unknown error type: 0x%x", event->error_handle->error_type);
        }
        break;
    default:
        ESP_LOGI(TAG, "Other event id:%d", event->event_id);
        break;
    }
}

void mqtt_app_start(void) {
    sniprintf(mqtt_url, sizeof(mqtt_url), "mqtts://ccsp.railsaver.gov.in:%d/%s", MQTT_PORT, DEVICE_AE_ID);
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = mqtt_url,
            .verification.certificate = (const char *)ca_cert_pem_start,
        },
        .credentials = {
            .client_id = DEVICE_AE_ID,
            .authentication = {
                .certificate = (const char *)client_cert_pem_start,
                .key = (const char *)private_key_pem_start,
            },

        },
        .session = {
            .last_will.topic = "/oneM2M/req/irn/willMessage/json",
            .last_will.msg = "offline",
            .last_will.qos = 1,
            .last_will.retain = 0
        }
    };

    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

static void send_or_save_json(uint8_t* mon_offset, const char* resId, DeviceConfig* device, bool save_to_file) {
    char *json_send;
    // "01" : message type for monitoring data
    json_send = monitoring("01", mon_offset, resId, device->assetId, device->passetId, device->assetType);
    if (json_send == NULL) {
        ESP_LOGE(TAG, "Failed to create JSON string");
        return; // Skip this iteration if JSON creation failed
    }

    if (save_to_file) {
        char filename[32];
        char* dgt = dgt_stamp();
        snprintf(filename, sizeof(filename), "tel_%s.json", dgt);
        create_file(filename, json_send);
    } else {
        publish_json(json_send);
    }

    free(json_send); // Free the JSON string after publishing or saving
}

void monitoring1(void *pvParameter){
    char *json_send;
    uint8_t devNo = 0;
    char *msgTy = "01";                     //01: Energy Meter Data/Sensor Data
    while (1){
        uint8_t mon_offset = CID_HOLD_DATA_0;
        struct tm timeinfo = getClock(); 
        if (alert_flag || (timeinfo.tm_min % pumpFreq == 0 && last_sent_minute != timeinfo.tm_min)){   
            last_sent_minute = timeinfo.tm_min;
            char* resId = mqtt_connected ? MNTCNT : MNTBUFCNT;

            // for (uint8_t i = 2; i < 4; i++){
                send_or_save_json(&mon_offset,resId, &devices[PUMP1_METER_IDX], (!mqtt_connected && !isRestarting));
                vTaskDelay(pdMS_TO_TICKS(10));
            // }
            alert_flag = false; // Reset alert flag after sending
        }
        vTaskDelay(pdMS_TO_TICKS(monitoring1_tp));
    }
}



void sensor(void *pvParameter) {
    char *json_send;
    char* ast_ID = NULL;
    char *pst_ID = NULL;
    while (1) {
        struct tm timeinfo = getClock(); 
        if (alert_flag || (timeinfo.tm_min % sensorFreq == 0 && last_sent_minute_sen != timeinfo.tm_min)){   
            last_sent_minute_sen = timeinfo.tm_min;
            for(uint8_t i = 0; i < 2; i++){
                ast_ID = (i == 0 ? devices[OH_SENSOR_IDX].assetId  : devices[UG_SENSOR_IDX].assetId);
                pst_ID = (i == 0 ? devices[OH_SENSOR_IDX].passetId : devices[UG_SENSOR_IDX].passetId);
                json_send = sensor_values(ast_ID, pst_ID, i);
                publish_json(json_send);
                free(json_send); // Free the JSON string after publishing
                vTaskDelay(pdMS_TO_TICKS(1000));
            }
            alert_flag = false; // Reset alert flag after sending
        }
        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(sensor_tp));
    }
}


void alert_check(void *pvParameter) {
    while(1) {
        control_panel_alert();
        vTaskDelay(pdMS_TO_TICKS(2000));
    }
}

void sch_pump(Schedule* schedule , uint8_t pumpIdx){
    struct tm raw_ts = getClock();
    time_t ts = mktime(&raw_ts);
    raw_ts = *localtime(&ts);
    uint8_t w_day = raw_ts.tm_wday + 1;
    char *wkdy = schedule->wkdy;
    bool is_weekday = (wkdy[w_day] == '0');             // Check if today is weekday off ?
    printf("is_weekday: %s\n", wkdy);
    if (is_weekday) return;                           // Skip if today is a weekday off
    if (schedule->sts == 1)
    {
        switch (schedule->schTy)
        {
        case 1: // NO ACTION
            no_action(schedule , pumpIdx);
            break;
        case 2: // Time Based
            timebase_running(schedule , pumpIdx);
            break;
        case 3: // Running Hour
            timebase_running(schedule , pumpIdx);
            break;
        case 4: // Restricted
            restricted_sch(schedule);
            break;
        default:
            printf("Invalid schedule type\n");
            break;
        }
    }
    vTaskDelay(pdMS_TO_TICKS(10));
}

void sch_check(void *pvParameter)
{
    while (1)
    {
        for(size_t i = 0 ; i < sch_count_A ; i++){
            sch_pump(&sch_arr_A[i] , PUMP1_SCH);
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        for(size_t i = 0 ; i < sch_count_B ; i++){
            sch_pump(&sch_arr_B[i], PUMP2_SCH);
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}


static RuleExecutionResponse create_rule_response(const Rules* original_rule, 
                                                 const char* asset_id_action, 
                                                 int actual_value,
                                                 const char* rule_outcome,
                                                 const char* action_performed) {
    
    // Initialize all fields to zero/null
    RuleExecutionResponse response = {0};
    
    // STEP 1: Convert rule ID from integer to string
    // Example: if original_rule->id = 1, then response.ruleID = "1"
    snprintf(response.ruleID, sizeof(response.ruleID), "%u", original_rule->id);
    
    // STEP 2: Copy the asset ID where action was performed
    // This could be pump ID or sensor ID depending on success/failure
    if (asset_id_action) {
        strncpy(response.astIDA, asset_id_action, sizeof(response.astIDA) - 1);
        // Note: strncpy doesn't guarantee null termination, but {0} initialization covers this
    }
    
    // STEP 3: Set actual value (direct assignment)
    // This could be pump status (0/1) or sensor reading
    response.acVal = actual_value;
    
    // STEP 4: Copy rule outcome description  
    if (rule_outcome) {
        strncpy(response.ruOut, rule_outcome, sizeof(response.ruOut) - 1);
    }
    
    // STEP 5: Copy action performed code
    if (action_performed) {
        strncpy(response.act, action_performed, sizeof(response.act) - 1);
    }
    
    return response;
}




// static esp_err_t control_pump1(bool turn_on, const Rules *original_rule, const char* rule_outcome) {
//     int coil_id = turn_on ? PUMP1_ON : PUMP1_OFF;  // p1_on : p1_off
    
//     // Check if pump is tripped
//     if (master_read_coil(PUMP1_TRIP)) {  // p1_trip
//         printf("Warning: Pump1 is tripped! Cannot control pump.\n");
        
//         // Create response for no action case
//         RuleExecutionResponse response = create_rule_response(
//             original_rule,
//             devices[OH_SENSOR_IDX].assetId,
//             0,  // No actual value change
//             rule_outcome,
//             "2"  // No action is performed on Output
//         );
        
//         char* json_resp = rule_executed_resp(&response, OH_SENSOR_IDX);
//         if (json_resp) {
//             publish_json(json_resp);
//             free(json_resp);
//         }
//         return ESP_FAIL;
//     }
    
//     // Send pulse to control relay
//     esp_err_t res = master_write_coil(coil_id, 0);
//     if (res == ESP_OK) {
//         res = master_write_coil(coil_id, 1);
//         vTaskDelay(1000 / portTICK_PERIOD_MS);
//         res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
//         // Read pump status
//         bool is_running = master_read_coil(PUMP1_RUNNING);  // p1_running
//         printf("Pump1 status: %s\n", is_running ? "1" : "0");
        
//         // Create response for successful action
//         RuleExecutionResponse response = create_rule_response(
//             original_rule,
//             devices[PUMP1_CONTROL_IDX].assetId,
//             is_running ? 1 : 0,  // Actual pump status
//             rule_outcome,
//             turn_on ? "1" : "0"  // Output is turned ON/OFF
//         );
        
//         char* json_resp = rule_executed_resp(&response , OH_SENSOR_IDX);
//         if (json_resp) {
//             publish_json(json_resp);
//             free(json_resp);
//         }
//     }
    
//     return res;
// }

// static esp_err_t control_pump2(bool turn_on, const Rules *original_rule, const char* rule_outcome) {
//     int coil_id = turn_on ? PUMP2_ON : PUMP2_OFF;  // p2_on : p2_off
    
//     // Check if pump is tripped
//     if (master_read_coil(PUMP2_TRIP)) {  // p2_trip
//         printf("Warning: Pump2 is tripped! Cannot control pump.\n");
        
//         // Create response for no action case
//         RuleExecutionResponse response = create_rule_response(
//             original_rule,
//             devices[UG_SENSOR_IDX].assetId,
//             0,  // No actual value change
//             rule_outcome,
//             "2"  // No action is performed on Output
//         );
        
//         char* json_resp = rule_executed_resp(&response, UG_SENSOR_IDX);
//         if (json_resp) {
//             publish_json(json_resp);
//             free(json_resp);
//         }
//         return ESP_FAIL;
//     }
    
//     // Send pulse to control relay
//     esp_err_t res = master_write_coil(coil_id, 0);
//     if (res == ESP_OK) {
//         res = master_write_coil(coil_id, 1);
//         vTaskDelay(1000 / portTICK_PERIOD_MS);
//         res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
//         // Read pump status
//         bool is_running = master_read_coil(PUMP2_RUNNING);  // p2_running
//         printf("Pump2 status: %s\n", is_running ? "1" : "0");
        
//         // Create response for successful action
//         RuleExecutionResponse response = create_rule_response(
//             original_rule,
//             devices[PUMP2_CONTROL_IDX].assetId,
//             is_running ? 1 : 0,  // Actual pump status
//             rule_outcome,
//             turn_on ? "1" : "0"  // Output is turned ON/OFF
//         );
        
//         char* json_resp = rule_executed_resp(&response, UG_SENSOR_IDX);
//         if (json_resp) {
//             publish_json(json_resp);
//             free(json_resp);
//         }
//     }
    
//     return res;
// }


// static void process_oh_tank_rule(const Rules* rule, bool use_high_sensor) {
//     char* sensor_id = use_high_sensor ? (char*)rule->astIDH : (char*)rule->astIDL;
//     // Check if this rule is for OH sensor
//     if (strcmp(sensor_id, devices[OH_SENSOR_IDX].assetId) != 0) {
//         return;
//     }
    
//     float oh_level = master_read_holding_register(OH_LEVEL);
//     float trigger_value = use_high_sensor ? rule->valH : rule->valL;
//     uint16_t action_val = use_high_sensor ? rule->actH : rule->actL;
    
//     // Get thresholds for rule outcome determination
//     float low_threshold = master_read_holding_register(OH_LOW_SET);
//     float high_threshold = master_read_holding_register(OH_HIGH_SET);
//     const char* rule_outcome = get_rule_outcome(oh_level, low_threshold, high_threshold);
    
//     if (oh_level == trigger_value) {
//         bool turn_on = (action_val == 1);
        
//         // Check which pump to control
//         if (strcmp(rule->astID, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
//             control_pump1(turn_on, rule, rule_outcome);
//         } 
//         else if (strcmp(rule->astID, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
//             control_pump2(turn_on, rule, rule_outcome);
//         }
//     }
// }


// static void process_ug_tank_rule(const Rules* rule, bool use_high_sensor) {
//     char* sensor_id = use_high_sensor ? (char*)rule->astIDH : (char*)rule->astIDL;
//     // Check if this rule is for UG sensor
//     if (strcmp(sensor_id, devices[UG_SENSOR_IDX].assetId) != 0) {
//         return;
//     }
    
//     float ug_level = master_read_holding_register(UG_LEVEL);
//     float trigger_value = use_high_sensor ? rule->valH : rule->valL;
//     uint16_t action_val = use_high_sensor ? rule->actH : rule->actL;
    
//     // Get thresholds for rule outcome determination
//     float low_threshold = master_read_holding_register(UG_LOW_SET);
//     float high_threshold = master_read_holding_register(UG_HIGH_SET);
//     const char* rule_outcome = get_rule_outcome(ug_level, low_threshold, high_threshold);

//     printf("UG level : %f == trigger level : %f\n", ug_level, trigger_value);
    
//     if (ug_level == trigger_value) {
//         bool turn_on = (action_val == 1);
        
//         // Check which pump to control
//         if (strcmp(rule->astID, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
//             control_pump1(turn_on, rule, rule_outcome);
//         } 
//         else if (strcmp(rule->astID, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
//             control_pump2(turn_on, rule, rule_outcome);
//         }
//     } 
// }

// static void process_rule(const Rules* rule) {
//     // Process high sensor rules
//     process_oh_tank_rule(rule, true);   // astIDH
//     process_ug_tank_rule(rule, true);   // astIDH
    
//     // Process low sensor rules
//     process_oh_tank_rule(rule, false);  // astIDL
//     process_ug_tank_rule(rule, false);  // astIDL
// }

// void process_all_rules(void) {
//     if(rule_arr_A != NULL){
//         for (size_t i = 0; i < rule_count_A; i++){
//             process_rule(&rule_arr_A[i]);
//         }
//     }
//     if(rule_arr_B != NULL){
//         for(size_t i = 0; i < rule_count_B; i++){
//             process_rule(&rule_arr_B[i]);
//         }
//     }
// }

// Tank-specific rule outcome functions

typedef enum {
    RULE_OUTCOME_LOWER_THRESHOLD = 0,    // Lower Threshold reached
    RULE_OUTCOME_UPPER_THRESHOLD = 1,    // Upper Threshold reached  
    RULE_OUTCOME_NORMAL = 2,             // Normal or default value
    RULE_OUTCOME_BELOW_LOWER = 3,        // Value below Lower boundary
    RULE_OUTCOME_ABOVE_UPPER = 4         // Value above Upper Boundary
} RuleOutcome;

/**
 * ACTION CODES (act field)
 */
typedef enum {
    ACTION_OUTPUT_OFF = 0,               // Output is turned OFF
    ACTION_OUTPUT_ON = 1,                // Output is turned ON
    ACTION_NO_ACTION = 2                 // No action is performed on Output
} ActionCode;

/**
 * Updated tank-specific rule outcome functions to return numeric codes
 */
const char* get_oh_tank_rule_outcome(int current_level, int low_threshold, int high_threshold) {
    if (current_level < low_threshold) {
        return "3";    // Value below Lower boundary
    }
    
    if (current_level == low_threshold) {
        return "0";    // Lower Threshold reached (need to start pump)
    }
    
    if (current_level == high_threshold) {
        return "1";    // Upper Threshold reached (need to stop pump)
    }
    
    if (current_level > high_threshold) {
        return "4";    // Value above Upper Boundary
    }
    
    return "2";        // Normal or default value
}

const char* get_ug_tank_rule_outcome(int current_level, int low_threshold, int high_threshold) {
    if (current_level < low_threshold) {
        return "3";    // Value below Lower boundary
    }
    
    if (current_level == low_threshold) {
        return "0";    // Lower Threshold reached (need to stop pump)
    }
    
    if (current_level == high_threshold) {  
        return "1";    // Upper Threshold reached (need to start pump)
    }
    
    if (current_level > high_threshold) {
        return "4";    // Value above Upper Boundary  
    }
    
    return "2";        // Normal or default value
}

static esp_err_t control_pump1(bool turn_on, const Rules *original_rule, const char* rule_outcome, int response_sensor_idx) {
    int coil_id = turn_on ? PUMP1_ON : PUMP1_OFF;  // p1_on : p1_off
    
    // Check if pump is tripped
    if (master_read_coil(PUMP1_TRIP)) {  // p1_trip
        printf("Warning: Pump1 is tripped! Cannot control pump.\n");
        
        // Create response for no action case
        RuleExecutionResponse response = create_rule_response(
            original_rule,
            devices[response_sensor_idx].assetId,
            0,  // No actual value change
            rule_outcome,
            "2"  // No action is performed on Output
        );
        
        char* json_resp = rule_executed_resp(&response, response_sensor_idx);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
        return ESP_FAIL;
    }

    if(master_read_coil(PUMP1_RUNNING)) return ESP_OK;

    // Send pulse to control relay
    esp_err_t res = master_write_coil(coil_id, 0);
    if (res == ESP_OK) {
        res = master_write_coil(coil_id, 1);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
        // Read pump status
        bool is_running = master_read_coil(PUMP1_RUNNING);  // p1_running
        printf("Pump1 status: %s\n", is_running ? "1" : "0");
        
        // Create response for successful action
        RuleExecutionResponse response = create_rule_response(
            original_rule,
            devices[PUMP1_CONTROL_IDX].assetId,
            is_running ? 1 : 0,  // Actual pump status
            rule_outcome,
            turn_on ? "1" : "0"  // Output is turned ON/OFF
        );
        
        char* json_resp = rule_executed_resp(&response, response_sensor_idx);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
    }
    
    return res;
}

static esp_err_t control_pump2(bool turn_on, const Rules *original_rule, const char* rule_outcome, int response_sensor_idx) {
    int coil_id = turn_on ? PUMP2_ON : PUMP2_OFF;  // p2_on : p2_off
    
    // Check if pump is tripped
    if (master_read_coil(PUMP2_TRIP)) {  // p2_trip
        printf("Warning: Pump2 is tripped! Cannot control pump.\n");
        
        // Create response for no action case
        RuleExecutionResponse response = create_rule_response(
            original_rule,
            devices[response_sensor_idx].assetId,
            0,  // No actual value change
            rule_outcome,
            "2"  // No action is performed on Output
        );
        
        char* json_resp = rule_executed_resp(&response, response_sensor_idx);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
        return ESP_FAIL;
    }
    
    if(master_read_coil(PUMP2_RUNNING)) return ESP_OK;
    // Send pulse to control relay
    esp_err_t res = master_write_coil(coil_id, 0);
    if (res == ESP_OK) {
        res = master_write_coil(coil_id, 1);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
        res = master_write_coil(coil_id, 0);  // Turn off after pulse
        
        // Read pump status
        bool is_running = master_read_coil(PUMP2_RUNNING);  // p2_running
        printf("Pump2 status: %s\n", is_running ? "1" : "0");
        
        // Create response for successful action
        RuleExecutionResponse response = create_rule_response(
            original_rule,
            devices[PUMP2_CONTROL_IDX].assetId,
            is_running ? 1 : 0,  // Actual pump status
            rule_outcome,
            turn_on ? "1" : "0"  // Output is turned ON/OFF
        );
        
        char* json_resp = rule_executed_resp(&response, response_sensor_idx);
        if (json_resp) {
            publish_json(json_resp);
            free(json_resp);
        }
    }
    
    return res;
}

static void process_rule_for_sensor(const Rules* rule, const char* sensor_asset_id, int sensor_idx, 
                                   int current_level, int low_threshold, int high_threshold) {
    // Check if this rule applies to the current sensor
    if (strcmp(rule->astID, sensor_asset_id) != 0) {
        return;
    }
    
    // Get tank-specific rule outcome
    const char* rule_outcome;
    if (sensor_idx == OH_SENSOR_IDX) {
        rule_outcome = get_oh_tank_rule_outcome(current_level, low_threshold, high_threshold);
    } else if (sensor_idx == UG_SENSOR_IDX) {
        rule_outcome = get_ug_tank_rule_outcome(current_level, low_threshold, high_threshold);
    } else {
        rule_outcome = "UNKNOWN_TANK";
    }
    
    bool action_triggered = false;
    
    printf("Processing rule for sensor %s: Current level = %d, ValH = %d, ValL = %d\n", 
           sensor_asset_id, current_level, (int)rule->valH, (int)rule->valL);
    
    // Check HIGH level condition: HL == L (High Level equals current Level)
    if (current_level == (int)rule->valH) {
        printf("High level condition met: %d == %d\n", current_level, (int)rule->valH);

        bool turn_on = (rule->actH == 1);
        
        // Determine which pump to control based on astIDH
        if (strcmp(rule->astIDH, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
            control_pump1(turn_on, rule, rule_outcome, sensor_idx);
            action_triggered = true;
        } 
        else if (strcmp(rule->astIDH, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
            control_pump2(turn_on, rule, rule_outcome, sensor_idx);
            action_triggered = true;
        }
    }
    
    // Check LOW level condition: LL <= L (Low Level less than or equal to current Level)
    if (current_level <= (int)rule->valL) {
        printf("Low level condition met: %d <= %d\n", current_level, (int)rule->valL);
        
        bool turn_on = (rule->actL == 1);
        
        // Determine which pump to control based on astIDL
        if (strcmp(rule->astIDL, devices[PUMP1_CONTROL_IDX].assetId) == 0) {
            control_pump1(turn_on, rule, rule_outcome, sensor_idx);
            action_triggered = true;
        } 
        else if (strcmp(rule->astIDL, devices[PUMP2_CONTROL_IDX].assetId) == 0) {
            control_pump2(turn_on, rule, rule_outcome, sensor_idx);
            action_triggered = true;
        }
    }
    
    if (!action_triggered) {
        printf("No action triggered for rule. Current level: %d not matching conditions\n", current_level);
    }
}

static void process_rule(const Rules* rule) {
    // Get current levels and thresholds (convert to integers)
    int oh_level = (int)master_read_holding_register(OH_LEVEL);
    int ug_level = (int)master_read_holding_register(UG_LEVEL);
    
    int oh_low_threshold = (int)master_read_holding_register(OH_LOW_SET);
    int oh_high_threshold = (int)master_read_holding_register(OH_HIGH_SET);
    int ug_low_threshold = (int)master_read_holding_register(UG_LOW_SET);
    int ug_high_threshold = (int)master_read_holding_register(UG_HIGH_SET);
    
    // Process rule for OH tank sensor
    process_rule_for_sensor(rule, devices[OH_SENSOR_IDX].assetId, OH_SENSOR_IDX, 
                           oh_level, oh_low_threshold, oh_high_threshold);
    
    // Process rule for UG tank sensor  
    process_rule_for_sensor(rule, devices[UG_SENSOR_IDX].assetId, UG_SENSOR_IDX, 
                           ug_level, ug_low_threshold, ug_high_threshold);
}

void process_all_rules(void) {
    
    if(rule_arr_A != NULL){
        for (size_t i = 0; i < rule_count_A; i++){
            printf("--- Processing Rule A[%zu] ---\n", i);
            process_rule(&rule_arr_A[i]);
        }
    }
    
    if(rule_arr_B != NULL){
        for(size_t i = 0; i < rule_count_B; i++){
            printf("--- Processing Rule B[%zu] ---\n", i);
            process_rule(&rule_arr_B[i]);
        }
    }
    
}

void rule_check(void *pvParameter) {
    while(1){
        process_all_rules();  
        vTaskDelay(pdMS_TO_TICKS(1000));    
    }
}

void publish_json(char *json_resp) {
    ESP_LOGI(TAG, "Publishing JSON data: %s", json_resp);
    // Publish to multiple topics
    snprintf(topic_5, sizeof(topic_5),  "/oneM2M/req/irnbufaltack/%s/CSE001/json", DEVICE_AE_ID);
    snprintf(topic_4, sizeof(topic_4),  "/oneM2M/req/irnbufmnt/%s/CSE001/json", DEVICE_AE_ID);
    snprintf(topic_3, sizeof(topic_3),  "/oneM2M/req/irnaltack/%s/CSE001/json", DEVICE_AE_ID);
    snprintf(topic_2, sizeof(topic_2),  "/oneM2M/req/%s/CSE001/json", DEVICE_AE_ID);
    snprintf(topic_1, sizeof(topic_1),  "/oneM2M/req/irnconn/%s/CSE001/json", DEVICE_AE_ID);
    
    esp_mqtt_client_publish(client, topic_1, json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, topic_2, json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, topic_3, json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, topic_4, json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, topic_5, json_resp, 0, 1, 0);

}

