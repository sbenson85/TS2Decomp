// Differential tests for the roof module's wall locators (src/world/WallLocators.h, lane 261215h).
//
// The world db, its partitions and its roofs are fakes that log every call with its arguments and answer from a hash of
// them, so both sides get the same answers as long as they ask the same questions in the same order. The wall sets are
// built by our runtime library; the original's nodes come from the same heap (the game's new and delete stood in).
//
// Narrowed to what the game has: the levels are small whole numbers (the original carries a vertex's level from int to
// float and back, which only |level| > 2^24 would show) and the coordinates are numbers.
#include "code_patch.h"
#include "difftest.h"
#include "hook/hooks.h"
#include "rz/StaticGetters.h"
#include "vt_pairs.h"
#include "world/WallLocators.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <limits>
#include <new>
#include <random>
#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cAppendWallLocator_vftable=??_7cAppendWallLocator@nTSRoofModule@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAppendValidWallLocator_vftable="                                         \
                        "??_7cAppendValidWallLocator@nTSRoofModule@@6B@")
extern "C" const uint8_t ts2_cAppendWallLocator_vftable, ts2_cAppendValidWallLocator_vftable;

namespace {

using namespace nTSRoofModule;

const vtpair::Entry kPairs[] = {
    {"cAppendWallLocator", 0xdfe818u, [] { return static_cast<const void *>(&ts2_cAppendWallLocator_vftable); }},
    {"cAppendValidWallLocator", 0xdfe824u,
     [] { return static_cast<const void *>(&ts2_cAppendValidWallLocator_vftable); }},
};
REGISTER_VT_PAIRS(kPairs);

uint32_t Bits(float value)
{
    uint32_t bits;
    std::memcpy(&bits, &value, sizeof bits);
    return bits;
}
float FromBits(uint32_t bits)
{
    float value;
    std::memcpy(&value, &bits, sizeof value);
    return value;
}

// ---- the world ----

std::vector<uint32_t> gLog;
uint32_t gSalt = 0;      // the case's, for the fakes' answers
float gHeights[6];       // what the roofs answer, the case's: a roof and a ceiling are often close, sometimes just not
uint32_t gWallPercent;   // how many segments hold a wall

uint32_t Answer(uint32_t slot, std::initializer_list<uint32_t> words)
{
    uint32_t hash = gSalt ^ slot * 0x9e3779b1u;
    gLog.push_back(slot);
    for (uint32_t word : words) {
        gLog.push_back(word);
        hash = (hash ^ word) * 0x01000193u;
        hash ^= hash >> 15;
    }
    return hash;
}

struct FakeObject {
    void *const *vtable;
};
extern FakeObject gWorldDB, gPartitions, gRoofs;

void *__fastcall GetRoofs(void *, void *)
{
    Answer(36, {});
    return &gRoofs;
}
void *__fastcall GetPartitions(void *, void *)
{
    Answer(39, {});
    return &gPartitions;
}
uint32_t SegmentAnswer(uint32_t slot, const WallSegment &s)
{
    return Answer(slot, {Bits(s.from.x), Bits(s.from.y), static_cast<uint32_t>(s.from.level), Bits(s.to.x),
                         Bits(s.to.y), static_cast<uint32_t>(s.to.level)});
}
// A bool in al with junk above, as the game's returns may have.
uint32_t __fastcall HasWallSegment(void *, void *, const WallSegment *segment)
{
    const uint32_t hash = SegmentAnswer(44, *segment);
    return (hash & 0xffffff00u) | (hash % 100 < gWallPercent);
}
uint32_t __fastcall GetWallId(void *, void *, const WallSegment *segment)
{
    const uint32_t hash = SegmentAnswer(50, *segment);
    return hash % 16 == 0 ? hash : hash % 5;
}
float __fastcall CeilingHeightAt(void *, void *, const WorldPoint *point, bool gableEndsOnly)
{
    const auto level = static_cast<uint32_t>(point->level);
    return gHeights[Answer(22, {Bits(point->x), Bits(point->y), level, gableEndsOnly}) % 6];
}
float __fastcall RoofHeightAt(void *, void *, int32_t id, float x, float y, int32_t level, bool interpolate)
{
    return gHeights[Answer(30, {static_cast<uint32_t>(id), Bits(x), Bits(y), static_cast<uint32_t>(level),
                                interpolate}) % 6];
}

// A vtable with the few slots the locators call; any other is null.
struct Slots {
    void *slot[64] = {};
    Slots(std::initializer_list<std::pair<int, void *>> entries)
    {
        for (const auto &[index, code] : entries) slot[index] = code;
    }
};
const Slots kWorldSlots{{36, &GetRoofs}, {39, &GetPartitions}};
const Slots kPartitionSlots{{44, &HasWallSegment}, {50, &GetWallId}};
const Slots kRoofSlots{{22, &CeilingHeightAt}, {30, &RoofHeightAt}};
FakeObject gWorldDB{kWorldSlots.slot}, gPartitions{kPartitionSlots.slot}, gRoofs{kRoofSlots.slot};

void *__cdecl StandWorld()
{
    gLog.push_back(0x20e0b2u);
    return &gWorldDB;
}
void *__cdecl GameNew(size_t bytes) { return ::operator new(bytes); }
void __cdecl GameDelete(void *memory, size_t) { ::operator delete(memory); }
void __cdecl GameFree(void *memory) { ::operator delete(memory); }

struct Stands {
    shape::StandIn world{0x20e0b2u, &GetWorldDB, &StandWorld};
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameFree{0x82540fu, shape::CodeOf(&GameFree)};
};

// ---- the draws ----

bool Coin(std::mt19937 &rng, unsigned oneIn = 2) { return rng() % oneIn == 0; }

float DrawCoordinate(std::mt19937 &rng)
{
    const float whole = static_cast<float>(static_cast<int>(rng() % 12) - 2);
    return Coin(rng, 6) ? whole + static_cast<float>(rng() % 16) / 16.0f : whole;
}

// Heights within a few representable steps of one another, on both sides of the test's limit of 32; sometimes of either
// sign about zero, sometimes far off or no number at all.
void DrawHeights(std::mt19937 &rng)
{
    const bool aboutZero = Coin(rng, 6);
    const uint32_t middle = aboutZero ? 0u : Bits(static_cast<float>(rng() % 900) / 7.0f + 0.5f);
    for (float &height : gHeights) {
        const int32_t near16 = static_cast<int32_t>(rng() % 7) * 16 - 48 + static_cast<int32_t>(rng() % 3) - 1;
        const int32_t steps = Coin(rng) ? near16 : static_cast<int32_t>(rng() % 70) - 35;
        if (aboutZero)
            height = FromBits(static_cast<uint32_t>(std::abs(steps)) | (steps < 0 ? 0x80000000u : 0u));
        else
            height = FromBits(middle + static_cast<uint32_t>(steps));
        if (Coin(rng, 3)) height = Coin(rng, 4) ? std::numeric_limits<float>::quiet_NaN() : height * 1.5f + 1.0f;
    }
}

std::vector<tArea> DrawAreas(std::mt19937 &rng)
{
    std::vector<tArea> areas(rng() % 5);
    for (tArea &area : areas) {
        area = {DrawCoordinate(rng), DrawCoordinate(rng), DrawCoordinate(rng), DrawCoordinate(rng)};
        if (Coin(rng)) { // a good part of the lot
            area.right = area.left + 6.0f;
            area.bottom = area.top + 6.0f;
        } else if (!Coin(rng, 5)) {
            if (area.left > area.right) std::swap(area.left, area.right);
            if (area.top > area.bottom) std::swap(area.top, area.bottom);
        }
    }
    return areas;
}

int32_t DrawLevel(std::mt19937 &rng) { return static_cast<int32_t>(rng() % 9) - 3; }
int32_t DrawDirection(std::mt19937 &rng)
{
    static const int32_t kTold[] = {0, 6, 7}; // the directions the walks tell apart
    return Coin(rng, 4) ? static_cast<int32_t>(rng() % 10) - 1 : kTold[rng() % 3];
}

void DrawCase(std::mt19937 &rng)
{
    gSalt = rng();
    gWallPercent = rng() % 3 * 50;
    DrawHeights(rng);
}

// The walls as words, in the set's order.
std::vector<uint32_t> Words(const RoofWallSet &walls)
{
    std::vector<uint32_t> words;
    for (const WallSegment &s : walls)
        words.insert(words.end(), {Bits(s.from.x), Bits(s.from.y), static_cast<uint32_t>(s.from.level), Bits(s.to.x),
                                   Bits(s.to.y), static_cast<uint32_t>(s.to.level)});
    return words;
}

// ---- the slots ----

// Slot kSlot of a locator made by the side's own constructor, called through the vtable it stored; ours every other time
// through what the hook table installs, as the game enters it.
template <int kSlot, bool kValid> void RunSlot(difftest::Context &ctx, uint32_t seed)
{
    std::mt19937 rng(seed);
    const Stands stands;
    using Walk = void(__fastcall *)(void *, void *, int32_t, int32_t, int32_t, const LayerVertex *);
    using Make = void *(__fastcall *)(void *, void *, RoofWallSet *);
    using MakeValid = void *(__fastcall *)(void *, void *, const std::vector<tArea> *, RoofWallSet *);
    const auto make = ctx.Original<Make>(0x7a20ff);
    const auto makeValid = ctx.Original<MakeValid>(0x7a20e0);
    const Walk adapters[2][2] = {{reinterpret_cast<Walk>(&WallLocatorAdapters::AppendStraightWalls),
                                  reinterpret_cast<Walk>(&WallLocatorAdapters::AppendDiagonalWalls)},
                                 {reinterpret_cast<Walk>(&WallLocatorAdapters::ValidAppendStraightWalls),
                                  reinterpret_cast<Walk>(&WallLocatorAdapters::ValidAppendDiagonalWalls)}};
    size_t appended = 0, left = 0;
    for (int i = 0; i < 6000; ++i) {
        DrawCase(rng);
        const std::vector<tArea> areas = DrawAreas(rng);
        const LayerVertex start{DrawCoordinate(rng), DrawCoordinate(rng), DrawLevel(rng)};
        const int32_t roofId = static_cast<int32_t>(rng()), direction = DrawDirection(rng);
        const int32_t count = static_cast<int32_t>(rng() % 12) - 2;
        RoofWallSet walls[2];
        // Some of the walls along the way are in the set already, with others.
        for (uint32_t n = rng() % 6; n > 0; --n) {
            const float along = static_cast<float>(rng() % 8);
            const float stepX = static_cast<float>(static_cast<int>(rng() % 3) - 1);
            const float stepY = static_cast<float>(rng() % 2);
            const LayerVertex from{start.x + along * stepX, start.y + along * stepY, start.level};
            const WallSegment segment{from, {from.x + stepX, from.y + stepY, start.level}};
            for (RoofWallSet &set : walls) set.insert(segment);
        }
        const size_t before = walls[0].size();
        std::vector<uint32_t> log[2];
        for (int s = 0; s < 2; ++s) {
            alignas(cAppendValidWallLocator) uint8_t memory[sizeof(cAppendValidWallLocator)];
            gLog.clear();
            if constexpr (kValid) {
                if (s == 0)
                    makeValid(memory, nullptr, &areas, &walls[s]);
                else
                    ::new (memory) cAppendValidWallLocator(&areas, &walls[s]);
            } else {
                if (s == 0)
                    make(memory, nullptr, &walls[s]);
                else
                    ::new (memory) cAppendWallLocator(&walls[s]);
            }
            const Walk *vtable;
            std::memcpy(&vtable, memory, sizeof vtable);
            const Walk body = s == 1 && i % 2 != 0 ? adapters[kValid][kSlot] : vtable[kSlot];
            body(memory, nullptr, roofId, direction, count, &start);
            log[s] = gLog;
        }
        ++ctx.cases;
        (walls[0].size() > before ? appended : left) += 1;
        if (log[0] != log[1] || Words(walls[0]) != Words(walls[1]))
            return ctx.Fail("case %d: direction %d, count %d: %zu / %zu walls, logs of %zu / %zu", i, direction, count,
                            walls[0].size(), walls[1].size(), log[0].size(), log[1].size());
    }
    if (appended < 500 || left < 500) ctx.Fail("weak draws: %zu cases append, %zu do not", appended, left);
}

} // namespace

