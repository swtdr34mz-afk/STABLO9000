# STABLO9000 – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml).

## Unreleased

## 1.6
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 1.5
- Windows: dragging the window's corner is smooth again. One picture is stretched, and drawn sharp the moment you stop. <!-- no-announce -->

## 1.4
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 1.3
- Fix: turning a knob or a fader writes one clean automation move, from the press to the release (it was many small ones); linked voices too. <!-- no-announce -->
- The mouse wheel and trackpads step evenly. <!-- no-announce -->

## 1.2
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); CCs learned before still answer on every channel <!-- no-announce -->
- Fix: a knob turned with the mouse wheel just before the window closes no longer loses its automation in the DAW <!-- no-announce -->

## 1.1
- HARMONIC DRAW: draw the first 48 partials of a voice by hand - DRAW in the wave preview (or in each STUDIO strip), right click for presets.
- GESTURE: four lanes on the bottom row. Press one, move a knob: one loop of that movement is recorded and plays in tempo (1/4 to 4 bars, depth, any target). STUDIO shows every lane with its curve.
- BOUNCE: ball hits do something now - restart the envelopes, make the morph jump or flash in a partial. With BOUNCE on, the balls also collide.
- SYNC: the balls run on the beat, SPEED sets how long a crossing takes (4 bars to 1/16), so the hits land on the grid.

## 1.0
- First version: an additive synth in the spirit of the Destiny+ Programma 900 2.0 - six harmonic voices (odd, even, up to 580 partials, tilt, tuning, octave), four-quadrant multiplication, LINK.
- Two envelopes (voices 1-3, 4-6): a one-shot ADSR or a gate-triggered CYCLE with rate, spread, fade and depth.
- Spectral MORPH between two captured states, HARMONIC LOCK, LOCATION A / B / C, three voice assign modes, DICE.
- Nine DSP algorithms with three modes each: dorcrinx time, silver tulips, loraxagon space, perelman pearls, gorbachev gas, vector 06-c, pentagon2100, ut-88 fortran, twin q conjecture.
- PHYSICS: five balls bouncing in a square, each moving a parameter (waves on X and Y, a magnet).
- A MIDI loop for 3000 notes, a wave preview of the chosen voice, a STUDIO view with every parameter, the panel in graphite or bone (FINISH).

