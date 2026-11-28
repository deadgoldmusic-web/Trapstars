#include "PresetManager.h"
#include "TrapStarsPresets.h"

using namespace tsp;

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s, MacroEngine& m, juce::UndoManager* u)
    : apvts (s), macros (m), undo (u)
{
    refresh();
}

juce::File PresetManager::userPresetDir()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("TRAP STARS").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

static bool parseInfo (const juce::String& text, PresetManager::Preset& p)
{
    auto xml = juce::parseXML (text);
    if (xml == nullptr || ! xml->hasTagName ("TrapStarsPreset")) return false;
    p.name   = xml->getStringAttribute ("name", "Untitled");
    p.mode   = xml->getStringAttribute ("mode", "TRAP");
    p.author = xml->getStringAttribute ("author");
    p.tags   = juce::StringArray::fromTokens (xml->getStringAttribute ("tags"), ",", "");
    p.tags.trim(); p.tags.removeEmptyStrings();
    p.xmlText = text;
    return true;
}

void PresetManager::refresh()
{
    presets.clear();
    for (int i = 0; i < TrapStarsPresets::namedResourceListSize; ++i)
    {
        int size = 0;
        if (auto* data = TrapStarsPresets::getNamedResource (TrapStarsPresets::namedResourceList[i], size))
        {
            Preset p; p.factory = true;
            if (parseInfo (juce::String::fromUTF8 (data, size), p)) presets.add (p);
        }
    }
    std::sort (presets.begin(), presets.end(), [] (const Preset& a, const Preset& b) { return a.name.compareNatural (b.name) < 0; });

    for (auto& f : userPresetDir().findChildFiles (juce::File::findFiles, false, "*.tspreset"))
    {
        Preset p; p.factory = false; p.file = f;
        if (parseInfo (f.loadFileAsString(), p)) presets.add (p);
    }
}

juce::StringArray PresetManager::getAllTags() const
{
    juce::StringArray t;
    for (auto& p : presets) t.mergeArray (p.tags, false);
    t.removeDuplicates (true);
    t.sortNatural();
    return t;
}

int PresetManager::getMode() const { return (int) apvts.state.getProperty ("mode", 0); }

//------------------------------------------------------------------------------
void PresetManager::setNorm (int param, float norm)
{
    if (auto* p = apvts.getParameter (spec (param).id))
        if (std::abs (p->getValue() - norm) > 1.0e-6f)
            p->setValueNotifyingHost (norm);
}

void PresetManager::setReal (int param, float realValue)
{
    if (auto* p = apvts.getParameter (spec (param).id))
        setNorm (param, p->convertTo0to1 (realValue));
}

void PresetManager::resetAllToDefault()
{
    for (int i = 0; i < NumParams; ++i)
        if (auto* p = apvts.getParameter (spec (i).id))
            setNorm (i, p->getDefaultValue());
}

void PresetManager::loadMode (int mode)
{
    if (undo) undo->beginNewTransaction ("Mode " + juce::String (modes::name (mode)));
    // keep macro knob positions at 0 so the new mapping starts neutral
    resetAllToDefault();
    for (auto& v : modes::chain (mode)) setReal (v.param, v.value);
    macros.clearAll();
    for (auto& m : modes::macros (mode)) macros.assign (m.macro, m.param, m.depth);
    apvts.state.setProperty ("mode", mode, nullptr);
    currentName = juce::String (modes::name (mode)) + " Init";
    current = -1;
    if (onChange) onChange();
}

void PresetManager::migrate (juce::XmlElement& xml)
{
    const int version = xml.getIntAttribute ("version", 1);
    if (version < 2)
    {
        // v1 had a single "revMix" (0..100 wet). v2 splits it into revDry / revWet.
        for (auto* e : xml.getChildIterator())
            if (e->getStringAttribute ("id") == "revMix")
            {
                e->setAttribute ("id", "revWet");
                auto* dryEl = xml.createNewChildElement (e->getTagName());
                dryEl->setAttribute ("id", "revDry");
                dryEl->setAttribute ("value", 100.0);
                break;
            }
    }
    xml.setAttribute ("version", kStateVersion);
}

