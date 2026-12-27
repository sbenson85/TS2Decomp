// nTSSG::cAwningManager (lane 261207g, WL-B1d) against the original, through the lotfx fixture (tests/lotfx.h).
//
// Awning_Manager: per seed, a manager from the original factory 0x334310 and one from ours, then the same random
// operations through their vtables (both faces): Init, Shutdown, Clear, Update, SetLevels, Load, UpdateLevel,
// RebuildAll, QueryInterface, DoMessage (the view and weather messages, others, null, not standard) and the final
// Release (the second face reaches them through our adjustor thunks, 0x334a8d and 0x334ac5 in the original).
// After each operation: the levels, the waiting tiles, the tile extensions and the call log (world, rooms,
// scene, shape ref node, shape, awning node, geometry, bound node, model, toolbar, weather). 2000 seeds, allocations
// leak-checked; the status rows name only what is particular to each function.
// Stood in on both sides: worldlot::GetOrComputeAwningIndex (0x7f2880), worldlot::AwningKindAndTurns (0x7f2b50),
// the tile centre on the ground and the two tree walks (all ours, tested on their own).
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - The world's lowest level is at most 0, and the manager's levels are the world's (messages, tiles, SetLevels).
//  - UpdateLevel with the index one past the last level runs on our side only: the original reads out of range there
//    (ORIGINAL-BUG, fixed in ours), so ours must leave the log and state as if not called.
//  - The awning index stays under 40 (above it the game leaves the kind and turns unset).
//  - SetLevels and Clear run with a scene present.
#include "lotfx.h"

#include "free_recorder.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/SGUtilities.h"
#include "sg/cAwningGeometryNode.h"
#include "sg/cAwningManager.h"
#include "sg/cGeometryNode.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "world/WorldLotQueries.h"
#include "world/WorldTileMath.h"

#include <cstdio>
#include <cstring>
#include <random>

