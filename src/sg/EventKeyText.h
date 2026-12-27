#pragma once
#include <cstdint>

class cIGZString;

// The "key=value" property text of an event key's name (lane 261118k, row AN-3b): segments separated by one character
// (10, a line feed, for every caller in the image), each "key=value", the key matched without regard to case (the CRT's
// _strnicmp over the key and its "="). RVAs are 1.18.0.187.
namespace nGZSceneDBAnim {

struct EventKeyText {
    // 0xaf46e0 (cdecl): the value of the first segment whose start matches key + "=" (the characters up to the next
    // separator or the end), copied into `out` through its slot 17 (Copy); an empty string when no segment matches.
    static void __cdecl GetProperty(const char *text, const char *key, cIGZString *out, char separator);
    // 0xaf4900 (cdecl): rebuilds `text` (read through its slot 5, stored back through its slot 4, FromChar): every
    // segment matching key + "=" is dropped, and replaced by key=value plus a separator when `value` is not null (a
    // separator only when the text so far does not already end in one); other segments are kept with their separator.
    // When no segment matched and `value` is not null, key=value is appended after a separator, and one more follows.
    static void __cdecl SetProperty(cIGZString *text, const char *key, const char *value, char separator);
};

} // namespace nGZSceneDBAnim
