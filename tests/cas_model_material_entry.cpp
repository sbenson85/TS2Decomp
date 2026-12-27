// Differential tests for cTSMaterialBase (single-face standalone-shape) and cTSModelMaterialEntry
// (2-face MI standalone-shape subclass), plus cTSModelMaterialEntryFactory::CreateInstanceByType (0xd05df0).
//
// Coverage summary:
//   - REGISTER_VT_PAIRS for all 3 faces (cTSMaterialBase 0xebaa70; cTSModelMaterialEntry 0xebaac4/+0, 0xebab00/+4).
//   - cTSMaterialBase: ctor (0xd04b50), dtor (0xd04db0: SSO, heap, >0x1000 big-alloc), deleting dtor slot 18
//     (0xd050a0: flags 0/1), QI (0xd06f50: IID 1/0x2c696643/0x456b8f1d/miss), folded Release (0x44b090: refcount
//     3/2/1/0), GetKey (0xd069a0), SetKey (0xd07e40), folded SetType (0x4a5dd0), all remaining inherited/folded slots,
//     SetCreator (0xd07e10), SaveToPropertySet (0xd062f0: materialType 0/1/2, SSO/heap name, cached/uncached persist
//     system), LoadFromPropertySet (0xd076c0: all subsets & wrong types), CopyFrom (0xd05b40: recording fake + null
//     name + exact call order).
//   - cTSModelMaterialEntry: ctor (0xd04cd0; narrowing skips unwritten struct padding at +0x81..+0x83), dtor
//     (0xd04eb0: SSO/heap/big-alloc across all 3 strings), deleting dtor +4 slot 18 (0xd05110, thunk 0xd05097),
//     factory CreateInstanceByType (0xd05df0: wrong type, all 4 valid IIDs, unknown IID cleanup), QI (0xd06fd0,
//     +4 thunk 0xd06ff7), AddRef/Release across both faces (+0 0xd07c40, +4 0xd07c48), GetModelName (0xd06b80),
//     GetSubsetName (0xd07ee0), IsDefaultMaterial (0xd05eb0, full 32-bit eax), all folded getters & setters
//     (0xd07e50, 0xd07e80, 0xd07e20, folded 0x239740, folded 0x230ed0), MatchesMaterial (0xd06ac0: null names, null
//     other, case-blind name match, family match/mismatch in every dword, exact call order), SaveToPropertySet
//     (0xd06510, +4 thunk 0xd06922), LoadFromPropertySet (0xd07830, +4 thunk 0xd07c2f, missing defaultMaterial reset),
//     CopyFrom (0xd05bb0: QI miss and QI hit, SSO/heap strings, exact call order).

#include "cas/cTSMaterialBase.h"
#include "cas/cTSModelMaterialEntry.h"
#include "cas/cTSModelMaterialEntryFactory.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "logging_property_set.h"
#include "rz/ServiceGetters.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using difftest::AllocationCounter;
using difftest::FreeRecorder;

const void *MaterialBaseOwnVTable()
{
    static const cTSMaterialBase probe;
    const void *vt = nullptr;
    std::memcpy(&vt, &probe, sizeof(vt));
    return vt;
}

template <size_t FaceOffset> const void *ModelMaterialEntryOwnVTable()
{
    static const cTSModelMaterialEntry probe;
    const void *vt = nullptr;
    std::memcpy(&vt, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(vt));
    return vt;
}

const vtpair::Entry kMaterialEntryVtPairs[] = {
    {"cTSMaterialBase", cTSMaterialBase::kVTable, &MaterialBaseOwnVTable},
    {"cTSModelMaterialEntry", cTSModelMaterialEntry::kPrimaryVTable, &ModelMaterialEntryOwnVTable<0>},
    {"cTSModelMaterialEntry+4", cTSModelMaterialEntry::kBaseVTable, &ModelMaterialEntryOwnVTable<4>},
};
REGISTER_VT_PAIRS(kMaterialEntryVtPairs);

cGZPersistResourceKey MakeKey(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
    return cGZPersistResourceKey{a, b, c, d};
}

bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(cGZPersistResourceKey)) == 0;
}

std::string MakePatternString(size_t len, char base)
{
    std::string s(len, base);
    for (size_t i = 0; i < len; ++i) s[i] = static_cast<char>(base + (i % 23));
    return s;
}

std::vector<size_t> RecordedFrees(FreeRecorder &rec)
{
    rec.Stop();
    std::vector<size_t> out;
    out.reserve(rec.Count());
    for (size_t i = 0; i < rec.Count(); ++i) out.push_back(rec.Size(i));
    return out;
}

// Property set fake supporting all 4 cIGZAny value types used by material entries:
// AnyUint32, AnySint32, AnyBoolean, AnyString.
class MaterialPropertySet : public cIGZPropertySetString {
public:
    struct Value {
        uint32_t type = 0;
        uint32_t word = 0;
        std::string text;
    };

    static constexpr uint32_t kUint32 = 0xeb61e4f7;
    static constexpr uint32_t kSint32 = 0x0c264712;
    static constexpr uint32_t kBoolean = 0xcba908e1;
    static constexpr uint32_t kString = 0x0b8bea18;

    void PutUint32(const std::string &key, uint32_t v) { mValues[key] = {kUint32, v, {}}; }
    void PutSint32(const std::string &key, int32_t v) { mValues[key] = {kSint32, static_cast<uint32_t>(v), {}}; }
    void PutBool(const std::string &key, uint8_t v) { mValues[key] = {kBoolean, v, {}}; }
    void PutString(const std::string &key, const std::string &s) { mValues[key] = {kString, 0, s}; }

    bool SetProperty(const GZServiceString *key, void *value) override
    {
        difftest::NotCounted bookkeeping;
        Value stored;
        const auto *any = static_cast<const cIGZAny *>(value);
        stored.type = any->GetType();
        if (stored.type == kUint32) stored.word = static_cast<const gz::AnyUint32 *>(any)->mValue;
        else if (stored.type == kSint32)
            stored.word = static_cast<uint32_t>(static_cast<const gz::AnySint32 *>(any)->mValue);
        else if (stored.type == kBoolean) stored.word = static_cast<const gz::AnyBoolean *>(any)->mValue;
        else if (stored.type == kString) stored.text = static_cast<const gz::AnyString *>(any)->mString->ToChar();
        else std::abort();
        svcfx::Ev(0x5e70);
        propfx::LogText(key->c_str());
        svcfx::Ev(stored.type);
        svcfx::Ev(stored.word);
        propfx::LogText(stored.text.c_str());
        mValues[key->c_str()] = stored;
        return true;
    }

    bool GetPropertyValue(const GZServiceString *key, void *out) override
    {
        auto *any = static_cast<cIGZAny *>(out);
        svcfx::Ev(0x6e70);
        propfx::LogText(key->c_str());
        svcfx::Ev(any->GetType());
        const auto found = mValues.find(key->c_str());
        if (found == mValues.end() || found->second.type != any->GetType()) return false;
        const Value &v = found->second;
        if (v.type == kUint32) return any->Assign(gz::AnyUint32(v.word));
        if (v.type == kSint32) return any->Assign(gz::AnySint32(static_cast<int32_t>(v.word)));
        if (v.type == kBoolean) return any->Assign(gz::AnyBoolean(static_cast<uint8_t>(v.word)));
        return any->Assign(gz::AnyString(v.text.c_str()));
    }

    bool QueryInterface(uint32_t, void **) override { std::abort(); }
    uint32_t AddRef() override { std::abort(); }
    uint32_t Release() override { std::abort(); }
    bool RemoveProperty(const GZServiceString *) override { std::abort(); }
    void Clear() override { std::abort(); }
    bool GetFirst(GZServiceString *, void **) override { std::abort(); }
    bool GetNext(GZServiceString *, void **) override { std::abort(); }
    void *GetProperty(const GZServiceString *) override { std::abort(); }
    bool HasProperty(const GZServiceString *) override { std::abort(); }
    uint32_t GetCount() override { std::abort(); }
    void CopyFrom(cIGZPropertySetString *) override { std::abort(); }
    const char *KeyToString(uint32_t, cIGZString *) override { std::abort(); }

private:
    std::map<std::string, Value> mValues;
};

