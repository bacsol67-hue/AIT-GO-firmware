# AIT-GO Teljes Rendszerarchitektúra

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO teljes rendszerarchitektúráját írja le egyetlen összefüggő modellben.

Célja:

- a teljes firmware és hardver rendszer áttekinthető összefoglalása
- a modulok, alrendszerek és adatáramlások kapcsolatrendszerének rögzítése
- a Core0 / Core1 szétválasztás egyértelmű bemutatása
- a hálózati, audio, UI, storage és protokoll rétegek együttműködésének leírása
- fejlesztési, hibakeresési és dokumentációs alap biztosítása

Ez a dokumentum összefoglalja az alábbi részletes leírásokat:

- FIRMWARE_ARCHITECTURE.md
- BOOT_FLOW.md
- TRAINING_STATE_MACHINE.md
- DEVICE_IDENTITY.md
- MQTT_PROTOCOL.md
- WIFI_MANAGER.md
- PROVISIONING_UI.md
- AUDIO_PIPELINE.md
- SYSTEM_STATE_MODEL.md

---

# 2. Rendszer áttekintés

Az AIT-GO egy hordozható auditív tréning eszköz, amelynek fő részei:

- hardver platform
- firmware
- helyi felhasználói felület
- tréner webes felület
- kliens oldali MQTT telemetria
- helyi és hálózati adattárolás
- real-time audio feldolgozás

A rendszer célja, hogy:

- a tréner előkészítse és konfigurálja az eszközt
- a kliens otthon, megbízhatóan végrehajtsa a tréninget
- a tréning helyi működése hálózati hibák esetén is biztosított maradjon

---

# 3. Teljes rendszer blokkdiagram

