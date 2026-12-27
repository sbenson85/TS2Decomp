// Differential tests for rows LT2c4b / LT2c4c of nTSSG::cLotImposterDisplay (lane 261112l, src/sg/cLotImposterDisplayAdd.cpp):
// RefreshLot 0x2aeb80 and AddLot 0x2ae460, each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h, helpers shared in tests/sg_lot_imposter_display_fakes.h).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cLotImposterDisplay.h"
#include "rz/ServiceGetters.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <map>
#include <random>
#include <vector>

namespace lotimpadd_test {

using namespace svcfx;
using namespace lotimpdisp_test;
using nTSSG::cLotImposterDisplay;
using nTSSG::LotEntry;
using Disp = cLotImposterDisplay;

constexpr uint32_t kSgCell = 0x10cc458;
enum : uint32_t {
    evDrop = 0x6200, evEffects, evMake, evGrow, evGridHeight, evGetXf, evSetXf, evPartRelease, evPlace, evRefresh,
    evBuildLot, evOutline, evTerrain, evHolder, evHolderBase, evMapDump, evViewKind, evSecondMap,
};

// The effect names (static cRZStrings the unpacked image has unbuilt): built for the test with distinct texts.
struct EffectNames {
    static constexpr uint32_t kAt[8] = {0x10d8fa8, 0x10d8fc8, 0x10d8fe8, 0x10d9008, 0x10d9048, 0x10d9088, 0x10d90a8, 0xffb23c};
    uint8_t saved[8][32];
    EffectNames()
    {
        static const char *const kText[8] = {"fxNeighborhoodPlumbob", "EP3_NhoodPlumbobNoGlow", "EP3_NhoodSimoleanNoGlow",
                                             "name-9008", "name-9048", "name-9088", "name-90a8", "name-b23c"};
        for (unsigned i = 0; i < 8; ++i) {
            std::memcpy(saved[i], GameAddress<void>(kAt[i]), 32);
            GameAddress<cRZString>(kAt[i])->Construct(kText[i]);
        }
    }
    ~EffectNames()
    {
        for (unsigned i = 0; i < 8; ++i) {
            GameAddress<cRZString>(kAt[i])->Destruct();
            std::memcpy(GameAddress<void>(kAt[i]), saved[i], 32);
        }
    }
};

const int32_t kCoords[] = {0, 1, -1, 5, 123, INT32_MIN, INT32_MAX, 16777217};
const uint32_t kFloats[] = {0x00000000u, 0x80000000u, 0x3fc00000u, 0xc0400000u, 0x7fc00000u, 0xffc00000u, 0x7f800001u,
                            0x7f800000u, 0xff800000u, 0x7f7fffffu, 0xff7fffffu, 0x00000001u, 0x447a0000u};
const uint32_t kBools[] = {0, 1, 0xffffff00u, 0x5a5a5a01u, 0x100u};

// ---- RefreshLot 0x2aeb80 ----

enum : unsigned {
    rApp = 0, rFamilies, rOwners, rLot, rNode, rOldPart, rFamily, rOwner, rRecord, rIts, rLoop0, rLoop1, rLoop2, rGrid,
    rState, rScene, rFrame, rEffects, rPart, rOther,
};
static_assert(rOther < kFakes);
constexpr unsigned kSeq = 6;

struct RefreshWorld {
    bool node, hadPart, effects, frame;
    uint8_t first;            // fake for refs[2..4] (or null)
    int32_t ids[kSeq];        // the lot's slot 18, call by call
    int32_t kinds[kSeq];      // its slot 32
    int32_t rects[2][4];      // its slot 13, first and second call
    uint32_t famSeq[kSeq];    // the families' slot 10, call by call: a fake index or 0 (none)
    uint32_t s12[kSeq];       // the families' slot 12
    uint32_t ownerSeq[kSeq];  // the owners' slot 16 (owner, 1): rRecord or 0
    bool owner, its;
    uint32_t recShort;        // the record's slot 16 (0x3d) (ax meant)
    uint32_t counts[6][2];    // slots 44 / 42 of rFamily, rIts, rLoop0..2, (unused)
    int32_t famCount;         // the lot's slot 42
    int32_t famIds[4];        // its slot 43 (i)
    uint32_t onGrid;          // mGrid's slot 43
    uint32_t heights[2];      // mGrid's slot 11 (st0)
    uint32_t made;            // the effects manager's slot 14
    bool grow;                // the bounds grown at all
    uint32_t box[6];
    uint32_t xf[14];          // what the effect's slot 19 writes
    uint8_t entryBytes[0x28]; // the entry's words +0x18 ..
};
RefreshWorld gRw;
uint8_t *gEntry = nullptr; // the entry (the key at -4)
unsigned gIdAt, gKindAt, gFamAt, gS12At, gOwnerAt, gRectAt, gHeightAt;

uint32_t SeqId(Obj *, uint32_t *) { return uint32_t(gRw.ids[gIdAt < kSeq - 1 ? gIdAt++ : gIdAt]); }
uint32_t SeqKind(Obj *, uint32_t *) { return uint32_t(gRw.kinds[gKindAt < kSeq - 1 ? gKindAt++ : gKindAt]); }
uint32_t SeqFamily(Obj *, uint32_t *)
{
    const uint32_t f = gRw.famSeq[gFamAt < kSeq - 1 ? gFamAt++ : gFamAt];
    return f ? P(&F(f)) : 0u;
}
uint32_t SeqS12(Obj *, uint32_t *) { return gRw.s12[gS12At < kSeq - 1 ? gS12At++ : gS12At]; }
uint32_t SeqOwner(Obj *, uint32_t *)
{
    const uint32_t f = gRw.ownerSeq[gOwnerAt < kSeq - 1 ? gOwnerAt++ : gOwnerAt];
    return f ? P(&F(f)) : 0u;
}
uint32_t LotRect(Obj *, uint32_t *a) // slot 13 (&rect): all four words
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gRw.rects[gRectAt < 1 ? gRectAt++ : gRectAt], 16);
    return 0;
}
uint32_t FamilyAt(Obj *, uint32_t *a) { return uint32_t(gRw.famIds[a[0] & 3]); } // the lot's slot 43 (index)
float __fastcall GridHeight(Obj *, void *, uint32_t x, uint32_t y) // mGrid's slot 11 (x, y), st0
{
    Ev(evGridHeight), Ev(x), Ev(y);
    return Bits(gRw.heights[gHeightAt < 1 ? gHeightAt++ : gHeightAt]);
}
uint32_t MakeEffect(Obj *, uint32_t *a) // the effects manager's slot 14 (name, &out)
{
    Ev(evMake), Ev(Hash(Text(a[0])));
    if (gRw.made & 0xff) HandOutFake(a[1], rPart);
    return gRw.made;
}
uint32_t GetXf(Obj *, uint32_t *a) // the effect's slot 19 (&xf): logged (but the byte at +1), then all of it written
{
    auto *w = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(evGetXf), Ev(w[0] & 0xffff00ffu);
    for (unsigned i = 1; i < 14; ++i) Ev(w[i]);
    std::memcpy(w, gRw.xf, sizeof(gRw.xf));
    return 0;
}
uint32_t SetXf(Obj *, uint32_t *a) // the effect's slot 10 (&xf)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(a[0]));
    Ev(evSetXf);
    for (unsigned i = 0; i < 14; ++i) Ev(w[i]);
    return 0;
}
uint32_t PartRelease(Obj *self, uint32_t *) // the old effect's Release: the entry's refs[5] as it is then
{
    uint32_t live;
    std::memcpy(&live, gEntry + 4 + 0x14, 4);
    Ev(evPartRelease), Ev(Norm(live));
    return uint32_t(--self->refs);
}
uint32_t Counts44(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t Counts42(Obj *self, uint32_t *) { return self->value[1]; }

void __stdcall StandDrop(LotEntry *entry) // 0x2b26d0: logged, refs[5] dropped (null first, as ours and the original's)
{
    Ev(evDrop), Ev(Norm(P(entry)));
    entry->refs[5].Reset();
}
void *__cdecl StandEffects() // 0xb39000
{
    Ev(evEffects);
    return gRw.effects ? &F(rEffects) : nullptr;
}
void __cdecl StandGrow(float *box, int32_t skip, void *frame, void *node) // 0xae7d00: logged, then the box written
{
    Ev(evGrow), Ev(uint32_t(skip)), Ev(Norm(P(frame))), Ev(Norm(P(node)));
    auto *w = reinterpret_cast<uint32_t *>(box);
    for (unsigned i = 0; i < 6; ++i) Ev(w[i]);
    if (gRw.grow) std::memcpy(w, gRw.box, 24);
}

RefreshWorld DrawRefresh(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    RefreshWorld w{};
    w.node = draw(10) != 0;
    w.hadPart = draw(2) != 0;
    w.effects = draw(8) != 0;
    w.frame = draw(4) != 0;
    w.first = uint8_t(draw(3));
    static const int32_t kIds[] = {0, -1, 7, INT32_MIN, INT32_MAX, 42};
    w.ids[0] = kIds[draw(6)];
    for (unsigned i = 1; i < kSeq; ++i) w.ids[i] = draw(4) ? w.ids[0] : kIds[draw(6)];
    static const int32_t kKinds[] = {0, 1, 5, 8, 2, -1, INT32_MIN, 0x100};
    w.kinds[0] = kKinds[draw(8)];
    for (unsigned i = 1; i < kSeq; ++i) w.kinds[i] = draw(3) ? w.kinds[0] : kKinds[draw(draw(2) ? 4 : 8)];
    for (auto &r : w.rects)
        for (int32_t &c : r) c = draw(3) ? int32_t(draw(40)) - 10 : kCoords[draw(8)];
    if (draw(2)) std::memcpy(w.rects[1], w.rects[0], 16);
    static const uint32_t kFamPick[] = {0, rFamily, rLoop0, rLoop1, rLoop2};
    w.famSeq[0] = draw(2) ? rFamily : 0;
    for (unsigned i = 1; i < kSeq; ++i) w.famSeq[i] = kFamPick[draw(5)];
    for (uint32_t &s : w.s12) s = kBools[draw(5)];
    if (draw(2)) w.s12[1] = w.s12[0];
    for (uint32_t &o : w.ownerSeq) o = draw(3) ? rRecord : 0;
    w.owner = draw(5) != 0;
    w.its = draw(4) != 0;
    static const uint32_t kShorts[] = {0, 1, 0xffff, 0x8000, 0x7fff, 0x12340005u, 0xabcd8001u};
    w.recShort = kShorts[draw(7)];
    for (auto &c : w.counts) {
        c[0] = draw(3) ? uint32_t(w.ids[0]) : draw(4);
        c[1] = draw(2) ? c[0] : draw(2) ? c[0] ^ 0x80000000u : draw(4);
    }
    static const int32_t kCounts[] = {0, 1, 2, 3, -1, INT32_MIN};
    w.famCount = kCounts[draw(6)];
    for (int32_t &id : w.famIds) id = draw(2) ? w.ids[0] : kIds[draw(6)];
    w.onGrid = kBools[draw(5)];
    for (uint32_t &h : w.heights) h = draw(2) ? kFloats[draw(13)] : gen();
    w.made = kBools[draw(5)];
    w.grow = draw(5) != 0;
    switch (draw(4)) {
    case 0: // any of the edge values
        for (uint32_t &b : w.box) b = kFloats[draw(13)];
        break;
    case 1: // a box, one axis inverted at times
        for (unsigned i = 0; i < 3; ++i) {
            const float lo = float(int32_t(draw(200)) - 100), hi = lo + float(draw(50));
            w.box[i] = std::bit_cast<uint32_t>(lo), w.box[i + 3] = std::bit_cast<uint32_t>(hi);
        }
        if (draw(2)) {
            const unsigned axis = draw(3);
            std::swap(w.box[axis], w.box[axis + 3]);
            if (w.box[axis] == w.box[axis + 3]) w.box[axis] = std::bit_cast<uint32_t>(Bits(w.box[axis]) + 1.0f);
        }
        break;
    case 2: // one corner word an edge value
        for (unsigned i = 0; i < 3; ++i) w.box[i] = 0, w.box[i + 3] = 0x40000000u;
        w.box[draw(6)] = kFloats[draw(13)];
        break;
    default: // the empty box as it was given
        for (unsigned i = 0; i < 3; ++i) w.box[i] = 0x7f7fffffu, w.box[i + 3] = 0xff7fffffu;
        break;
    }
    for (uint32_t &x : w.xf) x = draw(3) ? kFloats[draw(13)] : gen();
    if (draw(3) == 0) w.xf[0] = (w.xf[0] & 0xff) | 0xffff0000u; // the version about to wrap
    for (uint8_t &b : w.entryBytes) b = uint8_t(gen());
    return w;
}

void BeginRefresh(Globals &globals, const RefreshWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    gRw = w;
    gIdAt = gKindAt = gFamAt = gS12At = gOwnerAt = gRectAt = gHeightAt = 0;
    F(rApp).Set(9, "", P(&F(rFamilies)));
    F(rApp).Set(10, "", P(&F(rOwners)));
    F(rFamilies).Set(10, "d", 0u, &SeqFamily);
    F(rFamilies).Set(11, "d", w.its ? P(&F(rIts)) : 0u);
    F(rFamilies).Set(12, "d", 0u, &SeqS12);
    F(rOwners).Set(16, "pd", 0u, &SeqOwner);
    F(rRecord).Set(16, "d", w.recShort);
    Obj &lot = F(rLot);
    lot.Set(18, "", 0u, &SeqId);
    lot.Set(13, "p", 0u, &LotRect);
    lot.Set(32, "", 0u, &SeqKind);
    lot.Set(33, "", w.owner ? P(&F(rOwner)) : 0u);
    lot.Set(42, "", uint32_t(w.famCount));
    lot.Set(43, "d", 0u, &FamilyAt);
    const unsigned withCounts[] = {rFamily, rIts, rLoop0, rLoop1, rLoop2};
    for (unsigned i = 0; i < 5; ++i) {
        Obj &f = F(withCounts[i]);
        f.value[0] = w.counts[i][0], f.value[1] = w.counts[i][1];
        f.Values("dd");
        f.Set(44, "", 0u, &Counts44);
        f.Set(42, "", 0u, &Counts42);
    }
    F(rGrid).Set(43, "dd", w.onGrid);
    F(rGrid).table[11] = reinterpret_cast<void *>(&GridHeight);
    F(rState).Set(33, "", P(&F(rScene)));
    F(rScene).Set(17, "", w.frame ? P(&F(rFrame)) : 0u);
    F(rEffects).Set(14, "xp", 0u, &MakeEffect);
    F(rPart).Set(3, "d");
    F(rPart).Set(19, "p", 0u, &GetXf);
    F(rPart).Set(10, "p", 0u, &SetXf);
    F(rOldPart).Set(2, "", 0u, &PartRelease);
    globals.Set(kAppCell, &F(rApp));
    globals.Set(kSgCell, &F(rState));
}

uint8_t *MakeDisplay()
{
    uint8_t *o = static_cast<uint8_t *>(::operator new(Disp::kSize));
    std::memset(o, 0xc5, Disp::kSize);
    new (o) Disp();
    return o;
}
void DestroyDisplay(uint8_t *o)
{
    o[0x10] = 0; // not initialised: the destructor's Shutdown does nothing
    reinterpret_cast<Disp *>(o)->~Disp();
    ::operator delete(o);
}
// The display's words: vtables / init (data), map A (head, size), map B, mShown, the ids set (head, size), the rest data,
// the five counted references.
constexpr const char *kDispKinds = "ddddd pdpd d pd ddddddd ppppp";
constexpr const char *kEntryKinds = "pppppp dddddddddd";

uint8_t *MakeEntry(const RefreshWorld &w)
{
    auto *e = static_cast<uint8_t *>(::operator new(0x44));
    const int32_t key = w.ids[0];
    std::memcpy(e, &key, 4);
    void *refs[6] = {&F(rLot), w.node ? &F(rNode) : nullptr, nullptr, nullptr, nullptr, w.hadPart ? &F(rOldPart) : nullptr};
    for (unsigned i = 2; i < 5; ++i) refs[i] = w.first ? &F(rOther) : nullptr;
    std::memcpy(e + 4, refs, sizeof(refs));
    std::memcpy(e + 4 + 0x18, w.entryBytes, sizeof(w.entryBytes));
    AddRange(e, 0x44, 0xe1000000u);
    return e;
}

using RefreshFn = void(__thiscall *)(void *, void *);

} // namespace lotimpadd_test

