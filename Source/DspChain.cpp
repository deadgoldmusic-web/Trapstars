#include "DspChain.h"

using namespace tsp;
using namespace tsdsp;

void DspChain::prepare (double sampleRate, int maxBlockSize)
{
    sr = sampleRate;
    maxBlock = std::max (maxBlockSize, kSubBlock);

    gate.prepare (sr);
    for (int q = 0; q < 2; ++q)
        for (int s = 0; s < 3; ++s)
            shifters[q][s].prepare (sr, q == HighQuality, s);
    retuner.prepare (sr);
    stutter.prepare (sr);
    amp.prepare (sr, kSubBlock);
    cab.prepare ({ sr, (juce::uint32) kSubBlock, 2 });
    reverb.prepare (sr);
    delay.prepare (sr);
    widthLim.prepare (sr, kSubBlock);
    duckEnv.prepare (sr, 5.f, 280.f);

    // dry path must be able to match the largest possible wet latency
    const int maxLatency = computeLatency (HighQuality, 2) + 64;
    for (auto& d : dryDelay) d.prepare (maxLatency + kSubBlock);

    pitchGlide.prepare (sr, 40.f, 0.f);
    revOnMix.prepare (sr, 40.f, 1.f);
    dlyOnMix.prepare (sr, 40.f, 0.f);
    mixS.prepare (sr, 30.f, 1.f);
    parS.prepare (sr, 30.f, 0.f);
    bypassMix.prepare (sr, 20.f, 0.f);

    dryBuf.setSize (2, kSubBlock);
    revBuf.setSize (2, kSubBlock);
    dlyBuf.setSize (2, kSubBlock);

    activeQuality = activeSource = -1;
    currentLatency = computeLatency (LowLatency, 0);
    reset();
}

void DspChain::reset()
{
    for (auto& q : shifters) for (auto& s : q) s.reset();
    retuner.reset(); stutter.reset(); amp.reset(); cab.reset();
    reverb.reset(); delay.reset(); widthLim.reset();
    for (auto& d : dryDelay) d.reset();
    dropPhase = dropReturn = 0.f; dropWasOn = false;
}

int DspChain::computeLatency (int quality, int osIndex) const
{
    return shifters[quality][0].getLatencySamples() + amp.getLatencySamples (osIndex, quality == HighQuality);
}

float DspChain::shapeDrop (float x, int curve) const
{
    x = clamp01 (x);
    switch (curve)
    {
        case CurveLinear: return x;
        case CurveExp:    return (std::exp2 (4.f * x) - 1.f) / 15.f;                    // slow start, fast dive
        default:          return std::log2 (1.f / (1.f - 0.875f * x)) / 3.f;            // tape-stop deceleration
    }
}

void DspChain::process (juce::AudioBuffer<float>& buffer, const ParamValues& p, const Transport& tr, const Triggers& trig)
{
    jassert (buffer.getNumChannels() >= 2);
    const int total = buffer.getNumSamples();
    float* ch[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };

    for (int offset = 0; offset < total; offset += kSubBlock)
    {
        const int n = std::min (kSubBlock, total - offset);
        float* io[2] = { ch[0] + offset, ch[1] + offset };
        subTr = tr;
        subTr.ppq = tr.ppq + (double) offset / tr.samplesPerBeat();
        processSub (io, 2, n, p, subTr, trig);
    }
}

