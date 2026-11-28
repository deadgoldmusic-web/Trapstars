#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace tsp;

TrapStarsProcessor::TrapStarsProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undo, "TRAPSTARS", createLayout()),
      presets (apvts, macros, &undo)
{
    for (int i = 0; i < NumParams; ++i)
    {
        raw[i] = apvts.getParameter (spec (i).id);
        jassert (raw[i] != nullptr);
    }
    apvts.state.setProperty ("version", kStateVersion, nullptr);
    presets.loadMode (modes::Trap);   // TRAP is the out-of-the-box starting chain
    undo.clearUndoHistory();
    startTimerHz (30);
}

TrapStarsProcessor::~TrapStarsProcessor() { stopTimer(); }

bool TrapStarsProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    const auto in  = l.getMainInputChannelSet();
    if (out != juce::AudioChannelSet::stereo()) return false;
    return in == juce::AudioChannelSet::stereo() || in == juce::AudioChannelSet::mono();
}

void TrapStarsProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    prepared = false;
    chain.prepare (sampleRate, samplesPerBlock);
    const int q = (int) raw[quality]->convertFrom0to1 (raw[quality]->getValue());
    const int os = (int) raw[oversampling]->convertFrom0to1 (raw[oversampling]->getValue());
    setLatencySamples (chain.computeLatency (q, os));
    transport.sampleRate = sampleRate;
    prepared = true;
}

void TrapStarsProcessor::buildParamValues (ParamValues& pv)
{
    float norm[NumParams];
    for (int i = 0; i < NumParams; ++i) norm[i] = raw[i]->getValue();

    float macro01[kNumMacros];
    for (int m = 0; m < kNumMacros; ++m) macro01[m] = norm[macroParam[m]];
    macros.apply (norm, macro01);

    auto& tel = chain.telemetry;
    for (int i = 0; i < NumParams; ++i)
    {
        tel.effective[i].store (norm[i], std::memory_order_relaxed);
        pv.v[i] = raw[i]->convertFrom0to1 (norm[i]);
    }
}

void TrapStarsProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    if (! prepared) { buffer.clear(); return; }

    // mono in -> stereo out
    if (getTotalNumInputChannels() == 1 && buffer.getNumChannels() > 1)
        buffer.copyFrom (1, 0, buffer, 0, 0, buffer.getNumSamples());
    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, buffer.getNumSamples());

    // ---- MIDI: melody target, DROP/FREEZE/REPEAT triggers, MIDI learn ----------
    auto& rt = chain.getRetune();
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const int n = m.getNoteNumber();
            if      (n == 36) midiTrig.drop = true;     // C1
            else if (n == 37) midiTrig.freeze = true;   // C#1
            else if (n == 38) midiTrig.repeat = true;   // D1
            else if (n >= 48) rt.noteOn (n);            // C2 and up = pitch target
        }
        else if (m.isNoteOff())
        {
            const int n = m.getNoteNumber();
            if      (n == 36) midiTrig.drop = false;
            else if (n == 37) midiTrig.freeze = false;
            else if (n == 38) midiTrig.repeat = false;
            else              rt.noteOff (n);
        }
        else if (m.isAllNotesOff() || m.isAllSoundOff()) { rt.allNotesOff(); midiTrig = {}; }
        else if (m.isController()) midiLearn.handleCC (m.getControllerNumber(), m.getControllerValue());
    }

    // ---- transport ----------------------------------------------------------------
    transport.playing = false;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto bpm = pos->getBpm()) transport.bpm = *bpm;
            if (auto ts = pos->getTimeSignature()) transport.beatsPerBar = std::max (1, ts->numerator);
            transport.playing = pos->getIsPlaying();
            if (auto ppq = pos->getPpqPosition()) transport.ppq = *ppq;
        }
    if (! transport.playing) transport.ppq = 0.0;

    ParamValues pv;
    buildParamValues (pv);
    chain.process (buffer, pv, transport, midiTrig);
}

void TrapStarsProcessor::timerCallback()
{
    chain.getCab().updateIR();   // IR regeneration happens off the audio thread

    midiLearn.drainPending ([this] (int p, float v)
    {
        raw[p]->beginChangeGesture();
        raw[p]->setValueNotifyingHost (v);
        raw[p]->endChangeGesture();
    });

    if (prepared && chain.getCurrentLatency() != getLatencySamples())
        setLatencySamples (chain.getCurrentLatency());
}

float TrapStarsProcessor::effectiveNormalised (int idx) const
{
    float v = raw[idx]->getValue();
    for (int m = 0; m < kNumMacros; ++m)
        if (const float d = macros.getDepth (m, idx); d != 0.f)
            v += d * raw[macroParam[m]]->getValue();
    return juce::jlimit (0.f, 1.f, v);
}

void TrapStarsProcessor::setMomentary (int paramIndex, bool down)
{
    auto* p = raw[paramIndex];
    p->beginChangeGesture();
    p->setValueNotifyingHost (down ? 1.f : 0.f);
    p->endChangeGesture();
}

//==============================================================================
int TrapStarsProcessor::getNumPrograms()                       { return std::max (1, presets.getPresets().size()); }
int TrapStarsProcessor::getCurrentProgram()                    { return std::max (0, presets.getCurrentIndex()); }
void TrapStarsProcessor::setCurrentProgram (int i)             { presets.load (i); }
const juce::String TrapStarsProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, presets.getPresets().size()) ? presets.getPresets()[i].name : juce::String ("Init");
}

void TrapStarsProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    for (auto id : { MacroEngine::treeId, MidiLearn::treeId })
        if (auto old = state.getChildWithName (id); old.isValid()) state.removeChild (old, nullptr);
    state.appendChild (macros.toTree(), nullptr);
    state.appendChild (midiLearn.toTree(), nullptr);
    state.setProperty ("version", kStateVersion, nullptr);
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void TrapStarsProcessor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName (apvts.state.getType())) return;

    // migrate old sessions: v1 stored "revMix" as a parameter
    if (xml->getIntAttribute ("version", 1) < 2)
        for (auto* e : xml->getChildWithTagNameIterator ("PARAM"))
            if (e->getStringAttribute ("id") == "revMix")
            {
                e->setAttribute ("id", "revWet");
                auto* d = xml->createNewChildElement ("PARAM");
                d->setAttribute ("id", "revDry"); d->setAttribute ("value", 100.0);
                break;
            }

    auto tree = juce::ValueTree::fromXml (*xml);
    macros.fromTree (tree.getChildWithName (MacroEngine::treeId));
    midiLearn.fromTree (tree.getChildWithName (MidiLearn::treeId));
    tree.setProperty ("version", kStateVersion, nullptr);
    apvts.replaceState (tree);

    // APVTS skips a parameter whose cached (snapped) value already equals the stored
    // one, which leaves bool/choice params holding an in-between raw value set by the
    // host (e.g. 0.28). Push every stored value explicitly so recall is always exact.
    for (auto child : tree)
    {
        if (! child.hasType ("PARAM")) continue;
        const int idx = indexOf (child.getProperty ("id").toString());
        if (idx < 0 || ! child.hasProperty ("value")) continue;
        auto* p = raw[idx];
        const float norm = p->convertTo0to1 ((float) child.getProperty ("value"));
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
            p->setValueNotifyingHost (norm);
    }
    undo.clearUndoHistory();
}

juce::AudioProcessorEditor* TrapStarsProcessor::createEditor() { return new TrapStarsEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TrapStarsProcessor(); }
