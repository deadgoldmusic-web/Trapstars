#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** InputGate — trim + downward expander gate (hysteresis, click-free). */
class InputGate
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate; env.prepare (sr, 1.f, 60.f);
        gain.prepare (sr, 5.f, 1.f); trim.prepare (sr, 20.f, 1.f); open = true;
    }
    void process (float* const* io, int numCh, int n, float trimDb, float threshDb)
    {
        trim.setTarget (dbToGain (trimDb));
        const bool enabled = threshDb > -79.5f;
        const float thOpen = dbToGain (threshDb), thClose = dbToGain (threshDb - 6.f);
        for (int i = 0; i < n; ++i)
        {
            const float t = trim.next();
            float peak = 0.f;
            for (int c = 0; c < numCh; ++c) { io[c][i] *= t; peak = std::max (peak, std::abs (io[c][i])); }
            const float e = env.process (peak);
            if (enabled) { if (open && e < thClose) open = false; else if (! open && e > thOpen) open = true; }
            else open = true;
            gain.setTime (open ? 1.f : 80.f);
            gain.setTarget (open ? 1.f : 0.f);
            const float g = gain.next();
            for (int c = 0; c < numCh; ++c) io[c][i] *= g;
        }
    }
private:
    double sr = 44100.0; EnvFollower env; Smoother gain, trim; bool open = true;
};

//==============================================================================
/** WidthLimiter — M/S width 0–200 % with mono-safe low end (side signal
    below the crossover is removed with a Linkwitz-Riley split, so bass and
    808-range content stay mono), output gain, soft clip and a fast
    zero-latency peak limiter. */
class WidthLimiter
{
public:
    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        juce::dsp::ProcessSpec spec { sr, (juce::uint32) maxBlock, 1 };
        sideLow.prepare (spec); sideLow.setType (juce::dsp::LinkwitzRileyFilterType::lowpass);
        width.prepare (sr, 30.f, 1.f); out.prepare (sr, 20.f, 1.f);
        grEnv = 1.f; lastFreq = -1.f;
        relCoef = onePoleCoef (120.f, sr);
    }
    void reset() { sideLow.reset(); grEnv = 1.f; }

    struct Settings { float width = 1.f; float monoHz = 150.f; bool monoBass = true; float outDb = 0.f; bool limiter = true; float ceilingDb = -0.3f; };

    void processWidth (float* l, float* r, int n, const Settings& s)
    {
        if (s.monoHz != lastFreq) { sideLow.setCutoffFrequency (s.monoHz); lastFreq = s.monoHz; }
        width.setTarget (s.width);
        for (int i = 0; i < n; ++i)
        {
            const float w = width.next();
            const float m = 0.5f * (l[i] + r[i]);
            float side = 0.5f * (l[i] - r[i]);
            const float low = sideLow.processSample (0, side);
            side = (side - low) * w;                 // highs scaled, lows removed -> mono below crossover
            l[i] = m + side; r[i] = m - side;
        }
    }

    void processOutput (float* l, float* r, int n, const Settings& s, float& peakOut, float& grDb)
    {
        out.setTarget (dbToGain (s.outDb));
        const float ceiling = dbToGain (s.ceilingDb);
        float minG = 1.f;
        for (int i = 0; i < n; ++i)
        {
            const float g = out.next();
            float a = l[i] * g, b = r[i] * g;
            if (s.limiter)
            {
                // instant attack / smooth release peak limiter, then a soft knee clip above the ceiling
                const float pk = std::max (std::abs (a), std::abs (b));
                const float need = pk > ceiling ? ceiling / pk : 1.f;
                grEnv = need < grEnv ? need : need + relCoef * (grEnv - need);
                a *= grEnv; b *= grEnv;
                a = softClip (a, ceiling); b = softClip (b, ceiling);
                minG = std::min (minG, grEnv);
            }
            l[i] = a; r[i] = b;
            peakOut = std::max (peakOut, std::max (std::abs (a), std::abs (b)));
        }
        grDb = gainToDb (minG);
    }

private:
    static inline float softClip (float x, float c)
    {
        const float knee = 0.9f * c;
        const float ax = std::abs (x);
        if (ax <= knee) return x;
        const float over = (ax - knee) / (c - knee + 1.0e-9f);
        const float y = knee + (c - knee) * std::tanh (over);
        return x < 0 ? -y : y;
    }

    double sr = 44100.0;
    juce::dsp::LinkwitzRileyFilter<float> sideLow;
    Smoother width, out;
    float grEnv = 1.f, relCoef = 0.f, lastFreq = -1.f;
};
} // namespace tsdsp
