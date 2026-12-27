// Differential test for cTSKeyXlate (src/ts/cTSKeyXlate.cpp): TranslateKey 0x1e5770 (ret 8), the key translation rule
// of the saved-data segment. The original runs on a block holding the rule's two groups at +0xc and +0x10 (the slot
// reads nothing else of the object); ours is a real cTSKeyXlate built from the same groups. Keys are drawn so the key's
// group is the rule's source about half the time, and an equal source and destination, a key already in the
// destination and the all-ones groups the segment setup uses are all drawn. `to` starts as junk in both. Compared: the
// answer and the whole key written.
#include "difftest.h"
#include "ts/cTSKeyXlate.h"

#include <cstring>
#include <random>

namespace {

using TranslateFn = bool(__thiscall *)(void *self, const cGZPersistResourceKey *from, cGZPersistResourceKey *to);

constexpr uint32_t kSpecialGroups[] = {0u, 1u, 0xfffffffeu, 0xffffffffu, 0x80000000u};

uint32_t DrawGroup(std::mt19937 &rng)
{
    return (rng() & 3) == 0 ? kSpecialGroups[rng() % 5] : rng();
}

} // namespace

DIFF_TEST(TS_KeyXlateTranslateKey, 0x1e5770)
{
    auto original = ctx.Original<TranslateFn>(0x1e5770);
    std::mt19937 rng(0x1e5770);
    for (int i = 0; i < 40000; ++i) {
        const uint32_t fromGroup = DrawGroup(rng);
        const uint32_t toGroup = (rng() & 7) == 0 ? fromGroup : DrawGroup(rng);

        uint32_t block[5];
        for (uint32_t &word : block) word = rng();
        block[3] = fromGroup;
        block[4] = toGroup;
        cTSKeyXlate rule(fromGroup, toGroup);

        cGZPersistResourceKey from;
        from.type = rng();
        from.group = (rng() & 1) ? fromGroup : ((rng() & 1) ? toGroup : DrawGroup(rng));
        from.instance = rng();
        from.resource = rng();

        cGZPersistResourceKey toOriginal, toOurs;
        uint32_t junk[4];
        for (uint32_t &word : junk) word = rng();
        std::memcpy(&toOriginal, junk, sizeof(junk));
        std::memcpy(&toOurs, junk, sizeof(junk));

        const bool a = original(block, &from, &toOriginal);
        const bool b = rule.TranslateKey(&from, &toOurs);
        ++ctx.cases;
        if (a != b)
            ctx.Fail("answer: original %d, ours %d (group %08x, rule %08x -> %08x)", a, b, from.group, fromGroup,
                     toGroup);
        if (std::memcmp(&toOriginal, &toOurs, sizeof(toOriginal)) != 0)
            ctx.Fail("key written differs (group %08x, rule %08x -> %08x)", from.group, fromGroup, toGroup);
    }
}
