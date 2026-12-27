// Fixture part 2 of the animation tests (lane 261121a, row AN-6a): the active animations (src/sg/cActiveAnim.h). It
// builds on tests/anim_events_fixture.h (the fakes, the sides, the allocators) and adds:
//   - its own fakes, gF (ids 0x500 + i), so every role has one;
//   - shells: objects laid in gArea whose vtable (gShellVt) forwards each slot to a fake, so an object can have the
//     layout the code reads (a vbptr at +4, a channel's fields) while its calls are logged as the fake's;
//   - the active animation at gSelf (gObj by default; the base layout, vbtable gRow[0]), its face's vtable copy (gFaceVt: the image's
//     vtordisp thunks, our bodies on our side), the channel records (cChannelUber's fields) and the vectors.
// Left for AN-6b and later (the derived classes): a target-node fake with bone extensions over tests/sgfx.h, a
// recording event handler, and the timer (a fake or the real cAnimTimer).
#pragma once
#include "anim_events_fixture.h"
#include "sg/AnimChannels.h"
#include "sg/cActiveAnim.h"
#include "ts_services_fixture.h"
#include "vtable_faces.h"

#include <utility>

namespace aafx {

using namespace evfx;
using nGZSceneDBAnim::cActiveAnim;
using nGZSceneDBAnim::cActiveAnimAdapters;
using nGZSceneDBAnim::cChannelUber;

constexpr uint32_t kVTable = 0xe67e74, kVTableUnknown = 0xe67e9c, kVTableFace = 0xe67eac;
constexpr unsigned kFaceSlots = 19;

// Our class's three vtables (the compiler's, src/sg/cActiveAnim.h), named for the linker as the constructor is. A word
// that is one of them is recorded as the game's vtable of the same face (VtWord): the game's and ours compare as one,
// a vtable stored at the wrong face does not.
// The converted subclasses whose tests dump through this fixture (DumpAll) are mapped here too (tests/vtable_faces.h):
// cActiveAnimAttribute and cActiveAnimCamera (lane 261122i), with the interfaces' own tables the most-derived
// constructors store while they build the virtual bases.
#define AAFX_TABLES(X)                                                                                                    \
    X(AafxVt, "??_7cActiveAnim@nGZSceneDBAnim@@6B@", 0xe67e74)                                                              \
    X(AafxVtUnknown, "??_7cActiveAnim@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe67e9c)                                          \
    X(AafxVtFace, "??_7cActiveAnim@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe67eac)                                           \
    X(AafxIGZUnknown, "??_7cIGZUnknown@@6B@", 0xd9b428)                                                                     \
    X(AafxIActiveAnim, "??_7cIActiveAnim@nGZSceneDBAnim@@6B01@@", 0xe64a88)                                                 \
    X(AafxIActiveAnimUnknown, "??_7cIActiveAnim@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64ad8)                                \
    X(AttrVt, "??_7cActiveAnimAttribute@nGZSceneDBAnim@@6B@", 0xe64f0c)                                                     \
    X(AttrVtUnknown, "??_7cActiveAnimAttribute@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64f3c)                                 \
    X(AttrVtFace, "??_7cActiveAnimAttribute@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64f4c)                                  \
    X(AttrVbt, "??_8cActiveAnimAttribute@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe64f98)                                      \
    X(AttrVbtFace, "??_8cActiveAnimAttribute@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe64fa8)                                 \
    X(AttrVbtPart, "??_8cActiveAnimAttribute@nGZSceneDBAnim@@7BcIActiveAnimAttribute@1@@", 0xe64fb0)                        \
    X(AttrIUnknown, "??_7cIActiveAnimAttribute@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64eac)                                 \
    X(AttrIFace, "??_7cIActiveAnimAttribute@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64ebc)                                  \
    X(CamVt, "??_7cActiveAnimCamera@nGZSceneDBAnim@@6B@", 0xe64b48)                                                         \
    X(CamVtUnknown, "??_7cActiveAnimCamera@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64b78)                                     \
    X(CamVtFace, "??_7cActiveAnimCamera@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64b88)                                      \
    X(CamVbt, "??_8cActiveAnimCamera@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe64bd4)                                          \
    X(CamVbtFace, "??_8cActiveAnimCamera@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe64be4)                                     \
    X(CamVbtPart, "??_8cActiveAnimCamera@nGZSceneDBAnim@@7BcIActiveAnimCamera@1@@", 0xe64bec)                               \
    X(CamIUnknown, "??_7cIActiveAnimCamera@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64ae8)                                     \
    X(CamIFace, "??_7cIActiveAnimCamera@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64af8)                                      \
    X(SkelVt, "??_7cActiveAnimSkeletal@nGZSceneDBAnim@@6B@", 0xe64c7c)                                                      \
    X(SkelVtUnknown, "??_7cActiveAnimSkeletal@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64ca8)                                  \
    X(SkelVtFace, "??_7cActiveAnimSkeletal@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64cb8)                                   \
    X(SkelVbt, "??_8cActiveAnimSkeletal@nGZSceneDBAnim@@7BcActiveAnim@1@@", 0xe64d04)                                       \
    X(SkelVbtFace, "??_8cActiveAnimSkeletal@nGZSceneDBAnim@@7BcIActiveAnim@1@@", 0xe64d14)                                  \
    X(SkelVbtPart, "??_8cActiveAnimSkeletal@nGZSceneDBAnim@@7BcIActiveAnimSkeletal@1@@", 0xe64d1c)                          \
    X(SkelIUnknown, "??_7cIActiveAnimSkeletal@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe64c1c)                                  \
    X(SkelIFace, "??_7cIActiveAnimSkeletal@nGZSceneDBAnim@@6BcIActiveAnim@1@@", 0xe64c2c)
} // namespace aafx
VTFACES_TABLES(AAFX_TABLES);
namespace aafx {
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(AAFX_TABLES, w, w); }

