// Differential tests for nGZSceneDBAnim::cActiveAnimSkeletal::Step (0x9f8610, the object's primary slot 9; lane 261121i,
// row AN-6d2 part b). Fixture: tests/anim_active_skel_step_fx.h. Each case lays the object, its 15 arguments and every
// object they lead to from the case's seed on both sides, runs the step with drawn floating-point modes, then compares
// how it ended, the heap balance, the object and shells' words, the fakes' counts and vtables, and every call in order
// (with the probed words each callee saw). Odd seeds call the step through primary slot 9 of the class's vtable (the
// image's on the original side, the compiler's on ours: lane 261122i), even seeds through the hook's entry.
#include "anim_active_skel_step_fx.h"

namespace {

using namespace stfx;

// ---- draws ----
uint32_t SomeBits(std::mt19937 &rng)
{
    static constexpr uint32_t kSpecial[] = {
        0x00000000, 0x80000000, 0x3f800000, 0xbf800000, 0x00000001, 0x807fffff, 0x00800000, 0x80800000,
        0x7f800000, 0xff800000, 0x7fc00000, 0xffc00000, 0x7fc12345, 0xffd00001, 0x7f800001, 0xff812345,
        0x7f7fffff, 0x3f000000, 0x40490fdb, 0xc0490fdb, 0x3fc90fdb, 0x33800000, 0x00400000, 0x4b000001};
    switch (rng() % 4) {
    case 0: return Drawn(kSpecial[rng() % std::size(kSpecial)]);
    case 1: return Drawn(Bits(float(int(rng() % 2001) - 1000) / 250.0f));
    case 2: return Drawn(rng());
    default: return Drawn(Bits(float(rng() % 1000) / 999.0f * (rng() % 2 ? 1.0f : -1.0f)));
    }
}
// a byte answer: its low byte from the edge values, junk above
uint32_t SomeByte(std::mt19937 &rng)
{
    static constexpr uint8_t kLow[] = {0, 1, 2, 0x80, 0xff};
    const uint32_t junk = rng() % 3 ? (rng() & 0xffffff00u) : 0;
    Drawn(junk), Drawn(junk | 1); // the callers' `& ~0xff` and `| 1` of it
    return Drawn(junk | kLow[rng() % std::size(kLow)]);
}
bool Chance(std::mt19937 &rng, unsigned n) { return rng() % n == 0; }

const char *const kNames[] = {"",
                              "a",
                              "spine1",
                              "l_hand_fk",
                              "r_foot_FK",
                              "_fk",
                              "neck_orient",
                              "head_ORIENT",
                              "_orient",
                              "fk",
                              "orient",
                              "l_upperarm_fk_x",
                              "123456789012_fk",
                              "1234567890123_fk",
                              "pelvis_rotation_orient",
                              "a_very_long_bone_name_for_the_heap_fk",
                              "fifteen_chars_x",
                              "sixteen_chars_xy"};

// The bone ids: a name's NameCrc (the name as drawn, or stripped of "_fk"), a base id, or a raw id.
uint32_t SomeId(std::mt19937 &rng, const char *name)
{
    switch (rng() % 6) {
    case 0: return kIdBaseBone;
    case 1: return kIdBaseBoneQ;
    case 2: return kSwitched[rng() % std::size(kSwitched)];
    case 3: {
        const size_t n = std::strlen(name);
        if (n >= 3 && (std::strcmp(name + n - 3, "_fk") == 0 || std::strcmp(name + n - 3, "_FK") == 0)) {
            char text[64] = {};
            std::memcpy(text, name, n - 3);
            return BoneId(text);
        }
        return BoneId(name);
    }
    case 4: return BoneId(kNames[rng() % std::size(kNames)]);
    default: return Drawn(rng());
    }
}

struct Laid {
    uint32_t args[15];
    uint32_t throwAt;
};

// What a test leans its draws toward (the phases).
enum class Lean { Any, Name, Shared, Base, Outlet, Rotation, Finish, Throw };

const char *const kPlain[] = {"", "a", "spine1", "fk", "orient", "fifteen_chars_x", "sixteen_chars_xy",
                              "l_upperarm_fk_x", "a_very_long_bone_name_for_the_heap"};
void Rename(std::mt19937 &rng, const char *const *names, size_t n)
{
    std::strcpy(gText, names[rng() % n]);
}
// The channel's id (the one the step reads: slot 22 when alt, else 21) set, and a bone given it.
void IdIs(std::mt19937 &rng, const Laid &c, uint32_t id)
{
    Fake &ch = T(fChan);
    ((c.args[9] & 0xff) ? ch.ret[22] : ch.ret[21]) = id;
    gBoneId[rng() % kNodes] = id;
}
void MakeQ(std::mt19937 &rng, bool q)
{
    T(fChan).ret[15] = q ? (rng() % 2 ? P(&gK[kTypeFace0]) : P(PT(fType0))) : P(PT(fType0 + 1 + rng() % 2));
}
uint8_t &Low(uint32_t &w) { return *reinterpret_cast<uint8_t *>(&w); }

void Focus(std::mt19937 &rng, Lean lean, Laid &c)
{
    Fake &ch = T(fChan);
    switch (lean) {
    case Lean::Any: break;
    case Lean::Name:
        MakeQ(rng, rng() % 3 != 0);
        Low(ch.ret[28]) = rng() % 3 ? uint8_t(1 + rng() % 255) : 0;
        T(fQueue).ret[21] = rng() % 2 ? SomeByte(rng) : 0;
        if (rng() % 3 == 0) {
            static const char *const kOrients[] = {"neck_orient", "head_ORIENT", "_orient", "pelvis_rotation_orient"};
            Rename(rng, kOrients, std::size(kOrients));
        }
        break;
    case Lean::Shared:
        ch.word[0] = rng() % 5 ? SomeByte(rng) | 1 : SomeByte(rng) & ~0xffu;
        ch.word[2] = rng() % 4 == 0;
        T(fInst).ret[0] = rng() % 2 ? SomeByte(rng) & ~0xffu : SomeByte(rng);
        if (rng() % 2) gA.mut |= 1;
        break;
    case Lean::Base: {
        Rename(rng, kPlain, std::size(kPlain));
        const bool q = rng() % 2;
        MakeQ(rng, q);
        ch.word[0] = 0;
        Low(ch.ret[27]) |= 1, Low(T(fQueue).ret[23]) |= 1;
        T(fQueue).ret[21] = 0;
        IdIs(rng, c, rng() % 8 ? (q ? kIdBaseBoneQ : kIdBaseBone) : (q ? kIdBaseBone : kIdBaseBoneQ));
        // a whole word is compared with 5: low byte 5 under junk is not 5
        T(fTarget).ret[28] = rng() % 3 ? (rng() % 2 ? rng() % 5 : Drawn((rng() & ~0xffu) | 5)) : 5;
        if (rng() % 4) c.args[0] = P(PT(fNode0 + rng() % kNodes));
        gA.queueMiss = false;
        break;
    }
    case Lean::Outlet: {
        const bool q = rng() % 2;
        MakeQ(rng, q);
        if (q && rng() % 2) Rename(rng, kPlain, std::size(kPlain)), IdIs(rng, c, kSwitched[rng() % std::size(kSwitched)]);
        for (unsigned i = 0; i < kNodes; ++i)
            if (rng() % 3) T(fNode0 + i).ret[21] = P(PT(fEntry0 + rng() % kEntries));
        for (unsigned i = 0; i < kOutlets; ++i)
            T(fOutFace0 + i).ret[18] = rng() % 3 ? P(B(bQueue)) : rng() % 2 ? 0 : P(B(bRig));
        gA.queueMiss = Chance(rng, 10);
        if (rng() % 2) gA.mut |= 2;
        break;
    }
    case Lean::Rotation: {
        Rename(rng, kPlain, std::size(kPlain));
        MakeQ(rng, rng() % 2);
        Low(c.args[10]) = 0;
        ch.word[0] = 0;
        Low(T(fQueue).ret[23]) = rng() % 4 ? 0 : 1;
        Low(ch.ret[28]) = rng() % 6 ? uint8_t(1 + rng() % 255) : 0;
        T(fQueue).ret[21] = 0;
        IdIs(rng, c, Drawn(rng()));
        gA.queueMiss = Chance(rng, 12);
        if (rng() % 3 == 0) gA.mut |= 8;
        T(fRigFace).ret[14] = rng() % 4 ? SomeBits(rng) : 0;
        if (rng() % 4 == 0) {
            // a NaN pair summed: the x87 keeps the larger significand's payload, SSE the first operand's
            static constexpr uint32_t kNaNs[] = {0x7fc00000, 0xffc00001, 0x7fd12345, 0xffe00000, 0x7f800001, 0xff8abcde};
            T(fRes).ret[17] = kNaNs[rng() % std::size(kNaNs)];
            T(fRigFace).ret[14] = kNaNs[rng() % std::size(kNaNs)];
        }
        break;
    }
    case Lean::Finish: {
        MakeQ(rng, rng() % 3 == 0);
        Low(c.args[10]) = rng() % 2 ? 0 : uint8_t(rng());
        Low(ch.ret[27]) = rng() % 4 ? uint8_t(1 + rng() % 255) : 0;
        T(fQueue).ret[21] = 0;
        IdIs(rng, c, Drawn(rng()));
        gA.queueMiss = Chance(rng, 12);
        const bool word1 = rng() % 3 != 0;
        c.args[11] = word1 ? P(PT(fWord1)) : 0;
        c.args[12] = word1 && rng() % 3 ? P(PT(fOut0 + 1)) : 0;
        for (unsigned i = 0; i < kOuts; ++i) T(fOut0 + i).ret[7] = rng() % 5 ? 1 + rng() % 5 : Drawn(rng());
        break;
    }
    case Lean::Throw: c.throwAt = 1 + rng() % 60; break;
    }
}

// The ubers' old words: junk, but their counted fields null, an old fake or the new value (the image releases each),
// and the old shared instance (+0x14) null, another instance or the new one.
void LayOldFields(std::mt19937 &rng)
{
    for (unsigned k = 0; k < kUbers; ++k) {
        uint8_t *const u = B(bUber0 + k);
        // drawn, with the low byte 0 and 1 too: the body stores a bool byte over the low byte of some of these words
        // (+0xac), and the word then dumped is neither the drawn value nor raw on both sides when it falls inside a live
        // heap block on one side only (lane 261126ah: seed 82's 0x1505ff01, logged 0x80000cf9 on one side), as SomeByte
        for (uint32_t i = 4; i < kBSize; i += 4) {
            const uint32_t w = Drawn(rng());
            Drawn(w & ~0xffu), Drawn((w & ~0xffu) | 1);
            Put(u + i, w);
        }
        const unsigned pick = rng() % 4;
        PutP(u + 0x14, pick == 0 ? nullptr : pick == 1 ? B(bLink) : pick == 2 ? B(bInst) : nullptr);
        static constexpr struct {
            uint32_t at;
            unsigned arg; // the new value's fake (0: none drawn)
        } kFields[] = {{0x20, fChan}, {0x2c, fChanOf}, {0x48, fSecond}, {0x4c, fIkChan}, {0x64, fWord1},
                       {0x68, fWord1}, {0xc0, fOrient}};
        for (const auto &f : kFields) {
            const unsigned p = rng() % 4;
            PutP(u + f.at, p == 0 ? nullptr : p == 1 ? PT(fOld0 + rng() % kOlds) : p == 2 ? PT(f.arg) : nullptr);
        }
    }
}

// The case's objects and arguments (both sides lay the same from the seed).
Laid LayCase(uint32_t seed, Lean focus)
{
    std::mt19937 rng(seed * 2654435761u + 17 + uint32_t(focus) * 7919u);
    Laid c{};
    gSelf = gObj;
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(rng()));
    PutP(gObj, gPrimary);
    LayObjectRow(0x40, PT(fSelfFace), 0x50);
    PutP(gObj + 0x34, PT(fData0)), PutP(gObj + 0x38, PT(fData0 + 1));

