#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** Tiny two-tap granular shifter used inside the Shimmer feedback loop. */
class ShimmerShifter
{
public:
    void prepare (double sr) { win = (float) (0.06 * sr); buf.prepare ((int) win * 2 + 8); phase = 0.f; }
    void reset() { buf.reset(); phase = 0.f; }
    inline float process (float x, float ratio)
    {
        buf.push (x);
        phase += (1.f - ratio) / win;
        phase -= std::floor (phase);
        float p2 = phase + 0.5f; p2 -= std::floor (p2);
        const float a = buf.readLinear (1.f + phase * win), b = buf.readLinear (1.f + p2 * win);
        const float wa = std::sin (kPi * phase), wb = std::sin (kPi * p2);
        return a * wa + b * wb;
    }
private:
    DelayLine buf; float win = 2000.f, phase = 0.f;
};

/** Dispersive spring tank (guitar-amp style "boing"). */
class SpringTank
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { line[c].prepare ((int) (0.08 * sr)); lp[c].setCutoff (sr, 4200.f); hp[c].set (Biquad::HighPass, sr, 220.f, 0.7f); }
        reset();
    }
    void reset() { for (int c = 0; c < 2; ++c) { line[c].reset(); for (auto& a : ap[c]) a = {}; fb[c] = 0.f; } }

    inline void process (float inL, float inR, float sizeScale, float t60, bool freeze, float& outL, float& outR)
    {
        const float in[2] = { inL, inR };
        float out[2];
        for (int c = 0; c < 2; ++c)
        {
            const float lenMs = (c == 0 ? 31.f : 37.f) * (0.6f + 0.4f * sizeScale);
            const float len = lenMs * 0.001f * (float) sr;
            const float g = freeze ? 0.999f : std::pow (10.f, -3.f * len / (t60 * (float) sr));
            float y = line[c].readLinear (len);
            // dispersion: chain of first-order allpasses -> descending chirp
            for (auto& a : ap[c])
            {
                const float o = -0.62f * y + a.x1 + 0.62f * a.y1;
                a.x1 = y; a.y1 = flushDenormal (o); y = o;
            }
            y = lp[c].process (y);
            out[c] = y;
            fb[c] = y;
            const float cross = fb[1 - c] * 0.15f;
            line[c].push (flushDenormal (hp[c].process (freeze ? 0.f : in[c]) + g * (y * 0.85f + cross)));
        }
        outL = out[0]; outR = out[1];
    }
private:
    struct AP { float x1 = 0.f, y1 = 0.f; };
    double sr = 44100.0;
    DelayLine line[2];
    AP ap[2][12];
    OnePoleLP lp[2];
    Biquad hp[2];
    float fb[2] {};
};

/** Plays the last W seconds backwards with two 50%-overlapped Hann readers. */
class Reverser
{
public:
    void prepare (double sampleRate) { sr = sampleRate; for (auto& b : buf) b.prepare ((int) (2.2 * sr)); reset(); }
    void reset() { for (auto& b : buf) b.reset(); pos = 0.f; }
    inline void process (float& l, float& r, float windowSec)
    {
        buf[0].push (l); buf[1].push (r);
        const float W = std::max (0.05f, windowSec) * (float) sr;
        pos += 1.f; if (pos >= W) pos -= W;
        float p2 = pos + 0.5f * W; if (p2 >= W) p2 -= W;
        // a reader that started `pos` samples ago is now reading 2*pos samples back
        const float d1 = 1.f + 2.f * pos, d2 = 1.f + 2.f * p2;
        const float w1 = std::sin (kPi * pos / W), w2 = std::sin (kPi * p2 / W);
        const float g1 = w1 * w1, g2 = w2 * w2;
        l = buf[0].readLinear (d1) * g1 + buf[0].readLinear (d2) * g2;
        r = buf[1].readLinear (d1) * g1 + buf[1].readLinear (d2) * g2;
    }
private:
    double sr = 44100.0; DelayLine buf[2]; float pos = 0.f;
};

//==============================================================================
/** ReverbEngine — modulated 8-line FDN (Hall / Plate / Shimmer / Reverse /
    Infinite) plus a dispersive spring tank (Spring). Returns WET only; the
    chain applies DRY/WET levels and ducking. FREEZE holds the tail as a pad. */
