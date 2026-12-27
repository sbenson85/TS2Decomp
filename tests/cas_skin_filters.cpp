// Differential tests for the Create-a-Sim skin filters (src/cas/cTSSkinFilters.h, lane 261221at) and for two leaves of the
// body-part system (src/cas/cTSCASBodyPartSystemLeaves.cpp: ClassifySubset 0xb5fdc0, GetOrCreatePartMaterial 0xcef0d0).
//
// Each side builds its own filter (the image's constructor; ours through the constructor hooks' adapters), and the same calls
// are made on both: on the original side the image's functions, on ours the member, its hook adapter, or the slot of our
// vtable that must hold it. After every call the whole objects are compared (their tables as pairs, the name's text by
// contents), with every call the filter made on the outfit or the entry (in order, with its arguments), the result (al for
// the bool ones) and the heap blocks made less freed. The entries are the real entry classes with recording getters.
#include "cas_tree_view.h"
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "cas_logged_allocator.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace skinfilters {

using namespace nTSCASCore;
using castest::BlocksOf;
using castest::LoggedAllocator;
using Key = cGZPersistResourceKey;
using A = cTSSkinFilterAdapters;
using Common = cTSCommonSkinFilterBase;

constexpr uint32_t kFace = 0x54;                       // the filter interface's subobject
constexpr uint32_t kTextAt = 0x38, kTextEnd = 0x50;    // mName's std::string

template <class T, uint32_t kOffset, auto... kArgs> const void *TableOf()
{
    static T probe{kArgs...};
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + kOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSCommonSkinFilterBase", Common::kVTable, &TableOf<Common, 0>},
    {"cTSSkinBaseFilter", cTSSkinBaseFilter::kVTable, &TableOf<cTSSkinBaseFilter, 0>},
    {"cTSSkinBaseFilter+84", cTSSkinBaseFilter::kFilterVTable, &TableOf<cTSSkinBaseFilter, kFace>},
    {"cTSOverlayFilter", cTSOverlayFilter::kVTable, &TableOf<cTSOverlayFilter, 0>},
    {"cTSOverlayFilter+84", cTSOverlayFilter::kFilterVTable, &TableOf<cTSOverlayFilter, kFace>},
    {"cTSSkinFilter", cTSSkinFilter::kVTable, &TableOf<cTSSkinFilter, 0, 0u>},
    {"cTSSkinFilter+84", cTSSkinFilter::kFilterVTable, &TableOf<cTSSkinFilter, kFace, 0u>},
    {"cTSOutfitMatchSkinFilter", cTSOutfitMatchSkinFilter::kVTable, &TableOf<cTSOutfitMatchSkinFilter, 0, nullptr, 0u, 0u>},
    {"cTSOutfitMatchSkinFilter+84", cTSOutfitMatchSkinFilter::kFilterVTable,
     &TableOf<cTSOutfitMatchSkinFilter, kFace, nullptr, 0u, 0u>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- what the filters call ----------------------------------------------------------------------------------------------

std::vector<uint32_t> gLog;
void Log(uint32_t what, uint32_t argument = 0)
{
    gLog.push_back(what);
    gLog.push_back(argument);
}

// The outfit: slots 22, 23, 24, 28 and 29 answer; a call of any other shows in the log.
struct Outfit {
    void **vt;
    uint32_t species, ages, genders;
    Key skinTone, hairTone;
} gOutfit;
void *gOutfitVt[40];
template <unsigned kSlot> uint32_t __fastcall OutfitSlot(Outfit *self, void *)
{
    Log(0x0f0000 + kSlot);
    switch (kSlot) {
    case 22: return self->ages;
    case 23: return self->genders;
    case 24: return self->species;
    default: return 0;
    }
}
template <unsigned kSlot, Key Outfit::*kTone> const Key *__fastcall OutfitTone(Outfit *self, void *)
{
    Log(0x0f0000 + kSlot);
    return &(self->*kTone);
}
template <unsigned... kSlots> void FillOutfitTable(std::integer_sequence<unsigned, kSlots...>)
{
    ((gOutfitVt[kSlots] = reinterpret_cast<void *>(&OutfitSlot<kSlots>)), ...);
    gOutfitVt[28] = reinterpret_cast<void *>(&OutfitTone<28, &Outfit::skinTone>);
    gOutfitVt[29] = reinterpret_cast<void *>(&OutfitTone<29, &Outfit::hairTone>);
}
ifaces::cITSSimOutfitData *OutfitFace(bool present)
{
    FillOutfitTable(std::make_integer_sequence<unsigned, 40>{});
    gOutfit.vt = gOutfitVt;
    return present ? reinterpret_cast<ifaces::cITSSimOutfitData *>(&gOutfit) : nullptr;
}

// What an entry answers.
struct Answers {
    uint32_t species = 0, age = 0, gender = 0, parts = 0, flags = 0, type = 0;
    uint16_t category = 0;
    Key family{}, skinTone{}, hairTone{};
    std::string name;
    bool refuse = false; // QueryInterface finds nothing
} gAnswers;

// A real entry class whose getters log their call and answer from gAnswers.
template <class Base> class Entry : public Base {
public:
    uint32_t GetSpecies() override { return Log(21), gAnswers.species; }
    uint32_t GetAge() override { return Log(19), gAnswers.age; }
    uint32_t GetGender() override { return Log(20), gAnswers.gender; }
    uint32_t GetParts() override { return Log(22), gAnswers.parts; }
    uint32_t GetFlags() override { return Log(25), gAnswers.flags; }
    uint32_t GetSkinType() override { return Log(12), gAnswers.type; }
    const Key *GetFamily() override { return Log(17), &gAnswers.family; }
    const char *GetName() override { return Log(13), gAnswers.name.c_str(); }
    cITSSkinEntryBase *GetSkinEntryBase() override { return Log(103), Base::GetSkinEntryBase(); }
    const Key *GetSkinTone() override { return Log(105), &gAnswers.skinTone; }
    const Key *GetHairTone() override { return Log(106), &gAnswers.hairTone; }
    uint16_t GetCategory() override { return Log(107), gAnswers.category; }
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Log(100, iid);
        return !gAnswers.refuse && Base::QueryInterface(iid, out);
    }
    uint32_t AddRef() override { return Log(101), Base::AddRef(); }
    uint32_t Release() override { return Log(102), Base::Release(); }
};

// ---- the two sides ------------------------------------------------------------------------------------------------------

enum Kind { kCommon, kSkinBase, kOverlay, kSkin, kOutfitMatch, kKinds };
constexpr const char *kNames[kKinds] = {"cTSCommonSkinFilterBase", "cTSSkinBaseFilter", "cTSOverlayFilter", "cTSSkinFilter",
                                        "cTSOutfitMatchSkinFilter"};
constexpr uint32_t kSizes[kKinds] = {0x54, 0x58, 0x78, 0x7c, 0x80};
constexpr uint32_t kGameTables[kKinds] = {0xe884e8, 0xdde904, 0xdde940, 0xe8850c, 0xe88548};
constexpr uint32_t kGameFaces[kKinds] = {0, 0xdde928, 0xdde964, 0xe88530, 0xe8856c};
bool HasFace(int kind) { return kind != kCommon; }
bool OnSkins(int kind) { return kind == kSkin || kind == kOutfitMatch; }

// The original's object and ours, each an operator new block so that a deleting destructor can free it.
struct Pair {
    uint8_t *a, *b;
};

struct Args {
    uint32_t parts = 0, category = 0;
    bool outfit = false;
};

Pair Build(difftest::Context &ctx, int kind, const Args &args, uint8_t fill = 0xcd)
{
    const Pair p{static_cast<uint8_t *>(::operator new(kSizes[kind])), static_cast<uint8_t *>(::operator new(kSizes[kind]))};
    std::memset(p.a, fill, kSizes[kind]);
    std::memset(p.b, fill, kSizes[kind]);
    ifaces::cITSSimOutfitData *const outfit = OutfitFace(args.outfit);
    using Plain = void *(__thiscall *)(void *);
    void *ra = nullptr, *rb = nullptr;
    gLog.clear();
    switch (kind) {
    case kCommon: ra = ctx.Original<Plain>(0xb64d00)(p.a); break;
    case kSkinBase: ra = ctx.Original<Plain>(0x5f94cd)(p.a); break;
    case kOverlay: ra = ctx.Original<Plain>(0x5f9494)(p.a); break;
    case kSkin: ra = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xb64e00)(p.a, args.parts); break;
    default:
        ra = ctx.Original<void *(__thiscall *)(void *, void *, uint32_t, uint32_t)>(0xb64d90)(p.a, outfit, args.parts,
                                                                                              args.category);
    }
    const std::vector<uint32_t> logA = gLog;
    gLog.clear();
    switch (kind) {
    case kCommon: rb = A::ConstructCommon(p.b, nullptr); break;
    case kSkinBase: rb = A::ConstructSkinBase(p.b, nullptr); break;
    case kOverlay: rb = A::ConstructOverlay(p.b, nullptr); break;
    case kSkin: rb = A::ConstructSkin(p.b, nullptr, args.parts); break;
    default: rb = A::ConstructOutfitMatch(p.b, nullptr, outfit, args.parts, args.category);
    }
    if (ra != p.a || rb != p.b) ctx.Fail("%s: the constructor's result is not this", kNames[kind]);
    if (logA != gLog) ctx.Fail("%s: the constructor's calls on the outfit differ", kNames[kind]);
    return p;
}

