// Differential test of cAnimResourceConst::BuildFromSource (0xa12640, face slot 62; lane 261120f, rows AN-5g to
// AN-5i; src/sg/cAnimResourceConstBuild*.cpp), the whole body: the header, its names, the event keys, the header
// floats and flags, the records, each target's record, kept channels and channel heads, its IK chains and IK targets
// (lane 261120g), a kept channel's keys as far as P5 (lane 261120i: the uniform frames resampled into cubic keys made
// by the director, the keys' face asked, the components' array; anim_res_build_keys_fx.h), P6-P8's mode 0 (lane
// 261120j: each component's keys copied under the channel's flag or resampled, their range class, a rotation's
// unwrap, the all-alike cut, the component's word and key array) and mode 1 (lane 261120k: the 9.7 unwrap with its
// inserted keys, the tangents, mode 2, the merge, the cut's mode 1/2 formats, the mode 1/2 key arrays). The cases
// drawing key lists (one target, half the cases) reach P6-P8; the others throw past the components' array (a
// component's key count, or a count of 0).
//   - the body is called through a copy of the class's face vtable (slot 62 the original's or ours) on an object
//     of drawn filler (the body reads none of it but the primary vtable, a scripted slot 13), with a scripted source
//     (tests/anim_res_build_fx.h) and scripted targets, channels, chains and IK targets (anim_res_build_tgt_fx.h):
//     names null, empty, short, longer than a byte holds; an event channel absent, with no, one or many keys, a count
//     whose array size saturates, the channel swapped between asks, the keys' base moved between keys; key times
//     drawn (NaN, infinities, huge, denormal, signed zero), texts null / empty / long; 1-3 targets with 0-4 channels
//     (or a negative count), kept or refused by the primary slot 13's al, channel lengths over the 15 bits (the error
//     text, the sink), the words the flags encode drawn from the image's tables; 0-3 chains (or negative) with 0-3 IK
//     targets (or negative), each chain's counted object present or null; a channel's uniform frames present or
//     not, with -3..9 frames, a step drawn (1/30 s, huge, NaN, negative), quaternion or other values (and specials),
//     their target's components -2..4, the made keys' face answered or not, the channel's own keys face;
//   - every x87 precision and rounding mode, MXCSR sometimes in another rounding mode;
//   - a source call that throws, an allocation that throws, the events or records array answered null;
//   - compared: how it ended, the result (al), the block balance, the object's three words, the header's 0x40 bytes
//     (its pointers as records), the names' bytes, every event key and its text, every record, channel head, chain
//     and IK target with their names (pointers as records), each head's components' block, the objects' counts, the
//     keys stand-ins' state (counts, targets, every key), the call and allocation log.
#include "anim_res_build_keys_fx.h"
#include "anim_res_build_tgt_fx.h"
#include "sg/ChannelTypeTable.h"
#include "sg/cAnimResourceConstBuild.h"

#include <cmath>
#include <random>
#include <string>

