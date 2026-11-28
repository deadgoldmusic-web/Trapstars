#include "TSLookAndFeel.h"

using namespace juce;

TSLookAndFeel::TSLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, tscol::bg);
    setColour (Slider::textBoxTextColourId, tscol::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
    setColour (Slider::textBoxBackgroundColourId, Colours::transparentBlack);
    setColour (Label::textColourId, tscol::text);
    setColour (ComboBox::backgroundColourId, tscol::gunmetal);
    setColour (ComboBox::textColourId, tscol::text);
    setColour (ComboBox::outlineColourId, tscol::panelEdge);
    setColour (ComboBox::arrowColourId, tscol::gold);
    setColour (PopupMenu::backgroundColourId, Colour (0xff1a1c21));
    setColour (PopupMenu::textColourId, tscol::text);
    setColour (PopupMenu::highlightedBackgroundColourId, tscol::purpleDeep);
    setColour (PopupMenu::highlightedTextColourId, tscol::gold);
    setColour (PopupMenu::headerTextColourId, tscol::gold);
    setColour (TextButton::buttonColourId, tscol::gunmetal);
    setColour (TextButton::buttonOnColourId, tscol::purple);
    setColour (TextButton::textColourOffId, tscol::text);
    setColour (TextButton::textColourOnId, Colours::white);
    setColour (ListBox::backgroundColourId, tscol::panel);
    setColour (TextEditor::backgroundColourId, tscol::gunmetal);
    setColour (TextEditor::textColourId, tscol::text);
    setColour (TextEditor::outlineColourId, tscol::panelEdge);
    setColour (TextEditor::focusedOutlineColourId, tscol::gold);
    setColour (AlertWindow::backgroundColourId, tscol::panel);
    setColour (AlertWindow::textColourId, tscol::text);
    setColour (ScrollBar::thumbColourId, tscol::goldDim);
}

Font TSLookAndFeel::font (float h, bool bold)
{
    return Font (FontOptions (Font::getDefaultSansSerifFontName(), h, bold ? Font::bold : Font::plain));
}

Font TSLookAndFeel::getComboBoxFont (ComboBox&)         { return font (13.f, true); }
Font TSLookAndFeel::getPopupMenuFont()                   { return font (14.f); }
Font TSLookAndFeel::getTextButtonFont (TextButton&, int h) { return font (jmin (14.f, h * 0.5f), true); }

Label* TSLookAndFeel::createSliderTextBox (Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox (s);
    l->setFont (font (12.f));
    l->setColour (Label::textColourId, tscol::textDim);
    l->setColour (Label::outlineWhenEditingColourId, tscol::gold);
    return l;
}

