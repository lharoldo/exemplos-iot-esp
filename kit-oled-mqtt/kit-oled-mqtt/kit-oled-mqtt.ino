#include "secrets.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <TFT_eSPI.h> // Biblioteca para o display integrado

#define MQTT_MAX_PACKET_SIZE 512

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const int id = 998; 
const int lote = 5678;

const int ledPin = 13; // Defina o pino para o LED vermelho

WiFiClient espClient;
PubSubClient mqttClient(espClient);
String bssid;

// Inicializa o display
TFT_eSPI tft = TFT_eSPI(); 

void setup() {
  Serial.begin(115200);
  pinMode(ledPin, OUTPUT); 
  digitalWrite(ledPin, LOW); 

  // Inicializa o display
  tft.init();
  tft.setRotation(1);
  tft.fillScreen(TFT_BLACK);
  tft.setTextColor(TFT_WHITE);
  tft.drawString("Conectando WiFi...", 10, 10);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Conectado.");
  tft.fillScreen(TFT_BLACK);
  tft.drawString("WiFi Conectado.", 10, 10);

  bssid = WiFi.BSSIDstr();
  Serial.print("Conectado à rede WiFi com BSSID: ");
  Serial.println(bssid);

  mqttClient.setServer(mqtt_server, mqtt_port);
  configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov"); 

  Serial.println("Aguardando sincronização do tempo NTP...");
  time_t now = time(nullptr);
  while (now < 8 * 3600 * 2) { 
    delay(500);
    Serial.print(".");
    now = time(nullptr);
  }
  Serial.println("Tempo sincronizado");

  reconnect();
}

void reconnect() {
  uint32_t lastAttempt = millis();
  while (!mqttClient.connected()) {
    if (millis() - lastAttempt > 5000) {
      lastAttempt = millis();
      Serial.println("Tentando conexão MQTT...");
      if (mqttClient.connect(String(id).c_str(), mqtt_user, mqtt_password)) {
        Serial.println("Conectado ao servidor MQTT");
        tft.fillScreen(TFT_BLACK);
        tft.drawString("MQTT Conectado.", 10, 10);
      } else {
        Serial.print("Falha na conexão, rc=");
        Serial.print(mqttClient.state());
        Serial.println("; tentando novamente em 5 segundos");
      }
    }
    delay(50);
  }
}

void loop() {
  if (!WiFi.isConnected()) {
    digitalWrite(ledPin, LOW); 
    Serial.println("WiFi não conectado.");
    return;
  }

  if (!mqttClient.connected()) {
    digitalWrite(ledPin, HIGH); 
    reconnect();
  } else {
    static unsigned long lastBlinkTime = 0;
    static bool ledState = false;
    unsigned long currentMillis = millis();
    unsigned long blinkInterval = 500;

    if (currentMillis - lastBlinkTime >= blinkInterval) {
      lastBlinkTime = currentMillis;
      ledState = !ledState;
      digitalWrite(ledPin, ledState ? HIGH : LOW); 
      Serial.print("LED está agora ");
      Serial.println(ledState ? "ACESO" : "APAGADO");
    }
  }

  mqttClient.loop();

  static unsigned long lastMsgTime = 0;
  unsigned long currentMillis = millis();
  if (currentMillis - lastMsgTime >= 120000) {
    lastMsgTime = currentMillis;

    struct tm timeinfo;
    if (!getLocalTime(&timeinfo)) {
      Serial.println("Falha ao obter o tempo");
      return;
    }

    char dateTime[64];
    strftime(dateTime, sizeof(dateTime), "%Y-%m-%d %H:%M:%S", &timeinfo);

    IPAddress localIPv4 = WiFi.localIP();
    String localIPv6 = WiFi.macAddress();

    StaticJsonDocument<512> doc;
    doc["IP4"] = localIPv4.toString();
    doc["IP6"] = localIPv6;
    doc["Data_Hora"] = dateTime;
    doc["id"] = id;
    doc["BSSID"] = bssid;
    doc["lote"] = lote;

    char jsonMessage[512];
    size_t messageLength = serializeJson(doc, jsonMessage);

    Serial.print("Enviando mensagem para o broker MQTT: ");
    Serial.println(jsonMessage);
    Serial.print("Comprimento da mensagem: ");
    Serial.println(messageLength);

    if (messageLength >= MQTT_MAX_PACKET_SIZE) {
      Serial.println("Mensagem muito grande para enviar");
    } else {
      if (!mqttClient.publish("kits", jsonMessage, messageLength)) {
        Serial.println("Falha ao enviar mensagem");
        Serial.print("Erro ao publicar: ");
        Serial.println(mqttClient.state());
      } else {
        Serial.println("Mensagem enviada com sucesso");
        tft.fillScreen(TFT_BLACK);
        tft.drawString("Mensagem Enviada:", 10, 10);
        tft.drawString(jsonMessage, 10, 30);
      }
    }
  }
}
