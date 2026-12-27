// nTSSG::cNHoodAutomata (lane 261216b, src/ts/nTSSGNHoodAutomata.{h,cpp}): differential tests for the complete MI class
// (0x7c bytes: cRZUnknown +0, cINHoodAutomata +8, cIGZMessageTarget2 +0xc) and all private/static helpers.
//
// RVAs covered:
//   0x2b48b0 Create, 0x2b3c60 cNHoodAutomata, 0x2b42c0 ~cNHoodAutomata, 0x2b4400 DeletingDestructor,
//   0x2b5230 QueryInterface (+8 thunk 0x2b527b, +0xc thunk 0x2b5283),
//   0x2b49b0 Initialize, 0x2b54e0 Shutdown, 0x2b51d0 Update, 0x2b5490 SetCarsOnRight,
//   0x2b5480 SetEffectName (library tail-jump, no status row / not hooked), 0x2b4670 DoMessage,
//   0x2b4ce0 LoadTrackConfig, 0x2b5290 ParseTrackKey, 0x2b4ba0 BuildLeftHandTracks,
//   0x2b44d0 RebuildPaths,
//   0x2b4420 BuildRoadGroupPath, 0x2b4770 AppendTileTrack, 0x2b4920 ResolveTileTurn,
//   0x2b5120 StopEffects, 0x2b55f0 StartEffects.
//
// Narrowings:
//   - Construct (0x2b3c60): +0x13 padding byte and +0x78..+0x7b (mUnidentified78) are untouched by the original ctor;
//     the test compares all initialised fields [0x00..0x78) excluding +0x13.
//   - LoadTrackConfig (0x2b4ce0): ORIGINAL-BUG at 0x2b5085 calls BuildLeftHandTracks even if no listed file existed;
//     an unpopulated table with a non-empty option list crashes in both the original and ours, so the non-empty-list
//     test ensures at least one listed INI file exists (and also tests the empty-list path).
//   - ParseTrackKey (0x2b5290): ORIGINAL-BUG indexes AutomataTracks()[trackIndex] without bounds-checking; high-key
//     coverage pre-sizes the table to 64 entries so index 40 is tested without heap corruption.
//   - Initialize / Shutdown / DoMessage: ORIGINAL-BUG null derefs on missing property service or null GetIGZUnknown()
//     are excluded (valid game states always supply non-null services / occupant).
#include "ts_services_fixture.h"

#include "app/AppDebugger.h"
#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/nTSSGNHoodAutomata.h"
#include "vt_pairs.h"
#include "wide_file_functions.h"

#include <Windows.h>
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace svcfx;
using A = nTSSG::cNHoodAutomata;
using Iface = nTSSG::cINHoodAutomata;
using EffectFull = nTSSG::cITSVisualEffectFull;
using Adapters = nTSSG::cNHoodAutomataAdapters;

constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kGlobalsCell = 0x10cc288;
constexpr uint32_t kCommonImplCell = 0x10cc040;
constexpr uint32_t kCommonSysCell = 0x10faf64;
constexpr uint32_t kEffectsMgrCell = 0x10faf84;

enum FakeId : unsigned {
    kFw = 0,
    kGlobals,
    kProps,
    kNotifier,
    kMsgServer,
    kTerrain,
    kTerrainOld,
    kOccMgr,
    kOccMgrOld,
    kEffectsMgr,
    kEffect0,
    kEffect1,
    kEffect2,
    kEffectOld0,
    kEffectOld1,
    kMsgIn,
    kMsgStd,
    kOccupant,
    kRoadFace,
    kAppCommon,
    kUnk60_0,
    kUnk60_1,
    kCommonSys,
};

constexpr ValueKinds kValueKinds[] = {
    {kTerrain, "d"}, {kTerrainOld, "d"}, {kProps, "dd"}, {kMsgIn, "d"}, {kOccupant, "d"}};

std::string ToUtf8(const std::wstring &w)
{
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(static_cast<size_t>(n - 1), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, s.data(), n, nullptr, nullptr);
    return s;
}

// ---- Helpers for logging and serializing state ----

void CheckSame(difftest::Context &ctx, const Blob &orig, const Blob &ours, const char *what, int caseId)
{
    if (vtpair::SameWords(orig, ours)) return;
    const size_t at = vtpair::FirstDiff(orig, ours);
    if (at < orig.size() && at < ours.size()) {
        ctx.Fail("%s case %d: diff at word %zu (orig=0x%08x ours=0x%08x, sizes %zu vs %zu)", what, caseId, at,
                 orig[at], ours[at], orig.size(), ours.size());
    } else {
        ctx.Fail("%s case %d: size diff %zu vs %zu", what, caseId, orig.size(), ours.size());
    }
}

void LogGZServiceString(const GZServiceString *s)
{
    Ev(static_cast<uint32_t>(s->size()));
    for (char c : *s) Ev(static_cast<uint8_t>(c));
}

void LogCStr(const char *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    const uint32_t len = static_cast<uint32_t>(std::strlen(s));
    Ev(len);
    for (uint32_t i = 0; i < len; ++i) Ev(static_cast<uint8_t>(s[i]));
}

void LogFloat(float f)
{
    Ev(std::bit_cast<uint32_t>(f));
}

void PushFloat(Blob &out, float f)
{
    out.push_back(std::bit_cast<uint32_t>(f));
}

void CaptureTrackTable(Blob &out)
{
    out.push_back(nTSSG::AutomataTracksLoaded() ? 1u : 0u);
    const auto &tracks = nTSSG::AutomataTracks();
    out.push_back(static_cast<uint32_t>(tracks.size()));
    for (const auto &t : tracks) {
        out.push_back(static_cast<uint32_t>(t.size()));
        for (const auto &p : t) {
            PushFloat(out, p.x);
            PushFloat(out, p.y);
        }
    }
}

void CaptureRoadPaths(Blob &out, const std::vector<std::vector<nTSSG::AutomataPoint3>> &paths)
{
    out.push_back(static_cast<uint32_t>(paths.size()));
    for (const auto &p : paths) {
        out.push_back(static_cast<uint32_t>(p.size()));
        for (const auto &pt : p) {
            PushFloat(out, pt.x);
            PushFloat(out, pt.y);
            PushFloat(out, pt.z);
        }
    }
}

