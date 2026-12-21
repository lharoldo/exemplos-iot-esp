#include "secrets.h"
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <NTPClient.h>
#include <WiFiUdp.h>

// Defina suas credenciais WiFi
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;

// Defina as configurações do servidor MQTT
const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;

// Defina o clientId
const char* clientId = "Florianopolis_kit04";

// Crie um cliente WiFi
WiFiClient espClient;
PubSubClient client(espClient);

// Configuração do cliente NTP
WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, "pool.ntp.org", -3 * 3600, 60000);

unsigned long previousMillis = 0;
const long interval = 120000; // Intervalo de 2 minutos em milissegundos

// Declarar a função de callback antes de usá-la
void callback(char* topic, byte* payload, unsigned int length);

void setup() {
  // Inicialize a comunicação serial
  Serial.begin(115200);

  // Conecte-se à rede WiFi
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(1000);
    Serial.println("Conectando ao WiFi...");
  }
  Serial.println("Conectado ao WiFi");

  // Defina os servidores DNS personalizados
  WiFi.config(IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0), IPAddress(0, 0, 0, 0));

  // Configurar o servidor MQTT
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback);

  // Iniciar o cliente NTP com o servidor NTP e fuso horário correto
  timeClient.begin();
  timeClient.setTimeOffset(-3 * 3600); // Ajuste para o fuso horário de São Paulo (GMT-3)

  // Conecte-se ao servidor MQTT
  if (client.connect(clientId, mqtt_user, mqtt_password)) {
    Serial.println("Conectado ao servidor MQTT");
  } else {
    Serial.println("Falha na conexão ao servidor MQTT");
  }
}

void loop() {
  unsigned long currentMillis = millis();

  // Verifique se passou 2 minutos desde a última publicação
  if (currentMillis - previousMillis >= interval) {
    previousMillis = currentMillis;

    // Obtenha a data e hora do cliente NTP
    timeClient.update();
    String dateTime = timeClient.getFormattedTime();

    // Obtenha o endereço IPv4 do dispositivo
    IPAddress localIPv4 = WiFi.localIP();

    // Obtenha o endereço MAC do dispositivo
    String macAddress = WiFi.macAddress();

    // Construa o endereço IPv6 de link local com base no endereço MAC
    String localIPv6 = "fe80::" + macAddress;

    // Publicar informações no tópico "kits"
    String message = "kits,origin=" + String(clientId) + " IP4=\"" + localIPv4.toString() + "\",IP6=\"" + localIPv6 + "\",Data_Hora=\"" + dateTime + "\"";
    client.publish("kits", message.c_str());

    // Imprimir endereço IPv6 na console serial
    Serial.print("Endereço IPv6: ");
    Serial.println(localIPv6);
  }

  // Verifique a conexão MQTT e receba mensagens, se houver
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
}

// Função de callback
void callback(char* topic, byte* payload, unsigned int length) {
  // Manipule mensagens recebidas (se necessário)
}

// Função de reconexão ao servidor MQTT
void reconnect() {
  // Reconecte-se ao servidor MQTT
  while (!client.connected()) {
    Serial.println("Tentando reconectar ao servidor MQTT...");
    if (client.connect(clientId, mqtt_user, mqtt_password)) {
      Serial.println("Reconectado ao servidor MQTT");
    } else {
      Serial.println("Falha na reconexão. Aguardando 5 segundos...");
      delay(5000);
    }
  }
}
