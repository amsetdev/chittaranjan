#include <Arduino.h>
#include "wifi.h"
#include "mqtt.h"
#include "json.h"

unsigned long lastMsg = 0;
int value = 0;

void setup() {
  delay(500);
  Serial.begin(9600);
  delay(500);

  setup_wifi();
  setup_mqtt();
  reconnect();
  create_container(client, "DEVTCMNT");
  device_cnct_subs(client);
  create_subs(client, "ALTCNT");
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  // unsigned long now = millis();
  // if (now - lastMsg > 2000) {
  //   lastMsg = now;
  //   create_and_send_json(client, value);
  // }
}
