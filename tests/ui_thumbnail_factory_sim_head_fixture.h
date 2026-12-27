#pragma once
// The world of the sim head factories' tests (ui_thumbnail_factory_sim_head*.cpp): recording fakes (tests/drawfx_core.h) for
// a sim among the neighbours, its stored outfit, its scene object and the services the factories ask, answering from a
// script seeded with the case; a byte answer has junk in its high bytes.
//
// Every function runs on three routes: the original's code, ours, and the hook rows' adapters (tests/hooked_table.h).
//
// Getters without a side effect (kPureGetters) are not compared by when and how often they are asked: the original asks the
// same one again, or one whose answer it drops, where ours keeps the first answer. A getter with an argument answers by it
// (another key, handle or attribute: another answer), so a wrong argument still shows.
#include "code_patch.h"
#include "difftest.h"
#include "drawfx_core.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "hooked_table.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "rz/StaticGetters.h"
#include "sg/SGNodeInterfaces.h"

#include <algorithm>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>
#include <string>

namespace simheadtest {

using drawfx::Fake;
using drawfx::Note;
using drawfx::Ptr;
using U = uint32_t;

// ---- the fakes' interfaces ----

FAKE_IFACE(kPlain, 3, {0, "QueryInterface", "ua"});
FAKE_IFACE(kFramework, 6, {5, "GetSystemService", "uua"});
FAKE_IFACE(kGlobals, 27, {10, "GetNeighborManager", ""}, {26, "GetObjectTable", ""});
FAKE_IFACE(kNeighbors, 18, {16, "GetNeighbor", "ub"}, {17, "FindNeighborByKey", "u"});
FAKE_IFACE(kObjectTable, 44, {43, "FindObjectByHandle", "u"});
FAKE_IFACE(kNeighbor, 34, {10, "GetPersonData", ""}, {15, "GetPersonDataId", ""}, {16, "GetAttribute", "u"},
           {19, "GetSpeciesMask", ""}, {22, "IsHuman", ""}, {23, "IsPet", ""}, {24, "IsGender0", ""}, {33, "GetLifeStage", ""});
FAKE_IFACE(kPersonData, 68, {67, "GetSourceFileRef", ""});
FAKE_IFACE(kSourceFile, 12, {11, "GetGroup", ""});
FAKE_IFACE(kPersist, 35, {5, "GetResource", "W4uauu"}, {34, "FindSegment", "W4ua"});
FAKE_IFACE(kOutfit, 91, {15, "SetWearOverrides", "b"}, {19, "WearsOverrides", ""}, {22, "GetAges", ""}, {23, "GetGenders", ""},
           {24, "GetSpecies", ""}, {27, "GetStretch", "", drawfx::Ret::Float}, {45, "GetKeptSkinsModel", ""},
           {88, "LoadSkeletonModel", "a"}, {90, "ApplyParts", "auubb"});
FAKE_IFACE(kServices, 5, {4, "GetService3", ""});
FAKE_IFACE(kThumbnails, 21, {3, "ClearCache", "u"}, {15, "GetSimThumbnail", "uua"}, {20, "RemoveSimThumbnail", "u"});

struct PureGetter {
    const drawfx::Iface *iface;
    unsigned slot;
};
inline constexpr PureGetter kPureGetters[] = {
    {&kGlobals, 10}, {&kGlobals, 26}, {&kNeighbors, 17}, {&kObjectTable, 43}, {&kNeighbor, 10}, {&kNeighbor, 15},
    {&kNeighbor, 16}, {&kNeighbor, 19}, {&kNeighbor, 22}, {&kNeighbor, 23}, {&kNeighbor, 24}, {&kNeighbor, 33},
    {&kPersonData, 67}, {&kSourceFile, 11}, {&kOutfit, 22}, {&kOutfit, 23}, {&kOutfit, 24}, {&kOutfit, 27},
    {&kOutfit, 45}, {&kServices, 4},
};

// ---- the world ----

constexpr uint32_t kGlobalsCell = 0x10cc288, kUiServicesCell = 0x10cc2a0, kFrameworkCell = 0x10c9378, kPersistCell = 0x10faf6c,
                   kStateServiceCell = 0x10cc458;
constexpr uint32_t kUiServicesId = 0x0bd09b0b;
constexpr uint32_t kOutfitIid = 0xac598ea8;

// An object with a table of its own and up to four virtual bases with one each: a fake for every table.
struct FacesFake {
    static constexpr int32_t kBases[5] = {-4, 8, 12, 16, 20}; // from the base table pointer
    Fake face, base[4];
    struct {
        const void *table;
        const int32_t *bases;
        uint32_t pad;
        const void *baseTable[4];
    } object;

