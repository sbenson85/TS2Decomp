// The Attribute / Camera FindOutlet tests (lane 261121e, row AN-6b): slot 9 of the primary vtable, 0x9ff870 (Attribute) and
// 0x9f77d0 (Camera), one body for both classes (the .cpp files instantiate it with their Rvas).
//
// The web of fakes (XF numbers): the framework 0 (GetClassObject hands out the new outlet 70), the owner 1 (slot 25), the node
// list 2 (slot 20 the count, slot 21 the i-th node), the base 3 (slot 3: the identity), three nodes 10..12 (slot 51 fills the
// range with iterator 20..22 as current, 26..28 begin and 32..34 end; slot 21 the first extension; slot 22 at the node's
// vtable 0x58 the new outlet's extra), per node up to three extensions 40.. (slot 0 QueryInterface writes the outlet 50..
// into *out, slot 20 the next extension), the outlets 50.. (slots 4, 5, 7; the cIGZUnknown 60.. through vbptr word 1), and
// the new outlet 70 (slot 0 SetNames, 1, 2; its unknown 71, its face 72 through vbptr words 1 and 2).
#pragma once
#include "anim_active_attr_life.h"

#include <cstring>
#include <string.h>

namespace axf {
namespace fo {

enum : unsigned {
    kFw = 0, kOwner = 1, kNodes = 2, kBase = 3, kNode0 = 10, kIt0 = 20, kBeg0 = 26, kEnd0 = 32,
    kExt0 = 40, kOut0 = 50, kOutUnk0 = 60, kNew = 70, kNewUnk = 71, kNewFace = 72, kNewFace2 = 73
};
constexpr uint32_t kIdentity = 0x1d10;

inline uint8_t *Entries(unsigned node) { return gArea + 0x20 * node; }
inline uint8_t *OutSlot() { return gArea + 0x3f0; }

inline uint32_t NodeRange(XF *self, unsigned, const uint32_t *a)
{
    uint32_t *const r = static_cast<uint32_t *>(Ptr(a[0]));
    r[0] = self->word[0], r[1] = self->word[1], r[2] = self->word[2];
    return 0;
}
inline uint32_t NodeFirstExt(XF *self, unsigned, const uint32_t *) { return self->word[3]; }
inline uint32_t IterAtEnd(XF *self, unsigned, const uint32_t *) { return (self->word[0] >= self->word[1] ? 1u : 0u) | self->word[2]; }
inline uint32_t IterGet(XF *self, unsigned, const uint32_t *) { return self->word[3] + 8 * self->word[0]; }
inline uint32_t IterNext(XF *self, unsigned, const uint32_t *)
{
    ++self->word[0];
    return 0;
}
inline uint32_t ExtQuery(XF *self, unsigned, const uint32_t *a)
{
    if (self->word[2]) Put(Ptr(a[1]), self->word[3]);
    return self->word[0];
}
inline uint32_t ExtNext(XF *self, unsigned, const uint32_t *) { return self->word[1]; }
inline uint32_t NewClass(XF *, unsigned, const uint32_t *a)
{
    PutP(Ptr(a[2]), XP(kNew));
    return 0;
}
// The base's identity; with word[0] set the new outlet's vtable is switched to its alternate (a vtable read before this
// call then calls other slots than one read after it).
inline uint32_t BaseIdentity(XF *self, unsigned, const uint32_t *)
{
    if (self->word[0]) UseAlt(kNew);
    return self->ret[3];
}
// The new outlet's face's AddRef: with word[0] set the nodes' vtables are switched (the node's vtable word read before or after).
inline uint32_t FaceAddRef(XF *self, unsigned, const uint32_t *)
{
    if (self->word[0])
        for (unsigned n = 0; n < 3; ++n) UseAlt(kNode0 + n);
    return uint32_t(++self->refs);
}
// The owner's slot 25 (takes the extension): with word[0] set the new outlet's face row leads elsewhere (the outlet's face is
// asked again after this call).
inline uint32_t OwnerTakes(XF *self, unsigned, const uint32_t *)
{
    if (self->word[0]) Lead(X(kNew), 2, &X(kNewFace2));
    return 0;
}
inline uint32_t CountOf(XF *self, unsigned, const uint32_t *) { return self->word[0]; }
inline uint32_t NodeAt(XF *, unsigned, const uint32_t *a) { return P(XP(kNode0 + a[0])); }

struct ExtDraw {
    bool qi, writes;
    unsigned oname, ocat;
    bool idMatch;
};
struct NodeDraw {
    unsigned entries;
    unsigned cats[3], names[3];
    bool beg, end;
    uint32_t filler;
    unsigned exts;
    ExtDraw ext[3];
};
struct Draw {
    unsigned cat, name, nodes;
    uint32_t key;
    NodeDraw node[3];
    unsigned throwAt;
    bool flipBase, flipNode, flipRow;
};

inline unsigned Twin(unsigned i)
{
    static const unsigned t[kWordCount] = {1, 0, 3, 2, 4, 5, 6, 8, 7, 9};
    return t[i % kWordCount];
}
inline unsigned Pick(std::mt19937 &rng, unsigned like, unsigned oddsLike)
{
    if (rng() % 100 < oddsLike) return rng() % 2 ? like : Twin(like);
    return rng() % kWordCount;
}

inline Draw DrawFind(std::mt19937 &rng)
{
    Draw d{};
    d.cat = rng() % 4 == 0 ? 6 : rng() % kWordCount; // "*" a quarter of the time
    d.name = rng() % kWordCount;
    d.nodes = rng() % 12 == 0 ? 0 : 1 + rng() % 3;
    d.key = rng() | 1;
    for (NodeDraw &n : d.node) {
        n.entries = rng() % 5 == 0 ? 0 : 1 + rng() % 3;
        for (unsigned i = 0; i < 3; ++i) {
            n.names[i] = Pick(rng, d.name, 35);
            n.cats[i] = d.cat == 6 ? rng() % kWordCount : Pick(rng, d.cat, 60);
        }
        n.beg = rng() % 3 != 0, n.end = rng() % 3 != 0;
        n.filler = rng() % 2 ? uint32_t(rng()) << 8 : 0;
        n.exts = rng() % 3 == 0 ? 0 : 1 + rng() % 3;
        for (ExtDraw &e : n.ext) {
            e.qi = rng() % 4 != 0;
            e.writes = e.qi || rng() % 2;
            e.oname = Pick(rng, d.name, 70);
            e.ocat = d.cat == 6 ? Pick(rng, 6, 60) : Pick(rng, d.cat, 70);
            e.idMatch = rng() % 3 != 0;
        }
    }
    d.throwAt = rng() % 5 == 0 ? 1 + rng() % 60 : 0;
    d.flipBase = rng() % 4 == 0, d.flipNode = rng() % 4 == 0;
    d.flipRow = rng() % 4 == 0;
    return d;
}

// What the case should do (without a throw): the path facts for the counts.
struct Plan {
    bool found = false, reused = false, created = false, nameOnly = false, anyTook = false, released = false, qiFalse = false;
};
inline Plan Predict(const Draw &d, bool camera)
{
    (void)camera;
    Plan p;
    const bool any = _stricmp(WordAt(d.cat), "*") == 0;
    for (unsigned n = 0; n < d.nodes && !p.found; ++n) {
        const NodeDraw &nd = d.node[n];
        bool hit = false;
        for (unsigned i = 0; i < nd.entries && !hit; ++i) {
            if (_stricmp(WordAt(d.name), WordAt(nd.names[i])) != 0) continue;
            if (any) hit = true, p.anyTook |= _stricmp(WordAt(d.cat), WordAt(nd.cats[i])) != 0;
            else if (_stricmp(WordAt(d.cat), WordAt(nd.cats[i])) == 0) hit = true;
            else p.nameOnly = true;
        }
        if (!hit) continue;
        p.found = true;
        for (unsigned e = 0; e < nd.exts; ++e) {
            const ExtDraw &x = nd.ext[e];
            if (!x.qi) {
                p.qiFalse = true;
                continue;
            }
            if (_stricmp(WordAt(d.name), WordAt(x.oname)) == 0 && _stricmp(WordAt(d.cat), WordAt(x.ocat)) == 0 && x.idMatch) {
                p.reused = true;
                return p;
            }
            p.released = true;
        }
        p.created = true;
    }
    return p;
}

inline void LayFind(const Draw &d, std::mt19937 &fill, std::mt19937 &rng)
{
    LayWords();
    Set(X(kFw), 3, "ddp", 0, &NewClass);
    Set(X(kOwner), 25, "p", 0, &OwnerTakes);
    X(kOwner).word[0] = d.flipRow;
    X(kOwner).noThrow[1] = X(kOwner).noThrow[2] = true;
    Set(X(kNodes), 20, "", 0, &CountOf);
    X(kNodes).word[0] = d.nodes;
    Set(X(kNodes), 21, "d", 0, &NodeAt);
    Set(X(kBase), 3, "", kIdentity, &BaseIdentity);
    X(kBase).word[0] = d.flipBase;
    for (unsigned n = 0; n < 3; ++n) {
        const NodeDraw &nd = d.node[n];
        XF &node = X(kNode0 + n);
        Set(node, 51, "pd", 0, &NodeRange);
        Set(node, 21, "", 0, &NodeFirstExt);
        Set(node, 22, "d");
        node.word[0] = P(XP(kIt0 + n));
        node.word[1] = nd.beg ? P(XP(kBeg0 + n)) : 0;
        node.word[2] = nd.end ? P(XP(kEnd0 + n)) : 0;
        node.word[3] = nd.exts ? P(XP(kExt0 + 3 * n)) : 0;
        XF &it = X(kIt0 + n);
        Set(it, 4, "p", 0, &IterAtEnd);
        Set(it, 5, "p", 0, &IterGet);
        Set(it, 6, "", 0, &IterNext);
        it.word[0] = 0, it.word[1] = nd.entries, it.word[2] = nd.filler, it.word[3] = P(Entries(n));
        for (unsigned i = 0; i < 3; ++i) {
            Put(Entries(n) + 8 * i, WordP(nd.cats[i]));
            Put(Entries(n) + 8 * i + 4, WordP(nd.names[i]));
        }
        for (unsigned e = 0; e < 3; ++e) {
            const ExtDraw &x = nd.ext[e];
            XF &ex = X(kExt0 + 3 * n + e);
            Set(ex, 0, "dp", 0, &ExtQuery);
            Set(ex, 20, "", 0, &ExtNext);
            ex.word[0] = Flag(rng, x.qi);
            ex.word[1] = e + 1 < nd.exts ? P(XP(kExt0 + 3 * n + e + 1)) : 0;
            ex.word[2] = x.writes;
            ex.word[3] = P(XP(kOut0 + 3 * n + e));
            XF &o = X(kOut0 + 3 * n + e);
            Set(o, 4, "", WordP(x.oname));
            Set(o, 5, "", WordP(x.ocat));
            Set(o, 7, "", x.idMatch ? kIdentity : kIdentity + 1 + e);
            Lead(o, 1, &X(kOutUnk0 + 3 * n + e));
            Lead(o, 2, &X(kOutUnk0 + 3 * n + e + 1));
        }
    }
    for (unsigned n = 0; n < 3; ++n) {
        Set(X(kBeg0 + n), 3, "d");
        Set(X(kEnd0 + n), 3, "d");
    }
    XF &nw = X(kNew);
    Set(nw, 0, "tt");
    Set(nw, 1, "d");
    Set(nw, 2, "d");
    nw.noThrow[1] = nw.noThrow[2] = false;
    Lead(nw, 1, &X(kNewUnk));
    Lead(nw, 2, &X(kNewFace));
    XF &face = X(kNewFace);
    Set(face, 1, "", 0, &FaceAddRef);
    face.noThrow[1] = false;
    face.word[0] = d.flipNode;
    Put(OutSlot(), Drawn(fill()));
}

template <bool Camera> void TestFindOutlet(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    if (std::strcmp(GameAddress<char>(r.anyText), "*") != 0) ctx.Fail("%s: the string at %#x is not \"*\"", r.name, r.anyText);
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {"no nodes", "nothing found", "found: a new outlet", "found: the outlet reused",
                                        "name matched, category rejected", "\"*\" took another category", "an extension replaced",
                                        "an extension answered no", "a call throws", "base asked before the entry (vtable)",
                                        "node vtable read before the extra", "face row changed at the owner"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Draw d = DrawFind(rng);
        const Plan plan = Predict(d, Camera);
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, kFw);
            std::mt19937 fill(seed * 7 + 41), pr(seed * 7 + 42);
            LayDerived(fill);
            LayFind(d, fill, pr);
            Blob &b = out[side];
            gProbe[0] = OutSlot();
            const int ended = Ended(b, [&] {
                gThrowAt = d.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, void *, void *, const char *, const char *, uint32_t, void *,
                                                    void **)>(B2().findOutlet)(gSelf, nullptr, XP(kOwner), XP(kNodes),
                                                                              WordAt(d.cat), WordAt(d.name), d.key, XP(kBase),
                                                                              reinterpret_cast<void **>(OutSlot()));
            });
            gProbe[0] = nullptr;
            if (!side) how = ended;
            b.push_back(Rec(Word(OutSlot())));
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        if (how == 1) paths.Hit(8);
        else if (how == 0) {
            if (d.nodes == 0) paths.Hit(0);
            else if (!plan.found) paths.Hit(1);
            if (plan.created) paths.Hit(2);
            if (plan.reused) paths.Hit(3);
            if (plan.nameOnly) paths.Hit(4);
            if (plan.anyTook) paths.Hit(5);
            if (plan.released) paths.Hit(6);
            if (plan.qiFalse) paths.Hit(7);
            if (plan.created && d.flipBase) paths.Hit(9);
            if (plan.created && d.flipNode) paths.Hit(10);
            if (plan.created && d.flipRow) paths.Hit(11);
        }
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "find outlet");
}

} // namespace fo
using fo::TestFindOutlet;
} // namespace axf
