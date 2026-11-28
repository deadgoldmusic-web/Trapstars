#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>
#include <vector>
#include <algorithm>

//==============================================================================
// Small, allocation-free building blocks shared by every TRAP STARS DSP module.
//==============================================================================
namespace tsdsp
{
constexpr float kPi    = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float dbToGain (float db)          { return std::pow (10.f, db * 0.05f); }
inline float gainToDb (float g)           { return 20.f * std::log10 (std::max (g, 1.0e-9f)); }
inline float semisToRatio (float st)      { return std::exp2 (st / 12.f); }
inline float ratioToSemis (float r)       { return 12.f * std::log2 (std::max (r, 1.0e-6f)); }
inline float freqToMidi (float hz)        { return 69.f + 12.f * std::log2 (std::max (hz, 1.f) / 440.f); }
inline float midiToFreq (float note)      { return 440.f * std::exp2 ((note - 69.f) / 12.f); }
inline float clamp01 (float x)            { return std::clamp (x, 0.f, 1.f); }

/** One-pole coefficient for a given time constant (ms). */
inline float onePoleCoef (float ms, double sr)
{
    if (ms <= 0.f) return 0.f;
    return (float) std::exp (-1.0 / (0.001 * ms * sr));
}

/** Kills denormals in feedback paths on platforms without FTZ. */
inline float flushDenormal (float x) { return std::abs (x) < 1.0e-15f ? 0.f : x; }

//------------------------------------------------------------------------------
/** Exponential (one-pole) smoother: cheap, click-free, sample-rate aware. */
struct Smoother
{
    void prepare (double sampleRate, float timeMs, float initial)
    {
        sr = sampleRate; setTime (timeMs); current = target = initial;
    }
    void setTime (float timeMs)       { coef = onePoleCoef (timeMs, sr); }
    void setTarget (float t)          { target = t; }
    void snap (float v)               { current = target = v; }
    float next()                      { current = target + coef * (current - target); return current; }
    /** Advance n samples at once (block-rate smoothing). */
    float skip (int n)                { current = target + std::pow (coef, (float) n) * (current - target); return current; }
    bool isSmoothing() const          { return std::abs (current - target) > 1.0e-5f; }

    double sr = 44100.0;
    float coef = 0.f, current = 0.f, target = 0.f;
};

//------------------------------------------------------------------------------
/** TDF-II biquad with RBJ cookbook designs. Coefficients are recomputed only
    when asked, never per-sample. */
struct Biquad
{
    enum Kind { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf, AllPass };

    void set (Kind k, double sr, float freq, float q, float gainDb = 0.f)
    {
        freq = std::clamp (freq, 10.f, (float) (sr * 0.49));
        const double w0 = 2.0 * juce::MathConstants<double>::pi * freq / sr;
        const double cw = std::cos (w0), sw = std::sin (w0);
        const double alpha = sw / (2.0 * std::max (q, 0.05f));
        const double A = std::pow (10.0, gainDb / 40.0);
        double b0 = 1, b1 = 0, b2 = 0, a0 = 1, a1 = 0, a2 = 0;

        switch (k)
        {
            case LowPass:  b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = b0; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case HighPass: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = b0; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case BandPass: b0 = alpha; b1 = 0; b2 = -alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case AllPass:  b0 = 1 - alpha; b1 = -2 * cw; b2 = 1 + alpha; a0 = 1 + alpha; a1 = -2 * cw; a2 = 1 - alpha; break;
            case Peak:     b0 = 1 + alpha * A; b1 = -2 * cw; b2 = 1 - alpha * A;
                           a0 = 1 + alpha / A; a1 = -2 * cw; a2 = 1 - alpha / A; break;
            case LowShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) - (A - 1) * cw + s); b1 = 2 * A * ((A - 1) - (A + 1) * cw);
                b2 = A * ((A + 1) - (A - 1) * cw - s); a0 = (A + 1) + (A - 1) * cw + s;
                a1 = -2 * ((A - 1) + (A + 1) * cw);    a2 = (A + 1) + (A - 1) * cw - s; break;
            }
            case HighShelf:
            {
                const double s = 2 * std::sqrt (A) * alpha;
                b0 = A * ((A + 1) + (A - 1) * cw + s); b1 = -2 * A * ((A - 1) + (A + 1) * cw);
                b2 = A * ((A + 1) + (A - 1) * cw - s); a0 = (A + 1) - (A - 1) * cw + s;
                a1 = 2 * ((A - 1) - (A + 1) * cw);     a2 = (A + 1) - (A - 1) * cw - s; break;
            }
        }
        c0 = (float) (b0 / a0); c1 = (float) (b1 / a0); c2 = (float) (b2 / a0);
        d1 = (float) (a1 / a0); d2 = (float) (a2 / a0);
    }

    inline float process (float x)
    {
        const float y = c0 * x + z1;
        z1 = c1 * x - d1 * y + z2;
        z2 = c2 * x - d2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0.f; }

    float c0 = 1, c1 = 0, c2 = 0, d1 = 0, d2 = 0, z1 = 0, z2 = 0;
};

