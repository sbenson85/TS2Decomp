// Differential tests for cTSAutonomyConstantsClient (src/ts/cTSAutonomyConstantsClient.{h,cpp}):
//   - Load (slot 3, 0x5230f0)
//   - DeletingDestructor (slot 4, 0x417030)
//   - Default constructor (mTableId = 2) and vtable registration (0xdc2f18)
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/vtable.h"
#include "shape.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "vt_pairs.h"

#include <bit>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

const void *AutonomyClientOwnVTable()
{
    static const cTSAutonomyConstantsClient probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

const vtpair::Entry kAutonomyClientVtPairs[] = {
    {"cTSAutonomyConstantsClient", cTSAutonomyConstantsClient::kVTable, &AutonomyClientOwnVTable},
};
REGISTER_VT_PAIRS(kAutonomyClientVtPairs);

using Blob = std::vector<uint64_t>;

std::vector<int64_t> gLog;
std::mt19937 gRng;
uint32_t Next() { return gRng(); }
template <typename... T> void Log(T... values) { (gLog.push_back(static_cast<int64_t>(values)), ...); }
void ResetLog()
{
    gLog.clear();
    if (gLog.capacity() < 16384) gLog.reserve(16384);
}
uint32_t HashText(const char *s)
{
    uint32_t h = 2166136261u;
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) h = (h ^ *p) * 16777619u;
    return h;
}
uint32_t Answer(bool ok) { return (Next() & 0xffffff00u) | (ok ? 1u + (Next() & 0x7e) : 0u); }

enum : uint32_t {
    evSegment = 1,
    evId,
    evLoad,
    evSave,
    evSaveEntry,
    evAdd,
    evSimTune,
    evSimFriend,
    evEnvSet,
    evEnvCurve,
    evRouteCost,
    evFileRef,
    evGetEnvMgr,
    evGetRouteMgr,
};

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t n) { ::operator delete(p, n); }
struct Patches {
    shape::CodePatch gameNew{0x824632, reinterpret_cast<void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<void *>(&GameDelete)};
};

// All 50 kept keys (in load order).
constexpr const char *kKeptKeys[] = {
    "min autonomy score for family",
    "min autonomy score for visitors",
    "low attenuation",
    "moderate attenuation",
    "high attenuation",
    "visitor low attenuation",
    "visitor moderate attenuation",
    "visitor high attenuation",
    "min autonomy score for sitting",
    "random selection count",
    "random worst motive count",
    "autonomy memory count",
    "max duration autonomy memory ",
    "autonomy ownership bias",
    "meta mood lowest percentage split",
    "autonomy attenuation formula",
    "autonomy deactivate Memory",
    "autonomy deactivate Ownership",
    "autonomy attenuation tuning",
    "autonomy deactivate autonomy bias",
    "autonomy bias positive tuning",
    "autonomy bias negative tuning",
    "autonomy overall furious tuning",
    "autonomy preferred furious interaction tuning",
    "autonomy furious falloff start distance",
    "autonomy furious falloff end distance",
    "autonomy overall group tuning",
    "autonomy group leader joinable interaction tuning",
    "autonomy group member joinable interaction tuning",
    "autonomy group member join member tuning",
    "autonomy group member join leader tuning",
    "autonomy group falloff start distance",
    "autonomy group falloff end distance",
    "autonomy overall attraction tuning",
    "autonomy attraction falloff start distance",
    "autonomy attraction falloff end distance",
    "friendship threshold",
    "max check tree in fba count",
    "envscore max wall segment niceness",
    "envscore max floor tile niceness",
    "envscore floor fraction",
    "envscore wall fraction",
    "envscore lighting fraction",
    "envscore object niceness increment",
    "envscore minimum illumination level",
    "envscore maximum illumination level",
    "envscore outside room partition size",
    "routing terrain tile penalty cost",
    "functional half value distance",
    "autonomy floor to floor distance cost",
};
constexpr size_t kKeptCount = sizeof(kKeptKeys) / sizeof(kKeptKeys[0]);

