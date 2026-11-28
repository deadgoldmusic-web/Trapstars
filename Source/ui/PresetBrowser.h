#pragma once
#include "Widgets.h"

//==============================================================================
/** Overlay preset browser: search, tag filter chips, factory + user list. */
class PresetBrowser : public juce::Component, private juce::ListBoxModel
{
public:
    explicit PresetBrowser (TrapStarsProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refreshList();
    std::function<void()> onClose;

private:
    int getNumRows() override { return filtered.size(); }
    void paintListBoxItem (int row, juce::Graphics&, int w, int h, bool selected) override;
    void listBoxItemClicked (int row, const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override { if (onClose) onClose(); }   // click outside panel

    juce::Rectangle<int> panelBounds() const { return getLocalBounds().reduced (90, 40); }

    TrapStarsProcessor& proc;
    juce::TextEditor search;
    juce::TextButton closeButton { "CLOSE" };
    juce::OwnedArray<juce::TextButton> tagButtons;
    juce::ListBox list { "presets", this };
    juce::Array<int> filtered;
    juce::String activeTag;
};

/** Header strip: preset prev/next/name/save, A/B, undo/redo, HQ. */
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (TrapStarsProcessor&);
    void resized() override;
    void paint (juce::Graphics&) override;
    std::function<void()> onOpenBrowser;
private:
    void timerCallback() override;
    void savePreset();
    TrapStarsProcessor& proc;
    juce::TextButton prev { "<" }, next { ">" }, name, save { "SAVE" }, ab { "A/B" }, copy { "A>B" },
                     undoB { "UNDO" }, redoB { "REDO" };
    TSLatchButton hq;
};
