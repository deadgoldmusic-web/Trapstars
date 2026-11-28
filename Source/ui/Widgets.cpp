#include "Widgets.h"

using namespace juce;
using namespace tsp;

//==============================================================================
void ParamMenu::show (TrapStarsProcessor& proc, int index, Component* target)
{
    PopupMenu m;
    m.addSectionHeader (spec (index).name);

    const int cc = proc.midiLearn.ccFor (index);
    if (proc.midiLearn.getLearning() == index) m.addItem (1, "Cancel MIDI Learn");
    else                                       m.addItem (1, "MIDI Learn");
    if (cc >= 0) m.addItem (2, "Forget MIDI CC " + String (cc));

    bool isMacro = false;
    for (int k = 0; k < kNumMacros; ++k) isMacro |= index == macroParam[k];
    if (! isMacro)
    {
        m.addSeparator();
        static const float depths[] = { 1.f, 0.5f, 0.25f, -0.25f, -0.5f, -1.f };
        for (int mac = 0; mac < kNumMacros; ++mac)
        {
            PopupMenu sub;
            const float cur = proc.macros.getDepth (mac, index);
            for (int d = 0; d < 6; ++d)
                sub.addItem (100 + mac * 10 + d, (depths[d] > 0 ? "+" : "") + String ((int) (depths[d] * 100)) + " %",
                             true, std::abs (cur - depths[d]) < 1.0e-3f);
            if (cur != 0.f) { sub.addSeparator(); sub.addItem (100 + mac * 10 + 9, "Remove"); }
            m.addSubMenu (String ("Map to ") + macroName (mac) + (cur != 0.f ? "  (" + String ((int) (cur * 100)) + "%)" : String()), sub);
        }
    }
    m.addSeparator();
    m.addItem (3, "Reset to default");

    m.showMenuAsync (PopupMenu::Options().withTargetComponent (target),
        [&proc, index] (int r)
        {
            static const float depths[] = { 1.f, 0.5f, 0.25f, -0.25f, -0.5f, -1.f };
            if (r == 1) { if (proc.midiLearn.getLearning() == index) proc.midiLearn.cancelLearning(); else proc.midiLearn.startLearning (index); }
            else if (r == 2) proc.midiLearn.forget (index);
            else if (r == 3)
            {
                auto* p = proc.param (index);
                p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture();
            }
            else if (r >= 100)
            {
                const int mac = (r - 100) / 10, d = (r - 100) % 10;
                if (d == 9) proc.macros.remove (mac, index);
                else        proc.macros.assign (mac, index, depths[d]);
            }
        });
}

//==============================================================================
TSKnob::TSKnob (TrapStarsProcessor& p, int idx, const String& cap, Size s, bool bipolar)
    : slider (p, idx), proc (p), index (idx), caption (cap), size (s)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, s == Size::Large ? 20 : 16);
    slider.setVelocityBasedMode (false);
    slider.setDoubleClickReturnValue (true, (double) spec (idx).def);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setPopupMenuEnabled (false);
    addAndMakeVisible (slider);
    att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, spec (idx).id, slider);
    slider.setDoubleClickReturnValue (true, (double) spec (idx).def);
    slider.setTooltip (String (spec (idx).name) + " - right-click: MIDI learn / map to macro");
}

void TSKnob::resized()
{
    auto r = getLocalBounds();
    const int capH = size == Size::Large ? 22 : 16;
    r.removeFromTop (capH);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, juce::jmin (80, getWidth() - 8), size == Size::Large ? 20 : 16);
    slider.setBounds (r);
}

void TSKnob::paint (Graphics& g)
{
    const int capH = size == Size::Large ? 22 : 16;
    g.setFont (TSLookAndFeel::font (size == Size::Large ? 17.f : size == Size::Medium ? 13.f : 11.5f, true));
    const bool learning = proc.midiLearn.getLearning() == index;
    g.setColour (learning ? tscol::purple.brighter (0.5f) : (size == Size::Large ? tscol::gold : tscol::text));
    g.drawText (learning ? "LEARN..." : caption.toUpperCase(), getLocalBounds().removeFromTop (capH), Justification::centred);
}

void TSKnob::refresh()
{
    const float mod = proc.effectiveNormalised (index);
    const float glow = glowSource ? glowSource() : 0.f;
    if (std::abs (mod - lastMod) > 0.002f || std::abs (glow - lastGlow) > 0.01f)
    {
        lastMod = mod; lastGlow = glow;
        slider.getProperties().set ("mod", mod);
        slider.getProperties().set ("glow", glow);
        slider.repaint();
    }
    if (proc.midiLearn.getLearning() == index || getProperties()["wasLearning"])
    {
        getProperties().set ("wasLearning", proc.midiLearn.getLearning() == index);
        repaint();
    }
}