// Recording fake for cITSModelMaterialEntryBase + cITSModelMaterialEntry (used by CopyFrom and MatchesMaterial).
class FakeMaterialEntry : public cITSModelMaterialEntry, public cITSModelMaterialEntryBase {
public:
    bool mAnswerEntryIid = true;
    uint32_t mRefCount = 0;
    uint32_t mMaterialType = 1;
    const char *mName = "default_mat";
    cGZPersistResourceKey mCreator{};
    uint32_t mFlags = 0;
    cGZPersistResourceKey mKey{};
    uint32_t mObjectGuid = 0;
    std::string mModelName;
    std::string mSubsetName;
    uint32_t mDefaultMaterial = 0;
    uint32_t mMaterialStateFlags = 0;
    int32_t mObjectStateIndex = -1;
    cGZPersistResourceKey mFamily{};
    std::vector<uint32_t> mLog;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override
    {
        mLog.push_back(0x1000u);
        mLog.push_back(riid);
        if (riid == cITSModelMaterialEntry::kIid && mAnswerEntryIid) {
            *out = static_cast<cITSModelMaterialEntry *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        mLog.push_back(0x1001u);
        return ++mRefCount;
    }
    uint32_t Release() override
    {
        mLog.push_back(0x1002u);
        if (mRefCount > 0) --mRefCount;
        return mRefCount;
    }

    // cIGZPersistResource
    cGZPersistResourceKey GetKey() override
    {
        mLog.push_back(0x2003u);
        return mKey;
    }
    bool SetKey(const cGZPersistResourceKey &key) override
    {
        mLog.push_back(0x2004u);
        mKey = key;
        return true;
    }
    uint32_t GetType() override { return mKey.type; }
    uint32_t GetGroup() override { return mKey.group; }
    uint32_t GetInstance() override { return mKey.instance; }
    bool SetType(uint32_t t) override
    {
        mKey.type = t;
        return true;
    }
    bool SetGroup(uint32_t g) override
    {
        mKey.group = g;
        return true;
    }
    bool SetInstance(uint32_t i) override
    {
        mKey.instance = i;
        return true;
    }
    uint32_t GetRefCount() override { return mRefCount; }

    // cITSModelMaterialEntryBase
    uint32_t GetMaterialType() override
    {
        mLog.push_back(0x200cu);
        return mMaterialType;
    }
    const char *GetName() override
    {
        mLog.push_back(0x200du);
        return mName;
    }
    const cGZPersistResourceKey *GetCreator() override
    {
        mLog.push_back(0x200eu);
        return &mCreator;
    }
    uint32_t GetFlags() override
    {
        mLog.push_back(0x200fu);
        return mFlags;
    }
    void SaveToPropertySet(cIGZPropertySetString *) override { std::abort(); }
    void LoadFromPropertySet(cIGZPropertySetString *) override { std::abort(); }
    void CopyFrom(cITSModelMaterialEntryBase *) override { std::abort(); }

    // cITSModelMaterialEntry
    cITSModelMaterialEntryBase *GetMaterialBase() override
    {
        mLog.push_back(0x3003u);
        return static_cast<cITSModelMaterialEntryBase *>(this);
    }
    uint32_t GetObjectGuid() override
    {
        mLog.push_back(0x3004u);
        return mObjectGuid;
    }
    GZString GetModelName() override
    {
        mLog.push_back(0x3005u);
        return GZString(mModelName.c_str());
    }
    GZString GetSubsetName() override
    {
        mLog.push_back(0x3006u);
        return GZString(mSubsetName.c_str());
    }
    uint32_t IsDefaultMaterial() override
    {
        mLog.push_back(0x3007u);
        return mDefaultMaterial;
    }
    uint32_t GetMaterialStateFlags() override
    {
        mLog.push_back(0x3008u);
        return mMaterialStateFlags;
    }
    int32_t GetObjectStateIndex() override
    {
        mLog.push_back(0x3009u);
        return mObjectStateIndex;
    }
    const cGZPersistResourceKey *GetFamily() override
    {
        mLog.push_back(0x300au);
        return &mFamily;
    }
    bool MatchesMaterial(cITSModelMaterialEntry *) override { std::abort(); }
};

struct BaseSnapshot {
    uint32_t refCount;
    std::string name;
    uint32_t materialType;
    cGZPersistResourceKey creator;
    uint32_t flags;
    cGZPersistResourceKey key;

    bool operator==(const BaseSnapshot &o) const
    {
        return refCount == o.refCount && name == o.name && materialType == o.materialType &&
               SameKey(creator, o.creator) && flags == o.flags && SameKey(key, o.key);
    }
};

BaseSnapshot SnapBase(const cTSMaterialBase &b)
{
    return BaseSnapshot{b.mRefCount, b.mName, b.mMaterialType, b.mCreator, b.mFlags, b.mKey};
}

struct EntrySnapshot {
    BaseSnapshot base;
    uint32_t objectGuid;
    std::string modelName;
    std::string subsetName;
    uint8_t defaultMaterial;
    uint32_t materialStateFlags;
    int32_t objectStateIndex;
    cGZPersistResourceKey family;

    bool operator==(const EntrySnapshot &o) const
    {
        return base == o.base && objectGuid == o.objectGuid && modelName == o.modelName && subsetName == o.subsetName &&
               defaultMaterial == o.defaultMaterial && materialStateFlags == o.materialStateFlags &&
               objectStateIndex == o.objectStateIndex && SameKey(family, o.family);
    }
};

EntrySnapshot SnapEntry(const cTSModelMaterialEntry &e)
{
    uint8_t defByte = 0;
    std::memcpy(&defByte, reinterpret_cast<const uint8_t *>(&e) + 0x80, 1);
    return EntrySnapshot{SnapBase(static_cast<const cTSMaterialBase &>(e)),
                         e.mObjectGuid,
                         e.mModelName,
                         e.mSubsetName,
                         defByte,
                         e.mMaterialStateFlags,
                         e.mObjectStateIndex,
                         e.mFamily};
}

void InstallPersistFake(svcfx::Globals &globals, bool preCached)
{
    using svcfx::F;
    using svcfx::Obj;
    F(0).Set(5, "ddx", 1, [](Obj *, uint32_t *a) -> uint32_t {
        void *persist = &F(2);
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[2])), &persist, sizeof(persist));
        ++F(2).refs;
        return 1;
    });
    F(2).Set(3, "", &F(1)); // GetResourceManager
    globals.Set(0x10c9378, &F(0));
    globals.Set(svcfx::kPersistCell, preCached ? static_cast<void *>(&F(2)) : nullptr);
}

// ---- cTSMaterialBase tests ----

// Ctor (0xd04b50), dtor (0xd04db0), deleting dtor slot 18 (0xd050a0).
DIFF_TEST(MaterialBase_CtorDtor, 0xd04b50)
{
    propfx::ImageHeap heap;
    using CtorFn = cTSMaterialBase *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSMaterialBase *);
    using DelDtorFn = cTSMaterialBase *(__thiscall *)(cTSMaterialBase *, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(0xd04b50);
    auto origDtor = ctx.Original<DtorFn>(0xd04db0);
    auto origDelDtor = ctx.Original<DelDtorFn>(0xd050a0);

    std::mt19937 rng(0x26121901u);

    // 1. Ctor on garbage memory: exact byte match (vtable normalized via vtpair).
    for (int trial = 0; trial < 8; ++trial) {
        alignas(cTSMaterialBase) uint8_t bufO[sizeof(cTSMaterialBase)];
        alignas(cTSMaterialBase) uint8_t bufN[sizeof(cTSMaterialBase)];
        for (size_t i = 0; i < sizeof(bufO); ++i) bufO[i] = bufN[i] = static_cast<uint8_t>(rng());

        cTSMaterialBase *o = origCtor(bufO);
        cTSMaterialBase *n = ::new (bufN) cTSMaterialBase();
        if (o != reinterpret_cast<cTSMaterialBase *>(bufO) || n != reinterpret_cast<cTSMaterialBase *>(bufN)) { ctx.Fail("ctor return pointer mismatch"); return; }
        if (!vtpair::IsTableOf(vtpair::WordAt(bufO, 0), vtpair::Side::Original, cTSMaterialBase::kVTable)) { ctx.Fail("orig vtable mismatch"); return; }
        if (!vtpair::IsTableOf(vtpair::WordAt(bufN, 0), vtpair::Side::Ours, cTSMaterialBase::kVTable)) { ctx.Fail("ours vtable mismatch"); return; }
        const size_t diff = vtpair::FirstDiffBytes(bufO, bufN, sizeof(bufO));
        if (diff != sizeof(bufO)) { ctx.Fail("ctor bytes differ at +%zu", diff); return; }

        origDtor(o);
        n->~cTSMaterialBase();
    }

    // 2. Dtor across SSO (0, 7, 15), heap (16, 64), and >0x1000 big-alloc (4150).
    const size_t lens[] = {0, 7, 15, 16, 64, 4150};
    for (size_t len : lens) {
        const std::string text = MakePatternString(len, 'a');
        alignas(cTSMaterialBase) uint8_t bufO[sizeof(cTSMaterialBase)];
        alignas(cTSMaterialBase) uint8_t bufN[sizeof(cTSMaterialBase)];
        cTSMaterialBase *o = origCtor(bufO);
        cTSMaterialBase *n = ::new (bufN) cTSMaterialBase();
        o->mName = text;
        n->mName = text;

        std::vector<size_t> freesO, freesN;
        {
            FreeRecorder rec;
            origDtor(o);
            freesO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            n->~cTSMaterialBase();
            freesN = RecordedFrees(rec);
        }
        if (freesO != freesN) { ctx.Fail("dtor frees mismatch for len=%zu", len); return; }
        // ~std::string resets size=0, cap=15, buf[0]=0; bytes +1..+3 of the SSO buffer retain stale heap-pointer
        // bytes from two distinct allocations on heap-allocated strings, so compare the semantic post-dtor state.
        if (!vtpair::Same(vtpair::WordAt(bufO, 0), vtpair::WordAt(bufN, 0)) || !o->mName.empty() || !n->mName.empty() ||
            o->mName.capacity() != 15 || n->mName.capacity() != 15 || o->mName.c_str()[0] != '\0' ||
            n->mName.c_str()[0] != '\0') {
            ctx.Fail("post-dtor state mismatch for len=%zu", len);
            return;
        }
    }

    // 3. Deleting dtor (0xd050a0) with flags=0 (no delete) and flags=1 (frees 0x48 bytes).
    for (uint32_t flags : {0u, 1u}) {
        auto *memO = static_cast<cTSMaterialBase *>(::operator new(sizeof(cTSMaterialBase)));
        auto *memN = static_cast<cTSMaterialBase *>(::operator new(sizeof(cTSMaterialBase)));
        origCtor(memO);
        ::new (memN) cTSMaterialBase();
        memO->mName = MakePatternString(32, 'm');
        memN->mName = MakePatternString(32, 'm');

        std::vector<size_t> freesO, freesN;
        cTSMaterialBase *retO = nullptr;
        cTSMaterialBase *retN = nullptr;
        {
            FreeRecorder rec;
            retO = origDelDtor(memO, flags);
            freesO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            if (flags & 1) {
                delete static_cast<cITSModelMaterialEntryBase *>(memN);
                retN = memN;
            } else {
                memN->~cTSMaterialBase();
                retN = memN;
            }
            freesN = RecordedFrees(rec);
        }
        if (retO != memO || retN != memN) { ctx.Fail("deleting dtor return mismatch"); return; }
        if (freesO != freesN) { ctx.Fail("deleting dtor frees mismatch for flags=%u", flags); return; }
        if ((flags & 1) == 0) {
            ::operator delete(memO, sizeof(cTSMaterialBase));
            ::operator delete(memN, sizeof(cTSMaterialBase));
        }
    }
}

