# AIT-GO Firmware Roadmap 2026

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Roadmap célja

Ez a dokumentum meghatározza az AIT-GO firmware fejlesztésének következő lépéseit.

Cél:

- stabil firmware release elérése
- architektúra véglegesítése
- hibák megszüntetése
- hálózati funkcionalitás bevezetése
- terápiás funkciók teljes implementációja

A roadmap a jelenlegi **demo firmware állapotból indul**.

---

# 2. Fejlesztési fázisok

A firmware fejlesztés négy fő fázisra oszlik.


Phase 1 – Stabilitás
Phase 2 – Hálózat
Phase 3 – Terápiás DSP
Phase 4 – Produkciós firmware


---

# 3. Phase 1 – Stabilitás (kritikus)

Ez a fázis a jelenlegi firmware stabilizálásáról szól.

Cél:


stabil audio
stabil UI
nincs random reset
determinista működés


---

## 3.1 Upload sebesség

Jelenlegi:


921600


Spec szerint:


460800


Teendő:


platformio.ini módosítás


---

## 3.2 AudioTask stack

Jelenlegi:


12288


Szükséges:


77728


Teendő:


audioTask stack növelése


---

## 3.3 Heap fragmentáció

Probléma:


DynamicJsonDocument


Teendő:


StaticJsonDocument használata


Elsősorban:


web.cpp
mqtt.cpp


---

## 3.4 Prompt rendszer egységesítés

Jelenlegi:


prompt_player.cpp
prompts.cpp


Teendő:


egyetlen audio pipeline


Előny:


nincs késleltetés
nincs codec konfliktus


---

## 3.5 Headphone detect visszaállítás

Jelenlegi demo patch:


always true


Teendő:


I2C headphone detect


Cím:


0x33


Regiszter:


0x20


---

## Phase 1 végeredmény


stabil zene
stabil UI
stabil boot


---

# 4. Phase 2 – Hálózati architektúra

Ez a fázis a role-alapú WiFi működést vezeti be.

---

## 4.1 WiFi role modell

Bevezetendő módok:


TRAINER
CLIENT
OFFLINE


---

## 4.2 Provisioning

Provisioning szükséges:


új eszköz
wifi csere
factory reset


Mechanizmus:


AP + captive portal


SSID példa:


AITGO-XXXX


---

## 4.3 Web UI korlátozás

Trainer módban:


web enabled


Client módban:


web disabled


---

## 4.4 MQTT telemetria

Client mód:


publish
receive commands


Trainer mód:


MQTT disabled


---

## Phase 2 végeredmény


stabil wifi
stabil provisioning
telemetria


---

# 5. Phase 3 – Terápiás DSP

Ez a fázis a terápiás algoritmusok teljes implementációja.

---

## 5.1 Notch szűrők

Jelenlegi állapot:


parancs fogadva
DSP nincs implementálva


Teendő:


biquad notch filters


---

## 5.2 Audiogram integráció

Forrás:


web UI


Eredmény:


notch frekvenciák


---

## 5.3 DSP pipeline véglegesítés

Pipeline:


LP/HP switching
notch filters
volume offset
headroom
soft clip


---

## 5.4 FFT optimalizálás

Cél:


UI spektrum


Nem cél:


audio feldolgozás


---

## Phase 3 végeredmény


teljes terápiás DSP


---

# 6. Phase 4 – Production firmware

Ez a végleges firmware kialakítása.

---

## 6.1 Telemetria stabilizálás

Payload:


runtime
training
network
events


---

## 6.2 Log rendszer

Tárolás:


LittleFS /logs


---

## 6.3 OTA frissítés (opcionális)

Lehetőség:


MQTT OTA
HTTP OTA


---

## 6.4 Factory reset

Trigger:


touch gesture


---

## Phase 4 végeredmény


production firmware


---

# 7. Release terv

Javasolt verziók.


v0.3.x stabilitás
v0.4.x hálózat
v0.5.x DSP
v1.0.0 production


---

# 8. Kritikus kockázatok

A jelenlegi projektben a legnagyobb technikai kockázatok:

---

## 8.1 Audio realtime stabilitás

ESP32 esetén könnyen előfordul:


buffer underrun
task starvation


Megoldás:


Core0 dedikált audio


---

## 8.2 WiFi reconnect

ESP32 WiFi instabil lehet.

Szükséges:


robust reconnect logic


---

## 8.3 Heap fragmentáció

Sok JSON használat miatt.

Megoldás:


StaticJsonDocument


---

# 9. Fejlesztési prioritások

A következő sorrend javasolt:

1️⃣ stabil audio pipeline  
2️⃣ heap stabilizálás  
3️⃣ wifi manager  
4️⃣ provisioning  
5️⃣ MQTT telemetria  
6️⃣ notch DSP  

---

# 10. Fejlesztési mérföldkövek

Milestone 1:


stabil demo firmware


Milestone 2:


wifi + provisioning


Milestone 3:


MQTT telemetria


Milestone 4:


teljes DSP


Milestone 5:


production release


---

# 11. Hosszú távú fejlesztések

Lehetséges jövőbeli funkciók:


cloud dashboard
remote monitoring
AI audiogram analysis
remote firmware update


---

# 12. Összefoglalás

A roadmap célja egy olyan firmware kialakítása, amely:

- stabil
- determinisztikus
- hálózatfüggetlen működésre képes
- terápiás szempontból korrekt
- több eszköz egyidejű használatát támogatja

Ez biztosítja az AIT-GO rendszer hosszú távú megbízhatóságát.