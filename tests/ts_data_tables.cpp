// Differential tests for cTSDataTables and DataTableValue (src/ts/cTSDataTables.*, src/ts/DataTableValue.*): a neighbour's data
// tables, all three faces (cITSDataTables +0, cIGZSerializable +4, cRZUnknown +8).
//
// Standalone shape (docs/standalone-shape.md): the original side's object is built by the original factory 0xb62a80 (game
// vtables) and driven through its own vtables; ours is built by our Create and driven through ours. The vtable words are the
// only bytes that differ by design (PushVTableWords). The value tests build values on the stack: the original side calls the
// old RVAs, ours the adapters the hooks install.
//
// Fakes (Globals): the allocator service (map and vector memory), a common system whose string pool is a deterministic
// pool (the text buffers come from one static arena, so a pooled pointer, which is a key's hash, is the same on both sides),
// and the 0x20-byte block pool at 0x10fc590 (the nested tables) on real 4 KB pages. A run compares every result, the object's
// words, the tables in iteration order (bucket counts too: they are the STL policy the original compiled in), the pool's
// event log, the stream words a Write records and what a Read does with a scripted stream.
#include "game_allocator.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZFixedAllocator.h"
#include "rz/RZFastFixedAllocators.h"
#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"
#include "ts/cTSDataTables.h"

#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {

using Blob = std::vector<uint32_t>;
using Tables = cTSDataTables;
using V = DataTableValue;
using VA = DataTableValueAdapters;
using datatables::kSerialFace;
using datatables::kRZUnknownFaceOffset;

enum : uint32_t { evIntern = 1, evRelease, evAlloc, evFree, evNewPage, evFreePage };

Blob gEv;
void Ev(std::initializer_list<uint32_t> words) { gEv.insert(gEv.end(), words); }

const char *const kVocab[8] = {"alpha", "beta", "gamma", "delta", "", "a rather longer table name", "x", "Y"};

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; s && *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- the object ----
Tables *MakeSide(difftest::Context &ctx, int side)
{
    return side == 0 ? ctx.Original<Tables *(__cdecl *)()>(0xb62a80)() : Tables::Create();
}

template <class R, class... A> R CallSlot(const void *face, int slot, A... args)
{
    using Fn = R(__thiscall *)(const void *, A...);
    return (*static_cast<Fn *const *>(face))[slot](face, args...);
}

struct OurVTables {
    const void *face[3];
};
OurVTables OursFromCreate()
{
    Tables *o = Tables::Create();
    OurVTables v;
    std::memcpy(v.face, o, sizeof(v.face));
    delete o;
    return v;
}
constexpr uint32_t kOriginalVTables[3] = {Tables::kOriginalVTable, Tables::kOriginalSerialVTable, Tables::kOriginalUnknownVTable};
void PushVTableWords(Blob &b, difftest::Context &ctx, int side, const uint32_t *words)
{
    const OurVTables ours = OursFromCreate();
    for (int i = 0; i < 3; ++i) {
        const uint32_t game = uint32_t(uintptr_t(ctx.image.At<void>(kOriginalVTables[i])));
        const uint32_t want = side == 0 ? game : uint32_t(uintptr_t(ours.face[i]));
        b.push_back(words[i] == want && uint32_t(uintptr_t(ours.face[i])) != game);
    }
}

void Same(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    std::string wa, wb;
    for (size_t k = i > 90 ? i - 90 : 0; k < i + 24; ++k) {
        char t[16];
        snprintf(t, sizeof t, "%x ", k < a.size() ? a[k] : 0xeeeeeeeeu);
        wa += t;
        snprintf(t, sizeof t, "%x ", k < b.size() ? b[k] : 0xeeeeeeeeu);
        wb += t;
    }
    ctx.Fail("%s seed %u: differ at word %u (sizes %u/%u): %08x vs %08x | %s| %s", what, seed, unsigned(i), unsigned(a.size()), unsigned(b.size()),
             i < a.size() ? a[i] : 0, i < b.size() ? b[i] : 0, wa.c_str(), wb.c_str());
}

// ---- the allocator service ----
struct AllocService {
    void **vt;
} gAlloc;
void *gAllocVT[8];
void *__fastcall AllocAlloc(AllocService *, void *, uint32_t bytes) { return RZMemory::Malloc(bytes); }
void __fastcall AllocFree(AllocService *, void *, void *block)
{
    if (block) RZMemory::Free(block);
}

// ---- the string pool: deterministic pointers, counted ----
struct PoolEntry {
    const char *text;
    int32_t refs;
};
struct FakePool {
    void **vt;
} gPool;
void *gPoolVT[12];
alignas(16) char gArena[1 << 14];
size_t gArenaUsed;
std::map<std::string, PoolEntry> gEntries;
const char *__fastcall PoolIntern(FakePool *, void *, const char *text)
{
    auto it = gEntries.find(text);
    if (it == gEntries.end()) {
        const size_t n = std::strlen(text) + 1;
        char *buf = gArena + gArenaUsed;
        gArenaUsed += (n + 15) & ~size_t(15);
        std::memcpy(buf, text, n);
        it = gEntries.emplace(text, PoolEntry{buf, 0}).first;
    }
    ++it->second.refs;
    Ev({evIntern, TextHash(text), uint32_t(it->second.text - gArena), uint32_t(it->second.refs)});
    return it->second.text;
}
void __fastcall PoolRelease(FakePool *, void *, const char *pooled)
{
    for (auto &e : gEntries) {
        if (e.second.text == pooled) {
            --e.second.refs;
            Ev({evRelease, TextHash(pooled), uint32_t(pooled - gArena), uint32_t(e.second.refs)});
            return;
        }
    }
    Ev({evRelease, 0xbad0bad0u});
}
int32_t PoolRefs()
{
    int32_t n = 0;
    for (auto &e : gEntries) n += e.second.refs;
    return n;
}
void ResetPool()
{
    gEntries.clear();
    gArenaUsed = 0;
    std::memset(gArena, 0, sizeof(gArena));
}

struct FakeCommon {
    void **vt;
} gCommon;
void *gCommonVT[40];

