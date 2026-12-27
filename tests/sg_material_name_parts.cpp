// Differential test of nTSSG::cMaterialNameParts (lane 261115a, scenegraph LT3b2; src/sg/cMaterialNameParts.h).
//
//   SG_MaterialNameParts  one parts object's life on each side: a 0x80-byte block filled alike, built by 0x3ac2a0 (from a
//       noting string) or 0x3ac300 (from a C string, null now and then), then random calls: Parse 0x3ac540 (names of 1-6
//       pieces from a pool with long pieces, "lod90" in both cases, doubled, leading and trailing '_', null), Clear
//       0x3ac360, StripLods 0x3ac3c0, Join 0x3ac3e0 (into a block filled alike with 8 guard bytes after the 0x20 the
//       string takes), Part 0x3ac4c0 (indices past 3 and top-bit ones: only the offset is noted), IsValid 0x3ac4d0,
//       SetPart 0x3ac840 (indices 0-5 and top-bit ones; texts null, empty, short, long) and AppendSuffix 0x3ac900 (a
//       noting suffix, empty or not; the parts made invalid now and then so its body runs). After construction the
//       parts are put on the noting vtable (tests/sg_noting_string.h), so StripLod's Find / Erase calls and any other
//       slot call on a part show in order; the game's vtable is put back before they are destroyed. After each call:
//       the result, each part's vtable kind, text, size, capacity and refcount word, and the live blocks and bytes
//       (each call's allocations and frees balance alike). The game's operator new / delete / free go to ours on both
//       sides, so the counter sees the image's string code too.
//
// Not testable: the constructors' unwind (Parse throwing needs a failing allocation), 0x3ac2a0 with a null name (the
// name's slot 5 is called first, a fault on both sides) and Join into one of the parts (the part's buffer is built over
// and leaked on both sides: not a state a caller makes).
#include "sgfx.h"
#include "vt_pairs.h"
#include "sg_noting_string.h"

#include "code_patch.h"

#include "rz/cRZString.h"
#include "sg/cMaterialNameParts.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace {

using nTSSG::cMaterialNameParts;
using notingstr::gGameString;
using notingstr::gNotingString;
using notingstr::NotingString;
using P = cMaterialNameParts;

enum Path : unsigned {
    kCtorString,
    kCtorText,
    kCtorTextNull,
    kParseNull,
    kParseInvalid,
    kParseValid,
    kParseTwoPieces,
    kParseQualified,
    kParseOverflow,
    kParseLeading,
    kClear,
    kStripNone,
    kStripBase,
    kStripQualifier,
    kJoinInvalid,
    kJoinPlain,
    kJoinQualified,
    kJoinAllFour,
    kPartInRange,
    kPartOutOfRange,
    kValidTrue,
    kValidFalse,
    kSetRefused,
    kSetBaseSet,
    kSetBaseKept,
    kSetBaseEmpty,
    kSetQualifierSet,
    kSetQualifierCleared,
    kSuffixValid,
    kSuffixBaseFails,
    kSuffixNoQualifier,
    kSuffixQualifier,
    kPathCount
};
const char *const kPathNames[kPathCount] = {
    "construct from a string", "construct from text", "construct from null", "parse null", "parse invalid",
    "parse valid", "parse two pieces", "parse qualified", "parse more than four pieces", "parse leading '_'", "clear",
    "strip nothing", "strip the base", "strip the qualifier", "join invalid", "join plain", "join qualified",
    "join all four", "part 0-3", "part past 3", "valid", "not valid", "set refused", "set base", "set base kept",
    "set base empty", "set qualifier", "set qualifier cleared", "suffix on a valid name", "suffix base fails",
    "suffix without qualifier", "suffix with qualifier"};
unsigned gPaths[kPathCount];
bool gCounting;
void Hit(Path p)
{
    if (gCounting) ++gPaths[p];
}

// ---- the game's allocator to ours ----
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void __cdecl GameFree(void *p) { ::operator delete(p); }
struct Stands {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
};

