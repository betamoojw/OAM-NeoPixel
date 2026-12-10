# ToDo — OAM-NeoPixel

**Die eine Liste.** Alles Offene steht hier; wo ein Punkt eine lange Herleitung hat, verweist er auf das
Dokument, das sie trägt. Erledigtes wird gelöscht, nicht abgehakt — was hier steht, steht noch aus.

Stand: **2026-12-04** (Release 1.0 / Dev 4.11) · **13 offene Punkte**. Nummeriert nach Priorität, Prio 1
zuerst; kommt ein Punkt dazu oder fällt einer weg, wird neu nummeriert.

Regeln: ETS-/Generator-Änderungen gehen in `scripts/Build-*.ps1` bzw. `HardwareManifest.xml` und `src/hw/` (Hardware-Generator in
OGM-HardwareConfig), nie in die generierten Dateien; Speicherlayout nur
per Anhängen ändern; jede Inhaltsänderung an der App braucht einen Versions-Bump.

## Übersicht, sortiert

Prio 1 = zuerst (bekannte Einschränkungen von Release 1.0), 2 = als Nächstes, wenn klein, 3 = später. Aufwand: S = Stunden, M = 1-2 Tage, L = mehr.

| Nr | Thema | Prio | Risiko | Aufwand | Stand |
|---|---|---|---|---|---|
| 1 | knxOTA auf den 4-MB-ESP32-Zielen | 1 | hoch | M | Release-Entscheidung (USB-Flash) |
| 2 | ESP32: zu wenige RMT-Sendekanäle für die Ports — C3/C5/C6 2, S3 4, ESP32 8 (nicht gemessen) | 1 | hoch | M-L | Treiber in OFM-NeoPixel |
| 3 | Strommessung / Strombegrenzung: SPI-Streifen, Status-Burst, Standard „Strom pro LED“ | 1 | mittel | M | OFM-Lib, besprechen |
| 4 | TP + WiFi: IP-LED, Setup-AP, Hardware-Test | 2 | mittel | M |  |
| 5 | Konfigurator ausbauen | 2 | niedrig | L | Katalog zuerst |
| 6 | /neo: Steuerung ohne Schutz | 3 | mittel | S | wartet auf Anmeldung in OFM-Network |
| 7 | Effektkette: gemeinsame Zeit und verteiltes 2D | 3 | hoch | L | Stufe 2 in v1.1 (Entscheidung 2026-12-10) |
| 8 | Lücken aus den Beispielen und dem Anwendungsfall-Katalog | 3 | niedrig | M |  |
| 9 | Kanal-Tabellen nach dem Muster „Kanalauswahl": Segmente, EM, Cues, Szenen | 3 | hoch | L | Konzept steht, Plan offen; mit BETA2 (Versionsbruch) |
| 10 | Effektzustand je Segment: Restpunkte | 3 | niedrig | M | Speicherstrategie entscheiden |
| 11 | OFM-relevante Teile nach OFM-NeoPixel umziehen | 3 | schlafend | L | erst mit v2.0 |
| 12 | LPD6803 / P9813 vervollständigen (ESP32, Farbreihenfolge, Latch) | 3 | niedrig | M |  |
| 13 | Tests und Skripte im Repo, die nicht PowerShell sind | 3 | niedrig | M |  |

---

## Prio 1 — zuerst (bekannte Einschränkungen von Release 1.0)

### 1 — knxOTA auf den 4-MB-ESP32-Zielen

Die 4-MB-Partitionstabelle `esp32_4mb.csv` (OGM-Common `data/partitions/`) hat nur `app0` (0x280000). Ohne zweite
App-Partition liefert `esp_ota_get_next_update_partition()` nichts, `FileTransferModule::otaSlotAvailable()` gibt
`false`, und `CheckFeatures` bietet weder Update noch gzip noch Delta an. Betroffen sind 18 der 44 Release-Envs:
Gledopto ×3, QuinLED Uno/Quad V3 WiFi, Ethernet, AE+ (6), Dig2Go, Octa V1 WiFi/Ethernet, OpenKNXiao C3/C6 Mini,
KNeoPiX C3/C6 V1/V1.5.

