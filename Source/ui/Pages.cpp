#include "Pages.h"

using namespace juce;
using namespace tsp;
using S = TSKnob::Size;

//==============================================================================
// MAIN — PITCH / FORMANT centre stage, FLATTEN/RETUNE left, MIX right, macros below
//==============================================================================
MainPage::MainPage (TrapStarsProcessor& p)
    : TSPage (p), pitchDisplay (p), link (p, formantLink),
      dropButton (p, dropTrigger, "DROP"), freezeButton (p, freeze, "FREEZE")
{
    addAndMakeVisible (pitchDisplay);
    addAndMakeVisible (link);
    addAndMakeVisible (dropButton);
    addAndMakeVisible (freezeButton);
    addAndMakeVisible (inMeter);
    addAndMakeVisible (outMeter);

    pitchK   = &knob (pitch,   "Pitch",   S::Large, true);
    formantK = &knob (formant, "Formant", S::Large, true);
    fineK    = &knob (pitchFine, "Fine", S::Small, true);
    glideK   = &knob (glide, "Glide");
    octDownK = &knob (octDown, "-1 Oct");
    octUpK   = &knob (octUp, "+1 Oct");

    mixK      = &knob (mix, "Mix", S::Large);
    parallelK = &knob (parallel, "Parallel", S::Medium);
    decayK    = &knob (revDecay, "Decay", S::Medium);
    revDryK   = &knob (revDry, "Verb Dry");
    revWetK   = &knob (revWet, "Verb Wet");

    flattenT = &toggle (flatten, "FLATTEN");
    flatKeyC = &combo (flattenKey, "Note");
    flatOctC = &combo (flattenOct, "Octave");
    retuneT  = &toggle (retune, "RETUNE");
    retKeyC  = &combo (retuneKey, "Key");
    scaleC   = &combo (retuneScale, "Scale");
    speedK   = &knob (retuneSpeed, "Speed");
    midiT    = &toggle (midiTarget, "MIDI NOTES");
    sourceC  = &combo (source, "Source");

    static const char* names[] = { "STAR", "GRIT", "SPACE", "DROP" };
    for (int m = 0; m < 4; ++m)
    {
        macroK[m] = &knob (macroParam[m], names[m], S::Large);
        auto& tel = proc.telemetry();
        if (m == 2) macroK[m]->glowSource = [&tel] { return jlimit (0.f, 1.f, tel.tail[(tel.tailWrite.load() + Telemetry::kTail - 1) % Telemetry::kTail].load() * 6.f); };
        else if (m == 3) macroK[m]->glowSource = [&tel] { return tel.dropProgress.load(); };
        else macroK[m]->glowSource = [&tel] { return jlimit (0.f, 1.f, tel.outPeak.load() * 1.2f); };
    }
    dropButton.setTooltip ("DROP: tempo-synced pitch dive. Hold, Shift-click to latch, or MIDI note C1");
    freezeButton.setTooltip ("FREEZE: hold the reverb tail as a pad (MIDI note C#1)");
}

void MainPage::paint (Graphics& g)
{
    TSLookAndFeel::drawPanel (g, { 256.f, 6.f, 574.f, 96.f }, {});    // frame around the pitch readout
    TSLookAndFeel::drawPanel (g, { 16.f, 12.f, 232.f, 372.f }, "Flatten / Retune");
    TSLookAndFeel::drawPanel (g, { 262.f, 104.f, 562.f, 280.f }, "Bend", true);
    TSLookAndFeel::drawPanel (g, { 838.f, 12.f, 246.f, 372.f }, "Mix / Space");
    TSLookAndFeel::drawPanel (g, { 16.f, 396.f, 1068.f, 178.f }, "Macros", true);

}

void MainPage::resized()
{
    // left: flatten / retune
    auto l = Rectangle<int> (28, 40, 208, 340);
    sourceC->setBounds (l.removeFromTop (44));
    l.removeFromTop (6);
    flattenT->setBounds (l.removeFromTop (24));
    { auto r = l.removeFromTop (44); flatKeyC->setBounds (r.removeFromLeft (r.getWidth() / 2).reduced (2, 0)); flatOctC->setBounds (r.reduced (2, 0)); }
    l.removeFromTop (10);
    retuneT->setBounds (l.removeFromTop (24));
    { auto r = l.removeFromTop (44); retKeyC->setBounds (r.removeFromLeft (r.getWidth() / 2).reduced (2, 0)); scaleC->setBounds (r.reduced (2, 0)); }
    { auto r = l.removeFromTop (96); speedK->setBounds (r.removeFromLeft (100)); midiT->setBounds (r.withSizeKeepingCentre (r.getWidth(), 24)); }

    // centre
    pitchDisplay.setBounds (262, 12, 562, 84);   // sits inside its wood frame
    pitchK->setBounds (300, 124, 200, 178);
    formantK->setBounds (586, 124, 200, 178);
    link.setBounds (513, 180, 60, 60);
    row ({ 290, 304, 506, 78 }, { fineK, glideK, octDownK, octUpK });

    // right
    mixK->setBounds (881, 34, 160, 158);
    row ({ 850, 196, 222, 96 }, { parallelK, decayK });
    row ({ 850, 296, 222, 84 }, { revDryK, revWetK });

    // macro strip
    auto m = Rectangle<int> (30, 418, 1040, 150);
    row (m.removeFromLeft (640), { macroK[0], macroK[1], macroK[2], macroK[3] });
    m.removeFromLeft (20);
    auto btns = m.removeFromLeft (230);
    dropButton.setBounds (btns.removeFromTop (70).reduced (6));
    freezeButton.setBounds (btns.removeFromTop (70).reduced (6));
    inMeter.setBounds (m.removeFromLeft (m.getWidth() / 2));
    outMeter.setBounds (m);
}

