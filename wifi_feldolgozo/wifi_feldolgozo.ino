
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

        int strongestIndex = -1;
        float strongestAverage = -127;

        unsigned long now = millis();

        // 1. Megkeressük a legerősebb hálózatot
        for (int i = 0; i < MAX_NETWORKS; i++) {

            if (!snapshot[i].used) {
                continue;
            }

            bool valid = true;
            int sum = 0;

            for (int j = 0; j < 3; j++) {
                if (!snapshot[i].received[j] ||
                    now - snapshot[i].lastSeen[j] > 15000) {
                    valid = false;
                    break;
                }

                sum += snapshot[i].rssi[j];
            }

            if (!valid) {
                continue;
            }

            float average = sum / 3.0;

            if (average > strongestAverage) {
                strongestAverage = average;
                strongestIndex = i;
            }
        }

        // 2. Kiírjuk a legerősebb hálózatot
        if (strongestIndex == -1) {
            Serial.println("Nincs elegendo friss meresi adat!");
            return;
        }

        Net target = snapshot[strongestIndex];

        Serial.println();
        Serial.println("===== LEGEROSEBB WIFI =====");

        Serial.print("SSID: ");
        Serial.println(target.ssid);

        Serial.print("Bal RSSI: ");
        Serial.println(target.rssi[0]);

        Serial.print("Kozep RSSI: ");
        Serial.println(target.rssi[1]);

        Serial.print("Jobb RSSI: ");
        Serial.println(target.rssi[2]);

        Serial.print("Atlagos RSSI: ");
        Serial.print(strongestAverage);
        Serial.println(" dBm");

        // 3. Irány meghatározása
        int left = target.rssi[0];
        int center = target.rssi[1];
        int right = target.rssi[2];

        Serial.print("IRANY: ");

        if (left > center + 4 && left > right + 4) {
            Serial.println("BALRA FORDULJ!");
        }
        else if (right > center + 4 && right > left + 4) {
            Serial.println("JOBBRA FORDULJ!");
        }
        else if (center > left + 4 && center > right + 4) {
            Serial.println("ELŐRE!");
        }
        else {
            Serial.println("NEM EGYERTELMU - MERJ UJRA!");
        }

        Serial.println("===========================");
    }
}

