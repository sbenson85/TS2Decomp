// Differential tests for nGZSceneDBAnim::cPath (lane 261119c, row AN-4a), part 2: its face's queries (positions,
// times, searches, the position at a time and the strategy's slots), under every x87 precision and rounding mode, the
// SSE unit's rounding sometimes another. Part 1: tests/anim_paths_path.cpp. Fixture: tests/anim_paths_fixture.h.
#include "anim_paths_fixture.h"

namespace {

using namespace ptfx;

void DrawKinds(std::mt19937 &rng, int32_t (&kinds)[kPathWayPoints])
{
    static const int32_t kKinds[] = {1, 1, 0, 2, -1, 3};
    for (int32_t &k : kinds) k = kKinds[rng() % std::size(kKinds)];
}
// The fakes, the face's stubs and gArea (drawn); the waypoints' kinds returned.
void Start(std::mt19937 &fill, int32_t (&kinds)[kPathWayPoints])
{
    StartSide();
    DrawKinds(fill, kinds);
    MakePathFakes(kinds);
    PathTables();
    FillArea(fill);
}
unsigned SseRc(std::mt19937 &rng, const FpMode &mode)
{
    return rng() % 3 ? mode.rc : (mode.rc + (1 + rng() % 3) * _RC_DOWN) & _MCW_RC;
}
// A time near the float bits (one of the waypoints' times, or another).
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
float F(uint32_t bits) { return std::bit_cast<float>(bits); }

// ---- GetPosition: the waypoint's slot 8 into `out` (logged), `out` returned ----
DIFF_TEST(Path_GetPosition, 0x9f6440)
{
    using Fn = uint32_t *(__fastcall *)(void *, void *, uint32_t *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6440), OurFace<Fn>(9)};
    PathScope scope;
    static const char *const names[] = {"the first", "a later one", "many waypoints"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 6 == 0 ? 40 + rng() % 10 : 1 + rng() % 6;
        const int32_t index = int32_t(rng() % 3 ? rng() % count : 0);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            int32_t kinds[kPathWayPoints];
            Start(fill, kinds);
            DrawPositions(fill);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, false), count, fill() % 3, nullptr);
            Blob &b = out[side];
            uint32_t *result = nullptr;
            Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, reinterpret_cast<uint32_t *>(gArea + 0x40), index); });
            b.push_back(Rec(P(result)));
            DumpArea(b, 0x30, 0x60);
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(index ? 1 : 0);
        if (count >= 40) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "path get position", seed)) return;
    }
    paths.Check(ctx, "path get position");
}

// ---- ItemValue and Time: a waypoint's item 0's slot 5, or its slot 10, the x87 value passed on (wider than a float) ----
void TestWide(difftest::Context &ctx, bool item)
{
    using Fn = double(__fastcall *)(void *, void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(item ? 0x9f6410 : 0x9f63f0),
                       OurFace<Fn>(item ? 10 : 11)};
    PathScope scope;
    static const char *const names[] = {"a float", "wider than a float", "a NaN", "the first", "a later one"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc);
        for (uint32_t seed = 0; seed < 60; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned count = 1 + rng() % 6;
            const int32_t index = int32_t(rng() % 3 ? rng() % count : 0);
            const uint32_t bits = DrawBits(rng, 3);
            const double value = WideNear(rng, bits);
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 2), draw(seed);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                SetWide(gFakes[kStrategy], value);
                for (double &t : gTimeOf) t = value;
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, false), count, 0, nullptr);
                Blob &b = out[side];
                double result = 0;
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, index); });
                PushDouble(b, result);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(IsNaN(bits) ? 2 : value == double(F(bits)) ? 0 : 1);
            paths.Hit(index ? 4 : 3);
            if (!svcfx::Same(ctx, out[0], out[1], item ? "path item value" : "path time", seed)) return;
        }
    }
    paths.Check(ctx, item ? "path item value" : "path time");
}
DIFF_TEST(Path_ItemValue, 0x9f6410) { TestWide(ctx, true); }
DIFF_TEST(Path_Time, 0x9f63f0) { TestWide(ctx, false); }