// ---- the block pool at 0x10fc590 on real pages ----
constexpr uint32_t kPageSize = rz::cRZFastFixedAllocator2<0x20>::kPageSize;
constexpr uint32_t kBlocks = rz::cRZFastFixedAllocator2<0x20>::kBlocks;
constexpr uint32_t kHeader = rz::cRZFastFixedAllocator2<0x20>::kHeader;
constexpr uint32_t kMaxPages = 16;
void *gPages[kMaxPages];
uint32_t gNextPage;
RZFixedPage *PreparePage(uint32_t idx)
{
    auto *page = static_cast<RZFixedPage *>(gPages[idx]);
    std::memset(page, 0xc5, kPageSize);
    page->next = page;
    page->prev = page;
    page->used = 0;
    void *head = nullptr;
    for (int i = int(kBlocks) - 1; i >= 0; --i) {
        auto *blk = reinterpret_cast<uint8_t *>(page) + kHeader + i * 0x20;
        std::memcpy(blk, &head, sizeof(head));
        head = blk;
    }
    page->freeList = head;
    return page;
}
RZFixedPage *__fastcall FakeNewPage(void *)
{
    Ev({evNewPage});
    return PreparePage(gNextPage++ % kMaxPages);
}
void __fastcall FakeFreePage(void *, void *, RZFixedPage *) { Ev({evFreePage}); }
void *__fastcall BlockAlloc(void *self) { return static_cast<rz::cRZFastFixedAllocator2Common *>(self)->cRZFastFixedAllocator2Common::Alloc(); }
void __fastcall BlockFree(void *self, void *, void *block)
{
    static_cast<rz::cRZFastFixedAllocator2<0x20> *>(self)->cRZFastFixedAllocator2<0x20>::Free(block);
}
void *gBlockVT[4] = {reinterpret_cast<void *>(&BlockAlloc), reinterpret_cast<void *>(&BlockFree), reinterpret_cast<void *>(&FakeNewPage),
                     reinterpret_cast<void *>(&FakeFreePage)};

void SetupBlocks(difftest::Context &ctx)
{
    gNextPage = 0;
    *ctx.image.At<void *>(0x10fc590) = gBlockVT;
    auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(0x10fc590);
    pool->mCurrent = PreparePage(gNextPage++);
    pool->mFull = nullptr;
}
// Blocks in use across both rings.
uint32_t BlocksInUse(difftest::Context &)
{
    auto *pool = GameAddress<rz::cRZFastFixedAllocator2Common>(0x10fc590);
    uint32_t n = 0;
    for (RZFixedPage *ring : {pool->mCurrent, pool->mFull}) {
        if (!ring) continue;
        RZFixedPage *p = ring;
        do {
            n += p->used & 0x3fffffffu;
            p = p->next;
        } while (p != ring);
    }
    return n;
}

