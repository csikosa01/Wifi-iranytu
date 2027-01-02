
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

// Mindegyik ESP32-n mas legyen!
#define SENSOR_ID 3

#define ESPNOW_CHANNEL 1

#define LED_PIN 2

// ESP-NOW broadcast cim
uint8_t broadcastAddress[] = {
    0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF
};

typedef struct __attribute__((packed)) {
    uint8_t sensorId;
    uint8_t bssid[6];
    int8_t rssi;
    uint16_t sequence;
    char ssid[33];
} WiFiData;

uint16_t sequenceNumber = 0;

void setup() {
    Serial.begin(115200);

    WiFi.mode(WIFI_STA);

    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);

    // ESP-NOW csatorna beallitasa
    esp_wifi_set_channel(
        ESPNOW_CHANNEL,
        WIFI_SECOND_CHAN_NONE
    );

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW hiba!");
        return;
    }

    // Broadcast peer hozzaadasa
    esp_now_peer_info_t peerInfo = {};

    memcpy(
        peerInfo.peer_addr,
        broadcastAddress,
        6
    );

    peerInfo.channel = ESPNOW_CHANNEL;
    peerInfo.encrypt = false;

    if (esp_now_add_peer(&peerInfo) != ESP_OK) {
        Serial.println("Peer hozzaadasi hiba!");
        return;
    }

    Serial.print("ESP32 SENSOR ID: ");
    Serial.println(SENSOR_ID);
}

void loop() {

    Serial.println("\nWiFi kereses...");

    // Osszes elerheto halozat keresese
    int networks = WiFi.scanNetworks();

    Serial.print("Talalt halozatok: ");
    Serial.println(networks);

    int strongestRSSI = -127;

    for (int i = 0; i < networks; i++) {
        int rssi = WiFi.RSSI(i);

        if (rssi > strongestRSSI) {
        strongestRSSI = rssi;
        }
    }

    // Visszaallitas ESP-NOW csatornara
    esp_wifi_set_channel(
        ESPNOW_CHANNEL,
        WIFI_SECOND_CHAN_NONE
    );

    for (int i = 0; i < networks; i++) {

        WiFiData data = {};

        data.sensorId = SENSOR_ID;
        data.rssi = (int8_t)WiFi.RSSI(i);
        data.sequence = sequenceNumber++;

        memcpy(data.bssid, WiFi.BSSID(i), 6);

        strncpy(
            data.ssid,
            WiFi.SSID(i).c_str(),
            sizeof(data.ssid) - 1
        );

        esp_err_t result = esp_now_send(
            broadcastAddress,
            (uint8_t*)&data,
            sizeof(data)
        );

        Serial.print(data.ssid);
        Serial.print(" | RSSI: ");
        Serial.print(data.rssi);
        Serial.print(" dBm | ");

        Serial.println(
            result == ESP_OK ? "Elkuldve" : "Kuldési hiba"
        );

        delay(15);
    }

    WiFi.scanDelete();

    delay(2500);
}