// ---- names and texts ----
const char *const kPieces[] = {"",     "a",     "base",  "LOD90",    "wall_lod90x", "tile",
                               "swx03", "x",     "Lod90", "AVeryLongMaterialPieceName"};
std::string MakeName(std::mt19937 &rng)
{
    std::string name;
    const unsigned pieces = 1 + rng() % 6;
    for (unsigned i = 0; i < pieces; ++i) {
        if (i != 0) name += rng() % 10 == 0 ? "__" : "_";
        name += kPieces[rng() % std::size(kPieces)];
    }
    if (rng() % 8 == 0) name.insert(0, "_");
    if (rng() % 8 == 0) name += "_";
    return name;
}
const char *const kTexts[] = {nullptr, "", "x", "lod90", "a_b", "SomeLongMaterialTextOver15"};
const char *const kSuffixes[] = {"", "_swx03", "SWX06", "_SuffixLongerThanFifteen"};
const uint32_t kIndices[] = {0, 1, 2, 3, 4, 5, 0x7fffffffu, 0x80000000u, 0xffffffffu};

size_t Size(const cRZString &s) { return s.mString.size(); }

// ---- the dump ----
uint32_t VTableKind(const void *vtable)
{
    if (vtable == gNotingString) return 1;
    if (vtable == gGameString) return 2;
    if (vtpair::IsTable(vtable, cRZString::kVTable)) return 3;
    return 0xdead0000u;
}
void NoteString(const char *label, const cRZString &s)
{
    drawfx::Call c;
    c.note = label;
    c.words = {VTableKind(s.mVTable), uint32_t(s.mString.size()), uint32_t(s.mString.capacity()),
               uint32_t(s.mRefCount)};
    c.text = s.mString;
    drawfx::gLog.push_back(std::move(c));
}
void NoteParts(const P *p, difftest::AllocationCounter &counter)
{
    for (uint32_t i = 0; i < P::kPartCount; ++i) NoteString("part", p->mParts[i]);
    drawfx::Note("heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}
void SetVTables(P *p, void *const *vtable)
{
    for (cRZString &part : p->mParts) part.mVTable = const_cast<void **>(vtable);
}

struct Run {
    difftest::Context &ctx;
    bool original;
    P *p;

    void Parse(std::mt19937 &rng)
    {
        const bool null = rng() % 12 == 0;
        const std::string name = MakeName(rng);
        const char *const text = null ? nullptr : name.c_str();
        sgfx::NoteText("parse", text);
        const bool r = original ? ctx.Original<bool(__thiscall *)(P *, const char *)>(0x3ac540)(p, text)
                                : p->Parse(text);
        drawfx::Note("parsed", uint32_t(r));
        if (null) {
            Hit(kParseNull);
        } else if (!r) {
            Hit(kParseInvalid);
        } else {
            Hit(kParseValid);
            if (Size(p->mParts[1]) == 0 && Size(p->mParts[3]) == 0) Hit(kParseTwoPieces);
            else Hit(kParseQualified);
            unsigned separators = 0;
            for (char ch : name) separators += ch == '_';
            if (separators >= 4) Hit(kParseOverflow);
        }
        // A leading '_' gives an empty first piece: the whole rest becomes part 0 (never valid).
        if (!null && name[0] == '_') Hit(kParseLeading);
    }
    void Clear()
    {
        Hit(kClear);
        if (original) ctx.Original<void(__thiscall *)(P *)>(0x3ac360)(p);
        else p->Clear();
    }
    void StripLods()
    {
        const std::string base = p->mParts[0].mString, qualifier = p->mParts[1].mString;
        const int32_t r = original ? ctx.Original<int32_t(__thiscall *)(P *)>(0x3ac3c0)(p) : p->StripLods();
        drawfx::Note("stripped", uint32_t(r));
        if (p->mParts[0].mString != base) Hit(kStripBase);
        if (p->mParts[1].mString != qualifier) Hit(kStripQualifier);
        if (p->mParts[0].mString == base && p->mParts[1].mString == qualifier) Hit(kStripNone);
    }
    void Join(std::mt19937 &rng)
    {
        constexpr uint32_t kBlock = 0x28; // the string's 0x20 and guard bytes
        auto *const block = static_cast<uint8_t *>(::operator new(kBlock));
        for (uint32_t i = 0; i < kBlock; ++i) block[i] = uint8_t(rng());
        uint8_t guard[kBlock - 0x20];
        std::memcpy(guard, block + 0x20, sizeof guard);
        auto *const out = reinterpret_cast<cRZString *>(block);
        const bool valid = Size(p->mParts[0]) != 0 && Size(p->mParts[2]) != 0;
        cRZString *const r = original ? ctx.Original<cRZString *(__thiscall *)(P *, cRZString *)>(0x3ac3e0)(p, out)
                                      : p->Join(out);
        drawfx::Note("joined", uint32_t(r == out));
        NoteString("join", *out);
        drawfx::Note("guard", uint32_t(std::memcmp(guard, block + 0x20, sizeof guard) == 0));
        if (!valid) Hit(kJoinInvalid);
        else if (Size(p->mParts[1]) == 0 && Size(p->mParts[3]) == 0) Hit(kJoinPlain);
        else if (Size(p->mParts[1]) != 0 && Size(p->mParts[3]) != 0) Hit(kJoinAllFour);
        else Hit(kJoinQualified);
        out->Destruct();
        ::operator delete(block);
    }
    void Part(std::mt19937 &rng)
    {
        const uint32_t index = kIndices[rng() % std::size(kIndices)];
        cRZString *const r = original ? ctx.Original<cRZString *(__thiscall *)(P *, uint32_t)>(0x3ac4c0)(p, index)
                                      : p->Part(index);
        drawfx::Note("part at", uint32_t(reinterpret_cast<uintptr_t>(r) - reinterpret_cast<uintptr_t>(p)));
        Hit(index <= 3 ? kPartInRange : kPartOutOfRange);
    }
    void IsValid()
    {
        const bool r = original ? ctx.Original<bool(__thiscall *)(const P *)>(0x3ac4d0)(p) : p->IsValid();
        drawfx::Note("valid", uint32_t(r));
        Hit(r ? kValidTrue : kValidFalse);
    }
    void SetPart(std::mt19937 &rng)
    {
        const uint32_t index = rng() % 3 == 0 ? kIndices[rng() % std::size(kIndices)] : rng() % 4;
        const char *const text = kTexts[rng() % std::size(kTexts)];
        drawfx::Note("set index", index);
        sgfx::NoteText("set text", text);
        const bool r = original ? ctx.Original<bool(__thiscall *)(P *, uint32_t, const char *)>(0x3ac840)(p, index, text)
                                : p->SetPart(index, text);
        drawfx::Note("set", uint32_t(r));
        const bool given = text != nullptr && text[0] != 0;
        if (index > 3) Hit(kSetRefused);
        else if (index == 0 || index == 2) Hit(given ? kSetBaseSet : r ? kSetBaseKept : kSetBaseEmpty);
        else Hit(text != nullptr ? kSetQualifierSet : kSetQualifierCleared);
    }
    void AppendSuffix(std::mt19937 &rng)
    {
        // Now and then the name made invalid first, the base or the qualifier set or not, so the body runs.
        if (rng() % 2 == 0) {
            Clear();
            if (rng() % 3 != 0) p->mParts[0].mString = kTexts[2 + rng() % 4];
            if (rng() % 2 == 0) p->mParts[1].mString = kTexts[2 + rng() % 4];
            if (rng() % 4 == 0) p->mParts[3].mString = kTexts[2 + rng() % 4];
            NoteParts(p, *counter);
        }
        NotingString suffix(kSuffixes[rng() % std::size(kSuffixes)]);
        const bool valid = Size(p->mParts[0]) != 0 && Size(p->mParts[2]) != 0;
        const bool baseFails = Size(p->mParts[0]) == 0 && Size(suffix.s) == 0;
        const bool qualifier = Size(p->mParts[1]) != 0;
        const bool r = original
                           ? ctx.Original<bool(__thiscall *)(P *, const cIGZString *)>(0x3ac900)(p, suffix.I())
                           : p->AppendSuffix(suffix.I());
        drawfx::Note("suffixed", uint32_t(r));
        Hit(valid ? kSuffixValid : baseFails ? kSuffixBaseFails : qualifier ? kSuffixQualifier : kSuffixNoQualifier);
    }
    difftest::AllocationCounter *counter;

    void Step(std::mt19937 &rng)
    {
        switch (rng() % 12) {
        case 0:
        case 1: Parse(rng); break;
        case 2: Clear(); break;
        case 3:
        case 4: StripLods(); break;
        case 5: Join(rng); break;
        case 6: Part(rng); break;
        case 7: IsValid(); break;
        case 8:
        case 9: SetPart(rng); break;
        default: AppendSuffix(rng); break;
        }
    }
};

void RunLife(difftest::Context &ctx, bool original, std::mt19937 &rng)
{
    gCounting = original;
    difftest::AllocationCounter counter;
    auto *const block = static_cast<uint8_t *>(::operator new(sizeof(P)));
    for (uint32_t i = 0; i < sizeof(P); ++i) block[i] = uint8_t(rng());
    P *const p = reinterpret_cast<P *>(block);
    P *made;
    const unsigned how = rng() % 3;
    if (how == 0) {
        NotingString name(MakeName(rng).c_str());
        made = original ? ctx.Original<P *(__thiscall *)(P *, const cIGZString *)>(0x3ac2a0)(p, name.I())
                        : p->Construct(name.I());
        Hit(kCtorString);
    } else {
        const bool null = rng() % 6 == 0;
        const std::string name = MakeName(rng);
        const char *const text = null ? nullptr : name.c_str();
        sgfx::NoteText("construct", text);
        made = original ? ctx.Original<P *(__thiscall *)(P *, const char *)>(0x3ac300)(p, text) : p->Construct(text);
        Hit(null ? kCtorTextNull : kCtorText);
    }
    drawfx::Note("constructed", uint32_t(made == p));
    NoteParts(p, counter);
    SetVTables(p, gNotingString);
    Run run{ctx, original, p, &counter};
    const unsigned steps = 4 + rng() % 30;
    for (unsigned i = 0; i < steps; ++i) {
        sgfx::MarkStep(ctx, "step");
        run.Step(rng);
        NoteParts(p, counter);
    }
    SetVTables(p, gGameString);
    p->Destruct();
    ::operator delete(block);
    counter.Stop();
    drawfx::Note("end heap", {uint32_t(counter.Blocks()), uint32_t(counter.Bytes())});
}

} // namespace

// Verifies: the constructors 0x3ac2a0 / 0x3ac300, Clear 0x3ac360, StripLods 0x3ac3c0, Join 0x3ac3e0, Part 0x3ac4c0,
// IsValid 0x3ac4d0, Parse 0x3ac540, SetPart 0x3ac840, AppendSuffix 0x3ac900.
DIFF_TEST(SG_MaterialNameParts, 0x3ac540)
{
    Stands stands;
    notingstr::SetUpStrings(ctx);
    std::memset(gPaths, 0, sizeof gPaths);
    sgfx::CheckSides(
        ctx, "material name parts", 4000, [&](uint32_t, drawfx::Cells &) {},
        [&](bool original, std::mt19937 &rng) {
            RunLife(ctx, original, rng);
            ++ctx.cases;
        });
    gCounting = false;
    for (unsigned p = 0; p < kPathCount; ++p)
        if (gPaths[p] < 40) ctx.Fail("path '%s' reached only %u times", kPathNames[p], gPaths[p]);
}
