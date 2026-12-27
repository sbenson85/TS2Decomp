// Differential tests of nTSSG::cObject's side faces (lane 261125k, cObject G2; src/sg/cObjectFaces.h): each body called
// at its RVA against our adapter, on a cObject-shaped block (0x14c bytes, the vbptr at +4 whose third vbtable entry
// leads to a cIObject face fake) and a small tree of node fakes under that face.
//
//   SG_ObjectFaces_GetLuminance        0x25d600  illumination 3
//   SG_ObjectFaces_GetSampleLuminance  0x259a70  illumination 4
//   SG_ObjectFaces_GetFacing           0x25b700  spatial 3
//   SG_ObjectFaces_GetNodePosition     0x267200  spatial 4
//   SG_ObjectFaces_GetNodeFacing       0x267130  spatial 5
//   SG_ObjectFaces_HasPostTransform    0x259350  spatial 7
//   SG_ObjectFaces_GetFootprint        0x25b950  spatial 6 (lane 261125r; its fixture in its own section below)
//
// The cIObject face (id 100) and its tree (ids 101-108): random links, tags from a pool ("post_trans" in two cases among
// them), transform interface answers (QueryInterface, counted), flags, and a random world transform per fake (slot 54,
// a unit quaternion and a position). Slot 91 FindNamedNode answers, per name of the pool, null or one of the fakes drawn
// for the seed (the null name: the face itself, as the real body does).
//
// The lighting bodies: the scene graph system's cached cell 0x10cc458 either holds a system fake already or is empty,
// when the framework (its cell 0x10c9378) slot 5 hands the system out counted. The system's slot 49 answers a lighting
// manager fake whose slots 34 / 35 log their argument and return a drawn float (ST0). The cell, counts and the float
// returned are noted.
//
// Not covered: a framework that answers no system (both sides then call through null), FindNamedNode answers that are
// not nodes of the object (the bodies treat any node alike). GetSampleLuminance's index is passed sign-extended, as an
// int16 argument is pushed (the original forwards the stack word as it is; its consumer reads 16 bits).
#include "code_patch.h"
#include "sgfx.h"

#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cObjectFaces.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <climits>
#include <cstdlib>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::object_faces::cObjectFaceAdapters;
using A = cObjectFaceAdapters;
using cPosition = nTSSG::cISpatialDataSource::cPosition;

// The cIObject face and the tree's nodes: cIBoundedNode's node slots (sgfx), the rest unsettled but 91.
constexpr unsigned kObjectSlotCount = 135;
constexpr std::array<Slot, kObjectSlotCount> ObjectSlots()
{
    std::array<Slot, kObjectSlotCount> r{};
    for (unsigned i = 0; i < 61; ++i) r[i] = sgfx::kNodeSlots[i];
    for (unsigned i = 61; i < kObjectSlotCount; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[91] = {1, Ret::Int, true, "FindNamedNode", "s"};
    return r;
}
constexpr auto kObjectSlots = ObjectSlots();
constexpr drawfx::Iface kObjectFace{"ObjectFace", kObjectSlotCount, kObjectSlots.data()};

constexpr unsigned kSystemSlotCount = 50;
constexpr std::array<Slot, kSystemSlotCount> SystemSlots()
{
    std::array<Slot, kSystemSlotCount> r{};
    for (unsigned i = 0; i < kSystemSlotCount; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[0] = {2, Ret::Int, true, "QueryInterface", "ui"};
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[49] = {0, Ret::Int, true, "GetLightingManager", ""};
    return r;
}
constexpr auto kSystemSlots = SystemSlots();
constexpr drawfx::Iface kSystem{"SgSystem", kSystemSlotCount, kSystemSlots.data()};

constexpr unsigned kLightingSlotCount = 36;
constexpr std::array<Slot, kLightingSlotCount> LightingSlots()
{
    std::array<Slot, kLightingSlotCount> r{};
    for (unsigned i = 0; i < kLightingSlotCount; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[34] = {1, Ret::Float, true, "Luminance", "u"};
    r[35] = {1, Ret::Float, true, "SampleLuminance", "u"};
    return r;
}
constexpr auto kLightingSlots = LightingSlots();
constexpr drawfx::Iface kLighting{"LightingManager", kLightingSlotCount, kLightingSlots.data()};

constexpr Slot kFrameworkSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ui"}, {0, Ret::Int, true, "AddRef", ""}, {0, Ret::Int, true, "Release", ""},
    {0, Ret::Int, false, "", ""}, {0, Ret::Int, false, "", ""},
    {3, Ret::Int, true, "GetSystemService", "uui"}, // 5
};
constexpr drawfx::Iface kFramework{"Framework", 6, kFrameworkSlots};

constexpr uint32_t kStateCell = 0x10cc458, kFrameworkCell = 0x10c9378;
constexpr uint32_t kStateService = 0x9a353ce8, kStateIid = 0xfa353cdb;

const char *const kTags[] = {"post_trans", "POST_Trans", "bone", "root", "", nullptr};
const char *const kNames[] = {"post_trans", "bone", "ROOT", "none", "", nullptr};
constexpr unsigned kNameCount = 6;

enum : unsigned { kFlags, kFirstChild, kNext, kLastChild, kTag, kQi };
constexpr unsigned kMaxNodes = 9; // the face and up to 8 nodes

struct World {
    alignas(8) uint8_t object[0x14c];
    int32_t vbtable[3];
    Fake nodes[kMaxNodes]; // nodes[0] is the object's cIObject face
    unsigned count;
    float world[kMaxNodes][7];
    Fake *answer[kNameCount]; // FindNamedNode per name
    Fake system, lighting, framework;
} gw;

unsigned IndexOf(const Fake &f) { return f.id - 100; }

uint32_t TestFlag(Fake &f, const uint32_t *a) { return (f.value[kFlags] >> (a[0] & 31)) & 1; }
template <unsigned W> uint32_t Word(Fake &f, const uint32_t *) { return f.value[W]; }
uint32_t Children(Fake &f, const uint32_t *a)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    out[0] = out[1] = f.value[kFirstChild];
    out[2] = 0;
    return a[0];
}
uint32_t Query(Fake &f, const uint32_t *a)
{
    if (a[0] != nGZSceneGraph::cITransformNode::kIid || !f.value[kQi]) return 0;
    ++f.refs;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = drawfx::P(&f);
    return 1;
}
uint32_t WorldTransform(Fake &f, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gw.world[IndexOf(f)], sizeof gw.world[0]);
    return a[0];
}
uint32_t FindNamed(Fake &f, const uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[0]));
    if (!name) return drawfx::P(&f);
    for (unsigned i = 0; i < kNameCount; ++i)
        if (kNames[i] == name) return drawfx::P(gw.answer[i]);
    return 0;
}
uint32_t GetSystemService(Fake &, const uint32_t *a)
{
    if (a[0] != kStateService || a[1] != kStateIid) return 0;
    ++gw.system.refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = &gw.system;
    return 1;
}

