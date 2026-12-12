# Matrix: Breite (Spalten)

Anzahl der Spalten (x-Achse) der LED-Matrix.
Produkt aus Breite x Höhe muss kleiner gleich der Segment-LED-Anzahl sein.
Wertebereich 1–16383.

Ist Breite × Höhe größer als die Segment-LED-Anzahl und größer als 65025 (255 × 255), bleibt das Segment 1D.

Fire 2D, Snake, Game of Life, Lissajous, Tetris und Matrix-Regen nutzen die ganze Matrix. Reicht der freie Speicher nicht für eine Zelle je LED, rechnen sie mit gröberen Zellen aus 2 × 2, 3 × 3 … LEDs (Matrix-Regen fasst dann Spalten zusammen). Fire 2D rechnet je Spalte höchstens 512 Zellen und streckt höhere Spalten über die ganze Höhe.
