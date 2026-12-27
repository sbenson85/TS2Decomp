// The vtable route of cActiveAnimSkeletal (lane 261122i: real C++ inheritance, src/sg/cActiveAnimSkeletal.h): the slots
// of the class's three vtables, called through the vtable the object carries: the image's (as its constructor stores
// them: the primary 0xe64c7c, the cIGZUnknown's 0xe64ca8, the cIActiveAnim face's 0xe64cb8, with the image's three
// vbtables) on the original side, ours (the compiler's) on our side, `this` the face the slot belongs to. A slot-order
// mistake, a dropped override or a wrong thunk calls the wrong body here; it also covers the compiler's scalar deleting
// destructor in primary slot 0 (and through the unknown's Release) and the base's shared bodies as this class's vtables
// hold them. Update (face 10) runs on a request without a resource. Left out: primary slot 9 (Step: the Step tests call
// it through both classes' primary vtables, tests/anim_active_skel_step.cpp) and face slots 7-9 (they link real
// channels: ActiveAnim_Slots and tests/anim_active_channels.cpp). The fakes and dumps: tests/anim_active_attr_fx.h and
// anim_active_attr_life.h.
#include "anim_active_attr_life.h"
#include "sg/cActiveAnimSkeletal.h"

namespace {

using namespace axf;
using vtfaces::SlotCase;

enum : unsigned { kOwnerX = 30, kChanX = 40 };

constexpr SlotCase kCases[] = {
    {0, 0, 1, 'p'},  {0, 1, 1, 'd'},  {0, 2, 1, 'v'},  {0, 3, 1, 'v'},  {0, 4, 0, 'v'},  {0, 5, 0, 'p'},
    {0, 6, 1, 'p'},  {0, 7, 2, 'd'},  {0, 8, 0, 'd'},  {1, 0, 2, 'b'},  {1, 1, 0, 'd'},  {1, 2, 0, 'd'},
    {2, 0, 1, 'd'},  {2, 1, 1, 'v'},  {2, 2, 1, 'v'},  {2, 3, 1, 'v'},  {2, 4, 1, 'v'},  {2, 5, 1, 'p'},
    {2, 6, 1, 'p'},  {2, 10, 0, 'v'}, {2, 11, 1, 'v'}, {2, 12, 0, 'p'}, {2, 13, 0, 'p'}, {2, 14, 0, 'd'},
    {2, 15, 1, 'd'}, {2, 16, 0, 'd'}, {2, 17, 0, 'd'}, {2, 18, 0, 'p'},
};
constexpr unsigned kCaseCount = std::size(kCases);
constexpr uint32_t kSize = 0x54, kIid = 0x5c15462c;

// The image's tables (the constructor's stores) and ours (tests/anim_active_fixture.h names them for the linker).
struct Tables {
    const void *vt, *vtUnknown, *vtFace, *vbt, *vbtFace, *vbtPart;
};
Tables Image()
{
    return {GameAddress<void>(0xe64c7c), GameAddress<void>(0xe64ca8), GameAddress<void>(0xe64cb8),
            GameAddress<void>(0xe64d04), GameAddress<void>(0xe64d14), GameAddress<void>(0xe64d1c)};
}
Tables Ours() { return {&VTF_SkelVt, &VTF_SkelVtUnknown, &VTF_SkelVtFace, &VTF_SkelVbt, &VTF_SkelVbtFace, &VTF_SkelVbtPart}; }

DIFF_TEST(ActiveAnimSkeletal_Slots, 0x9f7d90)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    // one path per case, then: freed, data members laid, channels laid
    const char *names[kCaseCount + 3];
    static char labels[kCaseCount][16];
    for (unsigned i = 0; i < kCaseCount; ++i) {
        std::snprintf(labels[i], sizeof(labels[i]), "face %u slot %u", kCases[i].face, kCases[i].slot);
        names[i] = labels[i];
    }
    names[kCaseCount] = "freed", names[kCaseCount + 1] = "data members", names[kCaseCount + 2] = "channels";
    Paths<kCaseCount + 3> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed + 52000);
        const SlotCase &k = kCases[seed % kCaseCount];
        const uint32_t refs = rng() % 4 == 0 ? 1 : 2 + rng() % 5;
        const bool freeing = (k.face == 0 && k.slot == 0) ? rng() % 2 != 0 : (k.face == 1 && k.slot == 2 && refs == 1);
        const bool chanSlot = k.face == 2 && (k.slot == 5 || k.slot == 6 || k.slot == 15 || k.slot == 16);
        const unsigned channels = chanSlot ? 1 + rng() % 4 : 0;
        // (Advance and Update read the owner unchecked)
        const bool owner = (k.face == 2 && (k.slot == 0 || k.slot == 10)) || rng() % 5 != 0;
        const unsigned data = rng() % 3 == 0 ? rng() & 3 : 3;
        // (the primary slots past the destructor read the event keys unchecked)
        const bool keys = (k.face == 0 && k.slot != 0) || rng() % 5 != 0;
        const uint32_t hold = rng() % 3 ? rng() % 4 : rng();
        const uint32_t result = rng() % 3 ? rng() : 0;
        uint32_t a[7] = {};
        for (uint32_t &w : a) w = rng() % 2 ? rng() % 8 : rng();
        if (k.face == 0 && k.slot == 0) a[0] = freeing ? 1 : (rng() % 2 ? 0 : 4);
        if (k.face == 0 && (k.slot == 1 || k.slot == 7)) a[0] = rng() % 4 ? P(XP(50 + rng() % 4)) : 0;
        if (k.face == 1 && k.slot == 0) {
            const unsigned pick = rng() % 4;
            a[0] = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : pick == 2 ? kIid : rng();
            a[1] = rng() % 6 ? P(gArea + 0x300) : 0;
        }
        if (k.face == 2 && k.slot == 4) a[0] = rng() % 3 ? P(&gF[fList]) : 0;
        if (k.face == 2 && (k.slot == 5 || k.slot == 6)) a[0] = rng() % channels;
        if (k.face == 2 && k.slot == 15) a[0] = rng() % 4 ? P(XP(kChanX + rng() % 5)) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartX(side, ~0u);
            if (freeing) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 41);
            LayDerived(fill);
            // the tables the side's constructor stores (the image's, or the compiler's for our class)
            const Tables t = side ? Ours() : Image();
            PutP(gSelf, t.vt);
            PutP(gSelf + 4, t.vbt);
            Put(gSelf + 0x3c, 0), Put(gSelf + 0x44, 0);
            PutP(gSelf + 0x40, t.vtUnknown);
            PutP(gSelf + 0x48, t.vtFace);
            PutP(gSelf + 0x4c, t.vbtFace);
            PutP(gSelf + 0x50, t.vbtPart);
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
            // the class's members: the two data faces (each with its unknown)
            for (unsigned i = 0; i < 2; ++i) {
                Lead(X(10 + i), 1, &gX[14 + i]);
                PutP(gSelf + 0x34 + 4 * i, (data >> i & 1) ? XP(10 + i) : nullptr);
            }
            // the owner (Advance: its slot 2 with the time; Update: no resource, slot 34)
            Set(X(kOwnerX), 2, "d", result, [](XF *s, unsigned, const uint32_t *v) { return s->ret[2] ^ v[0]; });
            Set(X(kOwnerX), 34, "");
            Put(gArea + 0x300, 0x5a5a5a5a);
            uint8_t *const self = k.face == 0 ? gSelf : k.face == 1 ? gSelf + 0x40 : gSelf + 0x48;
            Blob &b = out[side];
            uint32_t got = 0;
            gProbe[0] = gSelf + 0x34;
            Ended(b, [&] { got = vtfaces::CallSlot(self, k.slot, k.args, a); });
            gProbe[0] = nullptr;
            b.push_back(k.ret == 'v' ? 0 : k.ret == 'b' ? got & 0xff : k.ret == 'p' ? Rec(got) : got);
            b.push_back(Rec(Word(gArea + 0x300)));
            if (!freeing)
                for (uint32_t i = 0; i < kSize; i += 4) b.push_back(Rec(VtWord(Word(gSelf + i))));
            DumpFakes(b);
            DumpXs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(seed % kCaseCount);
        if (freeing) paths.Hit(kCaseCount);
        if (data) paths.Hit(kCaseCount + 1);
        if (channels) paths.Hit(kCaseCount + 2);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}

} // namespace
