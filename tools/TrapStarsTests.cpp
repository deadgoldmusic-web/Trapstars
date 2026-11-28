// TrapStarsTests — offline verification of the TRAP STARS DSP chain.
//   * exports docs/PARAMETERS.md from the parameter table
//   * validates every factory preset (known IDs, in-range values)
//   * renders every preset at 44.1/48/96/192 kHz: no NaN/Inf, limiter ceiling honoured
//   * checks pitch-shift accuracy (+12/-12/+7 st) and formant independence
//   * benchmarks CPU in Low-Latency mode at 48 kHz / 256 samples
#include <juce_core/juce_core.h>
#include "Parameters.h"
#include "ModeDefaults.h"
#include "DspChain.h"
#include "TrapStarsPresets.h"
#include "PluginProcessor.h"
#include <chrono>

using namespace tsp;

static int failures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { ++failures; std::cout << "  FAIL: " << msg << "\n"; } } while (0)

//------------------------------------------------------------------------------
struct PresetData { juce::String name; ParamValues pv; };

static ParamValues defaults()
{
    ParamValues pv;
    for (int i = 0; i < NumParams; ++i) pv.v[i] = spec (i).def;
    return pv;
}

static bool presetToValues (const juce::XmlElement& xml, ParamValues& pv, juce::String& err)
{
    pv = defaults();
    const int mode = modes::fromName (xml.getStringAttribute ("mode"));
    for (auto& v : modes::chain (mode)) pv.v[v.param] = v.value;
    for (auto* e : xml.getChildWithTagNameIterator ("Param"))
    {
        const int idx = indexOf (e->getStringAttribute ("id"));
        if (idx < 0) { err = "unknown id " + e->getStringAttribute ("id"); return false; }
        const float v = (float) e->getDoubleAttribute ("value");
        if (v < spec (idx).min - 1.0e-4f || v > spec (idx).max + 1.0e-4f) { err = juce::String ("out of range ") + spec (idx).id; return false; }
        pv.v[idx] = v;
    }
    return true;
}

static std::vector<PresetData> loadPresets()
{
    std::vector<PresetData> out;
    for (int i = 0; i < TrapStarsPresets::namedResourceListSize; ++i)
    {
        int size = 0;
        auto* data = TrapStarsPresets::getNamedResource (TrapStarsPresets::namedResourceList[i], size);
        auto xml = juce::parseXML (juce::String::fromUTF8 (data, size));
        CHECK (xml != nullptr, "preset XML parse " << TrapStarsPresets::originalFilenames[i]);
        if (! xml) continue;
        PresetData p; p.name = xml->getStringAttribute ("name");
        juce::String err;
        CHECK (presetToValues (*xml, p.pv, err), "preset " << p.name << ": " << err);
        out.push_back (p);
    }
    return out;
}

//------------------------------------------------------------------------------
/** Vocal-ish test signal: band-limited glottal pulse train with vibrato,
    two formant resonances and periodic noise "consonants". */
static void makeVoice (juce::AudioBuffer<float>& b, double sr, float f0, float vibrato = 0.3f, bool consonants = true)
{
    tsdsp::Biquad f1, f2; f1.set (tsdsp::Biquad::BandPass, sr, 700.f, 4.f); f2.set (tsdsp::Biquad::BandPass, sr, 1200.f, 5.f);
    tsdsp::Noise nz;
    double ph = 0.0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / sr;
        const double f = f0 * std::exp2 (vibrato / 12.0 * std::sin (2.0 * juce::MathConstants<double>::pi * 5.5 * t));
        ph += f / sr; if (ph >= 1.0) ph -= 1.0;
        float g = 0.f;   // additive pulse up to 5 kHz
        for (int h = 1; h * f < std::min (5000.0, sr * 0.45); ++h) g += (float) (std::sin (2.0 * juce::MathConstants<double>::pi * h * ph) / h);
        float x = 0.25f * g + 2.f * f1.process (g) + 1.5f * f2.process (g);
        const bool cons = consonants && std::fmod (t, 0.75) < 0.06;
        if (cons) x = 0.15f * nz.next();
        b.setSample (0, i, 0.25f * x); b.setSample (1, i, 0.25f * x);
    }
}