namespace {

using namespace abfx;

constexpr uint32_t kBuild = 0xa12640;
constexpr unsigned kFaceSlots = 66, kBuildSlot = 62;
constexpr unsigned kChannelFake = 1, kSwapFake = 6, kSinkFake = 7, kFirstKeyFake = 2, kKeyFakes = 4;
constexpr unsigned kMaxKeys = 24;
constexpr unsigned kHeldFakes[] = {8, 9}; // gCounted[4] / [5]: a chain's counted object (slot 45)
constexpr uint32_t kTable7 = 0x10f5ea4;

void *gFaceCopy[kFaceSlots];

// ---- one case ----
struct TargetDraw {
    uint32_t kind = 0;
    int name = 1; // never null (the original takes its length unchecked)
    int32_t channels = 0, chains = 0;
};
struct ChannelDraw {
    int name = 0;
    uint32_t duration = 0, word21 = 0, bit27 = 0, bit28 = 0, a = 0, b = 0, c = 0, keep = 0;
};
struct ChainDraw {
    int32_t targets = 0;
    bool twice = false;  // slot 47 answers `second` from its second ask on (BuildChains asks it twice)
    int32_t second = 0;
    int names[9] = {}; // slots 26-34
    uint32_t word43 = 0;
    unsigned held = 0; // 0 null, else kHeldFakes[held - 1]'s counted object
};
struct IKDraw {
    uint32_t word15 = 0, word23 = 0;
    int names[5] = {}; // slots 16, 18-21
};
// A channel's keys step (P5): its uniform frames (or none), its own keys face.
struct KeysDraw {
    bool frames = false;
    int32_t count = 0;
    uint32_t step = 0, type = 0;
    uint32_t value[kx::kMaxFrames][kx::kComps] = {};
    uint32_t flag[kx::kMaxFrames] = {};
    bool own = false; // the channel's keys face answered
    uint32_t word53 = 0;
};
struct Case {
    int name[2] = {0, 0};          // 0 null, else the text's length + 1
    bool channel = false;
    int32_t count = 0;             // the channel's key count
    unsigned swapAt = 0;           // the channel ask from which the source answers the second channel (0: never)
    uint32_t time[kMaxKeys] = {};  // key times (bits)
    uint32_t word[kMaxKeys] = {};
    int text[kMaxKeys] = {};       // 0 null, else length + 1
    uint32_t floats[10] = {};      // slots 36, 37, 39-42, 44-47
    uint32_t id38 = 0, kind48 = 0, bit53 = 0, bit54 = 0;
    uint8_t flag = 0;
    int32_t targets = 0;
    bool sink = true;
    uint32_t throwAt = 0;
    uint8_t fill = 0;              // what new blocks hold before the body writes them
    int failAt = 0, nullAt = 0;
    unsigned mode = 0, sseRc = 0;
    unsigned moveKeysAt = 0; // the key index whose ask moves the keys' base to gArea (0: never)
    int sourceName = 0;      // the source's name (its secondary's slot 17: the error text's %s)
    TargetDraw target[kTargets];
    ChannelDraw channelDraw[kChannels];
    ChainDraw chain[kChains];
    IKDraw ik[kIKTargets];
    KeysDraw keys[kChannels];
    int32_t comps[kx::kTargetsK] = {}; // targets 0-7 a channel's frames', 8-11 its own keys', 12 the made keys' first
    bool poolAnswers[kx::kPool] = {};
    uint32_t poolWord53[kx::kPool] = {};
    uint32_t keysThrowAt = 0; // the keys stand-ins' own throw (their calls only)
    // P6-P8: the key lists built (one target, its channels 0 and 1): each channel's own keys per component, the pool's
    // slot 28 word
    bool lists = false, mode1 = false;
    int32_t rowsN[2][2] = {};
    kx::Row rows[2][2][8] = {}; // (mode 0's routes draw 3)
    uint32_t poolWord28[kx::kPool] = {};
};

int DrawText(std::mt19937 &rng);
// A short name (0 null, else its length + 1).
int DrawShort(std::mt19937 &rng)
{
    switch (rng() % 5) {
    case 0: return 0;
    case 1: return 1;
    default: return 2 + int(rng() % 24);
    }
}
uint32_t DrawDuration(std::mt19937 &rng)
{
    switch (rng() % 9) {
    case 0: return Bits(32767.0f);
    case 1:
    case 5:
    case 6: return Bits(32767.0f + float(1 + rng() % 100000) / 8.0f); // over the 15 bits: the error
    case 2: return blfx::DrawBits(rng, 3);
    case 3: return Bits(-float(rng() % 400) / 4.0f);
    case 4: return rng() % 2 ? 0x7fc00000u : 0xff800001u; // NaN
    default: return Bits(float(rng() % 4000) / 4.0f);
    }
}
uint32_t DrawSmallWord(std::mt19937 &rng)
{
    switch (rng() % 4) {
    case 0: return rng();
    case 1: return uint32_t(-int32_t(1 + rng() % 4));
    default: return rng() % 20;
    }
}
// A word of one of the image's tables (filled by the warm-up before the cases), or another.
uint32_t DrawTableWord(std::mt19937 &rng, uint32_t table, unsigned count)
{
    return rng() % 3 ? GameAddress<uint32_t>(table)[rng() % count] : rng();
}
void DrawTargets(std::mt19937 &rng, Case &c)
{
    c.sourceName = rng() % 4 ? 1 + int(rng() % 30) : 0;
    for (TargetDraw &t : c.target) {
        t.kind = rng();
        t.name = rng() % 8 ? 1 + DrawShort(rng) : DrawText(rng) | 1;
        t.channels = rng() % 7 == 0 ? -int32_t(1 + rng() % 3) : rng() % 3 == 0 ? 0 : int32_t(1 + rng() % 4);
        t.chains = rng() % 8 == 0 ? -int32_t(1 + rng() % 3) : int32_t(rng() % 4);
    }
    const bool refuseAll = rng() % 2 == 0;
    for (ChannelDraw &ch : c.channelDraw) {
        ch.name = DrawShort(rng);
        ch.duration = DrawDuration(rng);
        ch.word21 = rng(), ch.bit27 = rng(), ch.bit28 = rng();
        ch.a = rng() % 3 ? nGZSceneDBAnim::kChannelWords[rng() % 31] : rng();
        ch.b = DrawTableWord(rng, kTable7, 7);
        ch.c = DrawSmallWord(rng);
        // al 0 keeps the channel (flag 0); the other bits drawn
        ch.keep = !refuseAll && rng() % 3 == 0 ? rng() & 0xffffff00u : rng() | 1u << (rng() % 8);
    }
    for (ChainDraw &ch : c.chain) {
        ch.targets = rng() % 8 == 0 ? -int32_t(1 + rng() % 3) : int32_t(rng() % 4);
        for (int &n : ch.names) n = DrawShort(rng);
        ch.word43 = rng();
        ch.held = rng() % 3 ? 1 + rng() % 2 : 0;
    }
    for (IKDraw &ik : c.ik) {
        ik.word15 = rng(), ik.word23 = rng();
        for (int &n : ik.names) n = DrawShort(rng);
    }
}

// A frame component's value: a unit quaternion's (most cases), else a special.
uint32_t DrawSpecialValue(std::mt19937 &rng)
{
    switch (rng() % 7) {
    case 0: return 0x7f800000u;                // +inf
    case 1: return 0xffc00000u;                // the default NaN (the only NaN drawn: x87 and SSE keep it alike)
    case 2: return Bits(3.0e9f);
    case 3: return 0x00000123u;                // denormal
    case 4: return 0x80000000u;                // -0
    case 5: return Bits(1.0f + float(rng() % 100) / 50.0f); // over 1 (asin's domain)
    default: return blfx::DrawBits(rng, 3);
    }
}
void DrawKeys(std::mt19937 &rng, Case &c)
{
    for (int32_t &n : c.comps)
        n = rng() % 9 == 0 ? -int32_t(1 + rng() % 2) : rng() % 8 == 0 ? 0 : int32_t(1 + rng() % 4);
    for (KeysDraw &k : c.keys) {
        k.frames = rng() % 3 != 0;
        switch (rng() % 11) {
        case 0: k.count = 0; break;
        case 1: k.count = -int32_t(1 + rng() % 3); break;
        case 2: k.count = 1; break;
        default: k.count = int32_t(2 + rng() % 8); break;
        }
        switch (rng() % 10) {
        case 0: k.step = Bits(1.0f); break;
        case 1: k.step = Bits(0.5f); break;
        case 2: k.step = Bits(3.0e9f); break; // the truncation's indefinite
        case 3: k.step = 0xffc00000u; break;
        case 4: k.step = Bits(-33.333332f); break;
        case 5: k.step = blfx::DrawBits(rng, 3); break;
        default: k.step = 0x42055555u; break; // 33.333332 (1/30 s in ms)
        }
        switch (rng() % 6) {
        case 0: k.type = rng(); break;
        case 1: k.type = 0x69c7eb40u; break;
        default: k.type = kx::kQuat; break;
        }
        for (unsigned f = 0; f < kx::kMaxFrames; ++f) {
            float q[4], n2 = 0;
            for (float &x : q) x = float(int(rng() % 2001) - 1000) / 1000.0f, n2 += x * x;
            const float scale = n2 > 0 ? 1.0f / std::sqrt(n2) : 1.0f;
            for (unsigned i = 0; i < kx::kComps; ++i)
                k.value[f][i] = rng() % 12 == 0 ? DrawSpecialValue(rng) : i < 4 ? Bits(q[i] * scale)
                                                                               : Bits(float(rng() % 720) / 4.0f);
            k.flag[f] = rng() % 3 ? rng() & 0xffffff00u : rng();
        }
        k.own = rng() % 4 != 0;
        k.word53 = rng();
    }
    for (unsigned i = 0; i < kx::kPool; ++i) c.poolAnswers[i] = rng() % 5 != 0, c.poolWord53[i] = rng();
    if (rng() % 5 == 0) c.keysThrowAt = 1 + rng() % 80;
}

// A key list's value around a centre of kind `kind`: the class thresholds (6, 30), the 8.7 range's ends (-254, 255) and
// whole turns past them, large values and specials, the edges themselves and windows a whole-list shift can fit.
uint32_t DrawListValue(std::mt19937 &rng, unsigned kind)
{
    const float sign = rng() % 2 ? 1.0f : -1.0f;
    switch (kind) {
    case 0: return Bits(sign * float(rng() % 601) / 100.0f);                 // |v| <= 6
    case 1: return Bits(sign * (6.0f + float(rng() % 2401) / 100.0f));       // 6..30
    case 2: return Bits(sign * (30.0f + float(rng() % 2250) / 10.0f));       // 30..255
    case 3: return Bits(float(int(rng() % 2881) - 1440) / 2.0f);             // +-720
    case 4: {
        constexpr float kCentres[] = {-300.0f, 300.0f, 600.0f, -254.0f, 255.0f, 254.0f, -600.0f, 360.0f};
        return Bits(kCentres[rng() % std::size(kCentres)] + float(int(rng() % 41) - 20) / 4.0f);
    }
    case 5: return Bits(sign * float(1 + rng() % 100000));                   // large
    case 6: {
        constexpr uint32_t kSpecials[] = {0x7f800000u, 0xff800000u, 0xffc00000u, 0x00000123u, 0x80000000u,
                                          0x40c00000u, 0x41f00000u, 0xc0c00000u, 0xc1f00000u, 0x437f0000u, 0xc37e0000u};
        return kSpecials[rng() % std::size(kSpecials)];                      // inf, NaN, denormal, -0, +-6, +-30, ends
    }
    case 8: {
        // the unwrap's and the classes' edges, and lists that fit by one shift but not key by key
        constexpr float kEdges[] = {255.0f, 254.5f, 254.0f, 615.0f, 614.5f, -254.0f, -253.5f, -614.0f, -613.5f,
                                    -105.5f, -110.0f, -200.0f, -500.0f, 200.0f, 400.0f, 180.0f, -180.0f, 6.0f,
                                    -6.0f, 30.0f, -30.0f, 1e20f, -3e38f, 3e38f, 1e7f + 0.5f};
        constexpr uint32_t kBits[] = {0x80000000u, 0xffc00000u, 0x7f800000u};
        const unsigned i = rng() % (std::size(kEdges) + std::size(kBits));
        return i < std::size(kEdges) ? Bits(kEdges[i]) : kBits[i - std::size(kEdges)];
    }
    case 9: {
        constexpr float kCentres[] = {-450.0f, -300.0f, 300.0f, 450.0f, -800.0f, 800.0f};
        return Bits(kCentres[rng() % std::size(kCentres)] + float(int(rng() % 801) - 400) / 2.0f); // +-200
    }
    default: return blfx::DrawBits(rng, 3);
    }
}
// Mode 1's values (src/sg/cAnimResourceConstBuildMode1.cpp): the class thresholds, the 9.7 range's ends (-510, 511)
// and whole turns past them, windows a whole-list shift can fit, large values and specials.
uint32_t DrawListValue1(std::mt19937 &rng, unsigned kind)
{
    switch (kind) {
    case 0:
    case 1: return DrawListValue(rng, kind);
    case 2: {
        constexpr float kEdges[] = {511.0f,  510.5f,  511.5f,  -510.0f, -509.5f, -510.5f, 871.0f,  870.5f,
                                    871.5f,  -870.0f, -869.5f, -870.5f, 1021.0f, -1021.0f, 360.0f, -360.0f,
                                    720.0f,  -720.0f, 1080.0f, 1231.0f, -1230.0f, 1231.5f, 0.0f,   180.0f};
        return Bits(kEdges[rng() % std::size(kEdges)]);
    }
    case 3:
    case 4: {
        constexpr float kCentres[] = {-700.0f, -600.0f, 600.0f, 700.0f, -1000.0f, 1000.0f, 1500.0f, -1500.0f, 0.0f};
        return Bits(kCentres[rng() % std::size(kCentres)] + float(int(rng() % 801) - 400) / 2.0f); // +-200
    }
    case 5: return DrawListValue(rng, 6);
    case 6: return DrawListValue(rng, 5);
    default: return DrawListValue(rng, 3);
    }
}

// Mode 1's rows: times a frame apart, or no time apart (P7's zero steps), or within one millisecond (the merge), or
// anything; values in runs of one value or near it (the cut, the merge), or a ramp across turns (the unwrap's inserted
// keys); tangents zero (the cut), equal, a few of the tangent format's steps apart around P7's threshold (mode 2), or
// anything.
void DrawMode1Rows(std::mt19937 &rng, kx::Row *rows, bool quat)
{
    // (kind 8: a rotation's two values whose whole-list shift lands one of them on the 9.7 range's end exactly, or
    // -510 key by key, a turn below and on the bottom)
    const unsigned kind = quat && rng() % 4 ? 2 + rng() % 7 : rng() % 8;
    constexpr float kPairs[][2] = {{-150.0f, 600.0f}, {151.0f, -600.0f}, {-150.0f, 700.0f}, {151.0f, -700.0f},
                                   {-510.0f, 1200.0f}};
    const unsigned pair = rng() % std::size(kPairs);
    // 0 one value, 1 runs, 2 near the previous value, 3 the first value or one step of a format from it, else drawn
    // (3 mostly with zero tangents and a first value of class 1 or 3: the cut's formats)
    const unsigned same = rng() % 4 == 0 ? 3 : rng() % 7;
    // 0 zero, 1 equal, 2-4 near (2: one base and one difference for the list, every key a frame apart: P7's
    // threshold, 1e-4 or 1e-6 by the type), 5 anything, 6 opposite, 7 zero but one key's out (the cut's tests)
    const unsigned tangents = same == 3 && rng() % 4 ? (rng() % 3 ? 0 : 7) : rng() % 8;
    const unsigned outKey = rng() % 3;
    // (same 3: a step of 3.13 not 5.11, or of 5.11 not 9.7)
    constexpr float kCutNear[] = {1.0f / 8192, -1.0f / 8192, 1.0f / 2048, -1.0f / 2048, 1.0f / 256, 1.0f / 4096};
    const float cutNear = kCutNear[rng() % std::size(kCutNear)];
    const bool ramp = same != 3 && rng() % (quat ? 2 : 6) == 0;
    const bool still = tangents != 2 && rng() % 5 == 0; // every key at one time (the merge's runs)
    constexpr float kListBases[] = {0.05f, 0.02f, -0.05f, 0.1f};
    const float listBase = kListBases[rng() % std::size(kListBases)];
    constexpr float kNear[] = {5e-5f, -5e-5f, 1e-4f, 2e-4f,          1.5e-4f,          1.0f / 128,
                               1.0f / 256, 1.0f / 2048, 1.0f / 8192, -1.0f / 8192, -1.0f / 2048};
    constexpr float kSteps[] = {150.0f, -150.0f, 300.0f, -300.0f, 400.0f, -400.0f, 360.0f, 200.0f};
    const float step = kSteps[rng() % std::size(kSteps)];
    float t = rng() % 4 ? 0.0f : float(int(rng() % 200) - 100) / 4.0f;
    // in and out per time step: a base around 0.1 (the format's steps there about 1.2e-4, P7's threshold 1e-4) or larger,
    // or the tangent format's smallest (2^-22 to 2^-21: exponent 0, stored as 0)
    constexpr float kBases[] = {0.0f, 0.1f, -0.1f, 0.05f, 0.2f, 3.0f, 40.0f, 2000.0f, 0.02f, -0.05f, 3e-7f, -3e-7f};
    constexpr float kApart[] = {0.0f, 6e-5f, -6e-5f, 1.1e-4f, -1.1e-4f, 2.5e-4f, 1e-3f, 1e-6f, 3e-5f};
    const float listApart = kApart[rng() % std::size(kApart)];
    for (unsigned j = 0; j < 8; ++j) {
        kx::Row &r = rows[j];
        if (j && !still) switch (tangents == 2 ? 7 : rng() % 8) {
            case 0: break;
            case 1:
            case 2: t += float(1 + rng() % 3) / 4.0f; break;
            default: t += 33.0f; break;
            }
        r.t = tangents == 2 || rng() % 12 ? Bits(t) : blfx::DrawBits(rng, 3);
        const uint32_t previous = j ? rows[j - 1].v : 0;
        r.v = ramp && j && rng() % 6                       ? Bits(kx::BF(previous) + step)
              : j && (same == 0 || (same == 1 && rng() % 2)) ? previous
              : j && same == 2                             ? Bits(kx::BF(previous) + kNear[rng() % std::size(kNear)])
              : j && same == 3                             ? Bits(kx::BF(rows[0].v) + (rng() % 2 ? cutNear : 0.0f))
              : same == 3 && rng() % 6 == 0                ? 0xffc00000u // (all NaN: class 4's floats, unequal)
              : same == 3                                  ? DrawListValue1(rng, rng() % 2)
              : kind == 8 && rng() % 8                     ? Bits(kPairs[pair][rng() % 2])
                                                            : DrawListValue1(rng, rng() % 5 ? kind % 8 : rng() % 8);
        const float dt = 33.0f;
        const float base = tangents == 2 ? listBase : kBases[rng() % std::size(kBases)];
        switch (tangents) {
        case 0: r.in = r.out = rng() % 8 ? 0u : 0x80000000u; break;
        case 1: r.in = r.out = Bits(base * dt); break;
        case 2:
        case 3:
        case 4:
            r.in = Bits(base * dt);
            r.out = Bits((base + (tangents == 2 ? listApart : kApart[rng() % std::size(kApart)])) * dt);
            break;
        case 6: r.in = Bits(base * dt), r.out = Bits(-base * dt); break;
        case 7: r.in = 0u, r.out = j == outKey ? Bits(0.1f * dt) : 0u; break;
        default:
            r.in = rng() % 3 ? Bits(float(int(rng() % 81) - 40) / 4.0f) : blfx::DrawBits(rng, 3);
            r.out = rng() % 3 ? Bits(float(int(rng() % 81) - 40) / 4.0f) : blfx::DrawBits(rng, 3);
            break;
        }
    }
}

// P6-P8's cases: one target with one or two channels whose keys are built in mode 0 (the keys copied under the
// channel's flag, or resampled: the source's length short enough for at most 3 frames) or in mode 1 (copied without
// the flag: the keys' flag set, or a length not positive), within the fixture's blocks and deletes.
void DrawLists(std::mt19937 &rng, Case &c)
{
    c.lists = true;
    c.targets = 1, c.sink = true, c.nullAt = 0; // (a channel built: the sink may be called, no array may be null)
    c.target[0].channels = 1 + int32_t(rng() % 2);
    c.target[0].chains = int32_t(rng() % 2);
    for (ChainDraw &ch : c.chain) ch.targets = int32_t(rng() % 3);
    if (c.count > 3) c.count = int32_t(uint32_t(c.count) % 4);
    if (c.moveKeysAt >= unsigned(c.count > 0 ? c.count : 0)) c.moveKeysAt = 0;
    for (int32_t &n : c.comps) n = rng() % 6 == 0 ? -1 : rng() % 6 == 0 ? 0 : int32_t(1 + rng() % 2);
    constexpr uint32_t kTypes[] = {kx::kQuat, kx::kQuat, 0xfb5b3383u, 0x69c7eb40u, 0x12345678u};
    const unsigned route = rng() % 5; // 0 the flag (mode 0), 1-2 resampled (mode 0), 3-4 mode 1
    if (route >= 3) {
        c.mode1 = true;
        const bool keysFlag = rng() % 2 == 0; // (else a length not positive)
        for (unsigned k = 0; k < 2; ++k) {
            ChannelDraw &ch = c.channelDraw[k];
            ch.a = rng() % 5 ? kTypes[rng() % std::size(kTypes)] : rng();
            if (rng() % 4) ch.keep = rng() & 0xffffff00u;
            KeysDraw &d = c.keys[k];
            if (d.count > 4) d.count = 2 + d.count % 3;
            ch.bit28 &= ~0xffu;
            if (keysFlag) d.word53 |= 1u + rng() % 255;
            for (unsigned comp = 0; comp < 2; ++comp) {
                c.rowsN[k][comp] = rng() % 10 == 0 ? -1 : int32_t(rng() % 9);
                DrawMode1Rows(rng, c.rows[k][comp], ch.a == kx::kQuat);
            }
        }
        for (unsigned i = 0; i < kx::kPool; ++i) {
            c.poolWord28[i] = rng() & ~0xffu;
            if (keysFlag) c.poolWord53[i] |= 1u + rng() % 255;
        }
        constexpr uint32_t kLengths[] = {0u, 0x80000000u, 0xc2c80000u, 0x7fc00000u, 0xffc00000u, 0xff800000u};
        if (!keysFlag) c.floats[0] = kLengths[rng() % std::size(kLengths)];
        return;
    }
    const bool copied = route == 0; // the flag route (else the resampling route)
    for (unsigned k = 0; k < 2; ++k) {
        ChannelDraw &ch = c.channelDraw[k];
        ch.a = rng() % 5 ? kTypes[rng() % std::size(kTypes)] : rng();
        if (rng() % 4) ch.keep = rng() & 0xffffff00u;
        KeysDraw &d = c.keys[k];
        if (d.count > 4) d.count = 2 + d.count % 3;
        if (copied) ch.bit28 |= 1u + rng() % 255;
        else d.word53 &= ~0xffu;
        if (!copied && rng() % 4) ch.bit28 &= ~0xffu; // (the flag clear: the keys resampled, and the cut)
        // kind 10: two values per list: a whole-list shift by one turn that fits ({200, 400}, {-300, -200}: the
        // shift's sign) or lands on the 8.7 range's end exactly ({-614, -110}), a -0 among class 4's floats, a
        // largest magnitude of 6 exactly (class 1 or 3), 255 reconsidered after a move (its fraction 255.00002), or
        // -614 key by key (where an x87 product's turns differ), a whole-list shift by two turns where one turn and key
        // by key differ ({-730, -600}: the low end's turns), -254 reconsidered after a move, 615 key by key
        constexpr float kPairs[][2] = {{200.0f, 400.0f},   {-614.0f, -110.0f},  {-0.0f, 100.0f},  {100.0f, -0.0f},
                                       {-300.0f, -200.0f}, {-6.0f, 2.0f},       {400.0f, 255.0f}, {-1694.0f, -614.0f},
                                       {-730.0f, -600.0f}, {-614.0f, -254.0f}, {615.0f, 600.0f}};
        for (unsigned comp = 0; comp < 2; ++comp) {
            // (a rotation's values mostly from the unwrap's kinds: its edges and windows)
            const unsigned kind = ch.a == kx::kQuat && rng() % 3 ? 8 + rng() % 3 : rng() % 11;
            const unsigned pair = rng() % std::size(kPairs);
            // 0-1 the same value (a NaN a quarter of the time), 2-3 near it (a step of one format, not another's, from
            // a value of class 1 or 3)
            const unsigned same = !copied && rng() % 4 == 0 ? 3 : rng() % 7;
            // kind 9 (a window a whole-list shift can fit): one centre for the list, values within +-100 of it
            constexpr float kWindows[] = {-450.0f, -400.0f, -300.0f, 300.0f, 400.0f, 450.0f, -800.0f, 800.0f};
            const float window = kWindows[rng() % std::size(kWindows)];
            c.rowsN[k][comp] = rng() % 8 == 0 ? -1 : int32_t(rng() % 4);
            constexpr float kNear[] = {1.0f / 4096, 1.0f / 2048, 1.0f / 512, 1.0f / 128};
            // (same 3: the first value or one nudge for the whole list from it)
            const float listNudge = (rng() % 2 ? 1.0f : -1.0f) * kNear[rng() % std::size(kNear)];
            for (unsigned j = 0; j < 3; ++j) {
                kx::Row &r = c.rows[k][comp][j];
                r.t = rng() % 4 ? Bits(float(j) * 33.0f) : blfx::DrawBits(rng, 3);
                const float nudge = (rng() % 2 ? 1.0f : -1.0f) * kNear[rng() % std::size(kNear)];
                const uint32_t first = c.rows[k][comp][0].v;
                r.v = kind == 10 && rng() % 6      ? Bits(kPairs[pair][rng() % 2])
                      : j && same < 2              ? first
                      : j && same == 3             ? Bits(kx::BF(first) + (rng() % 2 ? listNudge : 0.0f))
                      : j && same < 4              ? Bits(kx::BF(first) + nudge)
                      : same < 2 && rng() % 4 == 0 ? 0xffc00000u
                      : same < 4                   ? DrawListValue(rng, rng() % 2)
                      : kind == 9 && rng() % 4     ? Bits(window + float(int(rng() % 401) - 200) / 2.0f)
                                                   : DrawListValue(rng, rng() % 4 ? kind : rng() % 10);
                r.in = rng() % 5 ? 0u : rng() % 2 ? 0x80000000u : Bits(float(int(rng() % 21) - 10) / 4.0f);
                r.out = rng() % 5 ? 0u : rng() % 2 ? 0x80000000u : Bits(float(int(rng() % 21) - 10) / 4.0f);
            }
        }
    }
    for (unsigned i = 0; i < kx::kPool; ++i) {
        c.poolWord28[i] = rng();
        if (copied) c.poolWord28[i] |= 1u + rng() % 255;
        else c.poolWord28[i] &= rng() % 2 ? ~0u : ~0xffu, c.poolWord53[i] &= ~0xffu;
    }
    if (!copied) c.floats[0] = Bits(float(1 + rng() % 330) / 4.0f); // (0, 82.5]: 1 to 3 frames
}

// Directed lists, drawn after DrawLists (its draws stay as they were): channel 0's component 0 made one of these.
// Mode 0's routes: a rotation {-400, -200} or {-730, -600} (one whole-list shift by the larger turn count fits, the
// other turn count does not: key by key), a largest magnitude of 6 exactly for type 0x69c7eb40 (class 3, not 4), or
// over 255 keys (the component word's 16-bit count; keys past the fixture's 48 read out of range). Mode 1's route: a
// rotation {-200, 600} (one turn's shift puts -200 under the 9.7 bottom: key by key), or keys all of one value and
// every tangent zero but one key's in tangent, a power of two per time step (the cut's in tests: the first key's or
// a later one's; an inner key's makes mode 2 by the tangent format's top mantissa bit alone).
void DrawDirected(std::mt19937 &rng, Case &c)
{
    ChannelDraw &ch = c.channelDraw[0];
    kx::Row *const rows = c.rows[0][0];
    int32_t &n = c.rowsN[0][0];
    const auto pair = [&](float a, float b) {
        ch.a = kx::kQuat, n = 2;
        const bool swap = rng() % 2;
        rows[0].v = Bits(swap ? b : a), rows[1].v = Bits(swap ? a : b);
    };
    if (!c.mode1) {
        switch (rng() % 6) {
        case 0: pair(-400.0f, -200.0f); break;
        case 1: pair(-730.0f, -600.0f); break;
        case 2:
            ch.a = 0x69c7eb40u, n = 2 + int32_t(rng() % 2);
            for (int32_t j = 0; j < n; ++j) rows[j].v = Bits(j == 0 ? (rng() % 2 ? 6.0f : -6.0f) : float(int(rng() % 9) - 4));
            break;
        default: // over 255 keys copied under the channel's flag (no cut: all stored; past kx::kMaxK read out of range)
            n = 256 + int32_t(rng() % 50), ch.bit28 |= 1u + rng() % 255;
            break;
        }
        return;
    }
    if (rng() % 3 == 0) return pair(-200.0f, 600.0f);
    n = 3 + int32_t(rng() % 4);
    constexpr float kValues[] = {1.5f, -2.0f, 100.0f, 0.25f};
    constexpr float kPowers[] = {0.5f, 1.0f, 2.0f, 0.25f, 0.1f};
    const float value = kValues[rng() % std::size(kValues)];
    const int32_t at = int32_t(rng() % uint32_t(n));
    const float power = kPowers[rng() % std::size(kPowers)];
    for (int32_t j = 0; j < n; ++j) {
        kx::Row &r = rows[j];
        r.t = Bits(33.0f * float(j)), r.v = Bits(value), r.out = 0;
        r.in = j == at ? Bits(power * (j ? 33.0f : 1.0f)) : 0u; // (the first key's in tangent is not divided)
    }
}

constexpr unsigned kFloatSlots[10] ={36, 37, 39, 40, 41, 42, 44, 45, 46, 47};
constexpr unsigned kRc[] = {_RC_NEAR, _RC_UP, _RC_DOWN, _RC_CHOP};

int DrawText(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 1;
    case 2: return 2 + int(rng() % 4);
    case 3: return 256 + int(rng() % 40); // a length a byte does not hold (255, 256, 257 ...)
    default: return 2 + int(rng() % 40);
    }
}

