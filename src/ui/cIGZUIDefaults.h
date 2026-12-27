#pragma once

#include <cstdint>

#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"

class cIGZFont;
class cIGZString;
class cRZString;

namespace gz_ui_defaults_detail {
class FontBase : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual cIGZFont *GetFont(uint32_t fontId) = 0; // 5 the font object for a font id
};

class ColorBase : public padslots::PadAfter<FontBase, 26> {
public:
    virtual uint32_t GetColor(uint32_t colorId) = 0; // 32 a colour by id (0x8963f6c: the transparent colour of window buffers)
};
} // namespace gz_ui_defaults_detail

// The UI defaults service (the cached object 0x10f51b0 of GetCachedServiceObjectB; cGZWinText and cGZWinBtn read fonts from it).
class cIGZUIDefaults : public padslots::PadAfter<gz_ui_defaults_detail::ColorBase, 4> {
public:
    // 37 / 38: the service's id -> font name table (cGZWinCtrlMgr's slots 37 / 38, its +0xac table, which holds strings).
    virtual cIGZString *GetFontName(uint32_t fontId) = 0;   // 37 the name of a font id (not counted), or null
    virtual uint32_t FindFontId(const cRZString *name) = 0; // 38 the font id of a name (the name's IsEqual, case-sensitive)
};
