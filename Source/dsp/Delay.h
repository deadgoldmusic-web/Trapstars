#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** Delay — tempo-synced stereo / ping-pong delay with HP/LP in the feedback
    path and smoothed (tape-style) time changes. Returns WET only. */
class Delay
{
public:
    struct Settings { int sync = 6; float timeMs = 375.f, feedback = 0.35f, hp = 200.f, lp = 8000.f; bool pingPong = true; };

    /** note length in beats for each sync choice (index 0 = free/ms) */
    static double syncBeats (int idx)
    {
        static const double v[] = { 0.0, 0.125, 1.0 / 6.0, 0.25, 0.375, 1.0 / 3.0, 0.5, 0.75, 2.0 / 3.0, 1.0, 1.5, 2.0 };
        return v[std::clamp (idx, 0, 11)];
    }

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& l : line) l.prepare ((int) (4.1 * sr));
        time.prepare (sr, 120.f, (float) (0.375 * sr));
        lastHp = lastLp = -1.f;
        reset();
    }
    void reset() { for (auto& l : line) l.reset(); for (auto& b : hpF) b.reset(); for (auto& b : lpF) b.reset(); fb[0] = fb[1] = 0.f; }

    void process (const float* inL, const float* inR, float* outL, float* outR, int n, const Settings& s, const Transport& tr)
    {
        const double beats = syncBeats (s.sync);
        const double samples = beats > 0.0 ? beats * tr.samplesPerBeat() : s.timeMs * 0.001 * sr;
        time.setTarget ((float) std::clamp (samples, 1.0, 4.0 * sr));
        if (s.hp != lastHp || s.lp != lastLp)
        {
            for (int c = 0; c < 2; ++c) { hpF[c].set (Biquad::HighPass, sr, s.hp, 0.7f); lpF[c].set (Biquad::LowPass, sr, s.lp, 0.7f); }
            lastHp = s.hp; lastLp = s.lp;
        }
        const float g = std::clamp (s.feedback, 0.f, 0.95f);

        for (int i = 0; i < n; ++i)
        {
            const float d = time.next();
            const float yL = line[0].readHermite (d), yR = line[1].readHermite (d);
            const float fl = lpF[0].process (hpF[0].process (yL));
            const float fr = lpF[1].process (hpF[1].process (yR));
            if (s.pingPong)
            {
                // mono input enters left; each repeat crosses sides
                const float mono = 0.5f * (inL[i] + inR[i]);
                line[0].push (flushDenormal (mono + g * softSat (fr)));
                line[1].push (flushDenormal (g * softSat (fl)));
            }
            else
            {
                line[0].push (flushDenormal (inL[i] + g * softSat (fl)));
                line[1].push (flushDenormal (inR[i] + g * softSat (fr)));
            }
            outL[i] = fl; outR[i] = fr;
        }
    }

private:
    static inline float softSat (float x) { return x / (1.f + 0.15f * std::abs (x)); }

    double sr = 44100.0;
    DelayLine line[2];
    Biquad hpF[2], lpF[2];
    Smoother time;
    float fb[2] {}, lastHp = -1.f, lastLp = -1.f;
};
} // namespace tsdsp
