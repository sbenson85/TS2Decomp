// Differential tests for the timers' cIAnimTimer slots other than Update (lane 261118j, row AN-3a): Start, Stop, Reset,
// SetRate (cCustomAnimTimer2), IsRunning, GetTime, GetListener and ListenerCount (cAnimTimer), the finds, the adds and
// the removes. Each is called through the face's vtable copy (the image's thunk, or our body); Stop's slot 12 call
// goes to the fake (through the real table or the alternative one). The lists are empty (null or a block), filled, or
// at capacity, an add there growing the block or failing (operator new throws).
// Fixture: tests/anim_timer_fixture.h.
#include "anim_timer_fixture.h"

#include <cmath>

namespace {

using namespace atfx;
using nGZSceneDBAnim::cAnimTimerAdapters;
using nTSSG::cCustomAnimTimer2Adapters;

enum Fn {
    kStart, kStop, kReset, kSetRate, kIsRunning, kGetTime, kGetListener, kListenerCount, kFindListener, kFindCallback,
    kAddListener, kAddCallback, kRemoveListenerAt, kRemoveCallbackAt
};
constexpr unsigned kSlots[] = {0, 1, 2, 3, 9, 12, 13, 15, 14, 17, 5, 7, 6, 8};

void *Ours(int kind, Fn f)
{
    if (kind == 0) {
        switch (f) {
        case kStart: return reinterpret_cast<void *>(&cAnimTimerAdapters::Start);
        case kStop: return reinterpret_cast<void *>(&cAnimTimerAdapters::Stop);
        case kReset: return reinterpret_cast<void *>(&cAnimTimerAdapters::Reset);
        case kIsRunning: return reinterpret_cast<void *>(&cAnimTimerAdapters::IsRunning);
        case kGetTime: return reinterpret_cast<void *>(&cAnimTimerAdapters::GetTime);
        case kGetListener: return reinterpret_cast<void *>(&cAnimTimerAdapters::GetListener);
        case kListenerCount: return reinterpret_cast<void *>(&cAnimTimerAdapters::ListenerCount);
        case kFindListener: return reinterpret_cast<void *>(&cAnimTimerAdapters::FindListener);
        case kFindCallback: return reinterpret_cast<void *>(&cAnimTimerAdapters::FindCallback);
        case kAddListener: return reinterpret_cast<void *>(&cAnimTimerAdapters::AddListener);
        case kAddCallback: return reinterpret_cast<void *>(&cAnimTimerAdapters::AddCallback);
        case kRemoveListenerAt: return reinterpret_cast<void *>(&cAnimTimerAdapters::RemoveListenerAt);
        case kRemoveCallbackAt: return reinterpret_cast<void *>(&cAnimTimerAdapters::RemoveCallbackAt);
        default: return nullptr;
        }
    }
    switch (f) {
    case kStart: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Start);
    case kStop: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Stop);
    case kReset: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::Reset);
    case kSetRate: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::SetRate);
    case kIsRunning: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::IsRunning);
    case kGetTime: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::GetTime);
    case kFindListener: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::FindListener);
    case kFindCallback: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::FindCallback);
    case kAddListener: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddListener);
    case kAddCallback: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::AddCallback);
    case kRemoveListenerAt: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::RemoveListenerAt);
    case kRemoveCallbackAt: return reinterpret_cast<void *>(&cCustomAnimTimer2Adapters::RemoveCallbackAt);
    default: return nullptr;
    }
}

// The path names of each function.
struct PathSet {
    const char *const *names;
    unsigned count;
};
const char *const kStartNames[] = {"real table", "alternative table"};
const char *const kStopNames[] = {"real table", "alternative table", "fields changed by a callee"};
const char *const kResetNames[] = {"ticks zero", "ticks other"};
const char *const kRateNames[] = {"same rate", "another rate", "a NaN", "zeros of either sign", "the same NaN bits"};
const char *const kRunningNames[] = {"running", "stopped"};
const char *const kTimeNames[] = {"elapsed", "override (custom)"};
const char *const kGetNames[] = {"first", "later"};
const char *const kCountNames[] = {"empty", "filled"};
const char *const kFindNames[] = {"found first", "found after a duplicate", "absent", "a null list", "an empty block"};
const char *const kAddNames[] = {"room", "grown at capacity", "growing fails", "a null list"};
const char *const kRemoveNames[] = {"first", "middle", "last"};

