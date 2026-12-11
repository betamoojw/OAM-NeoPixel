# Streifen als Matrix-Spalten

Aus = die Streifen liegen im virtuellen Streifen hintereinander. Ja = jeder Streifen bekommt einen Platz mit der Spaltenlänge; ein kürzerer Streifen sitzt bündig am Anfang oder am Ende seines Platzes.

Für eine Matrix aus mehreren Streifen unterschiedlicher Länge, je Streifen eine Spalte (oder Zeile), z. B. LED-Streifen auf Balken, die an einer Seite unterschiedlich lang sind. Mit einer festen Spaltenlänge beginnt jede Spalte im virtuellen Streifen an derselben Stelle (Position × Spaltenlänge), die Zeilen der Matrix laufen dadurch über alle Streifen gerade. Der Rest eines Platzes ist eine Lücke ohne LEDs: Effekte zeichnen dort, sichtbar ist es nicht.

**Bündig am Streifenende:** die letzte LED jedes Streifens liegt am Ende seines Platzes, die Lücke am Anfang. Richtig, wenn die Streifen auf der Einspeiseseite unterschiedlich weit reichen und am anderen Ende auf einer Linie enden (z. B. Einspeisung an einer Hauswand mit Erker, Ende an einer geraden Kante).

**Bündig am Streifenanfang:** die erste LED liegt am Anfang des Platzes, die Lücke am Ende. Richtig, wenn alle Streifen auf der Einspeiseseite auf einer Linie beginnen und am anderen Ende unterschiedlich weit reichen.

Alle Streifen müssen von derselben Seite eingespeist sein. Die Spalten folgen der Reihenfolge der Positionen; Start- und End-LED der Tabelle zeigen die Plätze. Segment und Matrix dann über alle Plätze legen: Ende = Anzahl Streifen × Spaltenlänge, Matrix-Topologie „Linear, Spalten“, Breite = Anzahl Streifen, Höhe = Spaltenlänge.

Nach dem Umschalten die Segmente prüfen: ein Segment, das keine LED eines Streifens trifft (z. B. noch auf den alten Positionen in einer Lücke), meldet die Segment-Übersicht als Fehler, es bliebe dunkel.
