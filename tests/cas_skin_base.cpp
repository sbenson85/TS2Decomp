// Differential tests for nTSCASCore::cTSSkinBase (3-face MI standalone-shape base class) and
// nTSCASCore::GetZeroResourceKey (0x4f8e50).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 3 faces (+0 0xe89b98, +4 0xe89c1c, +8 0xe89c30).
//   - GetZeroResourceKey (0x4f8e50): returns &ts2_rva_10d9f54 (16 zero bytes in .bss, exact address match, pointer stability).
//   - Constructor (0xb72230): random-filled storage -> exact vtables + every field (narrowing: skips unwritten
//     3-byte struct padding at +0x19..+0x1b, which original 0xb72230 does not write).
//   - Destructor (0xb72ad0) & deleting destructor slot 30 (0xb730d0): SSO and heap strings (including >0x1000
//     big-allocation path), flags=0 vs flags=1 with FreeRecorder / AllocationCounter.
//   - All 3 faces & all 32 + 4 + 5 vtable slots through both game and compiler vtables (including adjustor thunks
//     0xb7bc54, 0xb7bc5c, 0xb814f7, 0xb814ff, 0xb7b76c and folded 0x451040).
//   - Non-virtual setters (0xb656f0, 0xb81770, 0xb817d0, 0xb81940, 0xb81950, 0xb81ab0, 0xb81c00).
//   - WriteToPropertySet (0xb78940), ReadFromPropertySet (0xb7fec0), CopyFrom (0xb76460), Describe (0xb7a700).
//   - Adapters test with arity-matched trap vtables proving no kept adapter loops back into its own slot.

#include "cas/cTSSkinBase.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;
using nTSCASCore::cITSBinableResource;
using nTSCASCore::cITSSkinEntryBase;
using nTSCASCore::cTSSkinBase;
using nTSCASCore::cTSSkinBaseAdapters;

template <size_t FaceOffset> const void *SkinBaseOwnVTable()
{
    static const cTSSkinBase probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kSkinBaseVtPairs[] = {
    {"cTSSkinBase", cTSSkinBase::kPrimaryVTable, &SkinBaseOwnVTable<0>},
    {"cTSSkinBase+4", cTSSkinBase::kBinableVTable, &SkinBaseOwnVTable<4>},
    {"cTSSkinBase+8", cTSSkinBase::kSelfDescribingVTable, &SkinBaseOwnVTable<8>},
};
REGISTER_VT_PAIRS(kSkinBaseVtPairs);

constexpr uint32_t kFaceOffsets[3] = {0, 4, 8};
constexpr uint32_t kFaceVTables[3] = {cTSSkinBase::kPrimaryVTable, cTSSkinBase::kBinableVTable,
                                      cTSSkinBase::kSelfDescribingVTable};

cGZPersistResourceKey MakeKey(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return cGZPersistResourceKey{a, b, c, d};
}

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(cGZPersistResourceKey)) == 0;
}

uint32_t FloatBits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, sizeof(b));
    return b;
}

template <class Fn> Fn OrigFn(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }

void *BuildOriginal(void *mem)
{
    using CtorFn = void *(__thiscall *)(void *);
    return OrigFn<CtorFn>(0xb72230)(mem);
}

void DestroyOriginal(void *mem)
{
    using DtorFn = void(__thiscall *)(void *);
    OrigFn<DtorFn>(0xb72ad0)(mem);
}

cTSSkinBase *BuildOurs(void *mem) { return ::new (mem) cTSSkinBase; }

void DestroyOurs(void *mem) { static_cast<cTSSkinBase *>(mem)->cTSSkinBase::~cTSSkinBase(); }

