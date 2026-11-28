# TRAP STARS - Parameter Reference

Generated from `Source/Parameters.cpp` by `TrapStarsTests`. Every parameter is host-automatable, MIDI-learnable (right-click a control) and can be a macro target.

Total parameters: 101

| # | ID | Name | Section | Type | Range | Default | Unit |
|---|----|------|---------|------|-------|---------|------|
| 0 | `inTrim` | Input Trim | I/O | float | -24 .. 24 | 0 | dB |
| 1 | `gateThresh` | Gate Threshold | I/O | float | -80 .. 0 | -80 | dB |
| 2 | `quality` | Quality Mode | I/O | choice | Low Latency / HQ | Low Latency |  |
| 3 | `source` | Source | I/O | choice | Vocal / Guitar / Instrument | Vocal |  |
| 4 | `mix` | Dry/Wet Mix | I/O | float | 0 .. 100 | 100 | % |
| 5 | `parallel` | Parallel Mix | I/O | float | 0 .. 100 | 0 | % |
| 6 | `outGain` | Output Gain | I/O | float | -24 .. 12 | 0 | dB |
| 7 | `limiter` | Limiter | I/O | bool | Off / On | On |  |
| 8 | `ceiling` | Limiter Ceiling | I/O | float | -12 .. 0 | -0.3 | dB |
| 9 | `width` | Stereo Width | I/O | float | 0 .. 200 | 100 | % |
| 10 | `monoFreq` | Mono Below | I/O | float | 20 .. 400 (skewed) | 150 | Hz |
| 11 | `bypass` | Bypass | I/O | bool | Off / On | Off |  |
| 12 | `pitch` | Pitch | Bend | float | -24 .. 24 | 0 | st |
| 13 | `pitchFine` | Pitch Fine | Bend | float | -100 .. 100 | 0 | ct |
| 14 | `glide` | Glide | Bend | float | 0 .. 1000 (skewed) | 40 | ms |
| 15 | `formant` | Formant | Bend | float | -12 .. 12 | 0 | st |
| 16 | `formantLink` | Formant Link | Bend | bool | Off / On | Off |  |
| 17 | `flatten` | Flatten | Bend | bool | Off / On | Off |  |
| 18 | `flattenKey` | Flatten Note | Bend | choice | C / C# / D / D# / E / F / F# / G / G# / A / A# / B | C |  |
| 19 | `flattenOct` | Flatten Octave | Bend | int | 1 .. 6 | 3 |  |
| 20 | `retune` | Retune | Bend | bool | Off / On | Off |  |
| 21 | `retuneKey` | Retune Key | Bend | choice | C / C# / D / D# / E / F / F# / G / G# / A / A# / B | C |  |
| 22 | `retuneScale` | Retune Scale | Bend | choice | Chromatic / Major / Minor / Phrygian / Harmonic Minor | Minor |  |
| 23 | `retuneSpeed` | Retune Speed | Bend | float | 0 .. 100 | 10 | ms |
| 24 | `octDown` | Octave Down Level | Bend | float | 0 .. 100 | 0 | % |
| 25 | `octUp` | Octave Up Level | Bend | float | 0 .. 100 | 0 | % |
| 26 | `midiTarget` | MIDI Pitch Target | Bend | bool | Off / On | On |  |
| 27 | `dropAmount` | Drop Amount | Bend | float | 0 .. 36 | 12 | st |
| 28 | `dropLength` | Drop Length | Bend | choice | 1/4 Bar / 1/2 Bar / 1 Bar | 1/2 Bar |  |
| 29 | `dropCurve` | Drop Curve | Bend | choice | Linear / Exponential / Tape-Stop | Exponential |  |
| 30 | `dropTrigger` | DROP | Bend | bool | Off / On | Off |  |
| 31 | `dive` | Dive | Bend | float | 0 .. 100 | 0 | % |
| 32 | `gateOn` | Chop Gate | Stutter | bool | Off / On | Off |  |
| 33 | `gateRate` | Chop Rate | Stutter | choice | 1/8 / 1/16 / 1/32 / 1/8T / 1/16T / 1/32T | 1/16 |  |
| 34 | `gateDepth` | Chop Depth | Stutter | float | 0 .. 100 | 100 | % |
| 35 | `gateSmooth` | Chop Smooth | Stutter | float | 0.5 .. 20 | 3 | ms |
| 36 | `step1` | Step 1 | Stutter | bool | Off / On | On |  |
| 37 | `step2` | Step 2 | Stutter | bool | Off / On | Off |  |
| 38 | `step3` | Step 3 | Stutter | bool | Off / On | On |  |
| 39 | `step4` | Step 4 | Stutter | bool | Off / On | On |  |
| 40 | `step5` | Step 5 | Stutter | bool | Off / On | On |  |
| 41 | `step6` | Step 6 | Stutter | bool | Off / On | Off |  |
| 42 | `step7` | Step 7 | Stutter | bool | Off / On | On |  |
| 43 | `step8` | Step 8 | Stutter | bool | Off / On | Off |  |
| 44 | `step9` | Step 9 | Stutter | bool | Off / On | On |  |
| 45 | `step10` | Step 10 | Stutter | bool | Off / On | Off |  |
| 46 | `step11` | Step 11 | Stutter | bool | Off / On | On |  |
| 47 | `step12` | Step 12 | Stutter | bool | Off / On | On |  |
| 48 | `step13` | Step 13 | Stutter | bool | Off / On | On |  |
| 49 | `step14` | Step 14 | Stutter | bool | Off / On | Off |  |
| 50 | `step15` | Step 15 | Stutter | bool | Off / On | On |  |
| 51 | `step16` | Step 16 | Stutter | bool | Off / On | On |  |
| 52 | `repeatOn` | Repeat | Stutter | bool | Off / On | Off |  |
| 53 | `repeatSize` | Repeat Size | Stutter | choice | 1/4 / 1/8 / 1/16 / 1/32 / 1/64 | 1/16 |  |
| 54 | `repeatPitch` | Repeat Pitch Ramp | Stutter | float | -12 .. 12 | 0 | st |
| 55 | `reverseSlice` | Reverse Slice | Stutter | bool | Off / On | Off |  |
| 56 | `pedalOn` | Pedal | Pedal | bool | Off / On | Off |  |
| 57 | `pedalType` | Pedal Type | Pedal | choice | Overdrive / Distortion / Fuzz | Overdrive |  |
| 58 | `pedalDrive` | Pedal Drive | Pedal | float | 0 .. 100 | 40 | % |
| 59 | `pedalTone` | Pedal Tone | Pedal | float | 0 .. 100 | 50 | % |
| 60 | `pedalLevel` | Pedal Level | Pedal | float | -24 .. 12 | 0 | dB |
| 61 | `ampOn` | Amp | Amp | bool | Off / On | On |  |
| 62 | `drive` | Drive | Amp | float | 0 .. 100 | 20 | % |
| 63 | `ampModel` | Amp Model | Amp | choice | Clean Tube / Crunch Plexi / 808 Fuzz / Lo-Fi Radio / Phone / Guitar Lead | Clean Tube |  |
| 64 | `bass` | Bass | Amp | float | -12 .. 12 | 0 | dB |
| 65 | `mid` | Mid | Amp | float | -12 .. 12 | 0 | dB |
| 66 | `treble` | Treble | Amp | float | -12 .. 12 | 0 | dB |
| 67 | `presence` | Presence | Amp | float | -12 .. 12 | 0 | dB |
| 68 | `speakerVol` | Speaker Volume | Amp | float | -36 .. 12 | 0 | dB |
| 69 | `oversampling` | Oversampling | Amp | choice | 2x / 4x / 8x | 2x |  |
| 70 | `cabOn` | Cab | Cab | bool | Off / On | On |  |
| 71 | `cabType` | Cab Type | Cab | choice | 1x12 / 2x12 / 4x12 / Small Radio / Laptop Speaker / Megaphone | 2x12 |  |
| 72 | `micType` | Mic | Cab | choice | Dynamic / Ribbon / Condenser | Dynamic |  |
| 73 | `micDist` | Mic Distance | Cab | float | 0 .. 100 | 20 | % |
| 74 | `room` | Room | Cab | float | 0 .. 100 | 10 | % |
| 75 | `revOn` | Reverb | Space | bool | Off / On | On |  |
| 76 | `revAlgo` | Reverb Algorithm | Space | choice | Hall / Plate / Spring / Shimmer / Reverse Swell / Infinite Freeze | Hall |  |
| 77 | `revSize` | Reverb Size | Space | float | 0 .. 100 | 60 | % |
| 78 | `revDecay` | Reverb Decay | Space | float | 0.2 .. 30 (skewed) | 3 | s |
| 79 | `revPreDelay` | Pre-Delay | Space | float | 0 .. 500 (skewed) | 20 | ms |
| 80 | `revPreSync` | Pre-Delay Sync | Space | choice | Off / 1/64 / 1/32 / 1/16 / 1/8 / 1/4 | Off |  |
| 81 | `revDamp` | Damping | Space | float | 0 .. 100 | 40 | % |
| 82 | `revModDepth` | Mod Depth | Space | float | 0 .. 100 | 30 | % |
| 83 | `revModRate` | Mod Rate | Space | float | 0.05 .. 5 (skewed) | 0.6 | Hz |
| 84 | `revDry` | Reverb Dry | Space | float | 0 .. 100 | 100 | % |
| 85 | `revWet` | Reverb Wet | Space | float | 0 .. 100 | 25 | % |
| 86 | `revLowCut` | Reverb Low Cut | Space | float | 20 .. 1000 (skewed) | 150 | Hz |
| 87 | `freeze` | FREEZE | Space | bool | Off / On | Off |  |
| 88 | `duck` | Duck | Space | float | 0 .. 100 | 0 | % |
| 89 | `dlyOn` | Delay | Delay | bool | Off / On | Off |  |
| 90 | `dlySync` | Delay Sync | Delay | choice | Off / 1/32 / 1/16T / 1/16 / 1/16D / 1/8T / 1/8 / 1/8D / 1/4T / 1/4 / 1/4D / 1/2 | 1/8 |  |
| 91 | `dlyTime` | Delay Time | Delay | float | 1 .. 2000 (skewed) | 375 | ms |
| 92 | `dlyFeedback` | Delay Feedback | Delay | float | 0 .. 95 | 35 | % |
| 93 | `dlyHP` | Delay High-Pass | Delay | float | 20 .. 2000 (skewed) | 200 | Hz |
| 94 | `dlyLP` | Delay Low-Pass | Delay | float | 1000 .. 20000 (skewed) | 8000 | Hz |
| 95 | `dlyMix` | Delay Mix | Delay | float | 0 .. 100 | 20 | % |
| 96 | `dlyPingPong` | Ping-Pong | Delay | bool | Off / On | On |  |
| 97 | `macroStar` | STAR | Macro | float | 0 .. 100 | 0 | % |
| 98 | `macroGrit` | GRIT | Macro | float | 0 .. 100 | 0 | % |
| 99 | `macroSpace` | SPACE | Macro | float | 0 .. 100 | 0 | % |
| 100 | `macroDrop` | DROP | Macro | float | 0 .. 100 | 0 | % |
