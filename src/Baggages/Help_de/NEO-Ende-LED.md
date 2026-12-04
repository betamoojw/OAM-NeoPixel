# Ende-LED

Letzte LED des Segments, gezählt ab 1 auf dem virtuellen Gesamtstreifen (die LED-Streifen in der eingestellten Reihenfolge). Die
Ende-LED gehört zum Segment.

## Beispiele

Die Anzahl der LEDs im Segment ist Ende − Start + 1:

- **Start = 1, Ende = 30** → LEDs 1 bis 30, 30 LEDs
- **Start = 10, Ende = 50** → LEDs 10 bis 50, 41 LEDs

Liegt Ende hinter der letzten LED, endet das Segment bei der letzten LED. Ist Start größer als Ende, werden beide
getauscht.

Überlappen sich Segmente, gilt auf den gemeinsamen LEDs das Segment mit der höheren Nummer (siehe Start-LED).