Weg: zwei App-Slots plus ein kleines Dateisystem, Update nur über Delta (auf ESP32 schreibt der Delta-Pfad direkt in
den OTA-Slot, `FileTransferModule.cpp` `Update.begin()`/`Update.write()`; der Patch braucht nur Zehner-KB im
Dateisystem). Budget: 4 194 304 B − 36 864 B (Bootloader, Tabelle) − 212 992 B (otadata, phy_init, knx, openknx,
nvs) = 3 944 448 B für beide Slots und das Dateisystem; Slots auf 0x10000 ausgerichtet → 1 900 544 B je Slot bei
128 KB Dateisystem, 1 835 008 B bei 256 KB.

Abbildgrößen vom 2026-11-15 gegen 1 900 544 B:

| Ziel | Flash belegt | passt |
|---|---|---|
| WiFi (309WL, 017WL, QuinLED V3 WiFi, Dig2Go, Octa V1 WiFi) | ~1 968 700 – 1 969 085 B | nein, ~68 KB zu groß |
| Ethernet und 620WL | ~1 529 700 – 1 530 105 B | ja |
| C3 | ~1 258 000 B | ja |
| C6 | ~1 221 000 B | ja |

Schritte: neue Tabelle mit `app0` + `app1` (Ort klären: OGM-Common ist Shared-Lib, oder eine eigene Tabelle im
OAM); die WiFi-Ziele um ~68 KB verkleinern, erst messen (Größe je Bibliothek/Objektdatei aus `.map`), keine Funktion
ohne Zustimmung streichen; danach `${ftc_delta.build_flags}` an den umgestellten Envs ergänzen
(`platformio.custom.ini`, Block vor `[custom_releases]`). Abnahme: alle Release-Envs bauen, jedes umgestellte Ziel
mit Reserve in Prozent unter der Slotgröße, `otaSlotAvailable()` = `true`, `CheckFeatures` meldet Bit `0x80`
(Delta), ein Delta-Update auf echter Hardware.

Für die Release-Entscheidung: Umpartitionieren löscht das Dateisystem, bestehende Geräte brauchen einmal USB-Flash;
danach sprengt jedes Wachstum über die Slotgröße den Bau; Voll-Abbild-Updates bleiben auf 4 MB unmöglich.

### 2 — ESP32: zu wenige RMT-Sendekanäle für die Ports

OFM-NeoPixel belegt je seriellem Streifen einen RMT-Sendekanal (`rmt/rmt_neopixel_serial.cpp`, `rmt_new_tx_channel`)
und begrenzt die Streifenzahl nirgends auf die Kanäle des Chips. Ein Streifen, der keinen Kanal mehr bekommt,
**bleibt dunkel**, nur ein Log-Fehler zeigt es. Kanäle laut ESP-IDF `soc_caps.h` (`SOC_RMT_TX_CANDIDATES_PER_GROUP`)
gegen die Ports im Board-Header (`HW_PORT_COUNT`):

| Chip | RMT-TX | betroffene Hardware (Ports) |
|---|---|---|
| ESP32-C3 / -C5 / -C6 | 2 | KNeoPiX V1/V1.5 C3/C5/C6 (8), OpenKNXiao C3/C5/C6 Mini (8) |
| ESP32-S3 | 4 | KNeoPiX V1/V1.5 S3 (8), OpenKNXiao S3 Mini (8) |
| ESP32 | 8 | QuinLED Dig-Octa 32-8L WiFi/Ethernet (9) |

Gledopto und die übrigen QuinLED-Boards (2–8 Ports) passen.