const std::string &NameOf(const uint8_t *filter) { return reinterpret_cast<const Common *>(filter)->mName.mString; }

// The whole objects: words (tables as pairs), the name's string by its text and capacity.
void CompareObjects(difftest::Context &ctx, const char *what, int kind, const Pair &p)
{
    for (uint32_t at = 0; at < kSizes[kind]; at += 4) {
        if (at >= kTextAt && at < kTextEnd) continue;
        const uint32_t a = shape::Word(p.a, at), b = shape::Word(p.b, at);
        if (!vtpair::Same(a, b)) return ctx.Fail("%s %s: +0x%x original %x, ours %x", kNames[kind], what, at, a, b);
    }
    if (NameOf(p.a) != NameOf(p.b) || NameOf(p.a).capacity() != NameOf(p.b).capacity())
        ctx.Fail("%s %s: names \"%s\" and \"%s\"", kNames[kind], what, NameOf(p.a).c_str(), NameOf(p.b).c_str());
}

void CompareLogs(difftest::Context &ctx, const char *what, int kind, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    if (a == b) return;
    size_t k = 0;
    while (k < a.size() && k < b.size() && a[k] == b[k]) ++k;
    ctx.Fail("%s %s: calls differ at word %zu (%zu and %zu words): %x, ours %x", kNames[kind], what, k, a.size(), b.size(),
             k < a.size() ? a[k] : 0u, k < b.size() ? b[k] : 0u);
}

void Destroy(difftest::Context &ctx, const Pair &p)
{
    ctx.Original<void(__thiscall *)(void *)>(0x5f965e)(p.a);
    A::DestructCommon(reinterpret_cast<Common *>(p.b), nullptr);
    ::operator delete(p.a);
    ::operator delete(p.b);
}

// The code in a slot of the object's table at `face`, and a call of it.
void *SlotCode(const uint8_t *object, uint32_t face, unsigned slot)
{
    void *const *table;
    std::memcpy(&table, object + face, sizeof(table));
    return table[slot];
}
template <class Fn, class... Ts> auto CallSlot(uint8_t *object, uint32_t face, unsigned slot, Ts... args)
{
    return reinterpret_cast<Fn>(SlotCode(object, face, slot))(object + face, args...);
}

// ---- values ---------------------------------------------------------------------------------------------------------------

