# AIT-GO WiFi Manager

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware WiFi kezelésének működését definiálja.

Célja:

- a WiFi manager felelősségének rögzítése
- a TRAINER / CLIENT / OFFLINE módok hálózati logikájának leírása
- az AP provisioning működésének meghatározása
- a reconnect és fallback viselkedés szabályozása
- a stabil és determinisztikus hálózati működés biztosítása

A WiFi kezelés a firmware egyik kulcsmodulja, mert ettől függ:

- a tréner web UI elérése
- a kliens oldali MQTT telemetria
- az első telepítés és újrakonfigurálás
- a terepi hibakezelés

---

# 2. Modul felelőssége

A `wifi_manager` modul feladatai:

- role-alapú hálózati működés
- WiFi STA kapcsolat kezelése
- provisioning AP indítása és leállítása
- hálózati státusz követése
- reconnect stratégia
- IP és RSSI információk publikálása
- trainer és client hálózati viselkedés szétválasztása

A modul nem felelős:

- web UI tartalmáért
- MQTT payloadokért
- tréning logikáért
- kliensadatok kezeléséért

---

# 3. Üzemmódok

Az AIT-GO három hálózati üzemmódot támogat:

- TRAINER
- CLIENT
- OFFLINE

Ezt a `config.json` `mode` mezője határozza meg.

---

# 4. TRAINER mód

## 4.1 Cél

A készülék tréner oldali konfigurálása.

## 4.2 Működés

TRAINER módban az eszköz:

- a `trainer_ssid` hálózatra csatlakozik
- ha ez nem sikerül, AP fallback módba léphet
- web UI-t biztosít
- MQTT-t nem használ

## 4.3 Szolgáltatások

- Web UI: engedélyezett
- MQTT: tiltott
- provisioning: elérhető
- helyi UI: aktív

## 4.4 Javasolt boot viselkedés

