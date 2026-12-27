#pragma once
// The world of the nTSSG::cLightSnowGeometryNode tests (lane 261127m; tests/sg_light_snow_node.cpp,
// tests/sg_light_snow_build.cpp). It reuses cMergedGeometryNode's services (tests/sg_merged_geometry_fakes.h: the graphic
// system, the device, the director, the listeners, the vertex formats, the stand-ins for the device-state reset and the
// event registry) and adds what this node asks:
//   the world DB (cell 0x10cc45c; nTSWorld::cIWorldDB, src/world/cWorldDB.h) with its outside support (slot 100,
//   nTSWorld::cWorldOutsideSupport slot 10) and partition manager (slot 39, nTSWorld::cPartitionManager slot 79);
//   the SG system (cell 0x10cc458) and its light-map manager (slot 48; nTSSG::cILightMapManager 14 AcquireFloor, 18
//   GetFloorUV);
//   the vertex formats manager (cell 0x10caa24; nGZGraphic4::cIVertexFormatsManager 3-5);
//   the director's two static arrays (cIStaticVertexArray 15 Lock, 16 Unlock, 18 GetSize, 20 Create) with their locks;
//   the render context's device, state and four dynamic arrays (tests/sg_geometry_node_device_fx.h's tables);
//   the world helpers (0x7e06e0, 0x7e0800, 0x7e0920, 0x7e1420, 0x7e2400) and the ground height 0x7dddc0, stood in on
//   both sides: hashes of their arguments under a per-seed
//   salt, so a quadrant answers alike on both sides however often it is asked.
//
// Ids: the world 800, support 801, partitions 802, system 803, lights 804, formats manager 805, static arrays 806 / 807,
// the context's device 808 and state 809, the dynamic arrays 810-813, the declaration 814. Ranges: the static locks
// 0x78000000 / 0x77000000, the dynamic locks 0x76000000 | i << 16, the context 0x75000000. The render context, its
// fakes and the dynamic locks are tests/sg_render_world_fx.h's (shared with the pool water node's tests).
#include "sg_geometry_node_device_fx.h"
#include "sg_merged_geometry_fakes.h"
#include "sg_render_world_fx.h"

#include "sg/cLightSnowGeometryNode.h"
#include "world/WorldHeights.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "sg_geometry_words.h"

#include <bit>
#include <cstdio>

