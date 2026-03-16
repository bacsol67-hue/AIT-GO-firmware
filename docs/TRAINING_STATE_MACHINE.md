# AIT-GO Training State Machine

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO  

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO tréning működésének állapotgépét írja le.

Célja:

- a tréning logika determinisztikus definiálása
- az állapotok és átmenetek rögzítése
- a protokoll korlátozások dokumentálása
- a firmware implementáció segítése

Ez a modul a firmware **protocol** komponensében valósul meg.

---

# 2. A Berard-AIT tréning logika alapjai

Az AIT-GO rendszer a klasszikus **Berard AIT protokollt** követi.

A tréning szerkezete:


10–12 nap
napi 2 blokk
egy blokk = 30 perc
két blokk között minimum 3 óra


Összesen:


20–24 blokk


Az AIT-GO implementáció alapértelmezett konfigurációja:


20 blokk


---

# 3. Állapotgép áttekintés

A tréning működése állapotgép alapú.

A fő állapotok:


STATE_IDLE
STATE_READY
STATE_PLAYING
STATE_PAUSED
STATE_FINISHED
STATE_ERROR


Az állapotgépet külön **gate logika** védi.

---

# 4. Gate állapotok

A gate állapotok megakadályozzák a tréning indítását.

Lehetséges gate állapotok:


PROTO_GATE_NONE
PROTO_GATE_NO_CLIENT
PROTO_GATE_NO_HEADPHONE
PROTO_GATE_WAIT_3H
PROTO_GATE_DAILY_LIMIT
PROTO_GATE_DONE


Ezek a UI-n is megjelennek.

---

# 5. Állapotgép blokkdiagram

```text
                 +------------------+
                 |    STATE_IDLE    |
                 +------------------+
                          |
                          |
                          v
                 +------------------+
                 |   STATE_READY    |
                 +------------------+
                          |
                          | Start training
                          v
                 +------------------+
                 |  STATE_PLAYING   |
                 +------------------+
                          |
          +---------------+---------------+
          |                               |
          v                               v
+------------------+            +------------------+
|   STATE_PAUSED   |            |  STATE_FINISHED  |
+------------------+            +------------------+
          |
          |
          v
   STATE_PLAYING
6. Állapotok részletes leírása
6.1 STATE_IDLE

Ez a firmware alapállapota.

Jellemzők:

nincs aktív kliens

nincs tréning konfigurálva

a rendszer várakozik

Megjelenítés:

Idle képernyő

Átmenetek:

kliens kiválasztása → STATE_READY
6.2 STATE_READY

A tréning indítható.

Feltételek:

van aktív kliens

nincs gate korlátozás

fejhallgató csatlakoztatva

Megjelenítés:

Ready képernyő
Play ikon

Átmenetek:

Start → STATE_PLAYING
6.3 STATE_PLAYING

A tréning aktívan fut.

Jellemzők:

zenelejátszás aktív

DSP pipeline aktív

notch szűrők alkalmazva

FFT számítás

blokk időzítés fut

Időtartam:

30 perc

Folyamat:

Music
DSP
Filter switching
FFT
Headphone output

Átmenetek:

Pause → STATE_PAUSED
Stop → STATE_FINISHED
Timeout → STATE_FINISHED
6.4 STATE_PAUSED

A tréning ideiglenesen megáll.

Jellemzők:

audio pipeline szünetel

időzítő megáll

Megjelenítés:

Pause ikon

Átmenetek:

Resume → STATE_PLAYING
Stop → STATE_FINISHED
6.5 STATE_FINISHED

A blokk befejeződött.

Feladatok:

blokk log mentése

blokk számláló növelése

következő blokk időzítés kiszámítása

Frissített adatok:

completed_blocks
last_block_time
daily_block_count

Átmenetek:

gate ellenőrzés → STATE_READY / gate állapot
6.6 STATE_ERROR

Ritka hibakezelő állapot.

Lehetséges okok:

SD hiba
audio pipeline hiba
codec hiba
file hiba

A tréning ilyenkor megszakad.

7. Gate logika

A gate rendszer szabályozza, hogy indítható-e tréning.

7.1 PROTO_GATE_NO_CLIENT

Nincs kiválasztott kliens.

Megjelenítés:

No client selected
7.2 PROTO_GATE_NO_HEADPHONE

A fejhallgató nincs csatlakoztatva.

Megjelenítés:

Headphones required

Ez fontos biztonsági védelem.

7.3 PROTO_GATE_WAIT_3H

A két blokk között minimum 3 óra várakozás.

Számítás:

last_block_time + 3h

Megjelenítés:

Wait until next block
7.4 PROTO_GATE_DAILY_LIMIT

Napi blokk limit elérve.

2 blokk / nap

Megjelenítés:

Daily limit reached
7.5 PROTO_GATE_DONE

A tréning teljes.

completed_blocks >= target_blocks

Megjelenítés:

Training complete
8. Tréning számlálók

A firmware a következő adatokat követi.

completed_blocks
daily_blocks
target_blocks
last_block_time
training_start_date

Ezek a /logs struktúrában tárolódnak.

9. Blokk időzítés

A blokk időzítése:

block_duration = 30 min

Időzítés:

millis alapú

Másodpercenként frissül a UI.

10. Tréning log struktúra

A blokk lezárásakor log keletkezik.

Példa:

{
  "client_id": 3,
  "block_index": 7,
  "timestamp": 1710522000,
  "duration": 1800,
  "result": "ok"
}
11. MQTT események

CLIENT módban események publikálódnak.

Topic:

aitgo/{device_sn}/event/training

Események:

training_started
training_paused
training_resumed
training_finished
12. UI állapotok

A kijelző a protokoll állapotát tükrözi.

Fő UI képernyők:

Idle screen
Ready screen
Training screen
Pause screen
Finished screen
Gate screen
13. Állapotgép implementáció

A firmware-ben a következő struktúrák ajánlottak.

enum ProtocolState
{
    STATE_IDLE,
    STATE_READY,
    STATE_PLAYING,
    STATE_PAUSED,
    STATE_FINISHED,
    STATE_ERROR
};

Gate enum:

enum ProtocolGate
{
    PROTO_GATE_NONE,
    PROTO_GATE_NO_CLIENT,
    PROTO_GATE_NO_HEADPHONE,
    PROTO_GATE_WAIT_3H,
    PROTO_GATE_DAILY_LIMIT,
    PROTO_GATE_DONE
};
14. Állapotváltás pszeudokód
switch(state)
{
case STATE_IDLE:
    if(active_client)
        state = STATE_READY;
    break;

case STATE_READY:
    if(start_pressed && gate == NONE)
        state = STATE_PLAYING;
    break;

case STATE_PLAYING:
    if(timeout)
        state = STATE_FINISHED;
    break;

case STATE_PAUSED:
    if(resume)
        state = STATE_PLAYING;
    break;

case STATE_FINISHED:
    evaluate_gates();
    break;
}
15. Tervezési alapelvek

Az állapotgépnek:

determinisztikusnak kell lennie

újraindítás után is konzisztensnek kell maradnia

a logoknak rekonstruálhatónak kell lenniük

a gate logikának mindig elsőbbsége van

16. Jövőbeli bővítések

Tervezett fejlesztések:

adaptív tréning
AI alapú filter javaslat
távoli monitoring
tréning statisztika
17. Összefoglalás

Az AIT-GO tréning logikája egy determinisztikus állapotgépen alapul.

Ez biztosítja:

a Berard protokoll betartását

a tréning stabil működését

a UI konzisztenciáját

a hálózati telemetria pontosságát