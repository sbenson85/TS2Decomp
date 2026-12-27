// Differential tests of nTSSG::cObject's snow check and its helpers (lane 261126b; src/sg/cObjectBones.h): each body called
// at its RVA and against ours, on an object both sides build alike.
//
// The object is 0x180 bytes of seeded words with the members the bodies read planted: the owner (+0x88,
// ifaces::cTSObject) and the wall segments (+0xbc / +0xc0, a vector of 24-byte rects). Fakes: the owner and the object its
// slot 71 answers (cTSObject), their attribute tables (AttributeTable), the owner's object info and its linked info
// (TokenObjectInfo), the globals (cITSGlobals: slot 33 the weather), the weather (cITSWeatherInfo), the world DB (cell
// 0x10cc45c; slot 100 the outside support), the outside support (cWorldOutsideSupport's face) and the wall partitions
// (cPartitionManager). Stand-ins (both sides, tests/code_patch.h): TSGlobals 0x20ddfb (the globals) and
// GetWallPartitions 0x20de97 (the partitions). The rect helpers (RotateRect, OffsetRect, the quadrant builders) are the
// image's code on the original side and ours on the other. Each case notes the result's low byte (every caller reads al),
// the fakes' counts and every word of the object after the call.
//
// Arities (the image's callers and producers): owner 13 GetAttribute (1), 42 GetDefinitionKey (1: the position written
// to its out; the answer is used, not the out), 43 GetFacingNotch, 61 GetObjectInfo, 64 GetAttributeTable, 71
// (0x52f840), 98 ObjectKind, 155 (0x533cb0), all others 0 arguments; AttributeTable 3 GetFlags (1); TokenObjectInfo 27
// GetLinkedInfo, 28 GetDataId (0); cITSGlobals 33 GetWeatherInfo (0); cITSWeatherInfo 1 AddRef, 2 Release, 29
// (shared_vf_230120), 31 (shared_vf_22fca0), all 0; cIWorldDB 100 GetOutsideSupport (0); outside support 10 (0x81dd20,
// 1), 11 (0x81dcf0, 2); partitions 44 (0x819fb0, 1), 80 GetLevelAt (3).
//
// Narrowings (demands beyond what the original handles or determines):
//   IsSnowExempt: an owner's GetObjectInfo and its GetLinkedInfo answer an object, and an object's GetAttributeTable
//   answers a table (all are called unchecked). IsOutdoorsInSnow has an owner (+0x88 is checked only by IsSnowExempt;
//   the kind and position queries call it unchecked); AnySegmentOutside too. The segments are a valid vector (begin <=
//   end, a whole number of 24-byte rects). The quadrant records' pad bytes (13-15) are not compared: the original
//   leaves them uninitialised; x, y, level and the quadrant byte are.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "sg/cObjectBones.h"

#include <array>
#include <bit>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using B = nTSSG::cObjectBonesBodies;

struct At {
    unsigned slot;
    Slot s;
};
template <size_t N, size_t K> constexpr std::array<Slot, N> Plain(const At (&at)[K])
{
    std::array<Slot, N> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    for (const At &a : at) t[a.slot] = a.s;
    return t;
}
constexpr const char *kDeclared = drawfx::kTestTable;
constexpr Slot kAddRef{0, Ret::Int, true, "AddRef", ""};
constexpr Slot kRelease{0, Ret::Int, true, "Release", ""};