Case Draw(uint32_t seed)
{
    std::mt19937 rng(seed);
    Case c;
    for (int &n : c.name) n = DrawText(rng);
    c.channel = rng() % 6 != 0;
    switch (rng() % 8) {
    case 0: c.count = 0; break;
    case 1: c.count = 1; break;
    case 2: c.count = -int32_t(1 + rng() % 3); break;
    case 3: c.count = rng() % 2 ? 0x12492492 : 0x20000000; break; // n * 14 + 4 carries at the add / at the multiply
    default: c.count = int32_t(2 + rng() % (kMaxKeys - 1)); break;
    }
    if (rng() % 4 == 0) c.swapAt = 1 + rng() % 6;
    for (unsigned i = 0; i < kMaxKeys; ++i) {
        c.time[i] = rng() % 3 ? blfx::DrawBits(rng, 3) : Drawn(blfx::Bits(float(int(rng() % 140000) - 70000) / 2.0f));
        c.word[i] = Drawn(rng());
        c.text[i] = rng() % 5 ? DrawText(rng) : 0;
    }
    for (uint32_t &f : c.floats) f = blfx::DrawBits(rng, 3);
    c.id38 = Drawn(rng()), c.kind48 = Drawn(rng()), c.bit53 = Drawn(rng()), c.bit54 = Drawn(rng());
    c.flag = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : uint8_t(rng());
    switch (rng() % 5) {
    case 0: c.targets = -int32_t(1 + rng() % 4); break;
    case 1: c.targets = 0; break;
    default: c.targets = int32_t(1 + rng() % kTargets); break;
    }
    if (c.targets > 0 && c.channel && c.count > 6 && c.count <= int32_t(kMaxKeys)) c.count = 2 + c.count % 5; // blocks
    if (c.channel && c.count >= 2 && c.count <= int32_t(kMaxKeys) && rng() % 4 == 0)
        c.moveKeysAt = 1 + rng() % unsigned(c.count - 1);
    // (the sink is called only by a channel too long: null only where no channel is built)
    c.sink = c.targets > 0 || rng() % 4 != 0;
    if (rng() % (c.targets > 0 ? 3 : 4) == 0) c.throwAt = 1 + rng() % (c.targets > 0 ? rng() % 2 ? 110 : 300 : 34);
    if (rng() % 6 == 0) c.failAt = 1 + int(rng() % (c.targets > 0 ? 20 : 8));
    DrawTargets(rng, c);
    DrawKeys(rng, c);
    const bool smallEvents = c.channel && c.count == 0;
    if (rng() % (smallEvents ? 2 : 6) == 0) {
        // null only where the body stores it without writing through it: the events array of no keys, the records
        const int events = 2 + (c.name[0] ? 1 : 0) + (c.name[1] ? 1 : 0);
        const int keys = c.channel && c.count > 0 && c.count <= int32_t(kMaxKeys) ? c.count : 0;
        if (smallEvents && rng() % 2) c.nullAt = events;
        else if (c.targets == 0) c.nullAt = (c.channel ? events + 1 : events) + keys;
    }
    c.mode = rng() % std::size(blfx::kModes);
    c.sseRc = rng() % 3 ? blfx::kModes[c.mode].rc : kRc[rng() % 4];
    c.fill = rng() % 4 ? uint8_t(0xa1 + rng() % 0x5c) : 0;
    if (rng() % 2 == 0) { // (drawn last: the other cases stay as they were)
        DrawLists(rng, c);
        // (a quarter with the x87 in any rounding and SSE's to nearest, down or toward zero: the key-by-key unwrap's
        // turns of 615, -614 and -254, whose fractions times 360 (255.0000143, -254.000001, -254.0000224 when
        // rounded down) round to either side of the 8.7 range's ends, or onto them)
        if (rng() % 4 == 0) c.mode = 4 + rng() % 4, c.sseRc = rng() % 2 ? _RC_NEAR : kRc[2 + rng() % 2];
        if (rng() % 2 == 0) DrawDirected(rng, c);
    }
    // (a quarter of the chains: slot 47's second answer another count, as BuildChains stores and walks it)
    for (ChainDraw &ch : c.chain)
        if (rng() % 4 == 0) ch.twice = true, ch.second = int32_t(rng() % 4);
    return c;
}