    // the name and the channel's type
    const char *const name = kNames[rng() % std::size(kNames)];
    std::strcpy(gText, name);
    gA.name = gText;
    Fake &ch = T(fChan);
    gK[kTypeFace0].ret[0] = 0x51, gK[kTypeFace0].ret[4] = 0x54;
    for (unsigned i = 0; i < kTypes; ++i) T(fType0 + i).ret[0] = 0x51, T(fType0 + i).ret[4] = 0x54;
    T(fType0 + 1).ret[4] = 0x55, T(fType0 + 2).ret[0] = 0x50;
    const unsigned type = rng() % 5;
    ch.ret[15] = type == 0 ? P(&gK[kTypeFace0]) : P(PT(fType0 + (type - 1) % kTypes));
    ch.ret[21] = SomeId(rng, name), ch.ret[22] = SomeId(rng, name);
    ch.ret[27] = rng() % 4 ? SomeByte(rng) | 1 : SomeByte(rng);
    ch.ret[28] = SomeByte(rng);
    ch.word[0] = Chance(rng, 4) ? SomeByte(rng) : 0, ch.word[1] = P(B(bShared));
    T(fShared).ret[0] = Drawn(rng());
    T(fInst).ret[0] = SomeByte(rng);

    // the queue, the target, the resource, the rig
    T(fQueue).ret[21] = Chance(rng, 3) ? SomeByte(rng) : 0;
    T(fQueue).ret[23] = rng() % 3 ? SomeByte(rng) | 1 : SomeByte(rng);
    T(fTarget).ret[28] = rng() % 3 ? 5 : rng() % 2 ? rng() % 8 : rng() % 2 ? Drawn((rng() & ~0xffu) | 5) : Drawn(rng());
    gA.ikTarget = rng() % 3 ? P(PT(fIkTarget)) : 0;
    gA.orient = rng() % 3 ? P(PT(fOrient)) : 0;
    T(fRes).ret[15] = SomeBits(rng), T(fRes).ret[16] = SomeBits(rng), T(fRes).ret[17] = SomeBits(rng);
    T(fRigFace).ret[14] = rng() % 3 ? 0 : SomeBits(rng);
    T(fRigFace).ret[13] = Drawn(rng());
    // a whole word is tested: junk over a zero low byte counts as set
    for (uint32_t &w : gA.rig8) w = rng() % 2 ? 0 : rng() % 2 ? (rng() % 2 ? 1 : Drawn(rng() & ~0xffu)) : Drawn(rng());
    for (uint32_t &w : gRigBlock) w = Drawn(rng());

