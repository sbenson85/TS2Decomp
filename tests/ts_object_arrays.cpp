// Differential tests for cTSObject's object arrays (src/ts/cTSObjectArrays.cpp, slots 265-275). Each case builds the
// same random world twice (tests/ts_object_world.h): a list of up to six word arrays and a cursor list of its own
// length (sometimes shorter or longer), with cursors and indices mostly near the valid range, negative and past the
// end included, under random high words. Both sides are called through the thiscall ABI with whole 32-bit arguments,
// so only the low word of each index may matter. Returned addresses compare as world offsets; word answers in ax.
// Narrowed (docs/verification.md): for the cursor-element slots 271 / 272, an array with no cursor (the cursor list
// shorter than the array list) is not run on the original, which reads past the cursor list there; ours must find
// nothing (null, no write), and that is what those cases compare against.
#include "ts_object_world.h"
#include "vt_pairs.h"
#include "shape.h"

#include "hook/hooks.h"

#include <cstdint>
#include <type_traits>

namespace {

using tsworld::Rel;
using tsworld::World;

constexpr size_t kArrays = 0x1200;  // the list of arrays: up to 6 vectors of 12 bytes
constexpr size_t kCursors = 0x1300; // the cursor words
constexpr size_t kWords = 0x1400;   // array k's words at kWords + 0x20 * k
constexpr uint32_t kMaxArrays = 6;
constexpr uint32_t kMaxWords = 12;

uint32_t gArg[3];
uint32_t gArrays;  // the case's array count
uint32_t gCursors; // the case's cursor count

// Whether the case's array index names an array that has no cursor.
bool ArrayWithoutCursor()
{
    const int16_t array = static_cast<int16_t>(gArg[0]);
    return array >= 0 && static_cast<uint32_t>(array) < gArrays && static_cast<uint32_t>(array) >= gCursors;
}

// A signed index near [0, limit), or now and then any word; always under a random high word.
uint32_t NearIndex(std::mt19937 &r, uint32_t limit)
{
    const uint32_t low = r() % 4 ? static_cast<uint32_t>(static_cast<int32_t>(r() % (limit + 4)) - 2) : r();
    return (r() & 0xffff0000u) | (low & 0xffffu);
}

void Build(World &w, uint32_t seed)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    const uint32_t arrays = r() % (kMaxArrays + 1);
    gArrays = arrays;
    w.Link(0x198, kArrays);
    w.Link(0x19c, kArrays + 12 * arrays);
    w.Link(0x1a0, kArrays + 12 * (arrays + r() % 2));
    for (uint32_t k = 0; k < arrays; ++k) {
        const size_t words = kWords + 0x20 * k;
        const uint32_t length = r() % (kMaxWords + 1);
        w.Link(kArrays + 12 * k, words);
        w.Link(kArrays + 12 * k + 4, words + 2 * length);
        w.Link(kArrays + 12 * k + 8, words + 2 * (length + r() % 3));
    }
    // Usually one cursor per array; sometimes fewer or more.
    uint32_t cursors = arrays;
    if (r() % 4 == 0) cursors = r() % (kMaxArrays + 2);
    gCursors = cursors;
    w.Link(0x1a4, kCursors);
    w.Link(0x1a8, kCursors + 2 * cursors);
    w.Link(0x1ac, kCursors + 2 * (cursors + r() % 2));
    // Cursor words mostly inside or just outside their array.
    for (uint32_t k = 0; k < kMaxArrays + 2; ++k)
        if (r() % 4) w.Put<uint16_t>(kCursors + 2 * k, static_cast<uint16_t>(static_cast<int32_t>(r() % 16) - 2));

    gArg[0] = NearIndex(r, kMaxArrays);
    gArg[1] = NearIndex(r, kMaxWords);
    gArg[2] = r();
}

using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);
using Fn2 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t);
using Fn3 = uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t);

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