template <const drawfx::Iface &I> void BuildWith(uint32_t seed, drawfx::Cells &cells)
{
    std::mt19937 rng(seed * 2654435761u + 5u);
    gw.count = 1 + rng() % (kMaxNodes - 1) + 1;
    std::memset(gw.object, 0xcd, sizeof gw.object);
    for (unsigned i = 0; i < gw.count; ++i) {
        Fake &n = gw.nodes[i];
        n.Reset<I>(100 + i);
        n.On(0, &Query);
        n.On(26, &Word<kTag>);
        n.On(37, &Word<kNext>);
        n.On(38, &Word<kNext>);
        n.On(41, &Children);
        n.On(42, &Children);
        n.On(48, &TestFlag);
        n.On(54, &WorldTransform);
        n.On(91, &FindNamed);
        n.value[kFlags] = rng() & 0xffff;
        n.value[kTag] = drawfx::P(kTags[rng() % 6]);
        n.value[kQi] = rng() % 4 != 0;
        if (i == 0) continue;
        Fake &parent = gw.nodes[rng() % i];
        if (parent.value[kLastChild])
            reinterpret_cast<Fake *>(uintptr_t(parent.value[kLastChild]))->value[kNext] = drawfx::P(&n);
        else
            parent.value[kFirstChild] = drawfx::P(&n);
        parent.value[kLastChild] = drawfx::P(&n);
    }
    for (unsigned i = 0; i < kNameCount; ++i) gw.answer[i] = rng() % 3 ? &gw.nodes[rng() % gw.count] : nullptr;
    // The object block: the vbptr at +4, its third entry leading to the face fake.
    uint8_t *const vbptr = gw.object + 4;
    *reinterpret_cast<int32_t **>(vbptr) = gw.vbtable;
    gw.vbtable[0] = -4;
    gw.vbtable[1] = 0x138;
    gw.vbtable[2] = int32_t(drawfx::P(&gw.nodes[0]) - drawfx::P(vbptr));
    drawfx::AddRange(gw.object, sizeof gw.object, 0x7a000000);
    // Transforms from a second stream.
    std::mt19937 more(seed * 40503u + 17u);
    std::uniform_real_distribution<float> coord(-50.0f, 50.0f), unit(-1.0f, 1.0f);
    for (unsigned i = 0; i < gw.count; ++i) {
        float *w = gw.world[i];
        for (int k = 0; k < 3; ++k) w[k] = coord(more);
        float q[4], len = 0.0f;
        do {
            len = 0.0f;
            for (float &c : q) c = unit(more), len += c * c;
        } while (len < 0.01f);
        for (int k = 0; k < 4; ++k) w[3 + k] = q[k] / std::sqrt(len);
        if (more() % 8 == 0) w[3] = w[4] = 0.0f, w[5] = 0.0f, w[6] = 1.0f; // the identity rotation
    }
    // Half the seeds: the face at the origin unrotated and the nodes turned about z to within a few ulps of a notch
    // boundary ((m + 1/2) eighth turns), where facing conversions that agree elsewhere round apart.
    if (more() % 2 == 0) {
        float *w = gw.world[0];
        for (int k = 0; k < 7; ++k) w[k] = k == 6 ? 1.0f : 0.0f;
        for (unsigned i = 1; i < gw.count; ++i) {
            float angle = (float(more() % 8) + 0.5f) * 0.785398163f;
            for (int step = int(more() % 9) - 4; step != 0; step += step > 0 ? -1 : 1)
                angle = std::nextafter(angle, step > 0 ? 10.0f : -10.0f);
            w = gw.world[i];
            w[3] = w[4] = 0.0f;
            w[5] = std::sin(angle * 0.5f);
            w[6] = std::cos(angle * 0.5f);
        }
    }
    // Lighting: the system cached or handed out by the framework.
    gw.system.Reset<kSystem>(470);
    gw.lighting.Reset<kLighting>(471);
    gw.framework.Reset<kFramework>(472);
    gw.framework.On(5, &GetSystemService);
    gw.system.Returns(49, &gw.lighting);
    gw.lighting.ReturnsFloat(34, coord(more));
    gw.lighting.ReturnsFloat(35, coord(more));
    cells.Set(kFrameworkCell, &gw.framework);
    cells.Set(kStateCell, more() % 2 ? drawfx::P(&gw.system) : 0u);
}
void Build(uint32_t seed, drawfx::Cells &cells) { BuildWith<kObjectFace>(seed, cells); }

void NoteState()
{
    for (unsigned i = 0; i < gw.count; ++i) drawfx::Note("refs", {gw.nodes[i].id, uint32_t(gw.nodes[i].refs)});
    drawfx::Note("system", {uint32_t(gw.system.refs), drawfx::Norm(*GameAddress<uint32_t>(kStateCell))});
}

template <class F> F Body(difftest::Context &ctx, bool original, uint32_t rva, F ours)
{
    return original ? ctx.Original<F>(rva) : ours;
}
template <class F, class G> F Ours(G g) { return reinterpret_cast<F>(reinterpret_cast<void *>(g)); }