namespace {

using lotfx::F;
using nTSSG::AwningCell;
using nTSSG::AwningCells;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = nTSSG::cAwningManager;

// The fakes: lotfx's world-database helpers, object table and lot holder are free here (no planted world).
enum : unsigned {
    kShapeRef = lotfx::kSettings, kShape, kAwnings, kGeometry, kWorld, kRooms, kBound, kModel, kBox,
    kWeather = lotfx::kFirstFree, kToolbar, kBounded, kBound2,
    kShapeRef2 = lotfx::kLotLink, // the lot holder is not asked here either
};
static_assert(uint32_t(kBound2) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kToolbarCell = 0x10cc28c;
constexpr uint32_t evText = 0x70, evWords = 0x71, evStep = 0x72, evStand = 0x73;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)
uint32_t gEpoch;   // which tiles have an awning
std::vector<void *> gHeld; // the extensions the bound node was given

struct Counts {
    unsigned placed = 0, removed = 0, updated = 0, rebuilt = 0, lit = 0, unlit = 0, hidden = 0, replaced = 0,
             moved = 0, freed = 0;
};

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
void LogWords(const void *p, size_t words)
{
    Ev(evWords);
    for (size_t i = 0; i < words; ++i) Ev(static_cast<const uint32_t *>(p)[i]);
}
template <class T> T *At(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

uint32_t OneText(Obj *, uint32_t *a) { return LogText(At<char>(a[0])), 0; }
uint32_t TwoTexts(Obj *, uint32_t *a) { return LogText(At<char>(a[0])), LogText(At<char>(a[1])), gRng() % 2; }
uint32_t WordText(Obj *, uint32_t *a) { return Ev(a[0]), LogText(At<char>(a[1])), 0; }
uint32_t LowHalf(Obj *, uint32_t *a) { return Ev(a[0] & 0xffff), 0; }
uint32_t LowByte(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0; }
uint32_t Refuse(uint32_t out) { return *At<void *>(out) = nullptr, 0; }

uint32_t ShapeRefQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIBoundedNode::kIid && gRng() % 4) return lotfx::HandOut(a[1], F(kBounded));
    return Refuse(a[1]);
}
uint32_t AwningsQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kGeometry));
    return Refuse(a[1]);
}
void LogTiles(const AwningCells &tiles)
{
    Ev(uint32_t(tiles.size()));
    for (const AwningCell &tile : tiles) LogWords(&tile, 3);
}
uint32_t UpdateTiles(Obj *, uint32_t *a) { return LogTiles(*At<AwningCells>(a[0])), 1; }
const char *const kWords[] = {"awnA", "awnB", "a_quite_long_awning_material_name_past_the_small_buffer"};
uint32_t ListNames(Obj *, uint32_t *a)
{
    const AwningCells &tiles = *At<AwningCells>(a[0]);
    auto *names = At<nTSSG::AwningSubsetNames>(a[1]);
    LogTiles(tiles);
    Ev(uint32_t(names->size()));
    for (const AwningCell &tile : tiles)
        if (gRng() % 3) {
            nTSSG::AwningSubsetName entry;
            const char *word = kWords[gRng() % 3];
            char text[96];
            std::snprintf(text, sizeof text, "%s_sub[%u]", word, unsigned(gRng() % 3));
            entry.mName = text;
            entry.mMaterial = word;
            entry.mTile = tile;
            names->push_back(entry);
        }
    return (gRng() & 0xab00) | uint32_t(!names->empty() && gRng() % 8);
}
uint32_t FindModel(Obj *, uint32_t *a)
{
    const auto *source = At<nTSSG::AwningTileSource>(a[0]);
    Ev(uint32_t(source->mId));
    Ev(*At<uint32_t>(a[1]));
    Ev(svcfx::Norm(*At<uint32_t>(a[2])));
    if (gRng() % 6) lotfx::HandOut(a[2], F(kModel));
    return 0;
}
uint32_t gBoundsCell; // what the model's render info points at
uint32_t RenderInfo(Obj *, uint32_t *a)
{
    uint32_t *const info = At<uint32_t>(a[0]);
    for (int i = 0; i < 8; ++i) info[i] = 0;
    info[3] = gRng() % 4 == 0;
    gBoundsCell = gRng() % 4 ? P(&F(kBox)) : 0;
    info[7] = gRng() % 5 ? P(&gBoundsCell) : 0;
    return a[0];
}
uint32_t BoxQuery(Obj *, uint32_t *a)
{
    Ev(a[0]);
    if (gRng() % 4) return lotfx::HandOut(a[1], F(kBox));
    return Refuse(a[1]);
}
uint32_t Translation(Obj *, uint32_t *a) { return LogWords(At<void>(a[0]), 3), 0; }
uint32_t Rotation(Obj *, uint32_t *a) { return LogWords(At<void>(a[0]), 4), 0; }
uint32_t AddExtension(Obj *, uint32_t *a)
{
    auto *const extension = At<cIGZUnknown>(a[0]);
    Ev(extension->AddRef());
    difftest::NotCounted bookkeeping;
    gHeld.push_back(extension);
    return 1;
}
uint32_t Awning(Obj *, uint32_t *a)
{
    const AwningCell &tile = *At<AwningCell>(a[0]);
    LogWords(&tile, 3);
    const uint32_t hash = (uint32_t(tile.x) * 31 + uint32_t(tile.y) * 7 + uint32_t(tile.level) * 3 + gEpoch) % 5;
    return hash < 2 ? 0xffffffffu : hash;
}
uint32_t RoomAt(Obj *, uint32_t *a)
{
    LogWords(At<void>(a[0]), 3);
    Ev(a[1]);
    Ev(a[2]);
    return (gRng() % 2 ? 0u : 1 + gRng() % 3) | (gRng() % 2 ? 0x70000u : 0);
}

uint32_t __cdecl StandIndex(const AwningCell *tile, void *world)
{
    Ev(evStand), Ev(0x2880), LogWords(tile, 3), Ev(svcfx::Norm(P(world)));
    return gRng() % 40;
}
void __cdecl StandKindAndTurns(uint32_t index, int32_t *kind, int32_t *turns)
{
    Ev(evStand), Ev(0x2b50), Ev(index);
    *kind = int32_t(gRng() % 12);
    *turns = int32_t(gRng() % 11) - 3;
}
float *__cdecl StandCentreOnGround(float *out, const int32_t *tile)
{
    Ev(evStand), Ev(0xd660), LogWords(tile, 3);
    for (int k = 0; k < 3; ++k) out[k] = float(int32_t(gRng() % 200) - 100) / 8.0f;
    return out;
}
void StandResetShapes(nGZSceneGraph::cICompositionTreeNode *node) { Ev(evStand), Ev(0x7e60), Ev(svcfx::Norm(P(node))); }
void StandSetFlag(nGZSceneGraph::cICompositionTreeNode *node, uint32_t bit, uint32_t value)
{
    Ev(evStand), Ev(0xac50), Ev(svcfx::Norm(P(node))), Ev(bit), Ev(value & 0xff);
}

