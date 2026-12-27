// Differential tests of the effects parser's registrations of its `particles`, `decal`, `metaParticles`, `model`, `sequence`
// and `light` blocks (0xbe7c30, 0xbecba0, 0xbf1b00, 0xbf30b0, 0xbf43f0, 0xbf93d0: src/gz/ParticleCommands.cpp and
// EffectCommands.cpp; lane 261224g). The parser is a recorder that takes the block. Compared: that the parser is handed one
// block, the block's size, and every word of it and of the memory it leads to (heap blocks by size and content, tables as
// pairs), except the command's name, which is compared by its text (ours is a literal). The heap's blocks come filled, so the
// bytes a registration leaves unwritten are compared too. Narrowing: the parser's state at +0x40 of the block, which the game
// leaves unwritten (0xbecba0, 0xbf30b0, 0xbf43f0 and 0xbf93d0 go from the base's constructor to +0x44) and SetContext
// (0x2c3c40) stores before anything reads it: the original's must be the fill, ours the fill or null (gzcmd::cBlockCommandT's initialiser).
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "gz/CommandLayout.h"
#include "gz/EffectCommands.h"
#include "gz/ParticleCommands.h"
#include "ifaces/cIBaseParserStub.h"
#include "ts/cTSParticlesDescription.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <utility>

namespace {

template <class T> const void *TableOf()
{
    static T object;
    const void *table;
    std::memcpy(&table, &object, sizeof table);
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSParticlesDescription", 0xe8ecb0, &TableOf<cTSParticlesDescription>},
    {"cTSMetaParticlesDescription", 0xe8fb28, &TableOf<cTSMetaParticlesDescription>},
};
REGISTER_VT_PAIRS(kPairs);

// Every block handed out while a registration runs, filled with 0xa5.
struct Allocation {
    const uint8_t *at;
    size_t size;
};
constexpr uint32_t kFillWord = 0xa5a5a5a5;
Allocation gAllocations[2][256];
size_t gAllocationCount[2];
int gSide;

const difftest::HeapWatcher kFill{[](void *block, size_t size) {
                                      std::memset(block, 0xa5, size);
                                      if (gAllocationCount[gSide] < 256) gAllocations[gSide][gAllocationCount[gSide]++] = {static_cast<uint8_t *>(block), size};
                                  },
                                  [](void *, size_t) {}, [](void *) {}};

struct Recorder : ifaces::cIBaseParserStub<Recorder> {
    void *block = nullptr;
    const char *name = nullptr; // the block's as it was registered: the real parser files it under GetName
    int count = 0;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    void RegisterCommand(void *command) override
    {
        block = command;
        name = static_cast<const cParticleEffectCommand *>(command)->mCommandName; // +0x44 in all six
        ++count;
    }
};

const Allocation *Find(int side, uint32_t word)
{
    for (size_t i = 0; i < gAllocationCount[side]; ++i)
        if (reinterpret_cast<uintptr_t>(gAllocations[side][i].at) == word) return &gAllocations[side][i];
    return nullptr;
}

// Compares the original's block with ours, following the words that lead to other blocks.
class Comparison {
public:
    explicit Comparison(difftest::Context &context) : ctx(context) {}