// All 8 deprecated keys removed by Load.
constexpr const char *kRemovedKeys[] = {
    "envscore max object niceness",
    "envscore area per object",
    "envscore object fraction",
    "functional half value distance ",
    "envscore average tiles lit by lightsource",
    "autonomy deactivate attraction multiplier",
    "autonomy attraction positive tuning",
    "autonomy attraction negative tuning",
};
constexpr size_t kRemovedCount = sizeof(kRemovedKeys) / sizeof(kRemovedKeys[0]);

// Indices in kKeptKeys that are truncated to int32_t / uint32_t via cvttss2si.
bool IsIntKey(size_t index)
{
    switch (index) {
    case 9:  // random selection count
    case 10: // random worst motive count
    case 11: // autonomy memory count
    case 12: // max duration autonomy memory 
    case 15: // autonomy attenuation formula
    case 16: // autonomy deactivate Memory
    case 17: // autonomy deactivate Ownership
    case 19: // autonomy deactivate autonomy bias
    case 36: // friendship threshold
    case 37: // max check tree in fba count
        return true;
    default:
        return false;
    }
}

uint32_t RandFloatBits(std::mt19937 &rng, bool safeInt)
{
    if (safeInt) {
        static const float kVals[] = {0.0f, -0.0f, 1.0f, -1.0f, 2.9f, -3.7f, 12.4f, 25.0f, 200.5f, 3600.9f, -100.25f};
        if (rng() % 3 == 0) return std::bit_cast<uint32_t>(kVals[rng() % (sizeof(kVals) / sizeof(kVals[0]))]);
        return std::bit_cast<uint32_t>(static_cast<float>(int32_t(rng() % 10001) - 5000) / 3.0f);
    }
    static const uint32_t kSpecial[] = {0x7fc00000u, 0x00000001u, 0x80000000u, 0x00000000u,
                                        0x7f800000u, 0xff800000u, 0x3f800000u, 0xbf400000u};
    switch (rng() % 4) {
    case 0: return kSpecial[rng() % (sizeof(kSpecial) / sizeof(kSpecial[0]))];
    case 1: return std::bit_cast<uint32_t>(static_cast<float>(int32_t(rng() % 4001) - 2000) / 7.0f);
    default: return rng();
    }
}

constexpr uint32_t kGlobalRvas[] = {
    0x1014400, 0x1014404, 0x101440c, 0x101450c, 0x1014510, 0x1014514, 0x1014518, 0x101451c, 0x1014520,
    0x1014524, 0x1014528, 0x101452c, 0x1014530, 0x1014534, 0x1014538, 0x101453c, 0x1014540, 0x1014544,
    0x1014548, 0x101454c, 0x1014550, 0x1014554, 0x1014558, 0x101455c, 0x1014560, 0x1014564, 0x1014568,
    0x101456c, 0x1014570, 0x1014984, 0x10dac40, 0x10dac44, 0x10dac48, 0x10dac4c,
};
constexpr size_t kGlobalCount = sizeof(kGlobalRvas) / sizeof(kGlobalRvas[0]);

struct Fake {
    void **vt;
};
void *gObjectVT[8];
void *gPersistVT[80];
void *gFileRefVT[16];
void *gSingletonVT[64];
void *gGlobalsVT[32];
void *gEnvMgrVT[16];
void *gRouteMgrVT[24];
Fake gPersist, gFileRef, gSingleton, gGlobals, gEnvMgr, gRouteMgr;
void *gSegment = nullptr;
uint32_t gIdWord = 0;
bool gHasEnvMgr = false;
bool gHasRouteMgr = false;
bool gFileWritable = false;

enum TableMode : uint32_t { modeEmpty = 0, modeComplete, modeDeprecatedOnly, modeMixed };
TableMode gTableMode = modeEmpty;

