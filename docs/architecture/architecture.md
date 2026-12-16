# Architektúra

## Blokkdiagram
```mermaid
flowchart LR
  subgraph Eszköz["Eszköz (edge)"]
    DHT["DHT22"] --> ESP["ESP32-C3"]
    ESP --> RELAY["Relé modul"]
    ESP --> LED["Zöld / piros LED"]
  end
  subgraph Gateway["Edge gateway (Mac / PC)"]
    NR["Node-RED"]
  end
  subgraph Cloud["Felhő"]
    BR[("MQTT broker")]
    FB[("Firebase RTDB")]
  end
  ESP -- "WebSocket JSON" --> NR
  ESP -- "MQTT telemetry/status" --> BR
  BR -- "MQTT" --> NR
  NR -- "WebSocket" --> DASH["Dashboard"]
  NR -- "HTTPS (admin SDK)" --> FB
```

## Adat útja (szenzor → dashboard)
```mermaid
sequenceDiagram
  participant S as DHT22
  participant E as ESP32
  participant N as Node-RED
  participant D as Dashboard
  participant F as Firebase
  S->>E: hőmérséklet, páratartalom
  E->>E: szabály (T > 25 → relé BE)
  E->>N: WebSocket {"type":"sensor_data",...}
  E->>N: MQTT szakdolgozat/sensor/dht22 (broker-en át)
  N->>D: broadcast
  N->>F: set sensor_logs/ESP32_Nappali/<dátum>/<idő>
```

## Parancs útja (felhasználói felület → aktuátor)
```mermaid
sequenceDiagram
  participant D as Dashboard
  participant N as Node-RED
  participant B as MQTT broker
  participant E as ESP32
  D->>N: WebSocket {"type":"command","mode":"manual","relay":true}
  N->>N: whitelist-ellenőrzés
  N->>B: szakdolgozat/command (QoS 1)
  B->>E: parancs
  E->>E: validálás, relé BE, manualMode=true
  E->>N: következő telemetria: "mode":"manual"
```

## Edge és cloud szerepe
| Komponens | Feladat |
|---|---|
| ESP32 | mérés, helyi szabályozás, kimenetek – hálózat nélkül is működik |
| Node-RED (edge gateway) | adatfogadás, továbbítás a dashboardnak, felhőbe mentés |
| MQTT broker / Firebase (cloud) | üzenetközvetítés, tartós tárolás |

## Online / offline / helyreállítás
- **Online:** az ESP WebSocketen és MQTT-n küld; a Node-RED naplóz Firebase-be.
- **Hálózat vagy broker kiesik:** az ESP szabályozása változatlanul fut; az MQTT-t 5 mp-enként, a WebSocketet 5 mp-enként újracsatlakoztatja. 60 mp teljes kapcsolatvesztés után az ESP újraindul.
- **Szenzorhiba:** a kimenetek változatlanok, hibasor a soros monitoron.
- **Offline puffer:** a Node-RED minden mérést előbb a `~/.node-red/firebase-queue.json` fájlba tesz (max. 5000), és sorban küldi Firebase-be. Hiba vagy időtúllépés esetén az adat a pufferben marad, a státusz „Offline, pufferben: N". **Helyreállás:** a következő mérésnél a teljes puffer szinkronizálódik, eredeti időbélyeggel (idempotens `set`, nincs duplikáció).
- **Helyreállás (ESP):** automatikus újracsatlakozás.
