// Differential test for cMacroDefinition's vtable (lane 261204b): the definitions our constructor makes carry our
// compiler's table (vt_pairs) where the game's carry 0xe7db0c. Slot for slot, the image's table and ours run on the same
// words: slots 1-4 (cRZRefCount's Release, AddRef, RemoveRef and count) on random counts (Release only with a count of
// 2 or more, where it deletes nothing). Slot 0 (the deleting destructor) through our table is tested with the hooked
// bodies in gz_macro_definition.cpp (cMacroDefinition_Destruct).
#include "difftest.h"

#include "game/game.h"
#include "gz/MacroDefinition.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <random>

using nGZCommandParser::cMacroDefinition;

namespace {

constexpr uint32_t kSlots = 5;

uint32_t P(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }

using Ret0Fn = uint32_t(__thiscall *)(void *);

const void *const *OurSlots() { return static_cast<const void *const *>(cMacroDefinition::OwnVTable()); }

} // namespace

DIFF_TEST(cMacroDefinition_Slots, 0xe7db0c)
{
    std::mt19937 gen(0xe7db0c);
    const uint32_t *image = GameAddress<uint32_t>(cMacroDefinition::kVTable);
    const void *const *ours = OurSlots();
    for (uint32_t i = 1; i < kSlots; ++i) {
        for (int c = 0; c < 200; ++c) {
            uint32_t words[8];
            for (auto &w : words) w = gen();
            // Counts around the edges: 0, 1, 2, the top, random.
            const uint32_t kinds[] = {0, 1, 2, 0xffffffffu, 0x80000000u, words[1]};
            words[1] = kinds[gen() % 6];
            if (i == 1 && words[1] < 2) words[1] += 2;
            uint32_t saved[8];
            std::memcpy(saved, words, sizeof(words));
            words[0] = P(image);
            const uint32_t ra = reinterpret_cast<Ret0Fn>(image[i])(words);
            uint32_t after[8];
            std::memcpy(after, words, sizeof(words));
            std::memcpy(words, saved, sizeof(words));
            words[0] = P(ours);
            const uint32_t rb = reinterpret_cast<Ret0Fn>(ours[i])(words);
            ++ctx.cases;
            if (ra != rb) ctx.Fail("slot %u case %d (count %x): returned %x, the image's table %x", i, c, saved[1], rb, ra);
            if (!vtpair::Same(after[0], words[0]) || std::memcmp(after + 1, words + 1, sizeof(words) - 4) != 0)
                ctx.Fail("slot %u case %d (count %x): count %x, the image's table's %x", i, c, saved[1], words[1], after[1]);
        }
    }
}