uint32_t Mask(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 0xffffffffu;
    case 2: return 0x80000000u >> (rng() % 32);
    default: return rng() & rng();
    }
}
constexpr Key kKey{0x11111111, 0x22222222, 0x33333333, 0x44444444};
// `key` with one bit of one word changed.
Key OneBitOff(std::mt19937 &rng, Key key)
{
    uint32_t *const words[] = {&key.type, &key.group, &key.instance, &key.resource};
    *words[rng() % 4] ^= 1u << (rng() % 32);
    return key;
}
// Zero, kKey, or either with one bit changed.
Key SomeKey(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return Key{};
    case 1: return OneBitOff(rng, Key{});
    case 2: return OneBitOff(rng, kKey);
    default: return kKey;
    }
}
const char *SomeName(std::mt19937 &rng)
{
    static const char *const kTexts[] = {"", "face", "FACE", "Face_", "afbody_long_enough_to_need_the_heap",
                                         "AFBODY_long_enough_to_need_the_HEAP", "x"};
    return kTexts[rng() % std::size(kTexts)];
}

// Every setter, on both sides.
struct Setter {
    const char *name;
    uint32_t rva;
    int kind; // the class that has it (kCommon: all of them)
    enum Value { kWord, kKeyValue, kText } value;
    void (*ours)(void *self, const void *argument);
};
template <class T, auto kMember> void SetWord(void *self, const void *argument)
{
    (static_cast<T *>(self)->*kMember)(*static_cast<const uint32_t *>(argument));
}
template <class T, auto kMember> void SetKey(void *self, const void *argument)
{
    (static_cast<T *>(self)->*kMember)(*static_cast<const Key *>(argument));
}
void SetText(void *self, const void *argument) { static_cast<Common *>(self)->SetName(static_cast<const char *>(argument)); }
const Setter kSetName = {"SetName", 0xb65690, kCommon, Setter::kText, &SetText};
const Setter kSetters[] = {
    kSetName,
    {"SetSpecies", 0xb65750, kCommon, Setter::kWord, &SetWord<Common, &Common::SetSpecies>},
    {"SetAges", 0xb654f0, kCommon, Setter::kWord, &SetWord<Common, &Common::SetAges>},
    {"SetGenders", 0xb655f0, kCommon, Setter::kWord, &SetWord<Common, &Common::SetGenders>},
    {"SetParts", 0xb656d0, kCommon, Setter::kWord, &SetWord<Common, &Common::SetParts>},
    {"SetRequiredFlags", 0xb65670, kCommon, Setter::kWord, &SetWord<Common, &Common::SetRequiredFlags>},
    {"SetExcludedFlags", 0xb65530, kCommon, Setter::kWord, &SetWord<Common, &Common::SetExcludedFlags>},
    {"SetFamily", 0xb65550, kCommon, Setter::kKeyValue, &SetKey<Common, &Common::SetFamily>},
    {"SetCategory", 0xb65510, kSkin, Setter::kWord, &SetWord<cTSSkinFilter, &cTSSkinFilter::SetCategory>},
    {"SetSkinTone", 0xb65700, kSkin, Setter::kKeyValue, &SetKey<cTSSkinFilter, &cTSSkinFilter::SetSkinTone>},
    {"SetHairTone", 0xb65620, kSkin, Setter::kKeyValue, &SetKey<cTSSkinFilter, &cTSSkinFilter::SetHairTone>},
    {"overlay SetSkinTone", 0xb656f0, kOverlay, Setter::kKeyValue, &SetKey<cTSOverlayFilter, &cTSOverlayFilter::SetSkinTone>},
    {"overlay SetHairTone", 0xb65610, kOverlay, Setter::kKeyValue, &SetKey<cTSOverlayFilter, &cTSOverlayFilter::SetHairTone>},
};
bool Applies(const Setter &s, int kind) { return s.kind == kCommon || s.kind == kind || (s.kind == kSkin && OnSkins(kind)); }

void Set(difftest::Context &ctx, const Setter &s, const Pair &p, uint32_t word, const Key &key, const char *text)
{
    if (s.value == Setter::kWord) {
        ctx.Original<void(__thiscall *)(void *, uint32_t)>(s.rva)(p.a, word);
        s.ours(p.b, &word);
    } else {
        const void *const argument = s.value == Setter::kText ? static_cast<const void *>(text) : &key;
        ctx.Original<void(__thiscall *)(void *, const void *)>(s.rva)(p.a, argument);
        s.ours(p.b, argument);
    }
}
const Setter &SomeSetter(std::mt19937 &rng, int kind)
{
    for (;;) {
        const Setter &s = kSetters[rng() % std::size(kSetters)];
        if (Applies(s, kind)) return s;
    }
}

} // namespace skinfilters

// The five constructors over two fills, the outfit present and absent, its tones zero and not.
DIFF_TEST(SkinFilter_Construct, 0xb64d00)
{
    using namespace skinfilters;
    // Also 0x5f94cd, 0x5f9494, 0xb64e00 and 0xb64d90.
    std::mt19937 rng(0xb64d00);
    for (int i = 0; i < 500; ++i) {
        const int kind = i % kKinds;
        gOutfit = {nullptr, Mask(rng), Mask(rng), Mask(rng), SomeKey(rng), SomeKey(rng)};
        const Args args{Mask(rng), Mask(rng), rng() % 4 != 0};
        const Pair p = Build(ctx, kind, args, rng() % 2 ? 0xcd : 0x32);
        ++ctx.cases;
        CompareObjects(ctx, "constructed", kind, p);
        if (!vtpair::IsTableOf(shape::Word(p.a, 0), vtpair::Side::Original, kGameTables[kind]) ||
            !vtpair::IsTableOf(shape::Word(p.b, 0), vtpair::Side::Ours, kGameTables[kind]))
            ctx.Fail("%s: not its table at +0", kNames[kind]);
        if (HasFace(kind) && (!vtpair::IsTableOf(shape::Word(p.a, kFace), vtpair::Side::Original, kGameFaces[kind]) ||
                              !vtpair::IsTableOf(shape::Word(p.b, kFace), vtpair::Side::Ours, kGameFaces[kind])))
            ctx.Fail("%s: not its table at +0x54", kNames[kind]);
        Destroy(ctx, p);
    }
}

