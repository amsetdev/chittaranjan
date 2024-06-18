#ifndef JSON_H
#define JSON_H

#include <Arduino.h>    // Include Arduino for basic functions like Serial
#include <ArduinoJson.h> // Include ArduinoJson library
#include <PubSubClient.h> // Include PubSubClient for MQTT

// Function declarations
void create_and_send_json(PubSubClient &client, int &value);
void create_container(PubSubClient &client, char* cont_type);
void device_cnct_subs(PubSubClient &client);
void create_subs(PubSubClient &client, char* cont_type);

#endif