namespace lsfx {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ptr;
using drawfx::Ret;
using drawfx::Slot;
using mgfx::FaceSlots;
using nGZSceneGraph::cGeometryNode;
using nTSSG::cLightSnowGeometryNode;
using nTSSG::LightSnowGroup;
using nTSSG::LightSnowVertex;
using A = nTSSG::cLightSnowGeometryNodeAdapters;

constexpr uint32_t kFactory = 0x325890;
constexpr uint32_t kSize = cLightSnowGeometryNode::kSize;
constexpr uint32_t kFaceOffset = 0x15c; // the cILightSnowGeometryNode face the factory answers
constexpr uint32_t kWorldCell = 0x10cc45c, kSystemCell = 0x10cc458, kFormatsCell = 0x10caa24;
constexpr uint32_t kFillXYCell = 0x10d978c, kFillZCell = 0x10d9794;
constexpr uint32_t kVertexLockTag = 0x78000000, kIndexLockTag = 0x77000000, kDynamicTag = 0x76000000;
constexpr uint32_t kContextTag = 0x75000000;

// ---- interface tables ----
constexpr std::array<Slot, 101> MakeWorldSlots()
{
    auto s = FaceSlots<101>();
    s[39] = {0, Ret::Int, true, "GetPartitions", ""};
    s[57] = {1, Ret::Int, true, "GetByteTile", "W3"};
    s[75] = {0, Ret::Float, true, "GetMinXF", ""};
    s[76] = {0, Ret::Float, true, "GetMinYF", ""};
    s[77] = {0, Ret::Float, true, "GetMaxXF", ""};
    s[78] = {0, Ret::Float, true, "GetMaxYF", ""};
    s[81] = {0, Ret::Int, true, "GetMinX", ""};
    s[82] = {0, Ret::Int, true, "GetMinY", ""};
    s[83] = {0, Ret::Int, true, "GetMaxX", ""};
    s[84] = {0, Ret::Int, true, "GetMaxY", ""};
    s[85] = {0, Ret::Int, true, "GetWidth", ""};
    s[86] = {0, Ret::Int, true, "GetHeight", ""};
    s[91] = {0, Ret::Float, true, "GetLevelTop", ""};
    s[92] = {0, Ret::Float, true, "GetLevelBottom", ""};
    s[100] = {0, Ret::Int, true, "GetOutsideSupport", ""};
    return s;
}
constexpr auto kWorldSlots = MakeWorldSlots();
constexpr drawfx::Iface kWorld{"WorldDB", 101, kWorldSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 11> MakeSupportSlots()
{
    auto s = FaceSlots<11>();
    s[10] = {1, Ret::Int, true, "IsOutside", "W3"};
    return s;
}
constexpr auto kSupportSlots = MakeSupportSlots();
constexpr drawfx::Iface kSupport{"WorldOutsideSupport", 11, kSupportSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 80> MakePartitionSlots()
{
    auto s = FaceSlots<80>();
    s[79] = {3, Ret::Int, true, "PartitionAt", "W3uu"};
    return s;
}
constexpr auto kPartitionSlots = MakePartitionSlots();
constexpr drawfx::Iface kPartitions{"PartitionManager", 80, kPartitionSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 49> MakeSystemSlots()
{
    auto s = FaceSlots<49>();
    s[48] = {0, Ret::Int, true, "GetLightMapManager", ""};
    return s;
}
constexpr auto kSystemSlots = MakeSystemSlots();
constexpr drawfx::Iface kSystem{"TSSGSystem", 49, kSystemSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 19> MakeLightSlots()
{
    auto s = FaceSlots<19>();
    s[14] = {1, Ret::Int, true, "AcquireFloor", "W3"};
    s[18] = {3, Ret::Int, true, "GetFloorUV", "W3W0W0"};
    return s;
}
constexpr auto kLightSlots = MakeLightSlots();
constexpr drawfx::Iface kLights{"LightMapManager", 19, kLightSlots.data(), false, drawfx::kTestTable};

constexpr std::array<Slot, 6> MakeFormatsManagerSlots()
{
    auto s = FaceSlots<6>();
    s[3] = {0, Ret::Int, true, "BeginFormat", ""};
    s[4] = {4, Ret::Int, true, "AddElement", "uuub"};
    s[5] = {1, Ret::Int, true, "EndFormat", "a"};
    return s;
}
constexpr auto kFormatsManagerSlots = MakeFormatsManagerSlots();
constexpr drawfx::Iface kFormatsManager{"VertexFormatsManager", 6, kFormatsManagerSlots.data(), false,
                                        drawfx::kTestTable};

// cIStaticVertexArray (gz/cVertexArrayDX.h) with GetSize, which ValidateIndices asks.
constexpr std::array<Slot, 22> MakeStaticSlots()
{
    auto s = FaceSlots<22>();
    s[15] = {3, Ret::Int, true, "Lock", "uuu"};
    s[16] = {0, Ret::Int, true, "Unlock", ""};
    s[18] = {0, Ret::Int, true, "GetSize", ""};
    s[20] = {3, Ret::Int, true, "Create", "auu"};
    return s;
}
constexpr auto kStaticSlots = MakeStaticSlots();
constexpr drawfx::Iface kStatic{"StaticVertexArray", 22, kStaticSlots.data(), false, drawfx::kTestTable};

// ---- the world ----
constexpr unsigned kVertexLockBytes = 0x4000, kIndexLockEntries = 0x800;
using rwfx::kDynamicBytes;
using rwfx::NoteDeletes;

// The render world's device, state, dynamics[4], declaration, dynamicLock and context are the base's.
struct World : rwfx::RenderWorld {
    Fake world, support, partitions, system, lights, formatsManager;
    Fake statics[2];  // vertex, index: value[0] Create's answer, [1] an int to throw, [2] the size Create was given
    int32_t minX = 0, minY = 0, maxX = 0, maxY = 0, width = 0, height = 0;
    uint32_t salt = 0;
    uint32_t fill[3] = {};
    alignas(16) uint8_t vertexLock[kVertexLockBytes];
    uint16_t indexLock[kIndexLockEntries];
};
inline World s;

inline cGeometryNode *NodeOf(void *base) { return static_cast<cGeometryNode *>(base); }
inline cLightSnowGeometryNode *SnowOf(void *base) { return static_cast<cLightSnowGeometryNode *>(NodeOf(base)); }
inline const cLightSnowGeometryNode *SnowOf(const void *base) { return SnowOf(const_cast<void *>(base)); }

// ---- vtable words by role (tests/sg_merged_geometry_fakes.h's, for this class) ----
inline uint32_t Role(uint32_t word)
{
    if (!word) return 0;
    const uint32_t *col = reinterpret_cast<const uint32_t *const *>(uintptr_t(word))[-1];
    const char *name = reinterpret_cast<const char *>(uintptr_t(col[3])) + 8;
    static const char *const kNames[] = {"cLightSnowGeometryNode@nTSSG@@", "cGeometryNode@nGZSceneGraph@@",
                                         "cILightSnowGeometryNode@nTSSG@@", "cISGResource@nGZSceneGraph@@"};
    for (uint32_t i = 0; i < 4; ++i)
        if (std::strlen(name) > 4 && std::strcmp(name + 4, kNames[i]) == 0) return ((i + 1) << 16) | col[1];
    return 0xffff0000u | col[1];
}
constexpr uint32_t kVtableWords[] = {0x00, 0x08, 0x14, 0x40, 0x15c, 0x164};
inline void RolesOf(const uint8_t *node, uint32_t *out)
{
    for (unsigned k = 0; k < 6; ++k) out[k] = Role(*reinterpret_cast<const uint32_t *>(node + kVtableWords[k]));
}
inline void NoteRoles(const char *label, const uint8_t *node)
{
    drawfx::Call c;
    c.note = label;
    c.words.reserve(8);
    uint32_t roles[6];
    RolesOf(node, roles);
    c.words.assign(roles, roles + 6);
    drawfx::gLog.push_back(std::move(c));
}

// The allocations from the factory on (mgfx::RoleRecorder's, for this node's size).
struct RoleRecorder {
    static constexpr int kMax = 24;
    struct Block {
        uint32_t size;
        uint32_t roles[6];
    };
    static inline Block sBlocks[kMax];
    static inline int sCount = 0;
    static inline DWORD sThread = 0;
    static inline uint8_t *sNode = nullptr;
    static void *__cdecl Take(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (GetCurrentThreadId() != sThread) return block;
        if (!sNode && size == kSize) {
            std::memset(block, 0, size);
            sNode = static_cast<uint8_t *>(block);
        }
        if (sCount < kMax) {
            sBlocks[sCount].size = uint32_t(size);
            if (sNode) RolesOf(sNode, sBlocks[sCount].roles);
            else std::memset(sBlocks[sCount].roles, 0, sizeof sBlocks[sCount].roles);
        }
        ++sCount;
        return block;
    }
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&Take)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&Take)};
    explicit RoleRecorder(uint8_t *node = nullptr)
    {
        {
            difftest::NotCounted bookkeeping;
            if (!drawfx::gLog.guesses.capacity()) drawfx::gLog.guesses.reserve(drawfx::kGuessReserve);
            drawfx::gLog.reserve(drawfx::gLog.size() + 256);
        }
        sCount = 0;
        sNode = node;
        sThread = GetCurrentThreadId();
    }
    ~RoleRecorder() { sThread = 0; }
    static void Note(const char *label)
    {
        difftest::NotCounted bookkeeping;
        drawfx::Call c;
        c.note = label;
        c.words.push_back(uint32_t(sCount));
        for (int i = 0; i < sCount && i < kMax; ++i) {
            c.words.push_back(sBlocks[i].size);
            c.words.insert(c.words.end(), sBlocks[i].roles, sBlocks[i].roles + 6);
        }
        drawfx::gLog.push_back(std::move(c));
    }
};

inline uint8_t *gNode = nullptr; // the node under test (mgfx::w.node is left null: its holder notes read mgfx's layout)
inline uint32_t Connect(Fake &self, const uint32_t *a)
{
    self.value[0] = a[1];
    const uint8_t *const node = gNode ? gNode : RoleRecorder::sNode;
    if (node) {
        drawfx::Note("connection at", a[1] - P(node));
        NoteRoles("roles at connection", node);
    }
    return 0;
}

// ---- answers: hashes of the arguments under the seed's salt ----
inline uint32_t Mix(uint32_t h)
{
    h ^= h >> 16;
    h *= 0x7feb352du;
    h ^= h >> 15;
    h *= 0x846ca68bu;
    h ^= h >> 16;
    return h;
}
inline uint32_t Hash(uint32_t tag, std::initializer_list<uint32_t> words)
{
    uint32_t h = Mix(s.salt ^ (tag * 0x9e3779b9u));
    for (uint32_t x : words) h = Mix(h ^ x);
    return h;
}
// A bool's word: true `percent` of the time, its low byte 1, 0x80 or 0xff, the high bytes the hash's (never read).
inline uint32_t Answer(uint32_t h, unsigned percent)
{
    static constexpr uint32_t kTrue[] = {1, 0x80, 0xff, 1};
    const uint32_t junk = h & 0xffffff00u;
    return (h >> 4) % 100 < percent ? junk | kTrue[(h >> 12) & 3] : junk;
}
inline const uint32_t *Words(uint32_t a) { return reinterpret_cast<const uint32_t *>(uintptr_t(a)); }
// A quadrant's words: x, y, level, the quadrant byte (the three bytes after it are not compared).
inline uint32_t QuadrantByte(uint32_t a) { return Words(a)[3] & 0xff; }

inline uint32_t ByteTile(Fake &, const uint32_t *a)
{
    const uint32_t *q = Words(a[0]);
    drawfx::Note("byte tile quadrant", QuadrantByte(a[0]));
    return Answer(Hash(1, {q[0], q[1], q[2], q[3] & 0xff}), 30);
}
inline uint32_t Outside(Fake &, const uint32_t *a)
{
    const uint32_t *q = Words(a[0]);
    drawfx::Note("outside quadrant", QuadrantByte(a[0]));
    return Answer(Hash(2, {q[0], q[1], q[2], q[3] & 0xff}), 60);
}
// A 16-bit answer (none 60% of the time; 0x100 among the others: its low byte is zero), junk in the high half.
inline uint32_t Partition(Fake &, const uint32_t *a)
{
    const uint32_t *q = Words(a[0]);
    drawfx::Note("partition quadrant", QuadrantByte(a[0]));
    const uint32_t h = Hash(3, {q[0], q[1], q[2], q[3] & 0xff, a[1], a[2]});
    static constexpr uint32_t kSome[] = {1, 0x100, 0x8000, 0x1234};
    return (h & 0xffff0000u) | ((h >> 4) % 100 < 60 ? 0 : kSome[(h >> 12) & 3]);
}
inline uint32_t LightMapManager(Fake &, const uint32_t *) { return P(&s.lights); }
inline uint32_t AcquireFloor(Fake &, const uint32_t *a)
{
    const uint32_t *q = Words(a[0]);
    drawfx::Note("acquire quadrant", QuadrantByte(a[0]));
    static constexpr uint32_t kKeys[] = {0, 1, 2, 3, 5};
    return kKeys[Hash(4, {q[0], q[1], q[2], q[3] & 0xff}) % 5];
}
inline uint32_t FloorUV(Fake &, const uint32_t *a)
{
    const uint32_t *q = Words(a[0]);
    drawfx::Note("uv quadrant", QuadrantByte(a[0]));
    const uint32_t h = Hash(5, {q[0], q[1], q[2], q[3] & 0xff});
    float *uv0 = reinterpret_cast<float *>(uintptr_t(a[1]));
    float *uv1 = reinterpret_cast<float *>(uintptr_t(a[2]));
    uv0[0] = float(h & 15) / 16.0f;
    uv0[1] = float((h >> 4) & 15) / 16.0f;
    uv1[0] = uv0[0] + float((h >> 8) & 7) / 8.0f;
    uv1[1] = uv0[1] + float((h >> 11) & 7) / 8.0f;
    return Answer(h, 50);
}
inline uint32_t BeginFormat(Fake &, const uint32_t *) { return 0; }
// EndFormat(out): one of the merged fixture's formats, counted, into *out.
inline uint32_t EndFormat(Fake &, const uint32_t *a)
{
    Fake &f = mgfx::w.formats[s.salt % mgfx::kFormats];
    ++f.refs;
    *reinterpret_cast<void **>(uintptr_t(a[0])) = &f;
    return 1;
}
// The static arrays: Create keeps the size (GetSize answers it) and answers value[0], or throws value[1] (an int: not
// the char * MakeDeviceBuffers catches).
inline uint32_t StaticCreate(Fake &self, const uint32_t *a)
{
    self.value[2] = a[1];
    if (self.value[1]) throw int(self.value[1]);
    return self.value[0];
}
inline uint32_t StaticSize(Fake &self, const uint32_t *) { return self.value[2]; }
inline uint32_t StaticLock(Fake &self, const uint32_t *)
{
    return &self == &s.statics[0] ? P(s.vertexLock) : P(s.indexLock);
}
inline uint32_t GetClassObject(Fake &, const uint32_t *a)
{
    Fake *f = a[0] == mgfx::kComponentClass && a[1] == mgfx::kComponentIid ? &s.statics[0]
              : a[0] == mgfx::kIndexClass && a[1] == mgfx::kIndexIid       ? &s.statics[1]
                                                                           : nullptr;
    if (f) ++f->refs;
    *reinterpret_cast<void **>(uintptr_t(a[2])) = f;
    return f != nullptr;
}

// ---- the stand-ins (cdecl, both sides) ----
// 0x7dddc0: (x, y, a height from the point) into out.
inline float *__cdecl StandGround(float *out, const float *in)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(in);
    drawfx::Note("ground at", {w[0], w[1], w[2]});
    const uint32_t h = Hash(6, {w[0], w[1], w[2]});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = float(int(h % 129) - 64) / 8.0f;
    return out;
}
inline uint32_t __cdecl StandOutdoors(const float *point, uint32_t a, uint32_t b, uint32_t c)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(point);
    drawfx::Note("outdoors at", {w[0], w[1], w[2], a, b, c});
    return Answer(Hash(7, {w[0], w[1], w[2], a, b, c}), 70);
}
// worldstructure::IsPositionSupported: the three flags are bool, so only their low bytes are read.
inline bool __cdecl StandGroundOpen(const float *point, bool flagA, bool flagB, bool flagC)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(point);
    const uint32_t a = flagA, b = flagB, c = flagC;
    drawfx::Note("ground open at", {w[0], w[1], w[2], a, b, c});
    return Answer(Hash(8, {w[0], w[1], w[2], a, b, c}), 75);
}
inline uint32_t __cdecl StandSnow(const uint32_t *q)
{
    drawfx::Note("snow at", {q[0], q[1], q[2], q[3] & 0xff});
    return Answer(Hash(9, {q[0], q[1], q[2], q[3] & 0xff}), 60);
}
inline uint32_t __cdecl StandPointFlags(const float *point, uint32_t flags)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(point);
    drawfx::Note("point flags at", {w[0], w[1], w[2], flags});
    return Answer(Hash(10, {w[0], w[1], w[2], flags}), 20);
}
inline uint32_t __cdecl StandTileTest(const uint32_t *q)
{
    drawfx::Note("tile test at", {q[0], q[1], q[2], q[3] & 0xff});
    return Answer(Hash(11, {q[0], q[1], q[2], q[3] & 0xff}), 50);
}

