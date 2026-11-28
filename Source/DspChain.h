#pragma once
#include "Parameters.h"
#include "dsp/PitchShifter.h"
#include "dsp/Retune.h"
#include "dsp/StutterEngine.h"
#include "dsp/AmpSim.h"
#include "dsp/CabIR.h"
#include "dsp/ReverbEngine.h"
#include "dsp/Delay.h"
#include "dsp/WidthLimiter.h"
#include <atomic>

//==============================================================================
/** Real (denormalised) values of every parameter, after macro modulation. */
struct ParamValues
{
    float v[tsp::NumParams] {};
    float operator[] (int i) const { return v[i]; }
    bool  b (int i) const          { return v[i] > 0.5f; }
    int   i (int idx) const        { return (int) std::lround (v[idx]); }
    float pct (int idx) const      { return v[idx] * 0.01f; }
};

/** Values published for the UI (lock-free, read on the message thread). */
struct Telemetry
{
    std::atomic<float> inPeak { 0.f }, outPeak { 0.f }, limiterGR { 0.f };
    std::atomic<float> detectedHz { 0.f }, shiftedHz { 0.f }, confidence { 0.f };
    std::atomic<bool>  voiced { false };
    std::atomic<int>   step { 0 };
    std::atomic<float> dropProgress { 0.f };
    static constexpr int kTail = 128;
    std::atomic<float> tail[kTail];
    std::atomic<int>   tailWrite { 0 };
    std::atomic<float> effective[tsp::NumParams];   // normalised, after macros (for ring meters)
    Telemetry() { for (auto& t : tail) t.store (0.f); for (auto& e : effective) e.store (0.f); }
};

/** Momentary triggers coming from MIDI notes (and UI buttons via params). */
struct Triggers { bool drop = false, freeze = false, repeat = false; };

//==============================================================================
/** DspChain — the complete TRAP STARS signal flow, independent of the
    AudioProcessor so it can be unit-tested and benchmarked offline:

    Input → Gate/Trim → PITCH/FORMANT → STUTTER/CHOP → PEDAL+AMP → CAB/MIC/ROOM
          → SPACE (reverb + delay, ducked) → Width → Mix/Parallel → Limiter */
class DspChain
{
public:
    static constexpr int kSubBlock = 64;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void process (juce::AudioBuffer<float>& buffer, const ParamValues& p, const tsdsp::Transport& tr, const Triggers& trig);

    /** total latency for the given settings (pitch engine + oversampler) */
    int computeLatency (int quality, int osIndex) const;
    int getCurrentLatency() const { return currentLatency; }

    tsdsp::Retune& getRetune()   { return retuner; }
    tsdsp::CabIR&  getCab()      { return cab; }
    Telemetry      telemetry;

private:
    void processSub (float* const* io, int numCh, int n, const ParamValues& p, const tsdsp::Transport& tr, const Triggers& trig);
    float shapeDrop (float x, int curve) const;

    double sr = 44100.0;
    int maxBlock = 512, currentLatency = 0, activeQuality = -1, activeSource = -1;

    tsdsp::InputGate gate;
    tsdsp::PitchShifter shifters[2][3];        // [quality][source], pre-allocated: switching is RT-safe
    tsdsp::Retune retuner;
    tsdsp::StutterEngine stutter;
    tsdsp::AmpSim amp;
    tsdsp::CabIR cab;
    tsdsp::ReverbEngine reverb;
    tsdsp::Delay delay;
    tsdsp::WidthLimiter widthLim;
    tsdsp::EnvFollower duckEnv;
    tsdsp::DelayLine dryDelay[2];

    tsdsp::Smoother pitchGlide, revOnMix, dlyOnMix, mixS, parS, bypassMix, duckGain;
    float dropPhase = 0.f, dropReturn = 0.f; bool dropWasOn = false;
    float detectedHold = 0.f;

    juce::AudioBuffer<float> dryBuf, revBuf, dlyBuf;
    tsdsp::Transport subTr;
};
