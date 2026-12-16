# Felhő: Firebase Realtime Database

## Beállítás
1. console.firebase.google.com → új projekt → *Build → Realtime Database → Create Database*.
2. **Szabályok:** illeszd be a `setup/database.rules.json` tartalmát (minden kliens-hozzáférés tiltva). A Node-RED a **service account** (admin SDK) kulccsal ír, ami a szabályokat megkerüli – így az adatbázis kívülről zárt.
3. *Project settings → Service accounts → Generate new private key* → mentsd `~/.node-red/firebase-key.json` néven. **Ne kerüljön a repóba.**

## Adatszerkezet
```
sensor_logs/ESP32_Nappali/<YYYY-MM-DD>/<HH-MM-SS> = { "hőmérséklet": 26.3, "pára": 47.1, "relé": true }
```
A dátum-mappa UTC, az idő-mappa helyi idő (ismert korlát).

## Ellenőrzés
`node demo/simulator/simulator.js firebase` – kiírja a mai nap utolsó 5 bejegyzését.