struct Scope {
    mgfx::Scope base;
    shape::StandIn ground{0x7dddc0u, &worldmath::WithGroundHeight, &StandGround};
    shape::StandIn outdoors{0x7e06e0u, &worldheights::HasFloorOrStructureAt, reinterpret_cast<const void *>(&StandOutdoors)};
    shape::StandIn groundOpen{0x7e0800u, &worldstructure::IsPositionSupported, &StandGroundOpen};
    shape::StandIn snow{0x7e0920u, &worldheights::IsDeckFoundationKind4Tile, reinterpret_cast<const void *>(&StandSnow)};
    shape::StandIn pointFlags{0x7e1420u, &worldheights::IsPointInLotRoadZone, reinterpret_cast<const void *>(&StandPointFlags)};
    shape::StandIn tileTest{0x7e2400u, &worldheights::AnyCornerAboveGround, reinterpret_cast<const void *>(&StandTileTest)};
};

// ---- the per-seed build ----
// The lot: width and height 0-3 (mostly 1-3), its corner mostly at 0 (a corner past 0 moves the quadrants past the
// ground grid: indices out of range), the quadrant box sometimes a tile wider than the grid.
inline void Build(uint32_t seed, drawfx::Cells &cells)
{
    mgfx::Build(seed, cells);
    mgfx::w.graphics.On(8, &Connect);
    mgfx::w.graphics.On(9, &Connect);
    mgfx::w.director.On(3, &GetClassObject);
    std::mt19937 rng(seed * 2654435761u + 17);
    s.salt = rng();
    s.width = rng() % 8 == 0 ? 0 : 1 + rng() % 3;
    s.height = rng() % 8 == 0 ? 0 : 1 + rng() % 3;
    s.minX = rng() % 6 == 0 ? 1 + rng() % 2 : 0;
    s.minY = rng() % 6 == 0 ? 1 + rng() % 2 : 0;
    s.maxX = s.minX + s.width - 1 + (rng() % 4 == 0);
    s.maxY = s.minY + s.height - 1 + (rng() % 4 == 0);

    s.world.Reset<kWorld>(800);
    s.world.Returns(39, &s.partitions);
    s.world.Returns(100, &s.support);
    s.world.On(57, &ByteTile);
    for (unsigned slot : {75u, 76u, 77u, 78u, 91u, 92u})
        s.world.Returns(slot, std::bit_cast<uint32_t>(float(int(rng() % 801) - 400) / 4.0f));
    s.world.Returns(81, uint32_t(s.minX));
    s.world.Returns(82, uint32_t(s.minY));
    s.world.Returns(83, uint32_t(s.maxX));
    s.world.Returns(84, uint32_t(s.maxY));
    s.world.Returns(85, uint32_t(s.width));
    s.world.Returns(86, uint32_t(s.height));
    s.support.Reset<kSupport>(801);
    s.support.On(10, &Outside);
    s.partitions.Reset<kPartitions>(802);
    s.partitions.On(79, &Partition);
    s.system.Reset<kSystem>(803);
    s.system.On(48, &LightMapManager);
    s.lights.Reset<kLights>(804);
    s.lights.On(14, &AcquireFloor);
    s.lights.On(18, &FloorUV);
    s.formatsManager.Reset<kFormatsManager>(805);
    s.formatsManager.On(3, &BeginFormat);
    s.formatsManager.On(5, &EndFormat);
    for (unsigned i = 0; i < 2; ++i) {
        Fake &f = s.statics[i];
        f.Reset<kStatic>(806 + i);
        f.On(2, &mgfx::HeldRelease);
        f.On(15, &StaticLock);
        f.On(18, &StaticSize);
        f.On(20, &StaticCreate);
        f.value[0] = 1;
    }
    s.ResetFakes(rng, 808);
    for (uint32_t &x : s.fill) x = rng() % 3 == 0 ? 0 : std::bit_cast<uint32_t>(float(int(rng() % 33) - 16) / 4.0f);

    cells.Set(kWorldCell, &s.world);
    cells.Set(kSystemCell, &s.system);
    cells.Set(kFormatsCell, &s.formatsManager);
    cells.Set(kFillXYCell, s.fill[0]);
    cells.Set(kFillXYCell + 4, s.fill[1]);
    cells.Set(kFillZCell, s.fill[2]);

    std::memset(s.vertexLock, 0xcd, sizeof s.vertexLock);
    std::memset(s.indexLock, 0xcd, sizeof s.indexLock);
    drawfx::AddRange(s.vertexLock, sizeof s.vertexLock, kVertexLockTag);
    drawfx::AddRange(s.indexLock, sizeof s.indexLock, kIndexLockTag);
    s.ResetBuffers(kDynamicTag, kContextTag);
    gNode = nullptr;
    RoleRecorder::sNode = nullptr;
}
inline nGZSceneGraph::cGeometryRenderContext *Context() { return s.Context(); }

