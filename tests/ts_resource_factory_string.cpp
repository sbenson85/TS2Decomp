// Differential tests for cTSResourceFactoryString (0xda68f0) and cTSResourceFactoryStringDescription (0xda691c):
// Create (0x1eb9e0, 0x1eba10), GetPrivateResource (0x1ebc00, 0x1ebd90), DeletingDestructor (0x1eb1a0, 0x1eb1d0),
// and folded virtual slots QueryInterface (0x1ee220), Release (0x1ee2f0), GetResource (0x1ebf10).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZStringResource.h"
#include "ts/cTSResourceFactoryString.h"
#include "ts/cTSStringSet.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;

struct Event {
    uint32_t kind;
    uint32_t a;
    uint32_t b;
    uint32_t c;
    uint32_t d;
    bool operator==(const Event &o) const { return kind == o.kind && a == o.a && b == o.b && c == o.c && d == o.d; }
};

std::vector<Event> gEvents;
bool gRmReturnsSet = true;
bool gSetReturnsString = true;
const char *gStringText = "hello_str";
const char *gCommentText = "hello_desc";
bool gSetReleased = false;
bool gRmReleased = false;

class FakeStringSet : public cITSStringSet {
public:
    uint32_t mRefCount = 1;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        gEvents.push_back({3, mRefCount, 0, 0, 0});
        --mRefCount;
        if (mRefCount == 0) gSetReleased = true;
        return mRefCount;
    }
    cIGZPersistResource *GetPersistResource() override { return nullptr; }
    void CopyFrom(cIGZUnknown *) override {}
    uint32_t GetStringCount(int32_t) override { return 0; }
    const cRZString *GetString(uint32_t, int32_t) override { return nullptr; }
    bool GetStringInto(cIGZString *out, uint32_t index, int32_t language) override
    {
        // Plausible-code narrowing: original reuses low byte of [ebp+8] for signed char language, leaving upper 24
        // bits as stack-pointer garbage; cTSStringSet::GetStringInto reads static_cast<signed char>(language).
        const uint32_t langByte = static_cast<uint8_t>(language);
        gEvents.push_back({4, index, langByte, out != nullptr ? 1u : 0u, 0});
        if (!gSetReturnsString) return false;
        out->FromChar(gStringText, static_cast<uint32_t>(std::strlen(gStringText)));
        return true;
    }
    bool GetStringExact(cIGZString *, uint32_t, int32_t) override { return false; }
    void CopyStringFrom(cITSStringSet *, uint32_t, uint32_t) override {}
    void SetString(const cIGZString *, uint32_t, int32_t) override {}
    void InsertString(const cIGZString *, uint32_t, int32_t) override {}
    uint32_t AppendStringFrom(cITSStringSet *, uint32_t) override { return 0; }
    uint32_t AppendString(const cIGZString *, int32_t) override { return 0; }
    void RemoveString(uint32_t, int32_t) override {}
    bool GetComment(cIGZString *out, uint32_t index, int32_t language) override
    {
        gEvents.push_back({5, index, static_cast<uint32_t>(language), out != nullptr ? 1u : 0u, 0});
        if (!gSetReturnsString) return false;
        out->FromChar(gCommentText, static_cast<uint32_t>(std::strlen(gCommentText)));
        return true;
    }
    void SetComment(const cIGZString *, uint32_t, int32_t) override {}
    void SetKey(const uint32_t *) override {}
    void SetKeyFromFile(cITSObjectFileRef *, uint32_t, uint32_t) override {}
    uint32_t Load() override { return 0; }
    uint32_t LoadFromFile(cITSObjectFileRef *, uint32_t) override { return 0; }
    uint32_t Commit() override { return 0; }
    uint32_t SaveToFile(cITSObjectFileRef *, uint32_t) override { return 0; }
    void LoadAll() override {}
    bool GetName(cIGZString *) override { return false; }
    void SetName(const cIGZString *) override {}
    uint16_t GetInstanceId() override { return 0; }
    void SetInstance(int16_t) override {}
    bool IsWritable() override { return false; }
    void SortByText() override {}
    void ResetSortOrder() override {}
    uint32_t GetSortedIndex(uint32_t) override { return 0; }
    void Clear() override {}
    void SetShowSource(uint8_t) override {}
    uint8_t GetShowSource() override { return 0; }
    uint32_t GetGroup() override { return 0; }
    void SetGroupId(uint32_t) override {}
};

FakeStringSet gFakeSet;

uint32_t __fastcall FakeRmRelease(void *, void *)
{
    gEvents.push_back({2, 0, 0, 0, 0});
    gRmReleased = true;
    return 0;
}