// All vtable slots of cTSMaterialBase: QI (0xd06f50), AddRef (0x148fb0), folded Release (0x44b090),
// GetKey (0xd069a0), SetKey (0xd07e40), folded SetType (0x4a5dd0), getters/setters, SetCreator (0xd07e10).
DIFF_TEST(MaterialBase_SlotsAndRefCount, 0xd06f50)
{
    propfx::ImageHeap heap;
    using CtorFn = cTSMaterialBase *(__thiscall *)(void *);
    using SetCreatorFn = void(__thiscall *)(cTSMaterialBase *, const cGZPersistResourceKey *);
    auto origCtor = ctx.Original<CtorFn>(0xd04b50);
    auto origSetCreator = ctx.Original<SetCreatorFn>(0xd07e10);

    std::mt19937 rng(0x26121902u);

    auto *o = static_cast<cTSMaterialBase *>(::operator new(sizeof(cTSMaterialBase)));
    auto *n = new cTSMaterialBase();
    origCtor(o);

    auto *io = static_cast<cITSModelMaterialEntryBase *>(o);
    auto *in = static_cast<cITSModelMaterialEntryBase *>(n);

    // QueryInterface across all valid and invalid IIDs (0xd06f50).
    const uint32_t iids[] = {0u, 1u, 2u, cITSModelMaterialEntryBase::kIid, cTSMaterialBase::kPersistResourceIid,
                             cITSModelMaterialEntry::kIid, 0xdeadbeefu};
    for (uint32_t riid : iids) {
        void *outO = reinterpret_cast<void *>(0x11223344u);
        void *outN = reinterpret_cast<void *>(0x11223344u);
        const bool rO = io->QueryInterface(riid, &outO);
        const bool rN = in->QueryInterface(riid, &outN);
        if (rO != rN) { ctx.Fail("QI return mismatch for riid=0x%08x", riid); return; }
        if (rO) {
            if (outO != io || outN != in) { ctx.Fail("QI out ptr mismatch"); return; }
        } else {
            if (outO != reinterpret_cast<void *>(0x11223344u) || outN != reinterpret_cast<void *>(0x11223344u)) { ctx.Fail("QI modified out on failure"); return; }
        }
        if (io->GetRefCount() != in->GetRefCount()) { ctx.Fail("QI refcount mismatch"); return; }
    }

    // Key get/set slots (0xd069a0, 0xd07e40, folded 0x4a5dd0, 0x4355d0, 0x435250, 0x1694c0, 0x1674b0, 0x1674c0).
    for (int i = 0; i < 10; ++i) {
        const cGZPersistResourceKey k = MakeKey(rng(), rng(), rng(), rng());
        if (io->SetKey(k) != in->SetKey(k)) { ctx.Fail("SetKey return mismatch"); return; }
        if (!SameKey(io->GetKey(), in->GetKey())) { ctx.Fail("GetKey mismatch"); return; }
        if (io->GetType() != in->GetType() || io->GetGroup() != in->GetGroup() ||
            io->GetInstance() != in->GetInstance()) {
            ctx.Fail("GetType/Group/Instance mismatch");
            return;
        }

        const uint32_t t = rng(), g = rng(), inst = rng();
        if (io->SetType(t) != in->SetType(t)) { ctx.Fail("SetType return mismatch"); return; }
        if (io->SetGroup(g) != in->SetGroup(g)) { ctx.Fail("SetGroup return mismatch"); return; }
        if (io->SetInstance(inst) != in->SetInstance(inst)) { ctx.Fail("SetInstance return mismatch"); return; }
        if (!SameKey(io->GetKey(), in->GetKey())) { ctx.Fail("GetKey after individual sets mismatch"); return; }
    }

    // SetCreator (0xd07e10) and slots 12..15.
    const cGZPersistResourceKey creator = MakeKey(0x11223344u, 0x55667788u, 0x99aabbccu, 0xddeeff00u);
    origSetCreator(o, &creator);
    n->SetCreator(creator);
    o->mMaterialType = 7;
    n->SetMaterialType(7);
    o->mFlags = 0xCAFEBABEu;
    n->SetFlags(0xCAFEBABEu);
    o->mName = "long_material_base_name_heap";
    n->SetName("long_material_base_name_heap");

    if (io->GetMaterialType() != in->GetMaterialType()) { ctx.Fail("GetMaterialType mismatch"); return; }
    if (std::strcmp(io->GetName(), in->GetName()) != 0) { ctx.Fail("GetName mismatch"); return; }
    if (!SameKey(*io->GetCreator(), *in->GetCreator())) { ctx.Fail("GetCreator mismatch"); return; }
    if (io->GetFlags() != in->GetFlags()) { ctx.Fail("GetFlags mismatch"); return; }
    if (!(SnapBase(*o) == SnapBase(*n))) { ctx.Fail("BaseSnapshot mismatch"); return; }

    // AddRef / Release down through 3 -> 2 -> 1 -> 0 (deletes via slot 18, 0x44b090).
    while (io->GetRefCount() < 3) {
        if (io->AddRef() != in->AddRef()) { ctx.Fail("AddRef mismatch"); return; }
    }
    while (io->GetRefCount() > 1) {
        std::vector<size_t> fO, fN;
        uint32_t rO = 0, rN = 0;
        {
            FreeRecorder rec;
            rO = io->Release();
            fO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            rN = in->Release();
            fN = RecordedFrees(rec);
        }
        if (rO != rN || fO != fN || !fO.empty()) { ctx.Fail("Release non-final mismatch"); return; }
    }
    std::vector<size_t> delO, delN;
    uint32_t finO = 99, finN = 99;
    {
        FreeRecorder rec;
        finO = io->Release();
        delO = RecordedFrees(rec);
    }
    {
        FreeRecorder rec;
        finN = in->Release();
        delN = RecordedFrees(rec);
    }
    if (finO != 0 || finN != 0 || delO != delN || delO.empty()) { ctx.Fail("final Release delete mismatch"); return; }

    // Also test Release at refcount == 0 (<= 1 branch).
    auto *o0 = static_cast<cTSMaterialBase *>(::operator new(sizeof(cTSMaterialBase)));
    auto *n0 = new cTSMaterialBase();
    origCtor(o0);
    {
        FreeRecorder rec;
        finO = static_cast<cITSModelMaterialEntryBase *>(o0)->Release();
        delO = RecordedFrees(rec);
    }
    {
        FreeRecorder rec;
        finN = static_cast<cITSModelMaterialEntryBase *>(n0)->Release();
        delN = RecordedFrees(rec);
    }
    if (finO != 0 || finN != 0 || delO != delN) { ctx.Fail("refcount 0 Release mismatch"); return; }
}