DIFF_TEST(WallLocators_AppendStraightWalls, 0x7a36bd) { RunSlot<0, false>(ctx, 0x7a36bd); }
DIFF_TEST(WallLocators_AppendDiagonalWalls, 0x7a3a40) { RunSlot<1, false>(ctx, 0x7a3a40); }
DIFF_TEST(WallLocators_ValidAppendStraightWalls, 0x7a34f9) { RunSlot<0, true>(ctx, 0x7a34f9); }
DIFF_TEST(WallLocators_ValidAppendDiagonalWalls, 0x7a388d) { RunSlot<1, true>(ctx, 0x7a388d); }

// ---- construction ----

namespace {

// `make(side, memory)`: the vtable word checked against the side's own, then every byte and the calls.
template <class Make>
void CompareMade(difftest::Context &ctx, std::mt19937 &rng, int i, const void *const (&tables)[2], Make make)
{
    uint8_t memory[2][0x20];
    for (uint8_t &byte : memory[0]) byte = static_cast<uint8_t>(rng());
    std::memcpy(memory[1], memory[0], sizeof memory[0]);
    std::vector<uint32_t> log[2];
    for (int s = 0; s < 2; ++s) {
        gLog.clear();
        const void *made = make(s, memory[s]);
        log[s] = gLog;
        const void *word;
        std::memcpy(&word, memory[s], sizeof word);
        if (made != memory[s] || word != tables[s])
            ctx.Fail("case %d, side %d: returns %p for %p, vtable %p", i, s, made, static_cast<void *>(memory[s]),
                     word);
    }
    ++ctx.cases;
    if (log[0] != log[1] || std::memcmp(memory[0] + 4, memory[1] + 4, sizeof memory[0] - 4) != 0)
        ctx.Fail("case %d: the objects or the calls differ", i);
}

} // namespace

