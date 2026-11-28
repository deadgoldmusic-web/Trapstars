#pragma once
#include "DspCommon.h"
#include <atomic>

namespace tsdsp
{
//==============================================================================
/** RoomMic — short "room mic" blend: early reflections + a tiny 4-line FDN. */
class RoomMic
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : er) d.prepare ((int) (0.05 * sr));
        static const float ms[4] = { 7.3f, 9.7f, 12.9f, 16.1f };
        for (int i = 0; i < 4; ++i) { lines[i].prepare ((int) (0.03 * sr)); len[i] = (int) (ms[i] * 0.001 * sr); damp[i].setCutoff (sr, 6000.f); }
        hp[0].set (Biquad::HighPass, sr, 180.f, 0.7f); hp[1] = hp[0];
        const float t60 = 0.45f;
        for (int i = 0; i < 4; ++i) g[i] = std::pow (10.f, -3.f * (float) len[i] / (t60 * (float) sr));
    }
    void reset() { for (auto& d : er) d.reset(); for (auto& l : lines) l.reset(); }

    /** returns room signal for this stereo frame; `distance` 0..1 pushes reflections later */
    inline void process (float l, float r, float distance, float& outL, float& outR)
    {
        const float x = hp[0].process (0.5f * (l + r));
        er[0].push (x); er[1].push (hp[1].process (0.5f * (l - r)) * 0.5f + x);
        const float stretch = 1.f + distance * 0.8f;
        static const float tapsL[6] = { 3.1f, 5.3f, 8.9f, 13.7f, 19.1f, 27.3f };
        static const float tapsR[6] = { 3.7f, 6.1f, 9.7f, 14.9f, 21.7f, 29.9f };
        float eL = 0.f, eR = 0.f;
        for (int i = 0; i < 6; ++i)
        {
            const float gain = 0.7f / (1.f + (float) i * 0.6f);
            eL += gain * er[0].tap ((int) (tapsL[i] * stretch * 0.001f * (float) sr));
            eR += gain * er[1].tap ((int) (tapsR[i] * stretch * 0.001f * (float) sr));
        }
        float o[4];
        for (int i = 0; i < 4; ++i) o[i] = damp[i].process (lines[i].tap (len[i]));
        // 4x4 Householder
        const float sum = 0.5f * (o[0] + o[1] + o[2] + o[3]);
        const float in[4] = { eL, eR, eL, eR };
        for (int i = 0; i < 4; ++i) lines[i].push (flushDenormal (in[i] * 0.3f + g[i] * (o[i] - sum)));
        outL = eL * 0.6f + (o[0] + o[2]) * 0.5f;
        outR = eR * 0.6f + (o[1] + o[3]) * 0.5f;
    }

private:
    double sr = 44100.0;
    DelayLine er[2], lines[4];
    OnePoleLP damp[4];
    Biquad hp[2];
    int len[4] {};
    float g[4] {};
};

//==============================================================================
/** CabIR — six original, procedurally generated speaker-cabinet impulse
    responses (no third-party captures), three mic voicings, a continuous
    mic-distance model (proximity bass, HF loss, floor-bounce comb) and a
    ROOM mic blend. Convolution is zero-latency (uniform partitioned). */
