// Differential tests for the table of the six channel type singletons (src/sg/ChannelTypeTable.{h,cpp}, lane 261210e):
// 0xa32560 (fills it, once) and 0xa2db80 (fills it, answers a word).
//
// The singletons' cells (the image's 0x10f5b60.. cells, one per type) hold fake parts, so nothing is built: each fake's
// vbptr points at a table whose word 2 is a random offset, the face the code stores is the part plus that offset.
// Cases:
// the table empty (every cell fake), the table already filled (its first word
// set: nothing changes, the later words kept), and every index 0-7 read. Compared: the answer and the eight table words
// afterwards.
#include "difftest.h"
#include "sg/ChannelTypeTable.h"

#include <cstring>
#include <random>

namespace {

constexpr uint32_t kTable = 0x10f5ea4;
constexpr uint32_t kCells[6] = {0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c, 0x10f5b74, 0x10f5b88}; // F1 F2 F3 F4 XYZ Q

struct FakePart {
    const int32_t *vbtable;
    uint32_t pad[4];
};

// Restores the table and the cells on exit.
struct Saved {
    uint32_t *table;
    uint32_t words[8], cells[6];
    uint32_t *cell[6];
    explicit Saved(difftest::Context &ctx) : table(ctx.image.At<uint32_t>(kTable))
    {
        std::memcpy(words, table, sizeof(words));
        for (int i = 0; i < 6; ++i) cell[i] = ctx.image.At<uint32_t>(kCells[i]), cells[i] = *cell[i];
    }
    ~Saved()
    {
        std::memcpy(table, words, sizeof(words));
        for (int i = 0; i < 6; ++i) *cell[i] = cells[i];
    }
};

template <typename Run> void Cases(difftest::Context &ctx, Run run)
{
    Saved saved(ctx);
    static FakePart parts[6];
    static int32_t vbtables[6][4];
    std::mt19937 rng(0x2db80);
    for (int t = 0; t < 600; ++t) {
        uint32_t result[2];
        uint32_t after[2][8];
        const uint32_t index = rng() % 8;
        const bool filled = rng() % 4 == 0;
        uint32_t preset[8];
        for (uint32_t &w : preset) w = rng() % 3 ? rng() : 0;
        preset[0] = filled ? (rng() | 1) : 0;
        for (int i = 0; i < 6; ++i) {
            vbtables[i][2] = int32_t(rng() % 0x80) - 0x10;
            parts[i].vbtable = vbtables[i];
        }
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::memcpy(saved.table, preset, sizeof(preset));
            for (int i = 0; i < 6; ++i) *saved.cell[i] = uint32_t(uintptr_t(&parts[i]));
            result[side] = run(side, index);
            std::memcpy(after[side], saved.table, sizeof(after[side]));
        }
        ++ctx.cases;
        if (result[0] != result[1]) return ctx.Fail("t%d index %u: answer %08x, ours %08x", t, index, result[0],
                result[1]);
        if (std::memcmp(after[0], after[1], sizeof(after[0])) != 0) return ctx.Fail("t%d index %u: table differs", t,
                index);
    }
}

} // namespace

DIFF_TEST(AnimChannels_TypeTable_At, 0xa2db80)
{
    using Fn = uint32_t(__cdecl *)(uint8_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa2db80), reinterpret_cast<Fn>(&nGZSceneDBAnim::ChannelTypeAt)};
    Cases(ctx, [&](int side, uint32_t index) { return fns[side](uint8_t(index)); });
}

DIFF_TEST(AnimChannels_TypeTable_Fill, 0xa32560)
{
    using Fn = void(__cdecl *)();
    const Fn fns[2] = {ctx.Original<Fn>(0xa32560), &nGZSceneDBAnim::FillChannelTypeTable};
    Cases(ctx, [&](int side, uint32_t) {
        fns[side]();
        return 0u;
    });
}