void CaptureAutomata(Blob &out, const A *obj)
{
    const auto *words = reinterpret_cast<const uint32_t *>(obj);
    out.push_back(words[0]); // +0x00 vtable (matched by vtpair::SameWords)
    out.push_back(words[1]); // +0x04 mRefCount
    out.push_back(words[2]); // +0x08 vtable
    out.push_back(words[3]); // +0x0c vtable
    out.push_back(obj->mInitialized ? 1u : 0u);
    out.push_back(obj->mEnabled ? 1u : 0u);
    out.push_back(obj->mDirty ? 1u : 0u);
    CaptureRoadPaths(out, obj->mRoadPaths);
    out.push_back(obj->mDriveOnLeft);
    out.push_back(Norm(reinterpret_cast<uintptr_t>(obj->mTerrain.Get())));
    out.push_back(Norm(reinterpret_cast<uintptr_t>(obj->mOccupantManager.Get())));
    out.push_back(static_cast<uint32_t>(obj->mMessageIds.size()));
    for (uint32_t id : obj->mMessageIds) out.push_back(id);
    out.push_back(static_cast<uint32_t>(obj->mEffects.size()));
    for (const auto &e : obj->mEffects) out.push_back(Norm(reinterpret_cast<uintptr_t>(e.Get())));
    out.push_back(*reinterpret_cast<const uint32_t *>(&obj->mEffectName));
    out.push_back(static_cast<uint32_t>(obj->mEffectName.mString.size()));
    for (char c : obj->mEffectName.mString) out.push_back(static_cast<uint8_t>(c));
    out.push_back(obj->mEffectName.mRefCount);
    out.push_back(obj->mUnidentified60.Size());
    out.push_back(static_cast<uint32_t>(obj->mUnidentified6C.size()));
    for (uint32_t w : obj->mUnidentified6C) out.push_back(w);
}

// Saves & restores the track table globals (0x10d9110, 0x10d9114) across each run.
struct TrackTableGuard {
    bool savedLoaded;
    nTSSG::AutomataTrackTable savedTracks;
    TrackTableGuard() : savedLoaded(nTSSG::AutomataTracksLoaded()), savedTracks(nTSSG::AutomataTracks()) {}
    ~TrackTableGuard()
    {
        nTSSG::AutomataTracksLoaded() = savedLoaded;
        nTSSG::AutomataTracks() = savedTracks;
    }
};

// Populates the 32-entry global track table with deterministic, distinct point counts & coordinates.
void PopulateSampleTracks(std::mt19937 &rng)
{
    auto &tracks = nTSSG::AutomataTracks();
    tracks.clear();
    tracks.resize(32);
    for (size_t i = 0; i < 32; ++i) {
        const size_t n = (i % 7 == 0) ? 0u : (1u + (i % 3u));
        tracks[i].resize(n);
        for (size_t j = 0; j < n; ++j) {
            tracks[i][j].x = static_cast<float>((rng() % 100) * 0.1f);
            tracks[i][j].y = static_cast<float>((rng() % 100) * 0.1f);
        }
    }
}

// Custom __thiscall float(float x, float y) thunk for cITSNHoodTerrain::GetInterpolatedHeight (slot 11).
float __fastcall TerrainGetInterpolatedHeight(Obj *self, void *, float x, float y)
{
    Ev(evCall);
    Ev(self->id);
    Ev(11u);
    LogFloat(x);
    LogFloat(y);
    return x * 0.25f - y * 0.5f + static_cast<float>(self->value[0]);
}

// ---- Standard fake handlers ----

void HandOut(uint32_t outAddr, Obj &o)
{
    void *ptr = &o;
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(outAddr)), &ptr, sizeof(ptr));
    ++o.refs;
}

void WriteNullOut(uint32_t outAddr)
{
    void *ptr = nullptr;
    std::memcpy(reinterpret_cast<void *>(static_cast<uintptr_t>(outAddr)), &ptr, sizeof(ptr));
}

void *ReadVTableSlot(const void *obj, size_t slot)
{
    const void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return const_cast<void *>(vt[slot]);
}

uint32_t FwGetSystemService(Obj *, uint32_t *a)
{
    if (a[0] == A::kPropertyServiceId && a[1] == A::kPropertySetIid) {
        HandOut(a[2], F(kProps));
    } else if (a[0] == A::kPropertyServiceId && a[1] == A::kPropertyNotifierIid) {
        HandOut(a[2], F(kNotifier));
    } else {
        HandOut(a[2], F(kMsgServer));
    }
    return 1;
}

uint32_t PropsGetPropertyValue(Obj *o, uint32_t *a)
{
    LogGZServiceString(reinterpret_cast<const GZServiceString *>(a[0]));
    auto *any = reinterpret_cast<uint8_t *>(a[1]);
    Ev(*reinterpret_cast<uint32_t *>(any));
    Ev(any[4]);
    if (o->value[0]) any[4] = static_cast<uint8_t>(o->value[1]);
    return o->value[0];
}

uint32_t NotifierAddNotification(Obj *, uint32_t *a)
{
    LogGZServiceString(reinterpret_cast<const GZServiceString *>(a[2]));
    auto *any = reinterpret_cast<uint8_t *>(a[3]);
    Ev(*reinterpret_cast<uint32_t *>(any));
    Ev(any[4]);
    return 1;
}

uint32_t NotifierRemoveNotification(Obj *, uint32_t *a)
{
    LogGZServiceString(reinterpret_cast<const GZServiceString *>(a[2]));
    return 1;
}

struct RoadGroupData {
    bool valid = false;
    std::vector<cTSNHoodRoadTile> tiles;
};
std::vector<RoadGroupData> gRoadGroups;

uint32_t OccBuildRoadGroups(Obj *, uint32_t *a)
{
    Ev(a[0]);
    return static_cast<uint32_t>(gRoadGroups.size());
}