//------------------------------------------------------------------------------
void TSLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float a0, float a1, Slider& s)
{
    auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const float size = jmin (bounds.getWidth(), bounds.getHeight());
    auto r = bounds.withSizeKeepingCentre (size, size);
    const auto c = r.getCentre();
    const float ringW = jmax (3.f, size * 0.07f);
    const float ringR = size * 0.5f - ringW * 0.5f;
    const float bodyR = ringR - ringW * 1.3f;
    const float angle = a0 + pos * (a1 - a0);

    const float mod  = (float) s.getProperties().getWithDefault ("mod", -1.0);   // effective value after macros
    const float glow = (float) s.getProperties().getWithDefault ("glow", 0.0);   // signal level ring meter
    const bool  bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const bool  enabled = s.isEnabled();

    // ring track
    Path track; track.addCentredArc (c.x, c.y, ringR, ringR, 0.f, a0, a1, true);
    g.setColour (Colour (0xff0d0e10));
    g.strokePath (track, PathStrokeType (ringW, PathStrokeType::curved, PathStrokeType::rounded));

    // glowing value arc
    const float from = bipolar ? (a0 + a1) * 0.5f : a0;
    Path val; val.addCentredArc (c.x, c.y, ringR, ringR, 0.f, jmin (from, angle), jmax (from, angle), true);
    const auto gold = enabled ? tscol::gold : tscol::goldDim.withAlpha (0.5f);
    const float glowAlpha = 0.18f + 0.5f * jlimit (0.f, 1.f, glow);
    for (int i = 3; i >= 1; --i)
    {
        g.setColour (gold.withAlpha (glowAlpha / (float) i));
        g.strokePath (val, PathStrokeType (ringW + (float) i * ringW * 0.8f, PathStrokeType::curved, PathStrokeType::rounded));
    }
    g.setColour (gold);
    g.strokePath (val, PathStrokeType (ringW * 0.8f, PathStrokeType::curved, PathStrokeType::rounded));

    // macro modulation (purple) from base value to effective value
    if (mod >= 0.f && std::abs (mod - pos) > 0.002f)
    {
        const float am = a0 + mod * (a1 - a0);
        Path mp; mp.addCentredArc (c.x, c.y, ringR - ringW * 1.05f, ringR - ringW * 1.05f, 0.f, jmin (angle, am), jmax (angle, am), true);
        g.setColour (tscol::purple.withAlpha (0.45f));
        g.strokePath (mp, PathStrokeType (ringW * 1.4f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (tscol::purple.brighter (0.4f));
        g.strokePath (mp, PathStrokeType (ringW * 0.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    // chrome body
    g.setColour (Colours::black.withAlpha (0.55f));
    g.fillEllipse (Rectangle<float> (bodyR * 2.f, bodyR * 2.f).withCentre (c.translated (0.f, size * 0.03f)));
    ColourGradient chrome (Colour (0xfff2f3f5), c.x - bodyR * 0.6f, c.y - bodyR,
                           Colour (0xff3b3e45), c.x + bodyR * 0.5f, c.y + bodyR, true);
    chrome.addColour (0.45, Colour (0xff9da2ab));
    chrome.addColour (0.7,  Colour (0xff5d616a));
    g.setGradientFill (chrome);
    g.fillEllipse (Rectangle<float> (bodyR * 2.f, bodyR * 2.f).withCentre (c));

    // knurled edge
    g.setColour (Colours::black.withAlpha (0.25f));
    const int teeth = size > 90 ? 48 : 28;
    for (int i = 0; i < teeth; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / (float) teeth;
        g.drawLine (c.x + std::sin (a) * bodyR * 0.86f, c.y - std::cos (a) * bodyR * 0.86f,
                    c.x + std::sin (a) * bodyR, c.y - std::cos (a) * bodyR, 1.f);
    }
    // cap
    const float capR = bodyR * 0.72f;
    ColourGradient cap (Colour (0xff4a4e57), c.x, c.y - capR, Colour (0xff1d1f24), c.x, c.y + capR, false);
    g.setGradientFill (cap);
    g.fillEllipse (Rectangle<float> (capR * 2.f, capR * 2.f).withCentre (c));
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (Rectangle<float> (capR * 2.f, capR * 2.f).withCentre (c), 1.f);

    // pointer
    Path p;
    const float pw = jmax (2.f, size * 0.035f);
    p.addRoundedRectangle (-pw * 0.5f, -capR * 0.95f, pw, capR * 0.5f, pw * 0.5f);
    g.setColour (enabled ? tscol::gold : tscol::textDim);
    g.fillPath (p, AffineTransform::rotation (angle).translated (c));
}

void TSLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                      Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearHorizontal && style != Slider::LinearVertical)
        return LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, 0, 0, style, s);
    const bool horiz = style == Slider::LinearHorizontal;
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto track = horiz ? r.withSizeKeepingCentre (r.getWidth(), 6.f) : r.withSizeKeepingCentre (6.f, r.getHeight());
    g.setColour (Colour (0xff0d0e10)); g.fillRoundedRectangle (track, 3.f);
    auto fill = horiz ? track.withRight (pos) : track.withTop (pos);
    g.setColour (tscol::gold.withAlpha (0.3f)); g.fillRoundedRectangle (fill.expanded (2.f), 4.f);
    g.setColour (tscol::gold); g.fillRoundedRectangle (fill, 3.f);
    auto thumb = horiz ? Rectangle<float> (12.f, 18.f).withCentre ({ pos, r.getCentreY() })
                       : Rectangle<float> (18.f, 12.f).withCentre ({ r.getCentreX(), pos });
    ColourGradient chrome (Colour (0xffe9ebee), thumb.getX(), thumb.getY(), Colour (0xff4a4e57), thumb.getRight(), thumb.getBottom(), false);
    g.setGradientFill (chrome); g.fillRoundedRectangle (thumb, 3.f);
}

void TSLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const bool on = b.getToggleState();
    const float corner = jmin (6.f, r.getHeight() * 0.3f);
    if (on)
    {
        g.setColour (tscol::purple.withAlpha (0.35f)); g.fillRoundedRectangle (r.expanded (1.f), corner + 1.f);
        ColourGradient grad (tscol::purple.brighter (0.2f), r.getX(), r.getY(), tscol::purpleDeep, r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
    }
    else
    {
        ColourGradient grad (Colour (0xff30343b), r.getX(), r.getY(), Colour (0xff1e2025), r.getX(), r.getBottom(), false);
        g.setGradientFill (grad);
    }
    g.fillRoundedRectangle (r, corner);
    g.setColour (on ? tscol::gold.withAlpha (0.9f) : (over ? tscol::gold.withAlpha (0.6f) : tscol::panelEdge));
    g.drawRoundedRectangle (r, corner, down ? 2.f : 1.f);
}

void TSLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? tscol::gold : tscol::text);
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (4, 2), Justification::centred, 1);
}

void TSLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    auto led = Rectangle<float> (12.f, 12.f).withCentre ({ r.getX() + 9.f, r.getCentreY() });
    if (on)
    {
        g.setColour (tscol::gold.withAlpha (0.35f)); g.fillEllipse (led.expanded (4.f));
        g.setColour (tscol::gold); g.fillEllipse (led);
    }
    else
    {
        g.setColour (Colour (0xff0d0e10)); g.fillEllipse (led);
        g.setColour (over ? tscol::goldDim : tscol::panelEdge); g.drawEllipse (led, 1.2f);
    }
    g.setColour (on ? tscol::text : tscol::textDim);
    g.setFont (font (13.f, true));
    g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (22.f).toNearestInt(), Justification::centredLeft, 1);
}

void TSLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& cb)
{
    auto r = Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
    ColourGradient grad (Colour (0xff2c2f36), 0, 0, Colour (0xff1b1d21), 0, (float) h, false);
    g.setGradientFill (grad); g.fillRoundedRectangle (r, 5.f);
    g.setColour (cb.hasKeyboardFocus (false) ? tscol::gold : tscol::panelEdge);
    g.drawRoundedRectangle (r, 5.f, 1.f);
    Path arrow;
    const float ax = (float) w - 14.f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.f, ay - 2.f, ax + 4.f, ay - 2.f, ax, ay + 3.f);
    g.setColour (tscol::gold); g.fillPath (arrow);
}

//------------------------------------------------------------------------------
void TSLookAndFeel::drawPanel (Graphics& g, Rectangle<float> r, const String& title, bool accentPurple)
{
    // booth window: walnut frame, dark tinted glass, masking-tape label
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (r.translated (0.f, 3.f).expanded (1.f), 9.f);

    ColourGradient frame (Colour (0xff5b3a24), r.getX(), r.getY(), Colour (0xff2e1c10), r.getX(), r.getBottom(), false);
    g.setGradientFill (frame);
    g.fillRoundedRectangle (r, 9.f);
    g.setColour (Colour (0xff7a5233).withAlpha (0.6f));
    g.drawRoundedRectangle (r.reduced (0.5f), 9.f, 1.f);

    auto glass = r.reduced (5.f);
    ColourGradient tint (Colour (0xc2101317), glass.getX(), glass.getY(), Colour (0xd6090a0c), glass.getX(), glass.getBottom(), false);
    g.setGradientFill (tint);
    g.fillRoundedRectangle (glass, 6.f);
    // glass reflection streak
    {
        Graphics::ScopedSaveState ss (g);
        Path clip; clip.addRoundedRectangle (glass, 6.f);
        g.reduceClipRegion (clip);
        Path streak;
        const float x0 = glass.getX() + glass.getWidth() * 0.62f;
        streak.addQuadrilateral (x0, glass.getY(), x0 + 70.f, glass.getY(),
                                 x0 - glass.getHeight() * 0.5f + 70.f, glass.getBottom(), x0 - glass.getHeight() * 0.5f, glass.getBottom());
        g.setColour (Colours::white.withAlpha (0.025f));
        g.fillPath (streak);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (glass.reduced (0.5f), 6.f, 1.5f);   // inner shadow
    }

    if (title.isNotEmpty())
    {
        auto f = font (11.5f, true);
        const float tw = GlyphArrangement::getStringWidth (f, title.toUpperCase()) + 22.f;
        auto tape = Rectangle<float> (glass.getX() + 10.f, glass.getY() - 3.f, tw, 18.f);
        Graphics::ScopedSaveState ss (g);
        g.addTransform (AffineTransform::rotation (-0.012f, tape.getCentreX(), tape.getCentreY()));
        g.setColour (Colours::black.withAlpha (0.3f));
        g.fillRect (tape.translated (1.f, 1.5f));
        Path tp;   // torn tape ends
        tp.startNewSubPath (tape.getX(), tape.getY());
        tp.lineTo (tape.getRight(), tape.getY());
        for (int i = 0; i <= 4; ++i) tp.lineTo (tape.getRight() + ((i & 1) ? -2.f : 0.f), tape.getY() + tape.getHeight() * (float) i / 4.f);
        tp.lineTo (tape.getX(), tape.getBottom());
        for (int i = 4; i >= 0; --i) tp.lineTo (tape.getX() + ((i & 1) ? 2.f : 0.f), tape.getY() + tape.getHeight() * (float) i / 4.f);
        tp.closeSubPath();
        g.setColour (Colour (0xffe8dfc6));
        g.fillPath (tp);
        g.setColour (accentPurple ? Colour (0xff4a1f8a) : Colour (0xff1d1a16));
        g.setFont (f);
        g.drawText (title.toUpperCase(), tape, Justification::centred);
    }
}

