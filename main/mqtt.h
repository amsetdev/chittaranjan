#ifndef MQTT_H
#define MQTT_H

extern int last_sent_minute;
void mqtt_app_start(void);
void publish_data_to_cloud(void *pvParameters);
void telemetry_publish(char *data);
void attribute_publish(char *data);

#endif // MQTT_H