//------------------------------------------------------------------------------
struct OnePoleLP
{
    void setCutoff (double sr, float hz) { a = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * std::clamp (hz, 5.f, (float) sr * 0.49f) / sr); }
    inline float process (float x)       { z = x + a * (z - x); return z; }
    void reset()                         { z = 0.f; }
    float a = 0.f, z = 0.f;
};

struct DCBlocker
{
    void prepare (double sr)       { R = (float) std::exp (-2.0 * juce::MathConstants<double>::pi * 10.0 / sr); }
    inline float process (float x) { const float y = x - x1 + R * y1; x1 = x; y1 = flushDenormal (y); return y1; }
    void reset()                   { x1 = y1 = 0.f; }
    float R = 0.995f, x1 = 0.f, y1 = 0.f;
};

//------------------------------------------------------------------------------
/** Power-of-two ring buffer delay line with linear / Hermite reads. */
struct DelayLine
{
    void prepare (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void reset()                    { std::fill (buf.begin(), buf.end(), 0.f); }
    inline void push (float x)      { buf[(size_t) w] = x; w = (w + 1) & mask; }
    /** delay of 1 == the sample pushed most recently */
    inline float tap (int d) const  { return buf[(size_t) ((w - d) & mask)]; }
    inline float readLinear (float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        const float a = tap (i), b = tap (i + 1);
        return a + f * (b - a);
    }
    inline float readHermite (float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    int size() const { return mask + 1; }

    std::vector<float> buf; int mask = 0, w = 0;
};

/** Hermite read of a buffer at an absolute fractional index (ring indexing). */
inline float hermiteAt (const float* b, int mask, double pos)
{
    const auto i = (long long) std::floor (pos);
    const float f = (float) (pos - (double) i);
    const float xm1 = b[(i - 1) & mask], x0 = b[i & mask], x1 = b[(i + 1) & mask], x2 = b[(i + 2) & mask];
    const float c1 = 0.5f * (x1 - xm1);
    const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
    const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

//------------------------------------------------------------------------------
/** Peak / RMS-ish envelope follower with separate attack & release. */
struct EnvFollower
{
    void prepare (double sr, float attMs, float relMs) { att = onePoleCoef (attMs, sr); rel = onePoleCoef (relMs, sr); env = 0.f; }
    inline float process (float x)
    {
        const float a = std::abs (x);
        env = a > env ? a + att * (env - a) : a + rel * (env - a);
        return env = flushDenormal (env);
    }
    float att = 0.f, rel = 0.f, env = 0.f;
};

//------------------------------------------------------------------------------
/** Musical timing helpers fed from the host play-head. */
struct Transport
{
    double bpm = 120.0;
    double ppq = 0.0;          // position at block start, quarter notes
    bool   playing = false;
    int    beatsPerBar = 4;
    double sampleRate = 44100.0;

    double samplesPerBeat() const { return sampleRate * 60.0 / std::max (bpm, 20.0); }
};

/** Cheap, sample-rate independent xorshift noise. */
struct Noise
{
    inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.0f / 2147483648.0f); }
    uint32_t s = 0x9E3779B9u;
};

/** Raised-cosine window lookup (0..1 -> Hann over [-1,1]). */
struct HannTable
{
    HannTable()
    {
        for (int i = 0; i <= N; ++i)
            t[(size_t) i] = 0.5f + 0.5f * std::cos (kPi * (float) i / (float) N);
    }
    /** x in [-1, 1] -> window value, 1 at centre. */
    inline float operator() (float x) const
    {
        const float p = std::min (std::abs (x), 1.f) * (float) N;
        const int i = std::min ((int) p, N - 1);
        const float f = p - (float) i;
        return t[(size_t) i] + f * (t[(size_t) i + 1] - t[(size_t) i]);
    }
    static constexpr int N = 1024;
    std::array<float, N + 1> t {};
};

inline const HannTable& hann() { static const HannTable h; return h; }
} // namespace tsdsp