struct Globals {
    difftest::Context &ctx;
    uint32_t savedAlloc, savedGuard, savedCommon, savedPoolCache, savedPoolGuard, savedPoolVt;
    uint32_t savedPoolWords[2];
    bool builtAllocator = false;
    explicit Globals(difftest::Context &c) : ctx(c)
    {
        savedAlloc = *ctx.image.At<uint32_t>(0x10c95d4);
        savedGuard = *ctx.image.At<uint32_t>(0x10c95d8);
        savedCommon = *ctx.image.At<uint32_t>(0x10faf64);
        savedPoolCache = *ctx.image.At<uint32_t>(0x10fc59c);
        savedPoolGuard = *ctx.image.At<uint32_t>(0x10fc5a0);
        savedPoolVt = *ctx.image.At<uint32_t>(0x10fc590);
        savedPoolWords[0] = *ctx.image.At<uint32_t>(0x10fc594);
        savedPoolWords[1] = *ctx.image.At<uint32_t>(0x10fc598);
        auto *ga = GameAddress<GeneralAllocator>(0x10cb098);
        const auto *bytes = reinterpret_cast<const uint8_t *>(ga);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && bytes[i] == 0;
        if (zero) ga->Construct(nullptr, 0, 0, 0, nullptr, nullptr), builtAllocator = true;
        gAllocVT[3] = reinterpret_cast<void *>(&AllocAlloc);
        gAllocVT[4] = reinterpret_cast<void *>(&AllocFree);
        gAlloc.vt = gAllocVT;
        *ctx.image.At<void *>(0x10c95d4) = &gAlloc;
        *ctx.image.At<int32_t>(0x10c95d8) = INT32_MIN;
        gPoolVT[6] = reinterpret_cast<void *>(&PoolIntern);
        gPoolVT[7] = reinterpret_cast<void *>(&PoolRelease);
        gPool.vt = gPoolVT;
        gCommonVT[20] = &gPool;
        // The common system's slot 20 is a method: a function returning the pool.
        gCommonVT[20] = reinterpret_cast<void *>(&Globals::GetPool);
        gCommon.vt = gCommonVT;
        *ctx.image.At<void *>(0x10faf64) = &gCommon;
        *ctx.image.At<void *>(0x10fc59c) = &gPool; // the original's cached pool pointer, guard set
        *ctx.image.At<int32_t>(0x10fc5a0) = INT32_MIN;
        for (auto &p : gPages) p = VirtualAlloc(nullptr, kPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        SetupBlocks(ctx);
        ResetPool();
    }
    static void *__fastcall GetPool(FakeCommon *, void *) { return &gPool; }
    ~Globals()
    {
        *ctx.image.At<uint32_t>(0x10c95d4) = savedAlloc;
        *ctx.image.At<uint32_t>(0x10c95d8) = savedGuard;
        *ctx.image.At<uint32_t>(0x10faf64) = savedCommon;
        *ctx.image.At<uint32_t>(0x10fc59c) = savedPoolCache;
        *ctx.image.At<uint32_t>(0x10fc5a0) = savedPoolGuard;
        *ctx.image.At<uint32_t>(0x10fc590) = savedPoolVt;
        *ctx.image.At<uint32_t>(0x10fc594) = savedPoolWords[0];
        *ctx.image.At<uint32_t>(0x10fc598) = savedPoolWords[1];
        for (auto &p : gPages) {
            if (p) VirtualFree(p, 0, MEM_RELEASE);
            p = nullptr;
        }
        if (builtAllocator) difftest_alloc::ShutdownAndRelease(GameAddress<GeneralAllocator>(0x10cb098));
    }
};

// ---- digests ----
void DigestMap(Blob &b, const DataTableMap &m);

void DigestValue(Blob &b, const V &v)
{
    b.push_back(v.GetKind());
    switch (v.GetKind()) {
    case V::kFloat: {
        const float f = v.AsFloat();
        uint32_t w;
        std::memcpy(&w, &f, 4);
        b.push_back(w);
        break;
    }
    case V::kInt:
    case V::kUint: b.push_back(uint32_t(v.AsInt())); break;
    case V::kBool: b.push_back(v.AsFlagByte()); break;
    case V::kString:
        b.push_back(v.GetString() ? uint32_t(v.GetString() - gArena) : 0xffffffffu);
        b.push_back(TextHash(v.GetString()));
        break;
    case V::kTable:
        b.push_back(v.GetTable() != nullptr);
        if (v.GetTable()) DigestMap(b, *v.GetTable());
        break;
    default: break;
    }
}
void DigestMap(Blob &b, const DataTableMap &m)
{
    b.push_back(uint32_t(m.size()));
    b.push_back(uint32_t(m.bucket_count()));
    for (const auto &e : m) {
        DigestValue(b, e.first);
        DigestValue(b, e.second);
    }
}
void DigestObject(Blob &b, Tables *o)
{
    const uint32_t *w = reinterpret_cast<const uint32_t *>(o);
    b.push_back(w[3]);
    b.insert(b.end(), {o->mKey.type, o->mKey.group, o->mKey.instance, o->mKey.resource, o->mDirty});
    b.push_back(uint32_t(o->mTables.size()));
    b.push_back(uint32_t(o->mTables.bucket_count()));
    for (const auto &t : o->mTables) {
        b.push_back(uint32_t(t.first));
        b.push_back(TextHash(t.second.mName.ToChar()));
        DigestMap(b, t.second.mEntries);
    }
}
// The pool's state at a point: reference total, blocks in use.
void DigestPool(Blob &b, difftest::Context &ctx)
{
    b.push_back(uint32_t(PoolRefs()));
    b.push_back(BlocksInUse(ctx));
}

// ---- random values ----
float RandFloat(std::mt19937 &r)
{
    const float choices[] = {0.f, 0.5f, 1.5f, 2.5f, -0.5f, -1.5f, 3.f, 1e9f, -1e9f, 0.3f};
    return choices[r() % 10];
}
V RandValue(std::mt19937 &r, int depth)
{
    V v;
    switch (r() % 8) {
    case 0: v.SetFloat(RandFloat(r)); break;
    case 1: v.SetInt(int32_t(r() % 9) - 4); break;
    case 2: v.SetUint(r() % 6 == 0 ? r() : r() % 6); break;
    case 3: v.SetBool(r() % 2); break;
    case 4:
    case 5: v.SetString(kVocab[r() % 8]); break;
    case 6:
        if (depth < 2) {
            DataTableMap m;
            const unsigned n = r() % 4;
            for (unsigned i = 0; i < n; ++i) {
                V k = RandValue(r, 9); // keys are never tables
                m[k] = RandValue(r, depth + 1);
            }
            v.SetTable(&m);
            break;
        }
        [[fallthrough]];
    default: break;
    }
    return v;
}
V RandKey(std::mt19937 &r)
{
    V v;
    switch (r() % 5) {
    case 0: v.SetInt(int32_t(r() % 5)); break;
    case 1: v.SetUint(r() % 5); break;
    case 2: v.SetFloat(RandFloat(r)); break;
    default: v.SetString(kVocab[r() % 8]); break;
    }
    return v;
}

// ---- streams ----
struct Stream {
    void **vt;
};
Stream gOut, gIn;
void *gOutVT[24], *gInVT[24];
Blob gWords;                    // what a Write recorded / a Read replays
std::vector<std::string> gStrs; // the strings, referenced by index
size_t gNext;
bool gGarbage;
int gErrAt; // errors reported from this many calls on (-1: never)
int gCalls;

uint32_t __fastcall OutU8(Stream *, void *, uint32_t v) { return Ev({0x100}), gWords.push_back(v & 0xff), 1; }
uint32_t __fastcall OutU32(Stream *, void *, uint32_t v) { return Ev({0x101}), gWords.push_back(v), 1; }
uint32_t __fastcall OutF32(Stream *, void *, float v)
{
    uint32_t w;
    std::memcpy(&w, &v, 4);
    return Ev({0x102}), gWords.push_back(w), 1;
}
uint32_t __fastcall OutStr(Stream *, void *, cIGZString *s)
{
    Ev({0x103});
    gStrs.push_back(s->ToChar());
    gWords.push_back(uint32_t(gStrs.size() - 1));
    return 1;
}
uint32_t __fastcall OutError(Stream *, void *)
{
    return gErrAt >= 0 && gCalls++ >= gErrAt;
}
uint32_t Next() { return gNext < gWords.size() ? gWords[gNext++] : (gNext++, 0u); }
uint32_t __fastcall InU8(Stream *, void *, uint8_t *out)
{
    const uint32_t w = Next();
    *out = uint8_t(gGarbage ? w % 7 : w);
    Ev({0x110, *out});
    return 1;
}
uint32_t __fastcall InS32(Stream *, void *, int32_t *out)
{
    const uint32_t w = Next();
    *out = gGarbage ? int32_t(w % 5) : int32_t(w);
    Ev({0x111, uint32_t(*out)});
    return 1;
}
uint32_t __fastcall InU32(Stream *, void *, uint32_t *out)
{
    *out = Next();
    Ev({0x112, *out});
    return 1;
}
uint32_t __fastcall InF32(Stream *, void *, uint32_t *out)
{
    *out = Next();
    Ev({0x113, *out});
    return 1;
}
uint32_t __fastcall InStr(Stream *, void *, cIGZString *out)
{
    const uint32_t w = Next();
    const std::string &s = gStrs.empty() ? std::string() : gStrs[w % gStrs.size()];
    out->FromChar(s.c_str());
    Ev({0x114, TextHash(s.c_str())});
    return 1;
}
uint32_t __fastcall InError(Stream *, void *)
{
    return gErrAt >= 0 && gCalls++ >= gErrAt;
}
void SetStreams()
{
    gOutVT[5] = reinterpret_cast<void *>(&OutU8);
    gOutVT[8] = reinterpret_cast<void *>(&OutU32);
    gOutVT[9] = reinterpret_cast<void *>(&OutU32);
    gOutVT[12] = reinterpret_cast<void *>(&OutF32);
    gOutVT[15] = reinterpret_cast<void *>(&OutStr);
    gOutVT[18] = reinterpret_cast<void *>(&OutError);
    gOut.vt = gOutVT;
    gInVT[5] = reinterpret_cast<void *>(&InU8);
    gInVT[8] = reinterpret_cast<void *>(&InS32);
    gInVT[9] = reinterpret_cast<void *>(&InU32);
    gInVT[12] = reinterpret_cast<void *>(&InF32);
    gInVT[15] = reinterpret_cast<void *>(&InStr);
    gInVT[18] = reinterpret_cast<void *>(&InError);
    gIn.vt = gInVT;
}

// A table set filled from a seed through the side's own vtable (the same calls on both sides).
void Populate(Tables *o, uint32_t seed)
{
    std::mt19937 r(seed * 977u + 3);
    const unsigned tables = r() % 4;
    for (unsigned t = 0; t < tables; ++t) {
        cRZString name(kVocab[r() % 8]);
        CallSlot<uint8_t>(o, 18, int32_t(r() % 6), static_cast<cIGZString *>(&name));
    }
    for (unsigned i = 0; i < 12; ++i) {
        V k = RandKey(r), v = RandValue(r, 0);
        CallSlot<uint8_t>(o, 27, int32_t(r() % 6), &k, &v);
    }
}

void Destroy(difftest::Context &ctx, Blob &b, Tables *o)
{
    o->mRefCount = 1;
    difftest::FreeRecorder rec;
    const uint32_t r = CallSlot<uint32_t>(o, 2);
    rec.Stop();
    b.insert(b.end(), {r, uint32_t(rec.Freed(o))});
    DigestPool(b, ctx);
}

constexpr uint32_t kSeeds = 100;

} // namespace

