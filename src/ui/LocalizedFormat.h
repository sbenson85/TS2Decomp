#pragma once
#include <cstdint>

class cRZString;

namespace ui_text {

// 0x7439b0 (__cdecl): appends `format` to `out` with its arguments filled in, and answers how long `out` is now. It knows
// %d (an int32_t, written as the player's language writes numbers), %s (a const char *) and %%; a %0 is copied as it
// stands. Unlike cRZString::Sprintf there are no widths or precisions, and what `out` held stays.
uint32_t __cdecl AppendLocalizedFormat(cRZString *out, const char *format, ...);

} // namespace ui_text