uint32_t OccGetRoadGroup(Obj *, uint32_t *a)
{
    const uint32_t idx = a[0];
    auto *out = reinterpret_cast<cTSNHoodRoadTileVector *>(a[1]);
    out->clear();
    if (idx >= gRoadGroups.size() || !gRoadGroups[idx].valid) return 0;
    for (const auto &t : gRoadGroups[idx].tiles) out->push_back(t);
    return 1;
}

uint32_t gCreateEffectMask = 0;
uint32_t gCreateEffectCall = 0;

uint32_t EffectsCreateVisualEffect(Obj *, uint32_t *a)
{
    LogCStr(reinterpret_cast<const char *>(a[0]));
    const uint32_t idx = gCreateEffectCall++;
    if ((gCreateEffectMask & (1u << idx)) == 0) {
        WriteNullOut(a[1]);
        return 0;
    }
    Obj &fx = F(kEffect0 + (idx % 3));
    HandOut(a[1], fx);
    return 1;
}

uint32_t EffectEventAlias(Obj *, uint32_t *a)
{
    Ev(a[0]);
    const auto *vals = reinterpret_cast<const float *>(a[1]);
    const uint32_t count = a[2];
    Ev(count);
    for (uint32_t i = 0; i < count * 3; ++i) LogFloat(vals[i]);
    return 1;
}

A *BuildAutomata(difftest::Context &ctx, void *buf, int side)
{
    if (side == 0) {
        using Fn = A *(__thiscall *)(void *);
        return ctx.Original<Fn>(0x2b3c60)(buf);
    }
    return Adapters::Construct(buf, nullptr);
}

void DestroyAutomata(difftest::Context &ctx, A *obj, int side)
{
    if (side == 0) {
        using Fn = void(__thiscall *)(A *);
        ctx.Original<Fn>(0x2b42c0)(obj);
    } else {
        obj->~cNHoodAutomata();
    }
}

void SetupCommonWorld(Globals &g)
{
    ResetAll();
    g.Set(kFrameworkCell, &F(kFw));
    g.Set(kGlobalsCell, &F(kGlobals));
    g.Set(kEffectsMgrCell, &F(kEffectsMgr));
    gFrameworkIndex = kFw;

    F(kFw).Set(5, "ddp", 0u, &FwGetSystemService);
    F(kProps).Set(9, "xx", 0u, &PropsGetPropertyValue);
    F(kNotifier).Set(4, "pdxx", 0u, &NotifierAddNotification);
    F(kNotifier).Set(5, "pdx", 0u, &NotifierRemoveNotification);
    F(kMsgServer).Set(5, "pd", 1u);
    F(kMsgServer).Set(6, "pd", 1u);

    F(kTerrain).value[0] = 3;
    F(kTerrain).table[11] = reinterpret_cast<void *>(&TerrainGetInterpolatedHeight);
    F(kTerrainOld).value[0] = 7;
    F(kTerrainOld).table[11] = reinterpret_cast<void *>(&TerrainGetInterpolatedHeight);

    F(kOccMgr).Set(22, "d", 0u, &OccBuildRoadGroups);
    F(kOccMgr).Set(23, "dx", 0u, &OccGetRoadGroup);

    F(kEffectsMgr).Set(14, "xx", 0u, &EffectsCreateVisualEffect);
    for (unsigned i : {kEffect0, kEffect1, kEffect2, kEffectOld0, kEffectOld1}) {
        F(i).Set(3, "d", 0u);
        F(i).Set(4, "d", 0u);
        F(i).Set(12, "dxd", 1u, &EffectEventAlias);
    }
}

std::vector<std::string> gOptionPaths;

uint32_t CommonGetOptionList(Obj *, uint32_t *a)
{
    Ev(a[0]);
    Ev(a[2]);
    Ev(a[3]);
    Ev(a[4]);
    auto *list = reinterpret_cast<appdebugger::ListHeader *>(a[1]);
    struct Node {
        Node *next;
        Node *prev;
        GZString text;
    };
    auto *sentinel = static_cast<Node *>(list->mHead);
    for (const std::string &s : gOptionPaths) {
        auto *node = static_cast<Node *>(appdebugger::AllocateListNodes(1, 0));
        ::new (&node->text) GZString(s.c_str(), s.size());
        Node *last = sentinel->prev;
        node->next = sentinel;
        node->prev = last;
        last->next = node;
        sentinel->prev = node;
        ++list->mSize;
    }
    return 1;
}

} // namespace