void *__fastcall ObjSegment(void *, void *)
{
    Log(evSegment);
    return gSegment;
}
uint32_t __fastcall ObjId(void *, void *)
{
    Log(evId);
    return gIdWord;
}
uint32_t __fastcall FileRefSlot9(Fake *, void *)
{
    Log(evFileRef, gFileWritable);
    return Answer(gFileWritable);
}
uint32_t __fastcall PersistRead(Fake *, void *, void *resource, void *segment, uint32_t instance, uint32_t metadata)
{
    using SetFloat = void(__thiscall *)(void *, const char *, float);
    using GetName = const char *(__thiscall *)(void *, int32_t);
    void **vt = *static_cast<void ***>(resource);
    Log(evLoad, segment == gSegment, instance, metadata, reinterpret_cast<GetName>(vt[6])(resource, 0) == nullptr);
    auto add = [&](const char *name, uint32_t bits) {
        Log(evAdd, HashText(name), bits);
        reinterpret_cast<SetFloat>(vt[8])(resource, name, std::bit_cast<float>(bits));
    };
    std::mt19937 rng(Next());
    if (gTableMode == modeComplete) {
        for (size_t i = 0; i < kKeptCount; ++i) add(kKeptKeys[i], RandFloatBits(rng, IsIntKey(i)));
    } else if (gTableMode == modeDeprecatedOnly) {
        for (size_t i = 0; i < kRemovedCount; ++i) {
            if (i == 0 || (rng() & 1)) add(kRemovedKeys[i], RandFloatBits(rng, false));
        }
    } else if (gTableMode == modeMixed) {
        for (size_t i = 0; i < kKeptCount; ++i) {
            if (rng() % 3 != 0) add(kKeptKeys[i], RandFloatBits(rng, IsIntKey(i)));
        }
        for (size_t i = 0; i < kRemovedCount; ++i) {
            if (rng() % 2 == 0) add(kRemovedKeys[i], RandFloatBits(rng, false));
        }
        const unsigned extra = rng() % 3;
        for (unsigned i = 0; i < extra; ++i) {
            const std::string name = std::string("extra_") + char('a' + rng() % 26);
            add(name.c_str(), RandFloatBits(rng, false));
        }
    }
    return Next();
}
uint32_t __fastcall PersistWrite(Fake *, void *, void *resource, void *fileRef, uint32_t instance)
{
    using GetName = const char *(__thiscall *)(void *, int32_t);
    using GetFloat = float(__thiscall *)(void *, const char *, float, bool);
    void **vt = *static_cast<void ***>(resource);
    Log(evSave, fileRef == &gFileRef, instance);
    for (int32_t i = 0;; ++i) {
        const char *name = reinterpret_cast<GetName>(vt[6])(resource, i);
        if (!name) break;
        const float val = reinterpret_cast<GetFloat>(vt[7])(resource, name, -9999.0f, false);
        Log(evSaveEntry, HashText(name), std::bit_cast<uint32_t>(val));
    }
    return Next();
}
uint32_t __fastcall SimSetTuning(Fake *, void *, uint32_t id, float value)
{
    Log(evSimTune, id, std::bit_cast<uint32_t>(value));
    return Answer(true);
}
void __fastcall SimSetFriendship(Fake *, void *, uint32_t value)
{
    Log(evSimFriend, value);
}
void __fastcall EnvSetParam(Fake *, void *, int32_t index, float value)
{
    Log(evEnvSet, index, std::bit_cast<uint32_t>(value));
}
void __fastcall EnvLoadCurve(Fake *, void *)
{
    Log(evEnvCurve);
}
void __fastcall RouteSetDefaultTileCost(Fake *, void *, int32_t index, float cost)
{
    Log(evRouteCost, index, std::bit_cast<uint32_t>(cost));
}
void *__fastcall GlobalsGetRouteMgr(Fake *, void *)
{
    Log(evGetRouteMgr, gHasRouteMgr);
    return gHasRouteMgr ? &gRouteMgr : nullptr;
}
void *__fastcall GlobalsGetEnvMgr(Fake *, void *)
{
    Log(evGetEnvMgr, gHasEnvMgr);
    return gHasEnvMgr ? &gEnvMgr : nullptr;
}

