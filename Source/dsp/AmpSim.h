#pragma once
#include "DspCommon.h"
#include "Waveshapers.h"

namespace tsdsp
{
//==============================================================================
/** PedalDrive — stomp-box stage before the amp, voiced for guitar, bass/keys
    or vocals (SOURCE switch). Overdrive (mid-hump soft clip), Distortion
    (hard clip), Fuzz (asymmetric, gated-ish). Runs inside the amp's
    oversampled domain so it is alias-safe. */
class PedalDrive
{
public:
    struct Settings { bool on = false; int type = 0; float drive = 0.4f, tone = 0.5f, levelDb = 0.f; int source = 0; };

    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int c = 0; c < 2; ++c) { od[c].reset(); dist[c].reset(); fz[c].s.setBias (0.35); fz[c].reset(); }
        gain.prepare (sr, 20.f, 1.f); out.prepare (sr, 20.f, 1.f);
        last = {}; last.drive = -1.f;
    }

    void update (const Settings& s)
    {
        if (s.type != last.type || std::abs (s.tone - last.tone) > 1.0e-3f || s.source != last.source || last.drive < 0.f)
        {
            // pre-emphasis: classic mid hump for guitar, flatter for vocals/instruments
            const float hpHz   = s.source == 1 ? 720.f : s.source == 2 ? 120.f : 250.f;
            const float toneHz = 1200.f + s.tone * 6800.f;
            for (int c = 0; c < 2; ++c)
            {
                preHP[c].set (Biquad::HighPass, sr, s.type == 2 ? 90.f : hpHz * 0.5f, 0.7f);
                hump[c].set  (Biquad::Peak, sr, s.source == 1 ? 750.f : 1100.f, 0.9f, s.type == 0 ? 6.f : 3.f);
                toneLP[c].set (Biquad::LowPass, sr, toneHz, 0.7f);
            }
        }
        const float maxDb = s.type == 2 ? 48.f : s.type == 1 ? 42.f : 30.f;
        gain.setTarget (dbToGain (s.drive * maxDb + (s.source == 1 ? 0.f : -6.f)));
        // keep perceived loudness roughly constant as drive rises
        out.setTarget (dbToGain (s.levelDb - s.drive * maxDb * 0.45f - 4.f));
        last = s;
    }

    /** Process at the oversampled rate (tone filters designed at `sr` = oversampled rate). */
    inline float process (int ch, float x)
    {
        const float g = ch == 0 ? gain.next() : gain.current;
        const float o = ch == 0 ? out.next() : out.current;
        float y = hump[ch].process (preHP[ch].process (x)) * g;
        switch (last.type)
        {
            case 0:  y = od[ch].process (y); break;
            case 1:  y = dist[ch].process (y * 1.5f); break;
            default: y = fz[ch].process (y * 2.f) + 0.25f * std::abs (std::tanh (y)); break;
        }
        return toneLP[ch].process (y) * o;
    }

    void setSampleRate (double newSr) { if (newSr != sr) { sr = newSr; last.drive = -1.f; } }

private:
    double sr = 44100.0;
    Settings last;
    Biquad preHP[2], hump[2], toneLP[2];
    ADAA1<shape::SoftCubic> od[2];
    ADAA1<shape::HardClip>  dist[2];
    ADAA1<shape::TanhAsym>  fz[2];
    Smoother gain, out;
};

//==============================================================================
/** AmpSim — amp "top box": input voicing, ADAA tube/clip stages at 2x/4x/8x,
    Bass/Mid/Treble/Presence tone stack and a Speaker Volume attenuator that
    is independent of DRIVE (auto-compensated gain staging).
    Low-Latency mode uses polyphase IIR half-band filters (~1-3 samples),
    HQ mode uses linear-phase FIR half-bands (reported to the host). */
class AmpSim
{
public:
    struct Settings
    {
        bool on = true; float drive = 0.2f; int model = 0;
        float bass = 0, mid = 0, treble = 0, presence = 0, speakerDb = 0;
        int osIndex = 0; bool hq = false; int source = 0;
        PedalDrive::Settings pedal;
    };

    void prepare (double sampleRate, int maxBlock)
    {
        sr = sampleRate;
        for (int f = 0; f < 3; ++f)
            for (int q = 0; q < 2; ++q)
            {
                os[f][q] = std::make_unique<juce::dsp::Oversampling<float>> (
                    2, (size_t) (f + 1),
                    q == 0 ? juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR
                           : juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple,
                    q == 1, q == 0);
                os[f][q]->initProcessing ((size_t) maxBlock);
            }
        driveGain.prepare (sr, 25.f, 1.f); comp.prepare (sr, 25.f, 1.f); speaker.prepare (sr, 25.f, 1.f);
        onMix.prepare (sr, 15.f, 1.f);
        for (int c = 0; c < 2; ++c) { tube1[c].s.setBias (0.18); tube2[c].s.setBias (-0.1); tube1[c].reset(); tube2[c].reset(); clip[c].reset(); }
        pedal.prepare (sr);
        lastModel = -1; lastOs = -1; lastSource = -1; lastOsFilt = -1; holdCount = 0;
    }

