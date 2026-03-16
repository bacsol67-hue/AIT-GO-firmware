# AIT-GO Firmware Test Plan

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum meghatározza az AIT-GO firmware tesztelési stratégiáját.

Célja:

- a firmware stabil működésének validálása
- regressziók felismerése
- új funkciók ellenőrzése
- release előtti ellenőrzés támogatása

A tesztterv három fő tesztkategóriát tartalmaz:


unit teszt
integrációs teszt
rendszerteszt


---

# 2. Tesztkörnyezet

A tesztek az alábbi hardver konfiguráción futnak.

Hardver:


M5Stack Core2
M5Stack Audio Module
M5GO-BOTTOM2
MicroSD kártya
fejhallgató


Firmware build:


PlatformIO
ESP32 Arduino core


Teszt eszközök:


serial monitor
WiFi router
MQTT broker
web browser


---

# 3. Tesztkategóriák

## 3.1 Unit teszt

Cél:


modulonkénti működés ellenőrzése


Példák:

- device_identity
- telemetry payload
- storage JSON parsing

---

## 3.2 Integrációs teszt

Cél:


modulok együttműködésének tesztelése


Példák:

- protocol + audio
- wifi + mqtt
- web + storage

---

## 3.3 Rendszerteszt

Cél:


teljes eszköz működésének validálása


Példák:

- tréning futtatása
- provisioning
- telemetria

---

# 4. Boot tesztek

## Test ID


BOOT-01


Leírás:


hideg indítás


Lépések:

1. eszköz reset
2. boot folyamat figyelése

Elvárt eredmény:


boot screen
nincs crash


---

## Test ID


BOOT-02


Leírás:


LittleFS mount


Elvárt:


storage elérhető


---

## Test ID


BOOT-03


Leírás:


SD kártya mount


Elvárt:


music fájlok elérhetők


---

# 5. Device identity tesztek

## Test ID


ID-01


Leírás:


serial number generálás


Elvárt:


SN MAC-ből generálódik


---

## Test ID


ID-02


Leírás:


AP SSID generálás


Elvárt:


AITGO-XXXX


---

## Test ID


ID-03


Leírás:


MQTT client ID


Elvárt:


egyedi azonosító


---

# 6. Audio pipeline tesztek

## Test ID


AUD-01


Leírás:


WAV lejátszás


Elvárt:


folyamatos zene


---

## Test ID


AUD-02


Leírás:


LP/HP crossfade


Elvárt:


nincs pattanás


---

## Test ID


AUD-03


Leírás:


notch filter aktiválás


Elvárt:


DSP pipeline alkalmazza


---

## Test ID


AUD-04


Leírás:


soft clip működés


Elvárt:


nincs digitális clipping


---

## Test ID


AUD-05


Leírás:


fejhallgató érzékelés


Elvárt:


tréning nem indul fejhallgató nélkül


---

# 7. UI tesztek

## Test ID


UI-01


Leírás:


boot képernyő


Elvárt:


verzió
SN
MAC


---

## Test ID


UI-02


Leírás:


touch input


Teszt:


play / pause


---

## Test ID


UI-03


Leírás:


FFT spektrum


Elvárt:


reagál az audio jelre


---

# 8. Training protocol tesztek

## Test ID


TRN-01


Leírás:


tréning indítás


Elvárt:


audio indul
timer indul


---

## Test ID


TRN-02


Leírás:


30 perces blokk


Elvárt:


pontos időzítés


---

## Test ID


TRN-03


Leírás:


daily limit


Elvárt:


napi limit betartása


---

# 9. WiFi tesztek

## Test ID


NET-01


Leírás:


trainer mód


Elvárt:


web UI elérhető


---

## Test ID


NET-02


Leírás:


client mód


Elvárt:


MQTT aktív
web tiltva


---

## Test ID


NET-03


Leírás:


provisioning


Elvárt:


AP indul


---

# 10. MQTT tesztek

## Test ID


MQTT-01


Leírás:


broker kapcsolat


Elvárt:


connect OK


---

## Test ID


MQTT-02


Leírás:


telemetria publish


Payload tartalmazza:


runtime
network
training


---

# 11. Storage tesztek

## Test ID


STO-01


Leírás:


config betöltés


---

## Test ID


STO-02


Leírás:


client log mentés


---

# 12. Stabilitási tesztek

## Test ID


STAB-01


Leírás:


2 órás futás


Elvárt:


nincs reset


---

## Test ID


STAB-02


Leírás:


heap monitor


Elvárt:


nincs memóriaszivárgás


---

## Test ID


STAB-03


Leírás:


wifi reconnect


Elvárt:


automatikus reconnect


---

# 13. Teszt automatizálás (jövő)

Lehetséges jövőbeli fejlesztések:


MQTT teszt script
automatikus log elemzés
CI build teszt


---

# 14. Teszt jelentés

Minden teszt után készül:


teszt log
hibalista
javítási feladat


---

# 15. Teszt sikerességi kritérium

Firmware akkor tekinthető stabilnak, ha:


audio pipeline stabil
nincs crash
wifi reconnect működik
tréning logika hibátlan


---

# 16. Összefoglalás

A tesztterv célja, hogy az AIT-GO firmware:

- megbízható
- stabil
- reprodukálható módon tesztelhető legyen

Ez különösen fontos egy terápiás rendszer esetében.