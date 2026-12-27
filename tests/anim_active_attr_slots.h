// The vtable route of cActiveAnimAttribute and cActiveAnimCamera (lane 261122i: real C++ inheritance,
// src/sg/cActiveAnimAttribute.h, cActiveAnimCamera.h): the slots of the class's three vtables, called through the
// vtable the object carries: the image's (as its constructor stores them: the primary, the cIGZUnknown's, the
// cIActiveAnim face's, with the image's three vbtables) on the original side, ours (the compiler's) on our side, `this`
// the face the slot belongs to. A slot-order mistake, a dropped override or a wrong thunk calls the wrong body here; it
// also covers the compiler's scalar deleting destructor in primary slot 0 (and through the unknown's Release), the
// shared face slot 0 body (0x9f6f40) as each class's vtable reaches it, and the base's shared bodies as this class's
// vtables hold them. The bodies with their own tests run on one branch each: FindOutlet (primary 9) on an empty node
// list, MakeChannel (primary 10) up to the framework's GetClassObject (which throws: the channel would be a real
// cChannelUberAttribute), Update (face 10) on an owner without an attribute extension. Left out: face slots 7-9 (they
// link real channels: ActiveAnim_Slots and tests/anim_active_channels.cpp).
#pragma once
#include "anim_active_attr_life.h"

