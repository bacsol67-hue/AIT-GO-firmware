# AIT-GO MQTT Communication Protocol

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO eszközök MQTT kommunikációs protokollját definiálja.

Célja:

- telemetria küldése CLIENT eszközökről
- távoli eseményfigyelés
- diagnosztikai információk gyűjtése
- parancsok fogadása (opcionális)
- stabil és skálázható topic struktúra biztosítása

Az MQTT kommunikáció **csak CLIENT módban aktív**.

TRAINER módban az MQTT ki van kapcsolva.

---

# 2. MQTT architektúra

A kommunikáció egy **központi brokeren** keresztül történik.

Példa:

HiveMQ Cloud


AIT-GO CLIENT device
|
| MQTT
|
MQTT Broker
|
|
Monitoring / Dashboard


A tréner eszközök **nem kommunikálnak közvetlenül egymással**.

---

# 3. MQTT kapcsolat paraméterei

Példa konfiguráció:


broker: mqtt.example.com
port: 8883
protocol: MQTT over TLS
keepalive: 60s
client_id: aitgo-a1123456


Ajánlott:


QoS: 1
retain: false
clean_session: true


---

# 4. MQTT client ID

A client ID a DEVICE_IDENTITY modulból származik.

Formátum:


aitgo-{sn_lowercase}


Példa:


aitgo-a1123456


Ez garantálja, hogy minden eszköz egyedi MQTT kliens.

---

# 5. Topic struktúra

Az összes topic prefixe:


aitgo/{device_sn}/


Példa:


aitgo/AITGO-A1123456/


---

# 6. Topic kategóriák

Az MQTT topicok 4 fő csoportba tartoznak:


status
event
cmd
reply


---

# 7. Status topicok

A status topicok a rendszer aktuális állapotát jelentik.

---

## 7.1 Runtime status

Topic:


aitgo/{device_sn}/status/runtime


Példa:


aitgo/AITGO-A1123456/status/runtime


Frissítési idő:


5 másodperc


Payload példa:

```json
{
  "device_sn": "AITGO-A1123456",
  "fw_version": "0.2.16",
  "protocol_state": "STATE_PLAYING",
  "active_client": 3,
  "completed_blocks": 7,
  "headphone": true,
  "volume_offset": -2,
  "timestamp": 1710522000
}
7.2 Network status

Topic:

aitgo/{device_sn}/status/network

Frissítési idő:

30 másodperc

Payload példa:

{
  "device_sn": "AITGO-A1123456",
  "wifi_ssid": "ClientHomeWiFi",
  "ip": "192.168.1.52",
  "rssi": -64,
  "mqtt": "connected",
  "timestamp": 1710522000
}
8. Event topicok

Az event topicok eseményeket közölnek.

8.1 Training events

Topic:

aitgo/{device_sn}/event/training

Események:

training_started
training_paused
training_resumed
training_finished
block_completed

Payload példa:

{
  "event": "block_completed",
  "client_id": 3,
  "block_index": 8,
  "timestamp": 1710522000
}
8.2 System events

Topic:

aitgo/{device_sn}/event/system

Események:

boot
wifi_connected
wifi_lost
mqtt_connected
mqtt_disconnected
sd_error
codec_error

Payload példa:

{
  "event": "boot",
  "fw_version": "0.2.16",
  "timestamp": 1710522000
}
9. Command topicok

A command topicok távoli vezérlést tesznek lehetővé.

Ez opcionális funkció.

9.1 Command request

Topic:

aitgo/{device_sn}/cmd/request

Payload példa:

{
  "cmd": "ping"
}
9.2 Command set

Topic:

aitgo/{device_sn}/cmd/set

Lehetséges parancsok:

restart
pause_training
resume_training
request_status

Payload példa:

{
  "cmd": "request_status"
}
10. Reply topic

A reply topic a parancsokra adott válasz.

Topic:

aitgo/{device_sn}/reply

Payload példa:

{
  "reply": "pong",
  "timestamp": 1710522000
}
11. QoS stratégia

Ajánlott QoS:

status: QoS 0
event: QoS 1
cmd: QoS 1
reply: QoS 1

Indok:

státusz adat gyakran frissül

események nem veszhetnek el

12. Retain stratégia

Retain flag használata:

status/runtime → retain=true
status/network → retain=true
event → retain=false
cmd → retain=false

Ez lehetővé teszi, hogy egy dashboard azonnal megkapja az aktuális állapotot.

13. Kapcsolat újraépítés

Reconnect logika:

WiFi reconnect → MQTT reconnect
MQTT reconnect → új subscribe

Backoff stratégia:

1s
2s
5s
10s
30s
14. Offline működés

Ha a broker nem elérhető:

tréning működik

UI működik

események logba kerülnek

Az MQTT csak telemetria.

Nem kritikus komponens.

15. Biztonság

Ajánlott biztonsági megoldások:

TLS kapcsolat
username + password
ACL topic szűrés

Példa ACL:

aitgo/AITGO-A1123456/#

Ez megakadályozza, hogy más eszköz topicját írja.

16. Telemetria optimalizálás

Javasolt limit:

runtime status → 5s
network status → 30s
training events → azonnal

Ez minimalizálja a hálózati terhelést.

17. Diagnosztikai adatok

További opcionális topic:

aitgo/{device_sn}/status/diagnostics

Payload példa:

{
  "heap_free": 132000,
  "psram_free": 4120000,
  "cpu0": 35,
  "cpu1": 28,
  "uptime": 3600
}
18. Tervezési alapelvek

Az MQTT rendszer tervezése során az alábbi elvek érvényesek:

az MQTT nem kritikus komponens

tréning nem függ a hálózattól

topic struktúra stabil

payload JSON formátumú

eszköz SN azonosítja a topicot

19. Jövőbeli fejlesztések

Tervezett bővítések:

central monitoring dashboard
fleet management
OTA firmware frissítés MQTT-n
remote diagnostics
20. Összefoglalás

Az AIT-GO MQTT protokoll célja:

eszköz állapot telemetria

tréning események továbbítása

diagnosztika

opcionális távoli vezérlés

A rendszer úgy lett tervezve, hogy az MQTT kiesése nem akadályozza a tréning működését.