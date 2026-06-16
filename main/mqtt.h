#ifndef MQTT_H
#define MQTT_H

#include "mqtt_client.h"
#include "freertos/semphr.h"
#include "cJSON.h"  // Required for cJSON type in function declarations
#include <stdint.h> // Required for uint8_t, uint16_t types
#include <stdbool.h> // Required for bool type

// ============================================================
// EXTERNAL VARIABLES
// ============================================================
extern esp_mqtt_client_handle_t client;
extern SemaphoreHandle_t fault_mutex;

extern volatile bool mqtt_connected;
void handle_mqtt_connected(void);
void handle_mqtt_disconnected(void);
void handle_mqtt_subscribed(esp_mqtt_event_handle_t event);
void handle_mqtt_data(esp_mqtt_event_handle_t event);
void handle_mqtt_error(esp_mqtt_event_handle_t event);
void send_rpc_response(uint8_t cid, uint16_t request_id);
void handle_rpc_request(esp_mqtt_event_handle_t event);
void handle_tank_1_rpc(esp_mqtt_event_handle_t event);
void mqtt_app_start(void);

// ============================================================
// DATA PUBLISHING FUNCTIONS
// ============================================================
void publish_data_to_cloud(void *pvParameters);
void mqtt_publish_modbus_data(int cid, float value);
void telemetry_publish(char *data, uint64_t timestamp);
void telemetry_publish_binary(const void *data, size_t len, uint64_t timestamp);
void attribute_publish(char *data);
void publish_data(void *pvParameters);

// ============================================================
// MQTT PUBLISH TASK - Publishes every 5 minutes
// ============================================================
void mqtt_publish_task(void *pvParameters);
void mqtt_prepare_data(cJSON *values_object);
void mqtt_publish_all_modbus_data(cJSON *values_object);
// ============================================================
// FAULT HANDLING
// ============================================================
void fault_task(void *pvParameters);

// ============================================================
// RPC RESPONSE
// ============================================================
void send_rpc_response(uint8_t cid, uint16_t request_id);

// ============================================================
// SD CARD SYNC FUNCTIONS
// ============================================================
void mqtt_sync_init(void);
void trigger_mqtt_sync(void);

#endif // MQTT_H