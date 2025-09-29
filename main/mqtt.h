#ifndef MQTT_H
#define MQTT_H
#include <stdbool.h> // Add this line to include the bool type
#include <esp_err.h>    // For esp_err_t
#include "mqtt_client.h"
// Structure declarations
typedef struct {
    uint8_t id;
    char astID[12];
    float valH;
    float valL;
    char astIDH[12];
    uint16_t actH;
    char astIDL[12];
    uint16_t actL;
} Rules;

typedef struct {
    char ruleID[10];        // Rule ID as string
    char astIDA[12];        // Asset ID on which action was performed
    int acVal;              // Actual value/status after action (0/1)
    char ruOut[2];          // Rule outcome (0-4 as string)
    char act[2];            // Action performed (0-2 as string)
} RuleExecutionResponse;

typedef struct {
    uint8_t schID;       // Schedule ID
    uint8_t sts;         // Status
    uint8_t schTy;       // Schedule Type
    char wkdy[9];        // Weekday (e.g., "Monday")
    uint8_t dwkdy;       // Day of the week (0-6)
    uint64_t tmpS;       // Start time in milliseconds
    uint64_t tmpE;       // End time in milliseconds
    char astId[12];      // Associated AST ID
    bool startExecuted;       // <-- runtime flag
    bool endExecuted;         // <-- runtime flag
} Schedule;

typedef struct {
    const char *namespace;
    void **arr_ptr;
    size_t *count_ptr;
} nvs_map_t;


typedef enum {
    FREQ_TYPE_PUMP = 0,
    FREQ_TYPE_SENSOR = 1
} freq_type_t;

// External variable declarations (no memory allocated here)
extern uint32_t sensor_tp;
extern uint32_t ext_monitoring1_tp;
extern uint32_t monitoring1_tp;
extern uint32_t check_tp;
extern uint32_t json_len;
extern bool is_rule_sch_loaded;
extern Rules *rule_arr;
extern Schedule *sch_arr;
extern size_t rule_count;
extern size_t sch_count;

extern uint8_t pumpFreq; // default frequency in minutes
extern uint8_t sensorFreq;


void load_nvs(const char *namespace, const char *key, void** arr,size_t element_size, size_t *count);

uint8_t load_frequency(freq_type_t freq_type);
void mqtt_app_start(void);
void publish_json(char *json_resp);
esp_err_t clear_nvs_namespace(const char* namespace);
void monitoring1(void *pvParameter);
void sensor(void *pvParameter);
void alert_check(void *pvParameter);
void sch_check(void *pvParameter);
void rule_check(void *pvParameter);

extern bool mqtt_connected;
extern volatile bool isRestarting;
extern nvs_map_t mappings[];

extern esp_mqtt_client_handle_t client;
extern TaskHandle_t rule_check_handle;
extern TaskHandle_t sch_check_handle;

#endif // MQTT_H
