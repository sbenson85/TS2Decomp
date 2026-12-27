#pragma once
// Shared fixture of the IK difftests (lane 261118n, rows AN-3f and AN-3g): tests/sg_ik_target.cpp (cIKTarget and
// cIKTargetConstProxy, cIKChainConstProxy's Construct and GetTypeInfo). Built on tests/anim_events_fixture.h (evfx:
// the allocators, the scripted fakes, the sides, the vtable and vbtable copies).
//   - the target is laid out alike on both sides in gTarget (0x200 bytes, a registered range), its primary vtable
//     gVt[0] (a copy of 0xe638e0) and its face's gVt[1] (a copy of 0xe638e8, 30 slots: the image's vtordisp thunks on
//     the original side, our bodies at the slots under test on ours; the vtordisp is 0 so a thunk and our body take the
//     same `this`), its vbptr gVbt[0] (the real words, word 1 perhaps shifted to move the face);
//   - names are cRZStrings built by our cRZString (their long buffers registered blocks); a name dumps as its words
//     (the buffer word a record when the text is long) and its text.
#include "anim_events_fixture.h"
#include "sg/cIKChain.h"
#include "sg/cIKChainConstProxy.h"
#include "sg/cIKTarget.h"
#include "sg/cIKTargetConstProxy.h"

#include <cstdint>
#include <random>
#include <string>

// ---- cIKTarget's tables (lane 261123n, real C++ inheritance) ----
// Our compiler's vtables and vbtable, each recorded as the image's table of the same face: an object our constructor or
// destructor stamped compares with one the image's stamped, and a table at the wrong face does not.
#define IKFX_TARGET_TABLES(X)                                                                                           \
    X(IKTargetVt, "??_7cIKTarget@nGZSceneDBAnim@@6B01@@", 0xe638e0)                                                    \
    X(IKTargetFaceVt, "??_7cIKTarget@nGZSceneDBAnim@@6BcIIKTarget@1@@", 0xe638e8)                                      \
    X(IKTargetVbt, "??_8cIKTarget@nGZSceneDBAnim@@7B@", 0xe63960)
VTFACES_TABLES(IKFX_TARGET_TABLES);
#define IKFX_CHAIN_TABLES(X)                                                                                            \
    X(IKChainVt, "??_7cIKChain@nGZSceneDBAnim@@6B01@@", 0xe63764)                                                       \
    X(IKChainFaceVt, "??_7cIKChain@nGZSceneDBAnim@@6BcIIKChain@1@@", 0xe6376c)                                          \
    X(IKChainVbt, "??_8cIKChain@nGZSceneDBAnim@@7B@", 0xe63838)
VTFACES_TABLES(IKFX_CHAIN_TABLES);