// =================================================================================================
// 1. Construct (0x2b3c60)
// =================================================================================================
DIFF_TEST(NHoodAutomata_Construct, 0x2b3c60)
{
    for (int seed = 0; seed < 8; ++seed) {
        std::mt19937 rng(0x2b3c60u + seed);
        uint8_t initBytes[sizeof(A)];
        for (uint8_t &b : initBytes) b = static_cast<uint8_t>(rng() & 0xffu);

        auto run = [&](int side) {
            Blob out;
            alignas(A) uint8_t storage[sizeof(A)];
            std::memcpy(storage, initBytes, sizeof(A));
            A *ret = BuildAutomata(ctx, storage, side);
            out.push_back(ret == reinterpret_cast<A *>(storage) ? 1u : 0u);
            CaptureAutomata(out, ret);
            DestroyAutomata(ctx, ret, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "Construct", seed);
    }
}

// =================================================================================================
// 2. Create (0x2b48b0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_Create, 0x2b48b0)
{
    auto run = [&](int side) {
        Blob out;
        Iface *face = nullptr;
        if (side == 0) {
            using Fn = Iface *(__cdecl *)();
            face = ctx.Original<Fn>(0x2b48b0)();
        } else {
            face = A::Create();
        }
        out.push_back(face != nullptr ? 1u : 0u);
        auto *obj = reinterpret_cast<A *>(reinterpret_cast<uint8_t *>(face) - 8);
        CaptureAutomata(out, obj);
        if (side == 0) {
            using DelFn = A *(__thiscall *)(A *, uint32_t);
            ctx.Original<DelFn>(0x2b4400)(obj, 1);
        } else {
            delete obj;
        }
        return out;
    };
    CheckSame(ctx, run(0), run(1), "Create", 0);
}

// =================================================================================================
// 3. Destruct (0x2b42c0) and DeletingDestructor (0x2b4400)
// =================================================================================================
DIFF_TEST(NHoodAutomata_DestructAndDeletingDtor, 0x2b42c0)
{
    for (int mode = 0; mode < 4; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            SetupCommonWorld(g);
            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);

            if (mode & 1) {
                obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
                F(kTerrain).refs = 2;
                obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
                F(kOccMgr).refs = 2;
                obj->mRoadPaths.resize(2);
                obj->mRoadPaths[0].push_back({1.0f, 2.0f, 3.0f});
                obj->mRoadPaths[1].push_back({4.0f, 5.0f, 6.0f});
                obj->mRoadPaths[1].push_back({7.0f, 8.0f, 9.0f});
                obj->mEffects.resize(3);
                obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffect0));
                obj->mEffects[1].mObject = nullptr;
                obj->mEffects[2].mObject = reinterpret_cast<EffectFull *>(&F(kEffect1));
                F(kEffect0).refs = 1;
                F(kEffect1).refs = 1;
                obj->mEffectName.mString.assign("a_very_long_automata_effect_name_over_15_chars");
                obj->mMessageIds.insert(0x11223344u);
                // Populate mUnidentified60 manually (owned by operator new, destroyed by RefPtrVector::Destroy)
                auto **unkBuf = static_cast<void **>(::operator new(2 * sizeof(void *)));
                unkBuf[0] = &F(kUnk60_0);
                unkBuf[1] = &F(kUnk60_1);
                F(kUnk60_0).refs = 1;
                F(kUnk60_1).refs = 1;
                obj->mUnidentified60.mFirst = unkBuf;
                obj->mUnidentified60.mLast = unkBuf + 2;
                obj->mUnidentified60.mEnd = unkBuf + 2;
                obj->mUnidentified6C.push_back(0xdeadbeefu);
                obj->mUnidentified6C.push_back(0xcafebabeu);
            }

            if (mode < 2) {
                DestroyAutomata(ctx, obj, side);
            } else {
                using DelFn = A *(__thiscall *)(A *, uint32_t);
                if (side == 0) {
                    A *r = ctx.Original<DelFn>(0x2b4400)(obj, 0);
                    out.push_back(r == obj ? 1u : 0u);
                } else {
                    A *r = reinterpret_cast<DelFn>(ReadVTableSlot(obj, 3))(obj, 0);
                    out.push_back(r == obj ? 1u : 0u);
                }
            }
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            return out;
        };
        CheckSame(ctx, run(0), run(1), "Destruct", mode);
    }

    // Exercise Release() -> deleting destructor (flags = 1) on a heap-allocated object on our side.
    {
        Globals g;
        SetupCommonWorld(g);
        Iface *face = A::Create();
        if (!face) ctx.Fail("Create returned null");
        face->AddRef();
        if (face->Release() != 0) ctx.Fail("Release did not return 0");
    }
}

// =================================================================================================
// 4. QueryInterface (0x2b5230) and adjustor thunks (0x2b527b, 0x2b5283)
// =================================================================================================
DIFF_TEST(NHoodAutomata_QueryInterface, 0x2b5230)
{
    const uint32_t iids[] = {A::kAutomataIid, A::kMessageTargetIid, cRZString::kGZIID_cIGZUnknown, 0x12345678u, 0u};
    int caseId = 0;
    for (int faceIdx = 0; faceIdx < 3; ++faceIdx) {
        for (uint32_t iid : iids) {
            for (int nullOut = 0; nullOut < 2; ++nullOut) {
                auto run = [&](int side) {
                    Blob out;
                    alignas(A) uint8_t storage[sizeof(A)]{};
                    A *obj = BuildAutomata(ctx, storage, side);
                    void *resultPtr = reinterpret_cast<void *>(0x55aa55aau);
                    bool ok = false;

                    if (faceIdx == 0) {
                        if (side == 0) {
                            using Fn = bool(__thiscall *)(A *, uint32_t, void **);
                            ok = ctx.Original<Fn>(0x2b5230)(obj, iid, nullOut ? nullptr : &resultPtr);
                        } else {
                            ok = static_cast<rz::cRZUnknown *>(obj)->QueryInterface(
                                iid, nullOut ? nullptr : &resultPtr);
                        }
                    } else if (faceIdx == 1) {
                        auto *face = static_cast<Iface *>(obj);
                        if (side == 0) {
                            using Fn = bool(__thiscall *)(Iface *, uint32_t, void **);
                            ok = ctx.Original<Fn>(0x2b527b)(face, iid, nullOut ? nullptr : &resultPtr);
                        } else {
                            ok = face->QueryInterface(iid, nullOut ? nullptr : &resultPtr);
                        }
                    } else {
                        auto *face = static_cast<cIGZMessageTarget2 *>(obj);
                        if (side == 0) {
                            using Fn = bool(__thiscall *)(cIGZMessageTarget2 *, uint32_t, void **);
                            ok = ctx.Original<Fn>(0x2b5283)(face, iid, nullOut ? nullptr : &resultPtr);
                        } else {
                            ok = face->QueryInterface(iid, nullOut ? nullptr : &resultPtr);
                        }
                    }

                    out.push_back(ok ? 1u : 0u);
                    if (resultPtr == obj)
                        out.push_back(100u);
                    else if (resultPtr == static_cast<Iface *>(obj))
                        out.push_back(108u);
                    else if (resultPtr == static_cast<cIGZMessageTarget2 *>(obj))
                        out.push_back(112u);
                    else
                        out.push_back(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(resultPtr)));
                    out.push_back(obj->mRefCount);
                    DestroyAutomata(ctx, obj, side);
                    return out;
                };
                CheckSame(ctx, run(0), run(1), "QueryInterface", caseId++);
            }
        }
    }
}

