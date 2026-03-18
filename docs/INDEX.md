# AIT-GO Dokumentáció – Szinkronizált index és állapottérkép

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Dokumentum célja

Ez a csomag a dokumentáció **AS-IS / TARGET** szinkronizált változata.

- **AS-IS** = ami a jelenlegi firmware-ben ténylegesen megtalálható
- **TARGET** = a tervezett végleges architektúra

Ez a kiadás a `post_demo_hw_stable_2026_03` stabil baseline és a jelenlegi `src` állapot alapján készült.

---

## Jelenlegi firmware állapot – rövid összefoglaló

### Implementált és használatban lévő elemek

- Core0-ra pinelt `audioTask`
- WAV lejátszás SD-ről
- alap audio pipeline és route kezelés
- training start / pause / resume
- hangerő offset kezelés
- fejhallgató-gate valós I2C detect alapján
- Trainer web UI elérhető AP fallback módban
- MQTT modul jelen van és indul, de a teljes role-alapú hálózati architektúra még nincs kész

### Részben kész / átmeneti elemek

- prompt rendszer: **két útvonal él** (`prompt_player.cpp` és `prompts.cpp`)
- hálózati szerepkörök: API-szinten részben előkészítve, ténylegesen még demo/trainer irány dominál
- web és MQTT role-korlátozás: részben bevezetve, de a WiFi role modell még nem végleges

### Még tervezett elemek

- `device_identity` önálló modul
- `telemetry` önálló modul
- provisioning UI és config flow
- notch DSP tényleges bekötése
- teljes role-alapú WiFi architektúra

### Parkolt / nyitott témák

- vibra visszajelzés: kísérletezve, jelenleg parkolva
- beep hang: parkolva
- időnkénti I2C `Error 263` diagnosztika nyitott

---

## Dokumentumok és konzisztencia

| Dokumentum | Szerep | Állapot |
|---|---|---|
| `README.md` | projekt belépési pont | frissítve |
| `SYSTEM_ARCHITECTURE.md` | teljes rendszerkép | frissítve |
| `FIRMWARE_ARCHITECTURE.md` | modulok, Core0/Core1 | frissítve |
| `BOOT_FLOW.md` | jelenlegi boot + célboot | frissítve |
| `AUDIO_PIPELINE.md` | valós audio pipeline | frissítve |
| `TRAINING_STATE_MACHINE.md` | tréning állapotgép | kisebb pontosításokkal érvényes |
| `SYSTEM_STATE_MODEL.md` | cél state modell | részben implementált |
| `WIFI_MANAGER.md` | jelenlegi + cél hálózati architektúra | frissítve |
| `PROVISIONING_UI.md` | cél provisioning UI | tervezett |
| `DEVICE_IDENTITY.md` | cél identity modell | tervezett / részben szétszórva |
| `MQTT_PROTOCOL.md` | cél MQTT protokoll | tervezett / részben előkészített |
| `HARDWARE_ARCHITECTURE.md` | hardver és perifériák | frissítve |
| `SECURITY_MODEL.md` | hálózati és config védelem | frissítve |
| `REFACTOR_PLAN.md` | gyakorlati végrehajtási terv | frissítve |
| `FIRMWARE_ROADMAP_2026.md` | fejlesztési roadmap | frissítve |
| `RELEASE_CHECKLIST.md` | release előtti checklist | frissítve |
| `TEST_PLAN.md` | tesztstratégia | kisebb pontosításokkal érvényes |
| `TROUBLESHOOTING_GUIDE.md` | terepi hibakeresés | frissítve |

---

## Kritikus eltérések (AS-IS vs TARGET)

1. `upload_speed = 460800` már rendben van.
2. `audioTask` stack még mindig **12288**, a célérték **77728**.
3. Headphone detect már **nem hardcode true**, hanem valós I2C detect.
4. A prompt rendszer még **nem egységes**.
5. A WiFi role modell még **nem végleges**; jelenleg AP fallback dominál.
6. A provisioning még **nincs implementálva**.
7. A `device_identity` és `telemetry` logika még **nem önálló modulokban** él.
8. A notch DSP architektúra dokumentált, de a tényleges DSP bekötés még hátra van.

---

## Ajánlott folytatás a szinkronizált dokumentáció alapján

### Következő három ésszerű feladat

1. **A2 – audioTask stack növelése + watermark monitor**
2. **A5 – prompt útvonal ideiglenes konszolidálása**
3. **A4 – DynamicJsonDocument csökkentése kritikus útvonalakon**

Ez a sorrend a jelenlegi stabilitási kockázatokhoz illeszkedik.

---

## Munkaelvek a további fejlesztéshez

- mindig ehhez a szinkronizált csomaghoz viszonyítsunk
- a dokumentációban külön jelöljük az **AS-IS** és **TARGET** állapotot
- csak olyan irányba refaktoráljunk, amely csökkenti a csatolást és nem veszélyezteti az audio stabilitást
