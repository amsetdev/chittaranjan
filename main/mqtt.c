#include <stdio.h>
#include <sys/param.h>
#include <string.h>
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
static const char *TAG = "mqtt";
#define MQTT_BUFFER_SIZE 4096  // Adjust as needed

static char mqtt_buffer[MQTT_BUFFER_SIZE]; // Buffer to hold MQTT data
static int mqtt_len = 0; // Track received data length
volatile bool mqtt_connected = false; // Flag to indicate MQTT connection status
int last_sent_minute; // Initialize to an invalid minute
SemaphoreHandle_t fault_mutex; // Add this line
esp_mqtt_client_handle_t client; //= event->client;
extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_cert_pem_end[] asm("_binary_client_crt_end");
extern const uint8_t private_key_pem_start[] asm("_binary_private_key_start");
extern const uint8_t private_key_pem_end[] asm("_binary_private_key_end");
extern const uint8_t ca_cert_pem_start[] asm("_binary_ca_crt_start");
extern const uint8_t ca_cert_pem_end[] asm("_binary_ca_crt_end");

void publish_json (char *json_resp);

char* cnt_name[7] = {"DEVTMCNT", "MNTCNT", "ALTCNT", "ACKCNT", "MNTBUFCNT", "ALTBUFCNT", "ACKBUFCNT"};
char* sub_name[7] = {"DEVTMSUB", "MNTSUB", "ALTSUB", "ACKSUB", "MNTBUFSUB", "ALTBUFSUB", "ACKBUFSUB"};

char *irId[7] = {"R15201", "R15204", "R15206", "R15207", "R15210", "R15212", "R15216"};
    
    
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
bool alert_flag = 1;
bool sch_flag = 0;
bool rule_flag = 0;
char *cnt_json;
char *rec_json;
char *alert_type = "01";
char *ack_val;

uint32_t sensor_tp = 30000;
uint32_t ext_monitoring1_tp = 30000;
uint32_t monitoring1_tp = 30000;
uint32_t check_tp = 3000;
uint32_t json_len;
static bool no_operation = false;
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

char *ot_tmp = "26102022075135";

bool is_rule_sch_loaded = false; // Flag to check if rules are loaded from NVS
size_t rule_count = 0;  // Assume we need space for 5 rules
size_t sch_count = 0;  // Assume we need space for 5 schedules
Rules *rule_arr = NULL;  // Dynamic array for rules
Schedule *sch_arr = NULL;



// Function to convert "DD-MM-YYYY HH:MM:SS" to milliseconds
uint64_t convert_to_milliseconds(const char *time_str) {
    struct tm tm_time = {0};
    time_t epoch_time;
    char formatted_time[20];  // Buffer for reformatted time

    // Reformat "DDMMYYYYHHMMSS" → "DD-MM-YYYY HH:MM:SS"
    snprintf(formatted_time, sizeof(formatted_time), 
    "%2.2s-%2.2s-%4.4s %2.2s:%2.2s:%2.2s",
    time_str, time_str + 2, time_str + 4,  // DD-MM-YYYY
    time_str + 8, time_str + 10, time_str + 12);  // HH:MM:SS

    // Convert formatted time
    if (strptime(formatted_time, "%d-%m-%Y %H:%M:%S", &tm_time) == NULL) {
    printf("Failed to parse time: %s\n", formatted_time);
    return 0;
    }

    tm_time.tm_hour -= 5;  // Adjust for IST
    tm_time.tm_min -= 30;  // Adjust for IST

    epoch_time = mktime(&tm_time);
    if (epoch_time == -1) {
        printf("Failed to convert time: %s\n", formatted_time);
        return 0;
    }

    printf("Converted time in milli: %lld\n", (uint64_t)epoch_time);

    return (uint64_t)epoch_time * 1000;  // Convert to milliseconds
}