    void reset()
    {
        for (auto& f : os) for (auto& q : f) if (q) q->reset();
        for (auto* b : { pre, post, tone, inter }) for (int i = 0; i < 8; ++i) b[i].reset();
    }

    /** latency of the oversampler currently selected */
    int getLatencySamples (int osIndex, bool hq) const
    {
        return (int) std::round (os[std::clamp (osIndex, 0, 2)][hq ? 1 : 0]->getLatencyInSamples());
    }

    void process (juce::dsp::AudioBlock<float>& block, const Settings& s)
    {
        const int numCh = (int) std::min<size_t> (2, block.getNumChannels());
        const int n = (int) block.getNumSamples();
        updateFilters (s);

        auto& o = *os[std::clamp (s.osIndex, 0, 2)][s.hq ? 1 : 0];
        if (s.osIndex != lastOs || s.hq != lastHq) { o.reset(); lastOs = s.osIndex; lastHq = s.hq; }

        // The oversampler always runs so the reported latency never changes;
        // ON/OFF is a smoothed in-phase blend (no clicks, no comb filtering).
        onMix.setTarget (s.on || s.pedal.on ? 1.f : 0.f);
        const float maxDriveDb = modelMaxDb (s.model) + (s.source == 1 ? 6.f : 0.f);
        const float driveDb = s.on ? s.drive * maxDriveDb : 0.f;
        driveGain.setTarget (dbToGain (driveDb));
        comp.setTarget (s.on ? dbToGain (-driveDb * 0.55f + modelTrimDb (s.model)) : 1.f);
        speaker.setTarget (dbToGain (s.speakerDb));

        // ---- base-rate input voicing ----------------------------------------
        const float m0 = onMix.current;
        if (s.on || m0 > 1.0e-4f)
            for (int c = 0; c < numCh; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                for (int i = 0; i < n; ++i)
                {
                    const float v = s.on ? pre[c + 2].process (pre[c].process (d[i])) : d[i];
                    d[i] += m0 * (v - d[i]);
                }
            }

        // ---- oversampled non-linear section --------------------------------
        auto up = o.processSamplesUp (block);
        const int un = (int) up.getNumSamples();
        pedal.setSampleRate (sr * (double) (1 << (s.osIndex + 1)));
        pedal.update (s.pedal);
        const bool active = s.on || s.pedal.on || m0 > 1.0e-4f;

        if (active)
            for (int i = 0; i < un; ++i)
            {
                const float g = driveGain.current;
                if ((i & 7) == 0) driveGain.skip (std::max (1, 8 >> (s.osIndex + 1)));
                for (int c = 0; c < numCh; ++c)
                {
                    const float in = up.getSample (c, i);
                    float x = in;
                    if (s.pedal.on) x = pedal.process (c, x);
                    if (s.on)
                    {
                        x *= g;
                        switch (s.model)
                        {
                            case CleanTube_:   x = tube1[c].process (x * 0.8f) * 1.1f; break;
                            case CrunchPlexi_: x = tube1[c].process (x); x = inter[c].process (x);
                                               x = tube2[c].process (x * 2.2f) * 0.7f; break;
                            case Fuzz808_:     x = clip[c].process (x * 1.8f + 0.12f) + 0.35f * std::abs (std::tanh (x)) - 0.12f; break;
                            case LoFiRadio_:   x = tube1[c].process (x * 1.4f); break;
                            case Phone_:       x = clip[c].process (x * 2.f) * 0.8f; break;
                            default:           x = tube1[c].process (x); x = inter[c].process (x);
                                               x = tube2[c].process (x * 3.f) * 0.65f; break;   // Guitar Lead
                        }
                    }
                    up.setSample (c, i, in + m0 * (x - in));
                }
            }
        o.processSamplesDown (block);

        // ---- post: model filter, lo-fi, tone stack, output --------------------
        const bool lofi = s.on && (s.model == LoFiRadio_ || s.model == Phone_);
        const int holdLen = s.model == Phone_ ? (int) std::max (1.0, sr / 8000.0) : (int) std::max (1.0, sr / 11025.0);
        const float bits = s.model == Phone_ ? 64.f : 512.f;

        for (int i = 0; i < n; ++i)
        {
            const float cg = comp.next(), sv = speaker.next(), m = onMix.next();
            if (lofi && ++holdCount >= holdLen) holdCount = 0;
            for (int c = 0; c < numCh; ++c)
            {
                auto* d = block.getChannelPointer ((size_t) c);
                const float in = d[i];
                float x = in;
                if (s.on)
                {
                    x = post[c + 2].process (post[c].process (x));
                    if (lofi)
                    {
                        if (holdCount == 0) held[c] = std::round (x * bits) / bits;
                        x = held[c];
                    }
                    x = tone[c + 6].process (tone[c + 4].process (tone[c + 2].process (tone[c].process (x))));
                }
                x *= cg;
                d[i] = (in + m * (x - in)) * sv;
            }
        }
    }

private:
    enum { CleanTube_ = 0, CrunchPlexi_, Fuzz808_, LoFiRadio_, Phone_, GuitarLead_ };

