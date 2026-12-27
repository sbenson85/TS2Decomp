#pragma once
// The text helpers of the HTML parser (RVAs 1.18.0.187): stepping through a page's text a character at a time, white
// space, and the values of tag attributes. Texts are in the default encoding (UTF-8); positions are byte offsets.
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

namespace htmltext {

// A WIDTH or HEIGHT: a number of pixels, or of hundredths of the space there is.
struct Length {
    uint32_t isPercent; // +0
    uint32_t value;     // +4 at most 100 for a percentage
};
static_assert(sizeof(Length) == 8);

// What ALIGN and VALIGN name.
enum class Alignment : uint32_t { kLeft = 0, kRight = 1, kTop = 2, kMiddle = 3, kBottom = 4 };
enum class HorizontalAlignment : uint32_t { kLeft = 0, kCenter = 1, kRight = 2 };

// ISO 8859-1 (a Windows code page number): what the numbers and names of characters stand for, whatever a page's encoding.
constexpr int32_t kLatin1 = 28591;

// 0x987ec2 (__cdecl): the position of the character after the one at `position` (`position` itself at the end).
uint32_t __cdecl NextPosition(const cRZString &text, uint32_t position);
// 0x987ef0 (__cdecl): the position of the character before the one at `position` (0 at the start).
uint32_t __cdecl PreviousPosition(const cRZString &text, uint32_t position);

// 0x987f42 (__cdecl): whether the first of the `length` bytes left is white space; false when there are none.
bool __cdecl IsSpace(const char *text, int32_t length);
// 0x987f1b (__cdecl): the same at a position of a text; false at the end and past it.
bool __cdecl IsSpaceAt(const cRZString &text, uint32_t position);

// 0x981412 (__cdecl): an ASCII letter.
bool __cdecl IsLetter(char c);
// 0x987fe4 (__cdecl)
bool __cdecl IsHexDigit(char c);

// 0x98746c (__cdecl): drops the white space at both ends.
void __cdecl TrimSpace(cRZString &text);

// 0x98736f (__cdecl): takes the inside of a tag apart at its first white space. `tag` keeps the name, in upper case, and
// `attributes` receives the rest. A '/' that ends the tag ("BR/") is dropped, also when it ends an attribute's value.
void __cdecl SplitTag(cRZString &tag, cRZString &attributes);

// 0x988f38 (__cdecl): the white space of a text as it is shown: a single blank for each run of it, or with `keepSpace` (PRE)
// all of it, with a line feed for every way to end a line.
void __cdecl NormalizeSpace(cRZString &text, bool keepSpace);

// 0x9883c4 (__cdecl)
bool __cdecl StartsWith(const cRZString &text, char first);
// 0x9883ea (__cdecl): the first `length` characters are those of `prefix`; false when `prefix` is shorter than that.
bool __cdecl StartsWith(const cRZString &text, uint32_t length, const char *prefix);
// 0x98842c (__cdecl)
bool __cdecl EndsWith(const cRZString &text, char last);

// 0x98839f (__cdecl): a number in decimal, octal ("010") or hexadecimal ("0x10"); 0 without one.
void __cdecl ParseNumber(const cRZString &text, uint32_t *value);
// 0x988308 (__cdecl): "120" or "50%".
void __cdecl ParseLength(const cRZString &text, Length *length);

// 0x988008 (__cdecl): one of the 16 colour names of HTML 4 in any case, or six hexadecimal digits with or without a '#',
// as 0xffRRGGBB. Any other text leaves `color` alone.
void __cdecl ParseColor(const cRZString &text, uint32_t *color);

// A colour as the graphics system draws it, black for text that is none. The image has it inlined into the setters of the
// elements' colours (0x989361, 0x989522, ...) and into the parser (0x984903, ...).
uint32_t ParseNativeColor(const cRZString &text);

// 0x983549 (__cdecl): bottom for any other word. The text is left in upper case.
Alignment __cdecl ParseAlignment(cRZString &text);
// 0x9835c5 (__cdecl): left for any other word. The text is left in upper case.
HorizontalAlignment __cdecl ParseHorizontalAlignment(cRZString &text);

} // namespace htmltext