// The destructor and the five deleting destructors (flags 0 to 3), ours through our vtable's slot 3 and the hook adapters;
// the name's text inline and on the heap. The deletes (block, size, order), the result, and the table left at +0.
DIFF_TEST(SkinFilter_Destruct, 0x5f965e)
{
    using namespace skinfilters;
    // Also 0xb64e90, 0x5f97eb, 0x5f97cc, 0xb64ee0 and 0xb64eb0.
    constexpr uint32_t kDeleting[kKinds] = {0xb64e90, 0x5f97eb, 0x5f97cc, 0xb64ee0, 0xb64eb0};
    using Delete = void *(__thiscall *)(void *, uint32_t);
    using DeleteAdapter = void *(__fastcall *)(void *, void *, uint32_t);
    const DeleteAdapter adapters[kKinds] = {
        reinterpret_cast<DeleteAdapter>(&A::DeleteCommon), reinterpret_cast<DeleteAdapter>(&A::DeleteSkinBase),
        reinterpret_cast<DeleteAdapter>(&A::DeleteOverlay), reinterpret_cast<DeleteAdapter>(&A::DeleteSkin),
        nullptr}; // (0xb64eb0 is not hooked)
    enum Route { kSlot, kAdapter, kDestructor, kRoutes };
    shape::DeleteRecorder deletes;
    for (int i = 0; i < kKinds * 4 * kRoutes * 2; ++i) {
        const int kind = i % kKinds, route = i / (kKinds * 4) % kRoutes;
        if (route == kAdapter && adapters[kind] == nullptr) continue;
        const uint32_t flags = i / kKinds % 4;
        const bool longName = i / (kKinds * 4 * kRoutes) != 0;
        const Pair p = Build(ctx, kind, {});
        Set(ctx, kSetName, p, 0, {}, longName ? "a name that is long enough for the heap" : "short");
        const bool freed = route != kDestructor && (flags & 1) != 0;
        for (int side = 0; side < 2; ++side) {
            uint8_t *const object = side ? p.b : p.a;
            const char *const who = side ? "ours" : "original";
            const void *const text = NameOf(object).data();
            const void *result = object;
            deletes.Begin();
            if (route == kDestructor) {
                if (side) A::DestructCommon(reinterpret_cast<Common *>(object), nullptr);
                else ctx.Original<void(__thiscall *)(void *)>(0x5f965e)(object);
            } else if (side == 0) {
                result = ctx.Original<Delete>(kDeleting[kind])(object, flags);
            } else if (route == kSlot) {
                result = CallSlot<Delete>(object, 0, 3, flags);
            } else {
                result = adapters[kind](object, nullptr, flags);
            }
            deletes.End();
            ++ctx.cases;
            int next = 0;
            if (longName && (deletes.Count() == 0 || deletes.At(next++).block != text))
                ctx.Fail("%s: %s kept the name's text", kNames[kind], who);
            if (freed && !deletes.Is(next++, object, kSizes[kind]))
                ctx.Fail("%s: %s did not free 0x%x bytes", kNames[kind], who, kSizes[kind]);
            if (deletes.Count() != next) ctx.Fail("%s: %s made %d deletes, not %d", kNames[kind], who, deletes.Count(), next);
            if (result != object) ctx.Fail("%s: %s result is not this", kNames[kind], who);
            if (!vtpair::IsTableOf(shape::Word(object, 0), side ? vtpair::Side::Ours : vtpair::Side::Original, cRZUnknown::kVTable))
                ctx.Fail("%s: %s does not leave cRZUnknown's table", kNames[kind], who);
            deletes.Release();
        }
        if (!freed) {
            ::operator delete(p.a);
            ::operator delete(p.b);
        }
    }
}

// The setters, SetCriteria, Reset and MatchOutfit in random runs on one pair of filters each.
DIFF_TEST(SkinFilter_Setters, 0xb65430)
{
    using namespace skinfilters;
    // Also every row of kSetters, 0xb65570, 0xb655b0, 0xb652c0, 0xb65320 and 0xb65350.
    std::mt19937 rng(0xb65430);
    constexpr uint32_t kReset[kKinds] = {0xb652c0, 0xb652c0, 0xb65320, 0xb65350, 0xb65350};
    int drawn[4] = {};
    for (int run = 0; run < 2000; ++run) {
        const int kind = run % kKinds;
        gOutfit = {nullptr, Mask(rng), Mask(rng), Mask(rng), SomeKey(rng), SomeKey(rng)};
        const Pair p = Build(ctx, kind, {Mask(rng), Mask(rng), true});
        for (int step = 0; step < 14; ++step) {
            const unsigned op = rng() % 10;
            const bool slot = rng() % 2;
            ++ctx.cases;
            if (op < 6) {
                const Setter &s = SomeSetter(rng, kind);
                Set(ctx, s, p, Mask(rng), SomeKey(rng), SomeName(rng));
                CompareObjects(ctx, s.name, kind, p);
                ++drawn[0];
            } else if (op == 6) {
                const uint32_t bits = Mask(rng);
                const bool on = rng() % 2;
                ctx.Original<void(__thiscall *)(void *, uint32_t, bool)>(0xb65430)(p.a, bits, on);
                reinterpret_cast<Common *>(p.b)->SetCriteria(bits, on);
                CompareObjects(ctx, "SetCriteria", kind, p);
                ++drawn[1];
            } else if (op == 7) {
                const long long a = BlocksOf([&] { ctx.Original<void(__thiscall *)(void *)>(kReset[kind])(p.a); });
                const long long b = BlocksOf([&] {
                    if (slot) CallSlot<void(__thiscall *)(void *)>(p.b, 0, 7);
                    else if (kind == kOverlay) A::OverlayReset(reinterpret_cast<cTSOverlayFilter *>(p.b), nullptr);
                    else if (OnSkins(kind)) A::SkinReset(reinterpret_cast<cTSSkinFilter *>(p.b), nullptr);
                    else A::CommonReset(reinterpret_cast<Common *>(p.b), nullptr);
                });
                CompareObjects(ctx, "Reset", kind, p);
                if (a != b) ctx.Fail("%s Reset: blocks %lld, ours %lld", kNames[kind], a, b);
                ++drawn[2];
            } else {
                gOutfit = {nullptr, Mask(rng), Mask(rng), Mask(rng), SomeKey(rng), SomeKey(rng)};
                ifaces::cITSSimOutfitData *const outfit = OutfitFace(rng() % 6 != 0);
                gLog.clear();
                ctx.Original<void(__thiscall *)(void *, void *)>(OnSkins(kind) ? 0xb655b0 : 0xb65570)(p.a, outfit);
                const std::vector<uint32_t> logA = gLog;
                gLog.clear();
                if (slot) CallSlot<void(__thiscall *)(void *, ifaces::cITSSimOutfitData *)>(p.b, 0, 6, outfit);
                else if (OnSkins(kind)) A::SkinMatchOutfit(reinterpret_cast<cTSSkinFilter *>(p.b), nullptr, outfit);
                else A::CommonMatchOutfit(reinterpret_cast<Common *>(p.b), nullptr, outfit);
                CompareLogs(ctx, "MatchOutfit", kind, logA, gLog);
                CompareObjects(ctx, "MatchOutfit", kind, p);
                ++drawn[3];
            }
            if (!ctx.failures.empty()) break;
        }
        Destroy(ctx, p);
        if (!ctx.failures.empty()) return;
    }
    for (const int count : drawn)
        if (count == 0) ctx.Fail("an operation was never drawn");
}