    static float modelMaxDb (int m)  { static const float v[] = { 24.f, 36.f, 42.f, 24.f, 30.f, 46.f }; return v[std::clamp (m, 0, 5)]; }
    static float modelTrimDb (int m) { static const float v[] = { 0.f, -1.f, -3.f, 2.f, 3.f, -2.f }; return v[std::clamp (m, 0, 5)]; }

    void updateFilters (const Settings& s)
    {
        const bool toneChanged = s.bass != lb || s.mid != lm || s.treble != lt || s.presence != lp;
        if (s.model != lastModel || s.source != lastSource || s.osIndex != lastOsFilt)
        {
            const float hp = s.source == 2 ? 30.f : s.source == 1 ? 70.f : 90.f;
            for (int c = 0; c < 2; ++c)
            {
                switch (s.model)
                {
                    case CrunchPlexi_: pre[c].set (Biquad::HighPass, sr, hp * 1.4f, 0.7f); pre[c + 2].set (Biquad::Peak, sr, 1800.f, 0.7f, 4.f);
                                       post[c].set (Biquad::LowPass, sr, 7500.f, 0.7f); post[c + 2].set (Biquad::Peak, sr, 650.f, 0.8f, 2.5f); break;
                    case Fuzz808_:     pre[c].set (Biquad::HighPass, sr, hp * 0.6f, 0.7f); pre[c + 2].set (Biquad::LowShelf, sr, 120.f, 0.7f, 5.f);
                                       post[c].set (Biquad::LowPass, sr, 5200.f, 0.8f); post[c + 2].set (Biquad::Peak, sr, 900.f, 0.6f, -3.f); break;
                    case LoFiRadio_:   pre[c].set (Biquad::HighPass, sr, 350.f, 0.8f); pre[c + 2].set (Biquad::LowPass, sr, 3800.f, 0.8f);
                                       post[c].set (Biquad::HighPass, sr, 380.f, 0.9f); post[c + 2].set (Biquad::LowPass, sr, 3400.f, 1.1f); break;
                    case Phone_:       pre[c].set (Biquad::HighPass, sr, 450.f, 1.0f); pre[c + 2].set (Biquad::LowPass, sr, 3300.f, 1.0f);
                                       post[c].set (Biquad::BandPass, sr, 1400.f, 0.6f); post[c + 2].set (Biquad::Peak, sr, 2200.f, 1.2f, 4.f); break;
                    case GuitarLead_:  pre[c].set (Biquad::HighPass, sr, hp * 1.6f, 0.7f); pre[c + 2].set (Biquad::Peak, sr, 900.f, 0.8f, 5.f);
                                       post[c].set (Biquad::LowPass, sr, 6500.f, 0.7f); post[c + 2].set (Biquad::Peak, sr, 2600.f, 1.f, 2.f); break;
                    default:           pre[c].set (Biquad::HighPass, sr, hp, 0.7f); pre[c + 2].set (Biquad::Peak, sr, 3000.f, 0.7f, 1.5f);
                                       post[c].set (Biquad::LowPass, sr, 12000.f, 0.7f); post[c + 2].set (Biquad::Peak, sr, 200.f, 0.7f, 1.f); break;
                }
                inter[c].set (Biquad::HighPass, sr * (1 << (s.osIndex + 1)), 160.f, 0.7f);
            }
            lastModel = s.model; lastSource = s.source; lastOsFilt = s.osIndex;
        }
        if (toneChanged)
        {
            for (int c = 0; c < 2; ++c)
            {
                tone[c].set     (Biquad::LowShelf,  sr, 120.f,  0.7f, s.bass);
                tone[c + 2].set (Biquad::Peak,      sr, 750.f,  0.7f, s.mid);
                tone[c + 4].set (Biquad::HighShelf, sr, 3200.f, 0.7f, s.treble);
                tone[c + 6].set (Biquad::Peak,      sr, 5500.f, 0.9f, s.presence);
            }
            lb = s.bass; lm = s.mid; lt = s.treble; lp = s.presence;
        }
    }

    double sr = 44100.0;
    std::unique_ptr<juce::dsp::Oversampling<float>> os[3][2];
    Biquad pre[8], post[8], tone[8], inter[8];
    ADAA1<shape::TanhAsym> tube1[2], tube2[2];
    ADAA1<shape::HardClip> clip[2];
    PedalDrive pedal;
    Smoother driveGain, comp, speaker, onMix;
    float held[2] {}, lb = 99, lm = 99, lt = 99, lp = 99;
    int lastModel = -1, lastOs = -1, lastSource = -1, lastOsFilt = -1, holdCount = 0;
    bool lastHq = false;
};
} // namespace tsdsp
