# AIT-GO Audio Pipeline

Verzió: 1.0  
Dátum: 2026-03  
Projekt: AIT-GO

---

# 1. Dokumentum célja

Ez a dokumentum az AIT-GO firmware audio feldolgozó rendszerét írja le.

Célja:

- az audio pipeline architektúra rögzítése
- a DSP feldolgozási lánc definiálása
- a notch szűrők működésének dokumentálása
- a Core0 audio task működésének leírása
- a valós idejű működés biztosítása

Az audio feldolgozás **külön CPU magon fut (Core0)**.

---

# 2. Audio architektúra

Az audio rendszer három fő részből áll:


Audio forrás
↓
DSP feldolgozás
↓
Audio kimenet


Az AIT-GO rendszerben a teljes feldolgozás **real-time történik**.

---

# 3. Audio pipeline áttekintő diagram

```text
SD Card WAV file
        ↓
WAV Decoder
        ↓
Stereo Sample Stream
        ↓
LP/HP filter switching
        ↓
Notch filters
        ↓
Volume control
        ↓
Soft clip + headroom
        ↓
FFT analysis
        ↓
I2S driver
        ↓
ES8388 codec
        ↓
Headphones
4. Audio forrás

Az audio forrás az SD kártyán tárolt WAV fájl.

Ajánlott formátum:

44.1 kHz
16 bit
stereo
PCM

Fájlok helye:

/musics/

Prompt hangok:

/prompts/
5. WAV dekóder

Feladata:

WAV fejléc olvasása

minták dekódolása

stereo sample stream előállítása

Kimenet:

int16_t left
int16_t right
6. DSP pipeline

A DSP lánc több egymás utáni feldolgozási lépésből áll.

DSP lánc:

LP/HP switching
↓
Notch filters
↓
Volume offset
↓
Soft clip
↓
Headroom scaling

Ez a lánc minden audio mintára lefut.

7. LP / HP szűrő váltás

A Berard-AIT tréning egyik alapelve a frekvenciatartományok váltakozása.

A rendszer két szűrő között vált:

Low Pass
High Pass

A váltás nem lehet hirtelen, mert pattanást okozna.

8. Crossfade

A váltás crossfade segítségével történik.

Crossfade hossza:

441 minta

Ez kb:

10 ms

A két szűrő outputja interpolálódik.

Példa:

out = (1 - a) * LP + a * HP

ahol:

a = fade progress
9. Notch szűrők

A notch szűrők a tréning terápiás részét adják.

A Berard módszerben a tréning során bizonyos frekvenciák jelentősen csökkentésre kerülnek.

Tipikus frekvenciák:

750 Hz
1000 Hz
1500 Hz
2000 Hz
3000 Hz
4000 Hz
8000 Hz

A notch szűrők mélysége:

≈ 40 dB
10. Notch filter implementáció

A notch szűrők biquad szűrőként implementálhatók.

Forma:

biquad notch

Szűrő képlet:

y[n] = b0 x[n] + b1 x[n−1] + b2 x[n−2]
       − a1 y[n−1] − a2 y[n−2]

A paramétereket az audiogram alapján lehet beállítani.

11. Aktív notch lista

A firmware-ben tárolt struktúra:

struct NotchFilter
{
    float frequency;
    float q;
    bool enabled;
};

Aktív lista:

NotchFilter g_notch_filters[6];
12. Notch feldolgozás pipeline-ban

A pipeline-ban:

sample
↓
notch1
↓
notch2
↓
notch3
↓
notch4
↓
notch5
↓
notch6

Ha a szűrő nincs aktiválva:

bypass
13. Volume offset

A tréner kalibráció során meghatározza a hangerő offsetet.

Példa:

-3 dB
+1 dB

Ez a pipeline-ban alkalmazódik.

14. Headroom scaling

A rendszer alkalmaz egy fix headroom értéket.

0.85

Ez megakadályozza a digitális clippinget.

15. Soft clip

A soft clip védi a fejhallgatót.

Funkció:

túlvezérlés elkerülése

torzítás csökkentése

Egyszerű implementáció:

tanh()

vagy

soft saturation curve
16. FFT analízis

Az FFT csak vizualizáció céljára készül.

Felhasználás:

UI spectrum display

Az FFT nem befolyásolja az audio kimenetet.

17. Audio task

Az audio feldolgozás külön FreeRTOS taskban fut.

Task:

audioTask

CPU mag:

Core0

Stack méret javasolt:

77728 byte

Ez a stabil működéshez szükséges.

18. Audio command queue

A Core1 és Core0 kommunikációja queue-n keresztül történik.

Queue:

AudioCommandQueue

Parancsok:

PLAY
STOP
PAUSE
SET_VOLUME
SET_NOTCH
PLAY_PROMPT
19. I2S driver

Az audio output az ESP32 I2S perifériáján keresztül történik.

Mintavétel:

44100 Hz

Bit depth:

16 bit

Csatornák:

stereo
20. Audio codec

Az audio DAC:

ES8388

Feladata:

digitális → analóg konverzió

fejhallgató meghajtás

hangerő szabályozás

21. Headphone detect

A rendszer ellenőrzi a fejhallgató jelenlétét.

Ha nincs fejhallgató:

PROTO_GATE_NO_HEADPHONE

Ez megakadályozza a tréning indítását.

22. Prompt hangok

Prompt hangok például:

start
pause
finish
warning

Ezek rövid hangok.

Forrás:

/prompts/
23. Prompt lejátszás

Prompt lejátszás történhet:

audio pipeline-on

vagy

direct speaker output

Ajánlott:

egységes pipeline

Ez stabilabb.

24. Buffer kezelés

A streaminghez buffer szükséges.

Javasolt buffer méret:

2048 samples

Ez csökkenti az SD olvasási jittert.

25. Real-time követelmények

Az audio pipeline követelményei:

determinisztikus futás

minimális latency

nincs heap allokáció

nincs blocking művelet

26. Teljes pipeline pszeudokód
sample = wav_decoder.read();

sample = lp_hp_switch(sample);

sample = notch_filters(sample);

sample = volume(sample);

sample = headroom(sample);

sample = soft_clip(sample);

fft_process(sample);

i2s_write(sample);
27. Stabilitási követelmények

A pipeline nem tartalmazhat:

malloc
free
delay
blocking IO

Minden buffer előre allokált.

28. Diagnosztikai adatok

Audio debug információk:

buffer underrun
i2s errors
sample drop
codec status

Ezek logolhatók.

29. Jövőbeli fejlesztések

Lehetséges bővítések:

adaptív notch
AI alapú frekvencia választás
valós idejű spektrum analízis
dinamikus hangerő görbe
30. Tervezési alapelvek

Az audio rendszer tervezése során az alábbi elvek érvényesek:

a DSP pipeline determinisztikus

minden feldolgozás Core0-n történik

UI és hálózat Core1-en fut

a notch szűrők modulárisak

a rendszer véd a túlvezérlés ellen

31. Összefoglalás

Az AIT-GO audio pipeline biztosítja:

stabil zenelejátszást

terápiás frekvencia szűrést

pattanásmentes szűrőváltást

fejhallgató védelmet

A rendszer a Berard AIT tréning alapelvei szerint működik.