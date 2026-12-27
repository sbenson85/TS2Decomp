// Differential tests for cTSWantSimulator bottom-up leaf helpers (lane 261221aa):
//   0x483930 WantRefList::Assign
//   0x484fe0 WantCopyMemoryNodes
//   0x4850c0 WantRefList::AssignFromMemoryNodes
//   0x485a20 MemoryList::~MemoryList
//   0x487b90 WantCompareByWeightDesc
//   0x487bc0 WantCompareByIdAsc
//   0x491e80 WantBuildInstanceParam
//   0x498d20 WantQuoteCsv
//   0x499110 WantLerpFactor
//   0x54add0 WantGetSecondaryAspiration
//   0x551220 WantMemoryStore::CollectMatchingMemories
// (0x4841d0 _Insertion_sort and 0x484a50 _Adjust_heap are pure MSVC STL internals and stay unhooked.)
//
// Narrowing (docs/verification.md):
//   - 0x483930: count < 0x40000000u (max_size throw tested on ours only; original throws into image EH).
//   - 0x484fe0: non-null first when count > 0; throw rollback tested on ours only (original unwinds into image EH).
//   - 0x4850c0: valid ring [first, last) ending at last.
//   - 0x54add0: non-null person, inventory, and matched token (unchecked in original).
//   - 0x551220: non-null wantNode, definition, param, out, and stored memory pointers (unchecked in original).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "ifaces/cITSPerson.h"
#include "rz/GameAllocator.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZString.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantSimulator.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <random>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }

void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDeleteSized(void *p, size_t size) { ::operator delete(p, size); }

template <typename T> void CheckEq(difftest::Context &ctx, const T &a, const T &b, const char *label, uint32_t c = 0)
{
    if (!(a == b)) ctx.Fail("%s mismatch (case %u)", label, c);
}

void CheckVecEq(difftest::Context &ctx, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b,
                const char *label, uint32_t c)
{
    if (a != b) {
        size_t i = 0;
        while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
        const uint32_t va = i < a.size() ? a[i] : 0xdeadbeefu;
        const uint32_t vb = i < b.size() ? b[i] : 0xdeadbeefu;
        ctx.Fail("%s mismatch (case %u, size %zu vs %zu, first diff [%zu]: 0x%x vs 0x%x)", label, c, a.size(),
                 b.size(), i, va, vb);
    }
}

void CheckI32VecEq(difftest::Context &ctx, const std::vector<int32_t> &a, const std::vector<int32_t> &b,
                   const char *label, uint32_t c)
{
    if (a != b) ctx.Fail("%s mismatch (case %u, size %zu vs %zu)", label, c, a.size(), b.size());
}

void CheckTrue(difftest::Context &ctx, bool cond, const char *label)
{
    if (!cond) ctx.Fail("%s failed", label);
}

// Wraps the cached allocator service set by svcfx::AllocatorScope to count Allocate / Free calls.
class ServiceSpyScope {
public:
    ServiceSpyScope() : realService_(ts2_rva_10c95d4), savedGuard_(ts2_rva_10c95d8)
    {
        std::memcpy(&realVt_, realService_, sizeof(realVt_));
        std::memcpy(proxyVt_, realVt_, sizeof(proxyVt_));
        proxyVt_[3] = reinterpret_cast<void *>(&SpyAlloc);
        proxyVt_[4] = reinterpret_cast<void *>(&SpyFree);
        proxyVt_[5] = reinterpret_cast<void *>(&SpyRealloc);
        void *vtPtr = proxyVt_;
        std::memcpy(proxyObj_, &vtPtr, sizeof(vtPtr));
        active_ = this;
        ts2_rva_10c95d4 = proxyObj_;
        ts2_rva_10c95d8 = INT32_MIN;
    }
    ~ServiceSpyScope()
    {
        ts2_rva_10c95d4 = realService_;
        ts2_rva_10c95d8 = savedGuard_;
        active_ = nullptr;
    }
    ServiceSpyScope(const ServiceSpyScope &) = delete;
    ServiceSpyScope &operator=(const ServiceSpyScope &) = delete;

    void ResetCounts()
    {
        allocs = 0;
        frees = 0;
        allocBytes.clear();
    }

    uint32_t allocs = 0;
    uint32_t frees = 0;
    std::vector<uint32_t> allocBytes;

private:
    static inline ServiceSpyScope *active_ = nullptr;
    void *realService_;
    int savedGuard_;
    void **realVt_ = nullptr;
    void *proxyVt_[6] = {};
    alignas(8) uint8_t proxyObj_[16] = {};

    static void *__fastcall SpyAlloc(void *, void *, uint32_t bytes)
    {
        auto *s = active_;
        ++s->allocs;
        {
            difftest::NotCounted nc;
            s->allocBytes.push_back(bytes);
        }
        return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(s->realVt_[3])(s->realService_, bytes);
    }
    static void __fastcall SpyFree(void *, void *, void *mem)
    {
        auto *s = active_;
        ++s->frees;
        reinterpret_cast<void(__thiscall *)(void *, void *)>(s->realVt_[4])(s->realService_, mem);
    }
    static void *__fastcall SpyRealloc(void *, void *, void *mem, uint32_t bytes)
    {
        auto *s = active_;
        return reinterpret_cast<void *(__thiscall *)(void *, void *, uint32_t)>(s->realVt_[5])(s->realService_, mem,
                                                                                               bytes);
    }
};

struct EventLog {
    std::vector<uint32_t> words;
    void Push(uint32_t w)
    {
        difftest::NotCounted nc;
        words.push_back(w);
    }
    void Clear() { words.clear(); }
};

EventLog *gLog = nullptr;
int32_t gThrowOnAddRefCount = -1;
int32_t gAddRefSeen = 0;

struct FakeRef {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t idVal;          // slot 24 GetId
    float weightVal;         // slot 25 GetWeight
    uint32_t transient;      // slot 28 IsTransient (with dirty upper bits)
    WantInstanceParam param; // slot 14 GetParam
    void *wantNode;          // slot 20 GetWantNode
    void *parent;            // slot 21 GetParentInstance
};

