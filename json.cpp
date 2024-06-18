#include "json.h"

void create_and_send_json(PubSubClient &client, int &value) {
  ++value;

  StaticJsonBuffer<300> JSONbuffer;
  JsonObject& JSONencoder = JSONbuffer.createObject();

  JSONencoder["device"] = "ESP32";
  JSONencoder["sensorType"] = "Temperature";
  JsonArray& values = JSONencoder.createNestedArray("values");

  values.add(50);
  values.add(51);
  values.add(53);

  char JSONmessageBuffer[100];
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  Serial.println("Sending message to MQTT topic..");
  Serial.println(JSONmessageBuffer);

  client.publish("testTopic", JSONmessageBuffer);
}

void create_container(PubSubClient &client, char* cont_type) {
  StaticJsonBuffer<300> JSONbuffer;
  JsonObject& JSONencoder = JSONbuffer.createObject();

  JSONencoder["op"] = 1;
  JSONencoder["to"] = "<DEVICE-AE-ID>";
  JSONencoder["fr"] = "<DEVICE-AE-ID>";
  JSONencoder["rqi"] = "<unique-Request-Identifier>";
  JSONencoder["ty"] = 3;
  
  JsonObject& pc = JSONencoder.createNestedObject("pc");
  JsonObject& m2m_cnt = pc.createNestedObject("m2m:cnt");
  m2m_cnt["rn"] = cont_type;
  
  JSONencoder["rvi"] = "3";

  char JSONmessageBuffer[200];
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  Serial.println("Sending message to MQTT topic..");
  Serial.println(JSONmessageBuffer);

  client.publish("testTopic", JSONmessageBuffer);
}

void device_cnct_subs(PubSubClient &client) {
  StaticJsonBuffer<400> JSONbuffer;
  JsonObject& JSONencoder = JSONbuffer.createObject();

  JSONencoder["op"] = 1;
  JSONencoder["to"] = "<container-ResourceId>";
  JSONencoder["fr"] = "<DEVICE-AE-ID>";
  JSONencoder["rqi"] = "<unique-Request-Identifier>";
  JSONencoder["ty"] = 23;

  JsonObject& pc = JSONencoder.createNestedObject("pc");
  JsonObject& m2m_sub = pc.createNestedObject("m2m:sub");
  JsonArray& nu = m2m_sub.createNestedArray("nu");
  nu.add("<registrarUrl>/oneM2M/req/irn/conn/json");
  m2m_sub["nct"] = 1;

  JSONencoder["rvi"] = "3";

  char JSONmessageBuffer[200];
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  Serial.println("Sending message to MQTT topic..");
  Serial.println(JSONmessageBuffer);

  client.publish("testTopic", JSONmessageBuffer);
}

void create_subs(PubSubClient &client, char* cont_type) {
  StaticJsonBuffer<500> JSONbuffer;
  JsonObject& JSONencoder = JSONbuffer.createObject();

  JSONencoder["op"] = 1;
  JSONencoder["to"] = "<container-ResourceId>";
  JSONencoder["fr"] = "<DEVICE-AE-ID>";
  JSONencoder["rqi"] = "<unique-Request-Identifier>";
  JSONencoder["ty"] = 23;

  JsonObject& pc = JSONencoder.createNestedObject("pc");
  JsonObject& m2m_sub = pc.createNestedObject("m2m:sub");
  m2m_sub["rn"] = cont_type;

  JsonObject& enc = m2m_sub.createNestedObject("enc");
  JsonArray& net = enc.createNestedArray("net");
  net.add(3);
  net.add(1);

  JsonArray& nu = enc.createNestedArray("nu");
  nu.add("<registrarUrl>/oneM2M/req/irn/json");
  nu.add(1);

  enc["not"] = 1;

  JSONencoder["rvi"] = "3";

  char JSONmessageBuffer[200];
  JSONencoder.printTo(JSONmessageBuffer, sizeof(JSONmessageBuffer));
  Serial.println("Sending message to MQTT topic..");
  Serial.println(JSONmessageBuffer);

  client.publish("testTopic", JSONmessageBuffer);
}
//common json send function
//common function for container creation, subscription creation OR function for every container and subscription