void *Face(uint32_t offset) { return gw.object + offset; }
const char *AnyName(std::mt19937 &rng) { return kNames[rng() % kNameCount]; }

constexpr unsigned kSeeds = 96;

template <class Call> void Check(difftest::Context &ctx, const char *what, Call &&call)
{
    sgfx::CheckSides(ctx, what, kSeeds, &Build, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 4;
        for (unsigned k = 0; k < calls; ++k) {
            call(original, rng);
            NoteState();
        }
    });
}

} // namespace

DIFF_TEST(SG_ObjectFaces_GetLuminance, 0x25d600)
{
    using Fn = float(__thiscall *)(void *, uint32_t);
    Check(ctx, "GetLuminance", [&](bool original, std::mt19937 &rng) {
        const uint32_t key = rng() % 3 ? rng() : rng() % 4;
        drawfx::NoteFloat("luminance",
                          Body<Fn>(ctx, original, 0x25d600, Ours<Fn>(&A::GetLuminance))(Face(0x78), key));
    });
}

DIFF_TEST(SG_ObjectFaces_GetSampleLuminance, 0x259a70)
{
    using Fn = float(__thiscall *)(void *, int16_t);
    Check(ctx, "GetSampleLuminance", [&](bool original, std::mt19937 &rng) {
        const int16_t index = int16_t(rng() % 2 ? rng() : rng() % 8);
        drawfx::NoteFloat("luminance",
                          Body<Fn>(ctx, original, 0x259a70, Ours<Fn>(&A::GetSampleLuminance))(Face(0x78), index));
    });
}

DIFF_TEST(SG_ObjectFaces_GetFacing, 0x25b700)
{
    using Fn = bool(__thiscall *)(void *, int32_t *);
    Check(ctx, "GetFacing", [&](bool original, std::mt19937 &rng) {
        int32_t out = int32_t(rng());
        const bool r = Body<Fn>(ctx, original, 0x25b700, Ours<Fn>(&A::GetFacing))(Face(0x74), &out);
        drawfx::Note("facing", {uint8_t(r), uint32_t(out)});
    });
}

DIFF_TEST(SG_ObjectFaces_GetNodePosition, 0x267200)
{
    using Fn = cPosition *(__thiscall *)(void *, cPosition *, const char *, float);
    Check(ctx, "GetNodePosition", [&](bool original, std::mt19937 &rng) {
        cPosition out = {std::bit_cast<float>(uint32_t(rng())), std::bit_cast<float>(uint32_t(rng())),
                         std::bit_cast<float>(uint32_t(rng()))};
        const char *const name = AnyName(rng);
        float offset;
        switch (rng() % 6) {
        case 0: offset = 0.0f; break;
        case 1: offset = -0.0f; break;
        case 2: offset = std::numeric_limits<float>::quiet_NaN(); break;
        default: offset = std::uniform_real_distribution<float>(-5.0f, 5.0f)(rng); break;
        }
        cPosition *const r =
            Body<Fn>(ctx, original, 0x267200, Ours<Fn>(&A::GetNodePosition))(Face(0x74), &out, name, offset);
        drawfx::Note("position", {uint8_t(r == &out), std::bit_cast<uint32_t>(out.x), std::bit_cast<uint32_t>(out.y),
                                  std::bit_cast<uint32_t>(out.z)});
    });
}

DIFF_TEST(SG_ObjectFaces_GetNodeFacing, 0x267130)
{
    using Fn = int32_t(__thiscall *)(void *, const char *);
    Check(ctx, "GetNodeFacing", [&](bool original, std::mt19937 &rng) {
        const char *const name = AnyName(rng);
        drawfx::Note("facing",
                     uint32_t(Body<Fn>(ctx, original, 0x267130, Ours<Fn>(&A::GetNodeFacing))(Face(0x74), name)));
    });
}

DIFF_TEST(SG_ObjectFaces_HasPostTransform, 0x259350)
{
    using Fn = bool(__thiscall *)(void *);
    Check(ctx, "HasPostTransform", [&](bool original, std::mt19937 &) {
        drawfx::Note("has", uint8_t(Body<Fn>(ctx, original, 0x259350, Ours<Fn>(&A::HasPostTransform))(Face(0x74))));
    });
}

// ---- GetFootprint (lane 261125r) ----
//
// Spatial slot 6 (0x25b950) on the tree above, the nodes given slots 70 / 71 / 97 (GrowByShapeBounds: IsEverywhere,
// GetBoundBoxIn answering a box planted per node near the tile asked for, the frame argument logged whole, and
// HasShapeParts) and 0-2 extensions each (slot 24 FindExtension from `start` or the first): data lists (0x6a836d51,
// a face with a vbptr to the extension fake, named "footprint", "FOOTPRINT" or "other") or another kind. Every data
// list answers from one table of entries (list items, or items of other types; names from a pool, some null), so a
// wrong list shows by the face id it was asked through. GetList (slot 21) finds an entry by name, or on a miss per
// seed answers false, false with a counted item written, or true with none. List items (cIDataListItem fakes, ids
// 800+) hold up to six cells (810+): 32-byte arrays (sometimes 16 bytes, or none, or another type) named "(cx,cy)"
// near the tile, other coordinates, malformed or null. Each side runs its own cells' rectangles (0x257fb0 or
// AddCellRects) and vector growth (the library's insert 0x255f70 or std::vector), both growing through a fake
// allocator service (the pool below, sizes and frees logged); the image's sscanf (0x242ec5) is stood in on both, and
// cRZString::Sprintf (0x1ad6f7 and ours) too, its text logged. The cache starts empty with or without storage, partly filled or full, and keeps its
// state across the calls of a seed. Noted: the result, the cache (which buffer, its size and capacity, the floats and
// the extent) and the counts of every fake.
//
// Test limits: the texts the body formats stay under 16 characters (tile coordinates -3..12, list ids small), so the
// image's cRZString destructor never frees a block our std::string allocated.

