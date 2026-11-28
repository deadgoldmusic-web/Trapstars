#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

//==============================================================================
// TRAP STARS parameter table.
// One enum + one spec table is the single source of truth for: the APVTS
// layout, the macro/MIDI-learn index space, the docs table and preset IO.
// NEVER reorder or rename IDs after release; add new ones at the end of a
// section and bump kStateVersion if a migration is needed.
//==============================================================================
namespace tsp
{
constexpr int kStateVersion = 2;   // v2: revMix -> revDry/revWet, added PARALLEL, PEDAL, SOURCE

enum class Type { Float, Int, Bool, Choice };

struct Spec
{
    const char* id;
    const char* name;
    Type        type;
    float       min, max, def;
    float       step;        // 0 = continuous
    float       skewCentre;  // 0 = linear, otherwise value at the knob's mid-point
    const char* unit;
    const char* choices;     // "A|B|C" for Choice params
    const char* section;
};

enum P : int
{
    // ---- I/O
    inTrim, gateThresh, quality, source, mix, parallel, outGain, limiter, ceiling,
    width, monoFreq, bypass,
    // ---- Bend (pitch / formant)
    pitch, pitchFine, glide, formant, formantLink,
    flatten, flattenKey, flattenOct,
    retune, retuneKey, retuneScale, retuneSpeed,
    octDown, octUp, midiTarget,
    dropAmount, dropLength, dropCurve, dropTrigger, dive,
    // ---- Stutter / chop
    gateOn, gateRate, gateDepth, gateSmooth,
    step1, step2, step3, step4, step5, step6, step7, step8,
    step9, step10, step11, step12, step13, step14, step15, step16,
    repeatOn, repeatSize, repeatPitch, reverseSlice,
    // ---- Pedal (guitar / instrument / vocal drive)
    pedalOn, pedalType, pedalDrive, pedalTone, pedalLevel,
    // ---- Amp
    ampOn, drive, ampModel, bass, mid, treble, presence, speakerVol, oversampling,
    // ---- Cab / mic / room
    cabOn, cabType, micType, micDist, room,
    // ---- Space: reverb
    revOn, revAlgo, revSize, revDecay, revPreDelay, revPreSync, revDamp,
    revModDepth, revModRate, revDry, revWet, revLowCut, freeze, duck,
    // ---- Space: delay
    dlyOn, dlySync, dlyTime, dlyFeedback, dlyHP, dlyLP, dlyMix, dlyPingPong,
    // ---- Macros
    macroStar, macroGrit, macroSpace, macroDrop,

    NumParams
};

const std::array<Spec, NumParams>& specs();
inline const Spec& spec (int i) { return specs()[(size_t) i]; }
int indexOf (const juce::String& paramID);   // -1 if unknown

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
juce::NormalisableRange<float> rangeFor (const Spec&);
juce::StringArray choicesFor (const Spec&);

/** Markdown table (ID, name, range, default, unit) used for docs/PARAMETERS.md */
juce::String toMarkdownTable();

constexpr int kNumMacros = 4;
inline constexpr P macroParam[kNumMacros] = { macroStar, macroGrit, macroSpace, macroDrop };
inline const char* macroName (int m) { static const char* n[] = { "STAR", "GRIT", "SPACE", "DROP" }; return n[m]; }

// Choice indices that DSP code switches on ------------------------------------
enum Quality     { LowLatency = 0, HighQuality };
enum Source      { SrcVocal = 0, SrcGuitar, SrcInstrument };
enum Scale       { Chromatic = 0, Major, Minor, Phrygian, HarmonicMinor };
enum DropCurve   { CurveLinear = 0, CurveExp, CurveTapeStop };
enum AmpModel    { CleanTube = 0, CrunchPlexi, Fuzz808, LoFiRadio, Phone, GuitarLead };
enum PedalType   { Overdrive = 0, Distortion, FuzzPedal };
enum CabType     { Cab1x12 = 0, Cab2x12, Cab4x12, CabRadio, CabLaptop, CabMegaphone };
enum MicType     { MicDynamic = 0, MicRibbon, MicCondenser };
enum RevAlgo     { Hall = 0, Plate, Spring, Shimmer, ReverseSwell, InfiniteFreeze };
} // namespace tsp
