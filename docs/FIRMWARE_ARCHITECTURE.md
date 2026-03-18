# AIT-GO Firmware Architektúra

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz – 2026-03-18

| Modul / terület | Állapot | Megjegyzés |
|---|---|---|
| `main` | implementált | stabil boot baseline |
| `audio` | implementált | Core0 audioTask, stack még alacsony |
| `protocol` | implementált | start/pause/resume működik |
| `ui` | implementált | touch + képernyőállapotok működnek |
| `state` | implementált | de még nem a végleges tiszta state modell |
| `web` | implementált | trainer/admin irányban működik |
| `wifi_manager` | részben | demo/AP fallback orientált |
| `mqtt` | részben | modul jelen van, végleges role modell nélkül |
| `prompt` | részben | két párhuzamos mechanizmus él |
| `device_identity` | tervezett | külön modul még nincs |
| `telemetry` | tervezett | külön modul még nincs |

---

## Core szerepkörök – jelenlegi állapot

### Core0 – audio

- `audioTask`
- WAV dekódolás
- route / playback
- FFT mellékág
- prompt és zene lejátszási ownership részben itt, részben külön prompt úton

### Core1 – alkalmazási logika

- UI
- protocol
- WiFi
- web
- MQTT
- time manager

Ez a szétválasztás a jelenlegi firmware-ben **valós és működő**.

---

## Kritikus nyitott pontok

1. `audioTask` stack növelés
2. prompt ownership egységesítés
3. `device_identity` külön modul
4. `telemetry` külön modul
5. végleges role-alapú WiFi működés

---

## A dokumentum olvasási szabálya

A leírt architektúra fő iránya helyes, de néhány rész még **célarchitektúra**, nem ténylegesen kész implementáció. A további fejlesztésnél ezt a dokumentumot az `INDEX.md` státuszjelöléseivel együtt kell használni.
