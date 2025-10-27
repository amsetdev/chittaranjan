#include <stdio.h>
#include <sys/param.h>
#include <string.h>

#include "mqtt.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"
#include "esp_ota_ops.h"
#include "uart.h"

static const char *TAG = "mqtt";

esp_mqtt_client_handle_t client; //= event->client;

// Topic configuration structure
typedef struct {
    const char* topic_name;
    uint8_t slave_id;
} topic_config_t;

// Topic configuration array - easy to add/remove topics
static const topic_config_t topic_configs[] = {
    {"topic/1/1", 1},
    {"topic/1/2", 2},
    {"topic/1/3", 3},
    {"topic/1/4", 4},
    {"topic/1/5", 5}
};

static const uint8_t NUM_TOPICS = sizeof(topic_configs) / sizeof(topic_configs[0]);

static void handle_mqtt_connected(void);
static void handle_mqtt_disconnected(void);
static void handle_mqtt_subscribed(esp_mqtt_event_handle_t event);
static void handle_mqtt_error(esp_mqtt_event_handle_t event);
static void handle_mqtt_data(esp_mqtt_event_handle_t event);


static const uint8_t mqtt_eclipseprojects_io_pem_start[] = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6U
A5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+sW
T8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qyH
B5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+UC
B5iPNgiV5+I3lg02dZ77DnKxHZu8A/lJBdiB3QW0KtZB6awBdpUKD9jf1b0SHzUv
KBds0pjBqAlkd25HN7rOrFleaJ1/ctaJxQZBKT5ZPt0m9STJEadao0xAH0ahmbWn
OlFuhjuefXKnEgV4We0+UXgVCwOPjdAvBbI+e0ocS3MFEvzG6uBQE3xDk3SzynTn
jh8BCNAw1FtxNrQHusEwMFxIt4I7mKZ9YIqioymCzLq9gwQbooMDQaHWBfEbwrbw
qHyGO0aoSCqI3Haadr8faqU9GY/rOPNk3sgrDQoo//fb4hVC1CLQJ13hef4Y53CI
rU7m2Ys6xt0nUW7/vGT1M0NPAgMBAAGjQjBAMA4GA1UdDwEB/wQEAwIBBjAPBgNV
HRMBAf8EBTADAQH/MB0GA1UdDgQWBBR5tFnme7bl5AFzgAiIyBpY9umbbjANBgkq
hkiG9w0BAQsFAAOCAgEAVR9YqbyyqFDQDLHYGmkgJykIrGF1XIpu+ILlaS/V9lZL
ubhzEFnTIZd+50xx+7LSYK05qAvqFyFWhfFQDlnrzuBZ6brJFe+GnY+EgPbk6ZGQ
3BebYhtF8GaV0nxvwuo77x/Py9auJ/GpsMiu/X1+mvoiBOv/2X/qkSsisRcOj/KK
NFtY2PwByVS5uCbMiogziUwthDyC3+6WVwW6LLv3xLfHTjuCvjHIInNzktHCgKQ5
ORAzI4JMPJ+GslWYHb4phowim57iaztXOoJwTdwJx4nLCgdNbOhdjsnvzqvHu7Ur
TkXWStAmzOVyyghqpZXjFaH3pO3JLF+l+/+sKAIuvtd7u+Nxe5AW0wdeRlN8NwdC
jNPElpzVmbUq4JUagEiuTDkHzsxHpFKVK7q4+63SM1N95R1NbdWhscdCb+ZAJzVc
oyi3B43njTOQ5yOf+1CceWxG1bQVs5ZufpsMljq4Ui0/1lvh+wjChP4kqKOJ2qxq
4RgqsahDYVvTH9w7jXbyLeiNdd8XM2w9U/t7y0Ff/9yi0GE44Za4rF2LN9d11TPA
mRGunUHBcnWEvgJBQl9nJEiU0Zsnvgc/ubhPgXRR4Xq37Z0j4r7g1SgEEzwxA57d
emyPxgcYxn/eR44/KJ4EBs+lVDR3veyJm+kXQ99b21/+jh5Xos1AnX5iItreGCc=
-----END CERTIFICATE-----
)EOF";


static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    ESP_LOGD(TAG, "Event dispatched from event loop base=%s, event_id=%" PRIi32, base, event_id);
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id)
    {
        case MQTT_EVENT_CONNECTED:
            handle_mqtt_connected();
            break;
        case MQTT_EVENT_DISCONNECTED:
            handle_mqtt_disconnected();
            break;
        case MQTT_EVENT_SUBSCRIBED:
            handle_mqtt_subscribed(event);
            break;
        case MQTT_EVENT_UNSUBSCRIBED:
            ESP_LOGI(TAG, "MQTT_EVENT_UNSUBSCRIBED, msg_id=%d", event->msg_id);
            break;
        case MQTT_EVENT_PUBLISHED:
            ESP_LOGI(TAG, "MQTT_EVENT_PUBLISHED, msg_id=%d", event->msg_id);
            break;
        case MQTT_EVENT_DATA:
            handle_mqtt_data(event);
            break;
        case MQTT_EVENT_ERROR:
            handle_mqtt_error(event);
            break;
        default:
            ESP_LOGI(TAG, "Other event id:%d", event->event_id);
            break;
    }
}


