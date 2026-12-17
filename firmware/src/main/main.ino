#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ArduinoJson.h>

#include "config.h"

// ======================= Beállítások a config.h-ból =======================
const char* ssid              = WIFI_SSID;
const char* password          = WIFI_PASSWORD;
const char* ws_server_ip      = WS_HOST;          // a gép, ahol a Node-RED fut
const uint16_t ws_server_port = WS_PORT;          // Node-RED alap portja: 1880
const char* ws_path           = WS_PATH;          // Node-RED websocket útvonal
const char* mqtt_server       = MQTT_HOST;
const int   mqtt_port         = MQTT_PORT;
const char* mqtt_topic        = MQTT_TOPIC_DATA;   // mérési adatok (JSON)
const char* mqtt_topic_status = MQTT_TOPIC_STATUS; // "online" / "offline" (Last Will)
const char* mqtt_topic_command = MQTT_TOPIC_COMMAND; // távoli vezérlés (JSON)

// ======================= Lábkiosztás =======================
#define DHTPIN         10   // DHT22 adatláb
#define DHTTYPE        DHT22
#define RELAY_PIN      3    // Relé modul IN1
#define GREEN_LED_PIN  4    // Zöld LED  (relé BE)
#define RED_LED_PIN    1    // Piros LED (relé KI)

// ======================= Szabályozás =======================
#define TEMP_THRESHOLD 25.0  // Bekapcsolási küszöb (°C)
#define HYSTERESIS     0.5   // Visszakapcsolás: küszöb - hiszterézis alatt (0.0 = nincs)
#define RELAY_ACTIVE_LOW 1   // HL-52S: LOW = bekapcsol. Ha fordítva működik, írd át 0-ra

DHT dht(DHTPIN, DHTTYPE);
WebSocketsClient webSocket;
WiFiClient espClient;
PubSubClient mqttClient(espClient);

bool relayOn = false;
bool manualMode = false;   // true: a relét kézi parancs vezérli, az automata szabály szünetel

// Időzítések
unsigned long lastReadTime = 0;
const unsigned long readInterval = 2000;          // DHT22 korlát
unsigned long lastConnectedTime = 0;
const unsigned long timeoutInterval = 600000;     // watchdog: 10 perc kapcsolat nélkül -> újraindítás (utolsó mentsvár)
unsigned long lastWifiAttempt = 0;
const unsigned long wifiRetryInterval = 15000;    // Wi-Fi újracsatlakozási próba 15 mp-enként
unsigned long lastReconnectAttempt = 0;
const unsigned long reconnectInterval = 5000;     // MQTT újracsatlakozás

// ---------------- Kimenetek: relé + 2 LED ----------------
void setOutputs(bool on) {
  relayOn = on;

#if RELAY_ACTIVE_LOW
  if (on) {
    pinMode(RELAY_PIN, OUTPUT);
    digitalWrite(RELAY_PIN, LOW);   // bekapcsol
  } else {
    // 3,3 V-os ESP + 5 V-os modul: kikapcsoláskor lebegtetjük a lábat (a modul felhúzza 5 V-ra)
    pinMode(RELAY_PIN, INPUT);
  }
#else
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, on ? HIGH : LOW);
#endif

  digitalWrite(GREEN_LED_PIN, on ? HIGH : LOW);
  digitalWrite(RED_LED_PIN,   on ? LOW  : HIGH);
}

void updateControl(float t) {
  if (!relayOn && t > TEMP_THRESHOLD) {
    setOutputs(true);
    Serial.println("Hőmérséklet > 25°C -> RELÉ BE, zöld LED");
  } else if (relayOn && t < (TEMP_THRESHOLD - HYSTERESIS)) {
    setOutputs(false);
    Serial.println("Hőmérséklet ideális -> RELÉ KI, piros LED");
  }
}

// ---------------- WebSocket ----------------
void webSocketEvent(WStype_t type, uint8_t * payload, size_t length) {
  switch (type) {
    case WStype_DISCONNECTED:
      Serial.println("[WS] Csatlakozás megszakadt!");
      break;
    case WStype_CONNECTED:
      Serial.printf("[WS] Csatlakozva a szerverhez: %s\n", payload);
      break;
    default:
      break;
  }
}

// ---------------- MQTT ----------------
// Távoli parancs fogadása. Csak két, szigorúan ellenőrzött forma fogadható el:
//   {"mode":"auto"}   és   {"mode":"manual","relay":true|false}
void onMqttMessage(char* topic, byte* payload, unsigned int length) {
  StaticJsonDocument<128> doc;
  if (deserializeJson(doc, payload, length)) {
    Serial.println("[CMD] Érvénytelen JSON, eldobva.");
    return;
  }
  const char* mode = doc["mode"] | "";
  if (strcmp(mode, "auto") == 0) {
    manualMode = false;
    Serial.println("[CMD] AUTO mód: az automata szabály újra aktív.");
  } else if (strcmp(mode, "manual") == 0 && doc["relay"].is<bool>()) {
    manualMode = true;
    setOutputs(doc["relay"].as<bool>());
    Serial.printf("[CMD] KÉZI mód: relé %s\n", relayOn ? "BE" : "KI");
  } else {
    Serial.println("[CMD] Ismeretlen parancs, eldobva.");
  }
}

void tryMqttReconnect() {
  if (WiFi.status() != WL_CONNECTED) return;

  // Egyedi kliensazonosító, hogy a publikus bróker ne dobja le ütközés miatt
  String clientId = "ESP32_Szakdolgozat_" + String(random(1000, 9999));
  Serial.print("[MQTT] Csatlakozás...");

  // Last Will: ha az ESP váratlanul eltűnik, a bróker "offline"-t publikál
  if (mqttClient.connect(clientId.c_str(), NULL, NULL, mqtt_topic_status, 1, true, "offline")) {
    Serial.println(" Sikeres!");
    mqttClient.publish(mqtt_topic_status, "online", true);
    mqttClient.subscribe(mqtt_topic_command, 1);
  } else {
    Serial.print(" Sikertelen, hibakód: ");
    Serial.println(mqttClient.state());
  }
}