uint32_t __fastcall Ref_AddRef(FakeRef *self, void *)
{
    ++self->refs;
    if (gLog) {
        gLog->Push(0x101u);
        gLog->Push(self->id);
        gLog->Push(static_cast<uint32_t>(self->refs));
    }
    if (gThrowOnAddRefCount >= 0 && gAddRefSeen++ == gThrowOnAddRefCount) {
        throw std::runtime_error("injected AddRef throw");
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall Ref_Release(FakeRef *self, void *)
{
    --self->refs;
    if (gLog) {
        gLog->Push(0x102u);
        gLog->Push(self->id);
        gLog->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

WantInstanceParam *__fastcall Ref_GetParam(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x114u);
        gLog->Push(self->id);
    }
    return &self->param;
}

void *__fastcall Ref_GetWantNode(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x120u);
        gLog->Push(self->id);
    }
    return self->wantNode;
}

void *__fastcall Ref_GetParent(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x121u);
        gLog->Push(self->id);
    }
    return self->parent;
}

uint32_t __fastcall Ref_GetId(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x124u);
        gLog->Push(self->id);
    }
    return self->idVal;
}

float __fastcall Ref_GetWeight(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x125u);
        gLog->Push(self->id);
    }
    return self->weightVal;
}

uint32_t __fastcall Ref_IsTransient(FakeRef *self, void *)
{
    if (gLog) {
        gLog->Push(0x128u);
        gLog->Push(self->id);
        gLog->Push(self->transient & 0xffu);
    }
    return self->transient;
}

void *gRefVt[42];

struct FakeDef {
    void **vt;
    uint32_t id;
};

uint32_t __fastcall Def_GetId(FakeDef *self, void *)
{
    if (gLog) {
        gLog->Push(0x203u);
        gLog->Push(self->id);
    }
    return self->id;
}

void *gDefVt[22];

struct FakeNode {
    void **vt;
    uint32_t tag;
    FakeDef *def;
    uint32_t subjectType;
    uint32_t objectField;
    uint32_t integerField;
    uint32_t inherits; // dirty upper bytes allowed; byte 0 used
    uint32_t matchRet; // dirty upper bytes allowed; byte 0 used
    std::vector<uint32_t> matchAcceptIds;
};

void *__fastcall Node_GetDef(FakeNode *self, void *)
{
    if (gLog) {
        gLog->Push(0x314u);
        gLog->Push(self->tag);
    }
    return self->def;
}

uint32_t __fastcall Node_GetSubjectType(FakeNode *self, void *)
{
    if (gLog) {
        gLog->Push(0x315u);
        gLog->Push(self->tag);
    }
    return self->subjectType;
}

uint32_t __fastcall Node_GetObjectField(FakeNode *self, void *)
{
    if (gLog) {
        gLog->Push(0x316u);
        gLog->Push(self->tag);
    }
    return self->objectField;
}

uint32_t __fastcall Node_GetIntegerField(FakeNode *self, void *)
{
    if (gLog) {
        gLog->Push(0x317u);
        gLog->Push(self->tag);
    }
    return self->integerField;
}

uint32_t __fastcall Node_InheritsSubject(FakeNode *self, void *)
{
    if (gLog) {
        gLog->Push(0x319u);
        gLog->Push(self->tag);
    }
    return self->inherits;
}

uint32_t __fastcall Node_Matches(FakeNode *self, void *, FakeRef *inst)
{
    if (gLog) {
        gLog->Push(0x337u);
        gLog->Push(self->tag);
        gLog->Push(inst ? inst->id : 0xffffffffu);
    }
    if (inst) {
        for (uint32_t acc : self->matchAcceptIds) {
            if (acc == inst->id) return (self->matchRet & 0xffffff00u) | 1u;
        }
    }
    return self->matchRet & 0xffffff00u;
}

void *gNodeVt[38];

void InitRefVtables()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::fill(std::begin(gRefVt), std::end(gRefVt), nullptr);
    gRefVt[1] = reinterpret_cast<void *>(&Ref_AddRef);
    gRefVt[2] = reinterpret_cast<void *>(&Ref_Release);
    gRefVt[14] = reinterpret_cast<void *>(&Ref_GetParam);
    gRefVt[20] = reinterpret_cast<void *>(&Ref_GetWantNode);
    gRefVt[21] = reinterpret_cast<void *>(&Ref_GetParent);
    gRefVt[24] = reinterpret_cast<void *>(&Ref_GetId);
    gRefVt[25] = reinterpret_cast<void *>(&Ref_GetWeight);
    gRefVt[28] = reinterpret_cast<void *>(&Ref_IsTransient);

    std::fill(std::begin(gDefVt), std::end(gDefVt), nullptr);
    gDefVt[3] = reinterpret_cast<void *>(&Def_GetId);

    std::fill(std::begin(gNodeVt), std::end(gNodeVt), nullptr);
    gNodeVt[14] = reinterpret_cast<void *>(&Node_GetDef);
    gNodeVt[15] = reinterpret_cast<void *>(&Node_GetSubjectType);
    gNodeVt[16] = reinterpret_cast<void *>(&Node_GetObjectField);
    gNodeVt[17] = reinterpret_cast<void *>(&Node_GetIntegerField);
    gNodeVt[19] = reinterpret_cast<void *>(&Node_InheritsSubject);
    gNodeVt[37] = reinterpret_cast<void *>(&Node_Matches);
}

constexpr uint32_t kFakePool = 20;
FakeRef gRefs[kFakePool];

void ResetRefs(std::mt19937 &rng)
{
    InitRefVtables();
    for (uint32_t i = 0; i < kFakePool; ++i) {
        gRefs[i] = {};
        gRefs[i].vt = gRefVt;
        gRefs[i].id = i + 1;
        gRefs[i].refs = 10;
        gRefs[i].idVal = rng();
        gRefs[i].weightVal = float(int32_t(Pick(rng, 200)) - 100) / 4.0f;
        gRefs[i].transient = (rng() & 0xffffff00u) | (Chance(rng, 3) ? 1u : 0u);
    }
}

uint32_t IdOf(void *p)
{
    if (!p) return 0;
    return static_cast<FakeRef *>(p)->id;
}

