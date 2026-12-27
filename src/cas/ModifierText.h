#pragma once
// A modifier of a sim's shape as text, "name:kind:weight" (what neighbourhood sims and outfits keep; slots 41 and 42 of
// cTSCASBodyPartSystem read and write lists of them).
#include <cstdint>

class cRZString;

namespace nTSCASCore {

// 0xb5ebe0 (cdecl, al): the three parts of `text`, which may be separated by ';' too (older files). The name is assigned in
// any case; false, with the numbers left alone, when the text has no kind or no weight.
bool __cdecl ParseModifierText(const cRZString *text, cRZString *name, int32_t *kind, float *weight);
// 0xb5f0b0 (cdecl, al): the text of the three; always true.
bool __cdecl FormatModifierText(const cRZString *name, const int32_t *kind, const float *weight, cRZString *text);

} // namespace nTSCASCore
