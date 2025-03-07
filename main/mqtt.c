#include <stdio.h>
#include <sys/param.h>
#include <string.h>
#include "mqtt.h"
#include "json.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_ota_ops.h"
#include "cJSON.h"
#include "modbus.h"

static const char *TAG = "mqtt";
#define MQTT_BUFFER_SIZE 4096  // Adjust as needed

static char mqtt_buffer[MQTT_BUFFER_SIZE]; // Buffer to hold MQTT data
static int mqtt_len = 0; // Track received data length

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
// char* irId[7] = {"R13907","R13911","R13912","R13917","R13919","R13921","R13922"};
char* irId[7] = {"R15201","R15204","R15206","R15207","R15210","R15212","R15216"};
// struct sensor_val = {
//     char *devID = "0422500004";
//     char *astID[2] = {"0420500001","0420500002"};
//     char *pstID = "0420300001";
//     char* ast_type = "05";

// }
    
    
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
uint32_t check_tp = 30000;
uint32_t json_len;

cJSON *devID, *astID, *pstID, *vndID, *appID, *dgt, *msgTy;
cJSON *con, *serTm, *ctlTy, *astTy, *ttl, *ctlVal, *min, *max, *unt, *cmdID;
//schedule
cJSON *schID, *wkdy, *tmpS, *tmpE;
//rule
cJSON *ruleID, *valH, *valL, *astIDH, *actH, *astDL, *actL, *sts;

char *dev_ID, *pst_ID, *ast_ID, *app_ID, *msg_type, *tmstp , vnd_ID;
char *label, *ctl_type, *ser_time, *ctl_Val, *ast_type, *cmd_ID;
//schedule
char *weekday, *time_start, *time_end;
char *sch_id = "1-2-3";
char *sch_no = "3";
//rule
char *status, *rule_ID, *val_H, *val_L, *ast_DH, *act_H, *ast_DL, *act_L;

char *json_resp;

char *ot_tmp = "26102022075135";



static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/resp/SIR68326/CSE001/json", 1);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/CSE001/SIR68326/json", 1);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        
        // if(cs_flag == 0) {
            // for(int i = 0; i < 7; i++) {
            //     printf("cnt_name: %s , %d\n", cnt_name[i],i);
            //     cnt_json = create_cnt(cnt_name[i],i);
            //     if (cnt_json == NULL) {
            //         ESP_LOGE(TAG, "Failed to create JSON string");
            //         return;
            //     }
            //     ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
            //     publish_json(cnt_json);
            // }

            // publish_json(create_devcnt_sub);
            // cnt_json = create_devcnt_sub();
            // msg_id = esp_mqtt_client_publish(client, "/json", cnt_json, 0, 0, 0);

            
            // for(int i = 0; i < 7; i++) {
            //     printf("sub_name: %s , %d\n", sub_name[i],i);
            //     cnt_json = create_cnt_sub(sub_name[i],nu[i], irId[i],i);
            //     if (cnt_json == NULL) {
            //         ESP_LOGE(TAG, "Failed to create JSON string");
            //         return;
            //     }
            //     ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
            //     publish_json(cnt_json);
            // }

            // cs_flag = 1;
        // }
        cnt_json = connect_timesync_payload(dev_ID);
        publish_json(cnt_json);
        
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        break;

    case MQTT_EVENT_SUBSCRIBED:
        ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        msg_id = esp_mqtt_client_publish(client, "/topic/qos0", "data", 0, 0, 0);
        ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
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

        // Clean up
        // cJSON_Delete(root);



        // cJSON *root = cJSON_ParseWithLength(event->data, event->data_len);
 
        // if (root == NULL) {
        //     ESP_LOGE(TAG, "Error before: [%s]\n", cJSON_GetErrorPtr());
        //     return;
        // }  
            // Check if "rsc" exists in the JSON
        // cJSON *rsc = cJSON_GetObjectItem(root, "rsc");

        // if (rsc && cJSON_IsNumber(rsc)) {
        //     printf("Received rsc: %d\n", rsc->valueint);

        //     if (rsc->valueint >= 4000 && rsc->valueint < 7000) {
        //         printf("Invalid response with rsc: %d\n", rsc->valueint);
        //         break;
        //         // Handle duplicate resource error (e.g., skip creation, update instead)
        //     } else {
        //         printf("Valid response with rsc: %d\n", rsc->valueint);
        //         break;
        //     }
        // } 
        // cJSON *pc = cJSON_GetObjectItem(root, "pc");
        // cJSON *m2m_sgn = cJSON_GetObjectItem(pc, "m2m:sgn");
        // cJSON *nev = cJSON_GetObjectItem(m2m_sgn, "nev");
        // cJSON *rep = cJSON_GetObjectItem(nev, "rep");
        // cJSON *m2m_cin = cJSON_GetObjectItem(rep, "m2m:cin");
        // cJSON *lbl = cJSON_GetObjectItem(m2m_cin, "lbl");
        // ESP_LOGI(TAG, "label1: %s\n", label);
        // label = cJSON_GetArrayItem(lbl, 0)->valuestring;
        // printf("test3");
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
                // json_resp = control_ack(ot_tmp, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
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
            //set schedule via modbus
            json_resp = schedule_resp(vnd_ID, ctl_type, dev_ID, ast_ID, pst_ID, app_ID, ast_type, "1");
            publish_json(json_resp);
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
            val_H = valH->valuestring;
            valL = cJSON_GetObjectItem(con, "valL");
            val_L = valL->valuestring;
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
            .address.uri = "mqtts://ccsp.railsaver.gov.in:8883",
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

void monitoring1(void *pvParameter) {
    char *json_send;
    char *dev_ID = "0422500004";
    // char *astID[2] = {"0420500001","0420500002"};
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

void sensor(void *pvParameter) {
    char *json_send;
    char *dev_ID = "0422500004";
    // char *astID[2] = {"0420500001","0420500002"};
    char* ast_ID = "0420500002";
    char *pst_ID = "0420200001";
    char* ast_type = "05";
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
    char* ty_values[2] = {"p","q"};
    float val_values[2] = {2.3, 7.6};
    while (1) {
        json_send = sensor_values(dev_ID, ast_ID, pst_ID, ast_type, 2, ty_values, val_values);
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

void sch_check(void *pvParameter) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500004";
    char *pst_ID = "0420100001";
    char *app_ID = "03";
    char *ast_type = "04";
    char *sch_type = "1";
    char* sch_id = "1";
    char *status = "1";
    char *atl_type = "1";
    char *atl_val = "1";
    char *rule_id = "1";
    char *ast_IDA = "1";
    int acVal = 100;
    char *ruOut = "1";
    char *act = "1";
    //int msg_id;

    while(1) {
        if(sch_flag == 1) {
            //read schedule done or not via modbus
            json_send = schedule_done(dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_id,sch_type,status);
            publish_json(json_send);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
    }
}

void rule_check(void *pvParameter) {
    char *json_send;
    char *ast_ID = "0420400001";
    char *dev_ID = "0422500004";
    char *pst_ID = "0420100001";
    char *app_ID = "03";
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

    while(1) {
        if(rule_flag == 1) {
            //read rule done or not via modbus
            json_send = rule_executed_resp(dev_ID, ast_ID, pst_ID, app_ID, ast_type, rule_id, ast_IDA, acVal, ruOut, act);
            publish_json(json_send);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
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