std::vector<uint32_t> SnapshotList(const WantRefList &list)
{
    std::vector<uint32_t> out;
    out.push_back(list.Size());
    out.push_back(static_cast<uint32_t>(list.mEnd - list.mFirst));
    for (void **it = list.mFirst; it != list.mLast; ++it) out.push_back(IdOf(*it));
    return out;
}

std::vector<uint32_t> SnapshotMemList(const MemoryList &list)
{
    std::vector<uint32_t> out;
    out.push_back(list.size);
    for (MemoryNode *node = list.head->next; node != list.head; node = node->next) out.push_back(IdOf(node->memory));
    return out;
}

void SeedRefList(WantRefList &list, const std::vector<void *> &items, uint32_t extraCap)
{
    const uint32_t cap = static_cast<uint32_t>(items.size()) + extraCap;
    if (cap == 0) {
        list.mFirst = list.mLast = list.mEnd = nullptr;
        return;
    }
    GZServiceAllocatorBase alloc;
    uint32_t req = cap;
    void **block = static_cast<void **>(GZServiceAllocatorBase::AllocateWords(alloc, req));
    list.mFirst = block;
    list.mLast = block + items.size();
    list.mEnd = block + cap;
    for (size_t i = 0; i < items.size(); ++i) block[i] = items[i];
}

void SeedMemList(MemoryList &list, const std::vector<void *> &items)
{
    for (void *p : items) {
        MemoryNode *node = GZServiceAllocator<MemoryNode>{}.allocate(1);
        node->memory = reinterpret_cast<ifaces::cITSWantInstance *>(p);
        node->next = list.head;
        node->prev = list.head->prev;
        list.head->prev->next = node;
        list.head->prev = node;
        ++list.size;
    }
}

// ============================================================================
// Predicate for WantAdjustHeap / WantInsertionSort
// ============================================================================
bool __cdecl PredById(void *a, void *b)
{
    const uint32_t ia = a ? static_cast<FakeRef *>(a)->idVal : 0u;
    const uint32_t ib = b ? static_cast<FakeRef *>(b)->idVal : 0u;
    if (gLog) {
        gLog->Push(0x900u);
        gLog->Push(IdOf(a));
        gLog->Push(IdOf(b));
    }
    return static_cast<int32_t>(ia) < static_cast<int32_t>(ib);
}

// ============================================================================
// Fake person / inventory / token for 0x54add0
// ============================================================================
struct FakeToken {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t prop0;
};

struct FakeInventory {
    void **vt;
    FakeToken *tokens[4];
    uint32_t count;
    int32_t findIndex; // < 0 means not found
};

struct FakePerson {
    void **vt;
    FakeInventory *inv;
};