uint8_t __fastcall FakeRmGetResource(void *, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out,
                                     uint32_t a4, uint32_t a5)
{
    gEvents.push_back({1, key->type, key->group, key->instance, key->resource});
    gEvents.push_back({11, iid, a4, a5, 0});
    if (!gRmReturnsSet) {
        *out = nullptr;
        return 0;
    }
    gFakeSet.mRefCount = 1;
    *out = &gFakeSet;
    return 1;
}

void *gFakeRmVT[8] = {};
struct FakeRm {
    void **vt = gFakeRmVT;
} gFakeRm;

uint8_t __fastcall FakeFwGetService(void *, void *, uint32_t serviceId, uint32_t iid, void **out)
{
    gEvents.push_back({0, serviceId, iid, 0, 0});
    *out = &gFakeRm;
    return 1;
}

void *gFakeFwVT[8] = {};
struct FakeFw {
    void **vt = gFakeFwVT;
} gFakeFw;

cIGZFrameWork *__cdecl FakeGetFramework()
{
    return reinterpret_cast<cIGZFrameWork *>(&gFakeFw);
}

struct EnvScope {
    shape::StandIn fwStand;
    EnvScope() : fwStand(0x1427b5, &RZFramework, &FakeGetFramework)
    {
        gFakeFwVT[5] = reinterpret_cast<void *>(&FakeFwGetService);
        gFakeRmVT[2] = reinterpret_cast<void *>(&FakeRmRelease);
        gFakeRmVT[3] = reinterpret_cast<void *>(&FakeRmGetResource);
        gEvents.reserve(64);
    }
};

template <class Factory>
void TestFactoryCreate(difftest::Context &ctx, uint32_t createRva, uint32_t dtorRva)
{
    auto origCreate = ctx.Original<Factory *(__cdecl *)()>(createRva);
    auto origDtor = ctx.Original<Factory *(__thiscall *)(void *, uint32_t)>(dtorRva);
    for (int i = 0; i < 4; ++i) {
        Factory *a = origCreate();
        Factory *b = Factory::Create();
        ++ctx.cases;
        if (!a || !b) {
            ctx.Fail("Create returned null (orig=%p ours=%p)", a, b);
            return;
        }
        if (!vtpair::SameBytes(a, b, sizeof(Factory)))
            ctx.Fail("Create bytes differ (mRefCount orig=%u ours=%u)", a->mRefCount, b->mRefCount);
        origDtor(a, 1);
        delete b;
    }
}

template <class Factory>
void TestFactoryDeletingDtor(difftest::Context &ctx, uint32_t dtorRva)
{
    auto origDtor = ctx.Original<Factory *(__thiscall *)(void *, uint32_t)>(dtorRva);
    for (uint32_t seed = 0; seed < 8; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            auto *obj = static_cast<Factory *>(::operator new(sizeof(Factory)));
            ::new (obj) Factory();
            obj->mRefCount = seed * 7;
            const uint32_t flags = (seed & 1) ? (1u | (seed << 24)) : (seed << 24);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            Factory *res = side == 0 ? origDtor(obj, flags) : obj->DeletingDestructor(flags);
            deletes.End();
            const bool freed = deletes.Deleted(obj);
            blobs[side].push_back(res == obj);
            blobs[side].push_back(freed);
            if (!freed) {
                uint32_t vtWord = 0;
                std::memcpy(&vtWord, obj, 4);
                const vtpair::Side vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                blobs[side].push_back(vtpair::IsTableOf(vtWord, vtSide, Factory::kVTable));
                blobs[side].push_back(obj->mRefCount);
                ::operator delete(obj, sizeof(Factory));
            }
            deletes.Release();
        }
        ++ctx.cases;
        if (blobs[0] != blobs[1]) ctx.Fail("DeletingDestructor seed %u differs", seed);
    }
}

