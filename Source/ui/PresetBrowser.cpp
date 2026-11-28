#include "PresetBrowser.h"

using namespace juce;

//==============================================================================
PresetBrowser::PresetBrowser (TrapStarsProcessor& p) : proc (p)
{
    search.setTextToShowWhenEmpty ("Search presets...", tscol::textDim);
    search.onTextChange = [this] { refreshList(); };
    addAndMakeVisible (search);
    closeButton.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (closeButton);
    list.setRowHeight (30);
    list.setColour (ListBox::backgroundColourId, Colours::transparentBlack);
    addAndMakeVisible (list);

    auto tags = proc.presets.getAllTags();
    tags.insert (0, "All");
    for (auto& t : tags)
    {
        auto* b = tagButtons.add (new TextButton (t));
        b->setClickingTogglesState (true);
        b->setRadioGroupId (77);
        b->onClick = [this, b] { activeTag = b->getButtonText() == "All" ? String() : b->getButtonText(); refreshList(); };
        addAndMakeVisible (b);
    }
    if (! tagButtons.isEmpty()) tagButtons[0]->setToggleState (true, dontSendNotification);
    refreshList();
}

void PresetBrowser::refreshList()
{
    filtered.clear();
    const auto& all = proc.presets.getPresets();
    const auto q = search.getText().trim();
    for (int i = 0; i < all.size(); ++i)
    {
        const auto& pr = all[i];
        if (activeTag.isNotEmpty() && ! pr.tags.contains (activeTag, true)) continue;
        if (q.isNotEmpty() && ! pr.name.containsIgnoreCase (q) && ! pr.tags.joinIntoString (" ").containsIgnoreCase (q)) continue;
        filtered.add (i);
    }
    list.updateContent();
    list.repaint();
}

void PresetBrowser::paint (Graphics& g)
{
    g.fillAll (Colours::black.withAlpha (0.6f));
    auto r = panelBounds().toFloat();
    TSLookAndFeel::drawPanel (g, r, "Preset Browser", true);
}

void PresetBrowser::resized()
{
    auto r = panelBounds().reduced (16).withTrimmedTop (16);
    auto top = r.removeFromTop (32);
    closeButton.setBounds (top.removeFromRight (90));
    top.removeFromRight (10);
    search.setBounds (top);
    r.removeFromTop (10);
    auto tagCol = r.removeFromLeft (150);
    for (auto* b : tagButtons) { b->setBounds (tagCol.removeFromTop (26).reduced (0, 2)); if (tagCol.getHeight() < 26) break; }
    r.removeFromLeft (12);
    list.setBounds (r);
}

void PresetBrowser::paintListBoxItem (int row, Graphics& g, int w, int h, bool selected)
{
    if (! isPositiveAndBelow (row, filtered.size())) return;
    const auto& pr = proc.presets.getPresets()[filtered[row]];
    const bool current = filtered[row] == proc.presets.getCurrentIndex();
    if (selected || current) { g.setColour (tscol::purpleDeep.withAlpha (current ? 0.9f : 0.5f)); g.fillRoundedRectangle (0, 1, (float) w, (float) h - 2, 5.f); }
    g.setColour (current ? tscol::gold : tscol::text);
    g.setFont (TSLookAndFeel::font (15.f, true));
    g.drawText (pr.name, 12, 0, w / 2, h, Justification::centredLeft);
    g.setFont (TSLookAndFeel::font (11.f, true));
    g.setColour (tscol::purple.brighter (0.5f));
    g.drawText (pr.mode, w / 2, 0, 70, h, Justification::centredLeft);
    g.setColour (tscol::textDim);
    g.drawText (pr.tags.joinIntoString ("  "), w / 2 + 70, 0, w / 2 - 110, h, Justification::centredLeft);
    g.drawText (pr.factory ? "FACTORY" : "USER", w - 80, 0, 70, h, Justification::centredRight);
}

void PresetBrowser::listBoxItemClicked (int row, const MouseEvent&)
{
    if (isPositiveAndBelow (row, filtered.size())) proc.presets.load (filtered[row]);
    list.repaint();
}

//==============================================================================
PresetBar::PresetBar (TrapStarsProcessor& p) : proc (p), hq (p, tsp::quality, "HQ")
{
    for (auto* b : { &prev, &next, &name, &save, &ab, &copy, &undoB, &redoB }) addAndMakeVisible (b);
    addAndMakeVisible (hq);
    prev.onClick = [this] { proc.presets.previous(); };
    next.onClick = [this] { proc.presets.next(); };
    name.onClick = [this] { if (onOpenBrowser) onOpenBrowser(); };
    save.onClick = [this] { savePreset(); };
    ab.onClick   = [this] { proc.presets.toggleAB(); };
    copy.onClick = [this] { proc.presets.copyAtoB(); };
    undoB.onClick = [this] { proc.undo.undo(); };
    redoB.onClick = [this] { proc.undo.redo(); };
    ab.setTooltip ("A/B compare: switch between two complete settings");
    copy.setTooltip ("Copy the current side to the other side");
    hq.setTooltip ("HQ: 30 ms latency, full PSOLA grains, linear-phase oversampling. Off = Low-Latency (5 ms)");
    startTimerHz (10);
}

void PresetBar::paint (Graphics& g)
{
    auto r = name.getBounds().toFloat().expanded (2.f);
    g.setColour (tscol::gold.withAlpha (0.15f)); g.fillRoundedRectangle (r, 7.f);
}

void PresetBar::resized()
{
    auto r = getLocalBounds().reduced (0, 6);
    hq.setBounds (r.removeFromRight (50).reduced (2, 0));
    r.removeFromRight (8);
    redoB.setBounds (r.removeFromRight (58).reduced (2, 0));
    undoB.setBounds (r.removeFromRight (58).reduced (2, 0));
    r.removeFromRight (8);
    copy.setBounds (r.removeFromRight (48).reduced (2, 0));
    ab.setBounds (r.removeFromRight (52).reduced (2, 0));
    r.removeFromRight (8);
    save.setBounds (r.removeFromRight (60).reduced (2, 0));
    prev.setBounds (r.removeFromLeft (30).reduced (2, 0));
    next.setBounds (r.removeFromRight (30).reduced (2, 0));
    name.setBounds (r.reduced (2, 0));
}

void PresetBar::timerCallback()
{
    auto txt = proc.presets.getCurrentName();
    if (proc.presets.isOnB()) txt << "   [B]";
    name.setButtonText (txt);
    ab.setToggleState (proc.presets.isOnB(), dontSendNotification);
    undoB.setEnabled (proc.undo.canUndo());
    redoB.setEnabled (proc.undo.canRedo());
}

void PresetBar::savePreset()
{
    auto* w = new AlertWindow ("Save Preset", "Name and tags (comma separated)", MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", proc.presets.getCurrentName(), "Name");
    w->addTextEditor ("tags", "User", "Tags");
    w->addButton ("Save", 1, KeyPress (KeyPress::returnKey));
    w->addButton ("Cancel", 0, KeyPress (KeyPress::escapeKey));
    w->enterModalState (true, ModalCallbackFunction::create ([this, w] (int r)
    {
        if (r == 1)
            proc.presets.saveUser (w->getTextEditorContents ("name"),
                                   StringArray::fromTokens (w->getTextEditorContents ("tags"), ",", ""));
    }), true);
}