/** Offline YIN on a mono buffer region, full rate. */
static float measureF0 (const float* x, int n, double sr, float minHz = 50.f, float maxHz = 1500.f)
{
    const int maxLag = (int) (sr / minHz), minLag = (int) (sr / maxHz), W = maxLag;
    if (n < W + maxLag) return 0.f;
    std::vector<double> d ((size_t) maxLag + 1, 0.0);
    double run = 0.0; int best = -1;
    for (int tau = 1; tau <= maxLag; ++tau)
    {
        double s = 0.0;
        for (int j = 0; j < W; ++j) { const double e = x[j] - x[j + tau]; s += e * e; }
        run += s; d[(size_t) tau] = run > 0 ? s * tau / run : 1.0;
    }
    for (int tau = minLag; tau < maxLag; ++tau)
        if (d[(size_t) tau] < 0.2) { while (tau + 1 < maxLag && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau; best = tau; break; }
    if (best < 0) return 0.f;
    const double s0 = d[(size_t) best - 1], s1 = d[(size_t) best], s2 = d[(size_t) best + 1];
    const double lag = best + 0.5 * (s0 - s2) / (s0 + s2 - 2 * s1 + 1e-12);
    return (float) (sr / lag);
}

/** Spectral centroid -> proxy for formant position. */
static float centroid (const float* x, int n, double sr)
{
    const int order = 12; juce::dsp::FFT fft (order); const int N = 1 << order;
    std::vector<float> buf ((size_t) N * 2, 0.f);
    double num = 0, den = 0;
    for (int off = 0; off + N <= n; off += N)
    {
        std::fill (buf.begin(), buf.end(), 0.f);
        for (int i = 0; i < N; ++i) buf[(size_t) i] = x[off + i] * (0.5f - 0.5f * std::cos (2.f * 3.14159265f * i / N));
        fft.performFrequencyOnlyForwardTransform (buf.data());
        for (int k = 1; k < N / 2; ++k) { const double f = k * sr / N; if (f > 5000) break; num += f * buf[(size_t) k]; den += buf[(size_t) k]; }
    }
    return den > 0 ? (float) (num / den) : 0.f;
}

static void render (DspChain& chain, juce::AudioBuffer<float>& io, const ParamValues& pv, double sr, int block, Triggers trig = {})
{
    tsdsp::Transport tr; tr.sampleRate = sr; tr.bpm = 140.0; tr.playing = true;
    juce::AudioBuffer<float> tmp (2, block);
    for (int pos = 0; pos < io.getNumSamples(); pos += block)
    {
        const int n = std::min (block, io.getNumSamples() - pos);
        juce::AudioBuffer<float> view (io.getArrayOfWritePointers(), 2, pos, n);
        tr.ppq = pos / tr.samplesPerBeat();
        chain.process (view, pv, tr, trig);
    }
}

//------------------------------------------------------------------------------
int main (int argc, char** argv)
{
    juce::FloatVectorOperations::disableDenormalisedNumberSupport();
    const juce::String outDir = argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName();

    // ---- 1. parameter table ---------------------------------------------------
    {
        auto f = juce::File (outDir).getChildFile ("docs").getChildFile ("PARAMETERS.md");
        f.getParentDirectory().createDirectory();
        juce::String md = "# TRAP STARS - Parameter Reference\n\n"
                          "Generated from `Source/Parameters.cpp` by `TrapStarsTests`. Every parameter is host-automatable, "
                          "MIDI-learnable (right-click a control) and can be a macro target.\n\n";
        md << "Total parameters: " << NumParams << "\n\n" << toMarkdownTable();
        f.replaceWithText (md);
        std::cout << "[params] wrote " << f.getFullPathName() << " (" << NumParams << " parameters)\n";
        for (int i = 0; i < NumParams; ++i)
            for (int j = i + 1; j < NumParams; ++j)
                CHECK (juce::String (spec (i).id) != spec (j).id, "duplicate id " << spec (i).id);
    }

    // ---- 2. presets -----------------------------------------------------------------
    auto presets = loadPresets();
    std::cout << "[presets] " << presets.size() << " factory presets parsed\n";
    CHECK (presets.size() >= 30, "need 30+ presets");

    // ---- 3. render every preset at every sample rate -----------------------------------
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        DspChain chain; chain.prepare (sr, 512);
        chain.getCab().updateIR();
        int ok = 0;
        for (auto& p : presets)
        {
            juce::AudioBuffer<float> io (2, (int) (sr * 2.0));
            makeVoice (io, sr, 180.f);
            Triggers trig; trig.drop = p.name.contains ("Drop");
            chain.reset();
            render (chain, io, p.pv, sr, 512, trig);
            bool finite = true; float pk = 0.f; double energy = 0;
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < io.getNumSamples(); ++i)
                {
                    const float v = io.getSample (c, i);
                    if (! std::isfinite (v)) finite = false;
                    pk = std::max (pk, std::abs (v)); energy += v * v;
                }
            const float ceilingLin = std::pow (10.f, p.pv[ceiling] / 20.f);
            CHECK (finite, p.name << " @" << sr << " produced NaN/Inf");
            CHECK (pk <= ceilingLin * 1.001f, p.name << " @" << sr << " peak " << pk << " > ceiling");
            CHECK (energy > 1.0, p.name << " @" << sr << " is silent");
            if (finite && pk <= ceilingLin * 1.001f && energy > 1.0) ++ok;
        }
        std::cout << "[render] " << sr << " Hz: " << ok << "/" << presets.size() << " presets clean"
                  << "  (latency LL=" << chain.computeLatency (0, 0) << " smp = "
                  << juce::String (1000.0 * chain.computeLatency (0, 0) / sr, 2) << " ms, HQ="
                  << chain.computeLatency (1, 0) << " smp)\n";
    }

    // ---- 4. pitch accuracy + formant independence --------------------------------------
    {
        const double sr = 48000.0;
        auto neutral = defaults();
        for (int i : { (int) ampOn, (int) cabOn, (int) revOn, (int) dlyOn, (int) limiter }) neutral.v[i] = 0.f;

        auto measure = [&] (float semis, float formantSt, float& f0Out, float& centroidOut)
        {
            DspChain chain; chain.prepare (sr, 256); chain.getCab().updateIR();
            auto pv = neutral; pv.v[pitch] = semis; pv.v[formant] = formantSt; pv.v[glide] = 0.f;
            juce::AudioBuffer<float> io (2, (int) (sr * 1.5));
            makeVoice (io, sr, 200.f, 0.f, false);
            render (chain, io, pv, sr, 256);
            const int start = (int) (sr * 0.8);
            f0Out = measureF0 (io.getReadPointer (0) + start, (int) (sr * 0.2), sr);
            centroidOut = centroid (io.getReadPointer (0) + start, (int) (sr * 0.6), sr);
        };
        float f0, cIn, c;
        measure (0.f, 0.f, f0, cIn);
        std::cout << "[pitch] bypassed engine: f0=" << f0 << " Hz, centroid=" << cIn << " Hz\n";
        for (float st : { 12.f, -12.f, 7.f, -5.f })
        {
            measure (st, 0.f, f0, c);
            const float expect = 200.f * std::exp2 (st / 12.f);
            const float errCents = 1200.f * std::log2 (std::max (f0, 1.f) / expect);
            std::cout << "[pitch] " << st << " st: f0=" << f0 << " Hz (expected " << expect << ", error "
                      << juce::String (errCents, 1) << " ct), centroid " << c << " Hz\n";
            CHECK (std::abs (errCents) < 25.f, "pitch accuracy at " << st << " st");
        }
        float cUp, cDown;
        measure (0.f, 6.f, f0, cUp);
        std::cout << "[formant] +6 st formant: f0=" << f0 << " Hz (pitch must stay 200), centroid " << cUp << " Hz\n";
        CHECK (std::abs (1200.f * std::log2 (std::max (f0, 1.f) / 200.f)) < 25.f, "formant shift changed pitch");
        measure (0.f, -6.f, f0, cDown);
        std::cout << "[formant] -6 st formant: f0=" << f0 << " Hz, centroid " << cDown << " Hz\n";
        CHECK (cUp > cIn * 1.1f && cDown < cIn * 0.95f, "formant shift should move the spectral centroid");
    }

    // ---- 5. CPU benchmark -----------------------------------------------------------------
    {
        const double sr = 48000.0; const int block = 256;
        for (const char* which : { "Travis Drop", "Festival Chop", "Shimmer Angel", "Octave Stack Hook" })
        {
            ParamValues pv = defaults();
            for (auto& p : presets) if (p.name == which) pv = p.pv;
            pv.v[quality] = LowLatency;
            DspChain chain; chain.prepare (sr, block); chain.getCab().updateIR();
            juce::AudioBuffer<float> io (2, (int) (sr * 10));
            makeVoice (io, sr, 180.f);
            render (chain, io, pv, sr, block);          // warm-up
            makeVoice (io, sr, 180.f);
            const auto t0 = std::chrono::high_resolution_clock::now();
            render (chain, io, pv, sr, block);
            const auto t1 = std::chrono::high_resolution_clock::now();
            const double secs = std::chrono::duration<double> (t1 - t0).count();
            std::cout << "[cpu] " << which << " (LL, 48k/256): " << juce::String (100.0 * secs / 10.0, 2) << " % of one core\n";
        }
    }

    // ---- 6. processor: presets, modes, state save/recall, versioning, A/B, MIDI ------------
    {
        juce::ScopedJuceInitialiser_GUI gui;
        auto proc = std::make_unique<TrapStarsProcessor>();
        proc->setPlayConfigDetails (2, 2, 48000.0, 256);
        proc->prepareToPlay (48000.0, 256);
        std::cout << "[proc] reported latency " << proc->getLatencySamples() << " samples\n";
        CHECK (proc->getLatencySamples() > 0 && proc->getLatencySamples() < 480, "LL latency must be < 10 ms");

        auto real = [&] (TrapStarsProcessor& pr, int i) { auto* p = pr.param (i); return p->convertFrom0to1 (p->getValue()); };
        auto runAudio = [&] (TrapStarsProcessor& pr, int blocks, bool withMidi)
        {
            juce::AudioBuffer<float> big (2, 256 * blocks); makeVoice (big, 48000.0, 190.f);
            bool finite = true;
            for (int b = 0; b < blocks; ++b)
            {
                juce::AudioBuffer<float> buf (2, 256);
                for (int c = 0; c < 2; ++c) buf.copyFrom (c, 0, big, c, b * 256, 256);
                juce::MidiBuffer midi;
                if (withMidi && b == 10) { midi.addEvent (juce::MidiMessage::noteOn (1, 64, 0.8f), 0); midi.addEvent (juce::MidiMessage::noteOn (1, 36, 0.8f), 5); }
                if (withMidi && b == 100) { midi.addEvent (juce::MidiMessage::noteOff (1, 64), 0); midi.addEvent (juce::MidiMessage::noteOff (1, 36), 0); }
                pr.processBlock (buf, midi);
                for (int c = 0; c < 2; ++c) for (int i = 0; i < 256; ++i) finite &= std::isfinite (buf.getSample (c, i));
            }
            return finite;
        };
        CHECK (runAudio (*proc, 200, true), "processor with MIDI notes produced NaN");

        int okCount = 0;
        for (int i = 0; i < proc->presets.getPresets().size(); ++i)
        {
            proc->presets.load (i);
            if (runAudio (*proc, 40, false)) ++okCount; else CHECK (false, "preset " << proc->presets.getPresets()[i].name << " NaN via processor");
        }
        std::cout << "[proc] " << okCount << " presets loaded + processed through the AudioProcessor\n";

        proc->presets.loadMode (modes::Demon);
        CHECK (std::abs (real (*proc, pitch) + 12.f) < 0.01f, "DEMON mode should set pitch -12");
        CHECK (proc->macros.numMappings (0) > 0, "DEMON mode should map STAR");

        // state round trip incl. custom macro, MIDI learn and a non-default of every type
        proc->param (formant)->setValueNotifyingHost (proc->param (formant)->convertTo0to1 (3.5f));
        proc->param (revAlgo)->setValueNotifyingHost (proc->param (revAlgo)->convertTo0to1 ((float) Spring));
        proc->param (step2)->setValueNotifyingHost (1.f);
        proc->macros.assign (1, revDecay, -0.5f);
        proc->midiLearn.startLearning (mix); proc->midiLearn.handleCC (21, 64);
        juce::MemoryBlock state; proc->getStateInformation (state);
        auto proc2 = std::make_unique<TrapStarsProcessor>();
        proc2->setStateInformation (state.getData(), (int) state.getSize());
        int mismatches = 0;
        for (int i = 0; i < NumParams; ++i)
            if (std::abs (proc->param (i)->getValue() - proc2->param (i)->getValue()) > 1.0e-5f) { ++mismatches; std::cout << "    mismatch " << spec (i).id << "\n"; }
        CHECK (mismatches == 0, "state round trip parameter mismatch");
        CHECK (std::abs (proc2->macros.getDepth (1, revDecay) + 0.5f) < 1.0e-6f, "macro mapping not restored");
        CHECK (proc2->midiLearn.ccFor (mix) == 21, "MIDI learn not restored");
        CHECK (proc2->presets.getMode() == modes::Demon, "mode not restored");
        std::cout << "[state] round trip: " << NumParams << " params, macros, MIDI learn, mode -> " << (mismatches == 0 ? "OK" : "FAIL") << "\n";

        // pluginval-style: host leaves bools at in-between raw values, then recalls state
        {
            juce::MemoryBlock saved; proc2->getStateInformation (saved);
            const float before = proc2->param (gateOn)->getValue();
            proc2->param (gateOn)->setValueNotifyingHost (before > 0.5f ? 0.89f : 0.28f);
            proc2->param (step2)->setValueNotifyingHost (0.44f);
            proc2->setStateInformation (saved.getData(), (int) saved.getSize());
            CHECK (std::abs (proc2->param (gateOn)->getValue() - before) < 1.0e-5f, "bool param not restored exactly (gateOn)");
            CHECK (std::abs (proc2->param (step2)->getValue() - 1.f) < 1.0e-5f, "bool param not restored exactly (step2)");
            std::cout << "[state] in-between bool values restored exactly\n";
        }

        // v1 session migration: revMix -> revWet / revDry
        {
            juce::XmlElement v1 ("TRAPSTARS"); v1.setAttribute ("version", 1);
            auto* e = v1.createNewChildElement ("PARAM"); e->setAttribute ("id", "revMix"); e->setAttribute ("value", 42.0);
            juce::MemoryBlock mb; juce::AudioProcessor::copyXmlToBinary (v1, mb);
            auto proc3 = std::make_unique<TrapStarsProcessor>();
            proc3->setStateInformation (mb.getData(), (int) mb.getSize());
            CHECK (std::abs (real (*proc3, revWet) - 42.f) < 0.01f && std::abs (real (*proc3, revDry) - 100.f) < 0.01f, "v1 migration revMix");
            std::cout << "[state] v1 -> v2 migration: revWet=" << real (*proc3, revWet) << " revDry=" << real (*proc3, revDry) << "\n";
        }

        // A/B compare
        proc->param (pitch)->setValueNotifyingHost (proc->param (pitch)->convertTo0to1 (5.f));
        proc->presets.toggleAB();
        proc->param (pitch)->setValueNotifyingHost (proc->param (pitch)->convertTo0to1 (-3.f));
        proc->presets.toggleAB();
        CHECK (std::abs (real (*proc, pitch) - 5.f) < 0.01f, "A/B should restore A");
        proc->presets.toggleAB();
        CHECK (std::abs (real (*proc, pitch) + 3.f) < 0.01f, "A/B should restore B");
        std::cout << "[a/b] compare OK\n";

        // macro modulation reaches the DSP value but leaves the base knob alone
        proc->presets.loadMode (modes::Trap);
        proc->param (macroGrit)->setValueNotifyingHost (1.f);
        CHECK (proc->effectiveNormalised (drive) > proc->param (drive)->getValue() + 0.3f, "GRIT macro should raise drive");
        std::cout << "[macro] GRIT 100%: drive base " << proc->param (drive)->getValue() << " -> effective " << proc->effectiveNormalised (drive) << "\n";

        // the editor can be created and destroyed headless
        if (auto* ed = proc->createEditor()) { ed->setSize (1650, 1050); delete ed; std::cout << "[ui] editor create/resize/destroy OK\n"; }
        proc.reset(); proc2.reset();
    }

    std::cout << (failures == 0 ? "ALL TESTS PASSED\n" : "FAILURES: ") << (failures ? juce::String (failures) : juce::String()) << "\n";
    return failures == 0 ? 0 : 1;
}
