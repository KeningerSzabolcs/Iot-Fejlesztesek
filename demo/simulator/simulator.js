// ESP32 szimulátor – kipróbálás relé és LED nélkül.
// Használat:  node simulator.js [selftest|scenario|demo|fixed|firebase] [--temp=26.3] [--loop]
//             [--no-ws] [--no-mqtt] [--ws=ws://localhost:1880/ws] [--interval=2000]
const fs = require('fs'), os = require('os'), path = require('path');
const args = process.argv.slice(2);
const mode = args.find(a => !a.startsWith('--')) || 'scenario';
const opt = (n, d) => { const a = args.find(x => x.startsWith('--' + n + '=')); return a ? a.split('=')[1] : d; };
const has = n => args.includes('--' + n);
const WS_URL = opt('ws', process.env.WS_URL || 'ws://localhost:1880/ws'), INTERVAL = +opt('interval', 2000);
const T = 'szakdolgozat/sensor/dht22', S = 'szakdolgozat/status', LIMIT = 25.0, HYS = 0.5;
const DB_URL = 'https://szakdolgozat-36eb8-default-rtdb.europe-west1.firebasedatabase.app/';
const sleep = ms => new Promise(r => setTimeout(r, ms));
const need = m => { try { return require(m); } catch { console.error(`Hiányzik a(z) ${m} modul. Telepítés: npm install ws mqtt firebase-admin`); process.exit(1); } };

// Ugyanaz a logika, mint a menets.ino-ban (hiszterézissel)
let relay = false, manual = false;
const CMD = 'szakdolgozat/command';
const control = t => { if (manual) return relay; if (!relay && t > LIMIT) relay = true; else if (relay && t < LIMIT - HYS) relay = false; return relay; };
const leds = () => relay ? '🟢 zöld  ⚫ piros' : '⚫ zöld  🔴 piros';

function selftest() {
  const cases = [[22, 0], [24.9, 0], [25, 0], [25.1, 1], [26, 1], [24.8, 1], [24.5, 1], [24.4, 0], [24.9, 0], [25.1, 1]];
  let bad = 0;
  for (const [t, e] of cases) {
    const r = control(t), ok = r === !!e; if (!ok) bad++;
    console.log(`${ok ? '✅' : '❌'} ${t.toFixed(1)} °C -> relé ${r ? 'BE ' : 'KI '} (várt: ${e ? 'BE' : 'KI'})  ${leds()}`);
  }
  console.log(bad ? `\n❌ ${bad} hiba` : '\n✅ A szabályozási logika rendben van (küszöb: 25 °C, visszakapcsolás: 24,5 °C alatt).');
  process.exit(bad ? 1 : 0);
}

async function run(tempAt) {
  let ws, mq, sent = 0, echo = 0;
  if (!has('no-ws')) {
    const W = need('ws'); ws = new W(WS_URL);
    ws.on('message', m => { try { if (JSON.parse(m).type === 'sensor_data') echo++; } catch {} });
    await new Promise(r => { ws.once('open', r); ws.once('error', e => { console.error('WS hiba:', e.message, '- fut a Node-RED?'); r(); }); });
    if (ws.readyState === 1) console.log('✅ WebSocket csatlakozva:', WS_URL);
  }
  if (!has('no-mqtt')) {
    const M = need('mqtt');
    mq = M.connect('mqtt://broker.emqx.io:1883', { clientId: 'SIM_' + Math.random().toString(16).slice(2, 8), will: { topic: S, payload: 'offline', retain: true, qos: 1 } });
    await new Promise(r => { mq.once('connect', r); mq.once('error', e => { console.error('MQTT hiba:', e.message); r(); }); });
    if (mq.connected) { mq.subscribe(CMD, { qos: 1 }); mq.on('message', (tp, m) => { try { const c = JSON.parse(m); if (c.mode === 'auto') manual = false; else if (c.mode === 'manual' && typeof c.relay === 'boolean') { manual = true; relay = c.relay; } else return; console.log('📥 PARANCS:', c.mode, c.relay ?? ''); } catch {} }); mq.publish(S, 'online', { retain: true }); console.log('✅ MQTT csatlakozva: broker.emqx.io'); }
  }
  const finish = async () => {
    if (ws) console.log(`\nWS: elküldve ${sent}, Node-RED-től visszaérkezett ${echo} ${echo === sent && sent > 0 ? '✅ (a dashboard is ezt kapja)' : '❌ (Deploy-olva van a flow?)'}`);
    if (mq && mq.connected) { mq.publish(S, 'offline', { retain: true }); await sleep(300); }
    process.exit(0);
  };
  process.on('SIGINT', finish);
  for (let i = 0; ; i++) {
    const t = tempAt(i); if (t === null) break;
    const h = +(45 + 5 * Math.cos(i / 10)).toFixed(1), r = control(t);
    const j = JSON.stringify({ type: 'sensor_data', temperature: t, humidity: h, relay: r, mode: manual ? 'manual' : 'auto' });
    console.log(`#${i + 1}  ${t.toFixed(1)} °C | pára ${h} % | relé ${r ? 'BE ' : 'KI '} | ${leds()}`);
    if (ws && ws.readyState === 1) { ws.send(j); sent++; }
    if (mq && mq.connected) mq.publish(T, j);
    await sleep(INTERVAL);
  }
  await sleep(1000); await finish();
}

async function firebaseCheck() {
  const app = need('firebase-admin/app'), db = need('firebase-admin/database');
  const key = JSON.parse(fs.readFileSync(path.join(os.homedir(), '.node-red', 'firebase-key.json'), 'utf8'));
  app.initializeApp({ credential: app.cert(key), databaseURL: DB_URL });
  const day = new Date().toISOString().slice(0, 10);
  const snap = await db.getDatabase().ref(`sensor_logs/ESP32_Nappali/${day}`).limitToLast(5).once('value');
  if (!snap.exists()) { console.log(`❌ Nincs adat a(z) ${day} mappában. Futott a szimulátor / az ESP, és "Firebase kész" a node?`); process.exit(1); }
  console.log(`✅ Legutóbbi bejegyzések (${day}):`); snap.forEach(c => console.log(' ', c.key, JSON.stringify(c.val())));
  process.exit(0);
}

const seq = [22, 23, 24, 24.9, 25.1, 26, 27, 25.5, 24.8, 24.6, 24.4, 23.5, 22.5];
if (mode === 'selftest') selftest();
else if (mode === 'firebase') firebaseCheck();
else if (mode === 'demo') run(i => +(25 + 3 * Math.sin(i * INTERVAL / 1000 / 120 * 2 * Math.PI) + (Math.random() - .5) * .2).toFixed(2));
else if (mode === 'fixed') run(() => +opt('temp', 26));
else run(i => i < seq.length ? seq[i] : (has('loop') ? seq[i % seq.length] : null));
