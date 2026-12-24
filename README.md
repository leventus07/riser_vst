# RISER

Plugins, die aus einem gesungenen Wort einen **Riser** bauen: ein Sog, der zum Wort hin anschwillt.
Du spielst das Wort in deiner DAW ab, das Plugin nimmt es auf, rechnet den Riser und du ziehst
ihn als WAV-Datei direkt in deine Spur.

| Plugin | Was es macht | Stand |
|---|---|---|
| **RISER - preVerse** | Reverse-Reverb-Riser (rückwärts laufender Hall) | fertig zum Testen |
| **RISER - echo** | Reverse-Delay-Riser (Echos im Takt, die zum Wort hin lauter werden) | fertig zum Testen |
| **RISER - choppa** | Silben-Stutter-Riser (eine Silbe im Takt wiederholt, 9 Effekt-Module, 9 Presets) | fertig zum Testen |

![RISER - preVerse, FX-Ansicht](docs/bilder/preverse-fx.png)

---

## 1. Plugin herunterladen (Windows)

Die Plugins werden automatisch auf GitHub gebaut. Du musst nichts selbst kompilieren.

1. Im Repository oben auf **Actions** klicken.
2. Links **Build** wählen und den obersten Lauf mit grünem Haken anklicken.
3. Ganz unten unter **Artifacts** auf **RISER-Windows** klicken. Es lädt eine ZIP-Datei herunter.
4. ZIP entpacken. Darin liegen:
   - `RISER - preVerse.vst3`, `RISER - echo.vst3` und `RISER - choppa.vst3` (die Plugins, je ein Ordner)
   - `RISER - preVerse.exe`, `RISER - echo.exe` und `RISER - choppa.exe` (dieselben Oberflächen ohne DAW, zum schnellen Ausprobieren)
   - `INSTALLATION.txt`

## 2. In FL Studio installieren

1. Die drei Ordner `RISER - preVerse.vst3`, `RISER - echo.vst3` und `RISER - choppa.vst3` nach
   `C:\Program Files\Common Files\VST3` kopieren (Windows fragt nach Administrator-Rechten, einfach bestätigen).
2. FL Studio: **Options → Manage plugins → Find installed plugins**.
3. Fertig. Die Plugins heißen in der Liste **RISER - preVerse**, **RISER - echo** und **RISER - choppa**.

## 3. So benutzt du preVerse

1. **Mixer:** Auf der Vocal-Spur einen freien Slot anklicken und **RISER - preVerse** laden.
   Oben rechts muss **INPUT OPEN** stehen.
2. **Wort abspielen:** Spiel die Stelle mit dem Wort ab. preVerse nimmt automatisch auf
   (bis 10 Sekunden) und rechnet den Riser sofort. Alternativ eine Audiodatei auf das Fenster ziehen.
3. **RAW:** Zeigt deine Aufnahme. Mit den zwei Griffen wählst du die Silbe, aus der der Riser
   entsteht. Die Griffe rasten an Silben ein, mit gedrückter **Alt**-Taste kannst du sie frei setzen.
   Doppelklick setzt die Auswahl zurück.
4. **FX:** Zeigt den fertigen Riser.
   - Großer Regler: Länge des Risers (0,5 bis 5 Sekunden).
   - **CLASSIC / PHONE / CHORUS:** Klangfarbe (normal, wie aus dem Telefon, mit Schwebung).
   - **TREMOLO** und **1/8 bis 1/64:** Lautstärke-Pulsieren im Tempo deines Projekts.
   - Punkt auf der Linie ziehen: nach oben schwillt der Riser früher an, nach unten später.
   - **LISTEN** spielt den Riser ab.
5. **Reinziehen:** Den orangen Balken **DRAG INTO DAW** (oder die Wellenform) in die Playlist ziehen.
   Das **Ende** des Clips gehört an den **Anfang** des Wortes.
6. **INPUT CLOSED** klicken, damit der Riser auf derselben Spur nicht wieder aufgenommen wird.

Jeder Riser wird zusätzlich in `Dokumente\RISER\preVerse` gespeichert (Ordner-Knopf unten rechts).
Aufnahme und Einstellungen werden mit dem FL-Studio-Projekt gespeichert.

![RISER - preVerse, RAW-Ansicht](docs/bilder/preverse-raw.png)

## 4. So benutzt du echo

echo baut einen rhythmischen Anlauf: Kopien der Silbe im Takt deines Projekts, die zum Wort hin
lauter werden (wie "Silbe umdrehen, Delay drauf, wieder umdrehen", nur in einem Schritt).

![RISER - echo, FX-Ansicht](docs/bilder/echo-fx.png)

