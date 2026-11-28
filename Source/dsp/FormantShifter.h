#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** FormantShifter: the grain kernel of the PSOLA engine.

    In TD-PSOLA the *spacing* of grains sets the pitch, while the *content*
    of each grain carries the spectral envelope (formants). Time-scaling each
    grain by `ratio` moves every formant by `ratio` without touching the
    pitch, which is what makes PITCH and FORMANT fully independent.

    This class renders one sample of a pitch-synchronous Hann grain read from
    the analysis history, and optionally applies a gentle spectral tilt so
    large downward shifts don't turn muddy ("demon") and large upward shifts
    don't turn harsh ("angel"). */
class FormantShifter
{
public:
    struct Grain
    {
        double analysisCentre = 0.0;  // absolute input sample index of the analysis epoch
        double outCentre      = 0.0;  // absolute output sample index of the grain centre
        float  halfOut        = 1.f;  // half length in OUTPUT samples
        float  ratio          = 1.f;  // formant ratio (read speed inside the grain)
        float  gain           = 1.f;  // overlap-add normalisation
        bool   active         = false;
    };

    /** Configure a grain. `halfAnalysis` is the half length in input samples
        (usually one pitch period). */
    static void setup (Grain& g, double analysisCentre, double outCentre, float halfAnalysis,
                       float formantRatio, float synthSpacing)
    {
        g.analysisCentre = analysisCentre;
        g.outCentre      = outCentre;
        g.ratio          = formantRatio;
        g.halfOut        = std::max (2.f, halfAnalysis / formantRatio);
        // Hann OLA sums to halfOut/spacing; normalise for constant loudness
        g.gain           = std::clamp (synthSpacing / g.halfOut, 0.05f, 1.5f);
        g.active         = true;
    }

    /** Render this grain's contribution at absolute output time `t`.
        Returns false once the grain has finished. */
    static inline bool render (Grain& g, double t, const float* const* hist, int numCh, int mask, float* out)
    {
        const float k = (float) (t - g.outCentre);   // output-domain offset from centre
        if (k >= g.halfOut) { g.active = false; return false; }
        if (k <= -g.halfOut) return true;           // not started yet
        const float w = hann() (k / g.halfOut) * g.gain;
        const double pos = g.analysisCentre + (double) (k * g.ratio);
        for (int c = 0; c < numCh; ++c)
            out[c] += w * hermiteAt (hist[c], mask, pos);
        return true;
    }

    //--------------------------------------------------------------------------
    /** Post-tilt that compensates extreme formant settings. */
    void prepare (double sampleRate) { sr = sampleRate; for (auto& f : tilt) f.reset(); setRatio (1.f); }

    void setRatio (float formantRatio)
    {
        const float st = ratioToSemis (formantRatio);
        if (std::abs (st - lastSt) < 0.05f) return;
        lastSt = st;
        // down-shift: cut low-mid mud; up-shift: tame fizz
        const float lowCut  = st < 0.f ? std::max (st * 0.35f, -4.f) : 0.f;
        const float highCut = st > 0.f ? std::max (-st * 0.3f, -4.f) : 0.f;
        for (int c = 0; c < 2; ++c)
        {
            tilt[c].set (Biquad::Peak, sr, 280.f, 0.8f, lowCut);
            tilt[c + 2].set (Biquad::HighShelf, sr, 7000.f, 0.7f, highCut);
        }
    }

    inline float processTilt (int ch, float x) { return tilt[ch + 2].process (tilt[ch].process (x)); }

private:
    double sr = 44100.0;
    float lastSt = 1000.f;
    Biquad tilt[4];
};
} // namespace tsdsp
