# Shufflez

A **micro-montage shuffler** for Akai MPC standalones, by GreasyCratez. It remembers the last seconds of what it
hears and keeps cutting fragments out of that memory at random, playing them back one after another: each with its own
start point, its own pitch slide, its own place in the stereo field, forwards or backwards.

![Shufflez](docs/screenshots/shufflez.png)

One of the eight tools of the **Lab set** ([Bandz](https://github.com/GreasyCratez/Bandz), [Combz](https://github.com/GreasyCratez/Combz), [Swarmz](https://github.com/GreasyCratez/Swarmz), [Orbitz](https://github.com/GreasyCratez/Orbitz), [Frostz](https://github.com/GreasyCratez/Frostz), [Spiralz](https://github.com/GreasyCratez/Spiralz), [Resonz](https://github.com/GreasyCratez/Resonz), Shufflez):
our own takes on classic studio sound-design tools, asked for by a member of our Discord. The idea is classic; the
code, numbers and drawings are our own (see [docs/DESIGN.md](docs/DESIGN.md)).

## Controls

Everything is on **one page**: sixteen controls in four Q-Link columns, and an XY pad.

| Column | Controls |
|---|---|
| **1. The cut** | Fragment, Delay, Density, Feedback |
| **2. Pitch and shape** | Pitch In, Pitch Out, Rand Pitch, Envelope |
| **3. Scatter** | Stereo, Reverse, Rand Size, Freeze |
| **4. The same on every Lab tool** | Wander, Glide, Mix, Level |

- **The XY pad** moves Delay (left / right) and Fragment (up / down): short and close at the bottom left, long and far
  at the top right. The two knobs and the pad always agree.
- **Fragment** is how long each piece is (1 ms to 3 s). **Delay** is how far back in the memory a piece may start
  (up to 3 s); every piece picks its own spot.
- **Density** is the chance that a piece plays at all. Low values leave holes.
- **Feedback** records the output back into the memory: pieces of pieces.
- **Pitch In / Pitch Out** are the intervals at the start and the end of every piece (-24 to +24 semitones). Set them
  apart and every piece slides. **Rand Pitch** adds a random interval per piece (100 % = up to an octave either way).
- **Envelope** shapes the splices, from hard cuts to smooth swells. **Rand Size** varies the length of the pieces.
- **Reverse** is the chance that a piece plays backwards.
- **Freeze** stops recording: the machine keeps shuffling the last three seconds it heard.
- **Glide** (0 to 30 s): pick another preset and every control morphs from where it is to the new preset, in the new
  preset's Glide time. A knob you turn by hand is never slowed down.
- **Wander** lets the pad's two controls drift slowly at random.
- **Mix** at 0 % gives back the input untouched. **Level** is the plugin's output.

## Programs

12: Shuffle, Micro Montage, Tape Splices, Falling Shards, Rising Dust, Backwards Rain, Stutter Gate, Octave Cloud,
Granite Drone, Bird Machine, Half Remembered, Wanderer.

**MPC Sample (Knob FX)**: Fragment / Delay / Mix, SHIFT: Pitch In / Pitch Out / Feedback.

## Install

Copy the folder `GreasyCratez - VST - Shufflez` into a `VST2 Plugins` folder on a drive of the MPC. Needs **MPC OS
3.10.1 or later** with **Preferences -> Enhancements (Beta) -> Enable Enhancements and External Plugin Support** on. It
is an effect, so it also runs on the **MPC Sample** as Knob FX (firmware 1.4.0 or later; MIDI Config -> Dev
Enhancements (Beta) -> Custom Plug-In Support), installed through the microSD card in SD Card Access mode.

## Status

0.2.1, the first public release, is **tested on an MPC Key 61** (MPC OS 3.11). Also passed on the PC: DSP tests (splices add
up to the input, pitch intervals measured, Freeze, feedback bounded, every program rendered), stress test, host
simulator, 32-bit and 64-bit MPC builds validated, `logo_check`, `preset_report_check`, `level_check`, `wet_check`,
`knobfx_check`, `preview_ui`, desktop snapshot.
CPU: about 0.2 % of one PC core at its busiest setting; the cost on an MPC has not been measured.
Memory: 8 s of stereo memory (about 4 MB at 48 kHz).

Not implemented: tempo sync of Fragment and Delay, a sidechain that fills the gaps Density leaves (an MPC effect gets
only its own track), a BENT page.

Build: `python tools/build_all.py`. Tests: `python tools/run_tests.py`.

## Changes

- **0.2.1** (2026-12-22): first public release. Pale panel with black knobs, one colour per column and its own badge.
  The sound, the controls and their order are those of the unreleased 0.1.0.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf) ·
[Reddit u/GreasyCratez](https://www.reddit.com/user/GreasyCratez/),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT, (c) 2026 GreasyCratez. Fonts in `tools/fonts/` are under their own free licences, files beside them.