template <class R, class... Args> R CallFaceSlot(void *obj, uint32_t faceOffset, unsigned slot, Args... args)
{
    uint8_t *face = static_cast<uint8_t *>(obj) + faceOffset;
    void *const *vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    using Fn = R(__thiscall *)(void *, Args...);
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

// Compare two live cTSSkinBase objects: vtables via vtpair, every field exact, std::string contents exact.
// Skips the 3 unwritten padding bytes at +0x19..+0x1b.
void CompareSkinBase(difftest::Context &ctx, const char *label, const void *origMem, const void *oursMem)
{
    for (unsigned f = 0; f < 3; ++f) {
        const uint32_t ow = shape::Word(origMem, kFaceOffsets[f]);
        const uint32_t nw = shape::Word(oursMem, kFaceOffsets[f]);
        if (!vtpair::Same(ow, nw)) {
            ctx.Fail("%s: face +%u vtable mismatch orig=0x%08x ours=0x%08x", label, kFaceOffsets[f], ow, nw);
            return;
        }
    }
    const auto *o = static_cast<const cTSSkinBase *>(origMem);
    const auto *n = static_cast<const cTSSkinBase *>(oursMem);
    if (o->mRefCount != n->mRefCount) ctx.Fail("%s: mRefCount %u != %u", label, o->mRefCount, n->mRefCount);
    if (o->mVersion != n->mVersion) ctx.Fail("%s: mVersion %u != %u", label, o->mVersion, n->mVersion);
    if (o->mPriority != n->mPriority) ctx.Fail("%s: mPriority %d != %d", label, o->mPriority, n->mPriority);
    if (o->mProduct != n->mProduct) ctx.Fail("%s: mProduct %u != %u", label, o->mProduct, n->mProduct);
    if (o->mAge != n->mAge) ctx.Fail("%s: mAge %u != %u", label, o->mAge, n->mAge);
    if (o->mGender != n->mGender) ctx.Fail("%s: mGender %u != %u", label, o->mGender, n->mGender);
    if (o->mSpecies != n->mSpecies) ctx.Fail("%s: mSpecies %u != %u", label, o->mSpecies, n->mSpecies);
    if (o->mParts != n->mParts) ctx.Fail("%s: mParts 0x%x != 0x%x", label, o->mParts, n->mParts);
    if (o->mPetCoats != n->mPetCoats) ctx.Fail("%s: mPetCoats 0x%x != 0x%x", label, o->mPetCoats, n->mPetCoats);
    if (o->mFlags != n->mFlags) ctx.Fail("%s: mFlags 0x%x != 0x%x", label, o->mFlags, n->mFlags);
    if (FloatBits(o->mGenetic) != FloatBits(n->mGenetic))
        ctx.Fail("%s: mGenetic 0x%08x != 0x%08x", label, FloatBits(o->mGenetic), FloatBits(n->mGenetic));
    if (o->mName != n->mName)
        ctx.Fail("%s: mName '%s' != '%s'", label, o->mName.c_str(), n->mName.c_str());
    if (o->mSkinType != n->mSkinType) ctx.Fail("%s: mSkinType %u != %u", label, o->mSkinType, n->mSkinType);
    if (!SameKey(o->mCreator, n->mCreator)) ctx.Fail("%s: mCreator mismatch", label);
    if (!SameKey(o->mFamily, n->mFamily)) ctx.Fail("%s: mFamily mismatch", label);
    if (!SameKey(o->mKey, n->mKey)) ctx.Fail("%s: mKey mismatch", label);
}

// ---- Fake persist system (records GetResourceManager slot 3) ----

struct FakePersistSystem {
    void *const *vtable;
    uint32_t getMgrCalls = 0;

    static void *__fastcall GetResourceManager(FakePersistSystem *self, void *)
    {
        ++self->getMgrCalls;
        return nullptr;
    }

    static FakePersistSystem Make()
    {
        static void *const kVt[4] = {nullptr, nullptr, nullptr,
                                     reinterpret_cast<void *>(&FakePersistSystem::GetResourceManager)};
        return FakePersistSystem{kVt, 0};
    }
};

struct PersistSystemScope {
    void *saved;
    explicit PersistSystemScope(FakePersistSystem *fake) : saved(ts2_rva_10faf6c) { ts2_rva_10faf6c = fake; }
    ~PersistSystemScope() { ts2_rva_10faf6c = saved; }
};

// ---- Fake cIGZPropertySetString (works with both game-vtable and our-vtable cIGZAny objects) ----

struct PropEvent {
    enum class Kind { Set, Remove, Get };
    Kind kind;
    std::string key;
    uint32_t anyType = 0;
    uint32_t u32Val = 0;
    int32_t i32Val = 0;
    uint32_t f32Bits = 0;
    std::string strVal;
    bool found = false;

    bool operator==(const PropEvent &o) const
    {
        return kind == o.kind && key == o.key && anyType == o.anyType && u32Val == o.u32Val && i32Val == o.i32Val &&
               f32Bits == o.f32Bits && strVal == o.strVal && found == o.found;
    }
};

struct FakePropEntry {
    uint32_t typeId = 0;
    uint32_t u32Val = 0;
    int32_t i32Val = 0;
    float f32Val = 0.0f;
    std::string strVal;
};

class FakePropertySet : public cIGZPropertySetString {
public:
    std::vector<PropEvent> events;
    std::vector<std::pair<std::string, FakePropEntry>> entries;

    FakePropertySet() { events.reserve(64); }

    void PutUint(const char *k, uint32_t v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeUint32;
        e.u32Val = v;
        entries.push_back({k, e});
    }
    void PutSint(const char *k, int32_t v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeSint32;
        e.i32Val = v;
        entries.push_back({k, e});
    }
    void PutFloat(const char *k, float v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeFloat32;
        e.f32Val = v;
        entries.push_back({k, e});
    }
    void PutString(const char *k, const char *v)
    {
        FakePropEntry e{};
        e.typeId = gzany::kTypeString;
        e.strVal = v;
        entries.push_back({k, e});
    }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    bool SetProperty(const GZServiceString *key, void *value) override
    {
        auto *any = static_cast<cIGZAny *>(value);
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Set;
        ev.key = key->c_str();
        ev.anyType = any->GetType();
        if (ev.anyType == gzany::kTypeUint32) {
            ev.u32Val = static_cast<gz::AnyUint32 *>(any)->mValue;
        } else if (ev.anyType == gzany::kTypeSint32) {
            ev.i32Val = static_cast<gz::AnySint32 *>(any)->mValue;
        } else if (ev.anyType == gzany::kTypeFloat32) {
            ev.f32Bits = FloatBits(static_cast<gz::AnyFloat32 *>(any)->mValue);
        } else if (ev.anyType == gzany::kTypeString) {
            cIGZString *s = static_cast<gz::AnyString *>(any)->mString;
            ev.strVal = s ? s->ToChar() : "<null>";
        }
        events.push_back(ev);
        return true;
    }

    bool RemoveProperty(const GZServiceString *key) override
    {
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Remove;
        ev.key = key->c_str();
        events.push_back(ev);
        return true;
    }

    void Clear() override {}
    bool GetFirst(GZServiceString *, void **) override { return false; }
    bool GetNext(GZServiceString *, void **) override { return false; }
    void *GetProperty(const GZServiceString *) override { return nullptr; }

    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *any = static_cast<cIGZAny *>(out);
        PropEvent ev{};
        ev.kind = PropEvent::Kind::Get;
        ev.key = key->c_str();
        ev.anyType = any->GetType();
        for (const auto &kv : entries) {
            if (kv.first == ev.key && kv.second.typeId == ev.anyType) {
                ev.found = true;
                if (ev.anyType == gzany::kTypeUint32) {
                    static_cast<gz::AnyUint32 *>(any)->mValue = kv.second.u32Val;
                    ev.u32Val = kv.second.u32Val;
                } else if (ev.anyType == gzany::kTypeSint32) {
                    static_cast<gz::AnySint32 *>(any)->mValue = kv.second.i32Val;
                    ev.i32Val = kv.second.i32Val;
                } else if (ev.anyType == gzany::kTypeFloat32) {
                    static_cast<gz::AnyFloat32 *>(any)->mValue = kv.second.f32Val;
                    ev.f32Bits = FloatBits(kv.second.f32Val);
                } else if (ev.anyType == gzany::kTypeString) {
                    auto *as = static_cast<gz::AnyString *>(any);
                    auto *fresh = new cRZString();
                    fresh->AddRef();
                    fresh->FromChar(kv.second.strVal.c_str());
                    if (as->mString) as->mString->Release();
                    as->mString = fresh;
                    ev.strVal = kv.second.strVal;
                }
                events.push_back(ev);
                return true;
            }
        }
        ev.found = false;
        events.push_back(ev);
        return false;
    }

    bool HasProperty(const GZServiceString *) override { return false; }
    uint32_t GetCount() override { return static_cast<uint32_t>(entries.size()); }
    void CopyFrom(cIGZPropertySetT *) override {}
    const char *KeyToString(uint32_t, cIGZString *) override { return ""; }
};

// ---- Logging cITSSkinEntryBase fake for CopyFrom ----

class LoggingSkinSource : public cITSSkinEntryBase {
public:
    cGZPersistResourceKey key = MakeKey(0x11111111, 0x22222222, 0x33333333, 0x44444444);
    cGZPersistResourceKey creator = MakeKey(0, 0, 0, 0);
    cGZPersistResourceKey family = MakeKey(0xaaaa0001, 0xbbbb0002, 0xcccc0003, 0xdddd0004);
    uint32_t skinType = 7;
    std::string name = "TestSkinOverlayNameLongEnoughForHeap";
    uint32_t version = 4;
    uint16_t product = 0x1234;
    uint32_t age = 0xff;
    uint32_t gender = 0x82;
    uint32_t species = 3;
    uint32_t parts = 0xdeadbeef;
    uint32_t petCoats = 0x13579bdf;
    float genetic = 0.625f;
    uint32_t flags = 0x0f0f0f0f;
    int16_t priority = -42;
    std::vector<uint32_t> callLog;