void DspChain::processSub (float* const* io, int numCh, int n, const ParamValues& p, const Transport& tr, const Triggers& trig)
{
    // ---- quality / source / latency ---------------------------------------
    const int q   = juce::jlimit (0, 1, p.i (quality));
    const int src = juce::jlimit (0, 2, p.i (source));
    const int os  = juce::jlimit (0, 2, p.i (oversampling));
    if (q != activeQuality || src != activeSource)
    {
        shifters[q][src].reset();
        activeQuality = q; activeSource = src;
    }
    currentLatency = computeLatency (q, os);

    // ---- dry path (latency aligned) for MIX / PARALLEL / bypass --------------
    float* dry[2] = { dryBuf.getWritePointer (0), dryBuf.getWritePointer (1) };
    float inPk = 0.f;
    for (int c = 0; c < numCh; ++c)
        for (int i = 0; i < n; ++i)
        {
            dryDelay[c].push (io[c][i]);
            dry[c][i] = dryDelay[c].tap (currentLatency + 1);
            inPk = std::max (inPk, std::abs (io[c][i]));
        }
    telemetry.inPeak.store (std::max (inPk, telemetry.inPeak.load()));   // UI reads with exchange(0)

    // ---- 1. gate / trim -------------------------------------------------------
    gate.process (io, numCh, n, p[inTrim], p[gateThresh]);

    // ---- 2. PITCH / FORMANT -----------------------------------------------------
    auto& sh = shifters[q][src];
    const auto& det = sh.getDetection();

    Retune::Settings rs;
    rs.retune = p.b (retune); rs.flatten = p.b (flatten); rs.midiTarget = p.b (midiTarget);
    rs.key = p.i (retuneKey); rs.scale = p.i (retuneScale); rs.speedMs = p[retuneSpeed];
    rs.flattenKey = p.i (flattenKey); rs.flattenOct = p.i (flattenOct);
    const float corr = retuner.process (rs, det.hz, det.voiced, n);

    // pitch drop: tempo-synced dive (button / MIDI), or manual DIVE knob
    const bool dropOn = p.b (dropTrigger) || trig.drop;
    if (dropOn && ! dropWasOn) dropPhase = 0.f;
    dropWasOn = dropOn;
    const double lenBars = p.i (dropLength) == 0 ? 0.25 : p.i (dropLength) == 1 ? 0.5 : 1.0;
    const float dropLen = (float) (lenBars * tr.beatsPerBar * tr.samplesPerBeat());
    if (dropOn) { dropPhase = std::min (1.f, dropPhase + (float) n / std::max (dropLen, 1.f)); dropReturn = dropPhase; }
    else        { dropReturn *= std::pow (onePoleCoef (90.f, sr), (float) n); if (dropReturn < 1.0e-4f) dropReturn = 0.f; }
    const float diveX = std::max (dropOn ? dropPhase : dropReturn, p.pct (dive));
    const int curve = p.i (dropCurve);
    const float dropSemis = -p[dropAmount] * shapeDrop (diveX, curve);
    telemetry.dropProgress.store (diveX);

    pitchGlide.setTime (std::max (p[glide], 0.5f));
    pitchGlide.setTarget (p[pitch] + p[pitchFine] * 0.01f);
    const float knob = pitchGlide.skip (n);

    const float totalSemis = juce::jlimit (-36.f, 36.f, knob + corr + dropSemis);
    float formantSemis = p[formant];
    if (p.b (formantLink))            formantSemis += knob + dropSemis;
    else if (curve == CurveTapeStop)  formantSemis += dropSemis;      // tape-stop drags formants too
    formantSemis = juce::jlimit (-24.f, 24.f, formantSemis);

    PitchShifter::Controls pc;
    pc.pitchRatio   = semisToRatio (totalSemis);
    pc.formantRatio = semisToRatio (formantSemis);
    pc.octDownLevel = p.pct (octDown);
    pc.octUpLevel   = p.pct (octUp);
    pc.engaged = std::abs (totalSemis) > 0.005f || std::abs (formantSemis) > 0.005f || retuner.isActive (rs)
              || pc.octDownLevel > 0.f || pc.octUpLevel > 0.f;
    sh.process (io, numCh, n, pc);

    telemetry.voiced.store (det.voiced);
    telemetry.confidence.store (det.confidence);
    if (det.voiced) { detectedHold = det.hz; }
    telemetry.detectedHz.store (det.voiced ? det.hz : 0.f);
    telemetry.shiftedHz.store (det.voiced ? det.hz * pc.pitchRatio : 0.f);

    // ---- 3. STUTTER / CHOP ------------------------------------------------------
    StutterEngine::Settings ss;
    ss.gateOn = p.b (gateOn); ss.rate = p.i (gateRate); ss.depth = p.pct (gateDepth); ss.smoothMs = p[gateSmooth];
    for (int k = 0; k < 16; ++k) ss.steps[k] = p.b (step1 + k);
    ss.repeatOn = p.b (repeatOn) || trig.repeat; ss.repeatSize = p.i (repeatSize);
    ss.repeatPitch = p[repeatPitch]; ss.reverse = p.b (reverseSlice);
    stutter.process (io, numCh, n, ss, tr);
    telemetry.step.store (stutter.currentStep.load());

    // ---- 4. PEDAL + AMP -----------------------------------------------------------
    juce::dsp::AudioBlock<float> blk (io, (size_t) numCh, (size_t) n);
    AmpSim::Settings as;
    as.on = p.b (ampOn); as.drive = p.pct (drive); as.model = p.i (ampModel);
    as.bass = p[bass]; as.mid = p[mid]; as.treble = p[treble]; as.presence = p[presence];
    as.speakerDb = p[speakerVol]; as.osIndex = os; as.hq = q == HighQuality; as.source = src;
    as.pedal.on = p.b (pedalOn); as.pedal.type = p.i (pedalType); as.pedal.drive = p.pct (pedalDrive);
    as.pedal.tone = p.pct (pedalTone); as.pedal.levelDb = p[pedalLevel]; as.pedal.source = src;
    amp.process (blk, as);

    // ---- 5. CAB / MIC / ROOM -------------------------------------------------------
    CabIR::Settings cs;
    cs.on = p.b (cabOn); cs.cab = p.i (cabType); cs.mic = p.i (micType);
    cs.distance = p.pct (micDist); cs.room = p.pct (room);
    cab.process (blk, cs);

    // ---- 6. SPACE: reverb + delay, ducked by the dry vocal ----------------------------
    float* rv[2] = { revBuf.getWritePointer (0), revBuf.getWritePointer (1) };
    float* dl[2] = { dlyBuf.getWritePointer (0), dlyBuf.getWritePointer (1) };
    const bool freezeOn = p.b (freeze) || trig.freeze;
    revOnMix.setTarget (p.b (revOn) ? 1.f : 0.f);
    dlyOnMix.setTarget (p.b (dlyOn) ? 1.f : 0.f);

    if (p.b (revOn) || revOnMix.current > 1.0e-4f)
    {
        ReverbEngine::Settings r;
        r.algo = p.i (revAlgo); r.size = p.pct (revSize); r.decay = p[revDecay];
        const int ps = p.i (revPreSync);
        r.preDelayMs = ps == 0 ? p[revPreDelay]
                               : (float) (std::ldexp (1.0, ps - 7) * 4.0 * 60000.0 / std::max (tr.bpm, 20.0));
        r.damp = p.pct (revDamp); r.modDepth = p.pct (revModDepth); r.modRate = p[revModRate];
        r.lowCut = p[revLowCut]; r.freeze = freezeOn;
        reverb.process (io[0], io[1], rv[0], rv[1], n, r);
    }
    else { juce::FloatVectorOperations::clear (rv[0], n); juce::FloatVectorOperations::clear (rv[1], n); }

    if (p.b (dlyOn) || dlyOnMix.current > 1.0e-4f)
    {
        Delay::Settings d;
        d.sync = p.i (dlySync); d.timeMs = p[dlyTime]; d.feedback = p.pct (dlyFeedback);
        d.hp = p[dlyHP]; d.lp = p[dlyLP]; d.pingPong = p.b (dlyPingPong);
        delay.process (io[0], io[1], dl[0], dl[1], n, d, tr);
    }
    else { juce::FloatVectorOperations::clear (dl[0], n); juce::FloatVectorOperations::clear (dl[1], n); }

    const float duckAmt = p.pct (duck);
    const float revDryG = p.pct (revDry), revWetG = p.pct (revWet) * 1.4f, dlyG = p.pct (dlyMix);
    float tailE = 0.f;
    for (int i = 0; i < n; ++i)
    {
        const float e = duckEnv.process (0.5f * (io[0][i] + io[1][i]));
        const float red = duckAmt * clamp01 ((gainToDb (e) + 45.f) / 35.f);
        const float wetG = 1.f - 0.9f * red;
        const float rm = revOnMix.next() * revWetG * wetG, dm = dlyOnMix.next() * dlyG * wetG;
        // dry level only applies while the reverb is on (so turning it off never mutes the vocal)
        const float dg = 1.f + revOnMix.current * (revDryG - 1.f);
        for (int c = 0; c < 2; ++c)
            io[c][i] = io[c][i] * dg + rv[c][i] * rm + dl[c][i] * dm;
        tailE += rv[0][i] * rv[0][i] * rm * rm;
    }
    {
        const int w = telemetry.tailWrite.load();
        telemetry.tail[w].store (std::sqrt (tailE / (float) n));
        telemetry.tailWrite.store ((w + 1) % Telemetry::kTail);
    }

    // ---- 7. width (mono-safe lows) ------------------------------------------------------
    WidthLimiter::Settings ws;
    ws.width = p.pct (width); ws.monoHz = p[monoFreq]; ws.outDb = p[outGain];
    ws.limiter = p.b (limiter); ws.ceilingDb = p[ceiling];
    widthLim.processWidth (io[0], io[1], n, ws);

    // ---- 8. MIX + PARALLEL -------------------------------------------------------------------
    // MIX crossfades dry -> wet; PARALLEL keeps the dry at full level underneath the wet.
    mixS.setTarget (p.pct (mix));
    parS.setTarget (p.pct (parallel));
    for (int i = 0; i < n; ++i)
    {
        const float m = mixS.next(), pr = parS.next();
        const float dryG = (1.f - m) + pr * m;
        for (int c = 0; c < 2; ++c) io[c][i] = dry[c][i] * dryG + io[c][i] * m;
    }

    // ---- 9. output gain, soft clip, limiter -----------------------------------------------------
    float outPk = 0.f, gr = 0.f;
    widthLim.processOutput (io[0], io[1], n, ws, outPk, gr);

    // ---- 10. bypass (latency compensated, click-free) ------------------------------------------
    bypassMix.setTarget (p.b (bypass) ? 1.f : 0.f);
    if (p.b (bypass) || bypassMix.isSmoothing())
        for (int i = 0; i < n; ++i)
        {
            const float b = bypassMix.next();
            for (int c = 0; c < 2; ++c) io[c][i] += b * (dry[c][i] - io[c][i]);
        }

    telemetry.outPeak.store (std::max (outPk, telemetry.outPeak.load()));
    telemetry.limiterGR.store (gr);
}
