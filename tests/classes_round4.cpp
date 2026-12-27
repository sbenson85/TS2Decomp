// Differential tests for the lane IG members that don't byte-match: the triangle polygons' index emitters
// (src/sg/RoofTriangles.h; operand order of the index sums only) and the "not installed" neighbourhood
// template filter (src/misc/ClassesRound4.h).
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"
#include "gz/HTMLElements.h"
#include "gz/cGZBufferFontBlit.h"
#include "misc/ClassesRound4.h"
#include "sg_roof_triangles_ours.h"

extern "C" const uint8_t ts2_cIGZDBPFIndex_vftable;
extern "C" const uint8_t ts2_cTSUIService_vftable;
extern "C" const uint8_t ts2_cHTMLElement_vftable;
extern "C" const uint8_t ts2_cHTMLLink_vftable;
extern "C" const uint8_t ts2_cTSUninstalledNeighborhoodTemplatesFilter_vftable;
extern "C" const uint8_t ts2_cGZBufferFontRenderer_vftable;
extern "C" const uint8_t ts2_cTSWinDragAndDropMessageFilter_vftable;
#pragma comment(linker, "/alternatename:_ts2_cIGZDBPFIndex_vftable=??_7cIGZDBPFIndex@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIService_vftable=??_7cTSUIService@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLElement_vftable=??_7cHTMLElement@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cHTMLLink_vftable=??_7cHTMLLink@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSUninstalledNeighborhoodTemplatesFilter_vftable=??_7cTSUninstalledNeighborhoodTemplatesFilter@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cGZBufferFontRenderer_vftable=??_7cGZBufferFontRenderer@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinDragAndDropMessageFilter_vftable=??_7cTSWinDragAndDropMessageFilter@@6B@")

#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

const vtpair::Entry kRound4VtPairs[] = {
    {"cIGZDBPFIndex", 0xe5fe14u, []() -> const void * { return &ts2_cIGZDBPFIndex_vftable; }},
    {"cTSUIService", 0xdf88e8u, []() -> const void * { return &ts2_cTSUIService_vftable; }},
    {"cHTMLElement", 0xe5bf9cu, []() -> const void * { return &ts2_cHTMLElement_vftable; }},
    {"cHTMLLink", 0xe5ce38u, []() -> const void * { return &ts2_cHTMLLink_vftable; }},
    {"cTSUninstalledNeighborhoodTemplatesFilter", 0xe99a5cu,
     []() -> const void * { return &ts2_cTSUninstalledNeighborhoodTemplatesFilter_vftable; }},
    {"cGZBufferFontRenderer", 0xe508f8u, []() -> const void * { return &ts2_cGZBufferFontRenderer_vftable; }},
    {"cTSWinDragAndDropMessageFilter", 0xdf6ac4u,
     []() -> const void * { return &ts2_cTSWinDragAndDropMessageFilter_vftable; }},
};
REGISTER_VT_PAIRS(kRound4VtPairs);

// ---- fakes: every virtual call is logged (slot, receiver, arguments) and answered from globals ----

struct Call {
    int slot;
    const void *self;
    uint32_t a, b;
    bool operator==(const Call &o) const { return slot == o.slot && self == o.self && a == o.a && b == o.b; }
};
std::vector<Call> gCalls;

void __fastcall OwnerAdd(const void *self, void *, uint32_t index) { gCalls.push_back({35, self, index, 0}); }
void __fastcall OwnerAddSnow(const void *self, void *, uint32_t index) { gCalls.push_back({36, self, index, 0}); }
void __fastcall OwnerAddLayered(const void *self, void *, uint32_t index, uint32_t layer)
{
    gCalls.push_back({37, self, index, layer});
}

void *gOwnerVTable[40] = {};

void InstallOwner()
{
    gOwnerVTable[35] = reinterpret_cast<void *>(&OwnerAdd);
    gOwnerVTable[36] = reinterpret_cast<void *>(&OwnerAddSnow);
    gOwnerVTable[37] = reinterpret_cast<void *>(&OwnerAddLayered);
}