Auf Hardware nicht geprüft. Optionen: Parallel-Ausgabe (I2S, auf dem S3 LCD_CAM, Konzept in
`doc/Konzept-ESP32S3-LCDCAM.md`), oder die ETS-Auswahl je Chip auf die Kanalzahl begrenzen und einen Hinweis zeigen.
Erst messen, dann entscheiden.

Der RMT-Treiber liegt in `OFM-NeoPixel` (Shared-Lib).

### 3 — Strommessung / Strombegrenzung: Restpunkte aus den Reviews

- **SPI-Streifen (APA102/SK9822/LPD8806/…)** zählen im Budget mit, werden aber nicht gedimmt (`applyScaleToPhysicalBuffer`
  überspringt sie), und `measurePhysicalCurrent` (`NeoPixelManager.cpp`) liest den Treiberpuffer mit falschem Aufbau:
  der RP-Treiber (`pio_neopixel_spi.cpp`) stellt Start-Frames als Wörter davor und schreibt APA102 als LE-Wort
  `[c2, c1, c0, 0xE0|br]`, der ESP32-Treiber (`HW_NeoPixel_SPI.cpp`) `[0xE0|br, r, g, b]` nach Start-Frame und Dummy;
  LPD8806-Bytes sind `0x80 | v >> 1`, P9813 trägt ein Flag-Byte ≥ 0xC0 → Strom auch bei dunklem Streifen. Lösung:
  Pixel-Rücklesen je Treiber (API in OFM-NeoPixel), dann Dimmen über die 5-Bit-Helligkeit oder den Farbwert.
- **Status-Burst:** eine Runde kann alle 8 Burst-Credits verbrauchen → ein folgender Gruppenbefehl kommt bis ~0,8 s
  später; nach „Alle LEDs" EIN kann einmal ein veralteter Wert raus.
- **Standardwert „Strom pro LED" = 60** misst RGBW mit 4 × 15 mA statt 4 × 20 mA (in der Hilfe beschrieben); 0 nimmt
  die Tabelle je Typ, ist bei „Pro LED" aber zugleich „keine Grenze". Entscheiden, ob 60 bleibt.

---

## Prio 2 — als Nächstes, wenn klein

### 4 — TP + WiFi (`..._ESP32S3_V1_TPWIFI`, `..._ESP32S3_V15_TPWIFI`)

- **Hardware-Test:** `..._V1_TPWIFI` lief auf einem KNeoPiX S3 V1 (TP, WiFi, `/neo`); `..._V15_TPWIFI` ist nur gebaut.
- **KNX-IP-Status-LED (Funktion 11):** auf TP + WiFi immer orange/rot (`knxIpEnabled()` = false) → ausblenden oder umdeuten.
- **Setup-AP:** schließt standardmäßig nie von selbst; das Öffnen per Prog-Taste auf einem TP-Gerät bewerten
  (OFM-Network `WifiSetup.cpp`).
- **Weitere Boards:** TP + WiFi gibt es nur für KNeoPiX V1/V1.5 (ESP32-S3); C3/C5/C6 und XIAO-ESP32S3-Mini erst mit Testhardware.

### 5 — Konfigurator ausbauen

Der Konfigurator (`doc/examples/index.html`) erzeugt die Konfigurationstransfer-Strings der Beispiele. Ausbau in dieser
Reihenfolge:

1. **Katalog aus dem Build:** Parameternamen, Enums, Standardwerte und die Effektliste inkl. 2D und Gruppen als JSON
   aus dem Build statt von Hand (heute z. B. der 2D-Bereich 20..32 fest in `index.html:1201`; `web/assets/effects.json`
   gibt es schon). Voraussetzung für alles Weitere.
2. **Hardwareauswahl:** nur die Ports der gewählten Hardware und nur die Effekte, die ihre Firmware hat
   (Port-Tabellen, `NEOHW_table_EffectsOff`).
