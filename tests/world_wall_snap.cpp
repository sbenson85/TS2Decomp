// Differential tests for src/world/WorldWallSnap.* (lane 261209n): 0x7e2de0, the wall segment nearest to a position, and
// 0x7e2db0, the same at the level of the ground. The original runs on one side and ours on the other against the same fake
// world database (slots 39 and 69) and fake partition manager (slots 50, 57 and 58), answering from hashes of their arguments;
// the answer, the six output words (a canary shows an untouched output) and every call made through the fakes (pointer
// arguments logged as what they point at) are compared.
//
// Narrowings (documented in db/status/cWallGraph.jsonl): a position whose level word is negative is never in the fake world,
// so the "one level lower" recursion ends there (the original recurses without a bound while the world says yes); the
// partition answers are 0 to 3 edges and wall ids hash-derived, never the real manager's; positions are finite floats
// (NaN positions are not exercised). The level of the ground (0x7ddd90, 0x7e2db0 only) is a stand-in on both sides.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "worldfx.h"

#include "world/WorldHeights.h"
#include "world/WorldWallSnap.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, 4);
    return b;
}

uint32_t Mix(uint32_t h, uint32_t w) { return (h ^ w) * 0x9e3779b1u + 0x7f4a7c15u; }

uint32_t gSalt;
worldfx::Fake gPartitions;

uint32_t HashWords(const uint32_t *w, unsigned n)
{
    uint32_t h = gSalt;
    for (unsigned i = 0; i < n; ++i) h = Mix(h, w[i]);
    return h ^ (h >> 15);
}

// The slot's pointer argument is replaced in the log by the words it points at (the buffers differ between the sides).
void LogWords(const uint32_t *p, unsigned n, unsigned fromEnd)
{
    worldfx::gLog[worldfx::gLog.size() - fromEnd] = 0x5ec0cd00u;
    for (unsigned i = 0; i < n; ++i) worldfx::gLog.push_back(p[i]);
}

// 0x...(world DB slot 69): in the world when the level word is non-negative and the position hashes well.
uint32_t InWorld(worldfx::Fake *, const uint32_t *args)
{
    const uint32_t *const point = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    LogWords(point, 3, 1);
    return int32_t(point[2]) >= 0 && HashWords(point, 3) % 9 != 0;
}
uint32_t GetPartitions(worldfx::Fake *, const uint32_t *) { return uint32_t(uintptr_t(&gPartitions)); }

// Partition slot 50: the id of a wall segment (zero for two in three).
uint32_t WallId(worldfx::Fake *, const uint32_t *args)
{
    const uint32_t *const seg = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    LogWords(seg, 6, 1);
    const uint32_t h = HashWords(seg, 6);
    return h % 3 == 0 ? (h >> 8) | 1 : 0;
}
// Slot 57: the count of wall edges at a vertex.
uint32_t EdgeCount(worldfx::Fake *, const uint32_t *args)
{
    const uint32_t *const v = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    LogWords(v, 3, 1);
    return HashWords(v, 3) % 5 == 0 ? 0u : (HashWords(v, 3) >> 12) % 4;
}
// Slot 58 (hidden result pointer, vertex, index): a segment on a neighbouring tile edge, unit steps; the level the vertex's.
uint32_t EdgeAt(worldfx::Fake *, const uint32_t *args)
{
    uint32_t *const out = reinterpret_cast<uint32_t *>(uintptr_t(args[0]));
    const uint32_t *const v = reinterpret_cast<const uint32_t *>(uintptr_t(args[1]));
    worldfx::gLog[worldfx::gLog.size() - 3] = 0x5ec0cd00u;
    worldfx::gLog[worldfx::gLog.size() - 2] = 0x5ec0cd01u;
    for (unsigned i = 0; i < 3; ++i) worldfx::gLog.push_back(v[i]);
    uint32_t w[4] = {v[0], v[1], v[2], args[2]};
    const uint32_t h = HashWords(w, 4);
    float x, y, level;
    std::memcpy(&x, &v[0], 4);
    std::memcpy(&y, &v[1], 4);
    std::memcpy(&level, &v[2], 4);
    const float x0 = x + float(int(h % 3) - 1), y0 = y + float(int((h >> 4) % 3) - 1);
    const bool horizontal = (h >> 8) & 1;
    const float x1 = horizontal ? x0 + 1.0f : x0, y1 = horizontal ? y0 : y0 + 1.0f;
    const float f[6] = {(h >> 9) & 1 ? x1 : x0, (h >> 9) & 1 ? y1 : y0, level, (h >> 9) & 1 ? x0 : x1, (h >> 9) & 1 ? y0 : y1, level};
    std::memcpy(out, f, sizeof f);
    return uint32_t(uintptr_t(out));
}