    LoggingSkinSource() { callLog.reserve(32); }

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cGZPersistResourceKey GetKey() override { callLog.push_back(3); return key; }
    bool SetKey(const cGZPersistResourceKey &) override { return false; }
    uint32_t GetType() override { return key.type; }
    uint32_t GetGroup() override { return key.group; }
    uint32_t GetInstance() override { return key.instance; }
    bool SetType(uint32_t) override { return false; }
    bool SetGroup(uint32_t) override { return false; }
    bool SetInstance(uint32_t) override { return false; }
    uint32_t GetRefCount() override { return 1; }
    uint32_t GetSkinType() override { callLog.push_back(12); return skinType; }
    const char *GetName() override { callLog.push_back(13); return name.c_str(); }
    uint32_t GetVersion() override { callLog.push_back(14); return version; }
    uint16_t GetProduct() override { callLog.push_back(15); return product; }
    const cGZPersistResourceKey *GetCreator() override { callLog.push_back(16); return &creator; }
    const cGZPersistResourceKey *GetFamily() override { callLog.push_back(17); return &family; }
    bool IsCustomContent() override { return product == 0; }
    uint32_t GetAge() override { callLog.push_back(19); return age; }
    uint32_t GetGender() override { callLog.push_back(20); return gender; }
    uint32_t GetSpecies() override { callLog.push_back(21); return species; }
    uint32_t GetParts() override { callLog.push_back(22); return parts; }
    uint32_t GetPetCoats() override { callLog.push_back(23); return petCoats; }
    float GetGenetic() override { callLog.push_back(24); return genetic; }
    uint32_t GetFlags() override { callLog.push_back(25); return flags; }
    int16_t GetPriority() override { callLog.push_back(26); return priority; }
    void SetProduct(uint16_t) override {}
    void WriteToPropertySet(cIGZPropertySetString *, void *) override {}
    void ReadFromPropertySet(cIGZPropertySetString *, void *, cIGZPersistDBSegment *) override {}
};

// ---- Trap counter for adapter tests ----

uint32_t gTrapHits = 0;

} // namespace

// ---- 0x4f8e50: GetZeroResourceKey ----

DIFF_TEST(cas_skin_base_GetZeroResourceKey, 0x4f8e50)
{
    using ZeroFn = const cGZPersistResourceKey *(__cdecl *)();
    auto origFn = OrigFn<ZeroFn>(0x4f8e50);

    const cGZPersistResourceKey *o1 = origFn();
    const cGZPersistResourceKey *n1 = nTSCASCore::GetZeroResourceKey();
    const cGZPersistResourceKey *o2 = origFn();
    const cGZPersistResourceKey *n2 = nTSCASCore::GetZeroResourceKey();

    if (!o1 || !n1) {
        ctx.Fail("GetZeroResourceKey returned null");
        return;
    }
    if (o1 != o2 || n1 != n2 || o1 != n1) {
        ctx.Fail("GetZeroResourceKey address mismatch or unstable across calls");
    }
    const cGZPersistResourceKey zero{};
    if (!SameKey(*o1, zero) || !SameKey(*n1, zero)) {
        ctx.Fail("GetZeroResourceKey bytes not all zero");
    }
}

// ---- 0xb72230 & 0xb72ad0 & 0xb730d0: Ctor, Dtor, DeletingDestructor ----

DIFF_TEST(cas_skin_base_CtorDtor, 0xb72230)
{
    std::mt19937 rng(0x261218u);
    alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
    alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];

    for (int iter = 0; iter < 4; ++iter) {
        for (size_t i = 0; i < sizeof(cTSSkinBase); ++i) {
            const uint8_t b = static_cast<uint8_t>(rng());
            origBuf[i] = b;
            oursBuf[i] = b;
        }
        void *oRet = BuildOriginal(origBuf);
        void *nRet = BuildOurs(oursBuf);
        if (oRet != origBuf || nRet != oursBuf) ctx.Fail("ctor return value mismatch");
        CompareSkinBase(ctx, "ctor", origBuf, oursBuf);

        // Exercise dtor 0xb72ad0 on SSO, short heap, and >0x1000 big-allocation strings.
        static const std::string kLong64(64, 'A');
        static const std::string kBig5000(5000, 'B');
        const char *nameToSet = iter == 0 ? nullptr : (iter == 1 ? "short" : (iter == 2 ? kLong64.c_str() : kBig5000.c_str()));
        if (nameToSet) {
            using SetNameFn = void(__thiscall *)(void *, const char *);
            OrigFn<SetNameFn>(0xb81ab0)(origBuf, nameToSet);
            reinterpret_cast<cTSSkinBase *>(oursBuf)->SetName(nameToSet);
        }

        size_t origSizes[8]{}, oursSizes[8]{};
        size_t origFreeCount = 0, oursFreeCount = 0;
        {
            FreeRecorder rec;
            DestroyOriginal(origBuf);
            rec.Stop();
            origFreeCount = rec.SortedSizes(origSizes, 8);
        }
        {
            FreeRecorder rec;
            DestroyOurs(oursBuf);
            rec.Stop();
            oursFreeCount = rec.SortedSizes(oursSizes, 8);
        }
        if (origFreeCount != oursFreeCount) {
            ctx.Fail("dtor iter %d free count orig=%zu ours=%zu", iter, origFreeCount, oursFreeCount);
        } else {
            for (size_t i = 0; i < origFreeCount; ++i) {
                if (origSizes[i] != oursSizes[i]) {
                    ctx.Fail("dtor iter %d free size[%zu] orig=%zu ours=%zu", iter, i, origSizes[i], oursSizes[i]);
                }
            }
        }
    }
}

DIFF_TEST(cas_skin_base_DeletingDestructor, 0xb730d0)
{
    // Both flags=0 (no free) and flags=1 (frees sizeof(cTSSkinBase) == 0x78) through slot 30 of vtable.
    for (uint32_t flags : {0u, 1u}) {
        void *origObj = ::operator new(sizeof(cTSSkinBase));
        void *oursObj = ::operator new(sizeof(cTSSkinBase));
        BuildOriginal(origObj);
        BuildOurs(oursObj);

        const std::string heapName(40, 'Z');
        OrigFn<void(__thiscall *)(void *, const char *)>(0xb81ab0)(origObj, heapName.c_str());
        static_cast<cTSSkinBase *>(oursObj)->SetName(heapName.c_str());

        size_t origSizes[8]{}, oursSizes[8]{};
        size_t origCount = 0, oursCount = 0;
        void *origRet = nullptr;
        void *oursRet = nullptr;
        {
            FreeRecorder rec;
            origRet = CallFaceSlot<void *>(origObj, 0, 30, flags);
            rec.Stop();
            origCount = rec.SortedSizes(origSizes, 8);
        }
        {
            FreeRecorder rec;
            oursRet = CallFaceSlot<void *>(oursObj, 0, 30, flags);
            rec.Stop();
            oursCount = rec.SortedSizes(oursSizes, 8);
        }
        if (origRet != origObj || oursRet != oursObj) ctx.Fail("deleting dtor flags=%u return mismatch", flags);
        if (origCount != oursCount) {
            ctx.Fail("deleting dtor flags=%u free count orig=%zu ours=%zu", flags, origCount, oursCount);
        } else {
            for (size_t i = 0; i < origCount; ++i) {
                if (origSizes[i] != oursSizes[i]) {
                    ctx.Fail("deleting dtor flags=%u size[%zu] orig=%zu ours=%zu", flags, i, origSizes[i], oursSizes[i]);
                }
            }
        }
        if (flags == 0) {
            ::operator delete(origObj, sizeof(cTSSkinBase));
            ::operator delete(oursObj, sizeof(cTSSkinBase));
        }
    }
}

// ---- All 3 faces & vtable slots (0..31 on +0, 0..3 on +4, 0..4 on +8) ----
// Covers: 0xb7bbe0, 0xb7bc54, 0xb7bc5c, 0xb814e0, 0xb814f7, 0xb814ff, 0xb81960, 0xb7afe0,
//         0xb7ac70, 0xb748f0, 0xb7a150, 0xb821b0, 0x451040, 0xb81c10, 0xb7b76c, 0xb7a700.

