// Differential tests for the class factories of cGZResManCOMDirector, cGZResourceCOMDirectorW32 and cRZMessageCOMDirector
// whose classes were ours already (lane 261226e), and for the constructors only those factories run.
//
// Every block a factory or constructor allocates comes from a stand-in for operator new (the image's 0x824632 and ours), and
// for the messages from one for RZMemory::Malloc (0x1be3b0 and ours). It fills a block with words made from the seed, the
// same on both sides, so a field nobody writes shows as the fill on one side and not on the other. A run then dumps all the
// blocks in the order they were allocated, with pointers into them written as block and offset and our vtables as the
// game's (tests/vt_pairs.h), and the new object is destroyed through its own table: nothing may be left.
//
// 0x9b30b0, 0x9b3140, 0x9b3070, 0x9b31c0, 0x9b3050, 0x9b3430, 0x9b3410, 0x9b3480, 0xc673ad: narrowed: a failed allocation is
// not injected. Each original tests operator new's answer (0x9b30bd, 0x9b314d, 0x9b307a, 0x9b31ca, 0x9b305a, 0x9b343a,
// 0x9b341a, 0x9b348a, 0xc673b5), but operator new throws instead of answering null. The two messages' allocator does
// answer null, so for them it is injected.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "vt_pairs.h"

#include "gz/cGZBufferResourceFactory.h"
#include "gz/cGZMessageQueueManager2.h"
#include "gz/cGZPersistBinaryResourceFactory.h"
#include "gz/cGZPersistBinaryWriter.h"
#include "gz/cGZPersistBufferResourceFactory.h"
#include "gz/cGZPersistDBSegmentMultiPackedFiles.h"
#include "rz/RZMemory.h"
#include "rz/cRZCursorResourceFactory.h"
#include "rz/cRZFastCompression3.h"
#include "rz/cRZMessage2NetStandard.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZStringResourceFactory.h"

#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using vtpair::Side;

// ---- the allocator ----

struct Block {
    uint8_t *at;
    uint32_t size;
};
Block gBlocks[16];
int gBlockCount;
bool gRecording, gNoMemory;
uint32_t gFill;

// Words no block's address looks like: the first 64 KB and the top of the address space are never mapped.
void Fill(uint8_t *block, uint32_t size)
{
    std::mt19937 rng(gFill + size);
    for (uint32_t i = 0; i < size; ++i) block[i] = uint8_t(rng() | 1);
    for (uint32_t i = 0; i + 4 <= size; i += 4) {
        const uint16_t high = gFill & 1 ? 0xfff1 : 0;
        std::memcpy(block + i + 2, &high, 2);
    }
}

void *__cdecl DirtyNew(size_t size)
{
    if (!gRecording) return std::malloc(size ? size : 1);
    if (gNoMemory) return nullptr;
    auto *const block = static_cast<uint8_t *>(std::malloc(size));
    if (!block || gBlockCount == 16) std::abort();
    Fill(block, uint32_t(size));
    gBlocks[gBlockCount++] = {block, uint32_t(size)};
    return block;
}
void *__cdecl DirtyMalloc(uint32_t size) { return DirtyNew(size); }
void __cdecl PlainFree(void *block) { std::free(block); }

struct Allocators {
    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&DirtyNew)};
    shape::CodePatch ourNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                            reinterpret_cast<const void *>(&DirtyNew)};
    shape::CodePatch imageMalloc{0x1be3b0u, reinterpret_cast<const void *>(&DirtyMalloc)};
    shape::CodePatch ourMalloc{reinterpret_cast<void *>(&RZMemory::Malloc), reinterpret_cast<const void *>(&DirtyMalloc)};
    shape::CodePatch imageFree{0x1be3a1u, reinterpret_cast<const void *>(&PlainFree)};
    shape::CodePatch ourFree{reinterpret_cast<void *>(&RZMemory::Free), reinterpret_cast<const void *>(&PlainFree)};
};

// ---- what a run leaves ----

struct Table {
    uint32_t at, rva;
};
struct Shape {
    uint32_t size;              // of the object
    uint32_t face;              // where in it the factory's result points
    std::vector<Table> tables;  // its own vtables
    int lock;                   // where its critical section is, or -1
    uint32_t destroyAt;         // the face with the deleting destructor, and its slot
    int destroySlot;
};

