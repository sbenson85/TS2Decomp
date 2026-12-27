// Differential tests for cAnimScene's cIAnimScene face (lane 261120c, row AN-5c): AddEvent (0xa1b8f0), Erase (0xa1c490),
// Rebase (0xa1bab0) and the getters (slots 4-11). Each body is called through the face's vtable copy (scfx::FaceTables:
// the image's thunks on the original side, our bodies on ours), whose slots 4-11 are logged and, in decoy mode, answer
// from tables (and may throw). Objects are built by the image's constructor, then laid with events. Fixture:
// tests/anim_res_scene_fx.h.
#include "anim_res_scene_fx.h"

namespace {

using namespace scfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

using AddFn = void(__fastcall *)(void *, void *, float, const char *, const char *, const char *, const char *,
                                 const char *);
using IndexFn = void(__fastcall *)(void *, void *, uint32_t);
using VoidFn = void(__fastcall *)(void *, void *);

// Where an event of `time` goes among `times[0..count)` (searched from the end: before the trailing times above it).
unsigned PlaceOf(float time, const float *times, unsigned count)
{
    unsigned at = count;
    while (at > 0 && !(time >= times[at - 1])) --at;
    return at;
}

bool HasLong(const Laid &s)
{
    for (const auto &t : s.texts)
        for (uint8_t k : t)
            if (std::strlen(kTexts[k]) > 15) return true;
    return false;
}

} // namespace

// ---- 0xa1b8f0: AddEvent (slot 0) ----
DIFF_TEST(AnimScene_AddEvent, 0xa1b8f0)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"appended", "inserted inside", "inserted first", "list grows",
                                        "allocation fails", "decoy answers", "decoy throws", "NaN time",
                                        "long texts", "equal time", "probe sees the list's end"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 6, rng() % 3 != 0);
        const bool decoy = rng() % 4 == 0;
        std::mt19937 decoyRng(rng());
        const uint32_t decoyCount = s.count ? rng() % (s.count + 1) : 0;
        float time = rng() % 4 == 0 && s.count ? s.times[rng() % s.count] : kTimes[rng() % std::size(kTimes)];
        if (rng() % 5 == 0) time = float(int(rng() % 64) - 16) / 4.f;
        unsigned texts[5];
        for (unsigned &k : texts) k = DrawText(rng, rng() % 3 != 0);
        const int failAt = rng() % 3 == 0 ? int(1 + rng() % 8) : 0;
        const uint32_t throwAt = decoy && rng() % 3 != 0 ? 1 + rng() % 4 : 0;
        const bool probe = rng() % 4 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended[2] = {0, 0};
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            std::mt19937 dr = decoyRng;
            DrawDecoy(dr, decoyCount);
            FaceTables(gObj, side, decoy);
            if (probe) gProbe[0] = gObj + 0x30;
            Blob &b = out[side];
            ended[side] = Ended(b, [&] {
                gFailAt = failAt;
                gThrowAt = throwAt;
                reinterpret_cast<AddFn>(gSceneVt[0])(gObj + Obj::kFaceOffset, nullptr, time, kTexts[texts[0]],
                                                     kTexts[texts[1]], kTexts[texts[2]], kTexts[texts[3]],
                                                     kTexts[texts[4]]);
            });
            gFailAt = 0, gThrowAt = 0, gProbe[0] = nullptr;
            scfx::gConstructorThrew = ended[side] != 0 && failAt != 0; // the room's table word: see anim_res_scene_fx.h
            scfx::DumpObject(b, gObj);
            scfx::gConstructorThrew = false;
            Events(b);
            EndSide(b);
        }
        const unsigned at = decoy ? PlaceOf(time, gDecoyTimes, decoyCount) : PlaceOf(time, s.times.data(), s.count);
        const unsigned count = decoy ? decoyCount : s.count;
        if (!ended[0]) {
            paths.Hit(at == count ? 0 : at ? 1 : 2);
            if (s.count == s.room) paths.Hit(3);
        } else if (failAt) {
            paths.Hit(4);
        }
        if (decoy) paths.Hit(ended[0] && !failAt ? 6 : 5);
        if (time != time) paths.Hit(7);
        bool longText = HasLong(s);
        for (unsigned k : texts) longText |= std::strlen(kTexts[k]) > 15;
        if (longText) paths.Hit(8);
        for (unsigned i = 0; i < s.count && !decoy; ++i)
            if (s.times[i] == time) {
                paths.Hit(9);
                break;
            }
        if (probe && s.count) paths.Hit(10);
        if (!svcfx::Same(ctx, out[0], out[1], "add event", seed)) return;
    }
    paths.Check(ctx, "add event");
}

