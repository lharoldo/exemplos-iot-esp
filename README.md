# exemplos-iot-esp

Sete firmwares curtos para ESP32 e ESP8266, cada um mostrando **um jeito de levar dado do sensor até a rede**:
MQTT por Wi-Fi, por cabo (W5500), por IPv6, por LoRa ponto a ponto e para uma nuvem IoT.
Nasceram como material de bancada para ensinar telemetria e Indústria 4.0.

| Pasta | Placa | O que mostra |
|---|---|---|
| [`mqtt-ethernet-esp32`](mqtt-ethernet-esp32) | ESP32 + W5500 | MQTT por Ethernet cabeada, sem Wi-Fi |
| [`mqtt-ipv6-esp8266`](mqtt-ipv6-esp8266) | ESP8266 | MQTT usando endereço IPv6 |
| [`lora-t3-pair`](lora-t3-pair) | LilyGO T3 (SX127x) | Dois rádios LoRa 915 MHz conversando, status no OLED, OTA |
| [`kit-oled-mqtt`](kit-oled-mqtt) | ESP32 + TFT/OLED | Lê, publica em MQTT e mostra na tela |
| [`bancada-esp8266`](bancada-esp8266) | ESP8266 | Telemetria de bancada de laboratório em MQTT |
| [`monitora-kits-esp8266`](monitora-kits-esp8266) | ESP8266 | Status de kits didáticos em MQTT com hora certa (NTP) |
| [`thinger-io-esp8266`](thinger-io-esp8266) | ESP8266 | Envio de dados para a plataforma Thinger.io |

## Como usar
Cada pasta é um sketch do Arduino IDE / PlatformIO. Copie `secrets.h.example` para `secrets.h`,
preencha Wi-Fi e broker e grave. `secrets.h` está no `.gitignore`: nenhuma credencial é versionada.

Projetos maiores na mesma linha: [coletor-ativos-p4](https://github.com/lharoldo/coletor-ativos-p4) ·
[loralh](https://github.com/lharoldo/loralh) · [painel-greem](https://github.com/lharoldo/painel-greem).

## Licença
MIT