DIFF_TEST(WallLocators_Construct, 0x7a20ff)
{
    std::mt19937 rng(0x7a20ff);
    const Stands stands;
    const auto original = ctx.Original<decltype(&WallLocatorAdapters::Construct)>(0x7a20ff);
    const void *const tables[2] = {ctx.Original<const void *>(0xdfe818), &ts2_cAppendWallLocator_vftable};
    RoofWallSet walls;
    for (int i = 0; i < 200; ++i)
        CompareMade(ctx, rng, i, tables, [&](int s, void *memory) -> const void * {
            return (s == 0 ? original : &WallLocatorAdapters::Construct)(memory, nullptr, &walls);
        });
}

DIFF_TEST(WallLocators_ConstructValid, 0x7a20e0)
{
    std::mt19937 rng(0x7a20e0);
    const Stands stands;
    const auto original = ctx.Original<decltype(&WallLocatorAdapters::ConstructValid)>(0x7a20e0);
    const void *const tables[2] = {ctx.Original<const void *>(0xdfe824), &ts2_cAppendValidWallLocator_vftable};
    RoofWallSet walls;
    const std::vector<tArea> areas;
    for (int i = 0; i < 200; ++i)
        CompareMade(ctx, rng, i, tables, [&](int s, void *memory) -> const void * {
            return (s == 0 ? original : &WallLocatorAdapters::ConstructValid)(memory, nullptr, &areas, &walls);
        });
}