// The original RebuildAll calls the awning node directly (it has one class); these send it to the fake's slot.
uint32_t __fastcall DirectUpdateTiles(void *self, void *, const AwningCells *tiles)
{
    return (*static_cast<uint32_t(__thiscall ***)(void *, const AwningCells *)>(self))[3](self, tiles);
}
uint32_t __fastcall DirectRebuild(void *self, void *)
{
    return (*static_cast<uint32_t(__thiscall ***)(void *)>(self))[34](self);
}

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 11);
    gEpoch = seed;
    gHeld.clear();
    lotfx::Build();
    lotfx::Provide(0x65245517, kShapeRef);
    lotfx::Provide(nGZSceneGraph::cShape::kClassId, kShape);
    lotfx::Provide(nTSSG::cAwningGeometryNode::kTypeId, kAwnings);
    lotfx::Provide(0x5d3a239c, kBound);
    for (unsigned k : {kShapeRef, kShapeRef2}) {
        F(k).Set(0, "dx", 0, &ShapeRefQuery);
        F(k).Set(46, "p", 1);
        F(k).Set(91, "x", 0, &LowHalf);
        F(k).Set(94, "p");
    }
    F(kBounded).Set(66, "x", 0, &LowByte);
    F(kShape).Set(34, "xx", 0, &TwoTexts);
    F(kShape).Set(36, "xx", 0, &TwoTexts);
    F(kShape).Set(37, "dx", 0, &WordText);
    F(kShape).Set(38, "xx", 0, &TwoTexts);
    F(kShape).Set(40, "dx", 0, &WordText);
    F(kShape).Set(41, "pd", 1);
    F(kAwnings).Set(0, "dx", 0, &AwningsQuery);
    F(kAwnings).Set(3, "x", 0, &UpdateTiles);
    F(kAwnings).Set(4, "xx", 0, &ListNames);
    F(kAwnings).Set(5, "xxx", 0, &FindModel);
    F(kGeometry).Set(34, 0, 1);
    for (unsigned k : {kBound, kBound2}) {
        F(k).Set(22, "x", 0, &AddExtension);
        F(k).Set(29, "dd", 1);
        F(k).Set(64, "x", 0, &Translation);
        F(k).Set(65, "x", 0, &Rotation);
        F(k).Set(77, "p", 1);
    }
    F(kModel).Set(52, "x", 0, &RenderInfo);
    F(kBox).Set(0, "dx", 0, &BoxQuery);
    F(lotfx::kSceneManager).Set(11, "pp", 1);
    F(kWorld).Set(39, 0, &F(kRooms));
    F(kWorld).Set(59, "x", 0, &Awning);
    F(kWorld).Set(81, 0, 0u);
    F(kWorld).Set(82, 0, 0u);
    F(kWorld).Set(83, 0, 1);
    F(kWorld).Set(84, 0, 1);
    F(kRooms).Set(80, "xdd", 0, &RoomAt);
    F(kToolbar).Set(23, 0, 0u);
    F(lotfx::kApp).Set(33, 0, &F(kWeather));
    F(kWeather).Set(29, 0, 0u);
    F(kWeather).Set(31, 0, 0u);
    *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
    *GameAddress<void *>(kToolbarCell) = &F(kToolbar);
}

