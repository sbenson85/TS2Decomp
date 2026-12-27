// Differential test for the device state commands' compiler vtables (src/gz/RenderStates.h): what our objects carry in
// place of the image's tables. Dispatch on whole tables: a random state with the image's table through the image's slots,
// the same state with our table through ours (slot 0 our compiler's deleting destructor, slot 1 CloneInto), CloneInto's
// destinations and the deleting destructor's result, frees and surviving bytes compared (the vtable word as a pair).
// cStateHeader's slot 1 is the image's _purecall, ours our CRT's. Each image slot's hook must be the adapter expected
// here (RenderStateAdapters), which covers a game-built state reaching the code under test.
// Not checked (dropped with the hand-built tables): that an owned static for the table equals the image's table. The
// states are compiler classes now, so there is no owned table object; the dispatch comparison above stands for it.
#include "difftest.h"
#include "free_recorder.h"

#include "game/game.h" // GameAddress: the image's tables
#include "gz/RenderStateAdapters.h"
#include "gz/RenderStates.h"
#include "hook/hooks.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

extern "C" int __cdecl _purecall();

using namespace nGZGraphic4;

namespace {

void Fill(std::mt19937 &rng, uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; ++i) p[i] = static_cast<uint8_t>(rng());
}

// Slot 0's bodies are folded by state size: the adapter the hook table names for a state of `size` bytes.
template <class State> void *Deleting() { return reinterpret_cast<void *>(&RenderStateAdapters::DeletingDestructor<State>); }
void *ExpectedDeleting(size_t size)
{
    const struct {
        size_t size;
        void *adapter;
    } kFamilies[] = {
        {sizeof(cStateHeader), Deleting<cStateHeader>()},
        {sizeof(cAlphaBlendState), Deleting<cAlphaBlendState>()},
        {sizeof(cDepthRangeState), Deleting<cDepthRangeState>()},
        {sizeof(cStencilFunctionState), Deleting<cStencilFunctionState>()},
        {sizeof(cTextureBlendState), Deleting<cTextureBlendState>()},
        {sizeof(cRenderTargetsState), Deleting<cRenderTargetsState>()},
        {sizeof(cViewportState), Deleting<cViewportState>()},
        {sizeof(cFogState), Deleting<cFogState>()},
        {sizeof(cFFMaterial), Deleting<cFFMaterial>()},
        {sizeof(cFFLight), Deleting<cFFLight>()},
    };
    for (const auto &f : kFamilies)
        if (f.size == size) return f.adapter;
    return nullptr;
}

// A state the game built carries the image's table, so every slot of it must be hooked with the adapter expected
// (a null second expectation: cStateHeader's slot 1, the image's _purecall).
void CheckImageSlotsHooked(difftest::Context &ctx, uint32_t vtable, void *slot0, void *slot1)
{
    const uint32_t base = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(GameAddress<void>(0)));
    const uint32_t *image = GameAddress<uint32_t>(vtable);
    void *const expected[2] = {slot0, slot1};
    for (size_t i = 0; i < (slot1 ? 2u : 1u); ++i) {
        const void *replacement = nullptr;
        for (const HookSpec *h : RegisteredHooks())
            if (h->rva == image[i] - base) replacement = h->replacement;
        ++ctx.cases;
        if (!expected[i] || replacement != expected[i])
            ctx.Fail("0x%x slot %zu: the image's entry %x is hooked with %p, expected %p", vtable, i, image[i] - base,
                     replacement, expected[i]);
    }
}