    // the skeleton: the bones and their outlets
    LaySkeleton({SomeId(rng, name), SomeId(rng, name), SomeId(rng, name), SomeId(rng, name)});
    if (rng() % 3) gBoneId[rng() % kNodes] = rng() % 2 ? ch.ret[21] : ch.ret[22];
    gA.queueMiss = Chance(rng, 8);
    gA.outPtr = rng() % 3 ? P(PT(fOut0)) : 0;
    gA.outWord = rng() % 2 ? 0 : Drawn(rng());
    for (unsigned i = 0; i < kNodes; ++i) {
        Fake &n = T(fNode0 + i);
        n.ret[21] = rng() % 3 ? P(PT(fEntry0 + rng() % kEntries)) : 0;
        n.ret[22] = Drawn(rng());
    }
    for (unsigned i = 0; i < kEntries; ++i) {
        Fake &e = T(fEntry0 + i);
        const unsigned next = i + 1 + rng() % kEntries;
        e.ret[20] = next < kEntries && rng() % 2 ? P(PT(fEntry0 + next)) : 0;
        e.word[0] = rng() % 2 ? SomeByte(rng) | 1 : SomeByte(rng);
        e.word[1] = P(B(bOutlet0 + rng() % kOutlets));
    }
    for (unsigned i = 0; i < kOutlets; ++i) {
        Fake &f = T(fOutFace0 + i);
        f.ret[18] = rng() % 2 ? P(B(bQueue)) : rng() % 2 ? 0 : P(B(bRig));
        f.ret[1] = Drawn(rng());
    }
    for (unsigned i = 0; i < kOuts; ++i) {
        Fake &o = T(fOut0 + i);
        o.ret[5] = rng() % 4 ? rng() % 4 : Drawn(rng());
        o.ret[6] = rng() % 4 ? rng() % 4 : Drawn(rng());
        o.ret[7] = rng() % 4 ? 1 + rng() % 4 : Drawn(rng());
        o.ret[8] = SomeBits(rng);
        for (uint32_t &w : gRest[i]) w = SomeBits(rng);
    }
    for (unsigned d = 0; d < 2; ++d)
        for (uint32_t &w : gA.data[d]) w = SomeBits(rng);