// cTSMaterialBase::SaveToPropertySet (0xd062f0) and LoadFromPropertySet (0xd076c0).
DIFF_TEST(MaterialBase_PropertySetIO, 0xd062f0)
{
    propfx::ImageHeap heap;
    svcfx::AllocatorScope alloc;
    using CtorFn = cTSMaterialBase *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSMaterialBase *);
    auto origCtor = ctx.Original<CtorFn>(0xd04b50);
    auto origDtor = ctx.Original<DtorFn>(0xd04db0);

    // SaveToPropertySet: materialType 0/1/2, SSO/heap name, cached/uncached persist system.
    struct SaveCase {
        uint32_t matType;
        uint32_t flags;
        const char *name;
        cGZPersistResourceKey creator;
        bool preCached;
    };
    const SaveCase saveCases[] = {
        {0u, 0u, "", MakeKey(0, 0, 0, 0), true},
        {0u, 0x12345678u, "short_name", MakeKey(0xdeadbeefu, 0x11223344u, 0x55667788u, 0x99aabbccu), false},
        {1u, 0xffffffffu, "a_very_long_material_name_exceeding_sso_buffer", MakeKey(1, 2, 3, 4), true},
        {2u, 42u, "type_two_omits_type_prop", MakeKey(0xabcdef01u, 0x23456789u, 0x0fedcba9u, 0x87654321u), true},
    };

    for (size_t ci = 0; ci < sizeof(saveCases) / sizeof(saveCases[0]); ++ci) {
        const auto &tc = saveCases[ci];
        alignas(cTSMaterialBase) uint8_t bufO[sizeof(cTSMaterialBase)];
        alignas(cTSMaterialBase) uint8_t bufN[sizeof(cTSMaterialBase)];
        cTSMaterialBase *o = origCtor(bufO);
        cTSMaterialBase *n = ::new (bufN) cTSMaterialBase();
        o->mMaterialType = n->mMaterialType = tc.matType;
        o->mFlags = n->mFlags = tc.flags;
        o->mName = n->mName = tc.name;
        o->mCreator = n->mCreator = tc.creator;

        std::vector<uint32_t> evO, evN;
        long long blocksO = 0, blocksN = 0;
        {
            svcfx::ResetAll();
            svcfx::Globals globals;
            InstallPersistFake(globals, tc.preCached);
            MaterialPropertySet ps;
            AllocationCounter ac;
            static_cast<cITSModelMaterialEntryBase *>(o)->SaveToPropertySet(&ps);
            blocksO = ac.Blocks();
            evO = svcfx::gEv;
        }
        {
            svcfx::ResetAll();
            svcfx::Globals globals;
            InstallPersistFake(globals, tc.preCached);
            MaterialPropertySet ps;
            AllocationCounter ac;
            static_cast<cITSModelMaterialEntryBase *>(n)->SaveToPropertySet(&ps);
            blocksN = ac.Blocks();
            evN = svcfx::gEv;
        }
        if (evO != evN) { ctx.Fail("SaveToPropertySet events differ on case %zu", ci); return; }
        if (blocksO != blocksN) { ctx.Fail("SaveToPropertySet live blocks differ on case %zu (%lld vs %lld)", ci, blocksO, blocksN); return; }

        origDtor(o);
        n->~cTSMaterialBase();
    }

    // LoadFromPropertySet (0xd076c0): all 8 presence subsets + wrong-type properties.
    for (unsigned mask = 0; mask < 10; ++mask) {
        alignas(cTSMaterialBase) uint8_t bufO[sizeof(cTSMaterialBase)];
        alignas(cTSMaterialBase) uint8_t bufN[sizeof(cTSMaterialBase)];
        cTSMaterialBase *o = origCtor(bufO);
        cTSMaterialBase *n = ::new (bufN) cTSMaterialBase();
        // Pre-fill so missing properties prove preservation.
        o->mFlags = n->mFlags = 0x77777777u;
        o->mName = n->mName = "prior_name_stay";
        o->mCreator = n->mCreator = MakeKey(9, 8, 7, 6);

        MaterialPropertySet psO, psN;
        auto fill = [&](MaterialPropertySet &ps) {
            if (mask == 8) {
                ps.PutString("flags", "wrong");
                ps.PutUint32("name", 123);
                ps.PutUint32("creator", 456);
                return;
            }
            if (mask == 9) {
                ps.PutUint32("flags", 0u);
                ps.PutString("name", "");
                ps.PutString("creator", "{01234567-89ab-cdef-fedc-ba9876543210}");
                return;
            }
            if (mask & 1) ps.PutUint32("flags", 0x80000001u + mask);
            if (mask & 2) ps.PutString("name", (mask & 4) ? MakePatternString(28, 'n') : std::string("oak"));
            if (mask & 4) ps.PutString("creator", "aabbccdd-1122-3344-5566-77889900aabb");
        };
        fill(psO);
        fill(psN);

        std::vector<uint32_t> evO, evN;
        long long blocksO = 0, blocksN = 0;
        {
            svcfx::ResetAll();
            AllocationCounter ac;
            static_cast<cITSModelMaterialEntryBase *>(o)->LoadFromPropertySet(&psO);
            blocksO = ac.Blocks();
            evO = svcfx::gEv;
        }
        {
            svcfx::ResetAll();
            AllocationCounter ac;
            static_cast<cITSModelMaterialEntryBase *>(n)->LoadFromPropertySet(&psN);
            blocksN = ac.Blocks();
            evN = svcfx::gEv;
        }
        if (evO != evN) { ctx.Fail("LoadFromPropertySet events differ on mask %u", mask); return; }
        if (!(SnapBase(*o) == SnapBase(*n))) { ctx.Fail("LoadFromPropertySet state differs on mask %u", mask); return; }
        if (blocksO != blocksN) { ctx.Fail("LoadFromPropertySet alloc blocks differ on mask %u (%lld vs %lld)", mask, blocksO, blocksN); return; }

        origDtor(o);
        n->~cTSMaterialBase();
    }
}

// cTSMaterialBase::CopyFrom (0xd05b40).
DIFF_TEST(MaterialBase_CopyFrom, 0xd05b40)
{
    propfx::ImageHeap heap;
    using CtorFn = cTSMaterialBase *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSMaterialBase *);
    auto origCtor = ctx.Original<CtorFn>(0xd04b50);
    auto origDtor = ctx.Original<DtorFn>(0xd04db0);

    const char *names[] = {nullptr, "", "oak", "a_very_long_copied_material_name_heap"};
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); ++i) {
        alignas(cTSMaterialBase) uint8_t bufO[sizeof(cTSMaterialBase)];
        alignas(cTSMaterialBase) uint8_t bufN[sizeof(cTSMaterialBase)];
        cTSMaterialBase *o = origCtor(bufO);
        cTSMaterialBase *n = ::new (bufN) cTSMaterialBase();
        o->mName = n->mName = "preexisting_heap_buffer_string";

        FakeMaterialEntry srcO, srcN;
        auto setup = [&](FakeMaterialEntry &f) {
            f.mFlags = 0x100u + static_cast<uint32_t>(i);
            f.mName = names[i];
            f.mMaterialType = static_cast<uint32_t>(i);
            f.mCreator = MakeKey(10u + static_cast<uint32_t>(i), 20u + static_cast<uint32_t>(i),
                                 30u + static_cast<uint32_t>(i), 40u + static_cast<uint32_t>(i));
            f.mKey = MakeKey(0x4c697e5au, 0x1000u + static_cast<uint32_t>(i), 0x2000u + static_cast<uint32_t>(i),
                             0x3000u + static_cast<uint32_t>(i));
        };
        setup(srcO);
        setup(srcN);

        static_cast<cITSModelMaterialEntryBase *>(o)->CopyFrom(&srcO);
        static_cast<cITSModelMaterialEntryBase *>(n)->CopyFrom(&srcN);

        if (srcO.mLog != srcN.mLog) { ctx.Fail("CopyFrom call order mismatch on case %zu", i); return; }
        if (!(SnapBase(*o) == SnapBase(*n))) { ctx.Fail("CopyFrom state mismatch on case %zu", i); return; }

        origDtor(o);
        n->~cTSMaterialBase();
    }
}

// ---- cTSModelMaterialEntry tests ----