namespace ikfx {

// A word that is one of our compiler's IK tables as the image's (else the word).
inline uint32_t IKVtWord(uint32_t w)
{
    return VTFACES_MAP(IKFX_TARGET_TABLES, w, VTFACES_MAP(IKFX_CHAIN_TABLES, w, w));
}

using namespace evfx;
using nGZSceneDBAnim::cIKChainConstProxy;
using nGZSceneDBAnim::cIKTarget;
using nGZSceneDBAnim::cIKTargetConstProxy;

// The image's tables of cIKTarget (its primary vtable, its face's, its vbtable, and the interface's that the
// most-derived constructor first stores at the face).
constexpr uint32_t kTargetVt = 0xe638e0, kFaceVt = 0xe638e8, kTargetVbt = 0xe63960, kTargetBaseFaceVt = 0xe63864,
                   kTargetProxyVt = 0xe68504,
                   kChainProxyVt = 0xe685a4;
constexpr unsigned kFaceSlots = 30;
constexpr uint32_t kFace = 0xf0;                         // the face's offset in the target (vbtable word 1 + 4)
constexpr uint32_t kNameAt[6] = {0x14, 0x34, 0x54, 0x74, 0x94, 0xb4};

alignas(16) inline uint8_t gTarget[0x200];

inline void StartIK()
{
    StartSide();
    svcfx::AddRange(gTarget, sizeof(gTarget), 0x12000000);
}

// gVt[0] the primary table, gVt[1] the face's.
inline void TargetTables(int side)
{
    using A = nGZSceneDBAnim::cIKTargetAdapters;
    CopyVt(0, kTargetVt, 1, side, {{0, Addr(&A::DeletingDestructor)}});
    CopyVt(1, kFaceVt, kFaceSlots, side,
           {{0, Addr(&A::QueryInterface)}, {3, Addr(&A::Read)}, {4, Addr(&A::GetTypeInfo)}, {5, Addr(&A::Write)},
            {6, Addr(&A::GetOwnerInfo)}, {7, Addr(&A::SetOwner)}, {8, Addr(&A::SetFlag)}, {9, Addr(&A::SetName)},
            {10, Addr(&A::SetName3)}, {11, Addr(&A::SetName4)}, {12, Addr(&A::SetName5)}, {13, Addr(&A::SetName6)},
            {14, Addr(&A::GetOwner)}, {15, Addr(&A::GetFlag)}, {16, Addr(&A::GetName)},
            {17, Addr(&A::GetSwappedName)}, {18, Addr(&A::GetName3)}, {28, Addr(&A::Matches)},
            {29, Addr(&A::Accepts)}});
}

// Names worth testing: empty, one character, the side prefixes (and their edges), 15 and 16 characters, long.
inline const char *const kNames[] = {"", "x", "l", "r", "l_", "r_", "L_arm", "l_hand", "r_foot", "lr_", "_l_",
                                     "abcdefghijklmno", "abcdefghijklmnop", "l_cdefghijklmno", "r_cdefghijklmnop",
                                     "l_cdefghijklmn", "Hip_Root", "r_0123456789012345678901234567890123456789",
                                     "0123456789012345678901234567890123456789", "\xe9l_\xff"};
inline std::string DrawName(std::mt19937 &rng) { return kNames[rng() % std::size(kNames)]; }

// CRC-ish words worth testing: 0, all ones, the sign bit, small, drawn.
inline uint32_t DrawWord(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return 0;
    case 1: return 0xffffffffu;
    case 2: return 0x80000000u + rng() % 3;
    case 3: return rng() % 4;
    default: return Drawn(rng()); // a drawn word: it lands in the object as data, wherever the body stores it
    }
}

struct TargetDraw {
    std::string names[6];
    uint32_t crc[6], flag, refs;
    int owner; // -1 none, else the fake
    void Draw(std::mt19937 &rng)
    {
        for (std::string &n : names) n = rng() % 3 ? DrawName(rng) : std::string();
        for (uint32_t &c : crc) c = DrawWord(rng);
        if (rng() % 3 == 0) crc[rng() % 6] = crc[rng() % 6]; // equal CRCs
        flag = rng() % 3 == 0 ? 0 : DrawWord(rng);
        refs = rng() % 4 ? rng() % 5 : rng();
        owner = rng() % 3 ? 2 : -1;
    }
};

// A target at `self` as the most-derived class lays it: words drawn, the tables, vbptr gVbt[vbt], the fields, the
// names built, the vtordisp 0, the face's vtable at self + 4 + vbtable word 1.
inline void LayTarget(uint8_t *self, std::mt19937 &fill, unsigned vbt, const TargetDraw &d)
{
    for (uint32_t i = 0; i < cIKTarget::kSize; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, gVbt[vbt]);
    Put(self + 8, Drawn(d.refs));
    PutP(self + 0xc, d.owner < 0 ? nullptr : static_cast<void *>(&gFakes[d.owner]));
    Put(self + 0x10, Drawn(d.flag));
    for (unsigned i = 0; i < 6; ++i) BuildName(self + kNameAt[i], d.names[i].c_str());
    for (unsigned i = 0; i < 6; ++i) Put(self + 0xd4 + 4 * i, Drawn(d.crc[i]));
    const int32_t face = gVbt[vbt][1] + 4;
    Put(self + face - 4, 0), PutP(self + face, gVt[1]);
}

