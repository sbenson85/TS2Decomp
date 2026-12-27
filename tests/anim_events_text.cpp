// Differential tests for the event keys' "key=value" text helpers (lane 261118k, row AN-3b): 0xaf46e0 (a property's
// value, copied out) and 0xaf4900 (a property set, added or removed). Fixture: tests/anim_events_fixture.h.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using nGZSceneDBAnim::EventKeyText;

// The out string's Copy (slot 17): its argument's text, through the argument's own slots.
uint32_t OutCopy(Fake *, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return 0;
}
// The text's ToChar (slot 5): the case's text.
uint32_t TextToChar(Fake *, unsigned, const uint32_t *) { return P(gText); }

char DrawSep(std::mt19937 &rng) { return rng() % 3 ? kSeps[rng() % 3] : kSeps[rng() % std::size(kSeps)]; }

// A key to look up: mostly one the list holds (its first characters up to the '='), else one drawn.
std::string LookupKey(std::mt19937 &rng, const std::string &list, char sep)
{
    if (rng() % 3 == 0 || list.empty()) return DrawKey(rng);
    std::vector<std::string> keys;
    size_t i = 0;
    while (i < list.size()) {
        size_t end = list.find(sep, i);
        if (end == std::string::npos) end = list.size();
        const size_t eq = list.find('=', i);
        if (eq != std::string::npos && eq < end) keys.push_back(list.substr(i, eq - i));
        i = end + 1;
    }
    if (keys.empty()) return DrawKey(rng);
    std::string k = keys[rng() % keys.size()];
    if (rng() % 4 == 0)
        for (char &c : k) c = char(c >= 'a' && c <= 'z' ? c - 32 : c >= 'A' && c <= 'Z' ? c + 32 : c); // case flipped
    if (rng() % 6 == 0 && !k.empty()) k.pop_back(); // a prefix of the key
    return k;
}

void Classify(const std::string &list, const std::string &key, char sep, unsigned &found, unsigned &first)
{
    // Whether a segment starts with key + "=" (case-insensitively), and whether it is the first segment.
    found = 0, first = 0;
    const std::string prefix = key + "=";
    size_t i = 0;
    bool start = true;
    while (i < list.size()) {
        if (_strnicmp(list.c_str() + i, prefix.c_str(), prefix.size()) == 0) {
            found = 1, first = start;
            return;
        }
        const size_t end = list.find(sep, i);
        if (end == std::string::npos) return;
        i = end + 1, start = false;
    }
}

// ---- 0xaf46e0: (text, key, out, sep) ----
DIFF_TEST(EventKeyText_GetProperty, 0xaf46e0)
{
    using Fn = void(__cdecl *)(const char *, const char *, cIGZString *, char);
    const Fn fns[2] = {ctx.Original<Fn>(0xaf46e0), &EventKeyText::GetProperty};
    Scope scope;
    static const char *const names[] = {"found",       "not found",     "first segment", "later segment",
                                        "separator 0", "separator 10",  "other separator", "empty text",
                                        "long value",  "copy throws",   "alloc fails",   "long key"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed);
        const char sep = DrawSep(rng);
        std::string list = DrawList(rng, sep);
        const std::string key = LookupKey(rng, list, sep);
        const unsigned how = rng() % 6;
        const uint32_t throwAt = how == 0 ? 1 : 0;
        const int failAt = how == 1 || how == 2 ? int(1 + rng() % 3) : 0;
        Blob out[2];
        unsigned news = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            PutText(gText, sizeof(gText), list, sep);
            Fake &outFake = gFakes[0];
            outFake.Set(17, "p", 0, &OutCopy);
            gThrowAt = throwAt;
            Blob &b = out[side];
            Ended(b, [&] {
                gFailAt = failAt;
                fns[side](gText, key.c_str(), reinterpret_cast<cIGZString *>(&outFake), sep);
            });
            news = unsigned(gNews);
            Events(b);
            EndSide(b);
        }
        unsigned found, first;
        Classify(list, key, sep, found, first);
        paths.Hit(found ? 0 : 1);
        if (found) paths.Hit(first ? 2 : 3);
        paths.Hit(sep == 0 ? 4 : sep == 10 ? 5 : 6);
        if (list.empty()) paths.Hit(7);
        if (news > 1) paths.Hit(8);
        if (throwAt) paths.Hit(9);
        if (failAt && int(news) >= failAt) paths.Hit(10);
        if (key.size() >= 15) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "text get", seed)) return;
    }
    paths.Check(ctx, "text get");
}

// ---- 0xaf4900: (text, key, value, sep) ----
DIFF_TEST(EventKeyText_SetProperty, 0xaf4900)
{
    using Fn = void(__cdecl *)(cIGZString *, const char *, const char *, char);
    const Fn fns[2] = {ctx.Original<Fn>(0xaf4900), &EventKeyText::SetProperty};
    Scope scope;
    static const char *const names[] = {"replaced",        "removed (null value)", "added",        "nothing (absent, null)",
                                        "separator 0",     "separator 10",         "other separator", "empty text",
                                        "ends with separator", "FromChar throws",   "alloc fails",  "long result"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed + 100000);
        const char sep = DrawSep(rng);
        std::string list = DrawList(rng, sep);
        const std::string key = LookupKey(rng, list, sep);
        const bool nullValue = rng() % 4 == 0;
        const std::string value = DrawValue(rng);
        const unsigned how = rng() % 7;
        const uint32_t throwAt = how == 0 ? 1 + rng() % 2 : 0; // ToChar or FromChar
        const int failAt = how == 1 ? int(1 + rng() % 6) : 0;
        Blob out[2];
        unsigned news = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            PutText(gText, sizeof(gText), list, sep);
            Fake &text = gFakes[0];
            text.Set(5, "", 0, &TextToChar);
            text.Set(4, "t");
            gThrowAt = throwAt;
            Blob &b = out[side];
            Ended(b, [&] {
                gFailAt = failAt;
                fns[side](reinterpret_cast<cIGZString *>(&text), key.c_str(), nullValue ? nullptr : value.c_str(), sep);
            });
            news = unsigned(gNews);
            Events(b);
            EndSide(b);
        }
        unsigned found, first;
        Classify(list, key, sep, found, first);
        paths.Hit(found ? (nullValue ? 1 : 0) : (nullValue ? 3 : 2));
        paths.Hit(sep == 0 ? 4 : sep == 10 ? 5 : 6);
        if (list.empty()) paths.Hit(7);
        if (!list.empty() && list.back() == sep) paths.Hit(8);
        if (throwAt == 2) paths.Hit(9);
        if (failAt && int(news) >= failAt) paths.Hit(10);
        if (news > 2) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "text set", seed)) return;
    }
    paths.Check(ctx, "text set");
}

} // namespace