uint32_t __fastcall Tok_AddRef(FakeToken *self, void *)
{
    ++self->refs;
    if (gLog) {
        gLog->Push(0x401u);
        gLog->Push(self->id);
        gLog->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall Tok_Release(FakeToken *self, void *)
{
    --self->refs;
    if (gLog) {
        gLog->Push(0x402u);
        gLog->Push(self->id);
        gLog->Push(static_cast<uint32_t>(self->refs));
    }
    return static_cast<uint32_t>(self->refs);
}

uint32_t __fastcall Tok_GetProperty(FakeToken *self, void *, int32_t index)
{
    if (gLog) {
        gLog->Push(0x415u);
        gLog->Push(self->id);
        gLog->Push(static_cast<uint32_t>(index));
    }
    return self->prop0;
}

void **__fastcall Inv_FindToken(FakeInventory *self, void *, void **out, uint32_t guid, int32_t start,
                                uint32_t flagValue, uint32_t flagMask, uint32_t backwards, int32_t category)
{
    if (gLog) {
        gLog->Push(0x519u);
        gLog->Push(guid);
        gLog->Push(static_cast<uint32_t>(start) & 0xffffu);
        gLog->Push(flagValue & 0xffffu);
        gLog->Push(flagMask & 0xffffu);
        gLog->Push(backwards & 0xffu);
        gLog->Push(static_cast<uint32_t>(category) & 0xffffu);
    }
    if (self->findIndex >= 0 && static_cast<uint32_t>(self->findIndex) < self->count)
        *out = &self->tokens[self->findIndex];
    else
        *out = &self->tokens[self->count];
    return out;
}

void **__fastcall Inv_TokensEnd(FakeInventory *self, void *, void **out)
{
    if (gLog) gLog->Push(0x51du);
    *out = &self->tokens[self->count];
    return out;
}

FakeInventory *__fastcall Person_GetSimInventory(FakePerson *self, void *)
{
    if (gLog) gLog->Push(0x692u);
    return self->inv;
}

void *gTokVt[31];
void *gInvVt[51];
void *gPersonVt[150];

void InitInvVtables()
{
    static bool done = false;
    if (done) return;
    done = true;
    std::fill(std::begin(gTokVt), std::end(gTokVt), nullptr);
    gTokVt[1] = reinterpret_cast<void *>(&Tok_AddRef);
    gTokVt[2] = reinterpret_cast<void *>(&Tok_Release);
    gTokVt[21] = reinterpret_cast<void *>(&Tok_GetProperty);

    std::fill(std::begin(gInvVt), std::end(gInvVt), nullptr);
    gInvVt[25] = reinterpret_cast<void *>(&Inv_FindToken);
    gInvVt[29] = reinterpret_cast<void *>(&Inv_TokensEnd);

    std::fill(std::begin(gPersonVt), std::end(gPersonVt), nullptr);
    gPersonVt[146] = reinterpret_cast<void *>(&Person_GetSimInventory);
}

// ============================================================================
// Tests
// ============================================================================

DIFF_TEST(WantLeaves_RefListAssign, 0x483930)
{
    svcfx::AllocatorScope allocator;
    ServiceSpyScope spy;
    const auto orig = ctx.Original<void(__thiscall *)(WantRefList *, void **, uint32_t)>(0x483930);

    std::mt19937 rng(0x483930u);
    const uint32_t cases = 400;
    for (uint32_t c = 0; c < cases; ++c) {
        ++ctx.cases;
        const uint32_t initSize = (c < 4) ? c : Pick(rng, 9);
        const uint32_t extraCap = (c == 0) ? 0 : (Chance(rng, 3) ? 0 : Pick(rng, 8));
        const bool selfSlice = c >= 4 && initSize > 0 && Chance(rng, 4);
        const uint32_t srcOffset = selfSlice ? Pick(rng, initSize) : 0;
        const uint32_t srcCount = selfSlice ? Pick(rng, initSize - srcOffset + 1)
                                            : (c == 1 ? 0 : (c == 2 ? initSize + extraCap + 1 : Pick(rng, 14)));

        std::vector<uint32_t> initIdx(initSize);
        for (uint32_t i = 0; i < initSize; ++i) initIdx[i] = Chance(rng, 5) ? 0 : (1 + Pick(rng, kFakePool));
        std::vector<uint32_t> srcIdx(srcCount);
        if (!selfSlice) {
            for (uint32_t i = 0; i < srcCount; ++i) {
                if (Chance(rng, 5)) srcIdx[i] = 0;
                else if (initSize > 0 && Chance(rng, 3)) srcIdx[i] = initIdx[Pick(rng, initSize)];
                else srcIdx[i] = 1 + Pick(rng, kFakePool);
            }
        }

        std::vector<uint32_t> res[2], trace[2], allocBytes[2];
        std::vector<int32_t> refs[2];
        uint32_t frees[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 localRng(c + 1);
            ResetRefs(localRng);
            EventLog log;
            gLog = &log;
            std::vector<void *> initPtrs(initSize);
            for (uint32_t i = 0; i < initSize; ++i) initPtrs[i] = initIdx[i] ? &gRefs[initIdx[i] - 1] : nullptr;
            std::vector<void *> srcPtrs(srcCount);
            if (!selfSlice) {
                for (uint32_t i = 0; i < srcCount; ++i) srcPtrs[i] = srcIdx[i] ? &gRefs[srcIdx[i] - 1] : nullptr;
            }
            WantRefList list;
            SeedRefList(list, initPtrs, extraCap);
            void **from = selfSlice ? (list.mFirst + srcOffset) : srcPtrs.data();
            log.Clear();
            spy.ResetCounts();
            if (side == 0) orig(&list, from, srcCount);
            else list.Assign(from, srcCount);
            allocBytes[side] = spy.allocBytes;
            frees[side] = spy.frees;
            res[side] = SnapshotList(list);
            trace[side] = log.words;
            for (uint32_t i = 0; i < kFakePool; ++i) refs[side].push_back(gRefs[i].refs);
            gLog = nullptr;
        }
        CheckVecEq(ctx, res[0], res[1], "RefListAssign.res", c);
        CheckVecEq(ctx, trace[0], trace[1], "RefListAssign.trace", c);
        CheckVecEq(ctx, allocBytes[0], allocBytes[1], "RefListAssign.allocBytes", c);
        CheckEq(ctx, frees[0], frees[1], "RefListAssign.frees", c);
        CheckI32VecEq(ctx, refs[0], refs[1], "RefListAssign.refs", c);
    }
    // Check max_size throw (count == 0x40000000u) on ours only (original throws into image EH).
    {
        WantRefList list;
        bool threw = false;
        try {
            list.Assign(nullptr, 0x40000000u);
        } catch (const std::length_error &) {
            threw = true;
        }
        CheckTrue(ctx, threw, "RefListAssign.maxSizeThrow");
    }
    // Check CopyCountedN exception rollback on ours (original unwinds into image EH).
    {
        std::mt19937 localRng(101);
        ResetRefs(localRng);
        WantRefList list;
        void *src[3] = {&gRefs[0], &gRefs[1], &gRefs[2]};
        gAddRefSeen = 0;
        gThrowOnAddRefCount = 2;
        bool threw = false;
        try {
            list.Assign(src, 3);
        } catch (const std::runtime_error &) {
            threw = true;
        }
        gThrowOnAddRefCount = -1;
        CheckTrue(ctx, threw, "RefListAssign.rollbackThrew");
        CheckEq(ctx, gRefs[0].refs, 10, "RefListAssign.rollback0");
        CheckEq(ctx, gRefs[1].refs, 10, "RefListAssign.rollback1");
        CheckEq(ctx, gRefs[2].refs, 11, "RefListAssign.rollback2");
    }
}

DIFF_TEST(WantLeaves_CopyMemoryNodes, 0x484fe0)
{
    svcfx::AllocatorScope allocator;
    const auto orig = ctx.Original<void **(__cdecl *)(MemoryNode *, uint32_t, void **, void *)>(0x484fe0);

    std::mt19937 rng(0x484fe0u);
    for (uint32_t c = 0; c < 150; ++c) {
        ++ctx.cases;
        const uint32_t count = (c == 0) ? 0 : Pick(rng, 10);
        std::vector<uint32_t> idx(count);
        for (uint32_t i = 0; i < count; ++i) idx[i] = Chance(rng, 4) ? 0 : (1 + Pick(rng, kFakePool));

        std::vector<uint32_t> out[2], trace[2];
        std::vector<int32_t> refs[2];
        uint32_t retOff[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 localRng(c + 10);
            ResetRefs(localRng);
            EventLog log;
            gLog = &log;
            MemoryList src;
            std::vector<void *> ptrs(count);
            for (uint32_t i = 0; i < count; ++i) ptrs[i] = idx[i] ? &gRefs[idx[i] - 1] : nullptr;
            SeedMemList(src, ptrs);
            void *dest[12] = {};
            void *sentinel = reinterpret_cast<void *>(0xdeadbeefu);
            for (void *&slot : dest) slot = sentinel;
            log.Clear();
            void **ret = (side == 0) ? orig(src.head->next, count, dest, nullptr)
                                     : WantCopyMemoryNodes(src.head->next, count, dest, nullptr);
            retOff[side] = static_cast<uint32_t>(ret - dest);
            for (uint32_t i = 0; i < 12; ++i) out[side].push_back(i < count ? IdOf(dest[i]) : uint32_t(uintptr_t(dest[i])));
            trace[side] = log.words;
            for (uint32_t i = 0; i < kFakePool; ++i) refs[side].push_back(gRefs[i].refs);
            gLog = nullptr;
        }
        CheckEq(ctx, retOff[0], retOff[1], "CopyMemoryNodes.retOff", c);
        CheckVecEq(ctx, out[0], out[1], "CopyMemoryNodes.out", c);
        CheckVecEq(ctx, trace[0], trace[1], "CopyMemoryNodes.trace", c);
        CheckI32VecEq(ctx, refs[0], refs[1], "CopyMemoryNodes.refs", c);
    }
    // Exception rollback check on ours.
    {
        std::mt19937 localRng(99);
        ResetRefs(localRng);
        MemoryList src;
        SeedMemList(src, {&gRefs[0], &gRefs[1], &gRefs[2]});
        void *dest[4] = {};
        gAddRefSeen = 0;
        gThrowOnAddRefCount = 2;
        bool threw = false;
        try {
            WantCopyMemoryNodes(src.head->next, 3, dest, nullptr);
        } catch (const std::runtime_error &) {
            threw = true;
        }
        gThrowOnAddRefCount = -1;
        CheckTrue(ctx, threw, "CopyMemoryNodes.rollbackThrew");
        CheckEq(ctx, gRefs[0].refs, 10, "CopyMemoryNodes.rollback0");
        CheckEq(ctx, gRefs[1].refs, 10, "CopyMemoryNodes.rollback1");
        CheckEq(ctx, gRefs[2].refs, 11, "CopyMemoryNodes.rollback2");
    }
}

DIFF_TEST(WantLeaves_RefListAssignFromMemoryNodes, 0x4850c0)
{
    svcfx::AllocatorScope allocator;
    ServiceSpyScope spy;
    const auto orig = ctx.Original<void(__thiscall *)(WantRefList *, MemoryNode *, MemoryNode *)>(0x4850c0);

    std::mt19937 rng(0x4850c0u);
    for (uint32_t c = 0; c < 300; ++c) {
        ++ctx.cases;
        const uint32_t initSize = (c < 3) ? c : Pick(rng, 8);
        const uint32_t extraCap = Chance(rng, 3) ? 0 : Pick(rng, 8);
        const uint32_t srcCount = (c == 0) ? 0 : (c == 1 ? initSize + extraCap + 1 : Pick(rng, 12));

        std::vector<uint32_t> initIdx(initSize), srcIdx(srcCount);
        for (uint32_t i = 0; i < initSize; ++i) initIdx[i] = Chance(rng, 5) ? 0 : (1 + Pick(rng, kFakePool));
        for (uint32_t i = 0; i < srcCount; ++i) {
            if (Chance(rng, 5)) srcIdx[i] = 0;
            else if (initSize > 0 && Chance(rng, 3)) srcIdx[i] = initIdx[Pick(rng, initSize)];
            else srcIdx[i] = 1 + Pick(rng, kFakePool);
        }

        std::vector<uint32_t> res[2], trace[2], allocBytes[2];
        std::vector<int32_t> refs[2];
        uint32_t frees[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 localRng(c + 20);
            ResetRefs(localRng);
            EventLog log;
            gLog = &log;
            std::vector<void *> initPtrs(initSize), srcPtrs(srcCount);
            for (uint32_t i = 0; i < initSize; ++i) initPtrs[i] = initIdx[i] ? &gRefs[initIdx[i] - 1] : nullptr;
            for (uint32_t i = 0; i < srcCount; ++i) srcPtrs[i] = srcIdx[i] ? &gRefs[srcIdx[i] - 1] : nullptr;
            WantRefList list;
            SeedRefList(list, initPtrs, extraCap);
            MemoryList mem;
            SeedMemList(mem, srcPtrs);
            log.Clear();
            spy.ResetCounts();
            if (side == 0) orig(&list, mem.head->next, mem.head);
            else list.AssignFromMemoryNodes(mem.head->next, mem.head);
            allocBytes[side] = spy.allocBytes;
            frees[side] = spy.frees;
            res[side] = SnapshotList(list);
            trace[side] = log.words;
            for (uint32_t i = 0; i < kFakePool; ++i) refs[side].push_back(gRefs[i].refs);
            gLog = nullptr;
        }
        CheckVecEq(ctx, res[0], res[1], "AssignFromMemoryNodes.res", c);
        CheckVecEq(ctx, trace[0], trace[1], "AssignFromMemoryNodes.trace", c);
        CheckVecEq(ctx, allocBytes[0], allocBytes[1], "AssignFromMemoryNodes.allocBytes", c);
        CheckEq(ctx, frees[0], frees[1], "AssignFromMemoryNodes.frees", c);
        CheckI32VecEq(ctx, refs[0], refs[1], "AssignFromMemoryNodes.refs", c);
    }
}

DIFF_TEST(WantLeaves_MemoryListDestruct, 0x485a20)
{
    svcfx::AllocatorScope allocator;
    ServiceSpyScope spy;
    const auto orig = ctx.Original<void(__thiscall *)(MemoryList *)>(0x485a20);

    std::mt19937 rng(0x485a20u);
    for (uint32_t c = 0; c < 120; ++c) {
        ++ctx.cases;
        const uint32_t count = (c == 0) ? 0 : (c == 1 ? 1 : Pick(rng, 10));
        std::vector<uint32_t> idx(count);
        for (uint32_t i = 0; i < count; ++i) idx[i] = Chance(rng, 4) ? 0 : (1 + Pick(rng, kFakePool));

        std::vector<uint32_t> trace[2];
        std::vector<int32_t> refs[2];
        uint32_t freedCount[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::mt19937 localRng(c + 30);
            ResetRefs(localRng);
            EventLog log;
            gLog = &log;
            MemoryList mem;
            std::vector<void *> ptrs(count);
            for (uint32_t i = 0; i < count; ++i) ptrs[i] = idx[i] ? &gRefs[idx[i] - 1] : nullptr;
            SeedMemList(mem, ptrs);
            log.Clear();
            spy.ResetCounts();
            if (side == 0) orig(&mem);
            else mem.~MemoryList();
            freedCount[side] = spy.frees;
            // Rebuild an empty head so ~MemoryList on scope exit does not double-free.
            mem.head = GZServiceAllocator<MemoryNode>{}.allocate(1);
            mem.head->next = mem.head->prev = mem.head;
            mem.size = 0;
            trace[side] = log.words;
            for (uint32_t i = 0; i < kFakePool; ++i) refs[side].push_back(gRefs[i].refs);
            gLog = nullptr;
        }
        CheckEq(ctx, freedCount[0], freedCount[1], "MemoryListDestruct.freedCount", c);
        CheckEq(ctx, freedCount[1], count + 1, "MemoryListDestruct.freedExact", c);
        CheckVecEq(ctx, trace[0], trace[1], "MemoryListDestruct.trace", c);
        CheckI32VecEq(ctx, refs[0], refs[1], "MemoryListDestruct.refs", c);
    }
}

DIFF_TEST(WantLeaves_Comparators, 0x487bc0)
{
    const auto origId = ctx.Original<bool(__cdecl *)(cITSWantInstance *, cITSWantInstance *)>(0x487bc0);
    const auto origW = ctx.Original<bool(__cdecl *)(cITSWantInstance *, cITSWantInstance *)>(0x487b90);
    InitRefVtables();

    const uint32_t idVals[] = {0u, 1u, 0x7ffffffeu, 0x7fffffffu, 0x80000000u, 0x80000001u, 0xffffffffu, 42u};
    for (uint32_t aVal : idVals) {
        for (uint32_t bVal : idVals) {
            ++ctx.cases;
            FakeRef a = {gRefVt, 1, 1, aVal, 0.0f, 0, {}, nullptr, nullptr};
            FakeRef b = {gRefVt, 2, 1, bVal, 0.0f, 0, {}, nullptr, nullptr};
            EventLog log[2];
            bool r[2];
            for (int side = 0; side < 2; ++side) {
                gLog = &log[side];
                auto *pa = reinterpret_cast<cITSWantInstance *>(&a);
                auto *pb = reinterpret_cast<cITSWantInstance *>(&b);
                r[side] = (side == 0) ? origId(pa, pb) : WantCompareByIdAsc(pa, pb);
                gLog = nullptr;
            }
            CheckEq(ctx, r[0], r[1], "CompareByIdAsc.ret", uint32_t(ctx.cases));
            CheckVecEq(ctx, log[0].words, log[1].words, "CompareByIdAsc.trace", uint32_t(ctx.cases));
        }
    }

    const float weights[] = {
        -std::numeric_limits<float>::infinity(),
        -10.5f,
        -0.0f,
        +0.0f,
        std::numeric_limits<float>::denorm_min(),
        1.25f,
        10.5f,
        std::numeric_limits<float>::infinity(),
        std::numeric_limits<float>::quiet_NaN(),
    };
    for (float wa : weights) {
        for (float wb : weights) {
            ++ctx.cases;
            FakeRef a = {gRefVt, 1, 1, 0, wa, 0, {}, nullptr, nullptr};
            FakeRef b = {gRefVt, 2, 1, 0, wb, 0, {}, nullptr, nullptr};
            EventLog log[2];
            bool r[2];
            for (int side = 0; side < 2; ++side) {
                gLog = &log[side];
                auto *pa = reinterpret_cast<cITSWantInstance *>(&a);
                auto *pb = reinterpret_cast<cITSWantInstance *>(&b);
                r[side] = (side == 0) ? origW(pa, pb) : WantCompareByWeightDesc(pa, pb);
                gLog = nullptr;
            }
            CheckEq(ctx, r[0], r[1], "CompareByWeightDesc.ret", uint32_t(ctx.cases));
            CheckVecEq(ctx, log[0].words, log[1].words, "CompareByWeightDesc.trace", uint32_t(ctx.cases));
        }
    }
}

DIFF_TEST(WantLeaves_QuoteCsv, 0x498d20)
{
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig = ctx.Original<cRZString *(__cdecl *)(cRZString *, const cRZString *)>(0x498d20);

    std::vector<std::string> inputs = {
        "",
        "a",
        "\"",
        "\"\"",
        "hello",
        "\"hello",
        "hello\"",
        "a\"b\"c",
        "123456789012345",
        "1234567890123456",
        "12345678901234\"",
        "\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"\"",
        std::string(60, 'x') + "\"" + std::string(20, 'y'),
        "comma,separated\"with\nnewline",
    };
    std::mt19937 rng(0x498d20u);
    for (int i = 0; i < 150; ++i) {
        const size_t len = Pick(rng, 40);
        std::string s;
        s.reserve(len);
        const char alphabet[] = "ab\" ,;\n";
        for (size_t j = 0; j < len; ++j) s.push_back(alphabet[Pick(rng, sizeof(alphabet) - 1)]);
        inputs.push_back(std::move(s));
    }

    for (uint32_t i = 0; i < inputs.size(); ++i) {
        ++ctx.cases;
        cRZString in(inputs[i]);
        std::string outText[2];
        uint32_t outRef[2] = {};
        bool samePtr[2] = {};
        bool vtOk[2] = {};
        for (int side = 0; side < 2; ++side) {
            alignas(4) unsigned char raw[sizeof(cRZString)];
            std::memset(raw, 0xa5, sizeof(raw));
            auto *out = reinterpret_cast<cRZString *>(raw);
            cRZString *ret = (side == 0) ? orig(out, &in) : WantQuoteCsv(out, &in);
            samePtr[side] = (ret == out);
            outText[side] = out->mString;
            outRef[side] = out->mRefCount;
            vtOk[side] = (out->VTableWordForBuilders() == (side == 0 ? cRZString::GameVTable() : cRZString::OwnVTable()));
            out->Destruct();
        }
        CheckEq(ctx, samePtr[0], true, "QuoteCsv.samePtr0", i);
        CheckEq(ctx, samePtr[1], true, "QuoteCsv.samePtr1", i);
        CheckEq(ctx, outText[0], outText[1], "QuoteCsv.text", i);
        CheckEq(ctx, outRef[0], outRef[1], "QuoteCsv.ref", i);
        CheckTrue(ctx, vtOk[0], "QuoteCsv.vt0");
        CheckTrue(ctx, vtOk[1], "QuoteCsv.vt1");
    }
}

DIFF_TEST(WantLeaves_LerpFactor, 0x499110)
{
    const auto orig = ctx.Original<float(__cdecl *)(int32_t, int32_t, int32_t)>(0x499110);

    const int32_t vals[] = {
        (std::numeric_limits<int32_t>::min)(),
        -1000, -1, 0, 1, 5, 10, 1000,
        (std::numeric_limits<int32_t>::max)(),
    };
    for (int32_t mn : vals) {
        for (int32_t mx : vals) {
            for (int32_t v : vals) {
                ++ctx.cases;
                const float r0 = orig(mn, mx, v);
                const float r1 = WantLerpFactor(mn, mx, v);
                CheckEq(ctx, std::bit_cast<uint32_t>(r0), std::bit_cast<uint32_t>(r1), "LerpFactor.grid",
                        uint32_t(ctx.cases));
            }
        }
    }
    std::mt19937 rng(0x499110u);
    for (int i = 0; i < 400; ++i) {
        ++ctx.cases;
        const int32_t mn = static_cast<int32_t>(rng());
        const int32_t mx = static_cast<int32_t>(rng());
        const int32_t v = static_cast<int32_t>(rng());
        CheckEq(ctx, std::bit_cast<uint32_t>(orig(mn, mx, v)), std::bit_cast<uint32_t>(WantLerpFactor(mn, mx, v)),
                "LerpFactor.rand", uint32_t(i));
    }
}

DIFF_TEST(WantLeaves_GetSecondaryAspiration, 0x54add0)
{
    const auto orig = ctx.Original<int16_t(__cdecl *)(ifaces::cITSPerson *)>(0x54add0);
    InitInvVtables();

    const uint32_t props[] = {0u, 1u, 2u, 4u, 16u, 32u, 64u, 128u, 256u, 0x7fffu, 0x8000u, 0xffffu};
    std::mt19937 rng(0x54add0u);
    for (uint32_t i = 0; i < 60; ++i) {
        ++ctx.cases;
        const bool found = (i == 0) ? false : (i == 1 ? true : !Chance(rng, 3));
        const uint32_t propVal = (rng() & 0xffff0000u) | props[i % (sizeof(props) / sizeof(props[0]))];
        int16_t ret[2] = {};
        std::vector<uint32_t> trace[2];
        int32_t refs[2] = {};
        for (int side = 0; side < 2; ++side) {
            FakeToken tok = {gTokVt, 7, 5, propVal};
            FakeInventory inv = {gInvVt, {&tok, nullptr, nullptr, nullptr}, 1, found ? 0 : -1};
            FakePerson person = {gPersonVt, &inv};
            EventLog log;
            gLog = &log;
            auto *p = reinterpret_cast<ifaces::cITSPerson *>(&person);
            ret[side] = (side == 0) ? orig(p) : WantGetSecondaryAspiration(p);
            gLog = nullptr;
            trace[side] = log.words;
            refs[side] = tok.refs;
        }
        CheckEq(ctx, ret[0], ret[1], "SecondaryAspiration.ret", i);
        CheckVecEq(ctx, trace[0], trace[1], "SecondaryAspiration.trace", i);
        CheckEq(ctx, refs[0], refs[1], "SecondaryAspiration.refs", i);
    }
}

DIFF_TEST(WantLeaves_CollectMatchingMemories, 0x551220)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch patchNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch patchDel{0x824624, shape::CodeOf(&GameDeleteSized)};
    const auto orig =
        ctx.Original<void(__thiscall *)(WantMemoryStore *, cITSWantNode *, const WantInstanceParam *, MemoryList *)>(
            0x551220);

    std::mt19937 rng(0x551220u);
    for (uint32_t c = 0; c < 400; ++c) {
        ++ctx.cases;
        const uint32_t queryGuid = 0x100u + Pick(rng, 4);
        const bool seedQuery = (c < 4) ? true : !Chance(rng, 5);
        const uint32_t memCount = (c == 0) ? 0 : Pick(rng, 9);
        const uint32_t paramKind = (c == 1) ? 2u : Pick(rng, 5);
        const uint32_t paramValue = (c == 1) ? 10u : (Chance(rng, 3) ? 0u : (10u + Pick(rng, 3)));
        WantInstanceParam queryParam = {paramKind, paramValue, 0, 0};

        struct MemSpec {
            uint32_t refIdx;
            uint32_t transient;
            uint32_t kind;
            uint32_t value;
            bool match;
        };
        std::vector<MemSpec> specs(memCount);
        for (uint32_t i = 0; i < memCount; ++i) {
            specs[i].refIdx = 1 + Pick(rng, kFakePool);
            specs[i].transient = (rng() & 0xffffff00u) | (Chance(rng, 4) ? 1u : 0u);
            specs[i].kind = Chance(rng, 2) ? paramKind : Pick(rng, 5);
            specs[i].value = (c == 1 && i == 0) ? 0u
                                                : (Chance(rng, 3) ? 0u
                                                                  : (Chance(rng, 2) ? paramValue : (10u + Pick(rng, 3))));
            specs[i].match = (c == 1) ? true : !Chance(rng, 4);
        }
        const uint32_t preOutCount = Chance(rng, 3) ? Pick(rng, 3) : 0;

        std::vector<uint32_t> outSnap[2], storeKeys[2], trace[2];
        std::vector<int32_t> refs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 localRng(c + 40);
            ResetRefs(localRng);
            EventLog log;
            gLog = &log;

            FakeDef def = {gDefVt, queryGuid};
            FakeNode node = {gNodeVt, 1, &def, 0, 0, 0, 0, rng() & 0xffffff00u, {}};
            for (const auto &s : specs) {
                gRefs[s.refIdx - 1].transient = s.transient;
                gRefs[s.refIdx - 1].param = {s.kind, s.value, 0, 0};
                if (s.match) node.matchAcceptIds.push_back(s.refIdx);
            }

            alignas(WantMemoryStore) unsigned char storeRaw[sizeof(WantMemoryStore)];
            auto &store = *reinterpret_cast<WantMemoryStore *>(storeRaw);
            store.Construct();
            if (seedQuery) {
                MemoryList &bucket = store.byGuid[queryGuid];
                std::vector<void *> ptrs;
                for (const auto &s : specs) ptrs.push_back(&gRefs[s.refIdx - 1]);
                SeedMemList(bucket, ptrs);
            }
            MemoryList out;
            std::vector<void *> pre;
            for (uint32_t i = 0; i < preOutCount; ++i) pre.push_back(&gRefs[i % kFakePool]);
            SeedMemList(out, pre);

            log.Clear();
            auto *wn = reinterpret_cast<cITSWantNode *>(&node);
            if (side == 0) orig(&store, wn, &queryParam, &out);
            else store.CollectMatchingMemories(wn, &queryParam, &out);

            outSnap[side] = SnapshotMemList(out);
            for (const auto &kv : store.byGuid) {
                storeKeys[side].push_back(kv.first);
                storeKeys[side].push_back(kv.second.size);
            }
            trace[side] = log.words;
            for (uint32_t i = 0; i < kFakePool; ++i) refs[side].push_back(gRefs[i].refs);
            gLog = nullptr;
            store.Destruct();
        }
        CheckVecEq(ctx, outSnap[0], outSnap[1], "CollectMatchingMemories.out", c);
        CheckVecEq(ctx, storeKeys[0], storeKeys[1], "CollectMatchingMemories.store", c);
        CheckVecEq(ctx, trace[0], trace[1], "CollectMatchingMemories.trace", c);
        CheckI32VecEq(ctx, refs[0], refs[1], "CollectMatchingMemories.refs", c);
    }
}

