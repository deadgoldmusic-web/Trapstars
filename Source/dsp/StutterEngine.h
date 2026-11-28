#pragma once
#include "DspCommon.h"
#include <atomic>

namespace tsdsp
{
//==============================================================================
/** StutterEngine — tempo-synced chop gate, repeat/stutter capture with a
    per-repeat pitch ramp, and reverse slices. Locked to the host grid when
    the transport runs, free-running at the host/default tempo otherwise. */
class StutterEngine
{
public:
    struct Settings
    {
        bool  gateOn = false;
        int   rate = 1;            // 1/8 1/16 1/32 1/8T 1/16T 1/32T
        float depth = 1.f;         // 0..1
        float smoothMs = 3.f;
        bool  steps[16] {};
        bool  repeatOn = false;
        int   repeatSize = 2;      // 1/4 .. 1/64
        float repeatPitch = 0.f;   // semitones per repeat
        bool  reverse = false;
    };

    static double gateStepBeats (int rate)
    {
        static const double v[] = { 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0, 1.0 / 12.0 };
        return v[std::clamp (rate, 0, 5)];
    }
    static double repeatBeats (int size)
    {
        static const double v[] = { 1.0, 0.5, 0.25, 0.125, 0.0625 };
        return v[std::clamp (size, 0, 4)];
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const size_t cap = (size_t) (sr * 4.0);           // 1/4 note at 15 BPM
        for (int c = 0; c < 2; ++c) { capture[c].assign (cap, 0.f); sliceA[c].assign (cap, 0.f); sliceB[c].assign (cap, 0.f); }
        fadeLen = std::max (16, (int) (0.0015 * sr));
        reset();
    }

    void reset()
    {
        gate = 1.f; freeBeat = 0.0; repeating = false; wasRepeatOn = false; repMix = 0.f;
        lastStep = -1; sliceWrite = 0; prevSliceLen = 0; sliceToggle = false; lastSlice = -1;
        currentStep.store (0);
    }

    std::atomic<int> currentStep { 0 };

    void process (float* const* io, int numCh, int n, const Settings& s, const Transport& tr)
    {
        numCh = std::min (numCh, 2);
        const double spb = tr.samplesPerBeat();
        const double beat0 = tr.playing ? tr.ppq : freeBeat;
        const float gateCoef = onePoleCoef (s.smoothMs, sr);
        const double stepBeats = gateStepBeats (s.rate);

        // ---- repeat engage / release --------------------------------------
        if (s.repeatOn && ! wasRepeatOn)
        {
            repeating = true; capturing = true; capPos = 0; slotPos = 0.0; repeatIndex = 0;
            capLen = std::clamp ((int) (repeatBeats (s.repeatSize) * spb), 32, (int) capture[0].size() - 1);
            rate = 1.0;
        }
        if (! s.repeatOn && wasRepeatOn) repeating = false;
        wasRepeatOn = s.repeatOn;
        const float repMixCoef = onePoleCoef (4.f, sr);
        const double rampRatio = std::exp2 (s.repeatPitch / 12.0);

        for (int i = 0; i < n; ++i)
        {
            const double beat = beat0 + (double) i / spb;
            const int stepIdx = (int) std::floor (beat / stepBeats);
            const int step = ((stepIdx % 16) + 16) % 16;

            float x[2] = { io[0][i], numCh > 1 ? io[1][i] : io[0][i] };

            // ---- reverse slices (play the previous slice backwards) --------
            if (s.reverse && ! repeating)
            {
                if (stepIdx != lastSlice)
                {
                    prevSliceLen = sliceWrite; sliceWrite = 0; sliceToggle = ! sliceToggle; lastSlice = stepIdx;
                }
                auto* w = sliceToggle ? sliceA : sliceB;
                auto* r = sliceToggle ? sliceB : sliceA;
                const int maxLen = (int) w[0].size();
                const int pos = sliceWrite;
                for (int c = 0; c < 2; ++c) if (pos < maxLen) w[c][(size_t) pos] = x[c];
                const int ri = prevSliceLen - 1 - pos;
                const float env = edgeFade (pos, prevSliceLen);
                for (int c = 0; c < 2; ++c) x[c] = ri >= 0 ? r[c][(size_t) ri] * env : 0.f;
                if (sliceWrite < maxLen - 1) ++sliceWrite;
            }
            else { lastSlice = -1; sliceWrite = 0; prevSliceLen = 0; }

            // ---- repeat / stutter -------------------------------------------
            repMix = (repeating ? 1.f : 0.f) + repMixCoef * (repMix - (repeating ? 1.f : 0.f));
            if (repeating || repMix > 1.0e-4f)
            {
                float y[2] = { x[0], x[1] };
                if (capturing)
                {
                    for (int c = 0; c < 2; ++c) capture[c][(size_t) capPos] = x[c];
                    if (++capPos >= capLen) { capturing = false; slotPos = 0.0; repeatIndex = 1; rate = rampRatio; }
                }
                else
                {
                    double rp = slotPos * rate;
                    rp = std::fmod (rp, (double) capLen);
                    if (s.reverse) rp = (double) capLen - 1.0 - rp;
                    const int i0 = (int) rp; const float f = (float) (rp - i0);
                    const int i1 = (i0 + 1) % capLen;
                    const float env = edgeFade ((int) slotPos, capLen);
                    for (int c = 0; c < 2; ++c)
                        y[c] = env * (capture[c][(size_t) i0] + f * (capture[c][(size_t) i1] - capture[c][(size_t) i0]));
                    slotPos += 1.0;
                    if (slotPos >= capLen)
                    {
                        slotPos = 0.0; ++repeatIndex;
                        rate = std::clamp (rate * rampRatio, 0.125, 8.0);
                    }
                }
                for (int c = 0; c < 2; ++c) x[c] += repMix * (y[c] - x[c]);
            }

            // ---- chop gate ----------------------------------------------------
            const float target = s.gateOn ? (s.steps[step] ? 1.f : 1.f - s.depth) : 1.f;
            gate = target + gateCoef * (gate - target);

            io[0][i] = x[0] * gate;
            if (numCh > 1) io[1][i] = x[1] * gate;
            lastStep = step;
        }

        currentStep.store (lastStep);
        if (! tr.playing) freeBeat += (double) n / spb;
        else              freeBeat = tr.ppq + (double) n / spb;
    }

private:
    inline float edgeFade (int pos, int len) const
    {
        if (len <= 2 * fadeLen) return 1.f;
        if (pos < fadeLen) return (float) pos / (float) fadeLen;
        if (pos > len - fadeLen) return std::max (0.f, (float) (len - pos) / (float) fadeLen);
        return 1.f;
    }

    double sr = 44100.0, freeBeat = 0.0;
    std::vector<float> capture[2], sliceA[2], sliceB[2];
    float gate = 1.f, repMix = 0.f;
    bool repeating = false, capturing = false, wasRepeatOn = false, sliceToggle = false;
    int capLen = 1, capPos = 0, repeatIndex = 0, lastStep = 0, fadeLen = 64;
    int sliceWrite = 0, prevSliceLen = 0, lastSlice = -1;
    double slotPos = 0.0, rate = 1.0;
};
} // namespace tsdsp