// ---- the fakes ----
enum : unsigned {
    fFramework = 0, // the director framework (cIGZCOM: slot 3 GetClassObject)
    fKeys = 1,      // the event key list (cIEventKeyList face: 2, 7-13)
    fList = 2,      // the animation list at +0xc (5 element, 14 count)
    fAnim0 = 3,     // 3-6: other animations' faces (1, 2, 3 SetHold, 11 ClearChannels, 14 IsActive, 18 HeldAnims)
    fFace = 7,      // the real face when the vbtable leads to a shell (16 ChannelCount, 9 RemoveChannelAt)
    fOwner0 = 8,    // 8, 9: the channels' owners (primary slots 1, 12, 14, 16-18, 23-26)
    fOwnerUnk0 = 10, // 10, 11: the owners' cIGZUnknowns (their virtual base)
    fSub = 12,      // what the owner's (and the parent's) slot 18 returns (23, 26, 29, 64 as 31)
    fParent = 13,   // what the owner's slot 1 returns (18)
    fRef = 14,      // a channel's +0x14 reference (1)
    fUnknown = 15,  // the animation's cIGZUnknown when a vbtable leads to it (0 QueryInterface, 1, 2)
    fChan0 = 16,    // 16-19: the channels (1 AddRef, 2 Release)
    fLink = 20,     // the channel's link (the interface QueryInterface hands back)
    fLinkUnk = 21,  // the link's cIGZUnknown (2 Release)
    kF = 22
};
constexpr unsigned kAnims = 4, kChannels = 4, kOwners = 2;
inline Fake gF[kF];

// ---- the shells ----
// The held animations (sAnim0 + i) are shells too: a cIActiveAnim face with its own vbptr at +4, counted through it.
enum : unsigned { sOwner0 = 0, sSub = 2, sFace = 3, sLink = 4, sChan0 = 5, sAnim0 = 9, kShells = 13 };
constexpr uint32_t kShellAt[kShells] = {0x000, 0x010, 0x020, 0x030, 0x040, 0x080, 0x0c0,
                                        0x100, 0x140, 0x180, 0x190, 0x1a0, 0x1b0};
constexpr unsigned kShellFake[kShells] = {fOwner0, fOwner0 + 1, fSub,       fFace,      fLink,      fChan0,    fChan0 + 1,
                                          fChan0 + 2, fChan0 + 3, fAnim0, fAnim0 + 1, fAnim0 + 2, fAnim0 + 3};
constexpr unsigned kShellSlots = 72;
inline void *gShellVt[kShells][kShellSlots];
inline uint8_t *Shell(unsigned s) { return gArea + kShellAt[s]; }
inline uint8_t *Channel(unsigned i) { return Shell(sChan0 + i); }
inline uint8_t *Owner(unsigned i) { return Shell(sOwner0 + i); }

