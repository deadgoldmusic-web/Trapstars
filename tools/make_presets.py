#!/usr/bin/env python3
"""Generates the TRAP STARS factory presets (Presets/*.xml).

A preset = MODE (starting chain + macro map, defined in Source/ModeDefaults.cpp)
+ the parameter overrides listed here (real values; choices are indices).
Run:  python3 tools/make_presets.py
"""
import os
from xml.sax.saxutils import quoteattr

VERSION = 2
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Presets")

# choice indices (must match Source/Parameters.cpp)
SCALE = dict(chromatic=0, major=1, minor=2, phrygian=3, harmonic=4)
AMP = dict(clean=0, plexi=1, fuzz808=2, radio=3, phone=4, lead=5)
PEDAL = dict(od=0, dist=1, fuzz=2)
CAB = dict(c1x12=0, c2x12=1, c4x12=2, radio=3, laptop=4, megaphone=5)
MIC = dict(dynamic=0, ribbon=1, condenser=2)
REV = dict(hall=0, plate=1, spring=2, shimmer=3, reverse=4, infinite=5)
CURVE = dict(linear=0, exp=1, tape=2)
SRC = dict(vocal=0, guitar=1, instrument=2)
NOTE = {n: i for i, n in enumerate("C C# D D# E F F# G G# A A# B".split())}
# delay sync: Off 1/32 1/16T 1/16 1/16D 1/8T 1/8 1/8D 1/4T 1/4 1/4D 1/2
DLY = {"off": 0, "1/32": 1, "1/16T": 2, "1/16": 3, "1/16D": 4, "1/8T": 5, "1/8": 6, "1/8D": 7,
       "1/4T": 8, "1/4": 9, "1/4D": 10, "1/2": 11}
GATE = {"1/8": 0, "1/16": 1, "1/32": 2, "1/8T": 3, "1/16T": 4, "1/32T": 5}


def steps(pattern):
    """'x.xx.x.x...' -> step1..step16 overrides"""
    pattern = (pattern * 16)[:16]
    return {f"step{i + 1}": 1 if c == "x" else 0 for i, c in enumerate(pattern)}


P = []


def preset(name, mode, tags, **params):
    P.append((name, mode, tags, params))


# ---------------------------------------------------------------- required ten
preset("Travis Drop", "TRAP", "Trap,Hook,Dark,Drop",
       retune=1, retuneScale=SCALE["minor"], retuneSpeed=0, formant=-1.5, octDown=40,
       drive=30, revAlgo=REV["plate"], revWet=24, revSize=50, dlySync=DLY["1/8D"], dlyMix=18,
       width=140, dropAmount=12, dropCurve=CURVE["exp"], duck=50)
preset("808 Demon", "DEMON", "Demon,Dark,Distorted,808",
       pitch=-12, formant=-6, octDown=60, ampModel=AMP["fuzz808"], drive=60, bass=4,
       cabType=CAB["c4x12"], micType=MIC["ribbon"], revWet=20, revDamp=75)
preset("Festival Chop", "EDM", "EDM,Chop,Drop,Festival",
       gateDepth=100, gateRate=GATE["1/16"], **steps("x.xxx.x.xx.xx.x."),
       revAlgo=REV["hall"], revSize=85, revDecay=7, revWet=35, octUp=30, dropAmount=24, width=170)
preset("Shimmer Angel", "ANGEL", "Angel,Ambient,Shimmer",
       pitch=12, formant=4, octUp=40, revAlgo=REV["shimmer"], revDecay=14, revWet=45, revSize=95, width=190)
preset("Lo-Fi Phone Hook", "TRAP", "LoFi,Hook,Phone",
       ampModel=AMP["phone"], drive=45, cabType=CAB["laptop"], micType=MIC["dynamic"],
       revAlgo=REV["plate"], revWet=12, width=80, retuneSpeed=8, octDown=0)
preset("Reverse Swell Intro", "EDM", "Intro,FX,Reverse",
       revAlgo=REV["reverse"], revSize=70, revDecay=5, revWet=60, revDry=60, dlyMix=10, retune=0)
preset("Freeze Pad Drop", "EDM", "Drop,Pad,FX,Freeze",
       revAlgo=REV["infinite"], revSize=90, revDecay=30, revWet=55, revDamp=30, duck=20, octUp=20)