int32_t RandomSmall(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return static_cast<int32_t>(rng() % 3);
    case 1: return -static_cast<int32_t>(rng() % 50);
    default: return static_cast<int32_t>(rng() % 20000) - 5000;
    }
}

// One member against its original: random polygons (flag 0, 1 or any value; strides, cells and first vertices
// including negatives) in a block of T's size, the owner calls (slot, receiver, index, layer) and the block compared.
// Our side is the body behind T's slot `member` (sg_roof_triangles_ours.h), called on the block as the original is.
template <typename T, typename M> void RunTriangle(difftest::Context &ctx, uint32_t rva, M member, uint32_t seed)
{
    using Fn = void(__thiscall *)(void *);
    std::mt19937 rng(seed);
    InstallOwner();
    const Fn fn[2] = {ctx.Original<Fn>(rva), reinterpret_cast<Fn>(roofours::Body<T>(member))};
    const void *owner[2] = {gOwnerVTable, nullptr};
    for (int i = 0; i < 5000; ++i) {
        alignas(T) uint8_t poly[2][sizeof(T)];
        for (size_t k = 0; k < sizeof poly[0]; ++k) poly[0][k] = static_cast<uint8_t>(rng());
        const void *ownerWord = owner;
        const int32_t fields[5] = {
            rng() % 3 == 0 ? static_cast<int32_t>(rng()) : static_cast<int32_t>(rng() % 2), // mFlipped
            RandomSmall(rng),                                                                 // mColumns
            RandomSmall(rng),                                                                 // mColumn
            RandomSmall(rng),                                                                 // mRow
            rng() % 4 == 0 ? static_cast<int32_t>(rng() % 0x1000000) : RandomSmall(rng),      // mFirstVertex
        };
        std::memcpy(poly[0] + offsetof(T, mOwner), &ownerWord, 4);
        std::memcpy(poly[0] + offsetof(T, mFlipped), &fields[0], 4);
        std::memcpy(poly[0] + offsetof(T, mColumns), &fields[1], 4);
        std::memcpy(poly[0] + offsetof(T, mColumn), &fields[2], 4);
        std::memcpy(poly[0] + offsetof(T, mRow), &fields[3], 4);
        std::memcpy(poly[0] + offsetof(T, mFirstVertex), &fields[4], 4);
        std::memcpy(poly[1], poly[0], sizeof poly[0]);
        std::vector<Call> calls[2];
        for (int s = 0; s < 2; ++s) {
            gCalls.clear();
            fn[s](poly[s]);
            calls[s] = gCalls;
        }
        ++ctx.cases;
        if (calls[0] != calls[1] || std::memcmp(poly[0], poly[1], sizeof poly[0]) != 0) {
            ctx.Fail("flipped %d stride %d column %d row %d first %d: original %zu calls, ours %zu", fields[0],
                     fields[1], fields[2], fields[3], fields[4], calls[0].size(), calls[1].size());
        }
    }
}

} // namespace