PathSet Names(Fn f)
{
    switch (f) {
    case kStart: return {kStartNames, 2};
    case kStop: return {kStopNames, 3};
    case kReset: return {kResetNames, 2};
    case kSetRate: return {kRateNames, 5};
    case kIsRunning: return {kRunningNames, 2};
    case kGetTime: return {kTimeNames, 2};
    case kGetListener: return {kGetNames, 2};
    case kListenerCount: return {kCountNames, 2};
    case kFindListener:
    case kFindCallback: return {kFindNames, 5};
    case kAddListener:
    case kAddCallback: return {kAddNames, 4};
    default: return {kRemoveNames, 3};
    }
}

void TestFace(difftest::Context &ctx, int kind, Fn f)
{
    const Kind &k = kKinds[kind];
    const unsigned slot = kSlots[f];
    void *const ours = Ours(kind, f);
    const bool listeners = f == kGetListener || f == kListenerCount || f == kFindListener || f == kAddListener ||
                           f == kRemoveListenerAt;
    Scope scope;
    Stands stands;
    const PathSet set = Names(f);
    unsigned hits[8] = {};
    const char *const name = set.names[0];
    (void)name;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed * 16 + uint32_t(f) * 2 + uint32_t(kind));
        const bool alt = rng() % 3 == 0;
        // The list under test: count, room, and for an add the failure.
        const unsigned shape = rng() % 6;
        unsigned count = shape == 0 ? 0 : 1 + rng() % 6, room = shape < 2 ? (rng() % 2 ? 0 : 1 + rng() % 3) : rng() % 3;
        if (f == kGetListener || f == kRemoveListenerAt || f == kRemoveCallbackAt) count += count == 0;
        const bool fails = (f == kAddListener || f == kAddCallback) && room == 0 && rng() % 2;
        const unsigned otherCount = rng() % 4, otherRoom = rng() % 2;
        const unsigned index = count ? rng() % count : 0;
        const int32_t ticks = rng() % 3 == 0 ? 0 : SomeTicks(rng);
        // SetRate's rates: the same, the sign flipped, NaNs (new, old, or the same bits), zeros of either sign, other.
        const unsigned ratePick = rng() % 7;
        float oldRate = SomeRate(rng);
        float rate = SomeRate(rng);
        const float nan = Float(0x7fc00000u | (rng() & 0x803fffffu));
        if (ratePick == 0) rate = oldRate;
        if (ratePick == 1) rate = Float(Bits(oldRate) ^ 0x80000000u);
        if (ratePick == 2) (rng() % 2 ? rate : oldRate) = nan;
        if (ratePick == 3) rate = Float(rng() % 2 ? 0x80000000u : 0), oldRate = Float(rng() % 2 ? 0x80000000u : 0);
        if (ratePick == 4) rate = oldRate = nan;
        const unsigned itemPick = rng() % 6;
        const Env env = DrawEnv(rng);
        Script s;
        for (uint32_t &t : s.times) t = rng() % 3 ? rng() : rng() % 100;
        for (uint8_t &r : s.running) r = uint8_t(rng() % 2);
        s.mutRate = rng() % 2 ? 1 + rng() % 4 : 0, s.mutSeed = rng();
        Blob out[2];
        uint32_t item = 0, overrideTime = 0, oldBits = 0;
        unsigned mutations = 0;
        int found = -2;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 11);
            BeginSide(k, gObj, s);
            Lay(k, gObj, fill, alt ? 1 : 0);
            gSwapVbt = true;
            uint8_t *const list = gObj + (listeners ? k.listeners : k.callbacks);
            uint8_t *const other = gObj + (listeners ? k.callbacks : k.listeners);
            MakeVector(list, fill, count, room, listeners ? gListenerPool : gCbs);
            MakeVector(other, fill, otherCount, otherRoom, listeners ? gCbs : gListenerPool);
            Put(gObj + kRate, Drawn(Bits(oldRate)));
            oldBits = Bits(oldRate);
            if (k.total) overrideTime = Word(gObj + k.overrideTime);
            // The item to find or add: one of the list's (the first, a later one), or another.
            const uint32_t first = Word(list);
            const unsigned n = Count(list);
            if (itemPick < 3 && n) item = Word(reinterpret_cast<void *>(uintptr_t(first + 4 * (itemPick ? fill() % n : 0))));
            else item = itemPick == 3 ? 0 : P(listeners ? &gLis[fill() % 4] : gCbs[fill() % 4]) ^ (itemPick == 4 ? 4 : 0);
            if (side == 0) {
                found = -1;
                for (unsigned i = 0; i < n && found < 0; ++i)
                    if (Word(reinterpret_cast<void *>(uintptr_t(first + 4 * i))) == item) found = int(i);
            }
            if (fails) gFailAt = gNews + 1;
            gFaceVt[slot] = side ? ours : ImageSlot(k.faceVt, slot);
            void *const fn = gFaceVt[slot];
            uint8_t *const face = gObj + k.face;
            Blob &b = out[side];
            // The result is kept in a local: a Blob growing inside Ended would allocate through the armed stub.
            uint32_t result = 0x5e5e5e5e;
            InEnv(env, b, [&] {
                b.push_back(uint32_t(Ended([&] {
                    switch (f) {
                    case kStart:
                    case kStop: reinterpret_cast<void(__fastcall *)(void *, void *)>(fn)(face, nullptr); break;
                    case kReset: reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(fn)(face, nullptr, ticks); break;
                    case kSetRate: reinterpret_cast<void(__fastcall *)(void *, void *, float)>(fn)(face, nullptr, rate); break;
                    case kIsRunning: result = reinterpret_cast<bool(__fastcall *)(void *, void *)>(fn)(face, nullptr); break;
                    case kGetTime:
                    case kListenerCount: result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(face, nullptr); break;
                    case kGetListener:
                        result = P(reinterpret_cast<void *(__fastcall *)(void *, void *, int32_t)>(fn)(face, nullptr, int32_t(index)));
                        break;
                    case kFindListener:
                    case kFindCallback:
                        result = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, void *)>(fn)(
                            face, nullptr, reinterpret_cast<void *>(uintptr_t(item)));
                        break;
                    case kAddListener:
                    case kAddCallback:
                        reinterpret_cast<void(__fastcall *)(void *, void *, void *)>(fn)(face, nullptr, reinterpret_cast<void *>(uintptr_t(item)));
                        break;
                    default: reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(fn)(face, nullptr, int32_t(index)); break;
                    }
                })));
            });
            b.push_back(f == kGetListener ? Rec(result) : result);
            Dump(b, gObj, sizeof(gObj), k);
            DumpVector(b, gObj + k.listeners);
            DumpVector(b, gObj + k.callbacks);
            Events(b);
            EndSide(b);
            if (side == 0) mutations = gMutations;
        }
        switch (f) {
        case kStart: ++hits[alt]; break;
        case kStop: ++hits[alt], hits[2] += mutations != 0; break;
        case kReset: ++hits[ticks != 0]; break;
        case kSetRate:
            ++hits[Bits(rate) == oldBits || rate == Float(oldBits) ? 0 : 1];
            hits[2] += std::isnan(rate) || std::isnan(Float(oldBits));
            hits[3] += rate == 0.0f && Float(oldBits) == 0.0f;
            hits[4] += std::isnan(rate) && Bits(rate) == oldBits;
            break;
        case kIsRunning: ++hits[s.running[0] ? 0 : 1]; break;
        case kGetTime: ++hits[overrideTime ? 1 : 0]; break;
        case kGetListener: ++hits[index ? 1 : 0]; break;
        case kListenerCount: ++hits[count ? 1 : 0]; break;
        case kFindListener:
        case kFindCallback:
            if (count == 0) ++hits[room ? 4 : 3];
            else if (found < 0) ++hits[2];
            else ++hits[found == 0 && itemPick == 0 ? 0 : 1];
            break;
        case kAddListener:
        case kAddCallback:
            if (count + room == 0) ++hits[3];
            else ++hits[room ? 0 : fails ? 2 : 1];
            break;
        default: ++hits[index == 0 ? 0 : index + 1 == count ? 2 : 1]; break;
        }
        if (!svcfx::Same(ctx, out[0], out[1], "face slot", seed)) return;
    }
    for (unsigned i = 0; i < set.count; ++i) {
        if (f == kGetTime && kind == 0 && i == 1) continue; // cAnimTimer has no override time
        if (hits[i] < 40) ctx.Fail("face slot %u: path %s hit %u times (40 wanted)", slot, set.names[i], hits[i]);
    }
}

} // namespace

