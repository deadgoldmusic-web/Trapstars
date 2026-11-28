#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/** TRAP STARS look: dark gunmetal, gold + deep purple accents, chrome knobs
    with glowing ring meters. All vector — crisp on retina at any UI scale. */
namespace tscol
{
    const juce::Colour bg        { 0xff15171b };
    const juce::Colour gunmetal  { 0xff23262c };
    const juce::Colour panel     { 0xff1c1e23 };
    const juce::Colour panelEdge { 0xff343842 };
    const juce::Colour gold      { 0xffe8b64c };
    const juce::Colour goldDim   { 0xff8a6a2a };
    const juce::Colour purple    { 0xff7b3fe4 };
    const juce::Colour purpleDeep{ 0xff3c1673 };
    const juce::Colour text      { 0xffe6e2d8 };
    const juce::Colour textDim   { 0xff8d8a84 };
    const juce::Colour wood      { 0xff5a3420 };
}

class TSLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TSLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getTextButtonFont (juce::TextButton&, int h) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;

    static juce::Font font (float h, bool bold = false);
    /** Section panel with title strip. */
    static void drawPanel (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, bool accentPurple = false);
    // ---- recording-booth surfaces ------------------------------------------
    /** Acoustic wedge foam, alternating tile orientation (draw once, cache). */
    static void drawFoam (juce::Graphics&, juce::Rectangle<float>);
    /** Vertical wooden diffuser slats. */
    static void drawWoodSlats (juce::Graphics&, juce::Rectangle<float>);
    /** Wooden desk edge with a brushed-metal lip. */
    static void drawDesk (juce::Graphics&, juce::Rectangle<float>);
    /** Studio "ON AIR" tally light. */
    static void drawOnAir (juce::Graphics&, juce::Rectangle<float>, float lit01);
    /** Amp-head faceplate with wood trim. */
    static void drawAmpFaceplate (juce::Graphics&, juce::Rectangle<float>, const juce::String& title);
};