DIFF_TEST(Triangle_EvenFirst_AddIndices, 0x413540)
{
    RunTriangle<nTSSG::cBaseEvenTriangleFirst>(ctx, 0x413540, &nTSSG::cBaseEvenTriangleFirst::AddPositionIndices, 0x49470001);
}
DIFF_TEST(Triangle_EvenFirst_AddLayeredIndices, 0x413800)
{
    RunTriangle<nTSSG::cBaseEvenTriangleFirst>(ctx, 0x413800, &nTSSG::cBaseEvenTriangleFirst::AddTexCoordIndices, 0x49470002);
}
DIFF_TEST(Triangle_SnowEvenFirst_AddSnowIndices, 0x413390)
{
    RunTriangle<nTSSG::cSnowEvenTriangleFirst>(ctx, 0x413390, &nTSSG::cSnowEvenTriangleFirst::AddNormalIndices, 0x49470003);
}
DIFF_TEST(Triangle_EvenSecond_AddIndices, 0x4135e0)
{
    RunTriangle<nTSSG::cBaseEvenTriangleSecond>(ctx, 0x4135e0, &nTSSG::cBaseEvenTriangleSecond::AddPositionIndices, 0x49470004);
}
DIFF_TEST(Triangle_EvenSecond_AddLayeredIndices, 0x4138c0)
{
    RunTriangle<nTSSG::cBaseEvenTriangleSecond>(ctx, 0x4138c0, &nTSSG::cBaseEvenTriangleSecond::AddTexCoordIndices, 0x49470005);
}
DIFF_TEST(Triangle_SnowEvenSecond_AddSnowIndices, 0x4133f0)
{
    RunTriangle<nTSSG::cSnowEvenTriangleSecond>(ctx, 0x4133f0, &nTSSG::cSnowEvenTriangleSecond::AddNormalIndices, 0x49470006);
}
DIFF_TEST(Triangle_OddFirst_AddIndices, 0x4136a0)
{
    RunTriangle<nTSSG::cBaseOddTriangleFirst>(ctx, 0x4136a0, &nTSSG::cBaseOddTriangleFirst::AddPositionIndices, 0x49470007);
}
DIFF_TEST(Triangle_OddFirst_AddLayeredIndices, 0x413990)
{
    RunTriangle<nTSSG::cBaseOddTriangleFirst>(ctx, 0x413990, &nTSSG::cBaseOddTriangleFirst::AddTexCoordIndices, 0x49470008);
}
DIFF_TEST(Triangle_SnowOddFirst_AddSnowIndices, 0x413450)
{
    RunTriangle<nTSSG::cSnowOddTriangleFirst>(ctx, 0x413450, &nTSSG::cSnowOddTriangleFirst::AddNormalIndices, 0x49470009);
}
DIFF_TEST(Triangle_OddSecond_AddIndices, 0x413740)
{
    RunTriangle<nTSSG::cBaseOddTriangleSecond>(ctx, 0x413740, &nTSSG::cBaseOddTriangleSecond::AddPositionIndices, 0x4947000a);
}
DIFF_TEST(Triangle_OddSecond_AddLayeredIndices, 0x413a50)
{
    RunTriangle<nTSSG::cBaseOddTriangleSecond>(ctx, 0x413a50, &nTSSG::cBaseOddTriangleSecond::AddTexCoordIndices, 0x4947000b);
}
DIFF_TEST(Triangle_SnowOddSecond_AddSnowIndices, 0x4134b0)
{
    RunTriangle<nTSSG::cSnowOddTriangleSecond>(ctx, 0x4134b0, &nTSSG::cSnowOddTriangleSecond::AddNormalIndices, 0x4947000c);
}

namespace {
// ---- the "not installed" template filter ----
int32_t gKind = 0;
uint32_t gHasFour = 0, gCategory = 0, gEntryId = 0;
uint32_t gInstalledAnswers = 0; // bit i: installed set i answers slot 11 with true
const void *gSets[8] = {};

uint32_t __fastcall EntryKind(const void *self, void *) { gCalls.push_back({18, self, 0, 0}); return static_cast<uint32_t>(gKind); }
uint32_t __fastcall EntryHas(const void *self, void *, uint32_t what)
{
    gCalls.push_back({14, self, what, 0});
    return gHasFour;
}
uint32_t __fastcall EntryCategory(const void *self, void *) { gCalls.push_back({22, self, 0, 0}); return gCategory; }
// Slot 8 takes no argument and slot 11 takes two (the id, then 0), as the original's pushes and each callee's ret N say.
uint32_t __fastcall EntryId(const void *self, void *)
{
    gCalls.push_back({8, self, 0, 0});
    return gEntryId;
}
const void *__fastcall InstalledSet(const void *self, void *)
{
    gCalls.push_back({10, self, 0, 0});
    return gSets[reinterpret_cast<uintptr_t>(static_cast<const void *const *>(self)[1])];
}
uint32_t __fastcall SetContains(const void *self, void *, uint32_t id, uint32_t flag)
{
    gCalls.push_back({11, self, id, flag});
    uintptr_t index = reinterpret_cast<uintptr_t>(static_cast<const void *const *>(self)[1]);
    return (gInstalledAnswers >> index & 1) ? (rand() % 2 ? 1u : 0x101u) : (rand() % 2 ? 0u : 0xab00u);
}
void *gEntryVTable[24] = {};
void *gInstalledVTable[12] = {};
void *gSetVTable[12] = {};
} // namespace