namespace {

constexpr unsigned kFootNodeSlotCount = kObjectSlotCount;
constexpr std::array<Slot, kFootNodeSlotCount> FootNodeSlots()
{
    std::array<Slot, kFootNodeSlotCount> r = ObjectSlots();
    r[70] = {0, Ret::Int, true, "IsEverywhere", ""};
    r[71] = {2, Ret::Int, true, "GetBoundBoxIn", "iF13"};
    r[97] = {0, Ret::Int, true, "AnyShapeSlot52", ""};
    return r;
}
constexpr auto kFootNodeSlots = FootNodeSlots();
constexpr drawfx::Iface kFootNode{"FootNode", kFootNodeSlotCount, kFootNodeSlots.data()};

// cIDataListExtension's own slots (src/sg/cDataListExtension.h); AddRef / Release go through its vbase, the
// extension fake.
constexpr unsigned kListFaceSlotCount = 27;
constexpr std::array<Slot, kListFaceSlotCount> ListFaceSlots()
{
    std::array<Slot, kListFaceSlotCount> r{};
    for (unsigned i = 0; i < kListFaceSlotCount; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[12] = {0, Ret::Int, true, "GetListName", ""};
    r[21] = {2, Ret::Int, true, "GetList", "si"};
    r[22] = {1, Ret::Int, true, "GetItemName", "u"};
    r[24] = {1, Ret::Int, true, "GetItemType", "u"};
    r[25] = {2, Ret::Int, true, "GetItem", "ui"};
    r[26] = {0, Ret::Int, true, "GetCount", ""};
    return r;
}
constexpr auto kListFaceSlots = ListFaceSlots();
constexpr drawfx::Iface kListFace{"DataListFace", kListFaceSlotCount, kListFaceSlots.data()};

// cIDataListItem (src/sg/cDataListItem.h, 37 slots).
constexpr unsigned kItemSlotCount = 37;
constexpr std::array<Slot, kItemSlotCount> ItemSlots()
{
    std::array<Slot, kItemSlotCount> r{};
    for (unsigned i = 0; i < kItemSlotCount; ++i) r[i] = {0, Ret::Int, false, "", ""};
    r[1] = {0, Ret::Int, true, "AddRef", ""};
    r[2] = {0, Ret::Int, true, "Release", ""};
    r[3] = {0, Ret::Int, true, "GetName", ""};
    r[5] = {0, Ret::Int, true, "GetType", ""};
    r[27] = {1, Ret::Int, true, "GetByteArray", "i"};
    r[29] = {1, Ret::Int, true, "GetItem", "u"};
    r[32] = {1, Ret::Int, true, "FindByName", "s"};
    r[36] = {0, Ret::Int, true, "GetCount", ""};
    return r;
}
constexpr auto kItemSlots = ItemSlots();
constexpr drawfx::Iface kItem{"DataListItem", kItemSlotCount, kItemSlots.data()};

constexpr uint32_t kListKind = 0x6a836d51, kOtherKind = 0x22220003;
constexpr unsigned kExtHead = 6; // node value[]: the first extension's base
constexpr unsigned kExtKind = 6; // extension value[]: its kind
constexpr unsigned kMaxNodeExts = 2, kLists = 4, kCellsPer = 6, kMaxEntries = 7;
enum : unsigned { kItemName, kItemType, kItemSize, kItemBytes, kItemList, kItemCount }; // item value[]
enum : unsigned { kMissFalse, kMissDirty, kMissTrue };                                // GetList on a miss

struct FootExt {
    Fake base;
    sgfx::TagFace face; // {vt, vbptr, vbtable}: a data-list face's shape
    Fake faceFake;
};
struct Entry {
    uint32_t type;
    const char *name;
    unsigned list;
};
struct Foot {
    FootExt exts[kMaxNodes][kMaxNodeExts];
    unsigned extCount[kMaxNodes];
    Entry entries[kMaxEntries];
    unsigned entryCount, listCount, missMode;
    Fake lists[kLists];
    Fake cells[kLists][kCellsPer];
    uint8_t bytes[kLists][kCellsPer][32];
    char names[kLists][kCellsPer][16];
    float bounds[kMaxNodes][6];
    bool everywhere[kMaxNodes], anyShape[kMaxNodes];
    int32_t x, y;
    // The cache: its first storage (garbage floats), then blocks the fake allocator service bumps out of `pool`.
    FootprintCache cache;
    float first[16];
    alignas(16) uint8_t pool[0x40000];
    uint32_t poolNext;
    uint32_t blockStart[256];
    unsigned blocks;
} gf;

const char *const kListNames[] = {"footprint", "FOOTPRINT", "other"};
const char *const kEntryNames[] = {"1", "2", "10", "a", "B", "", nullptr};
const char *const kMalformed[] = {"(1,", "(a,b)", "1,2", ""};

FootExt *ExtOfBase(uint32_t base)
{
    for (unsigned n = 0; n < gw.count; ++n)
        for (unsigned k = 0; k < gf.extCount[n]; ++k)
            if (drawfx::P(&gf.exts[n][k].base) == base) return &gf.exts[n][k];
    return nullptr;
}
uint32_t FindExt(Fake &f, const uint32_t *a)
{
    void **const out = reinterpret_cast<void **>(uintptr_t(a[1]));
    for (FootExt *e = ExtOfBase(a[2] ? a[2] : f.value[kExtHead]); e;
         e = ExtOfBase(e->base.value[sgfx::kExtNextWord])) {
        if (e->base.value[kExtKind] != a[0]) continue;
        ++e->base.refs;
        *out = &e->face;
        return 1;
    }
    return 0;
}
uint32_t BoundBoxIn(Fake &f, const uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gf.bounds[IndexOf(f)], sizeof gf.bounds[0]);
    return a[0];
}
uint32_t Everywhere(Fake &f, const uint32_t *) { return gf.everywhere[IndexOf(f)]; }
uint32_t AnyShape(Fake &f, const uint32_t *) { return gf.anyShape[IndexOf(f)]; }

// The data-list faces' slots, from the shared entry table.
uint32_t HandOut(unsigned list, uint32_t out)
{
    ++gf.lists[list].refs;
    *reinterpret_cast<uint32_t *>(uintptr_t(out)) = drawfx::P(&gf.lists[list]);
    return 1;
}
uint32_t GetList(Fake &, const uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[0]));
    for (unsigned i = 0; i < gf.entryCount; ++i) {
        const Entry &e = gf.entries[i];
        if (e.type == 7 && e.name && name && std::strcmp(e.name, name) == 0) return HandOut(e.list, a[1]);
    }
    if (gf.missMode == kMissDirty) HandOut(gf.entries[0].list, a[1]);
    return gf.missMode == kMissTrue;
}
uint32_t GetItemName(Fake &, const uint32_t *a) { return a[0] < kMaxEntries ? drawfx::P(gf.entries[a[0]].name) : 0; }
uint32_t GetItemType(Fake &, const uint32_t *a) { return a[0] < gf.entryCount ? gf.entries[a[0]].type : 0; }
uint32_t GetListItem(Fake &, const uint32_t *a)
{
    return a[0] < gf.entryCount ? HandOut(gf.entries[a[0]].list, a[1]) : 0;
}
uint32_t ListCount(Fake &, const uint32_t *) { return gf.listCount; }

