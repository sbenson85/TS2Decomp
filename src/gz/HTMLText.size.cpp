#include "gz/HTMLText.h"

#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "rz/RZTextChars.h"
#include "rz/RZTextConvert.h"
#include "rz/StringKeyParser.h"

#include <cstdlib>

namespace htmltext {
namespace {

struct NamedColor {
    const char *name;
    const char *value;
};
constexpr NamedColor kNamedColors[] = {
    {"BLACK", "#000000"},  {"SILVER", "#C0C0C0"}, {"GRAY", "#808080"},   {"WHITE", "#FFFFFF"},
    {"MAROON", "#800000"}, {"RED", "#FF0000"},    {"PURPLE", "#800080"}, {"FUCHSIA", "#FF00FF"},
    {"GREEN", "#008000"},  {"LIME", "#00FF00"},   {"OLIVE", "#808000"},  {"YELLOW", "#FFFF00"},
    {"NAVY", "#000080"},   {"BLUE", "#0000FF"},   {"TEAL", "#008080"},   {"AQUA", "#00FFFF"},
};

constexpr uint32_t kOpaque = 0xff000000;
constexpr size_t kColorDigits = 6;

} // namespace

uint32_t __cdecl NextPosition(const cRZString &text, uint32_t position)
{
    return position + RZText::CharLength(text.mString.c_str() + position, text.Strlen() - position, RZText::kDefault);
}

uint32_t __cdecl PreviousPosition(const cRZString &text, uint32_t position)
{
    return position - RZText::PrevCharLength(text.mString.c_str() + position, position, RZText::kDefault);
}

// The original also has a way for a default encoding that is not UTF-8, which it never is (RZText::DefaultEncoding).
bool __cdecl IsSpace(const char *text, int32_t length)
{
    if (length <= 0) return false;
    const char c = *text;
    return c == ' ' || c == '\t' || c == '\f' || c == '\r' || c == '\n';
}

bool __cdecl IsSpaceAt(const cRZString &text, uint32_t position)
{
    return IsSpace(text.mString.c_str() + position, static_cast<int32_t>(text.Strlen() - position));
}

bool __cdecl IsLetter(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool __cdecl IsHexDigit(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

void __cdecl TrimSpace(cRZString &text)
{
    const uint32_t length = text.Strlen();
    uint32_t begin = 0;
    while (begin < length && IsSpaceAt(text, begin)) begin = NextPosition(text, begin);
    text.mString.erase(0, begin);

    while (!text.IsEmpty() && IsSpaceAt(text, text.Strlen() - 1)) text.mString.pop_back();
}

void __cdecl SplitTag(cRZString &tag, cRZString &attributes)
{
    uint32_t end = tag.Strlen();
    while (end != 0 && IsSpaceAt(tag, end - 1)) --end;

    // DEVIATION(ub-fix): 0x9873a7 looks at the byte before the text when a tag holds nothing but white space ("< >").
    if (end != 0 && tag.mString[end - 1] == '/') tag.mString.erase(--end);

    uint32_t nameEnd = 0;
    while (nameEnd < end && !IsSpaceAt(tag, nameEnd)) nameEnd = NextPosition(tag, nameEnd);
    if (nameEnd < end) {
        const uint32_t rest = NextPosition(tag, nameEnd);
        attributes.mString.assign(tag.mString, rest, end - rest);
        tag.mString.resize(nameEnd);
    } else {
        attributes.mString.clear();
    }

    TrimSpace(tag);
    rzstring::UpperCase(tag);
    TrimSpace(attributes);
}

void __cdecl NormalizeSpace(cRZString &text, bool keepSpace)
{
    const cRZString source(text);
    const std::string &from = source.mString;
    std::string &to = text.mString;
    to.clear();
    if (keepSpace) {
        for (size_t i = 0; i < from.size(); ++i) {
            if (from[i] == '\r') {
                to += '\n';
                if (i + 1 < from.size() && from[i + 1] == '\n') ++i;
            } else {
                to += from[i];
            }
        }
        return;
    }

    for (uint32_t position = 0; position < from.size();) {
        const uint32_t begin = position;
        const bool isSpace = IsSpaceAt(source, begin);
        do {
            position = NextPosition(source, position);
        } while (position < from.size() && IsSpaceAt(source, position) == isSpace);
        if (isSpace) {
            to += ' ';
        } else {
            to.append(from, begin, position - begin);
        }
    }
}

bool __cdecl StartsWith(const cRZString &text, char first)
{
    return !text.IsEmpty() && text.mString.front() == first;
}

bool __cdecl StartsWith(const cRZString &text, uint32_t length, const char *prefix)
{
    if (text.Strlen() < length) return false;
    for (uint32_t i = 0; i < length; ++i) {
        if (prefix[i] == '\0' || text.mString[i] != prefix[i]) return false;
    }
    return true;
}

bool __cdecl EndsWith(const cRZString &text, char last)
{
    return !text.IsEmpty() && text.mString.back() == last;
}

void __cdecl ParseNumber(const cRZString &text, uint32_t *value)
{
    *value = std::strtoul(text.ToChar(), nullptr, 0);
}

void __cdecl ParseLength(const cRZString &text, Length *length)
{
    length->value = 0;
    length->isPercent = EndsWith(text, '%');
    if (length->isPercent) {
        const cRZString number(text.ToChar(), text.Strlen() - 1);
        length->value = std::strtoul(number.ToChar(), nullptr, 0);
        if (length->value > 100) length->value = 100;
    } else {
        length->value = std::strtoul(text.ToChar(), nullptr, 0);
    }
}

void __cdecl ParseColor(const cRZString &text, uint32_t *color)
{
    cRZString value(text);
    std::string &digits = value.mString;
    if (!digits.empty() && digits[0] != '#') rzstring::UpperCase(value);
    for (const NamedColor &named : kNamedColors) {
        if (digits == named.name) {
            digits = named.value;
            break;
        }
    }

    if (!digits.empty() && digits[0] == '#') digits.erase(0, 1);
    if (digits.size() != kColorDigits) return;
    for (const char digit : digits) {
        if (!IsHexDigit(digit)) return;
    }
    *color = kOpaque | std::strtoul(digits.c_str(), nullptr, 16);
}

uint32_t ParseNativeColor(const cRZString &text)
{
    uint32_t color = kOpaque; // black
    ParseColor(text, &color);
    return GetGraphicSystem()->ConvertRGBToNative(static_cast<uint8_t>(color >> 16), static_cast<uint8_t>(color >> 8),
                                                  static_cast<uint8_t>(color));
}

Alignment __cdecl ParseAlignment(cRZString &text)
{
    rzstring::UpperCase(text);
    if (text.mString == "LEFT") return Alignment::kLeft;
    if (text.mString == "RIGHT") return Alignment::kRight;
    if (text.mString == "TOP") return Alignment::kTop;
    if (text.mString == "MIDDLE") return Alignment::kMiddle;
    return Alignment::kBottom;
}

HorizontalAlignment __cdecl ParseHorizontalAlignment(cRZString &text)
{
    rzstring::UpperCase(text);
    if (text.mString == "RIGHT") return HorizontalAlignment::kRight;
    if (text.mString == "CENTER") return HorizontalAlignment::kCenter;
    return HorizontalAlignment::kLeft;
}

} // namespace htmltext
