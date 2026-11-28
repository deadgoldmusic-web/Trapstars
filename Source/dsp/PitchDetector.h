#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** Causal YIN pitch tracker running on a decimated copy of the input.
    Zero added latency (it only looks at the past); the price is ~one hop of
    tracking lag, which the PSOLA engine tolerates fine.
    Cost (LL, 48 kHz): ~150 multiply-adds per input sample. */
class PitchDetector
{
public:
    struct Result { float hz = 0.f; float periodSamples = 0.f; float confidence = 0.f; bool voiced = false; };

    void prepare (double sampleRate, bool highQuality, int sourceType /*0 vocal 1 guitar 2 instrument*/)
    {
        sr = sampleRate; hq = highQuality; source = sourceType;
        const float maxHz = source == 2 ? 2000.f : source == 1 ? 1400.f : 1000.f;
        minHz              = source == 2 ? 40.f   : source == 1 ? 70.f   : 60.f;
        const double targetFs = (hq ? 2.0 : 1.0) * (source == 2 ? 22050.0 : 11025.0);
        decim = std::max (1, (int) std::floor (sr / targetFs));
        fsd   = sr / decim;
        maxLag = (int) std::ceil (fsd / minHz) + 2;
        minLag = std::max (2, (int) std::floor (fsd / maxHz));
        window = maxLag;
        hop    = hq ? 48 : 64;

        lp1.set (Biquad::LowPass, sr, (float) std::min (fsd * 0.42, sr * 0.45), 0.54f);
        lp2.set (Biquad::LowPass, sr, (float) std::min (fsd * 0.42, sr * 0.45), 1.31f);
        ring.assign (4096, 0.f); ringMask = 4095;
        scratch.assign ((size_t) (window + maxLag + 4), 0.f);
        diff.assign ((size_t) maxLag + 2, 0.f);
        reset();
    }

    void reset()
    {
        std::fill (ring.begin(), ring.end(), 0.f);
        lp1.reset(); lp2.reset();
        decimCounter = 0; hopCounter = 0; writePos = 0; energy = 0.f;
        result = {}; hist[0] = hist[1] = hist[2] = 0.f;
    }

    /** Feed one mono sample. Returns true when a new estimate was produced. */
    inline bool push (float x)
    {
        const float y = lp2.process (lp1.process (x));
        if (++decimCounter < decim) return false;
        decimCounter = 0;
        ring[(size_t) (writePos++ & ringMask)] = y;
        energy = 0.999f * energy + 0.001f * y * y;
        if (++hopCounter < hop) return false;
        hopCounter = 0;
        analyse();
        return true;
    }

    const Result& get() const { return result; }
    float getMinHz() const    { return minHz; }

private:
    void analyse()
    {
        const int n = window + maxLag;
        const int start = writePos - n;
        for (int i = 0; i < n; ++i)
            scratch[(size_t) i] = ring[(size_t) ((start + i) & ringMask)];

        // gate: silence or noise floor -> unvoiced
        if (energy < 1.0e-7f) { setUnvoiced(); return; }

        // YIN difference + cumulative mean normalisation
        diff[0] = 1.f;
        float running = 0.f;
        int best = -1; float bestVal = 1.f;
        const float thresh = hq ? 0.12f : 0.15f;

        for (int tau = 1; tau < maxLag; ++tau)
        {
            float d = 0.f;
            const float* a = scratch.data();
            const float* b = scratch.data() + tau;
            for (int j = 0; j < window; ++j) { const float e = a[j] - b[j]; d += e * e; }
            running += d;
            diff[(size_t) tau] = running > 0.f ? d * (float) tau / running : 1.f;
        }
        // first dip below threshold, then walk to its local minimum
        for (int tau = minLag; tau < maxLag - 1; ++tau)
        {
            if (diff[(size_t) tau] < thresh)
            {
                while (tau + 1 < maxLag - 1 && diff[(size_t) tau + 1] < diff[(size_t) tau]) ++tau;
                best = tau; bestVal = diff[(size_t) tau]; break;
            }
        }
        if (best < 0)
        {
            // no clean dip: accept global minimum only if it is reasonably periodic
            for (int tau = minLag; tau < maxLag - 1; ++tau)
                if (diff[(size_t) tau] < bestVal) { bestVal = diff[(size_t) tau]; best = tau; }
            if (bestVal > 0.35f) { setUnvoiced(); return; }
        }

        // parabolic interpolation
        float lag = (float) best;
        if (best > 1 && best < maxLag - 1)
        {
            const float s0 = diff[(size_t) best - 1], s1 = diff[(size_t) best], s2 = diff[(size_t) best + 1];
            const float den = s0 + s2 - 2.f * s1;
            if (std::abs (den) > 1.0e-9f) lag += 0.5f * (s0 - s2) / den;
        }

        const float hz = (float) (fsd / lag);
        // median-of-3 kills single-frame octave glitches
        hist[0] = hist[1]; hist[1] = hist[2]; hist[2] = hz;
        float med = hz;
        if (hist[0] > 0.f && hist[1] > 0.f)
            med = std::max (std::min (hist[0], hist[1]), std::min (std::max (hist[0], hist[1]), hist[2]));

        result.hz = med;
        result.periodSamples = (float) (sr / med);
        result.confidence = 1.f - bestVal;
        result.voiced = true;
        unvoicedFrames = 0;
    }

    void setUnvoiced()
    {
        // short hold so a single noisy frame does not break a sustained note
        if (++unvoicedFrames > 2) { result.voiced = false; result.confidence = 0.f; hist[2] = 0.f; }
    }

    double sr = 44100.0, fsd = 11025.0;
    bool hq = false; int source = 0;
    int decim = 4, maxLag = 184, minLag = 11, window = 184, hop = 64;
    float minHz = 60.f;
    Biquad lp1, lp2;
    std::vector<float> ring, scratch, diff;
    int ringMask = 4095, writePos = 0, decimCounter = 0, hopCounter = 0, unvoicedFrames = 0;
    float energy = 0.f;
    float hist[3] {};
    Result result;
};
} // namespace tsdsp