// Ctor (0xd04cd0; narrowing skips unwritten struct padding at +0x81..+0x83), dtor (0xd04eb0),
// deleting dtor +4 slot 18 (0xd05110, thunk 0xd05097), and factory CreateInstanceByType (0xd05df0).
DIFF_TEST(ModelMaterialEntry_CtorDtorFactory, 0xd04cd0)
{
    propfx::ImageHeap heap;
    using CtorFn = cTSModelMaterialEntry *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSModelMaterialEntry *);
    using DelDtorFn = cTSModelMaterialEntry *(__thiscall *)(cTSModelMaterialEntry *, uint32_t);
    using FactoryFn = bool(__thiscall *)(void *, uint32_t, uint32_t, void **, uint32_t, uint32_t);
    auto origCtor = ctx.Original<CtorFn>(0xd04cd0);
    auto origDtor = ctx.Original<DtorFn>(0xd04eb0);
    auto origDelDtor = ctx.Original<DelDtorFn>(0xd05110);
    auto origFactory = ctx.Original<FactoryFn>(0xd05df0);

    std::mt19937 rng(0x26121910u);

    // 1. Ctor on garbage memory (mask unwritten 3-byte padding at +0x81..+0x83 after construction).
    for (int trial = 0; trial < 8; ++trial) {
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        for (size_t i = 0; i < sizeof(bufO); ++i) bufO[i] = bufN[i] = static_cast<uint8_t>(rng());

        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();
        if (o != reinterpret_cast<cTSModelMaterialEntry *>(bufO) ||
            n != reinterpret_cast<cTSModelMaterialEntry *>(bufN)) {
            ctx.Fail("ctor return ptr mismatch");
            return;
        }
        if (!vtpair::IsTableOf(vtpair::WordAt(bufO, 0), vtpair::Side::Original,
                               cTSModelMaterialEntry::kPrimaryVTable) ||
            !vtpair::IsTableOf(vtpair::WordAt(bufO, 4), vtpair::Side::Original, cTSModelMaterialEntry::kBaseVTable)) {
            ctx.Fail("orig vtables mismatch");
            return;
        }
        if (!vtpair::IsTableOf(vtpair::WordAt(bufN, 0), vtpair::Side::Ours, cTSModelMaterialEntry::kPrimaryVTable) ||
            !vtpair::IsTableOf(vtpair::WordAt(bufN, 4), vtpair::Side::Ours, cTSModelMaterialEntry::kBaseVTable)) {
            ctx.Fail("ours vtables mismatch");
            return;
        }

        // Zero unwritten padding bytes +0x81..+0x83 on copies before byte comparison.
        uint8_t cmpO[sizeof(cTSModelMaterialEntry)], cmpN[sizeof(cTSModelMaterialEntry)];
        std::memcpy(cmpO, bufO, sizeof(cmpO));
        std::memcpy(cmpN, bufN, sizeof(cmpN));
        cmpO[0x81] = cmpO[0x82] = cmpO[0x83] = 0;
        cmpN[0x81] = cmpN[0x82] = cmpN[0x83] = 0;
        const size_t diff = vtpair::FirstDiffBytes(cmpO, cmpN, sizeof(cmpO));
        if (diff != sizeof(cmpO)) { ctx.Fail("ctor bytes differ at +%zu", diff); return; }

        origDtor(o);
        n->~cTSModelMaterialEntry();
    }

    // 2. Dtor across SSO, heap, and >0x1000 big-alloc on all 3 std::string members.
    const size_t combos[][3] = {{0, 0, 0}, {5, 20, 4120}, {4130, 12, 30}, {24, 4140, 8}};
    for (const auto &c : combos) {
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();
        o->mName = n->mName = MakePatternString(c[0], 'a');
        o->mModelName = n->mModelName = MakePatternString(c[1], 'b');
        o->mSubsetName = n->mSubsetName = MakePatternString(c[2], 'c');

        std::vector<size_t> fO, fN;
        {
            FreeRecorder rec;
            origDtor(o);
            fO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            n->~cTSModelMaterialEntry();
            fN = RecordedFrees(rec);
        }
        if (fO != fN) { ctx.Fail("dtor free sequence mismatch"); return; }
    }

    // 3. Deleting dtor (0xd05110) and +4 thunk (0xd05097): flags=0 vs flags=1.
    for (uint32_t flags : {0u, 1u}) {
        auto *memO = static_cast<cTSModelMaterialEntry *>(::operator new(sizeof(cTSModelMaterialEntry)));
        auto *memN = static_cast<cTSModelMaterialEntry *>(::operator new(sizeof(cTSModelMaterialEntry)));
        origCtor(memO);
        ::new (memN) cTSModelMaterialEntry();
        memO->mModelName = memN->mModelName = MakePatternString(24, 'x');
        memO->mSubsetName = memN->mSubsetName = MakePatternString(24, 'y');

        std::vector<size_t> fO, fN;
        {
            FreeRecorder rec;
            origDelDtor(memO, flags);
            fO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            if (flags & 1) delete static_cast<cITSModelMaterialEntryBase *>(memN);
            else memN->~cTSModelMaterialEntry();
            fN = RecordedFrees(rec);
        }
        if (fO != fN) { ctx.Fail("deleting dtor frees mismatch"); return; }
        if ((flags & 1) == 0) {
            ::operator delete(memO, sizeof(cTSModelMaterialEntry));
            ::operator delete(memN, sizeof(cTSModelMaterialEntry));
        }
    }

    // 4. Factory CreateInstanceByType (0xd05df0): wrong type, all 4 valid IIDs, and unknown IID cleanup.
    uint32_t dummyFactory = 0;
    cTSModelMaterialEntryFactory ourFactory;
    struct FactoryCase {
        uint32_t type;
        uint32_t riid;
        bool expectOk;
        bool expectPrimaryFace;
    };
    const FactoryCase fcases[] = {
        {0u, cITSModelMaterialEntry::kIid, false, false},
        {0x4c697e59u, cITSModelMaterialEntry::kIid, false, false},
        {cTSModelMaterialEntry::kResourceType, cITSModelMaterialEntry::kIid, true, true},
        {cTSModelMaterialEntry::kResourceType, cITSModelMaterialEntryBase::kIid, true, false},
        {cTSModelMaterialEntry::kResourceType, cTSMaterialBase::kPersistResourceIid, true, false},
        {cTSModelMaterialEntry::kResourceType, cTSMaterialBase::kIGZUnknownIid, true, false},
        {cTSModelMaterialEntry::kResourceType, 0xdeadbeefu, false, false},
    };
    for (size_t i = 0; i < sizeof(fcases) / sizeof(fcases[0]); ++i) {
        const auto &fc = fcases[i];
        void *outO = reinterpret_cast<void *>(0x55667788u);
        void *outN = reinterpret_cast<void *>(0x55667788u);
        std::vector<size_t> fO, fN;
        bool rO = false, rN = false;
        {
            FreeRecorder rec;
            rO = origFactory(&dummyFactory, fc.type, fc.riid, &outO, 0x11u, 0x22u);
            fO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            rN = cTSModelMaterialEntryFactoryAdapters::CreateInstanceByType(&ourFactory, nullptr, fc.type, fc.riid,
                                                                            &outN, 0x11u, 0x22u);
            fN = RecordedFrees(rec);
        }
        if (rO != rN || rO != fc.expectOk) { ctx.Fail("factory return mismatch on case %zu", i); return; }
        if (fO != fN) { ctx.Fail("factory frees mismatch on case %zu", i); return; }
        if (!fc.expectOk) {
            if (outO != reinterpret_cast<void *>(0x55667788u) || outN != reinterpret_cast<void *>(0x55667788u)) { ctx.Fail("factory touched out on failure"); return; }
            continue;
        }
        cTSModelMaterialEntry *eO =
            fc.expectPrimaryFace ? static_cast<cTSModelMaterialEntry *>(outO)
                                 : static_cast<cTSModelMaterialEntry *>(static_cast<cTSMaterialBase *>(outO));
        cTSModelMaterialEntry *eN =
            fc.expectPrimaryFace ? static_cast<cTSModelMaterialEntry *>(outN)
                                 : static_cast<cTSModelMaterialEntry *>(static_cast<cTSMaterialBase *>(outN));
        if (eO->GetType() != cTSModelMaterialEntry::kResourceType ||
            eN->GetType() != cTSModelMaterialEntry::kResourceType) {
            ctx.Fail("factory did not set resource type");
            return;
        }
        if (eO->GetRefCount() != 1 || eN->GetRefCount() != 1) { ctx.Fail("factory refcount != 1"); return; }
        if (!(SnapEntry(*eO) == SnapEntry(*eN))) { ctx.Fail("factory state mismatch"); return; }

        std::vector<size_t> relO, relN;
        {
            FreeRecorder rec;
            static_cast<cIGZUnknown *>(outO)->Release();
            relO = RecordedFrees(rec);
        }
        {
            FreeRecorder rec;
            static_cast<cIGZUnknown *>(outN)->Release();
            relN = RecordedFrees(rec);
        }
        if (relO != relN || relO.empty()) { ctx.Fail("factory Release delete mismatch"); return; }
    }
}

