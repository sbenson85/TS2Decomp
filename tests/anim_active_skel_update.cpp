// Differential tests for nGZSceneDBAnim::cActiveAnimSkeletal's face and unknown bodies (lane 261121d, row AN-6d): face
// slot 0 0x9f7df0 (the request's Release), face slot 10 0x9f7eb0 (the update) and the unknown's QueryInterface 0x9f8580.
// Fixture: tests/anim_active_skel_fx.h. The bodies are called at their own `this` (object + 0x48, + 0x40), as the image's
// vtordisp thunks hand it to them; the object's vbtable word 2 leads to a face shell whose slot 12 is the request.
#include "anim_active_skel_fx.h"

namespace {

using namespace skfx;

void LayFaceObject(std::mt19937 &fill)
{
    gSelf = gObj;
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
    PutP(gObj, gPrimary);
    LayObjectRow(0x40, Sh(sFaceR), 0x50);
}

void DumpObject(Blob &b)
{
    for (uint32_t i = 0; i < 0x80; i += 4) b.push_back(Rec(Word(gObj + i)));
}

// ---- face slot 0: Update(now), forwarded to the request's slot 2 with its argument ----
DIFF_TEST(ActiveAnimSkeletal_ReleaseRequest, 0x9f7df0)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        std::mt19937 rng(seed + 7000);
        const uint32_t refs = rng() % 4 ? rng() % 3 : rng();
        const bool throws = rng() % 5 == 0;
        const uint32_t now = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            std::mt19937 fill(seed * 7 + 33);
            LayFaceObject(fill);
            gK[kReq].refs = int32_t(refs);
            gK[kReq].ret[2] = refs ^ 0x5a5a0000u; // what the request's Update returns
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gThrowAt = throws ? 1 : 0;
                got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(Sk().release)(gObj + 0x48, nullptr, now);
            });
            gThrowAt = 0;
            b.push_back(got);
            DumpObject(b);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "release request", seed)) return;
    }
}

