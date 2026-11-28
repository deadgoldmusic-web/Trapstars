#pragma once
#include "DspCommon.h"
#include "PitchDetector.h"
#include "FormantShifter.h"

namespace tsdsp
{
//==============================================================================
/** PitchShifter — the "Bend" engine.

    Real-time TD-PSOLA:
      * a causal YIN tracker supplies the period P,
      * analysis epochs are placed one period apart and snapped to the local
        peak of a low-passed copy of the signal (pitch-synchronous marks),
      * synthesis grains are spawned every P / pitchRatio output samples,
        each one re-using the epoch nearest to (now - latency),
      * each grain is time-scaled by the formant ratio (FormantShifter), so
        PITCH and FORMANT are independent. LINK simply sets them equal.
    Three voices share one analysis: main, -1 octave, +1 octave.
    Unvoiced input (breaths, "s", "t") falls back to fixed 5 ms grains with no
    pitch change, which keeps consonants crisp.

    Latency: Low-Latency mode reports 5 ms (grains capped at 4 ms half-length),
    HQ mode reports 30 ms and uses full two-period grains. */
class PitchShifter
{
public:
    static constexpr int kMaxCh = 2;
    static constexpr int kMaxGrains = 24;

    void prepare (double sampleRate, bool highQuality, int sourceType)
    {
        sr = sampleRate; hq = highQuality;
        detector.prepare (sr, hq, sourceType);
        latency   = (int) std::round ((hq ? 0.030 : 0.005) * sr);
        maxHalf   = (float) ((hq ? 0.025 : 0.004) * sr);
        unvHop    = (float) (0.005 * sr);
        int n = 1; while (n < (int) (sr * 0.25)) n <<= 1;
        mask = n - 1;
        for (auto& h : hist) h.assign ((size_t) n, 0.f);
        monoLP.assign ((size_t) n, 0.f);
        lp.setCutoff (sr, 900.f);
        formant.prepare (sr);
        engage.prepare (sr, 30.f, 0.f);
        for (int v = 0; v < 3; ++v) level[v].prepare (sr, 20.f, v == 0 ? 1.f : 0.f);
        reset();
    }

    void reset()
    {
        for (auto& h : hist) std::fill (h.begin(), h.end(), 0.f);
        std::fill (monoLP.begin(), monoLP.end(), 0.f);
        detector.reset(); lp.reset();
        t = 0; numEpochs = 0; epochHead = 0; lastEpoch = -100000;
        for (auto& v : voices) { v.nextCentre = 0.0; for (auto& g : v.grains) g.active = false; }
    }

    int getLatencySamples() const { return latency; }
    const PitchDetector::Result& getDetection() const { return detector.get(); }

    /** Per-block controls (applied at grain spawn time, so changes are click-free). */
    struct Controls
    {
        float pitchRatio   = 1.f;   // main voice
        float formantRatio = 1.f;
        float octDownLevel = 0.f;   // 0..1
        float octUpLevel   = 0.f;
        bool  engaged      = false; // false -> crossfade to latency-aligned dry and idle
    };

    void process (float* const* io, int numCh, int numSamples, const Controls& c)
    {
        numCh = std::min (numCh, kMaxCh);
        const float fr = std::clamp (c.formantRatio, 0.25f, 4.f);
        const float ratios[3] = { std::clamp (c.pitchRatio, 0.125f, 8.f),
                                  std::clamp (c.pitchRatio * 0.5f, 0.0625f, 4.f),
                                  std::clamp (c.pitchRatio * 2.f, 0.25f, 16.f) };
        engage.setTarget (c.engaged ? 1.f : 0.f);
        level[0].setTarget (1.f);
        level[1].setTarget (c.octDownLevel);
        level[2].setTarget (c.octUpLevel);
        formant.setRatio (fr);

        const float* histPtrs[kMaxCh] = { hist[0].data(), hist[numCh > 1 ? 1 : 0].data() };

        for (int i = 0; i < numSamples; ++i, ++t)
        {
            // ---- analysis ---------------------------------------------------
            float mono = 0.f;
            for (int ch = 0; ch < numCh; ++ch) { hist[(size_t) ch][(size_t) (t & mask)] = io[ch][i]; mono += io[ch][i]; }
            mono /= (float) numCh;
            monoLP[(size_t) (t & mask)] = lp.process (mono);
            detector.push (mono);
            trackEpochs();

            const float e = engage.next();
            const float lv[3] = { level[0].next(), level[1].next(), level[2].next() };

            float wet[kMaxCh] = { 0.f, 0.f };
            if (e > 1.0e-4f || engage.target > 0.f)
            {
                for (int v = 0; v < 3; ++v)
                {
                    if (lv[v] < 1.0e-4f && level[v].target <= 0.f)
                    {
                        // idle voice: keep its clock aligned so it can start cleanly
                        voices[v].nextCentre = (double) t;
                        for (auto& g : voices[v].grains) g.active = false;
                        continue;
                    }
                    float vOut[kMaxCh] = { 0.f, 0.f };
                    runVoice (voices[v], ratios[v], fr, histPtrs, numCh, vOut);
                    for (int ch = 0; ch < numCh; ++ch) wet[ch] += lv[v] * vOut[ch];
                }
            }
            else
            {
                for (auto& v : voices) { v.nextCentre = (double) t; for (auto& g : v.grains) g.active = false; }
            }

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float dry = hist[(size_t) ch][(size_t) ((t - latency) & mask)];
                const float w = formant.processTilt (ch, wet[ch]);
                io[ch][i] = dry + e * (w - dry);
            }
        }
    }

private:
    struct Voice
    {
        double nextCentre = 0.0;
        FormantShifter::Grain grains[kMaxGrains];
    };