// ===== the factory, the faces' reference counting and the deleting destructor =====
DIFF_TEST(DataTables_Create, 0xb62a80)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 6; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetPool();
            SetupBlocks(ctx);
            Tables *o = MakeSide(ctx, side);
            Blob &b = blobs[side];
            b.push_back(o != nullptr);
            if (!o) continue;
            b.push_back(uint32_t(HeapSize(GetProcessHeap(), 0, o) >= sizeof(Tables)));
            PushVTableWords(b, ctx, side, reinterpret_cast<const uint32_t *>(o));
            DigestObject(b, o);
            o->mRefCount = 1; // a new object's count is 0: the Release below would free it
            if (seed > 0) Populate(o, seed);
            // AddRef / Release through every face.
            uint8_t *base = reinterpret_cast<uint8_t *>(o);
            b.push_back(CallSlot<uint32_t>(base, 1));
            b.push_back(CallSlot<uint32_t>(base + kSerialFace, 1));
            b.push_back(CallSlot<uint32_t>(base + kRZUnknownFaceOffset, 1));
            b.push_back(CallSlot<uint32_t>(base + kSerialFace, 2));
            b.push_back(CallSlot<uint32_t>(base + kRZUnknownFaceOffset, 2));
            b.push_back(CallSlot<uint32_t>(base, 2));
            DigestObject(b, o);
            // The last Release: the face picked by the seed.
            o->mRefCount = 1;
            difftest::FreeRecorder rec;
            const uint32_t r = CallSlot<uint32_t>(base + (seed % 3 == 0 ? 0 : seed % 3 == 1 ? kSerialFace : kRZUnknownFaceOffset), 2);
            rec.Stop();
            b.insert(b.end(), {r, uint32_t(rec.Freed(o))});
            DigestPool(b, ctx);
        }
        Same(ctx, blobs[0], blobs[1], "Create", seed);
    }
}

DIFF_TEST(DataTables_DeletingDestructor, 0xb62720)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetPool();
            SetupBlocks(ctx);
            Tables *o = MakeSide(ctx, side);
            Populate(o, seed);
            Blob &b = blobs[side];
            gEv.clear();
            difftest::FreeRecorder rec;
            // The +8 face's slot 3: the scalar deleting destructor; flags 1 deletes.
            void *r = CallSlot<void *>(reinterpret_cast<uint8_t *>(o) + kRZUnknownFaceOffset, 3, uint32_t(1));
            rec.Stop();
            b.insert(b.end(), {uint32_t(r == reinterpret_cast<uint8_t *>(o) + kRZUnknownFaceOffset || r == o), uint32_t(rec.Freed(o))});
            DigestPool(b, ctx);
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed);
    }
}

DIFF_TEST(DataTables_QueryInterface, 0xb63200)
{
    Globals globals(ctx);
    const uint32_t ids[] = {0x456b8f1d, 0x3053cf67, 0x456b8543, 0xe4fda3d4, 1, 0, 2, 0x3053cf74, 0x456b8f1c, 0xffffffff, 0x80000000};
    for (uint32_t face : {0u, kSerialFace, kRZUnknownFaceOffset}) {
        for (uint32_t id : ids) {
            for (int nullOut = 0; nullOut < 2; ++nullOut) {
                Blob blobs[2];
                for (int side = 0; side < 2; ++side) {
                    ResetPool();
                    SetupBlocks(ctx);
                    Tables *o = MakeSide(ctx, side);
                    o->mRefCount = 3;
                    uint8_t *f = reinterpret_cast<uint8_t *>(o) + face;
                    void *out = reinterpret_cast<void *>(0xdeadbeef);
                    const uint8_t r = CallSlot<uint8_t>(f, 0, id, nullOut ? nullptr : &out);
                    Blob &b = blobs[side];
                    b.push_back(r);
                    b.push_back(out == reinterpret_cast<void *>(0xdeadbeef) ? 0xdeadbeefu : uint32_t(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(o)));
                    PushVTableWords(b, ctx, side, reinterpret_cast<const uint32_t *>(o));
                    DigestObject(b, o);
                    Destroy(ctx, b, o);
                }
                Same(ctx, blobs[0], blobs[1], "QueryInterface", id ^ (face << 24) ^ (nullOut << 20));
            }
        }
    }
}