//==============================================================================
TSToggle::TSToggle (TrapStarsProcessor& p, int idx, const String& label) : ToggleButton (label), proc (p), index (idx)
{
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, spec (idx).id, *this);
    setTooltip (spec (idx).name);
}

TSLatchButton::TSLatchButton (TrapStarsProcessor& p, int idx, const String& label) : TextButton (label), proc (p), index (idx)
{
    setClickingTogglesState (true);
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, spec (idx).id, *this);
}

TSMomentary::TSMomentary (TrapStarsProcessor& p, int idx, const String& label) : TextButton (label), proc (p), index (idx)
{
    proc.param (index)->addListener (this);
    setTooltip ("Hold to engage, Shift-click to latch. Also MIDI-triggerable.");
    handleAsyncUpdate();
}
TSMomentary::~TSMomentary() { proc.param (index)->removeListener (this); }

void TSMomentary::mouseDown (const MouseEvent& e)
{
    if (e.mods.isPopupMenu()) { ParamMenu::show (proc, index, this); return; }
    if (e.mods.isShiftDown()) { latched = ! latched; proc.setMomentary (index, latched); return; }
    latched = false;
    proc.setMomentary (index, true);
}
void TSMomentary::mouseUp (const MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isShiftDown() || latched) return;
    proc.setMomentary (index, false);
}
void TSMomentary::handleAsyncUpdate() { setToggleState (proc.param (index)->getValue() > 0.5f, dontSendNotification); }

//==============================================================================
TSCombo::TSCombo (TrapStarsProcessor& p, int idx, const String& cap) : caption (cap)
{
    auto choices = choicesFor (spec (idx));
    if (spec (idx).type == Type::Int)
        for (int v = (int) spec (idx).min; v <= (int) spec (idx).max; ++v) choices.add (String (v));
    box.addItemList (choices, 1);
    box.setJustificationType (Justification::centred);
    addAndMakeVisible (box);
    att = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment> (p.apvts, spec (idx).id, box);
}
void TSCombo::resized() { auto r = getLocalBounds(); if (caption.isNotEmpty()) r.removeFromTop (16); box.setBounds (r.withSizeKeepingCentre (r.getWidth(), jmin (26, r.getHeight()))); }
void TSCombo::paint (Graphics& g)
{
    if (caption.isEmpty()) return;
    g.setColour (tscol::textDim); g.setFont (TSLookAndFeel::font (11.5f, true));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (16), Justification::centred);
}

//==============================================================================
LinkToggle::LinkToggle (TrapStarsProcessor& p, int idx) : Button ("link")
{
    setClickingTogglesState (true);
    att = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, spec (idx).id, *this);
    setTooltip ("LINK: formant follows pitch (chipmunk / demon)");
}
void LinkToggle::paintButton (Graphics& g, bool over, bool)
{
    auto r = getLocalBounds().toFloat().reduced (4.f);
    const bool on = getToggleState();
    const auto col = on ? tscol::gold : (over ? tscol::goldDim : tscol::panelEdge.brighter (0.3f));
    const float w = r.getWidth() * 0.42f, h = r.getHeight() * 0.34f;
    const float gap = on ? -w * 0.18f : w * 0.12f;        // links overlap when engaged
    auto left  = Rectangle<float> (w, h).withCentre ({ r.getCentreX() - w * 0.5f - gap * 0.5f, r.getCentreY() });
    auto right = Rectangle<float> (w, h).withCentre ({ r.getCentreX() + w * 0.5f + gap * 0.5f, r.getCentreY() });
    if (on) { g.setColour (tscol::gold.withAlpha (0.25f)); g.fillRoundedRectangle (r, 8.f); }
    g.setColour (col);
    g.drawRoundedRectangle (left, h * 0.5f, 3.f);
    g.drawRoundedRectangle (right, h * 0.5f, 3.f);
    g.setFont (TSLookAndFeel::font (10.f, true));
    g.drawText ("LINK", r.removeFromBottom (12.f), Justification::centred);
}

