// Differential tests for nTSSG::cLotImposterDisplay (lane 261112f, src/sg/cLotImposterDisplay.h), row LT2c1: the life
// cycle, the COM slots, the simple face slots, Clear and the leaves. Both sides use their own C++ vtables for
// cLotImposterDisplay (+0 cRZUnknown / cLotImposterDisplay, +8 Face, +0xc MessageFace); DumpObject normalizes each
// vtable pointer to a tag (and to the cRZUnknown base vtable tag when destroyed) so differing vtable addresses compare
// equal while still catching wrong or uninitialized vptrs.
//
// LotImposterDisplay_Life: a display built by the original constructor (0x2adfa0, over 0xc5 bytes) or factory (0x2b0f50)
// against one built by ours, then the population a running display has (both lot maps with entries of fake references
// and patterned words, the initialised and shown bytes, the grid bounds, the counted members) put in by test code on both
// sides; then random operations: QueryInterface (0x2b2090: ids 1, 0x6c360cec, 0x452294aa, others; a null out; also
// through the faces' adjustor thunks 0x2b20db / 0x2b20e3), Shutdown (0x2b2c20), SetShown (0x2b2790: bytes 0, 1, 2, 0xff),
// Refresh (0x2b2020, the face's slot 9, Update 0x2b3040, a logging stand-in on both sides), SecondMap (0x2b1020), FindLot (0x2b0fc0, through
// the entry's assignment 0x2ae2d0, into an out entry already holding references), IsDrawnKind (0x2b2be0), Clear (0x2b24c0),
// MarkTiles (0x2b1040: the given rectangle or the lot's, on and off the grid), InGrid (0x2b1a70), and the leaves on test
// entries: DropPart (0x2b26d0), PlaceShadow (0x2b34c0), LotCorner (0x2b1aa0: rotations 0-3 and others), RotateOffset
// (0x2b2d00), HasTree (0x2af4b0), the entry's destructor (0x29b940) and assignment (0x2ae2d0); then the destructor
// (0x2ae1d0) or the deleting destructor (0x2ae440, flags 0, 1, 3) under a delete recorder. ClassId (0x2b0fb0) once.
//
// Every object the display reaches is a recording fake (tests/ts_services_fixture.h): the framework (game cell 0x10c9378)
// and the settings service it gives, the scene graph system (its cache cell 0x10cc458) with its slot-33 part, the tile
// grid, the shown node, the lots and their nodes. Stood in on both sides: the message-id walk 0x1c081e. Compared after the
// build and every operation: the result and out words, every field, the message ids, both maps' entries, the event log,
// every fake's count and words; at the end the deletes in order (block, size).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "misc/UtilitiesC.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersB.h"
#include "rz/cRZFile.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "sg/DetailObject.h"
#include "sg/SGUtilities.h"
#include "sg/cLotImposterDisplay.h"
#include "world/WorldTileMath.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <list>
#include <malloc.h>
#include <new>
#include <random>
#include <set>
#include <vector>

namespace lotimpdisp_test {

using namespace svcfx;
using nTSSG::cLotImposterDisplay;
using nTSSG::LotEntry;
using nTSSG::LotEntryMap;
using nTSSG::LotTileRect;
using Disp = cLotImposterDisplay;

enum : unsigned {
    fFramework = 0, fSettings, fSg, fScene, fCurrent, fNode, fGrid, fM4c, fM54, fM5c, fObject, fPart, fCornerLot,
    fFootprint, fTree, fRef0, // fRef0 .. fRef0 + 7: the entries' references
};
constexpr unsigned kRefs = 8;
static_assert(fRef0 + kRefs <= kFakes);
enum : uint32_t { evWalk6 = 0x5200, evSlot9, evTile, evShadow, evTree };

// ---- the world for a seed ----
struct World {
    int32_t rects[kRefs][4];  // each reference fake's slot 13 rectangle
    uint32_t pos[kRefs][3];   // each reference fake's slot 53 position (float bits)
    uint32_t partFlag, kind;  // IsDrawnKind: the part's slot 24, the object's slot 32
    uint32_t rotation;        // LotCorner: the lot's slot 23
    int32_t corner[4];        // LotCorner: width, depth (footprint slot 5), x, y (the lot's slot 10)
    uint32_t tree;            // HasTree: the node's slot 28
};
World gWorld;

// ---- custom slots ----
uint32_t FrameworkGet(Obj *, uint32_t *args) // slot 5 (class, iid, &out): the settings service, counted
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &F(fSettings);
    ++F(fSettings).refs;
    return 1;
}
uint32_t LotRect(Obj *self, uint32_t *args) // slot 13 (&rect)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), self->value, 16);
    return args[0];
}
uint32_t GridTile(Obj *, uint32_t *args) // slot 23 (&tile, value, 1): the tile (x, y, pass) as it is now
{
    const auto *tile = reinterpret_cast<const int32_t *>(uintptr_t(args[0]));
    Ev(evTile), Ev(uint32_t(tile[0])), Ev(uint32_t(tile[1])), Ev(uint32_t(tile[2])); // the third word is the pass (0, 1)
    return 0;
}
uint32_t NodePosition(Obj *self, uint32_t *args) // slot 53 (&position)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), &self->value[4], 12);
    return args[0];
}
uint32_t ShadowPlace(Obj *, uint32_t *args) // slot 63 (&position)
{
    const auto *p = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    Ev(evShadow), Ev(p[0]), Ev(p[1]), Ev(p[2]);
    return 0;
}
uint32_t FootprintSize(Obj *, uint32_t *args) // slot 5 (&width, &depth)
{
    *reinterpret_cast<int32_t *>(uintptr_t(args[0])) = gWorld.corner[0];
    *reinterpret_cast<int32_t *>(uintptr_t(args[1])) = gWorld.corner[1];
    return 0;
}
uint32_t LotOrigin(Obj *, uint32_t *args) // slot 10 (&x, &y)
{
    *reinterpret_cast<int32_t *>(uintptr_t(args[0])) = gWorld.corner[2];
    *reinterpret_cast<int32_t *>(uintptr_t(args[1])) = gWorld.corner[3];
    return 0;
}
uint32_t TreeFind(Obj *self, uint32_t *args) // slot 28 (name, 0, 0)
{
    const char *name = reinterpret_cast<const char *>(uintptr_t(args[0]));
    uint32_t h = 2166136261u;
    for (; *name; ++name) h = (h ^ uint8_t(*name)) * 16777619u;
    Ev(evTree), Ev(h);
    return self->ret[28];
}

// ---- stand-ins ----
void __fastcall StandWalk6(void *self, void *, uint32_t arg, void *obj)
{
    Ev(evWalk6), Ev(Norm(P(self))), Ev(Norm(arg)), Ev(Norm(P(obj)));
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(self)) Ev(id);
}
void __fastcall FaceSlot9(void *self, void *, void *arg) { Ev(evSlot9), Ev(Norm(P(self))), Ev(Norm(P(arg))); }

// ---- the dumps ----
uint32_t W(const uint8_t *o, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, o + off, 4);
    return w;
}
// An entry (0x40 bytes): the six references, then the words (their padding bytes are the test's pattern).
void DumpEntry(Blob &b, const uint8_t *e)
{
    for (uint32_t off = 0; off < 0x18; off += 4) b.push_back(Norm(W(e, off)));
    for (uint32_t off = 0x18; off < 0x40; off += 4) b.push_back(W(e, off));
}
void EvEntry(const uint8_t *e) // into the event log
{
    for (uint32_t off = 0; off < 0x18; off += 4) Ev(Norm(W(e, off)));
    for (uint32_t off = 0x18; off < 0x40; off += 4) Ev(W(e, off));
}
// masked: the padding bytes and the bounds the constructor leaves are the heap's (the factory route); destroyed: after
// the destructor (the trees' heads freed).
struct OurVTables {
    uint32_t mainVt;
    uint32_t faceVt;
    uint32_t msgVt;
};

OurVTables GetOurVTables()
{
    static const OurVTables cached = [] {
        Disp probe;
        const auto *bytes = reinterpret_cast<const uint8_t *>(&probe);
        return OurVTables{W(bytes, 0), W(bytes, 8), W(bytes, 0xc)};
    }();
    return cached;
}

void DumpObject(Blob &b, const uint8_t *o, bool masked, bool destroyed)
{
    auto d = [&](uint32_t off) { b.push_back(W(o, off)); };
    auto low = [&](uint32_t off, uint32_t mask) { b.push_back(masked ? W(o, off) & mask : W(o, off)); };
    auto ptr = [&](uint32_t off) { b.push_back(Norm(W(o, off))); };
    auto head = [&](uint32_t off) { b.push_back(destroyed ? W(o, off) != 0 : Norm(W(o, off))); };
    const OurVTables ours = GetOurVTables();
    const uint32_t orig0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<const void>(0xdb38e0)));
    const uint32_t origBase0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<const void>(cRZUnknown::kVTable)));
    const uint32_t ourBase0 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(cRZUnknown::OwnVTable()));
    const uint32_t orig8 = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<const void>(0xdb38fc)));
    const uint32_t origC = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<const void>(0xdb3934)));
    auto vt = [&](uint32_t off, uint32_t orig, uint32_t our, uint32_t tag) {
        const uint32_t w = W(o, off);
        if (destroyed && off == 0) return (w == origBase0 || w == ourBase0) ? 0x765400ffu : w;
        return (w == orig || w == our) ? tag : w;
    };
    b.push_back(vt(0, orig0, ours.mainVt, 0x76540000u));
    d(4);
    b.push_back(vt(8, orig8, ours.faceVt, 0x76540008u));
    b.push_back(vt(0xc, origC, ours.msgVt, 0x7654000cu));
    low(0x10, 0xff), head(0x14), d(0x18), head(0x1c), d(0x20), low(0x24, 0xff), head(0x28), d(0x2c);
    if (!masked) d(0x30), d(0x34);
    d(0x38), low(0x3c, 0xffff), d(0x40), d(0x44), d(0x48);
    for (uint32_t off = 0x4c; off < 0x60; off += 4) ptr(off);
}
void DumpContents(Blob &b, uint8_t *o)
{
    b.push_back(0xc0c0);
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(o + 0x28)) b.push_back(id);
    for (uint32_t off : {0x14u, 0x1cu}) {
        const auto &lots = *reinterpret_cast<LotEntryMap *>(o + off);
        b.push_back(0xc1c1), b.push_back(uint32_t(lots.size()));
        for (const auto &[key, entry] : lots) {
            b.push_back(uint32_t(key));
            DumpEntry(b, reinterpret_cast<const uint8_t *>(&entry));
        }
    }
}

// ---- the population a running display has, put in by test code on both sides ----
struct Lot {
    int32_t key;
    uint8_t refs;    // bit i: refs[i] holds a reference fake
    uint8_t first;   // which fake refs[0] is (then the next ones)
    uint8_t pattern; // the words' bytes
    uint8_t marked;  // +0x3d
};
struct Population {
    std::vector<Lot> lots[2];
    uint8_t members;   // bit 0..4: m4c, mNode, mNeighborhood, mGrid, m5c
    uint8_t init, shown;
    int32_t maxX, maxY;
};
void FillEntry(uint8_t *e, uint8_t refs, uint8_t first, uint8_t pattern, uint8_t marked)
{
    for (uint32_t i = 0; i < 6; ++i) {
        void *ref = refs >> i & 1 ? &F(fRef0 + (first + i) % kRefs) : nullptr;
        std::memcpy(e + 4 * i, &ref, 4);
    }
    for (uint32_t i = 0x18; i < 0x40; ++i) e[i] = uint8_t(i * 29 + pattern);
    e[0x3d] = marked;
}
void Populate(uint8_t *o, const Population &p)
{
    for (unsigned m = 0; m < 2; ++m) {
        auto &lots = *reinterpret_cast<LotEntryMap *>(o + (m ? 0x1c : 0x14));
        for (const Lot &lot : p.lots[m]) {
            auto [it, added] = lots.try_emplace(lot.key);
            if (!added) continue;
            FillEntry(reinterpret_cast<uint8_t *>(&it->second), lot.refs, lot.first, lot.pattern, lot.marked);
        }
    }
    static const unsigned kMembers[] = {fM4c, fNode, fM54, fGrid, fM5c};
    for (unsigned i = 0; i < 5; ++i)
        if (p.members >> i & 1) {
            void *ref = &F(kMembers[i]);
            std::memcpy(o + 0x4c + 4 * i, &ref, 4);
        }
    o[0x10] = p.init;
    o[0x24] = p.shown;
    std::memcpy(o + 0x30, &p.maxX, 4);
    std::memcpy(o + 0x34, &p.maxY, 4);
}

enum Op : unsigned {
    opQuery, opShutdown, opSetShown, opRefresh, opSecondMap, opFindLot, opIsDrawn, opClear, opMarkTiles, opInGrid,
    opDropPart, opPlaceShadow, opLotCorner, opRotate, opHasTree, opDestroy, opAssign, opSetInit, kOps
};
const char *const kOpNames[] = {"query", "shutdown", "set_shown", "refresh", "second_map", "find_lot", "is_drawn",
                                "clear", "mark_tiles", "in_grid", "drop_part", "place_shadow", "lot_corner", "rotate",
                                "has_tree", "destroy", "assign", "set_init"};
static_assert(sizeof(kOpNames) / sizeof(kOpNames[0]) == kOps);
struct Step {
    Op op;
    uint32_t a, b, c;
};

uint32_t gOut[4];
alignas(4) uint8_t gEntryA[0x40]; // the leaves' entries (and FindLot's out)
alignas(4) uint8_t gEntryB[0x40];

