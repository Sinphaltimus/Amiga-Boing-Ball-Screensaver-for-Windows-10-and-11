# BoingBallSaver – Änderungsdokumentation v2.4 / v2.4.1 / v2.4.2

Diese Datei dokumentiert die Änderungen gegenüber der Originalfassung **v2.3** von
Sinphaltimus (Amiga-Boing-Ball-Screensaver für Windows 10/11).

- **Basis:** v2.3, Lizenz **MIT** (unverändert; Original-Urheber und MIT-Lizenz bleiben erhalten).
- **Änderungen (v2.4 / v2.4.1 / v2.4.2):** © 2026 Markus Debus, CITRO Computer.
- **Betroffene Datei:** `BoingBallSaver_v2.4.2.cpp` (plus `resource.h`, `BoingBallSaver.rc`,
  `BoingBallSaver.manifest`, angepasste `BoingBallSaver.vcxproj`).

---

## 1. Das Wichtigste zuerst: Aufruf ohne Parameter startet nicht mehr den Screensaver

### 1.1 Symptom
Rechtsklick auf die `.scr` → **Konfigurieren** startete den Screensaver im Vollbild,
statt den Einstellungsdialog zu öffnen.

### 1.2 Ursache
Ein Windows-Screensaver ist eine normale ausführbare Datei, die über
**Kommandozeilen-Argumente** gesteuert wird. Welche Aktion ausgeführt werden soll,
teilt Windows ausschließlich über diese Argumente mit. Maßgeblich ist die von
Microsoft dokumentierte Konvention (KB 182383, „Screen Saver Command Line Arguments"):

| Aufruf              | Bedeutung                                              |
|---------------------|--------------------------------------------------------|
| `ScreenSaver`       | **Einstellungsdialog anzeigen** (kein Argument!)       |
| `ScreenSaver /c`    | Einstellungsdialog, modal zum Vordergrundfenster       |
| `ScreenSaver /c:N`  | Einstellungsdialog, modal zum Fenster mit Handle `N`   |
| `ScreenSaver /p N`  | Vorschau im Fenster mit Handle `N` (kleine Vorschau)   |
| `ScreenSaver /s`    | Screensaver im Vollbild starten                        |

Der **springende Punkt**: „Kein Argument" bedeutet laut Spezifikation **Einstellungen**,
**nicht** „Screensaver starten". Die Explorer-Aktion „Konfigurieren" ruft die `.scr`
genau so auf – ohne `/s`, je nach Windows-Version ohne Argument oder mit `/c`.

Der bisherige Parser (v2.3/v2.4) war aber so gebaut:

```text
enthält Kommandozeile "/c" oder "-c"  -> Einstellungen
enthält Kommandozeile "/p" oder "-p"  -> Vorschau
sonst (ALLES andere, inkl. leer)      -> Screensaver starten   <-- FALSCH
```

Der **Default-Zweig „sonst → starten"** ist die Fehlerquelle: Ein Aufruf ohne
erkanntes `/c`/`/p` – also auch der leere Aufruf der „Konfigurieren"-Aktion – landete
im Start-Zweig. Ergebnis: Der Screensaver lief los, statt den Dialog zu zeigen.

### 1.3 Korrektur (v2.4.1)
Die Logik folgt jetzt exakt der Microsoft-Konvention. Entscheidend ist die Umkehr des
Defaults: Es wird **nur noch bei explizitem `/s`** gestartet; alles andere – inklusive
„kein Argument" – öffnet die Einstellungen:

```text
/s  oder -s            -> Screensaver starten   (NUR hier)
/p  oder -p  [:|_ ]N   -> Vorschau (Eltern-Handle N)
/c  oder -c  [:|_ ]N   -> Einstellungen (modal zu N)
kein Argument / leer   -> Einstellungen
unbekanntes Argument   -> Einstellungen         (sicherer Default)
```

Umgesetzt in `ParseCmdLine()`; der Konfig-Zweig in `wWinMain()` setzt zusätzlich
`GetForegroundWindow()` als Eltern-Fenster, falls kein Handle übergeben wurde
(KB: „modal to the foreground window"). Dadurch erscheint der Dialog auch nicht mehr
hinter dem Bildschirmschoner-Einstellungsfenster.

### 1.4 Warum das sicher ist und nichts kaputt macht
Die naheliegende Sorge wäre: „Wenn ‚kein Parameter' jetzt die Einstellungen öffnet –
startet der Screensaver dann im normalen Betrieb überhaupt noch?" **Ja**, und zwar
aus einem einfachen Grund: Windows startet einen Screensaver **immer mit `/s`** –

- beim automatischen Start nach Leerlauf (aus `HKCU\Control Panel\Desktop\SCRNSAVE.EXE`),
- über den Button **Vorschau** in den Bildschirmschoner-Einstellungen,
- über die Explorer-Aktion **Testen**.

Alle drei liefern `/s` und laufen daher unverändert. **Ohne** `/s` wird der Saver nur
von Dingen aufgerufen, die ohnehin den Dialog zeigen sollen:

- die Explorer-Aktion **Konfigurieren**,
- der Button **Einstellungen…** in den Bildschirmschoner-Einstellungen (`/c:HWND`),
- der direkte Start der Datei per Doppelklick aus einem Ordner.

Es gibt also **keine** reguläre Situation, in der „kein Parameter" eigentlich „starten"
bedeuten müsste. Die alte Variante war schlicht entgegen der Spezifikation und führte
genau zum beobachteten Fehlverhalten. Der neue sichere Default („unbekannt → Einstellungen")
ist zudem robuster: Selbst wenn eine künftige Windows-Version eine leicht andere
Konfigurations-Kommandozeile verwendet, landet man im Dialog statt im Vollbild.

### 1.5 Verifikation
Die Entscheidungstabelle wurde deterministisch getestet (eigenständiger Unit-Test der
reinen Parser-Logik, ohne Windows). Alle Fälle grün:

| Eingabe       | Ergebnis         | Eltern-Handle |
|---------------|------------------|---------------|
| (null) / `""` / `"   "` | Einstellungen | – |
| `/s` `/S` `-s` `  /s` | Starten | – |
| `/c` `/C` `-c` | Einstellungen | – |
| `/c:1234` / `/c 1234` | Einstellungen | 1234 |
| `/p 5678` / `/p:5678` / `/P 42` | Vorschau | 5678 / 42 |
| `/a 99` (unbekannt) | Einstellungen | 99 |

> Hinweis: Der tatsächliche Screensaver-/Vorschau-Betrieb (Vollbild, OpenGL,
> Multimonitor) ist nicht in einer Nicht-Windows-Umgebung testbar und sollte auf
> echter Windows-Hardware gegengeprüft werden.

---

## 2. Neuer, erweiterter Einstellungsdialog

Der Dialog (`IDD_CONFIG`, Prozedur `ConfigDlgProc`) wurde vergrößert und um mehrere
Optionen ergänzt. Alle Werte werden unter
`HKCU\Software\AirTwerx\BoingBallSaver` gespeichert (in 32- **und** 64-Bit-Hive gespiegelt).

### 2.1 Bestehende Optionen (unverändert)
- Bodenschatten, Wandschatten, Gitter, **Ton**, klassische Ball-Geometrie,
  Ball-Beleuchtung, Hintergrundfarbe, Multimonitor-Modus (Single/Extended/Replicated/Unified).

### 2.2 Neue Optionen
| Option (Dialog) | Registry-Wert | Werte | Standard | Wirkung |
|-----------------|---------------|-------|----------|---------|
| Beenden bei Mausbewegung | `ExitOnMouseMove` (DWORD 0/1) | an/aus | an | Siehe 3.1 |
| Bildrate | `FrameRateMode` (DWORD 0–4) | VSync / Unbegrenzt / 30 / 60 / 120 | VSync | Siehe 3.4 |
| Ballgeschwindigkeit | `BallSpeedPct` (DWORD) | 50–200 % | 100 % | skaliert `g_timeScale` |
| Schatten-Deckkraft | `ShadowOpacityPct` (DWORD) | 20–80 % | 40 % | Alpha der Schatten |

Dialog-technisch: `DS_CENTER` (zentriert), Zahlenwerte als Dropdown-Listen
(`CBS_DROPDOWNLIST`), Common-Controls v6 über das Manifest; `InitCommonControlsEx`
wird vor dem Dialog aufgerufen. „Restore Defaults" setzt auch die neuen Werte zurück.

---

## 3. Umgesetzte Verbesserungen aus dem Code-Review

### 3.1 Beenden per Mausbewegung (abschaltbar)
Bisher beendete nur ein Klick/Tastendruck den Saver, **nicht** eine Mausbewegung –
untypisch für einen Screensaver. Neu: In beiden Fensterprozeduren wird `WM_MOUSEMOVE`
ausgewertet (`HandleMouseMove()`). Verglichen wird in **Bildschirmkoordinaten**
(`GetCursorPos`), damit es über mehrere Monitore/Fenster hinweg konsistent ist; erst
ab einer Schwelle von `MOUSE_THRESHOLD` (6 px) wird beendet (verhindert Fehlauslösung
durch die initiale `WM_MOUSEMOVE`). Abschaltbar über die neue Option.

### 3.2 Zuverlässiges Beenden per Tastatur
`WS_POPUP`-Fenster mit `SWP_NOACTIVATE` erhalten nicht automatisch den Tastaturfokus –
Tastendrücke kamen u. U. nirgends an. Neu: Nach dem Erzeugen wird für das Hauptfenster
`SetForegroundWindow` + `SetFocus` gesetzt (auch nach einem Rebuild).

### 3.3 Single-Modus schwärzt die übrigen Monitore
Bisher deckte „Single" nur den Primärmonitor ab; auf den anderen blieb der Desktop
sichtbar (auch ein kleines Sicherheitsthema). Neu: `EnumSingleProc` erzeugt das
OpenGL-Fenster auf dem Primärmonitor und auf allen anderen schwarze Abdeck-Fenster
(eigene Fensterklasse `kBlankClassName` mit schwarzem Hintergrund-Brush,
`BlankWndProc`). Diese Abdeck-Fenster beenden den Saver ebenfalls bei Eingabe.

### 3.4 Bildraten-Steuerung statt ungebremster Schleife
Die alte Hauptschleife lief mit `Sleep(1)` praktisch ungebremst (unnötige GPU-Last,
Hitze, Stromverbrauch). Neu:
- **VSync** (Standard): `wglSwapIntervalEXT(1)`; `SwapBuffers` synchronisiert auf die
  Bildwiederholrate. Ist VSync nicht verfügbar, wird automatisch auf 60 FPS begrenzt.
- **Festes Limit** (30/60/120): `LimitFrameRate()` mit QPC-basiertem Timing
  (`timeBeginPeriod(1)` für genaues `Sleep`, letzter Rest per Spin-Wait).
- **Unbegrenzt**: wie bisher ungebremst (für Benchmarks).

### 3.5 Per-Monitor-V2-DPI-Awareness
Die alte Fassung hatte nur das Standard-`asInvoker`-Manifest (keine DPI-Awareness) →
auf Mixed-DPI-Multimonitor-Setups falsche Fenstergrößen/Unschärfe. Neu:
`BoingBallSaver.manifest` deklariert **PerMonitorV2**; zusätzlich ruft
`EnablePerMonitorDpi()` zur Laufzeit `SetProcessDpiAwarenessContext` als Fallback auf.

### 3.6 Build erzeugt direkt eine `.scr`
Das VS-Projekt war `Application` ohne `<TargetExt>`, erzeugte also eine `.exe`. Neu:
`<TargetExt>.scr</TargetExt>` → der Build liefert direkt `BoingBallSaver.scr`.
Weil das Manifest über die `.rc` eingebettet wird, ist `<GenerateManifest>false</GenerateManifest>`
gesetzt (sonst doppeltes Manifest → Linkerfehler).

### 3.7 App-Icon
`BoingBallSaver.ico` wird jetzt über die `.rc` eingebettet (`IDI_APPICON`), damit die
`.scr` in der Bildschirmschoner-Auswahl ein eigenes Icon hat.

### 3.8 Fix (v2.4.2): Kein Multimonitor-Modus im Dialog vorausgewählt
**Symptom:** Im Einstellungsdialog war keiner der vier Radio-Buttons
(Single/Extended/Replicated/Unified) aktiv.
**Ursache:** Die Vorauswahl lief über
`CheckRadioButton(hDlg, IDC_MONITOR_SINGLE, IDC_MONITOR_UNIFIED, …)`. Diese API
erwartet `idFirst ≤ idLast`. Die IDs sind aber:
`IDC_MONITOR_EXTENDED=1009`, `REPLICATED=1010`, `UNIFIED=1011`, `SINGLE=1012` —
`IDC_MONITOR_SINGLE` (1012) ist also numerisch **hinter** `IDC_MONITOR_UNIFIED` (1011).
Der übergebene Bereich `[1012 … 1011]` ist damit leer, und es wird **kein** Radio
angehakt. (Der Originalautor hatte die Radios bewusst einzeln gesetzt und im Code
vermerkt „without relying on grouping" — beim Umbau auf `CheckRadioButton` ging das
verloren.)
**Korrektur:** Die Radios werden wieder **explizit** gesetzt (alle vier auf
`BST_UNCHECKED`, dann der aktive auf `BST_CHECKED`). Das ist unabhängig von der
ID-Reihenfolge und der Dialog-Gruppierung.

### 3.9 Fix (v2.4.2): Ball verformt sich im Unified-Modus
**Symptom:** Sobald der Ball im Unified-Modus den Hauptbildschirm verließ, wirkte er
verzerrt/gestreckt.
**Ursache:** Unified legt **ein** Perspektiv-Fenster über den gesamten virtuellen
Bildschirm. Bei mehreren nebeneinanderliegenden Monitoren ist dieses Fenster extrem
breit (z. B. 32:9). Mit dem bisherigen vertikalen Sichtfeld von 45° ergibt sich ein
**sehr großes horizontales Sichtfeld** (bei 32:9 rund 110°). In einer Perspektive wird
eine Kugel abseits der Bildmitte zwangsläufig als Ellipse projiziert — je weiter außen
und je größer das FOV, desto stärker. Das ist der sichtbare „Verform"-Effekt beim
Übergang auf den zweiten Monitor (kein Logikfehler, sondern reine Projektionsgeometrie).
**Korrektur:** Im Unified-Modus wird ein **flacheres** vertikales FOV (`UNIFIED_FOV_Y`,
20°) verwendet und die **Kamera entsprechend weiter zurückgesetzt** (`camDist`), sodass
die sichtbare Höhe — und damit alle Physik-Grenzen — exakt gleich bleiben; nur die
perspektivische Streckung sinkt deutlich (horizontales FOV bei 32:9 von ~110° auf ~64°).
Die übrigen Modi sind davon **nicht** betroffen (dort bleibt `camDist` rechnerisch
exakt 2.0 wie zuvor). Technik: `ApplyViewportAndProjection` wählt FOV und `camDist`
je Modus; `RenderFrameMonitor` verschiebt die Kamera um `-mw.camDist`.

> Hinweis zur Abstimmung: `UNIFIED_FOV_Y` (20°) ist ein Kompromiss zwischen „rund" und
> „räumlich". Kleiner → runder/flacher (fast orthografisch), größer → mehr Tiefe, aber
> wieder mehr Verzerrung. Der Wert lässt sich in einer Konstante anpassen. Die vollständig
> verzerrungsfreie Lösung wäre ein eigener Viewport/Teil-Frustum **pro Monitor** (größerer
> Umbau; bei Bedarf separat umsetzbar).

---

## 4. Interne Aufräumarbeiten (keine Verhaltensänderung)

- **Registry:** Die drei fast identischen Lese- und drei Schreibfunktionen wurden durch
  eine generische `RegReadDword`/`RegWriteDword` plus dünne typisierte Wrapper ersetzt.
- **Fenster-Init:** DC/Pixelformat/Kontext/`SetupGL` stecken jetzt in einem einzigen
  Helfer `InitGLWindow()` statt in vier nahezu gleichen Code-Blöcken.
- **Konstanten:** Physik-/Startwerte (`BALL_RADIUS`, `GRAVITY`, `REBOUND_VY`, `INIT_VX`,
  `SPIN_SPEED`, `PI_F`, `MOUSE_THRESHOLD`) sind benannt statt als Magic Numbers verstreut.
- **Debug-Gerüst:** Die auskommentierten `DebugMode`-Blöcke wurden entfernt.
- **`#pragma comment(lib, …)`** steht jetzt unter `#ifdef _MSC_VER`, damit der
  MinGW-Build warnungsfrei bleibt (MinGW linkt über `-l`-Flags).

---

## 5. Neue/geänderte Registry-Werte (Übersicht)

Pfad: `HKEY_CURRENT_USER\Software\AirTwerx\BoingBallSaver` (REG_DWORD)

| Wert | Bedeutung | Standard |
|------|-----------|----------|
| `FloorShadow`, `WallShadow`, `Grid`, `Sound`, `BallLighting` | an/aus (0/1) | 1 |
| `GeometryMode` | 1 = klassisch 16×8, 0 = glatt 64×32 | 1 |
| `BackgroundColor` | COLORREF | 0xC0C0C0 |
| `MultiMonitorMode` | 0=Single,1=Extended,2=Replicated,3=Unified | 0 |
| `ExitOnMouseMove` *(neu)* | an/aus (0/1) | 1 |
| `FrameRateMode` *(neu)* | 0=VSync,1=Unbegrenzt,2=30,3=60,4=120 | 0 |
| `BallSpeedPct` *(neu)* | 50–200 | 100 |
| `ShadowOpacityPct` *(neu)* | 20–80 | 40 |

---

## 6. Bauen und Testen

- **Visual Studio:** `BoingBallSaver.vcxproj` öffnen, Release/x64 bauen → `BoingBallSaver.scr`.
- **MinGW-w64:** siehe `BUILD.md` (statisch gelinkt, keine VC++-Runtime nötig).
- Die benötigten Libs (`opengl32, glu32, winmm, gdi32, comdlg32, advapi32, comctl32`)
  werden unter MSVC per Pragma, unter MinGW per `-l`-Flag gelinkt.

**Zu prüfen auf Windows:**
1. Rechtsklick → **Konfigurieren** öffnet den Einstellungsdialog (nicht den Saver).
2. **Testen** bzw. Leerlauf-Start startet den Saver (via `/s`).
3. Mausbewegung beendet den Saver (wenn aktiviert); Tastendruck/Klick ebenso.
4. Single-Modus: Nebenmonitore sind schwarz.
5. Bildraten-Option wirkt (VSync vs. festes Limit).
6. Einstellungsdialog: der gespeicherte Multimonitor-Modus ist vorausgewählt.
7. Unified-Modus: der Ball bleibt beim Übergang über Monitorgrenzen rund.

Diagnose: Der Saver schreibt `[BoingBall]`-Meldungen via `OutputDebugString`
(mit **DebugView**/Sysinternals sichtbar) – hilfreich bei Problemen mit
Display-Wechsel/Standby.

---

## 7. Versionshistorie (Kurzfassung)

- **v2.1** – Device-Loss-Handling (Display-Wechsel/Standby/`SwapBuffers`-Fehler).
- **v2.2** – Rebuild-and-continue statt Beenden bei Surface-Verlust.
- **v2.3** – Preview-Fix (Vorschau bleibt nicht schwarz).
- **v2.4** – Erweiterter Einstellungsdialog, Maus-Exit, Tastaturfokus, Single-Blanking,
  Bildraten-Steuerung, DPI-Awareness, robustes Kommandozeilen-Parsing, interne Aufräumarbeiten.
- **v2.4.1** – Fix: Aufruf ohne `/s` (inkl. „Konfigurieren" ohne Argument) öffnet die
  Einstellungen statt den Saver zu starten (siehe Abschnitt 1).
- **v2.4.2** – Fix: Multimonitor-Radio im Dialog wird wieder vorausgewählt (Abschnitt 3.8);
  Fix: Ball-Verformung im Unified-Modus durch flacheres FOV behoben (Abschnitt 3.9).
