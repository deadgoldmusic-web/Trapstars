#pragma once
#include "Parameters.h"
#include <atomic>

//==============================================================================
/** MacroEngine — the four front-page macros (STAR / GRIT / SPACE / DROP).
    Each macro owns up to kSlots (target parameter, depth) pairs. A macro
    works as a modulation source: the effective value of a target is
        clamp(base_normalised + Σ depth * macro, 0, 1)
    so the target knob keeps its own value and its own automation lane.
    Slots are lock-free atomics: the UI edits, the audio thread reads. */
class MacroEngine
{
public:
    static constexpr int kSlots = 12;

    struct Slot { std::atomic<int> param { -1 }; std::atomic<float> depth { 0.f }; };

    void clearAll();
    void clear (int macro);
    /** adds or updates a mapping; returns false if the macro is full */
    bool assign (int macro, int param, float depth);
    void remove (int macro, int param);
    float getDepth (int macro, int param) const;   // 0 if unmapped
    int  numMappings (int macro) const;

    /** Audio thread: apply all macros to an array of normalised values. */
    void apply (float* normalised, const float* macroValues01) const;

    juce::ValueTree toTree() const;
    void fromTree (const juce::ValueTree& t);

    static const juce::Identifier treeId;

private:
    Slot slots[tsp::kNumMacros][kSlots];
};

//==============================================================================
/** MIDI learn: CC number -> parameter index map, lock-free. */
class MidiLearn
{
public:
    MidiLearn() { for (auto& c : ccToParam) c.store (-1); for (auto& v : pending) v.store (-1.f); }

    void startLearning (int param) { learning.store (param); }
    void cancelLearning()          { learning.store (-1); }
    int  getLearning() const       { return learning.load(); }
    void forget (int param)        { for (auto& c : ccToParam) if (c.load() == param) c.store (-1); }
    int  ccFor (int param) const   { for (int i = 0; i < 128; ++i) if (ccToParam[i].load() == param) return i; return -1; }

    /** Audio thread. */
    void handleCC (int cc, int value)
    {
        if (cc < 0 || cc > 127) return;
        const int l = learning.load();
        if (l >= 0) { forget (l); ccToParam[cc].store (l); learning.store (-1); }
        const int p = ccToParam[cc].load();
        if (p >= 0) pending[p].store ((float) value / 127.f);
    }

    /** Message thread: returns (param, value) pairs to push to the host. */
    template <typename Fn> void drainPending (Fn&& fn)
    {
        for (int p = 0; p < tsp::NumParams; ++p)
        {
            const float v = pending[p].exchange (-1.f);
            if (v >= 0.f) fn (p, v);
        }
    }

    juce::ValueTree toTree() const;
    void fromTree (const juce::ValueTree& t);
    static const juce::Identifier treeId;

private:
    std::atomic<int> ccToParam[128];
    std::atomic<float> pending[tsp::NumParams];
    std::atomic<int> learning { -1 };
};
