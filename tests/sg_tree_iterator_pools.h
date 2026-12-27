#pragma once
// The composition tree iterators' four pools (cCompositionTreeIterator::kPool: preorder, const preorder, postorder,
// const postorder; sg/cCompositionTreeIterators.h) for differential tests, both sides on the same game cells: a test
// region of pages, page fakes for the allocator's slots 2 / 3 (the octree test's pattern). Shared by
// tests/sg_tree_iterators.cpp (lane OP) and tests/sg_object_templates.cpp (lane 261125h: slots 43 / 44 of the cIObjectV
// instantiation, whose iterators differ in their class and so in the pool they come from).
#include "sgfx.h"

#include "game/game.h"
#include "rz/RZFixedAllocator.h"
#include "sg/cCompositionTreeIterators.h"

#include <windows.h>

#include <cstring>
#include <random>
#include <vector>

namespace sgpools {

constexpr uint32_t kPoolTag = 0x76000000;
// The fill words the code under test never writes are only noted, never read for their value, so they must not depend on
// where the heap happens to be. Fully random, any of them can land inside a block the world registered (tree nodes, object
// prefixes: heap blocks, at addresses that differ between the sides and between a lone run and a full-suite run) and
// then log as that block's tag | offset on one side and as something else on the other. With the top 12 bits set
// (0xfff00000 and up, the very top of the address space, where no block lives) a fill word is never in any range, a fake
// or the stack, so it logs as itself on both sides. The words the code writes (links, iterator state) are noted and
// compared exactly as before. (Lane 261126o, SG_ObjectTemplates_Levels flaking in full-suite runs only: this removes the
// one environment dependence found in the noted pages; the failure itself was never reproduced.)
constexpr uint32_t kNotAnAddress = 0xfff00000;
constexpr uint32_t kDefaultFilter = 0xdef0f117; // either side's default filter, noted alike

// Either side's default branch filter (the original's object at 0x1069ffc, ours DefaultBranchFilter()).
inline uint32_t DefaultFilterOf(bool original)
{
    return original ? drawfx::P(GameAddress<void>(0x1069ffc)) : drawfx::P(nGZSceneGraph::DefaultBranchFilter());
}

template <uint32_t Rva, uint32_t Index> struct Pool {
    static constexpr uint32_t kLog2 = 14;
    static constexpr uint32_t kBlockBytes = 0x9c;
    static constexpr uint32_t kPage = 1u << kLog2;
    static constexpr uint32_t kBlocks = (kPage - 16) / kBlockBytes;
    static constexpr int kPages = 3;
    static inline uint8_t *region = nullptr;
    static inline int next = 0;
    static inline std::vector<uint32_t> freed;
    static inline void *vt[4] = {};
    static inline uint32_t saved[3] = {};

    static uint32_t *Words() { return GameAddress<uint32_t>(Rva); }
    static RZFixedPage *Page(int i) { return reinterpret_cast<RZFixedPage *>(region + uint32_t(i) * kPage); }
    static uint32_t IndexOf(uint32_t p)
    {
        if (!p) return 0xff;
        const uint32_t d = p - drawfx::P(region);
        return d < kPages * kPage && d % kPage == 0 ? d / kPage : 0xfe;
    }
    static void InitPage(RZFixedPage *p)
    {
        p->next = p;
        p->prev = p;
        p->used = 0;
        uint8_t *base = reinterpret_cast<uint8_t *>(p);
        for (uint32_t k = 0; k < kBlocks; ++k) {
            void **block = reinterpret_cast<void **>(base + 16 + k * kBlockBytes);
            *block = k + 1 < kBlocks ? base + 16 + (k + 1) * kBlockBytes : nullptr;
        }
        p->freeList = base + 16;
    }
    static RZFixedPage *__fastcall NewPage(void *, void *)
    {
        if (next >= kPages) {
            drawfx::gErrors.emplace_back("iterator pool: out of pages");
            return nullptr;
        }
        RZFixedPage *p = Page(next++);
        InitPage(p);
        return p;
    }
    static void __fastcall FreePage(void *, void *, RZFixedPage *p) { freed.push_back(IndexOf(drawfx::P(p))); }

    static void Open()
    {
        std::memcpy(saved, Words(), sizeof(saved));
        region = static_cast<uint8_t *>(VirtualAlloc(nullptr, kPages * kPage, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
        vt[2] = reinterpret_cast<void *>(&NewPage);
        vt[3] = reinterpret_cast<void *>(&FreePage);
    }
    static void Close()
    {
        std::memcpy(Words(), saved, sizeof(saved));
        VirtualFree(region, 0, MEM_RELEASE);
        region = nullptr;
    }
    // Random words everywhere (never addresses: kNotAnAddress), then page 0 the current ring of one (its blocks chained),
    // no full ring; the region named.
    static void Reset(uint32_t seed)
    {
        std::mt19937 rng(seed ^ Rva);
        for (uint32_t i = 0; i < kPages * kPage; i += 4) *reinterpret_cast<uint32_t *>(region + i) = rng() | kNotAnAddress;
        next = 1;
        freed.clear();
        InitPage(Page(0));
        Words()[0] = drawfx::P(vt);
        Words()[1] = drawfx::P(Page(0));
        Words()[2] = 0;
        drawfx::AddRange(region, kPages * kPage, kPoolTag | (Index << 20));
    }
    // The rings, the pages handed out and freed, and every word of the pages handed out (pointers normalised; a freed
    // block keeps its iterator's words past the link, so this side's default filter is noted as kDefaultFilter).
    static void Note(const char *label, uint32_t defaultFilter)
    {
        drawfx::Call c;
        c.note = label;
        c.words = {IndexOf(Words()[1]), IndexOf(Words()[2]), uint32_t(next), uint32_t(freed.size())};
        for (uint32_t f : freed) c.words.push_back(f);
        for (int i = 0; i < next; ++i) {
            const uint32_t *page = reinterpret_cast<const uint32_t *>(Page(i));
            c.words.push_back(IndexOf(page[0]));
            c.words.push_back(IndexOf(page[1]));
            c.words.push_back(page[2] ? page[2] - drawfx::P(region) : 0xffffffffu);
            c.words.push_back(page[3]);
            for (uint32_t k = 4; k < kPage / 4; ++k)
                c.words.push_back(page[k] == defaultFilter ? kDefaultFilter : drawfx::Norm(page[k]));
        }
        drawfx::gLog.push_back(std::move(c));
    }
};
using PrePool = Pool<nGZSceneGraph::cCompositionTreePreorderIterator::kPool, 0>;
using ConstPrePool = Pool<nGZSceneGraph::cConstCompositionTreePreorderIterator::kPool, 1>;
using PostPool = Pool<nGZSceneGraph::cCompositionTreePostorderIterator::kPool, 2>;
using ConstPostPool = Pool<nGZSceneGraph::cConstCompositionTreePostorderIterator::kPool, 3>;
static_assert(PrePool::kBlocks == 104);

struct Pools {
    Pools()
    {
        PrePool::Open();
        ConstPrePool::Open();
        PostPool::Open();
        ConstPostPool::Open();
    }
    ~Pools()
    {
        ConstPostPool::Close();
        PostPool::Close();
        ConstPrePool::Close();
        PrePool::Close();
    }
    Pools(const Pools &) = delete;
    Pools &operator=(const Pools &) = delete;
    static void Reset(uint32_t seed)
    {
        PrePool::Reset(seed);
        ConstPrePool::Reset(seed);
        PostPool::Reset(seed);
        ConstPostPool::Reset(seed);
    }
    static void Note(uint32_t defaultFilter)
    {
        PrePool::Note("pre pool", defaultFilter);
        ConstPrePool::Note("const pre pool", defaultFilter);
        PostPool::Note("post pool", defaultFilter);
        ConstPostPool::Note("const post pool", defaultFilter);
    }
};

} // namespace sgpools
