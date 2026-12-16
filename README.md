# IoT hőmérséklet-szabályozó és -monitorozó rendszer

> Állapotjelölés: ✅ kész · 🔜 fejlesztés alatt

## 1. Összefoglalás
**Probléma:** egy helyiség hőmérsékletét folyamatosan figyelni és túlmelegedéskor automatikusan beavatkozni (pl. szellőztetés), akkor is, ha a hálózat kiesik.
**Felhasználók:** lakók / üzemeltetők, akik egy webes dashboardon követik az állapotot.
**Fő funkció:** a DHT22 szenzor adatait egy ESP32-C3 olvassa, **helyben** dönt (25 °C fölött relé BE + zöld LED, alatta piros LED), az adatot MQTT-n és WebSocketen továbbítja; a Node-RED megjeleníti a dashboardon és Firebase-be naplózza.

## 2. Csapattagok
| Név | Neptun-kód | GitHub | Felelősségi terület |
|---|---|---|---|
| _kitöltendő_ | _kitöltendő_ | _kitöltendő_ | firmware, hardver |
| _kitöltendő_ | _kitöltendő_ | _kitöltendő_ | Node-RED, dashboard, felhő |

## 3. Funkcionális követelmények
| Követelmény | Állapot | Megvalósítás |
|---|---|---|
| Szenzoros adatgyűjtés | ✅ | DHT22, 2 mp-enként |
| Aktuátorvezérlés | ✅ | relé modul + zöld/piros LED |
| Helyi és felhőalapú megjelenítés | ✅ | dashboard (helyi), Firebase Realtime DB (felhő) |
| Automatizált szabály | ✅ | `T > 25 °C` → BE, `T < 24,5 °C` → KI (hiszterézis) |
| Távoli vezérlés | ✅ | dashboard gombok → Node-RED (whitelist) → MQTT `command` → ESP (auto / kézi BE / kézi KI) |
| Hibakezelés | ✅ | szenzorhiba kezelése, MQTT/WS újracsatlakozás, watchdog, hibás parancs eldobása |
| Offline működés | ✅ | a szabályozás hálózat nélkül is fut; a Node-RED fájlalapú pufferbe menti a Firebase-adatokat, és helyreálláskor szinkronizál |

## 4. Rendszerarchitektúra
Részletesen: [docs/architecture/architecture.md](docs/architecture/architecture.md).

```mermaid
flowchart LR
  DHT["DHT22"] --> ESP["ESP32-C3 (edge szabályozás)"]
  ESP --> ACT["Relé + zöld/piros LED"]
  ESP -- "WebSocket" --> NR["Node-RED (edge gateway)"]
  ESP -- "MQTT" --> BR[("MQTT broker")]
  BR --> NR
  NR -- "WebSocket" --> DASH["Dashboard (index.html)"]
  NR -- "firebase-admin" --> FB[("Firebase Realtime DB")]
```

## 5. Felhasznált technológiák
- **Hardver:** ESP32-C3 Super Mini, DHT22, HL-52S 2 csatornás relé modul, 2 LED + ellenállás ([BOM](docs/architecture/hardware.md))
- **Firmware:** C++/Arduino keretrendszer, PlatformIO vagy Arduino IDE
- **Protokollok:** MQTT 3.1.1 (TCP 1883), WebSocket, HTTPS (Firebase)
- **MQTT broker:** `broker.emqx.io` (publikus, demó célra) – [topicok](docs/architecture/mqtt-topics.md)
- **Platform:** Node-RED, Chart.js, brain.js (dashboard)
- **Adatbázis:** Firebase Realtime Database (NoSQL)

## 6. Telepítési és indítási útmutató
**Előfeltételek:** Node.js LTS, Node-RED, Arduino IDE vagy PlatformIO, Firebase-projekt.
1. **Firebase:** [cloud/README.md](cloud/README.md) szerint (szabályok + service account kulcs a repón kívül).
2. **Node-RED:** [node-red/README.md](node-red/README.md) szerint (telepítés, `settings.js`, flow import, Deploy).
3. **Firmware:** [firmware/README.md](firmware/README.md): `config.example.h` → `config.h`, feltöltés.
4. **Ellenőrzés:** Serial Monitor (115200) mutatja a méréseket; a dashboard (`node-red/dashboard/index.html`) élőben frissül; a Firebase Console-ban megjelenik a `sensor_logs`.
5. **Leállítás:** Node-RED: `Ctrl+C`; ESP: USB kihúzása. **Újraindítás:** `node-red`, az ESP magától csatlakozik.

## 7. Gyors kipróbálás (hardver nélkül)
```bash
node-red                                   # 1. terminál, Deploy a flow-val
open node-red/dashboard/index.html         # dashboard
cd demo/simulator && npm install           # egyszer
node simulator.js selftest                 # logika-teszt, hálózat nélkül
node simulator.js scenario --no-mqtt       # 2. terminál (Cmd+T): szimulált ESP32
# távoli vezérlés szimulátorral: MQTT nélkül nem megy, ezért: node simulator.js demo (MQTT-vel)
```
**Várt eredmény:** a dashboardon a relé 25,1 °C-nál BE-re vált, 24,4 °C-nál KI-re; az eseménynapló kitelik; a szimulátor végén „visszaérkezett N/N ✅".
**Felületek:** Node-RED `http://localhost:1880`, WebSocket `ws://localhost:1880/ws`, MQTT `broker.emqx.io:1883`.

## 8. Ismert korlátozások
- Az MQTT broker publikus és hitelesítés nélküli (lásd [security](docs/security/security.md)).
- Kézi módban az ESP addig tartja a relét, amíg `auto` parancs nem jön (vagy újraindul).
- Az offline puffer a Node-RED gépen van (max. 5000 bejegyzés); ha az ESP és a Node-RED közti kapcsolat szakad meg, a mérések az ESP-n nem pufferelődnek.
- A DHT22 lassú (2 mp) és ±0,5 °C pontosságú.
- Firebase dátum-mappa UTC, idő-mappa helyi idő.
- Titkosítatlan WebSocket (`ws://`), csak helyi hálózaton használható.
