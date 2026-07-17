/**
 * @file mqtt.c
 * @brief MQTT client implementation with TLS, chunked payload reassembly, and write-back publishing.
 *
 * Connects to HiveMQ Cloud broker over TLS (port 8883). Subscribes to
 * telemetry and alert topics for all tanks. Incoming payloads are
 * reassembled from chunks and forwarded to mqtt_data_received().
 * Provides publish_data() for generic publishing and publish_command()
 * for Modbus write-back commands with byte-order correction.
 */

#include <stdio.h>
#include <sys/param.h>
#include <string.h>

#include "mqtt.h"
#include "slave.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_tls.h"

static const char *TAG = "mqtt";

/** @brief Global MQTT client handle. */
esp_mqtt_client_handle_t client;

/** @brief Maximum reassembled MQTT payload size in bytes. */
#define MQTT_MAX_PAYLOAD 4096
/** @brief Maximum MQTT topic length saved during chunked reassembly. */
#define MQTT_MAX_TOPIC   64
static char s_payload_buf[MQTT_MAX_PAYLOAD + 1];
static int s_payload_len = 0;
static int s_payload_total = 0;
static char s_topic_buf[MQTT_MAX_TOPIC];
static int  s_topic_len = 0;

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

/**
 * @brief Weak default MQTT data received callback (logs the message).
 *
 * Override this function in slave.c (or another translation unit) to
 * process incoming MQTT payloads. The payload is null-terminated.
 * The topic is NOT null-terminated — use topic_len.
 *
 * @param[in] topic     Topic string (not null-terminated).
 * @param[in] topic_len Length of the topic string.
 * @param[in] data      Null-terminated payload buffer.
 * @param[in] data_len  Payload length in bytes.
 */
__attribute__((weak)) void mqtt_data_received(const char *topic, int topic_len,
                                              const char *data, int data_len)
{
    ESP_LOGI(TAG, "Received on topic [%.*s]: %.*s", topic_len, topic, data_len, data);
}

/**
 * @brief MQTT event handler registered with esp_mqtt_client.
 *
 * Processes MQTT lifecycle events:
 * - CONNECTED: subscribes to telemetry/tank_N and alerts/tank_N (N=1..10),
 *   clears heartbeat bit 8 on all tanks.
 * - DISCONNECTED: sets heartbeat bit 8 on all tanks.
 * - DATA: reassembles chunked payloads and fires mqtt_data_received()
 *   when the full message is received.
 * - ERROR: logs TLS transport, connection refused, or unknown errors.
 *
 * @param[in] handler_args Unused user argument.
 * @param[in] base         Event base (always MQTT).
 * @param[in] event_id     MQTT event ID.
 * @param[in] event_data   Pointer to esp_mqtt_event_t with event details.
 */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    int msg_id;

    switch ((esp_mqtt_event_id_t)event_id)
    {

    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_CONNECTED");
        // Clear heartbeat bit 8 in REG_3 for all tanks (MQTT is alive)
        for (int i = 0; i < NUM_TANKS; i++) {
            holding_reg_params.tanks[i].REG_3 &= ~(1 << 8);
        }
        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_1", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_1, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_2", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_2, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_3", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_3, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_4", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_4, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_5", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_5, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_6", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_6, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_7", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_7, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_8", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_8, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_9", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_9, msg_id=%d", msg_id);
        
        msg_id = esp_mqtt_client_subscribe(client, "telemetry/tank_10", 0);
        ESP_LOGI(TAG, "Subscribed to telemetry/tank_10, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_1", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_1, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_2", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_2, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_3", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_3, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_4", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_4, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_5", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_5, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_6", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_6, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_7", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_7, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_8", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_8, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_9", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_9, msg_id=%d", msg_id);

        msg_id = esp_mqtt_client_subscribe(client, "alerts/tank_10", 0);
        ESP_LOGI(TAG, "Subscribed to alerts/tank_10, msg_id=%d", msg_id);
        break;

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGI(TAG, "MQTT_EVENT_DISCONNECTED");
        // Set heartbeat bit 8 in REG_3 for all tanks (MQTT is down)
        for (int i = 0; i < NUM_TANKS; i++) {
            holding_reg_params.tanks[i].REG_3 |= (1 << 8);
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
        ESP_LOGI(TAG, "MQTT_EVENT_DATA  offset=%d  chunk=%d  total=%d",
                 event->current_data_offset, event->data_len, event->total_data_len);

        // ── First chunk: reset buffer and save topic ─────────────────────
        if (event->current_data_offset == 0)
        {
            s_payload_len = 0;
            s_payload_total = event->total_data_len;

            // topic is only valid on the first chunk — save it
            s_topic_len = MIN(event->topic_len, MQTT_MAX_TOPIC - 1);
            memcpy(s_topic_buf, event->topic, s_topic_len);
            s_topic_buf[s_topic_len] = '\0';

            if (s_payload_total > MQTT_MAX_PAYLOAD)
            {
                ESP_LOGW(TAG, "Payload %d bytes exceeds buffer %d — dropping",
                         s_payload_total, MQTT_MAX_PAYLOAD);
                s_payload_total = -1; // mark as dropped
                break;
            }
        }

        // ── Ignore if previously dropped ─────────────────────────────────
        if (s_payload_total < 0)
            break;

        // ── Append this chunk ────────────────────────────────────────────
        if ((s_payload_len + event->data_len) <= MQTT_MAX_PAYLOAD)
        {
            memcpy(s_payload_buf + s_payload_len, event->data, event->data_len);
            s_payload_len += event->data_len;
        }

        // ── Fire callback only when ALL chunks received ───────────────────
        if (s_payload_len >= s_payload_total)
        {
            s_payload_buf[s_payload_len] = '\0';
            // Use saved topic from first chunk
            mqtt_data_received(s_topic_buf, s_topic_len,
                               s_payload_buf, s_payload_len);
            s_payload_len = 0;
            s_payload_total = 0;
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGI(TAG, "MQTT_EVENT_ERROR");
        if (event->error_handle->error_type == MQTT_ERROR_TYPE_TCP_TRANSPORT)
        {
            ESP_LOGI(TAG, "esp-tls error: 0x%x", event->error_handle->esp_tls_last_esp_err);
            ESP_LOGI(TAG, "tls stack error: 0x%x", event->error_handle->esp_tls_stack_err);
            ESP_LOGI(TAG, "errno: %d (%s)", event->error_handle->esp_transport_sock_errno,
                     strerror(event->error_handle->esp_transport_sock_errno));
        }
        else if (event->error_handle->error_type == MQTT_ERROR_TYPE_CONNECTION_REFUSED)
        {
            ESP_LOGI(TAG, "Connection refused: 0x%x", event->error_handle->connect_return_code);
        }
        else
        {
            ESP_LOGW(TAG, "Unknown error: 0x%x", event->error_handle->error_type);
        }
        break;

    default:
        ESP_LOGI(TAG, "Other event id: %d", event->event_id);
        break;
    }
}

void mqtt_app_start(void)
{
    const esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = "mqtts://cc69379b25af4909b22e3604d61ebd0b.s1.eu.hivemq.cloud:8883",
            .verification.certificate = (const char *)mqtt_eclipseprojects_io_pem_start},
        .credentials = {.username = "test1", .authentication.password = "Test1234", .client_id = "mb_slave_gw"},
        .session = {.last_will.topic = "/oneM2M/req/irn/willMessage/json", .last_will.msg = "offline", .last_will.qos = 2, .last_will.retain = 0}};

    ESP_LOGI(TAG, "[APP] Free memory: %" PRIu32 " bytes", esp_get_free_heap_size());
    client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(client);
}