void BeginSide()
{
    ResetAll();
    gEv.reserve(1 << 16);
    F(fFramework).Set(5, "ddp", 1u, &FrameworkGet);
    F(fSettings).Set(6, "p", 0u);
    F(fSg).Set(33, 0u, &F(fScene));
    F(fScene).Set(8, "pd", 0u);
    F(fScene).Set(10, "pd", 0u);
    F(fScene).Set(18, 0u, &F(fCurrent));
    F(fGrid).Set(23, "xdd", 0u, &GridTile);
    F(fObject).Set(4, 0u, &F(fPart));
    F(fObject).Set(32, 0u, gWorld.kind);
    F(fPart).Set(24, "d", gWorld.partFlag);
    F(fCornerLot).Set(23, 0u, gWorld.rotation);
    F(fCornerLot).Set(4, 0u, &F(fFootprint));
    F(fCornerLot).Set(10, "xx", 0u, &LotOrigin);
    F(fFootprint).Set(5, "xx", 0u, &FootprintSize);
    F(fTree).Set(28, "xdd", gWorld.tree, &TreeFind);
    for (unsigned i = 0; i < kRefs; ++i) {
        Obj &r = F(fRef0 + i);
        r.Set(4, "d", 0u);
        r.Set(13, "x", 0u, &LotRect);
        r.Set(46, "p", 0u);
        r.Set(53, "x", 0u, &NodePosition);
        r.Set(63, "x", 0u, &ShadowPlace);
        std::memcpy(r.value, gWorld.rects[i], 16);
        std::memcpy(&r.value[4], gWorld.pos[i], 12);
        r.Values("ddddddd");
    }
    gOut[0] = gOut[1] = gOut[2] = gOut[3] = 0x5e5e5e5e;
}


} // namespace lotimpdisp_test

using namespace lotimpdisp_test;

DIFF_TEST(LotImposterDisplay_Life, 0x2adfa0)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework)); // the service object (0x14323f -> 0x1427b5)
    globals.Set(0x10cc458, &F(fSg));        // the scene graph system's cache (0x211da3)
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
    // The face's slot 9 (Update, 0x2b3040; tested by LotImposterDisplay_Update) a logging stand-in on both sides: the
    // original Refresh reaches it through the image's vtable, ours calls it directly.
    void *const *faceVt = nullptr;
    {
        Disp probe;
        std::memcpy(&faceVt, &probe.mFace, sizeof(faceVt));
    }
    shape::StandIn update(0x2b3040, shape::VirtualMemberCode(&Disp::Face::Update, faceVt), &FaceSlot9);
    shape::DeleteRecorder deletes; // after the delete patch: they unwind in reverse

    auto ctorO = ctx.Original<void *(__thiscall *)(void *)>(0x2adfa0);
    auto createO = ctx.Original<void *(__cdecl *)()>(0x2b0f50);
    auto classIdO = ctx.Original<uint32_t(__cdecl *)()>(0x2b0fb0);
    auto dtorO = ctx.Original<void(__thiscall *)(void *)>(0x2ae1d0);
    auto deletingO = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x2ae440);
    auto queryO = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2b2090);
    auto faceQueryO = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2b20db);
    auto msgQueryO = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x2b20e3);
    auto shutdownO = ctx.Original<bool(__thiscall *)(void *)>(0x2b2c20);
    auto setShownO = ctx.Original<void(__thiscall *)(void *, uint8_t)>(0x2b2790);
    auto refreshO = ctx.Original<void(__thiscall *)(void *)>(0x2b2020);
    auto secondMapO = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0x2b1020);
    auto findLotO = ctx.Original<bool(__thiscall *)(void *, int32_t, void *)>(0x2b0fc0);
    auto isDrawnO = ctx.Original<bool(__thiscall *)(void *, void *)>(0x2b2be0);
    auto clearO = ctx.Original<void(__thiscall *)(void *)>(0x2b24c0);
    auto markO = ctx.Original<void(__thiscall *)(void *, void *, uint32_t, const void *, bool)>(0x2b1040);
    auto inGridO = ctx.Original<bool(__thiscall *)(void *, int32_t, int32_t)>(0x2b1a70);
    auto dropO = ctx.Original<void(__stdcall *)(void *)>(0x2b26d0);
    auto shadowO = ctx.Original<void(__stdcall *)(void *)>(0x2b34c0);
    auto cornerO = ctx.Original<void(__thiscall *)(void *, int32_t *, void *)>(0x2b1aa0);
    auto rotateO = ctx.Original<void(__stdcall *)(uint8_t, int32_t, int32_t, int32_t, int32_t, int32_t *)>(0x2b2d00);
    auto treeO = ctx.Original<bool(__cdecl *)(void *)>(0x2af4b0);
    auto destroyO = ctx.Original<void(__thiscall *)(void *)>(0x29b940);
    auto assignO = ctx.Original<void *(__thiscall *)(void *, const void *)>(0x2ae2d0);

    ctx.Mark("class id");
    if (classIdO() != Disp::ClassId()) ctx.Fail("class id: original %08x ours %08x", classIdO(), Disp::ClassId());

    // MarkTiles' bounds, swept: grid maxima {0, 1, 3} each way against every given rectangle with corners in
    // -1 .. 4 (the random cases below rarely put an edge on a maximum or between the two).
    {
        gWorld = World{};
        Blob sweep[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            ctx.Mark(side ? "ours mark sweep" : "original mark sweep");
            uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
            if (side == 0) ctorO(o);
            else new (o) Disp();
            void *grid = &F(fGrid);
            std::memcpy(o + 0x58, &grid, 4);
            static const int32_t kMax[] = {0, 1, 3}, kAt[] = {-1, 0, 1, 2, 3, 4};
            uint32_t value = 0;
            for (int32_t maxX : kMax)
                for (int32_t maxY : kMax) {
                    std::memcpy(o + 0x30, &maxX, 4);
                    std::memcpy(o + 0x34, &maxY, 4);
                    for (unsigned c = 0; c < 1296; ++c) {
                        const LotTileRect rect{kAt[c % 6], kAt[c / 6 % 6], kAt[c / 36 % 6], kAt[c / 216]};
                        ++value;
                        Ev(0xabcd0000u | value);
                        if (side == 0) markO(o, &F(fRef0), value, &rect, true);
                        else reinterpret_cast<Disp *>(o)->MarkTiles(reinterpret_cast<cIGZUnknown *>(&F(fRef0)), value, &rect, true);
                    }
                }
            std::memset(o + 0x58, 0, 4);
            if (side == 0) dtorO(o);
            else reinterpret_cast<Disp *>(o)->~Disp();
            ::operator delete(o);
            sweep[side] = Take(0);
        }
        if (!Same(ctx, sweep[0], sweep[1], "mark sweep", 0)) return;
    }

    static const uint32_t kIids[] = {1, Disp::kIid, Disp::kIidMessageTarget2, 0x452294ab, 0, 0x6c360ced};
    static const int32_t kKeys[] = {-5, 0, 3, 7, 100, 0x7fffffff};
    static const uint8_t kShown[] = {0, 1, 2, 0xff};
    static const uint32_t kFlags[] = {0, 1, 3, 2}; // 2: destroyed but not freed (flags & 1, not flags)

    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2adfa0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        auto coord = [&] { return int32_t(draw(10)) - 2; }; // -2 .. 7
        gWorld = World{};
        for (auto &r : gWorld.rects)
            for (int32_t &v : r) v = coord();
        for (auto &p : gWorld.pos)
            for (uint32_t &v : p) {
                const float f = float(int32_t(draw(2001)) - 1000) / 8.0f;
                std::memcpy(&v, &f, 4);
            }
        static const uint32_t kPartFlags[] = {0, 1, 0x100, 2};
        static const uint32_t kKinds[] = {6, 7, 8, 9, 10, 11, 0x107, 0};
        static const uint32_t kRotations[] = {0, 1, 2, 3, 4, 0x101, 0xff, 0x103};
        gWorld.partFlag = kPartFlags[draw(4)];
        gWorld.kind = kKinds[draw(8)];
        gWorld.rotation = kRotations[draw(8)];
        for (int32_t &v : gWorld.corner) v = int32_t(draw(41)) - 20;
        static const uint32_t kTrees[] = {0, 1, 2, 3, 4, 0xfffffffe, 0x80000000}; // the negatives: != -1, not >= 0
        gWorld.tree = draw(3) ? uint32_t(-1) : kTrees[draw(7)];
        const bool create = draw(3) == 0;
        Population pop{};
        if (draw(5)) {
            for (unsigned m = 0; m < 2; ++m)
                for (unsigned i = draw(m ? 3 : 5); i--;)
                    pop.lots[m].push_back({kKeys[draw(6)], uint8_t(gen()), uint8_t(draw(kRefs)), uint8_t(gen()),
                                           uint8_t(draw(3) ? draw(2) : 2)});
            pop.members = uint8_t(gen());
            pop.init = uint8_t(draw(3) ? 1 : 0);
            pop.shown = kShown[draw(4)];
            pop.maxX = int32_t(draw(9)) - 1;
            pop.maxY = int32_t(draw(9)) - 1;
        } else {
            pop.shown = 1;
        }
        std::vector<Step> steps(2 + draw(9));
        for (Step &s : steps) s = {Op(draw(kOps)), uint32_t(gen()), uint32_t(gen()), uint32_t(gen())};
        const unsigned ending = draw(5); // 0 the destructor, else the deleting destructor with kFlags[ending - 1]

        std::vector<Blob> outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o;
            if (create) {
                o = static_cast<uint8_t *>(side == 0 ? createO() : static_cast<void *>(Disp::Create()));
                if (o) o -= 8;
            } else {
                o = static_cast<uint8_t *>(::operator new(Disp::kSize));
                std::memset(o, 0xc5, Disp::kSize);
                if (side == 0) ctorO(o);
                else new (o) Disp();
            }
            if (!o) {
                ctx.Fail("seed %u: no display", seed);
                return;
            }
            auto *disp = reinterpret_cast<Disp *>(o);
            Blob built = Take(Norm(P(o)));
            if (create) built.push_back(static_cast<uint32_t>(_msize(o))); // the factory's allocation size
            DumpObject(built, o, create, false);
            DumpContents(built, o);
            CaptureFakes(built);
            outcome[side].push_back(built);

            Populate(o, pop);
            for (const Step &s : steps) {
                uint32_t result = 0;
                ctx.Mark(kOpNames[s.op]);
                void *face = o + 8;
                switch (s.op) {
                case opQuery: {
                    const uint32_t iid = kIids[s.a % 6];
                    void **out = s.b % 5 ? reinterpret_cast<void **>(gOut) : nullptr;
                    gOut[0] = 0x5e5e5e5e;
                    switch (s.c % 3) {
                    case 0: result = (side == 0 ? queryO(o, iid, out) : disp->QueryInterface(iid, out)) & 0xff; break;
                    case 1: result = (side == 0 ? faceQueryO(face, iid, out) : disp->mFace.QueryInterface(iid, out)) & 0xff; break;
                    default:
                        result = (side == 0 ? msgQueryO(o + 0xc, iid, out) : disp->mMessageFace.QueryInterface(iid, out)) & 0xff;
                        break;
                    }
                    Ev(NormOut(gOut[0]));
                    break;
                }
                case opShutdown: result = (side == 0 ? shutdownO(face) : disp->mFace.Shutdown()) & 0xff; break;
                case opSetShown: {
                    const uint8_t shown = kShown[s.a % 4];
                    if (side == 0) setShownO(face, shown);
                    else disp->mFace.SetShown(shown);
                    break;
                }
                case opRefresh:
                    if (side == 0) refreshO(face);
                    else disp->mFace.Refresh();
                    break;
                case opSecondMap: {
                    void *out = s.a % 4 ? gOut : nullptr;
                    gOut[0] = 0x5e5e5e5e;
                    result = side == 0 ? secondMapO(face, out) : disp->mFace.SecondMap(static_cast<LotEntryMap **>(out));
                    Ev(NormOut(gOut[0]));
                    break;
                }
                case opFindLot: {
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), uint8_t(s.b >> 24));
                    void *out = s.c % 6 ? gEntryA : nullptr;
                    const int32_t key = kKeys[s.a % 6];
                    result = (side == 0 ? findLotO(face, key, out) : disp->mFace.FindLot(key, static_cast<LotEntry *>(out))) & 0xff;
                    EvEntry(gEntryA);
                    break;
                }
                case opIsDrawn:
                    result = (side == 0 ? isDrawnO(face, &F(fObject)) : disp->mFace.IsDrawnKind(&F(fObject))) & 0xff;
                    break;
                case opClear:
                    if (side == 0) clearO(o);
                    else disp->Clear();
                    break;
                case opMarkTiles: {
                    void *lot = s.a % 5 ? &F(fRef0 + s.a % kRefs) : nullptr;
                    const LotTileRect rect{int32_t(s.c % 10) - 2, int32_t(s.c / 10 % 10) - 2, int32_t(s.c / 100 % 10) - 2,
                                           int32_t(s.c / 1000 % 10) - 2};
                    const bool useRect = s.b & 1;
                    const uint32_t value = s.b >> 1;
                    if (side == 0) markO(o, lot, value, &rect, useRect);
                    else disp->MarkTiles(static_cast<cIGZUnknown *>(lot), value, &rect, useRect);
                    break;
                }
                case opInGrid: {
                    const int32_t x = int32_t(s.a % 11) - 2, y = int32_t(s.b % 11) - 2;
                    result = (side == 0 ? inGridO(o, x, y) : disp->InGrid(x, y)) & 0xff;
                    break;
                }
                case opDropPart:
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), 0);
                    if (side == 0) dropO(gEntryA);
                    else Disp::DropPart(reinterpret_cast<LotEntry *>(gEntryA));
                    EvEntry(gEntryA);
                    break;
                case opPlaceShadow: {
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), 0);
                    const uint32_t savedZ = *GameAddress<uint32_t>(0xffae00);
                    static constexpr float kZOffsets[] = {1.0f, 0.25f, -2.5f, 3.75f};
                    *GameAddress<float>(0xffae00) = kZOffsets[s.a % 4];
                    if (side == 0) shadowO(gEntryA);
                    else Disp::PlaceShadow(reinterpret_cast<LotEntry *>(gEntryA));
                    *GameAddress<uint32_t>(0xffae00) = savedZ;
                    EvEntry(gEntryA);
                    break;
                }
                case opLotCorner: {
                    void *lot = &F(fCornerLot);
                    int32_t out[2] = {0x5e5e5e5e, 0x5e5e5e5e};
                    if (side == 0) cornerO(nullptr, out, &lot);
                    else Disp::LotCorner(nullptr, nullptr, out, reinterpret_cast<cIGZUnknown **>(&lot));
                    Ev(uint32_t(out[0])), Ev(uint32_t(out[1]));
                    break;
                }
                case opRotate: {
                    int32_t out[2] = {0x5e5e5e5e, 0x5e5e5e5e};
                    const uint8_t rotation = uint8_t(s.a % 6 == 5 ? s.a >> 8 : s.a % 6);
                    const int32_t dx = int32_t(s.b % 41) - 20, dy = int32_t(s.b / 41 % 41) - 20;
                    const int32_t x = int32_t(s.c % 201) - 100, y = int32_t(s.c / 201 % 201) - 100;
                    if (side == 0) rotateO(rotation, dx, dy, x, y, out);
                    else Disp::RotateOffset(rotation, dx, dy, x, y, out);
                    Ev(uint32_t(out[0])), Ev(uint32_t(out[1]));
                    break;
                }
                case opHasTree: result = (side == 0 ? treeO(&F(fTree)) : Disp::HasTree(As<cIGZString>(&F(fTree)))) & 0xff; break;
                case opDestroy:
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), 0);
                    if (side == 0) destroyO(gEntryA);
                    else reinterpret_cast<LotEntry *>(gEntryA)->Destroy();
                    EvEntry(gEntryA);
                    break;
                case opAssign: {
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), uint8_t(s.b >> 24));
                    FillEntry(gEntryB, uint8_t(s.c), uint8_t(s.c >> 8), uint8_t(s.c >> 16), uint8_t(s.c >> 24));
                    const void *source = s.a % 7 ? gEntryB : gEntryA; // sometimes itself
                    void *r = side == 0 ? assignO(gEntryA, source)
                                        : reinterpret_cast<LotEntry *>(gEntryA)->Assign(*static_cast<const LotEntry *>(source));
                    result = r == gEntryA;
                    EvEntry(gEntryA);
                    EvEntry(gEntryB);
                    break;
                }
                case opSetInit: o[0x10] = uint8_t(s.a % 3 ? 1 : 0); break;
                default: break;
                }
                Blob b = Take(result);
                DumpObject(b, o, create, false);
                DumpContents(b, o);
                CaptureFakes(b);
                outcome[side].push_back(b);
            }

            ctx.Mark(side ? "ours end" : "original end");
            deletes.Begin();
            if (ending == 0) {
                if (side == 0) dtorO(o);
                else disp->~Disp();
            } else {
                const uint32_t flags = kFlags[ending - 1];
                void *r = side == 0 ? deletingO(o, flags) : static_cast<void *>(disp->DeletingDestructor(flags));
                Ev(Norm(P(r)));
            }
            deletes.End();
            if (deletes.Overflowed()) {
                ctx.Fail("seed %u (%s): more than %d deletes", seed, side ? "ours" : "original", shape::DeleteRecorder::kMax);
                return;
            }
            Blob end = Take(0);
            bool objectFreed = false;
            for (int i = 0; i < deletes.Count(); ++i) {
                end.push_back(Norm(P(deletes.At(i).block)));
                end.push_back(deletes.At(i).size);
                objectFreed |= deletes.At(i).block == o;
            }
            DumpObject(end, o, create, true);
            CaptureFakes(end);
            outcome[side].push_back(end);
            deletes.Release();
            if (!objectFreed) ::operator delete(o);
        }
        bool same = outcome[0].size() == outcome[1].size();
        for (size_t i = 0; i < outcome[0].size() && same; ++i) {
            const char *what = i == 0 ? "build" : i == outcome[0].size() - 1 ? "end" : kOpNames[steps[i - 1].op];
            same = Same(ctx, outcome[0][i], outcome[1][i], what, seed);
        }
        if (outcome[0].size() != outcome[1].size()) ctx.Fail("seed %u: step counts differ", seed);
    }
}

