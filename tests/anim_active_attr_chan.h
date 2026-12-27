// The Attribute / Camera MakeChannel tests (lane 261121e, row AN-6b): slot 10 of the primary vtable, 0x9ff590 (Attribute, with
// a flag) and 0x9f7520 (Camera, without), one body for both classes.
//
// The web of fakes (XF numbers): the framework 0 (GetClassObject: the channel for the channel's iid, the link for the link's),
// the owner 1, the node 2 (slot 43), the target 3 (slot 0 QueryInterface, 18, 21, 27, 28), the outlet 4 (slot 7 the component
// count; vbptr word 2 leads to its face 5: slots 11 and 13, read at its vtable), the channel 6 (the XF's body is the channel's:
// +0x10 mode, +0x14 link, +0x20 target, +0x8c/+0x90 flags, +0xc4 count, +0xcc data), the animation's face 7 (slot 7:
// AddChannel; the object's vbptr word 2 leads to it), the 0xac1eb603 interface 8 (slot 0 the link's class id; its unknown 9),
// the new link 10 (slots 0, 1, 6; its unknown 11), the old link 12 (slot 6; unknown 13), the object's four data faces 14..17
// (slot 1 the words), and an older target 18.
// The channel's data maker (cChannelAttributeData::MakeData, 0x9f0ca0 and ours) is stood in for: it stores the count (+0xc4).
// Open (0xa26750) runs for real on both sides.
#pragma once
#include "anim_active_attr_life.h"
#include "code_patch.h"
#include "sg/cChannelData.h"