    // the arguments
    const unsigned nodePick = rng() % 6;
    c.args[0] = nodePick < kNodes ? P(PT(fNode0 + nodePick)) : 0;
    c.args[1] = P(B(bQueue)), c.args[2] = P(B(bRig)), c.args[3] = P(B(bRes)), c.args[4] = P(PT(fTarget));
    c.args[5] = P(PT(fChan)), c.args[6] = rng() % 3 ? P(PT(fSecond)) : 0, c.args[7] = rng() % 3 ? P(PT(fChanOf)) : 0;
    c.args[8] = rng() % 3 ? P(PT(fIkChan)) : 0;
    c.args[9] = SomeByte(rng), c.args[10] = SomeByte(rng);
    const bool word1 = rng() % 2;
    c.args[11] = word1 ? P(PT(fWord1)) : 0;
    c.args[12] = word1 && rng() % 3 ? P(PT(fOut0 + 1)) : 0;
    c.args[13] = SomeByte(rng), c.args[14] = SomeByte(rng);
    gA.mut = Chance(rng, 3) ? rng() & 15 : 0;
    c.throwAt = Chance(rng, 5) ? 1 + rng() % 40 : 0;
    Focus(rng, focus, c);
    LayOldFields(rng);
    // the probes: two of the ubers' words (fields the step stores around its calls) or the object's data members
    static constexpr uint32_t kProbed[] = {0x10, 0x14, 0x20, 0x24, 0x2c, 0x30, 0x48, 0x4c, 0x64, 0x68,
                                           0x6c, 0x88, 0x8c, 0x90, 0x94, 0x98, 0xa8, 0xac, 0xb0, 0xc0, 0xc8};
    for (const void *&probe : gProbe)
        probe = rng() % 4 ? static_cast<const void *>(B(bUber0 + rng() % kUbers) + kProbed[rng() % std::size(kProbed)])
                          : static_cast<const void *>(gObj + 0x34 + 4 * (rng() % 2));
    LayAlt();
    return c;
}

