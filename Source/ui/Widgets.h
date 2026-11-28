#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "TSLookAndFeel.h"
#include "../PluginProcessor.h"

//==============================================================================
/** Right-click menu shared by every control: MIDI learn, macro assignment
    (STAR / GRIT / SPACE / DROP with depth), reset to default. */
struct ParamMenu
{
    static void show (TrapStarsProcessor&, int paramIndex, juce::Component* target);
};

class TSSlider : public juce::Slider
{
public:
    TSSlider (TrapStarsProcessor& p, int idx) : proc (p), index (idx) {}
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ParamMenu::show (proc, index, this); return; }
        Slider::mouseDown (e);
    }
private:
    TrapStarsProcessor& proc; int index;
};

/** Chrome knob + caption + value box, bound to one parameter. */
class TSKnob : public juce::Component
{
public:
    enum class Size { Small, Medium, Large };
    TSKnob (TrapStarsProcessor&, int paramIndex, const juce::String& caption, Size = Size::Small, bool bipolar = false);
    void resized() override;
    void paint (juce::Graphics&) override;
    /** called at UI rate: macro modulation ring + optional level glow */
    void refresh();
    std::function<float()> glowSource;
    TSSlider slider;
private:
    TrapStarsProcessor& proc;
    int index;
    juce::String caption;
    Size size;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    float lastMod = -2.f, lastGlow = -1.f;
};

class TSToggle : public juce::ToggleButton
{
public:
    TSToggle (TrapStarsProcessor&, int paramIndex, const juce::String& text);
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ParamMenu::show (proc, index, this); return; }
        ToggleButton::mouseDown (e);
    }
private:
    TrapStarsProcessor& proc; int index;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** Lit push button that latches a bool parameter (e.g. FREEZE, LINK). */
class TSLatchButton : public juce::TextButton
{
public:
    TSLatchButton (TrapStarsProcessor&, int paramIndex, const juce::String& text);
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu()) { ParamMenu::show (proc, index, this); return; }
        TextButton::mouseDown (e);
    }
private:
    TrapStarsProcessor& proc; int index;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

/** Hold-to-engage button (DROP, REPEAT). Shift-click latches. */
class TSMomentary : public juce::TextButton, private juce::AudioProcessorParameter::Listener, private juce::AsyncUpdater
{
public:
    TSMomentary (TrapStarsProcessor&, int paramIndex, const juce::String& text);
    ~TSMomentary() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
private:
    void parameterValueChanged (int, float) override { triggerAsyncUpdate(); }
    void parameterGestureChanged (int, bool) override {}
    void handleAsyncUpdate() override;
    TrapStarsProcessor& proc; int index; bool latched = false;
};

class TSCombo : public juce::Component
{
public:
    TSCombo (TrapStarsProcessor&, int paramIndex, const juce::String& caption);
    void resized() override;
    void paint (juce::Graphics&) override;
    juce::ComboBox box;
private:
    juce::String caption;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

/** Chain-link toggle drawn between PITCH and FORMANT. */
class LinkToggle : public juce::Button
{
public:
    LinkToggle (TrapStarsProcessor&, int paramIndex);
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

//==============================================================================
class LevelMeter : public juce::Component
{
public:
    explicit LevelMeter (juce::String caption) : label (std::move (caption)) {}
    void push (float peak);
    void paint (juce::Graphics&) override;
private:
    juce::String label;
    float level = 0.f, hold = 0.f; int holdFrames = 0;
};

/** Studio ON AIR tally: lights while audio is flowing through the plugin. */
class OnAirLight : public juce::Component, public juce::SettableTooltipClient
{
public:
    void refresh (float outPeak)
    {
        const float target = outPeak > 0.003f ? 1.f : 0.f;               // ~ -50 dBFS
        const float next = target > lit ? std::min (1.f, lit + 0.35f) : std::max (0.f, lit - 0.04f);
        if (std::abs (next - lit) > 0.005f) { lit = next; repaint(); }
    }
    void paint (juce::Graphics& g) override { TSLookAndFeel::drawOnAir (g, getLocalBounds().toFloat().reduced (2.f), lit); }
private:
    float lit = 0.f;
};

/** Detected note -> shifted note, cents bar and a scrolling pitch history. */
class PitchDisplay : public juce::Component
{
public:
    explicit PitchDisplay (TrapStarsProcessor& p) : proc (p) { history.fill ({ 0.f, 0.f }); }
    void refresh();
    void paint (juce::Graphics&) override;
private:
    static juce::String noteName (float hz, float* cents = nullptr);
    TrapStarsProcessor& proc;
    float inHz = 0.f, outHz = 0.f;
    std::array<std::pair<float, float>, 160> history;
    int head = 0;
};

/** Reverb tail envelope visualizer. */
class TailVisualizer : public juce::Component
{
public:
    explicit TailVisualizer (TrapStarsProcessor& p) : proc (p) {}
    void refresh() { repaint(); }
    void paint (juce::Graphics&) override;
private:
    TrapStarsProcessor& proc;
};

/** 16-step chop editor: click/drag to paint steps, playing step glows. */
class StepEditor : public juce::Component
{
public:
    explicit StepEditor (TrapStarsProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void refresh();
private:
    int stepAt (juce::Point<float>) const;
    void setStep (int s, bool on);
    TrapStarsProcessor& proc;
    int playing = -1; bool paintValue = true; int lastPainted = -1;
};