// ---- row LT2c2 (lane 261112g): the outlines, the shape colour, the imposter name and the heights on the grid ----
//
// LotImposterDisplay_Outlines: a display built by our constructor on both sides (LT2c1 verified it) and populated as above
// (every lot of map A with a reference 0; the members mNeighborhood, the grid and m5c always there), then random operations, each
// the original's on one side and ours on the other: UpdateOutline (0x2b1140) and UpdateOutline2 (0x2b1480) on a test
// entry, SetOutlineMode (0x2b17c0) and SetOutlineMode2 (0x2b1810) over map A (modes -1 .. 6, m38 sometimes already the
// mode), ShapeColor (0x2b0d30: on bytes 0, 1, 0x80 and words with the top bits set, alphas with NaN, inf, -0, denormals; m2a
// 0, 1, 0x80; 0-3 shapes in the range), NameImposter (0x2af160: loaded or not) and PlaceOnGrid (0x2b1c70: rectangles on and
// off the grid's bounds, the part's heights missing, short, long or right, heights, bases and grounds from NaN, inf, -0,
// denormals and values around the 0.01 threshold). The lots' kinds (slot 4's slot 8), ids, counts and every query answer
// are drawn per seed. The outline names are the image's three string statics, given their text for the test.
// Compared after every operation: the call log (every fake call with its arguments, the names by hash, the float
// arguments by bits), the result, the display's words and both maps, the test entry, every fake's count and words, the
// shape iterators' counts and whether the heights block was freed.
namespace lotimpdisp_test {

enum : unsigned { fSingleton = fObject, fLots = fPart, fWorld = fCornerLot, fWorldPart = fFootprint, fFamily = fTree, fManager = 23 };
static_assert(fManager < kFakes);
enum : uint32_t { evFloat = 0x5300, evName, evEvent, evRange, evIter, evOutliner, evSearch, evSprintf, evToChar, evInfo };

// The out string NameImposter is given: Sprintf (slot 31, __cdecl and variadic) and ToChar (slot 5).
struct OutString {
    void **vt;
    char text[96];
};
OutString gOutString;
void *gOutStringVT[40];
void __cdecl OutSprintf(OutString *self, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    std::vsnprintf(self->text, sizeof(self->text), format, args);
    va_end(args);
    Ev(evSprintf), Ev(Hash(format)), Ev(Hash(self->text));
}
const char *__fastcall OutToChar(OutString *self, void *)
{
    Ev(evToChar);
    return self->text;
}
// A name argument: its text by hash, and whether it is the out string's own text.
void EvName(uint32_t p) { Ev(evName), Ev(Hash(Text(p))), Ev(p == P(gOutString.text)); }

// The shape range's three iterators (cursor, begin, end): counted, the cursor walks gIterCount shapes (ref fakes).
struct Iter {
    void **vt;
    uint32_t tag;
    int32_t refs;
};
Iter gIters[3];
void *gIterVT[8];
uint32_t gIterPos, gIterCount;
uint32_t __fastcall IterAddRef(Iter *self, void *) { return Ev(evIter), Ev(self->tag), Ev(1), uint32_t(++self->refs); }
uint32_t __fastcall IterRelease(Iter *self, void *) { return Ev(evIter), Ev(self->tag), Ev(2), uint32_t(--self->refs); }
bool __fastcall IterEqual(Iter *self, void *, Iter *other)
{
    Ev(evIter), Ev(self->tag), Ev(4), Ev(other ? other->tag : 0);
    return gIterPos >= gIterCount;
}
void *__fastcall IterGet(Iter *self, void *) { return Ev(evIter), Ev(self->tag), Ev(5), &F(fRef0 + gIterPos % kRefs); }
Iter *__fastcall IterNext(Iter *self, void *) { return Ev(evIter), Ev(self->tag), Ev(6), ++gIterPos, self; }

// ---- the world for a seed ----
struct OutlineWorld {
    uint32_t heights[18];  // the part's heights (float bits)
    uint32_t ground[16];   // the grid's slot 10 by tile
    int32_t heightsDelta;  // the heights' count against (width + 1) * (depth + 1)
    uint32_t heightsMode;  // 0 false, nothing; 1 false with a block; else true with the block
};
OutlineWorld gOw;

// ---- custom slots ----
float __fastcall FloatSlot16(Obj *self, void *) // the lot's base / the grid's base (no arguments)
{
    Ev(evFloat), Ev(self->id), Ev(16);
    return Bits(self->ret[16]);
}
float __fastcall GroundAt(Obj *self, void *, int32_t x, int32_t y) // the grid's slot 10 (x, y)
{
    Ev(evFloat), Ev(self->id), Ev(10), Ev(uint32_t(x)), Ev(uint32_t(y));
    return Bits(gOw.ground[(uint32_t(x) * 7u + uint32_t(y) * 3u) & 15]);
}
uint32_t RefSelfPart(Obj *self, uint32_t *) { return self->value[7]; } // slot 4: the part (itself for the outlines)
uint32_t RefKind(Obj *self, uint32_t *) { return self->value[4]; }     // slot 8
uint32_t RefId(Obj *self, uint32_t *) { return self->value[5]; }       // slot 18
uint32_t RefCount(Obj *self, uint32_t *) { return self->value[6]; }    // slot 42
uint32_t Answers(Obj *self, uint32_t *) // the lots' slot 25: value[0], value[1], value[0], ...
{
    return self->value[self->value[2]++ & 1];
}
uint32_t Search(Obj *self, uint32_t *args) // mNeighborhood's slot 23 (id, &count, &unused, &found, 1): value[3] says which it writes
{
    Ev(evSearch), Ev(*reinterpret_cast<uint32_t *>(uintptr_t(args[1]))), Ev(*reinterpret_cast<uint8_t *>(uintptr_t(args[2]))),
        Ev(*reinterpret_cast<uint8_t *>(uintptr_t(args[3])));
    if (self->value[3] & 1) *reinterpret_cast<int32_t *>(uintptr_t(args[1])) = int32_t(self->value[0]);
    if (self->value[3] & 2) *reinterpret_cast<uint8_t *>(uintptr_t(args[2])) = uint8_t(self->value[2]);
    if (self->value[3] & 4) *reinterpret_cast<uint8_t *>(uintptr_t(args[3])) = uint8_t(self->value[1]);
    return self->ret[23];
}
uint32_t Outliner(Obj *self, uint32_t *args) // m5c's slot 14 (&rect, width, &name, &out)
{
    const auto *rect = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[3]));
    Ev(evOutliner), Ev(rect[0]), Ev(rect[1]), Ev(rect[2]), Ev(rect[3]);
    Ev(Hash(reinterpret_cast<const cRZString *>(uintptr_t(args[2]))->ToChar()));
    Ev(Norm(*out));
    if (self->value[1] & 1) {
        Obj &made = F(fRef0 + self->value[0] % kRefs);
        ++made.refs;
        *out = P(&made);
    }
    return self->ret[14];
}
uint32_t SpanTile(Obj *, uint32_t *args) // m5c's slot 10 (x, y, height): logged as declared
{
    (void)args;
    return 0;
}
uint32_t Event(Obj *self, uint32_t *args) // the node's slot 7 (id, arg, &event): the colour event's words
{
    const auto *e = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    Ev(evEvent), Ev(e[0]), Ev(e[1]), Ev(e[2]), Ev(e[3]), Ev(e[4]);
    return self->ret[7];
}
uint32_t NoChildren(Obj *, uint32_t *args) // slot 42 (&range): an empty range
{
    std::memset(reinterpret_cast<void *>(uintptr_t(args[0])), 0, 12);
    return args[0];
}
uint32_t LayerName(Obj *, uint32_t *args) { return EvName(args[0]), 0; } // slots 77 / 79 (name)
uint32_t ShapeRange(Obj *, uint32_t *args) // slot 44 (&range, 0, &filter): the three iterators, counted
{
    const auto *filter = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    Ev(evRange), Ev(filter[0]), Ev(filter[1]);
    auto *out = reinterpret_cast<Iter **>(uintptr_t(args[0]));
    for (unsigned i = 0; i < 3; ++i) out[i] = &gIters[i], ++gIters[i].refs;
    return args[0];
}
uint32_t NameQuery(Obj *self, uint32_t *args) { return EvName(args[0]), self->ret[31]; }  // the manager's IsLoaded
uint32_t NameFind(Obj *self, uint32_t *args) { return EvName(args[0]), self->ret[19]; }   // the manager's FindOrLoad
uint32_t Info(Obj *, uint32_t *args) // the manager's GetInfo (&out, index)
{
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    out[0] = 0x1234, out[1] = P(&F(fWorld)), out[2] = 0, out[3] = 7, out[4] = 2;
    Ev(evInfo);
    return args[0];
}
uint32_t CloneName(Obj *, uint32_t *args) { return EvName(args[0]), 0; }                // the clone's SetMaterialName
uint32_t CloneProperty(Obj *, uint32_t *args) { return EvName(args[0]), EvName(args[1]), 0; } // its SetProperty
uint32_t Heights(Obj *self, uint32_t *args) // the part's slot 16 (&heights)
{
    auto *v = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    Ev(Norm(v[0])), Ev(Norm(v[1])), Ev(Norm(v[2]));
    if (gOw.heightsMode == 0) return 0;
    const int32_t count = (gWorld.corner[0] + 1) * (gWorld.corner[1] + 1) + gOw.heightsDelta;
    void *service = *GameAddress<void *>(0x10c95d4);
    auto *block = static_cast<uint32_t *>(
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>((*static_cast<void ***>(service))[3])(service, uint32_t(count) * 4 + 4));
    for (int32_t i = 0; i < count; ++i) block[i] = gOw.heights[i];
    gAllocated.push_back(block);
    v[0] = P(block), v[1] = P(block + count), v[2] = P(block + count + 1);
    return gOw.heightsMode == 1 ? 0 : self->ret[16];
}