void InitFakes()
{
    for (auto &s : gObjectVT) s = nullptr;
    gObjectVT[0] = reinterpret_cast<void *>(&ObjSegment);
    gObjectVT[1] = reinterpret_cast<void *>(&ObjId);
    for (auto &s : gPersistVT) s = nullptr;
    gPersistVT[72] = reinterpret_cast<void *>(&PersistWrite);
    gPersistVT[73] = reinterpret_cast<void *>(&PersistRead);
    gPersist.vt = gPersistVT;
    for (auto &s : gFileRefVT) s = nullptr;
    gFileRefVT[9] = reinterpret_cast<void *>(&FileRefSlot9);
    gFileRef.vt = gFileRefVT;
    for (auto &s : gSingletonVT) s = nullptr;
    gSingletonVT[5] = reinterpret_cast<void *>(&SimSetTuning);
    gSingletonVT[46] = reinterpret_cast<void *>(&SimSetFriendship);
    gSingleton.vt = gSingletonVT;
    for (auto &s : gEnvMgrVT) s = nullptr;
    gEnvMgrVT[6] = reinterpret_cast<void *>(&EnvLoadCurve);
    gEnvMgrVT[7] = reinterpret_cast<void *>(&EnvSetParam);
    gEnvMgr.vt = gEnvMgrVT;
    for (auto &s : gRouteMgrVT) s = nullptr;
    gRouteMgrVT[17] = reinterpret_cast<void *>(&RouteSetDefaultTileCost);
    gRouteMgr.vt = gRouteMgrVT;
    for (auto &s : gGlobalsVT) s = nullptr;
    gGlobalsVT[18] = reinterpret_cast<void *>(&GlobalsGetRouteMgr);
    gGlobalsVT[20] = reinterpret_cast<void *>(&GlobalsGetEnvMgr);
    gGlobals.vt = gGlobalsVT;
}

struct Cells {
    void **persist = GameAddress<void *>(0x10faf6c);
    void **singleton = GameAddress<void *>(0x10cc290);
    void **globals = GameAddress<void *>(0x10cc288);
    void *savedPersist = *persist;
    void *savedSingleton = *singleton;
    void *savedGlobals = *globals;
    uint32_t savedValues[kGlobalCount]{};
    Cells()
    {
        InitFakes();
        for (size_t i = 0; i < kGlobalCount; ++i) savedValues[i] = *GameAddress<uint32_t>(kGlobalRvas[i]);
        *persist = &gPersist;
    }
    ~Cells()
    {
        *persist = savedPersist;
        *singleton = savedSingleton;
        *globals = savedGlobals;
        for (size_t i = 0; i < kGlobalCount; ++i) *GameAddress<uint32_t>(kGlobalRvas[i]) = savedValues[i];
    }
};

struct FakeAutonomyClient : cTSAutonomyConstantsClient {
    void *GetSegment() override { return ObjSegment(this, nullptr); }
    uint16_t GetTableId() override { return static_cast<uint16_t>(ObjId(this, nullptr)); }
};

struct Scenario {
    bool hasSingleton;
    bool hasGlobals;
    bool hasEnvMgr;
    bool hasRouteMgr;
    bool hasSegment;
    bool writable;
    TableMode mode;
    uint32_t idWord;
};

