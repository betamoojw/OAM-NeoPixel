# Start-LED

Erste LED des Segments, gezählt ab 1 auf dem virtuellen Gesamtstreifen (die LED-Streifen in der eingestellten Reihenfolge). Die
Start-LED gehört zum Segment.

## Zusammen mit der Ende-LED

Start und Ende gehören beide zum Segment, die Anzahl ist Ende − Start + 1:

- **Start = 1, Ende = 30** → LEDs 1 bis 30, 30 LEDs
- **Start = 31, Ende = 60** → LEDs 31 bis 60, 30 LEDs (schließt lückenlos an)

Ist Start größer als Ende, werden beide getauscht. Liegt Start hinter der letzten LED, beginnt das Segment bei LED 1;
liegt Ende dahinter, endet es bei der letzten LED.

## Überlappende Segmente

Segmente dürfen sich überlappen. Auf den gemeinsamen LEDs gilt das Segment mit der höheren Nummer: die Segmente werden
der Reihe nach gezeichnet, das spätere überschreibt das frühere. Ausnahme sind Effekte mit Nachleuchten (Comet, Cylon,
Juggle, Sparkle, Theater Chase): sie blenden das vorhandene Bild aus, dort scheint das niedrigere Segment abgedunkelt
durch. Wird das höhere Segment ausgeschaltet, löscht es seinen Bereich einmal; ein eingeschaltetes niedrigeres Segment
zeichnet ihn danach wieder.