// The items' slots.
template <unsigned W> uint32_t ItemWord(Fake &f, const uint32_t *) { return f.value[W]; }
uint32_t ByteArray(Fake &f, const uint32_t *a)
{
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = f.value[kItemSize];
    return f.value[kItemBytes];
}
uint32_t CellAt(Fake &f, const uint32_t *a)
{
    return a[0] < f.value[kItemCount] ? drawfx::P(&gf.cells[f.value[kItemList]][a[0]]) : 0;
}
uint32_t CellNamed(Fake &f, const uint32_t *a)
{
    const char *const name = reinterpret_cast<const char *>(uintptr_t(a[0]));
    for (unsigned j = 0; j < f.value[kItemCount]; ++j) {
        const char *const own = reinterpret_cast<const char *>(uintptr_t(gf.cells[f.value[kItemList]][j].value[0]));
        if (own && name && std::strcmp(own, name) == 0) return j;
    }
    return uint32_t(-1);
}

// Which storage `p` lies in (its end included): 0 null, 1 the first buffer, 2 + n the pool's block n, 0x99 elsewhere.
uint32_t BufferOf(const void *p)
{
    if (!p) return 0;
    const float *const f = static_cast<const float *>(p);
    if (f >= gf.first && f <= gf.first + 16) return 1;
    const uintptr_t at = uintptr_t(p), base = uintptr_t(gf.pool);
    for (unsigned n = gf.blocks; n-- > 0;)
        if (at >= base + gf.blockStart[n] && at <= base + gf.poolNext) return 2 + n;
    return 0x99;
}

// The allocator service the image caches (0x10c95d4, guard 0x10c95d8), its own table: slot 3 (Allocate) bumps a
// 16-aligned block out of the pool and logs the size; slot 4 (Free) logs which storage it is handed. The vector's
// growth (0x255f70 on the original side, std::vector over GZServiceAllocator on ours) goes through both.
void *__fastcall FootAllocate(void *, void *, uint32_t size)
{
    drawfx::Note("allocate", size);
    const uint32_t at = (gf.poolNext + 15) & ~15u;
    if (gf.blocks == std::size(gf.blockStart) || size > sizeof gf.pool - at) {
        drawfx::Note("pool exhausted", size);
        return nullptr;
    }
    gf.blockStart[gf.blocks++] = at;
    gf.poolNext = at + size;
    return gf.pool + at;
}
void __fastcall FootFree(void *, void *, void *mem) { drawfx::Note("free", BufferOf(mem)); }
struct FootAllocatorService {
    void *table[8] = {};
    void *object = table;
    void **cache;
    int *guard;
    void *savedCache;
    int savedGuard;
    explicit FootAllocatorService(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int>(0x10c95d8)), savedCache(*cache),
          savedGuard(*guard)
    {
        table[3] = shape::CodeOf(&FootAllocate), table[4] = shape::CodeOf(&FootFree);
        *cache = &object;
        *guard = INT_MIN;
    }
    FootAllocatorService(const FootAllocatorService &) = delete;
    FootAllocatorService &operator=(const FootAllocatorService &) = delete;
    ~FootAllocatorService() { *cache = savedCache, *guard = savedGuard; }
};
int __cdecl StandScan(const char *text, const char *format, ...)
{
    va_list args;
    va_start(args, format);
    const int r = vsscanf(text, format, args);
    va_end(args);
    return r;
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[64];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    uint32_t words[4] = {};
    std::memcpy(words, text, (std::min)(std::strlen(text), sizeof words));
    drawfx::Note("sprintf", {uint32_t(std::strlen(text)), words[0], words[1], words[2], words[3]});
    self->mString = text;
    return self;
}

