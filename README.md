# RISER

Plugins, die aus einem gesungenen Wort einen **Riser** bauen: ein Sog, der zum Wort hin anschwillt.
Du spielst das Wort in deiner DAW ab, das Plugin nimmt es auf, rechnet den Riser und du ziehst
ihn als WAV-Datei direkt in deine Spur.

| Plugin | Was es macht | Stand |
|---|---|---|
| **RISER - preVerse** | Reverse-Reverb-Riser (rückwärts laufender Hall) | fertig zum Testen |
| **RISER - echo** | Reverse-Delay-Riser (rückwärts laufende Echos im Takt) | geplant |
| **RISER - choppa** | Stutter-Effekte | geplant |

![RISER - preVerse, FX-Ansicht](docs/bilder/preverse-fx.png)

---

## 1. Plugin herunterladen (Windows)

Die Plugins werden automatisch auf GitHub gebaut. Du musst nichts selbst kompilieren.

1. Im Repository oben auf **Actions** klicken.
2. Links **Build** wählen und den obersten Lauf mit grünem Haken anklicken.
3. Ganz unten unter **Artifacts** auf **RISER-Windows** klicken. Es lädt eine ZIP-Datei herunter.
4. ZIP entpacken. Darin liegen:
   - `RISER - preVerse.vst3` (das Plugin, ein Ordner)
   - `RISER - preVerse.exe` (dieselbe Oberfläche ohne DAW, zum schnellen Ausprobieren)
   - `INSTALLATION.txt`

## 2. In FL Studio installieren

1. Den Ordner `RISER - preVerse.vst3` nach `C:\Program Files\Common Files\VST3` kopieren
   (Windows fragt nach Administrator-Rechten, einfach bestätigen).
2. FL Studio: **Options → Manage plugins → Find installed plugins**.
3. Fertig. Das Plugin heißt in der Liste **RISER - preVerse**.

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

## 4. Mac und Logic (AU)

Der Mac-Build startet nur von Hand: **Actions → Build → Run workflow**, Haken bei
**Auch für Mac bauen**. Danach gibt es das Artifact **RISER-Mac** mit AU (für Logic), VST3 und
einer Standalone-App, für Apple Silicon und Intel. Die Anleitung liegt als `INSTALLATION.txt` bei.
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
tools/vibe_render  Kommandozeile: rechnet einen Riser aus einer WAV-Datei, ohne DAW
tools/ui_snapshot  Speichert Bilder der Oberfläche (für Doku und Kontrolle)
tests/             Automatische Tests (laufen bei jedem Build auf GitHub)
```

Alle Plugins sind **Clip-Generatoren**: Sie verändern das Audio auf der Spur nicht, sondern nehmen
auf, rechnen im Hintergrund und geben eine WAV-Datei zum Reinziehen heraus.

### Selbst bauen

Voraussetzungen: CMake 3.22+, ein C++17-Compiler (Windows: Visual Studio 2022 mit "Desktopentwicklung
mit C++", Mac: Xcode), Git. JUCE 9.0.7 wird beim ersten Konfigurieren automatisch heruntergeladen.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --target PreVerse_VST3 PreVerse_Standalone VibeTests
ctest --test-dir build -C Release --output-on-failure
```

Unter Linux braucht JUCE zusätzlich unter anderem `libasound2-dev libx11-dev libxrandr-dev
libxinerama-dev libxcursor-dev libxi-dev libxext-dev libfreetype-dev libfontconfig1-dev
libgl1-mesa-dev libegl-dev`.

Klang ohne DAW ausprobieren:

```bash
vibe_render preverse wort.wav riser.wav --length 60 --character phone --tremolo 16 --bpm 140
```

### Wichtig

`PLUGIN_CODE` und `PLUGIN_MANUFACTURER_CODE` in `plugins/preVerse/CMakeLists.txt` nie ändern,
sonst finden FL Studio und Logic das Plugin in alten Projekten nicht mehr.