void BeginOutlines(uint32_t seedWord)
{
    (void)seedWord;
    BeginSide();
    for (unsigned i = 0; i < kRefs; ++i) {
        Obj &r = F(fRef0 + i);
        r.Set(4, 0u, 0u, &RefSelfPart);
        r.Set(8, 0u, 0u, &RefKind);
        r.Set(18, 0u, 0u, &RefId);
        r.Set(42, 0u, 0u, &RefCount);
        r.Set(10, "xx", 0u, &LotOrigin);
        r.Set(16, 0u);
        r.table[16] = reinterpret_cast<void *>(&FloatSlot16);
        r.Set(29, "dd");
        r.Set(23, 0u); // the lot's rotation (LotCorner, PlaceOnGrid): ret set per side
        r.Values("dddddddp");
    }
    F(fSingleton).Set(9, 0u, 0u);
    F(fSingleton).Set(23, 0u, 0u);
    F(fLots).Set(10, "d");
    F(fLots).Set(22, "dp");
    F(fLots).Set(23, "dd");
    F(fLots).Set(24, "dd");
    F(fLots).Set(25, "dd", 0u, &Answers);
    F(fLots).Values("ddd");
    F(fWorld).Set(14, 0u, &F(fWorldPart));
    F(fWorld).Set(7, 0u, &F(fWorldPart)); // as the material: Clone
    F(fWorldPart).Set(41, 0u);
    F(fWorldPart).Set(10, "x", 0u, &CloneName);
    F(fWorldPart).Set(13, "xx", 0u, &CloneProperty);
    F(fWorldPart).Set(5, "xx", 0u, &FootprintSize); // as the placed lot's part
    F(fWorldPart).Set(16, "x", 0u, &Heights);
    F(fWorldPart).Set(24, "d");
    F(fFamily).Set(24, "d");
    F(fFamily).Set(48, "d"); // as the coloured node
    F(fFamily).Set(7, "ddx", 0u, &Event);
    F(fFamily).Set(42, "x", 0u, &NoChildren);
    F(fFamily).Set(77, "x", 0u, &LayerName);
    F(fFamily).Set(79, "x", 0u, &LayerName);
    F(fFamily).Set(44, "xdx", 0u, &ShapeRange);
    F(fM54).Set(23, "dxxxd", 0u, &Search);
    F(fM54).Values("dddd");
    F(fM5c).Set(14, "xdxx", 0u, &Outliner);
    F(fM5c).Set(10, "ddd", 0u, &SpanTile);
    F(fM5c).Values("dd");
    F(fNode).Set(45, "p");
    F(fNode).Set(46, "p");
    F(fGrid).Set(16, 0u);
    F(fGrid).table[16] = reinterpret_cast<void *>(&FloatSlot16);
    F(fGrid).Set(10, 2u);
    F(fGrid).table[10] = reinterpret_cast<void *>(&GroundAt);
    F(fManager).Set(31, "x", 0u, &NameQuery);
    F(fManager).Set(19, "x", 0u, &NameFind);
    F(fManager).Set(20, "d");
    F(fManager).Set(21, "d");
    F(fManager).Set(33, "xd", 0u, &Info);
    F(fManager).Set(23, "pd");
    std::memset(&gOutString, 0, sizeof(gOutString));
    gOutString.vt = gOutStringVT;
    gOutStringVT[31] = reinterpret_cast<void *>(&OutSprintf);
    gOutStringVT[5] = reinterpret_cast<void *>(&OutToChar);
    gIterVT[1] = reinterpret_cast<void *>(&IterAddRef);
    gIterVT[2] = reinterpret_cast<void *>(&IterRelease);
    gIterVT[4] = reinterpret_cast<void *>(&IterEqual);
    gIterVT[5] = reinterpret_cast<void *>(&IterGet);
    gIterVT[6] = reinterpret_cast<void *>(&IterNext);
    for (unsigned i = 0; i < 3; ++i) gIters[i] = {gIterVT, i + 1, 0};
    gIterPos = 0;
}

enum OutlineOp : unsigned { olUpdate, olUpdate2, olMode, olMode2, olColor, olName, olPlace, olSetMode, kOutlineOps };
const char *const kOutlineOpNames[] = {"update_outline", "update_outline2", "set_outline_mode", "set_outline_mode2",
                                       "shape_color", "name_imposter", "place_on_grid", "set_m38"};
static_assert(sizeof(kOutlineOpNames) / sizeof(kOutlineOpNames[0]) == kOutlineOps);

// The image's outline names (cRZString statics; the unpacked image has their sizes but not their text).
struct OutlineNames {
    static constexpr uint32_t kAt[3] = {0xffb1dc, 0xffb1fc, 0xffb21c};
    uint8_t saved[3][32];
    OutlineNames()
    {
        static const char *const kText[3] = {"lotoutline-res", "lotoutline-com", "lotoutline-dorm"};
        for (unsigned i = 0; i < 3; ++i) {
            std::memcpy(saved[i], GameAddress<void>(kAt[i]), 32);
            GameAddress<cRZString>(kAt[i])->Construct(kText[i]);
        }
    }
    ~OutlineNames()
    {
        for (unsigned i = 0; i < 3; ++i) {
            GameAddress<cRZString>(kAt[i])->Destruct();
            std::memcpy(GameAddress<void>(kAt[i]), saved[i], 32);
        }
    }
};

} // namespace lotimpdisp_test

DIFF_TEST(LotImposterDisplay_Outlines, 0x2b1140)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework)); // the service object (0x14323f -> 0x1427b5)
    globals.Set(0x10cc458, &F(fSg));        // the scene graph system's cache (0x211da3)
    globals.Set(0x10cc288, &F(fSingleton)); // TSGlobals's cache (0x20ddfb)
    globals.Set(0x10f8fcc, &F(fManager));   // GetCachedQueriedObject's cache (0xae8900): the material manager
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
    OutlineNames names;

    auto updateO = ctx.Original<void(__thiscall *)(void *, void *, int32_t, uint32_t)>(0x2b1140);
    auto update2O = ctx.Original<void(__thiscall *)(void *, void *, int32_t, int32_t, uint32_t)>(0x2b1480);
    auto modeO = ctx.Original<void(__thiscall *)(void *, int32_t, uint32_t)>(0x2b17c0);
    auto mode2O = ctx.Original<void(__thiscall *)(void *, int32_t, int32_t, uint32_t)>(0x2b1810);
    auto colorO = ctx.Original<void(__stdcall *)(uint32_t, float, void *)>(0x2b0d30);
    auto nameO = ctx.Original<void(__cdecl *)(const char *, void *)>(0x2af160);
    auto placeO = ctx.Original<bool(__thiscall *)(void *, void *)>(0x2b1c70);
    auto colorOurs = reinterpret_cast<void(__stdcall *)(uint32_t, float, void *)>(&Disp::ShapeColor);

    static const uint32_t kFloats[] = {0, 0x80000000, 0x3f800000, 0xbf800000, 0x3c23d70a, 0x3c23d70b, 0x3c23d709, 0x3ba3d70a,
                                       0x7fc00000, 0xffc00000, 0x7f800000, 0xff800000, 0x00000001, 0x80000001, 0x42c80000,
                                       0x7f7fffff, 0x40000000, 0x3f8147ae};
    constexpr uint32_t kFloatCount = sizeof(kFloats) / sizeof(kFloats[0]);
    static const int32_t kModes[] = {-1, 0, 1, 2, 3, 4, 5, 6, 3, 4};
    static const uint32_t kLotKinds[] = {0, 1, 2, 3, 5, 8, 4, 0xffffffff, 2, 8, 0, 0};
    static const uint32_t kSmall[] = {0, 1, 3, 8, 9, 0xd, 0xfffffff8, 0xffffffff, 0x80000000, 7};
    static const uint32_t kOn[] = {0, 1, 0x80, 0x100, 0xffffff00, 0xffffff01, 1, 0};
    static const char *const kNames[] = {"lotA", "", "imposter_base", "x_imposter"};
    static const int32_t kLotKeys[] = {-5, 0, 3, 7, 100, 0x7fffffff};

    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2b1140u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        auto anyFloat = [&] { return draw(4) ? kFloats[draw(kFloatCount)] : uint32_t(gen()); };
        gWorld = World{};
        const int32_t maxX = int32_t(draw(9)) - 1, maxY = int32_t(draw(9)) - 1;
        for (auto &r : gWorld.rects) {
            if (draw(3)) { // inside the grid mostly
                r[0] = maxX >= 0 ? int32_t(draw(uint32_t(maxX) + 1)) : 0;
                r[1] = maxY >= 0 ? int32_t(draw(uint32_t(maxY) + 1)) : 0;
                r[2] = maxX >= 0 ? int32_t(draw(uint32_t(maxX) + 1)) : 0;
                r[3] = maxY >= 0 ? int32_t(draw(uint32_t(maxY) + 1)) : 0;
            } else {
                for (int32_t &v : r) v = int32_t(draw(12)) - 2;
            }
        }
        gWorld.rotation = draw(6);
        gWorld.corner[0] = int32_t(draw(4)), gWorld.corner[1] = int32_t(draw(4));
        gWorld.corner[2] = int32_t(draw(14)) - 3, gWorld.corner[3] = int32_t(draw(14)) - 3;
        gOw = OutlineWorld{};
        for (uint32_t &h : gOw.heights) h = anyFloat();
        for (uint32_t &g : gOw.ground) g = draw(3) ? gOw.heights[draw(18)] ^ (draw(2) ? draw(4) : 0) : anyFloat();
        static const int32_t kDeltas[] = {0, 0, 0, 0, -1, 1};
        gOw.heightsDelta = kDeltas[draw(6)];
        gOw.heightsMode = draw(8) ? 2 : draw(2);
        // The lots: kinds, ids, counts per reference fake; 8 only when the slot-9 object is there (the original faults
        // on a null one with kind 8 in UpdateOutline's mode 4 and UpdateOutline2's).
        const bool lotsThere = draw(6) != 0;
        uint32_t refWords[kRefs][3];
        for (auto &w : refWords) {
            do w[0] = kLotKinds[draw(12)];
            while (!lotsThere && w[0] == 8);
            w[1] = gen(), w[2] = draw(3) ? draw(3) : uint32_t(-int32_t(draw(2)));
        }
        const uint32_t singletonWorld = draw(5);
        uint32_t lotsRets[4], lotsValues[2], worldWhich = gen(), familyRet = kSmall[draw(10)];
        for (uint32_t &v : lotsRets) v = draw(3) ? kSmall[draw(10)] : draw(2);
        for (uint32_t &v : lotsValues) v = kSmall[draw(10)];
        const bool familyThere = draw(2);
        // UpdateOutline2's extra: often the family's slot-24 answer's boundary (sum 8 and 9), else a small word.
        auto extraOf = [&](uint32_t c) { return (c >> 12 & 1) == 0 ? 8u - familyRet + (c >> 14 & 1) : kSmall[c % 10]; };
        uint32_t m54Words[4] = {kSmall[draw(10)], draw(3) ? draw(2) : 0x100u + draw(2), draw(2), draw(3) ? 7u : draw(8)}, m54Ret = draw(3) ? 1 : 0x100;
        uint32_t m5cWords[2] = {draw(8), draw(4) ? 1u : 0u}, m5cRet = draw(4) ? 1 : draw(2) ? 0 : 0x100;
        uint32_t nodeFeature = draw(2), loaded = draw(3) ? 0 : draw(2) ? 1 : 0x100, findIndex = draw(5);
        uint32_t lotBase = anyFloat(), gridBase = anyFloat(), partFlag = draw(3) ? draw(2) : 0x100, heightsRet = draw(6) ? 1 : 0x100;
        Population pop{};
        for (unsigned m = 0; m < 2; ++m)
            for (unsigned i = draw(m ? 3 : 6); i--;)
                pop.lots[m].push_back({kLotKeys[draw(6)], uint8_t(gen() | 1), uint8_t(draw(kRefs)), uint8_t(gen()), 0});
        pop.members = uint8_t(gen() | 0x1c);
        pop.init = 1, pop.shown = 1, pop.maxX = maxX, pop.maxY = maxY;
        const int32_t startMode = draw(3) ? 0 : kModes[draw(10)];
        std::vector<Step> steps(2 + draw(7));
        for (Step &s : steps) s = {Op(draw(kOutlineOps)), uint32_t(gen()), uint32_t(gen()), uint32_t(gen())};

        std::vector<Blob> outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginOutlines(seed);
            for (unsigned i = 0; i < kRefs; ++i) {
                Obj &r = F(fRef0 + i);
                r.value[4] = refWords[i][0], r.value[5] = refWords[i][1], r.value[6] = refWords[i][2];
                r.value[7] = P(&r);
                r.ret[16] = lotBase;
                // Rotations 0..3 only: with 4+ RotateOffset leaves the tile unwritten and PlaceOnGrid reads its stack garbage.
                r.ret[23] = (gWorld.rotation + i) & 3;
            }
            F(fSingleton).ret[9] = lotsThere ? P(&F(fLots)) : 0;
            F(fSingleton).ret[23] = singletonWorld ? P(&F(fWorld)) : 0;
            F(fLots).ret[10] = familyThere ? P(&F(fFamily)) : 0;
            F(fLots).ret[22] = lotsRets[0], F(fLots).ret[23] = lotsRets[1], F(fLots).ret[24] = lotsRets[2];
            F(fLots).value[0] = lotsValues[0], F(fLots).value[1] = lotsValues[1];
            F(fWorldPart).ret[41] = worldWhich;
            F(fWorldPart).ret[16] = heightsRet;
            F(fWorldPart).ret[24] = partFlag;
            F(fFamily).ret[24] = familyRet;
            F(fFamily).ret[48] = nodeFeature;
            std::memcpy(F(fM54).value, m54Words, sizeof(m54Words));
            F(fM54).ret[23] = m54Ret;
            std::memcpy(F(fM5c).value, m5cWords, sizeof(m5cWords));
            F(fM5c).ret[14] = m5cRet;
            F(fGrid).ret[16] = gridBase;
            F(fManager).ret[31] = loaded;
            F(fManager).ret[19] = findIndex;
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
            std::memset(o, 0xc5, Disp::kSize);
            auto *disp = new (o) Disp();
            Populate(o, pop);
            std::memcpy(o + 0x38, &startMode, 4);
            gEv.clear();

            for (const Step &s : steps) {
                uint32_t result = 0;
                ctx.Mark(kOutlineOpNames[s.op]);
                const int32_t mode = kModes[s.a % 10];
                switch (OutlineOp(s.op)) {
                case olUpdate:
                case olUpdate2: {
                    FillEntry(gEntryA, uint8_t(s.b | 1), uint8_t(s.b >> 8), uint8_t(s.b >> 16), 0);
                    auto *e = reinterpret_cast<LotEntry *>(gEntryA);
                    const uint32_t c = extraOf(s.c);
                    const int32_t limit = int32_t(s.c >> 8) % 5 - 1;
                    if (s.op == olUpdate) {
                        if (side == 0) updateO(o, e, mode, c);
                        else disp->UpdateOutline(e, mode, c);
                    } else {
                        if (side == 0) update2O(o, e, mode, limit, c);
                        else disp->UpdateOutline2(e, mode, limit, c);
                    }
                    EvEntry(gEntryA);
                    break;
                }
                case olMode: {
                    const uint32_t c = kSmall[s.c % 10];
                    if (side == 0) modeO(o, mode, c);
                    else disp->SetOutlineMode(mode, c);
                    break;
                }
                case olMode2: {
                    const uint32_t c = extraOf(s.c);
                    const int32_t limit = int32_t(s.c >> 8) % 5 - 1;
                    const int32_t mode2 = s.b & 1 ? 4 : mode; // mode 4 (the search and its limit) often
                    if (side == 0) mode2O(o, mode2, limit, c);
                    else disp->SetOutlineMode2(mode2, limit, c);
                    break;
                }
                case olColor: {
                    FillEntry(gEntryA, uint8_t(s.b), uint8_t(s.b >> 8), uint8_t(s.b >> 16), 0);
                    void *node = &F(fFamily);
                    std::memcpy(gEntryA + 0xc, &node, 4);
                    static const uint8_t kM2a[] = {0, 1, 0x80, 0};
                    gEntryA[0x2a] = kM2a[s.c % 4];
                    gIterPos = 0, gIterCount = s.c >> 4 & 3;
                    const uint32_t on = kOn[s.a % 8];
                    const float alpha = Bits(s.a & 0x10 ? kFloats[s.a >> 8 & 15] : s.b);
                    if (side == 0) colorO(on, alpha, gEntryA);
                    else colorOurs(on, alpha, gEntryA);
                    EvEntry(gEntryA);
                    for (const Iter &it : gIters) Ev(uint32_t(it.refs));
                    break;
                }
                case olName: {
                    const char *name = kNames[s.b % 4];
                    std::memset(gOutString.text, 0x5e, sizeof(gOutString.text));
                    gOutString.text[sizeof(gOutString.text) - 1] = 0;
                    if (side == 0) nameO(name, &gOutString);
                    else Disp::NameImposter(name, reinterpret_cast<cIGZString *>(&gOutString));
                    Ev(Hash(gOutString.text));
                    break;
                }
                case olPlace: {
                    void *lot = &F(fRef0 + s.b % kRefs);
                    F(fRef0 + s.b % kRefs).value[7] = P(&F(fWorldPart));
                    const size_t allocated = gAllocated.size();
                    result = uint32_t(side == 0 ? placeO(o, &lot) : disp->PlaceOnGrid(reinterpret_cast<cIGZUnknown **>(&lot)));
                    F(fRef0 + s.b % kRefs).value[7] = P(&F(fRef0 + s.b % kRefs));
                    Ev(Norm(P(lot)));
                    Ev(uint32_t(gAllocated.size() - allocated));
                    break;
                }
                case olSetMode: std::memcpy(o + 0x38, &mode, 4); break;
                default: break;
                }
                Blob b = Take(result);
                DumpObject(b, o, false, false);
                DumpContents(b, o);
                CaptureFakes(b);
                CaptureAllocated(b);
                outcome[side].push_back(b);
            }
            disp->~Disp();
            ::operator delete(o);
        }
        bool same = outcome[0].size() == outcome[1].size();
        for (size_t i = 0; i < outcome[0].size() && same; ++i)
            same = Same(ctx, outcome[0][i], outcome[1][i], kOutlineOpNames[steps[i].op], seed);
        if (outcome[0].size() != outcome[1].size()) ctx.Fail("seed %u: step counts differ", seed);
        if (!same) return;
    }
}