// A name's words (the buffer word as a record when the text is long) and its text.
inline void DumpName(Blob &b, const uint8_t *at)
{
    const uint32_t size = Word(at + 0x14), cap = Word(at + 0x18);
    b.push_back(Rec(Word(at)));
    for (uint32_t i = 4; i < 0x20; i += 4) b.push_back(i == 4 && cap > 15 ? Rec(Word(at + i)) : Word(at + i));
    if (cap > 15 && size <= cap && size < 0x10000 && Rec(Word(at + 4)) != Word(at + 4)) {
        const char *const text = static_cast<const char *>(Ptr(Word(at + 4)));
        for (uint32_t i = 0; i <= size; i += 4) {
            uint32_t w = 0;
            std::memcpy(&w, text + i, size + 1 - i < 4 ? size + 1 - i : 4);
            b.push_back(w);
        }
    }
}
// The target's words (the names as DumpName) up to and with the face's vtable at `face`, and the fakes' counts.
inline void DumpTarget(Blob &b, const uint8_t *self, uint32_t face = kFace)
{
    // The refs (8), the flag (0x10) and the six CRCs (0xd4..0xec) are data: compared as they are, not through Rec.
    for (uint32_t i = 0; i < 0x14; i += 4)
        b.push_back(i == 8 || i == 0x10 ? Word(self + i) : Rec(IKVtWord(Word(self + i))));
    for (uint32_t at : kNameAt) DumpName(b, self + at);
    for (uint32_t i = 0xd4; i < face + 4 && i < 0x200; i += 4)
        b.push_back(i < 0xd4 + 24 ? Word(self + i) : Rec(IKVtWord(Word(self + i))));
    DumpRefs(b);
}

// A name after its destructor: as DumpName, but a text that was long left its freed buffer's words behind (the emptied
// text's NUL over the pointer's low byte): only that byte compares there.
inline void DumpStaleName(Blob &b, const uint8_t *at, bool wasLong)
{
    if (!wasLong) return DumpName(b, at);
    b.push_back(Rec(Word(at)));
    b.push_back(Word(at + 4) & 0xff);
    b.push_back(Word(at + 0x14)), b.push_back(Word(at + 0x18)), b.push_back(Word(at + 0x1c));
}

// The probed words (gProbe, the data ones named by gProbeRaw as they are) logged by a wrapped slot.
inline void LogProbes()
{
    for (unsigned i = 0; i < 2; ++i)
        if (gProbe[i]) Ev(gProbeRaw >> i & 1 ? Word(gProbe[i]) : Rec(Word(gProbe[i])));
}
// Probe `i` is a data word (a flag, a CRC): it logs as it is.
inline void ProbeData(unsigned i, const void *p) { gProbe[i] = p, gProbeRaw |= 1u << i; }

// A face slot wrapped: the call logged (the slot, the probed words, the arguments), then passed to what was there.
inline void *gWrapped[kFaceSlots];
template <unsigned S> uint32_t __fastcall Wrapped0(void *self, void *)
{
    Ev(0x77700000u + S);
    LogProbes();
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(gWrapped[S])(self, nullptr);
}
template <unsigned S> uint32_t __fastcall Wrapped1(void *self, void *, uint32_t a)
{
    Ev(0x77710000u + S), Ev(Rec(a));
    LogProbes();
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(gWrapped[S])(self, nullptr, a);
}
template <unsigned S> void Wrap0(unsigned t = 1)
{
    gWrapped[S] = gVt[t][S], gVt[t][S] = reinterpret_cast<void *>(&Wrapped0<S>);
}
template <unsigned S> void Wrap1(unsigned t = 1)
{
    gWrapped[S] = gVt[t][S], gVt[t][S] = reinterpret_cast<void *>(&Wrapped1<S>);
}

// Calls face slot `slot` of the target at gTarget (face at +0xf0) through the table.
template <class R = uint32_t, class... A> R FaceCall(unsigned slot, A... a)
{
    using Fn = R(__fastcall *)(void *, void *, A...);
    return reinterpret_cast<Fn>(gVt[1][slot])(gTarget + kFace, nullptr, a...);
}