// ---- the unknown's QueryInterface ----
DIFF_TEST(ActiveAnimSkeletal_QueryInterface, 0x9f8580)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"the skeletal iid", "another iid", "no out pointer", "the base answers true",
                                        "the base throws", "a moved part"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed + 8000);
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? kIidSkeletal : pick == 1 ? rng() : kIidSkeletal ^ (1u << rng() % 32);
        const bool noOut = rng() % 6 == 0;
        const uint32_t answer = rng();
        const bool throws = rng() % 6 == 0;
        const int32_t part = rng() % 3 ? 0x50 : 8 * int32_t(rng() % 15);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            std::mt19937 fill(seed * 7 + 34);
            LayFaceObject(fill);
            gRow[0][3] = part - 4;
            gRow[0][1] = int32_t(P(&gK[kUnk]) - P(gObj + 4)); // the AddRef's receiver: the object's unknown
            gQueryAnswer = answer;
            void **const ppv = noOut ? nullptr : static_cast<void **>(Ptr(P(gArea + 0x3f8)));
            if (ppv) Put(gArea + 0x3f8, Drawn(fill()));
            Blob &b = out[side];
            uint32_t got = 0;
            gProbe[0] = ppv ? gArea + 0x3f8 : nullptr; // *ppv as the AddRef (and the base's fakes) see it
            Ended(b, [&] {
                gThrowAt = throws ? 1 : 0;
                got = reinterpret_cast<bool(__fastcall *)(void *, void *, uint32_t, void **)>(Sk().qi)(gObj + 0x40,
                                                                                                    nullptr, riid, ppv);
            });
            gThrowAt = 0;
            gProbe[0] = nullptr;
            b.push_back(got & 0xff);
            b.push_back(Rec(Word(gArea + 0x3f8)));
            DumpObject(b);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        if (noOut) paths.Hit(2);
        else if (riid == kIidSkeletal) paths.Hit(0);
        else {
            paths.Hit(1);
            if (throws) paths.Hit(4);
            else if (answer & 1) paths.Hit(3);
        }
        if (part != 0x50) paths.Hit(5);
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- face slot 10: the update ----
// The case, laid alike on both sides from `r`.
struct UpdateCase {
    bool noResource = false, noNode = false;
    unsigned targets = 0;
    uint32_t throwAt = 0;
};
UpdateCase LayUpdate(std::mt19937 &r)
{
    UpdateCase c;
    LayFaceObject(r);
    c.noResource = r() % 15 == 0;
    gK[kReq].ret[3] = c.noResource ? 0 : P(Sh(sRes));
    c.targets = r() % 8 == 0 ? 0 : 1 + r() % kTargets;
    gK[kRes].ret[19] = c.targets;
    for (unsigned i = 0; i < 8; ++i) gList[kRes][20][i] = P(Sh(sTarget0 + i % kTargets));
    gK[kReqU].word[0] = r();
    gK[kRig].ret[7] = r() % 2 ? 0 : r();
    gK[kRig].ret[5] = r();
    // the rig's flag is a byte (the image keeps al and pushes it to slot 9 as a stack word); low bytes other than 0 and 1,
    // with junk above, so a word or a bool in its place shows in the step's logged low byte
    static constexpr uint32_t kFlagLow[8] = {0, 0, 0, 1, 2, 0x80, 0xff, 0x41};
    gK[kRigFace].ret[14] = (r() & ~0xffu) | kFlagLow[r() % 8];
    c.noNode = r() % 5 == 0;
    gK[kSource].word[2] = !c.noNode;
    gK[kQueue].word[0] = r() % 5 != 0;
    for (unsigned i = 0; i < 8; ++i) {
        gList[kQueue][19][i] = r() % 3 == 0 ? 0 : 0x0a000000 | (r() & 0xffffff);
        gList[kQueue][20][i] = 0x0b000000 | (r() & 0xffffff);
    }
    for (unsigned t = 0; t < kTargets; ++t) {
        Fake &f = gK[kTarget0 + t];
        const unsigned id = kTarget0 + t;
        f.ret[29] = (r() & ~0xffu) | (r() % 5 != 0);
        f.ret[31] = r() % 5;
        f.ret[4] = r() % 3;
        for (unsigned j = 0; j < 8; ++j) {
            gList[id][12][j] = P(Sh(skfx::sChan0 + r() % kChans));
            gList[id][0][j] = (r() & ~0xffu) | (r() % 4 != 0);
            gList[id][16][j] = r() % 3 == 0 ? 0 : P(Sh(skfx::sChan0 + r() % kChans));
            gList[id][20][j] = P(Sh(sChain0 + r() % kChains));
        }
    }
    gK[kF1Face].ret[0] = 0x31, gK[kF1Face].ret[4] = 0x34;
    gK[kType0].ret[0] = 0x31, gK[kType0].ret[4] = 0x34;     // answers as F1 does
    gK[kType0 + 1].ret[0] = 0x31, gK[kType0 + 1].ret[4] = 0x99; // the first word only
    gK[kType0 + 2].ret[0] = 0x77, gK[kType0 + 2].ret[4] = 0x34; // the second word only
    for (unsigned ch = 0; ch < kChans; ++ch) {
        Fake &f = gK[kChan0 + ch];
        const unsigned type = r() % 6;
        f.ret[15] = P(type < 2 ? &gK[kF1Face] : &gK[kType0 + (type - 2) % 3]);
        f.ret[25] = r() % 2 ? 0 : P(Sh(sChain0 + r() % kChains));
        f.ret[21] = r() % 3 == 0 ? kChannelEvent : r();
    }
    for (unsigned k = 0; k < kChains; ++k) {
        Fake &f = gK[kChain0 + k];
        f.ret[26] = r();
        f.ret[12] = r() % 3 == 0 ? 0 : 1 + r() % 8; // 44: its channel's name
        f.ret[11] = r() % 3 == 0 ? 0 : 1 + r() % 8; // 43, 42: the name ids
        f.ret[10] = r() % 3 == 0 ? 0 : 1 + r() % 8;
        f.ret[15] = r() % 4;                        // 47: the IK targets
        f.ret[9] = r() % 3 == 0 ? 0 : 1 + r() % 8;  // 41: the rotation's name
        for (unsigned j = 0; j < 8; ++j) gList[kChain0 + k][23][j] = P(Sh(sIK0 + r() % kIKs));
    }
    for (unsigned k = 0; k < kIKs; ++k) {
        Fake &f = gK[kIK0 + k];
        for (unsigned s : {27u, 26u, 24u, 25u}) f.ret[s] = r() % 3 == 0 ? 0 : 1 + r() % 8;
    }
    for (uint32_t &s : gFind) s = r() & 31;
    c.throwAt = r() % 4 == 0 ? 1 + r() % 80 : 0;
    return c;
}

DIFF_TEST(ActiveAnimSkeletal_Update, 0x9f7eb0)
{
    LoadSk(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no resource", "no targets", "an event channel", "a plain channel",
                                        "an IK pair", "an IK rotation", "a chain's rotation", "the root id",
                                        "a target not found's channel", "no node", "throws", "found", "not found"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob out[2];
        uint32_t seen = 0;
        unsigned found = 0, notFound = 0;
        UpdateCase c;
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSkeletal(side);
            std::mt19937 r(seed + 9000);
            c = LayUpdate(r);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = c.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *)>(Sk().update)(gObj + 0x48, nullptr);
            });
            gThrowAt = 0;
            if (!side) how = ended, seen = gStepSeen, found = gFound, notFound = gNotFound;
            DumpObject(b);
            DumpSkeletal(b);
            Events(b);
            EndSide(b);
        }
        if (c.noResource) paths.Hit(0);
        else if (!c.targets) paths.Hit(1);
        for (unsigned i = 0; i < 7; ++i)
            if (seen >> i & 1) paths.Hit(2 + i);
        if (c.noNode) paths.Hit(9);
        if (how == 1) paths.Hit(10);
        if (found) paths.Hit(11);
        if (notFound) paths.Hit(12);
        if (!svcfx::Same(ctx, out[0], out[1], "update", seed)) return;
    }
    paths.Check(ctx, "update");
}

} // namespace
