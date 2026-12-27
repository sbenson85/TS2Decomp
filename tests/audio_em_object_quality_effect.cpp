// cEMObjectQualityEffect's two slots (src/audio/cEMObjectQualityEffect.h), lane WO: original vs ours.
//
// Both sides run on an object of their own constructor, called through its vtable: mode 0 the original's 0x240418 and
// 0x2410fe, mode 1 ours. The curves are stood in for (0xc0a6a1 answers from the rng, huge and NaN included; 0xc0a86a
// logs the text it is given), as are the base's slot 3 0x240684 and the cached singleton 0x20ddfb. Compared: results, the
// log of every call in order, the toggle.
//
// Covered RVAs: 0x240418 (Init), 0x2410fe (ModifyEvent), 0x240684 (cEventModifierBase::Init),
// 0x2406bc (cEventModifierBase::LoadProperties), 0x23b510 (ConvertShoeTypePropertySet).
#include "audio/cEMObjectQualityEffect.h"
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZPropertySet.h"
#include "gz/cIGZPropertySet.h"
#include "misc/StartupObjects.h"
#include "rz/MiscHelpersA.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <windows.h>

#include <bit>
#include <cstdarg>
#include <cstring>
#include <limits>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
Blob gLog;
std::mt19937 *gR = nullptr;
cEMObjectQualityEffect *gObject = nullptr;
bool gBaseOk = false;

enum : uint32_t {
    evBase = 0xe1000000,
    evParse = 0xe2000000,
    evEvaluate = 0xe3000000,
    evKey = 0xe4000000,
    evRegistry = 0xe5000000,
    evFind = 0xe6000000,
    evRef = 0xe7000000,
    evSet = 0xe8000000,
};

uint32_t CurveOffset(const void *curve) { return uint32_t(static_cast<const uint8_t *>(curve) - reinterpret_cast<uint8_t *>(gObject)); }

bool __fastcall StandBaseInit(void *self, void *)
{
    gLog.push_back(evBase);
    gLog.push_back(self == gObject);
    return gBaseOk;
}
bool __fastcall StandParse(void *curve, void *, const cRZString *text)
{
    gLog.push_back(evParse);
    gLog.push_back(CurveOffset(curve));
    for (const char c : text->mString) gLog.push_back(uint8_t(c));
    return (*gR)() % 2 != 0;
}
double __fastcall StandEvaluate(void *curve, void *, float x)
{
    gLog.push_back(evEvaluate);
    gLog.push_back(CurveOffset(curve));
    gLog.push_back(std::bit_cast<uint32_t>(x));
    std::mt19937 &r = *gR;
    switch (r() % 8) {
    case 0: return std::numeric_limits<double>::quiet_NaN();
    case 1: return 5e9 * (r() % 2 ? 1.0 : -1.0);  // past 32 bits
    case 2: return 1e30 * (r() % 2 ? 1.0 : -1.0); // past 64 bits
    case 3: return -double(r() % 2000) / 8.0;
    default: return double(r() % 40000) / 8.0;
    }
}

// The vtable our constructor of T stores at +0.
template <class T> void *const *OurVTable()
{
    static void *const *table = nullptr;
    if (!table) {
        const T object;
        table = *static_cast<void *const *const *>(static_cast<const void *>(&object));
    }
    return table;
}

struct Fake {
    void **vt;
    Fake *next; // the registry of the singleton
};
void *gSingletonVT[32], *gRegistryVT[32], *gFoundVT[4], *gEventVT[16];
Fake gFound{gFoundVT, nullptr}, gRegistry{gRegistryVT, nullptr}, gSingleton{gSingletonVT, &gRegistry}, gEvent{gEventVT, nullptr};

void *__cdecl StandSingleton() { return &gSingleton; }
void *__fastcall SingletonRegistry(Fake *f, void *)
{
    gLog.push_back(evRegistry);
    return f->next;
}
void *__fastcall RegistryFind(Fake *, void *, uint32_t key)
{
    gLog.push_back(evFind);
    gLog.push_back(key);
    return (*gR)() % 4 ? &gFound : nullptr;
}
uint32_t __fastcall FoundAddRef(Fake *, void *)
{
    gLog.push_back(evRef | 1);
    return (*gR)();
}
uint32_t __fastcall FoundRelease(Fake *, void *)
{
    gLog.push_back(evRef | 2);
    return (*gR)();
}
uint32_t __fastcall EventKey(Fake *, void *, uint32_t id)
{
    gLog.push_back(evKey);
    gLog.push_back(id);
    return (*gR)();
}
void __fastcall EventSet(Fake *, void *, uint32_t id, uint32_t value)
{
    gLog.push_back(evSet);
    gLog.push_back(id);
    gLog.push_back(value);
}