inline Fake *FakeOf(const void *shell)
{
    for (unsigned s = 0; s < kShells; ++s)
        if (shell == Shell(s)) return &gF[kShellFake[s]];
    std::fprintf(stderr, "aafx: a call on %p, not a shell\n", shell);
    std::abort();
}
// Slot S of a shell: the fake's slot T (T = S but for slots past the fake's 32).
template <unsigned T> struct Fwd {
    static uint32_t __fastcall F0(void *s, void *) { return Slot(FakeOf(s), T); }
    static uint32_t __fastcall F1(void *s, void *, uint32_t a) { return Slot(FakeOf(s), T, a); }
    static uint32_t __fastcall F2(void *s, void *, uint32_t a, uint32_t b) { return Slot(FakeOf(s), T, a, b); }
};
struct ShellSlot {
    unsigned slot;
    void *fn;
};
inline void ShellTable(unsigned s, std::initializer_list<ShellSlot> slots)
{
    for (unsigned i = 0; i < kShellSlots; ++i) gShellVt[s][i] = nullptr;
    for (const ShellSlot &x : slots) gShellVt[s][x.slot] = x.fn;
    PutP(Shell(s), gShellVt[s]);
}
#define AAFX_F0(S) ShellSlot{S, reinterpret_cast<void *>(&Fwd<S>::F0)}
#define AAFX_F1(S) ShellSlot{S, reinterpret_cast<void *>(&Fwd<S>::F1)}

// The held animations' slot 11 (ClearChannels(uint8_t)): the byte is the argument (the rest of its word is not).
inline uint32_t __fastcall HeldClear(Fake *s, void *, uint32_t release)
{
    const uint32_t v[] = {release & 0xff};
    return Dispatch(s, 11, v, 1);
}
inline uint32_t __fastcall ShellHeldClear(void *s, void *, uint32_t release) { return HeldClear(FakeOf(s), nullptr, release); }
inline uint8_t *HeldAnim(unsigned i) { return Shell(sAnim0 + i); }

// ---- the tables ----
// vbtables: 0 the object's, 1-2 the owners', 3 the face's own, 4 the link's, 5 the face shell's, 6-9 the held animations'
inline int32_t gRow[10][4];
inline void *gFaceVt[kFaceSlots];
inline void *gPrimaryVt[9];

// gRow[r] word 1 leading from `self` + 4 to `to` (word 2: `face`, from `self` + 4 too, when given).
inline void LeadRow(unsigned r, const void *self, const void *to, const void *face = nullptr)
{
    gRow[r][0] = -4;
    gRow[r][1] = int32_t(P(to) - P(static_cast<const uint8_t *>(self) + 4));
    gRow[r][2] = face ? int32_t(P(face) - P(static_cast<const uint8_t *>(self) + 4)) : 0;
    gRow[r][3] = 0;
}

// Our face slots as the image's vtordisp thunks run them: `this` less the vtordisp just before the face.
inline void *Adjusted(void *face)
{
    uint8_t *const f = static_cast<uint8_t *>(face);
    return f - Word(f - 4);
}
using Adapt = cActiveAnimAdapters;
inline void __fastcall OursAdd(void *f, void *, cIGZUnknown *c) { Adapt::AddChannel(Adjusted(f), nullptr, c); }
inline void __fastcall OursInsert(void *f, void *, cIGZUnknown *c) { Adapt::InsertChannelFront(Adjusted(f), nullptr, c); }
inline void __fastcall OursRemoveAt(void *f, void *, int32_t i) { Adapt::RemoveChannelAt(Adjusted(f), nullptr, i); }
inline void __fastcall OursClear(void *f, void *, uint32_t r) { Adapt::ClearChannels(Adjusted(f), nullptr, uint8_t(r)); }
inline uint32_t __fastcall OursIsActive(void *f, void *) { return Adapt::IsActive(Adjusted(f), nullptr); }
inline int32_t __fastcall OursFind(void *f, void *, cIGZUnknown *c) { return Adapt::FindChannel(Adjusted(f), nullptr, c); }

// The face's table: the image's thunks (slot 16 ChannelCount, 3 SetHold... the image's on both sides), our bodies
// behind the same adjustment on our side.
inline void FaceTable(int side)
{
    for (unsigned i = 0; i < kFaceSlots; ++i) gFaceVt[i] = ImageSlot(kVTableFace, i);
    if (side) {
        gFaceVt[7] = reinterpret_cast<void *>(&OursAdd);
        gFaceVt[8] = reinterpret_cast<void *>(&OursInsert);
        gFaceVt[9] = reinterpret_cast<void *>(&OursRemoveAt);
        gFaceVt[11] = reinterpret_cast<void *>(&OursClear);
        gFaceVt[14] = reinterpret_cast<void *>(&OursIsActive);
        gFaceVt[15] = reinterpret_cast<void *>(&OursFind);
    }
}