3. **Eine Vorlage je Anwendungsfall A–H** aus `doc/Anwendungsfaelle-KNX.md`; das Dokument verlinkt darauf.
4. **Prüfungen vor dem Export:** LED-Anzahl gegen Strom und Speicher, GPIO-Konflikte, Effekte, die auf der Hardware
   fehlen. Die ETS-Prüfungen (Konfliktprüfung, Effekt-Hinweise) simulieren die Beispiele heute nicht.
5. **Export der Gruppenadressen** als ETS-Importdatei, druckbares Tastenlayout.
6. **ETS-Export zurücklesen**, um ihn zu bearbeiten.
7. **Automatische Prüfung:** die erzeugten Strings im Viewer (uct) importieren, damit kein Beispiel veraltet.

Beispiele aus Erkans echten Anlagen (Entscheidung 2026-12-04: in den Konfigurator aufnehmen, jede Einstellung erklärt):

- **Terrasse:** drei Geräte als Effektkette (Master + 2 Slaves), je 8 LED-Streifen mit ca. 200 LEDs, SK6812 RGBW 12 V;
  Animationen, HCL, normales Licht mit Helligkeit/Wert. Vorher klären: welche Hardware (ESP32-S3 hat nur 4 RMT-Kanäle,
  siehe Punkt 2), Strombudget je Gerät.
- **Garage:** vor dem Tor 100 LEDs, innen 200, links ca. 600, rechts ca. 600, hinten 200; Tor öffnet → Animation vorne
  und „Landelichter“; dazu normales Licht mit Helligkeit/Wert.

`doc/examples/README-Beispielkonfigurationen.md` und die fünf Beispiele (garage, kuechenzeile, matrix-panel, terrasse,
wintergarten) sind für Dev 1.2 / Release 0.12 gemacht und nicht auf 1.0 nachgezogen (Objektnummern, Cue-Einstellungen,
Gerätezeile `NEOHW`). `**/*.html` steht in `.gitignore`: eine neue HTML-Datei braucht
`git add -f`.

---

## Prio 3 — später

### 6 — /neo: Steuerung ohne Schutz

Die Steuerung auf `/neo` schreibt intern ins KO (kein Bus-Telegramm) und ist offen, weil OFM-Network keine Anmeldung
hat. Sobald es eine gibt, die Steuerung daran koppeln. Später: Editor für Effektmanager/Cues, bis dahin nur Anzeige.

### 7 — Effektkette: gemeinsame Zeit und verteiltes 2D (Stufe 2 in v1.1)

Stufe 1 (Effektmanager über die Kette, Slave-Neustart) ist mit 1.0 umgesetzt: der Slave zeigt seinen eigenen Cue mit
derselben EM- und Cue-Nummer; Überblendung und Pause des Masters laufen auf den Slaves nicht mit.

**Entscheidung 2026-12-10:** Stufe 2 kommt mit v1.1 (Anlass: Wintergarten, drei KNeoPix als Kette). Bedingung: nur
Firmware, keine neue knxprod - die Effektzeit passt in Byte 12-13 des 14-Byte-KO „Effektkette Sync“
(`EffektketteSync.h`: `kPayloadLen` 12), die KO-Länge bleibt. Stufe 3 und 4 bauen darauf auf; mit in v1.1, soweit sie
ohne ETS-Änderung gehen. Offen bis dahin (Entscheidung 2026-12-04):

- **Stufe 2, gemeinsame Effektzeit:** die Effekte zählen ihre Zeit selbst ab ihrem Start (`update(segment, deltaTime)`, Zustand
  je Segment), Slaves und mehrere Ketten-Segmente auf einem Gerät laufen deshalb auseinander (sichtbar bei Blink/Strobe/Theater Chase). Der Master
  schickt seine Effektzeit im Sync-Telegramm (Byte 12-13 des KO sind frei; 3 Byte brauchen eine größere KO-Länge); die
  Effekte lesen eine Segment-Uhr statt eigener Zähler. Damit laufen auch Pause und Cue-Überblendung des Masters mit.
