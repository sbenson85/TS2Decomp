#pragma once
#include <cstdint>

class cIGZString;

namespace ui_text {

// 0x742c1c (__cdecl): cuts whole directories out of the middle of the path until it fits `maxWidth` pixels in the font with
// this id, with the game's ellipsis in their place; the ends themselves are cut when that is not enough. A path that fits
// stays as it is. Does nothing without the font or for a width of 0 or less.
void __cdecl ElidePath(cIGZString *path, uint32_t fontId, int32_t maxWidth);

} // namespace ui_text