// ---- FindOutside: the first waypoint (or the last, backwards) farther than the radius, or -1 ----
DIFF_TEST(Path_FindOutside, 0x9f5a70)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const uint32_t *, uint32_t, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5a70), OurFace<Fn>(12)};
    PathScope scope;
    static const char *const names[] = {"forwards", "backwards", "none outside", "the first", "a later one",
                                        "exactly at the radius", "a NaN", "no waypoints", "negative count",
                                        "many waypoints", "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 150; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const unsigned size = rng() % 8 == 0 ? 40 + rng() % 20 : rng() % 8;
            const int32_t count = rng() % 10 == 0 ? -int32_t(1 + rng() % 3) : int32_t(size ? size - rng() % 2 * (rng() % size) : 0);
            const bool backwards = rng() % 2;
            const uint32_t flagWord = (rng() & 0xffffff00u) | (backwards ? 1 : 0);
            uint32_t centre[3];
            for (uint32_t &c : centre) c = PlainBits(rng);
            // the radius: plain, or the distance to one of the positions, or an edge
            uint32_t radius = rng() % 6 == 0 ? EdgeBits(rng) : rng() % 2 ? PlainBits(rng) & 0x7fffffffu : 0;
            std::mt19937 pos(seed * 5 + 9);
            DrawPositions(pos, centre);
            bool exact = false;
            if (radius == 0 && size) {
                const uint32_t *const p = gPosSeq[rng() % (std::min)(size, 64u)];
                const float dy = F(p[1]) - F(centre[1]), dx = F(p[0]) - F(centre[0]), dz = F(p[2]) - F(centre[2]);
                radius = Bits(std::sqrt(dy * dy + dx * dx + dz * dz));
                exact = true;
            }
            bool nan = false;
            for (unsigned i = 0; i < (std::min)(size, 64u); ++i)
                for (unsigned j = 0; j < 3; ++j) nan |= IsNaN(gPosSeq[i][j]);
            Blob out[2];
            int32_t result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 3), draw(seed), again(seed * 5 + 9);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                DrawPositions(again, centre);
                gCount = count;
                uint32_t *const c = reinterpret_cast<uint32_t *>(gArea + 0x20);
                c[0] = centre[0], c[1] = centre[1], c[2] = centre[2];
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, false), size, fill() % 2, nullptr);
                Blob &b = out[side];
                gPosAway = seed % 3 == 0;
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, c, radius, flagWord); });
                gPosAway = false;
                b.push_back(uint32_t(result));
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(backwards ? 1 : 0);
            if (count <= 0) paths.Hit(count ? 8 : 7);
            else paths.Hit(result < 0 ? 2 : result == (backwards ? count - 1 : 0) ? 3 : 4);
            if (exact) paths.Hit(5);
            if (nan || IsNaN(radius)) paths.Hit(6);
            if (size >= 40) paths.Hit(9);
            if (sseRc != mode.rc) paths.Hit(10);
            if (!svcfx::Same(ctx, out[0], out[1], "path find outside", seed)) return;
        }
    }
    paths.Check(ctx, "path find outside");
}