// =================================================================================================
// 5. SetEffectName (0x2b5480, library tail-jump, no status row / not hooked)
// =================================================================================================
DIFF_TEST(NHoodAutomata_SetEffectName, 0x2b5480)
{
    const char *names[] = {"", "shortFX", "nhoodRoadPath", "long_neighborhood_road_automata_effect_name"};
    int caseId = 0;
    for (const char *name : names) {
        auto run = [&](int side) {
            Blob out;
            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            auto *face = static_cast<Iface *>(obj);
            if (side == 0) {
                using Fn = void(__thiscall *)(Iface *, const char *);
                ctx.Original<Fn>(0x2b5480)(face, name);
            } else {
                face->SetEffectName(name);
            }
            CaptureAutomata(out, obj);
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "SetEffectName", caseId++);
    }
}

// =================================================================================================
// 6. ResolveTileTurn (0x2b4920)
// =================================================================================================
DIFF_TEST(NHoodAutomata_ResolveTileTurn, 0x2b4920)
{
    const cTSNHoodRoadTile offsets[] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}, {2, 2}, {0, 0}};
    const cTSNHoodRoadTile curr{10, -5};
    int caseId = 0;
    for (const auto &inOff : offsets) {
        for (const auto &outOff : offsets) {
            cTSNHoodRoadTile prev{curr.x + inOff.x, curr.y + inOff.y};
            cTSNHoodRoadTile next{curr.x + outOff.x, curr.y + outOff.y};
            auto run = [&](int side) {
                Blob out;
                int32_t dir = -99, turn = -99;
                if (side == 0) {
                    using Fn = void(__cdecl *)(const cTSNHoodRoadTile *, const cTSNHoodRoadTile *,
                                               const cTSNHoodRoadTile *, int32_t *, int32_t *);
                    ctx.Original<Fn>(0x2b4920)(&prev, &curr, &next, &dir, &turn);
                } else {
                    A::ResolveTileTurn(&prev, &curr, &next, &dir, &turn);
                }
                out.push_back(static_cast<uint32_t>(dir));
                out.push_back(static_cast<uint32_t>(turn));
                return out;
            };
            CheckSame(ctx, run(0), run(1), "ResolveTileTurn", caseId++);
        }
    }
}

// =================================================================================================
// 7. BuildLeftHandTracks (0x2b4ba0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_BuildLeftHandTracks, 0x2b4ba0)
{
    for (int seed = 0; seed < 4; ++seed) {
        auto run = [&](int side) {
            Blob out;
            TrackTableGuard guard;
            std::mt19937 rng(0x2b4ba0u + seed);
            PopulateSampleTracks(rng);
            for (size_t i = 16; i < 32; ++i) {
                nTSSG::AutomataTracks()[i].resize((i + seed) % 5);
            }
            if (side == 0) {
                using Fn = void(__cdecl *)();
                ctx.Original<Fn>(0x2b4ba0)();
            } else {
                A::BuildLeftHandTracks();
            }
            CaptureTrackTable(out);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "BuildLeftHandTracks", seed);
    }
}

// =================================================================================================
// 8. ParseTrackKey (0x2b5290)
// =================================================================================================
DIFF_TEST(NHoodAutomata_ParseTrackKey, 0x2b5290)
{
    struct Case {
        const char *key;
        const char *val;
        size_t tableSize;
    };
    const Case cases[] = {
        {"0", "", 32},
        {"1", "0.25,0.75", 32},
        {"2", "0.1,0.2, 0.5,0.6, 0.9,0.8", 32},
        {"3", "0.1,0.2,0.3", 32},
        {"0x0a", "0.0,1.0, 0.25,0.5, 0.5,0.25, 1.0,0.0", 32},
        // 10 points (20 numbers) on the top standard slot exercises 0x2b57f0 -> 0x299660 reallocation.
        {"31", "0.0,0.1, 0.1,0.2, 0.2,0.3, 0.3,0.4, 0.4,0.5, 0.5,0.6, 0.6,0.7, 0.7,0.8, 0.8,0.9, 0.9,1.0", 32},
        // High track key (>= 32) on a pre-sized 64-entry table verifies unchecked indexing matches 0x2b5290 (no 32-cap).
        {"40", "0.2,0.8, 0.8,0.2", 64},
    };
    int caseId = 0;
    for (const auto &c : cases) {
        auto run = [&](int side) {
            Blob out;
            TrackTableGuard guard;
            nTSSG::AutomataTracks().clear();
            nTSSG::AutomataTracks().resize(c.tableSize);
            for (auto &t : nTSSG::AutomataTracks()) t.push_back({99.0f, 88.0f});

            cRZString keyStr(c.key);
            cRZString valStr(c.val);
            if (side == 0) {
                using Fn = void(__cdecl *)(const cIGZString *, const cIGZString *, void *);
                ctx.Original<Fn>(0x2b5290)(&keyStr, &valStr, nullptr);
            } else {
                A::ParseTrackKey(&keyStr, &valStr, nullptr);
            }
            CaptureTrackTable(out);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "ParseTrackKey", caseId++);
    }
}

// =================================================================================================
// 9. LoadTrackConfig (0x2b4ce0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_LoadTrackConfig, 0x2b4ce0)
{
    const testhelp::ScopedWideFileFunctions wideFiles;
    const std::wstring wPathA = difftest::SandboxPath(L"nhood_automata_a.ini");
    const std::wstring wPathB = difftest::SandboxPath(L"nhood_automata_b.ini");
    const std::wstring wMissing = difftest::SandboxPath(L"nhood_automata_missing.ini");
    const std::string iniPathA = ToUtf8(wPathA);
    const std::string iniPathB = ToUtf8(wPathB);
    const std::string missingPath = ToUtf8(wMissing);
    DeleteFileW(wMissing.c_str());
    {
        std::ofstream f(wPathA, std::ios::binary | std::ios::trunc);
        f << "[AutomataTracks]\r\n"
          << "0 = 0.0, 0.25, 0.5, 0.25, 1.0, 0.25\r\n"
          << "1 = 0.0, 0.25, 0.3, 0.4, 0.75, 1.0\r\n"
          << "2 = 0.0, 0.25, 0.2, 0.1, 0.25, 0.0\r\n"
          << "3 = 0.0, 0.25, 0.5, 0.5, 0.0, 0.75\r\n";
    }
    {
        std::ofstream f(wPathB, std::ios::binary | std::ios::trunc);
        f << "[AutomataTracks]\r\n"
          << "0 = 0.1, 0.9, 0.9, 0.9\r\n"
          << "1 = 0.2, 0.8\r\n"
          << "2 = \r\n"
          << "3 = 0.4, 0.6, 0.6, 0.4\r\n";
    }

    for (int mode = 0; mode < 3; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);

            g.Set(kCommonImplCell, &F(kAppCommon));
            F(kAppCommon).Set(5, "dxddd", 1u, &CommonGetOptionList);

            nTSSG::AutomataTracks().clear();
            nTSSG::AutomataTracksLoaded() = (mode == 0);
            gOptionPaths.clear();
            if (mode == 2) {
                gOptionPaths = {iniPathA, missingPath, iniPathB};
            }

            if (side == 0) {
                using Fn = void(__cdecl *)();
                ctx.Original<Fn>(0x2b4ce0)();
            } else {
                A::LoadTrackConfig();
            }
            CaptureTrackTable(out);
            out.insert(out.end(), gEv.begin(), gEv.end());
            return out;
        };
        CheckSame(ctx, run(0), run(1), "LoadTrackConfig", mode);
    }

    DeleteFileW(wPathA.c_str());
    DeleteFileW(wPathB.c_str());
}