DIFF_TEST(cas_skin_base_AllVTableSlots, 0xb814e0)
{
    alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
    alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];
    BuildOriginal(origBuf);
    BuildOurs(oursBuf);

    // 1. QueryInterface on all 3 faces (+0, +4 0xb7bc54, +8 0xb7bc5c).
    const uint32_t kIids[] = {0u,
                              cTSSkinBase::kUnknownIid,
                              cTSSkinBase::kPersistResourceIid,
                              cITSSkinEntryBase::kInterfaceId,
                              cITSBinableResource::kInterfaceId,
                              cTSSkinBase::kSelfDescribingIid,
                              0x8c1571d7u,
                              0xb1096a8du,
                              0x51f85086u,
                              0xffffffffu};
    for (unsigned f = 0; f < 3; ++f) {
        for (uint32_t iid : kIids) {
            void *oOut = reinterpret_cast<void *>(0x11111111u);
            void *nOut = reinterpret_cast<void *>(0x11111111u);
            const bool oOk = CallFaceSlot<bool>(origBuf, kFaceOffsets[f], 0, iid, &oOut);
            const bool nOk = CallFaceSlot<bool>(oursBuf, kFaceOffsets[f], 0, iid, &nOut);
            if (oOk != nOk) ctx.Fail("QI face +%u iid=0x%x ok %d != %d", kFaceOffsets[f], iid, oOk, nOk);
            if (oOk) {
                const ptrdiff_t oOff = static_cast<uint8_t *>(oOut) - origBuf;
                const ptrdiff_t nOff = static_cast<uint8_t *>(nOut) - oursBuf;
                if (oOff != nOff) ctx.Fail("QI face +%u iid=0x%x off %td != %td", kFaceOffsets[f], iid, oOff, nOff);
            } else if (oOut != nOut) {
                ctx.Fail("QI face +%u iid=0x%x modified out on fail", kFaceOffsets[f], iid);
            }
        }
    }

    // 2. AddRef (slot 1) & Release (slot 2) on all 3 faces (non-deleting transitions: 0->1->2->3->2->1).
    for (unsigned f = 0; f < 3; ++f) {
        const uint32_t oAdd = CallFaceSlot<uint32_t>(origBuf, kFaceOffsets[f], 1);
        const uint32_t nAdd = CallFaceSlot<uint32_t>(oursBuf, kFaceOffsets[f], 1);
        if (oAdd != nAdd) ctx.Fail("AddRef face +%u %u != %u", kFaceOffsets[f], oAdd, nAdd);
    }
    for (unsigned f = 0; f < 2; ++f) {
        const uint32_t oRel = CallFaceSlot<uint32_t>(origBuf, kFaceOffsets[f], 2);
        const uint32_t nRel = CallFaceSlot<uint32_t>(oursBuf, kFaceOffsets[f], 2);
        if (oRel != nRel) ctx.Fail("Release face +%u %u != %u", kFaceOffsets[f], oRel, nRel);
    }

    // 3. cIGZPersistResource slots 3..11 (including SetGroup 0xb81960).
    const cGZPersistResourceKey k1 = MakeKey(0x10203040, 0x50607080, 0x90a0b0c0, 0xd0e0f001);
    const bool oSk = CallFaceSlot<bool>(origBuf, 0, 4, &k1);
    const bool nSk = CallFaceSlot<bool>(oursBuf, 0, 4, &k1);
    if (oSk != nSk) ctx.Fail("SetKey ok mismatch");

    cGZPersistResourceKey oGk{}, nGk{};
    auto *oGkRet = CallFaceSlot<cGZPersistResourceKey *>(origBuf, 0, 3, &oGk);
    auto *nGkRet = CallFaceSlot<cGZPersistResourceKey *>(oursBuf, 0, 3, &nGk);
    if (oGkRet != &oGk || nGkRet != &nGk || !SameKey(oGk, nGk)) ctx.Fail("GetKey mismatch");

    if (CallFaceSlot<uint32_t>(origBuf, 0, 5) != CallFaceSlot<uint32_t>(oursBuf, 0, 5)) ctx.Fail("GetType mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 6) != CallFaceSlot<uint32_t>(oursBuf, 0, 6)) ctx.Fail("GetGroup mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 7) != CallFaceSlot<uint32_t>(oursBuf, 0, 7)) ctx.Fail("GetInstance mismatch");
    if (CallFaceSlot<bool>(origBuf, 0, 8, 0xaaaa1111u) != CallFaceSlot<bool>(oursBuf, 0, 8, 0xaaaa1111u))
        ctx.Fail("SetType ok mismatch");
    if (CallFaceSlot<bool>(origBuf, 0, 9, 0xbbbb2222u) != CallFaceSlot<bool>(oursBuf, 0, 9, 0xbbbb2222u))
        ctx.Fail("SetGroup ok mismatch");
    if (CallFaceSlot<bool>(origBuf, 0, 10, 0xcccc3333u) != CallFaceSlot<bool>(oursBuf, 0, 10, 0xcccc3333u))
        ctx.Fail("SetInstance ok mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 11) != CallFaceSlot<uint32_t>(oursBuf, 0, 11))
        ctx.Fail("GetRefCount mismatch");

    // 4. Slots 12..26 + face +4 slot 3 (0xb7b76c) across edge values.
    auto *o = reinterpret_cast<cTSSkinBase *>(origBuf);
    auto *n = reinterpret_cast<cTSSkinBase *>(oursBuf);
    o->mSkinType = n->mSkinType = 0x12345678u;
    o->mVersion = n->mVersion = 0x8007u;
    o->mPriority = n->mPriority = -12345;
    o->mProduct = n->mProduct = 0xbeefu;
    o->mAge = n->mAge = 0xf5u;
    o->mGender = n->mGender = 0x9au;
    o->mSpecies = n->mSpecies = 0;
    o->mParts = n->mParts = 0xabcdef01u;
    o->mPetCoats = n->mPetCoats = 0x76543210u;
    o->mFlags = n->mFlags = 0x89abcdefu;
    o->mGenetic = n->mGenetic = -0.375f;
    o->mCreator = n->mCreator = MakeKey(1, 2, 3, 4);
    o->mFamily = n->mFamily = MakeKey(5, 6, 7, 8);

    if (CallFaceSlot<uint32_t>(origBuf, 0, 12) != CallFaceSlot<uint32_t>(oursBuf, 0, 12)) ctx.Fail("GetSkinType mismatch");
    // GetName (0xb7afe0): SSO then heap string.
    for (const char *nm : {"", "short_sso", "this_name_exceeds_fifteen_bytes_for_heap"}) {
        OrigFn<void(__thiscall *)(void *, const char *)>(0xb81ab0)(origBuf, nm);
        n->SetName(nm);
        const char *oNm = CallFaceSlot<const char *>(origBuf, 0, 13);
        const char *nNm = CallFaceSlot<const char *>(oursBuf, 0, 13);
        if (std::strcmp(oNm, nNm) != 0) ctx.Fail("GetName '%s' mismatch", nm);
    }
    if (CallFaceSlot<uint32_t>(origBuf, 0, 14) != CallFaceSlot<uint32_t>(oursBuf, 0, 14)) ctx.Fail("GetVersion mismatch");
    if (CallFaceSlot<uint16_t>(origBuf, 0, 15) != CallFaceSlot<uint16_t>(oursBuf, 0, 15)) ctx.Fail("GetProduct +0 mismatch");
    if (CallFaceSlot<uint16_t>(origBuf, 4, 3) != CallFaceSlot<uint16_t>(oursBuf, 4, 3)) ctx.Fail("GetProduct +4 mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0, 16),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0, 16)))
        ctx.Fail("GetCreator mismatch");
    if (!SameKey(*CallFaceSlot<const cGZPersistResourceKey *>(origBuf, 0, 17),
                 *CallFaceSlot<const cGZPersistResourceKey *>(oursBuf, 0, 17)))
        ctx.Fail("GetFamily mismatch");

    // IsCustomContent (0xb7ac70): 0 -> true, 1 -> false, 0x0100 -> false, 0xffff -> false.
    for (uint16_t prod : {uint16_t(0), uint16_t(1), uint16_t(0x0100), uint16_t(0xffff)}) {
        o->mProduct = n->mProduct = prod;
        const bool oCc = CallFaceSlot<bool>(origBuf, 0, 18);
        const bool nCc = CallFaceSlot<bool>(oursBuf, 0, 18);
        if (oCc != nCc) ctx.Fail("IsCustomContent prod=0x%x %d != %d", prod, oCc, nCc);
    }

    // GetAge (0xb748f0) and GetGender (0xb7a150): verify full 32-bit zero-extension.
    if (CallFaceSlot<uint32_t>(origBuf, 0, 19) != CallFaceSlot<uint32_t>(oursBuf, 0, 19)) ctx.Fail("GetAge mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 20) != CallFaceSlot<uint32_t>(oursBuf, 0, 20)) ctx.Fail("GetGender mismatch");

    // GetSpecies (0xb821b0): 0 -> 1, 1 -> 1, 2 -> 2, 0xff -> 0xff.
    for (uint8_t sp : {uint8_t(0), uint8_t(1), uint8_t(2), uint8_t(0xff)}) {
        o->mSpecies = n->mSpecies = sp;
        const uint32_t oSp = CallFaceSlot<uint32_t>(origBuf, 0, 21);
        const uint32_t nSp = CallFaceSlot<uint32_t>(oursBuf, 0, 21);
        if (oSp != nSp) ctx.Fail("GetSpecies sp=%u %u != %u", sp, oSp, nSp);
    }

    if (CallFaceSlot<uint32_t>(origBuf, 0, 22) != CallFaceSlot<uint32_t>(oursBuf, 0, 22)) ctx.Fail("GetParts mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 23) != CallFaceSlot<uint32_t>(oursBuf, 0, 23)) ctx.Fail("GetPetCoats mismatch");
    if (FloatBits(CallFaceSlot<float>(origBuf, 0, 24)) != FloatBits(CallFaceSlot<float>(oursBuf, 0, 24)))
        ctx.Fail("GetGenetic mismatch");
    if (CallFaceSlot<uint32_t>(origBuf, 0, 25) != CallFaceSlot<uint32_t>(oursBuf, 0, 25)) ctx.Fail("GetFlags mismatch");
    if (CallFaceSlot<int16_t>(origBuf, 0, 26) != CallFaceSlot<int16_t>(oursBuf, 0, 26)) ctx.Fail("GetPriority mismatch");

    // 5. SetProduct (0xb81c10): zero creator stores product; any non-zero byte in creator forces 0.
    o->mCreator = n->mCreator = cGZPersistResourceKey{};
    for (uint32_t rawProd : {0u, 1u, 0x1234u, 0xffffu, 0xdead5678u}) {
        CallFaceSlot<void>(origBuf, 0, 27, rawProd);
        CallFaceSlot<void>(oursBuf, 0, 27, rawProd);
        if (o->mProduct != n->mProduct) ctx.Fail("SetProduct(zero creator, 0x%x) %u != %u", rawProd, o->mProduct, n->mProduct);
    }
    for (int byteIdx = 0; byteIdx < 16; ++byteIdx) {
        cGZPersistResourceKey c{};
        reinterpret_cast<uint8_t *>(&c)[byteIdx] = 0x80;
        o->mCreator = n->mCreator = c;
        o->mProduct = n->mProduct = 0x7777;
        CallFaceSlot<void>(origBuf, 0, 27, uint32_t(0x9999));
        CallFaceSlot<void>(oursBuf, 0, 27, uint32_t(0x9999));
        if (o->mProduct != n->mProduct) ctx.Fail("SetProduct(nonzero creator byte %d) %u != %u", byteIdx, o->mProduct, n->mProduct);
    }

    // 6. cIGZSelfDescribing face +8: Describe (0xb7a700) & DescribeMore (0x18a7a0).
    for (const char *nm : {"", "short", "a_much_longer_skin_name_on_the_heap_12345"}) {
        OrigFn<void(__thiscall *)(void *, const char *)>(0xb81ab0)(origBuf, nm);
        n->SetName(nm);
        cRZString oDst, nDst;
        oDst.FromChar("prefix:");
        nDst.FromChar("prefix:");
        long long oBlocks = 0, nBlocks = 0;
        bool oOk = false, nOk = false;
        {
            AllocationCounter ac;
            oOk = CallFaceSlot<bool>(origBuf, 8, 3, static_cast<void *>(&oDst));
            ac.Stop();
            oBlocks = ac.Blocks();
        }
        {
            AllocationCounter ac;
            nOk = CallFaceSlot<bool>(oursBuf, 8, 3, static_cast<void *>(&nDst));
            ac.Stop();
            nBlocks = ac.Blocks();
        }
        if (oOk != nOk || std::strcmp(oDst.ToChar(), nDst.ToChar()) != 0 || oBlocks != nBlocks) {
            ctx.Fail("Describe '%s' mismatch: ok=%d/%d dst='%s'/'%s' blocks=%lld/%lld", nm, oOk, nOk, oDst.ToChar(),
                     nDst.ToChar(), oBlocks, nBlocks);
        }
        const bool oMore = CallFaceSlot<bool>(origBuf, 8, 4, static_cast<void *>(&oDst));
        const bool nMore = CallFaceSlot<bool>(oursBuf, 8, 4, static_cast<void *>(&nDst));
        if (oMore != nMore) ctx.Fail("DescribeMore mismatch");
    }

    CompareSkinBase(ctx, "end-slots", origBuf, oursBuf);
    DestroyOriginal(origBuf);
    DestroyOurs(oursBuf);

    // 7. Release deleting path (refcount 1 -> delete, refcount 0 -> delete) across all 3 faces (0xb814e0, 0xb814f7, 0xb814ff).
    for (unsigned f = 0; f < 3; ++f) {
        for (uint32_t startRef : {0u, 1u}) {
            void *origObj = ::operator new(sizeof(cTSSkinBase));
            void *oursObj = ::operator new(sizeof(cTSSkinBase));
            BuildOriginal(origObj);
            BuildOurs(oursObj);
            reinterpret_cast<cTSSkinBase *>(origObj)->mRefCount = startRef;
            reinterpret_cast<cTSSkinBase *>(oursObj)->mRefCount = startRef;

            size_t oSizes[4]{}, nSizes[4]{};
            size_t oCnt = 0, nCnt = 0;
            uint32_t oRet = 99, nRet = 99;
            {
                FreeRecorder rec;
                oRet = CallFaceSlot<uint32_t>(origObj, kFaceOffsets[f], 2);
                rec.Stop();
                oCnt = rec.SortedSizes(oSizes, 4);
            }
            {
                FreeRecorder rec;
                nRet = CallFaceSlot<uint32_t>(oursObj, kFaceOffsets[f], 2);
                rec.Stop();
                nCnt = rec.SortedSizes(nSizes, 4);
            }
            if (oRet != nRet || oCnt != nCnt || (oCnt > 0 && oSizes[0] != nSizes[0])) {
                ctx.Fail("Release delete face +%u startRef=%u mismatch", kFaceOffsets[f], startRef);
            }
        }
    }
}

// ---- Non-virtual setters: 0xb656f0, 0xb81770, 0xb817d0, 0xb81940, 0xb81950, 0xb81ab0, 0xb81c00 ----

DIFF_TEST(cas_skin_base_Setters, 0xb817d0)
{
    alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
    alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];
    BuildOriginal(origBuf);
    BuildOurs(oursBuf);
    auto *o = reinterpret_cast<cTSSkinBase *>(origBuf);
    auto *n = reinterpret_cast<cTSSkinBase *>(oursBuf);

    // SetFamily (0xb656f0): test both the typed member and the hooked adapter entry point.
    const cGZPersistResourceKey fam = MakeKey(0x12345678, 0x9abcdef0, 0x0fedcba9, 0x87654321);
    OrigFn<void(__thiscall *)(void *, const cGZPersistResourceKey *)>(0xb656f0)(origBuf, &fam);
    n->SetFamily(fam);
    CompareSkinBase(ctx, "SetFamily-member", origBuf, oursBuf);

    const cGZPersistResourceKey fam2 = MakeKey(0x11112222, 0x33334444, 0x55556666, 0x77778888);
    OrigFn<void(__thiscall *)(void *, const cGZPersistResourceKey *)>(0xb656f0)(origBuf, &fam2);
    cTSSkinBaseAdapters::SetFamily(oursBuf, nullptr, &fam2);
    CompareSkinBase(ctx, "SetFamily-adapter", origBuf, oursBuf);

    // SetAge (0xb81770): bit 7 masked off, junk upper bytes ignored.
    for (uint32_t age : {0u, 1u, 0x3fu, 0x7fu, 0x80u, 0xffu, 0xdeadbe85u}) {
        OrigFn<void(__thiscall *)(void *, uint32_t)>(0xb81770)(origBuf, age);
        n->SetAge(age);
        CompareSkinBase(ctx, "SetAge", origBuf, oursBuf);
    }

    // SetCreator (0xb817d0): zero preserves mProduct; non-zero clears mProduct.
    o->mProduct = n->mProduct = 0x4321;
    const cGZPersistResourceKey zero{};
    OrigFn<void(__thiscall *)(void *, const cGZPersistResourceKey *)>(0xb817d0)(origBuf, &zero);
    n->SetCreator(zero);
    CompareSkinBase(ctx, "SetCreator-zero", origBuf, oursBuf);

    for (int wordIdx = 0; wordIdx < 4; ++wordIdx) {
        cGZPersistResourceKey c{};
        reinterpret_cast<uint32_t *>(&c)[wordIdx] = 1u << (wordIdx * 7);
        o->mProduct = n->mProduct = 0x5555;
        OrigFn<void(__thiscall *)(void *, const cGZPersistResourceKey *)>(0xb817d0)(origBuf, &c);
        n->SetCreator(c);
        CompareSkinBase(ctx, "SetCreator-nonzero", origBuf, oursBuf);
    }

    // SetGender (0xb81940)
    for (uint32_t g : {0u, 1u, 2u, 0xffu, 0x123456abu}) {
        OrigFn<void(__thiscall *)(void *, uint32_t)>(0xb81940)(origBuf, g);
        n->SetGender(g);
        CompareSkinBase(ctx, "SetGender", origBuf, oursBuf);
    }

    // SetGenetic (0xb81950)
    for (float gen : {0.0f, -0.0f, 1.0f, -2.5f, 1e12f}) {
        OrigFn<void(__thiscall *)(void *, float)>(0xb81950)(origBuf, gen);
        n->SetGenetic(gen);
        CompareSkinBase(ctx, "SetGenetic", origBuf, oursBuf);
    }

    // SetName (0xb81ab0): nullptr on SSO, non-null SSO, 15-char SSO, 16-char heap, 64-char heap, nullptr on heap.
    const std::string len15(15, 'X');
    const std::string len16(16, 'Y');
    const std::string len64(64, 'Z');
    const char *names[] = {nullptr, "", "abc", len15.c_str(), len16.c_str(), len64.c_str(), nullptr, "back_to_sso"};
    for (const char *nm : names) {
        OrigFn<void(__thiscall *)(void *, const char *)>(0xb81ab0)(origBuf, nm);
        n->SetName(nm);
        CompareSkinBase(ctx, "SetName", origBuf, oursBuf);
    }

    // SetPriority (0xb81c00): positive, negative, boundary, junk upper 16 bits.
    for (uint32_t raw : {0u, 1u, 0x7fffu, 0x8000u, 0xffffu, 0x1234abcdu}) {
        OrigFn<void(__thiscall *)(void *, uint32_t)>(0xb81c00)(origBuf, raw);
        n->SetPriority(static_cast<int16_t>(raw));
        CompareSkinBase(ctx, "SetPriority", origBuf, oursBuf);
    }

    DestroyOriginal(origBuf);
    DestroyOurs(oursBuf);
}

// ---- 0xb78940: WriteToPropertySet ----

DIFF_TEST(cas_skin_base_WriteToPropertySet, 0xb78940)
{
    svcfx::AllocatorScope allocScope;

    struct Case {
        uint32_t skinType;
        uint16_t version;
        uint16_t product;
        uint8_t age;
        uint8_t gender;
        uint8_t species;
        uint32_t parts;
        uint32_t petCoats;
        uint32_t flags;
        float genetic;
        int16_t priority;
        const char *name;
        cGZPersistResourceKey creator;
        cGZPersistResourceKey family;
    };
    const Case cases[] = {
        {0, 1, 0xffff, 0x0c, 1, 0, 0x10, 0, 0x20, 0.0f, -15, "", MakeKey(0, 0, 0, 0), MakeKey(0, 0, 0, 0)},
        {3, 99, 0x0002, 0x7f, 2, 4, 0xdeadbeef, 0x55aa, 0x80000001, -0.75f, 32767, "long_skin_name_over_15_chars",
         MakeKey(0x11223344, 0x55667788, 0x99aabbcc, 0xddeeff00),
         MakeKey(0x01020304, 0x05060708, 0x090a0b0c, 0x0d0e0f10)},
        {0, 6, 0x0000, 0x40, 0, 1, 0, 1, 0, 2.5f, -32768, "sso", MakeKey(0, 0, 0, 1), MakeKey(1, 0, 0, 0)},
    };

    for (size_t ci = 0; ci < std::size(cases); ++ci) {
        const Case &c = cases[ci];
        alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
        alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];
        BuildOriginal(origBuf);
        BuildOurs(oursBuf);

        auto setup = [&](void *buf) {
            auto *s = reinterpret_cast<cTSSkinBase *>(buf);
            s->mSkinType = c.skinType;
            s->mVersion = c.version;
            s->mProduct = c.product;
            s->mAge = c.age;
            s->mGender = c.gender;
            s->mSpecies = c.species;
            s->mParts = c.parts;
            s->mPetCoats = c.petCoats;
            s->mFlags = c.flags;
            s->mGenetic = c.genetic;
            s->mPriority = c.priority;
            s->mCreator = c.creator;
            s->mFamily = c.family;
        };
        setup(origBuf);
        setup(oursBuf);
        OrigFn<void(__thiscall *)(void *, const char *)>(0xb81ab0)(origBuf, c.name);
        reinterpret_cast<cTSSkinBase *>(oursBuf)->SetName(c.name);

        FakePersistSystem oPersist = FakePersistSystem::Make();
        FakePersistSystem nPersist = FakePersistSystem::Make();
        FakePropertySet oProps, nProps;

        long long oBlocks = 0, nBlocks = 0;
        {
            PersistSystemScope ps(&oPersist);
            AllocationCounter ac;
            CallFaceSlot<void>(origBuf, 0, 28, static_cast<cIGZPropertySetString *>(&oProps), static_cast<void *>(nullptr));
            ac.Stop();
            oBlocks = ac.Blocks();
        }
        {
            PersistSystemScope ps(&nPersist);
            AllocationCounter ac;
            CallFaceSlot<void>(oursBuf, 0, 28, static_cast<cIGZPropertySetString *>(&nProps), static_cast<void *>(nullptr));
            ac.Stop();
            nBlocks = ac.Blocks();
        }

        if (oPersist.getMgrCalls != nPersist.getMgrCalls || oPersist.getMgrCalls != 1) {
            ctx.Fail("Write case %zu: persist GetResourceManager calls orig=%u ours=%u", ci, oPersist.getMgrCalls,
                     nPersist.getMgrCalls);
        }
        if (oBlocks != nBlocks) {
            ctx.Fail("Write case %zu: alloc delta orig=%lld ours=%lld", ci, oBlocks, nBlocks);
        }
        if (oProps.events != nProps.events) {
            ctx.Fail("Write case %zu: property events differ (orig=%zu ours=%zu)", ci, oProps.events.size(),
                     nProps.events.size());
        }
        CompareSkinBase(ctx, "WriteToPropertySet", origBuf, oursBuf);
        DestroyOriginal(origBuf);
        DestroyOurs(oursBuf);
    }
}

// ---- 0xb7fec0: ReadFromPropertySet ----

DIFF_TEST(cas_skin_base_ReadFromPropertySet, 0xb7fec0)
{
    svcfx::AllocatorScope allocScope;

    auto runCase = [&](const char *label, const FakePropertySet &templateProps, const cGZPersistResourceKey &initCreator) {
        alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
        alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];
        BuildOriginal(origBuf);
        BuildOurs(oursBuf);
        reinterpret_cast<cTSSkinBase *>(origBuf)->mCreator = initCreator;
        reinterpret_cast<cTSSkinBase *>(oursBuf)->mCreator = initCreator;
        reinterpret_cast<cTSSkinBase *>(origBuf)->mProduct = 0x1111;
        reinterpret_cast<cTSSkinBase *>(oursBuf)->mProduct = 0x1111;
        reinterpret_cast<cTSSkinBase *>(origBuf)->mParts = 0x2222;
        reinterpret_cast<cTSSkinBase *>(oursBuf)->mParts = 0x2222;

        FakePropertySet oProps = templateProps;
        FakePropertySet nProps = templateProps;
        oProps.events.clear();
        nProps.events.clear();

        long long oBlocks = 0, nBlocks = 0;
        {
            AllocationCounter ac;
            CallFaceSlot<void>(origBuf, 0, 29, static_cast<cIGZPropertySetString *>(&oProps),
                               static_cast<void *>(nullptr), static_cast<cIGZPersistDBSegment *>(nullptr));
            ac.Stop();
            oBlocks = ac.Blocks();
        }
        {
            AllocationCounter ac;
            CallFaceSlot<void>(oursBuf, 0, 29, static_cast<cIGZPropertySetString *>(&nProps),
                               static_cast<void *>(nullptr), static_cast<cIGZPersistDBSegment *>(nullptr));
            ac.Stop();
            nBlocks = ac.Blocks();
        }
        if (oBlocks != nBlocks) ctx.Fail("Read %s: alloc delta orig=%lld ours=%lld", label, oBlocks, nBlocks);
        if (oProps.events != nProps.events) ctx.Fail("Read %s: query events differ", label);
        CompareSkinBase(ctx, label, origBuf, oursBuf);
        DestroyOriginal(origBuf);
        DestroyOurs(oursBuf);
    };

    // 1. All properties missing -> defaults version to 1.
    runCase("empty", FakePropertySet{}, cGZPersistResourceKey{});

    // 2. Version 1 with (age & 0x0c) == 0x0c -> sets bit 0x40, clears bit 0x80; "outfit" fallback when "parts" absent.
    {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("product", 7);
        p.PutUint("age", 0x8f); // &0x3f = 0x0f, (0x0f & 0x0c) == 0x0c -> 0x4f
        p.PutUint("gender", 2);
        p.PutUint("species", 3);
        p.PutUint("outfit", 0x4444);
        p.PutUint("petcoats", 0x5555);
        p.PutUint("flags", 0x6666);
        p.PutFloat("genetic", 0.5f);
        p.PutSint("priority", -77);
        p.PutString("name", "ver1_skin_name_heap_allocated");
        p.PutString("creator", "00000000-0000-0000-0000-000000000000");
        p.PutString("family", "11223344-5566-7788-99aa-bbccddeeff00");
        runCase("ver1-age-0c-outfit", p, cGZPersistResourceKey{});
    }

    // 3. Version 1 with (age & 0x0c) != 0x0c -> clears bits 0x40 and 0x80.
    for (uint32_t age : {0x44u, 0x48u, 0xc0u, 0x73u}) {
        FakePropertySet p;
        p.PutUint("version", 1);
        p.PutUint("age", age);
        runCase("ver1-age-not0c", p, cGZPersistResourceKey{});
    }

    // 4. Version 6 with bit 0x40 set and (age & 0x0c) != 0x0c -> preserves bit 0x40, clears 0x80; "parts" skips "outfit";
    //    non-zero creator clears product.
    {
        FakePropertySet p;
        p.PutUint("version", 6);
        p.PutUint("product", 9);
        p.PutUint("age", 0xc4); // -> 0x44
        p.PutUint("parts", 0x7777);
        p.PutUint("outfit", 0x8888);
        p.PutString("name", "short");
        p.PutString("creator", "abcdef01-2345-6789-abcd-ef0123456789");
        runCase("ver6-parts-nonzero-creator", p, cGZPersistResourceKey{});
    }

    // 5. Initial non-zero creator + "product" present -> SetProduct forces product to 0.
    {
        FakePropertySet p;
        p.PutUint("version", 2);
        p.PutUint("product", 42);
        runCase("init-nonzero-creator", p, MakeKey(0, 0, 0, 1));
    }
}

