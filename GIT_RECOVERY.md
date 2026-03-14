\# AIT-GO – Git biztonsági mentés és visszaállítás



Ez a dokumentum a stabil firmware állapotok gyors mentésére és visszaállítására szolgál.



\------------------------------------------------

STABIL ÁLLAPOT – 2026-03-14

\------------------------------------------------



Leírás:

UI stabil, boot képernyő rendben, dinamikus firmware verzió működik.



Tag neve:

ui\_dynamic\_version\_stable\_2026\_03\_14



Commit üzenet:

stable: UI restored + dynamic firmware version working



\------------------------------------------------

GYORS MENTÉS FEJLESZTÉS KÖZBEN

\------------------------------------------------



git add .

git commit -m "checkpoint: rövid leírás"



\------------------------------------------------

STABIL ÁLLAPOT TAG LÉTREHOZÁSA

\------------------------------------------------



git tag stabil\_nev\_YYYY\_MM\_DD



Példa:

git tag ui\_dynamic\_version\_stable\_2026\_03\_14



\------------------------------------------------

STABIL ÁLLAPOT LISTÁZÁSA

\------------------------------------------------



git tag --sort=-creatordate



\------------------------------------------------

TELJES VISSZAÁLLÁS STABIL ÁLLAPOTRA

\------------------------------------------------



git reset --hard ui\_dynamic\_version\_stable\_2026\_03\_14



\------------------------------------------------

EGY FÁJL VISSZAÁLLÍTÁSA TAGBŐL

\------------------------------------------------



git checkout ui\_dynamic\_version\_stable\_2026\_03\_14 -- src/ui.cpp



\------------------------------------------------

BIZTONSÁGI FEJLESZTŐI BRANCH

\------------------------------------------------



git branch demo\_safe\_ui



\------------------------------------------------

FONTOS SZABÁLY

\------------------------------------------------



Ha valami működik:



1\) git add .

2\) git commit

3\) git tag



Így bármikor vissza lehet térni a működő állapothoz.