// The bodies under test, per side (0 the image's, 1 ours).
struct Bodies {
    void *construct, *destruct, *deleting, *findOwner, *keys[7], *add, *insert, *removeAt, *clear, *isActive,
        *findChannel, *qi, *setAnim;
};
inline Bodies gBodies[2];
inline int gSide = 0;
inline void LoadBodies(difftest::Context &ctx)
{
    static const uint32_t keyRvas[7] = {0xa28b00, 0xa28e00, 0xa28e10, 0xa28df0, 0xa28c50, 0xa28c60, 0xa28cc0};
    Bodies &o = gBodies[0];
    o.construct = ctx.Original<void *>(0xa288f0), o.destruct = ctx.Original<void *>(0xa289f0);
    o.deleting = ctx.Original<void *>(0xa28ac0), o.findOwner = ctx.Original<void *>(0xa28cd0);
    for (unsigned i = 0; i < 7; ++i) o.keys[i] = ctx.Original<void *>(keyRvas[i]);
    o.add = ctx.Original<void *>(0xa28b10), o.insert = ctx.Original<void *>(0xa28bc0);
    o.removeAt = ctx.Original<void *>(0xa28e20), o.clear = ctx.Original<void *>(0xa28ef0);
    o.isActive = ctx.Original<void *>(0xa28cb0), o.findChannel = ctx.Original<void *>(0xa28c70);
    o.qi = ctx.Original<void *>(0xa28d90), o.setAnim = ctx.Original<void *>(0xa26700);
    Bodies &u = gBodies[1];
    using A = cActiveAnimAdapters;
    u.construct = const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnim_Constructor);
    u.destruct = Addr(&A::Destruct), u.deleting = Addr(&A::DeletingDestructor), u.findOwner = Addr(&A::FindOwnerIndexFrom);
    u.keys[0] = Addr(&A::EventKeysPushBack), u.keys[1] = Addr(&A::EventKeysRemoveAt);
    u.keys[2] = Addr(&A::EventKeysEraseFrom), u.keys[3] = Addr(&A::EventKeysClear);
    u.keys[4] = Addr(&A::EventKeysGetAt), u.keys[5] = Addr(&A::EventKeysFind), u.keys[6] = Addr(&A::EventKeysCount);
    u.add = Addr(&A::AddChannel), u.insert = Addr(&A::InsertChannelFront);
    u.removeAt = Addr(&A::RemoveChannelAt), u.clear = Addr(&A::ClearChannels);
    u.isActive = Addr(&A::IsActive), u.findChannel = Addr(&A::FindChannel);
    u.qi = Addr(&A::QueryInterface), u.setAnim = Addr(&cChannelUber::SetActiveAnim);
}
inline const Bodies &Side() { return gBodies[gSide]; }

inline uint8_t *gSelf = gObj; // the object (a heap block for the deleting destructor)
// The face's body place (object + 0x40) and the unknown's (+0x38); the face itself is where gRow[0] word 2 leads.
inline uint8_t *Face() { return gSelf + 0x40; }
inline uint8_t *UnknownAt() { return gSelf + 0x38; }