// ---- 0xb76460: CopyFrom ----

DIFF_TEST(cas_skin_base_CopyFrom, 0xb76460)
{
    for (int mode = 0; mode < 2; ++mode) {
        LoggingSkinSource oSrc, nSrc;
        if (mode == 1) {
            oSrc.creator = nSrc.creator = MakeKey(0x11, 0, 0, 0);
            oSrc.name = nSrc.name = "short";
            oSrc.priority = nSrc.priority = 123;
        }

        alignas(16) uint8_t origBuf[sizeof(cTSSkinBase)];
        alignas(16) uint8_t oursBuf[sizeof(cTSSkinBase)];
        BuildOriginal(origBuf);
        BuildOurs(oursBuf);

        CallFaceSlot<void>(origBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&oSrc));
        CallFaceSlot<void>(oursBuf, 0, 31, static_cast<cITSSkinEntryBase *>(&nSrc));

        if (oSrc.callLog != nSrc.callLog) {
            ctx.Fail("CopyFrom mode %d: source virtual call order differs", mode);
        }
        CompareSkinBase(ctx, "CopyFrom", origBuf, oursBuf);
        DestroyOriginal(origBuf);
        DestroyOurs(oursBuf);
    }
}

// ---- Adapters test with trap vtables (docs/standalone-shape.md step 7) ----

