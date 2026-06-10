#ifndef MQTT_H
#define MQTT_H

#ifdef __cplusplus
extern "C" {
#endif

void mqtt_app_start(void);
void publish_data(char *data, int len);

// Override this in your application to handle incoming MQTT data
void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len);

#ifdef __cplusplus
}
#endif

#endif /* MQTT_H */