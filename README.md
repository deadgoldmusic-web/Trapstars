# TRAP STARS

A vocal effects plugin for trap and EDM drops, styled as a recording booth (acoustic foam walls, wood-framed glass windows with tape labels, LED meters, ON AIR light) (JUCE 8, C++17, VST3 / AU / AAX / Standalone, stereo, 44.1–192 kHz).
It shifts pitch and formants, drives the voice through an amp, cab and mic, then into a large reverb to turn a dry
vocal into a chopped, pitched, gritty, wide drop vocal. A **SOURCE** switch re-voices the tracker and drive stages
for guitar and other instruments too.

![Main page](docs/screenshots/main.png)

## ⬇️ Download

**[Get the latest installer →](https://github.com/deadgoldmusic-web/Trapstars/releases/latest)**

* **Mac:** download the `.pkg`, double-click, Continue → Install (installs VST3, AU and the Standalone app).
  First time only, if macOS blocks it: right-click the `.pkg` → **Open** → **Open**.
* **Windows:** download the `Setup.exe` and run it (installs the VST3 and the Standalone app).
  If Windows says "protected your PC": **More info** → **Run anyway**.

Then open your DAW and rescan plug-ins. TRAP STARS is listed under **TrapStars Audio**.

## Signal flow

```
Input → Gate/Trim → PITCH/FORMANT (PSOLA + retune/flatten/MIDI, ±1 oct layers, DROP dive)
      → STUTTER/CHOP (16-step gate, repeat w/ pitch ramp, reverse slices)
      → PEDAL (OD / Dist / Fuzz) → AMP (6 models, ADAA, 2–8x OS, tone stack, speaker vol)
      → CAB/MIC/ROOM (6 procedural IRs, 3 mics, distance, room mic)
      → SPACE (Hall/Plate/Spring/Shimmer/Reverse/Infinite + ping-pong delay, DUCK, FREEZE)
      → Width (mono-safe lows) → MIX + PARALLEL → Output gain → Soft clip / limiter
```

## Measured (from `TrapStarsTests`, this repo, Release build)

| | |
|---|---|
| Latency, Low-Latency mode | 5.0 ms (243 samples @ 48 kHz), reported to host |
| Latency, HQ mode | ~31 ms (1489 samples @ 48 kHz), reported to host |
| Pitch accuracy (±12, +7, −5 st) | within 0.3 cents |
| Formant ±6 st | pitch unchanged (200 Hz in, 200 Hz out); spectral centroid 1.10 kHz → 1.36 / 0.79 kHz |
| CPU, LL mode, 48 kHz / 256 | 2.5 – 4.5 % of one core (preset dependent) |
| Sample rates | all 36 presets render without NaN/Inf at 44.1 / 48 / 96 / 192 kHz, ceiling respected |

"Zero latency" note: a pitch shifter that analyses periods can't be truly zero-latency. Low-Latency mode is
the shortest setting that still sounds clean (4 ms grains, 5 ms total). HQ uses full two-period grains and
linear-phase oversampling.

## Features

**Bend engine (PitchShifter + FormantShifter + Retune)**: real-time TD-PSOLA with a YIN tracker and
peak-locked analysis marks. Grain *spacing* sets the pitch and grain *time-scaling* sets the formants, so
PITCH (±24 st, ±100 ct fine, glide) and FORMANT (±12 st) are independent. **LINK** ties them together
(chipmunk/demon). **FLATTEN** pins the voice to one note (key and octave 1–6). **RETUNE** hard-tunes to
Key + Scale (Chromatic, Major, Minor, Phrygian, Harmonic Minor) at Speed 0–100 ms. Two **OCTAVE LAYERS**
(−1/+1) share the analysis. **PITCH DROP** is a tempo-synced dive (1/4, 1/2 or 1 bar; Linear, Exponential or
Tape-Stop) triggered by the DROP button, MIDI, or the manual DIVE knob.

**Stutter (StutterEngine)**: 16-step chop gate (1/8, 1/16, 1/32 and triplets) with depth and smoothing.
REPEAT captures 1/4–1/64 and loops it with a per-repeat pitch ramp. REVERSE plays each slice backwards.
Locks to the host grid; free-runs when the transport is stopped.

**Pedal + Amp (AmpSim)**: a stomp stage (Overdrive, Distortion, Fuzz; Drive, Tone, Level), voiced by SOURCE
(Vocal / Guitar / Instrument). Then six amp models: Clean Tube, Crunch Plexi, 808 Fuzz, Lo-Fi Radio, Phone,
Guitar Lead. Uses first-order ADAA waveshapers at 2x/4x/8x oversampling (IIR in Low-Latency mode,
linear-phase FIR in HQ), a Bass/Mid/Treble/Presence tone stack, and a Speaker Volume control. Gain is
auto-compensated, so DRIVE changes tone, not loudness.

**Cab (CabIR)**: six original IRs synthesised at the session sample rate: 1x12, 2x12, 4x12, Small Radio,
Laptop Speaker, Megaphone. Three mics (dynamic, ribbon, condenser). Mic Distance controls proximity bass, HF
loss and a floor-bounce comb. ROOM blends a short room mic. Zero-latency convolution, and the cab can be
bypassed.

**Space (ReverbEngine + Delay)**: a modulated 8-line FDN offering Hall, Plate, Shimmer (+12 in the feedback
loop), Reverse Swell and Infinite Freeze, plus a dispersive **Spring** tank for a guitar-amp sound. Controls:
Size, Decay 0.2–30 s, Pre-delay (ms or tempo-synced), Damping, Mod Depth/Rate, Low Cut, and separate reverb
**DRY** and **WET** levels. **DUCK** sidechains the reverb and delay to the dry vocal. **FREEZE** holds the tail
as a pad. The ping-pong delay has sync (incl. dotted/triplet), feedback and HP/LP in the loop.

**Output (WidthLimiter)**: width 0–200% with everything below *Mono Below* (default 150 Hz) kept mono.
**MIX** crossfades dry/wet. **PARALLEL** keeps the dry at full level underneath the wet (New-York-style
blend). Output gain, then a soft clip and peak limiter with a ceiling. Latency-compensated BYPASS.

## Macros, modes, automation, MIDI

* **STAR / GRIT / SPACE / DROP**: each macro modulates up to 12 targets. Right-click any control → *Map to
  STAR/GRIT/SPACE/DROP* with depth ±25/50/100%. The modulation shows as a purple ring on the target knob;
  the knob's own value and automation lane stay untouched.
* **Modes** (bottom bar): TRAP · EDM · DEMON · ANGEL. Each loads a starting chain and macro mapping.
  Presets are stored as *mode + overrides*.
* **Automation**: all 101 parameters are host-automatable (see [docs/PARAMETERS.md](docs/PARAMETERS.md)).
  Right-click → *MIDI Learn* binds any CC.
* **MIDI notes**: C2 and above set the Flatten/Retune target (play melodies with your voice). **C1** = DROP
  (hold), **C#1** = FREEZE (hold), **D1** = REPEAT (hold).

## Presets (36 factory, tag-filtered browser, A/B, undo/redo)

| Preset | Mode | Tags |
|---|---|---|
| Travis Drop | TRAP | Trap, Hook, Dark, Drop |
| 808 Demon | DEMON | Demon, Dark, Distorted, 808 |
| Festival Chop | EDM | EDM, Chop, Drop, Festival |
| Shimmer Angel | ANGEL | Angel, Ambient, Shimmer |
| Lo-Fi Phone Hook | TRAP | LoFi, Hook, Phone |
| Reverse Swell Intro | EDM | Intro, FX, Reverse |
| Freeze Pad Drop | EDM | Drop, Pad, FX, Freeze |
| Chipmunk Ad-Lib | TRAP | AdLib, FX, Chipmunk |
| Octave Stack Hook | TRAP | Hook, Stack, Trap |
| Amp Fuzz Scream | DEMON | Distorted, Scream, Amp |
| Robot Flatten Drone · Hard Tune Minor · Phrygian Menace · Harmonic Minor Lead · Helium Hype · Gravel Throat · Ghost Choir | | Tune / FX |
| Tape Stop Outro · Sub Drop Monster · Stutter Gun · Triplet Flow Chop · Reverse Slice Glitch · Riser Repeat Build | | Drop / Chop |
| Megaphone MC · Radio Interlude · Parallel Crush Vocal · Telephone Ad-Lib | | Amp / Lo-Fi |
| Wide Ping-Pong Hook · Dark Plate Whisper · Big Hall Ballad · Clean Pro Vocal | | Space / Mix |
| Spring Guitar Vibe · Lead Guitar Scream · Surf Spring Drip · Fuzz Bass Synth · Keys Spring Room | | Guitar / Instrument |

User presets are saved to `~/Documents/TRAP STARS/Presets/*.tspreset`. Presets and sessions are versioned
(`version="2"`). Older files are migrated on load (v1 `revMix` → v2 `revDry` + `revWet`).

## Project layout

```
CMakeLists.txt              VST3 / AU / AAX / Standalone + optional TrapStarsTests
Source/
  Parameters.h/.cpp         parameter table (single source of truth), layout, docs export
  PluginProcessor.h/.cpp    APVTS, MIDI, transport, state save/recall + migration, latency reporting
  PluginEditor.h/.cpp       scalable editor shell (75–200 %), page tabs, mode bar
  DspChain.h/.cpp           full signal flow, host-independent (unit-testable)
  MacroEngine.h/.cpp        macros (lock-free slots) + MIDI learn
  ModeDefaults.h/.cpp       TRAP / EDM / DEMON / ANGEL chains + macro maps
  PresetManager.h/.cpp      factory/user presets, tags, A/B, versioning
  dsp/  PitchDetector  PitchShifter  FormantShifter  Retune  StutterEngine  Waveshapers
        AmpSim (+PedalDrive)  CabIR (+RoomMic)  ReverbEngine  Delay  WidthLimiter (+InputGate)  DspCommon
  ui/   TSLookAndFeel  Widgets  Pages (MAIN / RIG / CHOP)  PresetBrowser
Presets/*.xml               36 factory presets (embedded at build time)
tools/make_presets.py       preset generator
tools/TrapStarsTests.cpp    DSP + processor tests, CPU benchmark, PARAMETERS.md export
docs/BUILD.md               build instructions (Xcode, Visual Studio, AAX, Linux)
docs/PARAMETERS.md          full parameter table (ID, range, default, unit)
```

Build instructions: [docs/BUILD.md](docs/BUILD.md).
