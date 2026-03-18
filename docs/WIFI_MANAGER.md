# AIT-GO WiFi Manager

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz

Ez a dokumentum a **cél WiFi architektúrát** írja le, de az elején rögzíti a **jelenlegi firmware valós viselkedését**.

---

## AS-IS – jelenlegi firmware viselkedés

A jelenlegi `wifi_manager.cpp` még **nem a teljes role-alapú végleges modell** szerint működik.

### Jelenlegi jellemzők

- demo-orientált WiFi modul
- induláskor AP fallback útvonal használata dominál
- AP SSID rövid MAC-alapú formában generálódik
- AP jelszó jelenleg: `Trainer2026!`
- a `WifiStatus.role` jelenleg trainer irányba van kényszerítve
- a teljes TRAINER / CLIENT / OFFLINE viselkedés még nincs kész

### Következmény

- a dokumentumban leírt role-modell jelenleg **részben célállapot**
- a web és MQTT role-kezelés részben már elő van készítve a felsőbb rétegekben, de a WiFi alap viselkedés még nem követi ezt végig

---

## TARGET – végleges WiFi architektúra

A cél továbbra is:

- **TRAINER**: STA + web UI + AP fallback, MQTT tiltva
- **CLIENT**: STA + MQTT + admin web tiltva
- **OFFLINE**: WiFi OFF

---

## Provisioning státusz

A provisioning jelenleg **nincs implementálva**.

A dokumentumban szereplő provisioning flow tehát **terv**, nem kész funkció.

---

## Biztonsági megjegyzés

A jelenlegi AP jelszó a firmware-ben:

`Trainer2026!`

Ez eltér több dokumentumban szereplő `aitgo-setup` mintától. A dokumentáció többi részében ezt a valós állapotot kell alapértelmezettként kezelni addig, amíg a provisioning és a végleges security modell nem készül el.

---

## Következő refaktor irány

A dokumentumban leírt végleges role-alapú WiFi architektúra továbbra is helyes cél. A megvalósítást a refaktor terv `C1` és `C2` pontjai szerint érdemes folytatni.
