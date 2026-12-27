// nTSSG::cRugManager (lane 261207a, WL-B1a) against the original, through the lotfx fixture (tests/lotfx.h).
//
// Rug_Manager: per seed, a manager from the original factory 0x319290 and one from ours, then the same random operations
// through their vtables (both faces): Init, Shutdown, Load, SetLevels, Clear, Update, FindObjectByName, QueryInterface,
// DoMessage (the three rug messages and others, null, a message that is not standard) and the final Release. After each
// operation: the levels, the waiting objects, both name maps, the message ids and the call log (world, scene, shape ref
// node, shape, rug node, geometry, material manager and definitions, object table, game objects).
// Covered through those: AddRef 0x318b80 and the +4 face's thunks (AddRef 0x318b88, QueryInterface 0x319edd, Release
// 0x319f05), Init 0x319300, Shutdown 0x31a350 and the level emptying 0x318d00.
//
// Narrowing (docs/verification.md): what the game keeps true and neither side checks.
//  - A rug message's object is on a level the manager has, and the world's level range is the manager's.
//  - SetLevels is only called with the world already at the new range and a scene present; Clear with a scene.
//  - Part names carry their "_page<n>" (AddSource's format); without it the original reads the name from past its end.
#include "lotfx.h"

#include "free_recorder.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cGeometryNode.h"
#include "sg/cMaterialManager.h"
#include "sg/cRugManager.h"
#include "sg/cShape.h"

#include <cstdio>
#include <cstring>
#include <random>
#include <string>

namespace {

using lotfx::F;
using nTSSG::cRugManager;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using Manager = cRugManager;

// The fakes: lotfx's world-database helpers and reserved indices are free here (no planted world).
enum : unsigned {
    kShapeRef = lotfx::kSettings, kShape, kRugs, kGeometry, kMaterials, kDefinition, kClone, kWorld
};
static_assert(uint32_t(kWorld) < uint32_t(lotfx::kFirstFree), "fits");
constexpr uint32_t kManagerTag = 0x6d000000;
constexpr uint32_t kMaterialCell = 0x10f8fcc; // GetCachedQueriedObject's
constexpr uint32_t evText = 0x70, evNames = 0x71, evStep = 0x72;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)
int32_t gMin, gMax; // the world's levels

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
const char *Text(uint32_t a) { return reinterpret_cast<const char *>(uintptr_t(a)); }

uint32_t OneText(Obj *, uint32_t *a)
{
    LogText(Text(a[0]));
    return 0;
}
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(Text(a[0]));
    LogText(Text(a[1]));
    return gRng() % 2;
}
uint32_t LowHalf(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff);
    return 0;
}
uint32_t RugQuery(Obj *, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIGeometryNode::kIid) return lotfx::HandOut(a[1], F(kGeometry));
    *reinterpret_cast<void **>(uintptr_t(a[1])) = nullptr;
    return 0;
}
// ListSubsetNames (source, out): 0-2 names "<word>_sub[<n>]_0x1_page<k>"; materials and pages repeat across calls, so
// the name maps see keys they already hold, also in another case.
const char *const kSubsets[] = {"rugA", "RUGA", "rugB", "a_rug_material_name_past_a_small_string_buffer"};
uint32_t ListNames(Obj *, uint32_t *a)
{
    auto *names = reinterpret_cast<nTSSG::GeometrySubsetNames *>(uintptr_t(a[1]));
    Ev(evNames);
    Ev(uint32_t(names->size()));
    for (unsigned k = gRng() % 3; k > 0; --k) {
        nTSSG::GeometrySubsetName entry{};
        const char *word = kSubsets[gRng() % 4];
        const unsigned sub = gRng() % 3;
        const unsigned page = gRng() % 3 ? gRng() % 3 : 10 + gRng() % 3;
        char text[96];
        std::snprintf(text, sizeof text, "%s_sub[%u]_0x1_page%u", word, sub, page);
        entry.mName = text;
        entry.mMaterial = word;
        names->push_back(entry);
    }
    return (gRng() & 0xab00) | uint32_t(!names->empty());
}

