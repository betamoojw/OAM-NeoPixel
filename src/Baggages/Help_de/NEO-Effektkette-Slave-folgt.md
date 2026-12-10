# Effektkette: Slave folgt

Alles = der Slave übernimmt Ein/Aus, Helligkeit, Farbe, Effekt und Effektmanager des Masters. Nur Effektmanager = der Slave übernimmt nur eine Show des Masters, sonst bleibt er eigenständig.

**Alles:** Der Slave ist ein Teil des Masters: jeder Befehl am Master gilt auch für ihn (Verhalten siehe „Effektkette: Modus“ und „Sync-Verhalten bei lokalem Override“).

**Nur Effektmanager:** Für Anlagen, in denen jedes Gerät einzeln geschaltet und gedimmt wird und die Geräte nur für Shows zusammen laufen.

- Ohne laufenden Effektmanager am Master ignoriert der Slave dessen Telegramme: Ein/Aus, Helligkeit, Farbe und Effekt des Masters ändern am Slave nichts, und das Slave-Timeout schaltet ihn nicht aus.
- Startet am Master ein Effektmanager, macht der Slave mit: er merkt sich Ein/Aus und Helligkeit, schaltet sich mit dem Master ein und zeigt die Show wie bei „Alles“ (eigener Cue mit gleicher Nummer, sonst Effekt und Farbe des Masters).
- Endet der Effektmanager am Master oder bleibt der Master 10 s still, kehrt der Slave zu seinem Zustand von vor der Show zurück: Effekt, Farben, Helligkeit und Ein/Aus.
- Ein lokaler Befehl während der Show: bei „Sync übernimmt immer“ bis zum nächsten Telegramm, bei „Lokal hat Vorrang“ verlässt der Slave die Show und behält den lokalen Zustand, auch nach dem Ende der Show; ändert sich am Master etwas, solange die Show läuft (z. B. Helligkeit oder ein anderer Effektmanager), macht er wieder mit.
- Ein Steuerbefehl am Master-Segment selbst (z. B. Effekt, Farbe, Weiß, Geschwindigkeit, Szenenabruf) beendet dort den Effektmanager und damit die Show auf allen Geräten. Ein/Aus, Dimmen, Cue +/- und Sperre am Master beenden die Show nicht; Ein/Aus und Dimmen gelten während der Show auch für die Slaves.