const char *const kPaths[] = {
    "the queue already has the _fk name", "the queue asked for the node", "the shared function",
    "its instance refused",               "the base bone",                "the base bone blocked",
    "a new outlet",                       "a switched outlet",            "an _orient channel",
    "a stripped _fk name",                "a rest rotation",              "an out pointer",
    "a Q rotation",                       "an XYZ rotation",              "the add with mode (slot 11)",
    "the add (slot 13)",                  "two nodes",                    "the rig's block",
    "the XYZ block",                      "an outlet found",              "an entry asked",
    "the framework's vtable changed",     "the nodes' vtables changed",   "the faces' vtables changed",
    "the data members changed",           "the rig's slot 8",             "the rig face's slot 43",
    "the rig's angle applied",            "a sum the units round apart",
};

// Runs `seeds` cases leaning to `lean`; the paths in `wanted` must each be reached 40 times.
void Run(difftest::Context &ctx, Lean lean, uint32_t seeds, const char *what, std::initializer_list<Seen> wanted)
{
    LoadStep(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    StepStands stepStands;
    unsigned hits[32] = {};
    const bool sweep = std::getenv("TS2_RAW_SWEEP") != nullptr;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        Blob out[2];
        uint32_t seen = 0;
        gStepViaTable = seed % 2 != 0; // odd seeds: through the class's primary slot 9 (both sides)
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartStep(side);
            const Laid c = LayCase(seed, lean);
            Blob &b = out[side];
            {
                // the modes: the x87's precision and rounding, MXCSR's rounding and flushes, drawn apart
                std::mt19937 fr(seed * 31 + uint32_t(lean));
                fpmode::Draw modes(fr);
                fpmode::Flush flush(fr);
                Ended(b, [&] {
                    StepArgs a;
                    std::memcpy(a.w, c.args, sizeof(a.w));
                    gThrowAt = c.throwAt;
                    CallStep(a);
                });
                PushModes(b);
            }
            gThrowAt = 0;
            gProbe[0] = gProbe[1] = nullptr;
            DumpStep(b);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
            if (side == 0) seen = gSeen;
        }
        if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        for (unsigned i = 0; i < 32; ++i)
            if (seen & (1u << i)) ++hits[i];
    }
    if (sweep) return;
    for (const Seen s : wanted) {
        unsigned i = 0;
        while (!(uint32_t(s) >> i & 1)) ++i;
        if (hits[i] < 40) ctx.Fail("%s: path %s hit %u times (40 wanted)", what, kPaths[i], hits[i]);
    }
}

