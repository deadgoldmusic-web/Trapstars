#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** First-order antiderivative anti-aliasing (ADAA1) waveshapers.
    y[n] = (F(x[n]) - F(x[n-1])) / (x[n] - x[n-1]), F = antiderivative of f.
    Combined with 2x-8x oversampling this keeps the drive stages clean even
    with 40+ dB of gain. */
namespace shape
{
    inline double logcosh (double x) { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.69314718056; }

    struct TanhAsym      // tube-like: asymmetric soft clip, even harmonics from bias
    {
        double bias = 0.0, tb = 0.0;
        void setBias (double b) { bias = b; tb = std::tanh (b); }
        double f (double x) const { return std::tanh (x + bias) - tb; }
        double F (double x) const { return logcosh (x + bias) - x * tb; }
    };
    struct HardClip
    {
        double f (double x) const { return std::clamp (x, -1.0, 1.0); }
        double F (double x) const { const double a = std::abs (x); return a <= 1.0 ? 0.5 * x * x : a - 0.5; }
    };
    struct SoftCubic     // classic overdrive pedal curve
    {
        double f (double x) const { return std::abs (x) < 1.0 ? x - x * x * x / 3.0 : (x > 0 ? 2.0 / 3.0 : -2.0 / 3.0); }
        double F (double x) const { const double a = std::abs (x); return a < 1.0 ? 0.5 * x * x - x * x * x * x / 12.0 : (2.0 / 3.0) * a - 0.25; }
    };
}

template <typename Shape>
struct ADAA1
{
    Shape s;
    double x1 = 0.0, F1 = 0.0;
    void reset() { x1 = 0.0; F1 = s.F (0.0); }
    inline float process (float xin)
    {
        const double x = xin;
        const double Fx = s.F (x);
        const double dx = x - x1;
        const double y = std::abs (dx) > 1.0e-6 ? (Fx - F1) / dx : s.f (0.5 * (x + x1));
        x1 = x; F1 = Fx;
        return (float) y;
    }
};
} // namespace tsdsp
