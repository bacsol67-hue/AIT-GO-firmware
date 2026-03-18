# AIT-GO Firmware Refactor Plan

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Elv

Ez a terv mostantól **végrehajtási dokumentumként** értendő. Az alábbi státuszok a jelenlegi firmware-rel szinkronban vannak.

---

## Phase A – Kritikus stabilitási javítások

### A1 `platformio.ini` stabilizálása

**Kész**

- `upload_speed = 460800`

### A2 AudioTask stack növelése

**Nyitott**

- még mindig 12288

### A3 Headphone detect demó patch eltávolítása

**Kész**

- valós detect visszakötve

### A4 DynamicJsonDocument csökkentése

**Részben**

- több helyen még aktív

### A5 Prompt útvonal ideiglenes konszolidálása

**Nyitott – jelenleg ez az egyik legfontosabb technikai adósság**

---

## Phase B – Szerkezeti modulok

### B1 `device_identity`

**Nem kezdődött el külön modulként**

### B2 `telemetry`

**Nem kezdődött el külön modulként**

### B3 state modell tisztítása

**Részben előkészített, de még nem végleges**

---

## Phase C – Hálózati architektúra

### C1 wifi_manager role-alapú újraírása

**Nyitott**

### C2 Provisioning minimal

**Nyitott**

### C3 Web role-korlátozás

**Részben**

### C4 MQTT csak CLIENT módban

**Részben**

---

## Phase D – DSP és véglegesítés

- D1 notch DSP: nyitott
- D2 prompt véglegesítés: nyitott
- D3 SD diagnosztika: nyitott
- D4 release hardening: nyitott

---

## Következő konkrét három feladat

1. A2
2. A5
3. A4

Ez a legjobb ár/érték arányú következő szakasz.
