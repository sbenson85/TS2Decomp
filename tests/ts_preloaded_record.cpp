// Differential test for cPreloadedRecord's deleting destructor (0x1f74b0): this class's vtables, the data block returned to
// the game's allocator, the base destructor (stream destructors, the child release), then the object itself when bit 0 of
// the flags is set. Its own slots (QueryInterface, GetFieldVoid, SeekAbsolute, SeekRelative) are tested at the end. The game's allocator is built for the run when the image has none (as tests/ts_persist_speculative_loader.cpp).
#include "game_allocator.h"
#include "difftest.h"
#include "vt_pairs.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZPersistResourceManager.h"
#include "rz/GeneralAllocator.h"
#include "rz/RZMemory.h"
#include "ts/cPreloadedRecord.h"

#include <windows.h>

#include <climits>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using DestructorFn = void *(__thiscall *)(void *, uint32_t);

int gChildReleases = 0;
uint32_t __fastcall ChildAddRef(void *, void *) { return 1; }
uint32_t __fastcall ChildRelease(void *, void *)
{
    ++gChildReleases;
    return 0;
}
void *gChildVTable[8];
struct Child {
    void *vtable;
};

struct Result {
    void *returned;
    std::vector<uint8_t> bytes;
    int childReleases;
    bool objectFreed;
    bool blockReused;
};

} // namespace

DIFF_TEST(cPreloadedRecord_DeletingDestructor, 0x1f74b0)
{
    auto orig = ctx.Original<DestructorFn>(0x1f74b0);
    auto *allocator = GameAddress<GeneralAllocator>(0x10cb098);
    bool built = false;
    {
        const auto *raw = reinterpret_cast<const uint8_t *>(allocator);
        bool zero = true;
        for (size_t i = 0; i < sizeof(GeneralAllocator); ++i) zero = zero && raw[i] == 0;
        if (zero) {
            allocator->Construct(nullptr, 0, 0, 0, nullptr, nullptr);
            built = true;
        }
    }
    gChildVTable[1] = reinterpret_cast<void *>(&ChildAddRef);
    gChildVTable[2] = reinterpret_cast<void *>(&ChildRelease);
    Child child{gChildVTable};
    std::mt19937 rng(0x1f74);

    for (int trial = 0; trial < 400; ++trial) {
        const uint32_t flags = (trial % 4 == 0) ? 0 : (trial % 4 == 1) ? 1 : (trial % 4 == 2) ? 0x100 : 0xff;
        const bool withData = (trial / 4) % 2 == 0;
        const bool withChild = (trial / 8) % 2 == 0;
        cGZPersistResourceKey key{uint32_t(rng()), uint32_t(rng()), uint32_t(rng()), uint32_t(rng())};
        auto Run = [&](bool ours) {
            // The object on the heap (so a free is observable), built by the class's own constructor.
            void *memory = ::operator new(cPreloadedRecord::kSize);
            std::memset(memory, 0xC3, cPreloadedRecord::kSize);
            auto *rec = new (memory) cPreloadedRecord(key);
            void *block = nullptr;
            if (withData) {
                block = RZMemory::Malloc(64);
                rec->mData = static_cast<uint8_t *>(block);
                rec->mSize = 64;
            }
            if (withChild) rec->SetChild(reinterpret_cast<cIGZUnknown *>(&child));
            gChildReleases = 0;
            Result r{};
            std::vector<uint8_t> before(static_cast<uint8_t *>(memory), static_cast<uint8_t *>(memory) + cPreloadedRecord::kSize);
            {
                difftest::FreeRecorder freed;
                if (ours) r.returned = cPreloadedRecordAdapters::DeletingDestructor(rec, nullptr, flags);
                else r.returned = orig(rec, flags);
                freed.Stop();
                r.objectFreed = freed.Freed(memory);
            }
            r.childReleases = gChildReleases;
            if (!r.objectFreed) {
                r.bytes.assign(static_cast<uint8_t *>(memory), static_cast<uint8_t *>(memory) + cPreloadedRecord::kSize);
                std::memset(r.bytes.data() + 0x48, 0, 4); // mData: the block's address differs between the runs
                ::operator delete(memory, cPreloadedRecord::kSize);
            }
            if (withData) { // a freed block of this size is the first one handed out again
                void *again = RZMemory::Malloc(64);
                r.blockReused = again == block;
                RZMemory::Free(again);
            }
            r.returned = r.returned == memory ? nullptr : r.returned; // compare "returns this", not the address
            return r;
        };
        Result a = Run(false);
        Result b = Run(true);
        ++ctx.cases;
        if (a.returned != b.returned) ctx.Fail("flags %x: returned value differs", flags);
        if (!vtpair::SameByteVectors(a.bytes, b.bytes)) ctx.Fail("flags %x: object bytes after differ", flags);
        if (a.childReleases != b.childReleases) ctx.Fail("flags %x: child released %d / %d times", flags, a.childReleases, b.childReleases);
        if (a.objectFreed != b.objectFreed) ctx.Fail("flags %x: object freed %d / %d", flags, a.objectFreed, b.objectFreed);
        if (a.blockReused != b.blockReused) ctx.Fail("flags %x: data block reuse %d / %d", flags, a.blockReused, b.blockReused);
        if (withData && !b.blockReused) ctx.Fail("flags %x: the data block was not returned to the allocator", flags);
    }
    if (built) {
        difftest_alloc::ShutdownAndRelease(allocator);
    }
}

