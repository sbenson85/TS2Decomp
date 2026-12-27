// Differential tests for cRAMShadowRecord's own read slots (lane 261204ag): GetFieldVoid (0x1dff20), GetSize (0x1e0940),
// SeekAbsolute (0x1e4a90) and SeekRelative (0x1e4ac0). Each runs on a record built by the class's constructor whose
// vector's three words point into a test buffer (set by hand, so sizes past the buffer can be seeked over without being
// read); the words are cleared before the record is destroyed. The same buffer serves both runs, so the object's bytes
// compare as they are.
#include "difftest.h"
#include "vt_pairs.h"
#include "gz/cGZPersistResourceManager.h"
#include "ts/cRAMShadowRecord.h"

#include <climits>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

struct ShadowRun {
    alignas(8) uint8_t memory[cRAMShadowRecord::kSize];
    cRAMShadowRecord *rec;
    ShadowRun(uint8_t *data, uint32_t size, uint32_t position)
    {
        const cGZPersistResourceKey key{0x11, 0x22, 0x33, 0x44};
        std::memset(memory, 0xC3, sizeof(memory));
        rec = new (memory) cRAMShadowRecord(&key);
        uint8_t **words = reinterpret_cast<uint8_t **>(&rec->mData); // begin, end, capacity
        // The end may lie past the buffer (huge sizes): form it as an integer, not by pointer arithmetic.
        uint8_t *end = reinterpret_cast<uint8_t *>(reinterpret_cast<uintptr_t>(data) + size);
        words[0] = data;
        words[1] = end;
        words[2] = end;
        rec->mPosition = position;
    }
    ~ShadowRun()
    {
        uint8_t **words = reinterpret_cast<uint8_t **>(&rec->mData);
        words[0] = words[1] = words[2] = nullptr;
        rec->~cRAMShadowRecord();
    }
    std::vector<uint8_t> Bytes() const { return {memory, memory + sizeof(memory)}; }
};

} // namespace

// Reads of 0 bytes, the bytes left, one past them (refused: error set, nothing copied), from every position to the end.
DIFF_TEST(cRAMShadowRecord_GetFieldVoid, 0x1dff20)
{
    using Fn = uint32_t(__thiscall *)(void *, void *, uint32_t);
    std::mt19937 rng(0x1dff);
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
                        ShadowRun run(data, size, pos);
                        run.rec->mError = error;
                        dst[side].assign(48, 0xEE);
                        if (side == 0) res[side] = uint8_t(ctx.Original<Fn>(0x1dff20)(run.rec, dst[side].data(), n));
                        else res[side] = cRAMShadowRecordAdapters::GetFieldVoid(run.rec, nullptr, dst[side].data(), n);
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

DIFF_TEST(cRAMShadowRecord_GetSize, 0x1e0940)
{
    using Fn = uint32_t(__thiscall *)(void *);
    uint8_t data[4] = {};
    for (uint32_t size : {0u, 1u, 3u, 0x1000u, 0x7fffffffu, 0xfffffff0u}) {
        uint32_t res[2];
        for (int side = 0; side < 2; ++side) {
            ShadowRun run(data, size, 0);
            res[side] = side == 0 ? ctx.Original<Fn>(0x1e0940)(run.rec) : cRAMShadowRecordAdapters::GetSize(run.rec, nullptr);
        }
        ++ctx.cases;
        if (res[0] != res[1]) ctx.Fail("GetSize %u: %u vs %u", size, res[0], res[1]);
    }
}

// Every position below, at and past the size (SeekAbsolute), and deltas landing inside, exactly at 0 or the end, one
// past either, and the extremes (SeekRelative; a negative delta in range goes to the end: ORIGINAL-BUG).
DIFF_TEST(cRAMShadowRecord_Seek, 0x1e4a90)
{
    using AbsFn = uint32_t(__thiscall *)(void *, uint32_t);
    using RelFn = uint32_t(__thiscall *)(void *, int32_t);
    uint8_t data[4] = {};
    for (uint32_t size : {0u, 1u, 7u, 32u, 0x7fffffffu, 0xfffffff0u}) {
        const uint32_t positions[] = {0u, 1u, size / 2, size ? size - 1 : 0u, size};
        for (uint32_t pos : positions) {
            const uint32_t targets[] = {0u, 1u, pos, size / 2, size ? size - 1 : 0u, size, size + 1, 0x80000000u, 0xffffffffu};
            for (uint32_t target : targets) {
                std::vector<uint8_t> bytes[2];
                uint32_t res[2];
                for (int side = 0; side < 2; ++side) {
                    ShadowRun run(data, size, pos);
                    if (side == 0) res[side] = uint8_t(ctx.Original<AbsFn>(0x1e4a90)(run.rec, target));
                    else res[side] = cRAMShadowRecordAdapters::SeekAbsolute(run.rec, nullptr, target);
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
                    ShadowRun run(data, size, pos);
                    if (side == 0) res[side] = uint8_t(ctx.Original<RelFn>(0x1e4ac0)(run.rec, delta));
                    else res[side] = cRAMShadowRecordAdapters::SeekRelative(run.rec, nullptr, delta);
                    bytes[side] = run.Bytes();
                }
                ++ctx.cases;
                if (res[0] != res[1] || !vtpair::SameByteVectors(bytes[0], bytes[1]))
                    ctx.Fail("SeekRelative size %u pos %u by %d differs", size, pos, delta);
            }
        }
    }
}