// ---- FindWayPoint: the first slot holding the pointer, or -1 ----
DIFF_TEST(Path_FindWayPoint, 0x9f5c80)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5c80), OurFace<Fn>(13)};
    PathScope scope;
    static const char *const names[] = {"found first", "found later", "not found", "empty", "null words",
                                        "many waypoints", "end below begin"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        const unsigned count = rng() % 6 == 0 ? 40 + rng() % 30 : rng() % 7;
        const unsigned which = rng() % 6;
        const void *const wanted = which == 5 ? static_cast<const void *>(&gFakes[kStrategy]) : WayPointFake(which);
        // The end word below the begin word: the count, taken unsigned, is huge, so the walk goes on past the end;
        // the wanted pointer is planted at the first slot so both stop there.
        const bool reversed = count >= 1 && rng() % 5 == 0;
        const uint32_t back = 4 * (1 + rng() % 8);
        Blob out[2];
        int32_t result = 0;
        uint32_t empty = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 4), draw(seed);
            int32_t kinds[kPathWayPoints];
            Start(fill, kinds);
            uint8_t *const obj = PlaceObject(fill, kPathBytes);
            LayPath(obj, fill, PathVbt(draw, false), count, fill() % 3, nullptr);
            empty = Word(obj + 0xc);
            if (reversed) {
                const uint32_t first = P(wanted), end = empty - back;
                std::memcpy(reinterpret_cast<void *>(uintptr_t(empty)), &first, 4);
                std::memcpy(obj + 0x10, &end, 4);
            }
            Blob &b = out[side];
            Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, wanted); });
            b.push_back(uint32_t(result));
            if (reversed) { // the end word back as laid (it points outside the vector, recorded as its distance)
                b.push_back(Word(obj + 0x10) - empty);
                std::memcpy(obj + 0x10, &gLaid[4], 4);
            }
            DumpObject(b);
            Events(b);
            EndSide(b);
        }
        if (count == 0) paths.Hit(empty ? 3 : 4);
        else paths.Hit(result < 0 ? 2 : result == 0 ? 0 : 1);
        if (count >= 40) paths.Hit(5);
        if (reversed) paths.Hit(6);
        if (!svcfx::Same(ctx, out[0], out[1], "path find waypoint", seed)) return;
    }
    paths.Check(ctx, "path find waypoint");
}

// ---- WayPointBefore: from `start`, the index before the first time (the face's slot 10, narrowed) at or past ----
DIFF_TEST(Path_WayPointBefore, 0x9f5c20)
{
    using Fn = int32_t(__fastcall *)(void *, void *, uint32_t, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5c20), OurFace<Fn>(14)};
    PathScope scope;
    static const char *const names[] = {"none at or past", "the first", "a later one", "met exactly", "start past the count",
                                        "a NaN", "narrowing decides", "negative start", "40 or more",
                                        "MXCSR differs"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned sseRc = SseRc(rng, mode);
            const bool moved = rng() % 4 == 0;
            Rounding rounding(mode.rc, sseRc);
            const int32_t count = rng() % 8 == 0 ? int32_t(40 + rng() % 24) : int32_t(rng() % 9) - 1;
            const int32_t start = rng() % 4 ? 0 : rng() % 3 ? int32_t(rng() % 10) : -int32_t(1 + rng() % 3);
            float at = float(rng() % 5);
            uint32_t times[64];
            for (uint32_t &t : times) {
                at += float(rng() % 100) / 10.0f;
                t = rng() % 12 == 0 ? EdgeBits(rng) : Bits(at);
            }
            // The time is often one of the first few the walk meets, so a wide answer just under or over it decides.
            const uint32_t first = uint32_t((std::max)(start, 0)), left = count > int32_t(first) ? uint32_t(count) - first : 1;
            const uint32_t time = rng() % 3 ? times[(first + rng() % (std::min)(left, 3u)) % 64]
                                  : rng() % 6 == 0 ? EdgeBits(rng)
                                                   : PlainBits(rng) & 0x7fffffffu;
            double wide[64];
            for (unsigned i = 0; i < 64; ++i) wide[i] = rng() % 2 ? double(F(times[i])) : WideNear(rng, times[i]);
            // Narrowing decides when the walk's answer differs had the wide answer been compared unnarrowed.
            int32_t asFloat = count - 1, asWide = count - 1;
            for (int32_t i = start; i < count && (asFloat == count - 1 || asWide == count - 1); ++i) {
                const double w = wide[uint32_t(i) % 64];
                if (asFloat == count - 1 && float(w) >= F(time)) asFloat = i - 1;
                if (asWide == count - 1 && w >= double(F(time))) asWide = i - 1;
            }
            const bool narrows = asFloat != asWide;
            Blob out[2];
            int32_t result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 5), draw(seed);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                gCount = count;
                for (unsigned i = 0; i < 64; ++i) gWide[i] = wide[i];
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, moved), 0, 0, nullptr);
                Blob &b = out[side];
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, time, start); });
                b.push_back(uint32_t(result));
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            bool nan = IsNaN(time), met = false;
            for (int32_t i = (std::max)(start, 0); i < count; ++i) nan |= IsNaN(times[i % 64]), met |= times[i % 64] == time;
            if (start >= count) paths.Hit(4);
            else paths.Hit(result == count - 1 ? 0 : result == start - 1 ? 1 : 2);
            if (met) paths.Hit(3);
            if (nan) paths.Hit(5);
            if (narrows) paths.Hit(6);
            if (start < 0) paths.Hit(7);
            if (count >= 40) paths.Hit(8);
            if (sseRc != mode.rc) paths.Hit(9);
            if (!svcfx::Same(ctx, out[0], out[1], "path waypoint before", seed)) return;
        }
    }
    paths.Check(ctx, "path waypoint before");
}