namespace axf {
namespace fs {

using vtfaces::SlotCase;

enum : unsigned { kOwnerX = 30, kNodes = 31, kBaseX = 32, kOutletX = 33, kTargetX = 34, kNodeX = 35, kChanX = 40 };

// Primary 9 and 10 take 7 and 5 (Camera 4) stack words: args 7 and 5 here, the Camera's 10 called with 4.
constexpr SlotCase kCases[] = {
    {0, 0, 1, 'p'},  {0, 1, 1, 'd'},  {0, 2, 1, 'v'},  {0, 3, 1, 'v'},  {0, 4, 0, 'v'},  {0, 5, 0, 'p'},
    {0, 6, 1, 'p'},  {0, 7, 2, 'd'},  {0, 8, 0, 'd'},  {0, 9, 7, 'v'},  {0, 10, 5, 'v'}, {1, 0, 2, 'b'},
    {1, 1, 0, 'd'},  {1, 2, 0, 'd'},  {2, 0, 1, 'd'},  {2, 1, 1, 'v'},  {2, 2, 1, 'v'},  {2, 3, 1, 'v'},
    {2, 4, 1, 'v'},  {2, 5, 1, 'p'},  {2, 6, 1, 'p'},  {2, 10, 0, 'v'}, {2, 11, 1, 'v'}, {2, 12, 0, 'p'},
    {2, 13, 0, 'p'}, {2, 14, 0, 'd'}, {2, 15, 1, 'd'}, {2, 16, 0, 'd'}, {2, 17, 0, 'd'}, {2, 18, 0, 'p'},
};
constexpr unsigned kCaseCount = std::size(kCases);

// Our tables of the class (tests/anim_active_fixture.h names them for the linker).
struct OurTables {
    const void *vt, *vtUnknown, *vtFace, *vbt, *vbtFace, *vbtPart;
};
inline OurTables Ours(bool camera)
{
    if (camera) return {&VTF_CamVt, &VTF_CamVtUnknown, &VTF_CamVtFace, &VTF_CamVbt, &VTF_CamVbtFace, &VTF_CamVbtPart};
    return {&VTF_AttrVt, &VTF_AttrVtUnknown, &VTF_AttrVtFace, &VTF_AttrVbt, &VTF_AttrVbtFace, &VTF_AttrVbtPart};
}

template <bool Camera> void TestSlots(difftest::Context &ctx)
{
    const Rvas &r = Camera ? kCamera : kAttribute;
    LoadBodies2<Camera>(ctx);
    Scope scope;
    svcfx::Globals globals;
    // one path per case, then: freed, data faces laid, traversals laid, channels laid
    const char *names[kCaseCount + 4];
    static char labels[kCaseCount][16];
    for (unsigned i = 0; i < kCaseCount; ++i) {
        std::snprintf(labels[i], sizeof(labels[i]), "face %u slot %u", kCases[i].face, kCases[i].slot);
        names[i] = labels[i];
    }
    names[kCaseCount] = "freed", names[kCaseCount + 1] = "data faces", names[kCaseCount + 2] = "traversals";
    names[kCaseCount + 3] = "channels";
    Paths<kCaseCount + 4> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed + 50000);
        const SlotCase &k = kCases[seed % kCaseCount];
        const uint32_t refs = rng() % 4 == 0 ? 1 : 2 + rng() % 5;
        const bool freeing = (k.face == 0 && k.slot == 0) ? rng() % 2 != 0 : (k.face == 1 && k.slot == 2 && refs == 1);
        const bool chanSlot = k.face == 2 && (k.slot == 5 || k.slot == 6 || k.slot == 15 || k.slot == 16);
        const unsigned channels = chanSlot ? 1 + rng() % 4 : 0;
        // (Advance and Update read the owner unchecked)
        const bool owner = (k.face == 2 && (k.slot == 0 || k.slot == 10)) || rng() % 5 != 0;
        const unsigned faces = rng() % 3 == 0 ? rng() & 15 : 15;
        const unsigned traversals = rng() % 3 == 0 ? 0 : 1 + rng() % 3, room = rng() % 2;
        // (the primary slots past the destructor read the event keys unchecked, as in tests/anim_active_slots.cpp)
        const bool keys = (k.face == 0 && k.slot != 0) || rng() % 5 != 0;
        const uint32_t hold = rng() % 3 ? rng() % 4 : Drawn(rng());
        const uint32_t result = rng() % 3 ? Drawn(rng()) : 0;
        uint32_t a[7] = {};
        for (uint32_t &w : a) w = rng() % 2 ? rng() % 8 : Drawn(rng());
        if (k.face == 0 && k.slot == 0) a[0] = freeing ? 1 : (rng() % 2 ? 0 : 4);
        if (k.face == 0 && (k.slot == 1 || k.slot == 7)) a[0] = rng() % 4 ? P(XP(50 + rng() % 4)) : 0;
        if (k.face == 1 && k.slot == 0) {
            const unsigned pick = rng() % 4;
            a[0] = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : pick == 2 ? r.iid : Drawn(rng());
            a[1] = rng() % 6 ? P(gArea + 0x300) : 0;
        }
        if (k.face == 2 && k.slot == 4) a[0] = rng() % 3 ? P(&gF[fList]) : 0;
        if (k.face == 2 && (k.slot == 5 || k.slot == 6)) a[0] = rng() % channels;
        if (k.face == 2 && k.slot == 15) a[0] = rng() % 4 ? P(XP(kChanX + rng() % 5)) : 0;
        const unsigned category = rng() % kWordCount, name = rng() % kWordCount;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            LayWords();
            if (freeing) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 37);
            LayDerived(fill);
            // the tables the side's constructor stores (the image's, or the compiler's for our class)
            const OurTables o = Ours(Camera);
            PutP(gSelf, side ? o.vt : GameAddress<void>(r.vTable));
            PutP(gSelf + 4, side ? o.vbt : GameAddress<void>(r.vbTable));
            Put(gSelf + 0x50, 0), Put(gSelf + 0x58, 0);
            PutP(gSelf + 0x54, side ? o.vtUnknown : GameAddress<void>(r.vTableUnknown));
            PutP(gSelf + 0x5c, side ? o.vtFace : GameAddress<void>(r.vTableFace));
            PutP(gSelf + 0x60, side ? o.vbtFace : GameAddress<void>(r.vbTable60));
            PutP(gSelf + 0x64, side ? o.vbtPart : GameAddress<void>(r.vbTable64));
            // the base's members
            Put(gSelf + 8, refs);
            Put(gSelf + 0xc, 0);
            PutP(gSelf + 0x10, owner ? XP(kOwnerX) : nullptr);
            for (uint32_t off : {0x14u, 0x18u, 0x1cu, 0x24u, 0x28u, 0x2cu}) Put(gSelf + off, 0);
            if (channels) {
                uint8_t *const at = gArea + 0x280;
                for (unsigned i = 0; i < channels; ++i) PutP(at + 4 * i, XP(kChanX + i));
                PutP(gSelf + 0x14, at), PutP(gSelf + 0x18, at + 4 * channels), PutP(gSelf + 0x1c, at + 4 * channels);
            }
            PutP(gSelf + 0x20, keys ? &gF[fKeys] : nullptr);
            Put(gSelf + 0x30, hold);
            // the class's members: the traversals (released by the destructor) and the data faces (each with its unknown)
            LayVector(gSelf + 0x34, fill, traversals, room, [&](unsigned i) { return P(XP(20 + i)); });
            for (unsigned i = 0; i < 4; ++i) {
                Lead(X(10 + i), 1, &gX[14 + i]);
                PutP(gSelf + 0x40 + 4 * i, (faces >> i & 1) ? XP(10 + i) : nullptr);
            }
            // the owner (Advance: its slot 2 with the time; Update: no attribute extension, slot 34), the node list
            Set(X(kOwnerX), 2, "d", result, [](XF *s, unsigned, const uint32_t *v) { return s->ret[2] ^ v[0]; });
            Set(X(kOwnerX), 34, "");
            Set(X(kNodes), 20, "");
            Put(gArea + 0x300, 0x5a5a5a5a);
            Put(gArea + 0x310, 0x5a5a5a5a);
            uint8_t *const self = k.face == 0 ? gSelf : k.face == 1 ? gSelf + 0x54 : gSelf + 0x5c;
            Blob &b = out[side];
            uint32_t got = 0;
            gProbe[0] = gSelf + 0x34;
            Ended(b, [&] {
                if (k.face == 0 && k.slot == 10) gThrowAt = 1; // the framework's GetClassObject (below)
                if (k.face == 0 && k.slot == 9) {
                    using Fn = void(__fastcall *)(void *, void *, void *, void *, const char *, const char *, uint32_t, void *,
                                                  void **);
                    reinterpret_cast<Fn>(vtfaces::SlotOf(self, 9))(self, nullptr, XP(kOwnerX), XP(kNodes), WordAt(category),
                                                                   WordAt(name), a[4], XP(kBaseX),
                                                                   reinterpret_cast<void **>(gArea + 0x310));
                } else if (k.face == 0 && k.slot == 10) {
                    if (Camera) {
                        using Fn = void(__fastcall *)(void *, void *, void *, void *, void *, void *);
                        reinterpret_cast<Fn>(vtfaces::SlotOf(self, 10))(self, nullptr, XP(kOwnerX), XP(kNodeX), XP(kTargetX),
                                                                        XP(kOutletX));
                    } else {
                        using Fn = void(__fastcall *)(void *, void *, void *, void *, void *, void *, uint32_t);
                        reinterpret_cast<Fn>(vtfaces::SlotOf(self, 10))(self, nullptr, XP(kOwnerX), XP(kNodeX), XP(kTargetX),
                                                                        XP(kOutletX), a[4]);
                    }
                } else {
                    got = vtfaces::CallSlot(self, k.slot, k.args, a);
                }
            });
            gProbe[0] = nullptr;
            gThrowAt = 0;
            b.push_back(k.ret == 'v' ? 0 : k.ret == 'b' ? got & 0xff : k.ret == 'p' ? Rec(got) : got);
            b.push_back(Rec(Word(gArea + 0x300))), b.push_back(Rec(Word(gArea + 0x310)));
            if (!freeing) {
                for (uint32_t i = 0; i < 0x68; i += 4) b.push_back(Rec(VtWord(Word(gSelf + i))));
                DumpVector(b, gSelf + 0x34);
            }
            DumpFakes(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(seed % kCaseCount);
        if (freeing) paths.Hit(kCaseCount);
        if (faces) paths.Hit(kCaseCount + 1);
        if (traversals) paths.Hit(kCaseCount + 2);
        if (channels) paths.Hit(kCaseCount + 3);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}

} // namespace fs
using fs::TestSlots;
} // namespace axf
