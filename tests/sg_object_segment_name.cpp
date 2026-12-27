// nTSSG::cObject's FormatSegmentName (0x26b190; lane 261126ab, src/sg/cObjectFootprint.cpp) against the original,
// called directly with a drawn rect, a prefix and an output string fake.
//
// The output (cIGZString fake): FromChar (slot 4) logs the text, Append (slot 19) the appended string's text (through
// its slots 6 / 7); any other slot fails. Stand-ins (both sides; each ours): cRZString::Sprintf 0x1ad6f7 (the image's
// reaches the CRT's formatter: logs the format and the text, then sets it) and cRZString::FromChar(const char *)
// 0x1acf84 (logs the text, then sets it). The game's operator delete (0x824624) is patched to ours, so that the local
// strings' blocks are one heap's.
//
// The rect's six floats: each end's x and y drawn so that they are often equal (so every branch of the direction
// table is reached), whole, halves, one ulp off a whole, 0 and -0, NaN, infinities and values past 2^22 (where the
// rounding trick gives garbage) and near the int range's ends; the level (rect[2]) is any word.
#include "code_patch.h"
#include "difftest.h"
#include "sgfx.h"

#include "game/game.h"
#include "rz/cRZString.h"
#include "sg/cObjectFootprint.h"

#include <array>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <random>
#include <string>

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;

constexpr std::array<Slot, 34> OutSlots()
{
    std::array<Slot, 34> t{};
    for (Slot &s : t) s = {0, Ret::Int, false, "", ""};
    t[4] = {1, Ret::Int, true, "FromChar", "s"};
    t[19] = {1, Ret::Int, true, "Append", "S"};
    return t;
}
constexpr auto kOutSlots = OutSlots();
constexpr drawfx::Iface kOut{"cIGZString", 34, kOutSlots.data(), false, drawfx::kTestTable};

Fake gOut;
bool gOurs;
uint32_t gReached;
difftest::Context *gCtx;

void Reach(unsigned bit)
{
    if (gOurs) gReached |= 1u << bit;
}
// the eight directions, then: a NaN coordinate, a coordinate past 2^22, a zero tile (each axis), a negative tile
// (each axis), a positive tile (each axis), an exact whole coordinate on a rounded-down axis
enum : unsigned {
    kReachNaN = 8,
    kReachHuge,
    kReachZeroX,
    kReachZeroY,
    kReachNegX,
    kReachNegY,
    kReachPosX,
    kReachPosY,
    kReachWhole,
    kReachCount
};

cRZString *__cdecl StandSprintf(cRZString *self, const char *format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    sgfx::NoteText("Sprintf format", format);
    sgfx::NoteText("Sprintf text", text);
    self->mString = text;
    return self;
}
void __fastcall StandFromChar(cRZString *self, void *, const char *text)
{
    sgfx::NoteText("FromChar", text);
    self->mString = text;
}
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t Bits(float f)
{
    uint32_t b;
    std::memcpy(&b, &f, sizeof b);
    return b;
}
float FromBits(uint32_t b)
{
    float f;
    std::memcpy(&f, &b, sizeof f);
    return f;
}

// One coordinate.
float Coordinate(std::mt19937 &rng)
{
    const int32_t whole = int32_t(rng() % 41) - 20;
    switch (rng() % 16) {
    case 0: return float(whole) + 0.5f;
    case 1: return float(whole) - 0.5f;
    case 2: return std::nextafter(float(whole), 1e9f);
    case 3: return std::nextafter(float(whole), -1e9f);
    case 4: return (rng() & 1) ? 0.0f : -0.0f;
    case 5: return std::numeric_limits<float>::quiet_NaN();
    case 6: return (rng() & 1) ? std::numeric_limits<float>::infinity() : -std::numeric_limits<float>::infinity();
    case 7: { // past 2^22, up to the int range's ends and beyond
        const float big = std::ldexp(1.0f + float(rng() % 1000) / 1000.0f, 22 + int(rng() % 12));
        return (rng() & 1) ? big : -big;
    }
    case 8: return (rng() & 1) ? 4194304.0f : -4194304.0f; // 2^22
    case 9: return (rng() & 1) ? 2147483648.0f : -2147483648.0f;
    case 10: return float(whole) + float(rng() % 1000) / 1000.0f;
    case 11: return FromBits(uint32_t(rng())); // any word
    default: return float(whole);
    }
}
// The other end's coordinate: often the same, one whole tile off, or drawn afresh.
float OtherEnd(std::mt19937 &rng, float first)
{
    switch (rng() % 4) {
    case 0:
    case 1: return first;
    case 2: return first + ((rng() & 1) ? 1.0f : -1.0f);
    default: return Coordinate(rng);
    }
}

