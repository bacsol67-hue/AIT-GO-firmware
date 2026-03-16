# AIT-GO Provisioning UI

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO eszköz provisioning felületét definiálja.

A provisioning UI feladata:

- új eszköz konfigurálása
- WiFi hálózat megadása
- üzemmód (TRAINER / CLIENT / OFFLINE) kiválasztása
- MQTT paraméterek megadása (CLIENT módban)
- konfiguráció mentése

A provisioning felület egy **lokális weboldal**, amely az eszköz saját AP hálózatán érhető el.

---

# 2. Provisioning célja

Provisioning szükséges:

- új eszköz első indításakor
- tréner új WiFi hálózat beállításakor
- kliensnél új otthoni WiFi megadásakor
- config reset után
- firmware újratelepítés után

---

# 3. Provisioning indítása

Provisioning mód indul, ha:

- nincs WiFi konfiguráció
- config reset történt
- felhasználó kéri
- szerviz mód aktiválódik

Provisioning során az eszköz **Access Point módba lép**.

---

# 4. Provisioning AP

SSID formátum:


AIT-GO-{SN}


Példa:


AIT-GO-A1123456


Jelszó:


aitgo-setup


IP cím:


192.168.4.1


---

# 5. Provisioning folyamat

A tipikus provisioning folyamat:

1. eszköz AP módba lép
2. felhasználó csatlakozik WiFi-re
3. böngésző megnyitása
4. URL:


http://192.168.4.1


5. konfigurációs oldal betöltődik
6. felhasználó kitölti az adatokat
7. mentés
8. eszköz újraindul

---

# 6. Provisioning UI fő képernyő

A kezdő oldal információs jellegű.

Megjelenítendő adatok:


AIT-GO Device Setup
Serial Number
MAC Address
Firmware Version
Device Mode


Példa:


Device: AITGO-A1123456
MAC: 7C:DF:A1:12:34:56
Firmware: v0.2.16


---

# 7. Üzemmód kiválasztás

A felhasználó kiválaszthatja az eszköz szerepét.

Opciók:


TRAINER
CLIENT
OFFLINE


Magyarázat a UI-ban:

TRAINER:


Trainer device.
Provides Web UI for configuration.
MQTT disabled.


CLIENT:


Client device.
Used for training.
Web UI disabled.
MQTT telemetry enabled.


OFFLINE:


No network usage.
Local operation only.


---

# 8. WiFi konfiguráció

Provisioning során a felhasználó megadhatja:


Trainer WiFi SSID
Trainer WiFi password

Client WiFi SSID
Client WiFi password


Fontos:

- mindkét credential pár eltárolható
- role váltáskor nem kell újra megadni

---

# 9. WiFi hálózat lista

A provisioning UI javasolt funkciója:


WiFi Scan


A lista mutassa:


SSID
Signal strength
Encryption type


A felhasználó kiválaszthatja a hálózatot.

---

# 10. MQTT konfiguráció

CLIENT módban szükséges.

Mezők:


MQTT host
MQTT port
MQTT username
MQTT password


Példa:


broker.example.com
8883
aitgo_user


---

# 11. Mentés

A konfiguráció mentése a következő fájlba történik:


/config.json


Példa struktúra:

```json
{
  "mode": "client",
  "trainer_ssid": "AITGO_Clinic",
  "trainer_pass": "trainerpass",
  "client_ssid": "HomeWiFi",
  "client_pass": "clientpass",
  "mqtt_host": "broker.example.com",
  "mqtt_port": 8883,
  "mqtt_user": "aitgo_user",
  "mqtt_pass": "secret"
}
12. Mentési folyamat

A mentés lépései:

1 konfiguráció validálása
2 JSON generálás
3 LittleFS mentés
4 sikeres mentés visszajelzés
5 reboot
13. Hibakezelés

A UI jelenítse meg az alábbi hibákat:

WiFi hiba:

Cannot connect to network

MQTT hiba:

MQTT connection failed

Mentési hiba:

Configuration save failed
14. UI design irányelvek

A provisioning UI legyen:

mobilbarát

minimalista

egyoldalas

gyors

Ajánlott layout:

Device Info
Mode Selection
WiFi Settings
MQTT Settings
Save Button
15. Mentés gomb

A felhasználó a következő gombbal ment:

Save and Reboot

A mentés után az eszköz:

reboot
16. Provisioning biztonság

Biztonsági szabályok:

provisioning AP jelszóval védett

provisioning csak lokálisan elérhető

credential mezők nem jelennek meg plain text

MQTT jelszó rejtett

17. Provisioning timeout

Biztonsági okokból javasolt:

10 perc

Ha nincs konfiguráció:

AP újraindul

Ha már van konfiguráció:

AP kikapcsol

18. Config reset

A provisioning újrahívható gesture segítségével.

Javasolt működés:

Boot közben 5 másodperc érintés
→ config reset
→ provisioning AP indul
19. Diagnosztikai információk

Provisioning oldalon hasznos adatok:

SN
MAC
Firmware version
Free heap
PSRAM
20. Jövőbeli bővítések

Tervezett fejlesztések:

QR code a csatlakozáshoz
Bluetooth provisioning
OTA firmware update
Cloud registration
21. Tervezési alapelvek

A provisioning rendszer tervezési elvei:

egyszerű használat

gyors konfiguráció

stabil működés

mobil kompatibilitás

role-alapú hálózati működés támogatása

22. Összefoglalás

Az AIT-GO provisioning UI célja:

új eszköz gyors konfigurálása

WiFi és MQTT paraméterek megadása

role kiválasztása

stabil működés biztosítása

A rendszer úgy lett tervezve, hogy a tréner néhány perc alatt konfigurálni tudjon egy új eszközt.