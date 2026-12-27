// The vtable route of nGZSceneDBAnim::cActiveAnimEvent (lane 261122g: real C++ inheritance, src/sg/cActiveAnimEvent.h):
// the slots of the class's three vtables, called through the vtable the object carries: the image's (0xe657a8 primary,
// 0xe657d8 the cIGZUnknown, 0xe657e8 the cIActiveAnim face, as the image's constructor 0xa09030 stores them) on the
// original side, ours (the compiler's, as our constructor stores them: tests/anim_active_event_life.cpp) on our side,
// `this` the face the slot belongs to, the virtual bases at the image's places or moved (vtordisps 8). A slot-order
// mistake, a dropped override or a wrong thunk calls the wrong body here; it also covers the compiler's scalar deleting
// destructor in primary slot 0 and the bodies only our vtables reach (the base's shared ones as this class's vtables
// hold them). Primary slot 9 (0xa09540; its paths are tests/anim_active_event_without_request.cpp's) only on its first
// branch: the owner without a clip (its slot 34 null), so the start time and +0x58 are set; this shows our vtable
// reaches it.
// Left out: face slots 7-9
// (they link real channels: ActiveAnim_Slots and tests/anim_active_channels.cpp). Fixture: tests/anim_active_event_fx.h.
#include "anim_active_event_fx.h"

