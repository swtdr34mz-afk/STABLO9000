# HANDOFF – STABLO9000

**Stand (18.12.2026, mittags):** erste Version gebaut – additiver Synth in the spirit of the Destiny+ Programma 900 2.0
(Wunsch von de_patterning). Repo-Basis aus PONYHOF (Prozessor, Abläufe, Tests, Snapshot), Engine und GUI neu.

**Engine (`dsp/`):** `Params.*` (6 Stimmen × Odd/Even/Partials 1–580/Tilt/Tuning/Octave/Multiply/Link, 2 Hüllkurven
für Stimmen 1–3 und 4–6 mit One Shot/Cycle, Location A/B/C, Morph + Morph On, Harmonic Lock, Assign, Keep Pitch, DSP,
Physics mit 5 Bällen à 15 Parametern). `Engine.*`: Wellentabelle je Stimme per inverser FFT (2048), Neuaufbau bei
Änderung (höchstens alle 256 Samples, Crossfade), Partials bandbegrenzt; Multiply = Odd-Welle × Even-Welle; MIDI-Looper
(3000 Noten, Arm → Loop → Clear); Physics an der Kontrollrate (Bälle springen, Wellen-Offsets, Magnet; Wert = (x+y)
Lage); Ausgang −3 dBFS. `Fx.h`: die 9 Algorithmen mit je 3 Modi. `Presets.cpp`: Init + SIG Glass Choir / Perelman Drift /
Fortran Bass. Tests: `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests` (grün).

**GUI:** `src/PluginEditor.cpp` (namespace Lay = Layout, paintPrint = Druck, paintBackground = Pulverlack pixelweise),
Finish umschaltbar Graphit/Bone (Knopf FINISH, global in finish.txt neben window.txt). `src/StudioView.cpp`: alle
Parameter auf einer Seite. Bild: `cmake -B build -DSTB_JUCE_DIR=… -DSTB_SNAPSHOT=ON && cmake --build build --target StbShot`
→ `NOCLICK=1 CHECK=1 xvfb-run -a build/StbShot_artefacts/Release/StbShot out.png 1.0 1` (Layout-Check: 0 Probleme).

**Offen / nächste Schritte:**
- Tom: Klang und GUI ansehen (Windows-Testversion aus dem PR-Build).
- GUI modernisiert (18.12. nachmittags): Gummitasten mit Licht von innen statt Knopf + LED, eine Leuchtfarbe (Türkis 0xff44ead2) für Tasten, LEDs, Displays, Fader mit Lichtleiste im Schlitz und Graphit-Kappe mit Lichtleiter, Regler mit Alu-Deckel und Wert-Ring. Fehlende Faderkappe wieder raus. Danach: Glas-Spiegelung in allen Screens (glass()), Faderkappen leicht schief/versetzt, rechter Block luftiger (Voice Activity über den Voice-Tasten, ASSIGN unten in der Leiste). SPEED in der Physics-Reihe unter dem Screen, Spirale mittig zwischen execute und Wave-Preview.
- Manual, Homepage-Karte und Mac-Icon STBL erledigt (18.12.); Tooltips noch handgeschrieben (TipsText.h), MPE-Test mit Osmose offen.
- Nicht umgesetzt vom Original: 32 Gesten-CV-Puffer (im Plugin übernimmt das die DAW-Automation), MIDI-Matrix, Tuning-Speicher per Lock-Halten.
- STUDIO neu im D4WN-Look (18.12.): Voice-Strips mit eigener Welle, Ring-Knöpfen, MULTIPLY, LINK, Pegel; Karten ENVELOPES (Kurven), DSP CORE (Namen je Algorithmus, Beschreibung), PHYSICS (Screen + Ball-Tabs mit allen Einstellungen), GLOBAL.