// Entries of kind 4 or others, slot 14 answering 0 / 1 / garbage above al, categories 0..31 against random masks, 0..5 installed templates whose sets answer true / false (with garbage above al):
// the result byte, the calls made (order, receivers, arguments) and the filter compared.
DIFF_TEST(UninstalledNeighborhoodTemplatesFilter_Accept, 0xc2f165)
{
    std::mt19937 rng(0x4947000f);
    gEntryVTable[18] = reinterpret_cast<void *>(&EntryKind);
    gEntryVTable[14] = reinterpret_cast<void *>(&EntryHas);
    gEntryVTable[22] = reinterpret_cast<void *>(&EntryCategory);
    gEntryVTable[8] = reinterpret_cast<void *>(&EntryId);
    gInstalledVTable[10] = reinterpret_cast<void *>(&InstalledSet);
    gSetVTable[11] = reinterpret_cast<void *>(&SetContains);
    // Installed templates and their sets: {vtable, index}.
    const void *installed[8][2], *sets[8][2];
    for (uint32_t i = 0; i < 8; ++i) {
        installed[i][0] = gInstalledVTable;
        installed[i][1] = reinterpret_cast<const void *>(static_cast<uintptr_t>(i));
        sets[i][0] = gSetVTable;
        sets[i][1] = reinterpret_cast<const void *>(static_cast<uintptr_t>(i));
        gSets[i] = sets[i];
    }
    void *list[8];
    for (int i = 0; i < 8; ++i) list[i] = installed[i];
    const void *entry[2] = {gEntryVTable, nullptr};
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0xc2f165);
    for (int i = 0; i < 20000; ++i) {
        int32_t kind = rng() % 4 ? 4 : static_cast<int32_t>(rng() % 8);
        uint32_t has = rng() % 4 ? 1 : (rng() % 2 ? 0 : (rng() & 0xffffff00u) | (rng() % 2));
        uint32_t category = rng() % 32;
        uint32_t mask = rng() % 3 ? rng() : 1u << (rng() % 32);
        uint32_t id = rng();
        uint32_t answers = rng() % 3 ? 0 : rng();
        uint32_t count = rng() % 6;
        uint32_t start = rng() % (8 - count + 1);
        bool nullEntry = rng() % 20 == 0;
        cTSUninstalledNeighborhoodTemplatesFilter filter[2];
        filter[0].mCategories = mask;
        filter[0].mInstalledBegin = list + start;
        filter[0].mInstalledEnd = list + start + count;
        filter[1] = filter[0];
        uint32_t results[2];
        std::vector<Call> calls[2];
        for (int side = 0; side < 2; ++side) {
            gKind = kind;
            gHasFour = has;
            gCategory = category;
            gEntryId = id;
            gInstalledAnswers = answers;
            srand(i);
            gCalls.clear();
            void *e = nullEntry ? nullptr : entry;
            results[side] = side == 0 ? orig(&filter[0], e) & 0xff : static_cast<uint32_t>(filter[1].Accept(e));
            calls[side] = gCalls;
        }
        ++ctx.cases;
        if (results[0] != results[1] || calls[0] != calls[1] ||
            std::memcmp(&filter[0], &filter[1], sizeof filter[0]) != 0) {
            ctx.Fail("kind %d has 0x%x category %u mask 0x%x answers 0x%x count %u: original %u (%zu calls), ours %u "
                     "(%zu calls)",
                     kind, has, category, mask, answers, count, results[0], calls[0].size(), results[1],
                     calls[1].size());
            return;
        }
    }
}