// ifaces::cTSObject (the owner, the other object).
constexpr At kOwnerAt[] = {
    {13, {1, Ret::Int, true, "GetAttribute", "u"}},
    {42, {1, Ret::Int, true, "GetDefinitionKey", "a"}},
    {43, {0, Ret::Int, true, "GetFacingNotch", ""}},
    {61, {0, Ret::Int, true, "GetObjectInfo", ""}},
    {64, {0, Ret::Int, true, "GetAttributeTable", ""}},
    {71, {0, Ret::Int, true, "OtherObject", ""}},
    {98, {0, Ret::Int, true, "ObjectKind", ""}},
    {155, {0, Ret::Int, true, "IsFlag16aBit3", ""}},
};
constexpr auto kOwnerSlots = Plain<190>(kOwnerAt);
constexpr drawfx::Iface kOwner{"cTSObject", 190, kOwnerSlots.data(), false, kDeclared};
// AttributeTable: 3 GetFlags.
constexpr At kTableAt[] = {{3, {1, Ret::Int, true, "GetFlags", "u"}}};
constexpr auto kTableSlots = Plain<8>(kTableAt);
constexpr drawfx::Iface kTable{"AttributeTable", 8, kTableSlots.data(), false, kDeclared};
// TokenObjectInfo: 27 GetLinkedInfo, 28 GetDataId.
constexpr At kInfoAt[] = {{27, {0, Ret::Int, true, "GetLinkedInfo", ""}}, {28, {0, Ret::Int, true, "GetDataId", ""}}};
constexpr auto kInfoSlots = Plain<30>(kInfoAt);
constexpr drawfx::Iface kInfo{"TokenObjectInfo", 30, kInfoSlots.data(), false, kDeclared};
// cITSGlobals: 33 GetWeatherInfo (the weather).
constexpr At kGlobalsAt[] = {{33, {0, Ret::Int, true, "GetWeatherInfo", ""}}};
constexpr auto kGlobalsSlots = Plain<40>(kGlobalsAt);
constexpr drawfx::Iface kGlobals{"cITSGlobals", 40, kGlobalsSlots.data(), false, kDeclared};
// cITSWeatherInfo: 1 AddRef, 2 Release, 29 the snow's amount, 31 the snowing word.
constexpr At kWeatherAt[] = {{1, kAddRef},
                             {2, kRelease},
                             {29, {0, Ret::Int, true, "SnowAmount", ""}},
                             {31, {0, Ret::Int, true, "Snowing", ""}}};
constexpr auto kWeatherSlots = Plain<34>(kWeatherAt);
constexpr drawfx::Iface kWeather{"cITSWeatherInfo", 34, kWeatherSlots.data(), false, kDeclared};
// nTSWorld::cIWorldDB: 100 GetOutsideSupport.
constexpr At kDbAt[] = {{100, {0, Ret::Int, true, "GetOutsideSupport", ""}}};
constexpr auto kDbSlots = Plain<101>(kDbAt);
constexpr drawfx::Iface kDb{"cIWorldDB", 101, kDbSlots.data(), false, kDeclared};
// The outside support: 10 the quadrant record outdoors (the record's bytes noted by the handler), 11 the position's
// (position, the wall-side byte's address).
constexpr At kSupportAt[] = {{10, {1, Ret::Int, true, "QuadrantOutside", "a"}},
                             {11, {2, Ret::Int, true, "PositionOutside", "F3a"}}};
constexpr auto kSupportSlots = Plain<14>(kSupportAt);
constexpr drawfx::Iface kSupport{"cWorldOutsideSupport", 14, kSupportSlots.data(), false, kDeclared};
// The wall partitions: 44 the segment known (its rect), 80 GetLevelAt (position, two words).
constexpr At kPartitionsAt[] = {{44, {1, Ret::Int, true, "KnowsSegment", "F6"}},
                                {80, {3, Ret::Int, true, "GetLevelAt", "F3uu"}}};
constexpr auto kPartitionsSlots = Plain<88>(kPartitionsAt);
constexpr drawfx::Iface kPartitions{"cPartitionManager", 88, kPartitionsSlots.data(), false, kDeclared};

// ---- the world ----
constexpr uint32_t kObjectSize = 0x180;
constexpr uint32_t kOwnerAt88 = 0x88, kSegmentsBegin = 0xbc, kSegmentsEnd = 0xc0;
constexpr uint32_t kWorldDbCell = 0x10cc45c;
constexpr unsigned kMaxSegments = 4;

struct alignas(16) Object {
    uint8_t bytes[kObjectSize];
};

struct World {
    Object object;
    float segments[kMaxSegments][6];
    float altPosition[3];
    Fake owner, other, ownerTable, otherTable, info, linked, globals, weather, db, support, partitions;
    uint32_t kinds[3];
    unsigned kindCalls, quadrantCalls, segmentCalls, levelCalls;
    uint32_t quadrantAnswers[2], segmentAnswers[kMaxSegments], levelAnswers[2];
};
World gw;

template <class T> T &At32(Object &o, uint32_t offset) { return *reinterpret_cast<T *>(o.bytes + offset); }
uint32_t Word(std::mt19937 &rng) { return uint32_t(rng()); }
// A byte answer with other bits set above it (the callers read al).
uint32_t ByteWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffffff00u) | (low & 0xff); }
uint32_t AnyBool(std::mt19937 &rng) { return rng() % 3 == 0 ? 0u : rng() % 2 ? 1u : uint32_t(rng() % 255 + 1); }
// A 16-bit answer with other bits set above it (GetLevelAt's callers read ax).
uint32_t ShortWord(std::mt19937 &rng, uint32_t low) { return (Word(rng) & 0xffff0000u) | (low & 0xffff); }
float Finite(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return float(int(rng() % 2001) - 1000) * 0.125f;
    case 3: return float(int(rng() % 129) - 64) - 0.0000001f * float(rng() % 2);
    default: return (float(rng() % 2000001) - 1000000.0f) / 999.983f;
    }
}