void BuildFoot(uint32_t seed, drawfx::Cells &cells)
{
    BuildWith<kFootNode>(seed, cells);
    std::mt19937 rng(seed * 2246822519u + 11u);
    gf.x = int32_t(rng() % 16) - 3;
    gf.y = int32_t(rng() % 16) - 3;
    // Extensions: about half the seeds have no "footprint" data list anywhere.
    const bool footprint = rng() % 2;
    unsigned id = 700;
    for (unsigned n = 0; n < gw.count; ++n) {
        Fake &node = gw.nodes[n];
        node.On(24, &FindExt);
        node.On(70, &Everywhere);
        node.On(71, &BoundBoxIn);
        node.On(97, &AnyShape);
        node.value[kExtHead] = 0;
        gf.extCount[n] = rng() % (kMaxNodeExts + 1);
        for (unsigned k = 0; k < gf.extCount[n]; ++k, ++id) {
            FootExt &e = gf.exts[n][k];
            sgfx::MakeExtension(e.base, id);
            e.base.value[kExtKind] = rng() % 4 ? kListKind : kOtherKind;
            e.faceFake.Reset<kListFace>(id + 1000);
            e.face.vbptr = e.face.vbtable;
            e.face.vbtable[0] = -4;
            e.face.vbtable[1] = int32_t(drawfx::P(&e.base) - drawfx::P(&e.face.vbptr));
            e.faceFake.Embed(&e.face);
            e.faceFake.value[0] = drawfx::P(kListNames[footprint ? rng() % 3 : 2]);
            e.faceFake.On(12, &ItemWord<0>);
            e.faceFake.On(21, &GetList);
            e.faceFake.On(22, &GetItemName);
            e.faceFake.On(24, &GetItemType);
            e.faceFake.On(25, &GetListItem);
            e.faceFake.On(26, &ListCount);
            drawfx::AddRange(&e.face, sizeof(e.face), 0x7e000000 | (id << 8));
            if (k)
                gf.exts[n][k - 1].base.value[sgfx::kExtNextWord] = drawfx::P(&e.base);
            else
                node.value[kExtHead] = drawfx::P(&e.base);
        }
        // Bounds near the tile: centred on it or off by a little, half sizes from a pool; some inverted or NaN.
        static const float kHalf[] = {0.5f, 0.25f, 0.75f, 0.0f, 1.5f};
        static const float kOff[] = {0.0f, 0.3f, -0.2f, 0.5f, -1.0f};
        float *b = gf.bounds[n];
        const float cx = float(gf.x) + kOff[rng() % 5], cy = float(gf.y) + kOff[rng() % 5];
        const float hx = kHalf[rng() % 5], hy = kHalf[rng() % 5];
        b[0] = cx - hx, b[1] = cy - hy, b[2] = -1.0f, b[3] = cx + hx, b[4] = cy + hy, b[5] = 2.0f;
        switch (rng() % 8) {
        case 0: std::swap(b[0], b[3]); break;
        case 1: std::swap(b[2], b[5]); break;
        case 2: b[rng() % 6] = std::numeric_limits<float>::quiet_NaN(); break;
        default: break;
        }
        gf.everywhere[n] = rng() % 5 == 0;
        gf.anyShape[n] = rng() % 4 != 0;
    }
    // The list items and their cells.
    for (unsigned l = 0; l < kLists; ++l) {
        Fake &list = gf.lists[l];
        list.Reset<kItem>(800 + l);
        list.On(3, &ItemWord<kItemName>);
        list.On(5, &ItemWord<kItemType>);
        list.On(29, &CellAt);
        list.On(32, &CellNamed);
        list.On(36, &ItemWord<kItemCount>);
        list.value[kItemName] = drawfx::P(kEntryNames[rng() % 7]);
        list.value[kItemType] = 7;
        list.value[kItemList] = l;
        list.value[kItemCount] = rng() % (kCellsPer + 1);
        for (unsigned j = 0; j < kCellsPer; ++j) {
            Fake &cell = gf.cells[l][j];
            cell.Reset<kItem>(810 + l * 8 + j);
            cell.On(3, &ItemWord<kItemName>);
            cell.On(5, &ItemWord<kItemType>);
            cell.On(27, &ByteArray);
            for (uint8_t &byte : gf.bytes[l][j]) byte = rng() % 3 ? uint8_t(rng()) : 0;
            char *const name = gf.names[l][j];
            switch (rng() % 10) {
            case 0: std::snprintf(name, 16, "(%d,%d)", gf.x + 1, gf.y); break;
            case 1: std::snprintf(name, 16, "(%d,%d)", gf.x, gf.y - 1); break;
            case 2: std::snprintf(name, 16, "(%d,%d)", int(rng() % 7) - 3, int(rng() % 7) - 3); break;
            case 3: std::snprintf(name, 16, "%s", kMalformed[rng() % 4]); break;
            case 4: std::snprintf(name, 16, "(%d,%d)x", gf.x, gf.y); break;
            default: std::snprintf(name, 16, "(%d,%d)", gf.x, gf.y); break;
            }
            cell.value[kItemName] = rng() % 12 ? drawfx::P(name) : 0;
            cell.value[kItemType] = rng() % 6 ? 9 : (rng() % 2 ? 2 : 7);
            cell.value[kItemSize] = rng() % 6 ? 0x20 : 0x10;
            cell.value[kItemBytes] = rng() % 10 ? drawfx::P(gf.bytes[l][j]) : 0;
        }
    }
    gf.entryCount = rng() % kMaxEntries;
    gf.listCount = gf.entryCount + (rng() % 4 == 0);
    gf.missMode = rng() % 3;
    for (unsigned i = 0; i < kMaxEntries; ++i)
        gf.entries[i] = {rng() % 5 ? 7u : (rng() % 2 ? 9u : 2u), kEntryNames[rng() % 7], unsigned(rng() % kLists)};
    // The cache: empty without storage, empty with some, partly filled or full; garbage floats and extent.
    for (float &v : gf.first) v = std::bit_cast<float>(uint32_t(rng()));
    std::memset(gf.pool, 0xcd, sizeof gf.pool);
    gf.poolNext = 0, gf.blocks = 0;
    FootprintCache &c = gf.cache;
    switch (rng() % 4) {
    case 0: c.mBegin = c.mEnd = c.mCapacity = nullptr; break;
    case 1: c.mBegin = c.mEnd = gf.first, c.mCapacity = gf.first + 8; break;
    case 2: c.mBegin = gf.first, c.mEnd = gf.first + 4, c.mCapacity = gf.first + 12; break;
    default: c.mBegin = gf.first, c.mEnd = c.mCapacity = gf.first + 8; break;
    }
    c.mMinX = c.mMinY = c.mMaxX = c.mMaxY = std::bit_cast<float>(uint32_t(rng()));
}

