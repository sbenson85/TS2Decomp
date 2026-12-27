// Differential tests for cCinematicScene's cICinematicScene face (lane 261120d, row AN-5d): AddActor (0xa1d400),
// Erase (0xa1dd10), SetAutoAnimList (0xa1ddc0) and the getters (slots 8-16). Each body is called through the face's
// vtable copy (cnfx::FaceTables: the image's thunks on the original side, our bodies on ours). Objects are built by the
// image's constructor, then laid with actors. Fixture: tests/anim_res_cinematic_fx.h.
#include "anim_res_cinematic_fx.h"

namespace {

using namespace cnfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

// The flags are bytes the caller pushes as dwords: the upper bytes drawn.
using AddFn = void(__fastcall *)(void *, void *, const char *, const char *, uint32_t, uint32_t, uint32_t, uint32_t,
                                 const char *, const char *);
using IndexFn = void(__fastcall *)(void *, void *, uint32_t);
using SetFn = void *(__fastcall *)(void *, void *, uint32_t, const char *);

// A text handed to a face call: kTexts, or one with a zero byte inside (in gText + 0x100: copied up to it).
const char *ArgText(std::mt19937 &rng, bool shortOnly, bool &zero)
{
    if (rng() % 8 == 0) {
        static const char kZero[] = "ab\0cdefghijklmnopqrstu";
        std::memcpy(gText + 0x100, kZero, sizeof(kZero));
        zero = true;
        return gText + 0x100;
    }
    return kTexts[DrawText(rng, shortOnly)];
}

} // namespace

// ---- 0xa1d400: AddActor (slot 2) ----
DIFF_TEST(CinematicScene_AddActor, 0xa1d400)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const char *const names[] = {"appended", "list grows", "no block", "allocation fails", "null model",
                                        "null anim list", "long texts", "upper flag bytes", "zero inside a text",
                                        "probe sees the list's end"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 5, rng() % 3 != 0);
        bool zero = false;
        const bool shortOnly = rng() % 3 != 0;
        const char *texts[4];
        for (const char *&t : texts) t = ArgText(rng, shortOnly, zero);
        const bool nullModel = rng() % 5 == 0, nullList = rng() % 5 == 0;
        const uint32_t groups = DrawWord(rng);
        uint32_t flags[3];
        bool upper = false;
        for (uint32_t &f : flags) {
            f = DrawBool(rng);
            upper |= (f >> 8) != 0;
        }
        const int failAt = rng() % 3 == 0 ? int(1 + rng() % 10) : 0;
        const bool probe = rng() % 4 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            if (probe) gProbe[0] = gObj + 0x54;
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                reinterpret_cast<AddFn>(gCineVt[2])(gObj + Obj::kFaceOffset, nullptr, texts[0], texts[1], groups,
                                                    flags[0], flags[1], flags[2], nullModel ? nullptr : texts[2],
                                                    nullList ? nullptr : texts[3]);
            });
            gFailAt = 0, gProbe[0] = nullptr;
            if (!side) ended = e;
            scfx::gConstructorThrew = e != 0 && failAt != 0; // the room's table word: see anim_res_scene_fx.h
            cnfx::DumpObject(b, gObj);
            scfx::gConstructorThrew = false;
            Events(b);
            EndSide(b);
        }
        if (!ended) {
            paths.Hit(0);
            if (s.count == s.room) paths.Hit(s.room ? 1 : 2);
        } else {
            paths.Hit(3);
        }
        if (nullModel) paths.Hit(4);
        if (nullList) paths.Hit(5);
        bool longText = HasLong(s);
        for (const char *t : texts) longText |= std::strlen(t) > 15;
        if (longText) paths.Hit(6);
        if (upper) paths.Hit(7);
        if (zero) paths.Hit(8);
        if (probe && s.count) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], "add actor", seed)) return;
    }
    paths.Check(ctx, "add actor");
}

