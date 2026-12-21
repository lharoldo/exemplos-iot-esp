#include "secrets.h"
/*
 * t3_pair — par LilyGO TTGO LoRa32 v1.6.1 (ESP32-PICO-D4)
 * - WiFiMulti (várias redes em secrets.h)
 * - LoRa P2P 915 MHz + heartbeat 5s + recebe do peer
 * - OLED 128x64: linhas 0..7 status WiFi/IP/peer/RSSI
 * - mDNS + ArduinoOTA + endpoint HTTP /restart e /info
 *
 * Trocar NODE_ID antes de gravar a outra placa: A -> B
 */
#define NODE_ID "A"

#include <WiFi.h>
#include <WiFiMulti.h>
#include <ESPmDNS.h>
#include <ArduinoOTA.h>
#include <WebServer.h>
#include <SPI.h>
#include <LoRa.h>
#include <Wire.h>
#include <Adafruit_SSD1306.h>
#include "secrets.h"

// --- Pinos TTGO LoRa32 v1.6.1 ---
#define LORA_SCK   5
#define LORA_MISO  19
#define LORA_MOSI  27
#define LORA_SS    18
#define LORA_RST   23
#define LORA_DIO0  26

#define OLED_SDA   21
#define OLED_SCL   22
#define OLED_RST   -1   // PICO-D4: GPIO16 e flash interna, NAO usar
#define OLED_ADDR  0x3C

#define BTN_BOOT   0  // botao BOOT (LOW = pressionado)

// --- Globais ---
WiFiMulti wifiMulti;
Adafruit_SSD1306 oled(128, 64, &Wire, OLED_RST);
WebServer http(80);

uint32_t bootMs = 0;
uint32_t lastTxMs = 0;
uint32_t lastRxMs = 0;
uint32_t txCount = 0;
uint32_t rxCount = 0;
int      lastRxRssi = 0;
float    lastRxSnr  = 0;
char     lastRxMsg[48] = "(nenhuma)";
bool     loraOk = false;
bool     btnPrev = HIGH;

bool oledOk = false;
void setupOled() {
  Serial.println("[OLED] Wire.begin...");
  Wire.begin(OLED_SDA, OLED_SCL, 400000);
  Wire.setTimeOut(50);
  Serial.println("[OLED] oled.begin...");
  oledOk = oled.begin(SSD1306_SWITCHCAPVCC, OLED_ADDR);
  if (!oledOk) {
    Serial.println("[OLED] falhou — segue sem display");
    return;
  }
  Serial.println("[OLED] OK");
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.printf("T3-%s booting...\n", NODE_ID);
  oled.display();
}

void setupWifi() {
  WiFi.mode(WIFI_STA);
  String host = String("t3-") + NODE_ID;
  WiFi.setHostname(host.c_str());
  for (auto &w : wifiList) wifiMulti.addAP(w.ssid, w.pwd);
  Serial.printf("[WiFi] mac=%s conectando...\n", WiFi.macAddress().c_str());
  // janela curta no setup pra nao travar; loop continua tentando depois
  uint32_t t0 = millis();
  while (millis() - t0 < 8000) {
    if (wifiMulti.run(2000) == WL_CONNECTED) break;
    Serial.print(".");
    yield();
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("\n[WiFi] %s rssi=%d ip=%s\n",
                  WiFi.SSID().c_str(), WiFi.RSSI(),
                  WiFi.localIP().toString().c_str());
    if (MDNS.begin(host.c_str())) {
      MDNS.addService("http", "tcp", 80);
      Serial.printf("[mDNS] %s.local\n", host.c_str());
    }
  } else {
    Serial.println("\n[WiFi] sem conexao no boot (segue tentando em loop)");
  }
}

void setupOta() {
  String host = String("t3-") + NODE_ID;
  ArduinoOTA.setHostname(host.c_str());
  ArduinoOTA.setPassword(OTA_PASS);
  ArduinoOTA.onStart([]() { Serial.println("[OTA] start"); });
  ArduinoOTA.onEnd([]()   { Serial.println("[OTA] end");  });
  ArduinoOTA.onError([](ota_error_t e){ Serial.printf("[OTA] err %u\n", e); });
  ArduinoOTA.begin();
}

void setupHttp() {
  http.on("/", []() {
    String body = String("T3-") + NODE_ID + "  uptime=" + String((millis()-bootMs)/1000) + "s\n"
      + "wifi=" + (WiFi.status()==WL_CONNECTED ? WiFi.SSID() : "(off)")
      + " rssi=" + String(WiFi.RSSI()) + " ip=" + WiFi.localIP().toString() + "\n"
      + "lora=" + (loraOk ? "ok" : "fail")
      + " tx=" + String(txCount) + " rx=" + String(rxCount)
      + " peer_rssi=" + String(lastRxRssi) + " peer_snr=" + String(lastRxSnr) + "\n"
      + "last=" + String(lastRxMsg) + "\n";
    http.send(200, "text/plain", body);
  });
  http.on("/restart", []() {
    http.send(200, "text/plain", "rebooting\n");
    delay(200);
    ESP.restart();
  });
  http.on("/ping", []() {
    sendLoraPing("HTTP");
    http.send(200, "text/plain", "pong sent\n");
  });
  http.begin();
}