    template <const drawfx::Iface &I> void Reset(uint32_t id)
    {
        face.Reset<I>(id);
        for (unsigned i = 0; i < 4; ++i) base[i].Reset<kPlain>(id + 1 + i);
        object.bases = kBases;
        object.pad = 0;
        face.Embed(&object.table);
        for (unsigned i = 0; i < 4; ++i) base[i].Embed(&object.baseTable[i]);
        drawfx::AddRange(&object, sizeof(object), 0x60000000 | id << 8);
    }
};

struct World {
    std::mt19937 args;   // the call's arguments and the state
    std::mt19937 script; // the fakes' answers, in call order

    Fake framework, globals, neighbors, objectTable, neighbor, personData, sourceFile, persist, segment, outfit, services,
        thumbnails;
    uint32_t key, handle;
    uint32_t age, youngAdult, creature; // the neighbour's attributes 0x3a, 0xaf, 0x54
    bool hasServices;

    uint32_t Below(uint32_t n) { return args() % n; }
    bool Chance(uint32_t percent) { return args() % 100 < percent; }
    template <class T, size_t N> T Of(const T (&list)[N]) { return list[args() % N]; }
    Fake *Or(Fake &fake, uint32_t percentNull) { return Chance(percentNull) ? nullptr : &fake; }
    // A byte answer with junk above it.
    static uint32_t Byte(bool answer, uint32_t junk) { return (junk % 3 == 0 ? 0 : junk % 3 == 1 ? 0x100 : 0xcafe0000) | (answer ? 1 : 0); }
    uint32_t Truth(uint32_t percent)
    {
        const bool answer = script() % 100 < percent;
        return Byte(answer, script());
    }
    float Float(float low, float high) { return low + (high - low) * float(args() % 100001) / 100000.0f; }
};
inline World gW;

template <class T> T *To(Fake *fake) { return reinterpret_cast<T *>(fake); }
template <class T> T &At(uint32_t address) { return *reinterpret_cast<T *>(uintptr_t(address)); }
template <class T> T &Field(void *object, uint32_t offset)
{
    return *reinterpret_cast<T *>(static_cast<uint8_t *>(object) + offset);
}

inline void Give(uint32_t out, Fake &fake)
{
    ++fake.refs;
    GiveOut(out, fake);
}
inline void Give(uint32_t out, FacesFake &fake)
{
    ++fake.base[0].refs;
    At<void *>(out) = &fake.object;
}
template <class F> uint32_t GiveIf(uint32_t percent, uint32_t out, F &fake)
{
    const uint32_t answer = gW.Truth(percent);
    if ((answer & 0xff) != 0) Give(out, fake);
    return answer;
}
inline uint32_t Hash(const char *text)
{
    if (text == nullptr) return 0;
    uint32_t h = 2166136261u;
    for (; *text; ++text) h = (h ^ uint8_t(*text)) * 16777619u;
    return h | 1;
}

// The sim and the services. `sure`: a function that uses the globals, the neighbours and the file unchecked gets them.
inline void BuildWorld(uint32_t seed, bool sure)
{
    static const uint32_t ages[] = {0, 1, 2, 3, 15, 16, 18, 19, 20, 30, 50, 51, 70, 0xffff, 0x8000}; // 16 bits, signed
    static const uint32_t creatures[] = {0, 0, 0, 1, 4, 0x40, 5, 0x41, 0x44, 0x45, 2, 0x88, 0x100};
    static const uint32_t masks[] = {1, 1, 1, 2, 4, 8, 0, 6, 0x10};
    static const uint32_t ageMasks[] = {0x20, 1, 2, 4, 8, 0x10, 0x40};
    gW.args.seed(seed);
    gW.script.seed(seed * 7919 + 1);
    gW.key = gW.args();
    gW.handle = gW.args();
    gW.age = gW.Of(ages);
    gW.youngAdult = gW.Chance(50) ? 0 : gW.Chance(50) ? 1 : 0x100;
    gW.creature = gW.Of(creatures);
    gW.hasServices = gW.Chance(85);

    gW.framework.Reset<kFramework>(100);
    gW.framework.On(5, [](Fake &, const U *a) {
        if (a[0] != kUiServicesId || !gW.hasServices) return World::Byte(false, a[0]);
        return Give(a[2], gW.services), World::Byte(true, a[0]);
    });
    const uint32_t missing = sure ? 0 : 4;
    gW.globals.Reset<kGlobals>(101);
    gW.globals.Returns(10, gW.Or(gW.neighbors, missing));
    gW.globals.Returns(26, &gW.objectTable);
    gW.neighbors.Reset<kNeighbors>(102);
    gW.neighbors.On(16, [](Fake &, const U *) { return gW.script() % 100 < 85 ? drawfx::P(&gW.neighbor) : 0u; });
    gW.neighbors.value[0] = gW.Chance(94);
    gW.neighbors.On(17, [](Fake &self, const U *a) { return a[0] == gW.key && self.value[0] ? drawfx::P(&gW.neighbor) : 0u; });
    gW.objectTable.Reset<kObjectTable>(103);
    gW.neighbor.Reset<kNeighbor>(104);
    gW.neighbor.Returns(10, gW.Or(gW.personData, 4));
    gW.neighbor.Returns(15, gW.handle);
    gW.neighbor.On(16, [](Fake &, const U *a) {
        const uint32_t value = a[0] == 0x3a ? gW.age : a[0] == 0xaf ? gW.youngAdult : a[0] == 0x54 ? gW.creature : 0xbad;
        return value | 0x5a0000; // ax only
    });
    gW.neighbor.Returns(19, gW.Of(masks));
    gW.neighbor.Returns(22, World::Byte(gW.Chance(60), gW.args()));
    gW.neighbor.Returns(23, World::Byte(gW.Chance(40), gW.args()));
    gW.neighbor.Returns(24, 1);
    gW.neighbor.Returns(33, gW.Below(15));
    gW.personData.Reset<kPersonData>(105);
    gW.personData.Returns(67, gW.Or(gW.sourceFile, missing));
    gW.sourceFile.Reset<kSourceFile>(106);
    gW.sourceFile.Returns(11, gW.args());
    gW.persist.Reset<kPersist>(107);
    gW.persist.On(5, [](Fake &, const U *a) { return GiveIf(70, a[2], gW.outfit); });
    gW.persist.On(34, [](Fake &, const U *a) { return GiveIf(85, a[2], gW.segment); });
    gW.segment.Reset<kPlain>(108);
    gW.outfit.Reset<kOutfit>(109);
    gW.outfit.Returns(22, gW.Of(ageMasks));
    gW.outfit.Returns(23, gW.Below(4));
    gW.outfit.Returns(24, 1);
    gW.outfit.ReturnsFloat(27, 1.0f);
    gW.services.Reset<kServices>(110);
    gW.thumbnails.Reset<kThumbnails>(111);
    gW.services.Returns(4, gW.Or(gW.thumbnails, 10));
}

inline void SetCells(drawfx::Cells &cells)
{
    cells.Set(kGlobalsCell, &gW.globals);
    cells.Set(kPersistCell, &gW.persist);
    cells.Set(kUiServicesCell, 0u); // filled from the framework
    cells.Set(kFrameworkCell, &gW.framework);
}

inline void NoteRefs()
{
    for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
}
inline void NoteResult(uint32_t result) { Note("result", result & 0xff); }
inline void NoteKey(const char *what, const uint32_t *key) { Note(what, {key[0], key[1], key[2], key[3]}); }

// ---- the routes ----

enum Route { kOriginal, kOurs, kHooked };
inline const char *const kRouteNames[] = {"original", "ours", "hooked"};

// A function by its hook row for every route but the original's.
template <class Fn> Fn Member(difftest::Context &ctx, Route route, uint32_t rva)
{
    return route == kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement);
}