//==============================================================================
void LevelMeter::push (float peak)
{
    level = std::max (peak, level * 0.86f);
    if (peak >= hold) { hold = peak; holdFrames = 45; } else if (--holdFrames < 0) hold *= 0.95f;
    repaint();
}
void LevelMeter::paint (Graphics& g)
{
    // studio LED ladder: green -> amber -> red, peak-hold segment
    auto r = getLocalBounds().toFloat();
    auto cap = r.removeFromBottom (14.f);
    g.setColour (tscol::textDim); g.setFont (TSLookAndFeel::font (10.f, true));
    g.drawText (label, cap, Justification::centred);
    auto bar = r.reduced (jmax (2.f, r.getWidth() * 0.22f), 2.f);
    g.setColour (Colour (0xff070708)); g.fillRoundedRectangle (bar, 3.f);
    g.setColour (Colour (0xff2b2d32)); g.drawRoundedRectangle (bar, 3.f, 1.f);
    const int n = 24;
    auto inner = bar.reduced (3.f);
    const float segH = inner.getHeight() / (float) n;
    const float levelDb = Decibels::gainToDecibels (level, -60.f), holdDb = Decibels::gainToDecibels (hold, -60.f);
    for (int i = 0; i < n; ++i)
    {
        const float segDb = jmap ((float) i, 0.f, (float) (n - 1), -54.f, 3.f);
        auto seg = Rectangle<float> (inner.getX(), inner.getBottom() - (float) (i + 1) * segH, inner.getWidth(), segH).reduced (0.f, 1.f);
        const Colour c = segDb > -3.f ? Colour (0xffff3b2a) : segDb > -12.f ? Colour (0xffffb534) : Colour (0xff42e07a);
        const bool on = segDb <= levelDb;
        const bool pk = std::abs (segDb - holdDb) < 60.f / (float) n && holdDb > -59.f;
        if (on || pk)
        {
            g.setColour (c.withAlpha (0.25f)); g.fillRoundedRectangle (seg.expanded (1.5f), 2.f);
            g.setColour (c);
        }
        else g.setColour (c.withAlpha (0.08f));
        g.fillRoundedRectangle (seg, 1.5f);
    }
}

//==============================================================================
String PitchDisplay::noteName (float hz, float* cents)
{
    if (hz <= 20.f) return "--";
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float midi = 69.f + 12.f * std::log2 (hz / 440.f);
    const int n = (int) std::round (midi);
    if (cents) *cents = (midi - (float) n) * 100.f;
    return String (names[((n % 12) + 12) % 12]) + String (n / 12 - 1);
}

void PitchDisplay::refresh()
{
    auto& t = proc.telemetry();
    inHz = t.detectedHz.load(); outHz = t.shiftedHz.load();
    history[(size_t) head] = { inHz, outHz };
    head = (head + 1) % (int) history.size();
    repaint();
}

void PitchDisplay::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0e0f12)); g.fillRoundedRectangle (r, 8.f);
    g.setColour (tscol::panelEdge); g.drawRoundedRectangle (r.reduced (0.5f), 8.f, 1.f);

    // history graph (log pitch)
    auto graph = r.reduced (8.f);
    auto toY = [&] (float hz) { const float m = 69.f + 12.f * std::log2 (std::max (hz, 30.f) / 440.f); return jmap (jlimit (24.f, 96.f, m), 24.f, 96.f, graph.getBottom(), graph.getY()); };
    for (int pass = 0; pass < 2; ++pass)
    {
        Path p; bool started = false;
        for (size_t i = 0; i < history.size(); ++i)
        {
            const auto& h = history[(size_t) ((head + (int) i) % (int) history.size())];
            const float hz = pass == 0 ? h.first : h.second;
            const float x = graph.getX() + graph.getWidth() * (float) i / (float) (history.size() - 1);
            if (hz <= 0.f) { started = false; continue; }
            if (! started) { p.startNewSubPath (x, toY (hz)); started = true; } else p.lineTo (x, toY (hz));
        }
        g.setColour (pass == 0 ? tscol::textDim.withAlpha (0.6f) : tscol::gold.withAlpha (0.85f));
        g.strokePath (p, PathStrokeType (pass == 0 ? 1.2f : 2.f));
    }

    // note readout
    float cIn = 0.f, cOut = 0.f;
    const auto nIn = noteName (inHz, &cIn), nOut = noteName (outHz, &cOut);
    auto txt = r.reduced (14.f, 6.f);
    g.setFont (TSLookAndFeel::font (12.f, true)); g.setColour (tscol::textDim);
    g.drawText ("DETECTED", txt.removeFromLeft (txt.getWidth() * 0.5f).removeFromTop (16.f), Justification::centredLeft);
    g.drawText ("SHIFTED", txt.removeFromTop (16.f), Justification::centredRight);
    auto big = r.reduced (14.f, 0.f).withTrimmedTop (20.f);
    g.setFont (TSLookAndFeel::font (28.f, true));
    g.setColour (tscol::text);
    g.drawText (nIn, big.removeFromLeft (big.getWidth() * 0.4f), Justification::centredLeft);
    g.setColour (tscol::gold);
    g.drawText (nOut, big.removeFromRight (big.getWidth() * 0.66f), Justification::centredRight);
    g.setColour (tscol::purple.brighter (0.4f));
    g.setFont (TSLookAndFeel::font (22.f, true));
    g.drawText (String (CharPointer_UTF8 ("\xe2\x86\x92")), big, Justification::centred);
    if (inHz > 0.f)
    {
        g.setFont (TSLookAndFeel::font (11.f)); g.setColour (tscol::textDim);
        g.drawText ((cIn >= 0 ? "+" : "") + String ((int) cIn) + " ct", r.reduced (14.f, 6.f).removeFromBottom (14.f), Justification::centredLeft);
    }
}

