# AIT-GO Firmware Release Checklist

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Státuszjelölés

- [x] kész / elérhető a jelenlegi firmware-ben
- [~] részben
- [ ] még nem kész

---

## Build

- [x] firmware fordul
- [x] `upload_speed = 460800`
- [~] warningok minimalizálva

## Boot

- [x] LittleFS mount
- [x] SD mount
- [x] boot stabil baseline
- [ ] provisioning boot flow
- [ ] `device_identity` teljes boot integráció

## Audio

- [x] WAV lejátszás
- [x] start / pause / resume
- [x] headphone gate
- [ ] notch DSP
- [ ] prompt ownership véglegesítés
- [ ] audioTask stack célértékre emelés

## UI

- [x] boot / idle / training / pause
- [x] touch start / pause / resume
- [x] hangerő állítás

## Hálózat

- [x] AP fallback működik
- [~] web role-korlátozás részben
- [~] MQTT modul részben
- [ ] teljes role-alapú WiFi
- [ ] provisioning

## Stabilitás

- [~] hosszú futás stabilitás javult
- [~] heap terhelés még tisztítandó
- [ ] I2C Error 263 teljes okának lezárása

## Parkolt témák

- vibra
- beep
