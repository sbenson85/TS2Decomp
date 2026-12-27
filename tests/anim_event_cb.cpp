// Differential tests of nTSSG::cAnimEventCB (lane 261215t; src/sg/cAnimEventCB.h/.cpp).
//
// Each side's object comes from its own factory: the game's 0x2b6f40 (new 0x10, constructor 0x2b6ef0) and ours
// cAnimEventCB::Create, driven through its own vtable (the game's 0xdb3edc and our compiler-emitted vtable).
//
//   AnimEventCB_Slots   seeded random sequences of QueryInterface, AddRef, Release, SetEventId (including negative
//                       int16_t values), SetFlags (bit 0 clear/set, upper bits varied), Fire (with TSGlobals cache
//                       0x10cc288 wired to fake cITSGlobals -> fake GscObjectTable -> null or fake cTSObject with
//                       slot 221 MarkPlacementDirty), Write and Read; verifies return values, call logs, object
//                       state via Write/Fire, and final Release destroying the object (zero net heap allocations).
//   AnimEventCB_Dtor    direct differential check of deleting destructor 0x2b6f20 with flags 0 (no free) and flags 1
//                       (sized delete 0x10) and destructor body 0x2b6f10.
//
// Narrowings (stricter than the game): QueryInterface always passes a non-null out pointer (0x2b7000 writes *out
// unconditionally); Read's input stream getters always write their out-parameters (0x2b6f70 ignores return values).
//
// RVAs covered: 0x2b6f40 (Create), 0x2b6ef0 (cAnimEventCB), 0x2b6f10 (~cAnimEventCB), 0x2b6f20 (DeletingDestructor),
// 0x2b7000 (QueryInterface), 0x2b6fc0 (Fire), 0x2b7030 (Write), 0x2b6f70 (Read). Folded cross-family slots
// (AddRef 0x15e520, Release 0x1f5100, SetEventId 0x2b7070, SetFlags 0x14a260) are exercised through both vtables.
#include "difftest.h"
#include "sgfx.h"

#include "sg/cAnimEventCB.h"

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::P;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cAnimEventCB;
using nTSSG::cAnimEventCBAdapters;
using nTSSG::cIAnimEventCB;

constexpr uint32_t kCreateRva = 0x2b6f40;
constexpr uint32_t kDeletingDtorRva = 0x2b6f20;
constexpr uint32_t kTSGlobalsCache = 0x10cc288;
constexpr uint32_t kObjectTag = 0x7c000000;

using CreateFn = cIAnimEventCB *(__cdecl *)();
using DeletingDtorFn = void *(__thiscall *)(void *, uint32_t);

difftest::Context *gCtx;

template <size_t N> constexpr std::array<Slot, N> OneSlot(unsigned idx, Slot slot)
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[idx] = slot;
    return t;
}

inline constexpr auto kGlobalsSlots = OneSlot<27>(26, {0, Ret::Int, true, "GetObjectTable", ""});
inline constexpr drawfx::Iface kGlobalsIface{"cITSGlobals", 27, kGlobalsSlots.data(), false, drawfx::kTestTable};

inline constexpr auto kObjTableSlots = OneSlot<30>(29, {1, Ret::Int, true, "FindObject", "u"});
inline constexpr drawfx::Iface kObjTableIface{"GscObjectTable", 30, kObjTableSlots.data(), false, drawfx::kTestTable};

struct FakeTSObject {
    void *const *vtable;
};
void __fastcall FakeMarkPlacementDirty(FakeTSObject *, void *)
{
    drawfx::Note("MarkPlacementDirty", 1u);
}

inline constexpr Slot kIStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {1, Ret::Int, false, "Skip", "u"},
    {1, Ret::Int, false, "GetSint8", "a"},       {1, Ret::Int, false, "GetUint8", "a"},
    {1, Ret::Int, false, "GetSint16", "a"},      {1, Ret::Int, false, "GetUint16", "a"},
    {1, Ret::Int, true, "GetSint32", "a"},       {1, Ret::Int, true, "GetUint32", "a"},
};
inline constexpr drawfx::Iface kIStream{"cIGZIStream", 10, kIStreamSlots, false, drawfx::kTestTable};