//==============================================================================
void TailVisualizer::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (Colour (0xff0e0f12)); g.fillRoundedRectangle (r, 8.f);
    auto& t = proc.telemetry();
    const int w = t.tailWrite.load();
    Path p; p.startNewSubPath (r.getX(), r.getBottom());
    for (int i = 0; i < Telemetry::kTail; ++i)
    {
        const float v = t.tail[(w + i) % Telemetry::kTail].load();
        const float db = Decibels::gainToDecibels (v, -60.f);
        const float y = jmap (db, -60.f, -6.f, r.getBottom() - 2.f, r.getY() + 4.f);
        p.lineTo (r.getX() + r.getWidth() * (float) i / (float) (Telemetry::kTail - 1), jlimit (r.getY(), r.getBottom(), y));
    }
    p.lineTo (r.getRight(), r.getBottom()); p.closeSubPath();
    ColourGradient grad (tscol::gold.withAlpha (0.8f), 0, r.getY(), tscol::purpleDeep.withAlpha (0.6f), 0, r.getBottom(), false);
    g.setGradientFill (grad); g.fillPath (p);
    g.setColour (tscol::gold); g.strokePath (p, PathStrokeType (1.2f));
    g.setColour (tscol::textDim); g.setFont (TSLookAndFeel::font (10.f, true));
    g.drawText ("TAIL", r.reduced (8.f, 4.f), Justification::topLeft);
    if (proc.param (freeze)->getValue() > 0.5f)
    {
        g.setColour (tscol::purple.brighter (0.5f));
        g.drawText ("FROZEN", r.reduced (8.f, 4.f), Justification::topRight);
    }
}

//==============================================================================
int StepEditor::stepAt (Point<float> p) const { return jlimit (0, 15, (int) (p.x / ((float) getWidth() / 16.f))); }

void StepEditor::setStep (int s, bool on)
{
    auto* p = proc.param (step1 + s);
    p->beginChangeGesture(); p->setValueNotifyingHost (on ? 1.f : 0.f); p->endChangeGesture();
    repaint();
}
void StepEditor::mouseDown (const MouseEvent& e)
{
    const int s = stepAt (e.position);
    if (e.mods.isPopupMenu()) { ParamMenu::show (proc, step1 + s, this); return; }
    paintValue = proc.param (step1 + s)->getValue() < 0.5f;
    lastPainted = s; setStep (s, paintValue);
}
void StepEditor::mouseDrag (const MouseEvent& e)
{
    const int s = stepAt (e.position);
    if (s != lastPainted) { lastPainted = s; setStep (s, paintValue); }
}
void StepEditor::refresh()
{
    const int s = proc.param (gateOn)->getValue() > 0.5f ? proc.telemetry().step.load() : -1;
    playing = s;
    repaint();   // also picks up automated step changes
}
void StepEditor::paint (Graphics& g)
{
    const float cw = (float) getWidth() / 16.f;
    for (int s = 0; s < 16; ++s)
    {
        auto cell = Rectangle<float> (cw * (float) s, 0.f, cw, (float) getHeight()).reduced (3.f);
        const bool on = proc.param (step1 + s)->getValue() > 0.5f;
        const bool now = s == playing;
        if (on)
        {
            ColourGradient grad (tscol::gold, cell.getX(), cell.getY(), tscol::goldDim, cell.getX(), cell.getBottom(), false);
            g.setGradientFill (grad);
        }
        else g.setColour (s % 4 == 0 ? Colour (0xff2a2d34) : Colour (0xff202227));
        g.fillRoundedRectangle (cell, 4.f);
        if (now)
        {
            g.setColour (tscol::purple.withAlpha (0.5f)); g.fillRoundedRectangle (cell.expanded (2.f), 5.f);
            g.setColour (tscol::purple.brighter (0.6f)); g.drawRoundedRectangle (cell, 4.f, 2.f);
        }
        g.setColour (on ? Colours::black.withAlpha (0.6f) : tscol::textDim);
        g.setFont (TSLookAndFeel::font (10.f, true));
        g.drawText (String (s + 1), cell.removeFromBottom (14.f), Justification::centred);
    }
}