void MainPage::refresh()
{
    TSPage::refresh();
    pitchDisplay.refresh();
    auto& t = proc.telemetry();
    inMeter.push (t.inPeak.exchange (0.f));
    outMeter.push (t.outPeak.exchange (0.f));
}

//==============================================================================
// RIG — amp head (pedal + amp), cab/mic/room, reverb and delay
//==============================================================================
RigPage::RigPage (TrapStarsProcessor& p) : TSPage (p), tail (p), freezeButton (p, freeze, "FREEZE")
{
    addAndMakeVisible (tail);
    addAndMakeVisible (freezeButton);

    pedalOnT   = &toggle (pedalOn, "PEDAL");
    pedalTypeC = &combo (pedalType, "");
    pDrive = &knob (pedalDrive, "Drive"); pTone = &knob (pedalTone, "Tone"); pLevel = &knob (pedalLevel, "Level", S::Small, true);

    ampOnT = &toggle (ampOn, "AMP");
    modelC = &combo (ampModel, "");
    osC    = &combo (oversampling, "Oversample");
    aDrive = &knob (drive, "Drive", S::Medium);
    aBass = &knob (bass, "Bass", S::Small, true); aMid = &knob (mid, "Mid", S::Small, true);
    aTreble = &knob (treble, "Treble", S::Small, true); aPres = &knob (presence, "Presence", S::Small, true);
    aSpk = &knob (speakerVol, "Speaker Vol", S::Medium);

    cabOnT = &toggle (cabOn, "CAB");
    cabC = &combo (cabType, "Cabinet"); micC = &combo (micType, "Mic");
    micDistK = &knob (micDist, "Distance"); roomK = &knob (room, "Room");

    revOnT = &toggle (revOn, "REVERB");
    algoC = &combo (revAlgo, ""); preSyncC = &combo (revPreSync, "Pre Sync");
    rSize = &knob (revSize, "Size"); rDecay = &knob (revDecay, "Decay", S::Medium); rPre = &knob (revPreDelay, "Pre-Delay");
    rDamp = &knob (revDamp, "Damping"); rModD = &knob (revModDepth, "Mod Depth"); rModR = &knob (revModRate, "Mod Rate");
    rLow = &knob (revLowCut, "Low Cut"); rDry = &knob (revDry, "Dry"); rWet = &knob (revWet, "Wet", S::Medium); rDuck = &knob (duck, "Duck");

    dlyOnT = &toggle (dlyOn, "DELAY"); pingT = &toggle (dlyPingPong, "PING-PONG");
    dlySyncC = &combo (dlySync, "Sync");
    dTime = &knob (dlyTime, "Time"); dFb = &knob (dlyFeedback, "Feedback"); dHp = &knob (dlyHP, "HP");
    dLp = &knob (dlyLP, "LP"); dMix = &knob (dlyMix, "Mix");
}

void RigPage::paint (Graphics& g)
{
    TSLookAndFeel::drawAmpFaceplate (g, { 16.f, 10.f, 1068.f, 236.f }, "TRAP STARS  //  TOP BOX");
    // pedal / amp divider
    g.setColour (tscol::gold.withAlpha (0.3f));
    g.drawVerticalLine (352, 52.f, 228.f);
    g.setFont (TSLookAndFeel::font (11.f, true)); g.setColour (tscol::textDim);
    g.drawText ("STOMP  -  guitar / vocal / instrument drive", Rectangle<int> (44, 210, 300, 18), Justification::centredLeft);
    g.drawText ("PREAMP  -  ADAA, 2x / 4x / 8x oversampled", Rectangle<int> (372, 210, 400, 18), Justification::centredLeft);

    TSLookAndFeel::drawPanel (g, { 16.f, 256.f, 250.f, 318.f }, "Cab / Mic / Room");
    TSLookAndFeel::drawPanel (g, { 276.f, 256.f, 520.f, 318.f }, "Space", true);
    TSLookAndFeel::drawPanel (g, { 806.f, 256.f, 278.f, 318.f }, "Ping-Pong Delay");
}

