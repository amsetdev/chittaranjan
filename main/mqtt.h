#ifndef MQTT_H
#define MQTT_H
#include "mqtt_client.h"
#include "freertos/semphr.h" // Include for SemaphoreHandle_t
extern esp_mqtt_client_handle_t client;
extern SemaphoreHandle_t fault_mutex;

extern int last_sent_minute;
extern volatile bool mqtt_connected;
void mqtt_app_start(void);
void publish_data_to_cloud(void *pvParameters);
void mqtt_publish_modbus_data(int cid, float value);
void mqtt_publish_all_modbus_data();
void mqtt_publish_task(void *pvParameters);
void fault_task(void *pvParameters);
void telemetry_publish(char *data);
void attribute_publish(char *data);
void publish_data(void *pvParameters);
void send_rpc_response(uint8_t cid, uint16_t request_id);
void mqtt_sync_init(void);
void trigger_mqtt_sync(void);

#endif // MQTT_H
