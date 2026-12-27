#include "sg/EventKeyText.h"

#include "game/vtable.h"
#include "rz/StringKeyParser.h" // cRZStringHelpers::EndsWith
#include "rz/cRZString.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

// From a segment that did not match: past its characters and the separator that ends it. At the end of the text the
// NUL is stepped over only when it is the separator.
// ORIGINAL-BUG: with a separator of 0 both helpers so step past the text's NUL and go on reading what follows it.
const char *SkipSegment(const char *p, char separator)
{
    while (*p != separator && *p) ++p;
    if (*p == separator) ++p;
    return p;
}

} // namespace

// 0xaf46e0. Only the first matching segment is read; the result is copied out even when nothing matched.
void __cdecl EventKeyText::GetProperty(const char *text, const char *key, cIGZString *out, char separator)
{
    cRZString result;
    cRZString prefix(key);
    prefix.Append("=");
    const uint32_t prefixLength = prefix.Strlen();
    const char *p = text;
    while (*p) {
        if (_strnicmp(p, prefix.ToChar(), prefixLength) == 0) {
            // The value, a character at a time (the original appends each through a one-character string).
            char one[2] = {0, 0};
            for (p += prefixLength; *p != separator && *p; ++p) {
                one[0] = *p;
                result.Append(one);
            }
            break;
        }
        p = SkipSegment(p, separator);
    }
    static_cast<cIGZString *>(out)->Copy(*result.AsInterface());
}

// 0xaf4900. The separator is appended as a one-character string, so a separator of 0 appends nothing.
void __cdecl EventKeyText::SetProperty(cIGZString *text, const char *key, const char *value, char separator)
{
    cRZString result;
    const char separatorText[2] = {separator, 0};
    cRZString prefix(key);
    prefix.Append("=");
    const uint32_t prefixLength = prefix.Strlen();
    cRZStringHelpers *const helpers = reinterpret_cast<cRZStringHelpers *>(&result);
    bool found = false;
    const char *p = static_cast<cIGZString *>(text)->ToChar();
    while (*p) {
        if (_strnicmp(p, prefix.ToChar(), prefixLength) == 0) {
            if (value) {
                found = true;
                result.Append(prefix.ToChar());
                result.Append(value);
                if (!helpers->EndsWith(separatorText, 1, 1)) result.Append(separatorText);
            }
            p = SkipSegment(p + prefixLength, separator);
        } else {
            char one[2] = {0, 0};
            for (; *p != separator && *p; ++p) {
                one[0] = *p;
                result.Append(one);
            }
            if (*p == separator) {
                // ORIGINAL-BUG: with a separator of 0 this steps past the NUL too (see SkipSegment).
                one[0] = *p;
                result.Append(one);
                ++p;
            }
        }
    }
    if (!found && value) {
        if (!helpers->EndsWith(separatorText, 1, 1)) result.Append(separatorText);
        result.Append(prefix.ToChar());
        result.Append(value);
        if (!helpers->EndsWith(separatorText, 1, 1)) result.Append(separatorText);
    }
    static_cast<cIGZString *>(text)->FromChar(result.ToChar());
}

} // namespace nGZSceneDBAnim