// ---- fake handlers ----
// The owner's kind (asked up to three times by IsOutdoorsInSnow): the planted kinds in turn.
uint32_t KindInTurn(Fake &, const uint32_t *)
{
    const unsigned at = gw.kindCalls < 3 ? gw.kindCalls : 2;
    ++gw.kindCalls;
    return gw.kinds[at];
}
// Slot 42 (out), as cTSObject answers it: the position (value[0..2]) written to the out; the out answered, or, while
// value[3] is set, another buffer holding another position (the bodies must use the answer).
uint32_t Position(Fake &self, const uint32_t *args)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[0])), self.value, 12);
    return self.value[3] ? drawfx::P(gw.altPosition) : args[0];
}
// The support's slot 10: the quadrant record's x, y, level and quadrant byte noted (not its pad bytes); the answers in
// turn.
uint32_t QuadrantOutside(Fake &, const uint32_t *args)
{
    const auto *q = reinterpret_cast<const uint8_t *>(uintptr_t(args[0]));
    uint32_t words[3];
    std::memcpy(words, q, 12);
    drawfx::Note("quadrant", {words[0], words[1], words[2], q[12]});
    const unsigned at = gw.quadrantCalls < 2 ? gw.quadrantCalls : 1;
    ++gw.quadrantCalls;
    return gw.quadrantAnswers[at];
}
// The support's slot 11: value[0] the wall-side write (0 none, 1 a 1, 2 a 0, 3 another nonzero byte), value[1] the
// answer.
uint32_t PositionOutside(Fake &self, const uint32_t *args)
{
    auto *const wallSide = reinterpret_cast<uint8_t *>(uintptr_t(args[1]));
    drawfx::Note("wall side before", *wallSide);
    switch (self.value[0]) {
    case 1: *wallSide = 1; break;
    case 2: *wallSide = 0; break;
    case 3: *wallSide = uint8_t(self.value[2]); break;
    default: break;
    }
    return self.value[1];
}
uint32_t KnowsSegment(Fake &, const uint32_t *)
{
    const unsigned at = gw.segmentCalls < kMaxSegments ? gw.segmentCalls : kMaxSegments - 1;
    ++gw.segmentCalls;
    return gw.segmentAnswers[at];
}
uint32_t LevelAt(Fake &, const uint32_t *)
{
    const unsigned at = gw.levelCalls < 2 ? gw.levelCalls : 1;
    ++gw.levelCalls;
    return gw.levelAnswers[at];
}

// ---- stand-ins (both sides) ----
void *__cdecl StandSingleton()
{
    drawfx::Note("globals", 0);
    return &gw.globals;
}
void *__cdecl StandPartitions()
{
    drawfx::Note("partitions", 0);
    return &gw.partitions;
}

void Build(uint32_t, drawfx::Cells &cells)
{
    World &w = gw;
    std::memset(&w.object, 0, sizeof(w.object));
    w.owner.Reset<kOwner>(100);
    w.other.Reset<kOwner>(101);
    w.ownerTable.Reset<kTable>(102);
    w.otherTable.Reset<kTable>(103);
    w.info.Reset<kInfo>(104);
    w.linked.Reset<kInfo>(105);
    w.globals.Reset<kGlobals>(106);
    w.weather.Reset<kWeather>(107);
    w.db.Reset<kDb>(108);
    w.support.Reset<kSupport>(109);
    w.partitions.Reset<kPartitions>(110);
    cells.Set(kWorldDbCell, drawfx::P(&w.db));
}

constexpr uint32_t kKinds[] = {8, 9, 0xc, 0xc, 0x13, 0, 7, 10, 0x108, 0x10c};
constexpr uint32_t kFacings[] = {0, 1, 2, 6, 7, 8, 0xffffffffu, 0x80000000u};
constexpr uint32_t kExemptAttributes[] = {2, 3, 0x52, 0x53, 0x67, 0x68, 0x76};
constexpr uint32_t kOtherAttributes[] = {0, 1, 4, 0x51, 0x54, 0x66, 0x69, 0x75, 0x77, 0x10052, 0xffff0002u, 0x8002};
constexpr uint32_t kFlags[] = {0x93, 0x93, 0x193, 0xffffff93u, 0x92, 0};
constexpr uint32_t kDataIds[] = {0xc92cdb1, 0xc92cdb1, 0xc92cdb0, 0x1c92cdb1, 0};