// RefreshLot 0x2aeb80: an entry (refs[1] the node or null, refs[5] an old effect or null, refs[2..4] a filler or null,
// the other words random) on a display whose mGrid's slot 43 (the centre on the grid) answers 0, 1 or with junk upper
// bytes and whose slot 11 answers a float in st0 (edge values, NaN, infinities, -0, random words). The singleton (cell
// 0x10cc288) gives the families (slot 9) and owners (slot 10). Every getter the original may ask more than once answers
// from its own sequence, call by call (the lot's id (slot 18), kind (slot 32: 0, 1, 5, 8 and others), the families'
// slots 10 / 12, the owners' slot 16), so the calls' number and order are compared through what they return. The
// families' records answer slots 44 / 42 (equal, differing by the top bit or otherwise; 44 the lot's id at times); the
// owner's record's slot 16 a short with junk upper bytes; the lot's slot 42 a family count (0..3, -1, INT_MIN), slot 43 the
// i-th family's id; its slot 13 writes the rectangle (first and second call, around 0 and the int32 edges). The effect
// names are the image's static strings, built for the test (their texts logged by hash at slot 14). Stood in on both
// sides: DropPart 0x2b26d0 (logs, drops refs[5]), GrowByShapeBounds 0xae7d00 (logs the box given, the flag, the frame and
// the node, writes edge values, a box, one axis inverted, or nothing); the effects manager getter 0xb39000 patched (both
// sides call the image's): a fake or null. The effects manager's slot 14 logs the name, hands out the effect and answers
// 0, 1 or junk; the effect's slot 19 logs the transform given (but the byte at +1, stale in the original) and writes all
// of it (the version 0xffff at times), its slot 10 logs it whole; the old effect's Release logs refs[5] as it is then.
// Compared: the call log in order, the entry's 16 words, the display's words, every fake.
DIFF_TEST(LotImposterDisplay_RefreshLot, 0x2aeb80)
{
    using namespace lotimpadd_test;
    const auto original = ctx.Original<RefreshFn>(0x2aeb80);
    const auto ours = reinterpret_cast<RefreshFn>(shape::MemberCode(&Disp::RefreshLot));
    AllocatorScope allocator;
    Globals globals;
    EffectNames names;
    shape::StandIn drop(0x2b26d0, &Disp::DropPart, &StandDrop);
    shape::StandIn grow(0xae7d00, &nGZSceneGraph::GrowByShapeBounds, &StandGrow);
    shape::StandIn effects(0xb39000, &GetCachedEffectsManager, &StandEffects); // ours since lane 261126e: both sides
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2aeb80);
        const RefreshWorld w = DrawRefresh(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginRefresh(globals, w);
            ctx.Mark(side ? "ours" : "original");
            uint8_t *o = MakeDisplay();
            void *grid = &F(rGrid);
            std::memcpy(o + 0x58, &grid, 4);
            AddRange(o, Disp::kSize, 0xd1000000u);
            gEntry = MakeEntry(w);
            (side ? ours : original)(o, gEntry + 4);
            Blob b = Take(0);
            DumpWords(b, gEntry + 4, 0x40, kEntryKinds);
            DumpWords(b, o, Disp::kSize, kDispKinds);
            CaptureFakes(b);
            outcome[side] = b;
            std::memset(o + 0x58, 0, 4);
            DestroyDisplay(o);
            ::operator delete(gEntry);
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "refresh", seed)) return;
    }
}