    //--------------------------------------------------------------------------
    float currentPeriod() const
    {
        const auto& r = detector.get();
        return r.voiced ? std::max (r.periodSamples, 16.f) : unvHop;
    }

    void addEpoch (long long pos, float period, bool voiced)
    {
        epochHead = (epochHead + 1) % kEpochs;
        epochs[epochHead] = { pos, period, voiced };
        numEpochs = std::min (numEpochs + 1, kEpochs);
        lastEpoch = pos;
    }

    void trackEpochs()
    {
        const auto& r = detector.get();
        const float P = currentPeriod();
        const long long lookahead = (long long) std::min (P * 0.25f, (float) (hq ? 0.004 : 0.001) * (float) sr);

        if (t - lastEpoch > (long long) (4.f * P) + lookahead)        // first epoch / after a gap
            lastEpoch = t - (long long) P - lookahead;

        const long long candidate = lastEpoch + (long long) std::round (P);
        if (! r.voiced)
        {
            if (t >= candidate) addEpoch (candidate, P, false);
            return;
        }
        if (t < candidate + lookahead) return;

        // snap to local peak of the low-passed signal: phase-coherent grains
        long long best = candidate; float bestV = -1.0e9f;
        for (long long p = candidate - lookahead; p <= candidate + lookahead; ++p)
        {
            const float v = monoLP[(size_t) (p & mask)];
            if (v > bestV) { bestV = v; best = p; }
        }
        // never move closer than half a period to the previous mark
        best = std::max (best, lastEpoch + (long long) (P * 0.5f));
        addEpoch (best, P, true);
    }

    void runVoice (Voice& v, float pitchRatio, float fr, const float* const* hp, int numCh, float* out)
    {
        const float P = currentPeriod();
        const bool voiced = detector.get().voiced;
        const float spacingNow = voiced ? P / pitchRatio : unvHop;
        const float halfOutEst = std::min (voiced ? P * std::clamp (1.f / pitchRatio, 1.f, 2.f) : unvHop, maxHalf) / fr;

        if (v.nextCentre < (double) t) v.nextCentre = (double) t + halfOutEst;     // resync after idle

        // spawn every grain whose window starts now
        int guard = 0;
        while ((double) t >= v.nextCentre - halfOutEst && guard++ < 4)
        {
            spawnGrain (v, pitchRatio, fr, P, voiced, spacingNow);
            v.nextCentre += std::max (spacingNow, 4.f);
        }

        for (auto& g : v.grains)
            if (g.active)
                FormantShifter::render (g, (double) t, hp, numCh, mask, out);
    }

    void spawnGrain (Voice& v, float pitchRatio, float fr, float P, bool voiced, float spacing)
    {
        const double centre = v.nextCentre;
        const double target = centre - (double) latency;

        // pick the analysis epoch nearest the target time
        long long pos = (long long) std::floor (std::min (target, (double) t));
        float period = P; bool epochVoiced = voiced;
        if (numEpochs > 0)
        {
            double bestDist = 1.0e18;
            for (int k = 0; k < numEpochs; ++k)
            {
                const auto& ep = epochs[(epochHead - k + kEpochs) % kEpochs];
                const double d = std::abs ((double) ep.pos - target);
                if (d < bestDist) { bestDist = d; pos = ep.pos; period = ep.period; epochVoiced = ep.voiced; }
                if ((double) ep.pos < target - 4.0 * P) break;
            }
        }

        float halfA = epochVoiced && voiced ? period * std::clamp (1.f / pitchRatio, 1.f, 2.f) : unvHop;
        halfA = std::min (halfA, maxHalf);

        // causality: never read input that has not arrived yet
        const double D = centre - (double) pos;
        if (fr > 1.0001f)      halfA = std::min (halfA, (float) (D * fr / (fr - 1.f)));
        else if (fr < 0.9999f) halfA = std::min (halfA, (float) (D * fr / (1.f - fr)));
        halfA = std::min (halfA, (float) (centre - (double) t + 1.0) * fr);   // window must start now or later
        // limit overlap so the grain pool never overflows
        halfA = std::min (halfA, 11.f * spacing * fr);
        if (halfA < 8.f) halfA = 8.f;

        for (auto& g : v.grains)
            if (! g.active)
            {
                FormantShifter::setup (g, (double) pos, centre, halfA, fr, spacing);
                return;
            }
    }

    struct Epoch { long long pos = 0; float period = 0.f; bool voiced = false; };
    static constexpr int kEpochs = 32;

    double sr = 44100.0;
    bool hq = false;
    int latency = 0, mask = 0;
    float maxHalf = 200.f, unvHop = 220.f;
    long long t = 0, lastEpoch = 0;
    std::vector<float> hist[kMaxCh];
    std::vector<float> monoLP;
    OnePoleLP lp;
    PitchDetector detector;
    FormantShifter formant;
    Epoch epochs[kEpochs];
    int numEpochs = 0, epochHead = 0;
    Voice voices[3];
    Smoother engage, level[3];
};
} // namespace tsdsp