// ---- the source's answers ----
const Case *gCase = nullptr;
const char *gNames[2];
const char *gTexts[kMaxKeys];
unsigned gChannelAsks = 0;

uint32_t AnswerChannel(unsigned, const uint32_t *)
{
    if (!gCase->channel) return 0;
    ++gChannelAsks;
    return P(&gFakes[gCase->swapAt && gChannelAsks >= gCase->swapAt ? kSwapFake : kChannelFake]);
}
// key i of the first channel is key fake i % 4 answering for index i; the second channel's key i answers for i + 1
// The keys' base before it was moved (gArea from then on), or null.
const uint8_t *gMovedFrom = nullptr;
uint32_t KeyAt(Fake *self, unsigned, const uint32_t *a)
{
    if (gCase->moveKeysAt && a[0] == gCase->moveKeysAt && !gMovedFrom) {
        Ev(evMutate);
        gMovedFrom = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x4c)));
        PutP(gObj + 0x4c, gArea);
    }
    const uint32_t index = (a[0] + (self == &gFakes[kSwapFake] ? 1 : 0)) % kMaxKeys;
    Fake &key = gFakes[kFirstKeyFake + a[0] % kKeyFakes];
    key.word[0] = index;
    return P(&key);
}
uint32_t KeyTime(Fake *self, unsigned, const uint32_t *) { return gCase->time[self->word[0]]; }
uint32_t KeyWord(Fake *self, unsigned, const uint32_t *) { return gCase->word[self->word[0]]; }
uint32_t KeyText(Fake *self, unsigned, const uint32_t *) { return P(gTexts[self->word[0]]); }

