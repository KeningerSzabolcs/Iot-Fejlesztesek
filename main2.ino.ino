#include <WiFi.h>
#include <WebSocketsClient.h>
#include <PubSubClient.h>
#include <DHT.h>
#include <ArduinoJson.h>

// ======================= Wi-Fi =======================
//const char* ssid = "Keninger";
const char* ssid     = "Szabolcs iPhone-ja";
//const char* password = "vxrnt25408";
const char* password = "Igen1234";

// ======================= 1) WebSocket (ESP -> Node-RED -> dashboard) =======================
const char* ws_server_ip      = "Keninger-MacBook-Air.local"; // a gép, ahol a Node-RED fut
const uint16_t ws_server_port = 1880;                         // Node-RED alap portja
const char* ws_path           = "/ws";                        // Node-RED websocket útvonal

// ======================= 2) MQTT (publikus broker) =======================
// (A Firebase mentést a Node-RED végzi, nem az ESP – lásd nodered_flow.json)
const char* mqtt_server       = "broker.emqx.io";
const int   mqtt_port         = 1883;
const char* mqtt_topic        = "szakdolgozat/sensor/dht22";  // mérési adatok (JSON)
const char* mqtt_topic_status = "szakdolgozat/status";        // "online" / "offline" (Last Will)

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

// Időzítések
unsigned long lastReadTime = 0;
const unsigned long readInterval = 2000;          // DHT22 korlát
unsigned long lastConnectedTime = 0;
const unsigned long timeoutInterval = 60000;      // watchdog: 60 mp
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
void tryMqttReconnect() {
  if (WiFi.status() != WL_CONNECTED) return;

  // Egyedi kliensazonosító, hogy a publikus bróker ne dobja le ütközés miatt
  String clientId = "ESP32_Szakdolgozat_" + String(random(1000, 9999));
  Serial.print("[MQTT] Csatlakozás...");

  // Last Will: ha az ESP váratlanul eltűnik, a bróker "offline"-t publikál
  if (mqttClient.connect(clientId.c_str(), NULL, NULL, mqtt_topic_status, 1, true, "offline")) {
    Serial.println(" Sikeres!");
    mqttClient.publish(mqtt_topic_status, "online", true);
  } else {
    Serial.print(" Sikertelen, hibakód: ");
    Serial.println(mqttClient.state());
  }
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
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWi-Fi csatlakoztatva!");
  Serial.print("IP cím: ");
  Serial.println(WiFi.localIP());

  // WebSocket kliens indítása
  webSocket.begin(ws_server_ip, ws_server_port, ws_path);
  webSocket.enableHeartbeat(15000, 3000, 2);
  webSocket.onEvent(webSocketEvent);
  webSocket.setReconnectInterval(5000);   // megszakadás után 5 mp-enként újrapróbál

  // MQTT
  mqttClient.setServer(mqtt_server, mqtt_port);

  lastConnectedTime = millis();
}

// ---------------- Loop ----------------
void loop() {
  // Kapcsolatok életben tartása (nem blokkoló)
  webSocket.loop();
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
      updateControl(t);

      // 2) JSON csomag
      StaticJsonDocument<200> doc;
      doc["type"] = "sensor_data";   // segít a szervernek azonosítani az üzenetet
      doc["temperature"] = t;
      doc["humidity"] = h;
      doc["relay"] = relayOn;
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
    Serial.println("Kritikus hiba: Nincs kapcsolat. Wi-Fi modem leállítása...");
    WiFi.disconnect(true);          // 1. szabályos bontás
    WiFi.mode(WIFI_OFF);            // 2. a Wi-Fi rádió kikapcsolása
    delay(1500);                    // 3. várunk, hogy a hardver "kisüljön"
    Serial.println("Rendszer újraindítása tiszta lappal!");
    ESP.restart();                  // 4. újraindítás
  }
}