DIFF_TEST(DataTables_GetGZCLSID, 0xb62ae0)
{
    Globals globals(ctx);
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        Tables *o = MakeSide(ctx, side);
        void *serial = reinterpret_cast<uint8_t *>(o) + kSerialFace;
        Blob &b = blobs[side];
        b.push_back(CallSlot<uint32_t>(serial, 5));
        DigestObject(b, o);
        Destroy(ctx, b, o);
    }
    Same(ctx, blobs[0], blobs[1], "GetGZCLSID", 0);
}

// ===== the cITSDataTables slots and the resource slots =====
// The table slots, by their old functions: Clear 0xb62830, IsEmpty 0xb631f0, AddTable 0xb62960, RemoveTable 0xb63700,
// ClearTable 0xb627a0, HasTable 0xb63120, GetTableIds 0xb62fb0, GetEntries 0xb62eb0, GetTable 0xb62f00, SetTable 0xb639e0,
// GetValue 0xb63090, SetValue 0xb63af0, RemoveEntry 0xb637b0, HasEntry 0xb63170, GetName 0xb63030, SetName 0xb63a90,
// GetFloatValue 0xb62b90, GetIntValue 0xb62c50, GetFlagValue 0xb62af0, and slot 12 (the class name) 0xb62c30.
DIFF_TEST(DataTables_Slots, 0xb62960)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetPool();
            SetupBlocks(ctx);
            gEv.clear();
            Tables *o = MakeSide(ctx, side);
            Blob &b = blobs[side];
            std::mt19937 r(seed);
            Populate(o, seed ^ 0x55);
            o->mRefCount = 4;
            uint8_t *base = reinterpret_cast<uint8_t *>(o);
            for (unsigned step = 0; step < 48; ++step) {
                const int32_t t = int32_t(r() % 6);
                const unsigned op = r() % 30;
                b.push_back(op);
                switch (op) {
                case 0:
                case 1: {
                    cRZString name(kVocab[r() % 8]);
                    b.push_back(CallSlot<uint8_t>(o, 18, t, static_cast<cIGZString *>(&name)));
                    break;
                }
                case 2: b.push_back(CallSlot<uint8_t>(o, 19, t)); break;
                case 3: b.push_back(CallSlot<uint8_t>(o, 20, t)); break;
                case 4: b.push_back(CallSlot<uint8_t>(o, 21, t)); break;
                case 5: {
                    Tables::TableIds ids;
                    if (r() % 2) ids.reserve(r() % 8);
                    ids.push_back(-1);
                    CallSlot<void>(o, 22, &ids);
                    b.push_back(uint32_t(ids.size()));
                    b.push_back(uint32_t(ids.capacity()));
                    for (int32_t id : ids) b.push_back(uint32_t(id));
                    break;
                }
                case 6: {
                    auto *e = CallSlot<const cITSDataTables::Entries *>(o, 23, t);
                    b.push_back(e != nullptr);
                    if (e) {
                        uint32_t lf;
                        std::memcpy(&lf, &e->mMaxLoadFactor, 4);
                        b.push_back(lf);
                        uint32_t n = 0;
                        for (auto *node = e->mHead->mNext; node != e->mHead && n < 100; node = node->mNext, ++n) {
                            const uint32_t keyKind = node->mUnidentified08 & 0xff; // the tag byte of the entry's key
                            const uint32_t valueKind = node->mUnidentified10 & 0xff;
                            b.push_back(keyKind);
                            b.push_back(keyKind == V::kTable ? 0u : node->mBehavior);
                            b.push_back(valueKind);
                            b.push_back(valueKind == V::kTable ? 0u : uint32_t(node->mScore));
                        }
                        b.push_back(n);
                    }
                    break;
                }
                case 7: {
                    DataTableMap out;
                    out[RandKey(r)] = RandValue(r, 1);
                    b.push_back(CallSlot<uint8_t>(o, 24, t, &out));
                    DigestMap(b, out);
                    break;
                }
                case 8: {
                    DataTableMap m;
                    const unsigned n = r() % 4;
                    for (unsigned i = 0; i < n; ++i) m[RandKey(r)] = RandValue(r, 1);
                    b.push_back(CallSlot<uint8_t>(o, 25, t, &m));
                    break;
                }
                case 9: {
                    // Self-assignment of a stored table's entries: a copy of it back in.
                    DataTableMap copy;
                    if (CallSlot<uint8_t>(o, 24, t, &copy)) b.push_back(CallSlot<uint8_t>(o, 25, t, &copy));
                    break;
                }
                case 10:
                case 11: {
                    V k = RandKey(r), out = RandValue(r, 0);
                    b.push_back(CallSlot<uint8_t>(o, 26, t, &k, &out));
                    DigestValue(b, out);
                    break;
                }
                case 12:
                case 13:
                case 14: {
                    V k = RandKey(r), v = RandValue(r, 0);
                    b.push_back(CallSlot<uint8_t>(o, 27, t, &k, &v));
                    break;
                }
                case 15: {
                    V k = RandKey(r);
                    b.push_back(CallSlot<uint8_t>(o, 28, t, &k));
                    break;
                }
                case 16: {
                    V k = RandKey(r);
                    b.push_back(CallSlot<uint8_t>(o, 29, t, &k));
                    break;
                }
                case 17: {
                    cRZString out("initial");
                    b.push_back(CallSlot<uint8_t>(o, 30, t, static_cast<cIGZString *>(&out)));
                    b.push_back(TextHash(out.ToChar()));
                    break;
                }
                case 18: {
                    cRZString name(kVocab[r() % 8]);
                    b.push_back(CallSlot<uint8_t>(o, 31, t, static_cast<cIGZString *>(&name)));
                    break;
                }
                case 19: {
                    const float f = CallSlot<float>(o, 32, t, kVocab[r() % 8]);
                    uint32_t w;
                    std::memcpy(&w, &f, 4);
                    b.push_back(w);
                    break;
                }
                case 20: b.push_back(uint32_t(CallSlot<int32_t>(o, 33, t, kVocab[r() % 8]))); break;
                case 21: b.push_back(uint32_t(CallSlot<int32_t>(o, 34, t, kVocab[r() % 8]))); break;
                case 22: b.push_back(CallSlot<uint8_t>(o, 35, t, kVocab[r() % 8])); break;
                case 23: b.push_back(CallSlot<uint8_t>(o, 17)); break;
                case 24:
                    if (r() % 4 == 0) CallSlot<void>(o, 16);
                    break;
                case 25:
                    b.push_back(CallSlot<uint8_t>(o, 14));
                    CallSlot<void>(o, 15, uint32_t(r() % 3 == 0 ? 0x100u : r() % 2));
                    break;
                case 26: {
                    cRZString s("before");
                    CallSlot<void>(o, 12, uint32_t(reinterpret_cast<uintptr_t>(static_cast<cIGZString *>(&s))));
                    CallSlot<void>(o, 13, uint32_t(r()));
                    b.push_back(TextHash(s.ToChar()));
                    break;
                }
                case 27: {
                    cGZPersistResourceKey k{r(), r(), r(), r()};
                    b.push_back(CallSlot<uint8_t>(o, 4, &k));
                    cGZPersistResourceKey out{9, 9, 9, 9};
                    void *rr = CallSlot<void *>(o, 3, static_cast<void *>(&out));
                    b.insert(b.end(), {rr == &out, out.type, out.group, out.instance, out.resource});
                    break;
                }
                case 28:
                    b.push_back(CallSlot<uint8_t>(o, 8, r()));
                    b.push_back(CallSlot<uint8_t>(o, 9, r()));
                    b.push_back(CallSlot<uint8_t>(o, 10, r()));
                    b.insert(b.end(), {CallSlot<uint32_t>(o, 5), CallSlot<uint32_t>(o, 6), CallSlot<uint32_t>(o, 7), CallSlot<uint32_t>(o, 11)});
                    break;
                default: {
                    void *s = CallSlot<void *>(o, 36);
                    b.push_back(uint32_t(static_cast<uint8_t *>(s) - base));
                    break;
                }
                }
                DigestObject(b, o);
                DigestPool(b, ctx);
            }
            Destroy(ctx, b, o);
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        Same(ctx, blobs[0], blobs[1], "Slots", seed);
    }
}