DIFF_TEST(cas_skin_base_AdaptersTrapVTables, 0xb72ad0)
{
    svcfx::AllocatorScope allocScope;

    // Copy the 3 game vtables so we can trap each kept adapter's own slot on an original-built object.
    void *vt0[32], *vt4[4], *vt8[5];
    auto resetVTables = [&](void *obj) {
        std::memcpy(vt0, shape::GameVTable(kFaceVTables[0]), sizeof(vt0));
        std::memcpy(vt4, shape::GameVTable(kFaceVTables[1]), sizeof(vt4));
        std::memcpy(vt8, shape::GameVTable(kFaceVTables[2]), sizeof(vt8));
        shape::VTableAt(obj, 0) = vt0;
        shape::VTableAt(obj, 4) = vt4;
        shape::VTableAt(obj, 8) = vt8;
    };

    alignas(16) uint8_t buf[sizeof(cTSSkinBase)];
    BuildOriginal(buf);
    auto *self = reinterpret_cast<cTSSkinBase *>(buf);
    gTrapHits = 0;

    // Trap every hooked virtual slot's own entry so any accidental virtual self-dispatch hits gTrapHits.
    resetVTables(buf);
    vt0[2] = shape::TrapFor<shape::Count<gTrapHits>>(0);  // Release
    vt0[9] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // SetGroup
    vt0[13] = shape::TrapFor<shape::Count<gTrapHits>>(0); // GetName
    vt0[18] = shape::TrapFor<shape::Count<gTrapHits>>(0); // IsCustomContent
    vt0[19] = shape::TrapFor<shape::Count<gTrapHits>>(0); // GetAge
    vt0[20] = shape::TrapFor<shape::Count<gTrapHits>>(0); // GetGender
    vt0[21] = shape::TrapFor<shape::Count<gTrapHits>>(0); // GetSpecies
    vt0[27] = shape::TrapFor<shape::Count<gTrapHits>>(1); // SetProduct
    vt0[28] = shape::TrapFor<shape::Count<gTrapHits>>(2); // WriteToPropertySet
    vt0[29] = shape::TrapFor<shape::Count<gTrapHits>>(3); // ReadFromPropertySet
    vt0[31] = shape::TrapFor<shape::Count<gTrapHits>>(1); // CopyFrom
    vt4[3] = shape::TrapFor<shape::Count<gTrapHits>>(0);  // BinableGetProduct
    vt8[3] = shape::TrapFor<shape::Count<gTrapHits>>(1);  // Describe

    self->mRefCount = 2;
    if (cTSSkinBaseAdapters::Release(self, nullptr) != 1) ctx.Fail("Adapter Release");
    if (!cTSSkinBaseAdapters::SetGroup(self, nullptr, 0x42) || self->mKey.group != 0x42) ctx.Fail("Adapter SetGroup");
    if (std::strcmp(cTSSkinBaseAdapters::GetName(self, nullptr), "") != 0) ctx.Fail("Adapter GetName");
    if (cTSSkinBaseAdapters::IsCustomContent(self, nullptr)) ctx.Fail("Adapter IsCustomContent");
    if (cTSSkinBaseAdapters::GetAge(self, nullptr) != 0) ctx.Fail("Adapter GetAge");
    if (cTSSkinBaseAdapters::GetGender(self, nullptr) != 0) ctx.Fail("Adapter GetGender");
    if (cTSSkinBaseAdapters::GetSpecies(self, nullptr) != 1) ctx.Fail("Adapter GetSpecies");
    cTSSkinBaseAdapters::SetProduct(self, nullptr, 5);
    if (self->mProduct != 5) ctx.Fail("Adapter SetProduct");
    if (cTSSkinBaseAdapters::BinableGetProduct(static_cast<cITSBinableResource *>(self), nullptr) != 5)
        ctx.Fail("Adapter BinableGetProduct");

    // Describe calls GetName (slot 13) virtually, so restore vt0[13] while keeping vt8[3] trapped.
    vt0[13] = shape::GameVTable(kFaceVTables[0])[13];
    cRZString descDst;
    if (!cTSSkinBaseAdapters::Describe(static_cast<cIGZSelfDescribing *>(self), nullptr, &descDst))
        ctx.Fail("Adapter Describe");

    // WriteToPropertySet calls slots 12..26 virtually; restore those while keeping slot 28 trapped.
    resetVTables(buf);
    vt0[28] = shape::TrapFor<shape::Count<gTrapHits>>(2);
    FakePersistSystem persist = FakePersistSystem::Make();
    FakePropertySet props;
    {
        PersistSystemScope ps(&persist);
        cTSSkinBaseAdapters::WriteToPropertySet(self, nullptr, &props, nullptr);
    }

    // ReadFromPropertySet calls slots 14 and 27 virtually; keep slot 29 trapped.
    resetVTables(buf);
    vt0[29] = shape::TrapFor<shape::Count<gTrapHits>>(3);
    cTSSkinBaseAdapters::ReadFromPropertySet(self, nullptr, &props, nullptr, nullptr);

    // CopyFrom calls slots 4 and 27 virtually; keep slot 31 trapped.
    resetVTables(buf);
    vt0[31] = shape::TrapFor<shape::Count<gTrapHits>>(1);
    LoggingSkinSource src;
    cTSSkinBaseAdapters::CopyFrom(self, nullptr, &src);

    // Destruct adapter (0xb72ad0) and Construct adapter (0xb72230).
    resetVTables(buf);
    vt0[30] = shape::TrapFor<shape::Count<gTrapHits>>(1);
    cTSSkinBaseAdapters::Destruct(self, nullptr);
    if (cTSSkinBaseAdapters::Construct(self, nullptr) != self) ctx.Fail("Adapter Construct");
    DestroyOurs(buf);

    if (gTrapHits != 0) {
        ctx.Fail("Adapter dispatched virtually into trapped slot (%u hits)", gTrapHits);
    }
}