const bool gFilled = [] {
    gSingletonVT[26] = reinterpret_cast<void *>(&SingletonRegistry);
    gRegistryVT[29] = reinterpret_cast<void *>(&RegistryFind);
    gFoundVT[1] = reinterpret_cast<void *>(&FoundAddRef);
    gFoundVT[2] = reinterpret_cast<void *>(&FoundRelease);
    gEventVT[11] = reinterpret_cast<void *>(&EventKey);
    gEventVT[12] = reinterpret_cast<void *>(&EventSet);
    return true;
}();

} // namespace

DIFF_TEST(EMObjectQualityEffect_Slots, 0x240418)
{
    using InitFn = bool(__thiscall *)(void *);
    using ApplyFn = bool(__thiscall *)(void *, void *, void *);
    using LifeFn = void *(__thiscall *)(void *);
    constexpr uint32_t kVTable = 0xdad63c;
    const unsigned initSlot = shape::SlotOf(kVTable, 7, 0x240418), modifySlot = shape::SlotOf(kVTable, 7, 0x2410fe);
    shape::StandIn base{0x240684u, shape::VirtualMemberCode(&cEventModifierBase::Init, OurVTable<cEventModifierBase>()),
                        &StandBaseInit};
    shape::StandIn parse{0xc0a86au, &startupobj::ZeroedVector20::ParseFromString, &StandParse};
    shape::StandIn evaluate{0xc0a6a1u, &startupobj::ZeroedVector20::Evaluate, &StandEvaluate};
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &StandSingleton};
    alignas(8) uint8_t block[sizeof(cEMObjectQualityEffect)];
    cEMObjectQualityEffect ours;
    ctx.Original<LifeFn>(0x23f285)(block);
    cEMObjectQualityEffect *const objects[2] = {reinterpret_cast<cEMObjectQualityEffect *>(block), &ours};
    uint32_t *toggle = GameAddress<uint32_t>(cEMObjectQualityEffect::kQualityToggle);
    const uint32_t savedToggle = *toggle;
    for (uint32_t seed = 0; seed < 400; ++seed) {
        Blob blobs[2];
        for (int mode = 0; mode < 2; ++mode) {
            Blob &b = blobs[mode];
            gLog.clear();
            gObject = objects[mode];
            void *const *const table = *static_cast<void *const *const *>(static_cast<const void *>(gObject));
            std::mt19937 r(seed * 15485863u + 1);
            gR = &r;
            static const uint32_t kToggles[] = {0, 1, 7, 0xffffffffu};
            *toggle = kToggles[r() % 4];
            for (int step = 0; step < 12; ++step) {
                b.push_back(0x0b000000u | uint32_t(step));
                if (r() % 3 == 0) {
                    gBaseOk = r() % 4 != 0;
                    const bool ok = reinterpret_cast<InitFn>(table[initSlot])(gObject);
                    b.push_back(uint32_t(ok));
                } else {
                    const bool ok = reinterpret_cast<ApplyFn>(table[modifySlot])(gObject, &gEvent, nullptr);
                    b.push_back(uint32_t(ok));
                }
                b.insert(b.end(), gLog.begin(), gLog.end());
                gLog.clear();
                b.push_back(*toggle);
            }
            gR = nullptr;
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) {
            size_t i = 0;
            while (i < blobs[0].size() && i < blobs[1].size() && blobs[0][i] == blobs[1][i]) ++i;
            ctx.Fail("EMObjectQualityEffect_Slots seed %u: differ at word %u: %08x vs %08x", seed, uint32_t(i),
                     i < blobs[0].size() ? blobs[0][i] : 0, i < blobs[1].size() ? blobs[1][i] : 0);
            break;
        }
    }
    *toggle = savedToggle;
    ctx.Original<LifeFn>(0x23f3f0)(block);
}