// ---- 0xa1dd10: Erase (slot 3) ----
DIFF_TEST(CinematicScene_Erase, 0xa1dd10)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const char *const names[] = {"last", "first", "inside", "allocation fails", "long texts", "only one",
                                        "at capacity"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        do s = DrawLaid(rng, 5, rng() % 4 == 0);
        while (!s.count);
        const uint32_t index = rng() % 3 == 0 ? s.count - 1 : rng() % s.count;
        const int failAt = rng() % 2 ? int(1 + rng() % 4) : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                reinterpret_cast<IndexFn>(gCineVt[3])(gObj + Obj::kFaceOffset, nullptr, index);
            });
            gFailAt = 0;
            if (!side) ended = e;
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(index + 1 == s.count ? 0 : index == 0 ? 1 : 2);
        if (ended) paths.Hit(3);
        if (HasLong(s)) paths.Hit(4);
        if (s.count == 1) paths.Hit(5);
        if (s.count == s.room) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "erase", seed)) return;
    }
    paths.Check(ctx, "erase");
}

// ---- 0xa1ddc0: SetAutoAnimList (slot 4) ----
DIFF_TEST(CinematicScene_SetAutoAnimList, 0xa1ddc0)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const char *const names[] = {"first", "last", "inside", "allocation fails", "long text", "empty text",
                                        "zero inside the text", "long before"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        do s = DrawLaid(rng, 5, rng() % 2 != 0);
        while (!s.count);
        const uint32_t index = rng() % 3 == 0 ? s.count - 1 : rng() % 4 == 0 ? 0 : rng() % s.count;
        bool zero = false;
        const char *const text = ArgText(rng, rng() % 2 != 0, zero);
        const int failAt = rng() % 3 == 0 ? 1 : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            Blob &b = out[side];
            void *r = nullptr;
            const int e = Ended(b, [&] {
                gFailAt = failAt;
                r = reinterpret_cast<SetFn>(gCineVt[4])(gObj + Obj::kFaceOffset, nullptr, index, text);
            });
            gFailAt = 0;
            if (!side) ended = e;
            b.push_back(Rec(P(r)));
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(index == 0 ? 0 : index + 1 == s.count ? 1 : 2);
        if (ended) paths.Hit(3);
        const size_t n = std::strlen(text);
        if (n > 15) paths.Hit(4);
        if (n == 0) paths.Hit(5);
        if (zero) paths.Hit(6);
        if (!s.actors[index].nullList && std::strlen(kTexts[s.actors[index].texts[3]]) > 15) paths.Hit(7);
        if (!svcfx::Same(ctx, out[0], out[1], "set auto anim list", seed)) return;
    }
    paths.Check(ctx, "set auto anim list");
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

// Where a text getter's string is in an actor.
uint32_t FieldOffset(unsigned slot) { return slot == 8 ? 0 : slot == 9 ? 0x20 : slot == 14 ? 0x48 : 0x68; }
unsigned FieldIndex(unsigned slot) { return slot == 8 ? 0 : slot == 9 ? 1 : slot - 12; }

