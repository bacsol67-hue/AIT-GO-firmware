# AIT-GO Firmware Boot folyamat

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware indulási folyamatát írja le.

Célja:

- az indulási sorrend rögzítése
- a modulfüggőségek tisztázása
- a role-alapú hálózati indulás leírása
- a stabil boot logika meghatározása
- a hibakezelési pontok kijelölése

---

# 2. Boot folyamat – áttekintő blokkdiagram

```text
+--------------------------------------------------+
|                  TÁPELLÁTÁS / RESET              |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  ESP32 indulás, hardver alap inicializálás       |
|  - CPU, memória, perifériák alapállapot          |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  main.cpp / setup() indul                        |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Alap hardver inicializálás                      |
|  - M5.begin()                                    |
|  - kijelző                                       |
|  - touch                                         |
|  - AXP power                                     |
|  - I2C bus                                       |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  device_identity inicializálás                   |
|  - eFuse MAC olvasás                             |
|  - SN generálás                                  |
|  - AP SSID generálás                             |
|  - MQTT device ID generálás                      |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Fájlrendszerek inicializálása                   |
|  - LittleFS mount                                |
|  - SD mount                                      |
+--------------------------------------------------+
                  |                    |
            sikeres                 részleges hiba
                  |                    |
                  v                    v
+--------------------------------------------------+    +--------------------------------------+
|  Konfigurációk beolvasása                        |    |  Hibaállapot naplózás                |
|  - /config.json                                  |    |  - SD hiány                          |
|  - /clients.json                                 |    |  - LittleFS hiba                     |
|  - /calibration.json                             |    |  - degradált működés                 |
|  - /logs/...                                     |    +--------------------------------------+
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Boot input ellenőrzés                           |
|  - provisioning kérés?                           |
|  - reset config gesture?                         |
|  - szerviz / diagnosztikai mód?                  |
+--------------------------------------------------+
                        |
          +-------------+-------------+
          |                           |
         igen                        nem
          |                           |
          v                           v
+--------------------------------------------------+     +-------------------------------------+
|  Provisioning AP mód                             |     |  Normál boot folytatás              |
|  - AP indítás                                    |     +-------------------------------------+
|  - web provisioning oldal                        |
|  - WiFi adatok mentése                           |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Role meghatározás                               |
|  - TRAINER                                       |
|  - CLIENT                                        |
|  - OFFLINE                                       |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Time manager inicializálás                      |
|  - RTC olvasás                                   |
|  - rendszeridő seed                              |
|  - későbbi NTP szinkron előkészítés              |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  state inicializálás                             |
|  - runtime_state alapértékek                     |
|  - network_state alapértékek                     |
|  - protocol state alaphelyzet                    |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Audio rendszer inicializálás                    |
|  - codec init                                    |
|  - output route init                             |
|  - audio queue init                              |
|  - audioTask indítás Core0-n                     |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  UI inicializálás                                |
|  - fontok                                        |
|  - ikonok                                        |
|  - boot screen                                   |
|  - kezdő állapot kirajzolás                      |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Role-specifikus hálózati indulás                |
+--------------------------------------------------+
                        |
      +-----------------+------------------+------------------+
      |                                    |                  |
      v                                    v                  v
+---------------------------+   +--------------------------+  +----------------------+
| TRAINER mód               |   | CLIENT mód               |  | OFFLINE mód          |
| - WiFi STA trainer_ssid   |   | - WiFi STA client_ssid   |  | - WiFi OFF           |
| - AP fallback             |   | - web tiltva             |  | - MQTT OFF           |
| - Web UI ON               |   | - MQTT ON                |  | - helyi UI működik   |
| - MQTT OFF                |   | - háttér telemetria      |  +----------------------+
+---------------------------+   +--------------------------+
      |                                    |
      v                                    v
+---------------------------+   +--------------------------+
| Web server indul          |   | MQTT init                |
| API + static UI           |   | broker connect           |
+---------------------------+   +--------------------------+
                        |
                        v
+--------------------------------------------------+
|  Protocol gate állapot meghatározás              |
|  - van aktív kliens?                             |
|  - kész a tréning?                               |
|  - kell várni 3 órát?                            |
|  - napi limit?                                   |
|  - van fejhallgató?                              |
+--------------------------------------------------+
                        |
                        v
+--------------------------------------------------+
|  Boot kész                                       |
|  - loop() fut                                    |
|  - UI aktív                                      |
|  - protocol aktív                                |
|  - audioTask aktív                               |
|  - role szerinti hálózat aktív                   |
+--------------------------------------------------+

# 3. Boot folyamat részletes lépései
# 3.1 Tápfeszültség vagy reset

A boot folyamat indulhat:
bekapcsolással
hard reset után
watchdog reset után
firmware feltöltés utáni újraindulással

# 3.2 Alap hardver inicializálás

A firmware elsőként az alap hardverelemeket inicializálja.
Ide tartozik:
M5Stack Core2 alap inicializálása
kijelző
érintés
energia menedzsment
I2C buszok
Ez a szakasz még nem függ a konfigurációs fájloktól.

# 3.3 Device identity inicializálás

A boot korai szakaszában létre kell hozni az eszközazonosítást.
Feladata:
ESP32 eFuse MAC olvasása
egyedi sorozatszám előállítása
AP SSID generálása
MQTT device ID létrehozása

Példa:

SN: AITGO-1A2B3C4D
AP SSID: AIT-GO-1A2B3C4D
MQTT ID: aitgo-1a2b3c4d

Ez azért fontos, mert provisioning vagy hálózati indulás előtt már szükség lehet rá.

# 3.4 Fájlrendszerek mountolása

Két tárolót kell kezelni:
LittleFS
Tartalma például:

/config.json
/clients.json
/calibration.json
/logs/

web UI fájlok

SD kártya

Tartalma például:

/musics/
/prompts/

A boot folytatható akkor is, ha az SD hibás vagy hiányzik, de ezt hibaállapotként naplózni kell.
A LittleFS hibája viszont súlyosabb, mert a konfigurációs fájlok innen töltődnek.

# 3.5 Konfiguráció beolvasás

A boot következő lépése a konfigurációk beolvasása.

Fontos fájlok:

/config.json
/clients.json
/calibration.json
/logs/<client>.json

Itt kell eldőlniük például ezeknek:
milyen módban indul az eszköz
van-e aktív kliens
milyen WiFi adatokat használjon
milyen MQTT paraméterekkel dolgozzon

# 3.6 Boot input ellenőrzés

A normál boot előtt ellenőrizni kell, hogy a felhasználó kér-e speciális indulást.
Tipikus esetek:
provisioning mód kérése
config reset gesture
diagnosztikai mód
szerviz mód
Javasolt gesture:
Boot közben 5 másodperc kijelző-érintés
→ config törlés
→ provisioning AP indítása
Ez nagyon hasznos terepi hibakezeléshez.

# 3.7 Provisioning mód

Provisioning akkor indulhat, ha:
nincs érvényes WiFi konfiguráció
a felhasználó ezt kérte
a config reset megtörtént
új eszköz első indítása történik
Provisioning során:
az eszköz AP módba lép
saját SSID-t sugároz
a felhasználó böngészőből belép
megadja a role-t és a WiFi adatokat
a config elmentésre kerül
újraindítás következik

# 3.8 Role meghatározás

A boot egyik legfontosabb döntése az üzemi szerepkör.
Három lehetséges szerep:
TRAINER
CLIENT
OFFLINE
Ez a szerepkör vezérli:
a WiFi működését
a web szervert
az MQTT-t
az AP fallback viselkedést

# 3.9 Time manager inicializálás

A rendszeridőt a boot során mielőbb alaphelyzetbe kell állítani.
Lépések:
RTC olvasás
rendszeridő seed az RTC alapján
ha van hálózat, később NTP szinkron
A protokoll logika miatt az időkezelés kritikus.

# 3.10 Runtime state inicializálás

A state modul ekkor állítja be a kezdő értékeket.
Példák:
aktuális protokoll állapot
aktív kliens index
fejhallgató állapot
hálózati státusz
MQTT státusz
training active jelzők
Ez a rendszer közös memóriája.

# 3.11 Audio rendszer indulása

A Core0-ás audio oldal indulásának fő lépései:
codec inicializálás
I2S inicializálás
output route alapállapot
audio queue létrehozás
audioTask indítása Core0-n
A boot során az audio rendszernek készen kell állnia arra, hogy:
promptot le tudjon játszani
tréning zenét tudjon indítani
FFT adatot tudjon számolni

# 3.12 UI inicializálás

A boot alatt vagy a boot vége felé inicializálódik:
betűkészlet
ikonok
boot képernyő
státuszsor
alapképernyő
A UI-nak a lehető leghamarabb mutatnia kell:
firmware verzió
SN
állapot
hálózati mód

# 3.13 Hálózati indulás szerepkör szerint
TRAINER mód
Indulási logika:
csatlakozás a trainer_ssid hálózatra
ha ez nem elérhető, AP fallback
web szerver aktív
MQTT tiltott

CLIENT mód
Indulási logika:
csatlakozás a client_ssid hálózatra
web szerver tiltott
MQTT inicializálódik
háttér telemetria indul

OFFLINE mód
Indulási logika:
WiFi kikapcsolva
web tiltva
MQTT tiltva
helyi UI és tréning logi#ka működik

4. Szerepkör-specifikus boot folyamatok
4.1 TRAINER boot flow
Bekapcsolás
→ config betöltés
→ role = TRAINER
→ WiFi STA csatlakozás trainer_ssid-re
→ ha sikertelen: AP fallback
→ web server indul
→ MQTT tiltva
→ UI trainer állapot
→ kész
4.2 CLIENT boot flow
Bekapcsolás
→ config betöltés
→ role = CLIENT
→ WiFi STA csatlakozás client_ssid-re
→ web szerver tiltva
→ MQTT init
→ broker kapcsolat
→ státusz publish előkészítés
→ UI kliens állapot
→ kész
4.3 OFFLINE boot flow
Bekapcsolás
→ config betöltés
→ role = OFFLINE
→ WiFi OFF
→ Web OFF
→ MQTT OFF
→ helyi UI aktív
→ kész
5. Hibaágak és fallback logika
5.1 LittleFS hiba

Kezelés:

hiba kijelzés

degradált mód

provisioning / normál működés korlátozott

Ez kritikus hiba.

5.2 SD hiba

Kezelés:

vizuális figyelmeztetés

zenelejátszás nem indulhat

konfiguráció és UI még működhet

5.3 WiFi hiba
TRAINER módban

AP fallback

CLIENT módban

offline kliens működés, későbbi reconnect

5.4 MQTT hiba

Kezelés:

tréning nem állhat le miatta

újracsatlakozási kísérletek

network state frissítése

6. Boot tervezési alapelvek

A boot logika megtervezésénél ezek az alapelvek érvényesek:

a boot legyen determinisztikus

a hálózati szerepkör korán eldőljön

az audio és az app réteg tisztán különüljön

provisioning bármikor újrahívható legyen

hálózati hibák ne akadályozzák meg a helyi alapműködést

MQTT hiba nem állíthatja le a tréninget

SD hiba külön kezelendő, nem keverhető WiFi hibával

7. Javasolt boot sorrend implementációhoz

A javasolt végleges sorrend:

1. Hardver alap init
2. Device identity init
3. LittleFS mount
4. SD mount
5. Config betöltés
6. Boot gesture ellenőrzés
7. Role meghatározás
8. Time init
9. State init
10. Audio init
11. UI init
12. Role szerinti hálózat init
13. Protocol gate állapot meghatározás
14. Fő loop indul
8. Nyitott fejlesztési pontok

A boot folyamat további fejlesztési pontjai:

provisioning AP külön oldal

config reset gesture implementálás

SD hiány vizuális jelzése

részletes boot diagnosztikai log

boot self-check képernyő

watchdog-safe init sorrend

9. Összefoglalás

Az AIT-GO firmware boot folyamata role-alapú, moduláris és hibatűrő módon kell működjön.

A végleges cél:

gyors indulás

determinisztikus működés

stabil provisioning

tiszta TRAINER / CLIENT szétválasztás

a tréning működés elsőbbsége a hálózati funkciókkal szemben