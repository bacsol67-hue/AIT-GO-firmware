# AIT-GO System State Model

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware globális állapotmodelljét definiálja.

Célja:

- az alkalmazás központi állapotstruktúráinak rögzítése
- a modulok közötti adatmegosztás egységesítése
- a firmware stabil működésének biztosítása
- a race condition és állapotinkonzisztencia elkerülése

A rendszer minden modulja ezekre az állapotokra épül.

---

# 2. Állapotmodell filozófia

Az AIT-GO firmware **shared state modell** alapján működik.

Alapelv:


egyetlen központi állapot
+
modulok által frissített mezők
+
determinista olvasás


Fontos szabályok:

- a state struktúrák globálisak
- az írás szabályozott
- a legtöbb modul csak olvas
- az állapot változás eseményeket generál

---

# 3. Fő állapotcsoportok

A firmware négy fő állapotstruktúrát használ.


runtime_state
network_state
training_state
audio_state


Ezek együtt alkotják a teljes rendszerállapotot.

---

# 4. Runtime state

A runtime state a teljes rendszer alapállapotát írja le.

Feladata:

- firmware verzió
- eszköz azonosító
- aktuális működési mód
- alap rendszer állapot

---

## RuntimeState struktúra

```cpp
struct RuntimeState
{
    String serial_number;
    String firmware_version;

    uint64_t boot_time;

    bool training_active;
    bool headphone_connected;

    uint32_t uptime_seconds;

    uint32_t free_heap;
    uint32_t free_psram;

    bool sd_available;
};
5. Network state

A network state tartalmazza a hálózati információkat.

Ez a wifi_manager és az mqtt modul által frissül.

NetworkState struktúra
enum NetworkRole
{
    ROLE_TRAINER,
    ROLE_CLIENT,
    ROLE_OFFLINE
};
enum WifiState
{
    WIFI_DISABLED,
    WIFI_IDLE,
    WIFI_CONNECTING,
    WIFI_CONNECTED,
    WIFI_FAILED,
    WIFI_AP_ACTIVE
};
struct NetworkState
{
    NetworkRole role;

    WifiState wifi_state;

    String ssid;

    String ip_address;

    int rssi;

    bool ap_active;

    bool mqtt_connected;

    uint32_t reconnect_count;
};
6. Training state

A training state a terápiás protokoll állapotát tartalmazza.

Ez a protocol modul által frissül.

ProtocolState
enum ProtocolState
{
    STATE_IDLE,
    STATE_READY,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_FINISHED,
    STATE_ERROR
};
ProtocolGate
enum ProtocolGate
{
    PROTO_GATE_NONE,
    PROTO_GATE_NO_CLIENT,
    PROTO_GATE_NO_HEADPHONE,
    PROTO_GATE_WAIT_3H,
    PROTO_GATE_DAILY_LIMIT,
    PROTO_GATE_DONE
};
TrainingState struktúra
struct TrainingState
{
    ProtocolState state;

    ProtocolGate gate;

    int active_client;

    int completed_blocks;

    int daily_blocks;

    int target_blocks;

    uint32_t block_start_time;

    uint32_t last_block_time;

    uint32_t remaining_seconds;
};
7. Audio state

Az audio state az audio pipeline működését írja le.

Ez a audioTask modul által frissül.

AudioState struktúra
struct AudioState
{
    bool playing;

    float volume;

    bool muted;

    int active_filter;

    bool crossfade_active;

    uint32_t samples_processed;

    uint32_t buffer_level;
};
8. Global state container

A firmware-ben a state struktúrák egy közös objektumban vannak.

SystemState struktúra
struct SystemState
{
    RuntimeState runtime;

    NetworkState network;

    TrainingState training;

    AudioState audio;
};

Globális példány:

extern SystemState g_state;
9. State frissítési szabályok

A modulok csak a saját állapotukat írhatják.

Szabály:

runtime_state  → main
network_state  → wifi_manager / mqtt
training_state → protocol
audio_state    → audioTask

Más modulok csak olvashatják.

10. Core szétválasztás

A state modell figyelembe veszi a dual-core működést.

Core0 → audio
Core1 → application
Core0 használja
audio_state
training_state (read only)
runtime_state (read only)
Core1 használja
runtime_state
network_state
training_state
audio_state
11. Synchronization

Mivel a state több CPU magról érhető el, szükséges lehet védelem.

Lehetséges módszerek:

mutex
spinlock
atomic változók

Ajánlás:

audio pipeline ne használjon mutexet

csak atomikus mezők módosuljanak Core0-ról

12. State változás események

Állapotváltozás esetén esemény generálható.

Példák:

wifi_connected
training_started
training_finished
headphone_inserted

Ezeket használhatja:

UI
MQTT
log rendszer
13. UI állapot lekérdezés

A UI modul az alábbi állapotokat használja:

training_state.state
training_state.gate
network_state.wifi_state
runtime_state.headphone_connected

Ez alapján jeleníti meg a képernyőt.

14. MQTT telemetria

A telemetria payload a state struktúrákból épül.

Példa:

runtime_state
training_state
network_state
15. Boot inicializálás

Boot során az állapot inicializálása történik.

Sorrend:

runtime_state init
network_state init
training_state init
audio_state init

Ez a main.cpp feladata.

16. Reset viselkedés

Firmware reset után:

runtime_state újra inicializálódik
network_state újra csatlakozik
training_state logból rekonstruálódik
audio_state reset

Ez biztosítja a konzisztens működést.

17. Debug és diagnosztika

A state struktúrák segítségével diagnosztikai információk jeleníthetők meg.

Példa debug képernyő:

SN
WiFi state
MQTT state
Training state
Heap
PSRAM
18. Jövőbeli bővítések

Lehetséges új állapotok:

battery_state
storage_state
ota_state
diagnostics_state
19. Tervezési alapelvek

Az AIT-GO state modell tervezése során az alábbi elvek érvényesek:

egyetlen globális állapotmodell

modulonként felelős mezők

determinisztikus frissítés

dual-core kompatibilitás

könnyű debugolhatóság

20. Összefoglalás

A System State Model biztosítja:

a firmware stabil működését

a modulok közötti konzisztens adatmegosztást

a UI, audio, network és protocol modulok együttműködését

Ez az AIT-GO firmware architektúra egyik alapköve.