void RunLoadCase(difftest::Context &ctx, Cells &cells, const Scenario &sc, uint32_t seed, int mode)
{
    Blob sides[2];
    for (int side = 0; side < 2; ++side) {
        std::mt19937 rng(seed * 31 + 7);
        auto *object = static_cast<uint8_t *>(::operator new(cTSAutonomyConstantsClient::kObjectSize));
        uint8_t initial[cTSAutonomyConstantsClient::kObjectSize];
        for (uint8_t &byte : initial) byte = static_cast<uint8_t>(rng());
        if (side == 0) {
            std::memcpy(object, initial, sizeof(initial));
            void *vt = gObjectVT;
            std::memcpy(object, &vt, sizeof(vt));
        } else {
            ::new (object) FakeAutonomyClient();
            std::memcpy(object + sizeof(void *), initial + sizeof(void *), sizeof(initial) - sizeof(void *));
        }
        uint32_t expectedVt = 0;
        std::memcpy(&expectedVt, object, sizeof(expectedVt));

        *cells.singleton = sc.hasSingleton ? &gSingleton : nullptr;
        *cells.globals = sc.hasGlobals ? &gGlobals : nullptr;
        gHasEnvMgr = sc.hasEnvMgr;
        gHasRouteMgr = sc.hasRouteMgr;
        gSegment = sc.hasSegment ? &gFileRef : nullptr;
        gFileWritable = sc.writable;
        gTableMode = sc.mode;
        gIdWord = sc.idWord;

        for (size_t i = 0; i < kGlobalCount; ++i) *GameAddress<uint32_t>(kGlobalRvas[i]) = 0xdead0000u + uint32_t(i);
        gRng.seed(seed + 101);
        ResetLog();
        difftest::FreeRecorder frees;
        if (side == 0) {
            ctx.Original<void(__thiscall *)(void *)>(0x5230f0)(object);
        } else if (mode == 0) {
            VirtualSlot<void(__thiscall *)(void *)>(object, 3)(object);
        } else {
            cTSAutonomyConstantsClientAdapters::Load(reinterpret_cast<cTSAutonomyConstantsClient *>(object), nullptr);
        }
        frees.Stop();

        Blob &b = sides[side];
        b.assign(gLog.begin(), gLog.end());
        b.push_back(0xbeefcafeu);
        uint32_t actualVt = 0;
        std::memcpy(&actualVt, object, sizeof(actualVt));
        b.push_back(actualVt == expectedVt ? 0u : actualVt);
        for (size_t i = sizeof(void *); i < sizeof(initial); ++i) b.push_back(object[i]);
        for (size_t i = 0; i < kGlobalCount; ++i) b.push_back(*GameAddress<uint32_t>(kGlobalRvas[i]));
        size_t sizes[256];
        const size_t n = frees.SortedSizes(sizes, 256);
        b.push_back(n);
        for (size_t i = 0; i < n; ++i) b.push_back(sizes[i]);
        b.push_back(frees.Overflowed());
        ::operator delete(object, cTSAutonomyConstantsClient::kObjectSize);
    }
    ++ctx.cases;
    if (sides[0] != sides[1]) {
        size_t i = 0;
        while (i < sides[0].size() && i < sides[1].size() && sides[0][i] == sides[1][i]) ++i;
        ctx.Fail("Load seed %u mode %d: differ at word %u (sizes %u/%u): %llx vs %llx", seed, mode, unsigned(i),
                 unsigned(sides[0].size()), unsigned(sides[1].size()),
                 i < sides[0].size() ? sides[0][i] : 0ull, i < sides[1].size() ? sides[1][i] : 0ull);
    }
}

} // namespace

DIFF_TEST(TSAutonomyConstantsClient_Construct, 0x5230f0)
{
    cTSAutonomyConstantsClient client;
    ++ctx.cases;
    if (client.mTable != nullptr || client.mTableId != 2 || client.mFlag != 0)
        ctx.Fail("ctor fields: table=%p id=%u flag=%u", client.mTable, unsigned(client.mTableId), unsigned(client.mFlag));
    void *vt = nullptr;
    std::memcpy(&vt, &client, sizeof(vt));
    if (vt != AutonomyClientOwnVTable()) ctx.Fail("ctor vtable mismatch");
}

