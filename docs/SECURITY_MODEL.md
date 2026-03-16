# AIT-GO Security Model

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum meghatározza az AIT-GO firmware biztonsági modelljét.

Célja:

- hálózati kommunikáció biztonsága
- konfigurációs adatok védelme
- eszköz azonosítás
- jogosultsági szintek meghatározása

---

# 2. Biztonsági célok

Az AIT-GO rendszer biztonsági céljai:


adat integritás
eszköz azonosíthatóság
illetéktelen konfiguráció megakadályozása
stabil működés


Fontos: az eszköz **nem kezel személyes adatokat**, így a biztonsági modell fő célja az **üzemi megbízhatóság**.

---

# 3. Threat model

A rendszernek az alábbi potenciális fenyegetésekkel kell számolnia.

## 3.1 Helyi hálózati támadás

Lehetséges:


illetéktelen MQTT kapcsolat


Megoldás:


MQTT authentication
TLS kapcsolat


---

## 3.2 WiFi konfiguráció manipulálása

Lehetséges:


rossz SSID
rossz jelszó


Megoldás:


provisioning UI
trainer felügyelet


---

## 3.3 Firmware manipuláció

Lehetséges:


nem hivatalos firmware feltöltése


Megoldás:


kontrollált firmware release


---

# 4. Device identity

Minden AIT-GO eszköz rendelkezik egy egyedi azonosítóval.

Forrás:


ESP32 MAC address


Ebből generálódik:


Serial number
AP SSID
MQTT client ID


Példa:


SN: AITGO-A1B2C3D4
AP SSID: AITGO-A1B2
MQTT ID: aitgo_A1B2C3D4


Ez biztosítja:


egyedi eszközazonosítás


---

# 5. WiFi biztonság

Az eszköz két WiFi módot használ.

## 5.1 Provisioning AP

Az eszköz saját access pointot indít.

SSID:


AITGO-XXXX


Password:


Trainer2026!


Cél:


WiFi konfiguráció


Ez az AP csak ideiglenes.

---

## 5.2 Trainer mód

Trainer módban:


web UI engedélyezett


Trainer mód célja:


konfiguráció
kliens kezelés
kalibráció


---

## 5.3 Client mód

Client módban:


web UI tiltott


Engedélyezett:


MQTT kommunikáció


Ez csökkenti a támadási felületet.

---

# 6. MQTT biztonság

Az AIT-GO eszköz MQTT kapcsolatot használ.

Kapcsolat:


TLS
username/password


Az eszköz azonosítása:


MQTT client ID


Példa:


aitgo_A1B2C3D4


---

# 7. Topic izoláció

Az MQTT topic struktúra eszközönként izolált.

Példa:


aitgo/A1B2C3D4/telemetry
aitgo/A1B2C3D4/command


Ez biztosítja:


eszközök izolációja


---

# 8. Web UI biztonság

A web felület csak **trainer módban** elérhető.

Client módban:


HTTP szerver tiltva


Ez megakadályozza:


illetéktelen konfiguráció


---

# 9. Credential tárolás

A WiFi és MQTT credentialek a következő helyen tárolódnak:


LittleFS
/config.json


A fájl tartalmazza:


trainer_wifi
client_wifi
mqtt_config


---

# 10. Factory reset

Factory reset törli:


WiFi konfiguráció
MQTT konfiguráció
client lista


Factory reset után:


provisioning AP indul


Ez lehetővé teszi az eszköz újrakonfigurálását.

---

# 11. Firmware integritás

Firmware frissítés USB-n keresztül történik.

Platform:


PlatformIO


Firmware release tartalmazza:


version
build date
release notes


---

# 12. Fizikai biztonság

Az eszköz fizikai hozzáféréssel módosítható.

Ez elfogadott kockázat, mert:


terápiás környezet
felügyelt használat


---

# 13. Log és audit

Az eszköz logolja:


tréning blokkok
runtime állapot


Tárolás:


LittleFS
logs/


Ez segít az auditban.

---

# 14. Biztonsági ajánlások

Ajánlott gyakorlatok:


erős WiFi jelszó
biztonságos router
friss firmware


---

# 15. Összefoglalás

Az AIT-GO biztonsági modell célja:

- stabil működés
- konfiguráció védelme
- eszközök azonosítása

A rendszer:


alacsony kockázatú IoT eszköz


de biztosítja a szükséges védelmet a normál működéshez.
Egy fontos stratégiai megjegyzés

Most a projekted dokumentációja már tartalmaz:

firmware architektúra

state machine

audio pipeline

wifi manager

provisioning rendszer

mqtt protokoll

modulfüggőségi térkép

roadmap

release checklist

test plan

troubleshooting guide

security model