DIFF_TEST(ActiveAnimSkeletal_Step, 0x9f8610)
{
    Run(ctx, Lean::Any, 800, "step",
        {sQueue50, sNewOutlet, sStripped, sRest, sOutPtr, s11, sRigBlock, sFound, sEntryAsked, sMutFace, sRig8,
         sFace43});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Name, 0x9f8610)
{
    Run(ctx, Lean::Name, 1000, "step name", {sQueue52, sQueue50, sStripped, sOrient});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Shared, 0x9f8610)
{
    Run(ctx, Lean::Shared, 500, "step shared", {sShared, sInstFail, sMutFw});
}
DIFF_TEST(ActiveAnimSkeletal_Step_BaseBone, 0x9f8610)
{
    Run(ctx, Lean::Base, 600, "step base bone", {sBaseBone, sBlocked, sTwoNodes});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Outlet, 0x9f8610)
{
    Run(ctx, Lean::Outlet, 600, "step outlet", {sNewOutlet, sSwitched, sFound, sEntryAsked, sMutNode});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Rotation, 0x9f8610)
{
    Run(ctx, Lean::Rotation, 800, "step rotation", {sRotQ, sRotXYZ, sRest, sMutData, sAngle, sSumUnits});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Finish, 0x9f8610)
{
    Run(ctx, Lean::Finish, 800, "step finish", {s11, s13, sRigBlock, sXYZBlock, sMutFace, sRig8});
}
DIFF_TEST(ActiveAnimSkeletal_Step_Throws, 0x9f8610)
{
    Run(ctx, Lean::Throw, 600, "step throws", {sQueue50, sNewOutlet, sFace43});
}

} // namespace