// A cRZString's text as the reader hands it: assigned to the string the code passes (our std::string on both sides).
inline void AssignText(void *string, const char *text) { static_cast<cRZString *>(string)->mString.assign(text); }

// ---- the chain (row AN-3g): tests/sg_ik_chain_object.cpp and tests/sg_ik_chain_slots.cpp ----
// The chain is laid out alike on both sides in gChain (a registered range): its primary vtable gVt[0] (a copy of
// 0xe63764), its face's gChainVt (a copy of 0xe6376c, 51 slots: the image's vtordisp thunks on the original side, our
// bodies on ours; the vtordisp is 0), its vbptr gVbt[0]. Its R is gArea + 0x380, an object whose vbptr gVbt[2] leads to
// fake 3 (R's face); its owner fake 2; its targets fakes 4..9 (their slots 7, 15, 28 and 29 scripted), held in a block.
using nGZSceneDBAnim::cIKChain;

constexpr uint32_t kChainVt = 0xe63764, kChainFaceVt = 0xe6376c, kChainVbt = 0xe63838;
constexpr unsigned kChainSlots = 51, kFirstTarget = 4, kTargetFakes = 6;
constexpr uint32_t kChainFace = cIKChain::kFaceOffset;
inline uint32_t ChainName(unsigned i) { return 0x14 + 0x20 * i; }

alignas(16) inline uint8_t gChain[0x200];
inline void *gChainVt[64];
inline uint8_t *RefHolder() { return gArea + 0x380; }
inline Fake *TargetFake(unsigned i) { return &gFakes[kFirstTarget + i % kTargetFakes]; }

inline void StartChain()
{
    StartIK();
    svcfx::AddRange(gChain, sizeof(gChain), 0x13000000);
    svcfx::AddRange(gChainVt, sizeof(gChainVt), 0x14000000);
}

inline void ChainTables(int side)
{
    using A = nGZSceneDBAnim::cIKChainAdapters;
    CopyVt(0, kChainVt, 1, side, {{0, Addr(&A::DeletingDestructor)}});
    for (unsigned i = 0; i < 64; ++i) gChainVt[i] = i < kChainSlots ? ImageSlot(kChainFaceVt, i) : nullptr;
    if (!side) return;
    const Ours ours[] = {
        {0, Addr(&A::QueryInterface)}, {1, Addr(&A::AddRef)}, {2, Addr(&A::Release)}, {3, Addr(&A::Read)},
        {4, Addr(&A::GetTypeInfo)}, {5, Addr(&A::Write)}, {6, Addr(&A::GetOwnerInfo)}, {7, Addr(&A::SetOwner)},
        {8, Addr(&A::SetName)}, {9, Addr(&A::SetName3)}, {10, Addr(&A::SetName5)}, {11, Addr(&A::SetName7)},
        {12, Addr(&A::SetName8)}, {13, Addr(&A::SetName9)}, {14, Addr(&A::SetNameCrc)},
        {15, Addr(&A::SetSwappedNameCrc)}, {16, Addr(&A::SetName3Crc)}, {17, Addr(&A::SetName5Crc)},
        {18, Addr(&A::SetSwappedName3Crc)}, {19, Addr(&A::SetSwappedName5Crc)}, {20, Addr(&A::SetRef)},
        {21, Addr(&A::AddTarget)}, {22, Addr(&A::RemoveTargetAt)}, {23, Addr(&A::GetTargetAt)},
        {24, Addr(&A::GetTargetAt)}, {26, Addr(&A::GetName)}, {27, Addr(&A::GetSwappedName)},
        {28, Addr(&A::GetName3)}, {29, Addr(&A::GetSwappedName3)}, {30, Addr(&A::GetName5)},
        {31, Addr(&A::GetSwappedName5)}, {32, Addr(&A::GetName7)}, {33, Addr(&A::GetName8)},
        {34, Addr(&A::GetName9)}, {45, Addr(&A::GetRef)}, {46, Addr(&A::IndexOfTarget)},
        {47, Addr(&A::GetTargetCount)}, {48, Addr(&A::FindTagged)}, {49, Addr(&A::AnyTargetAccepts)},
        {50, Addr(&A::HasFlag)}};
    for (const Ours &o : ours) gChainVt[o.slot] = o.body;
}

