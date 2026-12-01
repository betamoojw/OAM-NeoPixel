# Farbsteuerung und Dimmen

Segmenthelligkeit skaliert alle Kanäle. HSV Value steuert ausschließlich RGB. Native Weißhelligkeit behält WW/CW-Verhältnis und Kelvin-Ziel; unabhängiges WW/CW setzt das explizite Kelvin-Ziel zurück.

Die Option „RGB/HSV löscht Weißkanäle“ gilt für absolute und relative RGB-/HSV-Befehle. Stop-Telegramme löschen nichts. RGBW folgt seiner Gültigkeitsmaske; Studio-RGB behält die Weißkanäle.

Dimmzeit: Sekunden für 0–100 %, Standard 3, gültig 1–60. Verlorener Stop: Sicherheitsende nach Dimmzeit + 2 Sekunden. RGB relativ benötigt DPT 254.600, RGBW relativ DPT 252.600. H/S/V verwenden einzelne Steuer- und Statusobjekte; kombinierte HSV-Objekte gibt es nicht mehr.

CCT-Prozent: 0 % = warm, 100 % = kalt. Ohne Weißanteil und ohne Kelvin-Ziel ist die Farbtemperatur unbekannt: Kelvin- und Prozent-Status senden dann nichts und behalten ihren letzten gültigen Wert. Nach einem Neustart ohne Farbtemperatur meldet der Kelvin-Status beim Lesen 0 K. Ein nichtleerer nativer Weißmix liefert einen logischen Sollwert, keine optische Messung. HCL-Status ist getrennt.

Nach dem Update von v0.3: passende Firmware und vollständiger Download der Applikation, Gruppenadressen und Sender-DPTs prüfen und gegebenenfalls neu verknüpfen.

KOs je Segment nach Funktion sortiert, 70 Plätze: 63 Objekte und sieben deaktivierte Reserven (Plätze 63-69). Segmentbasis 600 + 70 × (Segmentnummer − 1); Lichtmanager ab 2002, Binäreingänge ab 2400, virtuelle Taster ab 2410.
