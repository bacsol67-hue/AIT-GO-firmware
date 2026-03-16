\# AIT-GO Firmware hálózati és MQTT architektúra



Verzió: 1.0  

Dátum: 2026-03  

Projekt: AIT-GO  



\---



\# 1. Cél



A firmware végleges stabil architektúrájának kialakítása az alábbi területeken:



\- WiFi kapcsolódás

\- eszköz konfiguráció (provisioning)

\- MQTT kommunikáció

\- egyedi eszközazonosítás (SN)



Az eszköz két külön üzemmódban működhet:



TRAINER  

CLIENT



\---



\# 2. Hálózati szerepkörök



\## TRAINER mód



Cél:

A készülék konfigurálása és tréningtervek beállítása.



Viselkedés:



WiFi kapcsolat:

trainer\_ssid



Ha a hálózat nem elérhető:



AP mód indul



Szolgáltatások:



Web UI: ENGEDÉLYEZETT  

MQTT: TILTOTT



\---



\## CLIENT mód



Cél:

A tréning végrehajtása és telemetria küldése.



WiFi kapcsolat:



client\_ssid



Szolgáltatások:



MQTT: ENGEDÉLYEZETT  

Web UI: TILTOTT



\---



\## OFFLINE mód



WiFi kikapcsolva.



MQTT kikapcsolva.



\---



\# 3. WiFi konfiguráció (Provisioning)



Az eszköz WiFi konfigurációja AP módban történik.



AP SSID formátum:



AIT-GO-{SN}



Példa:



AIT-GO-1A2B3C4D



AP jelszó:



aitgo-setup



AP IP:



192.168.4.1



\---



\# 4. Provisioning folyamat



1 Az eszköz bekapcsol



2 Ha nincs WiFi konfiguráció → AP mód



3 A felhasználó csatlakozik az AP hálózathoz



4 Böngészőben megnyitja:



http://192.168.4.1



5 A konfigurációs oldalon kiválasztja:



eszköz mód:



TRAINER  

CLIENT



WiFi adatok:



SSID  

password



6 Mentés



/config.json fájlba



7 Eszköz újraindul



\---



\# 5. Eszköz azonosítás (SN)



Az eszköz sorozatszáma az ESP32 eFuse MAC címéből generálódik.



Formátum:



AITGO-XXXXXXXX



Példa:



AITGO-1A2B3C4D



Felhasználás:



AP SSID

MQTT device id

UI kijelzés



\---



\# 6. MQTT architektúra



MQTT csak CLIENT módban aktív.



Topic struktúra:



aitgo/{device\_sn}/status/runtime  

aitgo/{device\_sn}/status/network  

aitgo/{device\_sn}/event/training  

aitgo/{device\_sn}/event/system  

aitgo/{device\_sn}/cmd/request  

aitgo/{device\_sn}/cmd/set  

aitgo/{device\_sn}/reply



\---



\# 7. Telemetria



Runtime státusz publikálás:



5 másodperc



Heartbeat:



300 másodperc



Payload tartalma:



device\_sn  

firmware  

protocol\_state  

active\_client  

completed\_blocks  

headphone  

volume\_offset  

timestamp



\---



\# 8. MQTT parancsok



Engedélyezett parancsok:



pause\_training  

resume\_training  

set\_volume\_offset  

refresh\_status  

ping



Tréning konfiguráció csak TRAINER Web UI-n keresztül módosítható.



\---



\# 9. Firmware modulok



device\_identity



feladata:



SN generálás  

AP SSID  

MQTT device ID



wifi\_manager



feladata:



WiFi kapcsolat  

AP provisioning  

üzemmód kezelés



web



feladata:



tréner web UI  

konfiguráció



mqtt



feladata:



telemetria  

parancs kezelés



telemetry



feladata:



runtime státusz  

event publikálás



\---



\# 10. Fejlesztési lépések



1 device\_identity modul létrehozása



2 wifi\_manager szerepkör alapú újraírása



3 AP provisioning UI implementálása



4 Web UI tiltása CLIENT módban



5 MQTT aktiválása csak CLIENT módban



6 telemetry modul implementálása



7 MQTT command handler



8 integrációs teszt



\---



\# 11. Tervezett jövőbeli fejlesztések



Bluetooth provisioning



OTA firmware frissítés



több eszköz kezelése



diagnosztikai telemetria