// =================================================================================================
// 10. AppendTileTrack (0x2b4770)
// =================================================================================================
DIFF_TEST(NHoodAutomata_AppendTileTrack, 0x2b4770)
{
    int caseId = 0;
    for (uint32_t driveOnLeft = 0; driveOnLeft < 2; ++driveOnLeft) {
        for (int prePop = 0; prePop < 2; ++prePop) {
            auto run = [&](int side) {
                Blob out;
                Globals g;
                TrackTableGuard guard;
                SetupCommonWorld(g);
                std::mt19937 rng(0x2b4770u + driveOnLeft * 17u + prePop);
                PopulateSampleTracks(rng);

                alignas(A) uint8_t storage[sizeof(A)]{};
                A *obj = BuildAutomata(ctx, storage, side);
                obj->mDriveOnLeft = driveOnLeft;
                obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
                F(kTerrain).refs = 1;

                std::vector<nTSSG::AutomataPoint3> path;
                if (prePop) path.push_back({1.0f, 2.0f, 3.0f});

                for (int32_t dir = 0; dir < 4; ++dir) {
                    for (int32_t turn = 0; turn < 4; ++turn) {
                        cTSNHoodRoadTile tile{dir - 2, turn + 1};
                        if (side == 0) {
                            using Fn = void(__thiscall *)(A *, std::vector<nTSSG::AutomataPoint3> *,
                                                          const cTSNHoodRoadTile *, int32_t, int32_t);
                            ctx.Original<Fn>(0x2b4770)(obj, &path, &tile, dir, turn);
                        } else {
                            obj->AppendTileTrack(path, tile, dir, turn);
                        }
                    }
                }

                out.push_back(static_cast<uint32_t>(path.size()));
                for (const auto &pt : path) {
                    PushFloat(out, pt.x);
                    PushFloat(out, pt.y);
                    PushFloat(out, pt.z);
                }
                out.insert(out.end(), gEv.begin(), gEv.end());
                DestroyAutomata(ctx, obj, side);
                return out;
            };
            CheckSame(ctx, run(0), run(1), "AppendTileTrack", caseId++);
        }
    }
}

// =================================================================================================
// 11. BuildRoadGroupPath (0x2b4420)
// =================================================================================================
DIFF_TEST(NHoodAutomata_BuildRoadGroupPath, 0x2b4420)
{
    const std::vector<std::vector<cTSNHoodRoadTile>> tileSets = {
        {},
        {{0, 0}},
        {{0, 0}, {1, 0}},
        {{0, 0}, {1, 0}, {2, 0}},
        {{0, 0}, {1, 0}, {2, 0}, {2, 1}, {1, 1}, {1, 0}},
    };
    int caseId = 0;
    for (const auto &tilesIn : tileSets) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);
            std::mt19937 rng(0x2b4420u);
            PopulateSampleTracks(rng);

            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
            F(kTerrain).refs = 1;

            cTSNHoodRoadTileVector tiles;
            for (const auto &t : tilesIn) tiles.push_back(t);

            std::vector<nTSSG::AutomataPoint3> path;
            path.push_back({-5.0f, -6.0f, -7.0f});

            if (side == 0) {
                using Fn = void(__thiscall *)(A *, const cTSNHoodRoadTileVector *, std::vector<nTSSG::AutomataPoint3> *);
                ctx.Original<Fn>(0x2b4420)(obj, &tiles, &path);
            } else {
                obj->BuildRoadGroupPath(tiles, path);
            }

            out.push_back(static_cast<uint32_t>(path.size()));
            for (const auto &pt : path) {
                PushFloat(out, pt.x);
                PushFloat(out, pt.y);
                PushFloat(out, pt.z);
            }
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "BuildRoadGroupPath", caseId++);
    }
}

// =================================================================================================
// 12. RebuildPaths (0x2b44d0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_RebuildPaths, 0x2b44d0)
{
    for (int mode = 0; mode < 4; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);
            std::mt19937 rng(0x2b44d0u + mode);
            PopulateSampleTracks(rng);

            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            obj->mDirty = true;
            obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
            F(kTerrain).refs = 1;

            if (mode == 1 || mode == 3) {
                obj->mRoadPaths.resize(3);
                obj->mRoadPaths[0].push_back({1.0f, 2.0f, 3.0f});
                obj->mRoadPaths[2].push_back({4.0f, 5.0f, 6.0f});
            }

            gRoadGroups.clear();
            if (mode == 0) {
                obj->mOccupantManager.mObject = nullptr;
            } else {
                obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
                F(kOccMgr).refs = 1;
                if (mode == 2 || mode == 3) {
                    gRoadGroups.push_back({true, {{0, 0}, {1, 0}, {2, 0}}});
                    gRoadGroups.push_back({false, {}});
                    gRoadGroups.push_back({true, {{0, 0}, {0, 1}, {1, 1}, {1, 0}}});
                }
            }

            if (side == 0) {
                using Fn = void(__thiscall *)(A *);
                ctx.Original<Fn>(0x2b44d0)(obj);
            } else {
                obj->RebuildPaths();
            }

            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "RebuildPaths", mode);
    }
}