void publish_data(char *data, int len)
{
    esp_mqtt_client_publish(client, "/gwtest1", data, len, 0, 0);
}

int publish_command(int tank_idx, uint16_t field_offset,
                    const void *data, size_t num_bytes)
{
    // Modbus registers are 2 bytes — reject odd/zero sizes
    if (num_bytes < 2 || (num_bytes % 2) != 0) {
        ESP_LOGW("mqtt", "Ignoring write-back: size=%zu (not a whole register)", num_bytes);
        return -1;
    }

    char topic[32];
    snprintf(topic, sizeof(topic), "command/tank_%d", tank_idx + 1);

    // Payload: [field_offset:2B big-endian] [num_regs:2B big-endian] [raw data]
    uint16_t num_regs = (uint16_t)(num_bytes / 2);
    size_t payload_len = 4 + num_bytes;
    uint8_t payload[208];  // stack buffer: 4 header + max 200 bytes (100 regs)
    if (payload_len > sizeof(payload)) {
        ESP_LOGE("mqtt", "Write-back too large: %zu bytes", payload_len);
        return -1;
    }

    payload[0] = (field_offset >> 8) & 0xFF;
    payload[1] = field_offset & 0xFF;
    payload[2] = (num_regs >> 8) & 0xFF;
    payload[3] = num_regs & 0xFF;
    memcpy(&payload[4], data, num_bytes);

    // ── Float regions are stored as BE word order in Modbus memory.
    //    Swap back to LE (native) for MQTT publish.
    //    Float offsets: 15-22 (levels), 62-93 (alarm thresholds)
    bool is_float = (field_offset >= 15 && field_offset <= 22) ||
                    (field_offset >= 62 && field_offset <= 93);
    if (is_float && num_bytes >= 4) {
        for (size_t i = 4; i + 3 < payload_len; i += 4) {
            uint8_t tmp;
            tmp = payload[i];   payload[i]   = payload[i+2]; payload[i+2] = tmp;
            tmp = payload[i+1]; payload[i+1] = payload[i+3]; payload[i+3] = tmp;
        }
    }

    // Log the payload as hex
    char hex[128] = {0};
    int pos = 0;
    for (size_t i = 0; i < payload_len && pos < (int)sizeof(hex) - 4; i++) {
        pos += snprintf(hex + pos, sizeof(hex) - pos, "%02X ", payload[i]);
    }
    ESP_LOGI("mqtt", "CMD → %s (offset=%u, regs=%u)", topic, field_offset, num_regs);
    ESP_LOGI("mqtt", "  payload[%zu]: %s", payload_len, hex);

    int msg_id = esp_mqtt_client_publish(client, topic, (const char *)payload,
                                         payload_len, 1, 0);  // QoS 1
    return msg_id;
}