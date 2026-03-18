# AIT-GO Audio Pipeline

Verzió: 1.1  
Dátum: 2026-03-18  
Projekt: AIT-GO

---

## Implementációs státusz

**AS-IS:**

- audio feldolgozás külön `audioTask` taskban fut Core0-n
- WAV lejátszás SD-ről működik
- headphone gate működik
- prompt és zene route-kezelés működik
- a prompt rendszer még kettős
- notch DSP tényleges terápiás bekötése még nincs véglegesítve

**TARGET:**

- egyetlen egységes audio ownership
- teljes notch DSP
- prompt és tréning audio közös, tiszta architektúrában

---

## Jelenlegi valós audio architektúra

```text
SD Card WAV file
        ↓
WAV Decoder
        ↓
Stereo Sample Stream
        ↓
(alap DSP / route / volume)
        ↓
I2S driver
        ↓
ES8388 codec
        ↓
Headphones
```

A dokumentációban szereplő teljes terápiás DSP lánc **célállapot**, nem minden eleme aktív ma még.

---

## Prompt kezelés – jelenlegi állapot

Jelenleg **két prompt útvonal él párhuzamosan**:

1. `prompt_player.cpp` – M5.Speaker útvonal, tréning promptokhoz
2. `prompts.cpp` – `/prompts/` könyvtárból blokkoló lejátszás, nem végleges architektúra

Ez átmeneti állapot, a cél az **egyetlen prompt útvonal**.

---

## Headphone detect – jelenlegi állapot

A jelenlegi firmware már **valódi I2C alapú headphone detectet** használ.

Megjegyzés:
- I2C cím: `0x33`
- regiszter: `0x20`
- tréning zene **nem indul**, ha a fejhallgató nincs csatlakoztatva
- promptok ettől még külön kezelhetők

---

## Audio task

Az audio feldolgozás külön FreeRTOS taskban fut.

- task: `audioTask`
- core: `Core0`
- jelenlegi stack méret: **12288 byte**
- dokumentált célérték: **77728 byte**

Ez jelenleg dokumentált technikai adósság.

---

## Queue-alapú vezérlés

A Core1 és Core0 közötti vezérlés `AudioCommand` queue-n keresztül történik. Ez a jelenlegi architektúra egyik jó és megtartandó része.

---

## Amit a dokumentum mostantól pontosan jelent

### Implementált

- WAV playback SD-ről
- Core0 audio task
- I2S → ES8388 → headphone route
- volume kezelés
- headphone gate

### Részben implementált

- prompt kezelés
- DSP architektúra szétválasztása

### Tervezett

- notch DSP
- végleges prompt ownership
- további audio diagnosztika