// ---- row LT2c2b (lane 261112h): the tunables, Init (face slot 3) and Update (face slot 9) ----
//
// LotImposterDisplay_Update (0x2b3040): a display built by our constructor on both sides and populated as above (map A's
// lots with or without refs[3]), m3d (0, 1, 0x80) and mFadeDistanceSquared (0, 1, 2500, 10000, top-bit words) set, each early exit
// (m3d, mFadeDistanceSquared, a null view) also drawn alone; then the original's Update on one side, ours on the other. Fakes past the
// fixture's 96 slots (VObj, one 160-slot vtable): the camera (slot 69 inside: 0, 1, 0x100; slots 75-78 its bounds, doubles
// through st0: NaN, inf, -0, denormals, values a float cannot hold), the view (slot 140: seven words written, the slot's
// extent), the shapes (slot 0 the detail face: answers 0, 1, 0x100, slot 72 the box: six words), the detail faces (slot
// 89 the level) and the registry (slot 43 the limit, 0 and top-bit words). Stood in on both sides: the ground point
// 0x7ddd30 (three words written), the registry getter 0xaead80, ShapeRefOfNodeOrSubtree 0xaeba70 (a shape or null per
// node) and ShapeColor 0x2b0d30 (LT2c2, verified: logs on's byte, alpha's bits and the entry by key and refs[3]). The box
// test 0x19d340 runs on both sides. One seed in four is the near-one alpha case (fade 10000, the view outside a 600..1000
// camera, boxes at x = -(100 - k 2^-17)), where the inlined 32-ulp compare decides `on`; seeds alternate x87 precision
// (24 and 53 bits). The camera's cell 0x10cc45c is set or empty (the framework hands the camera).
//
// LotImposterDisplay_Init (0x2b1860): ReadTunables (0x2b20f0) and the message-id walk 0x1c0458 stood in (logging);
// TSGlobals's cell 0x10cc288 the singleton fake (slot 6: mNeighborhood's object, slot 11: the grid, null or the member
// already held), mNeighborhood's slots 52 / 53 the grid bounds (top-bit words), the scene graph cell 0x10cc458 set or empty (the
// framework's slot 5 then hands it; its slot 40 m5c's object or null), the settings service's slot 4 logging the
// target, the id, the name's text, size and capacity and the last word. The members already held or not (released by
// the assignments), mInitialised 0 or 1.
//
// LotImposterDisplay_ReadTunables (0x2b20f0): the directory list (0x1d0c60) fills 0-5 paths (short, empty, past the
// small-string limit), PathExists (0x1c1242) answers per call, the ini's GetString (0x9c679f) logs the ini's path, the
// section, the key and the value so far, and writes a scripted text when found (answers 0, 1, 0x100); the ini's
// constructor 0x9c5df3, SetPath, Destruct and ParseDouble run on both sides (each side its own). The value texts give NaN, inf, -0,
// denormals, overflow and junk; the float 0xffae00 starts at a sentinel and is compared after, at both precisions.
namespace lotimpdisp_test {

enum : uint32_t { evV = 0x5400, evGround, evRegistry, evShapeRef, evColor, evTunables, evWalk5, evRegister, evPaths,
                  evExists, evIniGet, evZ };

struct VObj {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t answer; // QI result / inside / level / limit
    VObj *hand;      // what QI hands out
    uint32_t val[7]; // the view's position words, the shape's box
    double bound[4]; // the camera's minX, minY, maxX, maxY
};
void *gVVT[160];
VObj gCam, gView, gShapes[4], gDetails[4], gRegistry;
VObj *gShapeOf[kRefs]; // ShapeRefOfNodeOrSubtree's answer per reference fake

uint32_t __fastcall VQuery(VObj *self, void *, uint32_t iid, void **out)
{
    Ev(evV), Ev(self->id), Ev(0), Ev(iid), Ev(*out == nullptr);
    if (!self->answer) return 0;
    *out = self->hand;
    ++self->hand->refs;
    return self->answer;
}
uint32_t __fastcall VAddRef(VObj *self, void *) { return Ev(evV), Ev(self->id), Ev(1), uint32_t(++self->refs); }
uint32_t __fastcall VRelease(VObj *self, void *) { return Ev(evV), Ev(self->id), Ev(2), uint32_t(--self->refs); }
template <uint32_t S> uint32_t __fastcall VAnswer(VObj *self, void *) { return Ev(evV), Ev(self->id), Ev(S), self->answer; }
uint32_t __fastcall VInside(VObj *self, void *, const uint32_t *point)
{
    Ev(evV), Ev(self->id), Ev(69), Ev(point[0]), Ev(point[1]), Ev(point[2]);
    return self->answer;
}
template <int I> double __fastcall VBound(VObj *self, void *) { return Ev(evV), Ev(self->id), Ev(75 + I), self->bound[I]; }
uint32_t __fastcall VBox(VObj *self, void *, uint32_t *box) // the box's extent: six words
{
    Ev(evV), Ev(self->id), Ev(72);
    for (int i = 0; i < 6; ++i) box[i] = self->val[i];
    return 0;
}
uint32_t __fastcall VPosition(VObj *self, void *, uint32_t *out, uint32_t arg) // the slot's extent: seven words
{
    Ev(evV), Ev(self->id), Ev(140), Ev(arg);
    for (int i = 0; i < 7; ++i) out[i] = self->val[i];
    return 0;
}
int32_t *__cdecl StandGround(int32_t *out, const int32_t *in) // 0x7ddd30: three words
{
    Ev(evGround), Ev(uint32_t(in[0])), Ev(uint32_t(in[1])), Ev(uint32_t(in[2]));
    out[0] = in[0], out[1] = in[1] ^ 0x10, out[2] = in[2] ^ 0x3f800000;
    return out;
}
void *__cdecl StandRegistry() { return Ev(evRegistry), &gRegistry; }
cIGZUnknown *__cdecl StandShapeRef(nGZSceneGraph::cICompositionTreeNode *node)
{
    Ev(evShapeRef), Ev(Norm(P(node)));
    for (unsigned i = 0; i < kRefs; ++i)
        if (P(node) == P(&F(fRef0 + i))) return reinterpret_cast<cIGZUnknown *>(gShapeOf[i]);
    return nullptr;
}
void __stdcall StandColor(uint32_t on, float alpha, LotEntry *entry)
{
    int32_t key;
    std::memcpy(&key, reinterpret_cast<const uint8_t *>(entry) - 4, 4); // the map node's key, before the entry
    Ev(evColor), Ev(on & 0xff), Ev(std::bit_cast<uint32_t>(alpha)), Ev(uint32_t(key)), Ev(Norm(P(entry->refs[3].Get())));
}
uint32_t FrameworkAll(Obj *, uint32_t *a) // the framework's slot 5 (class, iid, &out): settings, scene graph, camera
{
    auto *out = reinterpret_cast<void **>(uintptr_t(a[2]));
    if (a[0] == Disp::kSettingsClass && a[1] == Disp::kSettingsIid) *out = &F(fSettings), ++F(fSettings).refs;
    else if (a[0] == 0x9a353ce8 && a[1] == 0xfa353cdb) *out = &F(fSg), ++F(fSg).refs;
    else if (a[0] == 0x4a037ee3 && a[1] == 0x49ff7d6f) *out = &gCam, ++gCam.refs;
    else return 0;
    return 1;
}
void EvVObjs()
{
    Ev(0xc2c2);
    for (const VObj *v : {&gCam, &gView, &gRegistry}) Ev(uint32_t(v->refs));
    for (const VObj &v : gShapes) Ev(uint32_t(v.refs));
    for (const VObj &v : gDetails) Ev(uint32_t(v.refs));
}

struct UpdateWorld {
    uint8_t m3d;
    uint32_t mFadeDistanceSquared;
    bool view, camCached;
    uint32_t inside, limit;
    double bound[4];
    uint32_t pos[7];
    uint32_t qi[4], level[4];
    uint32_t box[4][6];
    int shapeOf[kRefs]; // -1 null
};
UpdateWorld gUw;

void BeginUpdate()
{
    BeginSide();
    gVVT[0] = reinterpret_cast<void *>(&VQuery);
    gVVT[1] = reinterpret_cast<void *>(&VAddRef);
    gVVT[2] = reinterpret_cast<void *>(&VRelease);
    gVVT[43] = reinterpret_cast<void *>(&VAnswer<43>);
    gVVT[89] = reinterpret_cast<void *>(&VAnswer<89>);
    gVVT[69] = reinterpret_cast<void *>(&VInside);
    gVVT[72] = reinterpret_cast<void *>(&VBox);
    gVVT[75] = reinterpret_cast<void *>(&VBound<0>);
    gVVT[76] = reinterpret_cast<void *>(&VBound<1>);
    gVVT[77] = reinterpret_cast<void *>(&VBound<2>);
    gVVT[78] = reinterpret_cast<void *>(&VBound<3>);
    gVVT[140] = reinterpret_cast<void *>(&VPosition);
    F(fFramework).Set(5, "ddp", 0u, &FrameworkAll);
    gCam = VObj{gVVT, 500, 100, gUw.inside, nullptr, {}, {}};
    std::memcpy(gCam.bound, gUw.bound, sizeof(gCam.bound));
    gView = VObj{gVVT, 501, 100, 0, nullptr, {}, {}};
    std::memcpy(gView.val, gUw.pos, sizeof(gView.val));
    gRegistry = VObj{gVVT, 502, 100, gUw.limit, nullptr, {}, {}};
    for (unsigned i = 0; i < 4; ++i) {
        gDetails[i] = VObj{gVVT, 520 + i, 100, gUw.level[i], nullptr, {}, {}};
        gShapes[i] = VObj{gVVT, 510 + i, 100, gUw.qi[i], &gDetails[i], {}, {}};
        std::memcpy(gShapes[i].val, gUw.box[i], 24);
    }
    for (unsigned i = 0; i < kRefs; ++i) gShapeOf[i] = gUw.shapeOf[i] < 0 ? nullptr : &gShapes[gUw.shapeOf[i]];
    AddRange(&gCam, sizeof(VObj), 0xd5000000u);
    AddRange(&gView, sizeof(VObj), 0xd5010000u);
    AddRange(&gRegistry, sizeof(VObj), 0xd5020000u);
    for (unsigned i = 0; i < 4; ++i) {
        AddRange(&gShapes[i], sizeof(VObj), 0xd5100000u + (i << 16));
        AddRange(&gDetails[i], sizeof(VObj), 0xd5200000u + (i << 16));
    }
}

// ---- ReadTunables' world ----
using PathList = std::list<GZString, GZServiceAllocator<GZString>>;
struct TunablesWorld {
    const char *paths[6];
    const char *values[6];
    uint32_t count, exists, found[6];
};
TunablesWorld gTw;
uint32_t gExistsCall, gGetCall;
const char *TextOfString(const void *s) { return reinterpret_cast<const cRZString *>(s)->ToChar(); }

uint32_t __cdecl StandTunPaths(uint32_t option, uint32_t list, uint32_t c, uint32_t d, uint32_t e)
{
    auto *const paths = reinterpret_cast<PathList *>(uintptr_t(list));
    Ev(evPaths), Ev(option), Ev(c), Ev(d), Ev(e), Ev(uint32_t(paths->size())), Ev(paths->empty());
    for (uint32_t i = 0; i < gTw.count; ++i) paths->push_back(GZString(gTw.paths[i]));
    return 1;
}
bool __cdecl StandTunExists(const cIGZString &path)
{
    const bool yes = (gTw.exists >> (gExistsCall++ & 31) & 1) != 0;
    Ev(evExists), Ev(Hash(TextOfString(&path))), Ev(yes);
    return yes;
}
uint32_t __fastcall StandTunGet(cRZIniFile *self, void *, const cIGZString *section, const cIGZString *key, cIGZString *out)
{
    const uint32_t n = gGetCall++ % 6;
    const uint32_t answer = gTw.found[n];
    Ev(evIniGet), Ev(Hash(self->mPath.ToChar())), Ev(Hash(TextOfString(section))), Ev(Hash(TextOfString(key))),
        Ev(Hash(TextOfString(out))), Ev(self->mLoaded), Ev(answer);
    if (answer & 0xff) reinterpret_cast<cRZString *>(out)->mString = gTw.values[n];
    return answer;
}

// ---- Init's world ----
uint32_t SettingsRegister(Obj *self, uint32_t *a) // the settings service's slot 4 (target, id, &name, last)
{
    const auto *name = reinterpret_cast<const GZString *>(uintptr_t(a[2]));
    Ev(evRegister), Ev(Norm(a[0])), Ev(a[1]), Ev(Hash(name->c_str())), Ev(uint32_t(name->size())),
        Ev(uint32_t(name->capacity())), Ev(a[3]);
    return self->ret[4];
}
void __fastcall StandWalk5(void *self, void *, uint32_t arg, void *obj)
{
    Ev(evWalk5), Ev(Norm(P(self))), Ev(Norm(arg)), Ev(obj == nullptr);
    for (uint32_t id : *reinterpret_cast<std::set<uint32_t> *>(self)) Ev(id);
}
void __cdecl StandTunables() { Ev(evTunables); }

} // namespace lotimpdisp_test