// ===== Write and Read =====
DIFF_TEST(DataTables_Write, 0xb63ba0)
{
    Globals globals(ctx);
    SetStreams();
    for (uint32_t seed = 0; seed < kSeeds; ++seed) {
        for (int errMode = 0; errMode < 3; ++errMode) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ResetPool();
                SetupBlocks(ctx);
                gEv.clear();
                gWords.clear();
                gStrs.clear();
                gErrAt = errMode == 0 ? -1 : errMode == 1 ? 0 : 7;
                gCalls = 0;
                Tables *o = MakeSide(ctx, side);
                Populate(o, seed);
                uint8_t *serial = reinterpret_cast<uint8_t *>(o) + kSerialFace;
                Blob &b = blobs[side];
                DigestObject(b, o);
                DigestPool(b, ctx);
                b.push_back(CallSlot<uint8_t>(serial, 3, static_cast<void *>(&gOut)));
                b.insert(b.end(), gWords.begin(), gWords.end());
                for (auto &s : gStrs) b.push_back(TextHash(s.c_str()));
                DigestObject(b, o);
                Destroy(ctx, b, o);
                b.insert(b.end(), gEv.begin(), gEv.end());
            }
                Same(ctx, blobs[0], blobs[1], "Write", seed * 3 + uint32_t(errMode));
        }
    }
}

DIFF_TEST(DataTables_Read, 0xb63280)
{
    Globals globals(ctx);
    SetStreams();
    for (uint32_t seed = 0; seed < kSeeds * 3; ++seed) {
        for (int mode = 0; mode < 4; ++mode) {
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ResetPool();
                SetupBlocks(ctx);
                gEv.clear();
                Tables *o = MakeSide(ctx, side);
                Blob &b = blobs[side];
                Populate(o, seed ^ 0x99);
                if (mode < 2) {
                    // A round trip: a source object's Write, replayed by a Read into o (dirty set first).
                    Tables *src = MakeSide(ctx, side);
                    Populate(src, seed);
                    gWords.clear();
                    gStrs.clear();
                    gErrAt = -1;
                    CallSlot<uint8_t>(reinterpret_cast<uint8_t *>(src) + kSerialFace, 3, static_cast<void *>(&gOut));
                    Destroy(ctx, b, src);
                    gGarbage = false;
                } else {
                    // Scripted garbage: small tags and counts, unknown tags, random payloads.
                    std::mt19937 r(seed * 31u + uint32_t(mode));
                    gWords.clear();
                    gStrs.assign(kVocab, kVocab + 8);
                    for (unsigned i = 0; i < 80; ++i) gWords.push_back(r() % 3 ? r() : r() % 8);
                    gGarbage = true;
                }
                gNext = 0;
                gErrAt = (mode == 1 || mode == 3) ? int(seed % 9) : -1;
                gCalls = 0;
                o->mDirty = 1;
                b.push_back(CallSlot<uint8_t>(reinterpret_cast<uint8_t *>(o) + kSerialFace, 4, static_cast<void *>(&gIn)));
                b.push_back(uint32_t(gNext));
                DigestObject(b, o);
                Destroy(ctx, b, o);
                b.insert(b.end(), gEv.begin(), gEv.end());
            }
            Same(ctx, blobs[0], blobs[1], "Read", seed * 4 + uint32_t(mode));
        }
    }
}

