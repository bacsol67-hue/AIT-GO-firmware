# AIT-GO Troubleshooting Guide

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum segíti az AIT-GO eszközök hibakeresését terepi környezetben.

Cél:

- gyors hibadiagnosztika
- tréner támogatás
- szerviz támogatás
- firmware hibák azonosítása

A dokumentum a leggyakoribb problémákat és azok megoldását tartalmazza.

---

# 2. Gyors diagnosztika

Ha az eszköz nem működik megfelelően, az alábbi sorrend javasolt:

1. eszköz újraindítás
2. fejhallgató ellenőrzése
3. SD kártya ellenőrzése
4. WiFi kapcsolat ellenőrzése
5. tréning állapot ellenőrzése

---

# 3. Boot problémák

## 3.1 Eszköz nem indul

Tünet:


kijelző fekete


Lehetséges okok:

- akkumulátor lemerült
- firmware sérült
- hardver hiba

Megoldás:

1. USB csatlakoztatás
2. újraindítás
3. firmware újratöltése

---

## 3.2 Boot képernyőn megáll

Tünet:


boot képernyő nem lép tovább


Lehetséges ok:


LittleFS mount hiba
SD mount hiba


Megoldás:

1. SD kártya kivétele
2. újraindítás
3. SD kártya ellenőrzése

---

# 4. Audio problémák

## 4.1 Nincs hang

Tünet:


tréning indul
de nincs hang


Lehetséges okok:

- fejhallgató nincs csatlakoztatva
- hangerő alacsony
- audio modul hiba

Ellenőrzés:

1. fejhallgató csatlakoztatás
2. hangerő ellenőrzés
3. másik fejhallgató kipróbálása

---

## 4.2 Pattogó hang

Tünet:


kattogás
pattanás


Lehetséges ok:


SD kártya lassú


Megoldás:


UHS-I / A1 microSD használata


---

## 4.3 Torz hang

Tünet:


zene torz


Lehetséges ok:


túl magas hangerő


Megoldás:


hangerő csökkentése


---

# 5. Fejhallgató problémák

## 5.1 Tréning nem indul

Tünet:


tréning gomb nem aktív


Lehetséges ok:


fejhallgató nincs csatlakoztatva


Megoldás:


fejhallgató csatlakoztatása


---

## 5.2 Egyik oldal halkabb

Lehetséges ok:


fejhallgató kábel sérült


Megoldás:


fejhallgató csere


---

# 6. WiFi problémák

## 6.1 Web felület nem elérhető

Trainer módban a web felület elérhető.

Lehetséges okok:


WiFi nincs csatlakozva
router probléma


Megoldás:

1. WiFi ellenőrzése
2. router újraindítása

---

## 6.2 Provisioning AP nem jelenik meg

Tünet:


AITGO-XXXX hálózat nem látható


Lehetséges ok:


eszköz már konfigurált


Megoldás:


factory reset


---

# 7. MQTT problémák

## 7.1 Telemetria nem érkezik

Tünet:


dashboard nem frissül


Lehetséges ok:


WiFi kapcsolat megszakadt


Megoldás:


WiFi újracsatlakozás


---

# 8. SD kártya problémák

## 8.1 Zene nem indul

Lehetséges ok:


SD kártya hiányzik


Megoldás:


SD kártya behelyezése


---

## 8.2 Lassú működés

Lehetséges ok:


lassú SD kártya


Ajánlott típus:


Class 10 / A1


---

# 9. Tréning problémák

## 9.1 Tréning nem indul

Lehetséges ok:


napi limit elérve


Megoldás:


következő nap


---

## 9.2 Tréning megszakad

Lehetséges ok:


fejhallgató kihúzva


Megoldás:


fejhallgató visszacsatlakoztatása


---

# 10. Factory reset

Factory reset szükséges ha:


WiFi konfiguráció hibás
eszköz nem csatlakozik


Reset után:


provisioning AP indul


---

# 11. Szerviz mód

Szerviz célra használható:


serial monitor


Információk:


boot log
wifi log
audio log


---

# 12. Firmware frissítés

Ha a probléma nem oldható meg:


firmware frissítés


Lépések:

1. USB csatlakoztatás
2. PlatformIO upload
3. eszköz újraindítás

---

# 13. Gyakori problémák összefoglalása

| Probléma | Ok | Megoldás |
|--------|------|----------|
| Nincs hang | fejhallgató | csatlakoztatás |
| Web UI nem elérhető | WiFi | router ellenőrzés |
| Zene akadozik | SD lassú | gyors SD |
| Tréning nem indul | limit | következő nap |

---

# 14. Mikor kell fejlesztői segítség

Az alábbi esetekben szükséges fejlesztő:


random reboot
audio pipeline crash
WiFi stack crash


---

# 15. Összefoglalás

Ez a dokumentum segít:

- gyors hibadiagnosztikában
- tréner támogatásban
- terepi hibák megoldásában

A cél az, hogy az AIT-GO eszközök:

- megbízhatóan működjenek
- gyorsan javíthatók legyenek
- minimális szerviz igényük legyen.