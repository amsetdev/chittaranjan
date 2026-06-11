#ifndef MQTT_H
#define MQTT_H

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief  Start the MQTT client.
 *         Call after WiFi is connected.
 */
void mqtt_app_start(void);

/**
 * @brief  Publish data to /gwtest1.
 * @param  data  Pointer to payload buffer.
 * @param  len   Payload length in bytes (0 = use strlen).
 */
void publish_data(char *data, int len);

/**
 * @brief  Callback fired when a complete MQTT message is received.
 *
 *         A weak default implementation (just logs) is provided in mqtt.c.
 *         Override this function in slave.c (or any other translation unit)
 *         to process incoming data.
 *
 *         NOTE: The payload is null-terminated by mqtt.c before calling here.
 *               topic is NOT null-terminated — use topic_len.
 *
 * @param  topic      Topic string (not null-terminated).
 * @param  topic_len  Length of topic.
 * @param  data       Payload (null-terminated, valid for this call only).
 * @param  data_len   Payload length in bytes.
 */
void mqtt_data_received(const char *topic, int topic_len,
                        const char *data,  int data_len);

#ifdef __cplusplus
}
#endif

#endif /* MQTT_H */