DIFF_TEST(LotImposterDisplay_Update, 0x2b3040)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework));
    globals.Set(0x10cc45c, nullptr); // the camera's cell (set per side)
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
    shape::StandIn ground(0x7ddd30, &worldmath::WithTileValue, &StandGround);
    shape::StandIn registry(0xaead80, &nGZSceneGraph::GetDetailObject, &StandRegistry);
    shape::StandIn shapeRef(0xaeba70, &nGZSceneGraph::ShapeRefOfNodeOrSubtree, &StandShapeRef);
    shape::StandIn color(0x2b0d30, &Disp::ShapeColor, &StandColor);

    auto updateO = ctx.Original<void(__thiscall *)(void *, void *)>(0x2b3040);

    static const uint32_t kFloats[] = {0, 0x80000000, 0x3f800000, 0xbf800000, 0x7fc00000, 0xffc00000, 0x7f800000,
                                       0xff800000, 0x00000001, 0x80000001, 0x7f7fffff, 0x00800000, 0x42c80000, 0x461c4000};
    constexpr uint32_t kFloatCount = sizeof(kFloats) / sizeof(kFloats[0]);
    static const uint32_t kM48[] = {1, 2500, 10000, 0x80000400, 0xffffffff, 0x7fffffff, 3, 10000};
    static const uint32_t kInside[] = {0, 0, 1, 0x100};
    static const uint32_t kQi[] = {0, 1, 0x100, 1};
    static const uint32_t kLevels[] = {0, 1, 2, 3, 0xffffffff, 0x80000000};
    static const uint32_t kLimits[] = {0, 1, 2, 3, 4, 0x80000001};
    static const int32_t kLotKeys[] = {-5, 0, 3, 7, 100, 0x7fffffff};

    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2b3040u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        auto some = [&](float scale) { return std::bit_cast<uint32_t>(float(int32_t(draw(4001)) - 2000) * scale / 16.0f); };
        auto anyFloat = [&](float scale) { return draw(6) ? some(scale) : kFloats[draw(kFloatCount)]; };
        auto anyDouble = [&](float scale) {
            switch (draw(8)) {
            case 0: return double(std::bit_cast<float>(kFloats[draw(kFloatCount)]));
            case 1: return double(std::bit_cast<float>(some(scale))) + double(int32_t(draw(9)) - 4) * 1e-9; // not a float
            case 2: return std::bit_cast<double>(0x7ff4000000000000ull);                                     // a double NaN
            default: return double(std::bit_cast<float>(some(scale)));
            }
        };
        const bool nearOne = draw(4) == 0;
        gUw = UpdateWorld{};
        gUw.m3d = 0, gUw.mFadeDistanceSquared = kM48[draw(8)], gUw.view = true;
        switch (draw(12)) { // the early exits, each alone
        case 0: gUw.m3d = draw(2) ? 1 : 0x80; break;
        case 1: gUw.mFadeDistanceSquared = 0; break;
        case 2: gUw.view = false; break;
        default: break;
        }
        gUw.camCached = draw(3) != 0;
        gUw.limit = kLimits[draw(6)];
        for (unsigned i = 0; i < 4; ++i) gUw.qi[i] = kQi[draw(4)], gUw.level[i] = kLevels[draw(6)];
        for (int &s : gUw.shapeOf) s = draw(5) ? int(draw(4)) : -1;
        if (nearOne) {
            gUw.mFadeDistanceSquared = 10000, gUw.inside = 0;
            gUw.bound[0] = gUw.bound[1] = 600.0, gUw.bound[2] = gUw.bound[3] = 1000.0;
            gUw.pos[0] = 0, gUw.pos[1] = std::bit_cast<uint32_t>(50.0f), gUw.pos[2] = 0;
            for (unsigned i = 3; i < 7; ++i) gUw.pos[i] = gen();
            for (auto &b : gUw.box) {
                const float x = -(100.0f - float(draw(16)) * 0x1p-17f);
                b[0] = b[3] = std::bit_cast<uint32_t>(x);
                b[1] = 0, b[4] = std::bit_cast<uint32_t>(100.0f);
                b[2] = b[5] = draw(4) ? 0 : std::bit_cast<uint32_t>(float(draw(3)) * 0x1p-10f);
            }
        } else {
            gUw.inside = kInside[draw(4)];
            const float scale = draw(3) ? 1.0f : 64.0f;
            for (double &b : gUw.bound) b = anyDouble(scale);
            if (draw(2)) gUw.bound[2] = gUw.bound[0] + std::fabs(gUw.bound[2]), gUw.bound[3] = gUw.bound[1] + std::fabs(gUw.bound[3]);
            for (uint32_t &p : gUw.pos) p = anyFloat(scale);
            if (draw(3) == 0) // the view on a bound exactly (x, y: the min or the max), so the strict compares decide
                for (unsigned k = 0; k < 2; ++k)
                    if (draw(3)) gUw.pos[k] = std::bit_cast<uint32_t>(float(gUw.bound[draw(2) ? k : k + 2]));
            for (auto &b : gUw.box) {
                for (uint32_t &w : b) w = anyFloat(scale);
                if (draw(2)) // ordered, near the view
                    for (unsigned k = 0; k < 3; ++k) {
                        const float lo = std::bit_cast<float>(gUw.pos[k]) - float(draw(40)), hi = lo + float(draw(60));
                        b[k] = std::bit_cast<uint32_t>(lo), b[k + 3] = std::bit_cast<uint32_t>(hi);
                    }
            }
        }
        Population pop{};
        for (unsigned i = 1 + draw(6); i--;)
            pop.lots[0].push_back({kLotKeys[draw(6)], uint8_t(draw(5) ? gen() | 8 : gen() & ~8u), uint8_t(draw(kRefs)), uint8_t(gen()), 0});
        if (draw(3) == 0) pop.lots[1].push_back({kLotKeys[draw(6)], 0x3f, 0, 1, 0});
        pop.members = uint8_t(gen()), pop.init = 0, pop.shown = 1;
        const difftest::X87Pc pc = seed & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginUpdate();
            ctx.Mark(side ? "ours" : "original");
            *GameAddress<void *>(0x10cc45c) = gUw.camCached ? &gCam : nullptr;
            uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
            std::memset(o, 0xc5, Disp::kSize);
            auto *disp = new (o) Disp();
            Populate(o, pop);
            o[0x3d] = gUw.m3d;
            std::memcpy(o + 0x48, &gUw.mFadeDistanceSquared, 4);
            gEv.clear();
            void *view = gUw.view ? &gView : nullptr;
            {
                difftest::X87Precision precision(pc);
                if (side == 0) updateO(o + 8, view);
                else disp->mFace.Update(view);
            }
            Blob b = Take(0);
            DumpObject(b, o, false, false);
            DumpContents(b, o);
            CaptureFakes(b);
            EvVObjs();
            b.insert(b.end(), gEv.begin(), gEv.end());
            gEv.clear();
            b.push_back(Norm(P(*GameAddress<void *>(0x10cc45c))));
            outcome[side] = b;
            disp->~Disp();
            ::operator delete(o);
        }
        if (!Same(ctx, outcome[0], outcome[1], nearOne ? "update (near one)" : "update", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_Init, 0x2b1860)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework));
    globals.Set(0x10cc458, nullptr); // the scene graph service's cell (set per side)
    globals.Set(0x10cc288, &F(fObject)); // TSGlobals's cell: the singleton
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);
    shape::StandIn walk5(0x1c0458, &MessageIdSet::AddNotifications, &StandWalk5);
    shape::StandIn tunables(0x2b20f0, &Disp::ReadTunables, &StandTunables);

    auto initO = ctx.Original<uint32_t(__thiscall *)(void *)>(0x2b1860);

    static const uint32_t kBounds[] = {0, 1, 63, 0x7fffffff, 0x80000000, 0xffffffff, 127, 0x100};
    static const uint32_t kRegisterRets[] = {0, 1, 0x100};

    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2b1860u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        // the singleton's slot 6 (mNeighborhood's object), slot 11 (the grid) and the scene graph's slot 40 (m5c's): the member's
        // usual fake, another, or (the grid, m5c) null
        const unsigned m54Pick = draw(3), gridPick = draw(4), m5cPick = draw(4);
        const uint32_t maxX = draw(3) ? draw(64) : kBounds[draw(8)], maxY = draw(3) ? draw(64) : kBounds[draw(8)];
        const bool sgCached = draw(3) != 0;
        const uint32_t registerRet = kRegisterRets[draw(3)];
        Population pop{};
        for (unsigned i = draw(3); i--;) pop.lots[0].push_back({int32_t(draw(9)), uint8_t(gen()), uint8_t(draw(kRefs)), uint8_t(gen()), 0});
        pop.members = uint8_t(gen());
        pop.init = uint8_t(draw(2)), pop.shown = uint8_t(draw(2));
        pop.maxX = int32_t(gen()), pop.maxY = int32_t(gen());

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            F(fFramework).Set(5, "ddp", 0u, &FrameworkAll);
            F(fSettings).Set(4, "xdxx", registerRet, &SettingsRegister);
            Obj &singleton = F(fObject);
            singleton.Set(6, 0u, m54Pick == 0 ? &F(fM54) : m54Pick == 1 ? &F(fRef0) : &F(fRef0 + 5));
            singleton.Set(11, 0u, gridPick == 0 ? &F(fGrid) : gridPick == 1 ? &F(fRef0 + 1) : gridPick == 2 ? nullptr : &F(fGrid));
            for (Obj *m : {&F(fM54), &F(fRef0), &F(fRef0 + 5)}) m->Set(52, 0u, maxX), m->Set(53, 0u, maxY);
            F(fSg).Set(40, 0u, m5cPick == 0 ? &F(fM5c) : m5cPick == 1 ? &F(fRef0 + 2) : m5cPick == 2 ? nullptr : &F(fM5c));
            *GameAddress<void *>(0x10cc458) = sgCached ? &F(fSg) : nullptr;
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
            std::memset(o, 0xc5, Disp::kSize);
            auto *disp = new (o) Disp();
            Populate(o, pop);
            gEv.clear();
            const uint32_t result = (side == 0 ? initO(o + 8) : uint32_t(disp->mFace.Init())) & 0xff;
            Blob b = Take(result);
            DumpObject(b, o, false, false);
            DumpContents(b, o);
            CaptureFakes(b);
            b.push_back(Norm(P(*GameAddress<void *>(0x10cc458))));
            outcome[side] = b;
            o[0x10] = 0; // the destructor's Shutdown: not under test here
            disp->~Disp();
            ::operator delete(o);
        }
        if (!Same(ctx, outcome[0], outcome[1], "init", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_ReadTunables, 0x2b20f0)
{
    AllocatorScope allocator;
    Globals globals;
    globals.SetWord(0xffae00, 0x5a5a5a5a); // the tunable (restored after the test)
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn paths(0x1d0c60, &appinit::GetAppOptionList, &StandTunPaths);
    shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandTunExists);
    shape::StandIn get(0x9c679f, shape::OurVirtualBody<cRZIniFile>(&cRZIniFile::GetString), &StandTunGet);

    auto readO = ctx.Original<void(__cdecl *)()>(0x2b20f0);

    static const char *const kPaths[] = {"C:\\Tunables\\", "", "x", "D:\\a much longer directory name past fifteen\\",
                                         "E:\\Res\\Config\\"};
    static const char *const kValues[] = {"1.5", "-0", "inf", "1e-40", "1e39", "abc", "", "0.1", "-2.5e-3",
                                          "3.4028235e38", "  7", "1e-50", "nan", "12345678.9", "-1e-45", "0x10"};
    static const uint32_t kFound[] = {0, 1, 0x100, 1, 1};

    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2b20f0u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        gTw = TunablesWorld{};
        gTw.count = draw(6);
        for (auto &p : gTw.paths) p = kPaths[draw(5)];
        for (auto &v : gTw.values) v = kValues[draw(16)];
        for (auto &f : gTw.found) f = kFound[draw(5)];
        gTw.exists = draw(4) ? uint32_t(gen()) : draw(2) ? 0xffffffffu : 0u;
        const difftest::X87Pc pc = seed & 1 ? difftest::X87Pc::Bits24 : difftest::X87Pc::Bits53;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            gExistsCall = 0, gGetCall = 0;
            *GameAddress<uint32_t>(0xffae00) = 0x5a5a5a5a;
            ctx.Mark(side ? "ours" : "original");
            {
                difftest::X87Precision precision(pc);
                if (side == 0) readO();
                else Disp::ReadTunables();
            }
            Ev(evZ), Ev(*GameAddress<uint32_t>(0xffae00));
            Blob b = Take(0);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "read tunables", seed)) return;
    }
}

