# AIT-GO Provisioning UI

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz

**Jelenlegi állapot: nincs implementálva a firmware-ben.**

Ez a dokumentum a provisioning rendszer **céltervét** rögzíti.

---

## AS-IS

- a firmware jelenleg AP fallback módot tud indítani
- külön provisioning oldal nincs
- role-választó setup UI nincs
- WiFi scan alapú setup UI nincs
- config reset gesture provisioning célra nincs véglegesítve

---

## TARGET

A dokumentumban leírt provisioning UI a Phase C célállapota.

Megőrzendő funkciók:

- role választás
- trainer/client/offline mód
- mindkét WiFi credential pár mentése
- opcionális MQTT paraméterek
- save + reboot flow

---

## Dokumentációs megjegyzés

A provisioning AP és a provisioning web UI fogalmát külön kell kezelni:

- **AP fallback**: jelenleg részben van
- **Provisioning UI**: még nincs
