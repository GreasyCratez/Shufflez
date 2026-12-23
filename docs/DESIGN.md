# Shufflez: design notes

## Where the idea comes from

A Discord member asked (2026-12-21) for a set of classic studio sound-design tools. Shufflez is one of the eight: random fragments of the recent past, replayed with pitch and feedback.
Only facts and control ranges of the classic idea were used; no code, presets, text or artwork were taken.

## Ours

- Fragments from the last 3 s (1 ms to about 3 s long), an envelope from sharp to smooth, a maximum random delay,
  initial and final pitch (a slide across each fragment), random pitch, feedback, density, and an XY pad.
- No sidechain (an MPC effect has none) and no tempo sync.
- Added: **Reverse** (chance of a backwards fragment), **Rand Size**, **Freeze**.
- Ranges: pitches -24 .. +24 semitones, delay 0 .. 3 s. Rand Pitch
  100 % = one octave either way is our choice.
- The splice: a new fragment starts when the one before enters its fade-out, and the fades are raised cosines, so
  with no pitch and no delay the output is the input five samples late (measured in `tests/dsp_test.cpp`).
- Memory: 8 s per channel, so a 3 s fragment an octave down or backwards still fits behind a 3 s Delay. Fragments that
  would run off either end are started nearer.
- Feedback goes through a soft limiter (lab_kit.h `softLimit`); 100 % is a loop gain of 0.9.

## The Lab shell (shared by the eight tools)

`src/lab_shell.h`: Level, the tool's twelve controls, Mix, Glide, Wander. Glide morphs between presets: three or more controls changing in one block is taken as a preset pick and morphs over the new preset's
Glide time (in the knob's own travel, so frequencies and times move musically); a single knob never glides. Wander
is slow random variation, on the pad's two controls only: a new random target every 0.35 to 1.75 s, smoothed with a
0.45 s lag, up to 40 % of the control's travel either way.
The wet signal passes a soft ceiling just under full scale; a non-finite or runaway block resets the engine.

## Threads

None of our own. `prepare()` / `reset()` raise flags; `process()` does the work. The only host call from the audio
thread is the short report after a preset pick (`gc_preset_report.h`).

## The panel (0.2.0)

The owner asked for Strataz's white panel and its knobs, with colour coding (2026-12-22). `tools/lab_geom.py` places
everything, `lab_paint.py` prints the panel, `lab_plates.py` renders it in Blender (`tools/chassis/`), `lab_skin.py` adds
what moves. Columns A, B and C each have a colour: title tab, read-outs and lit key; column D is neutral on every tool.
A switch is a key cap that lights in its column's colour, with a lamp beside the word. The pad's picture is a drawing of
what the two pad controls do, not a meter; only the puck moves. The pad is 332 x 508 pixels (640 x 500 in 0.1.0).