// ---- FindPosition: from `start`, the first waypoint at exactly the position (a NaN equals nothing), or -1 ----
DIFF_TEST(Path_FindPosition, 0x9f5ba0)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const uint32_t *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5ba0), OurFace<Fn>(15)};
    PathScope scope;
    static const char *const names[] = {"found", "not found", "signed zeros equal", "a NaN", "start past the count",
                                        "two components alike", "many waypoints"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        Rounding rounding(mode.rc, mode.rc);
        for (uint32_t seed = 0; seed < 100; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned size = rng() % 8 == 0 ? 40 + rng() % 20 : 1 + rng() % 8;
            const int32_t count = int32_t(size - rng() % 2 * (rng() % size));
            const int32_t start = rng() % 3 ? 0 : int32_t(rng() % (size + 2));
            uint32_t wanted[3];
            for (uint32_t &w : wanted) w = rng() % 8 == 0 ? EdgeBits(rng) : rng() % 4 == 0 ? Sign(rng) : PlainBits(rng);
            std::mt19937 pos(seed * 5 + 3);
            DrawPositions(pos, wanted);
            // near misses: one component off, or a zero of the other sign
            for (auto &p : gPosSeq) {
                if (rng() % 6 == 0) p[0] = wanted[0], p[1] = wanted[1], p[2] = wanted[2];
                else if (rng() % 5 == 0) p[0] = wanted[0], p[1] = wanted[1], p[2] = wanted[2], p[rng() % 3] ^= rng() % 2 ? 1 : 0x80000000u;
            }
            bool zero = false, nan = IsNaN(wanted[0]) || IsNaN(wanted[1]) || IsNaN(wanted[2]), two = false;
            for (int32_t i = (std::max)(start, 0); i < count; ++i) {
                const uint32_t *const p = gPosSeq[i - (std::max)(start, 0)];
                unsigned alike = 0;
                for (unsigned j = 0; j < 3; ++j) {
                    alike += F(p[j]) == F(wanted[j]);
                    zero |= p[j] != wanted[j] && F(p[j]) == F(wanted[j]);
                }
                two |= alike == 2;
            }
            uint32_t drawn[64][3];
            std::memcpy(drawn, gPosSeq, sizeof drawn);
            Blob out[2];
            int32_t result = 0;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 6), draw(seed);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                std::memcpy(gPosSeq, drawn, sizeof drawn);
                gCount = count;
                uint32_t *const w = reinterpret_cast<uint32_t *>(gArea + 0x20);
                w[0] = wanted[0], w[1] = wanted[1], w[2] = wanted[2];
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, false), size, 0, nullptr);
                Blob &b = out[side];
                gPosAway = seed % 3 == 0; // the position read through the pointer the waypoint returns
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr, w, start); });
                gPosAway = false;
                b.push_back(uint32_t(result));
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            if (start >= count) paths.Hit(4);
            else paths.Hit(result >= 0 ? 0 : 1);
            if (zero) paths.Hit(2);
            if (nan) paths.Hit(3);
            if (two) paths.Hit(5);
            if (size >= 40) paths.Hit(6);
            if (!svcfx::Same(ctx, out[0], out[1], "path find position", seed)) return;
        }
    }
    paths.Check(ctx, "path find position");
}