- **Stufe 3, berechenbare 2D-Effekte global:** Uhr, Lauftext, Aurora, DNA, Lissajous, Metaballs zeichnen je Gerät eine
  Kopie; umstellen auf `setPixelGlobalXY` wie Cylon, Tron, UFO, Matrix, Plasma, Noise, Starfield. Braucht Stufe 2.
- **Stufe 4, Zufalls-Simulationen** (Game of Life, Snake, Tetris, Fire 2D): synchron nur mit gemeinsamem Seed und Takt;
  sonst in Hilfe und ETS als „läuft je Gerät“ kennzeichnen.

Zielbild: OFM `doc/EM-Cue-Effektkette.md` („Verteiltes 2D“).

### 8 — Lücken aus den Beispielen und dem Anwendungsfall-Katalog

Aus dem Durchspielen der Beispiele:

- **„Letzter Zustand" ohne Save-Pin:** kein NeoPixel-Board hat `SAVE_INTERRUPT_PIN` → nach einem Stromausfall kommt
  der zuletzt *gespeicherte* Zustand. Vorschlag: entprellter, begrenzter Save nach Änderungen.
- **Relais beim Neustart:** die 3-min-Sperre von `flash.save()` (OGM-Common) behält kurz nach einem Speichern den
  älteren Zustand; das Relais bleibt bis zum Ende der Startverzögerung AUS; ein Master-Reset speichert über den
  Unload-Hook und ist aus der Applikation nicht von einem ETS-Download zu unterscheiden. Nicht auf Hardware geprüft:
  ob die statische Farbe erneut gesendet wird, sobald das Relais das Netzteil einschaltet.
- **Relais nicht an den LED-Zustand gekoppelt** (nur über das eigene Objekt oder eine Logik).
- **Sperre:** kein Status-Objekt, das Verhalten beim Entsperren ist undefiniert.
- **Dimmen ohne Minimum:** relatives Dimmen geht bis 0.
- **„Effekt schalten"-Objekt** ist in der ETS ausgeblendet, sendet aber sofort einen Sync.
- **ConfigTransfer TypeColor:** ob die ETS Farben als Zahl (ARGB int32) annimmt, mit einem echten ETS-Export prüfen.
- **Logik auf demselben Gerät (absolute KO-Nummer):** nur im Code verfolgt, nicht auf Hardware getestet.

Aus `doc/Anwendungsfaelle-KNX.md` (offene Lücken; Entscheidung je Punkt offen):