bool setupLora() {
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);
  if (!LoRa.begin(LORA_FREQ)) {
    Serial.println("[LoRa] init falhou");
    return false;
  }
  LoRa.setSpreadingFactor(10);   // SF10
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setSyncWord(LORA_SYNC_WORD);
  LoRa.setTxPower(20);           // 20 dBm = max
  LoRa.enableCrc();
  Serial.println("[LoRa] OK 915MHz SF10 BW125");
  return true;
}

void sendLoraPing(const char* tag) {
  char buf[64];
  snprintf(buf, sizeof(buf), "T3-%s/%s/seq=%lu/up=%lus",
           NODE_ID, tag, (unsigned long)txCount,
           (unsigned long)((millis()-bootMs)/1000));
  LoRa.beginPacket();
  LoRa.print(buf);
  LoRa.endPacket();
  txCount++;
  lastTxMs = millis();
  Serial.printf("[LoRa→] %s\n", buf);
}

void loraPoll() {
  int sz = LoRa.parsePacket();
  if (sz <= 0) return;
  size_t n = 0;
  while (LoRa.available() && n < sizeof(lastRxMsg)-1) {
    lastRxMsg[n++] = (char)LoRa.read();
  }
  lastRxMsg[n] = 0;
  lastRxRssi = LoRa.packetRssi();
  lastRxSnr  = LoRa.packetSnr();
  lastRxMs   = millis();
  rxCount++;
  Serial.printf("[LoRa←] %s rssi=%d snr=%.1f\n",
                lastRxMsg, lastRxRssi, lastRxSnr);
}

void drawOled() {
  if (!oledOk) return;
  oled.clearDisplay();
  oled.setCursor(0, 0);
  oled.printf("T3-%s  up%lus\n", NODE_ID, (millis()-bootMs)/1000);

  if (WiFi.status() == WL_CONNECTED) {
    oled.printf("W:%s\n", WiFi.SSID().c_str());
    oled.printf("  %s rssi%d\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
  } else {
    oled.println("W: ---");
    oled.println("");
  }

  oled.println("------------------");
  oled.printf("LoRa:%s\n", loraOk ? "ON" : "FAIL");
  if (rxCount > 0) {
    uint32_t age = (millis()-lastRxMs)/1000;
    oled.printf("Rx:%lu age%lus\n", (unsigned long)rxCount, (unsigned long)age);
    oled.printf(" rssi%d snr%.1f\n", lastRxRssi, lastRxSnr);
  } else {
    oled.println("Rx: aguardando");
    oled.println("");
  }
  oled.printf("Tx:%lu\n", (unsigned long)txCount);
  oled.display();
}

void setup() {
  bootMs = millis();
  Serial.begin(115200);
  delay(300);
  Serial.printf("\n=== t3_pair NODE %s ===\n", NODE_ID);
  Serial.printf("[BOOT] free_heap=%u\n", ESP.getFreeHeap());
  pinMode(BTN_BOOT, INPUT_PULLUP);

  Serial.println("[BOOT] setupOled");
  setupOled();
  Serial.println("[BOOT] setupWifi");
  setupWifi();
  Serial.println("[BOOT] setupOta");
  setupOta();
  Serial.println("[BOOT] setupHttp");
  setupHttp();
  Serial.println("[BOOT] setupLora");
  loraOk = setupLora();
  Serial.println("[BOOT] setup() done");

  if (oledOk) {
    oled.clearDisplay(); oled.setCursor(0, 0);
    oled.printf("T3-%s ready\nW:%s\nIP:%s\nLoRa:%s\n",
                NODE_ID,
                WiFi.status()==WL_CONNECTED ? WiFi.SSID().c_str() : "off",
                WiFi.localIP().toString().c_str(),
                loraOk ? "ON" : "FAIL");
    oled.display();
  }
  delay(1000);
}

void loop() {
  ArduinoOTA.handle();
  http.handleClient();
  if (loraOk) loraPoll();

  // heartbeat 5s
  if (millis() - lastTxMs > 5000 && loraOk) sendLoraPing("HB");

  // botao = ping manual
  bool btn = digitalRead(BTN_BOOT);
  if (btnPrev == HIGH && btn == LOW && loraOk) {
    sendLoraPing("BTN");
  }
  btnPrev = btn;

  // OLED refresh 500ms
  static uint32_t lastDraw = 0;
  if (millis() - lastDraw > 500) {
    drawOled();
    lastDraw = millis();
  }
}