void NoteFoot()
{
    const FootprintCache &c = gf.cache;
    drawfx::Note("cache", {BufferOf(c.mBegin), uint32_t(c.mEnd - c.mBegin), uint32_t(c.mCapacity - c.mBegin),
                           std::bit_cast<uint32_t>(c.mMinX), std::bit_cast<uint32_t>(c.mMinY),
                           std::bit_cast<uint32_t>(c.mMaxX), std::bit_cast<uint32_t>(c.mMaxY)});
    for (const float *p = c.mBegin; p != c.mEnd; ++p) drawfx::Note("rect", std::bit_cast<uint32_t>(*p));
    for (unsigned n = 0; n < gw.count; ++n)
        for (unsigned k = 0; k < gf.extCount[n]; ++k)
            drawfx::Note("ext refs", {gf.exts[n][k].base.id, uint32_t(gf.exts[n][k].base.refs)});
    for (const Fake &list : gf.lists) drawfx::Note("list refs", {list.id, uint32_t(list.refs)});
}

} // namespace

DIFF_TEST(SG_ObjectFaces_GetFootprint, 0x25b950)
{
    using Fn = bool(__thiscall *)(void *, int32_t, int32_t, int32_t, FootprintCache *, bool, bool);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::CodePatch scan{0x242ec5, shape::CodeOf(&StandScan)};
    FootAllocatorService service(ctx);
    sgfx::CheckSides(ctx, "GetFootprint", kSeeds * 2, &BuildFoot, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            static const int32_t kIds[] = {0, 0, 1, 2, 10, -1, 7};
            const int32_t listId = kIds[rng() % 7];
            const bool noFallback = rng() % 4 == 0, allCells = rng() % 2;
            const bool r = Body<Fn>(ctx, original, 0x25b950, Ours<Fn>(&A::GetFootprint))(
                Face(0x74), listId, gf.x, gf.y, &gf.cache, noFallback, allCells);
            drawfx::Note("footprint", uint8_t(r));
            NoteFoot();
            NoteState();
        }
    });
}

// ---- GetFootprint's cell helpers (lane 261125u) ----
//
// DownsampleCellBitmap 0x25cdf0: random cells and planted ones (all clear, all set, one bit per 2 x 2 block at each of
// its four places), the 8 output bytes and the 8 after them (preset) compared.
//
// AddCellRects 0x257fb0 on a list item fake (cIDataListItem: slot 36 GetCount, slot 29 GetItem) holding 0-6 cells
// (cIDataListItem fakes of their own: slot 5 GetType, slot 27 GetByteArray), called 1-3 times a seed on one cache.
// Planted: indexes -1, the count, one past it, INT_MIN / INT_MAX; types 8, 9, 10 and others; byte arrays of 0, 0x10,
// 0x1f, 0x20 or 0x21 bytes, or none; bitmaps built from an 8 x 8 mask (rows from a small set, so equal rows repeat,
// all clear and all set among them) with each set bit spread over a random non-empty part of its 2 x 2 block; offsets
// near the tile and huge ones (INT_MIN, INT_MAX, 2^24 + 1, where the float conversion rounds); the cache empty with
// and without storage, partly filled or full (end == capacity), its extent garbage, NaN, infinite or tied with a
// rectangle edge on the 1/8 grid. The vector grows through the fake allocator service above on both sides. Noted:
// the result, the cache (storage, size, capacity, extent, every float) and the fakes' calls and counts.

namespace {

constexpr unsigned kCellCases = 4000;

void SpreadMask(const uint8_t mask[8], uint8_t *cell, std::mt19937 &rng)
{
    uint16_t rows[16] = {};
    for (unsigned r = 0; r < 8; ++r)
        for (unsigned c = 0; c < 8; ++c) {
            if (!(mask[r] >> c & 1)) continue;
            const unsigned part = 1 + rng() % 15;
            for (unsigned k = 0; k < 4; ++k)
                if (part >> k & 1) rows[2 * r + (k >> 1)] |= uint16_t(1u << (2 * c + (k & 1)));
        }
    for (unsigned r = 0; r < 16; ++r) cell[2 * r] = uint8_t(rows[r]), cell[2 * r + 1] = uint8_t(rows[r] >> 8);
}

void FillCell(uint8_t *cell, std::mt19937 &rng)
{
    static const uint8_t kRows[] = {0x00, 0xff, 0x0f, 0xf0, 0x81, 0x18, 0x55, 0x3c};
    switch (rng() % 5) {
    case 0:
        for (unsigned i = 0; i < 32; ++i) cell[i] = rng() % 3 ? uint8_t(rng()) : 0;
        break;
    case 1: std::memset(cell, rng() % 2 ? 0xff : 0x00, 32); break;
    default: {
        uint8_t mask[8];
        const unsigned alphabet = 2 + rng() % 4;
        for (uint8_t &m : mask) m = rng() % 8 ? kRows[rng() % alphabet] : uint8_t(rng());
        SpreadMask(mask, cell, rng);
        break;
    }
    }
}

float GridEdge(std::mt19937 &rng, int32_t centre)
{
    return ((float(rng() % 9) * 0.125f - 0.5f) + (rng() % 2 ? 0.01f : -0.01f)) + float(centre);
}

int32_t CellOffset(std::mt19937 &rng)
{
    static const int32_t kHuge[] = {INT_MIN, INT_MAX, (1 << 24) + 1, -(1 << 24) - 1};
    return rng() % 8 ? int32_t(rng() % 16) - 3 : kHuge[rng() % 4];
}

void BuildCells(uint32_t seed, drawfx::Cells &)
{
    std::mt19937 rng(seed * 2246822519u + 29u);
    Fake &list = gf.lists[0];
    list.Reset<kItem>(800);
    list.On(29, &CellAt);
    list.On(36, &ItemWord<kItemCount>);
    list.value[kItemList] = 0;
    list.value[kItemCount] = rng() % (kCellsPer + 1);
    for (unsigned j = 0; j < kCellsPer; ++j) {
        Fake &cell = gf.cells[0][j];
        cell.Reset<kItem>(810 + j);
        cell.On(5, &ItemWord<kItemType>);
        cell.On(27, &ByteArray);
        FillCell(gf.bytes[0][j], rng);
        static const uint32_t kTypes[] = {8, 10, 2, 7, 0};
        cell.value[kItemType] = rng() % 5 ? 9 : kTypes[rng() % 5];
        static const uint32_t kSizes[] = {0, 0x10, 0x1f, 0x21};
        cell.value[kItemSize] = rng() % 4 ? 0x20 : kSizes[rng() % 4];
        cell.value[kItemBytes] = rng() % 10 ? drawfx::P(gf.bytes[0][j]) : 0;
    }
    gf.x = CellOffset(rng), gf.y = CellOffset(rng);
    for (float &v : gf.first) v = std::bit_cast<float>(uint32_t(rng()));
    std::memset(gf.pool, 0xcd, sizeof gf.pool);
    gf.poolNext = 0, gf.blocks = 0;
    FootprintCache &c = gf.cache;
    switch (rng() % 4) {
    case 0: c.mBegin = c.mEnd = c.mCapacity = nullptr; break;
    case 1: c.mBegin = c.mEnd = gf.first, c.mCapacity = gf.first + 8; break;
    case 2: c.mBegin = gf.first, c.mEnd = gf.first + 4, c.mCapacity = gf.first + 12; break;
    default: c.mBegin = gf.first, c.mEnd = c.mCapacity = gf.first + 4 * (1 + rng() % 4); break;
    }
    float *const extent[4] = {&c.mMinX, &c.mMinY, &c.mMaxX, &c.mMaxY};
    const int32_t centre[4] = {gf.x, gf.y, gf.x, gf.y};
    for (unsigned k = 0; k < 4; ++k) {
        switch (rng() % 6) {
        case 0: *extent[k] = std::bit_cast<float>(uint32_t(rng())); break;
        case 1: *extent[k] = std::numeric_limits<float>::quiet_NaN(); break;
        case 2: *extent[k] = k < 2 ? INFINITY : -INFINITY; break;
        default: *extent[k] = GridEdge(rng, centre[k]); break;
        }
    }
}

void NoteCells()
{
    const FootprintCache &c = gf.cache;
    drawfx::Note("cache", {BufferOf(c.mBegin), uint32_t(c.mEnd - c.mBegin), uint32_t(c.mCapacity - c.mBegin),
                           std::bit_cast<uint32_t>(c.mMinX), std::bit_cast<uint32_t>(c.mMinY),
                           std::bit_cast<uint32_t>(c.mMaxX), std::bit_cast<uint32_t>(c.mMaxY)});
    for (const float *p = c.mBegin; p != c.mEnd; ++p) drawfx::Note("rect", std::bit_cast<uint32_t>(*p));
    drawfx::Note("list refs", {gf.lists[0].id, uint32_t(gf.lists[0].refs)});
    for (const Fake &cell : gf.cells[0]) drawfx::Note("cell refs", {cell.id, uint32_t(cell.refs)});
}

} // namespace