// ---- PositionAt: the strategy's position projected onto the segment around the time, kind-1 waypoints skipped ----
struct AtModel {
    int32_t last, i, n;
    bool steppedBack = false, steppedForth = false, startStill = false, endStepped = false, endStill = false;
};
AtModel ModelAt(int32_t count, int32_t before, bool skip, const int32_t (&kinds)[kPathWayPoints])
{
    const auto kind = [&](int32_t i) { return kinds[gAt[uint32_t(i) % 64] % kPathWayPoints]; };
    AtModel m{int32_t(uint32_t(count) - 1), before, 0};
    if (skip) {
        while (m.i > 0 && kind(m.i) == 1) --m.i, m.steppedBack = true;
        while (kind(m.i) == 1 && m.i < m.last) ++m.i, m.steppedForth = true;
        if (kind(m.i) == 1) {
            m.startStill = true;
            return m;
        }
    }
    m.n = m.i >= m.last ? m.i : m.i + 1;
    if (skip) {
        while (m.n < m.last && kind(m.n) == 1) ++m.n, m.endStepped = true;
        m.endStill = kind(m.n) == 1;
    }
    return m;
}

DIFF_TEST(Path_PositionAt, 0x9f5e00)
{
    using Fn = float *(__fastcall *)(void *, void *, uint32_t *, uint32_t, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f5e00), OurFace<Fn>(17)};
    PathScope scope;
    static const char *const names[] = {"no skipping", "stepped back", "stepped forth", "start still kind 1",
                                        "end stepped", "end still kind 1", "zero length", "a NaN segment",
                                        "clamped to 0", "clamped to 1", "inside", "a NaN fraction", "at the last",
                                        "no waypoints", "40 or more", "MXCSR differs", "a denormal or infinity",
                                        "a signed-zero fraction"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const unsigned sseRc = SseRc(rng, mode);
            const bool moved = rng() % 4 == 0;
            Rounding rounding(mode.rc, sseRc);
            const int32_t count = rng() % 10 == 0 ? int32_t(40 + rng() % 20) : rng() % 12 == 0 ? 0 : int32_t(1 + rng() % 7);
            const int32_t before = rng() % 6 == 0 ? count - 1 : int32_t(rng() % uint32_t((std::max)(count, 1)));
            const bool skip = rng() % 2;
            const uint32_t skipWord = (rng() & 0xffffff00u) | (skip ? 1 : 0), time = DrawBits(rng);
            int32_t kinds[kPathWayPoints];
            {
                std::mt19937 fill(seed * 7 + 7);
                DrawKinds(fill, kinds);
            }
            uint8_t at[64];
            for (uint8_t &a : at) a = uint8_t(rng() % kPathWayPoints);
            // the segment: two positions, and the strategy's point near it (drawn along it, or anything). Shapes 10
            // and 11: the point at the start (a signed-zero x), the segment running down in every axis, so the
            // fraction is a signed zero and the clamp's choice of zero shows in x.
            uint32_t a[3], b[3], q[3];
            const unsigned shape = rng() % 12;
            for (unsigned j = 0; j < 3; ++j) {
                if (shape >= 10) {
                    a[j] = j == 0 ? (shape == 10 ? 0x80000000u : 0u) : PlainBits(rng);
                    b[j] = Bits(F(a[j]) - (F(a[j] & 0x7fffffffu) + 1.0f + float(rng() % 100)));
                    continue;
                }
                a[j] = shape == 9 ? EdgeBits(rng) : PlainBits(rng);
                b[j] = shape == 0 ? a[j] : shape == 1 ? a[j] ^ 0x80000000u * (F(a[j]) == 0) : shape == 8 ? EdgeBits(rng) : PlainBits(rng);
            }
            const float t = rng() % 3 == 0 ? float(int32_t(rng() % 5) - 1) / 2.0f : float(int32_t(rng() % 3000) - 1000) / 1000.0f;
            for (unsigned j = 0; j < 3; ++j)
                q[j] = shape >= 10 ? a[j] : rng() % 10 == 0 ? EdgeBits(rng) : Bits(F(a[j]) + t * (F(b[j]) - F(a[j])) + (rng() % 3 ? 0.0f : F(PlainBits(rng)) / 100.0f));
            Blob out[2];
            float *result = nullptr;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 7), draw(seed);
                int32_t k[kPathWayPoints];
                Start(fill, k);
                std::memcpy(gAt, at, sizeof at);
                for (unsigned j = 0; j < 3; ++j) gPosSeq[0][j] = a[j], gPosSeq[1][j] = b[j], gPosSeq[2][j] = q[j], gQ[j] = q[j];
                gCount = count, gBefore = before;
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, moved), 0, 0, nullptr);
                Blob &bl = out[side];
                uint32_t *const o = reinterpret_cast<uint32_t *>(gArea + 0x40);
                Ended(bl, [&] { result = fns[side](obj + 0x2c, nullptr, o, time, skipWord); });
                bl.push_back(Rec(P(result)));
                DumpArea(bl, 0x30, 0x60);
                DumpObject(bl);
                Events(bl);
                EndSide(bl);
            }
            const AtModel m = ModelAt(count, before, skip, kinds);
            if (!skip) paths.Hit(0);
            if (m.steppedBack) paths.Hit(1);
            if (m.steppedForth) paths.Hit(2);
            if (m.startStill) paths.Hit(3);
            if (m.endStepped) paths.Hit(4);
            if (m.endStill) paths.Hit(5);
            if (!m.startStill && !m.endStill) {
                if (m.n == m.i) paths.Hit(12);
                const float dy = F(b[1]) - F(a[1]), dx = F(b[0]) - F(a[0]), dz = F(b[2]) - F(a[2]);
                const float l2 = dy * dy + dx * dx + dz * dz;
                if (l2 == 0.0f) paths.Hit(6);
                else if (!(l2 > 0.0f)) paths.Hit(7);
                else {
                    const float s = ((F(q[0]) - F(a[0])) * dx + (F(q[1]) - F(a[1])) * dy + (F(q[2]) - F(a[2])) * dz) / l2;
                    paths.Hit(s != s ? 11 : s < 0.0f ? 8 : s > 1.0f ? 9 : 10);
                    if (shape >= 10 && s == 0.0f) paths.Hit(17);
                }
            }
            if (count == 0) paths.Hit(13);
            if (count >= 40) paths.Hit(14);
            if (sseRc != mode.rc) paths.Hit(15);
            if (shape == 8 || shape == 9) paths.Hit(16);
            if (!svcfx::Same(ctx, out[0], out[1], "path position at", seed)) return;
        }
    }
    paths.Check(ctx, "path position at");
}