// =================================================================================================
// 13. StopEffects (0x2b5120)
// =================================================================================================
DIFF_TEST(NHoodAutomata_StopEffects, 0x2b5120)
{
    for (int mode = 0; mode < 2; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            SetupCommonWorld(g);
            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            if (mode == 1) {
                obj->mEffects.resize(3);
                obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffect0));
                obj->mEffects[1].mObject = nullptr;
                obj->mEffects[2].mObject = reinterpret_cast<EffectFull *>(&F(kEffect1));
                F(kEffect0).refs = 2;
                F(kEffect1).refs = 2;
            }
            if (side == 0) {
                using Fn = void(__thiscall *)(A *);
                ctx.Original<Fn>(0x2b5120)(obj);
            } else {
                obj->StopEffects();
            }
            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "StopEffects", mode);
    }
}

// =================================================================================================
// 14. StartEffects (0x2b55f0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_StartEffects, 0x2b55f0)
{
    for (int mode = 0; mode < 4; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            SetupCommonWorld(g);
            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            obj->mEnabled = false;

            if (mode == 0) {
                g.Set(kCommonSysCell, &F(kCommonSys));
                F(kCommonSys).Set(4, "", 0u);
                g.Set(kEffectsMgrCell, nullptr);
                obj->mEffects.resize(1);
                obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffectOld0));
                F(kEffectOld0).refs = 2;
            } else {
                if (mode >= 2) {
                    obj->mEffects.resize(1);
                    obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffectOld0));
                    F(kEffectOld0).refs = 2;
                }
                if (mode == 3) {
                    obj->mEffectName.mString.assign("long_custom_automata_effect_name_over_15_chars");
                }
                obj->mRoadPaths.resize(mode == 1 ? 0u : 3u);
                if (mode >= 2) {
                    obj->mRoadPaths[0].push_back({1.0f, 2.0f, 3.0f});
                    obj->mRoadPaths[1].push_back({4.0f, 5.0f, 6.0f});
                    obj->mRoadPaths[2].push_back({7.0f, 8.0f, 9.0f});
                    obj->mRoadPaths[2].push_back({10.0f, 11.0f, 12.0f});
                }
                gCreateEffectMask = 0b101u;
                gCreateEffectCall = 0;
            }

            if (side == 0) {
                using Fn = void(__thiscall *)(A *);
                ctx.Original<Fn>(0x2b55f0)(obj);
            } else {
                obj->StartEffects();
            }
            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "StartEffects", mode);
    }
}

// =================================================================================================
// 15. Update (0x2b51d0, +8 slot 5)
// =================================================================================================
DIFF_TEST(NHoodAutomata_Update, 0x2b51d0)
{
    for (int bits = 0; bits < 8; ++bits) {
        const bool dirty = (bits & 1) != 0;
        const bool enabled = (bits & 2) != 0;
        const bool hasEffects = (bits & 4) != 0;
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);
            std::mt19937 rng(0x2b51d0u + bits);
            PopulateSampleTracks(rng);

            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            obj->mDirty = dirty;
            obj->mEnabled = enabled;
            obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
            F(kTerrain).refs = 1;
            obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
            F(kOccMgr).refs = 1;

            gRoadGroups = {{true, {{0, 0}, {1, 0}, {2, 0}}}};
            gCreateEffectMask = 0x7u;
            gCreateEffectCall = 0;

            obj->mRoadPaths.resize(1);
            obj->mRoadPaths[0].push_back({1.0f, 2.0f, 3.0f});
            if (hasEffects) {
                obj->mEffects.resize(1);
                obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffectOld0));
                F(kEffectOld0).refs = 2;
            }

            auto *face = static_cast<Iface *>(obj);
            if (side == 0) {
                using Fn = void(__thiscall *)(Iface *);
                ctx.Original<Fn>(0x2b51d0)(face);
            } else {
                face->Update();
            }

            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "Update", bits);
    }
}

// =================================================================================================
// 16. SetCarsOnRight (0x2b5490, +8 slot 6)
// =================================================================================================
DIFF_TEST(NHoodAutomata_SetCarsOnRight, 0x2b5490)
{
    int caseId = 0;
    for (uint32_t initialLeft = 0; initialLeft < 2; ++initialLeft) {
        for (uint32_t argByte = 0; argByte < 2; ++argByte) {
            auto run = [&](int side) {
                Blob out;
                Globals g;
                AllocatorScope alloc;
                TrackTableGuard guard;
                SetupCommonWorld(g);
                std::mt19937 rng(0x2b5490u + initialLeft * 3 + argByte);
                PopulateSampleTracks(rng);

                alignas(A) uint8_t storage[sizeof(A)]{};
                A *obj = BuildAutomata(ctx, storage, side);
                obj->mDriveOnLeft = initialLeft;
                obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
                F(kTerrain).refs = 1;
                obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
                F(kOccMgr).refs = 1;
                obj->mRoadPaths.resize(1);
                obj->mRoadPaths[0].push_back({9.0f, 8.0f, 7.0f});
                obj->mEffects.resize(1);
                obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffectOld0));
                F(kEffectOld0).refs = 2;
                gRoadGroups = {{true, {{0, 0}, {1, 0}, {2, 0}}}};

                auto *face = static_cast<Iface *>(obj);
                const uint32_t widened = 0xa5b6c700u | argByte;
                using Fn = void(__thiscall *)(Iface *, uint32_t);
                if (side == 0) {
                    ctx.Original<Fn>(0x2b5490)(face, widened);
                } else {
                    reinterpret_cast<Fn>(ReadVTableSlot(face, 6))(face, widened);
                }

                CaptureAutomata(out, obj);
                CaptureFakes(out, kValueKinds);
                out.insert(out.end(), gEv.begin(), gEv.end());
                DestroyAutomata(ctx, obj, side);
                return out;
            };
            CheckSame(ctx, run(0), run(1), "SetCarsOnRight", caseId++);
        }
    }
}