namespace {
void __fastcall ChildDestroy(const void *self, void *, uint32_t flag) { gCalls.push_back({33, self, flag, 0}); }
void *gChildVTable[34] = {};
} // namespace

// cHTMLLink's deleting destructor (its frame differs: the original keeps ebp): flags 0..3 and random, each child null or
// a fake (slot 33 logged): the result, the frees (FreeRecorder), the calls, and the object when it is not freed (the
// base vtable stored last). Our side runs our destructor 0x988ba0; the original side the original's.
DIFF_TEST(HTMLLink_DeletingDestructor, 0x988df3)
{
    gChildVTable[33] = reinterpret_cast<void *>(&ChildDestroy);
    const void *children[3][2] = {{gChildVTable, nullptr}, {gChildVTable, nullptr}, {gChildVTable, nullptr}};
    auto orig = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x988df3);
    std::mt19937 rng(0x49470010);
    // gCalls is shared by this file's tests and grows by push_back inside the recorder's window below: a growth frees
    // the old buffer, which the recorder counts as the destructor's free ("freed 0, 2 frees" when the first case with
    // children ran in a process whose earlier tests had left gCalls small). Reserved first, the window sees only the
    // destructor's frees (lane 261129b).
    gCalls.reserve(64);
    for (int i = 0; i < 4000; ++i) {
        uint32_t flags = i < 4 ? static_cast<uint32_t>(i) : rng();
        uint32_t fill[11];
        for (uint32_t &w : fill) w = rng();
        void *kids[3];
        for (int k = 0; k < 3; ++k) kids[k] = rng() % 3 == 0 ? nullptr : children[k];
        uint32_t after[2][11];
        bool freed[2];
        std::vector<Call> calls[2];
        for (int side = 0; side < 2; ++side) {
            auto *obj = static_cast<cHTMLLink *>(::operator new(sizeof(cHTMLLink)));
            std::memcpy(obj, fill, sizeof fill);
            obj->mTitle = static_cast<cRZString *>(kids[0]);
            obj->mHref = static_cast<cRZString *>(kids[1]);
            obj->mURL = static_cast<cRZString *>(kids[2]);
            gCalls.clear();
            difftest::FreeRecorder rec;
            void *ret = side == 0 ? orig(obj, flags)
                                  : ClassesRound4Adapters::HTMLLinkDeletingDestructor(obj, nullptr, flags);
            rec.Stop();
            calls[side] = gCalls;
            freed[side] = rec.Freed(obj);
            ++ctx.cases;
            if (ret != obj) ctx.Fail("side %d returned %p, not this", side, ret);
            if (freed[side] != ((flags & 1) != 0) || rec.Count() != (freed[side] ? 1u : 0u))
                ctx.Fail("side %d flags %08x: freed %d, %zu frees", side, flags, freed[side], rec.Count());
            if (!freed[side]) {
                std::memcpy(after[side], obj, sizeof after[side]);
                ::operator delete(obj);
            }
        }
        if (calls[0] != calls[1]) ctx.Fail("flags %08x: original %zu child calls, ours %zu", flags, calls[0].size(), calls[1].size());
        if (!freed[0] && !freed[1] && !vtpair::SameBytes(after[0], after[1], sizeof after[0]))
            ctx.Fail("flags %08x: the objects differ after the destructor", flags);
    }
}

namespace {
uint32_t __fastcall FakeAddRef(const void *self, void *) { gCalls.push_back({1, self, 0, 0}); return 7; }
void *gUnknownVTable[4] = {};
} // namespace

