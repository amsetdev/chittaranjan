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

esp_mqtt_client_handle_t client; //= event->client;
extern const uint8_t client_cert_pem_start[] asm("_binary_client_crt_start");
extern const uint8_t client_cert_pem_end[] asm("_binary_client_crt_end");
extern const uint8_t private_key_pem_start[] asm("_binary_private_key_start");
extern const uint8_t private_key_pem_end[] asm("_binary_private_key_end");
extern const uint8_t ca_cert_pem_start[] asm("_binary_ca_crt_start");
extern const uint8_t ca_cert_pem_end[] asm("_binary_ca_crt_end");

// static const uint8_t mqtt_eclipseprojects_io_pem_start[] = R"EOF(
// -----BEGIN CERTIFICATE-----
// MIIDzDCCArSgAwIBAgIQF62g8y0BZ/JzFyuNkgI9LTANBgkqhkiG9w0BAQsFADAb
// MRkwFwYDVQQDDBBDUklTLU0yTS1DQS1TVUIxMB4XDTI1MDEyODA2MjgyN1oXDTMy
// MDEyNzA2MjgyN1owVTELMAkGA1UEBhMCSU4xFDASBgNVBAgMC01haGFyYXNodHJh
// MQ0wCwYDVQQHDARQdW5lMQ4wDAYDVQQKDAVBbXNldDERMA8GA1UEAwwIU0lSNjgy
// YjkwggEiMA0GCSqGSIb3DQEBAQUAA4IBDwAwggEKAoIBAQDl0S8zaApDBPIhuHbS
// MOO7DR/wffk9+dc6syh0cMfUYja5beQy8gfxQJkUd5Va40J3ZYEgR1ijd1hgRA3T
// pByRWu6S7HHUpHuyu1bS0xeV015kbNhyrTTyTysu10sFx1rOa/AgRQim47odZaT7
// +mrkPE0ksuCtjb069oK+3k0dgKAbxzs1wnKKuL1EclPdZSvCCC/kuR8zyfp8BIaH
// qcjkiYM9CeA61bLJgOX4TiCF/SsAhdnsqsS0YpyUa3DXYm/C26DFkHLSx9zeQnv8
// faWpf1owPMZg9JkqhD33o/odAgHihHCz/289YLWw8i6/7QoY3n6M8yXvlZ5X+kT+
// fY3jAgMBAAGjgdEwgc4wCQYDVR0TBAIwADAdBgNVHQ4EFgQU/Ewx+a+uMEStQBNC
// 8gOnActfqGwwTQYDVR0jBEYwRIAUjKztyVeguk3nOT70fG1+M4ox0W6hGqQYMBYx
// FDASBgNVBAMMC0NSSVMtTTJNLUNBghAGJcK/ysVT8CUdHJWieRr6MBMGA1UdJQQM
// MAoGCCsGAQUFBwMCMAsGA1UdDwQEAwIHgDAxBgNVHREEKjAohiZtcXR0czovL2Nj
// c3AucmFpbHNhdmVyLmdvdi5pbi9TSVI2ODJiOTANBgkqhkiG9w0BAQsFAAOCAQEA
// TCw7YQmy+85eHkbtP8wLxs6/AR3fvr743jCCSevMyhj+xxmlre0Kd2FtMvLw4zGv
// kJnksYuZu+WcAGGTMbEAL7JPwdALEXOFZyIziyu2BzmhZwEDEtjFCbejU85uzqc8
// LMY4ECPIwsuUgQservp0LiCMxEZH8SSIFwVOA03TrCng9ZVgQGA98dlz+vjUdaM5
// tA3omtU4zjt0OANMx9hzSWOjrEjx+5JZzArJetvoOYn12sWipAjjnXanLeb+LT9Y
// fe1JevEEjnlkM9YZivVhTqhd283fe/ZYVc4QSkNmSNP8+COFsJo4QycxNDhXb/Oj
// etrwr2qlW061IAkWmZRtcw==
// -----END CERTIFICATE-----
// )EOF";

