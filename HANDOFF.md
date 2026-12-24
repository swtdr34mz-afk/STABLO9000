# HANDOFF – STABLO9000

**Stand (18.12.2026, nachmittags):** v1.0 ist draußen (Release mit allen Plattform-Dateien, Homepage-Karte und Manual).
Branch `features-draw-gesture-bounce` bringt HARMONIC DRAW, GESTURE und BOUNCE (Notiz `[minor]` → 1.1).

**Engine (`dsp/`):** `Params.*`: 6 Stimmen × Odd/Even/Partials 1–580/Tilt/Tuning/Octave/Multiply/Link, 2 Hüllkurven
(One Shot/Cycle), Location A/B/C, Morph, Harmonic Lock, Assign, Keep Pitch, DSP, Physics (5 Bälle × 15 Parameter),
neu: `bounce`, `bounce_act` (Envelope/Morph/Spark/All), `phys_sync`. `SeqData` (im Programm gespeichert) hat neu
`drawOn/draw[6][48]` und die vier GESTURE-Spuren (`gDest`, `gLen`, `gHave`, `gPlay`, `gAtten` = 127 − Depth, `gOfs`,
`gCurve[4][128]` als 0..32767 des Zielbereichs). Ältere, kürzere Blöcke laden weiter (Rest bleibt leer).
`Engine.*`: Wellentabelle per inverser FFT; DRAW ersetzt die ersten 48 Partials (Pegel = (d/255)²); GESTURE startet
beim ersten Dreh am Ziel (oder an irgendeinem Ziel), nimmt eine Länge im Tempo auf und spielt sie ab (`clock` = Host-PPQ
beim Abspielen, sonst frei); BOUNCE: Wand- und Ball-Treffer → Hüllkurven-Neustart, Morph-Sprung oder Spark (ein
Partial blitzt auf, fällt in 0,25 s); SYNC: Bälle als Dreiecke auf dem Beat-Raster (SPEED wählt 4 Bars … 1/16).
`motion()` läuft auch, wenn nichts spielt. Befehle aus der GUI: `C_DRAW`, `C_DRAWMODE`, `C_GEST` (gepackt, siehe
PluginProcessor.h). Tests: `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests` (grün).

**GUI:** Panel: DRAW-Taste oben links in der Wave-Preview (malen per Maus, Rechtsklick: Vorlagen), untere Reihe
GESTURE 1–4 (LED: blinkt rot = scharf/Aufnahme, pulsiert = spielt; Rechtsklick: Länge, Depth, Ziel, Clear), BOUNCE,
HIT (LEDs E/M/S), SYNC; Physics-Screen zeigt Treffer als Ring und oben rechts SYNC/BOUNCE. STUDIO: MULT|DRAW je Stimme,
GESTURE-Karte unter den Stimmen (4 Spuren mit Kurve), SYNC TO TEMPO / BOUNCE / HIT-Pills in PHYSICS.
Bild: `cmake --build build --target StbShot` → `NOCLICK=1 CHECK=1 DEMO=1 build/StbShot_artefacts/Release/StbShot out.png 1 1`
(DEMO=1 zeigt die neuen Funktionen in Gebrauch; Layout-Check: 0 Probleme). Ohne NOCLICK stürzt der Rechtsklick-Test
headless im Programm-Menü ab (braucht einen Fenstermanager, war schon vorher so).

**Homepage:** Branch `stablo9000-draw-gesture-bounce`: Manual mit neuem Abschnitt „Gesture and bounce“ (Crop `gest`),
Kartenbild und -text neu.

**Offen / nächste Schritte:**
- swtdr34mz: Klang von DRAW/GESTURE/BOUNCE anhören (Windows-Testversion aus dem PR-Build).
- MPE-Test mit der Osmose.
- Tooltips später aus dem Manual erzeugen (bisher von Hand in `src/TipsText.h`).
