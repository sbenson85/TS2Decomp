// The quad tree cells' pool (0x10cc1e8) for the path planner tests: fresh pages per side, its state normalised.
#pragma once
#include "difftest.h"
#include "game/game.h"
#include "rz/RZFixedAllocator.h"
#include "world/PathPlannerQuadTree.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

using nPathPlanner::cQuadTreeCell;

inline uint32_t PoolWord(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p)); }

// ---- the cells' pool (0x10cc1e8), fresh pages per side --------------------------------------------------------------

using CellPool = rz::cRZFastFixedAllocator2<cQuadTreeCell::kSize>;
constexpr uint32_t kPoolPages = 64; // room for the largest scripted trees (a cut page wraps onto live cells)

struct CellPoolFake {
    uint8_t *region = static_cast<uint8_t *>(
        VirtualAlloc(nullptr, kPoolPages * CellPool::kPageSize, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE));
    unsigned next = 0;
    uint32_t saved[3] = {};
    void *vt[4] = {};
    std::vector<uint32_t> freedPages;
    std::vector<uint32_t> log;
} *gPool = nullptr;

uint32_t PoolNorm(const void *p)
{
    const auto *b = static_cast<const uint8_t *>(p);
    if (!p) return 0;
    if (b >= gPool->region && b < gPool->region + kPoolPages * CellPool::kPageSize)
        return 0x70000000u + PoolWord(b) - PoolWord(gPool->region);
    return 0xeeeeeeeeu;
}

RZFixedPage *InitPage()
{
    auto *page = reinterpret_cast<RZFixedPage *>(gPool->region + (gPool->next++ % kPoolPages) * CellPool::kPageSize);
    page->next = page;
    page->prev = page;
    page->used = 0;
    uint8_t *base = reinterpret_cast<uint8_t *>(page);
    for (uint32_t k = 0; k < CellPool::kBlocks; ++k) {
        void *next = k + 1 < CellPool::kBlocks ? base + CellPool::kHeader + (k + 1) * cQuadTreeCell::kSize : nullptr;
        std::memcpy(base + CellPool::kHeader + k * cQuadTreeCell::kSize, &next, sizeof next);
    }
    page->freeList = base + CellPool::kHeader;
    return page;
}
RZFixedPage *__fastcall FakeNewPage(void *, void *) { return InitPage(); }
void __fastcall FakeFreePage(void *, void *, RZFixedPage *page)
{
    difftest::NotCounted quiet;
    gPool->freedPages.push_back(PoolWord(page) - PoolWord(gPool->region));
}
void *__fastcall PoolSlot0(void *, void *)
{
    gPool->log.push_back(0xdead0000u);
    return nullptr;
}
void __fastcall PoolSlot1(void *, void *, void *) { gPool->log.push_back(0xdead0001u); }

struct PoolScope {
    CellPoolFake fake;
    PoolScope()
    {
        gPool = &fake;
        fake.vt[0] = reinterpret_cast<void *>(&PoolSlot0);
        fake.vt[1] = reinterpret_cast<void *>(&PoolSlot1);
        fake.vt[2] = reinterpret_cast<void *>(&FakeNewPage);
        fake.vt[3] = reinterpret_cast<void *>(&FakeFreePage);
        std::memcpy(fake.saved, GameAddress<void>(cQuadTreeCell::kPool), sizeof(fake.saved));
        // Room up front, so a side's page frees never grow these logs: the growth would free a block of the fixture's
        // inside a test's FreeRecorder window on the first side only (Reset keeps the capacity for the second).
        fake.freedPages.reserve(kPoolPages);
        fake.log.reserve(64);
    }
    ~PoolScope()
    {
        std::memcpy(GameAddress<void>(cQuadTreeCell::kPool), fake.saved, sizeof(fake.saved));
        VirtualFree(fake.region, 0, MEM_RELEASE);
        gPool = nullptr;
    }
    PoolScope(const PoolScope &) = delete;
    void Reset()
    {
        fake.next = 0;
        fake.freedPages.clear();
        fake.log.clear();
        std::memset(fake.region, 0xcd, kPoolPages * CellPool::kPageSize);
        uint32_t *words = GameAddress<uint32_t>(cQuadTreeCell::kPool);
        words[0] = PoolWord(fake.vt);
        words[1] = PoolWord(InitPage());
        words[2] = 0;
    }
    std::vector<uint32_t> State()
    {
        const uint32_t *words = GameAddress<uint32_t>(cQuadTreeCell::kPool);
        std::vector<uint32_t> w{PoolNorm(reinterpret_cast<void *>(uintptr_t(words[1]))), words[2], fake.next};
        for (unsigned i = 0; i < fake.next && i < kPoolPages; ++i) {
            const auto *page = reinterpret_cast<const RZFixedPage *>(fake.region + i * CellPool::kPageSize);
            w.insert(w.end(), {PoolNorm(page->next), PoolNorm(page->prev), PoolNorm(page->freeList), page->used});
        }
        w.insert(w.end(), fake.freedPages.begin(), fake.freedPages.end());
        w.insert(w.end(), fake.log.begin(), fake.log.end());
        return w;
    }
};

} // namespace