// static const uint8_t client_key_pem[] = R"EOF(
// -----BEGIN PRIVATE KEY-----
// MIIEvAIBADANBgkqhkiG9w0BAQEFAASCBKYwggSiAgEAAoIBAQDl0S8zaApDBPIh
// uHbSMOO7DR/wffk9+dc6syh0cMfUYja5beQy8gfxQJkUd5Va40J3ZYEgR1ijd1hg
// RA3TpByRWu6S7HHUpHuyu1bS0xeV015kbNhyrTTyTysu10sFx1rOa/AgRQim47od
// ZaT7+mrkPE0ksuCtjb069oK+3k0dgKAbxzs1wnKKuL1EclPdZSvCCC/kuR8zyfp8
// BIaHqcjkiYM9CeA61bLJgOX4TiCF/SsAhdnsqsS0YpyUa3DXYm/C26DFkHLSx9ze
// Qnv8faWpf1owPMZg9JkqhD33o/odAgHihHCz/289YLWw8i6/7QoY3n6M8yXvlZ5X
// +kT+fY3jAgMBAAECggEAG3/WaA5Q/AgBeSt7fFdBSMafRcWtJ09YA7wgYR6FqtI9
// vh56KeZwMNwL9TkB9CgxcdwBgX1IC/dh6dL63JJMoNACsC3+yPUNoCtujjeYIONz
// 7gxgMgirxzrV7frxDTX3la+wwgvAp0eko5PgFA6476qPiI6m9914ATAyIOi0zYy2
// iqY2BgBmTrZycnB29aLKS4V4ziDP6/VPPk4+rjIrkuqCdtRP/0uTXqvqbfJ3Npa9
// 1K7KTKRdzpRH5UwWyHN2RgGSaq7O8m9f7aAzJbxqAoSAbW8mbqpWEXb5rRDCagF0
// 839Tq1/WO/YUUvh53FZ9SKSJgwcIjY4PaA7a5xxN4QKBgQD43KzoaQvaoWWAqJ4d
// koQnH7po0+eOwYNDLTsvA0UFUImbYzHY0XX3i0ftnjC3iLKzBR3poHW9KpNtkOOb
// QYBqW7nCl2PBNY7lkH+USgDtFRvv8HyOSxZLIVIy+CyfK21YmKjx4K7kTfsmdm9o
// 9iwZFN7Lr6uK6snHfRyatYhaGwKBgQDsaKrq6sxCaUSS9S4zWedaer76l5ar6Hmq
// +wlshqamCCWZEXH0XCJWbZSqd1XY/eFGDe2N3BVZchs6+bzYxFxqSt3z+o5QStEU
// IQisnMKWy2khMTSBBRBbn2R5d2OGNKMf0rHu55IKc7ptLbAfJI9VdYsFeEJUrso9
// rpdRKn5X2QKBgH1op3HPTfv1DXOShWudpB8bLBMbhjs4ZW964bJFUYjmFxJJIJuE
// opAGjk6+QwqaRoNUdsh+5hZX2EeElk5s6cuvQaNAKzL4THR/JuuRh3nyA0wcwofq
// auedeRDaY5IqjkXxWGHbugavDXtKf8ZDF+Hj1IqMkkPFIb333GxSQs41AoGAIPEE
// v+8vvyFD+OZJJcalQipQakKtMA8YxQZt7b1lg0UnWAjiRBaCgmCKkqZGRBI8TbKr
// I1VDdE8+FB2wftP9vKHqA5EqO23xbEieGM9PHgwB/ioJEuFNwjaXnYVRTOYQxOJr
// AMsrwmEV3Ri8rdo+Tr4uPPjg5UPl0mp9k0XEjSECgYAHLLx6S/R1spo1T7LoBSh3
// nC3TmD3nIpwwRPubGTgivL+oMvCo7yoP3nKe6Gz7OuPJpRJygv6abqNrJ46oGVLY
// nucnMaCtts2siheGMdHhtjc/5nidrKqpwwi7Y6DtGNqno/m4Ci2VS2PbTHAVvU6Q
// 1r0GX9OPb/NVnXMJmqJd3g==
// -----END PRIVATE KEY-----
// )EOF";