// ---- the strategy's slots: 1 and 2 a position into `out`, 3 and 4 a value passed on; the path's face (or null) ----
void TestStrategy(difftest::Context &ctx, unsigned slot)
{
    static const uint32_t rvas[] = {0, 0x9f5dc0, 0x9f5960, 0x9f5a30, 0x9f5920};
    void *const ours[] = {nullptr, OurFace<void *>(18), OurFace<void *>(19),
                          OurFace<void *>(20), OurFace<void *>(21)};
    static const char *const whats[] = {"", "path strategy position", "path strategy direction", "path strategy value 3",
                                        "path strategy value 4"};
    using VectorFn = uint32_t *(__fastcall *)(void *, void *, uint32_t *, uint32_t);
    using WideFn = double(__fastcall *)(void *, void *, uint32_t);
    void *const fns[2] = {ctx.Original<void *>(rvas[slot]), ours[slot]};
    PathScope scope;
    static const char *const names[] = {"plain", "an edge time", "face moved", "wider than a float"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc);
        for (uint32_t seed = 0; seed < 40; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + slot);
            const bool edge = rng() % 4 == 0, moved = rng() % 4 == 0;
            const uint32_t time = edge ? EdgeBits(rng) : PlainBits(rng);
            const uint32_t bits = DrawBits(rng, 3);
            const double wide = WideNear(rng, bits);
            uint32_t words[3];
            for (uint32_t &w : words) w = DrawBits(rng);
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 9), draw(seed);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                for (unsigned s = 0; s < 2; ++s) std::memcpy(gStrategyOut[s], words, sizeof words), gStrategyWide[s] = wide;
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, moved), 0, 0, &gFakes[kStrategy]);
                Blob &b = out[side];
                if (slot <= 2) {
                    uint32_t *result = nullptr;
                    Ended(b, [&] {
                        result = reinterpret_cast<VectorFn>(fns[side])(obj + 0x2c, nullptr,
                                                                       reinterpret_cast<uint32_t *>(gArea + 0x40), time);
                    });
                    b.push_back(Rec(P(result)));
                    DumpArea(b, 0x30, 0x60);
                } else {
                    double result = 0;
                    Ended(b, [&] { result = reinterpret_cast<WideFn>(fns[side])(obj + 0x2c, nullptr, time); });
                    PushDouble(b, result);
                }
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(edge ? 1 : 0);
            if (moved) paths.Hit(2);
            if (slot <= 2 || wide != double(F(bits))) paths.Hit(3);
            if (!svcfx::Same(ctx, out[0], out[1], whats[slot], seed)) return;
        }
    }
    paths.Check(ctx, whats[slot]);
}
DIFF_TEST(Path_StrategyPosition, 0x9f5dc0) { TestStrategy(ctx, 1); }
DIFF_TEST(Path_StrategyDirection, 0x9f5960) { TestStrategy(ctx, 2); }
DIFF_TEST(Path_StrategyValue3, 0x9f5a30) { TestStrategy(ctx, 3); }
DIFF_TEST(Path_StrategyValue4, 0x9f5920) { TestStrategy(ctx, 4); }

