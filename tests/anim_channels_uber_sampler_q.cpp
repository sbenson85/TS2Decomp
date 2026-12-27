// Differential test for cChannelUberQ's rotation sampler (src/sg/cChannelUberSamplerQ.cpp, lane 261118c, row AN-2x):
// cChannelUberQ::Sample 0x9ef110. Follows the XYZ sampler's fixture (tests/anim_channels_uber_samplers.cpp).
//
// The channel is a 0x164-byte block of seeded bytes with the fields the sampler reads set per case; every object it
// reaches is a fake of this file with its own vtable (the same slot means different things on different objects). Each
// fake slot logs its id, its slot and its arguments (channel fields relative to the channel) and answers what the case
// put in the fake. A slot asked more than once answers differently each time (pointers: `alt` from the second call;
// floats: the bits moved by 0x80 per call), so a caller that passes on the wrong answer shows. raw1c_'s time slots
// write mode 2's new angles into the channel, ref20_'s keyed slot writes the angles and quat140_, as the callees do.
// The math helpers (QuatSlerp4, QuatMultiply, QuatRotate, QuatFromAxisAngle, NameCrc, the Quaternion and
// RigidTransform3 members) are the real ones: the image's on the original side, ours on ours.
//
// Each case draws an x87 control word (24, 53 or 64-bit precision, any rounding) and an SSE rounding mode, and keeps
// the control word and MXCSR the call leaves. A double-answering slot gives a float except at 53-bit precision
// (see the source's note on what is not modelled).
#include "anim_channels_fixture.h"
#include "sg/AnimChannels.h"

#include <vector>
#include <xmmintrin.h>

