// Differential tests for cRAMWriteRecord (src/gz/cRAMWriteRecord.*), the record that collects what is written to it in memory.
//
// The game's constructor is inlined in the thumbnail writer 0xb71120, so both sides' records are built by ours over a junk
// buffer; the original's then gets the game's four vtables (vtpair::ToGame). The vectors are real: the image's allocations go
// to the host heap. Each function runs three ways: the original at its RVA, the hook row's adapter, and our slot through our
// own vtables. The slots test calls every slot the class fills on the four faces through both vtables, which covers the
// compiler-made thunks of the other faces (0xb70bc3, 0xb70ce1, 0xb70be7, 0xb70da8, 0xb70bcb, 0xb7065c, 0xb70664, 0xb7066c).
#include "difftest.h"
#include "free_recorder.h"
#include "vt_pairs.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cRAMWriteRecord.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;
using A = cRAMWriteRecordAdapters;

constexpr uint32_t kFaces[] = {0, 4, 0x20, 0x30};
constexpr uint32_t kVectorAt = 0x44, kPositionAt = 0x50;
enum Way { kOriginal, kAdapter, kSlot, kWays };
const char *const kWayNames[] = {"original", "adapter", "slot"};

struct State {
    uint32_t size = 0, reserve = 0, position = 0;
    uint8_t error = 0;
};

// A record of `state` (its bytes 1, 2, 3, ...) at `memory`, with the game's vtables for the original's way.
cRAMWriteRecord *Build(void *memory, const State &state, Way way)
{
    const cGZPersistResourceKey key{0x11, 0x22, 0x33, 0x44};
    std::memset(memory, 0xC3, cRAMWriteRecord::kSize);
    auto *rec = new (memory) cRAMWriteRecord(&key);
    rec->mData.reserve(state.reserve);
    for (uint32_t i = 0; i < state.size; ++i) rec->mData.push_back(static_cast<char>(i + 1));
    rec->mPosition = state.position;
    rec->mError = state.error;
    if (way == kOriginal)
        for (uint32_t face : kFaces) vtpair::ToGameWords(static_cast<uint8_t *>(memory) + face, 4);
    return rec;
}

struct Record {
    alignas(8) uint8_t memory[cRAMWriteRecord::kSize];
    cRAMWriteRecord *rec;
    Record(const State &state, Way way) : rec(Build(memory, state, way)) {}
    ~Record() { rec->cRAMWriteRecord::~cRAMWriteRecord(); }

    // The object's bytes without the vector's three addresses, then the capacity and the collected bytes.
    Bytes Shown() const
    {
        Bytes b(memory, memory + kVectorAt);
        b.insert(b.end(), memory + kPositionAt, memory + sizeof(memory));
        for (uint32_t n = static_cast<uint32_t>(rec->mData.capacity()), i = 0; i < 4; ++i) b.push_back(uint8_t(n >> (8 * i)));
        b.insert(b.end(), rec->mData.begin(), rec->mData.end());
        return b;
    }
};

// Slot `slot` of the face at `face`, through the object's own vtable.
template <class R, class... Args> R CallSlot(void *object, uint32_t face, int slot, Args... args)
{
    void *const self = static_cast<uint8_t *>(object) + face;
    using Fn = R(__thiscall *)(void *, Args...);
    return (*static_cast<Fn *const *>(self))[slot](self, args...);
}

struct Outcome {
    uint32_t result = 0;
    Bytes record, copied;
};

void Compare(difftest::Context &ctx, const char *what, const State &s, uint32_t n, const Outcome &want, const Outcome &got, Way way)
{
    ++ctx.cases;
    const char *const how = kWayNames[way];
    if (want.result != got.result)
        ctx.Fail("%s size %u pos %u n %u (%s): %u vs %u", what, s.size, s.position, n, how, want.result, got.result);
    if (want.copied != got.copied) ctx.Fail("%s size %u pos %u n %u (%s): copied bytes differ", what, s.size, s.position, n, how);
    if (!vtpair::SameByteVectors(want.record, got.record))
        ctx.Fail("%s size %u pos %u n %u (%s): record differs", what, s.size, s.position, n, how);
}

// `call(record, way, copied)` on a fresh record of `state` each way; `n` is the call's number, for the messages.
template <class Call> void RunWays(difftest::Context &ctx, const char *what, const State &state, uint32_t n, Call call)
{
    Outcome o[kWays];
    for (int w = 0; w < kWays; ++w) {
        const Way way = static_cast<Way>(w);
        ctx.Mark(way == kOriginal ? "original" : "ours");
        Record r(state, way);
        o[w].result = call(r.rec, way, o[w].copied);
        o[w].record = r.Shown();
    }
    Compare(ctx, what, state, n, o[kOriginal], o[kAdapter], kAdapter);
    Compare(ctx, what, state, n, o[kOriginal], o[kSlot], kSlot);
}

constexpr uint32_t kSizes[] = {0, 1, 4, 17, 40};