// ---- The record's own slots: QueryInterface, GetFieldVoid and the two seeks (lane 261204ag) ----
//
// Each runs on a record built by the class's constructor over a test buffer (the same buffer for both runs, so the
// object's bytes compare as they are). mData is cleared before the record is destroyed: the buffer is the test's.

namespace {

struct RecordRun {
    alignas(8) uint8_t memory[cPreloadedRecord::kSize];
    cPreloadedRecord *rec;
    explicit RecordRun(const cGZPersistResourceKey &key, uint8_t *data, uint32_t size, uint32_t position)
    {
        std::memset(memory, 0xC3, sizeof(memory));
        rec = new (memory) cPreloadedRecord(key);
        rec->mData = data;
        rec->mSize = size;
        rec->mPosition = position;
        rec->mUncompressedSize = 0x1234;
    }
    ~RecordRun()
    {
        rec->mData = nullptr;
        rec->~cPreloadedRecord();
    }
    std::vector<uint8_t> Bytes() const { return {memory, memory + sizeof(memory)}; }
};

// Where an out pointer lands: an offset inside the record (its faces), or the raw word.
uint32_t FaceOf(const RecordRun &run, void *out)
{
    const auto d = reinterpret_cast<uintptr_t>(out) - reinterpret_cast<uintptr_t>(run.memory);
    return d < sizeof(run.memory) ? uint32_t(0xface0000u + d) : uint32_t(reinterpret_cast<uintptr_t>(out));
}

} // namespace

DIFF_TEST(cPreloadedRecord_QueryInterface, 0x1f82b0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t, void **);
    const cGZPersistResourceKey key{1, 2, 3, 4};
    std::mt19937 rng(0x1f82);
    // Its own id, the base's ids (it falls back to cGZPersistDBSerialRecord::QueryInterface) and unknown ones.
    std::vector<uint32_t> ids = {cPreloadedRecord::kInterfaceId, cPreloadedRecord::kInterfaceId ^ 1, 1, 0, 0xe56b8f03, 0xc56b8f08,
                                 0x256b8f0a, 0x65f4f7f0, 0x2a4d2fd3, 0x0d7f8ba8, 0xffffffff};
    for (int i = 0; i < 32; ++i) ids.push_back(rng());
    for (uint32_t id : ids) {
        std::vector<uint8_t> bytes[2];
        uint32_t res[2], outs[2];
        for (int side = 0; side < 2; ++side) {
            RecordRun run(key, nullptr, 0, 0);
            void *out = reinterpret_cast<void *>(0xdeadbeef);
            if (side == 0) res[side] = uint8_t(ctx.Original<Fn>(0x1f82b0)(run.rec, id, &out));
            else res[side] = cPreloadedRecordAdapters::QueryInterface(run.rec, nullptr, id, &out);
            outs[side] = FaceOf(run, out);
            bytes[side] = run.Bytes(); // the reference count after any AddRef
        }
        ++ctx.cases;
        if (res[0] != res[1] || outs[0] != outs[1]) ctx.Fail("QueryInterface %08x: %u/%08x vs %u/%08x", id, res[0], outs[0], res[1], outs[1]);
        if (!vtpair::SameByteVectors(bytes[0], bytes[1])) ctx.Fail("QueryInterface %08x: object bytes differ", id);
    }
}

