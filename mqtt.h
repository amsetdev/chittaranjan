#ifndef MQTT_H
#define MQTT_H

#include <Arduino.h>         // Include Arduino for basic functions like Serial
#include <WiFiClientSecure.h> // Include WiFiClientSecure for secure connection
#include <PubSubClient.h>     // Include PubSubClient for MQTT

// Function declarations
void setup_mqtt();
void reconnect();
void mqtt_callback(char* topic, byte* payload, unsigned int length);

extern PubSubClient client; // Declare the external client variable

#endif