inline constexpr Slot kOStreamSlots[] = {
    {2, Ret::Int, true, "QueryInterface", "ua"}, {0, Ret::Int, true, "AddRef", ""},
    {0, Ret::Int, true, "Release", ""},          {0, Ret::Int, false, "", ""},
    {0, Ret::Int, false, "", ""},                {1, Ret::Int, false, "SetUint8", "b"},
    {1, Ret::Int, false, "SetSint16", "u"},      {1, Ret::Int, false, "SetUint16", "u"},
    {1, Ret::Int, true, "SetSint32", "u"},       {1, Ret::Int, true, "SetUint32", "u"},
};
inline constexpr drawfx::Iface kOStream{"cIGZOStream", 10, kOStreamSlots, false, drawfx::kTestTable};

struct World {
    Fake globals;
    Fake objTable;
    void *tsObjectVt[222];
    FakeTSObject tsObject;
    Fake in;
    Fake out;
    bool findReturnsObject = false;
    std::vector<uint32_t> words;
    size_t wordAt = 0;
};
World w;

uint32_t GetObjectTableHandler(Fake &, const uint32_t *) { return P(&w.objTable); }

uint32_t FindObjectHandler(Fake &, const uint32_t *)
{
    return w.findReturnsObject ? P(&w.tsObject) : 0;
}

uint32_t InWordHandler(Fake &, const uint32_t *a)
{
    const uint32_t val = w.wordAt < w.words.size() ? w.words[w.wordAt++] : 0;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = val;
    return 1;
}

uint32_t OutTrueHandler(Fake &, const uint32_t *) { return 1; }

void BuildWorld(uint32_t seed, drawfx::Cells &cells)
{
    w.globals.Reset<kGlobalsIface>(100);
    w.globals.On(26, &GetObjectTableHandler);
    w.objTable.Reset<kObjTableIface>(101);
    w.objTable.On(29, &FindObjectHandler);
    std::memset(w.tsObjectVt, 0, sizeof(w.tsObjectVt));
    w.tsObjectVt[221] = reinterpret_cast<void *>(&FakeMarkPlacementDirty);
    w.tsObject.vtable = w.tsObjectVt;
    w.in.Reset<kIStream>(103);
    w.in.On(8, &InWordHandler);
    w.in.On(9, &InWordHandler);
    w.out.Reset<kOStream>(104);
    w.out.On(8, &OutTrueHandler);
    w.out.On(9, &OutTrueHandler);
    w.findReturnsObject = (seed & 1) != 0;
    w.words.clear();
    w.wordAt = 0;
    cells.Set(kTSGlobalsCache, &w.globals);
}

uint32_t DrawWord(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 0x8000u | (rng() & 0xffffu);
    case 3: return 0xfffffffeu | (rng() & 1u);
    case 4: return rng() & 0x1fu;
    default: return rng();
    }
}

const uint32_t kIids[] = {1u, cIAnimEventCB::kIid, cIAnimEventCB::kClassId, 0, 2, 0x6c9eaf20, 0x6c9eaf2a};

} // namespace

