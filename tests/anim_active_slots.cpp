// The vtable route of nGZSceneDBAnim::cActiveAnim (lane 261122e: the class is real C++ inheritance, src/sg/cActiveAnim.h):
// every slot of the class's three vtables that is not pure, called through the vtable the object carries: the game's
// (0xe67e74 primary, 0xe67e9c the cIGZUnknown, 0xe67eac the cIActiveAnim face, as the game's constructor 0xa288f0 stores
// them) on the original side, ours (the compiler's, as our constructor stores them: tests/anim_active_life.cpp) on our
// side, `this` the face the slot belongs to. A slot-order mistake in the class or its interface, a dropped override (a
// pure slot) or a wrong vtordisp thunk calls the wrong body here. It also covers the bodies that only our vtables reach:
// the image's shared bodies (AddRef 0x9e14d0, Release 0x9e16b0, face slots 1-6, 12, 13, 16-18 among them ChannelAt 5
// 0x2b73d0 and ChannelCount 16 0x2b7530, primary slot 5) and the compiler's scalar deleting destructor in primary slot
// 0. Fixture: tests/anim_active_fixture.h (the layouts of
// tests/anim_active_channels.cpp, the face at +0x40 or shifted with its vtordisp).
#include "anim_active_fixture.h"

namespace {

using namespace aafx;

// The cases: the face (0 primary, 1 the cIGZUnknown, 2 the cIActiveAnim face), the slot, the stack arguments and what
// the slot returns ('v' nothing, 'd' a word, 'p' a pointer, 'b' a bool in al).
struct SlotCase {
    uint8_t face, slot, args;
    char ret;
};
constexpr SlotCase kCases[] = {
    {0, 0, 1, 'p'},  {0, 1, 1, 'd'},  {0, 2, 1, 'v'},  {0, 3, 1, 'v'},  {0, 4, 0, 'v'},  {0, 5, 0, 'p'},
    {0, 6, 1, 'p'},  {0, 7, 2, 'd'},  {0, 8, 0, 'd'},  {1, 0, 2, 'b'},  {1, 1, 0, 'd'},  {1, 2, 0, 'd'},
    {2, 1, 1, 'v'},  {2, 2, 1, 'v'},  {2, 3, 1, 'v'},  {2, 4, 1, 'v'},  {2, 5, 1, 'p'},  {2, 6, 1, 'p'},
    {2, 7, 1, 'v'},  {2, 8, 1, 'v'},  {2, 9, 1, 'v'},  {2, 11, 1, 'v'}, {2, 12, 0, 'd'}, {2, 13, 0, 'p'},
    {2, 14, 0, 'd'}, {2, 15, 1, 'd'}, {2, 16, 0, 'd'}, {2, 17, 0, 'd'}, {2, 18, 0, 'p'},
};
constexpr unsigned kCaseCount = std::size(kCases);

DIFF_TEST(ActiveAnim_Slots, 0xa28ac0)
{
    LoadBodies(ctx);
    Scope scope;
    svcfx::Globals globals;
    // one path per case, then: freed (primary slot 0 with flag 1, or the last Release), throws, shifted face
    const char *names[kCaseCount + 3];
    static char labels[kCaseCount][16];
    for (unsigned i = 0; i < kCaseCount; ++i) {
        std::snprintf(labels[i], sizeof(labels[i]), "face %u slot %u", kCases[i].face, kCases[i].slot);
        names[i] = labels[i];
    }
    names[kCaseCount] = "freed", names[kCaseCount + 1] = "throws", names[kCaseCount + 2] = "shifted face";
    Paths<kCaseCount + 3> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const SlotCase &k = kCases[seed % kCaseCount];
        ClearDraw c = DrawClear(rng, false);
        c.object.shellFace = false;
        c.object.owners = rng() % 2;
        // a list but now and then (the primary slots' forwards don't check for one)
        c.object.keys = (k.face == 0 && k.slot != 0) || rng() % 8 != 0;
        c.object.active = rng() % 3 ? 0 : rng() % 2 ? 1 : rng();
        c.object.hold = rng() % 3 ? rng() % 4 : rng();
        // an index inside the channels for the slots that take one unchecked (ChannelAt, RemoveChannelAt)
        const bool indexed = k.face == 2 && (k.slot == 5 || k.slot == 6 || k.slot == 9);
        if (indexed && c.count == 0) c.count = 1;
        const uint32_t index = c.count ? rng() % c.count : 0;
        const uint32_t refs = rng() % 4 == 0 ? 1 : 2 + rng() % 5;
        const bool freeing = (k.face == 0 && k.slot == 0) ? rng() % 2 != 0 : (k.face == 1 && k.slot == 2 && refs == 1);
        uint32_t a[2];
        a[0] = rng() % 2 ? rng() % 8 : rng();
        a[1] = rng() % 2 ? 0 : rng();
        if (k.face == 0 && k.slot == 0) a[0] = freeing ? 1 : (rng() % 2 ? 0 : 4);
        if (k.face == 0 && (k.slot == 1 || k.slot == 7)) a[0] = rng() % 4 ? P(&gF[fAnim0 + rng() % kAnims]) : 0;
        if (k.face == 1 && k.slot == 0) {
            const unsigned pick = rng() % 4;
            a[0] = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : pick == 2 ? 0xfd558ff3 : rng();
            a[1] = rng() % 6 ? P(gArea + 0x300) : 0;
        }
        if (k.face == 2 && (k.slot == 2 || k.slot == 3)) a[0] = Drawn(a[0]);
        if (k.face == 2 && k.slot == 4) a[0] = rng() % 3 ? P(&gF[fList]) : 0;
        if (indexed) a[0] = index;
        // (a null channel is AddChannel's crash: the channel is told its animation unchecked)
        if (k.face == 2 && (k.slot == 7 || k.slot == 8)) a[0] = P(Channel(rng() % kChannels));
        if (k.face == 2 && k.slot == 15) a[0] = rng() % 5 ? P(Channel(rng() % kChannels)) : 0;
        if (k.face == 2 && k.slot == 11) a[0] = c.release;
        const uint32_t throwAt = rng() % 3 == 0 ? 1 + rng() % 6 : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartActive(side);
            if (freeing) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(0x80)); });
            std::mt19937 fill(seed * 7 + 31);
            LayClear(fill, c);
            Put(gSelf + 8, refs);
            uint8_t *const face = Face() + c.object.faceShift;
            // the vtables the side's constructor stores (the game's, or the compiler's for our class)
            PutP(gSelf, side ? &VTF_AafxVt : GameAddress<void>(kVTable));
            PutP(gSelf + 0x38, side ? &VTF_AafxVtUnknown : GameAddress<void>(kVTableUnknown));
            PutP(face, side ? &VTF_AafxVtFace : GameAddress<void>(kVTableFace));
            uint8_t *const self = k.face == 0 ? gSelf : k.face == 1 ? gSelf + 0x38 : face;
            void *const fn = (*reinterpret_cast<void *const *const *>(self))[k.slot];
            Put(gArea + 0x300, 0x5a5a5a5a);
            Blob &b = out[side];
            uint32_t got = 0;
            gProbe[0] = gSelf + 0x18;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                switch (k.args) {
                case 0: got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(self, nullptr); break;
                case 1: got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(self, nullptr, a[0]); break;
                default:
                    got = reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(self, nullptr, a[0],
                                                                                                          a[1]);
                    break;
                }
            });
            gProbe[0] = nullptr;
            if (!side) how = ended;
            b.push_back(k.ret == 'v' ? 0 : k.ret == 'b' ? got & 0xff : k.ret == 'p' ? Rec(got) : got);
            b.push_back(Rec(Word(gArea + 0x300)));
            DumpAll(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(seed % kCaseCount);
        if (freeing && how == 0) paths.Hit(kCaseCount);
        if (how == 1) paths.Hit(kCaseCount + 1);
        if (c.object.faceShift) paths.Hit(kCaseCount + 2);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}

} // namespace