// ---- AddLot 0x2ae460 ----

namespace lotimpadd_test {

enum : unsigned {
    aApp = 0, aViewMgr, aView, aLot, aPart, aFramework, aHolderBase, aMNode, aState, aScene, aNode, aShadow, aTree,
    aOld0, aOld1, aOld2, aMade, aOther,
};
static_assert(aOther < kFakes);

struct PreEntry {
    int32_t key;
    bool inA, inB;
    uint8_t refs, first; // bit i: refs[i] holds fake aOld0 + (first + i) % 3
    uint8_t bytes[0x28];
};
struct AddWorld {
    int32_t ids[kSeq];  // the lot's slot 18, call by call
    bool part;          // the lot's slot 4
    uint32_t partTakes; // the part's slot 24 (0x10)
    bool viewCell;      // the slot-23 cache set (else the singleton's slot 23 gives it)
    bool view;          // the view manager's slot 9
    int32_t viewKind;   // the view's slot 32
    int32_t viewId;     // its slot 36
    uint32_t built;     // BuildLot's eax
    bool bNode, bShadow, bTree;
    int32_t bWords[2];  // m18, m1c BuildLot writes
    uint8_t bBytes[3];  // m20, m21, m29
    int32_t bTurn;      // m24
    bool holder;        // the framework makes the data holder
    bool mNode, made;   // mNode before; the framework's node made
    uint8_t shown, m3d;
    int32_t m38, maxX, maxY;
    int32_t m24;        // the lot's slot 22
    int32_t rect[4];    // its slot 12
    std::vector<PreEntry> pre;
};
AddWorld gAw;
unsigned gAddIdAt;
uint8_t *gAddDisplay = nullptr;

// The lot's data holder: a vtable (slots 0 / 2) and a virtual base pointer at +4 (its table's word 1 the base's offset).
struct Holder {
    void **vt;
    const int32_t *vbptr;
};
Holder gHolder;
int32_t gVbtable[2];
void *gHolderVT[4];
uint32_t __fastcall HolderName(Holder *self, void *, const char *name) // slot 0 (name)
{
    Ev(evHolder), Ev(0), Ev(self == &gHolder), Ev(Hash(name));
    return 0x5a5a5a5a;
}
uint32_t __fastcall HolderId(Holder *self, void *, const char *name, int32_t id) // slot 2 (name, id)
{
    Ev(evHolder), Ev(2), Ev(self == &gHolder), Ev(Hash(name)), Ev(uint32_t(id));
    return 0x5a5a5a5a;
}

uint32_t AddSeqId(Obj *, uint32_t *) { return uint32_t(gAw.ids[gAddIdAt < kSeq - 1 ? gAddIdAt++ : gAddIdAt]); }
uint32_t AddRect(Obj *, uint32_t *a) // the lot's slot 12 (&rect): all four words
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gAw.rect, 16);
    return 0;
}
uint32_t FrameworkMake(Obj *, uint32_t *a) // the framework's slot 3 (class, iid, &out)
{
    if (a[0] == 0x6a836d56u) {
        if (gAw.holder) *reinterpret_cast<void **>(uintptr_t(a[2])) = &gHolder;
    } else if (gAw.made) {
        HandOutFake(a[2], aMade);
    }
    return 1;
}