std::string TextOf(int lengthPlusOne, uint32_t salt)
{
    std::string s;
    for (int i = 0; i + 1 < lengthPlusOne; ++i) s.push_back(char('a' + (salt + i * 7) % 26));
    return s;
}

// The scripted objects: target t's channel j is channel (4t + j) % 8, its chain c chain (t + c) % 4; chain h's IK
// target q is IK target (h + q) % 4.
uint32_t AnswerTarget(unsigned, const uint32_t *a) { return P(&gObjs[kFirstTarget + a[0] % kTargets]); }
uint32_t TargetChannelAt(Obj *self, unsigned, const uint32_t *a)
{
    return P(&gObjs[kFirstChannel + ((ObjIndex(self) - kFirstTarget) * 4 + a[0]) % kChannels]);
}
uint32_t TargetChainAt(Obj *self, unsigned, const uint32_t *a)
{
    return P(&gObjs[kFirstChain + (ObjIndex(self) - kFirstTarget + a[0]) % kChains]);
}
uint32_t ChainIKTargetAt(Obj *self, unsigned, const uint32_t *a)
{
    return P(&gObjs[kFirstIKTarget + (ObjIndex(self) - kFirstChain + a[0]) % kIKTargets]);
}
// A chain's IK target count (slot 47): the drawn count, or from the second ask on a second count when drawn.
uint32_t ChainTargetCount(Obj *self, unsigned, const uint32_t *)
{
    const ChainDraw &d = gCase->chain[ObjIndex(self) - kFirstChain];
    return uint32_t(d.twice && self->calls[47] >= 2 ? d.second : d.targets);
}
// A channel's QueryInterface (P5): channel k's uniform frames (kx::gFrames[k], counted on its virtual base) or its own
// keys face (kx::gChannelKeys[k]) when drawn, else 0 with the out word untouched (al the answer, junk above).
uint32_t ChannelQuery(Obj *self, unsigned, const uint32_t *a)
{
    const unsigned k = ObjIndex(self) - kFirstChannel;
    const KeysDraw &d = gCase->keys[k];
    if (a[0] == kx::kIIDFrames) {
        ++kx::gHit[d.frames ? kx::hFramesYes : kx::hFramesNo];
        if (!d.frames) return 0x5c00;
        ++kx::gFrames[k].base.refs;
        PutP(Ptr(a[1]), &kx::gFrames[k]);
        return 0x5c01;
    }
    if (a[0] == kx::kIIDKeys) {
        ++kx::gHit[d.own ? kx::hKeysYes : kx::hKeysNo];
        if (!d.own) return 0x5c00;
        ++kx::gChannelKeys[k].refs;
        PutP(Ptr(a[1]), &kx::gChannelKeys[k]);
        return 0x5c01;
    }
    return 0x5c00;
}
// Both sides: the keys stand-ins as the case draws them, the director's slot 3 the made keys.
void LayKeys(const Case &c)
{
    kx::StartKeys();
    kx::gKeysThrowAt = c.keysThrowAt;
    for (unsigned i = 0; i < kx::kTargetsK; ++i) kx::gTargetsK[i].comps = c.comps[i];
    for (unsigned k = 0; k < kChannels; ++k) {
        const KeysDraw &d = c.keys[k];
        kx::Frames &f = kx::gFrames[k];
        f.count = d.count, f.step = d.step, f.base.type = d.type;
        for (unsigned j = 0; j < kx::kMaxFrames; ++j) {
            f.frame[j].target = &kx::gTargetsK[k];
            f.frame[j].flag = d.flag[j];
            std::memcpy(f.frame[j].value, d.value[j], sizeof(d.value[j]));
        }
        kx::Keys &own = kx::gChannelKeys[k];
        own.target = &kx::gTargetsK[8 + k % 4], own.word53 = d.word53;
    }
    for (unsigned i = 0; i < kx::kPool; ++i)
        kx::gPool[i].answers = c.poolAnswers[i], kx::gPool[i].word53 = c.poolWord53[i],
        kx::gPool[i].word28 = c.poolWord28[i];
    kx::gNoKeyCount = !c.lists;
    for (unsigned k = 0; k < 2; ++k)
        for (unsigned comp = 0; comp < 2; ++comp) {
            kx::gChannelKeys[k].n[comp] = c.rowsN[k][comp];
            std::memcpy(kx::gChannelKeys[k].k[comp], c.rows[k][comp], sizeof(c.rows[k][comp]));
        }
    kx::gMadeTarget = &kx::gTargetsK[12];
    svcfx::gObjs[0].Set(3, "ddx", 0, &kx::MadeKeys);
}
const char *ShortText(int n, uint32_t salt) { return n ? PutText(TextOf(n, salt)) : nullptr; }