// ===== The stream helpers: a cell and a table's entries, written and read =====
// The original's four helpers (0xb63c10 cell write, 0xb63340 cell read, 0xb63eb0 entries write, 0xb63540 entries read) are
// members of the data table class that never look at `this`; ours are the cell's own Write / Read and the two free
// functions. Modes: 0 write, 1 write with a stream error, 2 read what a write made, 3 read scripted garbage with an error
// from some call on. A table cell reads false (ORIGINAL-BUG, matched); the answers and the stream positions are compared.
DIFF_TEST(DataTableValue_Stream, 0xb63c10)
{
    Globals globals(ctx);
    SetStreams();
    auto *out = reinterpret_cast<ifaces::cIGZOStream *>(&gOut);
    auto *in = reinterpret_cast<ifaces::cIGZIStream *>(&gIn);
    for (uint32_t seed = 0; seed < kSeeds * 2; ++seed) {
        for (int mode = 0; mode < 4; ++mode) {
            const bool entries = (seed & 1) != 0;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ResetPool();
                SetupBlocks(ctx);
                gEv.clear();
                Tables *o = MakeSide(ctx, side);
                Blob &b = blobs[side];
                {
                    std::mt19937 r(seed * 5u + uint32_t(mode));
                    V cell = RandValue(r, 0);
                    DataTableMap map;
                    for (unsigned i = r() % 4; i > 0; --i) map[RandKey(r)] = RandValue(r, 0);
                    if (mode >= 2) {
                        // What the stream holds: what ours writes of the cell (or of the entries), or garbage.
                        gWords.clear();
                        gStrs.clear();
                        gErrAt = -1;
                        gCalls = 0;
                        if (mode == 2) {
                            if (entries) WriteDataTableMap(map, out);
                            else cell.Write(out);
                            gGarbage = false;
                        } else {
                            gStrs.assign(kVocab, kVocab + 8);
                            for (unsigned i = 0; i < 40; ++i) gWords.push_back(r() % 3 ? r() : r() % 8);
                            gGarbage = true;
                        }
                        gNext = 0;
                        gErrAt = mode == 3 ? int(seed % 9) : -1;
                        gCalls = 0;
                        cell = V(); // read into an empty cell and an empty table
                        map.clear();
                    } else {
                        gWords.clear();
                        gStrs.clear();
                        gErrAt = mode == 0 ? -1 : int(seed % 7);
                        gCalls = 0;
                    }
                    bool ok;
                    if (mode < 2) {
                        if (entries) ok = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *, const DataTableMap *)>(0xb63eb0)(o, &gOut, &map)
                                                    : WriteDataTableMap(map, out);
                        else {
                            // Every eleventh cell carries a tag no setter makes: writing it fails after the tag byte.
                            uint8_t &tag = *reinterpret_cast<uint8_t *>(&cell);
                            const uint8_t kept = tag;
                            if (seed % 11 == 0) tag = 9;
                            ok = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *, const V *)>(0xb63c10)(o, &gOut, &cell)
                                           : cell.Write(out);
                            tag = kept;
                        }
                        b.insert(b.end(), gWords.begin(), gWords.end());
                        for (auto &str : gStrs) b.push_back(TextHash(str.c_str()));
                    } else {
                        if (entries) ok = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *, DataTableMap *)>(0xb63540)(o, &gIn, &map)
                                                    : ReadDataTableMap(map, in);
                        else ok = side == 0 ? ctx.Original<bool(__thiscall *)(void *, void *, V *)>(0xb63340)(o, &gIn, &cell)
                                            : cell.Read(in);
                        b.push_back(uint32_t(gNext));
                    }
                    b.push_back(ok);
                    DigestValue(b, cell);
                    DigestMap(b, map);
                    DigestPool(b, ctx);
                }
                Destroy(ctx, b, o);
                b.insert(b.end(), gEv.begin(), gEv.end());
            }
            Same(ctx, blobs[0], blobs[1], "Stream", seed * 4 + uint32_t(mode));
        }
    }
}

// ===== DataTableValue: the old entry points against the adapters =====
namespace {
struct Cell {
    alignas(4) uint8_t bytes[8];
    V *v() { return reinterpret_cast<V *>(bytes); }
};
void DigestCell(Blob &b, Cell &c) { DigestValue(b, *c.v()); }
} // namespace

