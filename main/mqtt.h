#ifndef MQTT_H
#define MQTT_H

extern uint32_t sensor_tp;
extern uint32_t ext_monitoring1_tp;
extern uint32_t monitoring1_tp;
extern uint32_t check_tp;
extern uint32_t json_len;

void mqtt_app_start(void);
//void publish_data(void);
void publish_json(char *json_resp);

void monitoring1(void *pvParameter);
void ext_monitoring1(void *pvParameter);
void sensor(void *pvParameter);
void alert_check(void *pvParameter);
void sch_check(void *pvParameter);
void rule_check(void *pvParameter);

#endif // MQTT_H