// The one-criterion questions, on states where the criterion's bit and value are drawn apart.
DIFF_TEST(SkinFilter_Matches, 0xb65810)
{
    using namespace skinfilters;
    // Also 0xb657c0, 0xb65770, 0xb65790, 0xb657e0, 0xb65410 and 0xb65380.
    std::mt19937 rng(0xb65810);
    int answers[7][2] = {};
    const Pair p = Build(ctx, kCommon, {});
    auto *const ours = reinterpret_cast<Common *>(p.b);
    for (int i = 0; i < 42000; ++i) {
        const int which = i % 7;
        const uint32_t value = Mask(rng), argument = Mask(rng);
        const uint32_t criteria = rng() % 4 ? ~(1u << (rng() % 8)) : rng();
        const Key key = SomeKey(rng), other = rng() % 3 ? SomeKey(rng) : key;
        const char *const name = SomeName(rng), *const asked = SomeName(rng);
        for (uint8_t *side : {p.a, p.b}) {
            auto *const filter = reinterpret_cast<Common *>(side);
            filter->mCriteria = criteria;
            filter->mParts = filter->mRequiredFlags = filter->mExcludedFlags = value;
            filter->mFamily = key;
            filter->mName.mString = name;
        }
        using OfWord = bool(__thiscall *)(void *, uint32_t);
        using OfPointer = bool(__thiscall *)(void *, const void *);
        bool a = false, b = false;
        const long long blocks = BlocksOf([&] {
            switch (which) {
            case 0: a = ctx.Original<OfWord>(0xb65810)(p.a, argument), b = ours->MatchesParts(argument); break;
            case 1: a = ctx.Original<OfWord>(0xb657c0)(p.a, argument), b = ours->HasRequiredFlags(argument); break;
            case 2: a = ctx.Original<OfWord>(0xb65770)(p.a, argument), b = ours->HasNoExcludedFlags(argument); break;
            case 3: a = ctx.Original<OfPointer>(0xb65790)(p.a, &other), b = ours->MatchesFamily(other); break;
            case 4: a = ctx.Original<OfPointer>(0xb657e0)(p.a, asked), b = ours->MatchesName(asked); break;
            case 5:
                a = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t)>(0xb65410)(p.a, value, argument);
                b = ours->MasksOverlap(value, argument);
                break;
            default:
                a = ctx.Original<bool(__thiscall *)(void *, const void *, const void *)>(0xb65380)(p.a, &key, &other);
                b = ours->KeysMatch(key, other);
            }
        });
        ++ctx.cases;
        ++answers[which][b];
        if (a != b) ctx.Fail("question %d (%x, %x, \"%s\", \"%s\"): original %d, ours %d", which, value, argument, name, asked, a, b);
        if (blocks != 0) ctx.Fail("question %d: %lld blocks kept", which, blocks);
    }
    CompareObjects(ctx, "asked", kCommon, p);
    for (const auto &answer : answers)
        if (answer[0] < 100 || answer[1] < 100) ctx.Fail("a question was hardly ever answered both ways");
    Destroy(ctx, p);
}