// ---- nodes ----
using Factory = nTSSG::cILightSnowGeometryNode *(__cdecl *)();
inline uint8_t *BaseOf(nTSSG::cILightSnowGeometryNode *face) { return reinterpret_cast<uint8_t *>(face) - kFaceOffset; }
inline Factory Maker(difftest::Context &ctx, bool original)
{
    return original ? ctx.Original<Factory>(kFactory) : &cLightSnowGeometryNode::Create;
}
inline cIGZUnknown *FaceAt(uint8_t *base, unsigned via)
{
    static constexpr uint32_t kFaces[] = {0x00, 0x08, 0x14, 0x40, kFaceOffset, 0x164};
    return reinterpret_cast<cIGZUnknown *>(base + kFaces[via % 6]);
}
inline nTSSG::cILightSnowGeometryNode *Face(uint8_t *base)
{
    return reinterpret_cast<nTSSG::cILightSnowGeometryNode *>(base + kFaceOffset);
}
inline uint32_t CountOf(const uint8_t *base) { return reinterpret_cast<const uint32_t *>(base)[1]; }

// Each word's kind (mgfx::kWordKinds' cGeometryNode part, then this class's members); 'b' the low byte.
constexpr char kWordKinds[] = "xuxauxuu"      // +0x00 .. +0x1c
                              "uuuu"          // +0x20 the part's key
                              "xuah"          // +0x30 vbptr, name, segment, flags
                              "xau"           // +0x40 render face, subsets head, size
                              "uuuvvuuuuuu"   // +0x4c render info
                              "vvvvvv"        // +0x78 elements, +0x84 records
                              "uvua"          // +0x90 .. +0x9c
                              "vvvvvv"        // +0xa0 records24, +0xac bounds
                              "aaaa"          // +0xb8 .. +0xc4
                              "vvvvvv"        // +0xc8 listeners, +0xd4 parts
                              "a"             // +0xe0 container
                              "uuuu"          // +0xe4 key
                              "vvvvvvvvvvvv"  // +0xf4 .. +0x118 vectors
                              "uh"            // +0x124 flags, ready bytes
                              "aa"            // +0x12c format, declaration
                              "b"             // +0x134 software (a bool)
                              "uuu"           // +0x138 level, strides
                              "vuvu"          // +0x144 groups, +0x14c subset names
                              "u"             // +0x154 the last software draw's first index
                              "uxux";         // +0x158 vtordisp, face, vtordisp, face