// static const uint8_t ca_cert[] = R"EOF(
// -----BEGIN CERTIFICATE-----
// MIIDSzCCAjOgAwIBAgIULn+wwPN+1Nhfgm6NARMNI3oAQ4YwDQYJKoZIhvcNAQEL
// BQAwFjEUMBIGA1UEAwwLQ1JJUy1NMk0tQ0EwHhcNMjMwOTE1MDcxNjIyWhcNMzMw
// OTEyMDcxNjIyWjAWMRQwEgYDVQQDDAtDUklTLU0yTS1DQTCCASIwDQYJKoZIhvcN
// AQEBBQADggEPADCCAQoCggEBAOll3oZWj6wGVA0lXgWvWxrUp4fCtH1hcVCwTaj8
// nEf4GZ8xdck7u3fCucY9jY5esBMPDieSu5R+3YRrTxKMnF+kEooQTSosqKiEkaJB
// FW3FlU/cb6NFsTssDgf2e9JopJ6ZTMgiGim2mpnQK6sap2XNA2KQtX5rKX5FjFZD
// bN2CoggVlDSpGTJayte83o7H33Fbgb6jKDEkdWniZpPQ+nzNW9tW1E21eOAMAy04
// K9V5o6AjiTmctV79N9CQYar2/s1vCVYq911qSU1Bg7HAQnF6UP6VymO8qfkeBJ70
// GFxvfBRm7pu3FqG7NfE3M6l6OX1DIfqTTM9MQKGwMADMrCsCAwEAAaOBkDCBjTAd
// BgNVHQ4EFgQUBiJZn6URd9wVILAZ5nGf/VgsoYIwUQYDVR0jBEowSIAUBiJZn6UR
// d9wVILAZ5nGf/VgsoYKhGqQYMBYxFDASBgNVBAMMC0NSSVMtTTJNLUNBghQuf7DA
// 837U2F+Cbo0BEw0jegBDhjAMBgNVHRMEBTADAQH/MAsGA1UdDwQEAwIBBjANBgkq
// hkiG9w0BAQsFAAOCAQEADaVc6Ic20gg+GhyN+tzAWYZZXRUGb8dLi7reXfD1b4Co
// A8dTxCwkAIcDtPH6WU1WQM3yJp2yJUujjjoD+D22uvwYMaaaKJDSKoO6Vjx1YBmS
// RyjpN8Ms9vmps8SZmoWgH2aGAuqp+OLAcD3sGrrrgApBlOSJYCf2cNX/qnaE2DIO
// 8WBjmDTig0EwmH1ZJOkJLfXuydPgfxRhmgSayP0cXQvn4lzBD65WcyEcor6ix5BD
// PNuavWdlu2Cc/4nGSHbiVWY9tQ5XmCllHL1eCPbVYVnvz4oC2xw8A8I7mAbRA8Nn
// vCUM/SOVQjHOPqrkkemuZgRsKzq689itqTitfPK8kA==
// -----END CERTIFICATE-----
// -----BEGIN CERTIFICATE-----
// MIIDTDCCAjSgAwIBAgIQBiXCv8rFU/AlHRyVonka+jANBgkqhkiG9w0BAQsFADAW
// MRQwEgYDVQQDDAtDUklTLU0yTS1DQTAeFw0yNDEwMjgwOTU2MjlaFw0zOTEwMjUw
// OTU2MjlaMBsxGTAXBgNVBAMMEENSSVMtTTJNLUNBLVNVQjEwggEiMA0GCSqGSIb3
// DQEBAQUAA4IBDwAwggEKAoIBAQCVy2+ZFL2pmIVythTm2wWOGCbmVTrl5CEhBQL+
// XLDV/tH4BufXN+hTRZ3qitYGSE1s7J61qEc9Z5W8tsAiIOLtFpga/mhNhWNINdHL
// l7Niuna8+e6USipqaoo55/cp2yoP/Zh00bZHPpR922hCYRyDvfujEELZRoa6nl68
// YhBhBByEt7fx1PUxgT0ZXcFq2vlhVpWKmj7GmUs0Hxvzte6VXlrLQLXqJRThWt2i
// +NOS5ga/vzm0v5IZhb8D86kLyzqDHy5jxOI+lcV2FkCAV6fnK2SSXpV6inQsuiHr
// no9qVBpeUpfrph1eY3p0pPK90X7qMxxl7rIMzDRMcIhD6PnBAgMBAAGjgZAwgY0w
// DAYDVR0TBAUwAwEB/zAdBgNVHQ4EFgQUjKztyVeguk3nOT70fG1+M4ox0W4wUQYD
// VR0jBEowSIAUNjHkGSlRmUcIvF0lxytugKUMUq2hGqQYMBYxFDASBgNVBAMMC0NS
// SVMtTTJNLUNBghQaEBoTK4fIMXZqvvemUCM60ErKrzALBgNVHQ8EBAMCAQYwDQYJ
// KoZIhvcNAQELBQADggEBAAAVFGFnGIHs/NaJlFCEASZpOLHsa+SF9P9lSk+dvUg+
// /WoHW2W+ULBJEUetfzILknjqd734Cq/mP/tHnZmpPALosh5xtLO8IrwFjgHBC5R6
// WoTZtDBF+/CfxYKL/47tUe7o+qM0Zot/Qzs4JMgEsd2ke1jkXopO7KdD6UnZG0hc
// oEGWOiEt0CCqckPPf1i3zcc4Tg8HeEoPd7KpCzdagWTvHT+/StoPuOjUOyjPoE1m
// UnvzW0h0ZdI619XmAvY7Yb+XpTdrwLmvOV2SQLaTq9nZXy91PnNokQj0jJI6mexI
// jwfOcEZjCJ8W8LKmaZUNBUYRZv991Y0QQ/5rg5QHil4=
// -----END CERTIFICATE-----
// -----BEGIN CERTIFICATE-----
// MIIDSzCCAjOgAwIBAgIUGhAaEyuHyDF2ar73plAjOtBKyq8wDQYJKoZIhvcNAQEL
// BQAwFjEUMBIGA1UEAwwLQ1JJUy1NMk0tQ0EwHhcNMjQxMDI4MDUyNjUzWhcNNDkx
// MDIyMDUyNjUzWjAWMRQwEgYDVQQDDAtDUklTLU0yTS1DQTCCASIwDQYJKoZIhvcN
// AQEBBQADggEPADCCAQoCggEBAMcnheRcvicHMgu5oNIqlV409qqC+xlZHsnoMbCc
// E9MTHlfuIEvT68cR9A7Xc6gabOlbuVPiN7Kj+nWqVLUyFeqXK+O0p78JF4oagT7l
// yIsGTJzmov5fx6HIO8e/fKO8eM62AVrLXQIOMsvETbAJl5MTinHQY9bOyJXrN049
// tx0K6KA1uNXAGoQT6fl1ZHmrFUqiASz72Wn/sqOPz4QdorYoFVzMuB+IbU1IA74b
// Ip16gEBBz9AI1+yxxXdVTnECxcup2Zhb1tjNgauPnDd/+rrcJTtNAknIZBHcB2J1
// RBe4mtcTCZhepMazr9xAnsEH9v21VkcTSfbTadH5M48jQRECAwEAAaOBkDCBjTAd
// BgNVHQ4EFgQUNjHkGSlRmUcIvF0lxytugKUMUq0wUQYDVR0jBEowSIAUNjHkGSlR
// mUcIvF0lxytugKUMUq2hGqQYMBYxFDASBgNVBAMMC0NSSVMtTTJNLUNBghQaEBoT
// K4fIMXZqvvemUCM60ErKrzAMBgNVHRMEBTADAQH/MAsGA1UdDwQEAwIBBjANBgkq
// hkiG9w0BAQsFAAOCAQEAZRYk5Kwm3BNB3iFxiEK8d+O50M2LO0gbOZ99E4Ays3Xk
// y22mkUVNcbd8qgw3adzS38JZZ1f9Ahl4NjbcWeupgjkIND4QgfQaWR5WsQln/1A2
// 40+V5cdNjVRgnYDDqu2A2xg/NlgF3bxRmNH0RYs5d/8r40p6bNUwmw2HZWCHuZ1E
// 1GHMqIFXBlp3WbG7u63QP1nuI/aTyJ/cO+czCo9TQyoWEpfh01IL2fBsYVOFwBtZ
// EeT+5WFG8kcpgugIiRrTtgbUnSuEAnY+cd0TXtNhejssFN7BWgKmhATYKs6zxz6C
// b4pAjqg9q21H7Zlscd1pEyGKA83hnw353ZZCwctZzA==
// -----END CERTIFICATE-----
// )EOF";

