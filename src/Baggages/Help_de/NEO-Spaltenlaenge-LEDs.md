# Spaltenlänge (LEDs, 0 = längster Streifen)

Länge jedes Platzes im virtuellen Streifen. 0 = der längste Streifen dieses Geräts. Wertebereich 0–8191.

Kein Streifen darf länger sein als die Spaltenlänge, und alle Plätze zusammen (Anzahl Streifen × Spaltenlänge) höchstens 16383 LEDs, die höchste LED-Nummer eines Segments; sonst liegen die Streifen hintereinander und eine Fehlermeldung erscheint. Jeder Streifen behält seinen Platz, auch einer mit 0 LEDs. Jede LED-Position eines Platzes, auch in der Lücke, belegt 4-6 Byte Arbeitsspeicher (je nach LED-Typ). Reicht der Speicher für alle Plätze nicht, bleiben die LEDs dunkel und das Log meldet den Fehler; dann die Spaltenlänge verkleinern.

**Effektkette über mehrere Geräte:** auf allen Geräten dieselbe Spaltenlänge eintragen (die des längsten Streifens aller Geräte), sonst passen die Zeilen der Geräte nicht zueinander. Gesamtlänge der Effektkette = Anzahl aller Spalten × Spaltenlänge, Offset eines Slaves = Spalten vor ihm × Spaltenlänge.