// Whether map A (0) / B (1) held the key before the call: entries the call adds carry the original's stale words.
bool PreIn(unsigned map, int32_t key)
{
    for (const PreEntry &p : gAw.pre)
        if (p.key == key && (map ? p.inB : p.inA)) return true;
    return false;
}
// An entry's 16 words; for one the call made (`stale`), not mKeptRect (+0x2c .. +0x3b) nor the padding bytes (+0x22, +0x23,
// +0x2b, +0x3e, +0x3f): the original's local leaves them as its stack held them (ours zeroes them; see AddLot).
void EvEntryWords(Blob &b, const void *entry, bool stale)
{
    const auto *w = static_cast<const uint32_t *>(entry);
    for (unsigned i = 0; i < 6; ++i) b.push_back(Norm(w[i]));
    for (unsigned i = 6; i < 16; ++i) {
        if (stale && i >= 11 && i <= 14) continue;
        uint32_t v = w[i];
        if (stale && (i == 8 || i == 15)) v &= 0xffffu;
        if (stale && i == 10) v &= 0xffffffu;
        b.push_back(v);
    }
}
void EvAddEntry(const void *entry) // a map A entry handed to a stand-in: its key and words
{
    const int32_t key = *reinterpret_cast<const int32_t *>(static_cast<const uint8_t *>(entry) - 4);
    Ev(uint32_t(key));
    EvEntryWords(gEv, entry, !PreIn(0, key));
}