DIFF_TEST(WantLeaves_BuildInstanceParam, 0x491e80)
{
    const auto orig =
        ctx.Original<WantInstanceParam *(__stdcall *)(WantInstanceParam *, cITSWantInstance *, cITSWantNode *)>(
            0x491e80);
    InitRefVtables();

    std::mt19937 rng(0x491e80u);
    const uint32_t kinds[] = {0, 1, 2, 3, 4, 5, 6, 7, 0xffffffffu};
    for (uint32_t c = 0; c < 450; ++c) {
        ++ctx.cases;
        const uint32_t kind = (c < 9) ? kinds[c] : kinds[Pick(rng, sizeof(kinds) / sizeof(kinds[0]))];
        const uint32_t inherits = (rng() & 0xffffff00u) | (Chance(rng, 4) ? 0u : 1u);
        const uint32_t objField = Chance(rng, 3) ? 0u : (Chance(rng, 5) ? 0x10000u : rng());
        const uint32_t intField = Chance(rng, 3) ? 0u : (Chance(rng, 5) ? 0x10000u : rng());
        const uint32_t chainLen = Pick(rng, 4);

        struct AncSpec {
            uint32_t kind;
            uint32_t value;
            uint32_t nodeSubject;
            uint32_t nodeObj;
        };
        std::vector<AncSpec> chain(chainLen);
        for (uint32_t i = 0; i < chainLen; ++i) {
            chain[i].kind = Chance(rng, 2) ? kind : Pick(rng, 8);
            chain[i].value = Chance(rng, 4) ? 0u : rng();
            chain[i].nodeSubject = Chance(rng, 2) ? kind : Pick(rng, 8);
            chain[i].nodeObj = rng();
        }
        const uint16_t sentinelPad = static_cast<uint16_t>(rng());

        uint32_t outWords[2][3] = {};
        std::vector<uint32_t> trace[2];
        bool sameRet[2] = {};
        for (int side = 0; side < 2; ++side) {
            FakeNode nodes[4];
            FakeRef insts[4];
            for (uint32_t i = 0; i < chainLen; ++i) {
                nodes[i] = {gNodeVt, 10 + i, nullptr, chain[i].nodeSubject, chain[i].nodeObj, 0, 0, 0, {}};
                insts[i] = {gRefVt, 1 + i, 1, 0, 0.0f, 0, {chain[i].kind, chain[i].value, 0, 0}, &nodes[i],
                            (i + 1 < chainLen) ? &insts[i + 1] : nullptr};
            }
            FakeNode leaf = {gNodeVt, 99, nullptr, kind, objField, intField, inherits, 0, {}};
            WantInstanceParam out = {0x11111111u, 0x22222222u, 0x3333, sentinelPad};
            EventLog log;
            gLog = &log;
            auto *parent = chainLen ? reinterpret_cast<cITSWantInstance *>(&insts[0]) : nullptr;
            auto *wn = reinterpret_cast<cITSWantNode *>(&leaf);
            WantInstanceParam *ret = (side == 0) ? orig(&out, parent, wn) : WantBuildInstanceParam(&out, parent, wn);
            gLog = nullptr;
            sameRet[side] = (ret == &out);
            std::memcpy(outWords[side], &out, sizeof(out));
            trace[side] = log.words;
        }
        // The original calls pure getters GetParam() (0x114) / GetWantNode() (0x120) / GetSubjectType() (0x315)
        // multiple times on the same matched ancestor; collapse those redundant consecutive reads.
        auto collapsePureGetters = [](const std::vector<uint32_t> &in) {
            std::vector<uint32_t> out;
            for (size_t i = 0; i + 1 < in.size(); i += 2) {
                const uint32_t op = in[i];
                const uint32_t arg = in[i + 1];
                if (op == 0x114u && out.size() >= 2 && out[out.size() - 2] == op && out[out.size() - 1] == arg) {
                    continue;
                }
                if (op == 0x120u && out.size() >= 4 && out[out.size() - 4] == 0x120u &&
                    out[out.size() - 3] == arg && out[out.size() - 2] == 0x315u) {
                    if (i + 3 < in.size() && in[i + 2] == 0x315u && in[i + 3] == out[out.size() - 1]) {
                        i += 2;
                    }
                    continue;
                }
                out.push_back(op);
                out.push_back(arg);
            }
            return out;
        };
        CheckEq(ctx, sameRet[0], true, "BuildInstanceParam.sameRet0", c);
        CheckEq(ctx, sameRet[1], true, "BuildInstanceParam.sameRet1", c);
        CheckEq(ctx, outWords[0][0], outWords[1][0], "BuildInstanceParam.w0", c);
        CheckEq(ctx, outWords[0][1], outWords[1][1], "BuildInstanceParam.w1", c);
        CheckEq(ctx, outWords[0][2], outWords[1][2], "BuildInstanceParam.w2", c);
        CheckVecEq(ctx, collapsePureGetters(trace[0]), collapsePureGetters(trace[1]), "BuildInstanceParam.trace", c);
    }
}

} // namespace
