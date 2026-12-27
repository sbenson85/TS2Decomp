#pragma once
#include <cstdint>

class cIGZString;
class cIGZWin;
class cRZString;

namespace ui_text {

// 0x74190e (__cdecl): cuts `text` to what fits a width by height box in the font with this id and ends it with the game's
// ellipsis; a text that fits stays as it is. With `wrap` the text may take several lines. Does nothing without the font.
void __cdecl ElideText(cRZString *text, uint32_t fontId, int32_t width, int32_t height, bool wrap);

// 0x7446ac (__cdecl): makes `text` the caption of a label or button, cut to its size less `margin` of its width. A window
// that is neither, or that has no font, gets the text whole.
void __cdecl SetElidedCaption(cIGZWin *window, const cIGZString *text, int32_t margin);

} // namespace ui_text