void publish_json (char *json_resp);

char* cnt_name[7] = {"DEVTMCNT", "MNTCNT", "ALTCNT", "ACKCNT", "MNTBUFCNT", "ALTBUFCNT", "ACKBUFCNT"};
char* sub_name[7] = {"DEVTMSUB", "MNTSUB", "ALTSUB", "ACKSUB", "MNTBUFSUB", "ALTBUFSUB", "ACKBUFSUB"};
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
bool sch_flag = 1;
bool rule_flag = 1;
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
cJSON *ruleID, *valH, *valL, *astDH, *actH, *astDL, *actL, *sts;

char *dev_ID, *pst_ID, *ast_ID, *app_ID, *msg_type, *tmstp;
char *label, *ctl_type, *ser_time, *ctl_Val, *ast_type, *cmd_ID;
//schedule
char *weekday, *time_start, *time_end;
char *sch_id = "1-2-3";
char *sch_no = "3";
//rule
char *status, *rule_ID, *val_H, *val_L, *ast_DH, *act_H, *ast_DL, *act_L;

char *json_resp;

char *ot_tmp = "26102022075135";

// static void send_binary(esp_mqtt_client_handle_t client) {
//     esp_partition_mmap_handle_t out_handle;
//     const void *binary_address;
//     const esp_partition_t *partition = esp_ota_get_running_partition();
//     esp_partition_mmap(partition, 0, partition->size, ESP_PARTITION_MMAP_DATA, &binary_address, &out_handle);
//     int binary_size = MIN(CONFIG_BROKER_BIN_SIZE_TO_SEND, partition->size);
//     int msg_id = esp_mqtt_client_publish(client, "/topic/binary", binary_address, binary_size, 0, 0);
//     ESP_LOGI(TAG, "binary sent with msg_id=%d", msg_id);
// }

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data) {
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;
    
    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        // msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/resp/0422500003/CSE001/json", 0);
        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/resp/CSE001/0422500003/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/resp/SIR682b9/CSE001/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/CSE001/SIR682b9/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irn/conn/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irn/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irn/alt/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irn/ack/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irnbuf/mnt/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irnbuf/alt/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "/oneM2M/req/irnbuf/ack/json", 0);
        ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
        // ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        // msg_id = esp_mqtt_client_subscribe(client, "/test", 0);
        // ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);

        if(cs_flag == 0) {
            for(int i = 0; i < 7; i++) {
                cnt_json = create_cnt(cnt_name[i]);
                if (cnt_json == NULL) {
                    ESP_LOGE(TAG, "Failed to create JSON string");
                    return;
                }
                ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
                publish_json(cnt_json);
                // msg_id = esp_mqtt_client_publish(client, "/json", cnt_json, 0, 0, 0);
                // ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
            }

            //publish_json(create_devcnt_sub);
            // cnt_json = create_devcnt_sub();
            // msg_id = esp_mqtt_client_publish(client, "/json", cnt_json, 0, 0, 0);

            for(int i = 0; i < 7; i++) {
                cnt_json = create_cnt_sub(sub_name[i], nu[i]);
                if (cnt_json == NULL) {
                    ESP_LOGE(TAG, "Failed to create JSON string");
                    return;
                }
                ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
                publish_json(cnt_json);
                // msg_id = esp_mqtt_client_publish(client, "/json", cnt_json, 0, 0, 0);
                // ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
            }

            cs_flag = 1;
        }

        cnt_json = connect_timesync_payload(dev_ID);
        publish_json(cnt_json);
        // msg_id = esp_mqtt_client_publish(client, "/json", cnt_json, 0, 0, 0);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        break;

    case MQTT_EVENT_SUBSCRIBED:
        // ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
        // msg_id = esp_mqtt_client_publish(client, "/topic/qos0", "data", 0, 0, 0);
        // ESP_LOGI(TAG, "sent publish successful, msg_id=%d", msg_id);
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

        // Parse JSON data
        cJSON *root = cJSON_ParseWithLength(event->data, event->data_len);
        if (root == NULL) {
            ESP_LOGE(TAG, "Error before: [%s]\n", cJSON_GetErrorPtr());
            return;
        }

        cJSON *pc = cJSON_GetObjectItem(root, "pc");
        cJSON *m2m_cin = cJSON_GetObjectItem(pc, "m2m:cin");
        cJSON *lbl = cJSON_GetObjectItem(m2m_cin, "lbl");
        label = cJSON_GetArrayItem(lbl, 0)->valuestring;
        ESP_LOGI(TAG, "label1: %s\n", label);

        if(strcmp(label, "TMSYNCNT") == 0) {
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
            ESP_LOGI(TAG, "label: %s\n", label); //testing
            con =  cJSON_GetObjectItem(m2m_cin, "con");
            cmdID = cJSON_GetObjectItem(con, "cmdID");
            cmd_ID = cmdID->valuestring;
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
            //timestamp
            if(strcmp(ctl_type, "01") == 0) {
                //relay control 
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                ast_ID = astID->valuestring;
                ctl_Val = ctlVal->valuestring;
                //send modbus command
                json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "02") == 0) {
                //sensor calibration command via modbus
                min = cJSON_GetObjectItem(con, "min");
                max = cJSON_GetObjectItem(con, "max");
                unt = cJSON_GetObjectItem(con, "unt");
            }
            else if(strcmp(ctl_type, "05") == 0) {
                //reset schedule via modbus
                //send reset modbus command
                json_resp = sch_reset_resp(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ast_type, "1");
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "06") == 0) {
                //get existing schedule list
                //retrieve number of schedules and schedule Ids via modbus, store in variables sch_no, sch_id
                //concat all ids in form 1-2-3 in sch_id
                json_resp = sch_list_resp(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ast_type, sch_no, sch_id);
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "08") == 0) {
                //reset rule
                //rest rules via modbus
                json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "09") == 0) {
                //get existing asset frequency
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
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
                json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
                publish_json(json_resp);
            }
            else if(strcmp(ctl_type, "11") == 0) {
                //change asset scan time
                ttl = cJSON_GetObjectItem(con, "ttl");
                ctlVal = cJSON_GetObjectItem(con, "ctlVal");
                json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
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
            //set schedule via modbus
            json_resp = schedule_resp(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ast_type, "1");
            publish_json(json_resp);
        }

        else if(strcmp(label, "RULECNT") == 0) {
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
            astDH = cJSON_GetObjectItem(con, "astDH");
            ast_DH = astDH->valuestring;
            actH = cJSON_GetObjectItem(con, "actH");
            act_H = actH->valuestring;
            astDL = cJSON_GetObjectItem(con, "astDL");
            ast_DL = astDL->valuestring;
            actL = cJSON_GetObjectItem(con, "actL");
            act_L = actL->valuestring;
            //send rule via modbus
            json_resp = control_ack(ot_tmp, cmd_ID, dev_ID, ast_ID, pst_ID, app_ID, ctl_type, ast_type, "1");
            publish_json(json_resp);
        }
        cJSON_Delete(root);

        // json_len = event->data_len;
        // rec_json = event->data;
        // //ESP_LOGE(TAG, "recd_data: %s\n", event->data);
        // if (strncmp(event->data, "send binary please", event->data_len) == 0) {
        //     ESP_LOGI(TAG, "Sending the binary");
        //     send_binary(client);
        // }
        // process_json(event->data);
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
            .client_id = "SIR682b9",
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
    while (1) {
        json_send = monitoring(dev_ID, ast_ID, pst_ID);
        esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        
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
        esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        
        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(ext_monitoring1_tp));
    }
}

