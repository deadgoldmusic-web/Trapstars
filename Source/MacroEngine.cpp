#include "MacroEngine.h"

const juce::Identifier MacroEngine::treeId { "MACROS" };
const juce::Identifier MidiLearn::treeId   { "MIDILEARN" };

void MacroEngine::clearAll() { for (int m = 0; m < tsp::kNumMacros; ++m) clear (m); }

void MacroEngine::clear (int macro)
{
    for (auto& s : slots[macro]) { s.param.store (-1); s.depth.store (0.f); }
}

bool MacroEngine::assign (int macro, int param, float depth)
{
    if (macro < 0 || macro >= tsp::kNumMacros || param < 0 || param >= tsp::NumParams) return false;
    for (int m = 0; m < tsp::kNumMacros; ++m)
        if (param == tsp::macroParam[m]) return false;   // no macro-on-macro feedback

    for (auto& s : slots[macro])
        if (s.param.load() == param) { s.depth.store (depth); return true; }
    for (auto& s : slots[macro])
        if (s.param.load() < 0) { s.depth.store (depth); s.param.store (param); return true; }
    return false;
}

void MacroEngine::remove (int macro, int param)
{
    for (auto& s : slots[macro])
        if (s.param.load() == param) { s.param.store (-1); s.depth.store (0.f); }
}

float MacroEngine::getDepth (int macro, int param) const
{
    for (auto& s : slots[macro])
        if (s.param.load() == param) return s.depth.load();
    return 0.f;
}

int MacroEngine::numMappings (int macro) const
{
    int n = 0;
    for (auto& s : slots[macro]) if (s.param.load() >= 0) ++n;
    return n;
}

void MacroEngine::apply (float* normalised, const float* macroValues01) const
{
    for (int m = 0; m < tsp::kNumMacros; ++m)
    {
        const float mv = macroValues01[m];
        if (mv <= 0.f) continue;
        for (auto& s : slots[m])
        {
            const int p = s.param.load (std::memory_order_relaxed);
            if (p >= 0 && p < tsp::NumParams)
                normalised[p] = juce::jlimit (0.f, 1.f, normalised[p] + s.depth.load (std::memory_order_relaxed) * mv);
        }
    }
}

juce::ValueTree MacroEngine::toTree() const
{
    juce::ValueTree t (treeId);
    for (int m = 0; m < tsp::kNumMacros; ++m)
        for (auto& s : slots[m])
        {
            const int p = s.param.load();
            if (p < 0) continue;
            juce::ValueTree map ("Map");
            map.setProperty ("macro", m, nullptr);
            map.setProperty ("param", tsp::spec (p).id, nullptr);
            map.setProperty ("depth", s.depth.load(), nullptr);
            t.appendChild (map, nullptr);
        }
    return t;
}

void MacroEngine::fromTree (const juce::ValueTree& t)
{
    clearAll();
    for (auto map : t)
    {
        const int p = tsp::indexOf (map.getProperty ("param").toString());
        if (p >= 0) assign ((int) map.getProperty ("macro"), p, (float) map.getProperty ("depth"));
    }
}

juce::ValueTree MidiLearn::toTree() const
{
    juce::ValueTree t (treeId);
    for (int cc = 0; cc < 128; ++cc)
    {
        const int p = ccToParam[cc].load();
        if (p < 0) continue;
        juce::ValueTree m ("CC");
        m.setProperty ("cc", cc, nullptr);
        m.setProperty ("param", tsp::spec (p).id, nullptr);
        t.appendChild (m, nullptr);
    }
    return t;
}

void MidiLearn::fromTree (const juce::ValueTree& t)
{
    for (auto& c : ccToParam) c.store (-1);
    for (auto m : t)
    {
        const int cc = (int) m.getProperty ("cc", -1);
        const int p = tsp::indexOf (m.getProperty ("param").toString());
        if (cc >= 0 && cc < 128 && p >= 0) ccToParam[cc].store (p);
    }
}
