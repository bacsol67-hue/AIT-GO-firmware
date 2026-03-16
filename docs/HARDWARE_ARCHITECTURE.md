# AIT-GO Hardware Architecture

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO eszköz hardver architektúráját írja le.

Célja:

- a firmware fejlesztés támogatása
- a hardver modulok közötti kapcsolatok dokumentálása
- a perifériák és buszok áttekintése
- szerviz és karbantartás segítése

---

# 2. Hardver platform

Az AIT-GO rendszer az alábbi M5Stack modulokra épül.

Fő komponensek:


M5Stack Core2
M5Stack Audio Module
M5GO-BOTTOM2
microSD kártya
fejhallgató


---

# 3. Fő rendszer komponensek

## 3.1 M5Stack Core2

A rendszer központi egysége.

Fő elemek:


ESP32-D0WDQ6
WiFi + Bluetooth
PSRAM
LCD érintőkijelző
AXP192 power management


Feladatok:


UI
WiFi
MQTT
protocol
training logic


---

## 3.2 M5Stack Audio Module

Az audio feldolgozást végzi.

Fő komponens:


ES8388 audio codec


Funkciók:


DAC
ADC
headphone driver
I2S interfész


---

## 3.3 M5GO-BOTTOM2

Az alsó modul biztosítja:


akkumulátor
GPIO kivezetések
motor driver
extra perifériák


Az AIT-GO rendszerben főként a mechanikai integráció miatt használatos.

---

# 4. ESP32 perifériák

Az ESP32 több perifériát használ.

## Használt perifériák


I2S
I2C
SPI
WiFi
PSRAM


---

# 5. I2S audio busz

Az audio adat az ESP32 és az ES8388 között I2S buszon halad.

### I2S szerepe


digitális audio adat


---

## I2S pin kiosztás

Tipikus konfiguráció:


BCLK
LRCK
DATA


Példa pin mapping:


BCLK -> GPIO 19
LRCK -> GPIO 27
DATA -> GPIO 2


---

# 6. I2C busz

Az I2C busz az alábbi eszközöket kezeli.


ES8388 codec
AXP192 power management
touch controller


I2C feladat:


codec konfiguráció
power management
headphone detect


---

# 7. Audio jelút

Az AIT-GO audio pipeline az alábbi fizikai úton halad.


SD card
↓
ESP32 audio decoder
↓
DSP pipeline
↓
I2S bus
↓
ES8388 DAC
↓
headphone amplifier
↓
fejhallgató


---

# 8. Fejhallgató rendszer

Az audio kimenet fejhallgatón keresztül történik.

### Fejhallgató jellemzők


32–80 Ohm
3.5 mm jack
stereo


---

## Headphone detect

Az eszköz érzékeli a fejhallgató csatlakoztatását.

Funkció:


tréning csak csatlakoztatott fejhallgatóval indul


A jel az I2C buszon keresztül érkezik.

---

# 9. Tároló rendszer

Az AIT-GO kétféle tárolót használ.

## 9.1 LittleFS

Belső flash fájlrendszer.

Tárolja:


config.json
clients.json
calibration.json
logs


---

## 9.2 microSD

Külső tároló.

Tárolja:


zene fájlok
prompt hangok


---

# 10. Power rendszer

Az energiaellátást az AXP192 kezeli.

Feladatok:


battery management
voltage regulation
power monitoring


---

# 11. WiFi rendszer

Az ESP32 beépített WiFi modult használ.

Funkciók:


trainer network kapcsolat
client network kapcsolat
MQTT kommunikáció
web UI


---

# 12. Touch interface

A Core2 érintőkijelzőt használ.

Feladat:


UI vezérlés
tréning indítás
pause
resume


---

# 13. Fizikai csatlakozók

Az eszköz csatlakozói:


USB-C
3.5 mm jack
microSD slot


---

# 14. Mechanikai integráció

Az AIT-GO eszköz a három modulból álló stack:


Core2
Audio Module
GO-BOTTOM2


Ezek egy védő keretbe kerülnek.

A keret célja:


csatlakozók védelme
ütésvédelem
esztétika


---

# 15. Hardver korlátok

A platform korlátai:


ESP32 CPU
I2S buffer méret
SD sebesség


Ez hatással lehet:


audio pipeline stabilitás
DSP számítás


---

# 16. Hardver diagnosztika

A firmware boot során ellenőrzi:


SD kártya
audio codec
storage


Hiba esetén:


UI hibaüzenet


---

# 17. Összefoglalás

Az AIT-GO hardver architektúra:


ESP32 alapú
I2S audio pipeline
I2C vezérlés
SD alapú audio tárolás
WiFi kommunikáció


A hardver célja:


stabil audio lejátszás
megbízható tréning futtatás


---

# 18. Kapcsolódó dokumentumok


SYSTEM_ARCHITECTURE.md
AUDIO_PIPELINE.md
DEVICE_IDENTITY.md
SECURITY_MODEL.md

💡 Fontos megjegyzés

Most az AIT-GO projekt dokumentációja már tartalmaz:

firmware architektúra

hardver architektúra

audio pipeline

wifi manager

mqtt protokoll

provisioning rendszer

state machine

security modell

teszt terv

release checklist

troubleshooting guide