DIFF_TEST(AnimChannels_TypeTable_WordIndex, 0xa2db40)
{
    using Fn = uint32_t(__cdecl *)(uint32_t);
    const Fn orig = ctx.Original<Fn>(0xa2db40);
    std::mt19937 rng(0x2db40);
    // Test every table entry, the 0xffffffff sentinel past index 30, 0, and random absent words.
    for (uint32_t w : nGZSceneDBAnim::kChannelWords) {
        const uint32_t r0 = orig(w);
        const uint32_t r1 = nGZSceneDBAnim::ChannelWordIndex(w);
        ++ctx.cases;
        if (r0 != r1) return ctx.Fail("word %08x: orig=%u ours=%u", w, r0, r1);
    }
    for (int t = 0; t < 200; ++t) {
        const uint32_t w = rng();
        const uint32_t r0 = orig(w);
        const uint32_t r1 = nGZSceneDBAnim::ChannelWordIndex(w);
        ++ctx.cases;
        if (r0 != r1) return ctx.Fail("t%d word %08x: orig=%u ours=%u", t, w, r0, r1);
    }
}

DIFF_TEST(AnimChannels_TypeTable_WordAt, 0xa2e050)
{
    using Fn = uint32_t(__cdecl *)(uint8_t);
    const Fn orig = ctx.Original<Fn>(0xa2e050);
    for (uint8_t i = 0; i < 32; ++i) {
        const uint32_t r0 = orig(i);
        const uint32_t r1 = nGZSceneDBAnim::ChannelWordAt(i);
        ++ctx.cases;
        if (r0 != r1) return ctx.Fail("index %u: orig=%08x ours=%08x", unsigned(i), r0, r1);
    }
}

DIFF_TEST(AnimChannels_TypeTable_TypeIndex, 0xa2dba0)
{
    using Fn = uint32_t(__cdecl *)(const nGZSceneDBAnim::cIChannelType *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa2dba0), &nGZSceneDBAnim::ChannelTypeIndex};
    Saved saved(ctx);
    static FakePart parts[6];
    static int32_t vbtables[6][4];
    std::mt19937 rng(0x2dba0);
    for (int t = 0; t < 300; ++t) {
        const bool filled = (rng() % 3) == 0;
        uint32_t preset[8];
        for (uint32_t &w : preset) w = rng() % 3 ? rng() : 0;
        preset[0] = filled ? (rng() | 1u) : 0;
        for (int i = 0; i < 6; ++i) {
            vbtables[i][2] = int32_t(rng() % 0x80) - 0x10;
            parts[i].vbtable = vbtables[i];
        }
        // Compute what table entries will be after FillChannelTypeTable so we hit every slot 0..6 and miss (7).
        uint32_t expected[8];
        std::memcpy(expected, preset, sizeof(expected));
        if (!expected[0]) {
            const int order[6] = {0, 2, 3, 5, 4, 1}; // F1, F3, F4, Q, XYZ, F2
            for (int i = 0; i < 6; ++i) {
                const int k = order[i];
                expected[i] = uint32_t(uintptr_t(&parts[k])) + uint32_t(vbtables[k][2]);
            }
        }
        const uint32_t pick = rng() % 10;
        const uint32_t queryWord = pick < 8 ? expected[pick] : (pick == 8 ? 0u : rng());
        const auto *const queryPtr = reinterpret_cast<const nGZSceneDBAnim::cIChannelType *>(uintptr_t(queryWord));

        uint32_t result[2];
        uint32_t after[2][8];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::memcpy(saved.table, preset, sizeof(preset));
            for (int i = 0; i < 6; ++i) *saved.cell[i] = uint32_t(uintptr_t(&parts[i]));
            result[side] = fns[side](queryPtr);
            std::memcpy(after[side], saved.table, sizeof(after[side]));
        }
        ++ctx.cases;
        if (result[0] != result[1]) return ctx.Fail("t%d query=%08x: orig=%u ours=%u", t, queryWord, result[0], result[1]);
        if (std::memcmp(after[0], after[1], sizeof(after[0])) != 0) return ctx.Fail("t%d table differs", t);
    }
}
