#include "secrets.h"
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const char* device_id = DEVICE_ID;

WiFiClient espClient;
PubSubClient mqttClient(espClient);

void setup() {
  Serial.begin(115200);
  WiFi.hostname(device_id);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected.");
  mqttClient.setServer(mqtt_server, mqtt_port);
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov"); // Configure NTP

  // Wait for time to be synchronized
  Serial.println("Waiting for NTP time sync...");
  time_t now = time(nullptr);
  while (now < 8 * 3600 * 2) { // Check if the time is set to at least 16 hours past epoch
    delay(500);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println("Time synchronized");

  reconnect();
}

void reconnect() {
  uint32_t lastAttempt = millis();
  while (!mqttClient.connected()) {
    if (millis() - lastAttempt > 5000) {
      lastAttempt = millis();
      Serial.println("Attempting MQTT connection...");
      if (mqttClient.connect(device_id, mqtt_user, mqtt_password)) {
        Serial.println("Connected to MQTT server");
      } else {
        Serial.print("Connection failed, rc=");
        Serial.print(mqttClient.state());
        Serial.println("; try again in 5 seconds");
      }
    }
    delay(50);
  }
}

void loop() {
  if (!mqttClient.connected()) {
    reconnect();
  }
  mqttClient.loop();

  static unsigned long lastMsgTime = 0;
  unsigned long currentMillis = millis();
  if (currentMillis - lastMsgTime >= 120000) { // Send every 2 minutes
    lastMsgTime = currentMillis;

    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
      Serial.println("Failed to obtain time");
      return;
    }

    char dateTime[64];
    strftime(dateTime, sizeof(dateTime), "%Y-%m-%d %H:%M:%S", &timeinfo);

    IPAddress localIPv4 = WiFi.localIP();
    String localIPv6 = WiFi.macAddress();

    StaticJsonDocument<256> doc;
    doc["IP4"] = localIPv4.toString();
    doc["IP6"] = localIPv6;
    doc["Data_Hora"] = dateTime;
    doc["origin"] = device_id;

    char jsonMessage[256];
    serializeJson(doc, jsonMessage);

    Serial.print("Sending message to MQTT broker: ");
    Serial.println(jsonMessage);

    if (!mqttClient.publish("kits", jsonMessage)) {
      Serial.println("Failed to send message");
    } else {
      Serial.println("Message sent successfully");
    }
  }
}
