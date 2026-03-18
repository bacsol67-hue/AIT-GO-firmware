# AIT-GO MQTT Communication Protocol

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz

A dokumentumban szereplő MQTT protokoll **célprotokoll**. A jelenlegi firmware-ben az MQTT modul már jelen van, de a teljes topic-, telemetry- és command-rendszer még nincs végleges formában.

---

## AS-IS

- `mqtt.cpp` modul létezik
- kapcsolatkezelés, allow_cmds és alap parancsfogadás jelen van
- `DynamicJsonDocument` még használatban van
- külön `telemetry` modul még nincs
- a teljes role-alapú MQTT engedélyezés a WiFi role modelltől még függ

---

## TARGET

A dokumentumban definiált topic-struktúra és payload-modell továbbra is a helyes cél:

- `status/runtime`
- `status/network`
- `event/training`
- `event/system`
- `cmd/request`
- `cmd/set`
- `reply`

---

## Megjegyzés a jelenlegi firmware-hez

A mostani kódnál az MQTT modul létezése **nem jelenti azt**, hogy a teljes dokumentált telemetry architektúra már kész. A jövőbeli munka során ezt a dokumentumot a `telemetry` modul létrehozásával kell majd utolérni.