```text
+====================================================================================================+
|                                         AIT-GO RENDSZER                                            |
+====================================================================================================+

        FELHASZNÁLÓK / KÜLSŐ KÖRNYEZET
        ────────────────────────────────────────────────────────────────────────────────────────────

    +----------------------+         +----------------------+         +---------------------------+
    |      TRÉNER          |         |       KLIENS         |         |     MQTT BROKER          |
    | laptop / telefon     |         | helyi használó       |         | HiveMQ / cloud broker    |
    | web böngésző         |         | touch + fejhallgató  |         | telemetria / parancsok   |
    +----------+-----------+         +----------+-----------+         +-------------+-------------+
               |                                 |                                   ^
               | HTTP / AP / LAN                 | touch / local UI                  |
               v                                 v                                   |
    +-----------------------------------------------------------------------------------------------+
    |                                   AIT-GO ESZKÖZ                                               |
    +-----------------------------------------------------------------------------------------------+

        HARDVER RÉTEG
        ────────────────────────────────────────────────────────────────────────────────────────────

    +-------------------+   +---------------------+   +-------------------+   +--------------------+
    | M5Stack Core2     |   | Audio Module        |   | MicroSD           |   | LittleFS           |
    | ESP32             |   | ES8388 codec        |   | /musics           |   | /config.json       |
    | kijelző + touch   |   | HP / SPK routing    |   | /prompts          |   | /clients.json      |
    | AXP192            |   | I2S + I2C           |   | wav források      |   | /logs              |
    +---------+---------+   +----------+----------+   +---------+---------+   +----------+---------+
              |                        |                          |                         |
              +------------------------+--------------------------+-------------------------+
                                               |
                                               v

        FIRMWARE – CORE SZÉTVÁLASZTÁS
        ────────────────────────────────────────────────────────────────────────────────────────────

    +================================================================================================+
    |                                     CORE1 – APP RÉTEG                                          |
    +================================================================================================+

    +------------------+    +------------------+    +------------------+    +----------------------+
    | main             |    | state            |    | protocol         |    | ui                   |
    | boot / init      |    | központi állapot |    | tréning logika   |    | kijelző + touch      |
    +--------+---------+    +--------+---------+    +--------+---------+    +----------+-----------+
             |                       |                       |                           |
             |                       |                       |                           |
             v                       v                       v                           v

    +------------------+    +------------------+    +------------------+    +----------------------+
    | wifi_manager     |    | web              |    | mqtt             |    | telemetry            |
    | role alapú wifi  |    | tréner UI + API  |    | kliens telemetria|    | JSON státuszok       |
    | STA/AP/prov.     |    | csak TRAINER     |    | csak CLIENT      |    | runtime / network    |
    +--------+---------+    +--------+---------+    +--------+---------+    +----------+-----------+
             |                       |                       |                           |
             |                       |                       |                           |
             v                       v                       v                           v

    +------------------+    +------------------+    +----------------------------------------------+
    | device_identity  |    | storage          |    | time_mgr                                     |
    | SN / AP / MQTT ID|    | config / log I/O |    | RTC / NTP / Europe-Budapest                 |
    +------------------+    +------------------+    +----------------------------------------------+

                                                |
                                                | AudioCommand queue
                                                v

    +================================================================================================+
    |                                   CORE0 – AUDIO RÉTEG                                          |
    +================================================================================================+

    +------------------+    +------------------+    +------------------+    +----------------------+
    | audioTask        | -> | WAV decoder      | -> | DSP pipeline     | -> | I2S driver           |
    | real-time task   |    | stereo samples   |    | LP/HP + notch    |    | 44.1 kHz stereo      |
    +--------+---------+    +--------+---------+    | volume + softclip|    +----------+-----------+
             |                       |              | headroom + FFT    |               |
             |                       |              +--------+---------+               |
             |                       |                       |                         |
             |                       +-----------------------+                         |
             |                                                                         v
             |                                                            +--------------------------+
             |                                                            | ES8388 codec             |
             |                                                            | headphone / speaker out  |
             |                                                            +-------------+------------+
             |                                                                          |
             v                                                                          v

    +------------------+                                                     +----------------------+
    | prompt playback  |                                                     | fejhallgató          |
    | egységesített út |                                                     | tréning kimenet      |
    +------------------+                                                     +----------------------+

        HÁLÓZATI RÉTEG
        ────────────────────────────────────────────────────────────────────────────────────────────

    TRAINER mód:
        trainer_ssid → Web UI ON → MQTT OFF
        ha nincs elérhető hálózat → AP fallback / provisioning

    CLIENT mód:
        client_ssid → MQTT ON → Web UI OFF
        ha nincs hálózat → offline működés + reconnect

    OFFLINE mód:
        WiFi OFF → MQTT OFF → helyi működés marad

        ADATÁRAMLÁSOK
        ────────────────────────────────────────────────────────────────────────────────────────────

    Tréner → Web UI → config / clients / calibration / activation
    Kliens → Touch UI → protocol → audio queue → audioTask
    audioTask → FFT → UI
    protocol → logs → LittleFS
    wifi_manager → network_state
    mqtt → broker publish / cmd receive
    telemetry → state model → JSON payload
4. Réteges architektúra

A rendszer logikailag az alábbi rétegekre bontható.

4.1 Felhasználói réteg

Két felhasználói szerep létezik:

Tréner

Feladata:

provisioning

kliens létrehozása

tréningterv szerkesztése

aktiválás

helyi eszköz konfigurálása

Interfész:

böngészőből elérhető web UI

provisioning AP

helyi hálózaton elérhető admin felület

Kliens

Feladata:

a tréning helyi végrehajtása

fejhallgató csatlakoztatása

play / pause használata

hangerő finomhangolás, ha engedélyezett

Interfész:

kijelző

érintőfelület

fejhallgató csatlakozás

4.2 Hálózati réteg

A hálózati működés role-alapú.

TRAINER mód

cél: konfiguráció

WiFi: trainer_ssid

fallback: AP provisioning

Web UI: engedélyezett

MQTT: tiltott

CLIENT mód

cél: tréning + telemetria

WiFi: client_ssid

Web UI: tiltott

MQTT: engedélyezett

telemetria háttérben fut

OFFLINE mód

WiFi: kikapcsolva

Web UI: tiltott

MQTT: tiltott

tréning helyben használható

4.3 Alkalmazási réteg – Core1

A Core1 végzi az összes nem real-time vezérlési feladatot.

main

rendszerindítás

inicializálás

taskok indítása

boot sorrend

state

közös rendszerállapot

modulok közti adatmegosztás

protocol

tréning állapotgép

gate logika

blokk indítás / befejezés

log frissítés

ui

kijelző tartalom

ikonok

visszaszámláló

FFT megjelenítés

érintés feldolgozás

web

tréner admin felület

klienskezelés

tréningterv

audiogram

kalibráció

aktiválás

wifi_manager

szerepkör szerinti hálózati logika

STA kapcsolat

AP provisioning

reconnect

mqtt

kliens oldali telemetria

hálózati események

státusz és reply topicok

opcionális parancsfogadás

telemetry

állapotból JSON payload készítés

runtime / network / event szétválasztás

device_identity

SN generálás eFuse MAC alapján

AP SSID generálás

MQTT client ID generálás

storage

fájlműveletek

LittleFS konfigurációk

kliensadatok

logok

kalibráció

time_mgr

RTC

NTP

helyi idő

protokoll-időzítés alapja

4.4 Audio réteg – Core0

A Core0 kizárólag valós idejű audio feldolgozást végez.

audioTask

dedikált FreeRTOS task

queue-n érkező parancsok feldolgozása

folyamatos audio kimenet

WAV decoder

SD kártyáról olvas

WAV fejléc feldolgozás

stereo minták előállítása

DSP pipeline

LP / HP váltás

crossfade

notch szűrők

hangerő

headroom

soft clip

FFT mellékág

I2S + codec

I2S kimenet

ES8388 DAC

fejhallgató és hangszóró routing

Prompt lejátszás

végleges cél: egységesített prompt út

a prompt ne bontsa meg a terápiás audio architektúrát

4.5 Tárolási réteg
LittleFS

Belső konfigurációk és kis méretű adatok:

/config.json

/clients.json

/calibration.json

/logs/

web UI statikus fájlok

SD kártya

Média és nagyobb fájlok:

/musics/

/prompts/

5. Központi állapotmodell

A rendszer stabilitását a központi állapotmodell biztosítja.

Fő állapotstruktúrák:

runtime_state

network_state

training_state

audio_state

Ezek egy közös SystemState objektumba szervezhetők.

Szabály:

minden modul csak a saját felelősségi körébe tartozó mezőket írja

a többi modul főleg olvassa az állapotot

Core0 oldalon lehetőleg atomikus, könnyű mezők legyenek

6. Fő adatáramlások
6.1 Tréner oldali konfigurációs áramlás
Tréner böngésző
→ web UI
→ API végpontok
→ storage
→ /config.json vagy /clients.json
→ state frissítés
→ UI visszajelzés
6.2 Kliens oldali tréning indítás
Touch input
→ ui
→ protocol
→ gate ellenőrzés
→ AudioCommand queue
→ audioTask
→ WAV dekóder
→ DSP
→ I2S
→ fejhallgató
6.3 FFT vizualizáció
audioTask
→ FFT számítás
→ audio_state / fft buffer
→ ui
→ kijelző
6.4 Log frissítés
protocol
→ blokk vége
→ /logs/<client>.json frissítés
→ training_state frissítés
6.5 MQTT telemetria
state model
→ telemetry
→ mqtt payload
→ broker publish
7. Boot és indulási architektúra

A rendszer indulásának javasolt sorrendje:

1. hardver alap init
2. device_identity init
3. LittleFS mount
4. SD mount
5. config betöltés
6. provisioning / reset gesture ellenőrzés
7. role meghatározás
8. time init
9. state init
10. audio init
11. UI init
12. role-specifikus hálózati init
13. protocol gate állapot meghatározás
14. normál működés
8. Role-alapú működés összefoglalása
TRAINER:
    web = ON
    mqtt = OFF
    wifi = trainer_ssid
    fallback = AP

CLIENT:
    web = OFF
    mqtt = ON
    wifi = client_ssid
    fallback = offline + reconnect

OFFLINE:
    web = OFF
    mqtt = OFF
    wifi = OFF

Ez a felosztás tisztán szétválasztja a tréner és kliens funkciókat.

9. Kritikus rendszerelvek

A teljes architektúra tervezése során az alábbi szabályok érvényesek.

9.1 A tréning elsőbbséget élvez

Hálózati hiba, MQTT hiba vagy web hiba nem állíthatja le a helyi tréninget.

9.2 Az audio külön CPU magon fut

A real-time audio soha nem keverhető a web, WiFi vagy JSON feldolgozással.

9.3 A hálózat szerepkör-alapú

Nem “össze-vissza bekapcsolt szolgáltatások” vannak, hanem egyértelmű role logika.

9.4 Az eszközazonosítás stabil

Minden azonosító az eFuse MAC-ből származik.

9.5 Provisioning mindig újrahívható

A terepi támogatás miatt az eszköz legyen mindig újrakonfigurálható.

9.6 Az állapotmodell központi

A UI, protocol, WiFi, MQTT és audio nem saját külön igazságot tart fenn.

10. Draw.io ábra javasolt felépítése

Ha vizuális blokkdiagramot rajzolsz draw.io-ban, ezt a struktúrát javaslom.

Felső sáv

Tréner

Kliens

MQTT broker

Középső nagy blokk

AIT-GO eszköz

Az eszközön belül balról jobbra

Hardver

Core1 app réteg

Core0 audio réteg

Storage

Hálózati kapcsolatok

Core1 blokkban külön dobozok

main

state

protocol

ui

web

wifi_manager

mqtt

telemetry

device_identity

time_mgr

storage

Core0 blokkban külön dobozok

audioTask

WAV decoder

DSP

FFT

I2S

codec

Nyilak

UI → protocol

protocol → queue

queue → audioTask

audioTask → FFT → UI

web → storage

wifi_manager → web / mqtt engedélyezés

telemetry → mqtt

storage ↔ LittleFS

audioTask ↔ SD

11. Javasolt dokumentumkapcsolatok

Ez a dokumentum legyen a központi belépési pont a fejlesztői dokumentációban.

Kapcsolódó fájlok:

FIRMWARE_ARCHITECTURE.md – firmware fókusz

BOOT_FLOW.md – indulási sorrend

TRAINING_STATE_MACHINE.md – protokoll logika

DEVICE_IDENTITY.md – SN, AP, MQTT ID

WIFI_MANAGER.md – hálózati role logika

MQTT_PROTOCOL.md – telemetria és parancsok

PROVISIONING_UI.md – setup felület

AUDIO_PIPELINE.md – real-time audio feldolgozás

SYSTEM_STATE_MODEL.md – shared state modell

12. Összefoglalás

Az AIT-GO rendszerarchitektúra lényege:

role-alapú hálózati működés

külön Core0 audio és Core1 alkalmazási logika

központi állapotmodell

stabil provisioning

determinisztikus tréning állapotgép

telemetria képes, de hálózattól független helyi működés

A végleges cél egy olyan firmware és eszközrendszer, amely:

tréner számára könnyen konfigurálható

kliens számára egyszerűen használható

hibák esetén is kiszámíthatóan működik

több készülék egyidejű használatára is alkalmas