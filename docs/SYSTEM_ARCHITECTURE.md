# AIT-GO Teljes Rendszerarchitektúra

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz – rövid összefoglaló

### Valós, jelenlegi rendszerkép

- Core0 audio / Core1 app szétválasztás: **igen**
- központi moduláris szerkezet: **igen**
- teljes role-alapú hálózati réteg: **még nem**
- provisioning: **még nem**
- telemetry külön modul: **még nem**
- device identity külön modul: **még nem**
- egységes prompt architektúra: **még nem**

---

## A dokumentum használata

Ez a dokumentum továbbra is a **legjobb célarchitektúra-leírás**, de néhány blokk még célállapot. A további fejlesztést úgy kell folytatni, hogy:

- a Core0/Core1 szétválasztás változatlanul megmarad
- a role-alapú hálózat fokozatosan kerül bevezetésre
- a prompt, identity és telemetry külön modulok felé mozdulunk

---

## Jelenleg különösen fontos megőrizni

1. audio ne függjön hálózattól
2. tréning ne függjön MQTT-től
3. UI csak eseményt indítson, ne vegye át az audio ownershipet
4. a végleges architektúra felé kis lépésekben haladjunk