// The face shell's slot 16 (the object's channels, counted) and 9 (the side's RemoveChannelAt on the object).
inline uint32_t FaceCount(Fake *, unsigned, const uint32_t *) { return (Word(gSelf + 0x18) - Word(gSelf + 0x14)) / 4; }
inline uint32_t FaceRemove(Fake *, unsigned, const uint32_t *a)
{
    reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(Side().removeAt)(Face(), nullptr, int32_t(a[0]));
    return 0;
}
// The framework's GetClassObject: the key list into *ppv (word 0 set) and word 1 returned; with word 2, it throws after
// the store (the constructor's unwind then releases the list).
inline uint32_t GetClassObject(Fake *self, unsigned, const uint32_t *a)
{
    if (self->word[0]) PutP(Ptr(a[2]), &gF[fKeys]);
    if (self->word[2]) {
        Ev(evThrow);
        throw 7;
    }
    return self->word[1];
}
// The key list's Clear (slot 11) and an animation's Release (slot 2) for the destructor: word 3 set stores word 4 into
// the object's +0x20 (a callee that changes the list under the destructor).
inline uint32_t KeysClear(Fake *self, unsigned, const uint32_t *)
{
    if (self->word[3]) Put(gSelf + 0x20, self->word[4]);
    return 0;
}
inline uint32_t AnimRelease(Fake *self, unsigned, const uint32_t *)
{
    if (self->word[3]) Put(gSelf + 0x20, self->word[4]);
    return uint32_t(--self->refs);
}
// The animation's QueryInterface: word 1 into *ppv (word 2 set), word 0 returned.
inline uint32_t QueryLink(Fake *self, unsigned, const uint32_t *a)
{
    if (self->word[2]) Put(Ptr(a[1]), self->word[1]);
    return self->word[0];
}
inline uint32_t AnimHeld(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }
// A slot 1 that is no AddRef (the owner's: its parent): the result set, not the count.
inline uint32_t Result(Fake *self, unsigned slot, const uint32_t *) { return self->ret[slot]; }
// The sub's second table (its slot 23 logged as the sub's slot 27, the rest as the first table) and the owner's slot 1
// that, with gSubSwap, flips the sub's vtable between the two at every ask: a vtable read before an ask and one after
// it then call different slots.
inline void *gSubAltVt[kShellSlots];
inline bool gSubSwap = false;
inline uint32_t OwnerParent(Fake *self, unsigned slot, const uint32_t *)
{
    if (gSubSwap) PutP(Shell(sSub), Word(Shell(sSub)) == P(gSubAltVt) ? static_cast<void *>(gShellVt[sSub]) : gSubAltVt);
    return self->ret[slot];
}
// A channel's Release that logs its link words (+0x18 the animation, +0x1c the link) as it finds them.
inline uint32_t ChannelRelease(Fake *self, unsigned, const uint32_t *)
{
    const uint8_t *const ch = Channel(unsigned(self - &gF[fChan0]));
    Ev(Rec(Word(ch + 0x18))), Ev(Rec(Word(ch + 0x1c)));
    return uint32_t(--self->refs);
}

inline void *__fastcall DirectorFramework(void *, void *) { return &gF[fFramework]; }

