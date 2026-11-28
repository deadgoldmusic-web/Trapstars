#pragma once
#include "DspCommon.h"

namespace tsdsp
{
//==============================================================================
/** Retune: turns the detected pitch into a semitone correction.

    Priority of the target note:
      1. a held MIDI note (when MIDI Pitch Target is on) -> play melodies with your voice
      2. FLATTEN: one fixed note (key + octave) -> robotic drone
      3. RETUNE: nearest note of Key + Scale, with hysteresis
    SPEED is the correction time constant (0 ms = hard snap). */
class Retune
{
public:
    struct Settings
    {
        bool  retune = false, flatten = false, midiTarget = true;
        int   key = 0, scale = 0, flattenKey = 0, flattenOct = 3;
        float speedMs = 10.f;
    };

    void prepare (double sampleRate) { sr = sampleRate; corr.prepare (sr, 10.f, 0.f); currentTarget = -1.f; heldNote = -1; }
    void reset()                      { corr.snap (0.f); currentTarget = -1.f; }

    void noteOn (int note)  { heldNote = note; }
    void noteOff (int note) { if (note == heldNote) heldNote = -1; }
    void allNotesOff()      { heldNote = -1; }
    int  getHeldNote() const { return heldNote; }

    bool isActive (const Settings& s) const { return s.retune || s.flatten || (s.midiTarget && heldNote >= 0); }

    /** Call once per sub-block of n samples. Returns smoothed correction in semitones. */
    float process (const Settings& s, float detectedHz, bool voiced, int n)
    {
        corr.setTime (std::max (s.speedMs, 0.01f));
        if (! isActive (s)) { corr.setTarget (0.f); currentTarget = -1.f; return corr.skip (n); }

        if (voiced && detectedHz > 20.f)
        {
            const float note = freqToMidi (detectedHz);
            float target;
            if (s.midiTarget && heldNote >= 0)  target = (float) heldNote;
            else if (s.flatten)                 target = (float) ((s.flattenOct + 1) * 12 + s.flattenKey);
            else                                target = nearestInScale (note, s.key, s.scale);
            currentTarget = target;
            corr.setTarget (std::clamp (target - note, -36.f, 36.f));
            if (s.speedMs <= 0.01f) corr.snap (corr.target);
        }
        // unvoiced: hold the last correction so consonants don't warble
        return corr.skip (n);
    }

    float getTargetNote() const { return currentTarget; }

    static bool inScale (int pitchClass, int key, int scale)
    {
        static const int masks[5][12] = {
            { 1,1,1,1,1,1,1,1,1,1,1,1 },   // chromatic
            { 1,0,1,0,1,1,0,1,0,1,0,1 },   // major
            { 1,0,1,1,0,1,0,1,1,0,1,0 },   // natural minor
            { 1,1,0,1,0,1,0,1,1,0,1,0 },   // phrygian
            { 1,0,1,1,0,1,0,1,1,0,0,1 },   // harmonic minor
        };
        const int rel = ((pitchClass - key) % 12 + 12) % 12;
        return masks[std::clamp (scale, 0, 4)][rel] != 0;
    }

private:
    float nearestInScale (float note, int key, int scale)
    {
        // hysteresis: stay on the current target until we are clearly closer to another
        if (currentTarget >= 0.f && std::abs (note - currentTarget) < 0.62f
            && inScale ((int) currentTarget % 12, key, scale))
            return currentTarget;

        const int base = (int) std::round (note);
        float best = (float) base; float bestD = 100.f;
        for (int d = -6; d <= 6; ++d)
        {
            const int cand = base + d;
            if (inScale (((cand % 12) + 12) % 12, key, scale))
            {
                const float dist = std::abs ((float) cand - note);
                if (dist < bestD) { bestD = dist; best = (float) cand; }
            }
        }
        return best;
    }

    double sr = 44100.0;
    Smoother corr;
    float currentTarget = -1.f;
    int heldNote = -1;
};
} // namespace tsdsp