namespace em_base_test {

using Blob = std::vector<uint32_t>;
Blob gBaseLog;

void PushStr(const char *s)
{
    if (!s) {
        gBaseLog.push_back(0xffffffffu);
        return;
    }
    for (const unsigned char *p = reinterpret_cast<const unsigned char *>(s); *p; ++p) gBaseLog.push_back(*p);
    gBaseLog.push_back(0);
}

struct VtablePatch {
    void **slot;
    void *saved;
    VtablePatch(uint32_t vtable, unsigned index, void *stand) : slot(GameAddress<void *>(vtable + index * 4))
    {
        DWORD old = 0;
        VirtualProtect(slot, 4, PAGE_READWRITE, &old);
        saved = *slot;
        *slot = stand;
    }
    ~VtablePatch() { *slot = saved; }
};

void __cdecl LogLine(cRZStd *self, uint32_t channel, uint32_t level, const char *format, ...)
{
    gBaseLog.push_back(0xf1000000u);
    PushStr(self->mFile);
    gBaseLog.push_back(self->mLine);
    gBaseLog.push_back(channel);
    gBaseLog.push_back(level);
    PushStr(format);
}

// Fake string-keyed source property set for ConvertShoeTypePropertySet (0x23b510).
struct SrcEntry {
    const char *key;
    void *value;
};
struct FakeSrcSet {
    void **vt;
    std::vector<SrcEntry> entries;
    size_t pos = 0;
    uint32_t refs = 0;
};
struct FakeDstSet {
    void **vt;
    uint32_t refs = 0;
};
void *gSrcVT[16], *gDstVT[16];
bool __fastcall Src_GetFirst(FakeSrcSet *self, void *, GZServiceString *key, void **val)
{
    gBaseLog.push_back(0xf2000006u);
    self->pos = 0;
    if (self->entries.empty()) return false;
    key->assign(self->entries[0].key);
    *val = self->entries[0].value;
    return true;
}
bool __fastcall Src_GetNext(FakeSrcSet *self, void *, GZServiceString *key, void **val)
{
    gBaseLog.push_back(0xf2000007u);
    ++self->pos;
    if (self->pos >= self->entries.size()) return false;
    key->assign(self->entries[self->pos].key);
    *val = self->entries[self->pos].value;
    return true;
}
bool __fastcall Dst_SetProperty(FakeDstSet *, void *, const uint32_t *key, void *val)
{
    gBaseLog.push_back(0xf3000003u);
    gBaseLog.push_back(*key);
    gBaseLog.push_back(reinterpret_cast<uint32_t>(val));
    return true;
}

// Fakes for LoadProperties (0x2406bc) and Init (0x240684).
struct FakeRes {
    void **vt;
    uint32_t tag = 0;
    bool qiOk = true;
    cGZPersistResourceKey key{};
    uint32_t refs = 0;
};
struct FakeResMgr {
    void **vt;
    uint32_t tag = 0;
    uint32_t refs = 0;
};
void *gResVT[16], *gResMgrVT[16], *gPersistVT[16];
FakeRes gShoeOld{gResVT, 0x101u}, gSkillOld{gResVT, 0x102u};
FakeRes gShoeSrc{gResVT, 0x201u}, gSkillNew{gResVT, 0x202u};
FakeRes gPersistFace{gPersistVT, 0x301u};
FakeResMgr gForgetMgr{gResMgrVT, 0x401u}, gPersistSys{gResMgrVT, 0x402u};

struct BaseScenario {
    bool hasShoeOld = false;
    bool hasSkillOld = false;
    bool forgetMgrOk = true;
    bool qiPersistOk = true;
    bool shoeGetOk = true;
    bool shoeSrcNonNull = true;
    bool convertOk = true;
    bool skillGetOk = true;
    uint32_t shoeKeyLo = 0x11111111u, shoeKeyHi = 0x22222222u;
    uint32_t skillKeyLo = 0x33333333u, skillKeyHi = 0x44444444u;
};
BaseScenario gBScn;
uint32_t gCreatedSetTag = 0x90000000u;

bool __fastcall Res_QI(FakeRes *self, void *, uint32_t iid, void **out)
{
    gBaseLog.push_back(0xf4000000u);
    gBaseLog.push_back(self->tag);
    gBaseLog.push_back(iid);
    if (gBScn.qiPersistOk && iid == 0x456b8f1du) {
        gPersistFace.key = self->key;
        *out = &gPersistFace;
        return true;
    }
    return false;
}
uint32_t __fastcall Res_AddRef(FakeRes *self, void *)
{
    gBaseLog.push_back(0xf4000001u);
    gBaseLog.push_back(self->tag);
    return ++self->refs;
}
uint32_t __fastcall Res_Release(FakeRes *self, void *)
{
    gBaseLog.push_back(0xf4000002u);
    gBaseLog.push_back(self->tag);
    return --self->refs;
}
cGZPersistResourceKey *__fastcall Persist_GetKey(FakeRes *self, void *, cGZPersistResourceKey *out)
{
    gBaseLog.push_back(0xf5000003u);
    *out = self->key;
    return out;
}
uint32_t __fastcall Persist_Release(FakeRes *, void *)
{
    gBaseLog.push_back(0xf5000002u);
    return 0;
}
uint32_t __fastcall ResMgr_Release(FakeResMgr *self, void *)
{
    gBaseLog.push_back(0xf6000002u);
    gBaseLog.push_back(self->tag);
    return 0;
}
bool __fastcall ResMgr_Forget(FakeResMgr *self, void *, const cGZPersistResourceKey *key)
{
    gBaseLog.push_back(0xf600000au);
    gBaseLog.push_back(self->tag);
    gBaseLog.push_back(key->type);
    gBaseLog.push_back(key->group);
    gBaseLog.push_back(key->instance);
    gBaseLog.push_back(key->resource);
    return true;
}
uint32_t __fastcall ResMgr_GetPrivate(FakeResMgr *self, void *, const cGZPersistResourceKey *key, uint32_t iid,
                                      void **out, uint32_t a4, uint32_t a5)
{
    gBaseLog.push_back(0xf6000005u);
    gBaseLog.push_back(self->tag);
    gBaseLog.push_back(key->type);
    gBaseLog.push_back(key->group);
    gBaseLog.push_back(key->instance);
    gBaseLog.push_back(key->resource);
    gBaseLog.push_back(iid);
    gBaseLog.push_back(a4);
    gBaseLog.push_back(a5);
    constexpr uint32_t kAboveAl = 0x5a5a00; // the answer is a byte: the upper ones are whatever eax held
    if (key->instance == gBScn.shoeKeyLo) {
        if (!gBScn.shoeGetOk) return kAboveAl;
        *out = gBScn.shoeSrcNonNull ? &gShoeSrc : nullptr;
        return kAboveAl | 1;
    }
    if (!gBScn.skillGetOk) return kAboveAl;
    *out = &gSkillNew;
    return kAboveAl | 1;
}

uint32_t Framework_GetSystemService(svcfx::Obj *, uint32_t *args)
{
    // args: [serviceId, iid, out]
    const uint32_t svc = args[0];
    const uint32_t iid = args[1];
    gBaseLog.push_back(0xf7000001u);
    gBaseLog.push_back(svc);
    gBaseLog.push_back(iid);
    void *outVal = nullptr;
    uint32_t ret = 0u;
    if (svc == kPersistResourceManagerService && iid == kPersistResourceManagerIid) {
        outVal = gBScn.forgetMgrOk ? &gForgetMgr : nullptr;
        ret = gBScn.forgetMgrOk ? 1u : 0u;
    } else if (svc == kPersistResourceManagerService && iid == 0x9af5e924u) {
        outVal = &gPersistSys;
        ret = 1u;
    }
    std::memcpy(reinterpret_cast<void *>(args[2]), &outVal, sizeof(outVal));
    return ret;
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p) { ::operator delete(p); }
bool __cdecl StandConvert(void *src, void *dst)
{
    gBaseLog.push_back(0xf7000003u);
    gBaseLog.push_back(src == &gShoeSrc ? 1u : 0u);
    gBaseLog.push_back(dst != nullptr ? 1u : 0u);
    return gBScn.convertOk;
}

uint32_t NormPtr(void *p, void *created)
{
    if (!p) return 0;
    if (p == &gShoeOld) return 0x101u;
    if (p == &gSkillOld) return 0x102u;
    if (p == &gShoeSrc) return 0x201u;
    if (p == &gSkillNew) return 0x202u;
    if (p == created) return gCreatedSetTag;
    return 0xdeadbeefu;
}

const bool gInitVTs = [] {
    gSrcVT[6] = reinterpret_cast<void *>(&Src_GetFirst);
    gSrcVT[7] = reinterpret_cast<void *>(&Src_GetNext);
    gDstVT[3] = reinterpret_cast<void *>(&Dst_SetProperty);
    gResVT[0] = reinterpret_cast<void *>(&Res_QI);
    gResVT[1] = reinterpret_cast<void *>(&Res_AddRef);
    gResVT[2] = reinterpret_cast<void *>(&Res_Release);
    gPersistVT[2] = reinterpret_cast<void *>(&Persist_Release);
    gPersistVT[3] = reinterpret_cast<void *>(&Persist_GetKey);
    gResMgrVT[2] = reinterpret_cast<void *>(&ResMgr_Release);
    gResMgrVT[5] = reinterpret_cast<void *>(&ResMgr_GetPrivate);
    gResMgrVT[10] = reinterpret_cast<void *>(&ResMgr_Forget);
    return true;
}();

} // namespace em_base_test