void LayObjs(const Case &c, uint32_t seed)
{
    StartObjs();
    LayKeys(c);
    gFakes[kSecondaryFake].Set(17, "", P(ShortText(c.sourceName, seed + 0x51)));
    SetSource(21, 1, 0, &AnswerTarget);
    for (unsigned t = 0; t < kTargets; ++t) {
        const TargetDraw &d = c.target[t];
        Obj &o = gObjs[kFirstTarget + t];
        o.Set(13, "d", 0, &TargetChannelAt);
        o.Set(21, "d", 0, &TargetChainAt);
        o.Set(27, "", P(ShortText(d.name, seed + 0x100 + t)));
        o.Set(28, "", d.kind);
        o.Set(31, "", uint32_t(d.channels));
        o.Set(36, "", uint32_t(d.chains));
    }
    for (unsigned k = 0; k < kChannels; ++k) {
        const ChannelDraw &d = c.channelDraw[k];
        Obj &o = gObjs[kFirstChannel + k];
        o.Set(0, "dp", 0, &ChannelQuery);
        o.Set(19, "", P(ShortText(d.name, seed + 0x200 + k)));
        o.Set(21, "", d.word21);
        o.SetFloat(26, d.duration);
        o.Set(27, "", d.bit27), o.Set(28, "", d.bit28);
        o.Set(16, "", d.a), o.Set(15, "", d.b), o.Set(24, "", d.c);
        gKeepWord[kFirstChannel + k] = d.keep;
    }
    for (unsigned h = 0; h < kChains; ++h) {
        const ChainDraw &d = c.chain[h];
        Obj &o = gObjs[kFirstChain + h];
        for (unsigned s = 0; s < 9; ++s) o.Set(26 + s, "", P(ShortText(d.names[s], seed + 0x300 + 16 * h + s)));
        o.Set(24, "d", 0, &ChainIKTargetAt);
        o.Set(43, "", d.word43);
        o.Set(45, "", d.held ? P(gCounted[kHeldFakes[d.held - 1] - kFirstCountedFake]) : 0);
        o.Set(47, "", uint32_t(d.targets), &ChainTargetCount);
    }
    for (unsigned q = 0; q < kIKTargets; ++q) {
        const IKDraw &d = c.ik[q];
        Obj &o = gObjs[kFirstIKTarget + q];
        o.Set(15, "", d.word15), o.Set(23, "", d.word23);
        constexpr unsigned kNameSlots[] = {16, 18, 19, 20, 21};
        for (unsigned s = 0; s < 5; ++s) o.Set(kNameSlots[s], "", P(ShortText(d.names[s], seed + 0x400 + 8 * q + s)));
    }
}

void Lay(const Case &c, uint32_t seed)
{
    gCase = &c;
    gChannelAsks = 0;
    gMovedFrom = nullptr;
    StartSource();
    for (int i = 0; i < 2; ++i) gNames[i] = c.name[i] ? PutText(TextOf(c.name[i], seed + i)) : nullptr;
    for (unsigned i = 0; i < kMaxKeys; ++i) gTexts[i] = c.text[i] ? PutText(TextOf(c.text[i], seed + 3 * i)) : nullptr;
    SetSource(17, 0, 0, &AnswerChannel);
    SetSource(33, 0, P(gNames[0]));
    SetSource(34, 0, P(gNames[1]));
    for (unsigned i = 0; i < 10; ++i) SetSourceFloat(kFloatSlots[i], c.floats[i]);
    SetSource(38, 0, c.id38), SetSource(48, 0, c.kind48), SetSource(53, 0, c.bit53), SetSource(54, 0, c.bit54);
    SetSource(51, 0, uint32_t(c.targets));
    for (unsigned f : {kChannelFake, kSwapFake}) {
        gFakes[f].Set(13, "", uint32_t(c.count));
        gFakes[f].Set(7, "d", 0, &KeyAt);
    }
    for (unsigned k = 0; k < kKeyFakes; ++k) {
        Fake &key = gFakes[kFirstKeyFake + k];
        key.SetFloat(11, 0.0f);
        key.handler[11] = &KeyTime;
        key.Set(12, "", 0, &KeyWord);
        key.Set(13, "", 0, &KeyText);
    }
    gFakes[kSinkFake].Set(4, "t");
    // the object: drawn filler, the face's vtable the copy
    std::mt19937 fill(seed ^ 0x0b1ec7);
    for (uint32_t off = 0; off < sizeof(gObj); off += 4) Put(gObj + off, Drawn(fill()));
    PutP(gObj + 0x2c, gFaceCopy);
    PutP(gObj, gPrimaryVt);
    std::memset(gArea, 0, sizeof(gArea));
    LayObjs(c, seed);
    gThrowAt = c.throwAt, gFailAt = c.failAt, gNullAt = c.nullAt, gFill = c.fill;
}

