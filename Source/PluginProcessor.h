#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"
#include "MacroEngine.h"
#include "PresetManager.h"
#include "DspChain.h"

//==============================================================================
class TrapStarsProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    TrapStarsProcessor();
    ~TrapStarsProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "TRAP STARS"; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorParameter* getBypassParameter() const override { return raw[tsp::bypass]; }

    //--------------------------------------------------------------------------
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    MacroEngine macros;
    MidiLearn midiLearn;
    PresetManager presets;

    Telemetry& telemetry() { return chain.telemetry; }
    juce::RangedAudioParameter* param (int i) const { return raw[i]; }
    /** base value + macro modulation, normalised (what the DSP actually uses) */
    float effectiveNormalised (int paramIndex) const;
    /** UI "momentary" triggers that are also host-automatable params */
    void setMomentary (int paramIndex, bool down);

private:
    void timerCallback() override;
    void buildParamValues (ParamValues&);

    DspChain chain;
    juce::RangedAudioParameter* raw[tsp::NumParams] {};
    Triggers midiTrig;
    tsdsp::Transport transport;
    double lastPpqEnd = 0.0;
    std::atomic<bool> prepared { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrapStarsProcessor)
};