DIFF_TEST(EventModifierBase_ConvertShoeTypes, 0x23b510)
{
    using namespace em_base_test;
    using Fn = uint32_t(__cdecl *)(void *, void *);
    const Fn orig = ctx.Original<Fn>(0x23b510);

    svcfx::AllocatorScope allocScope;
    gBaseLog.reserve(256);
    const std::vector<std::vector<SrcEntry>> tables = {
        {},
        {{"0", nullptr}},
        {{"42", reinterpret_cast<void *>(0x1111u)}, {"0x1a", reinterpret_cast<void *>(0x2222u)}},
        {{"0XFF", reinterpret_cast<void *>(0x3333u)},
         {"123456789", reinterpret_cast<void *>(0x4444u)},
         {"0000000000000000000123", reinterpret_cast<void *>(0x5555u)}, // > 15 chars -> heap alloc
         {"-1", reinterpret_cast<void *>(0x6666u)},
         {"notanumber", reinterpret_cast<void *>(0x7777u)}},
    };

    auto run = [&](bool useNullSrc, bool useNullDst, const std::vector<SrcEntry> &entries) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            FakeSrcSet src{gSrcVT, entries, 0, 0};
            FakeDstSet dst{gDstVT, 0};
            gBaseLog.clear();
            long long blocks = 0;
            uint32_t r = 0;
            void *const s = useNullSrc ? nullptr : &src;
            void *const d = useNullDst ? nullptr : &dst;
            {
                difftest::AllocationCounter counter;
                r = side == 0 ? (orig(s, d) & 0xffu)
                              : uint32_t(ConvertShoeTypePropertySet(static_cast<cIGZPropertySetString *>(s),
                                                                    static_cast<cIGZPropertySetUint32 *>(d)));
                counter.Stop();
                blocks = counter.Blocks();
            }
            blobs[side].push_back(r);
            blobs[side].push_back(static_cast<uint32_t>(blocks));
            blobs[side].insert(blobs[side].end(), gBaseLog.begin(), gBaseLog.end());
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) {
            size_t i = 0;
            while (i < blobs[0].size() && i < blobs[1].size() && blobs[0][i] == blobs[1][i]) ++i;
            ctx.Fail("ConvertShoeTypes null(%d,%d) n=%u differ at %u: %08x vs %08x", useNullSrc, useNullDst,
                     unsigned(entries.size()), unsigned(i), i < blobs[0].size() ? blobs[0][i] : 0,
                     i < blobs[1].size() ? blobs[1][i] : 0);
        }
    };

    run(true, false, tables[1]);
    run(false, true, tables[1]);
    run(true, true, tables[0]);
    for (const auto &t : tables) run(false, false, t);
}

