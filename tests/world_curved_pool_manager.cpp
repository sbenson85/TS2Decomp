// nTSSG::cCurvedPoolManager (lane 261207b, WL-B2a) against the original, through the lotfx fixture (tests/lotfx.h).
//
// CurvedPool_Manager: per seed, a manager from the original factory 0x32b8d0 and one from ours, then the same random
// operations through their vtables (both faces): Init, Shutdown, Clear, Update, Load, LoadPools, SetWallPattern,
// SetWallMaskFlag, CreateScene, QueryInterface, DoMessage (the three messages and others, null, a message that is not
// standard) and the final Release. After each operation: the members, every map and set and the call log (world,
// curved pool queries, scene, shape ref node, shape, pool node, geometry, wall manager, light maps, material manager,
// wall partitions, wall extensions). The wall builder 0x32ae20 is not ours: one stand-in over the image serves both.
// Covered through those: AddRef and the +4 face's thunks (QueryInterface 0x32c5bd, Release 0x32c5e5), Init 0x32b940,
// Shutdown 0x32c8c0, RemoveWall 0x32c5f0 and ApplyMaterials 0x32b970.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - Pools are added, loaded or removed, and waiting walls applied, only while the pool node exists. In particular
//    Update is skipped when mask flags wait and there is no node: Clear keeps them, and the original then calls
//    through the null node (ORIGINAL-BUG in cCurvedPoolManager.cpp).
//  - CreateScene runs with the cached scene manager present.
//  - A wall pattern message carries a wall pattern change.
#include "lotfx.h"

#include "code_patch.h"
#include "free_recorder.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cWorldCurvedPoolQueries.h"

#include <cstdio>
#include <cstring>
#include <iterator>
#include <random>
#include <string>

namespace {

using lotfx::F;
using nTSSG::cCurvedPoolManager;
using nTSSG::WallSegment;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = cCurvedPoolManager;

// The fakes: lotfx's world-database helpers and reserved indices are free here (no planted world).
enum : unsigned {
    kShapeRef = lotfx::kSettings, kShape, kNode, kGeometry, kMaterials, kQueries, kWallManager, kLightMaps,
    kPartitionsFake, kWallWithNode, kWallBare, kWallNode, kWorld
};
static_assert(uint32_t(kWorld) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kMaterialCell = 0x10f8fcc;   // GetCachedQueriedObject's
constexpr uint32_t kPartitionCell = 0x10cc2b0;  // GetWallPartitions'
constexpr uint32_t evText = 0x70, evNames = 0x71, evStep = 0x72, evSegment = 0x73, evWall = 0x74;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}
template <class T> T *Ptr(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

void Words(Blob &b, const WallSegment &s)
{
    uint32_t w[6];
    std::memcpy(w, &s, sizeof w);
    b.insert(b.end(), w, w + 6);
}
void LogSegment(const WallSegment &s)
{
    uint32_t w[6];
    std::memcpy(w, &s, sizeof w);
    Ev(evSegment);
    for (uint32_t x : w) Ev(x);
}

// A few segments, below and not below level 0, so the maps see keys they hold.
WallSegment Segment(unsigned pick)
{
    WallSegment s{};
    s.from.x = float(pick % 3);
    s.from.y = float(pick % 2);
    s.from.level = pick % 8 < 6 ? -1 - int32_t(pick % 2) : int32_t(pick % 2);
    s.to.x = float(pick % 3 + 1);
    s.to.y = 2;
    s.to.level = s.from.level;
    return s;
}

// ---- the fakes ----
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[0]));
    LogText(Ptr<const char>(a[1]));
    return gRng() % 2;
}
uint32_t LowHalf(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff);
    return 0;
}
uint32_t NodeQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kGeometry));
    *Ptr<void *>(a[1]) = nullptr;
    return 0;
}
const char *const kNames[] = {"subA", "SUBA", "subB", "a_subset_name_well_past_any_small_string_buffer"};
const char *const kMaterialNames[] = {"floorTile", "poolWALL_side", "a_Stencil_material", "ground",
                                      "a_material_name_well_past_any_small_string_buffer"};