// One getter (slots 8-16) called directly through the vtable copy's entry (this side's body): laid actors, an index in
// range, for slot 16 also the list's words drawn (any difference), and the answer logged (al for the flags, a text's
// place and bytes). A text getter's string may have the decoy vtable for the call.
void RunGetter(difftest::Context &ctx, unsigned slot, const char *what)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    cnfx::Scope scope;
    static const char *const names[] = {"first", "last", "inside", "long text", "empty text", "raw list words",
                                        "decoy string", "value not 0 or 1"};
    Paths<std::size(names)> paths{names};
    const bool indexed = slot != 16;
    const bool texts = slot == 8 || slot == 9 || slot == 14 || slot == 15;
    for (uint32_t seed = 0; seed < 1300; ++seed) {
        std::mt19937 rng(seed);
        Laid s;
        do s = DrawLaid(rng, 5, rng() % 2 != 0);
        while (indexed && !s.count);
        const uint32_t index = indexed ? (rng() % 3 == 0 ? s.count - 1 : rng() % 4 == 0 ? 0 : rng() % s.count) : 0;
        const bool raw = slot == 16 && rng() % 2;
        uint32_t rawBegin = 0, rawEnd = 0;
        if (raw) {
            rawBegin = rng() % 4 ? rng() : 0;
            const unsigned how = rng() % 4;
            rawEnd = how == 0   ? rawBegin + kActorSize * (rng() % 0x10000) + rng() % kActorSize
                     : how == 1 ? rawBegin - kActorSize * (rng() % 0x10000) - rng() % kActorSize
                     : how == 2 ? rawBegin + 0x80000000u + rng() % 0x1000
                                : rng();
        }
        const bool decoyString = texts && rng() % 3 == 0;
        const unsigned layout = rng();
        Blob out[2];
        uint32_t lastAnswer = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            LayDecoyStrings();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            const uint32_t saved[2] = {Word(gObj + 0x50), Word(gObj + 0x54)};
            if (raw) Put(gObj + 0x50, rawBegin), Put(gObj + 0x54, rawEnd);
            uint8_t *const string =
                texts ? static_cast<uint8_t *>(Ptr(Word(gObj + 0x50))) + index * kActorSize + FieldOffset(slot) : nullptr;
            const uint32_t savedVt = string ? Word(string) : 0;
            if (decoyString) PutP(string, gDecoyStringVt);
            Blob &b = out[side];
            uint32_t answer = 0;
            const char *text = nullptr;
            Ended(b, [&] {
                void *const self = gObj + Obj::kFaceOffset;
                void *const fn = gFaceBody[slot];
                if (slot == 16) answer = uint32_t(reinterpret_cast<int32_t(__fastcall *)(void *, void *)>(fn)(self, nullptr));
                else if (texts)
                    text = reinterpret_cast<const char *(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, index);
                else if (slot == 10)
                    answer = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, index);
                else
                    answer = reinterpret_cast<uint8_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, index);
            });
            if (raw) Put(gObj + 0x50, saved[0]), Put(gObj + 0x54, saved[1]);
            if (decoyString) Put(string, savedVt);
            b.push_back(answer), b.push_back(Rec(P(text)));
            lastAnswer = answer;
            if (text) LogText(text);
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        if (slot == 16) {
            paths.Hit(raw ? 5 : 2);
            paths.Hit(0), paths.Hit(1), paths.Hit(3), paths.Hit(4), paths.Hit(6), paths.Hit(7);
        } else {
            paths.Hit(index == 0 ? 0 : index + 1 == s.count ? 1 : 2);
            if (texts) {
                const LaidActor &a = s.actors[index];
                const unsigned field = FieldIndex(slot);
                const bool null = (field == 2 && a.nullModel) || (field == 3 && a.nullList);
                const size_t n = null ? 0 : std::strlen(kTexts[a.texts[field]]);
                if (n > 15) paths.Hit(3);
                if (n == 0) paths.Hit(4);
                if (decoyString) paths.Hit(6);
                paths.Hit(7);
            } else {
                paths.Hit(3), paths.Hit(4), paths.Hit(6);
                if (slot == 10 ? lastAnswer > 1 : (lastAnswer & 0xff) > 1) paths.Hit(7);
            }
            paths.Hit(5);
        }
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
    }
    paths.Check(ctx, what);
}

} // namespace

DIFF_TEST(CinematicScene_GetSGObjectName, 0xa1d3e0) { RunGetter(ctx, 8, "get scene-graph object name"); }
DIFF_TEST(CinematicScene_GetActorName, 0xa1d3c0) { RunGetter(ctx, 9, "get actor name"); }
DIFF_TEST(CinematicScene_GetRenderGroups, 0xa1d3a0) { RunGetter(ctx, 10, "get render groups"); }
DIFF_TEST(CinematicScene_IsRequired, 0xa1d570) { RunGetter(ctx, 11, "is required"); }
DIFF_TEST(CinematicScene_IsAutoCreate, 0xa1d530) { RunGetter(ctx, 12, "is auto create"); }
DIFF_TEST(CinematicScene_IsAutoOrigin, 0xa1d550) { RunGetter(ctx, 13, "is auto origin"); }
DIFF_TEST(CinematicScene_GetAutoModel, 0xa1d380) { RunGetter(ctx, 14, "get auto model"); }
DIFF_TEST(CinematicScene_GetAutoAnimList, 0xa1d360) { RunGetter(ctx, 15, "get auto anim list"); }
DIFF_TEST(CinematicScene_Count, 0xa1d5b0) { RunGetter(ctx, 16, "count"); }