// Accept of the four filters: filters that ask for one value of everything (each setter left out now and then), an entry
// that has it, and usually one thing off, so single criteria decide. The entry's calls in order, overlays that refuse
// their interface, and the entry's count (its interface released on every path).
DIFF_TEST(SkinFilter_Accept, 0xb650a0)
{
    using namespace skinfilters;
    // Also 0xb64f50, 0xb65160 and 0xb64f00.
    std::mt19937 rng(0xb650a0);
    constexpr uint32_t kAccept[kKinds] = {0, 0xb650a0, 0xb64f50, 0xb65160, 0xb64f00};
    Entry<cTSSkinEntry> skin;
    Entry<cTSTextureOverlayEntry> texture;
    Entry<cTSMeshOverlayEntry> mesh;
    int answers[kKinds][2] = {}, overlays[2][2] = {};
    for (int i = 0; i < 80000; ++i) {
        const int kind = kSkinBase + i % 4;
        const Pair p = Build(ctx, kind, {});
        const uint32_t bit = 1u << (rng() % 16);
        static constexpr uint32_t kTypes[] = {4, 5, 4, 5, 1, 3, 6};
        gAnswers = {bit, bit, bit, bit, rng() % 2 ? 0x30u : 0x34u, kTypes[rng() % std::size(kTypes)], uint16_t(bit),
                    kKey, kKey, kKey, "Face", rng() % 10 == 0};
        for (const Setter &s : kSetters) {
            if (!Applies(s, kind) || rng() % 4 == 0) continue;
            Set(ctx, s, p, s.rva == 0xb65670 ? 0x10u : s.rva == 0xb65530 ? 0x40u : bit, kKey, "fACE");
        }
        if (kind == kOutfitMatch) {
            const bool require = rng() % 2;
            reinterpret_cast<cTSOutfitMatchSkinFilter *>(p.a)->mRequireFlag4 = require;
            reinterpret_cast<cTSOutfitMatchSkinFilter *>(p.b)->mRequireFlag4 = require;
        }
        switch (rng() % 20) {
        case 0: gAnswers.species = Mask(rng); break;
        case 1: gAnswers.age = Mask(rng); break;
        case 2: gAnswers.gender = Mask(rng); break;
        case 3: gAnswers.parts = Mask(rng); break;
        case 4: gAnswers.flags = Mask(rng); break;
        case 5: gAnswers.flags ^= 1u << (rng() % 8); break;
        case 6: gAnswers.family = SomeKey(rng); break;
        case 7: gAnswers.name = SomeName(rng); break;
        case 8: gAnswers.category = uint16_t(Mask(rng)); break;
        case 9: gAnswers.skinTone = SomeKey(rng); break;
        case 10: gAnswers.hairTone = SomeKey(rng); break;
        case 11: Set(ctx, SomeSetter(rng, kind), p, Mask(rng), SomeKey(rng), SomeName(rng)); break;
        case 12:
            reinterpret_cast<Common *>(p.a)->mCriteria = reinterpret_cast<Common *>(p.b)->mCriteria = rng();
            break;
        default: break;
        }
        void *entry = nullptr;
        if (rng() % 200 != 0) {
            if (OnSkins(kind)) entry = static_cast<cITSSkinEntry *>(&skin);
            else if (rng() % 2) entry = static_cast<cITSSkinEntryBase *>(&texture);
            else entry = static_cast<cITSSkinEntryBase *>(&mesh);
        }
        skin.mRefCount = texture.mRefCount = mesh.mRefCount = 5;

        gLog.clear();
        const bool a = ctx.Original<bool(__thiscall *)(void *, void *)>(kAccept[kind])(p.a + kFace, entry);
        const std::vector<uint32_t> logA = gLog;
        gLog.clear();
        bool b;
        if (rng() % 2) {
            b = CallSlot<bool(__thiscall *)(void *, void *)>(p.b, kFace, 3, entry);
        } else if (OnSkins(kind)) {
            auto *const face = static_cast<cITSSkinFilter *>(reinterpret_cast<cTSSkinFilter *>(p.b));
            auto *const view = static_cast<cISkinPartFull *>(entry);
            b = kind == kSkin ? A::SkinAccept(face, nullptr, view) : A::OutfitMatchAccept(face, nullptr, view);
        } else {
            auto *const face = static_cast<cITSSkinBaseFilter *>(reinterpret_cast<cTSSkinBaseFilter *>(p.b));
            auto *const view = static_cast<cITSSkinEntryBase *>(entry);
            b = kind == kSkinBase ? A::SkinBaseAccept(face, nullptr, view) : A::OverlayAccept(face, nullptr, view);
        }
        ++ctx.cases;
        ++answers[kind][b];
        if (kind == kOverlay && (gAnswers.type == 4 || gAnswers.type == 5)) ++overlays[gAnswers.type - 4][b];
        if (a != b) ctx.Fail("%s Accept, case %d: original %d, ours %d", kNames[kind], i, a, b);
        CompareLogs(ctx, "Accept", kind, logA, gLog);
        CompareObjects(ctx, "Accept", kind, p);
        if (skin.mRefCount != 5 || texture.mRefCount != 5 || mesh.mRefCount != 5)
            ctx.Fail("%s Accept: an interface was kept", kNames[kind]);
        Destroy(ctx, p);
        if (!ctx.failures.empty()) return;
    }
    for (int kind = kSkinBase; kind < kKinds; ++kind)
        if (answers[kind][0] < 1000 || answers[kind][1] < 1000)
            ctx.Fail("%s: %d refused, %d accepted", kNames[kind], answers[kind][0], answers[kind][1]);
    for (const auto &overlay : overlays)
        if (overlay[0] < 500 || overlay[1] < 500) ctx.Fail("overlays: %d refused, %d accepted", overlay[0], overlay[1]);
}