uint32_t Word(const void *at)
{
    uint32_t word;
    std::memcpy(&word, at, 4);
    return word;
}

uint32_t Normalised(uint32_t word, Side side)
{
    for (int i = 0; i < gBlockCount; ++i) {
        const uint32_t start = uint32_t(uintptr_t(gBlocks[i].at));
        if (word >= start && word <= start + gBlocks[i].size) return 0xb1000000 | uint32_t(i) << 16 | (word - start);
    }
    return side == Side::Ours ? vtpair::ToGame(word) : word;
}

std::vector<uint32_t> Dump(const Shape &shape, Side side)
{
    std::vector<uint32_t> out;
    for (int i = 0; i < gBlockCount; ++i) {
        out.push_back(gBlocks[i].size);
        for (uint32_t at = 0; at + 4 <= gBlocks[i].size; at += 4)
            out.push_back(Normalised(Word(gBlocks[i].at + at), side));
    }
    // The critical section's own block comes from malloc, not from the stand-in: its lock count instead of its address.
    if (shape.lock >= 0) {
        const auto *const block = reinterpret_cast<const cRZCriticalSection::Block *>(uintptr_t(Word(gBlocks[0].at + shape.lock + 4)));
        out[1 + shape.lock / 4 + 1] = block ? uint32_t(block->lockCount) : 0xdead;
    }
    return out;
}

// Runs `original` and `ours`, each of which gives the new object (or its face), over many fills.
template <class Original, class Ours>
void SameNewObject(difftest::Context &ctx, const Shape &shape, Original &&original, Ours &&ours)
{
    const Allocators allocators;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        std::vector<uint32_t> dumps[2];
        dumps[0].reserve(256), dumps[1].reserve(256);
        for (const Side side : {Side::Original, Side::Ours}) {
            const bool first = side == Side::Original;
            gFill = seed;
            gBlockCount = 0;
            difftest::AllocationCounter heap;
            gRecording = true;
            void *const result = first ? static_cast<void *>(original()) : static_cast<void *>(ours());
            gRecording = false;
            ++ctx.cases;
            if (gBlockCount == 0 || gBlocks[0].size != shape.size)
                return ctx.Fail("%s: %d blocks, the first of %x bytes", first ? "original" : "ours", gBlockCount,
                                gBlockCount ? gBlocks[0].size : 0);
            uint8_t *const object = gBlocks[0].at;
            if (result != object + shape.face)
                return ctx.Fail("%s: gives %p, the object is at %p", first ? "original" : "ours", result, object);
            for (const Table &table : shape.tables)
                if (!vtpair::IsTableOf(Word(object + table.at), side, table.rva))
                    ctx.Fail("%s: the table at +%x is %08x", first ? "original" : "ours", table.at, Word(object + table.at));
            {
                const difftest::NotCounted bookkeeping;
                dumps[first ? 0 : 1] = Dump(shape, side);
            }
            uint8_t *const face = object + shape.destroyAt;
            using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
            void *const *table;
            std::memcpy(&table, face, 4);
            reinterpret_cast<DeletingDestructor>(table[shape.destroySlot])(face, 1);
            heap.Stop();
            if (heap.Blocks() != 0) ctx.Fail("%s: %lld blocks left", first ? "original" : "ours", heap.Blocks());
        }
        const size_t at = vtpair::FirstDiff(dumps[0], dumps[1]);
        if (dumps[0].size() != dumps[1].size() || at != dumps[0].size())
            return ctx.Fail("seed %u: the new objects differ at word %u: %08x / %08x (%u / %u words)", seed, unsigned(at),
                            at < dumps[0].size() ? dumps[0][at] : 0, at < dumps[1].size() ? dumps[1][at] : 0,
                            unsigned(dumps[0].size()), unsigned(dumps[1].size()));
    }
}

template <class T> void SameFactory(difftest::Context &ctx, uint32_t rva, const Shape &shape, T *(__cdecl *create)())
{
    const auto original = ctx.Original<void *(__cdecl *)()>(rva);
    SameNewObject(ctx, shape, original, create);
}