// cGZBufferFontRenderer::QueryInterface (the original keeps two copies of the hand-out; no byte match): ids 1, the
// renderer's, near misses and random ones, the result byte, the out pointer and the AddRef calls compared.
DIFF_TEST(BufferFontRenderer_QueryInterface, 0x90e210)
{
    gUnknownVTable[1] = reinterpret_cast<void *>(&FakeAddRef);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t, void **)>(0x90e210);
    std::mt19937 rng(0x49470011);
    static const uint32_t kIds[] = {1, 0xa8bc2a75, 0, 2, 0xa8bc2a74, 0xa8bc2a76, 0x7ec0006};
    for (int i = 0; i < 2000; ++i) {
        uint32_t riid = i < 7 ? kIds[i] : (rng() % 2 ? kIds[rng() % 7] : rng());
        alignas(cGZBufferFontRenderer) uint8_t renderer[2][sizeof(cGZBufferFontRenderer)];
        const void *vt = gUnknownVTable;
        const int32_t refCount = static_cast<int32_t>(rng());
        std::memcpy(renderer[0], &vt, sizeof(vt));
        std::memcpy(renderer[0] + 4, &refCount, sizeof(refCount));
        std::memcpy(renderer[1], renderer[0], sizeof(renderer[0]));
        void *out[2] = {reinterpret_cast<void *>(0x1234), reinterpret_cast<void *>(0x1234)};
        uint32_t result[2];
        std::vector<Call> calls[2];
        gCalls.clear();
        result[0] = orig(renderer[0], riid, &out[0]) & 0xff;
        calls[0] = gCalls;
        gCalls.clear();
        result[1] = reinterpret_cast<cGZBufferFontRenderer *>(renderer[1])
                        ->cGZBufferFontRenderer::QueryInterface(riid, &out[1]);
        calls[1] = gCalls;
        ++ctx.cases;
        bool sameOut = out[0] == out[1] || (out[0] == renderer[0] && out[1] == renderer[1]);
        bool sameCalls = calls[0].size() == calls[1].size();
        if (result[0] != result[1] || !sameOut || !sameCalls)
            ctx.Fail("riid 0x%08x: original %u (%zu calls), ours %u (%zu calls)", riid, result[0], calls[0].size(),
                     result[1], calls[1].size());
    }
}

// The new object, and the glyph blend table its constructor builds unless the flag says it is there already: both are
// compared from a garbage table, with the flag clear and set.
DIFF_TEST(BufferFontRenderer_Create, 0x909fa3)
{
    auto orig = ctx.Original<cGZBufferFontRenderer *(__cdecl *)()>(0x909fa3);
    uint8_t *const flag = &BlendTableBuilt();
    uint8_t *const table = BlendTable();
    constexpr size_t kTableBytes = sizeof(BlendTable());
    const uint8_t savedFlag = *flag;
    const std::vector<uint8_t> savedTable(table, table + kTableBytes);
    struct Restore {
        uint8_t *flag, *table;
        uint8_t savedFlag;
        const std::vector<uint8_t> &savedTable;
        ~Restore()
        {
            *flag = savedFlag;
            std::memcpy(table, savedTable.data(), savedTable.size());
        }
    } restore{flag, table, savedFlag, savedTable};
    for (int i = 0; i < 4; ++i) {
        const uint8_t built = static_cast<uint8_t>(i & 1);
        *flag = built;
        std::memset(table, 0x5a, kTableBytes);
        cGZBufferFontRenderer *a = orig();
        const uint8_t origFlag = *flag;
        const std::vector<uint8_t> origTable(table, table + kTableBytes);
        *flag = built;
        std::memset(table, 0x5a, kTableBytes);
        cGZBufferFontRenderer *b = cGZBufferFontRenderer::Create();
        if (*flag != origFlag || std::memcmp(table, origTable.data(), kTableBytes) != 0)
            ctx.Fail("flag %u before: after Create the original's flag is %u, ours %u; the tables are %s", built,
                     origFlag, *flag, std::memcmp(table, origTable.data(), kTableBytes) != 0 ? "different" : "equal");
        ++ctx.cases;
        if (a == nullptr || b == nullptr) {
            ctx.Fail("Create returned null (orig=%p ours=%p)", a, b);
            return;
        }
        if (!vtpair::SameBytes(a, b, sizeof(cGZBufferFontRenderer)))
            ctx.Fail("created object bytes differ (mRefCount orig=%d ours=%d)", a->mRefCount, b->mRefCount);
        // Exercise virtual dispatch on our created object (QueryInterface, AddRef, Release -> delete).
        void *qiOut = nullptr;
        if (!b->QueryInterface(cGZBufferFontRenderer::kIid, &qiOut) || qiOut != b || b->mRefCount != 1)
            ctx.Fail("virtual QueryInterface failed on created cGZBufferFontRenderer");
        if (b->Release() != 0)
            ctx.Fail("virtual Release did not reach 0 on created cGZBufferFontRenderer");
        ::operator delete(a, sizeof(cGZBufferFontRenderer));
    }
}