void store_nvs(const char *namespace, const char *key, void *data, size_t element, size_t count) {
    nvs_handle_t nvs_handle;
    esp_err_t err;
    // Open NVS in the given namespace
    printf("Data: %p\n", data);
    err = nvs_open(namespace, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        printf("Error (%s) opening NVS handle!\n", esp_err_to_name(err));
        return;
    }
    printf("Data: %p\n", data);
    err = nvs_set_blob(nvs_handle, key, data, element * count);
    if (err != ESP_OK) {
        printf("Error storing data: %s\n", esp_err_to_name(err));
    } else {
        printf("Data stored successfully in %s namespace!\n", namespace);
    }
    if(strcmp(namespace,"rules") == 0) {
        load_nvs(namespace, key, (void **)&rule_arr, element, &count);
    } else if(strcmp(namespace,"schedules") == 0) {
        load_nvs(namespace, key, (void **)&sch_arr, element, &count);
    }
    // Commit & close
    nvs_commit(nvs_handle);
    nvs_close(nvs_handle);
}

void load_nvs(const char *namespace, const char *key, void** arr, size_t element_size, size_t *count) {
    nvs_handle_t nvs_handle;
    esp_err_t err;
    size_t required_size = 0;
    void *data = NULL;

    // Open the NVS storage
    err = nvs_open(namespace, NVS_READWRITE, &nvs_handle);
    if (err != ESP_OK) {
        printf("Error opening NVS: %s\n", esp_err_to_name(err));
        return;
    }

    // Get the size of the stored blob
    err = nvs_get_blob(nvs_handle, key, NULL, &required_size);
    if (err == ESP_ERR_NVS_NOT_FOUND || required_size == 0) {
        printf("No stored data found for %s:%s\n", namespace, key);
        nvs_close(nvs_handle);
        *count = 0;
        return;
    }

    // Allocate memory based on the stored data size
    data = malloc(required_size);
    if (!data) {
        printf("Memory allocation failed!\n");
        nvs_close(nvs_handle);
        return;
    }

    // Read the stored data
    err = nvs_get_blob(nvs_handle, key, data, &required_size);
    if (err == ESP_OK) {
        *count = required_size / element_size;  // Calculate number of elements
        printf("Loaded %zu elements from NVS (%s:%s)\n", *count, namespace, key);
        // Free old memory if arr is already allocated
        if (*arr && heap_caps_check_integrity_all(true)) {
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
        free(data);
        data = NULL;
        *count = 0;
    }
    free(data);
    nvs_close(nvs_handle);
    return;
}

static void add_rule(char* id, float valH, float valL, char* astIDH, char* actH, char* astIDL, char* actL) {
    Rules rule = {
        .id = (uint8_t)atoi(id),
        .valH = valH,
        .valL = valL,
        .actH = (uint16_t)atoi(actH),
        .actL = (uint16_t)atoi(actL),
    };
    // Copy astIDH and astIDL into the fixed-size arrays
    strncpy(rule.astIDH, astIDH, sizeof(rule.astIDH) - 1); // Leave room for null terminator
    rule.astIDH[sizeof(rule.astIDH) - 1] = '\0'; // Ensure null-terminated
    strncpy(rule.astIDL, astIDL, sizeof(rule.astIDL) - 1);
    rule.astIDL[sizeof(rule.astIDL) - 1] = '\0';
    // Reallocate rule_arr to increase size by one Rules element
    Rules* temp = realloc(rule_arr, (rule_count + 1) * sizeof(Rules));
    if (temp == NULL) {
        printf("Memory allocation failed\n");
        return;
    }
    rule_arr = temp;

    // Add the new rule
    rule_arr[rule_count] = rule;
    rule_count++;
    // rule_arr[sizeof(rule_arr) - 1] = rule;
        store_nvs("rules", "rules", rule_arr, sizeof(Rules), rule_count);
}

static void add_schedule(char* schID, char* sts, char* schTy, char* wkdy, char* dwkdy, char* tmpS, char* tmpE) {
    Schedule sch = {
        .schID = (uint8_t)atoi(schID),
        .sts = (uint8_t)atoi(sts),
        .schTy = (uint8_t)atoi(schTy),
        .dwkdy = (uint8_t)atoi(dwkdy),
        .tmpS = convert_to_milliseconds(tmpS),  // Convert start time to milliseconds
        .tmpE = convert_to_milliseconds(tmpE)   // Convert end time to milliseconds
    };
    // Copy wkdy, tmpS, and tmpE into the fixed-size arrays
    strncpy(sch.wkdy, wkdy, sizeof(sch.wkdy) - 1); // Leave room for null terminator
    sch.wkdy[sizeof(sch.wkdy) - 1] = '\0'; // Ensure null-terminated
    // strncpy(sch.tmpS, tmpS, sizeof(sch.tmpS) - 1);
    // sch.tmpS[sizeof(sch.tmpS) - 1] = '\0';  
    // strncpy(sch.tmpE, tmpE, sizeof(sch.tmpE) - 1);
    // sch.tmpE[sizeof(sch.tmpE) - 1] = '\0';
    // Reallocate sch_arr to increase size by one Schedule element
    Schedule* temp = realloc(sch_arr, (sch_count + 1) * sizeof(Schedule));
    if (temp == NULL) {
        printf("Memory allocation failed\n");
        return;
    }
    sch_arr = temp;

    // Add the new schedule
    sch_arr[sch_count] = sch;
    sch_count++;
    store_nvs("schedules", "schedules", sch_arr, sizeof(Schedule), sch_count);
}

esp_err_t clear_nvs_namespace(const char* namespace) {
    nvs_handle_t handle;
    esp_err_t err;

    // Open the NVS namespace
    err = nvs_open(namespace, NVS_READWRITE, &handle);
    if (err != ESP_OK) {
        printf("Error opening NVS namespace '%s': %s\n", namespace, esp_err_to_name(err));
        return err;
    }

    // Erase the entire namespace
    err = nvs_erase_all(handle);
    if (err != ESP_OK) {
        printf("Error erasing namespace '%s': %s\n", namespace, esp_err_to_name(err));
        return err;
    } else {
        printf("Namespace '%s' erased\n", namespace);
    }

    // Commit the change
    err = nvs_commit(handle);
    if (err != ESP_OK) {
        printf("Error committing NVS changes: %s\n", esp_err_to_name(err));
        return err;
    }
    // Close the handle
    nvs_close(handle);
    if(strcmp(namespace,"rules") == 0) {
        rule_count = 0;
        free(rule_arr);
        rule_arr = NULL;
    } else if(strcmp(namespace,"schedules") == 0) {
        sch_count = 0;
        free(sch_arr);
        sch_arr = NULL;
    }
    return err;
}

// Usage in your code
void clear_rules() {
    clear_nvs_namespace("rules"); // Wipes all keys in "rules" namespace
}

void clear_schedules() {
    clear_nvs_namespace("schedules"); // Wipes all keys in "schedules" namespace
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        mqtt_connected = true;
        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/resp/SIR68326/CSE001/json", 1);
        if(msg_id < 0) {
            ESP_LOGE(TAG, "Failed to subscribe to topic /oneM2M/resp/SIR68326/CSE001/json");
            // return;
        }
        else{
            ESP_LOGI(TAG, "subscribe successful, msg_id=%d", msg_id);
        }
        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/CSE001/SIR68326/json", 1);
        if(msg_id < 0) {
            ESP_LOGE(TAG, "Failed to subscribe to topic /oneM2M/req/CSE001/SIR68326/json");
            // return;
        }
        else{
            ESP_LOGI(TAG, "subscribe successful, msg_id=%d", msg_id);
        }

        
        // if(cs_flag == 0) {
            // for(int i = 0; i < 7; i++) {
            //     printf("cnt_name: %s , %d\n", cnt_name[i],i);
            //     cnt_json = create_cnt(cnt_name[i],i);
            //     if (cnt_json == NULL) {
            //         ESP_LOGE(TAG, "Failed to create JSON string");
            //         return;
            //     }else{
            //         ESP_LOGI(TAG, "container created: %s", cnt_name[i]);
            //     }
            //     publish_json(cnt_json);
            // }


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
        
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        mqtt_connected = false;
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
        printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
            
        printf("DATA=%.*s\r\n", event->data_len, event->data);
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
        ESP_LOGI(TAG, "Complete MQTT Message: %s", mqtt_buffer);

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
            ESP_LOGE(TAG, "Missing 'm2m:sgn' in JSON");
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
            ESP_LOGI(TAG, "label in CTRLCNT: %s\n", label); //testing
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            // cmdID = cJSON_GetObjectItem(con, "cmdID");
            // cmd_ID = cmdID->valuestring;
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
            // msgTy = cJSON_GetObjectItem(con, "msgTy");
            // msg_type = msgTy->valuestring;
            //timestamp
            if(strcmp(ctl_type, "01") == 0) {
                printf("json_resp 111 ");
                //relay control 
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                
                ast_ID = astID->valuestring;
                ctl_Val = ctlVal->valuestring;
                char* msg_type = "03";
                //send modbus command
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
                printf("json_resp: %s\n", json_resp);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "02") == 0) {
                //sensor calibration command via modbus
                min = cJSON_GetObjectItem(con, "min");
                max = cJSON_GetObjectItem(con, "max");
                unt = cJSON_GetObjectItem(con, "meters");
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                char* msg_type = "03";
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "05") == 0) {
                //reset schedule via modbus
                //send reset modbus command
                json_resp = sch_reset_resp(dev_ID, ast_ID, pst_ID, app_ID, ast_type, "1");
                publish_json(json_resp);
                clear_schedules();
            }
            else if(strcmp(ctl_type, "06") == 0) {
                //get existing schedule list
                //retrieve number of schedules and schedule Ids via modbus, store in variables sch_no, sch_id
                //concat all ids in form 1-2-3 in sch_id
                json_resp = sch_list_resp(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_no, sch_id);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "08") == 0) {
                //reset rule
                //rest rules via modbus
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
                publish_json(json_resp);
                clear_rules();
            }
            else if(strcmp(ctl_type, "09") == 0) {
                //get existing asset frequency
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "10") == 0) {
                //change asset frequency
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                //assign ctlval to one of the timeperiod
                monitoring1_tp = 5000;
                ext_monitoring1_tp = 5000;
                sensor_tp = 5000;
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "11") == 0) {
                //change asset scan time
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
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

            json_resp = schedule_resp(vnd_ID, ctl_type, dev_ID, ast_ID, pst_ID, app_ID, ast_type, "1");
            publish_json(json_resp);
            add_schedule(sch_id, status, schTy, weekday, dwkdy, time_start, time_end);
            vTaskDelay(5000 / portTICK_PERIOD_MS);
            sch_flag = 1;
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

            json_resp = control_ack(dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1", msg_type);
            publish_json(json_resp);
            add_rule(rule_ID,val_H,val_L,ast_DH,act_H,ast_DL,act_L);
            rule_flag = 1;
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
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://ccsp.railsaver.gov.in:8883/SIR68326",
            .verification.certificate = (const char *)ca_cert_pem_start,
        },
        .credentials = {
            .client_id = "SIR68326",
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

void publish_data_to_cloud(void *pvParameters)
{
    for (;;)
    {
        struct tm timeinfo = getClock();
        // esp_dump_per_task_heap_info();
        printf("Time: %d:%d:%d\n", timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);

        bool fault_copy = false;
        // Check if fault_mutex is valid before using it
        xSemaphoreTake(fault_mutex, portMAX_DELAY);
        fault_copy = is_fault;
        xSemaphoreGive(fault_mutex);

        // if (fault_copy || (timeinfo.tm_sec % 10 == 0)) {
        if (is_fault || (timeinfo.tm_min % 1 == 0 && timeinfo.tm_sec <= 2 && last_sent_minute != timeinfo.tm_min))
        {
            uint64_t timestamp = mktime(&timeinfo) * 1000;
            printf("Timestamp: %lld\n", timestamp);
            telemetry_json(timestamp);
            last_sent_minute = timeinfo.tm_min;
            if (is_fault)
            {
                xSemaphoreTake(fault_mutex, portMAX_DELAY);
                is_fault = false;
                xSemaphoreGive(fault_mutex);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(500)); // Main loop runs every 100ms
    }
}
void telemetry_publish(char *data)
{

    int msg = esp_mqtt_client_publish(client, "v1/devices/me/telemetry", data, 0, 1, 0);
    if (msg == -1)
    {
        ESP_LOGE(TAG, "Failed to publish telemetry data");
    }
    else
    {
        ESP_LOGI(TAG, "Telemetry data published successfully");
    }
    free(data);
    data = NULL;
}

void attribute_publish(char *data)
{
    int msg = esp_mqtt_client_publish(client, "v1/devices/me/attributes", data, 0, 1, 0);
    if (msg == -1)
    {
        ESP_LOGE(TAG, "Failed to publish attribute data");
    }
    else
    {
        ESP_LOGI(TAG, "Attribute data published successfully");
    }
    free(data);
    data = NULL;
}


void monitoring1(void *pvParameter) {
    char *json_send;
    char *dev_ID = "0422500004";
    // char *astID[2] = {"0421500002","0421600002"};
    char* ast_ID = "0420400001";
    char *pst_ID = "0420100001";
    char* ast_type = "04";
    // char *app_ID = "1";
    // char *sch_type = "1";
    // char *status = "1";
    // char *atl_type = "1";
    // char *atl_val = "1";
    // char *rule_id = "1";
    // char *ast_IDA = "1";
    // int acVal = 100;
    // char *ruOut = "1";
    // char *act = "1";
    //int msg_id;
    while (1) {
        json_send = monitoring(dev_ID, ast_ID, pst_ID);
        publish_json(json_send);
        
        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(monitoring1_tp));
    }
}

void ext_monitoring1(void *pvParameter) {
    char *json_send;
    char *ast_ID = "1";
    char *dev_ID = "1";
    char *pst_ID = "1";
    char *app_ID = "1";
    char *ast_type = "1";
    char *sch_type = "1";
    char *status = "1";
    char *atl_type = "1";
    char *atl_val = "1";
    char *rule_id = "1";
    char *ast_IDA = "1";
    int acVal = 100;
    char *ruOut = "1";
    char *act = "1";
    // int msg_id;
    char* ty_values[2] = {"a","b"};
    char* val_values[2] = {"one", "two"};
    while (1) {
        json_send = ext_monitoring(dev_ID, ast_ID, pst_ID, ast_type, 2, ty_values, val_values);
        publish_json(json_send);
        
        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(ext_monitoring1_tp));
    }
}

void sensor(void *pvParameter)
{
    char *json_send;
    char *dev_ID = "0422500004";
    char *ast_ID = "0420500002";
    char *pst_ID = "0420200001";
    char *ast_type = "05";
    while (1)
    {
        json_send = sensor_values(dev_ID, ast_ID, pst_ID, ast_type);
        publish_json(json_send);

        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(sensor_tp));
    }
}