// The constructor at `rva` against Class's own, each on a block of its own.
template <class Class> void SameConstructor(difftest::Context &ctx, uint32_t rva, Shape shape)
{
    shape.face = 0;
    const auto original = ctx.Original<void *(__thiscall *)(void *)>(rva);
    SameNewObject(
        ctx, shape, [&] { return original(DirtyNew(sizeof(Class))); },
        [&]() -> void * {
            void *const block = DirtyNew(sizeof(Class));
            return ::new (block) Class;
        });
}

const Shape kWriter{0x20, 0, {{0, cGZPersistBinaryWriter::kVTable}}, -1, 0, 31};
const Shape kBufferFactory{0x1c,
                           0x10,
                           {{0, cGZPersistBufferResourceFactory::kVTable}, {0x10, cGZPersistBufferResourceFactory::kFaceVTable}},
                           8,
                           0,
                           7};
const Shape kCursorFactory{
    0x14, 0, {{0, cRZCursorResourceFactory::kVTable}, {0x10, cRZCursorResourceFactory::kFactoryFaceVTable}}, 8, 0, 7};
const Shape kNetMessage{0x38,
                        8,
                        {{0, cRZMessage2NetStandard::kVTable},
                         {4, cRZMessage2NetStandard::kSerializableVTable},
                         {8, cRZMessage2NetStandard::kMessageVTable}},
                        -1,
                        8,
                        37};

// With no memory, a message factory answers null.
template <class T> void NullWithoutMemory(difftest::Context &ctx, uint32_t rva, T *(__cdecl *create)())
{
    const Allocators allocators;
    const auto original = ctx.Original<void *(__cdecl *)()>(rva);
    gRecording = gNoMemory = true;
    void *const a = original();
    void *const b = create();
    gRecording = gNoMemory = false;
    ++ctx.cases;
    if (a != nullptr || b != nullptr) ctx.Fail("no memory: %p / %p", a, b);
}

} // namespace

// ---- cGZResManCOMDirector ----

DIFF_TEST(cGZPersistDBSegmentMultiPackedFiles_Create, 0x9b30b0)
{
    using Class = cGZPersistDBSegmentMultiPackedFiles;
    SameFactory(ctx, 0x9b30b0, {0x94, 0, {{0, Class::kVTable}, {0x18, Class::kSubVTable}}, 8, 0, 33}, &Class::Create);
}

DIFF_TEST(cRZStringResourceFactory_Create, 0x9b3140)
{
    SameFactory(ctx, 0x9b3140, {0x10, 0, {{0, cRZStringResourceFactory::kVTable}}, 8, 0, 7}, &cRZStringResourceFactory::Create);
}

DIFF_TEST(cGZPersistBinaryWriter_Create, 0x9b3070) { SameFactory(ctx, 0x9b3070, kWriter, &cGZPersistBinaryWriter::Create); }

DIFF_TEST(cGZPersistBinaryWriter_Construct, 0x9bfa10) { SameConstructor<cGZPersistBinaryWriter>(ctx, 0x9bfa10, kWriter); }

DIFF_TEST(cRZFastCompression3_Create, 0x9b31c0)
{
    SameFactory(ctx, 0x9b31c0, {0xc, 0, {{0, cRZFastCompression3::kVTable}}, -1, 0, 9}, &cRZFastCompression3::Create);
}

DIFF_TEST(cGZPersistBinaryResourceFactory_Create, 0x9b3050)
{
    using Class = cGZPersistBinaryResourceFactory;
    SameFactory(ctx, 0x9b3050, {0x10, 0, {{0, Class::kVTable}}, 8, 0, 7}, &Class::Create);
}

// ---- cGZResourceCOMDirectorW32 ----

DIFF_TEST(cGZPersistBufferResourceFactory_Create, 0x9b3430)
{
    SameFactory(ctx, 0x9b3430, kBufferFactory, &cGZPersistBufferResourceFactory::Create);
}

DIFF_TEST(cGZPersistBufferResourceFactory_Construct, 0x9b6560)
{
    SameConstructor<cGZPersistBufferResourceFactory>(ctx, 0x9b6560, kBufferFactory);
}

DIFF_TEST(cGZBufferResourceFactory_Create, 0x9b3410)
{
    using Class = cGZBufferResourceFactory;
    SameFactory(ctx, 0x9b3410, {0x30, 0, {{0, Class::kVTable}, {0x10, Class::kFactoryFaceVTable}}, 8, 0, 7}, &Class::Create);
}