// ---- LastTime: more than one waypoint, the last one's time (the face's slot 10, passed on), else 0 ----
DIFF_TEST(Path_LastTime, 0x9f6100)
{
    using Fn = double(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9f6100), OurFace<Fn>(22)};
    PathScope scope;
    static const char *const names[] = {"none", "one", "two or more", "negative count", "wider than a float",
                                        "face moved"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc);
        for (uint32_t seed = 0; seed < 60; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const int32_t count = rng() % 6 == 0 ? -int32_t(1 + rng() % 3) : rng() % 4 == 0 ? int32_t(rng() % 2)
                                                                                         : int32_t(2 + rng() % 60);
            const bool moved = rng() % 4 == 0;
            double wide[64];
            bool wider = false;
            for (double &w : wide) {
                const uint32_t bits = DrawBits(rng, 3);
                w = WideNear(rng, bits);
            }
            if (count > 1) wider = wide[(count - 1) % 64] != double(float(wide[(count - 1) % 64]));
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 10), draw(seed);
                int32_t kinds[kPathWayPoints];
                Start(fill, kinds);
                gCount = count;
                std::memcpy(gWide, wide, sizeof wide);
                uint8_t *const obj = PlaceObject(fill, kPathBytes);
                LayPath(obj, fill, PathVbt(draw, moved), 0, 0, nullptr);
                Blob &b = out[side];
                double result = 0;
                Ended(b, [&] { result = fns[side](obj + 0x2c, nullptr); });
                PushDouble(b, result);
                DumpObject(b);
                Events(b);
                EndSide(b);
            }
            paths.Hit(count < 0 ? 3 : count == 0 ? 0 : count == 1 ? 1 : 2);
            if (wider) paths.Hit(4);
            if (moved) paths.Hit(5);
            if (!svcfx::Same(ctx, out[0], out[1], "path last time", seed)) return;
        }
    }
    paths.Check(ctx, "path last time");
}

} // namespace
