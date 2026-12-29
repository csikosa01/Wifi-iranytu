
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>

#define ESPNOW_CHANNEL 1
#define MAX_NETWORKS 40

typedef struct __attribute__((packed)) {
    uint8_t sensorId;
    uint8_t bssid[6];
    int8_t rssi;
    uint16_t sequence;
    char ssid[33];
} WiFiData;

typedef struct {
    bool used = false;

    uint8_t bssid[6]; 
    char ssid[33];

    int rssi[3] = {0, 0, 0};
    bool received[3] = {false, false, false};

    unsigned long lastSeen[3] = {0, 0, 0};
}Net;
    Net networks[MAX_NETWORKS];

portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

// ESP-NOW adatfogadas
void OnDataRecv(
    const esp_now_recv_info_t *info,
    const uint8_t *incomingData,
    int len
) {
    if (len != sizeof(WiFiData)) return;

    WiFiData data;
    memcpy(&data, incomingData, sizeof(data));

    if (data.sensorId < 1 || data.sensorId > 3) return;

    portENTER_CRITICAL(&mux);

    int index = -1;

    // Meglevo halozat keresese
    for (int i = 0; i < MAX_NETWORKS; i++) {
        if (networks[i].used &&
            memcmp(networks[i].bssid, data.bssid, 6) == 0) {
            index = i;
            break;
        }
    }

    // Uj halozat felvetele
    if (index == -1) {
        for (int i = 0; i < MAX_NETWORKS; i++) {
            if (!networks[i].used) {
                index = i;
                networks[i].used = true;
                memcpy(networks[i].bssid, data.bssid, 6);
                break;
            }
        }
    }

    if (index != -1) {
        int sensor = data.sensorId - 1;

        networks[index].rssi[sensor] = data.rssi;
        networks[index].received[sensor] = true;
        networks[index].lastSeen[sensor] = millis();

        memcpy(
            networks[index].ssid,
            data.ssid,
            sizeof(data.ssid)
        );
    }

    portEXIT_CRITICAL(&mux);
}

void setup() {
    Serial.begin(115200);

    WiFi.mode(WIFI_STA);

    esp_wifi_set_channel(
        ESPNOW_CHANNEL,
        WIFI_SECOND_CHAN_NONE
    );

    if (esp_now_init() != ESP_OK) {
        Serial.println("ESP-NOW inicializalasi hiba!");
        return;
    }

    esp_now_register_recv_cb(OnDataRecv);

    Serial.println("WiFi Direction Finder");
    Serial.println("Receiver elindult!");
}

void loop() {

    static unsigned long previousPrint = 0;

    if (millis() - previousPrint >= 2000) {

        previousPrint = millis();

        Net snapshot[MAX_NETWORKS];

        portENTER_CRITICAL(&mux);
        memcpy(snapshot, networks, sizeof(networks));
        portEXIT_CRITICAL(&mux);

        Serial.println("\n========== WIFI MERES ==========");

        for (int i = 0; i < MAX_NETWORKS; i++) {

            if (!snapshot[i].used) continue;

            Serial.println();
            Serial.print("SSID: ");
            Serial.println(snapshot[i].ssid);

            Serial.print("BAL: ");
            if (snapshot[i].received[0])
                Serial.print(snapshot[i].rssi[0]);
            else
                Serial.print("--");

            Serial.print(" | KOZEP: ");
            if (snapshot[i].received[1])
                Serial.print(snapshot[i].rssi[1]);
            else
                Serial.print("--");

            Serial.print(" | JOBB: ");
            if (snapshot[i].received[2])
                Serial.print(snapshot[i].rssi[2]);
            else
                Serial.print("--");

            Serial.println(" dBm");

            // Csak friss, mindharom merest hasonlitunk ossze
            unsigned long now = millis();

            bool valid = true;

            for (int j = 0; j < 3; j++) {
                if (!snapshot[i].received[j] ||
                    now - snapshot[i].lastSeen[j] > 15000) {
                    valid = false;
                }
            }

            if (!valid) {
                Serial.println("Irany: nincs eleg meresi adat");
                continue;
            }

            int difference =
                snapshot[i].rssi[2] - snapshot[i].rssi[0];

            Serial.print("Iranybecsles: ");

            if (difference > 4) {
                Serial.println("JOBB");
            }
            else if (difference < -4) {
                Serial.println("BAL");
            }
            else {
                Serial.println("KOZEL AZONOS / BIZONYTALAN");
            }
        }

        Serial.println("\n================================");
    }
}