// ---------------- Wi-Fi karbantartás (nem blokkoló) ----------------
bool wifiWasConnected = false;
void wifiMaintain() {
  bool connected = (WiFi.status() == WL_CONNECTED);
  if (connected && !wifiWasConnected) {
    Serial.print("[WiFi] Csatlakoztatva! IP: ");
    Serial.println(WiFi.localIP());
  } else if (!connected && wifiWasConnected) {
    Serial.println("[WiFi] Kapcsolat elveszett, a helyi szabályozás tovább fut.");
  }
  wifiWasConnected = connected;
  if (connected) return;

  if (millis() - lastWifiAttempt < wifiRetryInterval) return;
  lastWifiAttempt = millis();
  Serial.printf("[WiFi] Nincs kapcsolat (kód: %d), újrapróbálkozás...\n", WiFi.status());
  WiFi.disconnect();
  WiFi.begin(ssid, password);
}

// ---------------- Setup ----------------
void setup() {
  Serial.begin(115200);
  delay(1000);

  // Induláskor biztonságos állapot: relé KI, piros LED
  pinMode(GREEN_LED_PIN, OUTPUT);
  pinMode(RED_LED_PIN, OUTPUT);
  setOutputs(false);

  // Szenzor indítása
  dht.begin();
  Serial.println("DHT22 szenzor inicializálva.");

  // Wi-Fi csatlakozás
  Serial.print("Csatlakozás a Wi-Fi hálózathoz: ");
  Serial.println(ssid);
  WiFi.persistent(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  WiFi.setTxPower(WIFI_POWER_8_5dBm);   // Super Mini: alacsonyabb adóteljesítmény gyakran stabilabb

  // NEM várunk a csatlakozásra: a szabályozás (relé + LED-ek) a Wi-Fi nélkül is azonnal fut,
  // a csatlakozás a háttérben történik (lásd wifiMaintain()).
  Serial.println("Wi-Fi csatlakozás a háttérben indul, a szabályozás addig is működik.");

  // WebSocket kliens indítása
  webSocket.begin(ws_server_ip, ws_server_port, ws_path);
  webSocket.enableHeartbeat(15000, 3000, 2);
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(5000);   // megszakadás után 5 mp-enként újrapróbál

  // MQTT
  mqttClient.setServer(mqtt_server, mqtt_port);
  mqttClient.setCallback(onMqttMessage);

  lastConnectedTime = millis();
}

// ---------------- Loop ----------------
void loop() {
  // Kapcsolatok életben tartása (nem blokkoló)
  wifiMaintain();
  if (WiFi.status() == WL_CONNECTED) webSocket.loop();   // Wi-Fi nélkül nem próbálkozik (nem lassítja a ciklust)
  if (mqttClient.connected()) {
    mqttClient.loop();
  } else if (millis() - lastReconnectAttempt > reconnectInterval) {
    lastReconnectAttempt = millis();
    tryMqttReconnect();
  }

  // Szenzor olvasása és adatküldés 2 másodpercenként
  if (millis() - lastReadTime >= readInterval) {
    lastReadTime = millis();

    float h = dht.readHumidity();
    float t = dht.readTemperature();

    if (isnan(h) || isnan(t)) {
      Serial.println("Hiba a DHT szenzor kiolvasásakor! (kimenetek változatlanok)");
    } else {
      Serial.printf("Hőmérséklet: %.2f °C | Páratartalom: %.2f %% | Relé: %s\n",
                    t, h, relayOn ? "BE" : "KI");

      // 1) Edge szabályozás – a hálózattól függetlenül működik
      if (!manualMode) updateControl(t);

      // 2) JSON csomag
      StaticJsonDocument<200> doc;
      doc["type"] = "sensor_data";   // segít a szervernek azonosítani az üzenetet
      doc["temperature"] = t;
      doc["humidity"] = h;
      doc["relay"] = relayOn;
      doc["mode"] = manualMode ? "manual" : "auto";
      String jsonString;
      serializeJson(doc, jsonString);

      // 3) WebSocket -> Node-RED -> dashboard
      if (webSocket.isConnected()) {
        webSocket.sendTXT(jsonString);
        Serial.println("[WS] Adat elküldve a szervernek.");
      }

      // 4) MQTT
      if (mqttClient.connected()) {
        if (mqttClient.publish(mqtt_topic, jsonString.c_str())) {
          Serial.println("[MQTT] Adat elküldve.");
        } else {
          Serial.println("[MQTT] Hiba az üzenet küldésekor!");
        }
      }
    }
  }

  // Watchdog: ha se a WebSocket, se az MQTT nem él 1 percig, újraindítás
  if (webSocket.isConnected() || mqttClient.connected()) {
    lastConnectedTime = millis();
  } else if (millis() - lastConnectedTime > timeoutInterval) {
    Serial.println("Kritikus hiba: 10 perce nincs kapcsolat. Wi-Fi modem leállítása...");
    WiFi.disconnect(true);          // 1. szabályos bontás
    WiFi.mode(WIFI_OFF);            // 2. a Wi-Fi rádió kikapcsolása
    delay(1500);                    // 3. várunk, hogy a hardver "kisüljön"
    Serial.println("Rendszer újraindítása tiszta lappal!");
    ESP.restart();                  // 4. újraindítás
  }
}