// Dispatch on whole tables: CloneInto (slot 1) and the deleting destructor (slot 0, flags 0, 1 and random) through the
// image's table on one side and ours on the other, on the same random state (its vtable word set to the table used).
template <class State> void CheckDispatch(difftest::Context &ctx, uint32_t seed)
{
    CheckImageSlotsHooked(ctx, State::kVTable, ExpectedDeleting(sizeof(State)),
                          reinterpret_cast<void *>(&RenderStateAdapters::CloneInto<State>));
    const void *const *ours = vtpair::OurTable(State::kVTable);
    if (!ours) {
        ctx.Fail("0x%x: no vtable pair", State::kVTable);
        return;
    }
    constexpr size_t n = sizeof(State);
    constexpr size_t kSlack = 16;
    const void *const *image = GameAddress<const void *const>(State::kVTable);
    const void *const *tables[2] = {image, ours};
    std::mt19937 rng(seed);
    using Clone = void(__thiscall *)(const void *, void *);
    using Delete = void *(__thiscall *)(void *, uint32_t);
    for (int i = 0; i < 2000; ++i) {
        alignas(16) uint8_t src[2][n], dst[2][n + kSlack];
        Fill(rng, src[0], n);
        Fill(rng, dst[0], n + kSlack);
        std::memcpy(dst[1], dst[0], n + kSlack);
        for (int side = 0; side < 2; ++side) {
            std::memcpy(src[side], src[0], n);
            std::memcpy(src[side], &tables[side], 4);
            reinterpret_cast<Clone>(tables[side][1])(src[side], dst[side]);
        }
        ++ctx.cases;
        if (!vtpair::SameBytes(dst[0], dst[1], n + kSlack)) {
            ctx.Fail("0x%x case %d: CloneInto through the tables differs", State::kVTable, i);
            return;
        }
    }
    for (int i = 0; i < 400; ++i) {
        const uint32_t flags = i % 4 == 0 ? 0 : i % 4 == 1 ? 1 : static_cast<uint32_t>(rng());
        uint8_t bytes[n];
        Fill(rng, bytes, n);
        uint8_t *blocks[2];
        void *results[2];
        bool freed[2];
        size_t frees[2];
        for (int side = 0; side < 2; ++side) {
            blocks[side] = static_cast<uint8_t *>(::operator new(n));
            std::memcpy(blocks[side], bytes, n);
            std::memcpy(blocks[side], &tables[side], 4);
            difftest::FreeRecorder rec;
            results[side] = reinterpret_cast<Delete>(tables[side][0])(blocks[side], flags);
            rec.Stop();
            freed[side] = rec.Freed(blocks[side]);
            frees[side] = rec.Count();
        }
        ++ctx.cases;
        bool same = results[0] == blocks[0] && results[1] == blocks[1] && freed[0] == freed[1] && frees[0] == frees[1];
        if (same && !freed[0]) same = vtpair::SameBytes(blocks[0], blocks[1], n);
        for (int side = 0; side < 2; ++side)
            if (!freed[side]) ::operator delete(blocks[side]);
        if (!same) {
            ctx.Fail("0x%x flags 0x%x: the deleting destructors through the tables differ", State::kVTable, flags);
            return;
        }
    }
}

} // namespace

DIFF_TEST(RenderStates_OwnTable_cStateHeader, 0xd9c594)
{
    const void *const *ours = vtpair::OurTable(cStateHeader::kVTable);
    ++ctx.cases;
    if (!ours || ours[1] != reinterpret_cast<const void *>(&_purecall)) {
        ctx.Fail("cStateHeader: no pair, or slot 1 is not _purecall");
        return;
    }
    CheckImageSlotsHooked(ctx, cStateHeader::kVTable, ExpectedDeleting(sizeof(cStateHeader)), nullptr);
    // Slot 0 only (slot 1 is pure): the destructor through each table, flags 0 (the block survives) and 1.
    using Delete = void *(__thiscall *)(void *, uint32_t);
    const void *const *image = GameAddress<const void *const>(cStateHeader::kVTable);
    for (uint32_t flags = 0; flags < 2; ++flags) {
        uint8_t *blocks[2];
        bool freed[2];
        void *results[2];
        for (int side = 0; side < 2; ++side) {
            blocks[side] = static_cast<uint8_t *>(::operator new(8));
            std::memset(blocks[side], 0x5a, 8);
            difftest::FreeRecorder rec;
            results[side] = reinterpret_cast<Delete>((side ? ours : image)[0])(blocks[side], flags);
            rec.Stop();
            freed[side] = rec.Freed(blocks[side]);
        }
        ++ctx.cases;
        if (results[0] != blocks[0] || results[1] != blocks[1] || freed[0] != freed[1] ||
            (!freed[0] && !vtpair::SameBytes(blocks[0], blocks[1], 8)))
            ctx.Fail("cStateHeader flags %u: the deleting destructors through the tables differ", flags);
        for (int side = 0; side < 2; ++side)
            if (!freed[side]) ::operator delete(blocks[side]);
    }
}

