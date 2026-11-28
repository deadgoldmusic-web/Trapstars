#include "Parameters.h"

namespace tsp
{
using T = Type;

#define NOTES "C|C#|D|D#|E|F|F#|G|G#|A|A#|B"

static const std::array<Spec, NumParams> kSpecs {{
    // id              name                 type      min     max     def     step   skew    unit  choices                                  section
    { "inTrim",       "Input Trim",        T::Float, -24.f,  24.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "I/O" },
    { "gateThresh",   "Gate Threshold",    T::Float, -80.f,  0.f,    -80.f,  0.f,   0.f,    "dB", nullptr,                                 "I/O" },
    { "quality",      "Quality Mode",      T::Choice, 0, 1,  0, 1, 0, "", "Low Latency|HQ",                                                "I/O" },
    { "source",       "Source",            T::Choice, 0, 2,  0, 1, 0, "", "Vocal|Guitar|Instrument",                                       "I/O" },
    { "mix",          "Dry/Wet Mix",       T::Float, 0.f,    100.f,  100.f,  0.f,   0.f,    "%",  nullptr,                                 "I/O" },
    { "parallel",     "Parallel Mix",      T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "I/O" },
    { "outGain",      "Output Gain",       T::Float, -24.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "I/O" },
    { "limiter",      "Limiter",           T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "I/O" },
    { "ceiling",      "Limiter Ceiling",   T::Float, -12.f,  0.f,    -0.3f,  0.f,   0.f,    "dB", nullptr,                                 "I/O" },
    { "width",        "Stereo Width",      T::Float, 0.f,    200.f,  100.f,  0.f,   0.f,    "%",  nullptr,                                 "I/O" },
    { "monoFreq",     "Mono Below",        T::Float, 20.f,   400.f,  150.f,  0.f,   120.f,  "Hz", nullptr,                                 "I/O" },
    { "bypass",       "Bypass",            T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "I/O" },

    { "pitch",        "Pitch",             T::Float, -24.f,  24.f,   0.f,    1.f,   0.f,    "st", nullptr,                                 "Bend" },
    { "pitchFine",    "Pitch Fine",        T::Float, -100.f, 100.f,  0.f,    0.f,   0.f,    "ct", nullptr,                                 "Bend" },
    { "glide",        "Glide",             T::Float, 0.f,    1000.f, 40.f,   0.f,   150.f,  "ms", nullptr,                                 "Bend" },
    { "formant",      "Formant",           T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "st", nullptr,                                 "Bend" },
    { "formantLink",  "Formant Link",      T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Bend" },
    { "flatten",      "Flatten",           T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Bend" },
    { "flattenKey",   "Flatten Note",      T::Choice, 0, 11, 0, 1, 0, "", NOTES,                                                           "Bend" },
    { "flattenOct",   "Flatten Octave",    T::Int,   1.f,    6.f,    3.f,    1.f,   0.f,    "",   nullptr,                                 "Bend" },
    { "retune",       "Retune",            T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Bend" },
    { "retuneKey",    "Retune Key",        T::Choice, 0, 11, 0, 1, 0, "", NOTES,                                                           "Bend" },
    { "retuneScale",  "Retune Scale",      T::Choice, 0, 4,  2, 1, 0, "", "Chromatic|Major|Minor|Phrygian|Harmonic Minor",                  "Bend" },
    { "retuneSpeed",  "Retune Speed",      T::Float, 0.f,    100.f,  10.f,   0.f,   0.f,    "ms", nullptr,                                 "Bend" },
    { "octDown",      "Octave Down Level", T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Bend" },
    { "octUp",        "Octave Up Level",   T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Bend" },
    { "midiTarget",   "MIDI Pitch Target", T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "Bend" },
    { "dropAmount",   "Drop Amount",       T::Float, 0.f,    36.f,   12.f,   0.f,   0.f,    "st", nullptr,                                 "Bend" },
    { "dropLength",   "Drop Length",       T::Choice, 0, 2,  1, 1, 0, "", "1/4 Bar|1/2 Bar|1 Bar",                                         "Bend" },
    { "dropCurve",    "Drop Curve",        T::Choice, 0, 2,  1, 1, 0, "", "Linear|Exponential|Tape-Stop",                                  "Bend" },
    { "dropTrigger",  "DROP",              T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Bend" },
    { "dive",         "Dive",              T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Bend" },

    { "gateOn",       "Chop Gate",         T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Stutter" },
    { "gateRate",     "Chop Rate",         T::Choice, 0, 5,  1, 1, 0, "", "1/8|1/16|1/32|1/8T|1/16T|1/32T",                               "Stutter" },
    { "gateDepth",    "Chop Depth",        T::Float, 0.f,    100.f,  100.f,  0.f,   0.f,    "%",  nullptr,                                 "Stutter" },
    { "gateSmooth",   "Chop Smooth",       T::Float, 0.5f,   20.f,   3.f,    0.f,   0.f,    "ms", nullptr,                                 "Stutter" },
    { "step1",  "Step 1",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step2",  "Step 2",  T::Bool, 0, 1, 0, 1, 0, "", nullptr, "Stutter" },
    { "step3",  "Step 3",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step4",  "Step 4",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step5",  "Step 5",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step6",  "Step 6",  T::Bool, 0, 1, 0, 1, 0, "", nullptr, "Stutter" },
    { "step7",  "Step 7",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step8",  "Step 8",  T::Bool, 0, 1, 0, 1, 0, "", nullptr, "Stutter" },
    { "step9",  "Step 9",  T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step10", "Step 10", T::Bool, 0, 1, 0, 1, 0, "", nullptr, "Stutter" },
    { "step11", "Step 11", T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step12", "Step 12", T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step13", "Step 13", T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step14", "Step 14", T::Bool, 0, 1, 0, 1, 0, "", nullptr, "Stutter" },
    { "step15", "Step 15", T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "step16", "Step 16", T::Bool, 0, 1, 1, 1, 0, "", nullptr, "Stutter" },
    { "repeatOn",     "Repeat",            T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Stutter" },
    { "repeatSize",   "Repeat Size",       T::Choice, 0, 4,  2, 1, 0, "", "1/4|1/8|1/16|1/32|1/64",                                        "Stutter" },
    { "repeatPitch",  "Repeat Pitch Ramp", T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "st", nullptr,                                 "Stutter" },
    { "reverseSlice", "Reverse Slice",     T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Stutter" },

    { "pedalOn",      "Pedal",             T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Pedal" },
    { "pedalType",    "Pedal Type",        T::Choice, 0, 2,  0, 1, 0, "", "Overdrive|Distortion|Fuzz",                                     "Pedal" },
    { "pedalDrive",   "Pedal Drive",       T::Float, 0.f,    100.f,  40.f,   0.f,   0.f,    "%",  nullptr,                                 "Pedal" },
    { "pedalTone",    "Pedal Tone",        T::Float, 0.f,    100.f,  50.f,   0.f,   0.f,    "%",  nullptr,                                 "Pedal" },
    { "pedalLevel",   "Pedal Level",       T::Float, -24.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Pedal" },

    { "ampOn",        "Amp",               T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "Amp" },
    { "drive",        "Drive",             T::Float, 0.f,    100.f,  20.f,   0.f,   0.f,    "%",  nullptr,                                 "Amp" },
    { "ampModel",     "Amp Model",         T::Choice, 0, 5,  0, 1, 0, "", "Clean Tube|Crunch Plexi|808 Fuzz|Lo-Fi Radio|Phone|Guitar Lead", "Amp" },
    { "bass",         "Bass",              T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Amp" },
    { "mid",          "Mid",               T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Amp" },
    { "treble",       "Treble",            T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Amp" },
    { "presence",     "Presence",          T::Float, -12.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Amp" },
    { "speakerVol",   "Speaker Volume",    T::Float, -36.f,  12.f,   0.f,    0.f,   0.f,    "dB", nullptr,                                 "Amp" },
    { "oversampling", "Oversampling",      T::Choice, 0, 2,  0, 1, 0, "", "2x|4x|8x",                                                      "Amp" },

    { "cabOn",        "Cab",               T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "Cab" },
    { "cabType",      "Cab Type",          T::Choice, 0, 5,  1, 1, 0, "", "1x12|2x12|4x12|Small Radio|Laptop Speaker|Megaphone",          "Cab" },
    { "micType",      "Mic",               T::Choice, 0, 2,  0, 1, 0, "", "Dynamic|Ribbon|Condenser",                                      "Cab" },
    { "micDist",      "Mic Distance",      T::Float, 0.f,    100.f,  20.f,   0.f,   0.f,    "%",  nullptr,                                 "Cab" },
    { "room",         "Room",              T::Float, 0.f,    100.f,  10.f,   0.f,   0.f,    "%",  nullptr,                                 "Cab" },

    { "revOn",        "Reverb",            T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "Space" },
    { "revAlgo",      "Reverb Algorithm",  T::Choice, 0, 5,  0, 1, 0, "", "Hall|Plate|Spring|Shimmer|Reverse Swell|Infinite Freeze",       "Space" },
    { "revSize",      "Reverb Size",       T::Float, 0.f,    100.f,  60.f,   0.f,   0.f,    "%",  nullptr,                                 "Space" },
    { "revDecay",     "Reverb Decay",      T::Float, 0.2f,   30.f,   3.f,    0.f,   3.f,    "s",  nullptr,                                 "Space" },
    { "revPreDelay",  "Pre-Delay",         T::Float, 0.f,    500.f,  20.f,   0.f,   80.f,   "ms", nullptr,                                 "Space" },
    { "revPreSync",   "Pre-Delay Sync",    T::Choice, 0, 5,  0, 1, 0, "", "Off|1/64|1/32|1/16|1/8|1/4",                                     "Space" },
    { "revDamp",      "Damping",           T::Float, 0.f,    100.f,  40.f,   0.f,   0.f,    "%",  nullptr,                                 "Space" },
    { "revModDepth",  "Mod Depth",         T::Float, 0.f,    100.f,  30.f,   0.f,   0.f,    "%",  nullptr,                                 "Space" },
    { "revModRate",   "Mod Rate",          T::Float, 0.05f,  5.f,    0.6f,   0.f,   0.8f,   "Hz", nullptr,                                 "Space" },
    { "revDry",       "Reverb Dry",        T::Float, 0.f,    100.f,  100.f,  0.f,   0.f,    "%",  nullptr,                                 "Space" },
    { "revWet",       "Reverb Wet",        T::Float, 0.f,    100.f,  25.f,   0.f,   0.f,    "%",  nullptr,                                 "Space" },
    { "revLowCut",    "Reverb Low Cut",    T::Float, 20.f,   1000.f, 150.f,  0.f,   200.f,  "Hz", nullptr,                                 "Space" },
    { "freeze",       "FREEZE",            T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Space" },
    { "duck",         "Duck",              T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Space" },

    { "dlyOn",        "Delay",             T::Bool,  0, 1, 0, 1, 0, "", nullptr,                                                           "Delay" },
    { "dlySync",      "Delay Sync",        T::Choice, 0, 11, 6, 1, 0, "", "Off|1/32|1/16T|1/16|1/16D|1/8T|1/8|1/8D|1/4T|1/4|1/4D|1/2",    "Delay" },
    { "dlyTime",      "Delay Time",        T::Float, 1.f,    2000.f, 375.f,  0.f,   300.f,  "ms", nullptr,                                 "Delay" },
    { "dlyFeedback",  "Delay Feedback",    T::Float, 0.f,    95.f,   35.f,   0.f,   0.f,    "%",  nullptr,                                 "Delay" },
    { "dlyHP",        "Delay High-Pass",   T::Float, 20.f,   2000.f, 200.f,  0.f,   300.f,  "Hz", nullptr,                                 "Delay" },
    { "dlyLP",        "Delay Low-Pass",    T::Float, 1000.f, 20000.f,8000.f, 0.f,   5000.f, "Hz", nullptr,                                 "Delay" },
    { "dlyMix",       "Delay Mix",         T::Float, 0.f,    100.f,  20.f,   0.f,   0.f,    "%",  nullptr,                                 "Delay" },
    { "dlyPingPong",  "Ping-Pong",         T::Bool,  0, 1, 1, 1, 0, "", nullptr,                                                           "Delay" },

    { "macroStar",    "STAR",              T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Macro" },
    { "macroGrit",    "GRIT",              T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Macro" },
    { "macroSpace",   "SPACE",             T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Macro" },
    { "macroDrop",    "DROP",              T::Float, 0.f,    100.f,  0.f,    0.f,   0.f,    "%",  nullptr,                                 "Macro" },
}};
#undef NOTES

const std::array<Spec, NumParams>& specs() { return kSpecs; }

int indexOf (const juce::String& paramID)
{
    for (int i = 0; i < NumParams; ++i)
        if (paramID == kSpecs[(size_t) i].id)
            return i;
    return -1;
}

juce::StringArray choicesFor (const Spec& s)
{
    return s.choices != nullptr ? juce::StringArray::fromTokens (s.choices, "|", "") : juce::StringArray();
}

juce::NormalisableRange<float> rangeFor (const Spec& s)
{
    juce::NormalisableRange<float> r (s.min, s.max, s.step);
    if (s.skewCentre > 0.f)
        r.setSkewForCentre (s.skewCentre);
    return r;
}

static juce::String formatValue (const Spec& s, float v)
{
    switch (s.type)
    {
        case Type::Bool:   return v > 0.5f ? "On" : "Off";
        case Type::Choice: return choicesFor (s)[(int) v];
        case Type::Int:    return juce::String ((int) v);
        case Type::Float:  break;
    }
    const auto absV = std::abs (v);
    juce::String txt = absV >= 100.f ? juce::String (v, 0) : absV >= 10.f ? juce::String (v, 1) : juce::String (v, 2);
    return s.unit[0] != 0 ? txt + " " + s.unit : txt;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    for (int i = 0; i < NumParams; ++i)
    {
        const auto& s = kSpecs[(size_t) i];
        const juce::ParameterID pid { s.id, 1 };   // version hint for AU/VST3 ordering

        switch (s.type)
        {
            case Type::Bool:
                layout.add (std::make_unique<juce::AudioParameterBool> (pid, s.name, s.def > 0.5f));
                break;
            case Type::Choice:
                layout.add (std::make_unique<juce::AudioParameterChoice> (pid, s.name, choicesFor (s), (int) s.def));
                break;
            case Type::Int:
                layout.add (std::make_unique<juce::AudioParameterInt> (pid, s.name, (int) s.min, (int) s.max, (int) s.def));
                break;
            case Type::Float:
            {
                const Spec* sp = &s;
                layout.add (std::make_unique<juce::AudioParameterFloat> (
                    pid, s.name, rangeFor (s), s.def,
                    juce::AudioParameterFloatAttributes()
                        .withLabel (s.unit)
                        .withStringFromValueFunction ([sp] (float v, int) { return formatValue (*sp, v); })));
                break;
            }
        }
    }
    return layout;
}

juce::String toMarkdownTable()
{
    juce::String md;
    md << "| # | ID | Name | Section | Type | Range | Default | Unit |\n";
    md << "|---|----|------|---------|------|-------|---------|------|\n";
    for (int i = 0; i < NumParams; ++i)
    {
        const auto& s = kSpecs[(size_t) i];
        juce::String type, range, def;
        switch (s.type)
        {
            case Type::Bool:   type = "bool";  range = "Off / On"; def = s.def > 0.5f ? "On" : "Off"; break;
            case Type::Choice: type = "choice"; range = choicesFor (s).joinIntoString (" / "); def = choicesFor (s)[(int) s.def]; break;
            case Type::Int:    type = "int";   range = juce::String ((int) s.min) + " .. " + juce::String ((int) s.max); def = juce::String ((int) s.def); break;
            case Type::Float:  type = "float"; range = juce::String (s.min, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".")
                                                    + " .. " + juce::String (s.max, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
                               def = juce::String (s.def, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".");
                               if (s.skewCentre > 0.f) range << " (skewed)";
                               break;
        }
        if (def.isEmpty()) def = "0";
        md << "| " << i << " | `" << s.id << "` | " << s.name << " | " << s.section << " | " << type << " | "
           << range << " | " << def << " | " << s.unit << " |\n";
    }
    return md;
}
} // namespace tsp