bool __fastcall StandBuildLot(void *self, void *, void *lot, LotEntry *entry) // 0x2af4d0
{
    Ev(evBuildLot), Ev(Norm(P(self))), Ev(Norm(P(lot))), Ev(Norm(P(entry)));
    EvEntryWords(gEv, entry, true);
    auto give = [&](unsigned i, bool on, unsigned fake) {
        entry->refs[i].Reset();
        if (on) HandOutFake(P(entry->refs[i].Address()), fake);
    };
    give(0, true, aLot);
    give(1, gAw.bNode, aNode);
    give(2, gAw.bShadow, aShadow);
    give(3, gAw.bTree, aTree);
    give(4, false, 0);
    entry->mOriginX = gAw.bWords[0], entry->mOriginY = gAw.bWords[1];
    entry->m20 = gAw.bBytes[0], entry->m21 = gAw.bBytes[1], entry->mHasImposter = gAw.bBytes[2];
    entry->m24 = gAw.bTurn;
    uint32_t result = gAw.built;
    bool out;
    std::memcpy(&out, &result, 1);
    return out;
}
void __fastcall StandOutline2(void *self, void *, LotEntry *entry, int32_t mode, int32_t limit, uint32_t extra) // 0x2b1480
{
    Ev(evOutline), Ev(Norm(P(self))), Ev(Norm(P(entry))), Ev(uint32_t(mode)), Ev(uint32_t(limit)), Ev(extra);
    EvEntryWords(gEv, entry, true);
}
void __fastcall StandPlace(void *self, void *, LotEntry *entry) { Ev(evPlace), Ev(Norm(P(self))), EvAddEntry(entry); } // 0x2b27e0
void __fastcall StandRefresh(void *self, void *, LotEntry *entry) { Ev(evRefresh), Ev(Norm(P(self))), EvAddEntry(entry); } // 0x2aeb80
void __fastcall StandTerrain(void *self, void *, LotEntry *entry, const int32_t *place) // 0x2b2da0
{
    Ev(evTerrain), Ev(Norm(P(self))), EvAddEntry(entry);
    for (unsigned i = 0; i < 4; ++i) Ev(uint32_t(place[i]));
}