DIFF_TEST(WallLocators_CopyValid, 0x7a20b3)
{
    std::mt19937 rng(0x7a20b3);
    const auto original = ctx.Original<decltype(&WallLocatorAdapters::CopyValid)>(0x7a20b3);
    const void *const tables[2] = {ctx.Original<const void *>(0xdfe824), &ts2_cAppendValidWallLocator_vftable};
    for (int i = 0; i < 1000; ++i) {
        alignas(4) uint8_t other[sizeof(cAppendValidWallLocator)];
        for (uint8_t &byte : other) byte = static_cast<uint8_t>(rng());
        CompareMade(ctx, rng, i, tables, [&](int s, void *memory) -> const void * {
            return (s == 0 ? original : &WallLocatorAdapters::CopyValid)(
                memory, nullptr, *reinterpret_cast<const cAppendValidWallLocator *>(other));
        });
    }
}

// ---- the search for a reached area ----

DIFF_TEST(WallLocators_ConstructReachesWall, 0x7a2ab5)
{
    std::mt19937 rng(0x7a2ab5);
    const auto original = ctx.Original<decltype(&WallLocatorAdapters::ConstructReaches)>(0x7a2ab5);
    uint8_t places[256]; // the constructor only stores the address
    for (int i = 0; i < 2000; ++i) {
        uint8_t made[2][sizeof(tRoofReachesWall)] = {};
        const WorldPoint start{DrawCoordinate(rng), DrawCoordinate(rng), static_cast<int32_t>(rng())};
        const float endX = DrawCoordinate(rng), endY = DrawCoordinate(rng);
        const int32_t roofId = static_cast<int32_t>(rng()), level = static_cast<int32_t>(rng());
        auto *const roofs = reinterpret_cast<nTSWorld::cIWorldRoof *>(&places[rng() % sizeof places]);
        for (int s = 0; s < 2; ++s) {
            const auto make = s == 0 ? original : &WallLocatorAdapters::ConstructReaches;
            if (static_cast<void *>(make(made[s], nullptr, roofId, roofs, start, endX, endY, level)) != made[s])
                ctx.Fail("case %d, side %d: does not return the object", i, s);
        }
        ++ctx.cases;
        if (std::memcmp(made[0], made[1], sizeof made[0]) != 0) return ctx.Fail("case %d: the objects differ", i);
    }
}

