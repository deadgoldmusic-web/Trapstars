#include "PluginEditor.h"

using namespace juce;

TrapStarsEditor::TrapStarsEditor (TrapStarsProcessor& p)
    : AudioProcessorEditor (p), proc (p), mainPage (p), rigPage (p), chopPage (p), presetBar (p)
{
    setLookAndFeel (&lnf);
    pages[0] = &mainPage; pages[1] = &rigPage; pages[2] = &chopPage;

    addAndMakeVisible (root);
    for (auto* pg : pages) root.addChildComponent (pg);

    static const char* pageNames[] = { "MAIN", "RIG", "CHOP" };
    for (int i = 0; i < 3; ++i)
    {
        pageTabs[i].setButtonText (pageNames[i]);
        pageTabs[i].setRadioGroupId (1);
        pageTabs[i].setClickingTogglesState (true);
        pageTabs[i].onClick = [this, i] { showPage (i); };
        root.addAndMakeVisible (pageTabs[i]);
    }
    for (int m = 0; m < 4; ++m)
    {
        modeTabs[m].setButtonText (modes::name (m));
        modeTabs[m].setRadioGroupId (2);
        modeTabs[m].setClickingTogglesState (true);
        modeTabs[m].onClick = [this, m] { if (modeTabs[m].getToggleState() && proc.presets.getMode() != m) proc.presets.loadMode (m); };
        modeTabs[m].setTooltip (String ("Load the ") + modes::name (m) + " starting chain + macro mapping");
        root.addAndMakeVisible (modeTabs[m]);
    }
    root.addAndMakeVisible (presetBar);
    presetBar.onOpenBrowser = [this]
    {
        browser = std::make_unique<PresetBrowser> (proc);
        SafePointer<TrapStarsEditor> safeThis (this);
        browser->onClose = [safeThis] { MessageManager::callAsync ([safeThis] { if (safeThis != nullptr) safeThis->browser.reset(); }); };
        root.addAndMakeVisible (*browser);
        browser->setBounds (0, 0, kW, kH);
    };

    sizeButton.setTooltip ("UI size");
    sizeButton.onClick = [this]
    {
        PopupMenu m;
        const int sizes[] = { 75, 100, 125, 150, 175, 200 };
        for (int s : sizes) m.addItem (s, String (s) + " %");
        m.showMenuAsync (PopupMenu::Options().withTargetComponent (&sizeButton), [this] (int s)
        {
            if (s > 0) setSize (kW * s / 100, kH * s / 100);
        });
    };
    root.addAndMakeVisible (sizeButton);
    root.addAndMakeVisible (onAir);
    onAir.setTooltip ("Lights while audio is running through TRAP STARS");

    root.setSize (kW, kH);
    layoutRoot();
    int startPage = (int) proc.apvts.state.getProperty ("uiPage", 0);
    if (auto* env = std::getenv ("TRAPSTARS_UI_PAGE")) startPage = String (env).getIntValue();   // dev/screenshot hook
    showPage (jlimit (0, 2, startPage));

    const double scale = jlimit (0.75, 2.0, (double) proc.apvts.state.getProperty ("uiScale", 1.0));
    setSize ((int) (kW * scale), (int) (kH * scale));
    setResizable (true, true);
    setResizeLimits (kW * 3 / 4, kH * 3 / 4, kW * 2, kH * 2);
    getConstrainer()->setFixedAspectRatio ((double) kW / (double) kH);
    startTimerHz (30);
}

TrapStarsEditor::~TrapStarsEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void TrapStarsEditor::paint (Graphics& g) { g.fillAll (tscol::bg); }

void TrapStarsEditor::resized()
{
    const float scale = (float) getWidth() / (float) kW;
    root.setTransform (AffineTransform::scale (scale));
    proc.apvts.state.setProperty ("uiScale", scale, nullptr);
    sizeButton.setButtonText (String (roundToInt (scale * 100.f)) + "%");
}

void TrapStarsEditor::layoutRoot()
{
    // header 0..64, pages 64..648, mode bar 648..700
    for (int i = 0; i < 3; ++i) pageTabs[i].setBounds (250 + i * 74, 18, 70, 30);
    presetBar.setBounds (480, 12, 540, 42);
    sizeButton.setBounds (1028, 18, 60, 30);
    for (auto* pg : pages) pg->setBounds (0, 64, kW, 584);
    const int mw = 180;
    for (int m = 0; m < 4; ++m) modeTabs[m].setBounds (150 + m * (mw + 12), 658, mw, 34);
    onAir.setBounds (kW - 168, 656, 132, 38);
}