// =================================================================================================
// 17. DoMessage (0x2b4670, +0xc slot 3)
// =================================================================================================
DIFF_TEST(NHoodAutomata_DoMessage, 0x2b4670)
{
    for (int mode = 0; mode < 8; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);
            std::mt19937 rng(0x2b4670u + mode);
            PopulateSampleTracks(rng);

            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
            F(kTerrain).refs = 1;
            obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
            F(kOccMgr).refs = 1;
            gRoadGroups = {{true, {{0, 0}, {1, 0}, {2, 0}}}};

            gz::AnyBoolean propBool((mode == 5 || mode == 6) ? 0 : 1);
            void *msgArg = &F(kMsgIn);

            F(kMsgIn).Set(0, "dp", 0u, [](Obj *self, uint32_t *a) -> uint32_t {
                if (a[0] == cIGZMessage2Standard::kIid && self->value[0]) {
                    HandOut(a[1], F(kMsgStd));
                    return 1;
                }
                return 0;
            });
            F(kOccupant).Set(0, "dp", 0u, [](Obj *self, uint32_t *a) -> uint32_t {
                if (a[0] == A::kRoadOccupantIid && self->value[0]) {
                    HandOut(a[1], F(kRoadFace));
                    return 1;
                }
                return 0;
            });

            F(kMsgIn).value[0] = 1;
            if (mode == 0) {
                msgArg = nullptr;
            } else if (mode == 1) {
                F(kMsgIn).value[0] = 0;
            } else if (mode == 2) {
                F(kMsgStd).Set(4, "", A::kRoadOccupantChangedMessage);
                F(kMsgStd).Set(32, "", &F(kOccupant));
                F(kOccupant).value[0] = 1;
            } else if (mode == 3) {
                F(kMsgStd).Set(4, "", A::kRoadOccupantChangedMessage);
                F(kMsgStd).Set(32, "", &F(kOccupant));
                F(kOccupant).value[0] = 0;
            } else if (mode == 4) {
                F(kMsgStd).Set(4, "", A::kCarsOnRightMessage);
                F(kMsgStd).Set(15, "", 0u);
                obj->mInitialized = true;
            } else if (mode == 5) {
                F(kMsgStd).Set(4, "", A::kCarsOnRightMessage);
                F(kMsgStd).Set(15, "", &propBool);
                obj->mInitialized = false;
            } else if (mode == 6) {
                F(kMsgStd).Set(4, "", A::kCarsOnRightMessage);
                F(kMsgStd).Set(15, "", &propBool);
                obj->mInitialized = true;
                obj->mDriveOnLeft = 0;
            } else {
                F(kMsgStd).Set(4, "", 0x99999999u);
            }

            auto *msgFace = static_cast<cIGZMessageTarget2 *>(obj);
            bool res = false;
            if (side == 0) {
                using Fn = bool(__thiscall *)(cIGZMessageTarget2 *, void *);
                res = ctx.Original<Fn>(0x2b4670)(msgFace, msgArg);
            } else {
                res = msgFace->DoMessage(msgArg);
            }

            out.push_back(res ? 1u : 0u);
            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "DoMessage", mode);
    }
}

// =================================================================================================
// 18. Initialize (0x2b49b0) and Shutdown (0x2b54e0)
// =================================================================================================
DIFF_TEST(NHoodAutomata_InitializeAndShutdown, 0x2b49b0)
{
    for (int mode = 0; mode < 4; ++mode) {
        auto run = [&](int side) {
            Blob out;
            Globals g;
            AllocatorScope alloc;
            TrackTableGuard guard;
            SetupCommonWorld(g);
            std::mt19937 rng(0x2b49b0u + mode);
            PopulateSampleTracks(rng);
            nTSSG::AutomataTracksLoaded() = true;

            F(kGlobals).Set(11, "", &F(kTerrain));
            F(kGlobals).Set(12, "", &F(kOccMgr));
            F(kProps).value[0] = (mode != 0) ? 1u : 0u;
            F(kProps).value[1] = (mode == 1) ? 0u : 1u;

            gRoadGroups = {{true, {{0, 0}, {1, 0}, {2, 0}}}};

            alignas(A) uint8_t storage[sizeof(A)]{};
            A *obj = BuildAutomata(ctx, storage, side);
            if (mode == 2) {
                obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrainOld));
                F(kTerrainOld).refs = 1;
                obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgrOld));
                F(kOccMgrOld).refs = 1;
            } else if (mode == 3) {
                obj->mTerrain.mObject = reinterpret_cast<cITSNHoodTerrain *>(&F(kTerrain));
                F(kTerrain).refs = 1;
                obj->mOccupantManager.mObject = reinterpret_cast<cITSNHoodOccupantManager *>(&F(kOccMgr));
                F(kOccMgr).refs = 1;
            }

            auto *face = static_cast<Iface *>(obj);
            bool initOk = false;
            if (side == 0) {
                using Fn = bool(__thiscall *)(Iface *);
                initOk = ctx.Original<Fn>(0x2b49b0)(face);
            } else {
                initOk = face->Initialize();
            }
            out.push_back(initOk ? 1u : 0u);
            CaptureAutomata(out, obj);

            obj->mEffects.resize(1);
            obj->mEffects[0].mObject = reinterpret_cast<EffectFull *>(&F(kEffect0));
            F(kEffect0).refs = 1;

            bool shutOk1 = false;
            bool shutOk2 = false;
            if (side == 0) {
                using Fn = bool(__thiscall *)(Iface *);
                shutOk1 = ctx.Original<Fn>(0x2b54e0)(face);
                shutOk2 = ctx.Original<Fn>(0x2b54e0)(face);
            } else {
                shutOk1 = face->Shutdown();
                shutOk2 = face->Shutdown();
            }
            out.push_back(shutOk1 ? 1u : 0u);
            out.push_back(shutOk2 ? 1u : 0u);
            CaptureAutomata(out, obj);
            CaptureFakes(out, kValueKinds);
            out.insert(out.end(), gEv.begin(), gEv.end());
            DestroyAutomata(ctx, obj, side);
            return out;
        };
        CheckSame(ctx, run(0), run(1), "InitializeAndShutdown", mode);
    }
}
