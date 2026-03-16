# AIT-GO Firmware Refactor Plan

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Cél

A jelenlegi demó firmware fokozatos átalakítása egy stabil, bővíthető, jól karbantartható architektúrává.

A refaktor célja:

- a kritikus stabilitási hibák megszüntetése
- a szerepkör-alapú hálózati működés bevezetése
- az eszközazonosítás egységesítése
- az MQTT telemetria rendezett bevezetése
- az audio pipeline és az app réteg tiszta elválasztása
- a dokumentáció és a firmware közelítése egymáshoz

---

# 2. Refaktor alapelvek

A refaktor során az alábbi szabályok érvényesek:

- egyszerre csak egy jól körülhatárolt terület változzon
- minden lépés után forduló, bootoló és minimálisan tesztelt firmware maradjon
- az audio stabilitás mindig elsőbbséget élvez
- a tréning működése nem függhet a hálózattól
- új modul csak akkor kerüljön be, ha ténylegesen csökkenti a csatolást

---

# 3. Refaktor fázisok

A munka négy fő hullámban történjen.

## Phase A – Kritikus stabilitási javítások
## Phase B – Szerkezeti modulok bevezetése
## Phase C – Hálózati architektúra rendezése
## Phase D – DSP és véglegesítés

---

# 4. Phase A – Kritikus stabilitási javítások

Ez a fázis minimális kockázatú, azonnal elvégzendő javításokat tartalmazza.

## A1. platformio.ini stabilizálása

Feladat:

- upload_speed átállítása 460800-ra
- build flag-ek felülvizsgálata
- demó-specifikus kommentek elkülönítése

Elvárt eredmény:

- stabilabb firmware feltöltés
- kevesebb flash írási hiba

Érintett fájl:

- platformio.ini

---

## A2. AudioTask stack növelése

Feladat:

- az audioTask stack méretének emelése a dokumentációs célértékre
- stack watermark monitor ideiglenes logolása

Elvárt eredmény:

- kisebb overflow kockázat
- stabilabb hosszú futás

Érintett fájlok:

- src/main.cpp
- opcionálisan src/audio.cpp

---

## A3. Headphone detect demó patch eltávolítása

Feladat:

- a hardcode true visszavonása
- valódi jack detect / I2C olvasás visszakötése
- cache + debounce logika bevezetése

Elvárt eredmény:

- fejhallgató nélkül ne indulhasson tréning
- PROTO_GATE_NO_HEADPHONE működjön helyesen

Érintett fájlok:

- src/audio.cpp
- src/protocol.cpp
- src/state.* vagy kapcsolódó state mezők

---

## A4. DynamicJsonDocument csökkentése

Feladat:

- kis méretű JSON válaszoknál StaticJsonDocument használat
- ismétlődő státuszpayloadok újrahasznosítása
- heap logolás bekapcsolása tesztre

Elvárt eredmény:

- kisebb heap fragmentáció
- web UI stabilabb működés

Érintett fájlok:

- src/web.cpp
- src/mqtt.cpp
- esetleg src/ui.cpp

---

## A5. Prompt útvonal ideiglenes konszolidálása

Feladat:

- eldönteni, melyik prompt mechanizmus marad átmenetileg
- a másik útvonalat kikapcsolni vagy stubolni
- a késést kiváltó dupla útvonal megszüntetése

Elvárt eredmény:

- kisebb audio konfliktus
- egyszerűbb hibakeresés

Érintett fájlok:

- src/prompt_player.cpp
- src/prompts.cpp
- src/protocol.cpp
- src/audio.cpp

---

# 5. Phase B – Szerkezeti modulok bevezetése

Ebben a fázisban még nem teljes funkcióbővítés történik, hanem a kód alapjának rendbetétele.

## B1. device_identity modul létrehozása

Új modul:

- src/device_identity.h
- src/device_identity.cpp

Feladata:

- eFuse MAC olvasás
- serial number generálás
- AP SSID generálás
- MQTT client ID generálás
- MAC string formázás

Nyilvános API javaslat:

- device_identity_begin()
- device_get_serial()
- device_get_ap_ssid()
- device_get_mqtt_client_id()
- device_get_mac_string()

Kiváltandó jelenlegi minták:

- SN generálás szétszórva a boot/UI/web kódban
- fix vagy demó azonosítók

---

## B2. telemetry modul létrehozása

Új modul:

- src/telemetry.h
- src/telemetry.cpp

Feladata:

- runtime státusz payload építés
- network státusz payload építés
- training event payload építés

Nyilvános API javaslat:

- telemetry_build_runtime_json(...)
- telemetry_build_network_json(...)
- telemetry_build_event_json(...)

Cél:

- a JSON összeállítás ne a mqtt.cpp-ben vagy web.cpp-ben legyen szétszórva

---

## B3. state modell tisztítása

Feladat:

- külön runtime / network / training / audio állapotcsoportok kialakítása
- writer ownership szabály rögzítése
- olvasási és írási felelősségek tisztítása

Elvárt eredmény:

- kevesebb rejtett állapotütközés
- könnyebb debug

Érintett fájlok:

- src/state.h
- src/state.cpp
- src/protocol.cpp
- src/ui.cpp
- src/wifi_manager.cpp
- src/mqtt.cpp
- src/audio.cpp

---

## B4. audio_commands interfész ellenőrzése

