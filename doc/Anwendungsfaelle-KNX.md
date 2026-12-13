# NeoPixel — Anwendungsfälle im KNX-Umfeld

Adressierbare LED-Streifen (WS2812B, SK6812 RGBW, WWCW, APA102 …) über KNX. Dieses Dokument listet die
Anwendungsfälle, zeigt je Fall die Wege (welches KO, welcher Mechanismus) und das Beispiel in `doc/examples/`, das
ihn zeigt. Stand: Release 1.0 / Dev 4.11 (die Beispiele in `doc/examples/` sind noch für Dev 1.2 / Release 0.12).

Schritt-für-Schritt-Anleitungen mit den ETS-Namen der KOs: `doc/Benutzerhandbuch.md`. Parameter und Funktionen der
Applikation: `doc/Applikationsbeschreibung.md`. Offene Lücken: `doc/TODO.md`, Punkt „Lücken aus den Beispielen und dem
Anwendungsfall-Katalog".

---

## 0 — Zwei Steuer-Ebenen pro Segment

- **Direkt-Ebene** (manuell/statisch): Schalten, Helligkeit, Farbe (RGB/Farbton-Sättigung-Helligkeit/RGBW/W/WW/CW/Farbtemperatur), Effekt, Szene.
- **Effektmanager-Ebene** (Sequenz): ein Effektmanager (EM) spielt eine Cue-Liste ab (Effekt, Farbe, Dauer,
  Überblendung, Text); Start, Stop, Pause/Resume, Cue setzen, Cue +/-.