// Generic topic handler - handles all topics with same logic
static void handle_generic_topic(esp_mqtt_event_handle_t event, uint8_t slave_id)
{
    printf("Data received from slave %d.\r\n", slave_id);
    const char *data = (const char *)event->data;
    uint8_t data_len = event->data_len;

    if(data_len <= 0){
        ESP_LOGE(TAG, "Received empty data from slave %d", slave_id);
        return;
    }

    // Print modbus frame in Hex format
    for(uint8_t i = 0; i < data_len; i++) {
        printf("%02X ", (uint8_t)data[i]);
    }
    printf("\r\n");

    send_uart((char *)data, data_len);
}



// Topic matcher - finds matching topic configuration
static int find_topic_config(const char* topic, int topic_len)
{
    for(uint8_t i = 0; i < NUM_TOPICS; i++) {
        if(topic_len == strlen(topic_configs[i].topic_name) && 
           strncmp(topic, topic_configs[i].topic_name, topic_len) == 0) {
            return i;
        }
    }
    return -1; // Not found
}

// Connection handler
static void handle_mqtt_connected(void)
{
    ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
    uint16_t msg_id;
    msg_id = esp_mqtt_client_subscribe(client, "topic/1/+", 1);
    ESP_LOGI(TAG, "sent subscribe successful, msg_id=%d", msg_id);
}

// Disconnection handler
static void handle_mqtt_disconnected(void)
{
    ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
}

// Subscription handler
static void handle_mqtt_subscribed(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_SUBSCRIBED, msg_id=%d", event->msg_id);
}

// Main data handler - now much cleaner and scalable
static void handle_mqtt_data(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_DATA");
    printf("TOPIC=%.*s\r\n", event->topic_len, event->topic);
    printf("DATA=%.*s\r\n", event->data_len, event->data);
    
    int topic_index = find_topic_config(event->topic, event->topic_len);
    
    if(topic_index >= 0) {
        handle_generic_topic(event, topic_configs[topic_index].slave_id);
    } else {
        printf("%.*s\r\n", event->topic_len, event->topic);
        printf("Data received from unknown topic.\r\n");
    }
}

// Error handler
static void handle_mqtt_error(esp_mqtt_event_handle_t event)
{
    ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
    
    if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT) {
        ESP_LOGI(TAG, "Last error code reported from esp-tls: 0x%x", 
                event->error_handle->esp_tls_last_esp_err);
        ESP_LOGI(TAG, "Last tls stack error number: 0x%x", 
                event->error_handle->esp_tls_stack_err);
        ESP_LOGI(TAG, "Last captured errno: %d (%s)", 
                event->error_handle->esp_transport_sock_errno,
                strerror(event->error_handle->esp_transport_sock_errno));
    }
    else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED) {
        ESP_LOGI(TAG, "Connection refused error: 0x%x", 
                event->error_handle->connect_return_code);
    }
    else {
        ESP_LOGW(TAG, "Unknown error type: 0x%x", event->error_handle->error_type);
    }
}

void mqtt_app_start(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://3c333a7049c6462bafb84074d95530fe.s1.eu.hivemq.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start
        },
        .credentials = {
            .username = "prasad",
            .authentication.password = "prasad#12$A"
        },
        .session = {
            .last_will.topic = "/oneM2M/req/irn/willMessage/json",
            .last_will.msg = "offline",
            .last_will.qos = 2,
            .last_will.retain = 0
        }
    };

    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());

    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

void publish_data(char *data, int len) {
    if (len <= 0) {
        ESP_LOGE(TAG, "Invalid data length: %d", len);
        return;
    }

    // Print Modbus Frame in Hex
    printf("Modbus Frame: ");
    for (int i = 0; i < len; i++) {
        printf("%02X ", (uint8_t)data[i]);
    }
    printf("\r\n");

    // Extract Slave ID (first byte of Modbus RTU frame)
    uint8_t slave_id = (uint8_t)data[0];
    printf("slave id is : %02X == %d", slave_id,slave_id);
    // Validate slave_id (assuming 1 to 5)
    if (slave_id < 1 || slave_id > 5) {
        printf("slave id is : %02X == %d", slave_id,slave_id);
        ESP_LOGW(TAG, "Unsupported Slave ID: %d", slave_id);
        return;
    }

    // Construct topic based on slave ID
    char topic[32];
    snprintf(topic, sizeof(topic), "topic/2/%d", slave_id);

    // Publish the raw binary data
    int msg_id = esp_mqtt_client_publish(client, topic, data, len, 1, 1);
    if (msg_id == -1) {
        ESP_LOGE(TAG, "MQTT publish failed for topic %s", topic);
    } else {
        ESP_LOGI(TAG, "Published to %s, msg_id=%d", topic, msg_id);
    }
}
