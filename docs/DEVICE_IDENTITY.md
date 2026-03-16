# AIT-GO Device Identity

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO eszközök egyedi azonosításának rendszerét írja le.

Célja:

- minden eszköz egyedi azonosítása
- egyszerre több készülék használatának támogatása
- stabil MQTT topic struktúra biztosítása
- provisioning AP azonosítása
- telemetria és log rendszer egységesítése

Az azonosítás alapja az **ESP32 eFuse MAC cím**.

---

# 2. Az eszközazonosítás alapelvei

Az AIT-GO rendszerben minden készüléknek rendelkeznie kell:

- egy **stabil sorozatszámmal (SN)**
- egy **AP SSID névvel**
- egy **MQTT device ID-val**
- egy **UI-ban megjelenő azonosítóval**

Az azonosító **nem változhat firmware frissítés után sem**.

Az azonosító **nem tárolódik fájlban**, hanem a **MAC cím alapján számolódik ki**.

---

# 3. ESP32 MAC cím

Az ESP32 minden példánya egyedi eFuse MAC címmel rendelkezik.

Példa:

```text
MAC: 7C:DF:A1:12:34:56

Ez garantáltan globálisan egyedi.

A firmware ezt használja az azonosítók generálására.

4. Sorozatszám (SN)

Az AIT-GO eszköz sorozatszáma a MAC cím rövidített változatából készül.

Formátum:

AITGO-XXXXXXXX

ahol:

XXXXXXXX = MAC utolsó 4 byte hex

Példa:

MAC: 7C:DF:A1:12:34:56

SN:

AITGO-123456

vagy hosszabb formában:

AITGO-A1123456

Ajánlott formátum:

AITGO-A1123456

Ez:

rövid

jól olvasható

egyedi

5. AP SSID generálás

Provisioning során az eszköz saját WiFi hálózatot hoz létre.

SSID formátum:

AIT-GO-XXXXXXXX

ahol:

XXXXXXXX = SN utolsó 8 karaktere

Példa:

AIT-GO-A1123456

Ez lehetővé teszi, hogy több készülék egyszerre provisioning módba lépjen.

6. AP jelszó

Provisioning AP jelszó:

aitgo-setup

vagy opcionálisan:

aitgo-{SN_last4}

Példa:

aitgo-3456

Ez növeli a biztonságot.

7. MQTT device ID

Az MQTT kliens azonosító az SN alapján generálódik.

Formátum:

aitgo-{sn_lowercase}

Példa:

aitgo-aitgo-a1123456

vagy rövidebb:

aitgo-a1123456

Ajánlott:

aitgo-a1123456

Ez lesz az MQTT client ID.

8. MQTT topic struktúra

Az MQTT topic hierarchia az eszköz SN-re épül.

Alap prefix:

aitgo/{device_sn}/

Példa:

aitgo/AITGO-A1123456/
8.1 Status topicok

Runtime állapot:

aitgo/AITGO-A1123456/status/runtime

Network állapot:

aitgo/AITGO-A1123456/status/network
8.2 Event topicok

Tréning események:

aitgo/AITGO-A1123456/event/training

Rendszer események:

aitgo/AITGO-A1123456/event/system
8.3 Command topicok

Parancs kérés:

aitgo/AITGO-A1123456/cmd/request

Parancs végrehajtás:

aitgo/AITGO-A1123456/cmd/set

Válasz:

aitgo/AITGO-A1123456/reply
9. UI megjelenítés

Az eszközazonosító a UI-ban is megjelenik.

Boot képernyő:

AIT-GO
SN: AITGO-A1123456
FW: v0.2.16

Diagnosztikai képernyő:

SN
MAC
IP
WiFi RSSI
MQTT state
10. Provisioning során használt azonosítás

Provisioning folyamat:

eszköz AP módba lép

felhasználó csatlakozik

böngészőből elérhető:

http://192.168.4.1

A provisioning oldalon látszik:

Device: AITGO-A1123456
MAC: 7C:DF:A1:12:34:56
Firmware: v0.2.16

Ez segít az eszköz azonosításában.

11. SN generálás implementáció

C++ példa:

String generateSerialNumber()
{
    uint64_t mac = ESP.getEfuseMac();

    uint32_t low = mac & 0xFFFFFFFF;

    char sn[20];
    sprintf(sn, "AITGO-%08X", low);

    return String(sn);
}

Ez minden eszközön stabil SN-t ad.

12. AP SSID generálás implementáció
String generateAPSSID()
{
    String sn = generateSerialNumber();

    return "AIT-GO-" + sn.substring(6);
}

Példa:

AIT-GO-A1123456
13. MQTT client ID generálás
String generateMQTTClientID()
{
    String sn = generateSerialNumber();
    sn.toLowerCase();

    return "aitgo-" + sn.substring(6);
}

Eredmény:

aitgo-a1123456
14. Több eszköz egy helyen

Egy rendelőben több AIT-GO eszköz is működhet.

Példa:

AIT-GO-A1123456
AIT-GO-A11289AF
AIT-GO-A112C9D1

Provisioning során így könnyen megkülönböztethetők.

15. Biztonsági megfontolások

Az SN:

nem tartalmaz személyes adatot

nem módosítható

nem függ konfigurációtól

firmware frissítés után is azonos marad

Ez garantálja a stabil eszközazonosítást.

16. Tervezési alapelvek

Az AIT-GO eszközazonosítás tervezése során az alábbi elvek érvényesek:

MAC alapú azonosítás

determinisztikus SN generálás

konfigurációtól független működés

provisioning támogatása

MQTT topic stabilitás

17. Jövőbeli bővítések

Tervezett fejlesztések:

QR kód a provisioning képernyőn

SN címke a készülékházon

central device registry

fleet management rendszer