// ---- 0xa1c490: Erase (slot 1) ----
DIFF_TEST(AnimScene_Erase, 0xa1c490)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"last", "first", "inside", "allocation fails", "long texts", "only one"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        do s = DrawLaid(rng, 6, rng() % 4 == 0);
        while (!s.count);
        const uint32_t index = rng() % 3 == 0 ? s.count - 1 : rng() % s.count;
        const int failAt = rng() % 2 ? int(1 + rng() % 3) : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                reinterpret_cast<IndexFn>(gSceneVt[1])(gObj + Obj::kFaceOffset, nullptr, index);
            });
            gFailAt = 0;
            if (!side) ended = e;
            scfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(index + 1 == s.count ? 0 : index == 0 ? 1 : 2);
        if (ended) paths.Hit(3);
        if (HasLong(s)) paths.Hit(4);
        if (s.count == 1) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "erase", seed)) return;
    }
    paths.Check(ctx, "erase");
}

// ---- 0xa1bab0: Rebase (slot 2) ----
namespace {
// (lane 261122k) After the decoy's second call (GetTime(0), after Count) the list's begin moves on by one event (the
// first left behind: the same leak on both sides): Rebase reads where the list is after that call, or before it.
unsigned gRebaseCalls = 0;
void ShiftBegin()
{
    if (++gRebaseCalls != 2) return;
    Ev(evMut);
    Put(gObj + 0x2c, Word(gObj + 0x2c) + kEventSize);
}
} // namespace

DIFF_TEST(AnimScene_Rebase, 0xa1bab0)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"empty", "events", "decoy count", "decoy past the end", "decoy throws",
                                        "NaN first", "probe", "list moved by the first time's call"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 6, true);
        const bool decoy = rng() % 3 == 0;
        std::mt19937 decoyRng(rng());
        const uint32_t decoyCount = s.room ? rng() % (s.room + 1) : 0;
        const uint32_t throwAt = decoy && rng() % 3 == 0 ? 1 + rng() % 2 : 0;
        const bool probe = rng() % 4 == 0;
        const unsigned layout = rng();
        // no draw of its own, so every draw of a seed is as it was
        const bool shift = decoy && !throwAt && s.count >= 2 && decoyCount >= 1 && decoyCount < s.count;
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            std::mt19937 dr = decoyRng;
            DrawDecoy(dr, decoyCount);
            FaceTables(gObj, side, decoy);
            if (probe && s.count) gDataProbe = Ptr(Word(gObj + 0x2c)); // the first event's time
            gRebaseCalls = 0;
            if (shift) gMutate = &ShiftBegin;
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                reinterpret_cast<VoidFn>(gSceneVt[2])(gObj + Obj::kFaceOffset, nullptr);
            });
            gThrowAt = 0, gDataProbe = nullptr, gMutate = nullptr;
            if (!side) ended = e;
            scfx::DumpObject(b, gObj);
            if (s.room) // the room past the end, as times
                for (uint32_t at = Word(gObj + 0x30); at < Word(gObj + 0x34); at += kEventSize) b.push_back(Word(Ptr(at)));
            Events(b);
            EndSide(b);
        }
        const uint32_t count = decoy ? decoyCount : s.count;
        paths.Hit(count ? 1 : 0);
        if (decoy) paths.Hit(ended ? 4 : 2);
        if (decoy && decoyCount > s.count) paths.Hit(3);
        if (count && (decoy ? gDecoyTimes[0] != gDecoyTimes[0] : s.times[0] != s.times[0])) paths.Hit(5);
        if (probe && s.count) paths.Hit(6);
        if (shift) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "rebase", seed)) return;
    }
    paths.Check(ctx, "rebase");
}