preset("Chipmunk Ad-Lib", "TRAP", "AdLib,FX,Chipmunk",
       pitch=7, formantLink=1, formant=0, octDown=0, retune=0, dlyMix=20, dlySync=DLY["1/8"])
preset("Octave Stack Hook", "TRAP", "Hook,Stack,Trap",
       octDown=55, octUp=35, retune=1, retuneScale=SCALE["minor"], retuneSpeed=6, width=150)
preset("Amp Fuzz Scream", "DEMON", "Distorted,Scream,Amp",
       pitch=0, formant=0, octDown=10, ampModel=AMP["fuzz808"], drive=85, cabType=CAB["megaphone"],
       micType=MIC["dynamic"], speakerVol=-4, revWet=18)

# ---------------------------------------------------------------- pitch / tune
preset("Robot Flatten Drone", "TRAP", "Robot,Flatten,FX",
       flatten=1, flattenKey=NOTE["A"], flattenOct=3, retuneSpeed=0, octDown=35, revWet=15)
preset("Hard Tune Minor", "TRAP", "Tune,Trap,Clean",
       retune=1, retuneScale=SCALE["minor"], retuneSpeed=0, octDown=0, drive=10, gateOn=0)
preset("Phrygian Menace", "DEMON", "Tune,Dark,Demon",
       retune=1, retuneKey=NOTE["E"], retuneScale=SCALE["phrygian"], retuneSpeed=4, pitch=-5, formant=-3)
preset("Harmonic Minor Lead", "EDM", "Tune,Lead,EDM",
       retune=1, retuneKey=NOTE["D"], retuneScale=SCALE["harmonic"], retuneSpeed=3, octUp=35)
preset("Helium Hype", "TRAP", "AdLib,Chipmunk,Bright",
       pitch=12, formantLink=1, octDown=0, dlySync=DLY["1/16"], dlyMix=15)
preset("Gravel Throat", "DEMON", "Demon,Formant,Dark",
       pitch=0, formant=-8, octDown=20, drive=55, ampModel=AMP["plexi"])
preset("Ghost Choir", "ANGEL", "Angel,Choir,Stack",
       octUp=50, octDown=30, formant=2, pitch=0, revAlgo=REV["shimmer"], revDecay=12, revWet=50)

# ---------------------------------------------------------------- drops / chops
preset("Tape Stop Outro", "TRAP", "Drop,TapeStop,Outro",
       dropCurve=CURVE["tape"], dropLength=2, dropAmount=24, revWet=18)
preset("Sub Drop Monster", "DEMON", "Drop,808,Dark",
       dropAmount=36, dropCurve=CURVE["exp"], dropLength=1, octDown=70)
preset("Stutter Gun", "EDM", "Stutter,Chop,FX",
       repeatSize=3, repeatPitch=1, gateDepth=100, gateRate=GATE["1/32"], **steps("xx.x"))
preset("Triplet Flow Chop", "TRAP", "Chop,Triplet,Flow",
       gateDepth=80, gateRate=GATE["1/16T"], **steps("xx.xx.x.xx.x.xx."))
preset("Reverse Slice Glitch", "EDM", "Reverse,Glitch,FX",
       reverseSlice=1, gateRate=GATE["1/8"], gateDepth=0, revWet=25)
preset("Riser Repeat Build", "EDM", "Build,Stutter,Riser",
       repeatSize=2, repeatPitch=2, revWet=40, revDecay=8)

# ---------------------------------------------------------------- amp / lofi
preset("Megaphone MC", "TRAP", "Megaphone,LoFi,Rap",
       ampModel=AMP["phone"], drive=35, cabType=CAB["megaphone"], room=0, octDown=0, revWet=10)
preset("Radio Interlude", "TRAP", "Radio,LoFi,Interlude",
       ampModel=AMP["radio"], drive=30, cabType=CAB["radio"], revWet=14, width=60, octDown=0)
preset("Parallel Crush Vocal", "TRAP", "Parallel,Distorted,Mix",
       ampModel=AMP["plexi"], drive=75, parallel=60, mix=100, octDown=0, revWet=15)
preset("Telephone Ad-Lib", "TRAP", "Phone,AdLib",
       ampModel=AMP["phone"], drive=40, pitch=5, cabType=CAB["laptop"], dlyMix=25)