// The tables: QueryInterface through both faces (at +0x54 the image's thunks 0x5fb486 and 0xb654d9 and our compiler's) and
// the hook adapters, the count's slots through both, and the +0x54 face's slot 4 (0x148260 and 0x9d3f10).
DIFF_TEST(SkinFilter_Slots, 0xb65460)
{
    using namespace skinfilters;
    // Also 0xb654a0, 0x5fb486, 0xb654d9 and 0x9d3f10.
    using Query = bool(__thiscall *)(void *, uint32_t, void **);
    using Count = uint32_t(__thiscall *)(void *);
    std::mt19937 rng(0xb65460);
    for (int kind = 0; kind < kKinds; ++kind) {
        int faces = 0;
        const uint32_t parts = 0x2468;
        const Pair p = Build(ctx, kind, {parts, 0, false});
        if (HasFace(kind)) {
            const uint32_t thunk = OnSkins(kind) ? 0xb654d9 : 0x5fb486, body = OnSkins(kind) ? 0xb654a0 : 0xb65460;
            if (SlotCode(p.a, kFace, 0) != ctx.image.At<void>(thunk) || SlotCode(p.a, 0, 0) != ctx.image.At<void>(body))
                ctx.Fail("%s: the image's QueryInterface slots are not the ones tested", kNames[kind]);
        }
        for (int i = 0; i < 700; ++i) {
            static constexpr uint32_t kIids[] = {1, 0xaf9d7c41, 0x4f0491e7, 0, 0x2c1fd89d};
            const uint32_t iid = i % 6 == 5 ? rng() : kIids[i % 6];
            const uint32_t face = HasFace(kind) && rng() % 2 ? kFace : 0;
            const bool noOut = iid != 1 && rng() % 4 == 0; // id 1 stores without a check, in both
            void *outA = &gOutfit, *outB = &gOutfit;
            const bool a = CallSlot<Query>(p.a, face, 0, iid, noOut ? nullptr : &outA);
            bool b;
            if (face == 0 && HasFace(kind) && rng() % 2) {
                void **const out = noOut ? nullptr : &outB;
                b = OnSkins(kind) ? A::SkinQueryInterface(reinterpret_cast<cTSSkinFilter *>(p.b), nullptr, iid, out)
                                  : A::SkinBaseQueryInterface(reinterpret_cast<cTSSkinBaseFilter *>(p.b), nullptr, iid, out);
            } else {
                b = CallSlot<Query>(p.b, face, 0, iid, noOut ? nullptr : &outB);
            }
            ++ctx.cases;
            // Where in the object the answer points (-1: nothing stored; -2: null).
            const auto where = [](void *out, const uint8_t *object) {
                return out == &gOutfit ? -1 : out == nullptr ? -2 : static_cast<int>(static_cast<uint8_t *>(out) - object);
            };
            faces += where(outB, p.b) == int(kFace);
            if (a != b || where(outA, p.a) != where(outB, p.b))
                ctx.Fail("%s QueryInterface(%x): %d at %d, ours %d at %d", kNames[kind], iid, a, where(outA, p.a), b, where(outB, p.b));
            CompareObjects(ctx, "QueryInterface", kind, p);
            const unsigned slot = 1 + rng() % 2;
            if (slot == 2 && shape::Word(p.a, 4) < 3) continue; // never the last count
            const uint32_t countA = CallSlot<Count>(p.a, face, slot), countB = CallSlot<Count>(p.b, face, slot);
            if (countA != countB) ctx.Fail("%s slot %u: count %u, ours %u", kNames[kind], slot, countA, countB);
            CompareObjects(ctx, "counted", kind, p);
        }
        if ((faces != 0) != HasFace(kind)) ctx.Fail("%s: its filter interface was found %d times", kNames[kind], faces);
        if (OnSkins(kind)) {
            const uint32_t a = CallSlot<Count>(p.a, kFace, 4), b = CallSlot<Count>(p.b, kFace, 4);
            if (a != b || b != parts) ctx.Fail("%s GetCategoryMask: %x, ours %x", kNames[kind], a, b);
        } else if (HasFace(kind)) {
            using OfType = bool(__thiscall *)(void *, uint32_t);
            for (const uint32_t type : {0u, 4u, 0xffffffffu})
                if (!CallSlot<OfType>(p.a, kFace, 4, type) || !CallSlot<OfType>(p.b, kFace, 4, type))
                    ctx.Fail("%s AcceptsType(%u): not true", kNames[kind], type);
        }
        Destroy(ctx, p);
    }
}

// ---- cTSCASBodyPartSystemLeaves.cpp -----------------------------------------------------------------------------------

// Every known name whole, cut, longer, with digits after it and in other case; both species answers, and the outputs
// written on every path.
DIFF_TEST(cTSCASBodyPartSystem_ClassifySubset, 0xb5fdc0)
{
    using namespace skinfilters;
    const auto original = ctx.Original<bool(__cdecl *)(uint32_t, const char *, uint8_t, uint8_t *, uint32_t *, int32_t *)>(0xb5fdc0);
    std::vector<std::string> names = {"", "x", "bodyfur", "a name that is long enough for the heap, not a known one"};
    for (const char *known :
         {"face", "body", "tail", "eyel", "leyes", "eyer", "reyes", "facefurcards", "bodyfurcards", "tailfurcards", "ear", "teeth",
          "tongue", "dutailbrushalpha", "lutailbrushalpha", "futaillongbrushalpha", "futailbrushalpha", "eyes"}) {
        const std::string name = known;
        std::string upper = name, mixed = name;
        for (char &c : upper) c = static_cast<char>(c - 'a' + 'A');
        mixed.back() = upper.back();
        for (const std::string &base : {name, upper, mixed, name.substr(0, name.size() - 1), "x" + name}) {
            names.push_back(base);
            for (const char *suffix : {"0", "1", "2", "3", "5", "7", "9", "11", "13", "5_left", "_", "s"}) names.push_back(base + suffix);
        }
    }
    int groups[8] = {};
    const auto check = [&](uint32_t species, const char *name, uint8_t separate) {
        struct Out {
            uint8_t face;
            uint32_t group;
            int32_t layer;
        } a{0xcc, 0xcccccccc, 0x3ccccccc}, b = a;
        bool ra = false, rb = false;
        const long long blocksA = BlocksOf([&] { ra = original(species, name, separate, &a.face, &a.group, &a.layer); });
        const long long blocksB = BlocksOf([&] { rb = ClassifySubset(species, name, separate, &b.face, &b.group, &b.layer); });
        ++ctx.cases;
        if (b.group < 8) ++groups[b.group];
        if (ra != rb || a.face != b.face || a.group != b.group || a.layer != b.layer)
            ctx.Fail("ClassifySubset(%x, \"%s\", %u): %d %u %u %d, ours %d %u %u %d", species, name ? name : "(null)", separate, ra,
                     a.face, a.group, a.layer, rb, b.face, b.group, b.layer);
        if (blocksA != 0 || blocksB != 0) ctx.Fail("ClassifySubset(\"%s\"): blocks %lld, ours %lld", name ? name : "(null)", blocksA, blocksB);
    };
    for (const uint32_t species : {1u, 0u, 2u, 3u, 0x10u})
        for (const uint8_t separate : {uint8_t(0), uint8_t(1), uint8_t(2)}) {
            check(species, nullptr, separate);
            for (const std::string &name : names) check(species, name.c_str(), separate);
        }
    for (int group = 0; group < 5; ++group)
        if (groups[group] == 0) ctx.Fail("group %d never came out", group);
}