// 0x7ddd90 stand-in (both sides): (x, y, the level word, one lower for half the points that have one above 0).
int32_t *__cdecl StandGround(int32_t *out, const float *in)
{
    std::memcpy(&out[0], &in[0], 4);
    std::memcpy(&out[1], &in[1], 4);
    int32_t level;
    std::memcpy(&level, &in[2], 4);
    uint32_t w[3];
    std::memcpy(w, in, 12);
    out[2] = level > 0 && (HashWords(w, 3) & 1) ? level - 1 : level;
    return out;
}

// A position near the tile grid: sometimes exactly on lines and quarters; the level a small non-negative word, sometimes negative.
void RandomPosition(std::mt19937 &r, float *p)
{
    auto coordinate = [&r]() -> float {
        switch (r() % 4) {
        case 0: return float(int(r() % 14) - 2);
        case 1: return float(int(r() % 56) - 8) * 0.25f;
        default: return float(int(r() % 1400) - 200) * 0.01f;
        }
    };
    p[0] = coordinate();
    p[1] = coordinate();
    const int32_t level = r() % 12 == 0 ? -int32_t(r() % 3) : int32_t(r() % 5);
    std::memcpy(&p[2], &level, 4);
}

constexpr uint32_t kCanary = 0xcdcdcdcdu;

struct Outcome {
    uint32_t out[6];
    bool result;
    std::vector<uint32_t> log;
    bool operator==(const Outcome &o) const { return result == o.result && std::memcmp(out, o.out, sizeof out) == 0 && log == o.log; }
};

template <class Fn> Outcome Run(Fn fn, const float *position)
{
    Outcome o;
    for (uint32_t &w : o.out) w = kCanary;
    worldfx::gLog.clear();
    o.result = fn(position, reinterpret_cast<float *>(o.out));
    o.log = worldfx::gLog;
    return o;
}

void Program(worldfx::Fake &world)
{
    world.Reset(500);
    world.Set(69, 1, 0, &InWorld);
    world.Set(39, 0, 0, &GetPartitions);
    gPartitions.Reset(501);
    gPartitions.Set(50, 1, 0, &WallId);
    gPartitions.Set(57, 1, 0, &EdgeCount);
    gPartitions.Set(58, 3, 0, &EdgeAt);
}

void Compare(difftest::Context &ctx, uint32_t rva, bool onGround, const char *name, uint32_t seed)
{
    svcfx::AllocatorScope allocator;
    worldfx::Scope scope;
    scope.Set(worldfx::kWorldDbCell, &worldfx::gWorldDb);
    shape::StandIn ground{0x7ddd90u, &worldheights::WithLevelOfGround, &StandGround};
    std::mt19937 r(seed);
    using Fn = bool(__cdecl *)(const float *, float *);
    const auto original = ctx.Original<Fn>(rva);
    const Fn ours = onGround ? &worldwalls::NearestWallSegmentOnGround : &worldwalls::NearestWallSegment;
    unsigned found = 0, none = 0;
    for (int i = 0; i < 6000; ++i) {
        gSalt = r();
        Program(worldfx::gWorldDb);
        float position[3];
        RandomPosition(r, position);
        const Outcome a = Run(original, position);
        const Outcome b = Run(ours, position);
        ++ctx.cases;
        (a.result ? found : none)++;
        if (!(a == b)) {
            ctx.Fail("%s case %d: position (%g, %g, %d): result %d vs %d, out {%08x %08x %08x %08x %08x %08x} vs {%08x %08x %08x %08x %08x %08x}, log %zu vs %zu words",
                     name, i, position[0], position[1], int32_t(Bits(position[2])), a.result, b.result, a.out[0], a.out[1], a.out[2],
                     a.out[3], a.out[4], a.out[5], b.out[0], b.out[1], b.out[2], b.out[3], b.out[4], b.out[5], a.log.size(), b.log.size());
            return;
        }
    }
    if (found < 1000 || none < 100) ctx.Fail("%s: the cases are too one-sided (%u found, %u none)", name, found, none);
}

} // namespace

DIFF_TEST(WorldWallSnap_NearestWallSegment, 0x7e2de0)
{
    // Also reached: 0x7dd870, 0x7dd9d0, 0x7dde80, 0x7dede0, 0x7de310, 0x7ddea0, 0x7eed90, 0x256950, 0x2e5870, 0x2c9bd0.
    Compare(ctx, 0x7e2de0, false, "NearestWallSegment", 0x7e2de0);
}

DIFF_TEST(WorldWallSnap_NearestWallSegmentOnGround, 0x7e2db0)
{
    Compare(ctx, 0x7e2db0, true, "NearestWallSegmentOnGround", 0x7e2db0);
}