namespace axf {
namespace fc {

enum : unsigned {
    kFw = 0, kOwner = 1, kNode = 2, kTarget = 3, kOutlet = 4, kPart = 5, kChan = 6, kAnimFace = 7, kQuery = 8, kQueryUnk = 9,
    kLink = 10, kLinkUnk = 11, kOldLink = 12, kOldLinkUnk = 13, kData0 = 14, kOldTarget = 18, kPart2 = 19, kAnimFaces = 20
};

inline uint8_t *ChanBody() { return reinterpret_cast<uint8_t *>(&gX[kChan]); }

inline uint32_t GetClass(XF *self, unsigned, const uint32_t *a)
{
    if (a[1] == 0x6ce2e072) PutP(Ptr(a[2]), XP(kChan));
    else PutP(Ptr(a[2]), XP(kLink));
    return self->ret[3];
}
inline uint32_t TargetQuery(XF *self, unsigned, const uint32_t *a)
{
    if (self->word[0]) PutP(Ptr(a[1]), XP(kQuery));
    return self->word[1];
}
inline uint32_t TargetHas27(XF *self, unsigned, const uint32_t *)
{
    if (self->word[2]) UseAlt(kPart);
    if (self->word[4]) Lead(X(kOutlet), 2, &X(kPart2)); // the outlet's face row is read after this call
    return self->word[3];
}
// The node's slot 43: the part's vtable is switched (it was read before this call).
inline uint32_t NodeId(XF *self, unsigned slot, const uint32_t *)
{
    if (self->word[0]) UseAlt(kPart);
    return self->ret[slot];
}
inline uint32_t RetOnly(XF *self, unsigned slot, const uint32_t *) { return self->ret[slot]; }

inline void __fastcall MakeDataStub(void *chan, void *, int32_t count)
{
    Ev(evCall), Ev(0x9f0ca0), Ev(uint32_t(count));
    Put(static_cast<uint8_t *>(chan) + 0xc4, uint32_t(count));
}

struct Draw {
    unsigned count;                       // the outlet's component count
    bool qi, qiWrites, linkTakes;         // QueryInterface of 0xac1eb603, its out, the link's slot 0
    bool has, flagIt, kindMatch, flag88;  // slot 28, the flag argument, slot 21 == 0x4485a8db, slot 27
    bool flipPart;
    unsigned oldTarget, oldLink;          // 0 none, 1 another, 2 (target) the same / (link) the new one's twin
    uint32_t filler;                      // the flag's high bytes
    unsigned animFace;                    // which XF the object's row leads to
    unsigned throwAt;
    uint32_t id, extra;
    uint32_t flagByte;  // the flag argument's low byte when flagIt (any nonzero value)
    unsigned relThrow;  // 0 the counts and releases never fail, 1 the releases may, 2 the counts too
    bool rowAt27, vtAt43; // slot 27 re-leads the outlet's face row; slot 43 switches the part's vtable
};

inline Draw DrawChan(std::mt19937 &rng)
{
    Draw d{};
    d.count = rng() % 7;
    d.qi = rng() % 2, d.qiWrites = d.qi || rng() % 3 == 0, d.linkTakes = rng() % 3 != 0;
    d.has = rng() % 2, d.flagIt = rng() % 2, d.kindMatch = rng() % 2, d.flag88 = rng() % 2;
    d.flipPart = rng() % 3 == 0;
    d.oldTarget = rng() % 3, d.oldLink = rng() % 3;
    d.filler = rng() % 2 ? uint32_t(rng()) << 8 : 0;
    d.animFace = kAnimFaces + rng() % 4;
    d.throwAt = rng() % 3 == 0 ? 1 + rng() % 40 : 0;
    d.id = Drawn(rng() | 1), d.extra = Drawn(rng());
    d.flagByte = rng() % 3 == 0 ? 1 : 1 + rng() % 255;
    d.relThrow = rng() % 3;
    d.rowAt27 = rng() % 4 == 0, d.vtAt43 = rng() % 4 == 0;
    return d;
}

inline void LayChan(const Draw &d, std::mt19937 &fill, std::mt19937 &rng)
{
    // The row of the object: word 2 leads to the animation's face (a different XF per case, so another displacement).
    gRow[0][0] = -4, gRow[0][1] = int32_t(rng() % 4 * 4), gRow[0][2] = int32_t(P(XP(d.animFace)) - P(gSelf + 4));
    gRow[0][3] = 0x60;
    PutP(gSelf + 4, gRow[0]);
    for (unsigned i = 0; i < 4; ++i) PutP(gSelf + 0x40 + 4 * i, XP(kData0 + i));
    for (unsigned i = 0; i < 4; ++i) {
        Set(X(kData0 + i), 1, "", P(gArea + 0x40 * (i + 1)), &RetOnly);
        Put(gArea + 0x40 * (i + 1), Drawn(fill()));
        for (unsigned o = 4; o < 0x40; o += 4) Put(gArea + 0x40 * (i + 1) + o, Drawn(fill()));
    }
    Set(X(kFw), 3, "ddp", 0, &GetClass);
    Set(X(kOwner), 1, "", 0, nullptr);
    XF &node = X(kNode);
    Set(node, 43, "", d.id, &NodeId);
    node.word[0] = d.vtAt43;
    XF &t = X(kTarget);
    Set(t, 0, "dp", 0, &TargetQuery);
    Set(t, 18, "dpp");
    Set(t, 21, "", d.kindMatch ? 0x4485a8dbu : 0x4485a8dcu);
    Set(t, 27, "", 0, &TargetHas27);
    Set(t, 28, "", Flag(rng, d.has), &RetOnly);
    t.word[0] = d.qiWrites, t.word[1] = Flag(rng, d.qi), t.word[2] = d.flipPart, t.word[3] = Flag(rng, d.flag88), t.word[4] = d.rowAt27;
    XF &o = X(kOutlet);
    Set(o, 7, "", d.count);
    Lead(o, 1, &X(kQueryUnk));
    Lead(o, 2, &X(kPart));
    Set(X(kPart), 11, "pdd");
    Set(X(kPart), 13, "pd");
    Set(X(kPart2), 11, "pdd");
    Set(X(kPart2), 13, "pd");
    Set(X(kAnimFace), 7, "p");
    for (unsigned i = 0; i < 4; ++i) Set(X(kAnimFaces + i), 7, "p");
    XF &q = X(kQuery);
    Set(q, 0, "", 0x1c1c0000u + d.id % 7);
    Lead(q, 1, &X(kQueryUnk));
    XF &link = X(kLink);
    Set(link, 0, "pp", 0);
    link.ret[0] = Flag(rng, d.linkTakes);
    Set(link, 1, "");
    Set(link, 6, "p");
    link.noThrow[1] = false;
    Lead(link, 1, &X(kLinkUnk));
    XF &old = X(kOldLink);
    Set(old, 6, "p");
    Lead(old, 1, &X(kOldLinkUnk));
    XF &chan = X(kChan);
    Lead(chan, 1, &X(kQueryUnk));
    Put(ChanBody() + 0x14, d.oldLink ? P(XP(kOldLink)) : 0);
    Put(ChanBody() + 0x20, d.oldTarget == 1 ? P(XP(kOldTarget)) : d.oldTarget == 2 ? P(XP(kTarget)) : 0);
    for (uint32_t off = 0x8c; off < 0xd0; off += 4) Put(ChanBody() + off, Drawn(fill()));
    Put(ChanBody() + 0x14, d.oldLink ? P(XP(kOldLink)) : 0);
    Put(ChanBody() + 0x20, d.oldTarget == 1 ? P(XP(kOldTarget)) : d.oldTarget == 2 ? P(XP(kTarget)) : 0);
    Put(ChanBody() + 0x10, Drawn(fill()));
}

inline void DumpChan(Blob &b)
{
    for (uint32_t off = 8; off < 0x120; off += 4) b.push_back(Rec(Word(ChanBody() + off)));
}

template <bool Camera> void TestMakeChannel(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    shape::StandIn maker(0x9f0ca0, &nGZSceneDBAnim::cChannelAttributeData::MakeData, &MakeDataStub);
    static const char *const names[] = {"plain (mode 4)", "linked (mode 9)", "link refused", "data (mode 5)", "linked with data",
                                        "slot 27 true", "slot 27 false", "flag and the kind", "flag without the kind",
                                        "a call throws", "the part's vtable switched", "an old target", "an old link",
                                        "interface written but refused", "count 0 or 1", "count 2", "count 3", "count 4",
                                        "count above 4", "face row changed at slot 27", "part vtable switched at slot 43"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Draw d = DrawChan(rng);
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, kFw);
            std::mt19937 fill(seed * 7 + 51), pr(seed * 7 + 52);
            LayDerived(fill);
            LayChan(d, fill, pr);
            if (d.relThrow) AllowCountThrows();
            Blob &b = out[side];
            gProbe[0] = ChanBody() + 0x10;
            gProbe[1] = ChanBody() + 0x14;
            gProbeX[0] = ChanBody() + 0x20; // the target's field: the old value's release against the store
            const int ended = Ended(b, [&] {
                gThrowAt = d.throwAt;
                if constexpr (Camera)
                    reinterpret_cast<void(__fastcall *)(void *, void *, void *, void *, void *, void *)>(B2().makeChannel)(
                        gSelf, nullptr, XP(kOwner), XP(kNode), XP(kTarget), XP(kOutlet));
                else
                    reinterpret_cast<void(__fastcall *)(void *, void *, void *, void *, void *, void *, uint32_t)>(B2().makeChannel)(
                        gSelf, nullptr, XP(kOwner), XP(kNode), XP(kTarget), XP(kOutlet), Drawn(uint32_t(d.flagIt ? d.flagByte : 0) | d.filler));
            });
            gProbe[0] = gProbe[1] = nullptr;
            ClearProbeX();
            if (!side) how = ended;
            DumpChan(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        if (how == 1) paths.Hit(9);
        else if (how == 0) {
            const bool linked = d.qi;
            if (!linked && !d.has) paths.Hit(0);
            if (linked && d.linkTakes) paths.Hit(1);
            if (linked && !d.linkTakes) paths.Hit(2);
            if (d.has) paths.Hit(3);
            if (linked && d.has) paths.Hit(4);
            if (d.flag88) paths.Hit(5);
            else paths.Hit(6);
            if (Camera) paths.hits[7] = paths.hits[8] = 40;
            else if (d.flagIt && d.kindMatch) paths.Hit(7);
            else if (d.flagIt) paths.Hit(8);
            if (d.flipPart) paths.Hit(10);
            if (d.oldTarget) paths.Hit(11);
            if (d.oldLink) paths.Hit(12);
            if (!d.qi && d.qiWrites) paths.Hit(13);
            if (d.count <= 1) paths.Hit(14);
            else if (d.count <= 3) paths.Hit(d.count == 2 ? 15 : 16);
            else paths.Hit(d.count == 4 ? 17 : 18);
            if (d.rowAt27) paths.Hit(19);
            if (d.vtAt43) paths.Hit(20);
        }
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "make channel");
}

} // namespace fc
using fc::TestMakeChannel;
} // namespace axf
