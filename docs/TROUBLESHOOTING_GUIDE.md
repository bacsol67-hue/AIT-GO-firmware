# AIT-GO Troubleshooting Guide

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Új megfigyelések a jelenlegi firmware alapján

### 1. I2C `Error 263`

A jelenlegi fejlesztési állapotban időnként előfordulhat:

`requestFrom(): i2cWriteReadNonStop returned Error 263`

Ez jelenleg ismert nyitott diagnosztikai pont.

**Teendő:**
- serial log mentése
- érintett művelet megfigyelése (headphone detect / PMIC / touch / egyéb I2C)
- nem kezeljük automatikusan úgy, mintha biztos hardverhiba lenne

---

### 2. Vibra

A vibra visszajelzés kísérleti állapotban volt, jelenleg parkolva.

**Terepi javaslat:**
- vibra hibát ne tekintsünk release-blokkoló problémának
- a jelenlegi stabil baseline vibra nélkül értelmezendő

---

### 3. Prompt viselkedés

Mivel jelenleg két prompt útvonal él, tréning indításkor vagy blokkzáráskor tapasztalt szokatlan audio viselkedésnél a prompt ownership is ellenőrizendő.

---

## Kiegészített gyors diagnosztika

1. eszköz újraindítás
2. fejhallgató ellenőrzése
3. SD kártya ellenőrzése
4. tréning gate állapot ellenőrzése
5. serial log figyelése
6. I2C hibasorok keresése