// Both maps node by node: size, the head's links as keys, then each node's key, colour, links (0xbead the head) and words.
void DumpBothMaps(Blob &b, uint8_t *o)
{
    for (unsigned m = 0; m < 2; ++m) {
        auto &map = *reinterpret_cast<nTSSG::LotEntryMap *>(o + (m ? 0x1c : 0x14));
        const auto head = map.end()._Ptr;
        auto keyOf = [&](decltype(head) n) { return n == head ? 0xbeadu : uint32_t(n->_Myval.first); };
        b.push_back(evMapDump), b.push_back(m), b.push_back(uint32_t(map.size()));
        b.push_back(keyOf(head->_Left)), b.push_back(keyOf(head->_Right)), b.push_back(keyOf(head->_Parent));
        for (auto it = map.begin(); it != map.end(); ++it) {
            const auto n = it._Ptr;
            b.push_back(uint32_t(n->_Myval.first)), b.push_back(n->_Color), b.push_back(n->_Isnil);
            b.push_back(keyOf(n->_Left)), b.push_back(keyOf(n->_Right)), b.push_back(keyOf(n->_Parent));
            EvEntryWords(b, &n->_Myval.second, !PreIn(m, n->_Myval.first));
        }
    }
}

AddWorld DrawAdd(std::mt19937 &gen)
{
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    AddWorld w{};
    static const int32_t kIds[] = {0, -1, 7, INT32_MIN, INT32_MAX, 42};
    w.ids[0] = kIds[draw(6)];
    for (unsigned i = 1; i < kSeq; ++i) w.ids[i] = draw(4) ? w.ids[0] : kIds[draw(6)];
    w.part = draw(3) != 0;
    w.partTakes = draw(3) ? 0u : kBools[draw(5)];
    w.viewCell = draw(4) != 0;
    w.view = draw(3) != 0;
    w.viewKind = draw(3) ? 9 : int32_t(draw(2) ? 8 : 0x109);
    w.viewId = draw(3) ? kIds[draw(6)] : w.ids[draw(3)];
    w.built = draw(5) ? 1u : kBools[draw(5)];
    // BuildLot succeeds only with refs[1] (the node; neither AddLot checks it), and fails with or without it.
    w.bNode = (w.built & 0xff) != 0 || draw(2) != 0, w.bShadow = draw(2) != 0, w.bTree = draw(2) != 0;
    w.bWords[0] = kCoords[draw(8)], w.bWords[1] = kCoords[draw(8)];
    static const uint8_t kBytes[] = {0, 1, 0x80};
    for (uint8_t &by : w.bBytes) by = kBytes[draw(3)];
    w.bTurn = int32_t(gen());
    w.holder = draw(4) != 0;
    w.mNode = draw(2) != 0, w.made = draw(4) != 0;
    w.shown = kBytes[draw(3)], w.m3d = kBytes[draw(3)];
    w.m38 = int32_t(draw(6)) - 1;
    static const int32_t kMax[] = {0, 5, 64, -1, INT32_MAX};
    w.maxX = kMax[draw(5)], w.maxY = kMax[draw(5)];
    w.m24 = int32_t(gen());
    for (int32_t &c : w.rect) c = draw(3) ? int32_t(draw(70)) - 3 : kCoords[draw(8)];
    if (draw(3) == 0) w.rect[0] = w.maxX, w.rect[1] = w.maxY, w.rect[2] = int32_t(uint32_t(w.maxX) + draw(2)), w.rect[3] = w.maxY;
    const int32_t keys[] = {w.ids[0], int32_t(uint32_t(w.ids[0]) - 1), int32_t(uint32_t(w.ids[0]) + 1), INT32_MIN, INT32_MAX, 0};
    w.pre.resize(draw(5));
    for (PreEntry &p : w.pre) {
        p.key = keys[draw(6)];
        p.inA = draw(3) != 0, p.inB = draw(3) != 0;
        p.refs = uint8_t(gen()), p.first = uint8_t(draw(3));
        for (uint8_t &by : p.bytes) by = uint8_t(gen());
    }
    return w;
}