// Slot `slot` of the face at `face` of `object`.
template <class R = U, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

// The game's heap is ours, so either side's containers can be freed by the other.
inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline void __cdecl GameDeleteUnsized(void *block) { ::operator delete(block); }
struct HeapStands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameDeleteUnsized{0x82540fu, shape::CodeOf(&GameDeleteUnsized)};
};

inline void DropPureGetters(drawfx::Log &log)
{
    std::erase_if(static_cast<std::vector<drawfx::Call> &>(log), [](const drawfx::Call &call) {
        return std::any_of(std::begin(kPureGetters), std::end(kPureGetters),
                           [&](const PureGetter &pure) { return call.iface == pure.iface && call.slot == pure.slot; });
    });
}

// Runs `side(route, seed)` on every route; each log must be the original's.
template <class OneSide>
void CompareSides(difftest::Context &ctx, const char *name, uint32_t seeds, std::initializer_list<Route> replaced, OneSide side)
{
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        auto original = side(kOriginal, seed);
        DropPureGetters(original.first);
        if (!original.second.empty()) ctx.Fail("%s seed %u: original side: %s", name, seed, original.second[0].c_str());
        for (const Route route : replaced) {
            auto ours = side(route, seed);
            DropPureGetters(ours.first);
            if (!drawfx::Same(ctx, original.first, ours.first, name, seed, ours.second)) {
                ctx.Fail("%s: the %s route", name, kRouteNames[route]);
                return;
            }
        }
    }
}