DIFF_TEST(cRZCursorResourceFactory_Create, 0x9b3480)
{
    SameFactory(ctx, 0x9b3480, kCursorFactory, &cRZCursorResourceFactory::Create);
}

DIFF_TEST(cRZCursorResourceFactory_Construct, 0x9c4980)
{
    SameConstructor<cRZCursorResourceFactory>(ctx, 0x9c4980, kCursorFactory);
}

// ---- cRZMessageCOMDirector ----

DIFF_TEST(cGZMessageQueueManager2_Create, 0xc673ad)
{
    using Class = cGZMessageQueueManager2;
    SameFactory(ctx, 0xc673ad,
                {0x34, 4, {{0, Class::kVTable}, {4, Class::kSystemVTable}, {8, Class::kUnknownVTable}}, 0x24, 8, 3},
                &Class::Create);
}

DIFF_TEST(cRZMessage2Standard_Create, 0x1c0560)
{
    cRZMessage2Standard *(__cdecl *const create)() = &cRZMessage2Standard::Create;
    SameFactory(ctx, 0x1c0560, {0x2c, 0, {{0, cRZMessage2Standard::kVTable}}, -1, 0, 37}, create);
    NullWithoutMemory(ctx, 0x1c0560, create);
}

DIFF_TEST(cRZMessage2NetStandard_Create, 0x1c053f)
{
    SameFactory(ctx, 0x1c053f, kNetMessage, &cRZMessage2NetStandard::Create);
    NullWithoutMemory(ctx, 0x1c053f, &cRZMessage2NetStandard::Create);
}

DIFF_TEST(cRZMessage2NetStandard_Construct, 0x1c0307)
{
    SameConstructor<cRZMessage2NetStandard>(ctx, 0x1c0307, kNetMessage);
}

// ---- the writer's folded Release, which no other test calls through its table ----

namespace {

struct Deleted {
    void *self = nullptr;
    uint32_t flags = 0;
    int count = 0;
} gDeleted;

void *__fastcall RecordDelete(void *self, void *, uint32_t flags)
{
    gDeleted = {self, flags, gDeleted.count + 1};
    return self;
}

} // namespace

// The writer's slot 2: the count goes down, and at zero slot 31 (the deleting destructor) runs once with 1.
DIFF_TEST(cGZPersistBinaryWriter_Release, 0x17dcb0)
{
    using Release = uint32_t(__thiscall *)(void *);
    const auto original = ctx.Original<Release>(0x17dcb0);
    if (static_cast<void *const *>(static_cast<void *>(ctx.image.At(cGZPersistBinaryWriter::kVTable)))[2] !=
        static_cast<void *>(ctx.image.At(0x17dcb0)))
        return ctx.Fail("the writer's slot 2 is not 0x17dcb0");
    void *table[32] = {};
    table[31] = reinterpret_cast<void *>(&RecordDelete);
    const auto ours = reinterpret_cast<Release>(static_cast<void *const *>(cGZPersistBinaryWriter::OwnVTable())[2]);
    int deleted = 0;
    for (const uint32_t count : {1u, 2u, 3u, 0x7fffffffu, 0x80000000u}) {
        uint32_t objects[2][8];
        Deleted calls[2];
        uint32_t results[2];
        for (int side = 0; side < 2; ++side) {
            for (uint32_t &word : objects[side]) word = 0x5a5a5a5a;
            objects[side][0] = uint32_t(uintptr_t(table));
            objects[side][1] = count;
            gDeleted = {};
            results[side] = side == 0 ? original(objects[side]) : ours(objects[side]);
            calls[side] = gDeleted;
        }
        ++ctx.cases;
        deleted += calls[1].count;
        if (results[0] != results[1] || std::memcmp(objects[0], objects[1], sizeof(objects[0])) != 0 ||
            calls[0].count != calls[1].count || calls[0].flags != calls[1].flags)
            ctx.Fail("count %u: %u / %u, deleted %d / %d", count, results[0], results[1], calls[0].count, calls[1].count);
        if (calls[1].count && calls[1].self != objects[1]) ctx.Fail("another object deleted");
    }
    fuzz::RequireOccurred(ctx, "the writer was deleted", deleted);
}