uint32_t __fastcall ChildAddRef(void *, void *) { return 1; }
int gChildReleases = 0;
uint32_t __fastcall ChildRelease(void *, void *)
{
    ++gChildReleases;
    return 0;
}

} // namespace

// Reads of 0 bytes up to what is left and past it (refused: error set, nothing copied), also from past the end.
DIFF_TEST(cRAMWriteRecord_GetFieldVoid, 0xb70b80)
{
    using Fn = bool(__thiscall *)(void *, void *, uint32_t);
    auto orig = ctx.Original<Fn>(0xb70b80);
    for (uint32_t size : kSizes) {
        for (uint32_t pos = 0; pos <= size + 2; ++pos) {
            const uint32_t left = size > pos ? size - pos : 0;
            for (uint32_t n : {0u, 1u, 2u, 4u, left ? left - 1 : 0u, left, left + 1, left + 4, 0x80000000u}) {
                for (uint8_t error : {uint8_t(0), uint8_t(1)}) {
                    RunWays(ctx, "GetFieldVoid", {size, size, pos, error}, n, [&](cRAMWriteRecord *rec, Way way, Bytes &copied) -> uint32_t {
                        copied.assign(48, 0xEE);
                        return way == kOriginal  ? orig(rec, copied.data(), n)
                               : way == kAdapter ? A::GetFieldVoid(rec, nullptr, copied.data(), n)
                                                 : CallSlot<bool>(rec, 0, 27, static_cast<void *>(copied.data()), n);
                    });
                }
            }
        }
    }
}

// Writes inside the data, up to and over its end, and from past the end (the gap filled with 0); with and without spare room.
DIFF_TEST(cRAMWriteRecord_SetFieldVoid, 0xb70c40)
{
    using Fn = bool(__thiscall *)(void *, const void *, uint32_t);
    auto orig = ctx.Original<Fn>(0xb70c40);
    std::mt19937 rng(0xb70c);
    uint8_t source[0x1800];
    for (uint8_t &b : source) b = static_cast<uint8_t>(rng());
    for (uint32_t size : kSizes) {
        for (uint32_t reserve : {size, size + 3, size + 200}) {
            for (uint32_t pos = 0; pos <= size + 3; ++pos) {
                const uint32_t left = size > pos ? size - pos : 0;
                for (uint32_t n : {0u, 1u, left ? left - 1 : 0u, left, left + 1, left + 30, 0x1800u}) {
                    RunWays(ctx, "SetFieldVoid", {size, reserve, pos, uint8_t(pos % 2)}, n, [&](cRAMWriteRecord *rec, Way way, Bytes &) -> uint32_t {
                        const void *const from = source;
                        return way == kOriginal  ? orig(rec, from, n)
                               : way == kAdapter ? A::SetFieldVoid(rec, nullptr, from, n)
                                                 : CallSlot<bool>(rec, 0, 51, from, n);
                    });
                }
            }
        }
    }
}

DIFF_TEST(cRAMWriteRecord_GetSize, 0xb70be0)
{
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *)>(0xb70be0);
    for (uint32_t size : {0u, 1u, 3u, 0x1000u, 0x2345u}) {
        RunWays(ctx, "GetSize", {size, size + 9, 1, 0}, 0, [&](cRAMWriteRecord *rec, Way way, Bytes &) -> uint32_t {
            return way == kOriginal ? orig(rec) : way == kAdapter ? A::GetSize(rec, nullptr) : CallSlot<uint32_t>(rec, 0, 52);
        });
    }
}

// Shorter, the same and longer (new bytes 0), within and past the room there is; the position stays.
DIFF_TEST(cRAMWriteRecord_SetSize, 0xb70d50)
{
    auto orig = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0xb70d50);
    for (uint32_t size : kSizes) {
        for (uint32_t reserve : {size, size + 3, size + 200}) {
            for (uint32_t n : {0u, 1u, size, size + 1, size + 3, size + 4, size * 2 + 1, 0x1234u}) {
                RunWays(ctx, "SetSize", {size, reserve, size / 2, 0}, n, [&](cRAMWriteRecord *rec, Way way, Bytes &) -> uint32_t {
                    return way == kOriginal ? orig(rec, n) : way == kAdapter ? A::SetSize(rec, nullptr, n) : CallSlot<bool>(rec, 0, 53, n);
                });
            }
        }
    }
}

