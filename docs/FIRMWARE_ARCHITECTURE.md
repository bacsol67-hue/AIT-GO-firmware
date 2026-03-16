# AIT-GO Firmware Architektúra

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware teljes architektúráját írja le.

Célja:

- a rendszer moduláris felépítésének rögzítése
- a Core0 és Core1 feladatkörök szétválasztása
- a hálózati működés (Trainer / Client mód) definiálása
- a firmware fejlesztési irányainak dokumentálása

A dokumentum a fejlesztők számára készült.

---

# 2. Rendszer áttekintés

Az AIT-GO egy ESP32 alapú hordozható auditív tréning eszköz.

Fő komponensek:

- M5Stack Core2
- M5Stack Audio Module (ES8388 codec)
- MicroSD kártya
- LittleFS belső flash
- WiFi kapcsolat
- Web alapú tréner felület
- MQTT kommunikáció kliens módban

A firmware két CPU magot használ.

---

# 3. CPU magok szerepe

## Core0 – Audio feldolgozás

Feladatai:

- WAV dekódolás
- DSP feldolgozás
- LP/HP szűrő váltás
- notch szűrők
- FFT számítás
- I2S kimenet
- fejhallgató / hangszóró routing
- prompt hangok lejátszása

Az audio feldolgozás real-time működésű.

A Core0 kizárólag audio feladatokat végez.

---

## Core1 – Alkalmazási logika

Feladatai:

- UI rajzolás
- érintés kezelés
- tréning protokoll állapotgép
- WiFi kezelés
- Web szerver
- MQTT kommunikáció
- konfiguráció kezelés
- naplózás
- időkezelés

A Core1 irányítja az eszköz működését.

---

# 4. Firmware rétegek

A firmware több logikai rétegből épül fel.

---

# 5. Modulok

## main

Feladata:

- firmware inicializálás
- modulok indítása
- taskok létrehozása
- rendszer indulási folyamat

---

## state

Globális runtime állapot.

Példák:

- aktuális kliens
- protokoll állapot
- hangerő offset
- fejhallgató állapot
- tréning állapot

Minden modul ezt az állapotot olvassa.

---

## protocol

A terápiás protokoll állapotgépe.

Fő állapotok:

- STATE_IDLE
- STATE_READY
- STATE_PLAYING
- STATE_PAUSED
- PROTO_GATE_WAIT_3H
- PROTO_GATE_DAILY_LIMIT
- PROTO_GATE_DONE
- PROTO_GATE_NO_HEADPHONE

Feladata:

- blokk indítás
- blokk lezárás
- log frissítés
- promptok indítása

---

## ui

Feladata:

- kijelző rajzolás
- státusz ikonok
- visszaszámláló
- FFT grafikon
- érintés kezelése

---

## web

Tréner webes konfigurációs felülete.

Funkciók:

- kliens adatbázis kezelése
- tréningterv szerkesztése
- audiogram bevitel
- kalibráció
- tréning aktiválása

A Web UI csak TRAINER módban aktív.

---

## wifi_manager

WiFi kapcsolódás kezelése.

Feladatai:

- hálózat keresés
- csatlakozás
- AP provisioning
- role kezelés

---

## mqtt

MQTT kommunikáció.

Csak CLIENT módban aktív.

Feladatai:

- telemetria küldése
- események publikálása
- parancs fogadás

---

## telemetry

Runtime státusz JSON generálása.

Példák:

- device status
- network status
- training events

---

## device_identity

Az eszköz azonosító modulja.

Feladata:

- sorozatszám generálás
- AP SSID generálás
- MQTT device ID generálás

Az SN az ESP32 eFuse MAC címéből származik.

---

## storage

Konfiguráció és adatok kezelése.

Fájlok:

LittleFS:

/config.json
/clients.json
/logs/
/calibration.json


SD kártya:

/musics/
/prompts/


---

# 6. Audio pipeline

Az audio feldolgozás Core0-n történik.

Folyamat:
SD WAV fájl
↓
WAV dekóder
↓
DSP lánc

LP/HP váltó
crossfade
soft clip
headroom
notch filterek

↓

FFT számítás
↓
I2S driver
↓
ES8388 codec
↓
Fejhallgató


---

# 7. Parancs kommunikáció

A Core1 és Core0 közötti kommunikáció FreeRTOS queue-n keresztül történik.

AudioCommand queue.

Parancsok:

- PLAY
- PAUSE
- STOP
- SET_VOLUME
- SET_NOTCH
- PLAY_PROMPT

---

# 8. Hálózati működés

Az eszköz három üzemmódot támogat.

## TRAINER mód

Cél:

eszköz konfigurálása.

Szolgáltatások:

Web UI: aktív  
MQTT: tiltott

WiFi:

trainer_ssid

Ha a hálózat nem érhető el:

AP provisioning indul.

---

## CLIENT mód

Cél:

tréning végrehajtása.

Szolgáltatások:

MQTT: aktív  
Web UI: tiltott

WiFi:

client_ssid

---

## OFFLINE mód

WiFi kikapcsolva.

MQTT kikapcsolva.

---

# 9. WiFi provisioning

Az eszköz WiFi konfigurációja AP módban történik.

AP SSID formátum:


AIT-GO-{SN}


Példa:


AIT-GO-1A2B3C4D


AP jelszó:


aitgo-setup


Elérés:


http://192.168.4.1


A konfiguráció a következő adatokat menti:

- eszköz mód
- WiFi SSID
- WiFi password

Mentési hely:


/config.json


---

# 10. MQTT architektúra

MQTT csak CLIENT módban aktív.

Topic struktúra:


aitgo/{device_sn}/status/runtime
aitgo/{device_sn}/status/network
aitgo/{device_sn}/event/training
aitgo/{device_sn}/event/system
aitgo/{device_sn}/cmd/request
aitgo/{device_sn}/cmd/set
aitgo/{device_sn}/reply


---

# 11. Telemetria

Runtime státusz publikálás:

5 másodperc.

Heartbeat:

300 másodperc.

Küldött adatok:

- device_sn
- firmware_version
- protocol_state
- active_client
- completed_blocks
- headphone_state
- volume_offset
- timestamp

---

# 12. Adattárolás

## LittleFS


/config.json
/clients.json
/calibration.json
/logs/


## SD kártya


/musics/


zenefájlok


/prompts/


hangjelzések

---

# 13. Fejlesztési irányok

Tervezett fejlesztések:

- Bluetooth provisioning
- OTA firmware frissítés
- központi dashboard
- diagnosztikai telemetria
- CoreS3 port

---

# 14. Tervezési alapelvek

Az AIT-GO firmware fejlesztése során a következő alapelvek érvényesek:

- audio feldolgozás külön CPU magon
- UI és hálózat külön CPU magon
- egyetlen audio pipeline
- szerepkör alapú hálózati működés
- stabil SN alapú eszközazonosítás