uint8_t *BeginAdd(Globals &globals, const AddWorld &w)
{
    ResetAll();
    gEv.reserve(1 << 12);
    gAw = w;
    gAddIdAt = 0;
    gFrameworkIndex = aFramework;
    F(aApp).Set(23, "", P(&F(aViewMgr)));
    F(aViewMgr).Set(9, "", w.view ? P(&F(aView)) : 0u);
    F(aView).Set(32, "", uint32_t(w.viewKind));
    F(aView).Set(36, "", uint32_t(w.viewId));
    Obj &lot = F(aLot);
    lot.Set(18, "", 0u, &AddSeqId);
    lot.Set(4, "", w.part ? P(&F(aPart)) : 0u);
    lot.Set(22, "", uint32_t(w.m24));
    lot.Set(12, "p", 0u, &AddRect);
    F(aPart).Set(24, "d", w.partTakes);
    F(aFramework).Set(3, "ddp", 0u, &FrameworkMake);
    F(aNode).Set(22, "p");
    F(aMNode).Set(45, "p");
    F(aMade).Set(45, "p");
    F(aState).Set(33, "", P(&F(aScene)));
    F(aScene).Set(8, "pd");
    gHolderVT[0] = reinterpret_cast<void *>(&HolderName);
    gHolderVT[2] = reinterpret_cast<void *>(&HolderId);
    gHolder.vt = gHolderVT;
    gHolder.vbptr = gVbtable;
    gVbtable[0] = 0;
    // The virtual base: a fake (its offset from the holder's +4 in the table's word 1).
    gVbtable[1] = int32_t(P(&F(aHolderBase)) - P(&gHolder.vbptr));
    globals.Set(kAppCell, &F(aApp));
    globals.Set(kSgCell, &F(aState));
    globals.Set(kSlot23Cache, w.viewCell ? &F(aViewMgr) : nullptr);

    uint8_t *o = MakeDisplay();
    o[0x24] = w.shown;
    o[0x3d] = w.m3d;
    std::memcpy(o + 0x30, &w.maxX, 4);
    std::memcpy(o + 0x34, &w.maxY, 4);
    std::memcpy(o + 0x38, &w.m38, 4);
    void *node = w.mNode ? &F(aMNode) : nullptr;
    std::memcpy(o + 0x50, &node, 4);
    for (const PreEntry &p : w.pre)
        for (unsigned m = 0; m < 2; ++m) {
            if (!(m ? p.inB : p.inA)) continue;
            auto &map = *reinterpret_cast<nTSSG::LotEntryMap *>(o + (m ? 0x1c : 0x14));
            if (map.count(p.key)) continue;
            auto *e = reinterpret_cast<uint8_t *>(&map[p.key]);
            for (uint32_t i = 0; i < 6; ++i) {
                void *ref = p.refs >> i & 1 ? &F(aOld0 + (p.first + i) % 3) : nullptr;
                std::memcpy(e + 4 * i, &ref, 4);
            }
            std::memcpy(e + 0x18, p.bytes, sizeof(p.bytes));
        }
    AddRange(o, Disp::kSize, 0xd1000000u);
    gAddDisplay = o;
    return o;
}

