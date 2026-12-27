#pragma once
// Reads a control's parameters: from a window's own properties and from the table of `key=value` captions a UI script may
// give it (cTSUIPropertyTable). A reader that finds nothing says false and leaves *value alone, so what it held is the
// default. RVAs are 1.18.0.187.
#include <cstdint>

class cIGZString;
class cTSUIPropertyTable;
namespace ifaces {
class cIGZWin;
}

// 0x743590 (__cdecl): the window's property `id` as text. False without the window or the property.
bool __cdecl GetWindowTextProperty(ifaces::cIGZWin *window, uint32_t id, cIGZString &value);

// 0x744ae3: the text under `key`. False without the key.
bool GetTextProperty(const cTSUIPropertyTable &table, const char *key, cIGZString &value);

// 0x744b39: whether the text under `key` is "true", in any case. False without the key.
bool GetFlagProperty(const cTSUIPropertyTable &table, const char *key, bool &value);
