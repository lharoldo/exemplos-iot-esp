#include "secrets.h"
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <ESP8266WiFi.h>

#define LED_PIN 2    // GPIO2 pin conectado ao LED azul (LED embutido no ESP8266)

// Configurações da rede Wi-Fi
const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;

// Configurações do Thinger.io
const char* mqtt_server = MQTT_HOST;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const char* mqtt_client_id = "mqttlh";

WiFiClient espClient;
PubSubClient client(espClient);

// Variáveis para JSON
char mensagemJson[100];

// Variáveis de tempo
unsigned long lastMsg = 0;
const long interval = 60000;  // Intervalo de 15 segundos (15000 ms)

void setup() {
  Serial.begin(115200);
  pinMode(LED_PIN, OUTPUT);

  setup_wifi();
  client.setServer(mqtt_server, 1883);
  client.setCallback(onMessageReceived);
}

void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Connecting to ");
  Serial.println(ssid);

  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println("");
  Serial.println("WiFi connected");
  Serial.println("IP address: ");
  Serial.println(WiFi.localIP());
}

void onMessageReceived(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  for (unsigned int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }
  Serial.println();
}

void reconnect() {
  // Loop até que esteja reconectado
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    // Tentativa de conectar
    if (client.connect(mqtt_client_id, mqtt_user, mqtt_password)) {
      Serial.println("connected");
      // Inscrever-se no tópico desejado
      client.subscribe("mytopic/test");
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      // Esperar 5 segundos antes de tentar novamente
      delay(5000);
    }
  }
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();
  
  // Piscar o LED enquanto estiver conectado
  digitalWrite(LED_PIN, HIGH);   // Liga o LED
  delay(100);                    // Espera 100 ms
  digitalWrite(LED_PIN, LOW);    // Desliga o LED
  delay(100);                    // Espera 100 ms

  unsigned long now = millis();
  if (now - lastMsg > interval) {
    lastMsg = now;
    
    StaticJsonDocument<300> msmJson;
    msmJson["message"] = "Oi sou o LH";
    serializeJson(msmJson, mensagemJson);
    client.publish("kits", mensagemJson); // Enviar mensagem para o tópico correto
    
    Serial.println("Mensagem enviada: Oi sou o LH");
  }
}
