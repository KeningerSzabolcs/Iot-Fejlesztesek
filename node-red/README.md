# Node-RED (edge gateway)

## Mit csinál a flow (`flows.json`)
- **websocket in (`/ws`)**: az ESP32 és a dashboard ide csatlakozik.
- **Feldolgozás**: csak a `sensor_data` üzeneteket engedi tovább, a dashboardnak broadcastolja.
- **Firebase mentés**: `sensor_logs/ESP32_Nappali/<dátum>/<idő>` alá ír (firebase-admin).
- **MQTT in**: `szakdolgozat/sensor/dht22` és `szakdolgozat/status` megfigyelése.

## Telepítés
1. Node.js LTS + `npm install -g --unsafe-perm node-red` (ne használj `sudo`-t az `npm install`-hoz a `~/.node-red` mappában).
2. `cd ~/.node-red && npm install firebase-admin`
3. Firebase service account kulcs: **`~/.node-red/firebase-key.json`** (a repón KÍVÜL, soha ne commitold).
4. `~/.node-red/settings.js` → `functionGlobalContext`:
   ```js
   functionGlobalContext: {
       fbApp: require('firebase-admin/app'),
       fbDb: require('firebase-admin/database')
   },
   ```
5. Indítás: `node-red`, böngészőben `http://localhost:1880` → ☰ → Import → `flows.json` → Deploy.
6. A function node „On Start" fülén a `DB_URL`-t írd át a saját Realtime Database címedre.

## Dashboard
`dashboard/index.html` – dupla kattintással megnyitható; a Node-RED `ws://localhost:1880/ws` címére csatlakozik (másik gépről nézve a `serverIp` értékét írd át).