template <class Factory>
void TestFactoryGetPrivateResource(difftest::Context &ctx, uint32_t rva, const char *expectedText)
{
    EnvScope env;
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const cGZPersistResourceKey *, uint32_t, void **, uint32_t,
                                                    uint32_t)>(rva);
    std::mt19937 rng(rva);
    const uint32_t riids[] = {1, cRZString::kGZIID_cIGZString, cGZPersistResource::kIid, 0xdeadbeefu};
    for (uint32_t seed = 0; seed < 80; ++seed) {
        cGZPersistResourceKey key{rng(), rng(), rng(), rng()};
        const uint32_t riid = riids[seed % 4];
        const uint32_t a4 = (seed % 5 == 0) ? 0u : (seed % 5 == 1) ? 1u : (rng() & 0xffu);
        const uint32_t a5 = rng();
        gRmReturnsSet = (seed % 7 != 0);
        gSetReturnsString = (seed % 5 != 0);

        uint8_t ret[2] = {};
        bool gotOut[2] = {};
        std::string text[2];
        std::vector<Event> ev[2];
        for (int side = 0; side < 2; ++side) {
            Factory factory;
            gEvents.clear();
            gSetReleased = false;
            gRmReleased = false;
            void *out = reinterpret_cast<void *>(0x11223344);
            if (side == 0)
                ret[side] = static_cast<uint8_t>(orig(&factory, &key, riid, &out, a4, a5));
            else
                ret[side] = static_cast<uint8_t>(factory.GetPrivateResource(key, riid, &out, a4, a5));
            ev[side] = gEvents;
            if (ret[side] != 0) {
                gotOut[side] = (out != nullptr && out != reinterpret_cast<void *>(0x11223344));
                if (gotOut[side]) {
                    if (riid == cRZString::kGZIID_cIGZString) {
                        auto *str = static_cast<cIGZString *>(out);
                        text[side] = str->ToChar();
                    }
                    static_cast<cIGZUnknown *>(out)->Release();
                }
            }
        }
        ++ctx.cases;
        if (ret[0] != ret[1] || gotOut[0] != gotOut[1] || text[0] != text[1] || ev[0] != ev[1]) {
            ctx.Fail("seed %u: ret (%u vs %u) gotOut (%d vs %d) text ('%s' vs '%s') ev (%zu vs %zu)", seed, ret[0],
                     ret[1], gotOut[0], gotOut[1], text[0].c_str(), text[1].c_str(), ev[0].size(), ev[1].size());
            return;
        }
        if (ret[1] != 0 && riid == cRZString::kGZIID_cIGZString && text[1] != expectedText) {
            ctx.Fail("seed %u: unexpected string '%s' (expected '%s')", seed, text[1].c_str(), expectedText);
            return;
        }
    }
}

} // namespace

DIFF_TEST(TSResourceFactoryString_Create, 0x1eb9e0)
{
    TestFactoryCreate<cTSResourceFactoryString>(ctx, 0x1eb9e0, 0x1eb1a0);
}

DIFF_TEST(TSResourceFactoryStringDescription_Create, 0x1eba10)
{
    TestFactoryCreate<cTSResourceFactoryStringDescription>(ctx, 0x1eba10, 0x1eb1d0);
}

DIFF_TEST(TSResourceFactoryString_DeletingDestructor, 0x1eb1a0)
{
    TestFactoryDeletingDtor<cTSResourceFactoryString>(ctx, 0x1eb1a0);
}

DIFF_TEST(TSResourceFactoryStringDescription_DeletingDestructor, 0x1eb1d0)
{
    TestFactoryDeletingDtor<cTSResourceFactoryStringDescription>(ctx, 0x1eb1d0);
}

DIFF_TEST(TSResourceFactoryString_GetPrivateResource, 0x1ebc00)
{
    TestFactoryGetPrivateResource<cTSResourceFactoryString>(ctx, 0x1ebc00, gStringText);
}

DIFF_TEST(TSResourceFactoryStringDescription_GetPrivateResource, 0x1ebd90)
{
    TestFactoryGetPrivateResource<cTSResourceFactoryStringDescription>(ctx, 0x1ebd90, gCommentText);
}

// Folded QueryInterface (0x1ee220, unhooked): accepts IID 1, cIGZPersistResourceFactory (0xa56b8f17),
// cITSPersistResourceFactory (0xa56b8e23).
DIFF_TEST(TSResourceFactoryString_QueryInterface, 0x1ee220)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(0x1ee220);
    const uint32_t iids[] = {0, 1, 2, 0xa56b8f17u, 0xa56b8e23u, 0xa56b8f16u, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        cTSResourceFactoryString a;
        cTSResourceFactoryString b;
        cTSResourceFactoryStringDescription c;
        void *outA = reinterpret_cast<void *>(0x5555);
        void *outB = reinterpret_cast<void *>(0x5555);
        void *outC = reinterpret_cast<void *>(0x5555);
        const uint8_t rA = static_cast<uint8_t>(orig(&a, iid, &outA));
        const uint8_t rB = b.QueryInterface(iid, &outB) ? 1u : 0u;
        const uint8_t rC = c.QueryInterface(iid, &outC) ? 1u : 0u;
        ++ctx.cases;
        const bool okOutB = (outA == &a) ? (outB == &b) : (outB == outA);
        const bool okOutC = (outA == &a) ? (outC == &c) : (outC == outA);
        if (rA != rB || rA != rC || !okOutB || !okOutC || a.mRefCount != b.mRefCount || a.mRefCount != c.mRefCount)
            ctx.Fail("QueryInterface iid 0x%08x mismatch", iid);
    }
}

