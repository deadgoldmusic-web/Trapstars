#pragma once
#include "MacroEngine.h"
#include "ModeDefaults.h"

//==============================================================================
/** PresetManager — factory presets (embedded XML), user presets on disk,
    tag filtering, MODE loading, A/B compare and undo-friendly loading.

    Preset file format (versioned):
      <TrapStarsPreset version="2" name="Travis Drop" mode="TRAP" tags="Trap,Drop">
        <Param id="pitch" value="-5"/>         real values, only what differs
        <Macros><Map macro="0" param="formant" depth="-0.2"/></Macros>   optional
      </TrapStarsPreset>
    Loading = reset to defaults -> apply MODE chain + macros -> apply overrides. */
class PresetManager
{
public:
    struct Preset
    {
        juce::String name, mode, author;
        juce::StringArray tags;
        bool factory = true;
        juce::String xmlText;
        juce::File file;
    };

    PresetManager (juce::AudioProcessorValueTreeState&, MacroEngine&, juce::UndoManager*);

    void refresh();
    const juce::Array<Preset>& getPresets() const { return presets; }
    juce::StringArray getAllTags() const;

    bool load (int index);
    bool loadXml (const juce::XmlElement&);
    void loadMode (int mode);                    // starting chain + macro mapping
    void next()     { if (! presets.isEmpty()) load ((current + 1) % presets.size()); }
    void previous() { if (! presets.isEmpty()) load ((current - 1 + presets.size()) % presets.size()); }

    bool saveUser (const juce::String& name, const juce::StringArray& tags);
    std::unique_ptr<juce::XmlElement> currentAsXml (const juce::String& name, const juce::StringArray& tags) const;

    int getCurrentIndex() const          { return current; }
    juce::String getCurrentName() const  { return currentName; }
    int getMode() const;

    // A/B -------------------------------------------------------------------
    void toggleAB();
    bool isOnB() const { return onB; }
    void copyAtoB();

    static juce::File userPresetDir();
    /** Upgrades an older preset/state to the current version in place. */
    static void migrate (juce::XmlElement& presetOrState);

    std::function<void()> onChange;

private:
    struct Snapshot { std::vector<float> norm; juce::ValueTree macros; int mode = 0; juce::String name; bool valid = false; };
    Snapshot capture() const;
    void restore (const Snapshot&);
    void setReal (int param, float realValue);
    void setNorm (int param, float norm);
    void resetAllToDefault();

    juce::AudioProcessorValueTreeState& apvts;
    MacroEngine& macros;
    juce::UndoManager* undo;
    juce::Array<Preset> presets;
    int current = -1;
    juce::String currentName { "Init" };
    Snapshot slotA, slotB;
    bool onB = false;
};