1. **Mixer:** Auf der Vocal-Spur **RISER - echo** laden. Oben rechts muss **INPUT OPEN** stehen.
2. **Wort abspielen:** echo nimmt auf (bis 10 Sekunden) und rechnet sofort. Oder eine Audiodatei
   auf das Fenster ziehen.
3. **RAW:** Mit den zwei Griffen die Silbe wählen, die wiederholt wird (rasten an Silben ein,
   **Alt** = frei). Doppelklick setzt zurück.
4. **FX:**
   - Großer Regler **REPEATS**: wie viele Echos (2 bis 14). Darunter steht die Länge in Sekunden.
   - **GRID 1/2 bis 1/64**: Abstand der Echos im Tempo deines Projekts. **DOT** = punktiert (× 1,5),
     **TRIP** = Triole (× 2/3).
   - **CLASSIC / PHONE / CHORUS:** Klangfarbe (sauber, wie aus dem Telefon, breit und schwebend).
   - **PING-PONG:** Die Echos springen abwechselnd links und rechts (das erste links), weit hinten breiter, zum Wort hin enger.
   - Punkt auf der Linie ziehen: nach oben werden die Echos früher laut, nach unten später.
5. **Reinziehen:** Den Balken **DRAG INTO DAW** in die Playlist ziehen. Das **Ende** des Clips gehört
   an den **Anfang** des Wortes. Liegt das Wort auf dem Raster, liegen auch alle Echos auf dem Raster.
   Das letzte Echo kommt dann einen Rasterschritt vor dem Wort. Soll es direkt auf dem Wort landen
   (so klingen die meisten REPLIC8-Hörbeispiele), schieb den Clip um einen Rasterschritt nach rechts.
6. **INPUT CLOSED** klicken, damit der Clip auf derselben Spur nicht wieder aufgenommen wird.

Jeder Clip wird zusätzlich in `Dokumente\RISER\echo` gespeichert.

![RISER - echo, RAW-Ansicht](docs/bilder/echo-raw.png)

## 5. So benutzt du choppa

choppa nimmt **eine Silbe** und wiederholt sie im Takt direkt vor dem Wort (Stutter), zum Beispiel
"mo-mo-mo-money". Das Ende des Clips gehört wie bei preVerse an den Anfang des Wortes.

![RISER - choppa, Tab SOUND](docs/bilder/choppa-sound.png)

1. **Laden und aufnehmen:** wie bei preVerse. choppa auf die Vocal-Spur, **INPUT OPEN**, Wort abspielen
   (oder Audiodatei aufs Fenster ziehen).
2. **RECORDING:** Silbe anklicken, die wiederholt werden soll. Die roten Kanten ziehen, um sie zu kürzen
   (rasten an Silben ein, **Alt** = frei). Doppelklick = zurück zur ersten Silbe.
3. **RESULT:** der fertige Stutter. Die Linien zeigen, wo jede Wiederholung beginnt, rechts beginnt das Wort.
   Der grüne Bereich **RISER** ist der Rückwärts-Hall von SPACE, **FIT** ist Stille, damit der Clip auf
   ganzen Beats beginnt (**FIT BEAT**).
4. **Balken unter dem Ergebnis:** Lautstärke jeder Wiederholung ziehen (man kann über mehrere malen).
   Zahl anklicken = stumm, Doppelklick = zurück, **RESET** = alle zurück.
5. **Linke Seite:**
   - Großer Regler **REPEATS:** Anzahl der Wiederholungen (bis 8, 16, 32 oder 64, je nach Raster).
   - **RATE 1/2 bis 1/64**, **DOT** (punktiert), **TRIP** (Triole): Abstand der Wiederholungen im Songtempo.
   - **FULL:** die ganze Silbe einmal statt Stutter.
   - **TONE** (Tonhöhe, gleitet zum Wort zurück), **BUILD** (lauter oder leiser zum Wort hin),
     **LENGTH** (wie lange jede Wiederholung klingt: GAPS, ONE STEP, OVERLAP, WHOLE).
6. **Tab SOUND:** 9 Module, Name anklicken = an/aus.
   RUSH (schneller/langsamer/SCATTER), TAPE (Tape-Stop/-Start), ARP (Akkord als Arpeggio),
   OCTAVE (Oktave dazu), DIRT (Verzerrung/Bitcrusher), PHONE (Telefon-Filter, zwei Punkte ziehen),
   WIDE (Breite, Chorus, Flanger, Phaser), PAN (links/rechts-Muster), SPACE (Hall: RISER oder GATE).
   SCATTER, ARP RANDOM und PAN RANDOM nochmal anklicken = neues Zufallsmuster.