// ---- the material manager and definitions ----
const char *const kTextures[] = {"tex", "TEX", "a_texture_name_long_enough_to_leave_a_small_string_buffer", ""};
uint32_t FindOrLoad(Obj *, uint32_t *a)
{
    LogText(Text(a[0]));
    return uint32_t(std::strlen(Text(a[0]))) % 7;
}
uint32_t IsLoaded(Obj *, uint32_t *a)
{
    LogText(Text(a[0]));
    return (gRng() & 0xcd00) | uint32_t(gRng() % 3 != 0);
}
uint32_t GetInfo(Obj *, uint32_t *a)
{
    const uint32_t info[5] = {0x1000 + a[1], P(&F(kDefinition)), 0, 1, 0};
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), info, sizeof info);
    return a[0];
}
uint32_t FindProperty(Obj *, uint32_t *a)
{
    LogText(Text(a[0]));
    return P(kTextures[gRng() % 4]);
}
uint32_t FindByName(Obj *, uint32_t *a) { return a[0] * 3 + 7; } // the object table's slot 30

void BuildSide(uint32_t seed, unsigned objects)
{
    gRng.seed(seed * 2654435761u + 11);
    lotfx::Build();
    lotfx::ResetObjects(objects);
    std::mt19937 rng(seed);
    for (unsigned i = 0; i < objects; ++i) {
        lotfx::Object &o = lotfx::GameObject(i);
        o.tile[0] = int32_t(i);
        o.tile[1] = 2;
        o.kind = rng() % 2 ? 3u : rng() % 6;
        if (rng() % 2) o.kind |= 0xabcd0000u;
    }
    if (seed % 3 == 0) lotfx::GameObject(objects - 1).id = uint16_t(0xff00u | objects); // a negative id
    lotfx::Provide(0x65245517, kShapeRef);
    lotfx::Provide(nGZSceneGraph::cShape::kClassId, kShape);
    lotfx::Provide(nTSSG::cRugGeometryNode::kTypeId, kRugs);
    F(kShapeRef).Set(94, "p");
    F(kShapeRef).Set(91, "x", 0, &LowHalf);
    F(kShape).Set(41, "pd", 1);
    F(kShape).Set(34, "xx", 0, &TwoTexts);
    F(kShape).Set(36, "xx", 0, &TwoTexts);
    F(kRugs).Set(0, "dx", 0, &RugQuery);
    F(kRugs).Set(3, "p", 1);
    F(kRugs).Set(4, "p", 1);
    F(kRugs).Set(5, "px", 0, &ListNames);
    F(kGeometry).Set(34, 0, 1);
    F(kMaterials).Set(19, "x", 0, &FindOrLoad);
    F(kMaterials).Set(20, "d");
    F(kMaterials).Set(21, "d");
    F(kMaterials).Set(23, "pd", 1);
    F(kMaterials).Set(31, "x", 0, &IsLoaded);
    F(kMaterials).Set(33, "xd", 0, &GetInfo);
    F(kDefinition).Set(7, 0, &F(kClone));
    F(kDefinition).Set(23, "x", 0, &FindProperty);
    F(kClone).Set(10, "x", 0, &OneText);
    F(kClone).Set(13, "xx", 0, &TwoTexts);
    F(lotfx::kObjectTable).Set(30, "d", 0, &FindByName);
    *GameAddress<void *>(kMaterialCell) = &F(kMaterials);
    *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
}

void SetWorld(int32_t low, int32_t high)
{
    gMin = low;
    gMax = high;
    F(kWorld).Set(88, 0, uint32_t(low));
    F(kWorld).Set(89, 0, uint32_t(high));
    F(kWorld).Set(90, 0, uint32_t(high - low + 1));
}

