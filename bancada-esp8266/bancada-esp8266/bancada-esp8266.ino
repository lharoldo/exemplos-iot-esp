#include "secrets.h"
#include <ESP8266WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <ESP8266WebServer.h>
#include <FS.h>

const char* ssid = WIFI_SSID;
const char* password = WIFI_PASS;
const char* mqtt_server = MQTT_HOST;
const int mqtt_port = 1883;
const char* mqtt_user = MQTT_USER;
const char* mqtt_password = MQTT_PASS;
const int id = 200;
const int lote = 5678;

const int ledPin = LED_BUILTIN;
const int blueLedPin = D2; // Pino do LED Azul

WiFiClient espClient;
PubSubClient mqttClient(espClient);
String bssid;

struct Host {
  String id;
  String ip;
};

// Array para armazenar os hosts
Host webHosts[] = {
  {"", ""}, // Inicialização vazia para 6 hosts
  {"", ""},
  {"", ""},
  {"", ""},
  {"", ""},
  {"", ""}
};

const int serverPort = 80;
ESP8266WebServer server(serverPort);

void setup() {
  Serial.begin(115200);
  pinMode(ledPin, OUTPUT);
  pinMode(blueLedPin, OUTPUT);
  digitalWrite(ledPin, HIGH);
  digitalWrite(blueLedPin, HIGH);

  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected.");

  // Exibe o endereço IP do ESP8266 na saída serial
  Serial.print("IP Address: ");
  Serial.println(WiFi.localIP());

  bssid = WiFi.BSSIDstr();
  Serial.print("Connected to WiFi network with BSSID: ");
  Serial.println(bssid);

  mqttClient.setServer(mqtt_server, mqtt_port);

  // Inicialização do SPIFFS
  if (!SPIFFS.begin()) {
    Serial.println("Falha ao montar sistema de arquivos SPIFFS");
    return;
  }
  Serial.println("SPIFFS montado com sucesso");

  // Carregar hosts do arquivo SPIFFS
  loadHosts();

  // Configurações do servidor web
  server.on("/", HTTP_GET, [](){
    String html = "<html><body>";
    html += "<h1>Configuração de Hosts</h1>";
    html += "<form action='/save' method='post'>";
    html += "ID: <input type='text' name='id'><br>";
    html += "IP: <input type='text' name='ip'><br>";
    html += "<input type='submit' value='Salvar'>";
    html += "</form>";

    // Lista os hosts salvos
    html += "<h2>Hosts Salvos:</h2>";
    for (int i = 0; i < sizeof(webHosts) / sizeof(Host); i++) {
      if (webHosts[i].id != "") {
        html += "<p>ID: " + webHosts[i].id + ", IP: " + webHosts[i].ip + "</p>";
      }
    }

    html += "</body></html>";
    server.send(200, "text/html", html);
  });

  server.on("/save", HTTP_POST, [](){
    String id = server.arg("id");
    String ip = server.arg("ip");

    // Salva os dados no array e no SPIFFS
    saveHost(id, ip);

    // Retorna uma resposta
    server.send(200, "text/plain", "Dados salvos com sucesso!");
  });

  server.begin();

  // Inicializa conexão MQTT
  reconnect();
}