// The side's start: the fakes, their slots, the shells, the tables. Every call of a fake may throw (gThrowAt) but the
// unknowns' and the channels' AddRef and Release.
inline void StartActive(int side)
{
    StartSide();
    gSide = side;
    gSelf = gObj;
    std::memset(gArea, 0, sizeof(gArea)); // (the channels' words are dumped by every case: none left from the last)
    for (unsigned i = 0; i < kF; ++i) gF[i].Reset(0x500 + i);
    svcfx::AddRange(gF, sizeof(gF), 0x12000000);
    svcfx::AddRange(gShellVt, sizeof(gShellVt), 0x13000000);
    svcfx::AddRange(gRow, sizeof(gRow), 0x14000000);
    svcfx::AddRange(gFaceVt, sizeof(gFaceVt), 0x15000000);
    svcfx::AddRange(gPrimaryVt, sizeof(gPrimaryVt), 0x16000000);
    svcfx::AddRange(gSubAltVt, sizeof(gSubAltVt), 0x17000000);
    svcfx::detail::gDirectorVT[12] = reinterpret_cast<void *>(&DirectorFramework);
    // Narrowed (lane 261210f): the key list's out pointer is a local in ours, the member's address in the image; the
    // fake writes through it and the constructor stores what it wrote, so only its presence is compared.
    gF[fFramework].Set(3, "ddo", 0, &GetClassObject);
    Fake &k = gF[fKeys];
    k.Set(7, "d", 0x7007), k.Set(8, "p", 0x8008), k.Set(9, "d"), k.Set(10, "d"), k.Set(11, ""), k.Set(12, "pd", 0xc00c);
    k.Set(13, "", 0xd00d);
    gF[fList].Set(14, ""), gF[fList].Set(5, "d");
    for (unsigned i = 0; i < kAnims; ++i) {
        Fake &a = gF[fAnim0 + i];
        a.Set(3, "d"), a.Set(11, "d"), a.Set(14, ""), a.Set(18, "", 0, &AnimHeld);
        a.table[11] = reinterpret_cast<void *>(&HeldClear);
        // The shell: the face's slots, its vbptr leading to the fake itself (AddRef and Release logged as its 1 and 2).
        ShellTable(sAnim0 + i, {AAFX_F1(3), ShellSlot{11, reinterpret_cast<void *>(&ShellHeldClear)}, AAFX_F0(14),
                                AAFX_F0(18)});
        LeadRow(6 + i, HeldAnim(i), &a);
        PutP(HeldAnim(i) + 4, gRow[6 + i]);
    }
    gF[fFace].Set(16, "", 0, &FaceCount), gF[fFace].Set(9, "d", 0, &FaceRemove);
    for (unsigned i = 0; i < kOwners; ++i) {
        Fake &o = gF[fOwner0 + i];
        o.Set(1, "", P(&gF[fParent]), &OwnerParent), o.noThrow[1] = false;
        o.Set(12, "d"), o.Set(14, "d"), o.Set(16, "d"), o.Set(17, "d"), o.Set(18, ""), o.Set(23, "p", ~0u);
        o.Set(24, ""), o.Set(25, "p", ~0u), o.Set(26, "");
        ShellTable(sOwner0 + i, {AAFX_F0(1), AAFX_F1(12), AAFX_F1(14), AAFX_F1(16), AAFX_F1(17), AAFX_F0(18),
                                 AAFX_F1(23), AAFX_F0(24), AAFX_F1(25), AAFX_F0(26)});
        LeadRow(1 + i, Owner(i), &gF[fOwnerUnk0 + i]);
        PutP(Owner(i) + 4, gRow[1 + i]);
    }
    Fake &sub = gF[fSub];
    sub.Set(23, "p"), sub.Set(26, "d"), sub.Set(27, "p"), sub.Set(29, "p"), sub.Set(31, "p", 0x64646464);
    ShellTable(sSub, {AAFX_F1(23), AAFX_F1(26), AAFX_F1(29), ShellSlot{64, reinterpret_cast<void *>(&Fwd<31>::F1)}});
    for (unsigned i = 0; i < kShellSlots; ++i) gSubAltVt[i] = gShellVt[sSub][i];
    gSubAltVt[23] = reinterpret_cast<void *>(&Fwd<27>::F1);
    gSubSwap = false;
    gF[fParent].Set(18, "");
    gF[fRef].noThrow[1] = false;
    gF[fUnknown].Set(0, "dp", 0, &QueryLink);
    ShellTable(sFace, {AAFX_F0(16), AAFX_F1(9)});
    LeadRow(5, Shell(sFace), &gF[fUnknown]);
    PutP(Shell(sFace) + 4, gRow[5]);
    ShellTable(sLink, {});
    LeadRow(4, Shell(sLink), &gF[fLinkUnk]);
    PutP(Shell(sLink) + 4, gRow[4]);
    for (unsigned i = 0; i < kChannels; ++i) ShellTable(sChan0 + i, {AAFX_F0(1), AAFX_F0(2)});
    FaceTable(side);
}

// ---- laying ----
// A vector's three words at `at`: null (count and room 0), else a block of count + room entries, `entry(i)` each.
template <class Entry> void LayVector(uint8_t *at, std::mt19937 &fill, unsigned count, unsigned room, Entry &&entry)
{
    if (count + room == 0) {
        Put(at, 0), Put(at + 4, 0), Put(at + 8, 0);
        return;
    }
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub(4 * (count + room))); });
    for (unsigned i = 0; i < count + room; ++i) Put(block + 4 * i, i < count ? entry(i) : Drawn(fill()));
    PutP(at, block), PutP(at + 4, block + 4 * count), PutP(at + 8, block + 4 * (count + room));
}
inline unsigned VectorCount(const uint8_t *at) { return (Word(at + 4) - Word(at)) / 4; }

// A channel record: its shell's vtable kept, the owner (or null), the flag byte, the mode, the reference.
struct ChannelDraw {
    int owner; // -1 none
    uint8_t flag;
    uint32_t mode;
    bool ref;
};
inline void LayChannel(unsigned i, std::mt19937 &fill, const ChannelDraw &d)
{
    uint8_t *const ch = Channel(i);
    for (uint32_t o = 4; o < 0x40; o += 4) Put(ch + o, Drawn(fill()));
    if (d.owner >= 0) PutP(ch + 8, Owner(unsigned(d.owner)));
    else Put(ch + 8, 0);
    // (the flag byte inside a filler word, and the mode: data, registered so neither is read as an address)
    Put(ch + 0xc, Drawn((Word(ch + 0xc) & ~0xffu) | d.flag));
    Put(ch + 0x10, Drawn(d.mode));
    if (d.ref) PutP(ch + 0x14, &gF[fRef]);
    else Put(ch + 0x14, 0);
}
inline ChannelDraw DrawChannel(std::mt19937 &rng)
{
    ChannelDraw d;
    d.owner = rng() % 5 == 0 ? -1 : int(rng() % kOwners);
    d.flag = rng() % 2 ? 0 : uint8_t(1 + rng() % 255);
    d.mode = rng() % 2 ? 2 : rng() % 3 == 0 ? rng() : rng() % 4;
    d.ref = rng() % 3 != 0;
    return d;
}