static_assert(sizeof(kWordKinds) - 1 == kSize / 4, "a kind per word");

inline void NoteWords(const char *label, const uint8_t *node)
{
    std::vector<uint32_t> words;
    const uint32_t *word = reinterpret_cast<const uint32_t *>(node);
    for (unsigned k = 0; k < kSize / 4; ++k) {
        switch (kWordKinds[k]) {
        case 'u': words.push_back(word[k]); break;
        case 'a': words.push_back(Ptr(word[k])); break;
        case 'h': words.push_back(word[k] & 0xffff); break;
        case 'b': words.push_back(word[k] & 0xff); break;
        case 'v': words.push_back(word[k] != 0); break;
        default: break;
        }
    }
    const int32_t *vbtable = *reinterpret_cast<const int32_t *const *>(node + 0x30);
    words.insert(words.end(), {uint32_t(vbtable[0]), uint32_t(vbtable[1]), uint32_t(vbtable[2])});
    uint32_t roles[6];
    RolesOf(node, roles);
    words.insert(words.end(), roles, roles + 6);
    mgfx::EmitChunks(label, words);
}

// The ground grid's cells the grid never writes keep the fill vertex, whose v has three junk bytes in the original
// (ORIGINAL-BUG in BuildGround): for those cells only v's low byte is compared (a narrowing of an output the original
// does not determine, shown by unmasked runs differing; docs/subsystems/scenegraph.md, the SG-SNOW lane plan). A cell
// is unwritten when its offset in its column is odd and it is the column's last cell or the column is the last one.
inline bool GroundJunk(uint32_t index, int32_t strideX, int32_t width)
{
    if (strideX <= 0 || int32_t(index) >= (width + 1) * strideX) return false;
    const int32_t column = int32_t(index) / strideX, offset = int32_t(index) % strideX;
    return (offset & 1) && (column == width || offset == strideX - 1);
}
// Vertices (5 words each) into words; `ground` set: the first group's cells as above.
inline void VertexBits(std::vector<uint32_t> &words, const void *from, uint32_t count, bool ground, int32_t strideX)
{
    const uint32_t *v = static_cast<const uint32_t *>(from);
    for (uint32_t i = 0; i < count; ++i) {
        words.insert(words.end(), v + i * 5, v + i * 5 + 4);
        words.push_back(ground && GroundJunk(i, strideX, s.width) ? v[i * 5 + 4] & 0xff : v[i * 5 + 4]);
    }
}