uint32_t Pick(std::mt19937 &rng, const uint32_t *list, size_t n) { return list[rng() % n]; }

void Fill(std::mt19937 &rng)
{
    World &w = gw;
    Object &o = w.object;
    for (uint32_t at = 0; at < kObjectSize; at += 4) At32<uint32_t>(o, at) = Word(rng);
    At32<void *>(o, kOwnerAt88) = rng() % 8 ? static_cast<void *>(&w.owner) : nullptr;
    // The segments: 0..4 rects (a valid vector: see the narrowings).
    for (auto &s : w.segments)
        for (float &f : s) f = Finite(rng);
    const unsigned count = rng() % (kMaxSegments + 1);
    At32<void *>(o, kSegmentsBegin) = w.segments;
    At32<void *>(o, kSegmentsEnd) = w.segments[0] + 6 * count;
    for (float &f : w.altPosition) f = Finite(rng);

    // The owner: exemption answers, kinds, facing, position.
    w.owner.Returns(155, ByteWord(rng, rng() % 3 ? 0u : AnyBool(rng)));
    w.owner.Returns(71, rng() % 3 ? drawfx::P(&w.other) : 0u);
    w.owner.Returns(13, rng() % 3 ? Pick(rng, kOtherAttributes, std::size(kOtherAttributes)) | (Word(rng) & 0xffff0000u)
                                  : Pick(rng, kExemptAttributes, std::size(kExemptAttributes)) |
                                        (rng() % 2 ? Word(rng) & 0xffff0000u : 0u));
    w.owner.Returns(61, drawfx::P(&w.info));
    w.owner.Returns(64, drawfx::P(&w.ownerTable));
    w.other.Returns(64, drawfx::P(&w.otherTable));
    w.ownerTable.Returns(3, Pick(rng, kFlags, std::size(kFlags)));
    w.otherTable.Returns(3, rng() % 2 ? Pick(rng, kFlags, std::size(kFlags)) : Word(rng));
    w.info.Returns(27, drawfx::P(&w.linked));
    w.linked.Returns(28, rng() % 3 ? Word(rng) : Pick(rng, kDataIds, std::size(kDataIds)));
    w.kindCalls = 0;
    for (uint32_t &k : w.kinds) k = Pick(rng, kKinds, std::size(kKinds));
    if (rng() % 2) w.kinds[1] = w.kinds[2] = w.kinds[0];
    w.owner.On(98, KindInTurn);
    w.owner.Returns(43, rng() % 4 ? kFacings[rng() % std::size(kFacings)] : Word(rng));
    w.owner.On(42, Position);
    for (unsigned i = 0; i < 3; ++i) w.owner.value[i] = std::bit_cast<uint32_t>(Finite(rng));
    w.owner.value[3] = rng() % 3 == 0;

    // The weather: present on most seeds, snowing on some.
    w.globals.Returns(33, rng() % 6 ? drawfx::P(&w.weather) : 0u);
    static const uint32_t kSnowing[] = {1, 1, 1, 0, 2, 0x101, 0xffffffffu};
    w.weather.Returns(31, kSnowing[rng() % std::size(kSnowing)]);
    w.weather.Returns(29, rng() % 4 ? (rng() % 2 ? 1u : Word(rng)) : 0u);
    w.db.Returns(100, drawfx::P(&w.support));

    // The support and the partitions: answers in turn.
    w.quadrantCalls = w.segmentCalls = w.levelCalls = 0;
    w.support.On(10, QuadrantOutside);
    for (uint32_t &a : w.quadrantAnswers) a = ByteWord(rng, AnyBool(rng) * (rng() % 2));
    w.support.On(11, PositionOutside);
    w.support.value[0] = rng() % 4;
    w.support.value[1] = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
    w.support.value[2] = 1 + rng() % 255;
    w.partitions.On(44, KnowsSegment);
    for (uint32_t &a : w.segmentAnswers) a = ByteWord(rng, rng() % 2 ? AnyBool(rng) : 0u);
    w.partitions.On(80, LevelAt);
    for (uint32_t &a : w.levelAnswers) a = ShortWord(rng, rng() % 2 ? 0u : rng() % 2 ? 1u : 0x100u << (rng() % 8));
}