// The object at gSelf (gObj unless a case moves it): filler, the image's vtables, vbtable gRow[0] (word 2 leading to
// the face shell when `shellFace`, else to the face at +0x40 + `faceShift`, a derived layout's), the members given, the
// vtordisps (0, and `faceShift` for the face). The face's own vbptr (face + 4) leads to the unknown fake (gRow[3]).
struct ObjectDraw {
    bool shellFace = false;
    uint32_t faceShift = 0; // a multiple of 8, at most 0x30
    bool owners = false;    // +0xc the animation list
    uint32_t active = 0;    // +0x10
    bool keys = true;       // +0x20
    uint32_t hold = 0;      // +0x30
};
inline uint8_t *RealFaceAt(const ObjectDraw &d) { return d.shellFace ? Shell(sFace) : Face() + d.faceShift; }
inline void LayObject(std::mt19937 &fill, const ObjectDraw &d)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gSelf + i, Drawn(fill()));
    Put(gSelf, P(GameAddress<void>(kVTable)));
    LeadRow(0, gSelf, UnknownAt(), RealFaceAt(d));
    PutP(gSelf + 4, gRow[0]);
    Put(gSelf + 8, fill() & 0xffff); // the reference count: a small number (counted, so never a drawn word after)
    Put(gSelf + 0xc, d.owners ? P(&gF[fList]) : 0);
    Put(gSelf + 0x10, Drawn(d.active)); // data (registered: never read as an address)
    for (uint32_t o : {0x14u, 0x18u, 0x1cu, 0x24u, 0x28u, 0x2cu}) Put(gSelf + o, 0); // empty vectors until laid
    Put(gSelf + 0x20, d.keys ? P(&gF[fKeys]) : 0);
    Put(gSelf + 0x30, Drawn(d.hold));
    Put(gSelf + 0x34, 0);
    Put(gSelf + 0x38, P(GameAddress<void>(kVTableUnknown)));
    if (d.shellFace) return;
    uint8_t *const face = Face() + d.faceShift;
    Put(face - 4, d.faceShift);
    PutP(face, gFaceVt);
    LeadRow(3, face, &gF[fUnknown]);
    PutP(face + 4, gRow[3]);
}
// The channel vector (+0x14) of `count` channels (channel i % 4 at entry i) and `room` spare entries.
inline void LayChannels(std::mt19937 &fill, unsigned count, unsigned room, const uint8_t *order = nullptr)
{
    LayVector(gSelf + 0x14, fill, count, room, [&](unsigned i) { return P(Channel(order ? order[i] : i % kChannels)); });
}
inline void LayHeld(std::mt19937 &fill, unsigned count, unsigned room)
{
    LayVector(gSelf + 0x24, fill, count, room, [&](unsigned i) { return P(HeldAnim(i % kAnims)); });
}

// ---- dumping ----
inline void DumpVector(Blob &b, const uint8_t *at)
{
    if (!Word(at)) return b.push_back(0xfffffff0u);
    const unsigned n = VectorCount(at);
    b.push_back(n), b.push_back((Word(at + 8) - Word(at)) / 4);
    for (unsigned i = 0; i < n; ++i) b.push_back(Rec(Word(static_cast<const uint8_t *>(Ptr(Word(at))) + 4 * i)));
}
inline void DumpFakes(Blob &b)
{
    for (const Fake &f : gF) b.push_back(uint32_t(f.refs));
}
// The object's words (the vectors' words with `vectors`), its vectors' entries, the channels' words, the fakes' counts.
inline void DumpAll(Blob &b, bool vectors = true)
{
    for (uint32_t i = 0; i < 0x80; i += 4)
        if (vectors || ((i < 0x14 || i >= 0x20) && (i < 0x24 || i >= 0x30))) b.push_back(Rec(VtWord(Word(gSelf + i))));
    if (vectors) DumpVector(b, gSelf + 0x14), DumpVector(b, gSelf + 0x24);
    for (unsigned i = 0; i < kChannels; ++i)
        for (uint32_t o = 0; o < 0x40; o += 4) b.push_back(Rec(Word(Channel(i) + o)));
    DumpFakes(b);
}