    void Blocks(const char *what, const void *original, const void *ours, bool top)
    {
        const auto [seen, added] = pairs.emplace(original, ours);
        if (!added) {
            if (seen->second != ours) ctx.Fail("%s: two of the original's words lead to one block, ours to two", what);
            return;
        }
        const Allocation *const a = Find(0, Address(original)), *const b = Find(1, Address(ours));
        if (!a || !b || a->size != b->size) {
            ctx.Fail("%s: a block of %zu bytes, ours %zu", what, a ? a->size : 0, b ? b->size : 0);
            return;
        }
        for (size_t offset = 0; offset < a->size; offset += 4) {
            if (top && offset == 0x44) continue;
            uint8_t x[4] = {}, y[4] = {};
            const size_t count = a->size - offset < 4 ? a->size - offset : 4;
            std::memcpy(x, a->at + offset, count);
            std::memcpy(y, b->at + offset, count);
            uint32_t wordX, wordY;
            std::memcpy(&wordX, x, 4);
            std::memcpy(&wordY, y, 4);
            if (vtpair::Same(wordX, wordY)) continue;
            if (top && offset == 0x40 && wordX == kFillWord && wordY == 0) continue;
            if (Find(0, wordX) && Find(1, wordY)) {
                Blocks(what, Pointer(wordX), Pointer(wordY), false);
                continue;
            }
            // A vector's end: the same distance into blocks that are compared through its first word.
            if (InsideSame(wordX, wordY)) continue;
            ctx.Fail("%s: %s+%zx is %08x, ours %08x", what, top ? "the block's " : "a part's ", offset, wordX, wordY);
        }
    }

private:
    static uint32_t Address(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
    static const void *Pointer(uint32_t word) { return reinterpret_cast<const void *>(static_cast<uintptr_t>(word)); }
    static bool InsideSame(uint32_t x, uint32_t y)
    {
        for (size_t i = 0; i < gAllocationCount[0]; ++i)
            for (size_t j = 0; j < gAllocationCount[1]; ++j) {
                const Allocation &a = gAllocations[0][i], &b = gAllocations[1][j];
                const uint32_t distance = x - Address(a.at);
                if (a.size == b.size && distance <= a.size && y - Address(b.at) == distance) return true;
            }
        return false;
    }

    difftest::Context &ctx;
    std::map<const void *, const void *> pairs;
};

void Destroy(void *block, void (*members)(void *))
{
    members(block);
    static_cast<nGZCommandParser::cBlockCommandBase *>(block)->Destruct();
    ::operator delete(block);
}
template <class Block> void DestroyBlock(void *block)
{
    if constexpr (requires(Block *b) { b->mBlock; }) {
        Destroy(block, [](void *b) { std::destroy_at(&static_cast<Block *>(b)->mBlock); });
    } else {
        Destroy(block, [](void *b) {
            std::destroy_at(&static_cast<Block *>(b)->mName);
            std::destroy_at(&static_cast<Block *>(b)->mDescription);
        });
    }
}

template <class Block> void Run(difftest::Context &ctx, uint32_t rva, void (*ours)(nGZCommandParser::cIBaseParser *), const char *name)
{
    using Fn = void(__cdecl *)(void *);
    // The game's operator new through ours, so that the watcher sees it.
    struct Game {
        static void *__cdecl New(size_t size) { return ::operator new(size); }
        static void __cdecl Delete(void *block, size_t) { ::operator delete(block); }
    };
    const shape::CodePatch gameNew(0x824632u, shape::CodeOf(&Game::New)), gameDelete(0x824624u, shape::CodeOf(&Game::Delete));
    Recorder parsers[2];
    for (gSide = 0; gSide < 2; ++gSide) {
        gAllocationCount[gSide] = 0;
        auto *const face = static_cast<ifaces::cIBaseParser *>(&parsers[gSide]);
        difftest::WatchHeap(&kFill);
        if (gSide == 0) ctx.Original<Fn>(rva)(face);
        else ours(reinterpret_cast<nGZCommandParser::cIBaseParser *>(face));
        difftest::WatchHeap(nullptr);
    }
    ++ctx.cases;
    for (const Recorder &parser : parsers)
        if (parser.count != 1 || !parser.block) {
            ctx.Fail("%s: the parser got %d blocks", name, parser.count);
            return;
        }
    if (gAllocationCount[0] != gAllocationCount[1]) ctx.Fail("%s: %zu allocations, ours %zu", name, gAllocationCount[0], gAllocationCount[1]);
    if (const Allocation *const block = Find(0, vtpair::WordAt(&parsers[0].block)); !block || block->size != sizeof(Block))
        ctx.Fail("%s: the original's block isn't %zu bytes", name, sizeof(Block));
    Comparison(ctx).Blocks(name, parsers[0].block, parsers[1].block, true);
    for (const Recorder &parser : parsers) {
        const char *const text = static_cast<const Block *>(parser.block)->mCommandName;
        if (text != parser.name) ctx.Fail("%s: named after its registration", name);
        else if (std::strcmp(text, name) != 0) ctx.Fail("%s: named %s", name, text);
        DestroyBlock<Block>(parser.block);
    }
}

} // namespace

DIFF_TEST(EffectBlocks_RegisterParticles, 0xbe7c30) { Run<cParticleEffectCommand>(ctx, 0xbe7c30, &RegisterParticleEffectBlock, "particles"); }
DIFF_TEST(EffectBlocks_RegisterDecal, 0xbecba0) { Run<cDecalEffectCommand>(ctx, 0xbecba0, &RegisterDecalEffectBlock, "decal"); }
DIFF_TEST(EffectBlocks_RegisterMetaParticles, 0xbf1b00) { Run<cMetaParticleEffectCommand>(ctx, 0xbf1b00, &RegisterMetaParticleEffectBlock, "metaParticles"); }
DIFF_TEST(EffectBlocks_RegisterModel, 0xbf30b0) { Run<cModelEffectCommand>(ctx, 0xbf30b0, &RegisterModelEffectBlock, "model"); }
DIFF_TEST(EffectBlocks_RegisterSequence, 0xbf43f0) { Run<cSequenceEffectCommand>(ctx, 0xbf43f0, &RegisterSequenceEffectBlock, "sequence"); }
DIFF_TEST(EffectBlocks_RegisterLight, 0xbf93d0) { Run<cLightEffectCommand>(ctx, 0xbf93d0, &RegisterLightEffectBlock, "light"); }