void TSLookAndFeel::drawFoam (Graphics& g, Rectangle<float> area)
{
    g.setColour (Colour (0xff121316));
    g.fillRect (area);
    const float tile = 50.f;
    const int ridges = 4;
    for (float ty = area.getY(); ty < area.getBottom(); ty += tile)
        for (float tx = area.getX(); tx < area.getRight(); tx += tile)
        {
            const bool horiz = ((int) ((tx - area.getX()) / tile) + (int) ((ty - area.getY()) / tile)) % 2 == 0;
            const float step = tile / (float) ridges;
            for (int k = 0; k < ridges; ++k)
            {
                Rectangle<float> wedge = horiz ? Rectangle<float> (tx, ty + k * step, tile, step)
                                               : Rectangle<float> (tx + k * step, ty, step, tile);
                wedge = wedge.reduced (horiz ? 0.6f : 0.f, horiz ? 0.f : 0.6f);
                // lit face (towards the ceiling light) then shadow face
                ColourGradient cg (Colour (0xff3e4047), wedge.getX(), wedge.getY(),
                                   Colour (0xff0b0c0e), horiz ? wedge.getX() : wedge.getRight(), horiz ? wedge.getBottom() : wedge.getY(), false);
                cg.addColour (0.45, Colour (0xff292b31));
                cg.addColour (0.55, Colour (0xff151619));
                g.setGradientFill (cg);
                g.fillRect (wedge);
            }
            g.setColour (Colours::black.withAlpha (0.55f));
            g.drawRect (Rectangle<float> (tx, ty, tile, tile), 0.8f);
        }
    // warm ceiling light falloff
    ColourGradient light (Colour (0xffffc977).withAlpha (0.10f), area.getCentreX(), area.getY() - 40.f,
                          Colours::transparentBlack, area.getCentreX(), area.getBottom(), true);
    g.setGradientFill (light);
    g.fillRect (area);
    ColourGradient vignette (Colours::transparentBlack, area.getCentreX(), area.getCentreY(),
                             Colours::black.withAlpha (0.55f), area.getX(), area.getY(), true);
    g.setGradientFill (vignette);
    g.fillRect (area);
}

void TSLookAndFeel::drawWoodSlats (Graphics& g, Rectangle<float> r)
{
    g.setColour (Colour (0xff0c0907));
    g.fillRect (r);
    const float slat = 22.f, gap = 4.f;
    Random rnd (11);
    for (float x = r.getX(); x < r.getRight(); x += slat + gap)
    {
        auto s = Rectangle<float> (x, r.getY(), slat, r.getHeight());
        const float tone = 0.85f + 0.3f * rnd.nextFloat();
        ColourGradient wood (Colour (0xff6b4428).withMultipliedBrightness (tone), s.getX(), s.getY(),
                             Colour (0xff3a2414).withMultipliedBrightness (tone), s.getRight(), s.getY(), false);
        wood.addColour (0.3, Colour (0xff7d5131).withMultipliedBrightness (tone));
        g.setGradientFill (wood);
        g.fillRect (s);
        g.setColour (Colours::black.withAlpha (0.15f));
        for (int i = 0; i < 5; ++i)
        {
            const float gx = s.getX() + 2.f + rnd.nextFloat() * (slat - 4.f);
            g.drawLine (gx, s.getY(), gx + rnd.nextFloat() * 2.f - 1.f, s.getBottom(), 0.6f);
        }
    }
    // dim the slats so the header controls read clearly
    g.setColour (Colours::black.withAlpha (0.45f));
    g.fillRect (r);
    ColourGradient top (Colour (0xffffc977).withAlpha (0.12f), r.getCentreX(), r.getY(), Colours::transparentBlack, r.getCentreX(), r.getBottom(), false);
    g.setGradientFill (top);
    g.fillRect (r);
}

