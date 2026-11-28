#include "ModeDefaults.h"

namespace modes
{
using namespace tsp;

const char* name (int mode)
{
    static const char* n[] = { "TRAP", "EDM", "DEMON", "ANGEL" };
    return n[juce::jlimit (0, NumModes - 1, mode)];
}

int fromName (const juce::String& s)
{
    for (int m = 0; m < NumModes; ++m)
        if (s.equalsIgnoreCase (name (m))) return m;
    return Trap;
}

// Real values. Gate is armed with depth 0 so the DROP macro can open the chop.
static const std::vector<Value> kChains[NumModes] = {
    // TRAP: tight retune, dark octave stack, plate + dotted-8th slap, ducked
    { { retune, 1 }, { retuneScale, Minor }, { retuneSpeed, 12 }, { formant, -1 }, { octDown, 30 },
      { ampOn, 1 }, { ampModel, CleanTube }, { drive, 25 }, { cabOn, 1 }, { cabType, Cab2x12 }, { micType, MicDynamic },
      { revAlgo, Plate }, { revSize, 45 }, { revDecay, 1.8f }, { revWet, 20 }, { duck, 45 },
      { dlyOn, 1 }, { dlySync, 7 }, { dlyMix, 14 }, { dlyFeedback, 30 },
      { width, 130 }, { gateOn, 1 }, { gateDepth, 0 }, { gateRate, 1 }, { dropAmount, 12 } },
    // EDM: bright, wide, big hall, ping-pong quarter, 1/16 chop
    { { retune, 1 }, { retuneScale, Major }, { retuneSpeed, 5 }, { octUp, 25 },
      { ampOn, 1 }, { ampModel, CrunchPlexi }, { drive, 15 }, { cabType, Cab4x12 }, { micType, MicCondenser },
      { revAlgo, Hall }, { revSize, 80 }, { revDecay, 6 }, { revWet, 30 }, { duck, 60 },
      { dlyOn, 1 }, { dlySync, 9 }, { dlyMix, 22 }, { dlyFeedback, 40 }, { dlyPingPong, 1 },
      { width, 160 }, { gateOn, 1 }, { gateDepth, 0 }, { gateRate, 1 }, { dropAmount, 24 } },
    // DEMON: octave down + low formant, 808 fuzz into 4x12 ribbon, dark hall
    { { pitch, -12 }, { formant, -5 }, { octDown, 45 },
      { ampOn, 1 }, { ampModel, Fuzz808 }, { drive, 45 }, { bass, 3 }, { cabType, Cab4x12 }, { micType, MicRibbon },
      { revAlgo, Hall }, { revSize, 70 }, { revDecay, 4 }, { revDamp, 70 }, { revWet, 25 }, { duck, 35 },
      { width, 120 }, { gateOn, 1 }, { gateDepth, 0 }, { dropAmount, 12 }, { dropCurve, CurveTapeStop } },
    // ANGEL: octave up, airy formant, shimmer wash, no cab
    { { pitch, 12 }, { formant, 3 }, { octUp, 35 }, { retune, 1 }, { retuneScale, Major }, { retuneSpeed, 20 },
      { ampOn, 1 }, { ampModel, CleanTube }, { drive, 5 }, { cabOn, 0 },
      { revAlgo, Shimmer }, { revSize, 90 }, { revDecay, 10 }, { revWet, 40 }, { revDamp, 25 }, { duck, 30 },
      { dlyOn, 1 }, { dlySync, 10 }, { dlyMix, 18 },
      { width, 180 }, { gateOn, 1 }, { gateDepth, 0 }, { dropAmount, 7 } },
};

static const std::vector<Mapping> kMacros[NumModes] = {
    { { 0, formant, -0.12f }, { 0, octDown, 0.5f }, { 0, octUp, 0.25f },
      { 1, drive, 0.6f }, { 1, presence, 0.15f }, { 1, room, 0.25f }, { 1, speakerVol, -0.04f },
      { 2, revSize, 0.4f }, { 2, revDecay, 0.35f }, { 2, revWet, 0.4f }, { 2, dlyMix, 0.3f },
      { 3, dive, 1.f }, { 3, gateDepth, 0.9f }, { 3, freeze, 0.6f } },
    { { 0, pitch, 0.25f }, { 0, formant, 0.1f }, { 0, octUp, 0.5f },
      { 1, drive, 0.5f }, { 1, presence, 0.2f }, { 1, room, 0.2f },
      { 2, revSize, 0.2f }, { 2, revDecay, 0.5f }, { 2, revWet, 0.5f }, { 2, dlyMix, 0.4f }, { 2, dlyFeedback, 0.3f },
      { 3, dive, 1.f }, { 3, gateDepth, 1.f }, { 3, freeze, 0.6f } },
    { { 0, pitch, -0.125f }, { 0, formant, -0.3f }, { 0, octDown, 0.5f },
      { 1, drive, 0.5f }, { 1, bass, 0.2f }, { 1, room, 0.3f },
      { 2, revSize, 0.3f }, { 2, revDecay, 0.4f }, { 2, revWet, 0.4f },
      { 3, dive, 1.f }, { 3, gateDepth, 0.8f }, { 3, freeze, 0.6f } },
    { { 0, pitch, 0.125f }, { 0, formant, 0.2f }, { 0, octUp, 0.5f },
      { 1, drive, 0.35f }, { 1, presence, 0.2f },
      { 2, revSize, 0.1f }, { 2, revDecay, 0.5f }, { 2, revWet, 0.4f }, { 2, dlyMix, 0.3f },
      { 3, dive, 0.6f }, { 3, gateDepth, 0.6f }, { 3, freeze, 0.6f } },
};

const std::vector<Value>&   chain (int mode)  { return kChains[juce::jlimit (0, NumModes - 1, mode)]; }
const std::vector<Mapping>& macros (int mode) { return kMacros[juce::jlimit (0, NumModes - 1, mode)]; }
}