namespace {

using namespace nGZSceneDBAnim;
using anfx::Bits;
using anfx::Blob;
using anfx::Float;
using anfx::Paths;
using anfx::SomeFloat;

std::vector<uint32_t> gLog;
uint8_t *gChannel = nullptr;

constexpr int kSlots = 72;

struct Fake {
    void *const *vt;       // +0x00
    const int32_t *vbptr;  // +0x04  word 1 = 4: the unknown face at +8
    void *const *unkVt;    // +0x08
    uint32_t id;           // +0x0c
    void *ptr[kSlots];     // pointer answers by slot (first call)
    void *alt[kSlots];     // pointer answers by slot (later calls; null: ptr)
    uint32_t word[kSlots]; // float bits or int answers by slot
    double dbl[kSlots];    // double answers by slot
    uint32_t calls[kSlots];
    uint32_t byArg[4];     // slot 6 (int): the answer by argument
    bool accept;           // the time, keyed and query slots' answer
    bool writes;           // the time and keyed slots write their values
    bool throws37;         // slot 37 throws
    bool throwsQuery;      // slot 0 stores, then throws
    void *query;           // slot 0's *ppv
    void *rigidRet;        // slot 54 (rigid out) returns this, or the buffer when null
    uint32_t rigid[7];     // slot 54's transform
    uint32_t quat[4];      // the keyed slot's rotation
    uint32_t angles[3];    // the time and keyed slots' angles
    int32_t vbtable[2];
};

void Log(uint32_t a, uint32_t b, uint32_t c = 0, uint32_t d = 0)
{
    gLog.push_back(a), gLog.push_back(b), gLog.push_back(c), gLog.push_back(d);
}
uint32_t Rel(const void *p) { return uint32_t(reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(gChannel)); }
uint32_t IdOf(const Fake *f) { return f ? f->id : 0xffffu; }

template <int S> void *__fastcall FkPtr(Fake *f, void *)
{
    Log(0x100 + S, f->id);
    return f->calls[S]++ != 0 && f->alt[S] != nullptr ? f->alt[S] : f->ptr[S];
}
template <int S> float __fastcall FkFloat(Fake *f, void *)
{
    Log(0x200 + S, f->id);
    return Float(f->word[S] + 0x80u * f->calls[S]++);
}
template <int S> double __fastcall FkDouble(Fake *f, void *)
{
    Log(0x300 + S, f->id);
    if (S == 37 && f->throws37) throw 37;
    return f->dbl[S];
}
float __fastcall FkValue(Fake *f, void *, int32_t arg)
{
    Log(0x406, f->id, uint32_t(arg));
    return Float(f->byArg[uint32_t(arg) % 4]);
}
int32_t __fastcall FkKind(Fake *f, void *)
{
    Log(0x516, f->id);
    return int32_t(f->word[22]);
}
void *__fastcall FkBone(Fake *f, void *, uint32_t crc)
{
    Log(0x534, f->id, crc);
    return f->ptr[52];
}
bool __fastcall FkKeyed(Fake *f, void *, float key, const void *field, Fake *data)
{
    Log(0x612, f->id, Bits(key), Rel(field));
    Log(0x613, IdOf(data));
    return f->accept;
}
bool __fastcall FkKeyedQ(Fake *f, void *, float key, const void *field, float *angles, float *quat)
{
    Log(0x611, f->id, Bits(key), Rel(field));
    Log(0x6110, Rel(angles), Rel(quat));
    if (f->writes) std::memcpy(angles, f->angles, sizeof(f->angles)), std::memcpy(quat, f->quat, sizeof(f->quat));
    return f->accept;
}
template <int S> bool __fastcall FkTime(Fake *f, void *, uint32_t time)
{
    Log(0xa00 + S, f->id, time);
    if (f->writes) std::memcpy(gChannel + 0x158, f->angles, sizeof(f->angles));
    return f->accept;
}
bool __fastcall FkQuery(Fake *f, void *, uint32_t riid, void **ppv)
{
    Log(0x700, f->id, riid);
    *ppv = f->query;
    if (f->throwsQuery) throw 0;
    return f->accept;
}
void *__fastcall FkRigid(Fake *f, void *, void *out)
{
    Log(0x836, f->id);
    std::memcpy(out, f->rigid, sizeof(f->rigid));
    return f->rigidRet ? f->rigidRet : out;
}
uint32_t __fastcall FkRelease(Fake *f, void *)
{
    Log(0x802, f->id);
    return 0;
}
uint32_t __fastcall FkReleaseV(uint8_t *unknown, void *)
{
    Log(0x902, reinterpret_cast<Fake *>(unknown - 8)->id);
    return 0;
}
void *const *UnknownVTable()
{
    static void *vt[3] = {nullptr, nullptr, reinterpret_cast<void *>(&FkReleaseV)};
    return vt;
}

enum : uint32_t {
    kTarget, kContext, kNode, kNode2, kRef20, kSource, kSecond, kRefC4, kRaw1c, kRef14, kRef28, kRef48, kRef64, kRef68,
    kRawA8, kRefC0, kBone, kRef8, kOwner, kHolder, kHeld, kPose, kFakes
};

// Each fake's own vtable: the slots the sampler asks of that object.
void *const *VTable(uint32_t id)
{
    static void *vt[kFakes][kSlots];
    void **t = vt[id];
    if (t[0] || t[2]) return t;
    auto set = [t](int slot, auto fn) { t[slot] = reinterpret_cast<void *>(fn); };
    set(0, &FkQuery);
    set(2, &FkRelease);
    switch (id) {
    case kTarget: set(12, &FkPtr<12>); break;
    case kContext:
        set(28, &FkPtr<28>), set(50, &FkFloat<50>), set(53, &FkPtr<53>), set(54, &FkPtr<54>), set(62, &FkFloat<62>);
        break;
    case kNode:
    case kNode2: set(52, &FkBone), set(71, &FkPtr<71>); break;
    case kRef20: set(6, &FkPtr<6>), set(17, &FkKeyedQ); break;
    case kSecond: set(37, &FkDouble<37>); break;
    case kRefC4:
    case kRef28: set(6, &FkValue); break;
    case kRaw1c: set(0, &FkTime<0>), set(1, &FkTime<1>); break;
    case kRef48: set(18, &FkKeyed); break;
    case kRefC0: set(18, &FkKeyed), set(19, &FkPtr<19>); break;
    case kRef64:
    case kRef68:
    case kPose:
    case kBone: set(54, &FkRigid); break;
    case kRawA8: set(19, &FkFloat<19>), set(22, &FkKind), set(36, &FkFloat<36>); break;
    case kRef8: set(1, &FkPtr<1>); break;
    case kOwner: set(18, &FkPtr<18>); break;
    case kHeld: set(34, &FkPtr<34>); break;
    default: break;
    }
    return t;
}

struct World {
    Fake fakes[kFakes];
    alignas(16) uint32_t nodeBuf[2][7], contextBuf[2][7], boneBuf[7];
    alignas(16) uint8_t channel[0x170];
    uint32_t out[8];
};
World gWorld;

const char *const kNames[] = {"bip01_head", "spine2", "r_hand", "", "a bone with a longer name 0123456789"};

// ---- values ----
float Value(std::mt19937 &rng)
{
    if (rng() % 4 == 0) return SomeFloat(rng);
    return float(int32_t(rng() % 4001) - 2000) / 256.0f + float(rng() % 1000) / 7919.0f;
}
uint32_t NaNBits(std::mt19937 &rng, uint32_t shared)
{
    const uint32_t payload = shared ? shared : (rng() & 0x3fffffu);
    return (rng() % 2 ? 0x80000000u : 0u) | 0x7fc00000u | payload;
}
// A rotation: usually a unit quaternion, sometimes drawn floats, sometimes a unit axis among zeros of either sign (so the
// sign of a zero, e.g. of a blend weight of -0, can reach the result).
void Quat(std::mt19937 &rng, uint32_t *q)
{
    float v[4];
    if (rng() % 6 == 0) {
        for (float &c : v) c = rng() % 2 ? -0.0f : 0.0f;
        v[rng() % 4] = rng() % 2 ? -1.0f : 1.0f;
    } else if (rng() % 10 == 0) {
        for (float &c : v) c = Value(rng);
    } else {
        float n = 0.0f;
        for (float &c : v) c = float(int32_t(rng() % 2001) - 1000) / 1000.0f, n += c * c;
        n = n > 0.0f ? 1.0f / std::sqrt(n) : 1.0f;
        for (float &c : v) c *= n;
    }
    for (int k = 0; k < 4; ++k) q[k] = Bits(v[k]);
}
void Rigid(std::mt19937 &rng, uint32_t *r)
{
    for (int k = 0; k < 3; ++k) r[k] = Bits(Value(rng));
    Quat(rng, r + 3);
}
double Wide(std::mt19937 &rng, bool pc53)
{
    if (pc53 && rng() % 3 == 0) {
        const double d = double(Value(rng));
        return d * (1.0 + double(rng() % 0xfffff + 1) / 4503599627370496.0 * 4096.0);
    }
    return double(Value(rng));
}

// ---- the case ----
enum AngleKind : uint8_t { aEqual, aZeros, aNaN, aDifferent, aSpecial, aKinds };

struct Case {
    int32_t mode;
    bool target, context, ref14, raw1c, timeAccept, nodeNull, accept20, refC0, boneNull, ref8, holderNull, qiAccept;
    bool qiStores, pose, boneOwnBuffer, secondSource, ref48, accept48, flag8c, flagC, placement, rawA8, flagAC, flagAD;
    bool throws37, throwsQuery, throwsHolder;
    int32_t axis, index90, kindA8, i154;
    AngleKind angles[3];
    unsigned nanPick;  // 0 none, 1 the angle pair, 2 a tie in the angle pair
    unsigned b0Kind;   // quatB0_: 0 w exactly 1, 1 drawn, 2 w a NaN
    unsigned curve;    // ref28_'s curve: 0 below 0, 1 in [0, 1], 2 above 1, 3 NaN, 4 -0, 5 drawn
};

Case Draw(std::mt19937 &rng)
{
    static const int32_t modes[] = {1, 5, 9, 9, 2, 2, 2, 2, 7, 7, 7, 4, 4, 4, 4, 6, 6, 6, 6, 6, 3, 8, 0, 10, -4};
    Case c{};
    c.mode = modes[rng() % std::size(modes)];
    c.target = rng() % 30 != 0;
    c.context = c.mode == 4 || c.mode == 6 || c.mode == 7 || rng() % 4 != 0;
    c.ref14 = rng() % 5 != 0;
    c.raw1c = rng() % 8 != 0;
    c.timeAccept = rng() % 6 != 0;
    c.nodeNull = rng() % 8 == 0;
    c.accept20 = rng() % 7 != 0;
    c.refC0 = rng() % 3 != 0;
    c.boneNull = rng() % 12 == 0;
    c.ref8 = rng() % 12 != 0;
    c.holderNull = rng() % 12 == 0;
    c.qiAccept = rng() % 8 != 0;
    c.qiStores = rng() % 2;
    c.pose = rng() % 4 != 0;
    c.boneOwnBuffer = rng() % 2;
    c.secondSource = rng() % 4 != 0;
    c.ref48 = rng() % 4 != 0;
    c.accept48 = rng() % 3 != 0;
    c.flag8c = rng() % 3 == 0;
    c.flagC = rng() % 2;
    c.placement = rng() % 3 == 0;
    c.rawA8 = rng() % 3 == 0;
    c.flagAC = rng() % 3 == 0;
    c.flagAD = rng() % 2;
    c.throws37 = rng() % 25 == 0;
    c.throwsQuery = rng() % 40 == 0;
    c.throwsHolder = rng() % 30 == 0;
    c.axis = rng() % 4 == 0 ? 3 : (rng() % 6 == 0 ? int32_t(4 + rng() % 3) - 6 * int32_t(rng() % 2) : int32_t(rng() % 3));
    c.index90 = int32_t(rng() % 4);
    c.kindA8 = rng() % 2 ? 1 : int32_t(rng() % 4);
    static const int32_t i154s[] = {0, 4, 5, 6, 100, -1, 5, 3};
    c.i154 = i154s[rng() % std::size(i154s)];
    for (AngleKind &a : c.angles) a = AngleKind(rng() % aKinds);
    c.nanPick = rng() % 6 == 0 ? 1 + rng() % 2 : 0;
    c.b0Kind = rng() % 3;
    c.curve = rng() % 6;
    return c;
}

void InitFake(Fake &f, uint32_t id, std::mt19937 &rng)
{
    std::memset(&f, 0, sizeof(f));
    f.vt = VTable(id);
    f.vbtable[0] = 0;
    f.vbtable[1] = 4;
    f.vbptr = f.vbtable;
    f.unkVt = UnknownVTable();
    f.id = 0xf00 + id;
    for (uint32_t &w : f.word) w = Bits(Value(rng));
    for (uint32_t &w : f.byArg) w = Bits(Value(rng));
    f.writes = rng() % 6 != 0;
    Rigid(rng, f.rigid);
    Quat(rng, f.quat);
    for (uint32_t &w : f.angles) w = Bits(Value(rng));
}

// An angle pair (old, new) of the given kind.
void Angles(std::mt19937 &rng, AngleKind kind, uint32_t &old, uint32_t &now)
{
    const auto ordinary = [&rng] { return Bits(float(int32_t(rng() % 20001) - 10000) / 1000.0f); };
    switch (kind) {
    case aEqual: old = now = ordinary(); break;
    case aZeros: old = rng() % 2 ? 0x80000000u : 0u, now = old ^ 0x80000000u; break;
    case aNaN:
        now = NaNBits(rng, 0);
        old = rng() % 3 == 0 ? now : rng() % 2 ? NaNBits(rng, 0) : ordinary();
        break;
    case aDifferent: old = ordinary(), now = ordinary(); break;
    default: old = ordinary(), now = Bits(SomeFloat(rng)); break;
    }
}

// Builds the world of one side from the case and its seed (the same on both sides).
void Build(const Case &c, uint32_t seed, bool pc53)
{
    World &w = gWorld;
    std::mt19937 rng(seed * 7 + 1);
    for (uint32_t i = 0; i < kFakes; ++i) InitFake(w.fakes[i], i, rng);
    Fake *const f = w.fakes;
    for (auto &buf : w.nodeBuf) Rigid(rng, buf);
    for (auto &buf : w.contextBuf) Rigid(rng, buf);
    Rigid(rng, w.boneBuf);
    for (size_t i = 0; i < sizeof(w.channel); i += 4) anfx::Put(w.channel + i, uint32_t(rng()));
    for (uint32_t &v : w.out) v = uint32_t(rng());

    f[kTarget].ptr[12] = c.context ? &f[kContext] : nullptr;
    f[kContext].ptr[28] = c.nodeNull ? nullptr : &f[kNode];
    f[kContext].alt[28] = &f[kNode2];
    f[kContext].ptr[53] = w.contextBuf[0];
    f[kContext].ptr[54] = w.contextBuf[1];
    f[kNode].ptr[71] = w.nodeBuf[0];
    f[kNode2].ptr[71] = w.nodeBuf[1];
    f[kNode].ptr[52] = c.boneNull ? nullptr : &f[kBone];
    f[kNode2].ptr[52] = &f[kBone];
    f[kBone].rigidRet = c.boneOwnBuffer ? w.boneBuf : nullptr;
    f[kRef20].accept = c.accept20;
    f[kRef20].ptr[6] = &f[kSource];
    f[kSource].query = c.secondSource ? &f[kSecond] : nullptr;
    f[kSource].accept = rng() % 2;
    f[kSource].throwsQuery = c.throwsQuery;
    f[kSecond].throws37 = c.throws37;
    f[kRaw1c].accept = c.timeAccept;
    f[kRef48].accept = c.accept48;
    f[kRefC0].accept = rng() % 2;
    f[kRefC0].ptr[19] = const_cast<char *>(kNames[rng() % std::size(kNames)]);
    f[kRef8].ptr[1] = &f[kOwner];
    f[kOwner].ptr[18] = c.holderNull ? nullptr : &f[kHolder];
    f[kHolder].accept = c.qiAccept;
    f[kHolder].query = c.qiAccept || c.qiStores ? &f[kHeld] : nullptr;
    f[kHolder].throwsQuery = c.throwsHolder;
    f[kHeld].ptr[34] = c.pose ? &f[kPose] : nullptr;
    f[kRawA8].word[22] = uint32_t(c.kindA8);
    for (uint32_t i = 0; i < kFakes; ++i) f[i].dbl[37] = Wide(rng, pc53);
    // Some angles of 0 (either sign): no turn.
    if (rng() % 5 == 0) f[kContext].word[50] = rng() % 2 ? 0x80000000u : 0u, f[kSecond].dbl[37] = rng() % 2 ? -0.0 : 0.0;
    if (rng() % 6 == 0) f[kRawA8].word[19] = f[kRawA8].word[36] = rng() % 2 ? 0x80000000u : 0u;
    // ref28_'s curve, the blend's weight.
    static const uint32_t kCurves[] = {Bits(-0.25f), Bits(0.375f), Bits(1.5f), 0x7fc01234u, 0x80000000u};
    f[kRef28].byArg[0] = c.curve < 5 ? kCurves[c.curve] : Bits(Value(rng));
    if (c.curve == 1 && rng() % 3 == 0) f[kRef28].byArg[0] = Bits(float(rng() % 1001) / 1000.0f);
    if (c.curve == 3) f[kRef28].byArg[0] = NaNBits(rng, 0);

    uint8_t *const ch = w.channel;
    auto put = [ch](uint32_t at, uint32_t v) { anfx::Put(ch + at, v); };
    auto putP = [ch](uint32_t at, const void *p) { anfx::PutP(ch + at, p); };
    putP(0x08, c.ref8 ? &f[kRef8] : nullptr);
    ch[0x0c] = c.flagC ? uint8_t(1 + rng() % 255) : 0;
    put(0x10, uint32_t(c.mode));
    putP(0x14, c.ref14 ? &f[kRef14] : nullptr);
    putP(0x18, c.target ? &f[kTarget] : nullptr);
    putP(0x1c, c.raw1c ? &f[kRaw1c] : nullptr);
    putP(0x20, &f[kRef20]);
    put(0x24, uint32_t(c.axis));
    putP(0x28, &f[kRef28]);
    putP(0x48, c.ref48 ? &f[kRef48] : nullptr);
    // Either reference alone places nothing (and must not be called).
    const bool lone64 = !c.placement && rng() % 4 == 0;
    const bool lone68 = !c.placement && !lone64 && rng() % 4 == 0;
    putP(0x64, c.placement || lone64 ? &f[kRef64] : nullptr);
    putP(0x68, c.placement || lone68 ? &f[kRef68] : nullptr);
    {
        uint32_t own[7];
        Rigid(rng, own);
        std::memcpy(ch + 0x6c, own, sizeof(own));
    }
    ch[0x8c] = c.flag8c ? uint8_t(1 + rng() % 255) : 0;
    put(0x90, uint32_t(c.index90));
    putP(0xa8, c.rawA8 ? &f[kRawA8] : nullptr);
    ch[0xac] = c.flagAC ? uint8_t(1 + rng() % 255) : 0;
    ch[0xad] = c.flagAD ? uint8_t(1 + rng() % 255) : 0;
    {
        uint32_t q[4];
        Quat(rng, q);
        if (c.b0Kind == 0) q[3] = Bits(1.0f);
        if (c.b0Kind == 2) q[3] = NaNBits(rng, 0);
        std::memcpy(ch + 0xb0, q, sizeof(q));
    }
    putP(0xc0, c.refC0 ? &f[kRefC0] : nullptr);
    putP(0xc4, &f[kRefC4]);
    {
        uint32_t q[4];
        Quat(rng, q);
        std::memcpy(ch + 0xc8, q, sizeof(q));
    }
    for (uint32_t at = 0xe4; at < 0x10c; at += 4) put(at, Bits(Value(rng))); // trig_, quatFC_
    {
        uint32_t q[4];
        Quat(rng, q);
        std::memcpy(ch + 0x140, q, sizeof(q));
    }
    put(0x154, uint32_t(c.i154));
    // Mode 2's angles: old in angles_, new from raw1c_'s time slot (or already in newAngles_ when it writes nothing).
    for (int i = 0; i < 3; ++i) {
        uint32_t old, now;
        Angles(rng, c.angles[i], old, now);
        put(0xd8 + 4 * i, old);
        f[kRaw1c].angles[i] = now;
        put(0x158 + 4 * i, f[kRaw1c].writes ? uint32_t(rng()) : now);
    }

    // A NaN pair at the x87 add: the angle and the second source's answer.
    if (c.nanPick != 0) {
        const uint32_t shared = c.nanPick == 2 ? (rng() & 0x3fffffu) | 1u : 0u;
        f[kContext].word[50] = NaNBits(rng, shared);
        const uint32_t other = NaNBits(rng, shared);
        f[kSecond].dbl[37] = double(Float(other));
        if (pc53 && c.nanPick == 1 && rng() % 2) {
            uint64_t bits;
            std::memcpy(&bits, &f[kSecond].dbl[37], 8);
            bits |= rng() & 0x1fffffffu; // a payload a float cannot hold
            std::memcpy(&f[kSecond].dbl[37], &bits, 8);
        }
    }
}

uint16_t GetCw()
{
    uint16_t cw;
    __asm fnstcw cw
    return cw;
}
void SetCw(uint16_t cw)
{
    __asm fldcw cw
}
constexpr uint16_t kDefaultCw = 0x027f;

enum PathId {
    pNoTarget, pOutOfRange, pCopy, pNeedsRef14, pNoRaw1c, pTimeRefused, pTimeSlot0, pTimeSlot1, pUnchanged, pChanged,
    pAngleNaN, pAngleZeros, pNodeNull, pRefused7, pNode, pRefused46, pKeyed, pBlendFlip, pBlendSkip, pBlendRefused,
    pBlendNoPose, pBlendPose, pWeightLow, pWeightHigh, pWeightIn, pWeightNaN, pB0One, pB0Turn, pSecondSource,
    pNoSecond, pNoTurn, pTurnAxis, pTurnOther, pRefC4Turn, pRefC4Refused, pFlip, pFlipW, pPlaceAfter, pPlaceTurn,
    pA8Kind1, pA8Other, pFrame53, pFrame54, pThrows, pNaNPair, pNaNTie, pPc24, pPc53, pPc64
};
const char *const kPathNames[] = {
    "no target", "mode out of range or 3/8", "modes 1/5/9 copy", "mode 9 without ref14_", "mode 2 without raw1c_",
    "mode 2 time refused", "mode 2 time slot 0", "mode 2 time slot 1", "mode 2 unchanged", "mode 2 changed",
    "mode 2 NaN angle", "mode 2 zeros of both signs", "mode 7 no node", "mode 7 refused", "mode 7 node",
    "modes 4/6 refused", "modes 4/6 keyed", "blend sign flip", "blend skipped", "blend refused", "blend without pose",
    "blend with pose", "weight below 0", "weight above 1", "weight in [0, 1]", "weight NaN", "quatB0_ w 1",
    "quatB0_ turn", "second source", "no second source", "angle 0", "turned about an axis", "other axis",
    "mode 6 refC4_ turn", "mode 6 ref48_ refused", "sign flip", "sign flip index 3", "placement after",
    "placement turn", "rawA8 kind 1", "rawA8 other kind", "context frame 53", "context frame 54", "throws", "NaN pair",
    "NaN tie", "24-bit", "53-bit", "64-bit"};
static_assert(std::size(kPathNames) == pPc64 + 1);

// The paths a case takes, from what the case set up (checked by the comparison, counted here).
void Count(Paths<std::size(kPathNames)> &paths, const Case &c, unsigned pc, int ended)
{
    paths.Hit(pc == 0 ? pPc24 : pc == 2 ? pPc53 : pPc64);
    if (ended) paths.Hit(pThrows);
    if (!c.target) return paths.Hit(pNoTarget);
    const int32_t m = c.mode;
    const Fake *const f = gWorld.fakes;
    if (m < 1 || m > 9 || m == 3 || m == 8) return paths.Hit(pOutOfRange);
    if (m == 9 && !c.ref14) return paths.Hit(pNeedsRef14);
    if (m == 2) {
        if (!c.raw1c) return paths.Hit(pNoRaw1c);
        paths.Hit(c.i154 >= 5 ? pTimeSlot1 : pTimeSlot0);
        if (!c.timeAccept) return paths.Hit(pTimeRefused);
        bool changed = false;
        for (AngleKind a : c.angles) {
            if (a == aNaN) paths.Hit(pAngleNaN);
            if (a == aZeros) paths.Hit(pAngleZeros);
            changed |= a != aEqual && a != aZeros;
        }
        if (f[kRaw1c].writes) paths.Hit(changed ? pChanged : pUnchanged);
    } else if (m == 7) {
        if (c.nodeNull) return paths.Hit(pNodeNull);
        if (!c.accept20) return paths.Hit(pRefused7);
        paths.Hit(pNode);
    } else if (m == 4 || m == 6) {
        if (!c.accept20) return paths.Hit(pRefused46);
        paths.Hit(pKeyed);
        if (c.refC0) {
            if (c.flag8c) paths.Hit(pBlendFlip);
            if (c.nodeNull || c.boneNull || !c.ref8 || c.holderNull) {
                paths.Hit(pBlendSkip);
            } else if (c.throwsHolder) {
                return;
            } else if (!c.qiAccept) {
                paths.Hit(pBlendRefused);
            } else {
                paths.Hit(c.pose ? pBlendPose : pBlendNoPose);
                const float weight = Float(f[kRef28].byArg[0]);
                paths.Hit(std::isnan(weight) ? pWeightNaN : weight < 0.0f ? pWeightLow : weight > 1.0f ? pWeightHigh
                                                                                                       : pWeightIn);
            }
        }
        uint32_t w;
        std::memcpy(&w, gWorld.channel + 0xbc, 4);
        paths.Hit(Float(w) == 1.0f ? pB0One : pB0Turn);
        if (c.axis != 3) {
            if (ended) return;
            paths.Hit(c.secondSource ? pSecondSource : pNoSecond);
            if (c.nanPick == 2 && c.secondSource) paths.Hit(pNaNTie);
            if (c.nanPick == 1 && c.secondSource) paths.Hit(pNaNPair);
            if (Float(f[kContext].word[50]) == 0.0f && (!c.secondSource || f[kSecond].dbl[37] == 0.0))
                paths.Hit(pNoTurn);
            else
                paths.Hit(c.axis >= 0 && c.axis <= 2 ? pTurnAxis : pTurnOther);
        }
        if (m == 6 && c.ref48) paths.Hit(c.accept48 ? pRefC4Turn : pRefC4Refused);
    } else {
        paths.Hit(pCopy);
    }
    if (c.flag8c && !(c.refC0 && (m == 4 || m == 6))) paths.Hit(c.index90 == 3 ? pFlipW : pFlip);
    if (c.placement) paths.Hit(c.flagC ? pPlaceAfter : pPlaceTurn);
    if (c.rawA8 && c.axis != 3) paths.Hit(c.kindA8 == 1 ? pA8Kind1 : pA8Other);
    if (c.flagAC && c.context) paths.Hit(c.flagAD ? pFrame53 : pFrame54);
}

void TestSampleQ(difftest::Context &ctx)
{
    using Fn = bool(__thiscall *)(void *, uint32_t, float *);
    const Fn fns[2] = {ctx.Original<Fn>(0x9ef110), reinterpret_cast<Fn>(anfx::Addr(&cChannelUberQ::Sample))};
    static const uint16_t kPrecision[] = {0, 2, 3};
    Paths<std::size(kPathNames)> paths{kPathNames};
    for (uint32_t seed = 0; seed < 9000; ++seed) {
        std::mt19937 rng(seed * 5 + 3);
        const Case c = Draw(rng);
        const unsigned pc = kPrecision[rng() % 3];
        const uint16_t cw = uint16_t(0x7f | pc << 8 | (rng() % 4) << 10);
        const unsigned sseRc = (rng() % 4) << 13;
        const uint32_t time = uint32_t(rng());
        Blob outcome[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            Build(c, seed, pc == 2);
            gLog.clear();
            gChannel = gWorld.channel;
            Blob &b = outcome[side];
            bool result = false;
            uint16_t cwAfter = 0;
            unsigned csrAfter = 0;
            int thrown = 0;
            const unsigned csr = _mm_getcsr();
            _mm_setcsr((csr & ~0x6000u) | sseRc);
            SetCw(cw);
            try {
                result = fns[side](gWorld.channel, time, reinterpret_cast<float *>(gWorld.out + 2));
            } catch (int) {
                thrown = 1;
            }
            cwAfter = GetCw();
            csrAfter = _mm_getcsr();
            SetCw(kDefaultCw);
            _mm_setcsr(csr);
            ended = thrown;
            b.push_back(uint32_t(thrown));
            b.push_back(result);
            b.push_back(cwAfter);
            b.push_back(csrAfter & ~0x3fu);
            b.insert(b.end(), std::begin(gWorld.out), std::end(gWorld.out));
            anfx::Words(b, gWorld.channel, sizeof(gWorld.channel));
            b.insert(b.end(), gLog.begin(), gLog.end());
        }
        Count(paths, c, pc, ended);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "q sample", seed)) return;
    }
    paths.Check(ctx, "q sample");
}

} // namespace

DIFF_TEST(AnimChannels_UberQ_Sample, 0x9ef110) { TestSampleQ(ctx); }
