# AIT-GO Hardware Architecture

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Dokumentációs pontosítás

A hardver architektúra alapvetően helyes, de a jelenlegi firmware valós állapotához az alábbi megjegyzések tartoznak.

---

## Jelenlegi firmware-rel egyező megállapítások

- platform: M5Stack Core2 + Audio Module + GO-BOTTOM2
- ES8388 codec használat valós
- I2S pinout a jelenlegi buildben headphone route-hoz igazodik
- headphone detect I2C úton történik
- LittleFS + microSD kettős storage modell valós

---

## Nyitott hardverközeli pontok

- időnkénti I2C `Error 263`
- vibra motor útvonal bizonytalan / parkolva
- SD hiba teljes vizuális diagnosztikája még nem végleges

---

## Fontos gyakorlati megjegyzés

A dokumentumban említett PSRAM hardveresen adott, de a jelenlegi stabil firmware nem erre építi az audio stabilitást. A kulcs jelenleg a dual-core szétválasztás és a visszafogott audio ownership.