// Folded Release (0x1ee2f0, unhooked): mRefCount < 2 deletes via slot 9; else decrements.
DIFF_TEST(TSResourceFactoryString_Release, 0x1ee2f0)
{
    auto origRelease = ctx.Original<uint32_t(__thiscall *)(void *)>(0x1ee2f0);
    auto origCreateStr = ctx.Original<cTSResourceFactoryString *(__cdecl *)()>(0x1eb9e0);
    auto origCreateDesc = ctx.Original<cTSResourceFactoryStringDescription *(__cdecl *)()>(0x1eba10);
    const uint32_t counts[] = {0, 1, 2, 3, 7};
    for (uint32_t c : counts) {
        // String factory
        {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                auto *obj = side == 0 ? origCreateStr() : cTSResourceFactoryString::Create();
                obj->mRefCount = c;
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const uint32_t ret = side == 0 ? origRelease(obj) : obj->Release();
                deletes.End();
                const bool freed = deletes.Deleted(obj);
                blobs[side].push_back(ret);
                blobs[side].push_back(freed);
                if (!freed) {
                    blobs[side].push_back(obj->mRefCount);
                    if (side == 0)
                        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1eb1a0)(obj, 1);
                    else
                        delete obj;
                }
                deletes.Release();
            }
            ++ctx.cases;
            if (blobs[0] != blobs[1]) ctx.Fail("String::Release count=%u differs", c);
        }
        // Description factory
        {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                auto *obj = side == 0 ? origCreateDesc() : cTSResourceFactoryStringDescription::Create();
                obj->mRefCount = c;
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const uint32_t ret = side == 0 ? origRelease(obj) : obj->Release();
                deletes.End();
                const bool freed = deletes.Deleted(obj);
                blobs[side].push_back(ret);
                blobs[side].push_back(freed);
                if (!freed) {
                    blobs[side].push_back(obj->mRefCount);
                    if (side == 0)
                        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1eb1d0)(obj, 1);
                    else
                        delete obj;
                }
                deletes.Release();
            }
            ++ctx.cases;
            if (blobs[0] != blobs[1]) ctx.Fail("Description::Release count=%u differs", c);
        }
    }
}

// Folded GetResource (0x1ebf10, unhooked): forwards directly to virtual slot 8 (GetPrivateResource).
DIFF_TEST(TSResourceFactoryString_GetResource, 0x1ebf10)
{
    EnvScope env;
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, const cGZPersistResourceKey *, uint32_t, void **, uint32_t,
                                                    uint32_t)>(0x1ebf10);
    gRmReturnsSet = true;
    gSetReturnsString = true;
    const cGZPersistResourceKey key{0x12345678, 0x1111, 0x00020005, 0};
    for (int which = 0; which < 2; ++which) {
        uint8_t ret[2] = {};
        std::string text[2];
        for (int side = 0; side < 2; ++side) {
            void *out = nullptr;
            if (which == 0) {
                auto *f = side == 0 ? ctx.Original<cTSResourceFactoryString *(__cdecl *)()>(0x1eb9e0)()
                                    : cTSResourceFactoryString::Create();
                ret[side] = static_cast<uint8_t>(side == 0 ? orig(f, &key, cRZString::kGZIID_cIGZString, &out, 1, 0)
                                                           : f->GetResource(key, cRZString::kGZIID_cIGZString, &out, 1, 0));
                if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1eb1a0)(f, 1);
                else delete f;
            } else {
                auto *f = side == 0 ? ctx.Original<cTSResourceFactoryStringDescription *(__cdecl *)()>(0x1eba10)()
                                    : cTSResourceFactoryStringDescription::Create();
                ret[side] = static_cast<uint8_t>(side == 0 ? orig(f, &key, cRZString::kGZIID_cIGZString, &out, 0, 0)
                                                           : f->GetResource(key, cRZString::kGZIID_cIGZString, &out, 0, 0));
                if (side == 0) ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x1eb1d0)(f, 1);
                else delete f;
            }
            if (out) {
                text[side] = static_cast<cIGZString *>(out)->ToChar();
                static_cast<cIGZUnknown *>(out)->Release();
            }
        }
        ++ctx.cases;
        if (ret[0] != ret[1] || text[0] != text[1])
            ctx.Fail("GetResource which=%d mismatch: ret (%u vs %u) text ('%s' vs '%s')", which, ret[0], ret[1],
                     text[0].c_str(), text[1].c_str());
    }
}
