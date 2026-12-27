#pragma once
#include <cstdint>

class cIGZString;
class cRZString;

// Names the UI puts together from the game's text. RVAs are 1.18.0.187.
namespace ui_text {

// 0x743aef (__cdecl): a Sim's full name in the order of the game's language; without a language service "first last", or
// whichever of the two is not empty. The answer is one string kept for the program's life, overwritten by the next call.
const cRZString *__cdecl JoinFullName(const cRZString *first, const cRZString *last);

// 0x7431f3 (__cdecl): the name of a day of the week, 1 to 7, from the game's own string table; any other day gets the
// table's first text. False, with `out` left alone, when the table is not there.
bool __cdecl GetWeekdayName(uint8_t day, cIGZString *out);

// 0x7433ae (__cdecl): another name of the day, the one before the time in the live mode panel. Otherwise as GetWeekdayName.
bool __cdecl GetWeekdayShortName(uint8_t day, cIGZString *out);

// 0x74311f (__cdecl): the letter a day of the week, 1 to 7, is marked with. Otherwise as GetWeekdayName.
bool __cdecl GetWeekdayLetter(uint8_t day, cIGZString *out);

// 0x722428 (__cdecl): the name of a college major in the game's phrase for one. The answer is one string kept for the
// program's life, overwritten by the next call.
const cRZString *__cdecl FormatMajorName(const cIGZString *name);

} // namespace ui_text