// `mask` keeps the defined part of a word answer; `address` compares the answer as a world offset. With `narrowed`,
// a case whose array has no cursor expects nothing found (null, or no write) instead of running the original.
template <typename Fn, typename Member>
void CompareSlot(difftest::Context &ctx, const char *name, uint32_t rva, Member member, uint32_t mask, bool address,
                 bool narrowed = false)
{
    const Fn original = ctx.Original<Fn>(rva);
    const Fn ours = Ours<Fn>(member);
    auto run = [mask, address](Fn fn, World &w) -> uint32_t {
        uint32_t answer;
        if constexpr (std::is_same_v<Fn, Fn1>) answer = fn(w.data, gArg[0]);
        else if constexpr (std::is_same_v<Fn, Fn2>) answer = fn(w.data, gArg[0], gArg[1]);
        else answer = fn(w.data, gArg[0], gArg[1], gArg[2]);
        if (address) return Rel(reinterpret_cast<void *>(static_cast<uintptr_t>(answer)));
        return answer & mask;
    };
    auto nothing = [address]() -> uint32_t { return address ? Rel(nullptr) : 0u; };
    tsworld::Compare(
        ctx, name, 2000, Build,
        [&](World &w) { return narrowed && ArrayWithoutCursor() ? nothing() : run(original, w); },
        [&](World &w) { return run(ours, w); });
}

} // namespace

DIFF_TEST(TSObject_GetCinematicTarget, 0x5304b0)
{
    CompareSlot<Fn1>(ctx, "GetCinematicTarget", 0x5304b0, &cTSObject::GetCinematicTarget, ~0u, true);
}

DIFF_TEST(TSObject_GetCinematicTargetCount, 0x530490)
{
    const auto original = ctx.Original<uint32_t(__thiscall *)(void *)>(0x530490);
    tsworld::Compare(
        ctx, "GetCinematicTargetCount", 400, Build, [&](World &w) { return original(w.data); },
        [](World &w) { return static_cast<uint32_t>(w.Object()->cTSObject::GetCinematicTargetCount()); });
}

DIFF_TEST(TSObject_GetObjectArrayElementPtr, 0x530500)
{
    CompareSlot<Fn2>(ctx, "GetObjectArrayElementPtr", 0x530500, &cTSObject::GetObjectArrayElementPtr, ~0u, true);
}

DIFF_TEST(TSObject_GetObjectArrayElement, 0x530560)
{
    CompareSlot<Fn2>(ctx, "GetObjectArrayElement", 0x530560, &cTSObject::GetObjectArrayElement, 0xffffu, false);
}

DIFF_TEST(TSObject_GetObjectArrayCursorPtr, 0x530680)
{
    CompareSlot<Fn1>(ctx, "GetObjectArrayCursorPtr", 0x530680, &cTSObject::GetObjectArrayCursorPtr, ~0u, true);
}

DIFF_TEST(TSObject_SetObjectArrayCursor, 0x53d900)
{
    CompareSlot<Fn2>(ctx, "SetObjectArrayCursor", 0x53d900, &cTSObject::SetObjectArrayCursor, 0u, false);
}

DIFF_TEST(TSObject_GetObjectArrayCursorElementPtr, 0x530610)
{
    CompareSlot<Fn1>(ctx, "GetObjectArrayCursorElementPtr", 0x530610, &cTSObject::GetObjectArrayCursorElementPtr, ~0u,
                     true, true);
}

DIFF_TEST(TSObject_SetObjectArrayCursorElement, 0x53d890)
{
    CompareSlot<Fn2>(ctx, "SetObjectArrayCursorElement", 0x53d890, &cTSObject::SetObjectArrayCursorElement, 0u,
                     false, true);
}

DIFF_TEST(TSObject_GetObjectArraySize, 0x5305c0)
{
    CompareSlot<Fn1>(ctx, "GetObjectArraySize", 0x5305c0, &cTSObject::GetObjectArraySize, 0xffffu, false);
}

DIFF_TEST(TSObject_GetObjectArrayCursor, 0x5306b0)
{
    CompareSlot<Fn1>(ctx, "GetObjectArrayCursor", 0x5306b0, &cTSObject::GetObjectArrayCursor, 0xffffu, false);
}

DIFF_TEST(TSObject_SetObjectArrayElement, 0x53d830)
{
    CompareSlot<Fn3>(ctx, "SetObjectArrayElement", 0x53d830, &cTSObject::SetObjectArrayElement, 0u, false);
}