// QI (0xd06fd0, +4 thunk 0xd06ff7), AddRef/Release (+0 0xd07c40, +4 0xd07c48), all +0 getters (0xd06b80,
// 0xd07ee0, 0xd05eb0, folded 0x1c04e0/0x169f60/0x238f10/0x231570/0x4e4420), and all setters (0xd07e50,
// 0xd07e80, 0xd07e20, folded 0x239740, folded 0x230ed0).
DIFF_TEST(ModelMaterialEntry_BothFacesAndSetters, 0xd06fd0)
{
    propfx::ImageHeap heap;
    svcfx::AllocatorScope alloc;
    using CtorFn = cTSModelMaterialEntry *(__thiscall *)(void *);
    using SetStrFn = void(__thiscall *)(cTSModelMaterialEntry *, const std::string *);
    using SetU32Fn = void(__thiscall *)(cTSModelMaterialEntry *, uint32_t);
    using SetI32Fn = void(__thiscall *)(cTSModelMaterialEntry *, int32_t);
    auto origCtor = ctx.Original<CtorFn>(0xd04cd0);
    auto origSetModel = ctx.Original<SetStrFn>(0xd07e50);
    auto origSetSubset = ctx.Original<SetStrFn>(0xd07e80);
    auto origSetDef = ctx.Original<SetU32Fn>(0xd07e20);
    auto origSetStateFlags = ctx.Original<SetU32Fn>(0x239740);
    auto origSetStateIdx = ctx.Original<SetI32Fn>(0x230ed0);

    auto *o = static_cast<cTSModelMaterialEntry *>(::operator new(sizeof(cTSModelMaterialEntry)));
    auto *n = new cTSModelMaterialEntry();
    origCtor(o);

    auto *p0O = static_cast<cITSModelMaterialEntry *>(o);
    auto *p0N = static_cast<cITSModelMaterialEntry *>(n);
    auto *p4O = static_cast<cITSModelMaterialEntryBase *>(o);
    auto *p4N = static_cast<cITSModelMaterialEntryBase *>(n);

    // QueryInterface via both +0 (0xd06fd0) and +4 (thunk 0xd06ff7).
    const uint32_t iids[] = {0u, 1u, cITSModelMaterialEntry::kIid, cITSModelMaterialEntryBase::kIid,
                             cTSMaterialBase::kPersistResourceIid, 0x99999999u};
    for (int face = 0; face < 2; ++face) {
        for (uint32_t riid : iids) {
            void *outO = reinterpret_cast<void *>(0xaaaaaaaaU);
            void *outN = reinterpret_cast<void *>(0xaaaaaaaaU);
            const bool rO = face == 0 ? p0O->QueryInterface(riid, &outO) : p4O->QueryInterface(riid, &outO);
            const bool rN = face == 0 ? p0N->QueryInterface(riid, &outN) : p4N->QueryInterface(riid, &outN);
            if (rO != rN) { ctx.Fail("QI return mismatch"); return; }
            if (rO) {
                const intptr_t offO = static_cast<uint8_t *>(outO) - reinterpret_cast<uint8_t *>(o);
                const intptr_t offN = static_cast<uint8_t *>(outN) - reinterpret_cast<uint8_t *>(n);
                if (offO != offN) { ctx.Fail("QI face offset mismatch"); return; }
                const intptr_t expected = (riid == cITSModelMaterialEntry::kIid) ? 0 : 4;
                if (offO != expected) { ctx.Fail("QI unexpected face offset"); return; }
            } else if (outO != reinterpret_cast<void *>(0xaaaaaaaaU) || outN != reinterpret_cast<void *>(0xaaaaaaaaU)) { ctx.Fail("QI modified out on failure"); return; }
            if (p4O->GetRefCount() != p4N->GetRefCount()) { ctx.Fail("QI refcount mismatch"); return; }
        }
    }

    // Slot 3 GetMaterialBase (+4 face).
    if (reinterpret_cast<uint8_t *>(p0O->GetMaterialBase()) - reinterpret_cast<uint8_t *>(o) != 4 ||
        reinterpret_cast<uint8_t *>(p0N->GetMaterialBase()) - reinterpret_cast<uint8_t *>(n) != 4) {
        ctx.Fail("GetMaterialBase offset mismatch");
        return;
    }

    // Setters + getters across SSO, heap, self-assign, and full-width uint32_t defaultMaterial.
    const std::string modelVals[] = {"", "chair_cres", MakePatternString(36, 'M'), "s"};
    const std::string subsetVals[] = {"", "fabric", MakePatternString(40, 'S'), ""};
    for (size_t i = 0; i < 4; ++i) {
        origSetModel(o, &modelVals[i]);
        n->SetModelName(modelVals[i]);
        origSetSubset(o, &subsetVals[i]);
        n->SetSubsetName(subsetVals[i]);

        const GZString mO = p0O->GetModelName();
        const GZString mN = p0N->GetModelName();
        const GZString sO = p0O->GetSubsetName();
        const GZString sN = p0N->GetSubsetName();
        if (mO != mN) { ctx.Fail("GetModelName mismatch"); return; }
        if (sO != sN) { ctx.Fail("GetSubsetName mismatch"); return; }
    }
    // Self-assignment on SetModelName (0xd07e50) and SetSubsetName (0xd07e80).
    origSetModel(o, &o->mModelName);
    n->SetModelName(n->mModelName);
    origSetSubset(o, &o->mSubsetName);
    n->SetSubsetName(n->mSubsetName);
    if (o->mModelName != n->mModelName || o->mSubsetName != n->mSubsetName) { ctx.Fail("self-assign mismatch"); return; }

    // SetDefaultMaterial (0xd07e20) & IsDefaultMaterial (0xd05eb0, full 32-bit eax).
    for (uint32_t v : {0u, 1u, 2u, 0x100u, 0x80000000u, 0u}) {
        origSetDef(o, v);
        n->SetDefaultMaterial(v);
        const uint32_t rO = p0O->IsDefaultMaterial();
        const uint32_t rN = p0N->IsDefaultMaterial();
        if (rO != rN) { ctx.Fail("IsDefaultMaterial mismatch for v=%u", v); return; }
    }

    // Folded setters 0x239740 (SetMaterialStateFlags) and 0x230ed0 (SetObjectStateIndex) + getters.
    for (uint32_t sf : {0u, 1u, 0x80000001u, 0xdeadbeefu}) {
        origSetStateFlags(o, sf);
        n->SetMaterialStateFlags(sf);
        if (p0O->GetMaterialStateFlags() != p0N->GetMaterialStateFlags()) { ctx.Fail("GetMaterialStateFlags mismatch"); return; }
    }
    for (int32_t idx : {-1, 0, 1, -2147483647 - 1, 2147483647}) {
        origSetStateIdx(o, idx);
        n->SetObjectStateIndex(idx);
        if (p0O->GetObjectStateIndex() != p0N->GetObjectStateIndex()) { ctx.Fail("GetObjectStateIndex mismatch"); return; }
    }

    o->mObjectGuid = 0x12345678u;
    n->SetObjectGuid(0x12345678u);
    o->mFamily = MakeKey(0xaa11u, 0xbb22u, 0xcc33u, 0xdd44u);
    n->SetFamily(MakeKey(0xaa11u, 0xbb22u, 0xcc33u, 0xdd44u));
    if (p0O->GetObjectGuid() != p0N->GetObjectGuid()) { ctx.Fail("GetObjectGuid mismatch"); return; }
    if (!SameKey(*p0O->GetFamily(), *p0N->GetFamily())) { ctx.Fail("GetFamily mismatch"); return; }
    if (!(SnapEntry(*o) == SnapEntry(*n))) { ctx.Fail("EntrySnapshot mismatch"); return; }

    // Alternating AddRef / Release through +0 and +4 faces, ending with final delete via +0 face (0xd07c40).
    if (p0O->AddRef() != p0N->AddRef()) { ctx.Fail("+0 AddRef mismatch"); return; }
    if (p4O->AddRef() != p4N->AddRef()) { ctx.Fail("+4 AddRef mismatch"); return; }
    while (p4O->GetRefCount() > 1) {
        const bool useBase = (p4O->GetRefCount() & 1u) != 0;
        const uint32_t rO = useBase ? p4O->Release() : p0O->Release();
        const uint32_t rN = useBase ? p4N->Release() : p0N->Release();
        if (rO != rN) { ctx.Fail("Release decrement mismatch"); return; }
    }
    std::vector<size_t> fO, fN;
    uint32_t finO = 99, finN = 99;
    {
        FreeRecorder rec;
        finO = p0O->Release();
        fO = RecordedFrees(rec);
    }
    {
        FreeRecorder rec;
        finN = p0N->Release();
        fN = RecordedFrees(rec);
    }
    if (finO != 0 || finN != 0 || fO != fN || fO.empty()) { ctx.Fail("+0 final Release mismatch"); return; }

    // Also test final Release through +4 face (thunk 0xd07c48).
    auto *o2 = static_cast<cTSModelMaterialEntry *>(::operator new(sizeof(cTSModelMaterialEntry)));
    auto *n2 = new cTSModelMaterialEntry();
    origCtor(o2);
    static_cast<cITSModelMaterialEntryBase *>(o2)->AddRef();
    static_cast<cITSModelMaterialEntryBase *>(n2)->AddRef();
    {
        FreeRecorder rec;
        finO = static_cast<cITSModelMaterialEntryBase *>(o2)->Release();
        fO = RecordedFrees(rec);
    }
    {
        FreeRecorder rec;
        finN = static_cast<cITSModelMaterialEntryBase *>(n2)->Release();
        fN = RecordedFrees(rec);
    }
    if (finO != 0 || finN != 0 || fO != fN || fO.empty()) { ctx.Fail("+4 final Release mismatch"); return; }
}