DIFF_TEST(RenderStates_OwnTable_cAlphaBlendState, 0xd9c5f4) { CheckDispatch<cAlphaBlendState>(ctx, 0xd9c5f4); }
DIFF_TEST(RenderStates_OwnTable_cAlphaTestFunction, 0xd9c60c) { CheckDispatch<cAlphaTestFunction>(ctx, 0xd9c60c); }
DIFF_TEST(RenderStates_OwnTable_cAlphaTestState, 0xd9c600) { CheckDispatch<cAlphaTestState>(ctx, 0xd9c600); }
DIFF_TEST(RenderStates_OwnTable_cClippingState, 0xd9c5e8) { CheckDispatch<cClippingState>(ctx, 0xd9c5e8); }
DIFF_TEST(RenderStates_OwnTable_cColorScalarState, 0xd9c624) { CheckDispatch<cColorScalarState>(ctx, 0xd9c624); }
DIFF_TEST(RenderStates_OwnTable_cColorWriteEnableState, 0xda00dc) { CheckDispatch<cColorWriteEnableState>(ctx, 0xda00dc); }
DIFF_TEST(RenderStates_OwnTable_cCullModeState, 0xd9c5c4) { CheckDispatch<cCullModeState>(ctx, 0xd9c5c4); }
DIFF_TEST(RenderStates_OwnTable_cDepthTestFunction, 0xda0504) { CheckDispatch<cDepthTestFunction>(ctx, 0xda0504); }
DIFF_TEST(RenderStates_OwnTable_cDepthTestState, 0xd9c5b8) { CheckDispatch<cDepthTestState>(ctx, 0xd9c5b8); }
DIFF_TEST(RenderStates_OwnTable_cFFLightingState, 0xda0224) { CheckDispatch<cFFLightingState>(ctx, 0xda0224); }
DIFF_TEST(RenderStates_OwnTable_cFillModeState, 0xda00c4) { CheckDispatch<cFillModeState>(ctx, 0xda00c4); }
DIFF_TEST(RenderStates_OwnTable_cShadingState, 0xda00d0) { CheckDispatch<cShadingState>(ctx, 0xda00d0); }
DIFF_TEST(RenderStates_OwnTable_cSpecularAddState, 0xda0704) { CheckDispatch<cSpecularAddState>(ctx, 0xda0704); }
DIFF_TEST(RenderStates_OwnTable_cStencilOperationState, 0xda05d4) { CheckDispatch<cStencilOperationState>(ctx, 0xda05d4); }
DIFF_TEST(RenderStates_OwnTable_cTexCoordInterpolationState, 0xda092c) { CheckDispatch<cTexCoordInterpolationState>(ctx, 0xda092c); }
DIFF_TEST(RenderStates_OwnTable_cDepthRangeState, 0xd9c5dc) { CheckDispatch<cDepthRangeState>(ctx, 0xd9c5dc); }
DIFF_TEST(RenderStates_OwnTable_cFFPerVertexColorState, 0xda0254) { CheckDispatch<cFFPerVertexColorState>(ctx, 0xda0254); }
DIFF_TEST(RenderStates_OwnTable_cFFTextureCoordsSourceState, 0xda0260) { CheckDispatch<cFFTextureCoordsSourceState>(ctx, 0xda0260); }
DIFF_TEST(RenderStates_OwnTable_cFFTextureTransformTypeState, 0xda0278) { CheckDispatch<cFFTextureTransformTypeState>(ctx, 0xda0278); }
DIFF_TEST(RenderStates_OwnTable_cStencilState, 0xda05bc) { CheckDispatch<cStencilState>(ctx, 0xda05bc); }
DIFF_TEST(RenderStates_OwnTable_cTextureAddressingState, 0xd9c630) { CheckDispatch<cTextureAddressingState>(ctx, 0xd9c630); }
DIFF_TEST(RenderStates_OwnTable_cStencilFunctionState, 0xda05c8) { CheckDispatch<cStencilFunctionState>(ctx, 0xda05c8); }
DIFF_TEST(RenderStates_OwnTable_cTextureFilterState, 0xd9c63c) { CheckDispatch<cTextureFilterState>(ctx, 0xd9c63c); }
DIFF_TEST(RenderStates_OwnTable_cTextureMipFilterState, 0xd9c648) { CheckDispatch<cTextureMipFilterState>(ctx, 0xd9c648); }
DIFF_TEST(RenderStates_OwnTable_cFFEnabledLights, 0xda023c) { CheckDispatch<cFFEnabledLights>(ctx, 0xda023c); }
DIFF_TEST(RenderStates_OwnTable_cTextureBlendState, 0xd9c618) { CheckDispatch<cTextureBlendState>(ctx, 0xd9c618); }
DIFF_TEST(RenderStates_OwnTable_cRenderTargetsState, 0xd9ff54) { CheckDispatch<cRenderTargetsState>(ctx, 0xd9ff54); }
DIFF_TEST(RenderStates_OwnTable_cScissorTestState, 0xd9ff60) { CheckDispatch<cScissorTestState>(ctx, 0xd9ff60); }
DIFF_TEST(RenderStates_OwnTable_cViewportState, 0xd9c5d0) { CheckDispatch<cViewportState>(ctx, 0xd9c5d0); }
DIFF_TEST(RenderStates_OwnTable_cFogState, 0xda00e8) { CheckDispatch<cFogState>(ctx, 0xda00e8); }
DIFF_TEST(RenderStates_OwnTable_cFFMaterial, 0xda0248) { CheckDispatch<cFFMaterial>(ctx, 0xda0248); }
DIFF_TEST(RenderStates_OwnTable_cFFTextureMatrixState, 0xda026c) { CheckDispatch<cFFTextureMatrixState>(ctx, 0xda026c); }
DIFF_TEST(RenderStates_OwnTable_cFFLight, 0xda0230) { CheckDispatch<cFFLight>(ctx, 0xda0230); }

// Every registered vtable pair is reachable: none hidden by another entry with the same game table (cTargetsCommand,
// DynamicScissor and DynamicViewport share a render state's).
DIFF_TEST(RenderStates_VtPairsReachable, 0xd9ff60)
{
    size_t count = 0;
    const vtpair::Pair *pairs = vtpair::Pairs(count);
    for (size_t i = 0; i < count; ++i) {
        ++ctx.cases;
        if (vtpair::ToGame(pairs[i].ours) != pairs[i].game ||
            !vtpair::IsTableOf(pairs[i].ours, vtpair::Side::Ours, pairs[i].gameRva))
            ctx.Fail("%s: the pair of game table 0x%x is shadowed", pairs[i].name, pairs[i].gameRva);
    }
}