void RigPage::resized()
{
    // pedal
    pedalOnT->setBounds (44, 52, 100, 24);
    pedalTypeC->setBounds (44, 84, 110, 30);
    row ({ 40, 120, 300, 88 }, { pDrive, pTone, pLevel });
    // amp
    ampOnT->setBounds (372, 52, 90, 24);
    modelC->setBounds (372, 84, 140, 30);
    osC->setBounds (372, 124, 140, 46);
    aDrive->setBounds (528, 50, 120, 150);
    row ({ 650, 58, 280, 140 }, { aBass, aMid, aTreble, aPres });
    aSpk->setBounds (938, 50, 128, 150);

    // cab
    cabOnT->setBounds (30, 284, 100, 24);
    cabC->setBounds (30, 312, 222, 44);
    micC->setBounds (30, 360, 222, 44);
    row ({ 26, 420, 230, 100 }, { micDistK, roomK });

    // reverb
    revOnT->setBounds (290, 284, 110, 24);
    algoC->setBounds (404, 280, 150, 30);
    preSyncC->setBounds (560, 266, 100, 44);
    freezeButton.setBounds (670, 280, 110, 30);
    row ({ 286, 314, 500, 84 }, { rSize, rDecay, rPre, rDamp, rModD });
    row ({ 286, 404, 500, 84 }, { rModR, rLow, rDry, rWet, rDuck });
    tail.setBounds (290, 496, 492, 68);

    // delay
    dlyOnT->setBounds (820, 284, 100, 24);
    pingT->setBounds (930, 284, 140, 24);
    dlySyncC->setBounds (820, 312, 250, 44);
    row ({ 814, 366, 264, 96 }, { dTime, dFb, dMix });
    row ({ 814, 466, 264, 96 }, { dHp, dLp });
}

void RigPage::refresh() { TSPage::refresh(); tail.refresh(); }

//==============================================================================
// CHOP — 16-step gate, repeat/stutter, DROP, input/output
//==============================================================================
ChopPage::ChopPage (TrapStarsProcessor& p)
    : TSPage (p), steps (p), repeatButton (p, repeatOn, "REPEAT"), dropButton (p, dropTrigger, "DROP")
{
    addAndMakeVisible (steps);
    addAndMakeVisible (repeatButton);
    addAndMakeVisible (dropButton);
    gateOnT = &toggle (gateOn, "CHOP GATE");
    rateC = &combo (gateRate, "Rate");
    depthK = &knob (gateDepth, "Depth"); smoothK = &knob (gateSmooth, "Smooth");

    sizeC = &combo (repeatSize, "Repeat Size");
    rampK = &knob (repeatPitch, "Pitch Ramp", S::Medium, true);
    reverseT = &toggle (reverseSlice, "REVERSE SLICE");

    amountK = &knob (dropAmount, "Dive Amount", S::Medium);
    lenC = &combo (dropLength, "Length");
    curveC = &combo (dropCurve, "Curve");
    diveK = &knob (dive, "Manual Dive", S::Medium);

    trimK = &knob (inTrim, "Input Trim", S::Small, true); threshK = &knob (gateThresh, "Gate");
    sourceC = &combo (source, "Source"); qualityC = &combo (quality, "Quality");
    widthK = &knob (width, "Width", S::Medium); monoK = &knob (monoFreq, "Mono Below");
    outK = &knob (outGain, "Output", S::Medium, true); ceilK = &knob (ceiling, "Ceiling");
    limiterT = &toggle (limiter, "LIMITER"); bypassT = &toggle (bypass, "BYPASS");
    repeatButton.setTooltip ("REPEAT: capture and stutter the last slice. Hold, Shift-click to latch, or MIDI note D1");
}

void ChopPage::paint (Graphics& g)
{
    TSLookAndFeel::drawPanel (g, { 16.f, 10.f, 1068.f, 190.f }, "Chop Gate  -  16 steps, tempo-synced", true);
    TSLookAndFeel::drawPanel (g, { 16.f, 210.f, 520.f, 170.f }, "Repeat / Stutter");
    TSLookAndFeel::drawPanel (g, { 548.f, 210.f, 536.f, 170.f }, "Pitch Drop", true);
    TSLookAndFeel::drawPanel (g, { 16.f, 390.f, 1068.f, 184.f }, "Input / Output");
}

void ChopPage::resized()
{
    gateOnT->setBounds (30, 40, 140, 24);
    rateC->setBounds (30, 70, 140, 44);
    row ({ 24, 116, 150, 80 }, { depthK, smoothK });
    steps.setBounds (186, 40, 884, 150);

    repeatButton.setBounds (32, 244, 130, 56);
    reverseT->setBounds (32, 312, 160, 24);
    sizeC->setBounds (190, 244, 140, 46);
    rampK->setBounds (360, 234, 150, 140);

    dropButton.setBounds (562, 244, 120, 56);
    lenC->setBounds (562, 306, 120, 44);
    curveC->setBounds (692, 306, 130, 44);
    amountK->setBounds (832, 234, 120, 140);
    diveK->setBounds (956, 234, 120, 140);

    sourceC->setBounds (30, 420, 130, 44);
    qualityC->setBounds (30, 476, 130, 44);
    limiterT->setBounds (30, 530, 120, 22);
    bypassT->setBounds (30, 552, 120, 20);
    row ({ 170, 410, 900, 150 }, { trimK, threshK, widthK, monoK, outK, ceilK });
}

void ChopPage::refresh() { TSPage::refresh(); steps.refresh(); }