Feladat:

- minden Core1 → Core0 audio művelet ugyanazon interfészen menjen
- command enumok és payloadok rendbetétele
- ad-hoc globális audio vezérlések kiszorítása

Elvárt eredmény:

- audio vezérlés egycsatornás lesz
- tisztább dual-core architektúra

---

# 6. Phase C – Hálózati architektúra rendezése

Ez a legnagyobb logikai blokk, de már egy stabilabb alapon történik.

## C1. wifi_manager szerepkör-alapú újraírása

Feladat:

- TRAINER / CLIENT / OFFLINE role központi kezelése
- role ne következmény legyen, hanem explicit konfigurált célállapot
- TRAINER: STA + AP fallback
- CLIENT: STA + reconnect
- OFFLINE: WiFi OFF

Elvárt eredmény:

- kiszámítható hálózati működés
- a trainer/client szerepek tisztán szétválnak

Érintett fájlok:

- src/wifi_manager.h
- src/wifi_manager.cpp
- src/main.cpp
- src/web.cpp
- src/mqtt.cpp

---

## C2. Provisioning AP alap bevezetése

Feladat:

- AP SSID = device_identity alapján
- provisioning route minimális verziója
- config mentés / reboot flow

Első körben elég:

- egyszerű setup oldal
- mode választás
- trainer_ssid / trainer_pass
- client_ssid / client_pass
- MQTT adatok

Második körben jöhet:

- WiFi scan lista
- validáció
- timeout

---

## C3. Web UI role-korlátozás véglegesítése

Feladat:

- TRAINER módban teljes web UI
- CLIENT módban admin web tiltás
- OFFLINE módban web tiltás
- route-szintű védelem, ne csak UI-szintű

Elvárt eredmény:

- a kliens készülék ne legyen admin felület
- csökken a támadási felület és a komplexitás

---

## C4. MQTT csak CLIENT módban

Feladat:

- MQTT init role alapján
- topic prefix device_identity-ből
- telemetry modulra támaszkodó publish
- command handling minimális készlettel

Első körben támogatott parancsok:

- ping
- request_status
- pause_training
- resume_training

Későbbre halasztandó:

- összetett remote config
- tréningterv módosítás MQTT-n

---

# 7. Phase D – DSP és véglegesítés

## D1. Notch DSP tényleges implementáció

Feladat:

- a fogadott notch állapotok bekötése a sample pipeline-ba
- biquad notch implementáció
- frekvencia/Q táblázat a spec szerint
- bypass logika inaktív szűrőknél

Megjegyzés:

- itt előbb tisztázni kell a 6 vs 7 notch eltérést
- a firmware és a spec egységesítendő

---

## D2. Egységes prompt architektúra véglegesítése

Feladat:

- végleges döntés a prompt útvonalról
- hangszóró / fejhallgató route váltás tisztítása
- I2S reinit minimalizálása

---

## D3. SD hiány és diagnosztika

Feladat:

- vizuális SD hibaállapot
- bootkor és runtime alatt egyértelmű visszajelzés
- serial diagnosztikai log finomítása

---

## D4. Release-hardening

Feladat:

- release checklist végigfuttatása
- test plan kulcspontjai
- release tag
- rollback pont létrehozása

---

# 8. Javasolt branch stratégia

## Stabil kiinduló ág
- baseline/demo-stable-2026-03

## Refaktor ágak
- refactor/phase-a-stability
- refactor/device-identity
- refactor/telemetry
- refactor/wifi-role-model
- refactor/provisioning
- refactor/mqtt-client-mode
- feature/notch-dsp

Szabály:

- minden ág forduljon
- minden ág után rövid teszt
- csak utána merge

---

# 9. Javasolt végrehajtási sorrend

## 1. nap
- A1 upload speed
- A2 audio stack
- A3 headphone detect
- A4 kisebb JSON tisztítás

## 2. nap
- B1 device_identity
- B2 telemetry skeleton
- B3 state modell részleges tisztítás

## 3. nap
- C1 wifi_manager role-alap
- C3 web role-korlátozás
- C4 mqtt role-korlátozás

## 4. nap
- C2 provisioning minimal
- integrációs teszt

## 5. nap
- D1 notch DSP
- D2 prompt véglegesítés
- release-hardening

---

# 10. Készültségi definíció

A refaktor akkor tekinthető sikeresnek, ha:

- a firmware stabilan fordul és tölthető
- boot megbízható
- tréning indul és végigfut
- fejhallgató gate valós
- trainer mód = web, client mód = mqtt
- provisioning új eszközön működik
- telemetry publish működik
- notch DSP ténylegesen aktív
- a dokumentáció és a firmware fő irányai egyeznek

---

# 11. Nem cél ebben a refaktor körben

Most ne kerüljön bele:

- BLE provisioning
- OTA
- CoreS3 port
- advanced remote fleet management
- komplex cloud dashboard
- új UI design kör

Ezek csak a stabil alap után jöjjenek.

---

# 12. Összefoglalás

A refaktor elsődleges célja nem az új funkcióhalmozás, hanem:

- a demó hackek kiszorítása
- a stabil dual-core architektúra megerősítése
- a trainer/client szerepek tiszta szétválasztása
- az audio és hálózat egymástól való leválasztása
- egy olyan firmware alap létrehozása, amelyre nyugodtan lehet építkezni