// The deleting destructor: a set child released, the vector freed, the record freed when bit 0 is set. The bytes of a record
// that stays are compared. Ours runs as the adapter and through the three thunk slots (+4 slot 19, +0x20 and +0x30 slot 21).
DIFF_TEST(cRAMWriteRecord_DeletingDestructor, 0xb705c0)
{
    using Fn = void *(__thiscall *)(void *, uint32_t);
    auto orig = ctx.Original<Fn>(0xb705c0);
    void *childTable[3] = {nullptr, reinterpret_cast<void *>(&ChildAddRef), reinterpret_cast<void *>(&ChildRelease)};
    void **child = childTable;
    struct Route {
        Way way;
        uint32_t face;
        int slot; // -1: the function itself
    };
    const Route routes[] = {{kOriginal, 0, -1}, {kAdapter, 0, -1}, {kOriginal, 4, 19}, {kSlot, 4, 19},
                            {kOriginal, 0x20, 21}, {kSlot, 0x20, 21}, {kOriginal, 0x30, 21}, {kSlot, 0x30, 21}};
    for (uint32_t flags : {0u, 1u, 0x100u, 0xffu, 2u}) {
        for (uint32_t size : {0u, 1u, 100u, 0x1000u, 0x2345u}) {
            for (bool withChild : {false, true}) {
                Bytes first;
                for (const Route &route : routes) {
                    ctx.Mark(kWayNames[route.way]);
                    void *const memory = ::operator new(cRAMWriteRecord::kSize);
                    cRAMWriteRecord *rec = Build(memory, {size, size, 3, 1}, route.way);
                    if (withChild) rec->cGZPersistDBRecord::SetChild(reinterpret_cast<cIGZUnknown *>(&child));
                    void *const data = rec->mData.data();
                    // Blocks of 0x1000 bytes and more are over-aligned, the real block's address just before the data.
                    void *const block = data && rec->mData.capacity() >= 0x1000 ? static_cast<void **>(data)[-1] : data;
                    gChildReleases = 0;
                    difftest::FreeRecorder freed;
                    void *const returned = route.slot >= 0     ? CallSlot<void *>(rec, route.face, route.slot, flags)
                                           : route.way == kOriginal ? orig(rec, flags)
                                                                    : A::DeletingDestructor(rec, nullptr, flags);
                    freed.Stop();
                    const bool gone = freed.Freed(rec);
                    Bytes shown{uint8_t(returned == rec), uint8_t(gone), uint8_t(freed.Count()), uint8_t(block && freed.Freed(block)),
                                uint8_t(gChildReleases)};
                    if (!gone) {
                        const auto *raw = static_cast<const uint8_t *>(memory);
                        shown.resize(8); // the words stay aligned for the vtable comparison
                        shown.insert(shown.end(), raw, raw + cRAMWriteRecord::kSize);
                        ::operator delete(memory, cRAMWriteRecord::kSize);
                    }
                    if (&route == routes) first = shown;
                    ++ctx.cases;
                    if (shown.size() != first.size() || !vtpair::SameByteVectors(first, shown))
                        ctx.Fail("destructor flags 0x%x size %u child %d: %s through face 0x%x differs", flags, size, withChild,
                                 kWayNames[route.way], route.face);
                    if (gone != ((flags & 1) != 0) || gChildReleases != int(withChild))
                        ctx.Fail("destructor flags 0x%x: freed %d, child released %d times", flags, gone, gChildReleases);
                }
            }
        }
    }
}

// The class's slots on every face, each side through its own vtables; 0x1c05f0 is GetError.
DIFF_TEST(cRAMWriteRecord_Slots, 0x1c05f0)
{
    const uint8_t source[] = {9, 8, 7, 6, 5, 4, 3, 2};
    for (uint32_t size : kSizes) {
        for (uint32_t pos = 0; pos <= size; ++pos) {
            for (uint8_t error : {uint8_t(0), uint8_t(1), uint8_t(0x80)}) {
                for (uint32_t n : {0u, 1u, 3u, 8u}) {
                    Outcome o[2];
                    for (Way way : {kOriginal, kSlot}) {
                        ctx.Mark(kWayNames[way]);
                        Record r({size, size + 1, pos, error}, way);
                        Outcome &out = o[way == kSlot];
                        // (GetError, slot 18 of the streams, answers in a byte: 0x1c05f0 loads al only)
                        std::vector<uint32_t> results{CallSlot<uint32_t>(r.rec, 0, 54), CallSlot<uint32_t>(r.rec, 4, 12),
                                                      CallSlot<uint8_t>(r.rec, 0x20, 18), CallSlot<uint8_t>(r.rec, 0x30, 18),
                                                      CallSlot<uint32_t>(r.rec, 4, 10)};
                        out.copied.assign(16, 0xEE);
                        results.push_back(CallSlot<bool>(r.rec, 4, 8, static_cast<void *>(out.copied.data()), n));
                        results.push_back(CallSlot<bool>(r.rec, 4, 9, static_cast<const void *>(source), n));
                        results.push_back(CallSlot<uint8_t>(r.rec, 0x30, 18));
                        results.push_back(CallSlot<bool>(r.rec, 4, 11, size / 2 + n));
                        for (uint32_t value : results)
                            for (int i = 0; i < 4; ++i) out.copied.push_back(uint8_t(value >> (8 * i)));
                        out.record = r.Shown();
                    }
                    Compare(ctx, "slots", {size, size + 1, pos, error}, n, o[0], o[1], kSlot);
                }
            }
        }
    }
}