// LotImposterDisplay_PlaceOnGrid (0x2b1c70, row LT2c2's, its float path drawn on purpose; coordinator add-on for lane
// 261112h): on the Outlines fixture, a lot inside the grid with its heights block of (width + 1) * (depth + 1) floats,
// one of four worlds per seed: the threshold (the lot's base +-0, the ground +-0 or a value, the heights the floats just
// below, at and above 0.01f and their negatives, plus the ground offsets that land the difference there); both NaN
// (the base and the heights NaNs of different payloads and signs, quiet and signalling); the flagged test (the part's
// slot 24 answers for 0x80; the grid base, a height or the ground NaN alone, infinities, equal values); and random. The
// lot's slot 23 (the rotation) answers from a scripted sequence (0..3), a new answer per call. m5c's slot 10 logs (x, y,
// height bits) as declared.
namespace lotimpdisp_test {
uint32_t gRotationSeq, gRotationCalls;
uint32_t RotationSeq(Obj *, uint32_t *) // the lot's slot 23: a new answer (0..3) per call
{
    const uint32_t r = gRotationSeq >> (2 * (gRotationCalls++ & 15)) & 3;
    Ev(0x54f0), Ev(r);
    return r;
}
} // namespace lotimpdisp_test

DIFF_TEST(LotImposterDisplay_PlaceOnGrid, 0x2b1c70)
{
    AllocatorScope allocator;
    Globals globals;
    globals.Set(0x10c9378, &F(fFramework));
    globals.Set(0x10cc458, &F(fSg));
    globals.Set(0x10cc288, &F(fSingleton));
    globals.Set(0x10f8fcc, &F(fManager));
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    shape::StandIn walk6(0x1c081e, &MessageIdSet::RemoveNotifications, &StandWalk6);

    auto placeO = ctx.Original<bool(__thiscall *)(void *, void *)>(0x2b1c70);

    // Around 0.01f (0x3c23d70a, below the double 0.01) and their negatives.
    static const uint32_t kNear[] = {0x3c23d709, 0x3c23d70a, 0x3c23d70b, 0x3c23d708, 0x3c23d70c,
                                     0xbc23d709, 0xbc23d70a, 0xbc23d70b, 0, 0x80000000};
    static const uint32_t kNans[] = {0x7fc00000, 0xffc00000, 0x7fc00001, 0xffc12345, 0x7fa00000, 0xff800001, 0x7fffffff, 0xffbfffff};
    static const uint32_t kEdge[] = {0x7f800000, 0xff800000, 0, 0x80000000, 0x3f800000, 0xbf800000, 0x40000000,
                                     0x7fc00000, 0xffc00001, 0x7fa00000, 0x42c80000, 0x3c23d70b};
    constexpr uint32_t kNearCount = sizeof(kNear) / 4, kNanCount = sizeof(kNans) / 4, kEdgeCount = sizeof(kEdge) / 4;

    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 gen(seed * 7919u + 0x2b1c70u);
        auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
        gWorld = World{};
        for (auto &r : gWorld.rects) r[0] = int32_t(draw(3)), r[1] = int32_t(draw(3)), r[2] = r[0] + int32_t(draw(4)), r[3] = r[1] + int32_t(draw(4));
        gWorld.corner[0] = int32_t(draw(4)), gWorld.corner[1] = int32_t(draw(4));
        gWorld.corner[2] = int32_t(draw(6)), gWorld.corner[3] = int32_t(draw(6));
        gOw = OutlineWorld{};
        gOw.heightsMode = 2;
        uint32_t lotBase = 0, gridBase = gen(), partFlag = draw(2);
        const unsigned world = draw(4);
        switch (world) {
        case 0: { // the threshold
            lotBase = draw(2) ? 0 : 0x80000000;
            const uint32_t g = draw(3) ? (draw(2) ? 0 : 0x80000000) : 0x3f800000;
            for (uint32_t &w : gOw.ground) w = g;
            for (uint32_t &h : gOw.heights) {
                const uint32_t step = kNear[draw(kNearCount)];
                // with the ground 1.0: 1.0 +- the step (the difference then the float step near 1, around 0.01 too)
                h = g ? std::bit_cast<uint32_t>(1.0f + std::bit_cast<float>(step)) : step;
            }
            break;
        }
        case 1: // both NaN
            lotBase = kNans[draw(kNanCount)];
            for (uint32_t &h : gOw.heights) h = kNans[draw(kNanCount)];
            for (uint32_t &w : gOw.ground) w = draw(2) ? kNans[draw(kNanCount)] : kEdge[draw(kEdgeCount)];
            break;
        case 2: { // the flagged test: one of the three NaN alone, infinities, equal values
            partFlag = draw(4) ? 1 : 0x100;
            lotBase = draw(2) ? 0 : kEdge[draw(kEdgeCount)];
            const uint32_t pick[3] = {kEdge[draw(kEdgeCount)], kEdge[draw(kEdgeCount)], kEdge[draw(kEdgeCount)]};
            gridBase = draw(3) ? pick[0] : kNans[draw(kNanCount)];
            for (uint32_t &h : gOw.heights) h = draw(4) ? pick[1] : draw(2) ? kNans[draw(kNanCount)] : gridBase;
            for (uint32_t &w : gOw.ground) w = draw(4) ? pick[2] : draw(2) ? kNans[draw(kNanCount)] : gridBase;
            break;
        }
        default:
            lotBase = kEdge[draw(kEdgeCount)];
            for (uint32_t &h : gOw.heights) h = draw(3) ? kEdge[draw(kEdgeCount)] : uint32_t(gen());
            for (uint32_t &w : gOw.ground) w = draw(3) ? kEdge[draw(kEdgeCount)] : uint32_t(gen());
            break;
        }
        const uint32_t rotationSeq = draw(4) ? uint32_t(gen()) : draw(2) ? 0u : 0xffffffffu;
        const unsigned which = draw(kRefs);
        Population pop{};
        pop.members = uint8_t(gen() | 0x18); // the grid and m5c
        pop.init = 1, pop.shown = 1, pop.maxX = 8, pop.maxY = 8;

        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginOutlines(seed);
            gRotationSeq = rotationSeq, gRotationCalls = 0;
            for (unsigned i = 0; i < kRefs; ++i) {
                Obj &r = F(fRef0 + i);
                r.value[7] = P(&r);
                r.ret[16] = lotBase;
                r.Set(23, 0u, 0u, &RotationSeq);
            }
            F(fWorldPart).ret[16] = 1;
            F(fWorldPart).ret[24] = partFlag;
            F(fGrid).ret[16] = gridBase;
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
            std::memset(o, 0xc5, Disp::kSize);
            auto *disp = new (o) Disp();
            Populate(o, pop);
            gEv.clear();
            void *lot = &F(fRef0 + which);
            F(fRef0 + which).value[7] = P(&F(fWorldPart));
            const size_t allocated = gAllocated.size();
            const uint32_t result =
                uint32_t(side == 0 ? placeO(o, &lot) : disp->PlaceOnGrid(reinterpret_cast<cIGZUnknown **>(&lot))) & 0xff;
            F(fRef0 + which).value[7] = P(&F(fRef0 + which));
            Ev(Norm(P(lot)));
            Ev(uint32_t(gAllocated.size() - allocated));
            Blob b = Take(result);
            DumpObject(b, o, false, false);
            CaptureFakes(b);
            CaptureAllocated(b);
            outcome[side] = b;
            disp->~Disp();
            ::operator delete(o);
        }
        if (!Same(ctx, outcome[0], outcome[1], world == 0 ? "place (threshold)" : world == 1 ? "place (nan)" : world == 2 ? "place (flagged)" : "place", seed)) return;
    }
}