using AddFn = uint32_t(__thiscall *)(void *, void *);

} // namespace lotimpadd_test

// AddLot 0x2ae460: a display (maps A and B holding 0-4 entries, keys the lot's, next to it, INT_MIN / INT_MAX or 0, in
// either or both; mNode a fake or null; mShown / m3d 0, 1 or 0x80; m38; the grid's extent 0, 5, 64, -1 or INT_MAX) given a
// lot. The lot's id (slot 18) answers from a sequence, call by call; its part (slot 4, or none) takes slot 24 (0x10) or
// not (junk upper bytes); the slot-23 view manager (the cache 0x10cc2a8, or the singleton's slot 23 when it is empty)
// gives a view or none (slot 9), of kind 9 or others (slot 32) showing an id (slot 36: the lot's at times). Stood in on
// both sides: BuildLot 0x2af4d0 (logs the entry as given, writes refs[0..4], m18 / m1c / m20 / m21 / m24 / m29, answers
// 1, 0 or with junk upper bytes), UpdateOutline2 0x2b1480, PlaceLot 0x2b27e0, RefreshLot 0x2aeb80, BuildLotTerrain
// 0x2b2da0 (each logs the entry's key and words, the terrain's place too). The framework (director slot 12) makes the
// data holder (class 0x6a836d56: a vtable whose slots 0 / 2 log the names by hash and the id, its virtual base a fake) or
// none, and mNode (0x65246462) or none; the state service's scene (cell 0x10cc458, slot 33) takes mNode (slot 8). The
// lot's slot 12 writes the rectangle (on and off the grid's edges); InGrid 0x2b1a70 runs for real. Entries the call
// makes are compared without mKeptRect and the padding bytes (the original's local leaves them stale). Compared: the result's
// low byte, the call log in order (the counted references' AddRef / Release order), both maps node by node, the
// display's words, every fake.
DIFF_TEST(LotImposterDisplay_AddLot, 0x2ae460)
{
    using namespace lotimpadd_test;
    const auto original = ctx.Original<AddFn>(0x2ae460);
    const auto ours = reinterpret_cast<AddFn>(shape::MemberCode(&Disp::AddLot));
    AllocatorScope allocator;
    Globals globals;
    shape::StandIn build(0x2af4d0, &Disp::BuildLot, &StandBuildLot);
    shape::StandIn outline(0x2b1480, &Disp::UpdateOutline2, &StandOutline2);
    shape::StandIn place(0x2b27e0, &Disp::PlaceLot, &StandPlace);
    shape::StandIn refresh(0x2aeb80, &Disp::RefreshLot, &StandRefresh);
    shape::StandIn terrain(0x2b2da0, &Disp::BuildLotTerrain, &StandTerrain);
    for (uint32_t seed = 0; seed < 12000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0x2ae460);
        const AddWorld w = DrawAdd(gen);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t *o = BeginAdd(globals, w);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = (side ? ours : original)(o, &F(aLot));
            Blob b = Take(result & 0xff);
            DumpWords(b, o, Disp::kSize, kDispKinds);
            DumpBothMaps(b, o);
            CaptureFakes(b);
            outcome[side] = b;
            DestroyDisplay(o);
        }
        ++ctx.cases;
        if (!Same(ctx, outcome[0], outcome[1], "add", seed)) return;
    }
}
