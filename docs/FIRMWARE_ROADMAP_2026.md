# AIT-GO Firmware Roadmap 2026

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Roadmap célja

Ez a roadmap most már nem pusztán terv, hanem **szinkronizált státusz + további irány**.

---

## Phase 1 – Stabilitás

### A1 Upload sebesség

**Állapot: KÉSZ**

- aktuális `platformio.ini`: `upload_speed = 460800`

### A2 AudioTask stack

**Állapot: NYITOTT**

- jelenlegi: `12288`
- cél: `77728`

### A3 Headphone detect

**Állapot: KÉSZ**

- a demo `always true` patch már nincs érvényben
- valós I2C detect működik

### A4 Heap / JSON stabilizálás

**Állapot: RÉSZBEN**

- több helyen még `DynamicJsonDocument` van
- fő célterületek: `web.cpp`, `mqtt.cpp`, `state.cpp`

### A5 Prompt rendszer egységesítés

**Állapot: NYITOTT**

- `prompt_player.cpp` és `prompts.cpp` párhuzamosan él

### Vibra

**Állapot: PARKOLVA**

- több kísérlet történt
- a téma későbbre halasztva

---

## Phase 2 – Hálózat

**Általános állapot: RÉSZBEN ELŐKÉSZÍTVE**

- web role API részben jelen van
- MQTT role API részben jelen van
- WiFi role modell még nincs kész
- provisioning még nincs

---

## Phase 3 – DSP

**Állapot: TERVEZETT**

- notch DSP tényleges bekötése hátra van
- audiogram → notch mapping még célállapot

---

## Következő ajánlott sorrend

1. A2 – audioTask stack
2. A5 – prompt konszolidáció
3. A4 – JSON / heap csökkentés
4. C1 – WiFi role modell
5. C2 – provisioning minimal