// cTSModelMaterialEntry::MatchesMaterial (0xd06ac0).
DIFF_TEST(ModelMaterialEntry_MatchesMaterial, 0xd06ac0)
{
    propfx::ImageHeap heap;
    using CtorFn = cTSModelMaterialEntry *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSModelMaterialEntry *);
    auto origCtor = ctx.Original<CtorFn>(0xd04cd0);
    auto origDtor = ctx.Original<DtorFn>(0xd04eb0);

    // 1. Real object with null other, equal names (case-blind), differing names + equal/differing family dwords.
    struct MatchCase {
        const char *myName;
        const char *otherName;
        bool otherNull;
        cGZPersistResourceKey myFam;
        cGZPersistResourceKey otherFam;
    };
    const cGZPersistResourceKey famA = MakeKey(0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u);
    const MatchCase cases[] = {
        {"Wood_Oak", nullptr, true, famA, famA},
        {"Wood_Oak", nullptr, false, famA, famA},
        {"Wood_Oak", "wood_oak", false, famA, MakeKey(0, 0, 0, 0)},
        {"Wood_Oak", "WOOD_OAK", false, famA, MakeKey(9, 8, 7, 6)},
        {"Wood_Oak", "Wood_Pine", false, famA, famA},
        {"Wood_Oak", "Wood_Pine", false, famA, MakeKey(0x11111110u, 0x22222222u, 0x33333333u, 0x44444444u)},
        {"Wood_Oak", "Wood_Pine", false, famA, MakeKey(0x11111111u, 0x22222220u, 0x33333333u, 0x44444444u)},
        {"Wood_Oak", "Wood_Pine", false, famA, MakeKey(0x11111111u, 0x22222222u, 0x33333330u, 0x44444444u)},
        {"Wood_Oak", "Wood_Pine", false, famA, MakeKey(0x11111111u, 0x22222222u, 0x33333333u, 0x44444440u)},
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto &tc = cases[i];
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();
        o->mName = n->mName = tc.myName;
        o->mFamily = n->mFamily = tc.myFam;

        FakeMaterialEntry otherO, otherN;
        otherO.mName = otherN.mName = tc.otherName;
        otherO.mFamily = otherN.mFamily = tc.otherFam;

        cITSModelMaterialEntry *argO = tc.otherNull ? nullptr : static_cast<cITSModelMaterialEntry *>(&otherO);
        cITSModelMaterialEntry *argN = tc.otherNull ? nullptr : static_cast<cITSModelMaterialEntry *>(&otherN);
        const bool rO = static_cast<cITSModelMaterialEntry *>(o)->MatchesMaterial(argO);
        const bool rN = static_cast<cITSModelMaterialEntry *>(n)->MatchesMaterial(argN);
        if (rO != rN) { ctx.Fail("MatchesMaterial return mismatch on case %zu", i); return; }
        if (otherO.mLog != otherN.mLog) { ctx.Fail("MatchesMaterial call order mismatch on case %zu", i); return; }

        origDtor(o);
        n->~cTSModelMaterialEntry();
    }

    // 2. Also test when this->GetMaterialBase()->GetName() returns nullptr.
    struct NullNameEntry : cTSModelMaterialEntry {
        const char *GetName() override { return nullptr; }
    };
    using MatchFn = bool(__thiscall *)(cITSModelMaterialEntry *, cITSModelMaterialEntry *);
    auto origMatch = ctx.Original<MatchFn>(0xd06ac0);
    FakeMaterialEntry fakeSelfO, fakeOtherO, fakeOtherN;
    fakeSelfO.mName = nullptr;
    fakeOtherO.mName = fakeOtherN.mName = "anything";
    const bool nullSelfO = origMatch(&fakeSelfO, &fakeOtherO);
    NullNameEntry nullSelfN;
    const bool nullSelfNRes = static_cast<cITSModelMaterialEntry *>(&nullSelfN)->MatchesMaterial(&fakeOtherN);
    if (nullSelfO != false || nullSelfNRes != false || !fakeOtherO.mLog.empty() || !fakeOtherN.mLog.empty()) { ctx.Fail("MatchesMaterial null self name mismatch"); return; }

    // 3. Interleaved call-order check on both self and other into a shared timeline.
    struct SharedLogEntry : cTSModelMaterialEntry {
        std::vector<uint32_t> *mTimeline = nullptr;
        uint32_t mTag = 0;
        cITSModelMaterialEntryBase *GetMaterialBase() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 3u);
            return cTSModelMaterialEntry::GetMaterialBase();
        }
        const char *GetName() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 13u);
            return cTSModelMaterialEntry::GetName();
        }
        const cGZPersistResourceKey *GetFamily() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 10u);
            return cTSModelMaterialEntry::GetFamily();
        }
    };
    struct SharedFakeEntry : FakeMaterialEntry {
        std::vector<uint32_t> *mTimeline = nullptr;
        uint32_t mTag = 0;
        cITSModelMaterialEntryBase *GetMaterialBase() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 3u);
            return static_cast<cITSModelMaterialEntryBase *>(this);
        }
        const char *GetName() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 13u);
            return mName;
        }
        const cGZPersistResourceKey *GetFamily() override
        {
            if (mTimeline) mTimeline->push_back(mTag | 10u);
            return &mFamily;
        }
    };
    std::vector<uint32_t> tlO, tlN;
    SharedFakeEntry selfO, otherOrdO, otherOrdN;
    SharedLogEntry selfN;
    selfO.mTimeline = &tlO;
    selfO.mTag = 0x100u;
    selfO.mName = "Wood_Oak";
    selfO.mFamily = famA;
    otherOrdO.mTimeline = &tlO;
    otherOrdO.mTag = 0x200u;
    otherOrdO.mName = "Wood_Pine";
    otherOrdO.mFamily = famA;
    selfN.mTimeline = &tlN;
    selfN.mTag = 0x100u;
    selfN.mName = "Wood_Oak";
    selfN.mFamily = famA;
    otherOrdN.mTimeline = &tlN;
    otherOrdN.mTag = 0x200u;
    otherOrdN.mName = "Wood_Pine";
    otherOrdN.mFamily = famA;
    const bool ordO = origMatch(&selfO, &otherOrdO);
    const bool ordN = static_cast<cITSModelMaterialEntry *>(&selfN)->MatchesMaterial(&otherOrdN);
    if (ordO != ordN || tlO != tlN) { ctx.Fail("MatchesMaterial interleaved call-order mismatch"); return; }
}

