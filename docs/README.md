# AIT-GO™

Auditív feldolgozást segítő tréning eszköz

AIT-GO egy hordozható, ESP32 alapú tréning eszköz, amely a Berard-féle
Auditory Integration Training (AIT) módszerre alapozva, de saját protokolt alkalmazva készült.

A rendszer célja, hogy stabil, hordozható és hálózatba kapcsolható
tréningeszközt biztosítson AIT-GO trénerek számára.

---

# Fő jellemzők

- ESP32 alapú beágyazott rendszer
- valós idejű audio DSP pipeline
- notch szűrők a tréninghez
- fejhallgató-alapú audio kimenet
- WiFi kommunikáció
- MQTT telemetria
- tréning protokoll kezelése
- érintőképernyős felület
- webes konfiguráció

---

# Hardver platform

AIT-GO a következő M5Stack modulokra épül:


M5Stack Core2
M5Stack Audio Module (ES8388 codec)
M5GO-BOTTOM2
microSD kártya
3.5 mm fejhallgató


---

# Rendszer architektúra

A firmware két CPU magra osztja a feladatokat.

### Core0

audio pipeline
DSP
I2S output


### Core1

UI
WiFi
MQTT
training protocol
web server


Ez biztosítja a stabil audio működést még hálózati aktivitás mellett is.

---

# Audio pipeline

Az audio jelút:


SD card
↓
WAV decoder
↓
DSP pipeline
↓
notch filters
↓
soft clip
↓
I2S
↓
ES8388 DAC
↓
headphones


A DSP pipeline célja a Berard AIT tréninghez szükséges
dinamikus hangfeldolgozás biztosítása.

---

# Training protocol

Az AIT-GO a klasszikus AIT tréning struktúrát követi:


20 blokk
2 × 30 perc / nap
10 nap


A firmware kezeli:

- blokk időzítést
- napi limitet
- kötelező szüneteket
- tréning naplózást

---

# WiFi működés

Az eszköz három hálózati módot támogat.

### Provisioning mód

AITGO-XXXX AP


Cél:

WiFi konfiguráció.

---

### Trainer mód


web UI elérhető


Funkciók:

- konfiguráció
- kliens kezelés
- kalibráció

---

### Client mód


MQTT aktív
web UI tiltott


Cél:

- telemetria küldése
- távoli felügyelet

---

# MQTT kommunikáció

Az eszköz MQTT kapcsolatot használ telemetriára.

Példa topic struktúra:


aitgo/<device_id>/telemetry
aitgo/<device_id>/command


Telemetria tartalom:


runtime status
training state
network state


---

# Projekt struktúra


src/
firmware source code

data/
web UI files

docs/
teljes rendszer dokumentáció

docs/diagrams/
architektúra diagramok

platformio.ini
build konfiguráció


---

# Dokumentáció

A teljes dokumentáció a `docs` könyvtárban található.

Fontosabb fájlok:


docs/INDEX.md
docs/SYSTEM_ARCHITECTURE.md
docs/FIRMWARE_ARCHITECTURE.md
docs/HARDWARE_ARCHITECTURE.md
docs/AUDIO_PIPELINE.md
docs/WIFI_MANAGER.md
docs/MQTT_PROTOCOL.md
docs/TRAINING_STATE_MACHINE.md
docs/TEST_PLAN.md
docs/RELEASE_CHECKLIST.md
docs/TROUBLESHOOTING_GUIDE.md
docs/SECURITY_MODEL.md


Az `INDEX.md` a dokumentáció fő belépési pontja.

---

# Fejlesztési környezet

A firmware PlatformIO-val épül.

Szükséges eszközök:


VSCode
PlatformIO
ESP32 toolchain


Fordítás:


platformio run


Firmware feltöltés:


platformio run -t upload


---

# Projekt állapot

A dokumentáció a cél architektúrát írja le.

Néhány modul még fejlesztés alatt áll:


notch DSP
device identity modul
telemetry modul
wifi role model


A fejlesztési terv a következő fájlban található:


docs/FIRMWARE_ROADMAP_2026.md


---

# Licenc

A projekt jelenleg belső fejlesztés alatt áll.

---

# Kapcsolat

AIT-GO fejlesztés és dokumentáció  
2026