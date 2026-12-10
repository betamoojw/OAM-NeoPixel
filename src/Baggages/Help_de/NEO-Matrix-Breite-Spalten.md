# Matrix: Breite (Spalten)

Anzahl der Spalten (x-Achse) der LED-Matrix.
Produkt aus Breite x Höhe muss kleiner gleich der Segment-LED-Anzahl sein.
Wertebereich 1–16383.

Ist Breite × Höhe größer als die Segment-LED-Anzahl und größer als 65025 (255 × 255), bleibt das Segment 1D.

Snake, Game of Life und Lissajous laufen nur bis 1024 Zellen und 255 je Seite, darüber bleibt die Matrix dunkel. Tetris nutzt höchstens 32 × 32, Fire 2D höchstens 64 × 64 und Matrix-Regen höchstens 255 Spalten; der Rest bleibt dunkel.
