// The Attribute / Camera Update tests (lane 261121e, row AN-6b): slot 10 of the cIActiveAnim face (the face at object + 0x5c),
// 0x9ff130 (Attribute) and 0x9f7000 (Camera), one body for both classes. The body runs with ecx = the face, as the vtordisp
// thunk (0x9ff126, 0x9ff1ff) would hand it.
//
// The object under test is an XF (kObj) so that its primary vtable's slots 9 (the outlet finder, seven arguments) and 10 (the
// channel maker: five arguments, the Attribute's with the flag) land in stubs of the test, which log their arguments and may
// switch the object's vtable to its alternate (a vtable read before a call and one read after it then differ in the log).
// The traversal vector (+0x34) is the object's own words, laid empty, filled, and at capacity.
//
// The web of fakes (XF numbers): the object 0 (its row word 2 leads to the animation's face 1: slot 12 the node), the node 2
// (slot 34 the extension 3, slot 28 the object 6, slot 46 the flag byte), the extension 3 (slot 51 the child count: it answers
// another count the second time asked; slot 20 the child), the unknown 4 of object 6 (slot 18 the interface list 5), the list 5
// (slot 0 QueryInterface writes the list 7, or does not), the framework 8 (GetClassObject hands out the traversals 40..43),
// four children 10..13 (slots 27 category, 28 kind, 29 flag, 31 entry count, 12 the entry), entries 20..31 (slots 15 value,
// 16 key, 19 name, 20 name into a string), existing traversals 44..46, the found outlet 50 (its unknown 51), values 60..71.
#pragma once
#include "anim_active_attr_life.h"
#include "rz/cRZString.h"

#include <cstring>