// The targets' scripted slots: 7 SetOwner (logs the face it is given), 15 a flag word, 28 Matches(value, tag) and 29
// Accepts(value), whose results are drawn.
struct TargetScript {
    uint32_t r7[kTargetFakes], r15[kTargetFakes], r28[kTargetFakes], r29[kTargetFakes];
    void Draw(std::mt19937 &rng)
    {
        for (unsigned i = 0; i < kTargetFakes; ++i) {
            r7[i] = rng(), r15[i] = rng() % 3 ? rng() % 3 : DrawWord(rng);
            r28[i] = rng() % 3 == 0 ? 1 + (rng() & 0xffffff00u) : rng() & 0xffffff00u; // only al counts
            r29[i] = rng() % 4 == 0 ? (rng() | 1) & 0x1ff : rng() & 0xffffff00u;
        }
    }
    void Apply() const
    {
        for (unsigned i = 0; i < kTargetFakes; ++i) {
            Fake &f = *TargetFake(i);
            f.Set(7, "p", Drawn(r7[i])), f.Set(15, "", Drawn(r15[i])), f.Set(28, "dd", Drawn(r28[i])),
                f.Set(29, "d", Drawn(r29[i]));
        }
    }
};

struct ChainDraw {
    std::string names[9];
    uint32_t words[10], refs;
    int owner;          // -1 none, else fake 2
    bool ref;           // R set (gArea + 0x380, its face fake 3)
    unsigned count, room;
    int target[16];     // fake index (kFirstTarget-relative), -1 null
    TargetScript script;
    void Draw(std::mt19937 &rng, bool nulls = false)
    {
        for (std::string &n : names) n = rng() % 3 ? DrawName(rng) : std::string();
        for (uint32_t &w : words) w = DrawWord(rng);
        if (rng() % 3 == 0) words[rng() % 10] = words[rng() % 10];
        if (rng() % 3 == 0) words[7] = 0;
        refs = rng() % 4 ? rng() % 5 : rng();
        owner = rng() % 3 ? 2 : -1;
        ref = rng() % 3 != 0;
        count = rng() % 5 == 0 ? 0 : rng() % 4 ? 1 + rng() % 4 : 5 + rng() % 8;
        room = rng() % 3 == 0 ? 0 : rng() % 4;
        for (int &t : target) t = nulls && rng() % 5 == 0 ? -1 : int(rng() % kTargetFakes);
        script.Draw(rng);
    }
};

// A chain at `self` as the most-derived class lays it: words drawn, the tables, vbptr gVbt[vbt], the fields, the names
// built, the targets in a block (null words when there is no room at all and the draw says so), the vtordisp 0, the
// face's vtable at self + 4 + vbtable word 1. R's holder points at gVbt[2], which leads to fake 3.
inline void LayChain(uint8_t *self, std::mt19937 &fill, unsigned vbt, const ChainDraw &d)
{
    for (uint32_t i = 0; i < cIKChain::kSize; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, gVbt[vbt]);
    Put(self + 8, Drawn(d.refs));
    PutP(self + 0xc, d.owner < 0 ? nullptr : static_cast<void *>(&gFakes[d.owner]));
    Put(RefHolder(), Drawn(fill())), PutP(RefHolder() + 4, gVbt[2]);
    MakeVbt(2, kChainVbt, 0, RefHolder(), &gFakes[3]);
    PutP(self + 0x10, d.ref ? static_cast<void *>(RefHolder()) : nullptr);
    for (unsigned i = 0; i < 9; ++i) BuildName(self + ChainName(i), d.names[i].c_str());
    uint8_t *const v = self + 0x134;
    if (d.count + d.room == 0 && fill() % 2) {
        Put(v, 0), Put(v + 4, 0), Put(v + 8, 0);
    } else {
        const unsigned room = d.count + d.room == 0 ? 1 : d.room;
        uint8_t *block = nullptr;
        Building([&] { block = static_cast<uint8_t *>(NewStub((d.count + room) * 4)); });
        for (unsigned i = 0; i < d.count + room; ++i)
            PutP(block + 4 * i, i >= d.count       ? Ptr(Drawn(fill()))
                                : d.target[i] < 0 ? nullptr
                                                  : static_cast<void *>(TargetFake(unsigned(d.target[i]))));
        PutP(v, block), PutP(v + 4, block + 4 * d.count), PutP(v + 8, block + 4 * (d.count + room));
    }
    for (unsigned i = 0; i < 10; ++i) Put(self + 0x140 + 4 * i, Drawn(d.words[i]));
    const int32_t face = gVbt[vbt][1] + 4;
    Put(self + face - 4, 0), PutP(self + face, gChainVt);
    d.script.Apply();
}