# ---------------------------------------------------------------- space
preset("Wide Ping-Pong Hook", "EDM", "Delay,Wide,Hook",
       dlyPingPong=1, dlySync=DLY["1/8"], dlyMix=30, dlyFeedback=45, width=180)
preset("Dark Plate Whisper", "TRAP", "Plate,Dark,Intimate",
       formant=-3, revAlgo=REV["plate"], revDamp=70, revWet=28, drive=5, octDown=0)
preset("Big Hall Ballad", "ANGEL", "Hall,Ballad,Clean",
       pitch=0, formant=0, octUp=0, retuneSpeed=30, revAlgo=REV["hall"], revDecay=8, revWet=35, revPreDelay=60)
preset("Clean Pro Vocal", "TRAP", "Clean,Mix,Pro",
       retune=1, retuneScale=SCALE["major"], retuneSpeed=25, octDown=0, ampOn=0, cabOn=0,
       revAlgo=REV["plate"], revWet=15, dlyMix=8, gateOn=0, width=110)

# ---------------------------------------------------------------- guitar / instruments
preset("Spring Guitar Vibe", "TRAP", "Guitar,Spring,Amp",
       source=SRC["guitar"], retune=0, octDown=0, formant=0, ampModel=AMP["plexi"], drive=35,
       pedalOn=1, pedalType=PEDAL["od"], pedalDrive=35, pedalTone=55,
       cabType=CAB["c2x12"], micType=MIC["dynamic"], revAlgo=REV["spring"], revDecay=2.5,
       revWet=35, revSize=55, dlyOn=0, gateOn=0, duck=0, width=100)
preset("Lead Guitar Scream", "EDM", "Guitar,Lead,Distorted",
       source=SRC["guitar"], retune=0, octUp=0, ampModel=AMP["lead"], drive=70,
       pedalOn=1, pedalType=PEDAL["dist"], pedalDrive=50, cabType=CAB["c4x12"], micType=MIC["dynamic"],
       revAlgo=REV["hall"], revWet=22, dlySync=DLY["1/4"], dlyMix=25, gateOn=0)
preset("Fuzz Bass Synth", "DEMON", "Instrument,Fuzz,Bass",
       source=SRC["instrument"], pitch=0, formant=0, octDown=40, pedalOn=1, pedalType=PEDAL["fuzz"],
       pedalDrive=60, ampModel=AMP["fuzz808"], drive=40, revWet=10, monoFreq=200, gateOn=0)
preset("Keys Spring Room", "ANGEL", "Instrument,Keys,Spring",
       source=SRC["instrument"], pitch=0, formant=0, octUp=0, retune=0, ampModel=AMP["clean"], drive=15,
       cabOn=1, cabType=CAB["c1x12"], micType=MIC["condenser"], room=30,
       revAlgo=REV["spring"], revDecay=3.5, revWet=30, gateOn=0)
preset("Surf Spring Drip", "TRAP", "Guitar,Spring,Clean",
       source=SRC["guitar"], retune=0, octDown=0, ampModel=AMP["clean"], drive=20, cabType=CAB["c1x12"],
       revAlgo=REV["spring"], revDecay=4.5, revWet=45, revSize=70, gateOn=0, dlyOn=0)


def write_all():
    os.makedirs(OUT, exist_ok=True)
    for f in os.listdir(OUT):
        if f.endswith(".xml"):
            os.remove(os.path.join(OUT, f))
    for name, mode, tags, params in P:
        lines = [f'<?xml version="1.0" encoding="UTF-8"?>',
                 f'<TrapStarsPreset version="{VERSION}" name={quoteattr(name)} mode="{mode}" '
                 f'tags={quoteattr(tags)} author="TRAP STARS Factory">']
        for pid, val in params.items():
            lines.append(f'  <Param id="{pid}" value="{val}"/>')
        lines.append("</TrapStarsPreset>")
        fname = "".join(c if c.isalnum() else "_" for c in name).strip("_") + ".xml"
        with open(os.path.join(OUT, fname), "w") as fh:
            fh.write("\n".join(lines) + "\n")
    print(f"wrote {len(P)} presets to {os.path.normpath(OUT)}")


if __name__ == "__main__":
    write_all()