namespace {
// ---- the drag-and-drop message filter ----
using DragFilter = cTSWinDragAndDropMessageFilter;
const uint32_t kDragIds[] = {0x6c085f45, 0x8c085f48, 0x8c0a1fcc, 0xac085f43, 0xac085f47, 0xac0fe76d, 0x14, 0x13, 0x77};
uint32_t gHandlerAnswers = 0; // consumed one bit per handler call (bit 0 first); garbage above al
const void *gWindow = nullptr;

bool __cdecl FakeHandler(void *window, DragFilter::Message *message, void *context)
{
    gCalls.push_back({100, window, message->mId, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(context))});
    gCalls.push_back({101, message->mData, message->mArg[0], message->mArg[1]});
    uint32_t bit = gHandlerAnswers & 1;
    gHandlerAnswers >>= 1;
    return bit != 0;
}
void __fastcall WindowMessage(const void *self, void *, DragFilter::Message *message)
{
    gCalls.push_back({3, self, message->mId, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(message->mData))});
    gCalls.push_back({4, nullptr, message->mArg[0], message->mArg[1]});
}
void *gWindowVTable[4] = {};

// A filter built with our constructor-less layout (placement new: the map is ours, the same layout as the game's);
// handlers for the ids whose bit is set in `mask`, contexts 0x100 + index.
DragFilter *NewFilter(void *buffer, uint32_t mask)
{
    auto *f = new (buffer) DragFilter;
    f->mRefCount = 1;
    for (uint32_t k = 0; k < 9; ++k)
        if (mask >> k & 1)
            f->mHandlers[kDragIds[k]] = {&FakeHandler, reinterpret_cast<void *>(static_cast<uintptr_t>(0x100 + k))};
    return f;
}
} // namespace

// DoMessage and Dispatch: every drag id and others, handlers present or not for each, handlers answering true / false
// in scripted order (Dispatch's double call for the plain drag ids shows up as two calls), the drag data's +0x18 / +0x24
// pointing at the window or elsewhere: the result byte and the full call log (handlers with their message, the
// window's slot 3 with the message it is sent) compared.
DIFF_TEST(DragAndDropFilter_DoMessage, 0x7452a6)
{
    gWindowVTable[3] = reinterpret_cast<void *>(&WindowMessage);
    const void *window[2] = {gWindowVTable, nullptr};
    auto doMessage = ctx.Original<uint32_t(__thiscall *)(void *, void *, void *)>(0x7452a6);
    auto dispatch = ctx.Original<uint32_t(__thiscall *)(void *, void *, void *)>(0x74537f);
    std::mt19937 rng(0x49470012);
    alignas(8) uint8_t buffer[2][sizeof(DragFilter)];
    for (int i = 0; i < 6000; ++i) {
        uint32_t mask = rng() % 4 == 0 ? 0x1ff : rng() & 0x1ff;
        uint32_t answers = rng();
        uint32_t id = rng() % 10 == 0 ? rng() : kDragIds[rng() % 9];
        void *data[10];
        for (void *&d : data) d = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));
        if (rng() % 2) data[6] = window;  // +0x18
        if (rng() % 2) data[9] = window;  // +0x24
        bool direct = rng() % 4 == 0;     // Dispatch alone
        DragFilter::Message message = {id, data, {rng(), rng()}};
        uint32_t result[2];
        std::vector<Call> calls[2];
        for (int side = 0; side < 2; ++side) {
            DragFilter *f = NewFilter(buffer[side], mask);
            DragFilter::Message m = message;
            gHandlerAnswers = answers;
            gCalls.clear();
            if (side == 0)
                result[0] = (direct ? dispatch(f, window, &m) : doMessage(f, window, &m)) & 0xff;
            else
                result[1] = direct ? f->Dispatch(window, &m) : f->FilterMessage(window, &m);
            calls[side] = gCalls;
            if (std::memcmp(&m, &message, sizeof m) != 0) ctx.Fail("side %d changed the message", side);
            f->mHandlers.~unordered_map();
        }
        ++ctx.cases;
        if (result[0] != result[1] || calls[0] != calls[1]) {
            ctx.Fail("%s id 0x%08x mask 0x%03x answers 0x%08x: original %u (%zu calls), ours %u (%zu calls)",
                     direct ? "Dispatch" : "DoMessage", id, mask, answers, result[0], calls[0].size(), result[1],
                     calls[1].size());
            return;
        }
    }
}