inline void NoteCellText(const char *label, uint32_t handle)
{
    const int i = sgfx::gPool.Index(handle);
    sgfx::NoteText(label, i >= 0 ? sgfx::gPool.texts[i].c_str() : "(not pooled)");
}

// The node's members through the layout. `ground`: group 0 holds the ground grid (BuildGround ran).
inline void NoteContents(const char *label, const uint8_t *node, bool ground)
{
    const cLightSnowGeometryNode *n = SnowOf(node);
    std::vector<uint32_t> words;
    for (const auto &entry : n->mGroups) {
        const LightSnowGroup &g = entry.second;
        words.insert(words.end(), {uint32_t(entry.first), uint32_t(g.mFlag), uint32_t(g.mVertices.size()),
                                   uint32_t(g.mIndices.size())});
        VertexBits(words, g.mVertices.data(), uint32_t(g.mVertices.size()), ground && entry.first == 0, n->mStrideX);
        for (uint16_t i : g.mIndices) words.push_back(i);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsetNames) {
        sgfx::NoteText("subset name", entry.first.c_str());
        words.push_back(uint32_t(entry.second));
    }
    words.push_back(0xeeee);
    for (const auto &e : n->mElements) {
        for (unsigned k = 0; k < 13; ++k) words.push_back(k == 3 ? Ptr(ElementWords(e)[3]) : ElementWords(e)[k]);
        words.insert(words.end(), {e.mPrepared, e.mGroup, uint32_t(e.mIndices.size()), e.mPrimitiveType, e.mFirstIndex});
        words.insert(words.end(), {e.mBaseVertex, e.mStateBlockBaseVertex, e.mStride0, e.mStride1});
        for (const auto &r : e.mRefs) words.push_back(Ptr(r.mPtr));
        NoteCellText("element name", e.mName.mCell.mValue);
    }
    words.push_back(0xeeee);
    for (const auto &entry : n->mSubsets) {
        NoteCellText("subset", entry.first.mCell.mValue);
        words.push_back(entry.second);
    }
    words.push_back(0xeeee);
    for (const auto &r : n->mRecords) words.insert(words.end(), {Ptr(r.mRef.mPtr), r.mVertexCount, r.mBaseVertex, r.mStream1Start});
    words.push_back(0xeeee);
    for (const auto &r : n->mBoundingBoxes) mgfx::Bits(words, &r, sizeof r);
    words.insert(words.end(), InfoWords(n->mRenderInfo), InfoWords(n->mRenderInfo) + 11);
    mgfx::EmitChunks(label, words);
}