7. **Tab PATTERN:** zeigt, was jedes Modul auf den ersten 8 Wiederholungen macht. Zahl oben anklicken =
   diese Wiederholung allein anhören. **TONE MODE:** PITCH (nur Tonhöhe), FORMANT (nur Klangfarbe),
   BOTH (beides, wie schneller abspielen).
8. **Oben:** Presets (‹ Name ›, Klick auf den Namen = Liste), Würfel = Zufalls-Sound,
   Diskette = eigenes Preset speichern, Pfeile = Rückgängig / Wiederholen (Strg+Z / Strg+Umschalt+Z).
9. **Anhören:** **LISTEN** = Ergebnis, **CONTEXT** = Ergebnis und danach das Wort, **RAW** = deine Aufnahme.
10. **Reinziehen:** **DRAG RESULT** (oder die Wellenform) in die Playlist ziehen, Ende an den Wortanfang.
    Danach **INPUT CLOSED**.

Ergebnisse liegen zusätzlich in `Dokumente\RISER\choppa`, eigene Presets in `Dokumente\RISER\choppa\Presets`.

![RISER - choppa, Tab PATTERN](docs/bilder/choppa-pattern.png)

## 6. Mac und Logic (AU)

Der Mac-Build startet nur von Hand: **Actions → Build → Run workflow**, Haken bei
**Auch für Mac bauen**. Danach gibt es das Artifact **RISER-Mac** mit AU (für Logic), VST3 und
Standalone-Apps aller Plugins, für Apple Silicon und Intel. Die Anleitung liegt als `INSTALLATION.txt` bei.
Weil das Plugin nicht bei Apple signiert ist, muss man einmal den `xattr`-Befehl aus der Anleitung
im Terminal ausführen.

---

## Für Entwickler

### Aufbau

```
shared/vibe_core   Gemeinsamer Kern: Aufnahme, Silben-Erkennung, Offline-Rechnen, Faltungshall,
                   Filter, Vorhören, WAV-Export, Speichern im Projekt
shared/vibe_ui     Gemeinsame Oberfläche: Wellenform mit Griffen und Kurve, Regler, Knöpfe,
                   Drag-Balken, Statuszeile, Hilfe
plugins/preVerse   RISER - preVerse (Renderer, Processor, Editor)
plugins/echo       RISER - echo (Renderer, Processor, Editor)
plugins/choppa     RISER - choppa (Einstellungen + Presets, Renderer, Pitch-Shifter, Parameter,
                   Processor, Editor mit Modul-Karten und Pattern-Ansicht)
tools/vibe_render  Kommandozeile: rechnet einen Clip (preVerse, echo) aus einer WAV-Datei, ohne DAW
tools/choppa_render  Dasselbe für choppa (alle Presets und Module per Option)
tools/ui_snapshot, tools/choppa_snapshot  Speichern Bilder der Oberfläche (für Doku und Kontrolle),
                   ui_snapshot_echo für echo
tests/             Automatische Tests (laufen bei jedem Build auf GitHub)
```

Alle Plugins sind **Clip-Generatoren**: Sie verändern das Audio auf der Spur nicht, sondern nehmen
auf, rechnen im Hintergrund und geben eine WAV-Datei zum Reinziehen heraus.

### Selbst bauen

Voraussetzungen: CMake 3.22+, ein C++17-Compiler (Windows: Visual Studio 2022 mit "Desktopentwicklung
mit C++", Mac: Xcode), Git. JUCE 9.0.7 wird beim ersten Konfigurieren automatisch heruntergeladen.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target RISER_Plugins VibeTests
ctest --test-dir build -C Release --output-on-failure
```

Unter Linux braucht JUCE zusätzlich unter anderem `libasound2-dev libx11-dev libxrandr-dev
libxinerama-dev libxcursor-dev libxi-dev libxext-dev libfreetype-dev libfontconfig1-dev
libgl1-mesa-dev libegl-dev`.

Klang ohne DAW ausprobieren:

```bash
vibe_render preverse wort.wav riser.wav --length 60 --character phone --tremolo 16 --bpm 140
vibe_render echo wort.wav anlauf.wav --repeats 8 --grid 16 --dot --character chorus --pingpong --bpm 140
choppa_render wort.wav stutter.wav --preset "Crush Run" --bpm 140
choppa_render wort.wav stutter.wav --repeats 6 --grid 16 --on rush,pan --set rushMode=2   # 2 = SCATTER
```

### Wichtig

`PLUGIN_CODE` und `PLUGIN_MANUFACTURER_CODE` in `plugins/*/CMakeLists.txt` nie ändern,
sonst finden FL Studio und Logic die Plugins in alten Projekten nicht mehr.
