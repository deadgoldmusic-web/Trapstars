#pragma once
#include "MacroEngine.h"
#include <vector>

//==============================================================================
/** The four MODES (bottom tab bar). Each one is a starting chain (parameter
    values that differ from the defaults) plus a macro mapping. Presets are
    stored as "mode + overrides", so a preset only lists what it changes. */
namespace modes
{
enum Mode { Trap = 0, Edm, Demon, Angel, NumModes };

const char* name (int mode);
int fromName (const juce::String&);   // defaults to Trap

struct Value   { tsp::P param; float value; };            // real (denormalised) value
struct Mapping { int macro; tsp::P param; float depth; };  // depth in normalised units, -1..1

const std::vector<Value>&   chain (int mode);
const std::vector<Mapping>& macros (int mode);
}