DIFF_TEST(AnimTimer_Start, 0xa25220) { TestFace(ctx, 0, kStart); }
DIFF_TEST(CustomAnimTimer2_Start, 0x2b7730) { TestFace(ctx, 1, kStart); }
DIFF_TEST(AnimTimer_Stop, 0xa25230) { TestFace(ctx, 0, kStop); }
DIFF_TEST(CustomAnimTimer2_Stop, 0x2b7740) { TestFace(ctx, 1, kStop); }
DIFF_TEST(AnimTimer_Reset, 0xa251f0) { TestFace(ctx, 0, kReset); }
DIFF_TEST(CustomAnimTimer2_Reset, 0x2b7680) { TestFace(ctx, 1, kReset); }
DIFF_TEST(CustomAnimTimer2_SetRate, 0x2b76c0) { TestFace(ctx, 1, kSetRate); }
DIFF_TEST(AnimTimer_IsRunning, 0xa250d0) { TestFace(ctx, 0, kIsRunning); }
DIFF_TEST(CustomAnimTimer2_IsRunning, 0x2b7520) { TestFace(ctx, 1, kIsRunning); }
DIFF_TEST(AnimTimer_GetTime, 0xa24fc0) { TestFace(ctx, 0, kGetTime); }
DIFF_TEST(CustomAnimTimer2_GetTime, 0x2b73f0) { TestFace(ctx, 1, kGetTime); }
DIFF_TEST(AnimTimer_GetListener, 0xa24fa0) { TestFace(ctx, 0, kGetListener); }
DIFF_TEST(AnimTimer_ListenerCount, 0xa250e0) { TestFace(ctx, 0, kListenerCount); }
DIFF_TEST(AnimTimer_FindListener, 0xa25050) { TestFace(ctx, 0, kFindListener); }
DIFF_TEST(CustomAnimTimer2_FindListener, 0x2b74a0) { TestFace(ctx, 1, kFindListener); }
DIFF_TEST(AnimTimer_FindCallback, 0xa25090) { TestFace(ctx, 0, kFindCallback); }
DIFF_TEST(CustomAnimTimer2_FindCallback, 0x2b74e0) { TestFace(ctx, 1, kFindCallback); }
DIFF_TEST(AnimTimer_AddListener, 0xa24f30) { TestFace(ctx, 0, kAddListener); }
DIFF_TEST(CustomAnimTimer2_AddListener, 0x2b7360) { TestFace(ctx, 1, kAddListener); }
DIFF_TEST(AnimTimer_AddCallback, 0xa24f70) { TestFace(ctx, 0, kAddCallback); }
DIFF_TEST(CustomAnimTimer2_AddCallback, 0x2b73a0) { TestFace(ctx, 1, kAddCallback); }
DIFF_TEST(AnimTimer_RemoveListenerAt, 0xa25190) { TestFace(ctx, 0, kRemoveListenerAt); }
DIFF_TEST(CustomAnimTimer2_RemoveListenerAt, 0x2b7620) { TestFace(ctx, 1, kRemoveListenerAt); }
DIFF_TEST(AnimTimer_RemoveCallbackAt, 0xa251c0) { TestFace(ctx, 0, kRemoveCallbackAt); }
DIFF_TEST(CustomAnimTimer2_RemoveCallbackAt, 0x2b7650) { TestFace(ctx, 1, kRemoveCallbackAt); }