bool IsWhole(float v) { return std::isfinite(v) && std::floor(v) == v; }

void NoteReach(const float *rect)
{
    const float x0 = rect[0], y0 = rect[1], x1 = rect[3], y1 = rect[4];
    unsigned dir;
    float x, y;
    if (x0 > x1) {
        x = x0;
        dir = y0 > y1 ? 7 : y1 > y0 ? 5 : 3;
        y = y1 > y0 && !(y0 > y1) ? y1 : y0;
    } else if (x1 > x0) {
        x = x1;
        dir = y0 > y1 ? 4 : y1 > y0 ? 6 : 1;
        y = y1 > y0 && !(y0 > y1) ? y1 : y0;
    } else {
        x = x0;
        dir = y0 > y1 ? 2 : 0;
        y = y0 > y1 ? y0 : y1;
    }
    Reach(dir);
    for (float v : {x0, y0, x1, y1}) {
        if (std::isnan(v)) Reach(kReachNaN);
        if (std::fabs(v) > 4194304.0f) Reach(kReachHuge);
    }
    if (std::fabs(x) < 4194304.0f && std::fabs(y) < 4194304.0f) {
        const float fx = std::floor(x), fy = std::floor(y);
        Reach(fx == 0 ? kReachZeroX : fx < 0 ? kReachNegX : kReachPosX);
        Reach(fy == 0 ? kReachZeroY : fy < 0 ? kReachNegY : kReachPosY);
        if (IsWhole(x)) Reach(kReachWhole);
    }
}

constexpr const char *kPrefixes[] = {"wallMask_table", "", "a", "Some_Long_Cutout_Name_For_A_Door"};

using FormatFn = void(__fastcall *)(void *, void *, const float *, const char *, cIGZString *);

void RunCase(bool original, std::mt19937 &rng)
{
    gOurs = !original;
    float rect[6];
    rect[0] = Coordinate(rng);
    rect[1] = Coordinate(rng);
    rect[3] = OtherEnd(rng, rect[0]);
    rect[4] = OtherEnd(rng, rect[1]);
    const uint32_t level = (rng() & 1) ? rng() % 8 : uint32_t(rng());
    rect[2] = FromBits(level);
    rect[5] = FromBits(uint32_t(rng()));
    const char *const prefix = kPrefixes[rng() % std::size(kPrefixes)];
    void *const object = reinterpret_cast<void *>(uintptr_t(rng() | 1u));
    NoteReach(rect);
    const FormatFn fn = original ? gCtx->Original<FormatFn>(0x26b190)
                                 : reinterpret_cast<FormatFn>(&nTSSG::cObjectFootprintBodies::FormatSegmentName);
    fn(object, nullptr, rect, prefix, reinterpret_cast<cIGZString *>(&gOut));
    drawfx::Call c;
    c.note = "rect after";
    for (float f : rect) c.words.push_back(Bits(f));
    drawfx::gLog.push_back(std::move(c));
}

} // namespace

// Verifies (lane 261126ab): FormatSegmentName 0x26b190.
DIFF_TEST(SG_ObjectSegmentName, 0x26b190)
{
    gCtx = &ctx;
    gReached = 0;
    using FromCharFn = void (cRZString::*)(const char *);
    shape::StandIn sprintfStand{0x1ad6f7u, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf};
    shape::StandIn fromChar{0x1acf84u, shape::OurVirtualBody<cRZString>(static_cast<FromCharFn>(&cRZString::FromChar)), &StandFromChar};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    sgfx::CheckSides(
        ctx, "cObject segment name", 4000, [&](uint32_t, drawfx::Cells &) { gOut.Reset<kOut>(100); },
        [&](bool original, std::mt19937 &rng) {
            RunCase(original, rng);
            ++ctx.cases;
        });
    for (unsigned i = 0; i < kReachCount; ++i)
        if (!(gReached & (1u << i))) {
            char text[64];
            std::snprintf(text, sizeof text, "branch %u was never reached", i);
            ctx.Fail(text);
        }
}