void TSLookAndFeel::drawDesk (Graphics& g, Rectangle<float> r)
{
    ColourGradient wood (Colour (0xff5a3820), r.getX(), r.getY(), Colour (0xff24160c), r.getX(), r.getBottom(), false);
    g.setGradientFill (wood);
    g.fillRect (r);
    Random rnd (3);
    g.setColour (Colours::black.withAlpha (0.18f));
    for (int i = 0; i < 30; ++i)
    {
        const float yy = r.getY() + 6.f + rnd.nextFloat() * (r.getHeight() - 6.f);
        Path grain; grain.startNewSubPath (r.getX(), yy);
        grain.cubicTo (r.getX() + r.getWidth() * 0.3f, yy + rnd.nextFloat() * 4 - 2, r.getX() + r.getWidth() * 0.7f, yy + rnd.nextFloat() * 4 - 2, r.getRight(), yy);
        g.strokePath (grain, PathStrokeType (0.7f));
    }
    auto lip = r.removeFromTop (5.f);
    ColourGradient metal (Colour (0xffc9ccd2), lip.getX(), lip.getY(), Colour (0xff5d6168), lip.getX(), lip.getBottom(), false);
    g.setGradientFill (metal);
    g.fillRect (lip);
}

void TSLookAndFeel::drawOnAir (Graphics& g, Rectangle<float> r, float lit)
{
    lit = jlimit (0.f, 1.f, lit);
    g.setColour (Colour (0xff1a1a1a));
    g.fillRoundedRectangle (r, 5.f);
    auto lens = r.reduced (3.f);
    if (lit > 0.01f)
    {
        g.setColour (Colour (0xffff2a1a).withAlpha (0.35f * lit));
        g.fillRoundedRectangle (lens.expanded (6.f), 9.f);
    }
    ColourGradient red (Colour (0xff5a0d08).interpolatedWith (Colour (0xffff4630), lit), lens.getCentreX(), lens.getY(),
                        Colour (0xff2a0604).interpolatedWith (Colour (0xffb3150c), lit), lens.getCentreX(), lens.getBottom(), false);
    g.setGradientFill (red);
    g.fillRoundedRectangle (lens, 4.f);
    g.setColour (Colours::white.withAlpha (0.08f + 0.1f * lit));
    g.fillRoundedRectangle (lens.withHeight (lens.getHeight() * 0.4f).reduced (3.f, 1.f), 3.f);
    g.setFont (font (15.f, true));
    g.setColour (Colour (0xff9a2a20).interpolatedWith (Colour (0xfffff1e0), lit));
    g.drawText ("ON AIR", lens, Justification::centred);
    g.setColour (Colour (0xff3a3c42));
    g.drawRoundedRectangle (r, 5.f, 1.2f);
}

void TSLookAndFeel::drawAmpFaceplate (Graphics& g, Rectangle<float> r, const String& title)
{
    // wood trim
    ColourGradient wood (Colour (0xff6e4127), r.getX(), r.getY(), Colour (0xff3b2113), r.getX(), r.getBottom(), false);
    g.setGradientFill (wood);
    g.fillRoundedRectangle (r, 12.f);
    Random rnd (7);
    g.setColour (Colours::black.withAlpha (0.16f));
    for (int i = 0; i < 60; ++i)
    {
        const float yy = r.getY() + rnd.nextFloat() * r.getHeight();
        Path grain; grain.startNewSubPath (r.getX(), yy);
        grain.cubicTo (r.getX() + r.getWidth() * 0.3f, yy + rnd.nextFloat() * 6 - 3,
                       r.getX() + r.getWidth() * 0.7f, yy + rnd.nextFloat() * 6 - 3, r.getRight(), yy + rnd.nextFloat() * 4 - 2);
        g.strokePath (grain, PathStrokeType (0.6f + rnd.nextFloat()));
    }
    // brushed metal faceplate
    auto plate = r.reduced (14.f, 12.f);
    ColourGradient metal (Colour (0xff3a3d44), plate.getX(), plate.getY(), Colour (0xff202227), plate.getX(), plate.getBottom(), false);
    g.setGradientFill (metal);
    g.fillRoundedRectangle (plate, 6.f);
    g.setColour (Colours::white.withAlpha (0.035f));
    for (float yy = plate.getY() + 2; yy < plate.getBottom(); yy += 2.f) g.drawHorizontalLine ((int) yy, plate.getX() + 4, plate.getRight() - 4);
    g.setColour (tscol::gold.withAlpha (0.8f));
    g.drawRoundedRectangle (plate, 6.f, 1.2f);
    // badge
    g.setFont (font (15.f, true));
    g.setColour (tscol::gold);
    g.drawText (title, plate.removeFromTop (26.f).reduced (12.f, 0.f), Justification::centredLeft);
}
