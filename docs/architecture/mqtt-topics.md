# Kommunikációs interfészek

| Topic | Irány | Tartalom | QoS | Retained |
|---|---|---|---|---|
| `szakdolgozat/sensor/dht22` | ESP → Node-RED | mérési adatok (JSON) | 0 (publish) / 1 (feliratkozás) | nem |
| `szakdolgozat/status` | ESP → Node-RED | `online` / `offline` (Last Will) | 1 | **igen** |
| `szakdolgozat/command` | Node-RED → ESP | vezérlési parancs | 1 | nem |

WebSocket: `ws://<gép>:1880/ws` – ugyanazt a `sensor_data` JSON-t továbbítja a dashboardnak.

## Példa üzenetek
**Telemetria** (`szakdolgozat/sensor/dht22`, WebSocket):
```json
{"type":"sensor_data","temperature":26.3,"humidity":47.1,"relay":true,"mode":"auto"}
```
**Állapot** (`szakdolgozat/status`): `online` vagy `offline`. Az `offline` értéket a broker küldi az ESP Last Will üzenete alapján, ha az ESP váratlanul eltűnik.

**Parancs** (`szakdolgozat/command`):
```json
{"mode":"manual","relay":true}
```
`{"mode":"auto"}` visszaadja az automata szabályozást. Minden más formátumot a Node-RED és az ESP is eldob (whitelist).

**Hiba- és állapotjelzés:** szenzorhiba csak a soros monitoron látszik (🔜 `status` topicba is kerülhet).