bool PresetManager::loadXml (const juce::XmlElement& in)
{
    if (! in.hasTagName ("TrapStarsPreset")) return false;
    juce::XmlElement xml (in);
    migrate (xml);

    if (undo) undo->beginNewTransaction ("Load preset");
    const int mode = modes::fromName (xml.getStringAttribute ("mode", "TRAP"));

    resetAllToDefault();
    for (auto& v : modes::chain (mode)) setReal (v.param, v.value);
    macros.clearAll();
    for (auto& m : modes::macros (mode)) macros.assign (m.macro, m.param, m.depth);

    for (auto* e : xml.getChildWithTagNameIterator ("Param"))
    {
        const int idx = indexOf (e->getStringAttribute ("id"));
        if (idx >= 0) setReal (idx, (float) e->getDoubleAttribute ("value"));
    }
    if (auto* m = xml.getChildByName ("Macros"))
    {
        if (m->getBoolAttribute ("replace", true)) macros.clearAll();
        for (auto* map : m->getChildWithTagNameIterator ("Map"))
        {
            const int idx = indexOf (map->getStringAttribute ("param"));
            if (idx >= 0) macros.assign (map->getIntAttribute ("macro"), idx, (float) map->getDoubleAttribute ("depth"));
        }
    }
    apvts.state.setProperty ("mode", mode, nullptr);
    currentName = xml.getStringAttribute ("name", "Untitled");
    apvts.state.setProperty ("presetName", currentName, nullptr);
    if (onChange) onChange();
    return true;
}

bool PresetManager::load (int index)
{
    if (! juce::isPositiveAndBelow (index, presets.size())) return false;
    auto xml = juce::parseXML (presets[index].xmlText);
    if (xml == nullptr) return false;
    const bool ok = loadXml (*xml);
    if (ok) current = index;
    return ok;
}

std::unique_ptr<juce::XmlElement> PresetManager::currentAsXml (const juce::String& name, const juce::StringArray& tags) const
{
    auto xml = std::make_unique<juce::XmlElement> ("TrapStarsPreset");
    xml->setAttribute ("version", kStateVersion);
    xml->setAttribute ("name", name);
    xml->setAttribute ("mode", modes::name (getMode()));
    xml->setAttribute ("tags", tags.joinIntoString (","));
    xml->setAttribute ("author", "User");
    for (int i = 0; i < NumParams; ++i)
        if (auto* p = apvts.getParameter (spec (i).id))
        {
            auto* e = xml->createNewChildElement ("Param");
            e->setAttribute ("id", spec (i).id);
            e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
        }
    auto* m = xml->createNewChildElement ("Macros");
    m->setAttribute ("replace", true);
    for (auto map : macros.toTree())
    {
        auto* e = m->createNewChildElement ("Map");
        e->setAttribute ("macro", (int) map.getProperty ("macro"));
        e->setAttribute ("param", map.getProperty ("param").toString());
        e->setAttribute ("depth", (double) map.getProperty ("depth"));
    }
    return xml;
}

bool PresetManager::saveUser (const juce::String& name, const juce::StringArray& tags)
{
    auto safe = juce::File::createLegalFileName (name.trim());
    if (safe.isEmpty()) return false;
    auto file = userPresetDir().getChildFile (safe + ".tspreset");
    const bool ok = currentAsXml (name, tags)->writeTo (file);
    refresh();
    for (int i = 0; i < presets.size(); ++i)
        if (! presets[i].factory && presets[i].file == file) current = i;
    currentName = name;
    if (onChange) onChange();
    return ok;
}

//------------------------------------------------------------------------------
PresetManager::Snapshot PresetManager::capture() const
{
    Snapshot s;
    s.norm.resize (NumParams);
    for (int i = 0; i < NumParams; ++i)
        if (auto* p = apvts.getParameter (spec (i).id)) s.norm[(size_t) i] = p->getValue();
    s.macros = macros.toTree();
    s.mode = getMode();
    s.name = currentName;
    s.valid = true;
    return s;
}

void PresetManager::restore (const Snapshot& s)
{
    if (! s.valid) return;
    if (undo) undo->beginNewTransaction ("A/B");
    for (int i = 0; i < NumParams; ++i) setNorm (i, s.norm[(size_t) i]);
    macros.fromTree (s.macros);
    apvts.state.setProperty ("mode", s.mode, nullptr);
    currentName = s.name;
    if (onChange) onChange();
}

void PresetManager::toggleAB()
{
    if (! onB) { slotA = capture(); if (! slotB.valid) slotB = slotA; restore (slotB); }
    else       { slotB = capture(); restore (slotA); }
    onB = ! onB;
    if (onChange) onChange();
}

void PresetManager::copyAtoB()
{
    if (onB) slotA = capture(); else slotB = capture();
}