// ListSubsetNames (id, out)
uint32_t ListNames(Obj *, uint32_t *a)
{
    auto *names = Ptr<nTSSG::GeometrySubsetNames>(a[1]);
    Ev(evNames);
    Ev(a[0]);
    Ev(uint32_t(names->size()));
    for (unsigned k = gRng() % 3; k > 0; --k) {
        nTSSG::GeometrySubsetName entry{};
        entry.mName = kNames[gRng() % 4];
        entry.mMaterial = kMaterialNames[gRng() % 5];
        names->push_back(entry);
    }
    return (gRng() & 0xab00) | uint32_t(!names->empty() && gRng() % 5 != 0);
}
// FindSegmentName (segment, out)
uint32_t FindSegmentName(Obj *, uint32_t *a)
{
    LogSegment(*Ptr<const WallSegment>(a[0]));
    const bool found = gRng() % 4 != 0;
    if (found) *Ptr<GZServiceString>(a[1]) = kNames[gRng() % 4];
    return (gRng() & 0xcd00) | uint32_t(found);
}
uint32_t ListPools(Obj *, uint32_t *a)
{
    auto *ids = Ptr<nTSSG::CurvedPoolIds>(a[0]);
    for (unsigned k = gRng() % 4; k > 0; --k) ids->push_back(int32_t(gRng() % 6) - 1);
    return 0;
}
uint32_t PatternName(Obj *, uint32_t *a)
{
    Ev(*Ptr<const uint32_t>(a[0]));
    return P(kNames[*Ptr<const uint32_t>(a[0]) % 4]);
}
uint32_t PatternMaterial(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[0]));
    LogText(Ptr<const char>(a[1]));
    Ev(a[2] & 0xff);
    Ev(a[3]);
    Ev(a[4] & 0xff);
    Ev(a[5] & 0xff);
    return gRng() % 5;
}
uint32_t GetInfo(Obj *, uint32_t *a)
{
    const uint32_t info[5] = {P(kMaterialNames[a[1] % 5]), 0, 0, 1, 0};
    std::memcpy(Ptr<void>(a[0]), info, sizeof info);
    return a[0];
}
uint32_t WallUV(Obj *, uint32_t *a)
{
    LogSegment(*Ptr<const WallSegment>(a[0]));
    Ev(*Ptr<const uint32_t>(a[3]));
    if (gRng() % 3) *Ptr<uint32_t>(a[3]) = gRng() % 4;
    return 0;
}
uint32_t WallRecord(Obj *, uint32_t *a)
{
    LogSegment(*Ptr<const WallSegment>(a[1]));
    *Ptr<uint32_t>(a[0]) = gRng() % 9;
    return 0;
}
// The wall extension's slot 4: its segment out, its node back.
uint32_t GetWall(Obj *self, uint32_t *a)
{
    const bool bare = self == &F(kWallBare);
    *Ptr<WallSegment>(a[0]) = Segment(1);
    return bare ? 0 : P(&F(kWallNode));
}

// 0x32ae20 (thiscall, ret 4): a wall extension filed for the pool, as the builder does.
void __fastcall StandCreateWall(Manager *self, void *, int32_t id)
{
    Ev(evWall);
    Ev(svcfx::Norm(P(self)));
    Ev(uint32_t(id));
    if (gRng() % 5 == 0) return;
    Obj &wall = F(gRng() % 4 ? kWallWithNode : kWallBare);
    self->mWalls[id] = reinterpret_cast<nTSSG::cICurvedPoolWall *>(&wall);
    self->mPoolByWall[Segment(gRng() % 24)] = id;
}