void alert_check(void *pvParameter) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500004";
    char *pst_ID = "0420100001";
    char *app_ID = "03";
    char *ast_type = "04";
    char *sch_type = "1";
    char *status = "1";
    char *atl_type = "08";
    char *atl_val = "5";
    char *rule_id = "1";
    char *ast_IDA = "1";
    int acVal = 100;
    char *ruOut = "1";
    char *act = "1";
    //int msg_id;

    while(1) {
        if(alert_flag == 1) {
            //take alert type and alert values via mobdus
            json_send = alert(ot_tmp, dev_ID, ast_ID, pst_ID, app_ID, ast_type, atl_type, atl_val);
            publish_json(json_send);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
    }
}


void sch_check(void *pvParameter)
{
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500004";
    char *pst_ID = "0420100001";
    char *app_ID = "04";
    char *ast_type = "04";
    char *sch_type = "1";
    char *sch_id = "1";
    char *status = "1";
    char *atl_type = "1";
    char *atl_val = "1";
    char *rule_id = "1";
    char *ast_IDA = "1";
    int acVal = 100;
    char *ruOut = "1";
    char *act = "1";
    // int msg_id;

    while (1)
    {
        for (size_t i = 0; i < sch_count; i++)
        {
            printf("Schedule %zu: %d\n", i, sch_arr[i].schID);
            struct tm raw_ts = getClock();
            // raw_ts.tm_year -= 1900; // Convert from year since 1900
            raw_ts.tm_hour -= 5; // Convert from UTC to IST
            raw_ts.tm_min -= 30; // Convert from UTC to IST
            uint64_t timestamp = mktime(&raw_ts);
            timestamp *= 1000; // Convert to milliseconds

            int w_day = raw_ts.tm_wday;

            if (sch_arr[i].sts == 1)
            {
                char *wkdy = sch_arr[i].wkdy;
                uint64_t tms = sch_arr[i].tmpS;
                uint64_t tme = sch_arr[i].tmpE;
                printf("tms: %lld\n", tms);
                printf("tme: %lld\n", tme);
                printf("timestamp: %lld\n", timestamp);
                printf("w_day: %c\n", wkdy[w_day]);
                printf("Schedule Type: %d\n", sch_arr[i].schTy);

                switch (sch_arr[i].schTy)
                {
                case 1:
                    printf("In case 1\n");
                    if (wkdy[w_day] == '0')
                    {
                        
                        printf("wkdy is off: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        continue;

                    }
                    else
                    {
                        printf("wkdy: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                    }
                    break;

                case 2:
                    if (wkdy[w_day] == '0')
                    { // Compare character, not string
                        printf("wkdy is off: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        continue;
                    }
                    else
                    {
                        printf("wkdy: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                    }
                    break;

                case 3:
                    if (wkdy[w_day] == '0')
                    { // Compare character, not string
                        printf("wkdy is off: %c\n", wkdy[w_day]);
                        printf("wkdy: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        continue;
                    }
                    else
                    {
                        printf("wkdy: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                    }
                    break;

                case 4:
                    if (wkdy[w_day] == '0')
                    { // Compare character, not string
                        printf("wkdy is off: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        continue;
                    }
                    else
                    {
                        printf("wkdy: %c\n", wkdy[w_day]);
                        // start operation
                        if (tms - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(29);
                            if (val == false)
                            {
                                esp_err_t res = master_write_coil(29, 1);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(29, 0);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(36);
                                        printf("Pump 1 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 1 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 1 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                        // stop operation
                        if (tme - timestamp <= 5000)
                        {
                            // run schedule via modbus
                            bool val = master_read_coil(30);
                            if (val == true)
                            {
                                esp_err_t res = master_write_coil(30, 0);
                                if (res == ESP_OK)
                                {
                                    vTaskDelay(2000 / portTICK_PERIOD_MS);
                                    esp_err_t res = master_write_coil(30, 1);
                                    if (res == ESP_OK)
                                    {
                                        val = master_read_coil(38);
                                        printf("Pump 2 value : %d\n", val);
                                    }
                                    else
                                    {
                                        printf("Pump 2 not On \n");
                                    }
                                }
                                else
                                {
                                    printf("Pump 2 start pluse not send\n");
                                }
                            }
                            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id, sch_type, status);
                            publish_json(json_send);
                        }
                    }
                    break;

                default:
                    printf("Invalid schedule type\n");
                    break;
                }
            }
            vTaskDelay(pdMS_TO_TICKS(10));
            // free(timestamp);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void rule_check(void *pvParameter) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500004";
    char *pst_ID = "0420100001";
    char *app_ID = "04";
    char *ast_type = "04";
    char *sch_type = "1";
    char *status = "1";
    char *atl_type = "1";
    char *atl_val = "1";
    char *rule_id = "1";
    char *ast_IDA = "1";
    int acVal = 100;
    char *ruOut = "1";
    char *act = "1";
    //int msg_id;


    while(1){
        for(size_t i = 0; i < rule_count; i++) {
            float run_val = 58;  // read the modbus register ...perticular register value
            if(run_val >= rule_arr[i].valH){
                //assign reg1 value to actH
                printf("run actH\n");
                json_send = rule_executed_resp(dev_ID, ast_ID, pst_ID, app_ID, ast_type, rule_id, ast_IDA, acVal, ruOut, act);
                publish_json(json_send);
            }
            else if(run_val <= rule_arr[i].valL){
                //assign reg2 value to actL
                printf("run actL\n");
                json_send = rule_executed_resp(dev_ID, ast_ID, pst_ID, app_ID, ast_type, rule_id, ast_IDA, acVal, ruOut, act);
                publish_json(json_send);
            }
            vTaskDelay(pdMS_TO_TICKS(10));
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }

}

void publish_json(char *json_resp) {
    ESP_LOGI(TAG, "Publishing JSON data: %s", json_resp);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnconn/SIR68326/CSE001/json", json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/SIR68326/CSE001/json", json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnaltack/SIR68326/CSE001/json", json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnbufmnt/SIR68326/CSE001/json", json_resp, 0, 1, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnbufaltack/SIR68326/CSE001/json", json_resp, 0, 1, 0);
}