// The static locks (as far as the creates asked) and the dynamic ones' first bytes.
inline void NoteLocks(const char *label, const uint8_t *node, bool ground)
{
    std::vector<uint32_t> words;
    const uint32_t vertexBytes = std::min<uint32_t>(s.statics[0].value[2], kVertexLockBytes);
    const uint32_t indexBytes = std::min<uint32_t>(s.statics[1].value[2], kIndexLockEntries * 2);
    VertexBits(words, s.vertexLock, vertexBytes / 20, ground, SnowOf(node)->mStrideX);
    words.push_back(0xeeee);
    mgfx::Bits(words, s.indexLock, indexBytes & ~3u);
    if (indexBytes & 2) words.push_back(s.indexLock[indexBytes / 2 - 1]);
    mgfx::EmitChunks(label, words);
}

inline void NoteRefs(const char *label)
{
    drawfx::Call r;
    r.note = label;
    for (const Fake *f : {&mgfx::w.graphics, &mgfx::w.device, &mgfx::w.director, &mgfx::w.container, &mgfx::w.resource})
        r.words.push_back(uint32_t(f->refs));
    for (const Fake &f : mgfx::w.formats) r.words.push_back(uint32_t(f.refs));
    for (const Fake *f : {&s.world, &s.support, &s.partitions, &s.system, &s.lights, &s.formatsManager, &s.statics[0],
                          &s.statics[1], &s.device, &s.state, &s.dynamics[0], &s.dynamics[1], &s.dynamics[2],
                          &s.dynamics[3], &s.declaration})
        r.words.push_back(uint32_t(f->refs));
    drawfx::gLog.push_back(std::move(r));
}