// The wall pattern change the message carries.
struct Change : cIGZUnknown {
    uint32_t refs = 0; // nTSWorld::cWallPatternChange's layout
    uint32_t patternId = 0;
    WallSegment segment{};
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Ev(iid);
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
};

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 11);
    lotfx::Build();
    lotfx::Provide(0x65245517, kShapeRef);
    lotfx::Provide(nGZSceneGraph::cShape::kClassId, kShape);
    lotfx::Provide(nTSSG::cCurvedPoolGeometryNode::kTypeId, kNode);
    F(kShapeRef).Set(46, "p");
    F(kShapeRef).Set(94, "p");
    F(kShapeRef).Set(91, "x", 0, &LowHalf);
    F(kShape).Set(41, "pd", 1);
    F(kShape).Set(34, "xx", 0, &TwoTexts);
    F(kShape).Set(36, "xx", 0, &TwoTexts);
    F(kNode).Set(0, "dx", 0, &NodeQuery);
    F(kNode).Set(3, "d", 1);
    F(kNode).Set(4, "d", 1);
    F(kNode).Set(5, "dx", 0, &ListNames);
    F(kNode).Set(6, "xx", 0, &FindSegmentName);
    F(kGeometry).Set(34, 0, 1);
    F(kMaterials).Set(33, "xd", 0, &GetInfo);
    F(kQueries).Set(11, "x", 0, &ListPools);
    F(kWallManager).Set(27, "x", 0, &PatternName);
    F(kWallManager).Set(28, "xxxxxx", 0, &PatternMaterial);
    F(kLightMaps).Set(20, "xxxx", 0, &WallUV);
    F(kPartitionsFake).Set(51, "xx", 0, &WallRecord);
    F(kWallWithNode).Set(4, "x", 0, &GetWall);
    F(kWallBare).Set(4, "x", 0, &GetWall);
    F(lotfx::kStateService).Set(34, 0, &F(kWallManager));
    F(lotfx::kStateService).Set(48, 0, &F(kLightMaps));
    *GameAddress<void *>(kMaterialCell) = &F(kMaterials);
    *GameAddress<void *>(kPartitionCell) = &F(kPartitionsFake);
    *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
}