- **Show nur per Wert:** ein Schalt-Taster (1 Bit) kann keinen EM starten; Vorschlag: KO „letzter EM ein/aus".
- **Kein Effekt-Layering je Segment:** Vorschlag: bewusst so lassen und über mehrere Segmente lösen (Verhalten in der Hilfe „Start-LED“).
- **Kein eigenes Weiß-Bedienobjekt** (SK6812): Weiß ein/aus/dimmen nur über W/WRel und Helligkeit.
- **Effekt-Parameter nicht live per KO** (Geschwindigkeit, Farbe des laufenden Effekts).
- **Kein Wert → Balken/VU** (KNX-Wert als Füllstand).
- **Kein Pixel-/Matrix-Inhalt über KNX.**
- **Kein voller Zustand-Restore für Benachrichtigungen:** nach einem einmaligen EM geht das Segment auf den direkten
  Zustand zurück; ein vorher laufender EM läuft nicht weiter (`stopEffektManager` → `### 9 — Kanal-Tabellen nach dem Muster „Kanalauswahl" (Logikmodul)

Statt „Anzahl …"-Zählern stehen alle Zeilen fest da, jede Zeile hat einen eigenen Zustand. Damit lässt sich eine
Zeile in der Mitte abschalten (z. B. EM 9 von 11), ohne dass die folgenden nachrücken oder umkopiert werden müssen.
Konzept am 09.12. abgestimmt, nicht vor BETA1, Umsetzungsplan steht noch aus.

| Tabelle | Vorher | Nachher |
|---|---|---|
| Segmente (16) | „Anzahl der Segmente" | Spalten Seg · Zustand · Beschreibung · Start · Ende · Effekt · EM nach Neustart |
| Effektmanager (16) | „Verfügbare Effektmanager", Zustand Aktiv/Deaktiviert/Suspendiert | Spalten EM · Zustand · Beschreibung; Werte 0/1/2 bleiben, nur neue Texte |
| Cues (10 je EM) | „Anzahl aktiver Cues" (1-10) | Spalte Zustand in der Cue-Übersicht; jede Cue abschaltbar, auch Cue 1 |
| Szenen (10 je Segment) | „Anzahl Szenen" (0-10) | Übersicht Szene · Zustand · Effekt, darunter nur die aktiven Szenen |

- Zustände mit KOs (Segmente, EM): **Aktiv** / **Abgeschaltet – Einstellungen und GAs bleiben** (Firmware ignoriert,
  im Baum markiert) / **Nicht verwendet** (ausgeblendet, GA-Verknüpfungen gehen verloren). „Abgeschaltet" ersetzt
  „Suspendiert" und gibt es nur, damit beim Abschalten die GAs nicht verloren gehen.
- Ohne KOs (Cues, Szenen): nur **Aktiv** / **Nicht verwendet**; ETS behält die Werte ausgeblendeter Parameter.
- Vorgaben: Segment 1 Aktiv, 2-16 Nicht verwendet; alle EM Nicht verwendet; Cue 1 Aktiv, 2-10 Nicht verwendet;
  alle Szenen Nicht verwendet. Segment-, EM-, Cue-, Szenen- und KO-Nummern bleiben fest; Szene n bleibt KNX-Szene n.
- Firmware: nicht verwendete Zeilen überspringen; der EM spielt die aktiven Cues der Reihe nach, „Loop" beginnt bei der
  ersten aktiven Cue, ein EM ohne aktive Cue startet nicht (Konsolenmeldung, Hinweis in ETS).
- **Bleiben**: „Anzahl der LED-Streifen" (die Streifen bilden das virtuelle Band, eine Lücke verschiebt alle
  LED-Nummern dahinter) und „Externe Relais" (Anzahl folgt der Hardware, erzeugt vom HW-Profiler).
- **Migration: Versionsbruch** (`ReplacesVersionsDownTo` auf die neue Version, Geräte einmal neu einrichten). ETS
  übernimmt beim Aktualisieren nur Werte gleicher IDs; aus einer Anzahl lässt sich kein Zeilenzustand ableiten. Eine
  Kompatibilitätsschicht (alte Anzahl versteckt weiterführen) wurde verworfen. In den BETA1-Changelog gehört der
  Hinweis, dass BETA2 ein Neueinrichten braucht.
- **Risiko** (gezählt 09.12.): Segmente 21 Stellen (`NeoPixelModule.cpp`, Flash-Persistenz), Cues 36 Stellen (auch
  `lib/OFM-NeoPixel` EffektManager/Konsole, Studio, Web, Effektkette `kCueByte`), Szenen 18 Stellen (SceneManager,
  Studio, Web, ETS-Skript; Lernen über Bit 7 bei einer nicht verwendeten Szene festlegen), globale EM-Anzahl 4 Stellen
  (`NeoPixelWeb.cpp`). Speicherbedarf 16 + 160 + 160 Zustände: vor dem Umbau prüfen, ob er ohne Layout-Verschiebung
  in die Parameterblöcke passt.
- Reihenfolge-Vorschlag: Speicher prüfen (Abbruchpunkt) → EM → Segmente → Szenen → Cues → Versionssprung, Release,
  Volltest RP + ESP, ETS über KNX-MCP, Effektkette. Testbuild mit eigener AppNumber, knxprodviewer.
- Älterer Entwurf nur für die EM-Tabellen: `doc/EM-Tabellen-UI-Konzept.md` (durch diesen Punkt überholt).

ie
Effektmanager-Tabellen in `doc/EM-Tabellen-UI-Konzept.md`.

### 10 — Effektzustand je Segment: Restpunkte

- Die Fire-Instanz trägt immer den 4-KB-2D-Puffer, auch auf 1D.
- Heap-Churn bei EM-Cues Fire ↔ Rainbow (4,6 KB alloc/free je Wechsel).
- `freeMemory()` ist der gesamte freie Heap, nicht der größte Block → Fragmentierung kann trotz Reserve scheitern.

### 11 — OFM-relevante Teile nach OFM-NeoPixel umziehen

Alle OFM-/Engine-relevanten Teile für den Producer nach `OFM-NeoPixel` verlagern (OAM bleibt OAM, OFM bleibt OFM).
**Zeitpunkt: mit v2.0, nicht vorher** (Entscheidung 2026-12-04); Anlass sind vor allem die ETS-XML-Teile.
Die Engine-Doku liegt schon in `OFM-NeoPixel/doc/EM-Cue-Effektkette.md`. Stand und offene Entscheidungen:

- `NeoPixel::processInputKo` der OFM ist leer (`lib/OFM-NeoPixel/src/NeoPixel.cpp` ~291); die KOs verarbeitet das OAM.
- Zwei `OpenKNX::Module`-Klassen: OFM `NeoPixel` (`NeoPixel.h` ~48) und OAM `NeoPixelBusModule` → auf eine einigen.
- Pin-Auflösung als Schnittstelle (die Ports kommen heute aus dem erzeugten HardwareProfile, `hwPortGpio`).
- NEOSTRIP-Kanal aufteilen oder in die OFM legen.
- Wohin die Generatoren gehören (`Build-EffectParameters.ps1` liest die Effekte der OFM).
- `op:verify` gegen `lib/OFM-NeoPixel/library.json`.
- Help_de aufteilen (OFM-Effekthilfe / OAM-Produkthilfe).
- Die Offset-Anforderungen der OFM-Teile dokumentieren.

### 12 — LPD6803 / P9813 vervollständigen (ESP32, Farbreihenfolge, Latch)

Beide laufen seit Dev 2.2 als SPI-Typen (MOSI + Clock); auf RP2040/RP2350 treibt sie `pio_neopixel_spi.cpp`. Offen, alles
ohne Hardware-Test bisher:

- ESP32: `hal/HW_NeoPixel_SPI.cpp` (`rgbToBuffer`, Start-/End-Frames) kennt beide nicht, der Streifen bleibt dunkel
  (OFM-NeoPixel).
- P9813 Farbreihenfolge: das Skript setzt `CO_BGR` (`NeoPixel.script.src.js` `map[24]`), der PIO-Treiber schreibt nach
  `orderChannels` die Bytes in umgekehrter Folge; laut Frame-Definition (`IHardwareDriver.h`: Flag + B + G + R) passt nur
  `RGB`. Auch die Chip-Vorgabe `getColorOrder(P9813)` (GRB) stimmt dann nicht. Entscheiden: Skript-Vorgabe oder Packing in der Lib.
- LPD6803 End-Frame: `pio_neopixel_spi.cpp` sendet ein 32-Bit-Null-Wort, FastLED `nLeds/32 + 1` Worte; ab ca. 32-64 LEDs
  latchen die hinteren LEDs evtl. nicht. Datenblatt / Oszi.

### 13 — Tests und Skripte im Repo, die nicht PowerShell sind

Repo-Skripte sollen PowerShell sein (5.1-kompatibel). Heute nicht: `test/*.py` (z. B. `test/test_build_release_clean.py`),
die `.cjs`/`.js`-Tests, `doc/svg-src/gen_*.py` und `regen.sh`. Je Datei entscheiden: nach PowerShell portieren oder als
interne Werkzeuge kennzeichnen.