namespace {

// A decoy cRZString vtable (a copy of the image's 34 slots) whose slot 5 (ToChar) logs its string and answers another
// text: a getter must ask the string through its vtable, not read the buffer.
void *gDecoyStringVt[34];
const char *__fastcall DecoyToChar(const void *s, void *)
{
    Ev(0x7e05), Ev(Rec(P(s)));
    return gText + 0x200;
}
void LayDecoyStrings()
{
    std::memcpy(gDecoyStringVt, GameAddress<const void>(cRZString::kVTable), sizeof(gDecoyStringVt));
    gDecoyStringVt[5] = reinterpret_cast<void *>(&DecoyToChar);
    std::strcpy(gText + 0x200, "decoy text");
    svcfx::AddRange(gDecoyStringVt, sizeof(gDecoyStringVt), 0x26000000);
}

// One getter (slots 4-11) through the vtable copy: laid events, an index in range (GetTime: in the room), for slot 10
// also the list's words drawn (any difference), and the answer logged (a time's bits, a text's place and bytes). A text
// getter's string may have the decoy vtable for the call.
void RunGetter(difftest::Context &ctx, unsigned slot, const char *what)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    scfx::Scope scope;
    static const char *const names[] = {"first", "last", "inside", "long text", "empty text", "raw list words",
                                        "past the end", "decoy string"};
    Paths<std::size(names)> paths{names};
    const bool indexed = slot >= 4 && slot <= 9;
    for (uint32_t seed = 0; seed < 1300; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        do s = DrawLaid(rng, 6, rng() % 2 != 0);
        while (indexed && !s.count);
        const uint32_t room = slot == 4 ? s.room : s.count;
        const uint32_t index = indexed ? (rng() % 3 == 0 ? room - 1 : rng() % 4 == 0 ? 0 : rng() % room) : 0;
        const bool raw = slot == 10 && rng() % 2;
        uint32_t rawBegin = 0, rawEnd = 0;
        if (raw) {
            rawBegin = rng() % 4 ? rng() : 0;
            const unsigned how = rng() % 4;
            rawEnd = how == 0   ? rawBegin + kEventSize * (rng() % 0x10000) + rng() % kEventSize
                     : how == 1 ? rawBegin - kEventSize * (rng() % 0x10000) - rng() % kEventSize
                     : how == 2 ? rawBegin + 0x80000000u + rng() % 0x1000
                                : rng();
        }
        const bool texts = slot >= 5 && slot != 10;
        const bool decoyString = texts && rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            LayDecoyStrings();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            uint32_t saved[2] = {Word(gObj + 0x2c), Word(gObj + 0x30)};
            if (raw) Put(gObj + 0x2c, rawBegin), Put(gObj + 0x30, rawEnd);
            // the getter's string: the name (+0x38), or text slot - 5 of the event (at +4, 0x20 bytes each)
            uint8_t *const string = slot == 11 ? gObj + 0x38
                                    : texts    ? static_cast<uint8_t *>(Ptr(Word(gObj + 0x2c))) + index * kEventSize + 4 +
                                                  (slot - 5) * 0x20
                                               : nullptr;
            const uint32_t savedVt = string ? Word(string) : 0;
            if (decoyString) PutP(string, gDecoyStringVt);
            Blob &b = out[side];
            uint32_t answer = 0;
            const char *text = nullptr;
            Ended(b, [&] {
                void *const self = gObj + Obj::kFaceOffset;
                if (slot == 4) {
                    const float t = reinterpret_cast<float(__fastcall *)(void *, void *, uint32_t)>(gSceneVt[4])(
                        self, nullptr, index);
                    std::memcpy(&answer, &t, 4);
                } else if (slot == 10) {
                    answer = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *)>(gSceneVt[10])(self, nullptr));
                } else if (slot == 11) {
                    text = reinterpret_cast<const char *(__fastcall *)(void *, void *)>(gSceneVt[11])(self, nullptr);
                } else {
                    text = reinterpret_cast<const char *(__fastcall *)(void *, void *, uint32_t)>(gSceneVt[slot])(
                        self, nullptr, index);
                }
            });
            if (raw) Put(gObj + 0x2c, saved[0]), Put(gObj + 0x30, saved[1]);
            if (decoyString) Put(string, savedVt);
            b.push_back(answer), b.push_back(Rec(P(text)));
            if (text) LogText(text);
            scfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (slot == 11) {
            const size_t n = std::strlen(kTexts[s.name]);
            paths.Hit(n > 15 ? 3 : n == 0 ? 4 : 2);
            paths.Hit(0), paths.Hit(1), paths.Hit(5), paths.Hit(6);
        } else if (slot == 10) {
            paths.Hit(raw ? 5 : s.count ? 2 : 4);
            paths.Hit(0), paths.Hit(1), paths.Hit(3), paths.Hit(6);
        } else {
            paths.Hit(index == 0 ? 0 : index + 1 == room ? 1 : 2);
            if (slot == 4) {
                paths.Hit(3), paths.Hit(4);
                if (index >= s.count) paths.Hit(6);
            } else {
                paths.Hit(6);
                const size_t n = std::strlen(kTexts[s.texts[index][slot - 5]]);
                if (n > 15) paths.Hit(3);
                if (n == 0) paths.Hit(4);
            }
            paths.Hit(5);
        }
        if (decoyString || !texts) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

} // namespace

DIFF_TEST(AnimScene_GetTime, 0xa1c5c0) { RunGetter(ctx, 4, "get time"); }
DIFF_TEST(AnimScene_GetAnimName, 0xa1bbb0) { RunGetter(ctx, 5, "get anim name"); }
DIFF_TEST(AnimScene_GetObjectName, 0xa1bd10) { RunGetter(ctx, 6, "get object name"); }
DIFF_TEST(AnimScene_GetParentName, 0xa1bd60) { RunGetter(ctx, 7, "get parent name"); }
DIFF_TEST(AnimScene_GetBoneName, 0xa1bbe0) { RunGetter(ctx, 8, "get bone name"); }
DIFF_TEST(AnimScene_GetOtherName, 0xa1bd30) { RunGetter(ctx, 9, "get other name"); }
DIFF_TEST(AnimScene_Count, 0xa1bcf0) { RunGetter(ctx, 10, "count"); }
DIFF_TEST(AnimScene_GetName, 0xa1bc00) { RunGetter(ctx, 11, "get name"); }
