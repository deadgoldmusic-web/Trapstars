#pragma once
#include "PluginProcessor.h"
#include "ui/TSLookAndFeel.h"
#include "ui/Pages.h"
#include "ui/PresetBrowser.h"

//==============================================================================
/** The whole UI is laid out on a fixed 1100 x 700 canvas ("root") and scaled
    with an AffineTransform, so it is pixel-identical from 75 % to 200 %. */
class TrapStarsEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    static constexpr int kW = 1100, kH = 700;

    explicit TrapStarsEditor (TrapStarsProcessor&);
    ~TrapStarsEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    class Root : public juce::Component
    {
    public:
        explicit Root (TrapStarsEditor& e) : ed (e) {}
        void paint (juce::Graphics&) override;
        TrapStarsEditor& ed;
        juce::Image cache;      // foam / wood / desk rendered once per pixel scale
        float cacheScale = 0.f;
    };

    void timerCallback() override;
    void showPage (int);
    void layoutRoot();

    TrapStarsProcessor& proc;
    TSLookAndFeel lnf;
    Root root { *this };
    MainPage mainPage;
    RigPage rigPage;
    ChopPage chopPage;
    TSPage* pages[3];
    juce::TextButton pageTabs[3];
    juce::TextButton modeTabs[4];
    juce::TextButton sizeButton { "100%" };
    PresetBar presetBar;
    OnAirLight onAir;
    std::unique_ptr<PresetBrowser> browser;
    juce::TooltipWindow tooltips { this, 600 };
    int currentPage = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TrapStarsEditor)
};