class ReverbEngine
{
public:
    struct Settings
    {
        int algo = 0; float size = 0.6f, decay = 3.f, preDelayMs = 20.f, damp = 0.4f;
        float modDepth = 0.3f, modRate = 0.6f, lowCut = 150.f; bool freeze = false;
    };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        pre[0].prepare ((int) (2.0 * sr)); pre[1].prepare ((int) (2.0 * sr));
        for (int i = 0; i < 8; ++i)
        {
            lines[i].prepare ((int) (0.080 * 2.0 * sr + 0.01 * sr));
            lenSmooth[i].prepare (sr, 250.f, 1000.f);
            lfoPhase[i] = (float) i / 8.f;
        }
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < 4; ++k) diff[c][k].prepare ((int) (0.02 * sr));
            lowCut[c].set (Biquad::HighPass, sr, 150.f, 0.7f);
        }
        shimmer.prepare (sr); spring.prepare (sr); reverser.prepare (sr);
        inGain.prepare (sr, 60.f, 1.f);
        preDelay.prepare (sr, 80.f, 0.f);
        lastLowCut = -1.f;
        reset();
    }

    void reset()
    {
        for (auto& p : pre) p.reset();
        for (auto& l : lines) l.reset();
        for (auto& c : diff) for (auto& d : c) d.reset();
        for (auto& d : damp) d.reset();
        shimmer.reset(); spring.reset(); reverser.reset();
        shimFb = 0.f;
    }

    /** in: dry stereo, out: wet stereo (separate buffers allowed to alias). */
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const Settings& s)
    {
        if (s.lowCut != lastLowCut) { for (auto& b : lowCut) b.set (Biquad::HighPass, sr, s.lowCut, 0.7f); lastLowCut = s.lowCut; }

        const bool infinite = s.algo == 5;
        const bool frozen = s.freeze || (infinite && s.freeze);
        const float t60 = infinite ? (s.freeze ? 1.0e6f : 60.f) : std::clamp (s.decay, 0.2f, 30.f);
        inGain.setTarget (frozen ? 0.f : 1.f);
        preDelay.setTarget (std::clamp (s.preDelayMs, 0.f, 1900.f) * 0.001f * (float) sr);

        static const float hallMs[8]  = { 31.7f, 37.3f, 41.9f, 47.3f, 53.1f, 59.9f, 67.7f, 73.1f };
        static const float plateMs[8] = { 11.3f, 13.7f, 17.9f, 19.3f, 23.1f, 26.3f, 29.9f, 33.7f };
        const float* base = (s.algo == 1 || s.algo == 2) ? plateMs : hallMs;
        const float sizeScale = 0.35f + 1.65f * clamp01 (s.size);

        // per-line targets, gains and damping (block rate)
        float g[8];
        const float dampHz = frozen ? 19000.f : 1500.f + 18500.f * (1.f - s.damp) * (1.f - s.damp);
        for (int i = 0; i < 8; ++i)
        {
            lenSmooth[i].setTarget (base[i] * sizeScale * 0.001f * (float) sr);
            const float L = lenSmooth[i].current;
            g[i] = frozen ? 1.f : std::pow (10.f, -3.f * L / (t60 * (float) sr));
            damp[i].setCutoff (sr, (s.algo == 1 ? 1.3f : 1.f) * dampHz);
        }
        const float modSamples = s.modDepth * (s.algo == 1 ? 0.0008f : 0.0025f) * (float) sr;
        const float lfoInc = s.modRate / (float) sr;
        static const float diffMs[2][4] = { { 4.7f, 3.6f, 12.7f, 9.3f }, { 5.3f, 3.1f, 11.9f, 8.6f } };
        const float diffG = s.algo == 1 ? 0.72f : 0.62f;
        const float shimAmt = s.algo == 3 ? 0.45f : 0.f;

        for (int i = 0; i < n; ++i)
        {
            const float ig = inGain.next();
            const float pd = preDelay.next();
            pre[0].push (inL[i]); pre[1].push (inR[i]);
            float x[2] = { lowCut[0].process (pre[0].readLinear (pd + 1.f)) * ig,
                           lowCut[1].process (pre[1].readLinear (pd + 1.f)) * ig };

            float wl = 0.f, wr = 0.f;

            if (s.algo == 2) // ---- Spring -----------------------------------
            {
                spring.process (x[0], x[1], sizeScale, t60, frozen, wl, wr);
                x[0] *= 0.25f; x[1] *= 0.25f;   // a little FDN for density
            }

            // ---- input diffusion (Schroeder allpasses) ---------------------
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < 4; ++k)
                {
                    auto& d = diff[c][k];
                    const int len = std::max (1, (int) (diffMs[c][k] * 0.001f * (float) sr * (0.6f + 0.4f * sizeScale)));
                    const float v = d.tap (len);
                    const float w = x[c] + diffG * v;
                    d.push (flushDenormal (w));
                    x[c] = v - diffG * w;
                }

            // ---- FDN -----------------------------------------------------------
            float o[8];
            for (int k = 0; k < 8; ++k)
            {
                const float L = lenSmooth[k].next();
                lfoPhase[k] += lfoInc * (1.f + 0.07f * (float) k);
                if (lfoPhase[k] >= 1.f) lfoPhase[k] -= 1.f;
                const float mod = modSamples * std::sin (kTwoPi * lfoPhase[k]);
                o[k] = damp[k].process (lines[k].readLinear (std::max (2.f, L + mod)));
            }
            const float fdnL = (o[0] - o[2] + o[4] - o[6]) * 0.5f;
            const float fdnR = (o[1] - o[3] + o[5] - o[7]) * 0.5f;

            float shim = 0.f;
            if (shimAmt > 0.f) shim = shimmer.process (0.5f * (fdnL + fdnR), 2.f) * shimAmt;

            hadamard8 (o);
            for (int k = 0; k < 8; ++k)
            {
                float v = g[k] * o[k] + 0.5f * (k & 1 ? x[1] : x[0]) + (k < 2 ? shim : 0.f);
                if (frozen || infinite || shimAmt > 0.f) v = v / (1.f + 0.02f * std::abs (v));   // soft safety in infinite loops
                lines[k].push (flushDenormal (v));
            }

            wl += fdnL; wr += fdnR;
            if (s.algo == 4) reverser.process (wl, wr, 0.25f + 0.85f * s.size);
            outL[i] = wl; outR[i] = wr;
        }
    }

private:
    static inline void hadamard8 (float* v)
    {
        for (int h = 1; h < 8; h <<= 1)
            for (int i = 0; i < 8; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = v[j], b = v[j + h];
                    v[j] = a + b; v[j + h] = a - b;
                }
        for (int i = 0; i < 8; ++i) v[i] *= 0.35355339f;
    }

    double sr = 44100.0;
    DelayLine pre[2], lines[8], diff[2][4];
    OnePoleLP damp[8];
    Biquad lowCut[2];
    Smoother lenSmooth[8], inGain, preDelay;
    float lfoPhase[8] {};
    float shimFb = 0.f, lastLowCut = -1.f;
    ShimmerShifter shimmer;
    SpringTank spring;
    Reverser reverser;
};
} // namespace tsdsp
