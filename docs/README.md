# AIT-GO™

Auditív feldolgozást segítő tréning eszköz

Az AIT-GO egy hordozható, ESP32 alapú tréning eszköz, amely a Berard-féle Auditory Integration Training (AIT) alapjaira épül, de saját firmware- és üzemeltetési architektúrát használ.

---

## Projektállapot – 2026-03-18

Ez a dokumentációs csomag a **jelenlegi, működő firmware állapotot** és a **célarchitektúrát** együtt kezeli.

### Jelenleg stabilan működő fő elemek

- M5Stack Core2 + Audio Module alapú firmware
- Core0-ra pinelt `audioTask`
- SD-ről WAV lejátszás
- touch UI
- tréning indítás / pause / resume
- volume offset kezelés
- fejhallgató-jelenlét gate
- trainer oldali web működés AP fallback módban

### Még nem végleges elemek

- role-alapú WiFi működés
- provisioning
- device identity külön modul
- telemetry külön modul
- notch DSP tényleges bekötés
- prompt útvonal egységesítés

### Parkolt témák

- vibra
- beep

---

## Fő jellemzők

- ESP32 alapú beágyazott rendszer
- külön Core0 audio és Core1 alkalmazási logika
- fejhallgató-alapú tréning kimenet
- érintőképernyős UI
- tréning protokoll és logika
- webes konfigurációs felület (jelenleg trainer / AP fallback irányban)

---

## Dokumentációs megjegyzés

A dokumentáció egy része **AS-IS**, más része **TARGET** jellegű. A szinkronizált állapotot az `INDEX.md` foglalja össze.
