# AIT-GO Security Model

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Dokumentációs pontosítás

Ez a dokumentum több ponton **célállapotot** írt le. A jelenlegi firmware-rel szinkronizált változat az alábbi.

---

## AS-IS megjegyzések

### Provisioning / AP jelszó

A jelenlegi firmware AP fallback jelszava:

`Trainer2026!`

Ez eltér a régebbi dokumentációban szereplő `aitgo-setup` mintától.

### Web UI

- trainer / AP fallback irányban elérhető
- kliens oldali végleges admin tiltás még a teljes role modell elkészülésétől függ

### MQTT

- modul létezik
- teljes security / ACL / topic izoláció jelenleg inkább célállapot

---

## Mit tekintsünk végleges iránynak

- AP jelszóval védett helyi setup
- role-alapú szolgáltatásengedélyezés
- trainer web / client mqtt szétválasztás
- jövőben egységes identity-alapú topic izoláció