DIFF_TEST(AnimEventCB_Slots, 0x2b6f40)
{
    gCtx = &ctx;
    sgfx::CheckSides(ctx, "slots", 64, BuildWorld, [&](bool original, std::mt19937 &rng) {
        cIAnimEventCB *const cb = original ? gCtx->Original<CreateFn>(kCreateRva)() : cAnimEventCB::Create();
        drawfx::AddRange(cb, cAnimEventCB::kSize, kObjectTag);
        drawfx::Note("first addref", cb->AddRef());
        // Initial Write/Fire to verify constructor defaults (mObjectId == 0, mFlags == 0).
        drawfx::Note("init write", uint8_t(cb->Write(reinterpret_cast<ifaces::cIGZOStream *>(&w.out))));
        drawfx::Note("init fire", uint8_t(cb->Fire()));

        uint32_t extraRefs = 0;
        for (int k = 0; k < 48; ++k) {
            const unsigned op = rng() % 7;
            drawfx::Note("op", op);
            switch (op) {
            case 0: { // SetEventId with full int16 range (including negatives)
                const int16_t id = static_cast<int16_t>(DrawWord(rng));
                cb->SetEventId(id);
                break;
            }
            case 1: { // SetFlags (bit 0 clear/set + upper bits)
                cb->SetFlags(DrawWord(rng));
                break;
            }
            case 2: { // Fire with object found / not found
                w.findReturnsObject = (rng() % 2) != 0;
                drawfx::Note("fire", uint8_t(cb->Fire()));
                break;
            }
            case 3: { // Write
                drawfx::Note("write", uint8_t(cb->Write(reinterpret_cast<ifaces::cIGZOStream *>(&w.out))));
                break;
            }
            case 4: { // Read
                w.words.clear();
                w.wordAt = 0;
                for (int i = 0; i < 4; ++i) w.words.push_back(DrawWord(rng));
                drawfx::Note("read", uint8_t(cb->Read(reinterpret_cast<ifaces::cIGZIStream *>(&w.in))));
                drawfx::Note("read pos", uint32_t(w.wordAt));
                break;
            }
            case 5: { // QueryInterface
                const uint32_t iid = kIids[rng() % std::size(kIids)];
                void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
                const bool ok = cb->QueryInterface(iid, &out);
                const bool wrote = P(out) != 0x5a5a5a5au;
                drawfx::Note("qi", {iid, uint8_t(ok), uint8_t(wrote), wrote ? drawfx::Norm(P(out)) : 0});
                if (ok) ++extraRefs;
                break;
            }
            default: { // AddRef / Release pair
                if (extraRefs > 0 && rng() % 2 == 0) {
                    drawfx::Note("rel", cb->Release());
                    --extraRefs;
                } else {
                    drawfx::Note("addref", cb->AddRef());
                    ++extraRefs;
                }
                break;
            }
            }
        }
        drawfx::Note("final write", uint8_t(cb->Write(reinterpret_cast<ifaces::cIGZOStream *>(&w.out))));
        while (extraRefs > 0) {
            drawfx::Note("drain rel", cb->Release());
            --extraRefs;
        }
        drawfx::Note("last rel", cb->Release());
    });
}

DIFF_TEST(AnimEventCB_Dtor, 0x2b6f20)
{
    // Test deleting destructor 0x2b6f20 with flags = 0 (no free) and flags = 1 (frees 0x10).
    for (uint32_t flags : {0u, 1u}) {
        if (flags == 0) {
            alignas(cAnimEventCB) uint8_t origBuf[cAnimEventCB::kSize];
            alignas(cAnimEventCB) uint8_t oursBuf[cAnimEventCB::kSize];
            std::memset(origBuf, 0xcd, sizeof(origBuf));
            std::memset(oursBuf, 0xcd, sizeof(oursBuf));
            int64_t origBlocks = 0;
            void *rOrig = nullptr;
            {
                difftest::AllocationCounter origAlloc;
                rOrig = ctx.Original<DeletingDtorFn>(kDeletingDtorRva)(origBuf, 0);
                origBlocks = origAlloc.Blocks();
            }
            int64_t oursBlocks = 0;
            void *rOurs = nullptr;
            {
                difftest::AllocationCounter oursAlloc;
                rOurs = cAnimEventCBAdapters::DeletingDestructor(reinterpret_cast<cAnimEventCB *>(oursBuf), nullptr, 0);
                oursBlocks = oursAlloc.Blocks();
            }
            if (rOrig != origBuf || rOurs != oursBuf || origBlocks != oursBlocks) {
                ctx.Fail("dtor flags=0 mismatch: blocks orig=%lld ours=%lld", origBlocks, oursBlocks);
                return;
            }
        } else {
            void *const origObj = ctx.Original<CreateFn>(kCreateRva)();
            int64_t origBlocks = 0;
            void *rOrig = nullptr;
            {
                difftest::AllocationCounter origAlloc;
                rOrig = ctx.Original<DeletingDtorFn>(kDeletingDtorRva)(origObj, 1);
                origBlocks = origAlloc.Blocks();
            }
            cAnimEventCB *const oursObj = cAnimEventCB::Create();
            int64_t oursBlocks = 0;
            void *rOurs = nullptr;
            {
                difftest::AllocationCounter oursAlloc;
                rOurs = cAnimEventCBAdapters::DeletingDestructor(oursObj, nullptr, 1);
                oursBlocks = oursAlloc.Blocks();
            }
            if (rOrig != origObj || rOurs != oursObj || origBlocks != -1 || oursBlocks != -1) {
                ctx.Fail("dtor flags=1 mismatch: blocks orig=%lld ours=%lld", origBlocks, oursBlocks);
                return;
            }
        }
        ++ctx.cases;
    }
}