class CabIR
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        sr = spec.sampleRate;
        conv.prepare (spec);
        room.prepare (sr);
        bounce.prepare ((int) (0.01 * sr)); bounce2.prepare ((int) (0.01 * sr));
        mix.prepare (sr, 15.f, 1.f); roomGain.prepare (sr, 30.f, 0.f);
        loadedCab = loadedMic = -1;
        loadNow (wantCab.load(), wantMic.load());
        lastDist = -1.f;
    }
    void reset() { conv.reset(); room.reset(); bounce.reset(); bounce2.reset(); }

    /** Audio thread: request an IR; the message thread picks it up via updateIR(). */
    void request (int cab, int mic) { wantCab.store (cab); wantMic.store (mic); }
    bool needsUpdate() const        { return wantCab.load() != loadedCab || wantMic.load() != loadedMic; }
    /** Message thread only. */
    void updateIR()                 { if (needsUpdate()) loadNow (wantCab.load(), wantMic.load()); }

    struct Settings { bool on = true; int cab = 1, mic = 0; float distance = 0.2f, room = 0.1f; };

    void process (juce::dsp::AudioBlock<float>& block, const Settings& s)
    {
        request (s.cab, s.mic);
        const int numCh = (int) std::min<size_t> (2, block.getNumChannels());
        const int n = (int) block.getNumSamples();
        mix.setTarget (s.on ? 1.f : 0.f);
        roomGain.setTarget (s.on ? s.room * 0.9f : 0.f);
        if (! s.on && ! mix.isSmoothing() && mix.current < 1.0e-4f) { mix.snap (0.f); return; }

        if (std::abs (s.distance - lastDist) > 0.002f)
        {
            lastDist = s.distance;
            const float prox = 5.f * (1.f - s.distance) * (1.f - s.distance) - 1.f;
            for (int c = 0; c < 2; ++c)
            {
                proxShelf[c].set (Biquad::LowShelf, sr, 180.f, 0.7f, prox);
                hfShelf[c].set (Biquad::HighShelf, sr, 5000.f, 0.7f, -9.f * s.distance);
            }
            bounceDelay = std::max (1, (int) ((1.0 + 2.0 * s.distance) * 0.001 * sr));
        }

        // dry copy for in-phase bypass blend (convolution is zero latency)
        float* dryPtr[2]; float dryStore[2][64];
        jassert (n <= 64);
        for (int c = 0; c < numCh; ++c) { std::copy_n (block.getChannelPointer ((size_t) c), n, dryStore[c]); dryPtr[c] = dryStore[c]; }

        juce::dsp::ProcessContextReplacing<float> ctx (block);
        conv.process (ctx);

        const float bounceAmt = 0.28f * s.distance;
        for (int i = 0; i < n; ++i)
        {
            const float m = mix.next(), rg = roomGain.next();
            float l = block.getSample (0, i);
            float r = numCh > 1 ? block.getSample (1, i) : l;
            l = hfShelf[0].process (proxShelf[0].process (l));
            r = hfShelf[1].process (proxShelf[1].process (r));
            bounce.push (l); bounce2.push (r);
            l += bounceAmt * bounce.tap (bounceDelay);
            r += bounceAmt * bounce2.tap (bounceDelay);
            float rl = 0.f, rr = 0.f;
            room.process (l, r, s.distance, rl, rr);
            l += rg * rl; r += rg * rr;

            const float dl = dryPtr[0][i], dr = numCh > 1 ? dryPtr[1][i] : dl;
            block.setSample (0, i, dl + m * (l - dl));
            if (numCh > 1) block.setSample (1, i, dr + m * (r - dr));
        }
    }

    /** Builds the IR for one cab + mic. Public so the test tool can render them. */
    static juce::AudioBuffer<float> generate (int cab, int mic, double sampleRate)
    {
        const int len = (int) std::round (0.028 * sampleRate);
        std::vector<double> x ((size_t) len, 0.0);
        x[0] = 1.0;

        // box resonance: short decaying noise burst adds cabinet "wood"
        Noise nz; nz.s = 0x1234567u + (uint32_t) cab * 7919u;
        const double boxMs = cab <= 2 ? 2.5 + cab : 1.2;
        for (int i = 1; i < len; ++i)
            x[(size_t) i] += 0.08 * nz.next() * std::exp (-(double) i / (boxMs * 0.001 * sampleRate));

        // early reflections from back panel / baffle edges
        const double refl[3][2] = { { 0.6, 0.25 }, { 1.1, -0.15 }, { 1.9, 0.08 } };
        for (auto& rf : refl)
        {
            const int d = (int) (rf[0] * (cab >= 3 ? 0.5 : 1.0) * 0.001 * sampleRate);
            if (d < len) x[(size_t) d] += rf[1];
        }

        struct F { Biquad::Kind k; float f, q, g; };
        std::vector<F> chain;
        switch (cab)
        {
            case 0: chain = { { Biquad::HighPass, 85, 0.9f, 0 }, { Biquad::Peak, 110, 1.2f, 3 }, { Biquad::Peak, 2500, 1.f, 3 },
                              { Biquad::Peak, 4200, 2.f, -4 }, { Biquad::LowPass, 5500, 0.8f, 0 }, { Biquad::LowPass, 7000, 0.7f, 0 } }; break;
            case 1: chain = { { Biquad::HighPass, 75, 0.9f, 0 }, { Biquad::Peak, 100, 1.1f, 4 }, { Biquad::Peak, 1800, 0.9f, 2 },
                              { Biquad::Peak, 3500, 2.f, -3 }, { Biquad::LowPass, 5000, 0.85f, 0 }, { Biquad::LowPass, 6500, 0.7f, 0 } }; break;
            case 2: chain = { { Biquad::HighPass, 65, 1.0f, 0 }, { Biquad::Peak, 90, 1.2f, 5 }, { Biquad::Peak, 250, 0.8f, 1.5f },
                              { Biquad::Peak, 1200, 1.4f, -2 }, { Biquad::Peak, 2800, 1.1f, 2.5f }, { Biquad::LowPass, 4600, 1.0f, 0 },
                              { Biquad::LowPass, 6000, 0.7f, 0 } }; break;
            case 3: chain = { { Biquad::HighPass, 220, 1.2f, 0 }, { Biquad::Peak, 900, 1.f, 5 }, { Biquad::Peak, 2600, 1.4f, 3 },
                              { Biquad::LowPass, 4200, 1.3f, 0 }, { Biquad::LowPass, 5000, 0.7f, 0 } }; break;
            case 4: chain = { { Biquad::HighPass, 500, 1.5f, 0 }, { Biquad::Peak, 700, 1.5f, 6 }, { Biquad::Peak, 1500, 2.f, -5 },
                              { Biquad::Peak, 3500, 1.2f, 4 }, { Biquad::LowPass, 9000, 0.8f, 0 } }; break;
            default: chain = { { Biquad::HighPass, 600, 2.f, 0 }, { Biquad::Peak, 1600, 1.2f, 9 }, { Biquad::Peak, 3000, 1.5f, 5 },
                               { Biquad::LowPass, 4500, 1.6f, 0 }, { Biquad::LowPass, 5500, 0.7f, 0 } }; break;
        }
        switch (mic)
        {
            case 0:  chain.push_back ({ Biquad::Peak, 4500, 1.2f, 3 });     chain.push_back ({ Biquad::LowPass, 11000, 0.7f, 0 }); break; // dynamic
            case 1:  chain.push_back ({ Biquad::HighShelf, 4000, 0.7f, -6 }); chain.push_back ({ Biquad::LowShelf, 150, 0.7f, 2 });
                     chain.push_back ({ Biquad::LowPass, 9000, 0.7f, 0 }); break;                                                  // ribbon
            default: chain.push_back ({ Biquad::HighShelf, 8000, 0.7f, 2 });  chain.push_back ({ Biquad::LowPass, 18000, 0.7f, 0 }); break; // condenser
        }

        juce::AudioBuffer<float> ir (1, len);
        std::vector<double> y = x;
        for (auto& f : chain)
        {
            Biquad b; b.set (f.k, sampleRate, f.f, f.q, f.g);
            for (int i = 0; i < len; ++i) y[(size_t) i] = b.process ((float) y[(size_t) i]);
        }
        // fade the tail so the IR ends cleanly
        const int fade = len / 4;
        for (int i = 0; i < len; ++i)
        {
            const double w = i < len - fade ? 1.0 : 0.5 + 0.5 * std::cos (juce::MathConstants<double>::pi * (i - (len - fade)) / fade);
            ir.setSample (0, i, (float) (y[(size_t) i] * w));
        }
        return ir;
    }

private:
    void loadNow (int cab, int mic)
    {
        conv.loadImpulseResponse (generate (cab, mic, sr), sr,
                                  juce::dsp::Convolution::Stereo::no,
                                  juce::dsp::Convolution::Trim::no,
                                  juce::dsp::Convolution::Normalise::yes);
        loadedCab = cab; loadedMic = mic;
    }

    double sr = 44100.0;
    juce::dsp::Convolution conv;   // default ctor = zero latency
    RoomMic room;
    DelayLine bounce, bounce2;
    Biquad proxShelf[2], hfShelf[2];
    Smoother mix, roomGain;
    std::atomic<int> wantCab { 1 }, wantMic { 0 };
    int loadedCab = -1, loadedMic = -1, bounceDelay = 48;
    float lastDist = -1.f;
};
} // namespace tsdsp