DIFF_TEST(WallLocators_FindReachedArea, 0x7a0baa)
{
    std::mt19937 rng(0x7a0baa);
    const auto original = ctx.Original<decltype(&FindReachedArea)>(0x7a0baa);
    size_t found = 0, missed = 0;
    for (int i = 0; i < 30000; ++i) {
        DrawCase(rng);
        const std::vector<tArea> areas = DrawAreas(rng);
        const WorldPoint start{DrawCoordinate(rng), DrawCoordinate(rng), DrawLevel(rng)};
        const tRoofReachesWall reaches(static_cast<int32_t>(rng()), reinterpret_cast<nTSWorld::cIWorldRoof *>(&gRoofs),
                                       start, DrawCoordinate(rng), DrawCoordinate(rng), DrawLevel(rng));
        ptrdiff_t at[2];
        std::vector<uint32_t> log[2];
        for (int s = 0; s < 2; ++s) {
            gLog.clear();
            at[s] = (s == 0 ? original : &FindReachedArea)(areas.begin(), areas.end(), reaches) - areas.begin();
            log[s] = gLog;
        }
        ++ctx.cases;
        (static_cast<size_t>(at[0]) < areas.size() ? found : missed) += 1;
        if (at[0] != at[1] || log[0] != log[1])
            return ctx.Fail("case %d: area %td / %td of %zu, logs of %zu / %zu", i, at[0], at[1], areas.size(),
                            log[0].size(), log[1].size());
    }
    if (found < 1000 || missed < 1000) ctx.Fail("weak draws: %zu found, %zu missed", found, missed);
}

DIFF_TEST(WallLocators_AreaContains, 0x19d2b0)
{
    std::mt19937 rng(0x19d2b0);
    using Fn = bool(__fastcall *)(const tArea *, void *, const float (&)[2]);
    const auto original = ctx.Original<Fn>(0x19d2b0);
    const float special[] = {std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity(),
                             -std::numeric_limits<float>::infinity(), 0.0f, -0.0f};
    const auto draw = [&] { return Coin(rng, 8) ? special[rng() % std::size(special)] : DrawCoordinate(rng); };
    for (int i = 0; i < 40000; ++i) {
        const tArea area{draw() - 2.0f, draw() - 2.0f, draw() + 2.0f, draw() + 2.0f};
        const float point[2] = {draw(), draw()};
        ++ctx.cases;
        const bool a = original(&area, nullptr, point), b = area.Contains(point);
        if (a != b)
            return ctx.Fail("(%g, %g) in (%g, %g, %g, %g): %d / %d", point[0], point[1], area.left, area.top,
                            area.right, area.bottom, a, b);
    }
}
