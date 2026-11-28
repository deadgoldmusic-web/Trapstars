#pragma once
#include "Widgets.h"

//==============================================================================
/** Base for the three pages. Pages are laid out on a fixed 1100 x 584 canvas;
    the editor scales the whole UI (75 % – 200 %). */
class TSPage : public juce::Component
{
public:
    explicit TSPage (TrapStarsProcessor& p) : proc (p) {}
    virtual void refresh() { for (auto* k : knobs) k->refresh(); }

protected:
    TSKnob& knob (int param, const juce::String& cap, TSKnob::Size s = TSKnob::Size::Small, bool bipolar = false)
    {
        auto* k = knobs.add (new TSKnob (proc, param, cap, s, bipolar));
        addAndMakeVisible (k); return *k;
    }
    TSToggle& toggle (int param, const juce::String& text)
    {
        auto* t = toggles.add (new TSToggle (proc, param, text)); addAndMakeVisible (t); return *t;
    }
    TSCombo& combo (int param, const juce::String& cap)
    {
        auto* c = combos.add (new TSCombo (proc, param, cap)); addAndMakeVisible (c); return *c;
    }
    /** lays a row of knobs left-to-right in r */
    static void row (juce::Rectangle<int> r, std::initializer_list<juce::Component*> items)
    {
        const int w = r.getWidth() / (int) items.size();
        for (auto* c : items) c->setBounds (r.removeFromLeft (w));
    }

    TrapStarsProcessor& proc;
    juce::OwnedArray<TSKnob> knobs;
    juce::OwnedArray<TSToggle> toggles;
    juce::OwnedArray<TSCombo> combos;
};

//==============================================================================
class MainPage : public TSPage
{
public:
    explicit MainPage (TrapStarsProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
private:
    PitchDisplay pitchDisplay;
    LinkToggle link;
    TSMomentary dropButton;
    TSLatchButton freezeButton;
    LevelMeter inMeter { "IN" }, outMeter { "OUT" };
    TSKnob *pitchK, *formantK, *fineK, *glideK, *octDownK, *octUpK;
    TSKnob *mixK, *parallelK, *decayK, *revDryK, *revWetK, *speedK;
    TSKnob* macroK[4];
    TSToggle *flattenT, *retuneT, *midiT;
    TSCombo *flatKeyC, *flatOctC, *retKeyC, *scaleC, *sourceC;
};

class RigPage : public TSPage
{
public:
    explicit RigPage (TrapStarsProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
private:
    TailVisualizer tail;
    TSLatchButton freezeButton;
    TSToggle *pedalOnT, *ampOnT, *cabOnT, *revOnT, *dlyOnT, *pingT;
    TSCombo *pedalTypeC, *modelC, *osC, *cabC, *micC, *algoC, *preSyncC, *dlySyncC;
    TSKnob *pDrive, *pTone, *pLevel, *aDrive, *aBass, *aMid, *aTreble, *aPres, *aSpk;
    TSKnob *micDistK, *roomK;
    TSKnob *rSize, *rDecay, *rPre, *rDamp, *rModD, *rModR, *rLow, *rDry, *rWet, *rDuck;
    TSKnob *dTime, *dFb, *dHp, *dLp, *dMix;
};

class ChopPage : public TSPage
{
public:
    explicit ChopPage (TrapStarsProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh() override;
private:
    StepEditor steps;
    TSMomentary repeatButton, dropButton;
    TSToggle *gateOnT, *reverseT, *limiterT, *bypassT;
    TSCombo *rateC, *sizeC, *lenC, *curveC, *qualityC, *sourceC;
    TSKnob *depthK, *smoothK, *rampK, *amountK, *diveK;
    TSKnob *trimK, *threshK, *widthK, *monoK, *outK, *ceilK;
};