void loop() {
  if (!mqttClient.connected()) {
    reconnect();
  }
  mqttClient.loop();

  // Envia os dados via MQTT a cada 5 minutos
  static unsigned long lastMsgTime = 0;
  unsigned long currentMillis = millis();
  if (currentMillis - lastMsgTime >= 300000) { // Envia a cada 5 minutos
    lastMsgTime = currentMillis;

    // Monta o JSON com os dados para enviar via MQTT para bancada
    StaticJsonDocument<1024> docBancada;
    docBancada["IP4"] = WiFi.localIP().toString();
    docBancada["IP6"] = WiFi.macAddress();
    docBancada["id"] = id;
    docBancada["BSSID"] = bssid;
    docBancada["lote"] = lote;

    JsonArray bancadaHostsArray = docBancada.createNestedArray("hosts");
    for (int i = 0; i < sizeof(webHosts) / sizeof(Host); i++) {
      if (webHosts[i].id != "") {
        JsonObject host = bancadaHostsArray.createNestedObject();
        host["id"] = webHosts[i].id;
        host["ip"] = webHosts[i].ip;
      }
    }

    char bancadaJsonMessage[1024];
    size_t bancadaMessageLength = serializeJson(docBancada, bancadaJsonMessage);

    Serial.print("Sending message to MQTT broker (bancada): ");
    Serial.println(bancadaJsonMessage);

    if (!mqttClient.publish("bancada", bancadaJsonMessage, bancadaMessageLength)) {
      Serial.println("Failed to send message to bancada");
      digitalWrite(ledPin, HIGH);
    } else {
      Serial.println("Message sent to bancada successfully");
      digitalWrite(ledPin, LOW);
    }

    // Monta o JSON com os dados para enviar via MQTT para kits
    StaticJsonDocument<512> docKits;
    docKits["IP4"] = WiFi.localIP().toString();
    docKits["IP6"] = WiFi.macAddress();
    docKits["id"] = id;
    docKits["BSSID"] = bssid;
    docKits["lote"] = lote;

    JsonArray kitsHostsArray = docKits.createNestedArray("hosts");
    for (int i = 0; i < sizeof(webHosts) / sizeof(Host); i++) {
      if (webHosts[i].id != "") {
        JsonObject host = kitsHostsArray.createNestedObject();
        host["id"] = webHosts[i].id;
        host["ip"] = webHosts[i].ip;
      }
    }

    char kitsJsonMessage[512];
    size_t kitsMessageLength = serializeJson(docKits, kitsJsonMessage);

    Serial.print("Sending message to MQTT broker (kits): ");
    Serial.println(kitsJsonMessage);

    if (!mqttClient.publish("kits", kitsJsonMessage, kitsMessageLength)) {
      Serial.println("Failed to send message to kits");
      digitalWrite(blueLedPin, HIGH); // LED Azul desligado em caso de falha
    } else {
      Serial.println("Message sent to kits successfully");
      digitalWrite(blueLedPin, LOW); // LED Azul ligado após envio bem-sucedido
    }
  }

  // Manipulação de outros eventos ou tarefas aqui
}

void configurePingerCallbacks() {
  // Implementação dos callbacks do Pinger
}

void pingHosts() {
  // Implementação do ping dos hosts
}

void updateHostStatus(String ip, bool status) {
  // Implementação da atualização do status do host
}

void loadHosts() {
  // Abre o arquivo hosts.txt para leitura
  File file = SPIFFS.open("/hosts.txt", "r");
  if (!file) {
    Serial.println("Falha ao abrir arquivo hosts.txt para leitura");
    return;
  }

  // Lê os dados do arquivo e os carrega no array webHosts
  String line;
  int index = 0;
  while (file.available()) {
    line = file.readStringUntil('\n');
    if (line.length() > 0) {
      int commaIndex = line.indexOf(',');
      if (commaIndex != -1) {
        webHosts[index].id = line.substring(0, commaIndex);
        webHosts[index].ip = line.substring(commaIndex + 1);
        index++;
      }
    }
  }

  file.close();
}

void saveHost(String id, String ip) {
  // Encontre o primeiro espaço vazio no array
  for (int i = 0; i < sizeof(webHosts) / sizeof(Host); i++) {
    if (webHosts[i].id == "") {
      webHosts[i].id = id;
      webHosts[i].ip = ip;
      break;
    }
  }

  // Salve os dados no SPIFFS
  File file = SPIFFS.open("/hosts.txt", "w");
  if (!file) {
    Serial.println("Falha ao abrir arquivo para escrita");
    return;
  }

  // Escreva os dados no arquivo
  for (int i = 0; i < sizeof(webHosts) / sizeof(Host); i++) {
    if (webHosts[i].id != "") {
      file.println(webHosts[i].id + "," + webHosts[i].ip);
    }
  }
  file.close();
}

void reconnect() {
  uint32_t lastAttempt = millis();
  while (!mqttClient.connected()) {
    if (millis() - lastAttempt > 5000) {
      lastAttempt = millis();
      Serial.println("Attempting to connect to MQTT broker...");
      if (mqttClient.connect("ESP8266Client", mqtt_user, mqtt_password)) {
        Serial.println("Connected to MQTT broker");
      } else {
        Serial.print("Failed, rc=");
        Serial.print(mqttClient.state());
        Serial.println(" Trying again in 5 seconds");
        delay(5000);
      }
    }
  }
}