int32_t gMin, gMax; // the world's levels
void SetWorld(int32_t low, int32_t high)
{
    gMin = low;
    gMax = high;
    F(kWorld).Set(88, 0, uint32_t(low));
    F(kWorld).Set(89, 0, uint32_t(high));
    F(kWorld).Set(90, 0, uint32_t(high - low + 1));
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(uint32_t(m->mLevels.size()));
    for (const auto &level : m->mLevels) {
        b.push_back(svcfx::Norm(P(level.mShapeRef.Get())));
        b.push_back(svcfx::Norm(P(level.mGeometry.Get())));
        b.push_back(svcfx::Norm(P(level.mAwnings.Get())));
        b.push_back(svcfx::Norm(P(level.mShape.Get())));
        b.push_back(level.mDirty);
    }
    auto cell = [&b](const AwningCell &t) {
        b.push_back(uint32_t(t.x));
        b.push_back(uint32_t(t.y));
        b.push_back(uint32_t(t.level));
    };
    b.push_back(uint32_t(m->mTiles.size()));
    for (const AwningCell &tile : m->mTiles) cell(tile);
    b.push_back(uint32_t(m->mExtensions.size()));
    for (const auto &entry : m->mExtensions) {
        cell(entry.first);
        AwningCell stored;
        b.push_back(svcfx::Norm(P(entry.second->GetData(&stored))));
        cell(stored);
        entry.second->AddRef();
        b.push_back(entry.second->Release());
    }
    b.push_back(m->mLoaded);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(m->mInitialised);
    b.push_back(m->mRefCount);
    b.push_back(m->mWeatherLit);
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    BuildSide(seed);
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x334310)() : Manager::Create();
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    DumpManager(b, m);

    SetWorld(rng() % 3 ? 0 : -int32_t(rng() % 3), int32_t(rng() % 4));
    auto scene = [&] {
        lotfx::SetFirstFrame(int32_t(rng() % 3) - 1);
        F(lotfx::kSceneManager).Set(20, 0, uint32_t(int32_t(rng() % 8) - 2)); // LastFrame
    };
    scene();
    if (rng() % 8) Slot<void>(face0, 8);
    if (rng() % 3 && !m->mLevels.empty()) Slot<void>(face0, 10);

    auto send = [&](uint32_t type, uint32_t d1, uint32_t d3, uint32_t d4) {
        auto *message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(type);
        message->SetData1(d1);
        message->SetData3(d3);
        message->SetData4(d4);
        const bool r = Slot<bool>(face4, 3, static_cast<void *>(message));
        message->Release();
        return uint32_t(uint8_t(r));
    };
    auto someTiles = [&] {
        AwningCells tiles;
        for (unsigned n = rng() % 5; n > 0; --n)
            tiles.push_back({int32_t(rng() % 2), int32_t(rng() % 2), gMin + int32_t(rng() % m->mLevels.size())});
        return tiles;
    };

    for (unsigned step = 0, steps = 6 + rng() % 24; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        const bool loaded = !m->mLevels.empty();
        // Every level is made with the one shape ref the class id hands out: give the odd ones their own, so
        // which level a call goes to shows.
        for (size_t i = 1; i < m->mLevels.size(); i += 2)
            if (m->mLevels[i].mShapeRef)
                m->mLevels[i].mShapeRef = reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(&F(kShapeRef2));
        lotfx::Provide(0x5d3a239c, rng() % 2 ? kBound : kBound2);
        if (rng() % 4 == 0) gEpoch = rng();
        switch (rng() % 22) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1: r = uint8_t(Slot<bool>(face0, 4)); break; // Shutdown
        case 2: // Clear
            if (rng() % 2) break;
            scene();
            Slot<void>(face0, 5);
            break;
        case 3: // Update
        case 4:
            if (!original && m->mLoaded)
                for (const auto &level : m->mLevels) counts.rebuilt += level.mDirty;
            Slot<void>(face0, 6);
            break;
        case 5: { // SetLevels
            if (!loaded) break;
            int32_t low = gMin + int32_t(rng() % 5) - 2;
            if (low > 0) low = 0;
            if (rng() % 6 == 0) low = -9; // may leave no overlap
            int32_t high = low + int32_t(rng() % 4);
            if (rng() % 6 == 0) low = gMin, high = gMax; // unchanged
            scene();
            if (!original) {
                if (low > gMax || high < gMin) ++counts.replaced;
                else if (low != gMin || high != gMax) ++counts.moved;
            }
            SetWorld(low, high);
            Slot<void>(face0, 7, low, high);
            break;
        }
        case 6: // Load
            if (rng() % 3 == 0) {
                scene();
                SetWorld(rng() % 3 ? 0 : -int32_t(rng() % 3), int32_t(rng() % 4));
                Slot<void>(face0, 5);
                Slot<void>(face0, 8);
            }
            break;
        case 7:
        case 8:
        case 9: { // UpdateLevel
            if (!loaded) break;
            const AwningCells tiles = someTiles();
            uint32_t index = rng() % uint32_t(m->mLevels.size());
            if (rng() % 8 == 0) index = uint32_t(m->mLevels.size()) + rng() % 3;
            const size_t before = m->mExtensions.size();
            if (!original || index != m->mLevels.size()) Slot<void>(face0, 9, index, &tiles);
            if (!original) {
                ++counts.updated;
                if (m->mExtensions.size() > before) ++counts.placed;
                if (m->mExtensions.size() < before) ++counts.removed;
            }
            break;
        }
        case 10: // RebuildAll
            if (loaded && rng() % 2) Slot<void>(face0, 10);
            break;
        case 11: { // QueryInterface on either face
            static constexpr uint32_t kIids[] = {1, Manager::kIid, Manager::kMessageTargetIid, 0x452294ab, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 5];
            const bool noOut = rng() % 8 == 0;
            r = uint8_t(Slot<bool>(face, 0, iid, noOut ? nullptr : &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 12: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr))); break; // DoMessage: null
        case 13: // DoMessage: not standard
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&F(kAwnings))));
            break;
        case 14:
        case 15:
        case 16: { // the weather messages (and one that is none)
            static constexpr uint32_t kTypes[] = {Manager::kWeatherMessageA, Manager::kWeatherMessageB,
                                                  Manager::kWeatherMessageC, Manager::kWeatherMessageD, 0x1234};
            static constexpr uint32_t kModes[] = {0, 2, 3, 4, 5, 11};
            F(kToolbar).Set(23, 0, kModes[rng() % 3 ? 0 : rng() % 6]);
            F(lotfx::kApp).Set(33, 0, rng() % 6 ? &F(kWeather) : nullptr);
            F(kWeather).Set(29, 0, rng() % 3);
            F(kWeather).Set(31, 0, rng() % 3 ? 1 : rng() % 3);
            const bool was = m->mWeatherLit;
            r = send(kTypes[rng() % 5], 0, 0, 0);
            if (!original && loaded && was != m->mWeatherLit) ++(was ? counts.unlit : counts.lit);
            break;
        }
        default: { // the view message
            if (!loaded) break;
            const int32_t level = gMin + int32_t(rng() % m->mLevels.size());
            const int32_t viewed = int32_t(rng() % 6) - 3;
            if (!original && m->mLoaded) ++counts.hidden;
            r = send(rng() % 8 ? Manager::kViewChangedMessage : 0x1234, uint32_t(level), rng() % 5, uint32_t(viewed));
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
        if (!original && gone) ++counts.freed;
        size_t sizes[256];
        const size_t n = freed.SortedSizes(sizes, 256);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    for (void *extension : gHeld) b.push_back(static_cast<cIGZUnknown *>(extension)->Release());
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Awning_Manager, 0x334310)
{
    // Also reached: the constructor 0x3335a0, destructors 0x3337e0 / 0x333900, QueryInterface 0x334a40, Release
    // 0x334ab0, Init 0x3343c0, Shutdown 0x335050, Clear 0x3350a0, Update 0x334980, SetLevels 0x334c40, Load 0x334140,
    // UpdateLevel 0x333e00, RebuildAll 0x334620, DoMessage 0x3341f0, DropLevels 0x333ef0, CreateLevel 0x333fc0,
    // LevelAt 0x319f10, BindLevelMaterials 0x3343f0, PlaceTile 0x333920, RemoveTile 0x334ad0, SetLevelHidden 0x335010,
    // UpdateWeatherLight 0x3350e0.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kToolbarCell, 0);
    shape::StandIn index{0x7f2880u, &worldlot::GetOrComputeAwningIndex, shape::CodeOf(&StandIndex)};
    shape::StandIn kind{0x7f2b50u, &worldlot::AwningKindAndTurns, &StandKindAndTurns};
    shape::StandIn centre{0x7dd660u, &worldmath::TileCentreOnGround, &StandCentreOnGround};
    shape::StandIn reset{0xae7e60u, &nGZSceneGraph::ResetShapesInTree, &StandResetShapes};
    shape::StandIn flag{0xaeac50u, &nGZSceneGraph::SetFlagInTree, &StandSetFlag};
    shape::CodePatch updateTiles{0x332f90u, shape::CodeOf(&DirectUpdateTiles)};
    shape::CodePatch rebuild{0x331920u, shape::CodeOf(&DirectRebuild)};
    // The hooked constructor entry (0x3335a0) builds our manager in the caller's memory.
    {
        alignas(nTSSG::cAwningManager) static unsigned char memory[nTSSG::cAwningManager::kSize];
        nTSSG::cAwningManager *const made = nTSSG::cAwningManagerAdapters::Construct(memory, nullptr);
        if (static_cast<void *>(made) != memory || made->mRefCount != 0 || made->mLoaded || !made->mLevels.empty())
            ctx.Fail("construct: the manager is not built in place");
        made->~cAwningManager();
    }
    Counts counts;
    constexpr uint32_t kSeeds = 2000;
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
    if (counts.placed < 300 || counts.removed < 100 || counts.updated < 1000 || counts.rebuilt < 200 ||
        counts.lit < 100 || counts.unlit < 50 || counts.hidden < 500 || counts.replaced < 50 || counts.moved < 300 ||
        counts.freed < kSeeds)
        ctx.Fail("coverage: placed %u removed %u updated %u rebuilt %u lit %u unlit %u hidden %u replaced %u moved %u "
                 "freed %u",
                 counts.placed, counts.removed, counts.updated, counts.rebuilt, counts.lit, counts.unlit, counts.hidden,
                 counts.replaced, counts.moved, counts.freed);
}