// A node from either side's factory, counted once by the test, its range set, its first-index word set (the
// constructor leaves it).
inline uint8_t *Make(difftest::Context &ctx, bool original)
{
    nTSSG::cILightSnowGeometryNode *face = Maker(ctx, original)();
    uint8_t *const base = BaseOf(face);
    drawfx::AddRange(base, kSize, sgfx::kNodeTag);
    gNode = base;
    SnowOf(base)->mIndexBase = 0x1b1b1b1b;
    drawfx::Note("count", {CountOf(base), face->AddRef()});
    return base;
}

// The node's last reference dropped through its own face: the blocks freed, what the fakes and the pool hold.
inline void Drop(uint8_t *base)
{
    difftest::FreeRecorder freed;
    const uint32_t r = FaceAt(base, 4)->Release();
    gNode = nullptr;
    freed.Stop();
    size_t sizes[96];
    const size_t n = freed.SortedSizes(sizes, 96);
    drawfx::Call c;
    c.note = "freed";
    c.words.push_back(r);
    for (size_t i = 0; i < n; ++i) c.words.push_back(uint32_t(sizes[i]));
    drawfx::gLog.push_back(std::move(c));
    NoteRefs("fake refs");
    sgfx::gPool.NoteCounts();
    sgfx::gResources.NoteRefs();
}

// A held reference to one of the merged fixture's objects (their Release notes nothing here), or none a third of the time.
template <class Ref> void Hold(Ref &ref, std::mt19937 &rng)
{
    if (rng() % 3 != 0) {
        Fake &f = mgfx::w.objects[rng() % mgfx::kObjects];
        ++f.refs;
        ref.mPtr = reinterpret_cast<decltype(ref.mPtr)>(&f);
    }
}

// Groups made by the test (keys of both signs, 0-6 vertices of drawn bits, indices near the vertex count).
inline void MakeGroups(uint8_t *base, std::mt19937 &rng, unsigned groups)
{
    static constexpr int32_t kKeys[] = {0, 1, 2, 5, -3, 0x7fffffff, int32_t(0x80000000), 9};
    cLightSnowGeometryNode *n = SnowOf(base);
    for (unsigned g = 0; g < groups; ++g) {
        LightSnowGroup &group = n->mGroups[kKeys[rng() % 8]];
        const unsigned vertices = rng() % 7;
        for (unsigned k = 0; k < vertices; ++k)
            group.mVertices.push_back(LightSnowVertex{float(int(rng() % 65) - 32) / 4.0f, float(int(rng() % 65) - 32),
                                                      float(rng() % 9) / 2.0f, float(rng() % 5), float(rng() % 7) / 8.0f});
        const unsigned triangles = rng() % 4;
        for (unsigned k = 0; k < triangles * 3; ++k) group.mIndices.push_back(uint16_t(rng() % (vertices + 2)));
        if (rng() % 8 == 0) group.mIndices.push_back(uint16_t(rng() % 4)); // a partial triangle
    }
}

} // namespace lsfx
