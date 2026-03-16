# AIT-GO Dokumentáció – Index és Állapottérkép

Verzió: 1.0 · Dátum: 2026-03 · Projekt: AIT-GO

---

## Dokumentumok áttekintése

| Dokumentum | Tartalom | Firmware-konzisztencia |
|-----------|---------|----------------------|
| `SYSTEM_ARCHITECTURE.md` | Teljes rendszerkép, blokkdiagram | ✅ Helyes |
| `FIRMWARE_ARCHITECTURE.md` | Modulok, Core0/1 szétválasztás | ⚠️ Frissítve (nyitott pontok jelölve) |
| `BOOT_FLOW.md` | Indulási sorrend | ⚠️ Frissítve (tervezett vs. jelenlegi) |
| `AUDIO_PIPELINE.md` | DSP pipeline, szűrők | ⚠️ Frissítve (notch DSP hiányzó) |
| `WIFI_MANAGER.md` | Role-alapú WiFi | ⚠️ Frissítve (Phase 2 feladatok) |
| `DEVICE_IDENTITY.md` | SN, AP SSID, MQTT ID generálás | ⚠️ Frissítve (modul hiányzik) |
| `TRAINING_STATE_MACHINE.md` | Protokoll állapotgép | ✅ Helyes |
| `SYSTEM_STATE_MODEL.md` | Shared state struktúrák | ✅ Helyes (részben implementált) |
| `MQTT_PROTOCOL.md` | Telemetria topic struktúra | ✅ Helyes (Phase 2 feladat) |
| `PROVISIONING_UI.md` | AP setup oldal | ✅ Helyes (Phase 2 feladat) |
| `HARDWARE_ARCHITECTURE.md` | Hardver komponensek | ✅ Helyes |
| `SECURITY_MODEL.md` | Biztonsági modell | ⚠️ AP jelszó eltérés |
| `MODULE_DEPENDENCY_GRAPH.md` | Modulfüggőségek | ✅ Helyes |
| `FIRMWARE_NETWORK_PLAN.md` | Hálózati architektúra terv | ✅ Helyes |
| `FIRMWARE_ROADMAP_2026.md` | Fejlesztési ütemterv | ⚠️ Frissítve (firmware állapottal) |
| `RELEASE_CHECKLIST.md` | Release előtti ellenőrzőlista | ⚠️ Frissítve (nyitott pontok) |
| `TEST_PLAN.md` | Tesztterv | ✅ Helyes |
| `TROUBLESHOOTING_GUIDE.md` | Hibakeresési útmutató | ⚠️ Frissítve (serial log üzenetek) |
| `SPEC_v4_1_CHANGELOG.md` | v4.1 → v4.2 változások | ✅ Helyes |

---

## Kritikus eltérések (firmware vs. dokumentáció)

| # | Eltérés | Dokumentum | Prioritás |
|---|---------|-----------|-----------|
| 1 | Upload sebesség: 921600 (kellene: 460800) | `FIRMWARE_ROADMAP_2026.md` | 🔴 Azonnali |
| 2 | AudioTask stack: 12 288 B (kellene: 77 728 B) | `AUDIO_PIPELINE.md` | 🔴 Azonnali |
| 3 | Headphone detect hardcode true | `AUDIO_PIPELINE.md` | 🔴 Éles előtt |
| 4 | Notch DSP nincs implementálva | `AUDIO_PIPELINE.md` | 🟡 Phase 3 |
| 5 | AP jelszó: `Trainer2026!` (dok.: `aitgo-setup`) | `SECURITY_MODEL.md`, `WIFI_MANAGER.md` | 🟡 Phase 2 |
| 6 | Role-alapú WiFi hiányzik | `WIFI_MANAGER.md` | 🟡 Phase 2 |
| 7 | `device_identity` modul nem létezik | `DEVICE_IDENTITY.md` | 🟡 Phase 2 |
| 8 | `telemetry` modul nem létezik | `MQTT_PROTOCOL.md` | 🟡 Phase 2 |
| 9 | Boot sorrend eltér a spec-től | `BOOT_FLOW.md` | 🟢 Phase 2 |
| 10 | SD hiány nincs vizuálisan jelezve | `HARDWARE_ARCHITECTURE.md` | 🟢 Phase 2 |

---

## Belépési pont fejlesztőknek

Új fejlesztő esetén ajánlott olvasási sorrend:

1. `SYSTEM_ARCHITECTURE.md` – teljes rendszerkép
2. `FIRMWARE_ARCHITECTURE.md` – modulok és szétválasztás
3. `AUDIO_PIPELINE.md` – Core0 működés
4. `TRAINING_STATE_MACHINE.md` – protokoll logika
5. `FIRMWARE_ROADMAP_2026.md` – mi a következő lépés