// ---- a factory ----

using Construct = void *(__thiscall *)(void *);
using Destruct = void(__thiscall *)(void *);

template <class T> struct Rvas; // kConstruct, kDestruct, kCreate; kSlots; kFaces, the last face

// The hooked route is an object the original's constructor built, with the hook rows in its tables.
template <class T> void BuildObject(difftest::Context &ctx, void *memory, Route route)
{
    std::memset(memory, 0x5e, sizeof(T));
    const auto constructor = Member<Construct>(ctx, route == kOurs ? kOurs : kOriginal, Rvas<T>::kConstruct);
    Note("constructed", constructor(memory) == memory);
}

// Copies of the route's tables, so that a test can put fakes in the object's own slots.
template <class T> struct Tables {
    void *slot[Rvas<T>::kFaceCount][40];

    void Use(void *memory, Route route)
    {
        for (unsigned f = 0; f < Rvas<T>::kFaceCount; ++f) {
            const auto &face = Rvas<T>::kFaces[f];
            const void *&word = Field<const void *>(memory, face.offset);
            const hookedtable::HookedTable hooked(face.table, face.slots);
            const void *const from = route == kHooked ? static_cast<const void *>(hooked.slots.data()) : word;
            std::memcpy(slot[f], from, face.slots * sizeof(void *));
            word = slot[f];
        }
    }
};
struct FaceTable {
    uint32_t offset, table;
    unsigned slots;
};

// Whether each face has its side's table.
template <class T> void NoteTables(const void *memory, bool ours)
{
    for (const FaceTable &face : Rvas<T>::kFaces)
        Note("table", vtpair::IsTableOf(Field<uint32_t>(const_cast<void *>(memory), face.offset),
                                        ours ? vtpair::Side::Ours : vtpair::Side::Original, face.table));
}

// Ends the life of `block` (its count is 1) by the destructor itself, slot 7, or Release of one of its faces, and notes what
// was freed.
template <class T> void EndLife(difftest::Context &ctx, void *block, Route route)
{
    const uint32_t flags = gW.Below(4), how = gW.Below(2 + Rvas<T>::kFaceCount);
    shape::DeleteRecorder deletes;
    void *returned = nullptr;
    uint32_t released = 0;
    deletes.Begin();
    if (how == 0) Member<Destruct>(ctx, route, Rvas<T>::kDestruct)(block);
    else if (how == 1) returned = CallSlot<void *>(block, 0, 7, flags);
    else released = CallSlot(block, Rvas<T>::kFaces[how - 2].offset, 2);
    deletes.End();
    Note("deleted", {how, returned == block, released, uint32_t(deletes.Count())});
    for (int i = 0; i < deletes.Count(); ++i) Note("block", {deletes.At(i).block == block, uint32_t(deletes.At(i).size)});
    NoteRefs();
    const bool kept = how == 0 || (how == 1 && (flags & 1) == 0);
    deletes.Release();
    if (kept) ::operator delete(block);
}

} // namespace simheadtest
