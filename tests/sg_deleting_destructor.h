// The compiler's deleting destructor of a class nothing derives from it for, compared with the game's: the object is
// destroyed, and its block freed (with its size) when the flag asks for it.
//
// Each side builds its object in a block of operator new. The game's destructor is called by its address, ours through
// the object's own table as `delete` calls it. Compared: the answer, whether the block was freed and with what size, how
// many blocks were, and the object's own words (`words`). The vtable words a destructor leaves are not: nothing reads
// them once the object is gone.
#pragma once
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "shape.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <random>
#include <vector>

namespace sgdelete {

using DeletingFn = void *(__thiscall *)(void *object, uint32_t flags);

struct Case {
    uint32_t rva;  // the game's deleting destructor
    uint32_t size; // the class's
    unsigned slot; // the destructor's slot in the table at +0
    std::initializer_list<uint32_t> words; // the object's own words: each gets a random value before the call
};

template <class BuildOriginal, class MakeOurs>
void Compare(difftest::Context &ctx, const Case &c, BuildOriginal buildOriginal, MakeOurs makeOurs)
{
    uint32_t freedBlocks = 0, keptBlocks = 0;
    for (const uint32_t seed : fuzz::Seeds(32)) {
        const uint32_t flags = seed % 2;
        std::vector<uint32_t> seen[2];
        for (int side = 0; side < 2; ++side) {
            const bool original = side == 0;
            std::mt19937 rng(seed);
            void *object;
            if (original) {
                object = ::operator new(c.size);
                std::memset(object, 0xcd, c.size);
                buildOriginal(object);
            } else {
                object = makeOurs();
            }
            for (const uint32_t offset : c.words) {
                const uint32_t value = rng();
                std::memcpy(static_cast<uint8_t *>(object) + offset, &value, 4);
            }
            const DeletingFn destroy = original ? ctx.Original<DeletingFn>(c.rva)
                                                : reinterpret_cast<DeletingFn>(shape::VTableAt(object, 0)[c.slot]);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            void *const answer = destroy(object, flags);
            deletes.End();
            const bool freed = deletes.Deleted(object);
            seen[side] = {uint32_t(answer == object), uint32_t(freed), uint32_t(deletes.Is(0, object, c.size)),
                          uint32_t(deletes.Count())};
            for (const uint32_t offset : c.words) seen[side].push_back(shape::Word(object, offset));
            if (original) ++(freed ? freedBlocks : keptBlocks);
            deletes.Release();
            if (!freed) ::operator delete(object);
        }
        ++ctx.cases;
        if (seen[0] != seen[1]) return ctx.Fail("deleting destructor %x, flags %u differ (seed %u)", c.rva, flags, seed);
    }
    fuzz::RequireOccurred(ctx, "the block was freed", freedBlocks);
    fuzz::RequireOccurred(ctx, "the block was kept", keptBlocks);
}

} // namespace sgdelete
