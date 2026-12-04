# BoingBallSaver v2.4.2 — Build- und Installationsanleitung

Erweiterte Fassung des Amiga-Boing-Ball-Screensavers von Sinphaltimus
(Original: https://github.com/Sinphaltimus/Amiga-Boing-Ball-Screensaver-for-Windows-10-and-11).
Original-Lizenz **MIT** bleibt erhalten; Änderungen (v2.4) © 2026 Markus Debus, CITRO Computer.

Repo-Struktur (relevante Teile):
- `src/BoingBallSaver_v2.4.2.cpp` — Quellcode
- `src/resource.h` — Control-/Ressourcen-IDs
- `src/BoingBallSaver.rc` — Dialog, Icon, Sounds, Manifest (bindet die WAVs über `../sounds/` ein)
- `src/BoingBallSaver.manifest` — Per-Monitor-V2-DPI + Visual Styles
- `src/BoingBallSaver.ico` — App-Icon
- `sounds/BoingBallF.wav`, `sounds/BoingBallW.wav` — Bounce-Sounds (Boden/Wand)
- `vsproject/BoingBallSaver/BoingBallSaver.vcxproj` — Visual-Studio-Projekt (erzeugt direkt eine `.scr`)

## Variante A — Visual Studio (empfohlen)
1. `BoingBallSaver.vcxproj` öffnen (VS 2022, Toolset v143).
2. Konfiguration **Release / x64** wählen und bauen.
3. Ergebnis ist direkt `BoingBallSaver.scr` (dank `<TargetExt>.scr</TargetExt>`).

Hinweise:
- Das Manifest wird über die `.rc` eingebettet; deshalb ist im Projekt
  `GenerateManifest=false` gesetzt (sonst doppeltes Manifest → Linkerfehler).
- Die benötigten Libs (`opengl32, glu32, winmm, gdi32, comdlg32, advapi32,
  comctl32`) werden per `#pragma comment(lib, …)` im Quellcode gelinkt.

## Variante B — MinGW-w64 (plattformunabhängig, auch per Cross-Build)
Aus dem Ordner `src/` ausführen (die `.rc` findet die WAVs über `../sounds/`):
```sh
cd src
x86_64-w64-mingw32-windres -DUNICODE -D_UNICODE -I. BoingBallSaver.rc -O coff -o resource.o
x86_64-w64-mingw32-g++ -municode -mwindows -O2 -DUNICODE -D_UNICODE \
  BoingBallSaver_v2.4.2.cpp resource.o -o ../BoingBallSaver_v2.4.2.scr \
  -lopengl32 -lglu32 -lwinmm -lgdi32 -lcomdlg32 -ladvapi32 -lcomctl32 \
  -static -static-libgcc -static-libstdc++
x86_64-w64-mingw32-strip ../BoingBallSaver_v2.4.2.scr
```
Der MinGW-Build hängt nur von System-DLLs ab (kein VC++-Redistributable nötig).

## Installieren
- Rechtsklick auf die `.scr` → **Testen** (ohne Installation) oder **Installieren**.
- Dauerhaft: `.scr` nach `C:\Windows\System32` kopieren (Adminrechte),
  dann in den Bildschirmschoner-Einstellungen „BoingBallSaver v2.4" wählen.
- Einstellungen: in den Bildschirmschoner-Einstellungen auf **Einstellungen…**
  (ruft die `.scr` mit `/c` auf) bzw. Rechtsklick → **Konfigurieren**.

## Installer bauen (Inno Setup)
Ein Installer-Skript liegt unter `installer/BoingBallSaver.iss`. Es installiert die
`.scr` nach `System32` (erscheint dann in der Bildschirmschoner-Auswahl) und bringt
eine Deinstallation mit.

1. Screensaver bauen (Variante A oder B) und als `BoingBallSaver_v2.4.2.scr` in den
   **Repo-Stammordner** legen (eine Ebene über `installer/`), oder `MyScrSource`
   im Skript anpassen.
2. [Inno Setup](https://jrsoftware.org/isdl.php) installieren.
3. `installer/BoingBallSaver.iss` öffnen und **Compile** — oder:
   `"%ProgramFiles(x86)%\Inno Setup 6\ISCC.exe" installer\BoingBallSaver.iss`
4. Ergebnis: `BoingBallSaver_v2.4.2_Setup.exe` im Repo-Stammordner.

**Signieren (empfohlen vor Veröffentlichung):** erst die `.scr` signieren, dann die
Installer-EXE – in Inno unter *Tools → Configure Sign Tools* ein Sign-Tool (z. B. dein
SimplySign/Certum-`signtool`) anlegen und im Skript die Zeile `; SignTool=signtool $f`
einkommentieren.

## Neu in v2.4.2
- **Fix:** Im Einstellungsdialog war kein Multimonitor-Modus vorausgewählt
  (CheckRadioButton-Bereich war durch die ID-Reihenfolge leer) — Radios werden
  jetzt explizit gesetzt.
- **Fix:** Im Unified-Modus verformte sich der Ball beim Verlassen des
  Hauptschirms (ultraweites Sichtfeld) — Unified nutzt jetzt ein flacheres FOV
  mit zurückgesetzter Kamera; Ball bleibt rund, Physik unverändert.

## Neu in v2.4.1
- **Fix:** Rechtsklick → „Konfigurieren" (und jeder Start ohne `/s`) öffnet jetzt
  den Einstellungsdialog statt den Screensaver zu starten. Die Kommandozeile folgt
  Microsoft KB 182383: nur `/s` startet, `/p` ist Vorschau, `/c` bzw. kein Argument
  zeigt die Einstellungen (modal zum Vordergrundfenster).

## Neu in v2.4
- Einstellungsdialog erweitert: **Beenden bei Mausbewegung**, **Bildrate**
  (VSync / Unbegrenzt / 30 / 60 / 120), **Ballgeschwindigkeit**, **Schatten-Deckkraft**.
- Beenden jetzt auch per **Mausbewegung** (abschaltbar), Tastatur-Fokus erzwungen.
- **Single-Modus** schwärzt die übrigen Monitore (vorher Desktop sichtbar).
- **Bildraten-Steuerung** statt ungebremster Schleife (VSync oder festes Limit).
- **Per-Monitor-V2-DPI** (Manifest + Laufzeit-Fallback).
- Robustes `/c /p /s`-Parsing; interne Aufräumarbeiten (Registry-/Fenster-Helfer,
  Konstanten, Debug-Gerüst entfernt).

## Hinweise
- Ungetestet: der eigentliche Screensaver-Betrieb (Vollbild/Multimonitor/OpenGL)
  muss auf echter Windows-Hardware geprüft werden.
- Zum signierten Release: die gebaute `.scr` kann anschließend codesigniert und
  z. B. per Inno Setup verteilt werden.