// ---- row LT2c3 (lane 261112h): the node building leaves ----
// MergeShapes 0x3bbbc0, GroupChildren 0x2b1b40 (each side through its own MergeShapes) and SourcedRef::Sync 0x2b1fb0: the
// original at its RVA against ours on fakes. The director framework (fake 0) creates by class: the combiner (or none), the
// group, the flora part, the children's new node (the merge node, or none). The merge node's slot 44 hands a counted
// cursor, begin (or null) and end over 0-4 children; each child's QI hands a shape (its answer with high bits); the shapes'
// slot 98 (past the fixture's table) gives counts around zero. The combiner hands its builder face, takes shapes, gives a
// props list from the allocator service (0-4 entries, short and long names, or an empty block, or nothing); the group
// takes layers (by text) and the part, and hands its shape face or not. The lot node (GroupChildren) has 0-4 children,
// some null, through slots 52 / 42 (the hidden return range) / 46. Compared: the result byte, out, the event log (every
// call in order with its arguments, releases included), every fake's count and words, the props blocks freed.
namespace lotimpdisp_test {
enum : unsigned {
    bFramework = 0, bNode, bCursor, bBegin, bEnd, bKid0, bShapeA = bKid0 + 3, bShapeB, bCombiner, bBuilder, bGroup, bPart,
    bResult, bLot, bMoved0, bOther = bMoved0 + 4, bSource,
};
static_assert(bFramework == 0 && bSource < kFakes);
enum : uint32_t { evBuild = 0x5600, evProps, evLayer, evNames, evCount, evChildren };

struct BuildWorld {
    unsigned iterCount = 0, iterAt = 0; // the merge node's children
    unsigned picks[4] = {};             // which kid each child is
    uint32_t kidAnswer[3] = {}, kidShape[3] = {}, shapeCount[2] = {};
    uint32_t groupAnswer = 0, groupHands = 0;
    bool nullCombiner = false, nullHeld = false;
    unsigned moved = 0;                 // the lot's children left
    uint32_t movedNull = 0;             // bit i: the i-th GetChildren gives null
    unsigned childrenCalls = 0;
    uint32_t listSeed = 0;
    uint32_t highBits = 0;              // the upper bytes of the bool answers
};
BuildWorld gBw;
void *gShapeVT[2][160];

uint32_t BuildCreate(Obj *, uint32_t *a) // the framework's slot 3 (class, iid, &out)
{
    switch (a[0]) {
    case 0xafd79c10: if (!gBw.nullCombiner) HandOutFake(a[2], bCombiner); break;
    case 0x65245517: HandOutFake(a[2], bGroup); break;
    case 0xfc6eb1f7: HandOutFake(a[2], bPart); break;
    case 0xe519c933: if (!gBw.nullHeld) HandOutFake(a[2], bNode); break;
    default: break;
    }
    return 1;
}
uint32_t BuildIterate(Obj *, uint32_t *a) // the merge node's slot 44 (&range, 0, &filter): writes the 12-byte range
{
    auto *words = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    const auto *filter = reinterpret_cast<const uint32_t *>(uintptr_t(a[2]));
    Ev(evBuild), Ev(filter[0]), Ev(filter[1]);
    words[0] = P(&F(bCursor)), ++F(bCursor).refs;
    words[1] = gBw.iterCount & 1 ? P(&F(bBegin)) : 0;
    if (words[1]) ++F(bBegin).refs;
    words[2] = P(&F(bEnd)), ++F(bEnd).refs;
    return 0;
}
uint32_t BuildAtEnd(Obj *, uint32_t *) { return (gBw.iterAt >= gBw.iterCount ? 1u : 0u) | gBw.highBits; }
uint32_t BuildGet(Obj *, uint32_t *) { return P(&F(bKid0 + gBw.picks[gBw.iterAt % 4])); }
uint32_t BuildNext(Obj *, uint32_t *) { return ++gBw.iterAt, 0; }
uint32_t KidShape(Obj *o, uint32_t *a) // a child's QI (iid, &out): hands its shape whatever it answers
{
    HandOutFake(a[1], o->value[1]);
    return o->value[0];
}
uint32_t __fastcall ShapeCount(Obj *self, void *) { return Ev(evCount), Ev(self->id), self->value[0]; }
uint32_t GiveBuilder(Obj *, uint32_t *a) { return HandOutFake(a[1], bBuilder), 1; } // the combiner's QI (iid, &out)
uint32_t GroupFace(Obj *o, uint32_t *a) // the group's QI (iid, out)
{
    if (o->value[1]) HandOutFake(a[1], bResult);
    return o->value[0];
}
uint32_t LayerText(Obj *, uint32_t *a) { return Ev(evLayer), Ev(Hash(Text(a[0]))), 0; }                 // slot 77 (name)
uint32_t PartNames(Obj *, uint32_t *a) { return Ev(evNames), Ev(Hash(Text(a[0]))), Ev(Hash(Text(a[1]))), 0; } // slot 34

const char *const kBuildNames[] = {"", "tree", "fifteen chars!!", "sixteen chars!!!", "a name past fifteen", "another long prop name"};
void FillBuildName(as2::RawString &s, const char *text)
{
    const uint32_t n = uint32_t(std::strlen(text));
    s.mSize = n;
    if (n <= 15) {
        s.mCapacity = 15;
        std::memcpy(s.mBuf, text, n + 1);
        return;
    }
    s.mCapacity = n;
    s.mPtr = static_cast<char *>(as2::AllocateViaAllocatorService(n + 1, 0));
    gAllocated.push_back(s.mPtr);
    AddRange(s.mPtr, n + 1, 0xd6000000u + (uint32_t(gAllocated.size()) << 16));
    std::memcpy(s.mPtr, text, n + 1);
}
uint32_t BuildProps(Obj *, uint32_t *a) // the combiner's slot 5 (&list): writes the 12-byte vector or nothing
{
    std::mt19937 rng(gBw.listSeed);
    auto *list = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(evProps), Ev(list[0]), Ev(list[1]), Ev(list[2]);
    const uint32_t n = rng() % 5;
    if (!n && rng() % 2) return 0;
    const uint32_t bytes = (n ? n : 1) * 0x34;
    auto *block = static_cast<uint8_t *>(as2::AllocateViaAllocatorService(bytes, 0));
    gAllocated.push_back(block);
    AddRange(block, bytes, 0xd6000000u + (uint32_t(gAllocated.size()) << 16));
    std::memset(block, 0xcd, bytes);
    for (uint32_t i = 0; i < n; ++i) {
        auto *e = reinterpret_cast<as2::RawString *>(block + i * 0x34);
        FillBuildName(e[0], kBuildNames[rng() % 6]);
        FillBuildName(e[1], kBuildNames[rng() % 6]);
    }
    list[0] = P(block);
    list[1] = list[2] = P(block + n * 0x34);
    return 0;
}
uint32_t LotHas(Obj *, uint32_t *) { return (gBw.moved ? 1u : 0u) | gBw.highBits; } // slot 52
uint32_t LotChildren(Obj *, uint32_t *a) // slot 42: the 12-byte range through the hidden return pointer
{
    auto *range = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    const unsigned k = gBw.childrenCalls++;
    const uint32_t child = gBw.movedNull >> k & 1 ? 0 : P(&F(bMoved0 + k % 4));
    range[0] = range[1] = child;
    range[2] = 0;
    Ev(evChildren);
    return a[0];
}
uint32_t LotRemove(Obj *, uint32_t *) { return gBw.moved ? --gBw.moved : 0, 0; } // slot 46 (child)

// A world for a seed: `children` draws the lot's children too (GroupChildren).
BuildWorld DrawBuild(std::mt19937 &gen, bool children)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    static const uint32_t kCounts[] = {0, 1, 2, 0xffffffffu, 0x80000000u, 0x100u, 0x7fffffffu};
    static const uint32_t kHigh[] = {0, 0x100, 0xffffff00u, 0x5a5a5a00u};
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0x101, 0xffffff00u};
    BuildWorld w;
    w.iterCount = draw(5);
    for (unsigned &p : w.picks) p = draw(3);
    for (unsigned k = 0; k < 3; ++k) w.kidAnswer[k] = kAnswers[draw(5)], w.kidShape[k] = bShapeA + draw(2);
    for (uint32_t &c : w.shapeCount) c = kCounts[draw(7)];
    w.groupAnswer = kAnswers[draw(5)];
    w.groupHands = draw(3) != 0;
    bool found = false;
    for (unsigned i = 0; i < w.iterCount; ++i)
        found = found || int32_t(w.shapeCount[w.kidShape[w.picks[i % 4]] - bShapeA]) > 0;
    w.nullCombiner = !found && draw(3) == 0; // a missing combiner survives only when nothing is merged
    w.listSeed = uint32_t(gen());
    w.highBits = kHigh[draw(4)];
    if (children) {
        w.moved = draw(5);
        w.movedNull = draw(4) == 0 ? uint32_t(gen()) & 0xf : 0;
        w.nullHeld = !w.moved && draw(3) == 0; // as the combiner: only without children
    }
    return w;
}

void BeginBuild(const BuildWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 14);
    gBw = w;
    F(bFramework).Set(3, "ddp", 0u, &BuildCreate);
    F(bNode).Set(44, "p-p", 0u, &BuildIterate);
    F(bNode).Set(45, "p", 0u);
    F(bCursor).Set(4, "p", 0u, &BuildAtEnd);
    F(bCursor).Set(5, 0, 0u, &BuildGet);
    F(bCursor).Set(6, 0, 0u, &BuildNext);
    for (unsigned k = 0; k < 3; ++k) {
        Obj &kid = F(bKid0 + k);
        kid.Set(0, "dp", 0u, &KidShape);
        kid.value[0] = w.kidAnswer[k], kid.value[1] = w.kidShape[k];
        kid.Values("dd");
    }
    for (unsigned k = 0; k < 2; ++k) {
        Obj &s = F(bShapeA + k);
        s.value[0] = w.shapeCount[k];
        s.Values("d");
        for (unsigned i = 0; i < 160; ++i) gShapeVT[k][i] = i < kSlots ? s.table[i] : nullptr;
        gShapeVT[k][98] = reinterpret_cast<void *>(&ShapeCount);
        s.vt = gShapeVT[k];
    }
    F(bCombiner).Set(0, "dp", 0u, &GiveBuilder);
    F(bCombiner).Set(3, "p", 0u);
    F(bCombiner).Set(4, 0, 0u);
    F(bCombiner).Set(5, "p", 0u, &BuildProps);
    F(bBuilder).Set(34, 0, 0u);
    F(bGroup).Set(0, "dp", 0u, &GroupFace);
    F(bGroup).value[0] = w.groupAnswer, F(bGroup).value[1] = w.groupHands;
    F(bGroup).Values("dd");
    F(bGroup).Set(77, "x", 0u, &LayerText);
    F(bGroup).Set(94, "p", 0u);
    F(bPart).Set(41, "pd", 0u);
    F(bPart).Set(34, "xx", 0u, &PartNames);
    F(bLot).Set(52, 0, 0u, &LotHas);
    F(bLot).Set(42, "x", 0u, &LotChildren);
    F(bLot).Set(46, "p", 0u, &LotRemove);
    F(bLot).Set(45, "p", 0u);
}

Blob EndBuild(uint32_t result)
{
    Ev(gBw.iterAt), Ev(gBw.moved), Ev(gBw.childrenCalls);
    Blob b = Take(result);
    CaptureFakes(b);
    CaptureAllocated(b);
    return b;
}
} // namespace lotimpdisp_test

DIFF_TEST(LotImposterDisplay_MergeShapes, 0x3bbbc0)
{
    AllocatorScope allocator;
    Globals globals;
    auto mergeO = ctx.Original<bool(__cdecl *)(void *, void *)>(0x3bbbc0);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x3bbbc0u);
        const BuildWorld w = DrawBuild(gen, false);
        const unsigned outStart = gen() % 3; // the out word: the sentinel, null, or a fake (overwritten uncounted)
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginBuild(w);
            uint32_t out = outStart == 0 ? 0x5e5e5e5eu : outStart == 1 ? 0u : P(&F(bOther));
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result =
                uint32_t(side == 0 ? mergeO(&F(bNode), &out)
                                   : Disp::MergeShapes(reinterpret_cast<cIGZUnknown *>(&F(bNode)), reinterpret_cast<cIGZUnknown **>(&out))) &
                0xff;
            Ev(NormOut(out));
            outcome[side] = EndBuild(result);
        }
        if (!Same(ctx, outcome[0], outcome[1], "merge", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_GroupChildren, 0x2b1b40)
{
    AllocatorScope allocator;
    Globals globals;
    auto groupO = ctx.Original<void(__cdecl *)(void *)>(0x2b1b40);
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 gen(seed * 40503u + 0x2b1b40u);
        const BuildWorld w = DrawBuild(gen, true);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginBuild(w);
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) groupO(&F(bLot));
            else Disp::GroupChildren(reinterpret_cast<cIGZUnknown *>(&F(bLot)));
            outcome[side] = EndBuild(0);
        }
        if (!Same(ctx, outcome[0], outcome[1], "group", seed)) return;
    }
}

DIFF_TEST(LotImposterDisplay_SourcedRef, 0x2b1fb0)
{
    auto syncO = ctx.Original<void(__thiscall *)(void *)>(0x2b1fb0);
    static const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff00u, 0x101};
    const unsigned kNext[] = {bOther, bResult, kFakes, bSource}; // kFakes: null
    for (uint32_t seed = 0; seed < 5 * 4 * 2; ++seed) {
        const uint32_t answer = kAnswers[seed % 5];
        const unsigned next = kNext[seed / 5 % 4];
        const bool shared = seed / 20 != 0; // the held object is also the source
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            Obj &held = F(shared ? bSource : bOther);
            held.Set(4, "p", answer);
            F(bSource).Set(3, 0, next == kFakes ? 0u : P(&F(next)));
            uint32_t ref[2] = {P(&held), P(&F(bSource))};
            ctx.Mark(side ? "ours" : "original");
            if (side == 0) syncO(ref);
            else reinterpret_cast<nTSSG::SourcedRef *>(ref)->Sync();
            Ev(Norm(ref[0])), Ev(Norm(ref[1]));
            Blob b = Take(0);
            CaptureFakes(b);
            outcome[side] = b;
        }
        if (!Same(ctx, outcome[0], outcome[1], "sync", seed)) return;
    }
}