namespace {

using namespace aefx;
using vtfaces::SlotCase;

constexpr SlotCase kCases[] = {
    {0, 0, 1, 'p'},  {0, 1, 1, 'd'},  {0, 2, 1, 'v'},  {0, 3, 1, 'v'},  {0, 4, 0, 'v'},  {0, 5, 0, 'p'},
    {0, 6, 1, 'p'},  {0, 7, 2, 'd'},  {0, 8, 0, 'd'},  {0, 10, 2, 'v'}, {1, 0, 2, 'b'},  {1, 1, 0, 'd'},
    {1, 2, 0, 'd'},  {2, 0, 1, 'v'},  {2, 1, 1, 'v'},  {2, 2, 1, 'v'},  {2, 3, 1, 'v'},  {2, 4, 1, 'v'},
    {2, 5, 1, 'p'},  {2, 6, 1, 'p'},  {2, 10, 0, 'v'}, {2, 11, 1, 'v'}, {2, 12, 0, 'p'}, {2, 13, 0, 'p'},
    {2, 14, 0, 'd'}, {2, 15, 1, 'd'}, {2, 16, 0, 'd'}, {2, 17, 0, 'd'}, {2, 18, 0, 'p'}, {0, 9, 1, 'v'},
};
constexpr unsigned kCaseCount = std::size(kCases);

// The owner's unknown's QueryInterface: the request stored, found.
uint32_t FoundRequest(XFake *, unsigned, const uint32_t *a)
{
    Put(static_cast<uint8_t *>(Ptr(a[1])), P(&gX[xRequest]));
    return 1;
}

DIFF_TEST(ActiveAnimEvent_Slots, 0xa093e0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    // one path per case, then: freed, a moved virtual base, channels laid
    const char *names[kCaseCount + 3];
    static char labels[kCaseCount][16];
    for (unsigned i = 0; i < kCaseCount; ++i) {
        std::snprintf(labels[i], sizeof(labels[i]), "face %u slot %u", kCases[i].face, kCases[i].slot);
        names[i] = labels[i];
    }
    names[kCaseCount] = "freed", names[kCaseCount + 1] = "moved bases", names[kCaseCount + 2] = "channels";
    Paths<kCaseCount + 3> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed + 40000);
        const SlotCase &k = kCases[seed % kCaseCount];
        const unsigned layout = rng() % 3;
        const uint32_t refs = rng() % 4 == 0 ? 1 : 2 + rng() % 5;
        const bool freeing = (k.face == 0 && k.slot == 0) ? rng() % 2 != 0 : (k.face == 1 && k.slot == 2 && refs == 1);
        // channels for the slots that read them (index or count); the others keep the vectors empty
        const bool chanSlot = k.face == 2 && (k.slot == 5 || k.slot == 6 || k.slot == 15 || k.slot == 16);
        const unsigned channels = chanSlot ? 1 + rng() % 4 : 0;
        // (Update and primary slot 9 read the owner unchecked)
        const bool owner = (k.face == 2 && k.slot == 10) || (k.face == 0 && k.slot == 9) || rng() % 5 != 0;
        const uint32_t busy = rng() % 3 == 0 ? 1 : 0;
        const bool keyPresent[5] = {rng() % 4 != 0, rng() % 5 != 0, rng() % 5 != 0, rng() % 5 != 0, rng() % 5 != 0};
        const uint64_t now = DrawDouble(rng);
        const uint32_t value = rng() % 3 == 0 ? rng() : rng() % 3;
        const uint32_t kind = rng() % 3, hold = rng() % 3 ? rng() % 4 : rng();
        uint32_t a[2];
        a[0] = rng() % 2 ? rng() % 8 : rng();
        a[1] = rng() % 2 ? 0 : rng();
        if (k.face == 0 && k.slot == 0) a[0] = freeing ? 1 : (rng() % 2 ? 0 : 4);
        if (k.face == 0 && (k.slot == 1 || k.slot == 7)) a[0] = rng() % 4 ? P(&gX[xKeyIn0 + rng() % kKeysIn]) : 0;
        if (k.face == 0 && k.slot == 10) a[1] = P(&gX[xRequest]);
        if (k.face == 1 && k.slot == 0) {
            const unsigned pick = rng() % 4;
            a[0] = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : pick == 2 ? 0xc8ebff47 : rng();
            a[1] = rng() % 6 ? P(gArea + 0x300) : 0;
        }
        if (k.face == 2 && k.slot == 1) a[0] = rng() % 2 ? uint32_t(int32_t(rng() % 200) - 100) : rng();
        if (k.face == 2 && k.slot == 4) a[0] = rng() % 3 ? P(&gF[fList]) : 0;
        if (k.face == 2 && (k.slot == 5 || k.slot == 6)) a[0] = rng() % channels;
        if (k.face == 2 && k.slot == 15) a[0] = rng() % 4 ? P(&gX[xChannel + rng() % 5]) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side);
            if (freeing) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 29);
            LayEvent(fill, layout, false);
            uint8_t *const unknown = UnknownOf(layout), *const face = FaceOf(layout);
            // the tables the side's constructor stores (the image's, or the compiler's for our class)
            PutP(gSelf, side ? &VTF_EventVt : GameAddress<void>(kEvVt));
            PutP(unknown, side ? &VTF_EventVtUnknown : GameAddress<void>(kEvUnkVt));
            PutP(face, side ? &VTF_EventVtFace : GameAddress<void>(kEvFaceVt));
            if (layout == 0) {
                PutP(gSelf + 4, side ? &VTF_EventVbt : GameAddress<void>(kEvVbt));
                PutP(gSelf + 0x70, side ? &VTF_EventVbtFace : GameAddress<void>(kEvVbtFace));
                PutP(gSelf + 0x74, side ? &VTF_EventVbtEvent : GameAddress<void>(kEvVbtEvent));
            }
            Put(gSelf + 8, refs);
            Put(gSelf + 0x30, hold);
            Put(gSelf + 0x10, owner ? P(&gX[xOwner]) : 0);
            Put(gSelf + 0x3c, keyPresent[0] ? P(&gX[xChannel]) : 0);
            for (unsigned i = 0; i < 4; ++i) Put(gSelf + 0x40 + 4 * i, keyPresent[1 + i] ? P(&gX[xKey0 + i]) : 0);
            if (channels) {
                uint8_t *const at = gArea + 0x280;
                for (unsigned i = 0; i < channels; ++i) Put(at + 4 * i, P(&gX[xChannel + i]));
                PutP(gSelf + 0x14, at), PutP(gSelf + 0x18, at + 4 * channels), PutP(gSelf + 0x1c, at + 4 * channels);
            }
            // the owner (Advance, Update): its unknown apart (its slot 2 takes the time), the request found
            XFake &own = gX[xOwner];
            own.Unknown(&gX[xOwnerUnk]);
            gX[xOwnerUnk].Set(0, "dp", 0, &FoundRequest);
            own.Set(2, "d"), own.Set(29, "", busy), own.Set(47, "", value);
            own.SetD(62, now, now ^ 1);
            if (k.face == 0 && k.slot == 9) own.Set(34, ""); // no clip: 0xa09540's first branch
            // the request (UpdateFromRequest): its kind, no clip (the update ends at once), its owner's slot 47
            XFake &req = gX[xRequest];
            req.Set(22, "", kind), req.Set(18, ""), req.Set(33, ""), req.Owner(&gX[xQOwner]);
            gX[xQOwner].Set(47, "", value ^ 0x55);
            // the base's key list's slots (the forwards)
            Put(gArea + 0x300, 0x5a5a5a5a);
            uint8_t *const self = k.face == 0 ? gSelf : k.face == 1 ? unknown : face;
            Blob &b = out[side];
            uint32_t got = 0;
            gProbe[0] = gSelf + 0x34;
            Ended(b, [&] { got = vtfaces::CallSlot(self, k.slot, k.args, a); });
            gProbe[0] = nullptr;
            b.push_back(k.ret == 'v' ? 0 : k.ret == 'b' ? got & 0xff : k.ret == 'p' ? Rec(got) : got);
            b.push_back(Rec(Word(gArea + 0x300)));
            if (!freeing) DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(seed % kCaseCount);
        if (freeing) paths.Hit(kCaseCount);
        if (layout) paths.Hit(kCaseCount + 1);
        if (channels) paths.Hit(kCaseCount + 2);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}

} // namespace