void DumpName(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (char c : s) b.push_back(uint8_t(c));
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(uint32_t(m->mLevels.size()));
    for (const auto &level : m->mLevels) {
        b.push_back(svcfx::Norm(P(level.mShapeRef.Get())));
        b.push_back(svcfx::Norm(P(level.mGeometry.Get())));
        b.push_back(svcfx::Norm(P(level.mRugs.Get())));
        b.push_back(svcfx::Norm(P(level.mShape.Get())));
        b.push_back(level.mDirty);
    }
    b.push_back(uint32_t(m->mPending.size()));
    for (const auto &entry : m->mPending) {
        b.push_back(entry.first);
        b.push_back(svcfx::Norm(P(entry.second.Get())));
    }
    b.push_back(uint32_t(m->mObjectByName.size()));
    for (const auto &entry : m->mObjectByName) {
        DumpName(b, entry.first);
        b.push_back(uint32_t(entry.second));
    }
    b.push_back(uint32_t(m->mNameByObject.size()));
    for (const auto &entry : m->mNameByObject) {
        b.push_back(uint32_t(entry.first));
        DumpName(b, entry.second);
    }
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(uint32_t(m->mMinLevel));
    b.push_back(m->mInitialised);
    b.push_back(m->mRefCount);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

struct Counts {
    unsigned added = 0, removed = 0, bound = 0, ground = 0, forgot = 0, found = 0, grown = 0, shrunk = 0, replaced = 0,
             unframed = 0, freedAll = 0;
};

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    const unsigned objects = 1 + rng() % lotfx::kObjects;
    BuildSide(seed, objects);
    Blob b;
    Manager *m = original ? ctx.Original<Manager *(__cdecl *)()>(0x319290)() : Manager::Create();
    b.push_back(m != nullptr);
    svcfx::AddRange(m, Manager::kSize, kManagerTag);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));

    const int32_t startMin = rng() % 3 ? 0 : -int32_t(rng() % 3);
    const int32_t startMax = startMin + int32_t(rng() % 4);
    SetWorld(startMin, startMax);
    auto load = [&] {
        lotfx::SetFirstFrame(int32_t(rng() % 3) - 1);
        F(lotfx::kSceneManager).Set(20, 0, uint32_t(int32_t(rng() % 8) - 2)); // LastFrame
        Slot<void>(face0, 8);
    };
    if (rng() % 8) load();

    for (unsigned step = 0, steps = 6 + rng() % 30; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        // The manager's levels are the world's (narrowing): messages and SetLevels only then.
        const bool loaded = !m->mLevels.empty();
        switch (rng() % 20) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break; // Init
        case 1: r = uint8_t(Slot<bool>(face0, 4)); break; // Shutdown
        case 2: { // Clear
            const int32_t first = int32_t(rng() % 3) - 1;
            const int32_t last = int32_t(rng() % 6) - 2;
            lotfx::SetFirstFrame(first);
            F(lotfx::kSceneManager).Set(20, 0, uint32_t(last));
            if (!original && loaded && first + int32_t(m->mLevels.size()) - 1 > last) ++counts.unframed;
            Slot<void>(face0, 5);
            break;
        }
        case 3: // Update
        case 4:
        case 5:
            if (!original)
                for (const auto &entry : m->mPending)
                    if (entry.first < m->mLevels.size() && m->mLevels[entry.first].mDirty) {
                        ++counts.bound;
                        if (int32_t(entry.first) + gMin == 0) ++counts.ground;
                    }
            Slot<void>(face0, 6);
            break;
        case 6: { // SetLevels
            if (!loaded) break;
            int32_t low = gMin + int32_t(rng() % 5) - 2;
            if (rng() % 6 == 0) low += rng() % 2 ? 9 : -9; // no overlap
            int32_t high = low + int32_t(rng() % 4);
            if (rng() % 6 == 0) low = gMin, high = gMax; // unchanged
            if (!original) {
                if (low > gMax || high < gMin) ++counts.replaced;
                else {
                    if (low < gMin || high > gMax) ++counts.grown;
                    if (low > gMin || high < gMax) ++counts.shrunk;
                }
            }
            // The waiting objects keep their level indexes, which a new range can put past the end: BindLevelMaterials
            // skips those.
            SetWorld(low, high);
            Slot<void>(face0, 7, low, high);
            break;
        }
        case 7:
            if (rng() % 3 == 0) load();
            break;
        case 8: { // FindObjectByName: a name the map holds (maybe in another case) or one it does not
            std::string name = "RugMaterial_none";
            if (!m->mObjectByName.empty() && rng() % 4) {
                auto it = m->mObjectByName.begin();
                std::advance(it, rng() % m->mObjectByName.size());
                name = it->first;
                if (rng() % 2)
                    for (char &c : name) c = char(std::toupper(uint8_t(c)));
                if (!original) ++counts.found;
            }
            r = uint32_t(Slot<int32_t>(face0, 9, name.c_str()));
            break;
        }
        case 9: { // QueryInterface on either face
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
        case 10: r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr))); break; // DoMessage: null
        case 11: // DoMessage: not standard
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&lotfx::GameObject(rng() % objects))));
            break;
        default: { // DoMessage: a standard message
            static constexpr uint32_t kTypes[] = {Manager::kRugAddedMessage,   Manager::kRugAddedMessage,
                                                  Manager::kRugRemovedMessage, Manager::kRugChangedMessage, 0x1234};
            uint32_t type = kTypes[rng() % 5];
            if (!loaded) type = 0x1234; // narrowing (file comment)
            const unsigned pick = rng() % objects;
            lotfx::Object &object = lotfx::GameObject(pick);
            if (loaded) object.tile[2] = gMin + int32_t(rng() % m->mLevels.size());
            const bool none = rng() % 10 == 0;
            if (!original && !none) {
                if (type == Manager::kRugAddedMessage) ++counts.added;
                if (type == Manager::kRugRemovedMessage) ++counts.removed;
                if (type != Manager::kRugAddedMessage && type != 0x1234 &&
                    m->mNameByObject.count(int16_t(object.id)))
                    ++counts.forgot;
            }
            auto *message = new cRZMessage2Standard;
            message->AddRef();
            message->SetType(type);
            message->SetVoid1(none ? nullptr : &object);
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(message)));
            message->Release();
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
    lotfx::DumpObjects(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Rug_Manager, 0x319290)
{
    // Also reached: the constructor 0x318830, the destructors 0x318ad0 / 0x318b60, QueryInterface 0x319e90, Release
    // 0x319ef0, Clear 0x31a440, Update 0x319cf0, SetLevels 0x319f80, Load 0x318e20, CreateLevel 0x318ec0,
    // FindObjectByName 0x319c20, DoMessage 0x319040, BindLevelMaterials 0x319330, its helpers 0x319d50 / 0x31a380 /
    // 0x318b90; Init 0x319300, Shutdown 0x31a350.
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.SetWord(kMaterialCell, 0);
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
    if (counts.added < 500 || counts.removed < 300 || counts.bound < 300 || counts.ground < 50 || counts.forgot < 100 ||
        counts.found < 100 || counts.grown < 200 || counts.shrunk < 200 || counts.replaced < 100 || counts.unframed < 100 ||
        counts.freedAll < kSeeds)
        ctx.Fail("coverage: added %u removed %u bound %u ground %u forgot %u found %u grown %u shrunk %u replaced %u "
                 "unframed %u freed %u",
                 counts.added, counts.removed, counts.bound, counts.ground, counts.forgot, counts.found, counts.grown,
                 counts.shrunk, counts.replaced, counts.unframed, counts.freedAll);
}
