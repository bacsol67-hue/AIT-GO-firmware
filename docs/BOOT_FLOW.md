# AIT-GO Firmware Boot folyamat

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Dokumentum célja

Ez a dokumentum külön kezeli a:

- **jelenlegi boot folyamatot (AS-IS)**
- **cél boot architektúrát (TARGET)**

---

## AS-IS boot sorrend

A jelenlegi firmware tipikus indulási sorrendje:

1. alap hardver / M5 init
2. LittleFS mount
3. konfigurációk beolvasása
4. `audio_setup()`
5. `prompt_setup()`
6. `audioCommandQueue` létrehozás
7. `audioTask` indítás Core0-n
8. `wifi_begin()`
9. `web_begin()`
10. `mqtt_begin()`
11. `timeMgr_begin()`
12. `protocol_begin()`
13. role-származtatott web / mqtt enable állapot
14. `loop()` indul

Megjegyzés:
- a WiFi jelenleg nem a teljes role-alapú célmodell szerint indul
- a provisioning még nincs implementálva
- a boot valós sorrendje egyszerűbb, mint a teljes specifikációs célállapot

---

## TARGET boot sorrend

A végleges cél továbbra is:

1. hardver alap init
2. `device_identity` init
3. LittleFS mount
4. SD mount
5. config betöltés
6. provisioning / reset gesture ellenőrzés
7. role meghatározás
8. time init
9. state init
10. audio init
11. UI init
12. role-specifikus hálózati init
13. protocol gate állapot meghatározás
14. normál működés

---

## Jelenlegi eltérések a cél boothoz képest

- `device_identity` önálló modul még nincs
- provisioning nincs
- role-alapú WiFi boot még nincs kész
- web és MQTT role-korlátozás részben már elő van készítve

---

## Következtetés

A jelenlegi boot folyamat **használható és stabil baseline**, de még nem egyezik a végleges specifikációval. A további munkánál ezt a dokumentumot úgy kell olvasni, hogy az első blokk a mai firmware, a második blokk pedig a célarchitektúra.
