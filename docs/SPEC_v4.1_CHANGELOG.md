# AIT-GO Spec v4.1 módosítási jegyzék

Verzió: 1.0  
Dátum: 2026-03  
Érintett dokumentum: AIT-GO Spec v4.1  

---

# 1. A módosítás célja

A v4.1 specifikáció frissítése a firmware jelenlegi fejlesztési állapota alapján.

Az alábbi új architektúra elemek kerültek definiálásra:

- role-alapú WiFi működés
- provisioning rendszer
- MQTT telemetria protokoll
- globális state modell
- egységes audio pipeline
- stabil device identity rendszer
- dual-core architektúra dokumentálása

A módosítás célja:

- a specifikáció és a firmware közötti konzisztencia biztosítása
- a végleges firmware architektúra rögzítése
- a jövőbeli fejlesztések alapjának megteremtése

---

# 2. Új fejezetek a specifikációban

Az alábbi teljesen új fejezeteket szükséges beilleszteni.

## 2.1 System Architecture

Új fejezet.

Forrás dokumentum:


docs/SYSTEM_ARCHITECTURE.md


Tartalom:

- teljes rendszer blokkdiagram
- hardware + firmware rétegek
- Core0 / Core1 szétválasztás
- hálózati topológia
- adatáramlások

---

## 2.2 System State Model

Új fejezet.

Forrás:


docs/SYSTEM_STATE_MODEL.md


Leírja:

- runtime_state
- network_state
- training_state
- audio_state

Ez lesz a firmware **központi állapotmodellje**.

---

## 2.3 Audio Processing Architecture

Új fejezet.

Forrás:


docs/AUDIO_PIPELINE.md


Tartalmazza:

- DSP pipeline
- LP/HP switching
- crossfade
- notch filter architektúra
- soft clipping
- FFT megjelenítés

---

## 2.4 WiFi Role Architecture

Új fejezet.

Forrás:


docs/WIFI_MANAGER.md


Leírja:


TRAINER mode
CLIENT mode
OFFLINE mode


---

## 2.5 Provisioning System

Új fejezet.

Forrás:


docs/PROVISIONING_UI.md


Tartalom:

- AP provisioning
- WiFi konfiguráció
- tréner setup
- kliens setup

---

## 2.6 Device Identity System

Új fejezet.

Forrás:


docs/DEVICE_IDENTITY.md


Tartalmazza:

- SN generálás
- AP SSID generálás
- MQTT client ID

---

## 2.7 MQTT Communication Protocol

Új fejezet.

Forrás:


docs/MQTT_PROTOCOL.md


Tartalom:

- telemetria payload
- topic struktúra
- események
- válaszok

---

## 2.8 Boot Process

Új fejezet.

Forrás:


docs/BOOT_FLOW.md


Leírja:

- indulási sorrend
- provisioning trigger
- role meghatározás
- hálózat indítása

---

# 3. Módosítandó meglévő fejezetek

A v4.1 specifikáció több meglévő fejezete is módosítást igényel.

---

# 3.1 Hardware platform

Bővítendő:


ESP32 dual core használat
Core0 → audio
Core1 → application


Új rész:


Real-time audio processing dedicated CPU core-on fut


---

# 3.2 Audio rendszer

Kiegészítendő:


LP/HP crossfade
notch filter pipeline
soft clip protection
headroom scaling


Új követelmény:


Audio pipeline nem használhat heap allokációt


---

# 3.3 Training protocol

Frissíteni szükséges a state machine alapján.

Forrás:


TRAINING_STATE_MACHINE.md


Új gate típusok:


PROTO_GATE_NO_HEADPHONE
PROTO_GATE_WAIT_3H
PROTO_GATE_DAILY_LIMIT
PROTO_GATE_DONE


---

# 3.4 Storage struktúra

Frissítendő fájlstruktúra.

LittleFS:


/config.json
/clients.json
/calibration.json
/logs/


SD:


/musics/
/prompts/


---

# 3.5 Network architecture

Teljesen új struktúra.

Régi modell:


single wifi


Új modell:


role based wifi


---

## Trainer mód


WiFi: trainer_ssid
Web UI: enabled
MQTT: disabled


---

## Client mód


WiFi: client_ssid
Web UI: disabled
MQTT: enabled


---

## Offline mód


WiFi: off
MQTT: off
local training only


---

# 3.6 Device identification

Új SN rendszer.

SN generálás:


prefix + MAC


Példa:


AITGO-A1B2C3D4


Ez biztosítja:

- egyedi azonosítás
- AP név generálás
- MQTT ID generálás

---

# 3.7 Web interface

Frissítés:

Web UI **csak TRAINER módban aktív**.

Kliens mód:


HTTP server disabled


---

# 3.8 MQTT integráció

Új telemetria rendszer.

Kliens eszköz:


publish telemetry
receive commands


Tréner eszköz:


MQTT disabled


---

# 4. Új követelmények

Az új architektúra alapján az alábbi követelmények kerülnek bevezetésre.

---

## 4.1 Determinisztikus audio

Audio pipeline:


no malloc
no blocking IO
no mutex


---

## 4.2 Role based network

Az eszköz működése **minden esetben role alapján történik**.

---

## 4.3 Provisioning always available

Az eszköz provisioning módja **mindig elérhető**.

Trigger:


boot gesture
config hiány


---

## 4.4 Local training independence

A tréning működése **nem függ a hálózattól**.

---

# 5. Dokumentáció struktúra

A specifikáció mellékleteként az alábbi fájlok szerepelnek.


SYSTEM_ARCHITECTURE.md
SYSTEM_STATE_MODEL.md
AUDIO_PIPELINE.md
TRAINING_STATE_MACHINE.md
WIFI_MANAGER.md
MQTT_PROTOCOL.md
DEVICE_IDENTITY.md
PROVISIONING_UI.md
BOOT_FLOW.md


---

# 6. Firmware implementációs hatás

A módosítások hatása a firmware-re:

- stabil dual-core architektúra
- role alapú hálózati működés
- provisioning rendszer
- telemetria képes kliens eszközök
- egységes audio pipeline

---

# 7. Verzió frissítés

A specifikáció frissített verziója:


AIT-GO Spec v4.2


A v4.2 tartalmazza a teljes firmware architektúrát.

---

# 8. Összefoglalás

A v4.1 → v4.2 módosítások célja:

- a firmware architektúra rögzítése
- a hálózati működés formalizálása
- az audio pipeline dokumentálása
- a provisioning rendszer bevezetése
- az MQTT telemetria integrálása

A frissítés után a specifikáció teljes mértékben lefedi a jelenlegi AIT-GO firmware működését.