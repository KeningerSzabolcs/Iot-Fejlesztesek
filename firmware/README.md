# Firmware (ESP32-C3 Super Mini)

Feladata: DHT22 kiolvasás 2 mp-enként, **helyi (edge) szabályozás** (relé + zöld/piros LED), adatküldés WebSocketen (Node-RED) és MQTT-n.

## Konfiguráció
1. `cp include/config.example.h include/config.h`
2. Töltsd ki a Wi-Fi adatokat és a Node-RED gép címét. A `config.h` titkos, **nincs a repóban**.

## Fordítás és feltöltés
**PlatformIO** (VS Code): `pio run -t upload`, majd `pio device monitor`.

**Arduino IDE:** hozz létre egy `menets` mappát, másold bele a `src/main.cpp` tartalmát `menets.ino` néven és a `config.h`-t. Board: *ESP32C3 Dev Module*, *USB CDC On Boot: Enabled*. Könyvtárak: lásd `platformio.ini` `lib_deps`.

## Láb-kiosztás
| Funkció | GPIO |
|---|---|
| DHT22 adat | 10 |
| Relé IN1 | 3 |
| Zöld LED | 4 |
| Piros LED | 1 |

## Szabály
Relé BE, ha `T > 25,0 °C`; KI, ha `T < 24,5 °C` (hiszterézis). A szabály hálózat nélkül is fut. Szenzorhiba esetén a kimenetek változatlanok maradnak. 60 mp kapcsolat nélkül (se WS, se MQTT) az ESP újraindul (watchdog).