namespace skinfilters {

// The whole table as text: every part's materials, in order, with every field.
std::string Describe(const PartMaterialTable &table)
{
    std::string text = std::to_string(table.size()) + " parts";
    const auto add = [&](const char *what, long long value) { text += std::string(" ") + what + std::to_string(value); };
    const auto name = [&](const cRZString &s) {
        text += " \"" + s.mString + "\"";
        add("cap", static_cast<long long>(s.mString.capacity()));
        add("table", vtpair::IsTable(shape::Word(&s, 0), cRZString::kVTable));
        add("refs", s.mRefCount);
    };
    for (const auto &[part, materials] : table) {
        add("\npart", part);
        add("size", static_cast<long long>(materials.size()));
        for (const auto &[layer, material] : materials) {
            add("\n  layer", layer);
            name(material.mName);
            add("group", material.mRebuildable);
            add("own layer", material.mLayer);
            add("table size", material.mTableSize);
            const TreeView &users = TreeView::Of(material.mUsers);
            add("users", users.mSize);
            add("empty", users.LooksEmpty());
            add("color", users.mHead->mColor);
            add("nil", users.mHead->mIsNil);
            name(material.mShapeMaterial);
        }
    }
    return text;
}

} // namespace skinfilters

// Runs of requests on one table a side: part keys that fold together (kind 7 as 3, bit 7 dropped, the key's low bit, the key
// ignored for a non-zero age), layers of either sign, texts null, short and long, and materials asked for again (which
// must stay as they are). The returned material, the whole table, the nodes' allocations and the heap blocks; then both
// tables erased by the image.
DIFF_TEST(cTSCASBodyPartSystem_GetOrCreatePartMaterial, 0xcef0d0)
{
    using namespace skinfilters;
    using Get = PartMaterial *(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, int32_t, const char *);
    const auto original = ctx.Original<Get>(0xcef0d0);
    std::mt19937 rng(0xcef0d0);
    LoggedAllocator allocator(ctx);
    int found = 0, made = 0;
    for (int run = 0; run < 150; ++run) {
        PartMaterialTable tables[2];
        alignas(8) uint8_t objects[2][sizeof(cTSCASBodyPartSystem)] = {};
        for (int side = 0; side < 2; ++side) {
            auto *const system = reinterpret_cast<cTSCASBodyPartSystem *>(objects[side]);
            system->mMaterials = &tables[side];
            system->mAge = run % 3 == 0 ? 0u : run % 3 == 1 ? 1u : 0x100u;
        }
        for (int step = 0; step < 40; ++step) {
            static constexpr uint32_t kKinds[] = {3, 7, 0x83, 0x87, 0, 1, 0x7f, 0xffffffff};
            static constexpr int32_t kLayers[] = {0, 1, 2, 17, -1, INT32_MIN, INT32_MAX};
            static constexpr const char *kTexts[] = {nullptr, "", "short", "a text that is long enough for the heap"};
            const uint32_t kind = kKinds[rng() % std::size(kKinds)], key = rng() % 4, group = rng() % 5;
            const int32_t layer = kLayers[rng() % std::size(kLayers)];
            const char *const text = kTexts[rng() % std::size(kTexts)];
            PartMaterial *results[2] = {};
            LoggedAllocator::log.clear();
            const long long blocksA =
                BlocksOf([&] { results[0] = original(objects[0], kind, key, group, layer, text); });
            const std::vector<int64_t> logA = LoggedAllocator::log;
            LoggedAllocator::log.clear();
            const long long blocksB = BlocksOf([&] {
                results[1] = reinterpret_cast<cTSCASBodyPartSystem *>(objects[1])->GetOrCreatePartMaterial(kind, key, group, layer, text);
            });
            ++ctx.cases;
            ++(logA.empty() ? found : made);
            if (logA != LoggedAllocator::log) ctx.Fail("run %d step %d: the nodes' allocations differ", run, step);
            if (blocksA != blocksB) ctx.Fail("run %d step %d: blocks %lld, ours %lld", run, step, blocksA, blocksB);
            const std::string a = Describe(tables[0]), b = Describe(tables[1]);
            if (a != b) ctx.Fail("run %d step %d: the original's table is\n%s\nours\n%s", run, step, a.c_str(), b.c_str());
            // The result: the same material, by its place in the table.
            const auto place = [](PartMaterialTable &table, const PartMaterial *material) {
                int index = 0;
                for (auto &[part, materials] : table)
                    for (auto &[at, each] : materials) {
                        if (&each == material) return index;
                        ++index;
                    }
                return -1;
            };
            const int at = place(tables[1], results[1]);
            if (at < 0 || at != place(tables[0], results[0])) ctx.Fail("run %d step %d: not the same material returned", run, step);
            if (!ctx.failures.empty()) return;
        }
        // The image's erase (0xcdb540, what the system's destructor and resets run) destroys either side's table: the same
        // frees of nodes in the same order, and of as many text blocks.
        std::vector<int64_t> frees[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            LoggedAllocator::log.clear();
            blocks[side] = BlocksOf([&] {
                TreeView::Of(tables[side]).EraseAll(ctx.Original<void(__thiscall *)(void *, void *, void *)>(0xcdb540));
            });
            frees[side] = LoggedAllocator::log;
        }
        ++ctx.cases;
        if (frees[0].empty() || frees[0] != frees[1]) ctx.Fail("run %d: the erases free differently", run);
        if (blocks[0] != blocks[1]) ctx.Fail("run %d: the erases free %lld and %lld blocks", run, -blocks[0], -blocks[1]);
        if (LoggedAllocator::live.size() != 2) ctx.Fail("run %d: %zu node blocks left, not the 2 heads", run, LoggedAllocator::live.size());
    }
    if (found < 100 || made < 100) ctx.Fail("%d found, %d made", found, made);
    if (!LoggedAllocator::live.empty()) ctx.Fail("%zu node blocks left", LoggedAllocator::live.size());
}
