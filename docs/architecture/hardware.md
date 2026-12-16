# Hardver: BOM és bekötés

## BOM
| Alkatrész | Típus | Menny. | Szerep |
|---|---|---|---|
| Fejlesztőpanel | ESP32-C3 Super Mini | 1 | IoT végpont |
| Szenzor | DHT22 | 1 | hőmérséklet és páratartalom |
| Relé modul | HL-52S, 2 csatornás, 5 V (SRD-05VDC) | 1 | aktuátor kapcsolása (1 csatorna használt) |
| LED | zöld, piros | 2 + 2 | relé BE / KI jelzés |
| Ellenállás | 220–330 Ω | 2 | LED áramkorlátozás |
| Próbapanel, jumper vezetékek, USB-C adatkábel | – | – | építés, tápellátás |

## GPIO-kiosztás
| Funkció | GPIO | Bekötés |
|---|---|---|
| DHT22 adat | 10 | DHT OUT |
| Relé IN1 | 3 | relé modul IN1 (active-LOW) |
| Zöld LED | 4 | GPIO → ellenállás → LED+ ; LED– → GND |
| Piros LED | 1 | GPIO → ellenállás → LED+ ; LED– → GND |
| Táp | 3V3 → DHT VCC; 5V → relé Vcc; GND közös | |

## Tápellátás és biztonság
- Táp: USB-C, 5 V; a relé modul tekercse az ESP 5 V pinjéről táplált (sárga jumper a Vcc–JD-VCC fejlécen).
- A relé kapcsolt oldalára (COM/NO) **csak kis feszültségű terhelést** köss a bemutatón; hálózati feszültséghez érintésvédelmi ismeret kell.
- A relé lábát kikapcsoláskor lebegtetjük (3,3 V-os logika, 5 V-os modul).

Részletes soronkénti bekötés: [`bekotes.xlsx`](../images/bekotes.xlsx). Fotó a megépített prototípusról: `docs/images/` 🔜 (töltsd fel).