void DumpString(Blob &b, const char *s)
{
    b.push_back(uint32_t(std::strlen(s)));
    for (; *s; ++s) b.push_back(uint8_t(*s));
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(svcfx::Norm(P(m->mShapeRef.Get())));
    b.push_back(svcfx::Norm(P(m->mGeometry.Get())));
    b.push_back(svcfx::Norm(P(m->mNode.Get())));
    b.push_back(svcfx::Norm(P(m->mShape.Get())));
    b.push_back(uint32_t(m->mWalls.size()));
    for (const auto &[id, wall] : m->mWalls) {
        b.push_back(uint32_t(id));
        b.push_back(svcfx::Norm(P(wall.Get())));
    }
    b.push_back(uint32_t(m->mPoolByWall.size()));
    for (const auto &[segment, id] : m->mPoolByWall) {
        Words(b, segment);
        b.push_back(uint32_t(id));
    }
    b.push_back(uint32_t(m->mPendingPatterns.size()));
    for (const auto &[segment, id] : m->mPendingPatterns) {
        Words(b, segment);
        b.push_back(std::bit_cast<uint32_t>(id));
    }
    b.push_back(uint32_t(m->mPendingMaskFlags.size()));
    for (const auto &[segment, flag] : m->mPendingMaskFlags) {
        Words(b, segment);
        b.push_back(flag);
    }
    b.push_back(uint32_t(m->mSubsetMaterials.size()));
    for (const auto &[subset, material] : m->mSubsetMaterials) {
        DumpString(b, subset.ToChar());
        DumpString(b, material.ToChar());
    }
    b.push_back(uint32_t(m->mPools.size()));
    for (int32_t id : m->mPools) b.push_back(uint32_t(id));
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(m->mDirty);
    b.push_back(m->mUnidentified08);
    b.push_back(m->mInitialised);
    b.push_back(m->mRefCount);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

struct Counts {
    unsigned added = 0, removed = 0, forgot = 0, walls = 0, bare = 0, rebuilt = 0, bound = 0, patterns = 0, flags = 0,
             viaMessage = 0, loaded = 0, noWorld = 0, cleared = 0, freedAll = 0;
};

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    BuildSide(seed);
    Change change;
    Blob b;
    // The factory's manager, or (a quarter of the seeds) the hooked constructor 0x32a960 on memory of our own.
    Manager *m;
    if (seed % 4 == 1) {
        void *const memory = ::operator new(Manager::kSize);
        std::memset(memory, 0xcd, Manager::kSize);
        using Construct = Manager *(__fastcall *)(void *, void *);
        const Construct construct =
            original ? ctx.Original<Construct>(0x32a960) : &nTSSG::cCurvedPoolManagerAdapters::Construct;
        m = construct(memory, nullptr);
        b.push_back(m == memory);
    } else {
        m = original ? ctx.Original<Manager *(__cdecl *)()>(0x32b8d0)() : Manager::Create();
    }
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    auto load = [&] {
        lotfx::SetFirstFrame(int32_t(rng() % 3) - 1);
        Slot<void>(face0, 7);
    };
    auto standard = [&](uint32_t type, bool data, uint32_t value) {
        auto *message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(type);
        if (data) message->SetData1(value);
        if (type == Manager::kWallPatternMessage) message->SetIGZUnknown(&change);
        const bool r = Slot<bool>(face4, 3, static_cast<void *>(message));
        message->Release();
        return uint32_t(r);
    };
    // A segment some pool's wall holds (half the time, when there is one), else any.
    auto draw = [&] {
        if (!m->mPoolByWall.empty() && rng() % 2)
            return std::next(m->mPoolByWall.begin(), rng() % m->mPoolByWall.size())->first;
        return Segment(rng() % 24);
    };
    if (rng() % 8) load();

    for (unsigned step = 0, steps = 8 + rng() % 40; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        const bool node = bool(m->mNode);
        switch (rng() % 18) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1: r = uint8_t(Slot<bool>(face0, 4)); break; // Shutdown
        case 2: // Clear
            if (rng() % 3) break;
            lotfx::SetScene(rng() % 4 != 0);
            lotfx::SetFirstFrame(int32_t(rng() % 3) - 1);
            if (!original && node) ++counts.cleared;
            Slot<void>(face0, 5);
            lotfx::SetScene(true);
            break;
        case 3: // Update
        case 4:
        case 5:
            if (!node && !m->mPendingMaskFlags.empty()) break;
            if (!original) {
                if (m->mDirty && node) ++counts.rebuilt;
                counts.patterns += unsigned(m->mPendingPatterns.size());
                counts.flags += unsigned(m->mPendingMaskFlags.size());
                if (!m->mSubsetMaterials.empty() && m->mDirty) ++counts.bound;
            }
            Slot<void>(face0, 6);
            break;
        case 6:
            if (rng() % 3 == 0) load();
            break;
        case 7: { // LoadPools
            if (!node || rng() % 2) break;
            const unsigned world = rng() % 6;
            *GameAddress<void *>(worldsvc::kWorldDbCell) = world == 0 ? nullptr : &F(kWorld);
            F(kWorld).Set(38, 0, world == 1 ? nullptr : &F(kQueries));
            if (!original) ++(world < 2 ? counts.noWorld : counts.loaded);
            Slot<void>(face0, 8);
            *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
            break;
        }
        case 8: { // SetWallPattern
            const uint32_t pattern = rng() % 9;
            const WallSegment segment = draw();
            r = uint8_t(Slot<bool>(face0, 9, &pattern, &segment));
            break;
        }
        case 9: { // SetWallMaskFlag
            const WallSegment segment = draw();
            r = uint8_t(Slot<bool>(face0, 10, &segment, rng() % 2 != 0));
            break;
        }
        case 10: { // QueryInterface on either face
            static constexpr uint32_t kIids[] = {1, nTSSG::cICurvedPoolManager::kIid, Manager::kMessageTargetIid,
                                                 0x452294ab, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 5];
            const bool noOut = rng() % 8 == 0;
            r = uint8_t(Slot<bool>(face, 0, iid, noOut ? nullptr : &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 11: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr))); break; // DoMessage: null
        case 12: // DoMessage: a message that does not answer for the standard face
            F(kWallNode).Set(0, "dx", 0, &NodeQuery);
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&F(kWallNode))));
            break;
        case 13: { // a wall pattern change
            change.patternId = rng() % 9;
            change.segment = draw();
            if (!original && change.segment.from.level < 0 && m->mPoolByWall.count(change.segment)) ++counts.viaMessage;
            r = standard(Manager::kWallPatternMessage, false, 0);
            b.push_back(change.refs);
            break;
        }
        default: { // pools added and removed, and an unknown type
            static constexpr uint32_t kTypes[] = {Manager::kPoolAddedMessage, Manager::kPoolAddedMessage,
                                                  Manager::kPoolRemovedMessage, 0x1234};
            uint32_t type = kTypes[rng() % 4];
            if (!node) type = 0x1234; // narrowing (file comment)
            const int32_t id = int32_t(rng() % 6) - 1;
            const bool data = rng() % 10 != 0;
            if (!original && data) {
                if (type == Manager::kPoolAddedMessage) ++counts.added;
                if (type == Manager::kPoolRemovedMessage) {
                    ++counts.removed;
                    if (!m->mSubsetMaterials.empty()) ++counts.forgot;
                    const auto wall = m->mWalls.find(id);
                    if (wall != m->mWalls.end())
                        ++(P(wall->second.Get()) == P(&F(kWallBare)) ? counts.bare : counts.walls);
                }
            }
            r = standard(type, data, uint32_t(id));
            break;
        }
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face4, 2));
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[256];
        const size_t n = freed.SortedSizes(sizes, 256);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(CurvedPool_Manager, 0x32b8d0)
{
    // Also reached: the constructor 0x32a960, the destructors 0x32abe0 / 0x32ae00, QueryInterface 0x32c570, Release
    // 0x32c5d0, Clear 0x32c910, Update 0x32be60, Load 0x32b500, LoadPools 0x32bc60, SetWallPattern 0x32c850,
    // SetWallMaskFlag 0x32c720, CreateScene 0x32b380, DoMessage 0x32b5a0, ApplyMaterials 0x32b970, RemoveWall 0x32c5f0.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kMaterialCell, 0);
    cells.SetWord(kPartitionCell, 0);
    shape::StandIn createWall{0x32ae20u, &nTSSG::cCurvedPoolManager::CreateWall, reinterpret_cast<const void *>(&StandCreateWall)};
    Counts counts;
    constexpr uint32_t kSeeds = 3000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "manager", seed)) break;
    }
    if (counts.added < 1000 || counts.removed < 500 || counts.forgot < 40 || counts.walls < 100 || counts.bare < 30 ||
        counts.rebuilt < 500 || counts.bound < 40 || counts.patterns < 200 || counts.flags < 200 ||
        counts.viaMessage < 100 || counts.loaded < 200 || counts.noWorld < 100 || counts.cleared < 200 ||
        counts.freedAll < kSeeds)
        ctx.Fail("coverage: added %u removed %u forgot %u walls %u bare %u rebuilt %u bound %u patterns %u flags %u "
                 "message %u loaded %u noWorld %u cleared %u freed %u",
                 counts.added, counts.removed, counts.forgot, counts.walls, counts.bare, counts.rebuilt, counts.bound,
                 counts.patterns, counts.flags, counts.viaMessage, counts.loaded, counts.noWorld, counts.cleared,
                 counts.freedAll);
}