DIFF_TEST(SG_ObjectFaces_DownsampleCellBitmap, 0x25cdf0)
{
    using Fn = void(__cdecl *)(const uint8_t *, uint8_t *);
    const Fn original = ctx.Original<Fn>(0x25cdf0);
    std::mt19937 rng(0x25cdf0);
    for (unsigned n = 0; n < kCellCases; ++n) {
        uint8_t cell[32];
        if (n == 0 || n == 1) {
            std::memset(cell, n ? 0xff : 0x00, sizeof cell);
        } else if (n < 2 + 4 * 64) { // one bit at place (n - 2) % 4 of block (n - 2) / 4
            const unsigned block = (n - 2) / 4, place = (n - 2) % 4;
            std::memset(cell, 0, sizeof cell);
            const unsigned row = 2 * (block / 8) + (place >> 1), col = 2 * (block % 8) + (place & 1);
            cell[2 * row + col / 8] = uint8_t(1u << (col % 8));
        } else {
            FillCell(cell, rng);
        }
        uint8_t rows[2][16];
        std::memset(rows, 0xa5, sizeof rows);
        original(cell, rows[0]);
        nTSSG::object_faces::DownsampleCellBitmap(cell, rows[1]);
        ++ctx.cases;
        if (std::memcmp(rows[0], rows[1], sizeof rows[0]) != 0) {
            ctx.Fail("DownsampleCellBitmap case %u: rows differ (original %02x%02x%02x%02x%02x%02x%02x%02x, ours "
                     "%02x%02x%02x%02x%02x%02x%02x%02x)",
                     n, rows[0][0], rows[0][1], rows[0][2], rows[0][3], rows[0][4], rows[0][5], rows[0][6], rows[0][7],
                     rows[1][0], rows[1][1], rows[1][2], rows[1][3], rows[1][4], rows[1][5], rows[1][6], rows[1][7]);
            return;
        }
    }
}

DIFF_TEST(SG_ObjectFaces_AddCellRects, 0x257fb0)
{
    using Fn = bool(__cdecl *)(nGZSceneGraph::cIDataListItem *, int32_t, int32_t, int32_t, FootprintCache *);
    FootAllocatorService service(ctx);
    sgfx::CheckSides(ctx, "AddCellRects", kSeeds * 8, &BuildCells, [&](bool original, std::mt19937 &rng) {
        const unsigned calls = 1 + rng() % 3;
        for (unsigned k = 0; k < calls; ++k) {
            const int32_t count = int32_t(gf.lists[0].value[kItemCount]);
            static const int32_t kOdd[] = {-1, INT_MIN, INT_MAX};
            int32_t index;
            switch (rng() % 8) {
            case 0: index = count; break;
            case 1: index = count + 1; break;
            case 2: index = kOdd[rng() % 3]; break;
            default: index = count ? int32_t(rng() % unsigned(count)) : 0; break;
            }
            const int32_t dx = rng() % 4 ? gf.x : CellOffset(rng), dy = rng() % 4 ? gf.y : CellOffset(rng);
            auto *const cells = rng() % 16 ? reinterpret_cast<nGZSceneGraph::cIDataListItem *>(&gf.lists[0]) : nullptr;
            const bool r = Body<Fn>(ctx, original, 0x257fb0, &nTSSG::object_faces::AddCellRects)(cells, index, dx, dy,
                                                                                                 &gf.cache);
            drawfx::Note("added", {uint8_t(r), uint32_t(index), uint32_t(dx), uint32_t(dy)});
            NoteCells();
        }
    });
}