namespace axf {
namespace fu {

enum : unsigned {
    kObj = 0, kReal = 1, kNode = 2, kExt = 3, kUnkA = 4, kLists = 5, kObjA = 6, kList18 = 7, kFw = 8, kChild0 = 10, kGc0 = 20,
    kNew0 = 40, kOld0 = 44, kOut = 50, kOutUnk = 51, kVal0 = 60
};
constexpr uint32_t evFreed = 0xe7;
enum Fact : unsigned {
    ftNoExt, ftZeroCount, ftInto, ftName, ftKindSkip, ftFlagSkip, ftNoGc, ftGc, ftNew, ftPlain, ftGrow, ftTraversalZero, ftSlot9,
    ftOut, ftNoOut, ftSlot10, ftFlip15, ftFlip9, ftDrift, ftQiNull, ftLong, ftFlip16, ftFlip66, ftCount
};
inline uint32_t gFact[ftCount];

// A name: short ones (WordAt) and long ones (past the small buffer: at gText + 0x10 * index, index >= 16).
inline const char *NameAt(unsigned i) { return i < kWordCount ? WordAt(i) : gText + 0x10 * i; }
inline uint32_t NameP(unsigned i) { return P(NameAt(i)); }
constexpr unsigned kLongNames[] = {16, 20, 24, 28};
inline unsigned DrawName(std::mt19937 &rng)
{
    const unsigned v = rng() % 14;
    return v < kWordCount ? v : kLongNames[v - kWordCount];
}

inline void Probes()
{
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(VtWord(Word(probe))));
    for (const void *probe : gProbeX)
        if (probe) Ev(Rec(VtWord(Word(probe))));
}
inline void MayThrow()
{
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}

// ---- the object's slots 9 and 10 (Log 0, and 0x100 in the alternate table) ----
template <unsigned Log> struct Prim {
    static void __fastcall S9(XF *self, void *, void *objA, void *t, const char *cn, const char *str, uint32_t key, void *value,
                              void **out)
    {
        Ev(evCall), Ev(self->id), Ev(9 + Log);
        Probes();
        Ev(Rec(P(objA))), Ev(Rec(P(t)));
        LogText(cn), LogText(str);
        Ev(key), Ev(Rec(P(value))), Ev(Rec(P(out)));
        MayThrow();
        ++gFact[ftSlot9];
        const unsigned c = self->word[2]++;
        if (self->word[0] >> c & 1) {
            PutP(out, XP(kOut));
            ++X(kOutUnk).refs;
            ++gFact[ftOut];
        } else {
            ++gFact[ftNoOut];
        }
        if (self->word[1] >> c & 1) {
            UseAlt(*self);
            ++gFact[ftFlip9];
        }
    }
    static void __fastcall S10A(XF *self, void *, void *objA, void *node, void *gc, void *out, uint32_t flag)
    {
        Ev(evCall), Ev(self->id), Ev(10 + Log);
        Probes();
        Ev(Rec(P(objA))), Ev(Rec(P(node))), Ev(Rec(P(gc))), Ev(Rec(P(out))), Ev(flag & 0xff);
        MayThrow();
        ++gFact[ftSlot10];
    }
    static void __fastcall S10C(XF *self, void *, void *objA, void *node, void *gc, void *out)
    {
        Ev(evCall), Ev(self->id), Ev(10 + Log);
        Probes();
        Ev(Rec(P(objA))), Ev(Rec(P(node))), Ev(Rec(P(gc))), Ev(Rec(P(out)));
        MayThrow();
        ++gFact[ftSlot10];
    }
};

// ---- the handlers ----
inline uint32_t NodeExt(XF *self, unsigned slot, const uint32_t *)
{
    if (!self->ret[slot]) ++gFact[ftNoExt];
    return self->ret[slot];
}
// The count: the first time asked word 0, then word 1.
inline uint32_t ExtCount(XF *self, unsigned, const uint32_t *)
{
    const unsigned n = ++self->word[7];
    if (n == 1) {
        if (!self->word[0]) ++gFact[ftZeroCount];
        return self->word[0];
    }
    if (self->word[0] != self->word[1]) ++gFact[ftDrift];
    return self->word[1];
}
inline uint32_t ExtChild(XF *, unsigned, const uint32_t *a) { return P(XP(kChild0 + a[0])); }
inline uint32_t Child28(XF *self, unsigned slot, const uint32_t *)
{
    if (self->ret[slot] != 0xa) ++gFact[ftKindSkip];
    return self->ret[slot];
}
inline uint32_t Child29(XF *self, unsigned slot, const uint32_t *)
{
    if (self->ret[slot] & 0xff) ++gFact[ftFlagSkip];
    return self->ret[slot];
}
inline uint32_t Child31(XF *self, unsigned slot, const uint32_t *)
{
    if (!self->ret[slot]) ++gFact[ftNoGc];
    return self->ret[slot];
}
inline uint32_t ChildGc(XF *self, unsigned, const uint32_t *a) { return P(XP(self->word[0] + a[0])); }
inline uint32_t GcName(XF *self, unsigned slot, const uint32_t *)
{
    ++gFact[ftName];
    if (self->word[0] >= kWordCount) ++gFact[ftLong];
    return self->ret[slot];
}
inline uint32_t GcInto(XF *self, unsigned, const uint32_t *a)
{
    ++gFact[ftInto];
    if (self->word[1]) static_cast<cRZString *>(Ptr(a[0]))->mString.assign(NameAt(self->word[0]));
    return 0;
}
inline uint32_t GcKey(XF *self, unsigned slot, const uint32_t *)
{
    ++gFact[ftGc];
    return self->ret[slot];
}
// The id of objA (slot 66): the traversal just made switches to its alternate vtable (its slot 16 is called through the vtable
// read before this call).
inline uint32_t ObjId(XF *self, unsigned slot, const uint32_t *)
{
    if (self->word[0]) {
        UseAlt(kNew0 + (X(kFw).word[0] + 3) % 4);
        ++gFact[ftFlip66];
    }
    return self->ret[slot];
}
inline uint32_t GcValue(XF *self, unsigned slot, const uint32_t *)
{
    if (self->word[2]) {
        UseAlt(kObj);
        ++gFact[ftFlip15];
    }
    return self->ret[slot];
}
inline uint32_t ListsQuery(XF *self, unsigned, const uint32_t *a)
{
    if (self->word[0]) {
        PutP(Ptr(a[1]), XP(kList18));
        ++X(kList18).refs;
    } else {
        ++gFact[ftQiNull];
    }
    return self->ret[0];
}
// The framework hands out the next new traversal (counted for the caller).
inline uint32_t FwClass(XF *self, unsigned slot, const uint32_t *a)
{
    ++gFact[ftNew];
    if (Word(gSelf + 0x38) == Word(gSelf + 0x3c)) ++gFact[ftGrow];
    else ++gFact[ftPlain];
    XF &t = X(kNew0 + self->word[0]++ % 4);
    ++t.refs;
    PutP(Ptr(a[2]), &t);
    return self->ret[slot];
}
inline uint32_t Trav16(XF *self, unsigned, const uint32_t *)
{
    if (self->word[0]) {
        UseAlt(*self);
        ++gFact[ftFlip16];
    }
    return 0;
}
inline uint32_t Trav17(XF *self, unsigned, const uint32_t *a)
{
    self->ret[19] = a[0];
    return 0;
}
inline uint32_t Trav20(XF *self, unsigned slot, const uint32_t *)
{
    if (!self->ret[slot]) ++gFact[ftTraversalZero];
    return self->ret[slot];
}

// Every delete lands in the event log, in order among the fakes' calls (a string's free against a traversal's release).
inline void LogDelete(void *block)
{
    const int index = BlockIndex(block);
    Ev(evFreed), Ev(index >= 0 ? uint32_t(index) : 0xdeadu);
}

// ---- a case ----
struct GcDraw {
    unsigned name;
    uint32_t key;
    bool value, writes, flip15;
};
struct ChildDraw {
    uint32_t kind, skip29;
    unsigned cat, gcs;
    GcDraw gc[3];
};
struct TDraw {
    bool nonzero, flip16;
};
struct Draw {
    bool noExt;
    unsigned n1, n2;
    uint32_t flagWord, objId;
    ChildDraw child[4];
    unsigned existing, room;
    uint32_t existKey[3];
    bool qiWrites;
    uint32_t fwRet;
    TDraw nt[4];
    uint32_t outMask, flipMask;
    unsigned throwAt, failAt;
    bool flip66;
    unsigned relThrow; // 0 the counts and releases never fail, 1 the releases may, 2 the counts too
};

inline Draw DrawUpdate(std::mt19937 &rng)
{
    Draw d{};
    d.noExt = rng() % 10 == 0;
    d.n1 = rng() % 10 == 0 ? 0 : 1 + rng() % 4;
    d.n2 = rng() % 6 == 0 ? rng() % 5 : d.n1;
    d.flagWord = (rng() % 2 ? 0 : 1 + rng() % 255) | (rng() % 2 ? uint32_t(rng()) << 8 : 0);
    d.objId = rng() | 1;
    for (ChildDraw &c : d.child) {
        c.kind = rng() % 2 ? 0xa : rng() % 2 ? 0 : 1 + rng() % 9;
        c.skip29 = rng() % 4 == 0 ? ((rng() % 2 ? 1 : 1 + rng() % 255) | (rng() % 2 ? uint32_t(rng()) << 8 : 0))
                                  : (rng() % 2 ? uint32_t(rng()) << 8 : 0);
        c.cat = DrawName(rng);
        c.gcs = rng() % 5 == 0 ? 0 : 1 + rng() % 3;
        for (GcDraw &g : c.gc) {
            g.name = DrawName(rng);
            g.key = 1 + rng() % 4;
            g.value = rng() % 3 != 0, g.writes = rng() % 3 != 0, g.flip15 = rng() % 8 == 0;
        }
    }
    d.existing = rng() % 3 == 0 ? 0 : 1 + rng() % 3;
    d.room = rng() % 3 == 0 ? 0 : 1 + rng() % 2;
    for (uint32_t &k : d.existKey) k = 1 + rng() % 4;
    d.qiWrites = rng() % 6 != 0;
    d.fwRet = rng() % 2 ? 0 : rng() | 1;
    for (TDraw &t : d.nt) t.nonzero = rng() % 4 != 0, t.flip16 = rng() % 8 == 0;
    d.outMask = rng();
    d.flipMask = rng() & rng() & rng();
    d.throwAt = rng() % 4 == 0 ? 1 + rng() % 120 : 0;
    d.failAt = rng() % 6 == 0 ? 1 + rng() % 6 : 0;
    d.relThrow = rng() % 3;
    d.flip66 = rng() % 6 == 0;
    return d;
}

// A traversal's count: logs the vector's next slot (stored before the count, as the vector's own push does).
inline uint32_t Trav1(XF *self, unsigned, const uint32_t *)
{
    const uint32_t end = Word(gSelf + 0x38);
    if (end && end != Word(gSelf + 0x3c)) Ev(Rec(Word(Ptr(end))));
    return uint32_t(++self->refs);
}

inline void SetTraversal(XF &t, bool nonzero, bool flip, uint32_t key)
{
    Set(t, 1, "", 0, &Trav1);
    Set(t, 16, "d", 0, &Trav16);
    t.word[0] = flip;
    Set(t, 17, "d", 0, &Trav17);
    Set(t, 3, "p");
    Set(t, 19, "", key);
    Set(t, 20, "", nonzero ? 1 : 0, &Trav20);
}

inline void Lay(const Draw &d, bool camera, std::mt19937 &fill)
{
    gSelf = static_cast<uint8_t *>(XP(kObj));
    LayWords();
    static const char *const longNames[] = {"wheel_attachment_point_name_of_the_left_front", "another_long_attribute_name_over_fifteen",
                                            "LONG_UPPERCASE_NAME_FOR_THE_CASE_TESTS_X", "wheel_attachment_point_name_of_the_left_front_"};
    for (unsigned i = 0; i < 4; ++i) std::strcpy(gText + 0x10 * kLongNames[i], longNames[i]);
    XF &obj = X(kObj);
    Lead(obj, 2, &X(kReal));
    obj.table[9] = reinterpret_cast<void *>(&Prim<0>::S9);
    obj.alt[9] = reinterpret_cast<void *>(&Prim<0x100>::S9);
    if (camera) {
        obj.table[10] = reinterpret_cast<void *>(&Prim<0>::S10C);
        obj.alt[10] = reinterpret_cast<void *>(&Prim<0x100>::S10C);
    } else {
        obj.table[10] = reinterpret_cast<void *>(&Prim<0>::S10A);
        obj.alt[10] = reinterpret_cast<void *>(&Prim<0x100>::S10A);
    }
    obj.word[0] = d.outMask, obj.word[1] = d.flipMask, obj.word[2] = 0;
    Set(X(kReal), 12, "", P(XP(kNode)));
    XF &node = X(kNode);
    Set(node, 34, "", d.noExt ? 0 : P(XP(kExt)), &NodeExt);
    Set(node, 28, "", P(XP(kObjA)));
    Set(node, 46, "", d.flagWord);
    XF &ext = X(kExt);
    Set(ext, 51, "", 0, &ExtCount);
    ext.word[0] = d.n1, ext.word[1] = d.n2, ext.word[7] = 0;
    Set(ext, 20, "d", 0, &ExtChild);
    Set(X(kUnkA), 18, "", P(XP(kLists)));
    Lead(X(kObjA), 1, &X(kUnkA));
    Set(X(kObjA), 66, "", d.objId, &ObjId);
    X(kObjA).word[0] = d.flip66;
    Set(X(kLists), 0, "dp", 0, &ListsQuery);
    X(kLists).word[0] = d.qiWrites;
    Set(X(kFw), 3, "ddp", d.fwRet, &FwClass);
    X(kFw).word[0] = 0;
    for (unsigned c = 0; c < 4; ++c) {
        const ChildDraw &cd = d.child[c];
        XF &ch = X(kChild0 + c);
        Set(ch, 28, "", cd.kind, &Child28);
        Set(ch, 29, "", cd.skip29, &Child29);
        Set(ch, 27, "", NameP(cd.cat));
        Set(ch, 31, "", cd.gcs, &Child31);
        Set(ch, 12, "d", 0, &ChildGc);
        ch.word[0] = kGc0 + 3 * c;
        for (unsigned j = 0; j < 3; ++j) {
            const GcDraw &gd = cd.gc[j];
            XF &g = X(kGc0 + 3 * c + j);
            Set(g, 19, "", NameP(gd.name), &GcName);
            g.word[0] = gd.name, g.word[1] = gd.writes, g.word[2] = gd.flip15;
            Set(g, 20, "p", 0, &GcInto);
            Set(g, 16, "", gd.key, &GcKey);
            Set(g, 15, "", gd.value ? P(XP(kVal0 + 3 * c + j)) : 0, &GcValue);
        }
    }
    for (unsigned k = 0; k < 4; ++k) SetTraversal(X(kNew0 + k), d.nt[k].nonzero, d.nt[k].flip16, 0);
    for (unsigned i = 0; i < 3; ++i) SetTraversal(X(kOld0 + i), true, false, d.existKey[i]);
    Lead(X(kOut), 1, &X(kOutUnk));
    LayVector(gSelf + 0x34, fill, d.existing, d.room, [&](unsigned i) { return P(XP(kOld0 + i)); });
}

template <bool Camera> void TestUpdate(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    struct HookGuard {
        HookGuard() { gDeletes->Hook(&LogDelete); }
        ~HookGuard() { gDeletes->Hook(nullptr); }
    } hookGuard;
    static const char *const names[] = {"no extension", "no children", "name by reference (the flag)", "name by text",
                                        "child skipped by kind", "child skipped by flag", "child without entries",
                                        "entry matched a held traversal", "a traversal made", "pushed in place",
                                        "pushed with growth", "traversal with count 0", "outlet found (slot 10)",
                                        "outlet not found", "vtable switched at the value", "vtable switched at the finder",
                                        "count changed between reads", "list not written", "long name",
                                        "traversal vtable switched", "vector null at the start", "a call throws",
                                        "an allocation fails", "traversal vtable switched at the id"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        const Draw d = DrawUpdate(rng);
        Blob out[2];
        int how = 0;
        uint32_t facts[ftCount] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, kFw);
            std::mt19937 fill(seed * 7 + 71);
            Lay(d, Camera, fill);
            if (d.relThrow) AllowCountThrows();
            std::memset(gFact, 0, sizeof(gFact));
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x34, gProbe[1] = gSelf + 0x38;
            gFailAt = d.failAt;
            gNews = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = d.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *)>(B2().update)(gSelf + 0x5c, nullptr);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) {
                how = ended;
                std::memcpy(facts, gFact, sizeof(facts));
            }
            DumpVector(b, gSelf + 0x34);
            DumpBlocks(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        const auto hit = [&](size_t i, bool c) {
            if (c) paths.Hit(i);
        };
        hit(0, facts[ftNoExt]), hit(1, facts[ftZeroCount]);
        if (Camera) paths.hits[2] = 40;
        else hit(2, facts[ftInto]);
        hit(3, facts[ftName]);
        if (Camera) hit(4, facts[ftKindSkip]), paths.hits[5] = 40;
        else paths.hits[4] = 40, hit(5, facts[ftFlagSkip]);
        hit(6, facts[ftNoGc]);
        hit(7, facts[ftGc] > facts[ftNew]);
        hit(8, facts[ftNew]), hit(9, facts[ftPlain]), hit(10, facts[ftGrow]);
        hit(11, facts[ftTraversalZero]), hit(12, facts[ftOut]), hit(13, facts[ftNoOut]);
        hit(14, facts[ftFlip15]), hit(15, facts[ftFlip9]), hit(16, facts[ftDrift]);
        hit(17, facts[ftQiNull]), hit(18, facts[ftLong]), hit(19, facts[ftFlip16]);
        hit(20, d.existing + d.room == 0), hit(21, how == 1), hit(22, how == 2), hit(23, facts[ftFlip66]);
        if (!svcfx::Same(ctx, out[0], out[1], r.name, seed)) return;
    }
    paths.Check(ctx, "update");
}

} // namespace fu
using fu::TestUpdate;
} // namespace axf