// ---- the dump ----
void DumpBytes(Blob &b, const uint8_t *p, size_t n)
{
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, p + i, n - i < 4 ? n - i : 4);
        b.push_back(w);
    }
}
bool InBlock(const void *p) { return p && BlockIndex(p) >= 0; }
// A block from operator new whole (its size, then its bytes), or a mark when the word is no block of this run.
void DumpBlock(Blob &b, const void *p)
{
    if (!InBlock(p)) {
        b.push_back(0xb10c0000u);
        return;
    }
    const size_t n = BlockSize(p);
    b.push_back(uint32_t(n));
    DumpBytes(b, static_cast<const uint8_t *>(p), n);
}

// A packed record of `size` bytes: the words at `pointers` as records, then every byte (those words zeroed).
void DumpRecord(Blob &b, const uint8_t *p, uint32_t size, std::initializer_list<uint32_t> pointers)
{
    uint8_t copy[0x50];
    std::memcpy(copy, p, size);
    for (uint32_t off : pointers) {
        // a channel head's vtable word that is our compiler's v6 table is recorded as the image's (KeyVtWord, lane
        // 261123a: PlaceVTable now constructs a real cSharedChannelCubicKeysConstProxy4)
        b.push_back(Rec(KeyVtWord(Load<uint32_t>(p + off))));
        std::memset(copy + off, 0, 4);
    }
    DumpBytes(b, copy, size);
}
// Each whole record of `stride` bytes in the block at `p` (its size first), then `each` on it.
template <class F> void DumpArray(Blob &b, const void *p, uint32_t stride, std::initializer_list<uint32_t> pointers,
                                  F &&each)
{
    if (!InBlock(p)) {
        b.push_back(0xb10c0000u);
        return;
    }
    const size_t size = BlockSize(p);
    b.push_back(uint32_t(size));
    for (size_t at = 0; at + stride <= size; at += stride) {
        const uint8_t *const r = static_cast<const uint8_t *>(p) + at;
        DumpRecord(b, r, stride, pointers);
        each(r);
    }
}
// The records (0x1c), each with its name, channel heads (0x18, each with its name), chains (0x46) and their IK targets
// (0x2b).
void DumpRecords(Blob &b)
{
    DumpArray(b, Ptr(Word(gObj + 0x48)), 0x1c, {0, 4, 0x10, 0x14, 0x18}, [&b](const uint8_t *record) {
        DumpBlock(b, Ptr(Load<uint32_t>(record + 0x18)));
        DumpArray(b, Ptr(Load<uint32_t>(record + 0x10)), 0x18, {0, 4, 0xc, 0x14},
                  [&b](const uint8_t *head) {
                      DumpBlock(b, Ptr(Load<uint32_t>(head + 0xc)));
                      // the components' array (8 bytes each: the word, the keys' array)
                      DumpArray(b, Ptr(Load<uint32_t>(head + 0x14)), 8, {4}, [&b](const uint8_t *comp) {
                          DumpBlock(b, Ptr(Load<uint32_t>(comp + 4)));
                      });
                  });
        DumpArray(b, Ptr(Load<uint32_t>(record + 0x14)), 0x46, {0, 4, 0x16, 0x42}, [&b](const uint8_t *chain) {
            DumpArray(b, Ptr(Load<uint32_t>(chain + 0x42)), 0x2b, {0, 4}, [](const uint8_t *) {});
        });
    });
}

void Dump(Blob &b, const Case &c)
{
    const uint8_t *const header = static_cast<const uint8_t *>(Ptr(Word(gObj + 0x44)));
    b.push_back(Rec(Word(gObj + 0x44))), b.push_back(Rec(Word(gObj + 0x48))), b.push_back(Rec(Word(gObj + 0x4c)));
    if (InBlock(header)) {
        for (uint32_t off = 0; off < 0x40; off += 4)
            b.push_back(off >= 0xc && off <= 0x18 ? Rec(Word(header + off)) : Word(header + off));
        const uint8_t *const name = static_cast<const uint8_t *>(Ptr(Word(header + 0x14)));
        const uint8_t *const name2 = static_cast<const uint8_t *>(Ptr(Word(header + 0x18)));
        // the copies whole (their blocks: the bytes past a missing NUL are the fill)
        DumpBlock(b, name), DumpBlock(b, name2);
    }
    const auto dumpKey = [&b](const uint8_t *key) {
        b.push_back(Rec(Word(key))), b.push_back(Word(key + 4)), b.push_back(Load<uint16_t>(key + 8));
        const uint32_t text = Word(key + 0xa);
        b.push_back(Rec(text));
        DumpBlock(b, Ptr(text));
    };
    // the keys' block (where the base was before a move, if it moved)
    const uint8_t *const keys = gMovedFrom ? gMovedFrom : static_cast<const uint8_t *>(Ptr(Word(gObj + 0x4c)));
    if (InBlock(keys - 4)) {
        // the block's size and cookie, then each whole key in it (the keys tile it): the vtable and text as records
        const size_t size = BlockSize(keys - 4);
        b.push_back(uint32_t(size)), b.push_back(Word(keys - 4));
        for (size_t at = 4; at + 0xe <= size; at += 0xe) dumpKey(keys - 4 + at);
    }
    // the keys written after the move (the base gArea)
    if (gMovedFrom)
        for (int32_t i = 0; i < c.count && i < int32_t(kMaxKeys); ++i) dumpKey(gArea + i * 0xe);
    DumpRecords(b);
    // the counts of every scripted object and of the chains' counted objects
    for (const Obj &o : gObjs) b.push_back(uint32_t(o.refs));
    for (unsigned f : kHeldFakes) b.push_back(uint32_t(gFakes[f].refs));
    kx::DumpKeys(b);
}

const char *const kPaths[] = {
    "name null",         "name empty",         "name over 255",     "second name null",   "second name set",
    "no channel",        "no keys",            "one key",           "many keys",          "key count saturates",
    "channel swapped",   "key text null",      "key time NaN",      "key time huge",      "flag 0",
    "flag 1",            "flag other",         "targets 0",         "targets negative",   "source threw",
    "allocation threw",  "events null",        "records null",      "returned",           "x87 precision 24",
    "x87 precision 53",  "sse rc differs",     "blocks filled",     "targets positive",   "channel kept",
    "channel refused",   "channel head built", "channel too long",  "channels negative",  "chains built",
    "chain held",        "chain held null",    "IK targets built",  "chain count huge",   "IK count huge",
    "keys moved",        "source name null",
    // P5 (kx::Hit's order, from 42)
    "frames answered",   "frames refused",     "quaternion frames", "other frames",       "no frames",
    "keys erased",       "keys face refused",  "key count asked",   "components negative", "components 0",
    "keys made",         "keys step threw",    "tangents set",      "keys face answered", "key copied",
    "key resampled",     "made keys' flag asked",
    // P6-P8: the components the original wrote (from kFirstListPath)
    "class 0",           "class 1",            "class 3",           "class 4",            "no key stored",
    "one key stored",    "keys flag stored",
    "mode 1 stored",     "mode 2 stored",      "mode 1 floats",     "mode 2 floats",      "key inserted",
    "over 255 keys stored", "IK count changed",
};
constexpr unsigned kFirstKeysPath = 42, kFirstListPath = kFirstKeysPath + kx::hHits;
static_assert(std::size(kPaths) == kFirstListPath + 14);