Es läuft entweder ein EM oder die Direkt-Ebene. Ein direktes Farb-, Effekt- oder Szenen-KO unterbricht einen
laufenden EM (eine Szene vom Typ „Effektmanager N starten" startet stattdessen diesen EM). Helligkeit und Dimmen
dimmen die Show, Aus pausiert sie, Ein nimmt sie wieder auf; Cue +/- und Sperre unterbrechen sie nicht. Wohin das
Segment nach dem Stop eines EM zurückkehrt, legt der Segment-Parameter „Effektmanager-Stop: Rückkehr" fest: Letzter
Zustand (Standard), Segment-Standardwerte oder Aus.

---

## 1 — Steuer-Bausteine (KOs pro Segment, ETS-Namen)

Jedes Segment hat 53 KOs (K0–K52).

| Gruppe | KOs (DPT) | Funktion |
|---|---|---|
| Schalten | Segment Ein/Aus (1.1) · Segment Ein/Aus Status (1.11) | Ein/Aus + Status |
| Helligkeit | Segmenthelligkeit (5.1) · Segmenthelligkeit dimmen (3.7) · Segmenthelligkeit Status (5.1) | absolut / relativ dimmen |
| Farbe | RGB (232.600) · RGBW (251.600) · Rot/Grün/Blau (5.10) · Farbton (5.3) · Sättigung, RGB-Helligkeit (HSV Value) (5.1) · je Kanal „… dimmen" (3.7) · RGB dimmen (254.600) · RGBW dimmen (252.600) · RGB/RGBW/Farbton/Sättigung/RGB-Helligkeit Status · Sekundärfarbe RGB/Weiß/Kaltweiß mit Status | Farbe absolut/relativ + Status |
| Weiß / Tunable White | Weiß, Warmweiß, Kaltweiß (5.10) · Farbtemperatur (7.600) · Farbtemperatur (%) (5.1) · Weiß/Warmweiß/Kaltweiß/Farbtemperatur dimmen (3.7) · Farbtemperatur Status · Farbtemperatur Status (%) | Weiß-Kanal / warm-kalt |
| Effekt | Effekt (5.10 = Effektnummer) · Effekt schalten (3.7) · Effekt Status | Effekt wählen / durchschalten / Status |
| Effektmanager | Effektmanager Start (5.10, 1–16, 0 = Stop) · Effektmanager Stop (1.1) · Effektmanager Pause/Resume (1.1) · Cue setzen (5.10) · Cue +/- (3.7) · Effektmanager Status · Aktive Cue · Effektmanager Zustand (0 gestoppt, 1 läuft, 2 pausiert) · Effektmanager pausiert (1.11) | Show steuern + Status |
| Text / Laufschrift | Effekt-Text (16.1) · Effekt-Text Anhängen (16.1) · Effekt-Text Status | Text setzen/anhängen + Status |
| Szene | Szenensteuerung (18.1, Abruf und Lern-Bit) · Szenensteuerung Status | Look abrufen/speichern oder einen EM starten (Szenen-Effekt „Effektmanager N starten", Werte 200–215) |
| Sperre | Sperre (1.1) | 1 sperrt alle steuernden KOs des Segments |
| Multi-Device | Effektkette Sync (16.1, intern) | Effekt über mehrere Geräte synchronisieren |
| HCL | HCL Zustand (7.600) + Parameter Lichtmanager des Segments | Human Centric Lighting über OFM-LightManager |

Geräteweit: Alle LEDs (1.1) und Helligkeit (5.1) mit Status, Stromverbrauch/Auslastung/Leistung Gesamt, HCL Global
Zustand, Relais 1–4 (1.1) mit Status.

**Effekte und Hardware:** Effektnummern 0–41 (0 = Solid; 2D-Effekte: Laufschrift 19 und 20–32, in der Auswahl „2D ·“; 33 = Twinklefox; 34–41 = Feuerwerk, Pacifica, Hüpfende Bälle, Glühwürmchen, Sonnenaufgang, Lavalampe, Schneefall, Sternenhimmel, in der Auswahl „1D/2D ·“). Die Firmware einer Hardware kann
Effekte weglassen (z. B. alle 2D-Effekte auf Hardware mit `NEOPIXEL_DISABLE_2D`). Die ETS meldet am Segment, an jeder
Szene und an jeder Cue „Effekt nicht verfügbar", wenn die Firmware der gewählten Hardware den Effekt nicht enthält, und
einen Hinweis, wenn nur ein Teil der Firmware-Varianten ihn weglässt. Kommt über KO, Szene oder Cue eine Nummer an, die
die Firmware nicht hat, läuft „Solid"; „Effekt schalten" überspringt diese Nummern. Details: `doc/Effect-Flags.md`.

---

## 2 — Wege (KNX-Mechanismen, mit denen man die KOs treibt)

| Weg | Wofür | Beispiel |
|---|---|---|
| Direkte GA-Verknüpfung | Sensor-/Taster-KO direkt auf NeoPixel-KO | Bewegungsmelder → Segment Ein/Aus |
| Schalt-Taster (1.1) | Ein/Aus | kurz = umschalten |
| Dimm-Taster (3.7) | relativ heller/dunkler, Effekt oder Cue weiter/zurück | lang = dimmen |
| Wert-Taster (5.10) | bestimmter Effekt / EM / Cue | Wert 5 → EM 5, Wert 3 → Effekt 3 |
| Szenen-Taster (18.1) | Look abrufen/speichern | Szene 1 „Kochen" |
| Logikmodul (OFM-LogicModule, im Produkt) | Bedingungen, Verzögerung, Treppenlicht, Zeitschaltuhr, Trigger → Aktion → Rückkehr | Klingel → Show, dann zurück |
| Funktionsblöcke (OFM-FunctionBlocks, im Produkt) | Blinker, CountDown (Treppenhaus/Timer), Aggregator (ODER/UND) … | Treppenlicht, Benachrichtigung blinken |
| Lichtmanager (OFM-LightManager, im Produkt) | HCL, Tag/Nacht, Umgebungslicht, Sperre der HCL-Steuerung | tagesabhängig warm-/kaltweiß |
| Zeit/Schaltuhr | tages-/zeitabhängig | abends warmweiß |
| Visualisierung | freie Werte | RGB-Farbrad, Texteingabe |

---

## 3 — Anwendungsfälle

### A · Statisches Licht

Beispiele: `kuechenzeile` (Start-Farbe, Dimmen, Szenen), `wintergarten` (RGBW, Weiß über W, HCL).

| # | Use-Case | Weg(e) | Status-KO |
|---|---|---|---|
| A1 | Weiß ein/aus + dimmen (SK6812 W-Kanal) | Segment Ein/Aus + Segmenthelligkeit dimmen; Weiß über Weiß / RGBW / Start-Farbe | Segment Ein/Aus Status, Segmenthelligkeit Status |
| A2 | Tunable White (warm/kalt, WWCW) | Farbtemperatur (7.600) oder Warmweiß/Kaltweiß einzeln + „… dimmen" | Farbtemperatur Status |
| A3 | Farblicht (fester/freier Farbton) | RGB/RGBW/Farbton-Sättigung-Helligkeit; fester Farbton über Szene oder Wert-Taster; frei über Visu | RGB/RGBW/Farbton/Sättigung/RGB-Helligkeit Status |
| A4 | Einzelkanal fein (nur R, nur W …) | Rot/Grün/Blau/Weiß, Farbton/Sättigung/Helligkeit (Value) + „… dimmen" | Status des Farbmodells |

### B · Effekte (einzeln)

Beispiel: `matrix-panel` (2D-Effekt Plasma Nebula auf 16×16).

| # | Use-Case | Weg(e) | Status-KO |
|---|---|---|---|
| B1 | Einen Effekt zeigen (Fire, Rainbow, Plasma …) | Effekt = Effektnummer (Wert-Taster); nicht gebaute Nummer → Solid | Effekt Status |
| B2 | Effekt durchschalten (nächster/vorheriger) | Effekt schalten (3.7), überspringt nicht gebaute Effekte | Effekt Status |
| B3 | Effekt-Parameter ändern (Geschwindigkeit, Farbe …) | nur ETS (Segment, Szene, Cue); kein KO für den laufenden Effekt | — |

### C · Effekt-Shows / Sequenzen (Effektmanager)

Beispiele: `garage` (EM „Einfahrt", Start und Cue setzen aus der Logik), `terrasse` (EM mit Loop auf drei Geräten).

| # | Use-Case | Weg(e) | Status-KO |
|---|---|---|---|
| C1 | Show starten/stoppen | Effektmanager Start (1–16; 0 = Stop) bzw. Effektmanager Stop | Effektmanager Status |
| C2 | Show pausieren/fortsetzen | Effektmanager Pause/Resume (1 = Pause, 0 = weiter) | Effektmanager Zustand |
| C3 | In der Show zu einer Cue springen | Cue setzen (Cue-Nr.) oder Cue +/- (3.7) | Aktive Cue |
| C4 | Show automatisch bei Gerätestart / beim Einschalten | Parameter „Effektmanager nach Geräteneustart" / „Effektmanager beim Einschalten" | Effektmanager Status |
| C5 | Show-Verkettung / Endlos | ETS: Loop, nächster Effektmanager | Effektmanager Status |

### D · Text / Laufschrift (Matrix)

Kein Beispiel in `doc/examples/`.

| # | Use-Case | Weg(e) | Status-KO |
|---|---|---|---|
| D1 | Text anzeigen / scrollen | Effekt-Text (16.1) + Effekt „Laufschrift" (19) | Effekt-Text Status |
| D2 | Text dynamisch anhängen | Effekt-Text Anhängen | Effekt-Text Status |
| D3 | Uhr anzeigen | Effekt „Uhr 2D" (20) auf einer Matrix | — |

### E · Szenen

Beispiel: `kuechenzeile` (Szenen „Kochen" und „Abend", Speichern über das Lern-Bit).

| # | Use-Case | Weg(e) | Status-KO |
|---|---|---|---|
| E1 | Look abrufen (Film/Party/Normal) | Szenensteuerung (18.1); unterbricht einen EM und zeigt den Look, schaltet das Segment ein | Szenensteuerung Status |
| E2 | Aktuellen Look speichern | Szenensteuerung mit Lern-Bit | Szenensteuerung Status |
| E3 | Szene startet eine Show | Szenen-Effekt „Effektmanager N starten" (Werte 200–215) | Szenensteuerung Status |

### F · Trigger → Aktion → Rückkehr

Beispiel: `garage` (Anwesenheit → EM Start, nach Ablauf Cue setzen).

| # | Use-Case | Weg(e) | Rückkehr |
|---|---|---|---|
| F1 | Ereignis → Animation (Klingel: 3× blinken) | Logik → Effektmanager Start eines Benachrichtigungs-EM (Loop aus) | automatisch nach der letzten Cue, Ziel laut „Effektmanager-Stop: Rückkehr" |
| F2 | Ereignis → feste Farbe (Alarm: rot) | Logik → RGB/Effekt (unterbricht EM) | Logik sendet alten Wert/Szene zurück |
| F3 | Ereignis → Text (Postfach voll → Laufschrift) | Logik → Effekt-Text | wie F1/F2 |
| F4 | Status anzeigen (Fenster offen = orange) | Sensor → Logik → RGB/Effekt | Sensor-Reset → Logik zurück |
| F5 | Vollen Zustand sichern und exakt zurück (inkl. laufendem EM) | nicht vorhanden: nach einem einmaligen EM kehrt das Segment auf die Direkt-Ebene zurück, ein vorher laufender EM läuft nicht weiter | Szene oder Logik |

### G · Automatik / Trigger-Quellen

Beispiele: `garage` (Anwesenheit, Treppenlicht 5 min über Logik), `wintergarten` (HCL über den Lichtmanager),
`terrasse` (Zeitschaltuhr Sonnenuntergang/23:00 über Logik).

| # | Use-Case | Weg(e) |
|---|---|---|
| G1 | Bewegung/Präsenz → Licht an, Timeout → aus | Melder → Segment Ein/Aus (+ Logik- oder Funktionsblock-Timer) |
| G2 | Treppenhaus/Zeit-Licht | Logik (Treppenlicht) oder Funktionsblock CountDown → Segment Ein/Aus; kein eingebauter Timer im Segment |
| G3 | Zeit-/tagesabhängig (abends warmweiß) | Uhrzeit → Logik → Farbtemperatur/Helligkeit oder EM Start |
| G4 | HCL / Human Centric Lighting | Lichtmanager → Farbtemperatur/Helligkeit über den Tag (Segment-Parameter Lichtmanager) |
| G5 | Aufwachlicht / Sonnenaufgang | EM-Cue mit langer Dauer und Überblendung |

### H · Betrieb / Integration

Beispiele: `wintergarten` (Netzteil-Relais aus dem Segmentzustand über Logik, Status für Taster-LEDs), `terrasse`
(Effektkette über drei Geräte), `kuechenzeile` (Sperre).

| # | Use-Case | Weg(e) |
|---|---|---|
| H1 | Statusrückmeldung / Visu | alle Status-KOs |
| H2 | Zentralfunktionen (Zentral-Aus/Dimmen) | geräteweit Alle LEDs / Helligkeit, oder eine GA auf Segment Ein/Aus / Segment Helligkeit mehrerer Segmente |
| H3 | Mehrere Geräte synchron (ein Effekt über mehrere Geräte) | Effektkette (Master/Slave, Effektkette Sync) |
| H4 | Netzteil/Lüfter schalten | Relais 1–4 (1.1), mit Verzögerung und Mindest-Auszeit; an den LED-Zustand nur über Logik gekoppelt |
| H5 | Verhalten nach Neustart / Busausfall | „Verhalten nach Neustart" (Global verwenden / Aus / Letzter Zustand / An (ETS-Werte)) und „Effektmanager nach Geräteneustart" |
| H6 | Bedienung sperren (Reinigung, Party) | Sperre (1.1); kein Sperr-Status-KO |

## 4 — Praxisbeispiel: MDT Taster Plus TS 55, 8-fach (BE-TA55T8.02)

Ein 8-fach-Taster steuert ein NeoPixel-Gerät mit sechs Segmenten: Panel A–D (je 8×8-Matrix, 2D), Leiste (1×8, 1D) und
Rolle (SK6812-Streifen, 1D). Die Parameter- und Objektnamen sind die der MDT-Applikation, die KO-Nummern die von
Release 1.0 (Segment n beginnt bei 600 + 70 × (n − 1); Panel A = Segment 1, Leiste = 3, Rolle = 6).

**Grundeinstellung im MDT-Taster:** alle vier Tastenpaare („Tasten 1/2 (oben links / rechts)“ … „Tasten 7/8“) auf „Einzel-Tastenfunktion“.

| Taste | MDT-Einstellung | MDT-Objekt → Gruppenadresse → NeoPixel-KO | Ergebnis |
|---|---|---|---|
| T1 | Einzel-Tastenfunktion = Dimmen | „Dimmen Ein/Aus“ → 400 Alle LEDs · „Dimmen relativ“ → 604, 674, 744, 814, 884, 954 (Segmenthelligkeit dimmen aller Segmente) · „Status für Umschaltung“ ← 401 Alle LEDs Status | kurz: alles aus / die vorher eingeschalteten Segmente wieder ein; lang: alle Segmente heller/dunkler |
| T2 | Dimmen | „Dimmen Ein/Aus“ → 600 Segment Ein/Aus · „Dimmen relativ“ → 604 Segmenthelligkeit dimmen · „Status für Umschaltung“ ← 601 Segment Ein/Aus Status | Panel A schalten und dimmen |
| T3 | Dimmen | → 740 / 744, Status ← 741 | Leiste schalten und dimmen |
| T4 | Dimmen | → 950 / 954, Status ← 951 | Rolle schalten und dimmen |
| T5 | Werte senden · Unterfunktion „Werte/Szenen umschalten (bis zu 4 Werte)“ · Datenpunkttyp „1 Byte DPT 5.005 Dezimalzahl“ · Anzahl der Werte 4 · Umschaltwerte 26, 30, 22, 20 · Langer Tastendruck aktiv, Aktion „"0" senden“ | „Dezimalwert“ → 647 Effekt (Panel A) · „Status: Dezimalwert“ ← 649 Effekt Status | kurz: „2D · Plasma Nebula“ → „2D · Aurora“ → „2D · Matrix“ → „2D · Uhr“; lang: „Solid“ (0) |
| T6 | wie T5, Umschaltwerte 2, 8, 33, 18 | „Dezimalwert“ → 787 Effekt (Leiste) und 997 Effekt (Rolle) · „Status: Dezimalwert“ ← 999 Effekt Status (Rolle) | kurz: „Rainbow“ → „1D/2D · Fire“ → „Twinklefox“ → „Kerze“ auf Leiste und Rolle; lang: „Solid“ |
| T7 | Schalten/Werte senden kurz/lang (mit 2 Objekten) · kurz „Werte senden“, 1 Byte DPT 5.005, Wert 1 · lang „EIN“ · Verhalten bei langem Tastendruck „"kurze Taste" nicht senden“ | „T7 kurz: Dezimalwert“ → 653 Effektmanager Start · „T7 lang: Schalten“ → 655 Effektmanager Stop | kurz: Effektmanager 1 starten; lang: Show stoppen (zurück zum direkten Licht) |
| T8 | Schalten/Werte senden kurz/lang (mit 2 Objekten) · kurz „Umschalten“ · lang „Werte senden“, 1 Byte DPT 5.005, Wert 1 | „T8 kurz: Umschalten“ → 656 Effektmanager Pause/Resume · „Status für Umschaltung“ ← 662 Effektmanager pausiert · „T8 lang: Dezimalwert“ → 658 Cue setzen | kurz: Show anhalten/fortsetzen; lang: zurück zu Cue 1 |

**Worauf es ankommt:**

- **Status zurück an den Taster:** Jede Umschalt-Taste braucht ihr Statusobjekt („Status für Umschaltung“ bzw. „Status:
  Dezimalwert“) an der Status-Gruppenadresse des NeoPixel-KOs. Sonst weiß der Taster nach einer Änderung von anderer Stelle
  (Visualisierung, Logik, zweiter Taster) nicht, was gerade aktiv ist, und der nächste Druck sendet den falschen Wert. Bei T8
  ist das „Effektmanager pausiert“ (1 = pausiert): „Effektmanager Zustand“ (0/1/2) passt als 1-Byte-Wert nicht auf das
  1-Bit-Statusobjekt.
- **Datenpunkttyp:** Der MDT-Taster sendet Dezimalzahlen als DPT 5.005, die NeoPixel-KOs sind DPT 5.010. Beide sind 1 Byte
  groß und funktionieren auf dem Bus; die ETS meldet nur einen Typunterschied.
- **2D und 1D trennen:** 2D-Effekte (Effektnummern 19–32, in der Auswahl „2D ·“) nur auf Segmente mit 2D-Topologie
  schicken, 1D-Effekte auf Streifen. Eine Gruppenadresse für mehrere Segmente (T6) nur für Segmente derselben Art verwenden.
- **„Alle LEDs“:** AUS macht alle nicht gesperrten Segmente dunkel. EIN schaltet die Segmente wieder ein, die vor dem AUS
  an waren; ein vorher ausgeschaltetes Segment bleibt aus. Ein Effektmanager setzt seine Cue fort, ein einzelner Effekt
  startet neu (gleicher Effekt, gleiche Farbe und Helligkeit). Ein gesperrtes Segment folgt „Alle LEDs“ nicht.
- **Befehle während „Alle LEDs“ AUS:** Ein, Helligkeit, Szene, Effekt und Effektmanager-Start werden gemerkt und gelten ab
  dem nächsten EIN. Relatives Dimmen (Helligkeit, Farbe, Farbtemperatur) wird verworfen; Hochdimmen merkt sich nur das
  Einschalten.
- **Zentral dimmen:** T1 schaltet über das geräteweite „Alle LEDs“, dimmt aber über die Segmentobjekte (eine Gruppenadresse
  an „Segmenthelligkeit dimmen“ aller Segmente). Das geräteweite „Helligkeit“ ist ein absoluter Wert (5.001) und kein
  Dimmobjekt.
- **Effektmanager-Tasten:** „Effektmanager Start“ braucht die Nummer des Effektmanagers (1–16, 0 = Stop). „Cue setzen“ springt
  in der Show; ohne aktiven Effektmanager hat es keine Wirkung.