DIFF_TEST(TSAutonomyConstantsClient_Load, 0x5230f0)
{
    Patches patches;
    Cells cells;

    // Deterministic matrix covering every null-service branch, dirty/clean/deprecated table mode, and writable/null segment.
    uint32_t seed = 0;
    const Scenario fixed[] = {
        {true, true, true, true, true, true, modeEmpty, 0xabcd0002u},
        {true, true, true, true, true, true, modeComplete, 0x12340005u},
        {true, true, true, true, true, false, modeEmpty, 0x00ff0002u},
        {true, true, true, true, true, true, modeDeprecatedOnly, 0xfeed0007u},
        {true, true, true, true, false, false, modeEmpty, 0xffff0003u},
        {false, true, true, true, true, true, modeEmpty, 0x00000002u},
        {true, false, true, true, true, true, modeEmpty, 0x00000002u},
        {true, true, false, true, true, true, modeEmpty, 0x00000002u},
        {true, true, true, false, true, true, modeEmpty, 0x00000002u},
        {false, false, false, false, false, false, modeComplete, 0x00010009u},
        {false, false, false, false, true, true, modeDeprecatedOnly, 0x0002000au},
    };
    for (const Scenario &sc : fixed) {
        RunLoadCase(ctx, cells, sc, seed++, 0);
        RunLoadCase(ctx, cells, sc, seed++, 1);
    }

    // Randomized mixed tables across all combinations.
    std::mt19937 pick(261219);
    for (uint32_t i = 0; i < 80; ++i) {
        const Scenario sc{
            (pick() % 4) != 0,
            (pick() % 4) != 0,
            (pick() % 3) != 0,
            (pick() % 3) != 0,
            (pick() % 5) != 0,
            (pick() % 2) == 0,
            static_cast<TableMode>(pick() % 4),
            pick(),
        };
        RunLoadCase(ctx, cells, sc, seed++, int(i & 1));
    }
}

DIFF_TEST(TSAutonomyConstantsClient_DeletingDestructor_VTable, 0x417030)
{
    Patches patches;
    const uint32_t flagsList[] = {0u, 1u, 0x100u, 0x101u};
    for (uint32_t i = 0; i < 120; ++i) {
        std::mt19937 rng(i * 19 + 13);
        const uint32_t flags = flagsList[i % 4];
        uint32_t words[3];
        for (uint32_t &w : words) w = rng();
        Blob sides[2];
        for (int side = 0; side < 2; ++side) {
            auto *object = static_cast<uint32_t *>(::operator new(cTSAutonomyConstantsClient::kObjectSize));
            if (side == 0) {
                std::memcpy(object, words, sizeof(words));
            } else {
                ::new (object) cTSAutonomyConstantsClient();
                std::memcpy(object + 1, words + 1, sizeof(words) - sizeof(uint32_t));
            }
            difftest::FreeRecorder frees;
            void *result = nullptr;
            if (side == 0) {
                result = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x417030)(object, flags);
            } else if (i % 3 == 0) {
                result = VirtualSlot<void *(__thiscall *)(void *, uint32_t)>(object, 4)(object, flags);
            } else if (i % 3 == 1) {
                result = cTSAutonomyConstantsClientAdapters::DeletingDestructor(
                    reinterpret_cast<cTSAutonomyConstantsClient *>(object), nullptr, flags);
            } else {
                result = reinterpret_cast<cTSAutonomyConstantsClient *>(object)->DeletingDestructor(flags);
            }
            frees.Stop();

            Blob &b = sides[side];
            b.push_back(result == object);
            b.push_back(uint32_t(frees.Count()));
            size_t sizes[4];
            const size_t n = frees.SortedSizes(sizes, 4);
            for (size_t j = 0; j < n; ++j) b.push_back(uint32_t(sizes[j]));
            b.push_back(frees.Freed(object));
            if ((flags & 1) == 0) {
                static const uint32_t kFace[] = {0};
                const uint32_t expectedVt = side == 0 ? uint32_t(uintptr_t(GameAddress<void>(cTSConstantsClient::kVTable)))
                                                      : shape::P(shape::Ours<cTSConstantsClient>(kFace).face[0]);
                b.push_back(object[0] - expectedVt);
                b.insert(b.end(), object + 1, object + 3);
                ::operator delete(object, cTSAutonomyConstantsClient::kObjectSize);
            }
        }
        ++ctx.cases;
        if (sides[0] != sides[1]) {
            ctx.Fail("DeletingDestructor_VTable case %u flags=0x%x differs", i, flags);
            break;
        }
    }
}