// Each whole record of `stride` bytes in the block at `p` (none when it is no block).
template <class F> void EachRecord(const void *p, uint32_t stride, F &&each)
{
    const size_t size = InBlock(p) ? BlockSize(p) : 0;
    for (size_t at = 0; at + stride <= size; at += stride) each(static_cast<const uint8_t *>(p) + at);
}
// The components written (their keys' array a block of this run): class, count and flag.
template <class PathSet> void SeenComponents(const Case &c, PathSet &paths)
{
    // (more keys stored in mode 1 than either channel's list of that component drew: the unwrap inserted one)
    int32_t most[2] = {};
    for (const auto &channel : c.rowsN)
        for (unsigned i = 0; i < 2; ++i) most[i] = channel[i] > most[i] ? channel[i] : most[i];
    EachRecord(Ptr(Word(gObj + 0x48)), 0x1c, [&paths, &most](const uint8_t *record) {
        EachRecord(Ptr(Load<uint32_t>(record + 0x10)), 0x18, [&paths, &most](const uint8_t *head) {
            unsigned i = 0;
            EachRecord(Ptr(Load<uint32_t>(head + 0x14)), 8, [&paths, &most, &i](const uint8_t *comp) {
                const uint32_t word = Load<uint32_t>(comp);
                if (InBlock(Ptr(Load<uint32_t>(comp + 4)))) {
                    const uint32_t cls = word >> 18 & 7, mode = word >> 16 & 3;
                    if (cls <= 1 || cls == 3 || cls == 4) paths.Hit(kFirstListPath + (cls <= 1 ? cls : cls - 1));
                    if ((word & 0xffff) <= 1) paths.Hit(kFirstListPath + 4 + (word & 0xffff));
                    if (word >> 21 & 1) paths.Hit(kFirstListPath + 6);
                    if (mode == 1 || mode == 2) paths.Hit(kFirstListPath + 6 + mode + (cls == 4 ? 2 : 0));
                    if (mode == 1 && i < 2 && int32_t(word & 0xffff) > most[i]) paths.Hit(kFirstListPath + 11);
                    if ((word & 0xffff) > 255) paths.Hit(kFirstListPath + 12);
                }
                ++i;
            });
        });
    });
}

// The target paths the original's side went through (its calls per slot).
template <class PathSet> void SeenPaths(const Case &c, PathSet &paths)
{
    if (c.targets > 0) paths.Hit(28);
    bool queried = false;
    for (unsigned k = 0; k < kChannels; ++k) {
        if (gObjs[kFirstChannel + k].calls[0]) paths.Hit(31), queried = true;
        if (gKeepAsked[kFirstChannel + k]) paths.Hit((gKeepWord[kFirstChannel + k] & 0xff) == 0 ? 29 : 30);
    }
    for (unsigned t = 0; t < kTargets; ++t) {
        const Obj &o = gObjs[kFirstTarget + t];
        if (o.calls[31] && c.target[t].channels < 0) paths.Hit(33);
        // a chain count whose array size saturates (asked, with no other throw: no channel kept, none drawn)
        if (o.calls[36] && c.target[t].chains < 0 && !queried && !c.throwAt && !c.failAt &&
            !(c.flag && c.target[t].channels < 0))
            paths.Hit(38);
    }
    if (gSprintfs) paths.Hit(32);
    for (unsigned h = 0; h < kChains; ++h) {
        const Obj &o = gObjs[kFirstChain + h];
        if (!o.calls[47]) continue;
        paths.Hit(34);
        if (o.calls[45]) paths.Hit(c.chain[h].held ? 35 : 36);
        if (o.calls[47] >= 2 && c.chain[h].targets < 0) paths.Hit(39);
        if (o.calls[47] >= 2 && c.chain[h].twice && c.chain[h].second != c.chain[h].targets)
            paths.Hit(kFirstListPath + 13);
    }
    for (unsigned q = 0; q < kIKTargets; ++q)
        if (gObjs[kFirstIKTarget + q].calls[15]) paths.Hit(37);
    if (gMovedFrom) paths.Hit(40);
    if (!c.sourceName && gSprintfs) paths.Hit(41);
    for (unsigned h = 0; h < kx::hHits; ++h)
        if (kx::gHit[h]) paths.Hit(kFirstKeysPath + h);
}

// ---- the test ----
DIFF_TEST(anim_res_build, 0xa12640)
{
    using BuildFn = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t);
    void *const fns[2] = {reinterpret_cast<void *>(ctx.Original<BuildFn>(kBuild)),
                          anfx::Addr(&RA::BuildFromSource)};
    arfx::Scope scope;
    // (the directed lists of over 255 keys: the harness's own vectors must not grow inside the recorded window, where
    // the old buffer's delete is recorded on one side only)
    svcfx::gRanges.reserve(2048), svcfx::gEv.reserve(1 << 18);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &BuildSprintf);
    struct FillReset {
        ~FillReset() { arfx::gFill = 0; } // the other anim_res tests expect zeroed blocks
    } fillReset;
    // the channel types' table (filled on first use, each type asking the director: its allocations and calls are not
    // the cases')
    Start();
    SetServices();
    nGZSceneDBAnim::FillChannelTypeTable();
    void *const *const image = GameAddress<void *>(0xe66470);
    anfx::Paths<std::size(kPaths)> paths{kPaths};
    for (uint32_t seed = 0; seed < 10000; ++seed) {
        const Case c = Draw(seed);
        Blob out[2];
        const blfx::FpMode &mode = blfx::kModes[c.mode];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            for (unsigned i = 0; i < kFaceSlots; ++i) gFaceCopy[i] = image[i];
            gFaceCopy[kBuildSlot] = fns[side];
            Lay(c, seed);
            Blob &b = out[side];
            uint32_t r = 0;
            {
                difftest::X87Precision pc(mode.pc);
                blfx::Rounding rounding(mode.rc, c.sseRc);
                Ended(b, [&] {
                    r = evfx::Slot<uint32_t>(gObj + 0x2c, kBuildSlot, P(&gBuildSource), uint32_t(c.flag) | 0x5a5a00u,
                                             c.sink ? P(&gFakes[kSinkFake]) : 0u);
                });
            }
            b.push_back(r & 0xff);
            Dump(b, c);
            if (side == 0 && c.lists) SeenComponents(c, paths); // (before EndSide frees the blocks)
            Events(b);
            EndSide(b);
            if (side == 0) SeenPaths(c, paths);
        }
        ++ctx.cases;
        const int how = int(out[0][0]);
        // (anfx::Paths::Hit has no bounds check: only a path's index)
        if (c.name[0] <= 1 || c.name[0] > 256) paths.Hit(c.name[0] == 0 ? 0 : c.name[0] == 1 ? 1 : 2);
        paths.Hit(c.name[1] == 0 ? 3 : 4);
        if (!c.channel) paths.Hit(5);
        else if (c.count <= 0) paths.Hit(6);
        else if (c.count == 1) paths.Hit(7);
        else if (c.count <= int32_t(kMaxKeys)) paths.Hit(8);
        else paths.Hit(9);
        if (c.channel && c.swapAt && c.count > 0 && unsigned(c.count) + 1 >= c.swapAt) paths.Hit(10);
        if (c.channel && c.count > 0 && c.count <= int32_t(kMaxKeys)) {
            for (int32_t i = 0; i < c.count; ++i) {
                if (!c.text[i]) paths.Hit(11);
                if (blfx::IsNaN(c.time[i])) paths.Hit(12);
                if (std::fabs(blfx::Float(c.time[i])) >= 2147483648.0f) paths.Hit(13);
            }
        }
        paths.Hit(c.flag == 0 ? 14 : c.flag == 1 ? 15 : 16);
        if (c.targets <= 0) paths.Hit(c.targets == 0 ? 17 : 18);
        if (how == 1) paths.Hit(19);
        if (how == 2) paths.Hit(20);
        if (c.nullAt) paths.Hit(c.channel && c.count == 0 && c.nullAt == 2 + (c.name[0] ? 1 : 0) + (c.name[1] ? 1 : 0) ? 21 : 22);
        if (how == 0) paths.Hit(23);
        if (mode.pc == difftest::X87Pc::Bits24) paths.Hit(24);
        if (mode.pc == difftest::X87Pc::Bits53) paths.Hit(25);
        if (c.sseRc != mode.rc) paths.Hit(26);
        if (c.fill) paths.Hit(27);
        if (!svcfx::Same(ctx, out[0], out[1], "build", seed)) return;
    }
    paths.Check(ctx, "build");
}

} // namespace