DIFF_TEST(DataTableValue_Ops, 0xb61fd0)
{
    Globals globals(ctx);
    for (uint32_t seed = 0; seed < kSeeds * 2; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetPool();
            SetupBlocks(ctx);
            gEv.clear();
            Blob &b = blobs[side];
            std::mt19937 r(seed);
            Cell a, c;
            // Construct: default, int, string, copy.
            switch (seed % 4) {
            case 0:
                if (side == 0) ctx.Original<V *(__thiscall *)(void *)>(0xb61fd0)(a.bytes);
                else VA::Construct(a.v(), nullptr);
                break;
            case 1: {
                const int32_t n = int32_t(r() % 9) - 4;
                if (side == 0) ctx.Original<V *(__thiscall *)(void *, int32_t)>(0xb61fa0)(a.bytes, n);
                else VA::ConstructInt(a.v(), nullptr, n);
                break;
            }
            case 2: {
                const char *s = kVocab[r() % 8];
                if (side == 0) ctx.Original<V *(__thiscall *)(void *, const char *)>(0xb61fb0)(a.bytes, s);
                else VA::ConstructString(a.v(), nullptr, s);
                break;
            }
            default: {
                V src = RandValue(r, 0);
                if (side == 0) ctx.Original<V *(__thiscall *)(void *, const V *)>(0xb61f80)(a.bytes, &src);
                else VA::ConstructCopy(a.v(), nullptr, &src);
                DigestValue(b, src);
                break;
            }
            }
            DigestCell(b, a);
            VA::Construct(c.v(), nullptr); // the other operand is always built by ours
            for (unsigned step = 0; step < 14; ++step) {
                const unsigned op = r() % 16;
                b.push_back(op);
                // (The original's self-assignment frees the table it then copies from; not exercised.)
                switch (op) {
                case 0: {
                    const float f = RandFloat(r);
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, float)>(0xb638e0)(a.bytes, f);
                    else VA::SetFloat(a.v(), nullptr, f);
                    break;
                }
                case 1: {
                    const int32_t n = int32_t(r());
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, int32_t)>(0xb63900)(a.bytes, n);
                    else VA::SetInt(a.v(), nullptr, n);
                    break;
                }
                case 2: {
                    const uint32_t n = r();
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xb63b80)(a.bytes, n);
                    else VA::SetUint(a.v(), nullptr, n);
                    break;
                }
                case 3: {
                    const uint32_t n = r() % 3 == 0 ? 0x100u : r() % 2; // only the low byte counts
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xb638c0)(a.bytes, n);
                    else VA::SetBool(a.v(), nullptr, n);
                    break;
                }
                case 4: {
                    const char *s = kVocab[r() % 8];
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, const char *)>(0xb63920)(a.bytes, s);
                    else VA::SetString(a.v(), nullptr, s);
                    break;
                }
                case 5:
                case 6: {
                    DataTableMap m;
                    const unsigned n = r() % 3;
                    for (unsigned i = 0; i < n; ++i) m[RandKey(r)] = RandValue(r, 1);
                    const DataTableMap *p = &m; // the original dereferences a null table: not exercised
                    if (side == 0) ctx.Original<void(__thiscall *)(void *, const DataTableMap *)>(0xb63950)(a.bytes, p);
                    else VA::SetTable(a.v(), nullptr, p);
                    break;
                }
                case 7:
                case 8:
                case 9: {
                    V src = RandValue(r, 0);
                    if (side == 0) ctx.Original<V *(__thiscall *)(void *, const V *)>(0xb624c0)(a.bytes, &src);
                    else VA::Assign(a.v(), nullptr, &src);
                    break;
                }
                case 10: {
                    const float f = side == 0 ? ctx.Original<float(__thiscall *)(const void *)>(0xb62840)(a.bytes) : VA::AsFloat(a.v(), nullptr);
                    uint32_t w;
                    std::memcpy(&w, &f, 4);
                    b.push_back(w);
                    break;
                }
                case 11:
                    b.push_back(uint32_t(side == 0 ? ctx.Original<int32_t(__thiscall *)(const void *)>(0xb62890)(a.bytes) : VA::AsInt(a.v(), nullptr)));
                    break;
                case 12:
                case 13: {
                    V other;
                    switch (r() % 3) {
                    case 0: other = RandValue(r, 0); break;
                    case 1: other = *a.v(); break;
                    default: { // a copy of a table with one entry's value changed
                        other = *a.v();
                        if (a.v()->GetKind() == V::kTable && a.v()->GetTable() && !a.v()->GetTable()->empty()) {
                            DataTableMap changed(*a.v()->GetTable());
                            changed.begin()->second = RandValue(r, 1);
                            other.SetTable(&changed);
                        }
                        break;
                    }
                    }
                    b.push_back(side == 0 ? ctx.Original<uint8_t(__thiscall *)(const void *, const V *)>(0xb624e0)(a.bytes, &other)
                                          : uint8_t(VA::Equals(a.v(), nullptr, &other)));
                    b.push_back(side == 0 ? ctx.Original<uint8_t(__thiscall *)(const void *, const V *)>(0xb624e0)(&other, a.v())
                                          : uint8_t(VA::Equals(&other, nullptr, a.v())));
                    break;
                }
                default: {
                    DataTableHash hash;
                    b.push_back(side == 0 ? uint32_t(ctx.Original<size_t(__thiscall *)(const void *, const V *)>(0xb62690)(&hash, a.v()))
                                          : uint32_t(VA::Hash(&hash, nullptr, a.v())));
                    break;
                }
                }
                DigestCell(b, a);
                DigestPool(b, ctx);
            }
            // The conversions of the kinds that have none (a bool, a string, a table) and of each number kind.
            for (unsigned kind = 0; kind < 6; ++kind) {
                DataTableMap empty;
                if (side == 0) {
                    if (kind == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xb638c0)(a.bytes, 1);
                    else if (kind == 1) ctx.Original<void(__thiscall *)(void *, const char *)>(0xb63920)(a.bytes, kVocab[seed % 8]);
                    else if (kind == 2) ctx.Original<void(__thiscall *)(void *, const DataTableMap *)>(0xb63950)(a.bytes, &empty);
                    else if (kind == 3) ctx.Original<void(__thiscall *)(void *, int32_t)>(0xb63900)(a.bytes, -7);
                    else if (kind == 4) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0xb63b80)(a.bytes, 0x80000001u);
                    else ctx.Original<void(__thiscall *)(void *, float)>(0xb638e0)(a.bytes, -2.5f);
                } else {
                    if (kind == 0) VA::SetBool(a.v(), nullptr, 1);
                    else if (kind == 1) VA::SetString(a.v(), nullptr, kVocab[seed % 8]);
                    else if (kind == 2) VA::SetTable(a.v(), nullptr, &empty);
                    else if (kind == 3) VA::SetInt(a.v(), nullptr, -7);
                    else if (kind == 4) VA::SetUint(a.v(), nullptr, 0x80000001u);
                    else VA::SetFloat(a.v(), nullptr, -2.5f);
                }
                const float f = side == 0 ? ctx.Original<float(__thiscall *)(const void *)>(0xb62840)(a.bytes) : VA::AsFloat(a.v(), nullptr);
                uint32_t w;
                std::memcpy(&w, &f, 4);
                b.push_back(w);
                b.push_back(uint32_t(side == 0 ? ctx.Original<int32_t(__thiscall *)(const void *)>(0xb62890)(a.bytes) : VA::AsInt(a.v(), nullptr)));
            }
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xb62340)(a.bytes);
            else VA::Destruct(a.v(), nullptr);
            VA::Destruct(c.v(), nullptr);
            DigestPool(b, ctx);
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        Same(ctx, blobs[0], blobs[1], "ValueOps", seed);
    }
}

DIFF_TEST(DataTables_ReadScript, 0xb63280)
{
    Globals globals(ctx);
    SetStreams();
    const std::vector<Blob> scripts = {
        {1, 1, 0, 0, 1, 1, 1, 5, 1, 4, 0, 1, 7},                       // int 1 -> table{ "s" -> int 7 }
        {1, 1, 0, 0, 1, 4, 0, 5, 1, 4, 0, 1, 7},                       // "s" -> table{ "s" -> 7 }
        {1, 1, 0, 0, 2, 4, 0, 1, 3, 4, 0, 1, 4},                       // "s" -> 3, "s" -> 4 (a repeated key)
        {1, 1, 0, 0, 2, 1, 1, 5, 1, 4, 0, 1, 7, 1, 2, 5, 0},           // two entries, tables
    };
    for (uint32_t n = 0; n < scripts.size(); ++n) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetPool();
            SetupBlocks(ctx);
            gEv.clear();
            Tables *o = MakeSide(ctx, side);
            gWords = scripts[n];
            gStrs.assign({"s"});
            gGarbage = false;
            gErrAt = -1;
            gCalls = 0;
            gNext = 0;
            Blob &b = blobs[side];
            b.push_back(CallSlot<uint8_t>(reinterpret_cast<uint8_t *>(o) + kSerialFace, 4, static_cast<void *>(&gIn)));
            DigestObject(b, o);
            Destroy(ctx, b, o);
            b.insert(b.end(), gEv.begin(), gEv.end());
        }
        Same(ctx, blobs[0], blobs[1], "ReadScript", n);
    }
}
