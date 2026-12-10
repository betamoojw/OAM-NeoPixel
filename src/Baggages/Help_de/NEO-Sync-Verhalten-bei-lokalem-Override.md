# Sync-Verhalten bei lokalem Override

Sync übernimmt immer = Telegramm vom Master überschreibt lokale Einstellungen.
Lokal hat Vorrang = lokal gesetzter Zustand bleibt, bis sich am Master etwas ändert.

**Sync übernimmt immer (Master übersteuert):** Jedes Telegramm des Masters wird angewendet, auch Ein/Aus. Eine lokale Änderung am Slave (Farbe, Effekt, Helligkeit, Ein/Aus) wird spätestens mit der Wiederholung nach 3 s überschrieben.

**Lokal hat Vorrang:** Solange kein lokaler Befehl kam, übernimmt der Slave Farbe, Effekt und Helligkeit mit jedem Telegramm, Ein/Aus nur bei einer Änderung am Master und beim ersten Telegramm nach einem Neustart oder einem Sync-Timeout. Ein lokaler Befehl am Slave (alle Segment- und Effektmanager-Objekte außer Status-Objekten, „Sperre“ und dem Stopp eines relativen Dimmens, dazu Befehle aus dem Studio) beendet die Übernahme, bis sich am Master etwas ändert: Ein/Aus, Helligkeit, Start, Wechsel oder Ende eines Effektmanagers; ohne laufenden Effektmanager auch Effekt, Farbe oder Geschwindigkeit. Nicht als Änderung zählen: die Wiederholung alle 3 s, das Weiterschalten der Cues eines laufenden Effektmanagers, ein Befehl, der am Master nichts ändert (z. B. Ein an einen eingeschalteten Master), und das erste Telegramm nach einem Neustart des Slaves. Mit der Änderung übernimmt der Slave den Master wieder, Ein/Aus eingeschlossen.

Mit „Effektkette: Slave folgt“ = „Nur Effektmanager“ gilt das nur während einer Show des Masters: ein lokaler Befehl nimmt den Slave aus der laufenden Show. Ändert sich am Master etwas, solange die Show läuft (z. B. Helligkeit), macht er wieder mit; endet die Show, behält er den lokalen Zustand.
