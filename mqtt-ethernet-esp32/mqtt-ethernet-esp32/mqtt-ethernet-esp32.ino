#include "secrets.h"
#ifndef MQTT_MAX_PACKET_SIZE
#define MQTT_MAX_PACKET_SIZE 512
#endif

#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <time.h>
#include <HardwareSerial.h>
#if ESP_ARDUINO_VERSION < ESP_ARDUINO_VERSION_VAL(3,0,0)
#include <ETHClass2.h>       // Is to use the modified ETHClass
#define ETH  ETH2
#else
#include <ETH.h>
#include <NetworkClientSecure.h>
#endif

#include "utilities.h"  // Board PinMap

// Configurações do MQTT
const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const int id = 000; // Adicione o ID como um número inteiro de 4 dígitos aqui
const int lote = 5678; // Adicione o lote como um número inteiro aqui

bool eth_connected = false;
WiFiClient ethClient;
PubSubClient mqttClient(ethClient);

void WiFiEvent(arduino_event_id_t event) {
    switch (event) {
    case ARDUINO_EVENT_ETH_START:
        Serial.println("ETH Started");
        // Set eth hostname here
        ETH.setHostname("esp32-ethernet");
        break;
    case ARDUINO_EVENT_ETH_CONNECTED:
        Serial.println("ETH Connected");
        break;
    case ARDUINO_EVENT_ETH_GOT_IP:
        Serial.print("ETH MAC: ");
        Serial.print(ETH.macAddress());
        Serial.print(", IPv4: ");
        Serial.print(ETH.localIP());
        if (ETH.fullDuplex()) {
            Serial.print(", FULL_DUPLEX");
        }
        Serial.print(", ");
        Serial.print(ETH.linkSpeed());
        Serial.println("Mbps");
        eth_connected = true;
        break;
    case ARDUINO_EVENT_ETH_DISCONNECTED:
        Serial.println("ETH Disconnected");
        eth_connected = false;
        break;
    case ARDUINO_EVENT_ETH_STOP:
        Serial.println("ETH Stopped");
        eth_connected = false;
        break;
    default:
        break;
    }
}

void callback(char *topic, uint8_t *payload, unsigned int length) {
    Serial.print("Message arrived [");
    Serial.print(topic);
    Serial.print("] ");
    for (int i = 0; i < length; i++) {
        Serial.print((char)payload[i]);
    }
    Serial.println();
}

void setup() {
    Serial.begin(115200);

    WiFi.onEvent(WiFiEvent);

#ifdef ETH_POWER_PIN
    pinMode(ETH_POWER_PIN, OUTPUT);
    digitalWrite(ETH_POWER_PIN, HIGH);
#endif

#if CONFIG_IDF_TARGET_ESP32
    if (!ETH.begin(ETH_TYPE, ETH_ADDR, ETH_MDC_PIN,
                   ETH_MDIO_PIN, ETH_RESET_PIN, ETH_CLK_MODE)) {
        Serial.println("ETH start Failed!");
    }
#else
    if (!ETH.begin(ETH_PHY_W5500, 1, ETH_CS_PIN, ETH_INT_PIN, ETH_RST_PIN,
                   SPI3_HOST,
                   ETH_SCLK_PIN, ETH_MISO_PIN, ETH_MOSI_PIN)) {
        Serial.println("ETH start Failed!");
    }
#endif

    // Aguardar até que a Ethernet esteja conectada
    while (!eth_connected) {
        Serial.println("Wait eth connect...");
        delay(2000);
    }

    // Configurar servidor MQTT
    mqttClient.setServer(mqtt_server, mqtt_port);
    mqttClient.setCallback(callback);

    // Configurar NTP
    configTime(-3 * 3600, 0, "pool.ntp.org", "time.nist.gov");

    // Aguardar sincronização do tempo
    Serial.println("Aguardando sincronização do tempo NTP...");
    time_t now = time(nullptr);
    while (now < 8 * 3600 * 2) { // Verificar se o tempo está definido para pelo menos 16 horas após o epoch
        delay(500);
        Serial.print(".");
        now = time(nullptr);
    }
    Serial.println("Tempo sincronizado");

    // Conectar ao servidor MQTT
    while (!mqttClient.connected()) {
        Serial.println("Tentando conexão MQTT...");
        if (mqttClient.connect(String(id).c_str(), mqtt_user, mqtt_password)) {
            Serial.println("Conectado ao servidor MQTT");
        } else {
            Serial.print("Falha na conexão, rc=");
            Serial.print(mqttClient.state());
            Serial.println("; tentando novamente em 5 segundos");
            delay(5000);
        }
    }

    mqttClient.subscribe("/esp32eth/led");
    Serial.println("MQTT Connected!");
}

void loop() {
    mqttClient.loop();
}