// GetFieldVoid: reads of 0 bytes, exactly the bytes left, one past them (refused: error set, nothing copied, position
// kept), from every position up to the end.
DIFF_TEST(cPreloadedRecord_GetFieldVoid, 0x1f7d50)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t);
    const cGZPersistResourceKey key{5, 6, 7, 8};
    std::mt19937 rng(0x1f7d);
    uint8_t data[40];
    for (uint8_t &b : data) b = uint8_t(rng());
    for (uint32_t size : {0u, 1u, 4u, 17u, 40u}) {
        for (uint32_t pos = 0; pos <= size; ++pos) {
            const uint32_t left = size - pos;
            for (uint32_t n : {0u, 1u, 2u, 4u, left ? left - 1 : 0u, left, left + 1, left + 4, 0x80000000u, 0xffffffffu}) {
                for (uint8_t error : {uint8_t(0), uint8_t(1)}) {
                    std::vector<uint8_t> bytes[2], dst[2];
                    uint32_t res[2];
                    for (int side = 0; side < 2; ++side) {
                        RecordRun run(key, data, size, pos);
                        run.rec->mError = error;
                        dst[side].assign(48, 0xEE);
                        if (side == 0) res[side] = uint8_t(ctx.Original<Fn>(0x1f7d50)(run.rec, dst[side].data(), n));
                        else res[side] = cPreloadedRecordAdapters::GetFieldVoid(run.rec, nullptr, dst[side].data(), n);
                        bytes[side] = run.Bytes();
                    }
                    ++ctx.cases;
                    if (res[0] != res[1]) ctx.Fail("GetFieldVoid size %u pos %u n %u: %u vs %u", size, pos, n, res[0], res[1]);
                    if (dst[0] != dst[1]) ctx.Fail("GetFieldVoid size %u pos %u n %u: copied bytes differ", size, pos, n);
                    if (!vtpair::SameByteVectors(bytes[0], bytes[1])) ctx.Fail("GetFieldVoid size %u pos %u n %u: record differs", size, pos, n);
                }
            }
        }
    }
}

// The seeks: every position below, at and past the size (SeekAbsolute), and deltas that land inside, exactly at 0 or the
// end, one past either, and the extremes (SeekRelative; a negative delta in range goes to the end: ORIGINAL-BUG).
DIFF_TEST(cPreloadedRecord_Seek, 0x1f8c00)
{
    using AbsFn = uint32_t(__thiscall *)(void *, uint32_t);
    using RelFn = uint32_t(__thiscall *)(void *, int32_t);
    const cGZPersistResourceKey key{9, 10, 11, 12};
    uint8_t data[32] = {};
    for (uint32_t size : {0u, 1u, 7u, 32u, 0x7fffffffu, 0xffffffffu}) {
        const uint32_t positions[] = {0u, 1u, size / 2, size ? size - 1 : 0u, size};
        for (uint32_t pos : positions) {
            const uint32_t targets[] = {0u, 1u, pos, size / 2, size ? size - 1 : 0u, size, size + 1, 0x80000000u, 0xffffffffu};
            for (uint32_t target : targets) {
                std::vector<uint8_t> bytes[2];
                uint32_t res[2];
                for (int side = 0; side < 2; ++side) {
                    RecordRun run(key, data, size, pos);
                    if (side == 0) res[side] = uint8_t(ctx.Original<AbsFn>(0x1f8c00)(run.rec, target));
                    else res[side] = cPreloadedRecordAdapters::SeekAbsolute(run.rec, nullptr, target);
                    bytes[side] = run.Bytes();
                }
                ++ctx.cases;
                if (res[0] != res[1] || !vtpair::SameByteVectors(bytes[0], bytes[1]))
                    ctx.Fail("SeekAbsolute size %u pos %u to %u differs", size, pos, target);
            }
            const int32_t p = int32_t(pos), s = int32_t(size);
            const int32_t deltas[] = {0, 1, -1, 2, -2, -p, -p - 1, -p + 1, s - p, s - p + 1, s - p - 1, INT32_MIN, INT32_MAX, -0x40000000};
            for (int32_t delta : deltas) {
                std::vector<uint8_t> bytes[2];
                uint32_t res[2];
                for (int side = 0; side < 2; ++side) {
                    RecordRun run(key, data, size, pos);
                    if (side == 0) res[side] = uint8_t(ctx.Original<RelFn>(0x1f8c20)(run.rec, delta));
                    else res[side] = cPreloadedRecordAdapters::SeekRelative(run.rec, nullptr, delta);
                    bytes[side] = run.Bytes();
                }
                ++ctx.cases;
                if (res[0] != res[1] || !vtpair::SameByteVectors(bytes[0], bytes[1]))
                    ctx.Fail("SeekRelative size %u pos %u by %d differs", size, pos, delta);
            }
        }
    }
}