// The exemption cleared and the weather snowing (IsOutdoorsInSnow past its first checks).
void SteerPastExemption(std::mt19937 &rng)
{
    World &w = gw;
    At32<void *>(w.object, kOwnerAt88) = &w.owner;
    w.owner.Returns(155, ByteWord(rng, 0));
    if (rng() % 2) w.owner.Returns(71, 0u);
    else w.otherTable.Returns(3, 0x92);
    w.owner.Returns(13, Pick(rng, kOtherAttributes, std::size(kOtherAttributes)));
    w.linked.Returns(28, Word(rng) | 1u);
    if (w.linked.ret[28] == 0xc92cdb1) w.linked.Returns(28, 0xc92cdb3u);
    w.globals.Returns(33, drawfx::P(&w.weather));
    w.weather.Returns(31, 1);
    w.weather.Returns(29, 1 + rng() % 7);
}

void NoteObject(const char *label, Object &o)
{
    drawfx::Call c;
    c.note = label;
    for (uint32_t at = 0; at < kObjectSize; at += 4) c.words.push_back(At32<uint32_t>(o, at));
    drawfx::gLog.push_back(std::move(c));
}

using C1 = uint32_t(__cdecl *)(void *);
using T0 = uint32_t(__fastcall *)(void *, void *);
using T1 = uint32_t(__fastcall *)(void *, void *, void *);

difftest::Context *gCtx;
template <class F, class G> F Body(bool original, uint32_t rva, G ours)
{
    return original ? gCtx->Original<F>(rva) : reinterpret_cast<F>(ours);
}

constexpr unsigned kCases = 4;
void RunCase(unsigned which, bool original, std::mt19937 &rng)
{
    World &w = gw;
    Fill(rng);
    Object &o = w.object;
    void *const object = o.bytes;
    uint32_t result = 0;
    switch (which) {
    case 0: {
        void *const asked = rng() % 6 ? static_cast<void *>(&w.owner) : nullptr;
        result = Body<C1>(original, 0x25d8d0, &nTSSG::HasFlag4bKind93)(asked);
        break;
    }
    case 1: {
        void *const asked = rng() % 8 ? static_cast<void *>(&w.owner) : nullptr;
        result = Body<C1>(original, 0x266bd0, &nTSSG::IsSnowExempt)(asked);
        break;
    }
    case 2:
        At32<void *>(o, kOwnerAt88) = &w.owner; // (narrowing: the owner is called unchecked)
        result = Body<T1>(original, 0x25d920, &B::AnySegmentOutside)(object, nullptr, &w.support);
        break;
    case 3:
        if (rng() % 3) SteerPastExemption(rng);
        else At32<void *>(o, kOwnerAt88) = &w.owner; // (narrowing: the owner is called unchecked)
        result = Body<T0>(original, 0x25dad0, &B::IsOutdoorsInSnow)(object, nullptr);
        break;
    }
    drawfx::Note("result", result & 0xff);
    drawfx::Note("refs", {uint32_t(w.owner.refs), uint32_t(w.other.refs), uint32_t(w.info.refs), uint32_t(w.linked.refs),
                          uint32_t(w.weather.refs), uint32_t(w.support.refs), uint32_t(w.partitions.refs)});
    NoteObject("object", o);
}

} // namespace

// Verifies (lane 261126b): HasFlag4bKind93 0x25d8d0, IsSnowExempt 0x266bd0, AnySegmentOutside 0x25d920,
// IsOutdoorsInSnow 0x25dad0.
DIFF_TEST(SG_ObjectSnow, 0x25dad0)
{
    gCtx = &ctx;
    shape::StandIn singleton{0x20ddfbu, &TSGlobals, &StandSingleton};
    shape::StandIn partitions{0x20de97u, &GetWallPartitions, &StandPartitions};
    unsigned reached[kCases] = {};
    sgfx::CheckSides(ctx, "cObject snow", kCases * 600, [&](uint32_t seed, drawfx::Cells &cells) { Build(seed, cells); },
                     [&](bool original, std::mt19937 &rng) {
                         const unsigned which = unsigned(rng() % kCases);
                         if (!original) ++reached[which];
                         RunCase(which, original, rng);
                         ++ctx.cases;
                     });
    for (unsigned i = 0; i < kCases; ++i)
        if (!reached[i]) ctx.Fail("a case was never run");
}
