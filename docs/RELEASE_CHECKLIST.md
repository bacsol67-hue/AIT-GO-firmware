# AIT-GO Firmware Release Checklist

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum a firmware kiadás előtti ellenőrzési lépéseket tartalmazza.

Célja:

- stabil firmware release biztosítása
- regressziók elkerülése
- demo vagy tréner használat előtti ellenőrzés
- hibás firmware kiadásának megakadályozása

A checklist minden release előtt végigfuttatandó.

---

# 2. Release típusok

A checklist különböző release típusokra alkalmazható.

## 2.1 Demo firmware

Cél:

- bemutató
- tréner teszt

Elvárás:


stabil audio
stabil UI


---

## 2.2 Beta firmware

Cél:


tesztelés
funkciók validálása


Lehetnek kisebb hibák.

---

## 2.3 Production firmware

Cél:


kliens használat
tréning futtatás


Követelmény:


maximális stabilitás


---

# 3. Build ellenőrzés

## 3.1 Fordítás

A firmware hibamentesen fordul.

Ellenőrizendő:


platformio run


Nem lehet:


compile error
linker error


Figyelmeztetések minimalizálandók.

---

## 3.2 Upload sebesség

Ellenőrizendő:


upload_speed = 460800


Ez a stabil flash írás miatt szükséges.

---

## 3.3 Verziószám

A firmware verzió frissítve legyen.

Példa:


v0.3.1


Verzió megjelenik:


boot screen
web UI
telemetry


---

# 4. Boot teszt

## 4.1 Indulás

Firmware indulás:


reset után


Elvárt:


boot screen
nincs crash


---

## 4.2 Storage mount

Ellenőrizni:


LittleFS mount
SD mount


Hibajelzés jelenjen meg ha hiányzik.

---

## 4.3 Device identity

Boot során ellenőrizni:


serial number
MAC address
AP SSID


Példa:


AITGO-A1B2C3D4


---

# 5. Audio rendszer teszt

Az AIT-GO legkritikusabb része.

---

## 5.1 Audio pipeline

Tesztelendő:


zene lejátszás


Nem lehet:


pattanás
akadó hang
random drop


---

## 5.2 Crossfade

LP/HP váltás:


nem okozhat click hangot


---

## 5.3 Headroom

Teszt:


max hangerő


Elvárt:


nincs clipping


---

## 5.4 Soft clip

Teszt:


túlvezérlés


Elvárt:


kontrollált torzítás


---

## 5.5 Headphone detect

Ellenőrizni:


fejhallgató nélkül nem indul tréning


Gate:


PROTO_GATE_NO_HEADPHONE


---

# 6. DSP funkciók

## 6.1 Notch filter

Tesztelendő:


notch frekvencia aktiválás


Ellenőrizni:


DSP pipeline alkalmazza


---

## 6.2 Volume offset

Teszt:


kalibráció


Elvárt:


helyes hangerő


---

## 6.3 FFT

Teszt:


UI spektrum


Elvárt:


nem befolyásolja audio pipeline


---

# 7. UI teszt

## 7.1 Képernyő állapotok

Ellenőrizni:


boot
idle
training
pause
finish


---

## 7.2 Touch működés

Teszt:


play
pause
resume


---

## 7.3 Időzítés

Teszt:


30 perc blokk


Elvárt:


pontos visszaszámlálás


---

# 8. Training protocol teszt

## 8.1 Gate logika

Tesztelendő:


no headphone
daily limit
3h pause


---

## 8.2 Log frissítés

Teszt:


blokk vége


Ellenőrizni:


logs/<client>.json


---

## 8.3 Blokkszámláló

Teszt:


10 nap
20 blokk


---

# 9. WiFi rendszer teszt

## 9.1 Trainer mód

Teszt:


trainer_ssid


Elvárt:


web UI elérhető


---

## 9.2 Client mód

Teszt:


client_ssid


Elvárt:


MQTT aktív
web tiltott


---

## 9.3 Provisioning

Teszt:


új eszköz


Elvárt:


AP SSID
AITGO-XXXX


---

# 10. MQTT teszt

## 10.1 Broker kapcsolat

Teszt:


connect


---

## 10.2 Telemetria

Payload tartalmazza:


runtime
training
network


---

## 10.3 Parancs fogadás

Teszt:


pause
resume


---

# 11. Storage teszt

## 11.1 LittleFS

Tesztelendő:


config.json
clients.json
calibration.json
logs


---

## 11.2 SD kártya

Teszt:


musics
prompts


---

# 12. Stabilitás teszt

## 12.1 Hosszú futás

Teszt:


2+ óra


Elvárt:


nincs reset


---

## 12.2 Heap

Monitorozni:


free heap


Nem csökkenhet folyamatosan.

---

## 12.3 WiFi reconnect

Teszt:


router restart


Elvárt:


reconnect


---

# 13. Biztonsági ellenőrzések

## 13.1 Web UI

Csak trainer módban elérhető.

---

## 13.2 Client firmware

Nem enged:


config módosítás


---

## 13.3 Factory reset

Teszt:


touch gesture


---

# 14. Git release

Firmware kiadás előtt:


git commit
git tag
release notes


Példa:


v0.3.0-demo


---

# 15. Release csomag

A release tartalmazza:


firmware.bin
release notes
version
build date


---

# 16. Release notes

Tartalmazza:


változások
hibajavítások
új funkciók


---

# 17. Utolsó manuális ellenőrzés

A release előtt ellenőrizni:


boot
audio
training
wifi
mqtt
web
logs


Ha minden rendben:


release OK


---

# 18. Összefoglalás

A checklist biztosítja:

- stabil firmware kiadás
- regressziók elkerülése
- megbízható tréning működés
- dokumentált release folyamat

Ez különösen fontos egy terápiás eszköz esetében.