// SetHandler: random sequences of registrations (new ids and overwrites) on both sides, then every id's handler and
// context, and the number of entries, compared. The original inserts through its own (non-library) try_emplace.
DIFF_TEST(DragAndDropFilter_SetHandler, 0x7453d9)
{
    auto orig = ctx.Original<void(__thiscall *)(void *, uint32_t, void *, void *)>(0x7453d9);
    std::mt19937 rng(0x49470013);
    alignas(8) uint8_t buffer[2][sizeof(DragFilter)];
    for (int i = 0; i < 500; ++i) {
        DragFilter *f[2] = {NewFilter(buffer[0], 0), NewFilter(buffer[1], 0)};
        int n = static_cast<int>(rng() % 40);
        for (int k = 0; k < n; ++k) {
            uint32_t id = rng() % 3 ? rng() % 50 : rng();
            auto fn = reinterpret_cast<DragFilter::HandlerFn>(static_cast<uintptr_t>(rng()));
            void *context = reinterpret_cast<void *>(static_cast<uintptr_t>(rng()));
            orig(f[0], id, reinterpret_cast<void *>(fn), context);
            f[1]->SetHandler(id, fn, context);
        }
        ++ctx.cases;
        bool same = f[0]->mHandlers.size() == f[1]->mHandlers.size();
        for (auto &entry : f[1]->mHandlers) {
            auto it = f[0]->mHandlers.find(entry.first);
            if (it == f[0]->mHandlers.end() || it->second.mFn != entry.second.mFn ||
                it->second.mContext != entry.second.mContext)
                same = false;
        }
        if (!same) ctx.Fail("case %d: %d registrations give different maps", i, n);
        f[0]->mHandlers.~unordered_map();
        f[1]->mHandlers.~unordered_map();
    }
}

// The destructor: filters with 0..9 handlers; the frees (FreeRecorder: count; the map's nodes and bucket vector) and
// the vtable word compared.
DIFF_TEST(DragAndDropFilter_Destruct, 0x74526d)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x74526d);
    std::mt19937 rng(0x49470014);
    alignas(8) uint8_t buffer[sizeof(DragFilter)];
    for (int i = 0; i < 500; ++i) {
        uint32_t mask = rng() & 0x1ff;
        size_t frees[2];
        const void *vtable[2];
        for (int side = 0; side < 2; ++side) {
            DragFilter *f = NewFilter(buffer, mask);
            difftest::FreeRecorder rec;
            if (side == 0) orig(f);
            else ClassesRound4Adapters::DragFilterDestruct(f, nullptr);
            rec.Stop();
            frees[side] = rec.Count();
            std::memcpy(&vtable[side], f, sizeof(vtable[side]));
        }
        ++ctx.cases;
        if (frees[0] != frees[1] || !vtpair::Same(vtable[0], vtable[1]))
            ctx.Fail("mask 0x%03x: original %zu frees, ours %zu; vtables %p / %p", mask, frees[0], frees[1], vtable[0],
                     vtable[1]);
    }
}