```text
role = TRAINER
→ próbál csatlakozni trainer_ssid-re
→ ha sikeres: STA mód + web UI
→ ha sikertelen: AP fallback + provisioning / lokális elérés
5. CLIENT mód
5.1 Cél

A kliensnél használt eszköz tréningvégrehajtása és telemetria küldése.

5.2 Működés

CLIENT módban az eszköz:

a client_ssid hálózatra csatlakozik

a háttérben fenntartja az MQTT kapcsolatot

nem szolgál ki admin web UI-t

hálózati hiba esetén offline tréningképes marad

5.3 Szolgáltatások

Web UI: tiltott

MQTT: engedélyezett

provisioning: csak célzottan indítható

helyi UI: aktív

5.4 Javasolt boot viselkedés
role = CLIENT
→ próbál csatlakozni client_ssid-re
→ ha sikeres: STA mód + MQTT
→ ha sikertelen: offline működés + későbbi reconnect
6. OFFLINE mód
6.1 Cél

Hálózat nélküli helyi működés.

6.2 Működés

OFFLINE módban az eszköz:

nem csatlakozik WiFi-re

nem indít AP-t normál esetben

nem használ MQTT-t

csak helyi kijelzőn és érintéssel működik

6.3 Szolgáltatások

Web UI: tiltott

MQTT: tiltott

WiFi: kikapcsolva

helyi UI: aktív

7. Provisioning
7.1 Cél

Az eszköz WiFi konfigurációjának elsődleges vagy újrakonfigurálási folyamata.

7.2 Provisioning trigger események

Provisioning mód indulhat, ha:

nincs érvényes WiFi konfiguráció

új készülék első indítása történik

a felhasználó kéri

config reset gesture történik

tréner újra szeretné konfigurálni a hálózatot

kliensnél új otthoni WiFi adatokat kell megadni

7.3 Provisioning AP

Az eszköz saját AP-t indít.

SSID formátum:

AIT-GO-{SN}

Példa:

AIT-GO-A1123456

Jelszó:

aitgo-setup

IP cím:

192.168.4.1
7.4 Provisioning web oldal

A provisioning oldalon a felhasználó megadhatja:

role: TRAINER / CLIENT / OFFLINE

trainer_ssid

trainer_pass

client_ssid

client_pass

Javasolt viselkedés:

mindkét credential pár tárolható legyen

a role határozza meg, melyik hálózat legyen aktív

később role-váltáskor ne kelljen újra megadni az adatokat

7.5 Mentés

A mentés helye:

/config.json

A provisioning végén:

mentés → validálás → reboot
8. Javasolt konfigurációs modell

Példa config.json:

{
  "mode": "trainer",
  "trainer_ssid": "AITGO_Trainer_WiFi",
  "trainer_pass": "trainer_password",
  "client_ssid": "ClientHomeWiFi",
  "client_pass": "client_password",
  "mqtt_host": "broker.example.com",
  "mqtt_port": 8883,
  "mqtt_user": "aitgo_user",
  "mqtt_pass": "secret"
}

A konfigurációban célszerű mindkét WiFi párt megőrizni.

9. WiFi állapotok

A wifi_manager belső állapotgépe javasoltan az alábbi állapotokat használja:

WIFI_DISABLED
WIFI_IDLE
WIFI_STA_CONNECTING
WIFI_STA_CONNECTED
WIFI_STA_FAILED
WIFI_AP_ACTIVE
WIFI_RECOVERING
10. WiFi állapotok jelentése
WIFI_DISABLED

A WiFi teljesen ki van kapcsolva.

Használat:

OFFLINE mód

energiatakarékos állapot

WIFI_IDLE

A modul inicializált, de éppen nem próbál kapcsolódni.

WIFI_STA_CONNECTING

Aktív STA csatlakozási kísérlet folyik.

WIFI_STA_CONNECTED

Az eszköz sikeresen csatlakozott a célhálózathoz.

Lekérdezhető adatok:

SSID

IP

RSSI

csatlakozás ideje

WIFI_STA_FAILED

A csatlakozás nem sikerült.

Ekkor role-függő fallback történik.

WIFI_AP_ACTIVE

Provisioning vagy trainer fallback AP fut.

WIFI_RECOVERING

Hálózati hiba utáni újracsatlakozási periódus.

11. Role-specifikus fallback logika
11.1 TRAINER fallback

Ha a trainer_ssid nem elérhető vagy a csatlakozás sikertelen:

indulhat AP fallback

a web UI továbbra is elérhető marad

MQTT továbbra is tiltott

Ajánlott stratégia:

3 sikertelen STA próbálkozás
→ AP fallback
11.2 CLIENT fallback

Ha a client_ssid nem elérhető vagy a csatlakozás megszakad:

ne induljon automatikusan admin AP

az eszköz maradjon működőképes offline módban

reconnect próbálkozások fussanak a háttérben

tréning ne álljon le

Ajánlott stratégia:

csatlakozási hiba
→ offline működés
→ időzített reconnect
11.3 OFFLINE fallback

Nincs hálózati fallback.

12. Reconnect stratégia

A reconnect viselkedés legyen fokozatos és watchdog-barát.

Ajánlott backoff:

1 s
2 s
5 s
10 s
30 s
60 s

Szabályok:

WiFi reconnect ne blokkolja a fő loopot

tréning alatt a reconnect kisebb intenzitással fusson

hosszú kiesés esetén is maradjon helyi működés

13. Tréning alatti WiFi viselkedés

A tréning elsődleges funkció.

Ezért tréning közben:

ne fusson agresszív hálózati scan

ne legyen folyamatos reconnect spam

ne okozzon UI akadozást

ne zavarja az audio oldalt

Javasolt szabály:

training_active = true
→ scan minimalizálása
→ reconnect ritkítása
→ MQTT csak könnyű háttérfolyamat

Ez összhangban van a v4.1 specifikáció szándékával is, amely tréning alatt visszafogott hálózati működést ír le.

14. WiFi scan stratégia
14.1 TRAINER módban

bootkor scan engedélyezett

AP fallback döntéshez scan használható

web UI provisioningnél scan lista ajánlott

14.2 CLIENT módban

bootkor egyszeri scan megengedett

tréning alatt csak korlátozott scan

reconnect célzott legyen az ismert SSID-re

14.3 OFFLINE módban

scan tiltott

15. Provisioning UX javaslat

IoT eszközöknél a legjobb gyakorlat:

eszköz AP módba lép

telefon/laptop csatlakozik

böngésző megnyitja 192.168.4.1

felhasználó kiválasztja a role-t

megadja a WiFi adatokat

mentés

újraindítás

normál működés

Javasolt plusz elemek:

WiFi scan lista

SSID kézi beírás lehetősége

role-választó

firmware verzió kijelzés

SN kijelzés

MAC kijelzés

“Mentés és újraindítás” gomb

16. Config reset gesture

A terepi support miatt erősen ajánlott.

Javasolt működés:

Boot közben 5 másodperc folyamatos érintés
→ WiFi config reset
→ provisioning AP indul

Opcionális finomítás:

csak WiFi adatok törlése

teljes config reset

megerősítő képernyő

17. Hálózati státusz adatok

A wifi_manager biztosítson egységes lekérdezhető státuszt:

aktuális role

WiFi state

aktuális SSID

IP cím

RSSI

AP aktív-e

provisioning aktív-e

utolsó hiba oka

utolsó csatlakozás ideje

reconnect számláló

Ez a web, UI és MQTT modul számára is hasznos.

18. Javasolt interfész

A firmware-ben javasolt publikus API:

void wifi_begin();
void wifi_loop();
void wifi_set_role(NetworkRole role);
void wifi_start_provisioning_ap();
void wifi_stop_provisioning_ap();
bool wifi_is_connected();
bool wifi_is_ap_active();
String wifi_get_ssid();
String wifi_get_ip();
int wifi_get_rssi();
WifiState wifi_get_state();

Kiegészítő javaslat:

bool wifi_should_web_be_enabled();
bool wifi_should_mqtt_be_enabled();
bool wifi_is_training_network_quiet_mode();
19. Hibakezelés
19.1 Hibák típusai

rossz jelszó

SSID nem látható

DHCP hiba

kapcsolat megszakadt

AP indítási hiba

19.2 Kezelési elvek

hiba ne blokkolja a tréninget

hiba jelenjen meg diagnosztikai logban

UI-ban legyen egyszerű ikon vagy státusz

a fallback determinisztikus legyen

20. Biztonsági megfontolások

Provisioning és hálózatkezelés során:

AP jelszó kötelező

provisioning oldal csak lokálisan legyen elérhető

kliens módban admin web UI tiltott

credential mentés strukturáltan történjen

MQTT jelszó és WiFi jelszó ne jelenjen meg UI-n nyíltan

Lehetséges későbbi bővítések:

credential titkosítás

provisioning timeout

egyszer használatos setup mód

21. Fejlesztési ajánlások

A jelenlegi demó firmware-ből a végleges irányba haladva a következő lépések ajánlottak:

a demóhoz beégetett fix SSID-k eltávolítása

role-alapú wifi logika bevezetése

TRAINER AP fallback véglegesítése

CLIENT reconnect stratégia véglegesítése

provisioning UI készítése

web és mqtt engedélyezés role alapján

hálózati státusz API egységesítése

22. Tervezési alapelvek

Az AIT-GO WiFi kezelése során az alábbi alapelvek érvényesek:

a tréning fontosabb, mint a hálózat

a role dönti el a hálózati viselkedést

provisioning bármikor újrahívható legyen

CLIENT mód ne váljon admin AP-vá automatikusan

TRAINER mód maradjon könnyen elérhető

reconnect ne terhelje túl a rendszert

a hálózati logika legyen egyszerű és determinisztikus

23. Összefoglalás

A wifi_manager modul az AIT-GO hálózati működésének központi eleme.

Feladata, hogy:

elkülönítse a TRAINER és CLIENT hálózati szerepet

megbízható provisioninget biztosítson

stabil reconnect stratégiát adjon

ne veszélyeztesse a tréning működését

A végleges cél egy olyan firmware, amely:

trénernél egyszerűen konfigurálható

kliensnél megbízhatóan dolgozik

hálózati hiba esetén is használható marad

több eszköz esetén is jól kezelhető