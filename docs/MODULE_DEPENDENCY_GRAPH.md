# AIT-GO Module Dependency Graph

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware modulfüggőségeit írja le.

Célja:

- a fő modulok közötti kapcsolatok tisztázása
- a megengedett és tiltott függőségek rögzítése
- a refaktorálás támogatása
- a stabil architektúra megőrzése

A dokumentum nem a forrásfájlok részletes include-listáját írja le, hanem az **architekturális függőségeket**.

---

# 2. Függőségi filozófia

Az AIT-GO firmware tervezési elve:

```text
felsőbb szintű modul vezérel
alsóbb szintű modul szolgáltat

Ez azt jelenti, hogy:

az UI nem tartalmazhat audio implementációt

az MQTT nem tartalmazhat tréninglogikát

a WiFi manager nem tartalmazhat web üzleti logikát

az audio réteg nem függjön a webtől, MQTT-től vagy JSON-tól

Az architektúra célja:

egyirányú függések
minimális csatolás
nincs körkörös függés
3. Fő modulok listája

Az AIT-GO firmware fő moduljai:

main
state
protocol
ui
audio
audio_commands
wifi_manager
web
mqtt
telemetry
device_identity
storage
time_mgr
prompt

Kiegészítő logikai elemek:

LittleFS
SD
ES8388 / I2S
FreeRTOS queue
4. Magas szintű függőségi áttekintés

A rendszer réteges szerkezetű.

main
 ├─ state
 ├─ protocol
 ├─ ui
 ├─ wifi_manager
 ├─ web
 ├─ mqtt
 ├─ telemetry
 ├─ device_identity
 ├─ storage
 ├─ time_mgr
 └─ audio (indítás / queue kapcsolat)

protocol
 ├─ state
 ├─ storage
 ├─ time_mgr
 ├─ audio_commands
 └─ prompt

ui
 ├─ state
 ├─ protocol
 ├─ audio_commands
 └─ time_mgr

web
 ├─ state
 ├─ storage
 ├─ protocol
 ├─ telemetry
 └─ device_identity

wifi_manager
 ├─ state
 ├─ device_identity
 └─ storage

mqtt
 ├─ state
 ├─ telemetry
 ├─ wifi_manager
 └─ device_identity

telemetry
 ├─ state
 ├─ device_identity
 └─ time_mgr

audio
 ├─ state (read-only where possible)
 ├─ audio_commands
 ├─ storage / SD access
 └─ hardware driver layer
5. Függőségi blokkdiagram
+-----------------------------------------------------------------------------------+
|                                      MAIN                                         |
+-----------------------------------------------------------------------------------+
   |        |         |        |         |         |          |         |        |
   v        v         v        v         v         v          v         v        v
 state   protocol    ui   wifi_manager  web      mqtt    telemetry  storage  time_mgr
   ^        |         |        |         |         |          |         ^        ^
   |        |         |        |         |         |          |         |        |
   |        v         v        v         v         v          v         |        |
   |   audio_commands  ----->  audio / prompt  <-----------------------+        |
   |                                                                           |
   +--------------------------- device_identity --------------------------------+
6. Modulonkénti függőségek
6.1 main

A main modul a rendszer belépési pontja.

Feladata:

boot sorrend

inicializálás

taskok létrehozása

modulok indulásának koordinálása

Megengedett függőségek:

state
protocol
ui
wifi_manager
web
mqtt
telemetry
device_identity
storage
time_mgr
audio_commands
audio

Tiltott függések:

main ne tartalmazzon üzleti logikát
main ne tartalmazzon DSP feldolgozást
6.2 state

A state a központi állapotmodell.

Feladata:

közös állapotstruktúrák tárolása

egyszerű getter/setter vagy shared state biztosítása

Megengedett függőségek:

nincs vagy minimális utility

A state modulra sok minden támaszkodhat, de ő maga ne függjön magasabb szintű moduloktól.

Tiltott függések:

protocol
ui
web
mqtt
wifi_manager
audio

A state legyen közel a gyökérhez.

6.3 protocol

A protocol modul valósítja meg a tréninglogikát.

Megengedett függőségek:

state
storage
time_mgr
audio_commands
prompt

Opcionálisan:

telemetry trigger

Tiltott függések:

wifi_manager
mqtt közvetlen implementáció
web konkrét route kezelés
audio belső DSP logika

Fontos szabály:

A protocol döntéseket hoz, de nem dekódol hangot és nem kezel hálózati kapcsolatot.

6.4 ui

A ui modul a helyi kijelző és touch kezeléséért felel.

Megengedett függőségek:

state
protocol
audio_commands
time_mgr

Opcionálisan:

device_identity

Tiltott függések:

wifi_manager mély logikája
mqtt kliens működése
storage közvetlen fájlírás üzleti logikával
audio DSP implementáció

A UI a state-ből olvas és eseményeket indít.

6.5 audio

Az audio modul a Core0 real-time feldolgozásért felel.

Megengedett függőségek:

audio_commands
state (read-only, lehetőleg minimálisan)
SD / fájlforrás
I2S / codec driver

Opcionálisan:

prompt közös alréteg

Tiltott függések:

web
wifi_manager
mqtt
DynamicJsonDocument
HTTP
LittleFS admin logika

Kritikus szabály:

audio modul nem függhet hálózattól
audio modul nem végezhet blocking web/mqtt műveletet
6.6 audio_commands

Az audio_commands modul a Core1 → Core0 vezérlő interfész.

Feladata:

parancs enumok

queue payload struktúrák

audio vezérlési API

Megengedett függőségek:

state típusok minimálisan
FreeRTOS queue

Tiltott függések:

ui
web
mqtt
wifi_manager

Ez egy semleges interfész modul kell legyen.

6.7 wifi_manager

A wifi_manager role-alapú hálózati működést biztosít.

Megengedett függőségek:

state
device_identity
storage

Opcionálisan:

time_mgr

Tiltott függések:

protocol
audio
ui render logika
web route implementáció
mqtt payload építés

A wifi_manager csak azt mondja meg:

van wifi?
milyen role?
AP aktív?
STA connected?
6.8 web

A web modul a tréner webes felületét biztosítja.

Megengedett függőségek:

state
storage
protocol
telemetry
device_identity

Opcionálisan:

time_mgr

Tiltott függések:

audio
wifi_manager low-level scan logika
mqtt kliens implementáció

A web kérhet műveletet a protocol-tól vagy storage-tól, de ne tartalmazzon saját tréning állapotgépet.

6.9 mqtt

Az mqtt modul kliens oldali telemetriát és opcionális parancsfogadást valósít meg.

Megengedett függőségek:

state
telemetry
wifi_manager
device_identity
time_mgr

Tiltott függések:

audio
ui
web
storage üzleti logika

Az mqtt ne építsen saját külön igazságot a tréningről; a state-ből és telemetry-ből dolgozzon.

6.10 telemetry

A telemetry modul állapotból JSON vagy más payloadot épít.

Megengedett függőségek:

state
device_identity
time_mgr

Tiltott függések:

wifi_manager belső működése
mqtt kapcsolatkezelés
web route logika
audio
protocol üzleti döntéshozatal

A telemetry legyen tiszta adatleképző réteg.

6.11 device_identity

A device_identity modul az eszközazonosító logikát tartalmazza.

Megengedett függőségek:

ESP32 MAC / platform utility

Tiltott függések:

web
mqtt
wifi_manager
protocol
audio

A modul szolgáltatja:

serial number
AP SSID
MQTT client ID
MAC string
6.12 storage

A storage modul kezeli a LittleFS és részben az SD konfigurációs elérését.

Megengedett függőségek:

LittleFS
ArduinoJson
state típusok vagy config modellek

Tiltott függések:

ui
audio
wifi_manager
mqtt
web route logika

A storage lehetőleg csak:

load
save
validate

feladatokat végezzen.

6.13 time_mgr

A time_mgr modul kezeli az időt.

Megengedett függőségek:

RTC
NTP
timezone utility
state minimálisan

Tiltott függések:

audio
web
mqtt
ui render logika

A time_mgr csak időforrás, nem üzleti döntéshozó.

6.14 prompt

A prompt modul célja az egységes prompt lejátszás.

Megengedett függőségek:

audio_commands vagy audio alréteg
state minimálisan
SD prompt fájlok

Tiltott függések:

web
mqtt
wifi_manager
külön alternatív audio stack

Cél:

egyetlen prompt útvonal
7. Megengedett függőségi irányok

A következő irányok tekinthetők helyesnek:

main → bármi
ui → protocol
ui → audio_commands
protocol → audio_commands
protocol → storage
web → protocol
web → storage
mqtt → telemetry
mqtt → wifi_manager
telemetry → state
wifi_manager → device_identity
audio → audio_commands
audio → hardware
8. Tiltott függőségi irányok

Az alábbi irányok kerülendők vagy tiltottak:

audio → web
audio → mqtt
audio → wifi_manager
audio → DynamicJsonDocument-heavy config logic

state → protocol
state → web
state → ui

device_identity → web
device_identity → mqtt
device_identity → wifi_manager

telemetry → mqtt low-level connection control
telemetry → web route logic

wifi_manager → protocol training logic
web → audio DSP
mqtt → protocol state machine mutation without controlled interface
9. Körkörös függések elkerülése

A legveszélyesebb körkörös függések:

9.1 ui ↔ protocol

Ez csak úgy elfogadható, ha:

a UI eseményt küld

a protocol állapotot ad vissza

nincs mély, kétirányú include-háló

Javaslat:

ui csak header szintű interfészt lásson
protocol ne függjön ui render részletektől
9.2 web ↔ storage ↔ state

A web kérdezhet storage-t és state-et, de ne hozzon létre rejtett ciklust.

9.3 mqtt ↔ wifi_manager

Ez praktikus kapcsolat, de nem szabad, hogy egymás belső logikáját vezéreljék.

Szabály:

wifi_manager szolgáltat állapotot
mqtt alkalmazkodik hozzá
10. Modulréteg javaslat

Az AIT-GO moduljai rétegekbe szervezhetők.

10.1 Platform / hardware layer
I2S
ES8388
SD
LittleFS
WiFi driver
RTC
10.2 Core service layer
state
device_identity
time_mgr
storage
audio_commands
10.3 Functional module layer
audio
protocol
wifi_manager
telemetry
prompt
10.4 Interface layer
ui
web
mqtt
10.5 Orchestration layer
main
11. Refaktorálási javaslatok

A modulfüggőségek alapján az alábbi refaktorok különösen hasznosak lehetnek.

11.1 device_identity külön modulba emelése

Ha még nincs teljesen elkülönítve, ez legyen önálló.

Előny:

SN / AP / MQTT ID egy helyen
11.2 telemetry külön modulba emelése

A JSON építés ne a mqtt vagy web modulban legyen szétszórva.

11.3 prompt egységesítése

A külön prompt mechanizmusokat egyetlen modulba kell terelni.

11.4 storage interface tisztítása

A storage modul legyen tiszta adatkezelő, ne UI-logika hordozó.

12. Fejlesztői ellenőrzőlista

Új modul vagy új függés bevezetése előtt ellenőrizendő:

1. Ez a függés lefelé mutat-e a rétegekben?
2. Nem keletkezik-e körkörös kapcsolat?
3. Nem kerül-e hálózati logika az audio rétegbe?
4. Nem kerül-e üzleti logika a state modulba?
5. Nem lesz-e a web vagy mqtt második protocol réteg?
6. Az adat forrása a központi state marad-e?
13. Gyakorlati draw.io javaslat

Ha ábrát rajzolsz draw.io-ban, ezt a szerkezetet használd.

Felső réteg

main

Második réteg

ui

web

mqtt

Harmadik réteg

protocol

wifi_manager

telemetry

prompt

Negyedik réteg

state

device_identity

storage

time_mgr

audio_commands

Alsó réteg

audio

I2S

ES8388

SD

LittleFS

WiFi

Nyilak fentről lefelé mutassanak.
Kerüld a visszafelé mutató, egymást keresztező nyilak tömegét.

14. Összefoglalás

Az AIT-GO modulfüggőségi modell célja:

tiszta réteges architektúra

stabil dual-core működés

refaktorbarát felépítés

körkörös függések elkerülése

A legfontosabb alapelv:

a modulok közötti kapcsolatok legyenek egyszerűek, egyirányúak és jól indokolhatók

Ez biztosítja, hogy az AIT-GO firmware hosszú távon is karbantartható és stabil maradjon.