DIFF_TEST(EventModifierBase_LoadProperties, 0x2406bc)
{
    using namespace em_base_test;
    using LoadFn = uint32_t(__thiscall *)(void *);
    using InitFn = bool(__thiscall *)(void *);
    const LoadFn origLoad = ctx.Original<LoadFn>(0x2406bc);
    const InitFn origInit = ctx.Original<InitFn>(0x240684);

    svcfx::AllocatorScope allocScope;
    svcfx::Globals globals;
    svcfx::gObjs[0].Reset(0);
    svcfx::gObjs[0].Set(5, "ddp", 0u, &Framework_GetSystemService);
    svcfx::gFrameworkIndex = 0;
    globals.Set(0x10c9378, &svcfx::gObjs[0]);
    globals.Set(svcfx::kPersistCell, nullptr);
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn convert(0x23b510, &ConvertShoeTypePropertySet, &StandConvert);
    VtablePatch logLine(cRZStd::kVTable, 2, reinterpret_cast<void *>(&LogLine));
    vtpair::MirrorSlots ourLogLine(cRZStd::kVTable, GameAddress<void *>(cRZStd::kVTable), {2});

    uint32_t *const shoeLo = GameAddress<uint32_t>(0x10cc6e0);
    uint32_t *const shoeHi = GameAddress<uint32_t>(0x10cc6e4);
    uint32_t *const skillLo = GameAddress<uint32_t>(0x10cc6e8);
    uint32_t *const skillHi = GameAddress<uint32_t>(0x10cc6ec);
    const uint32_t savedKeys[4] = {*shoeLo, *shoeHi, *skillLo, *skillHi};

    std::mt19937 rng(0x2406bc);
    for (uint32_t seed = 0; seed < 120; ++seed) {
        BaseScenario scn;
        scn.hasShoeOld = (seed & 1) != 0;
        scn.hasSkillOld = (seed & 2) != 0;
        scn.forgetMgrOk = (seed & 4) != 0;
        scn.qiPersistOk = (seed & 8) != 0;
        scn.shoeGetOk = (seed % 5) != 0;
        scn.shoeSrcNonNull = (seed % 7) != 0;
        scn.convertOk = (seed % 6) != 0;
        scn.skillGetOk = (seed % 4) != 0;
        const bool viaInit = (seed % 3) == 0;
        scn.shoeKeyLo = 0x10000u + rng() % 100;
        scn.shoeKeyHi = 0x20000u + rng() % 100;
        scn.skillKeyLo = 0x30000u + rng() % 100;
        scn.skillKeyHi = 0x40000u + rng() % 100;

        *shoeLo = scn.shoeKeyLo;
        *shoeHi = scn.shoeKeyHi;
        *skillLo = scn.skillKeyLo;
        *skillHi = scn.skillKeyHi;
        gShoeOld.key = {1, 2, 3, 4};
        gSkillOld.key = {5, 6, 7, 8};

        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            gBScn = scn;
            ts2_rva_10faf6c = (seed & 16) ? static_cast<void *>(&gPersistSys) : nullptr;
            gShoeOld.refs = 1;
            gSkillOld.refs = 1;
            gShoeSrc.refs = 1;
            gSkillNew.refs = 1;
            gBaseLog.clear();
            cEventModifierBase base;
            // The fakes go in and out of the two members as words, their references being the test's.
            void **const shoeTypes = static_cast<void **>(static_cast<void *>(&base.mShoeTypes));
            void **const skillRanges = static_cast<void **>(static_cast<void *>(&base.mSkillLevelRanges));
            *shoeTypes = scn.hasShoeOld ? &gShoeOld : nullptr;
            *skillRanges = scn.hasSkillOld ? &gSkillOld : nullptr;
            const uint32_t ret =
                viaInit ? uint32_t(side == 0 ? origInit(&base) : base.Init())
                            : (side == 0 ? (origLoad(&base) & 0xffu) : uint32_t(base.LoadProperties()));
            void *created = (*shoeTypes != &gShoeOld) ? *shoeTypes : nullptr;
            blobs[side].push_back(ret);
            blobs[side].push_back(NormPtr(*shoeTypes, created));
            blobs[side].push_back(NormPtr(*skillRanges, created));
            blobs[side].push_back(gShoeOld.refs);
            blobs[side].push_back(gSkillOld.refs);
            blobs[side].push_back(gShoeSrc.refs);
            blobs[side].push_back(gSkillNew.refs);
            blobs[side].insert(blobs[side].end(), gBaseLog.begin(), gBaseLog.end());
            if (created) {
                static_cast<cIGZUnknown *>(created)->Release();
            }
            *shoeTypes = *skillRanges = nullptr;
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) {
            size_t i = 0;
            while (i < blobs[0].size() && i < blobs[1].size() && blobs[0][i] == blobs[1][i]) ++i;
            ctx.Fail("LoadProperties seed %u (init=%d): differ at word %u: %08x vs %08x", seed, viaInit,
                     unsigned(i), i < blobs[0].size() ? blobs[0][i] : 0, i < blobs[1].size() ? blobs[1][i] : 0);
            break;
        }
    }

    *shoeLo = savedKeys[0];
    *shoeHi = savedKeys[1];
    *skillLo = savedKeys[2];
    *skillHi = savedKeys[3];
}
