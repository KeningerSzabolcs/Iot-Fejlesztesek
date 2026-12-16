# Tesztjegyzőkönyv


A rendszer helyi szabályozását valós hardveren teszteltem. A környezet: ESP32-C3 Super Mini fejlesztőpanel, DHT22 hőmérséklet- és páratartalom-érzékelő, HL-52S relé modul, egy zöld és egy piros LED. A panelt USB-ről tápláltam.

25 °C alatt a relé ki volt kapcsolva, és a piros LED világított. Ezután a szenzort felmelegítettem 25 °C fölé. Amikor a hőmérséklet átlépte a küszöböt, a relé bekapcsolt (a kattanás hallható volt), a zöld LED kigyulladt, a piros pedig kialudt. Ezután hagytam lehűlni a szenzort. Amikor a hőmérséklet 25 °C alá ment (a program a visszakapcsolást 24,5 °C alatt végzi, hogy a relé ne kattogjon a határérték körül), a relé kikapcsolt, a piros LED újra felvillant, a zöld pedig kialudt.

A viselkedés mindkét irányban a tervezett volt: 25 °C fölött a relé be van kapcsolva és a zöld LED világít, 25 °C alatt a relé ki van kapcsolva és a piros LED világít. Eltérést nem tapasztaltam.