void TrapStarsEditor::showPage (int i)
{
    currentPage = i;
    proc.apvts.state.setProperty ("uiPage", i, nullptr);
    for (int k = 0; k < 3; ++k) { pages[k]->setVisible (k == i); pageTabs[k].setToggleState (k == i, dontSendNotification); }
}

void TrapStarsEditor::timerCallback()
{
    pages[currentPage]->refresh();
    onAir.refresh (proc.telemetry().outPeak.load());
    const int mode = proc.presets.getMode();
    for (int m = 0; m < 4; ++m) modeTabs[m].setToggleState (m == mode, dontSendNotification);
}

void TrapStarsEditor::Root::paint (Graphics& g)
{
    // Recording booth: foam walls, wood-slat header, desk along the bottom.
    // The static scene is rendered once per physical pixel scale and blitted.
    const float scale = jmax (1.f, g.getInternalContext().getPhysicalPixelScaleFactor());
    if (cache.isNull() || std::abs (scale - cacheScale) > 0.01f)
    {
        cacheScale = scale;
        cache = Image (Image::RGB, roundToInt (kW * scale), roundToInt (kH * scale), true);
        Graphics cg (cache);
        cg.addTransform (AffineTransform::scale (scale));
        TSLookAndFeel::drawFoam (cg, { 0.f, 64.f, (float) kW, 584.f });
        TSLookAndFeel::drawWoodSlats (cg, { 0.f, 0.f, (float) kW, 64.f });
        cg.setColour (Colours::black.withAlpha (0.6f)); cg.fillRect (0.f, 63.f, (float) kW, 3.f);
        TSLookAndFeel::drawDesk (cg, { 0.f, 648.f, (float) kW, 52.f });
        // shadow the foam casts onto the desk
        ColourGradient sh (Colours::black.withAlpha (0.5f), 0.f, 648.f, Colours::transparentBlack, 0.f, 662.f, false);
        cg.setGradientFill (sh); cg.fillRect (0, 648, kW, 14);
    }
    g.drawImage (cache, Rectangle<float> (0.f, 0.f, (float) kW, (float) kH));

    // logo plate (screwed-on studio sign)
    auto plate = Rectangle<float> (12.f, 10.f, 222.f, 44.f);
    g.setColour (Colours::black.withAlpha (0.55f)); g.fillRoundedRectangle (plate.translated (0, 2), 6.f);
    ColourGradient pg (Colour (0xff2a2c31), plate.getX(), plate.getY(), Colour (0xff131417), plate.getX(), plate.getBottom(), false);
    g.setGradientFill (pg); g.fillRoundedRectangle (plate, 6.f);
    g.setColour (tscol::gold.withAlpha (0.5f)); g.drawRoundedRectangle (plate, 6.f, 1.f);
    for (auto sx : { plate.getX() + 7.f, plate.getRight() - 7.f })
    {
        g.setColour (Colour (0xff8d9097)); g.fillEllipse (sx - 2.5f, plate.getCentreY() - 2.5f, 5.f, 5.f);
        g.setColour (Colour (0xff3a3c40)); g.drawLine (sx - 1.6f, plate.getCentreY(), sx + 1.6f, plate.getCentreY(), 1.f);
    }
    Path star; star.addStar ({ 32.f, 32.f }, 5, 6.f, 14.f, 0.f);
    g.setColour (tscol::gold.withAlpha (0.3f)); g.fillPath (star, AffineTransform::scale (1.4f, 1.4f, 32.f, 32.f));
    g.setColour (tscol::gold); g.fillPath (star);
    g.setFont (TSLookAndFeel::font (24.f, true));
    g.setColour (tscol::gold);
    g.drawText ("TRAP STARS", 52, 12, 180, 30, Justification::centredLeft);
    g.setFont (TSLookAndFeel::font (9.f, true)); g.setColour (tscol::textDim);
    g.drawText ("VOCAL BOOTH  -  STUDIO A", 54, 39, 180, 12, Justification::centredLeft);

    // mode label engraved on the desk
    g.setFont (TSLookAndFeel::font (11.f, true)); g.setColour (Colour (0xffe8dfc6).withAlpha (0.7f));
    g.drawText ("MODE", 24, 658, 100, 34, Justification::centredLeft);
}