// The chain's words (the names as DumpName, the targets' words), its R holder's words and the fakes' counts.
inline void DumpChain(Blob &b, const uint8_t *self, uint32_t face = kChainFace)
{
    // The refs (8) and the ten words at 0x140 (CRCs and flags) are data: compared as they are, not through Rec.
    for (uint32_t i = 0; i < 0x14; i += 4) b.push_back(i == 8 ? Word(self + i) : Rec(IKVtWord(Word(self + i))));
    for (unsigned i = 0; i < 9; ++i) DumpName(b, self + ChainName(i));
    for (uint32_t i = 0x134; i < face + 4 && i < 0x200; i += 4)
        b.push_back(i >= 0x140 && i < 0x140 + 40 ? Word(self + i) : Rec(IKVtWord(Word(self + i))));
    const uint32_t first = Word(self + 0x134), last = Word(self + 0x138);
    if (first && last >= first && last - first < 0x1000 && Rec(first) != first)
        for (uint32_t p = first; p < last; p += 4) b.push_back(Rec(Word(Ptr(p))));
    b.push_back(Rec(Word(RefHolder()))), b.push_back(Rec(Word(RefHolder() + 4)));
    DumpRefs(b);
}

// A chain face slot wrapped: the call logged (the slot, the probed words, the arguments), then passed on.
inline void *gChainWrapped[kChainSlots];
template <unsigned S> uint32_t __fastcall ChainWrapped0(void *self, void *)
{
    Ev(0x77800000u + S);
    LogProbes();
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(gChainWrapped[S])(self, nullptr);
}
template <unsigned S> uint32_t __fastcall ChainWrapped1(void *self, void *, uint32_t a)
{
    Ev(0x77810000u + S), Ev(Rec(a));
    LogProbes();
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(gChainWrapped[S])(self, nullptr, a);
}
template <unsigned S> void ChainWrap0() { gChainWrapped[S] = gChainVt[S], gChainVt[S] = reinterpret_cast<void *>(&ChainWrapped0<S>); }
template <unsigned S> void ChainWrap1() { gChainWrapped[S] = gChainVt[S], gChainVt[S] = reinterpret_cast<void *>(&ChainWrapped1<S>); }

// A scripted count for own slot 47 (both sides alike): logged, gChainCount returned (counts of 2^31 and more).
inline uint32_t gChainCount = 0;
inline uint32_t __fastcall ScriptedCount(void *, void *)
{
    Ev(0x77820000u), Ev(gChainCount);
    return gChainCount;
}

// Calls face slot `slot` of the chain at gChain (face at +0x16c) through the table.
template <class R = uint32_t, class... A> R ChainCall(unsigned slot, A... a)
{
    using Fn = R(__fastcall *)(void *, void *, A...);
    return reinterpret_cast<Fn>(gChainVt[slot])(gChain + kChainFace, nullptr, a...);
}

} // namespace ikfx