// cTSModelMaterialEntry::SaveToPropertySet (0xd06510, +4 thunk 0xd06922) &
// LoadFromPropertySet (0xd07830, +4 thunk 0xd07c2f).
DIFF_TEST(ModelMaterialEntry_PropertySetIO, 0xd06510)
{
    propfx::ImageHeap heap;
    svcfx::AllocatorScope alloc;
    using CtorFn = cTSModelMaterialEntry *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSModelMaterialEntry *);
    auto origCtor = ctx.Original<CtorFn>(0xd04cd0);
    auto origDtor = ctx.Original<DtorFn>(0xd04eb0);

    // 1. SaveToPropertySet across materialType 0/1/2, defaultMaterial false/true, SSO/heap strings, +0 and +4 faces.
    struct SaveCase {
        uint32_t matType;
        uint32_t objectGuid;
        std::string name;
        std::string modelName;
        std::string subsetName;
        bool defMat;
        uint32_t stateFlags;
        int32_t stateIndex;
        bool viaBaseFace;
    };
    const SaveCase scases[] = {
        {1u, 0x11223344u, "mat_a", "chair_cres", "wood", true, 0x55aa00ffu, -1, false},
        {1u, 0u, MakePatternString(24, 'N'), MakePatternString(28, 'M'), MakePatternString(26, 'S'), false, 0u, 42,
         true},
        {0u, 0xdeadbeefu, "base_none", "table", "top", true, 7u, -500, false},
        {2u, 99u, "custom_type", "", "", false, 1u, 0, true},
    };
    for (size_t i = 0; i < sizeof(scases) / sizeof(scases[0]); ++i) {
        const auto &tc = scases[i];
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();
        o->mMaterialType = n->mMaterialType = tc.matType;
        o->mFlags = n->mFlags = 0x10u + static_cast<uint32_t>(i);
        o->mName = n->mName = tc.name;
        o->mCreator = n->mCreator = MakeKey(1u + static_cast<uint32_t>(i), 2u + static_cast<uint32_t>(i),
                                            3u + static_cast<uint32_t>(i), 4u + static_cast<uint32_t>(i));
        o->mObjectGuid = n->mObjectGuid = tc.objectGuid;
        o->mModelName = n->mModelName = tc.modelName;
        o->mSubsetName = n->mSubsetName = tc.subsetName;
        o->mDefaultMaterial = n->mDefaultMaterial = tc.defMat;
        o->mMaterialStateFlags = n->mMaterialStateFlags = tc.stateFlags;
        o->mObjectStateIndex = n->mObjectStateIndex = tc.stateIndex;
        o->mFamily = n->mFamily = MakeKey(0xaa00u + static_cast<uint32_t>(i), 0xbb00u + static_cast<uint32_t>(i),
                                          0xcc00u + static_cast<uint32_t>(i), 0xdd00u + static_cast<uint32_t>(i));

        std::vector<uint32_t> evO, evN;
        long long bO = 0, bN = 0;
        {
            svcfx::ResetAll();
            svcfx::Globals globals;
            InstallPersistFake(globals, true);
            MaterialPropertySet ps;
            AllocationCounter ac;
            if (tc.viaBaseFace) static_cast<cITSModelMaterialEntryBase *>(o)->SaveToPropertySet(&ps);
            else static_cast<cITSModelMaterialEntry *>(o)->SaveToPropertySet(&ps);
            bO = ac.Blocks();
            evO = svcfx::gEv;
        }
        {
            svcfx::ResetAll();
            svcfx::Globals globals;
            InstallPersistFake(globals, true);
            MaterialPropertySet ps;
            AllocationCounter ac;
            if (tc.viaBaseFace) static_cast<cITSModelMaterialEntryBase *>(n)->SaveToPropertySet(&ps);
            else static_cast<cITSModelMaterialEntry *>(n)->SaveToPropertySet(&ps);
            bN = ac.Blocks();
            evN = svcfx::gEv;
        }
        if (evO != evN) { ctx.Fail("SaveToPropertySet events differ on case %zu", i); return; }
        if (bO != bN) { ctx.Fail("SaveToPropertySet alloc blocks differ on case %zu (%lld vs %lld)", i, bO, bN); return; }

        origDtor(o);
        n->~cTSModelMaterialEntry();
    }

    // 2. LoadFromPropertySet (0xd07830, +4 thunk 0xd07c2f): full, empty (resets defaultMaterial to false!),
    //    partial subsets, wrong types, SSO & heap strings, negative objectStateIndex, nonzero bool byte.
    std::mt19937 rng(0x26121920u);
    for (int trial = 0; trial < 20; ++trial) {
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();

        // Pre-populate including mDefaultMaterial = true to verify missing defaultMaterial resets it to false.
        o->mFlags = n->mFlags = 0xaaaa0000u;
        o->mName = n->mName = "init_name";
        o->mCreator = n->mCreator = MakeKey(1, 2, 3, 4);
        o->mObjectGuid = n->mObjectGuid = 0xbbbb0000u;
        o->mModelName = n->mModelName = "init_model_long_heap_string";
        o->mSubsetName = n->mSubsetName = "init_subset_long_heap_string";
        o->mDefaultMaterial = n->mDefaultMaterial = true;
        o->mMaterialStateFlags = n->mMaterialStateFlags = 0xcccc0000u;
        o->mObjectStateIndex = n->mObjectStateIndex = 77;
        o->mFamily = n->mFamily = MakeKey(5, 6, 7, 8);

        const uint32_t mask = (trial == 0) ? 0u : (trial == 1) ? 0x3ffu : rng();
        const bool wrongTypes = (trial == 2);
        const bool viaBaseFace = (trial & 1) != 0;
        const uint8_t defVal = (trial == 1) ? 1u : (trial == 3) ? 2u : static_cast<uint8_t>(rng() % 3);
        const int32_t idxVal = (trial == 1) ? -42 : static_cast<int32_t>(rng());
        const std::string modelTxt = (trial & 2) ? MakePatternString(30, 'm') : std::string("bed_cres");
        const std::string subsetTxt = (trial & 4) ? MakePatternString(25, 's') : std::string("bedding");

        MaterialPropertySet psO, psN;
        auto fill = [&](MaterialPropertySet &ps) {
            if (wrongTypes) {
                ps.PutString("objectGUID", "x");
                ps.PutUint32("modelName", 1);
                ps.PutString("materialStateFlags", "y");
                ps.PutUint32("objectStateIndex", 2);
                ps.PutUint32("family", 3);
                ps.PutUint32("subsetName", 4);
                ps.PutUint32("defaultMaterial", 1);
                return;
            }
            if (mask & (1u << 0)) ps.PutUint32("flags", 0x1010u + static_cast<uint32_t>(trial));
            if (mask & (1u << 1)) ps.PutString("name", "loaded_mat");
            if (mask & (1u << 2)) ps.PutString("creator", "11112222-3333-4444-5555-666677778888");
            if (mask & (1u << 3)) ps.PutUint32("objectGUID", 0x9000u + static_cast<uint32_t>(trial));
            if (mask & (1u << 4)) ps.PutString("modelName", modelTxt);
            if (mask & (1u << 5)) ps.PutUint32("materialStateFlags", 0x8000u + static_cast<uint32_t>(trial));
            if (mask & (1u << 6)) ps.PutSint32("objectStateIndex", idxVal);
            if (mask & (1u << 7)) ps.PutString("family", "deadbeef-cafe-babe-0123-456789abcdef");
            if (mask & (1u << 8)) ps.PutString("subsetName", subsetTxt);
            if (mask & (1u << 9)) ps.PutBool("defaultMaterial", defVal);
        };
        fill(psO);
        fill(psN);

        std::vector<uint32_t> evO, evN;
        long long bO = 0, bN = 0;
        {
            svcfx::ResetAll();
            AllocationCounter ac;
            if (viaBaseFace) static_cast<cITSModelMaterialEntryBase *>(o)->LoadFromPropertySet(&psO);
            else static_cast<cITSModelMaterialEntry *>(o)->LoadFromPropertySet(&psO);
            bO = ac.Blocks();
            evO = svcfx::gEv;
        }
        {
            svcfx::ResetAll();
            AllocationCounter ac;
            if (viaBaseFace) static_cast<cITSModelMaterialEntryBase *>(n)->LoadFromPropertySet(&psN);
            else static_cast<cITSModelMaterialEntry *>(n)->LoadFromPropertySet(&psN);
            bN = ac.Blocks();
            evN = svcfx::gEv;
        }
        if (evO != evN) { ctx.Fail("LoadFromPropertySet events differ on trial %d", trial); return; }
        if (!(SnapEntry(*o) == SnapEntry(*n))) { ctx.Fail("LoadFromPropertySet state differs on trial %d", trial); return; }
        if (bO != bN) { ctx.Fail("LoadFromPropertySet alloc blocks differ on trial %d (%lld vs %lld)", trial, bO, bN); return; }

        origDtor(o);
        n->~cTSModelMaterialEntry();
    }
}

// cTSModelMaterialEntry::CopyFrom (0xd05bb0).
DIFF_TEST(ModelMaterialEntry_CopyFrom, 0xd05bb0)
{
    propfx::ImageHeap heap;
    svcfx::AllocatorScope alloc;
    using CtorFn = cTSModelMaterialEntry *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(cTSModelMaterialEntry *);
    auto origCtor = ctx.Original<CtorFn>(0xd04cd0);
    auto origDtor = ctx.Original<DtorFn>(0xd04eb0);

    for (int mode = 0; mode < 3; ++mode) {
        alignas(cTSModelMaterialEntry) uint8_t bufO[sizeof(cTSModelMaterialEntry)];
        alignas(cTSModelMaterialEntry) uint8_t bufN[sizeof(cTSModelMaterialEntry)];
        cTSModelMaterialEntry *o = origCtor(bufO);
        cTSModelMaterialEntry *n = ::new (bufN) cTSModelMaterialEntry();

        // Pre-populate to prove QI-miss leaves entry fields untouched while updating base fields.
        o->mObjectGuid = n->mObjectGuid = 0x77777777u;
        o->mModelName = n->mModelName = "keep_model";
        o->mSubsetName = n->mSubsetName = "keep_subset";
        o->mDefaultMaterial = n->mDefaultMaterial = true;
        o->mMaterialStateFlags = n->mMaterialStateFlags = 0x88888888u;
        o->mObjectStateIndex = n->mObjectStateIndex = 123;
        o->mFamily = n->mFamily = MakeKey(1, 2, 3, 4);

        FakeMaterialEntry srcO, srcN;
        auto setup = [&](FakeMaterialEntry &f) {
            f.mAnswerEntryIid = (mode != 0);
            f.mFlags = 0x42u + static_cast<uint32_t>(mode);
            f.mName = (mode == 2) ? "long_copied_base_name_heap_buf" : "base_name";
            f.mMaterialType = 1u;
            f.mCreator = MakeKey(11, 22, 33, 44);
            f.mKey = MakeKey(0x4c697e5au, 55, 66, 77);
            f.mObjectGuid = 0x12340000u + static_cast<uint32_t>(mode);
            f.mModelName = (mode == 2) ? MakePatternString(32, 'M') : std::string("sofa_cres");
            f.mSubsetName = (mode == 2) ? MakePatternString(28, 'S') : std::string("cushion");
            f.mDefaultMaterial = (mode == 1) ? 0u : 1u;
            f.mMaterialStateFlags = 0x56780000u + static_cast<uint32_t>(mode);
            f.mObjectStateIndex = (mode == 1) ? -99 : 5;
            f.mFamily = MakeKey(0xaa, 0xbb, 0xcc, 0xdd);
        };
        setup(srcO);
        setup(srcN);

        static_cast<cITSModelMaterialEntryBase *>(o)->CopyFrom(&srcO);
        static_cast<cITSModelMaterialEntryBase *>(n)->CopyFrom(&srcN);

        if (srcO.mLog != srcN.mLog) { ctx.Fail("CopyFrom call order mismatch on mode %d", mode); return; }
        if (srcO.mRefCount != 0 || srcN.mRefCount != 0) { ctx.Fail("CopyFrom leaked ref on source"); return; }
        if (!(SnapEntry(*o) == SnapEntry(*n))) { ctx.Fail("CopyFrom state mismatch on mode %d", mode); return; }

        origDtor(o);
        n->~cTSModelMaterialEntry();
    }
}

} // namespace