void sensor(void *pvParameter) {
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
    //int msg_id;
    char* ty_values[2] = {"p","q"};
    float val_values[2] = {1.5, 12.6};
    while (1) {
        json_send = sensor_values(dev_ID, ast_ID, pst_ID, ast_type, 2, ty_values, val_values);
        esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        
        // Delay for the next occurrence
        vTaskDelay(pdMS_TO_TICKS(sensor_tp));
    }
}

void alert_check(void *pvParameter) {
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
    //int msg_id;

    while(1) {
        if(alert_flag == 1) {
            //take alert type and alert values via mobdus
            json_send = alert(ot_tmp, dev_ID, ast_ID, pst_ID, app_ID, ast_type, atl_type, atl_val);
            esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
    }
}

void sch_check(void *pvParameter) {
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
    //int msg_id;

    while(1) {
        if(sch_flag == 1) {
            //read schedule done or not via modbus
            json_send = schedule_done(ot_tmp, dev_ID, ast_ID, pst_ID, app_ID, ast_type, atl_type, atl_val);
            esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
    }
}

void rule_check(void *pvParameter) {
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
    //int msg_id;

    while(1) {
        if(rule_flag == 1) {
            //read rule done or not via modbus
            json_send = rule_executed_resp(ot_tmp, dev_ID, ast_ID, pst_ID, app_ID, ast_type, rule_id, ast_IDA, acVal, ruOut, act);
            esp_mqtt_client_publish(client, "/json", json_send, 0, 0, 0);
        }

        vTaskDelay(pdMS_TO_TICKS(check_tp));
    }
}

void publish_json(char *json_resp) {
    esp_mqtt_client_publish(client, "/oneM2M/req/irnconn/SIR682b9/CSE001/json", json_resp, 0, 0, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/SIR682b9/CSE001/json", json_resp, 0, 0, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnaltack/SIR682b9/CSE001/json", json_resp, 0, 0, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnbufmnt/SIR682b9/CSE001/json", json_resp, 0, 0, 0);
    esp_mqtt_client_publish(client, "/oneM2M/req/irnbufaltack/SIR682b9/CSE001/json", json_resp, 0, 0, 0);
}
