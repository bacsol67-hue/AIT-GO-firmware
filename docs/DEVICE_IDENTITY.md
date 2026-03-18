# AIT-GO Device Identity

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz

**TARGET dokumentum.**

A jelenlegi firmware-ben az eszközazonosítási elemek **részben jelen vannak**, de **még nem önálló `device_identity` modulban** élnek.

### AS-IS

- AP SSID generálás jelen van az aktuális WiFi kódban
- az azonosítás MAC-alapú mintát követ
- a külön `device_identity.h/.cpp` modul még nincs

### TARGET

- önálló `device_identity` modul
- egységes SN
- egységes AP SSID
- egységes MQTT client ID
- UI / web / mqtt egyetlen forrásból kapja az azonosítókat

---

## Jelenlegi valós helyzet

A mostani firmware-ben AP fallback során az SSID a MAC alsó 16 bitjéből képzett rövid azonosítót használ.

Példa jelleg:

`AIT-GO-015C`

Ez működőképes, de nem egyezik teljesen a végleges dokumentált identity modellel.

---

## Javaslat a további munkához

A dokumentumban leírt teljes identity rendszert tekintsük **Phase B / B1 célállapotnak**, ne jelen idejű implementációnak.