// ---- ClearChannels ----
// The owners' answers for a case (per owner): the index slot 23 / 25 finds, slot 18's sub, slots 24 and 26.
struct OwnerDraw {
    uint32_t index, sub, busy24, busy26;
};
inline OwnerDraw DrawOwner(std::mt19937 &rng)
{
    OwnerDraw o;
    o.index = rng() % 3 == 0 ? ~0u : rng() % 4;
    o.sub = rng() % 3 == 0 ? 0 : P(Shell(sSub));
    o.busy24 = rng() % 4 == 0 ? 1 + rng() % 3 : 0;
    o.busy26 = rng() % 4 == 0 ? 1 : 0;
    return o;
}
inline void SetOwner(unsigned i, const OwnerDraw &o)
{
    Fake &f = gF[fOwner0 + i];
    f.ret[23] = f.ret[25] = o.index, f.ret[18] = o.sub, f.ret[24] = o.busy24, f.ret[26] = o.busy26;
}

// The case's channels, owners and held animations, laid alike on both sides.
struct ClearDraw {
    ObjectDraw object;
    unsigned count, room, held, heldRoom;
    uint8_t order[8];
    ChannelDraw channels[kChannels];
    OwnerDraw owners[kOwners];
    uint32_t parentSub, holds[kAnims], release;
    uint32_t throwAt;
};
inline ClearDraw DrawClear(std::mt19937 &rng, bool destructor)
{
    ClearDraw c;
    c.object.shellFace = !destructor && rng() % 4 == 0;
    c.object.faceShift = !c.object.shellFace && rng() % 3 == 0 ? 8 * (1 + rng() % 6) : 0;
    c.count = rng() % 6 == 0 ? 0 : rng() % 4 == 0 ? 1 : 2 + rng() % 5;
    c.room = rng() % 3;
    for (unsigned i = 0; i < c.count; ++i) c.order[i] = uint8_t(rng() % kChannels);
    for (ChannelDraw &ch : c.channels) ch = DrawChannel(rng);
    for (OwnerDraw &o : c.owners) o = DrawOwner(rng);
    c.parentSub = rng() % 3 == 0 ? 0 : P(Shell(sSub));
    c.held = rng() % 4 == 0 ? 0 : 1 + rng() % 5;
    c.heldRoom = rng() % 2;
    for (uint32_t &h : c.holds) h = rng() % 3 == 0 ? 0 : rng() % 2 ? 1 : rng() % 2 ? 2 + rng() % 4 : rng();
    c.release = (rng() % 2 ? 0 : 1 + rng() % 255) | (rng() % 2 ? rng() << 8 : 0);
    c.throwAt = rng() % 3 == 0 ? 1 + rng() % 40 : 0;
    return c;
}
inline void LayClear(std::mt19937 &fill, const ClearDraw &c)
{
    LayObject(fill, c.object);
    for (unsigned i = 0; i < kChannels; ++i) LayChannel(i, fill, c.channels[i]);
    for (unsigned i = 0; i < kOwners; ++i) SetOwner(i, c.owners[i]);
    gF[fParent].ret[18] = c.parentSub;
    for (unsigned i = 0; i < kAnims; ++i) gF[fAnim0 + i].ret[14] = c.holds[i];
    LayChannels(fill, c.count, c.room, c.order);
    LayHeld(fill, c.held, c.heldRoom);
}
// The paths a case takes when nothing throws (every channel is detached in order).
template <size_t N> void ClearPaths(Paths<N> &paths, const ClearDraw &c, bool release)
{
    paths.Hit(c.count == 0 ? 0 : c.count == 1 ? 1 : 2);
    for (unsigned i = 0; i < c.count; ++i) {
        const ChannelDraw &ch = c.channels[c.order[i]];
        if (ch.owner < 0) {
            paths.Hit(3);
            continue;
        }
        const OwnerDraw &o = c.owners[ch.owner];
        paths.Hit(ch.flag ? 4 : 5);
        if (o.index != ~0u) paths.Hit(6);
        if (ch.mode == 2) paths.Hit(o.sub ? 8 : 7);
        if (release) {
            if (o.busy24 || o.busy26) paths.Hit(12);
            else {
                paths.Hit(o.sub ? 10 : 9);
                if (c.parentSub) paths.Hit(11);
            }
        }
        if (!ch.ref) paths.Hit(18);
    }
    for (unsigned i = 0; i < c.held; ++i) paths.Hit(c.holds[i % kAnims] < 2 ? 13 : 14);
}

} // namespace aafx
