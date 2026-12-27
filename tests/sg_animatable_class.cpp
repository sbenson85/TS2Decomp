// Differential tests of nTSSG::cAnimatable's construction and tables (lane 261127v; src/sg/cAnimatable.*).
//
// SG_AnimatableClass_Lifetime: the constructor (0x26b9d0) with the most-derived flag 1 or 0 (0: as cLocomotable's and
// cPerson's constructors call it, the three vbptrs already set to the image's vbtables), then the members filled (0-4
// counted requests in the list, a short or heap animation name, the event pair, ticks, the float, the animation system,
// the look-at limiter, a counted event listener or none) and the destructor 0x26bc80 against ours. Compared: every
// constructed word (our tables and vbtables recorded as the image's of the same face, VTFACES below; pointers by what
// they point at), the order of the requests' and the listener's releases (the fakes' log), every delete in order (which
// block, the size) and the counts left.
//
// SG_AnimatableClass_Slots: our object (cAnimatable::Create) through the image's eight tables (written over ours) against
// our own tables: drawn calls through every face (QueryInterface, AddRef and Release on all of them; GetTypeInfo; the
// cIObject getters behind the vtordisp thunks, IsKindOf; the list's PushBack, Remove, RequestAt (image vtordisp thunk
// 0x26d527), IndexOf and Count (thunk 0x2721cf); the
// setters and getters of the ticks, the float, the event pair and the name, SetLastAnimation, SetEventListener; primary
// 20), every one in a sweep on some seeds, then the object destroyed through the deleting destructor (primary slot 0) or
// the last Release through the aggregate or the cIObject face. The object's words after each call, the results, the
// fakes' log, the deletes and the counts are compared. It also checks that no slot of our eight tables is the image's,
// that our three vbtables have the image's entries (the lifetime test plants the image's for a derived constructor) and
// that each face holds the table of that face.
//
// The allocations come from one heap on both sides (the image's operator new 0x824632 jumps to ours), poisoned with a
// drawn byte (heappoison) so a word one side leaves unwritten shows.
//
// Not compared (the original does not define more, or nothing reads it):
//   - the object's memory after its destructor ran (a derived class's destructor calls 0x26bc80 last but cObject's part;
//     nothing reads a destroyed cAnimatable);
//   - the byte results' upper bits (the callers read al).
// Narrowing (notes/decisions.md, 2026-11-26 destructor rule): no request's or listener's Release throws (the game's
// never do).
// SG_AnimatableClass_Forwarders: the slots that reach the Animatable*Bodies groups' heavier bodies (requests, playback,
// look-at, reach, streams, placement, the aggregate and cIObject members; 73 bodies, verified at their own RVAs by the
// groups' tests). Every one of those bodies is patched, at its image RVA and at our function, with a recorder typed from
// the adapter's signature; then every image table entry that resolves (through its thunks) to one of them is called on
// one object, with the image's tables and then with ours, on drawn arguments. Compared: one call each side, the same
// body, the same this (which face), the arguments and the result (each masked to the bytes both the virtual and the
// adapter define), a by-value result's buffer, and the object unchanged; and every listed body is reached by some slot.
//
// SG_AnimatableClass_Adapters: the four hook adapters (SetUnidentified144 0x2748e0, SetLastSyncTick 0x2748c0, LastAnimationName
// 0x274090 on the cIAnimatable face; CancelAttachedRequest 0x2741c0 on the object) against the original bodies at their RVAs, on a planted object with drawn
// ticks and name and a fake target for primary 20; the object's words, the results and the fake's log are compared.
// Narrowed (lane 261208b): primary 20 (0x2741c0) is void, its leftover eax not compared (LocomotableFollow's two calls,
// the only ones found by a search of src/ for calls of the slot (CancelAttachedRequest, by name), drop it;
// the image's other callers were not searched exhaustively). The lifetime test no longer plants a foreign table word in the name (0x26bc80): the
// name is a cRZString member, and nothing in the game changes that word after the constructor.
#include "code_patch.h"
#include "heap_poison.h"
#include "sg_animatable_fx.h"
#include "sgfx.h"
#include "vtable_faces.h"

#include "sg/AnimatableLookAt.h"
#include "sg/AnimatablePlayback.h"
#include "sg/AnimatableReach.h"
#include "sg/AnimatableStartAnimation.h"
#include "sg/cAnimatable.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cObjectGraphNodeImpl.h"
#include "sg/cObjectPlacement.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#define AC_TABLES(X)                                                                                                    \
    X(AcPrimary,                                                                                                        \
      "??_7cAnimatable@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIObjectV@nTSSG@@UcObjectBehaviorTraits@2@@nGZEvent@@@",    \
      0xdb0d14)                                                                                                         \
    X(AcPersist, "??_7cAnimatable@nTSSG@@6BcIGZPersistSerializableReferent@@@", 0xdb0dc8)                               \
    X(AcPlaceable, "??_7cAnimatable@nTSSG@@6BcIPlaceable@1@@", 0xdb0de8)                                                \
    X(AcSpatial, "??_7cAnimatable@nTSSG@@6BcISpatialDataSource@1@@", 0xdb0e0c)                                          \
    X(AcIllumination, "??_7cAnimatable@nTSSG@@6BcIIlluminationDataSource@1@@", 0xdb0e34)                                \
    X(AcAggregate, "??_7cAnimatable@nTSSG@@6BcIEdithObjectAggregate@@@", 0xdb0e4c)                                      \
    X(AcObject, "??_7cAnimatable@nTSSG@@6BcIBoundedNode@nGZSceneGraph@@@", 0xdb0ea0)                                    \
    X(AcAnimatable, "??_7cAnimatable@nTSSG@@6B@", 0xdb10c0)                                                             \
    X(AcVbtable, "??_8cAnimatable@nTSSG@@7BcIObjectV@1@@", 0xdb113c)                                                    \
    X(AcObjectVbtable, "??_8cAnimatable@nTSSG@@7BcIObject@1@@", 0xdb114c)                                               \
    X(AcAnimatableVbtable, "??_8cAnimatable@nTSSG@@7BcIAnimatable@1@@", 0xdb1154)
VTFACES_TABLES(AC_TABLES);

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cAnimatable;

// Primary 20's target: slot 28, then slot 6 (no arguments each, 0x2741c0). What class it is was not established.
constexpr auto kTargetSlots = [] {
    auto r = animfx::NoneSlots<29>();
    r[6] = {0, Ret::Int, true, "Slot6", ""};
    r[28] = {0, Ret::Int, true, "Slot28", ""};
    return r;
}();
constexpr drawfx::Iface kTarget{"Primary20Target", 29, kTargetSlots.data(), false, drawfx::kTestTable};

constexpr uint32_t kSize = cAnimatable::kSize;
constexpr unsigned kRequests = 4;
constexpr uint32_t kObjectTag = 0x7d000000, kBlockTag = 0x7d100000, kRequestsTag = 0x7d200000;

// The faces: the seven of cObject's layout, then cIAnimatable.
constexpr uint32_t kFaces[8] = {0, 0xc, 0x70, 0x74, 0x78, cAnimatable::kAggregateFace, cAnimatable::kObjectFace,
                                cAnimatable::kAnimatableFace};
constexpr uint32_t kImageTables[8] = {0xdb0d14, 0xdb0dc8, 0xdb0de8, 0xdb0e0c, 0xdb0e34, 0xdb0e4c, 0xdb0ea0, 0xdb10c0};
constexpr unsigned kTableSlots[8] = {44, 7, 8, 9, 5, 20, 135, 31};
constexpr uint32_t kVbptrs[3] = {4, 0x1b4, 0x1c0};
constexpr uint32_t kImageVbtables[3] = {0xdb113c, 0xdb114c, 0xdb1154};
constexpr unsigned kVbEntries[3] = {4, 2, 3};

// The slot our compiler gave a virtual member of cAnimatable: the member pointer's code is a vcall thunk
// (`mov eax,[ecx]` then `jmp [eax+disp]`), behind incremental-link jumps or not; -1 when it is no such thunk.
template <class M> int OwnSlot(M member)
{
    const uint8_t *code;
    std::memcpy(&code, &member, sizeof code);
    while (code[0] == 0xe9) {
        int32_t rel;
        std::memcpy(&rel, code + 1, 4);
        code += 5 + rel;
    }
    if (code[0] != 0x8b || code[1] != 0x01 || code[2] != 0xff) return -1;
    if (code[3] == 0x20) return 0;
    if (code[3] == 0x60) return static_cast<int8_t>(code[4]) / 4;
    if (code[3] == 0xa0) {
        int32_t disp;
        std::memcpy(&disp, code + 4, 4);
        return disp / 4;
    }
    return -1;
}

// The primary table's own slots (3, 4 and 13-43), each with the body the game's entry is: the slot our compiler gave
// the member must hold that body in the image's table (0xdb0d14), so a call through either table by slot reaches the
// same function.
struct OwnVirtual {
    const char *name;
    int slot;
    uint32_t rva;
};
#define AC_OWN(fn, rva) OwnVirtual{#fn, OwnSlot(&cAnimatable::fn), rva}

struct World {
    alignas(16) uint8_t block[kSize + 0x1c]; // the lifetime test's object
    animfx::VbObj requests[kRequests];
    Fake request[kRequests], requestBase[kRequests];
    Fake listener[2], animSystem, target;
};
World gw;
difftest::Context *gCtx;
shape::DeleteRecorder *gDeletes;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }

uint32_t Word(const void *p, uint32_t off)
{
    uint32_t w;
    std::memcpy(&w, static_cast<const uint8_t *>(p) + off, 4);
    return w;
}
bool InImage(const void *p)
{
    const auto at = reinterpret_cast<uintptr_t>(p);
    return at >= reinterpret_cast<uintptr_t>(GameAddress<void>(0x1000)) &&
           at < reinterpret_cast<uintptr_t>(GameAddress<void>(0x1200000));
}
uint32_t VtWord(uint32_t w) { return VTFACES_MAP(AC_TABLES, w, w); }

void ResetFakes()
{
    World &w = gw;
    for (unsigned i = 0; i < kRequests; ++i) {
        w.request[i].Reset<animfx::kRequest>(700 + i);
        w.requestBase[i].Reset<animfx::kUnknown>(710 + i);
        animfx::InitVb(w.requests[i], &w.request[i], &w.requestBase[i], nullptr);
    }
    w.listener[0].Reset<animfx::kUnknown>(720);
    w.listener[1].Reset<animfx::kUnknown>(721);
    w.animSystem.Reset<animfx::kOpaque>(722);
    w.target.Reset<kTarget>(723);
}

// The object's words (in notes of eight, each led by its offset): a table of ours as the image's, the pointer members by
// what they point at, the rest as they are.
void NoteObject(const char *label, const uint8_t *self)
{
    const bool heapName = Word(self, 0xb4) > 15, heapAnimName = Word(self, 0x170) > 15;
    for (uint32_t row = 0; row < kSize; row += 0x20) {
        drawfx::Call c;
        c.note = label;
        c.words.push_back(row);
        for (uint32_t at = row; at < row + 0x20 && at < kSize; at += 4) {
            const uint32_t w = Word(self, at), mapped = VtWord(w);
            const bool pointer = at == 0x88 || at == 0x8c || at == 0x90 || (at == 0xa0 && heapName) ||
                                 (at >= 0xbc && at <= 0xd0) || at == 0x100 || (at >= 0x138 && at <= 0x140) ||
                                 (at == 0x15c && heapAnimName) || at == 0x178 || at == 0x1a0;
            c.words.push_back(mapped != w ? mapped : pointer ? drawfx::Ptr(w) : w);
        }
        drawfx::gLog.push_back(std::move(c));
    }
}

// The deletes recorded: each one's block (by role: index into `known`, else 0xff) and size.
void NoteDeletes(const void *const *known, unsigned count)
{
    drawfx::Call c;
    c.note = "deletes";
    c.words.push_back(uint32_t(gDeletes->Count()));
    for (int i = 0; i < gDeletes->Count(); ++i) {
        uint32_t role = 0xff;
        for (unsigned k = 0; k < count; ++k)
            if (known[k] == gDeletes->At(i).block) role = k;
        c.words.push_back(role);
        c.words.push_back(gDeletes->At(i).size);
    }
    drawfx::gLog.push_back(std::move(c));
}

void NoteRefs()
{
    World &w = gw;
    drawfx::Note("refs", {uint32_t(w.requestBase[0].refs), uint32_t(w.requestBase[1].refs),
                          uint32_t(w.requestBase[2].refs), uint32_t(w.requestBase[3].refs),
                          uint32_t(w.listener[0].refs), uint32_t(w.listener[1].refs)});
}

// The blocks the destructor frees: the object, cObject's map head, the request list's, the name's text (if on the heap).
unsigned Known(const uint8_t *self, const void **known)
{
    known[0] = self;
    known[1] = reinterpret_cast<void *>(uintptr_t(Word(self, 0x100)));
    known[2] = reinterpret_cast<void *>(uintptr_t(Word(self, 0x138)));
    known[3] = Word(self, 0x170) > 15 ? reinterpret_cast<void *>(uintptr_t(Word(self, 0x15c))) : nullptr;
    return 4;
}

const char *const kNames[] = {"", "a2o-stand-idle", "an animation name past the inline buffer", "fifteen chars!!",
                              "sixteen chars!!!"};

using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
using Dtor = void(__fastcall *)(void *, void *);

// ---- SG_AnimatableClass_Lifetime ----

void RunLifetime(bool original, std::mt19937 &rng)
{
    World &w = gw;
    const uint8_t pattern = rng() % 2 ? 0xcd : 0x5a;
    heappoison::Scope poison(*gCtx, pattern);
    uint8_t *const self = w.block;
    std::memset(w.block, pattern, sizeof w.block);
    drawfx::AddRange(w.block, sizeof w.block, kBlockTag);
    drawfx::AddRange(w.requests, sizeof w.requests, kRequestsTag);
    const uint32_t flag = rng() % 3 ? 1u : 0u;
    if (!flag) // a derived class's constructor set the vbptrs (the image's vbtables: ours have the same entries)
        for (unsigned v = 0; v < 3; ++v) *reinterpret_cast<void **>(self + kVbptrs[v]) = GameAddress<void>(kImageVbtables[v]);
    const Ctor ctor = original ? gCtx->Original<Ctor>(0x26b9d0) : reinterpret_cast<Ctor>(&cAnimatable_Constructor);
    drawfx::Note("constructor returns this", ctor(self, nullptr, flag) == self);
    // Narrowing (lane 261208b): 0x26b9d0 leaves the placed transform (+0x17c, 7 floats) unset, ours starts it at 0.
    if (original) std::memset(self + 0x17c, 0, 0x1c);
    NoteObject("constructed", self);

    // The members the destructor frees or releases, and the plain ones.
    auto *const a = reinterpret_cast<cAnimatable *>(self);
    const unsigned requests = rng() % (kRequests + 1);
    for (unsigned i = 0; i < requests; ++i)
        a->mRequests.push_back(nTSSG::AnimRequestRef(reinterpret_cast<nTSSG::cIAnimRequest *>(&w.requests[i])));
    a->mLastName.mString.assign(kNames[rng() % std::size(kNames)]);
    a->mEventPair[0] = uint32_t(rng());
    a->mEventPair[1] = uint32_t(rng());
    a->mLastEndTick = rng() % 2 ? int32_t(rng()) : int32_t(cAnimatable::kNoTick);
    a->mLastSyncTick = int32_t(rng());
    a->mWalkEndPhase = float(rng() % 1000) / 7.0f;
    a->mAnimSystem = rng() % 2 ? reinterpret_cast<decltype(a->mAnimSystem)>(&w.animSystem) : nullptr;
    a->mLookAtTick = uint32_t(rng());
    a->mLookAtStarts = rng() % 5;
    if (rng() % 3) {
        a->mEventListener = reinterpret_cast<decltype(a->mEventListener)>(&w.listener[0]);
        ++w.listener[0].refs;
    }
    const void *known[4];
    const unsigned count = Known(self, known);
    NoteObject("filled", self);
    NoteRefs();

    gDeletes->Release();
    gDeletes->Begin();
    (original ? gCtx->Original<Dtor>(0x26bc80) : reinterpret_cast<Dtor>(&cAnimatable_Destructor))(self, nullptr);
    gDeletes->End();
    NoteDeletes(known, count);
    gDeletes->Release();
    NoteRefs();
    // cAnimatable's own members as its destructor leaves them (cObject's destructor, which runs after, does not touch
    // them): the pointers only as set or null (the blocks are freed); of a freed name text's pointer only the low byte
    // (the terminator both write; the rest is the old pointer's).
    drawfx::Call c;
    c.note = "destroyed";
    for (uint32_t at = 0x138; at < 0x1a4; at += 4) {
        const uint32_t word = Word(self, at);
        const bool pointer = (at >= 0x138 && at <= 0x140) || at == 0x178 || at == 0x1a0;
        c.words.push_back(pointer ? uint32_t(word != 0) : at == 0x15c && known[3] ? word & 0xff : VtWord(word));
    }
    drawfx::gLog.push_back(std::move(c));
}

// ---- SG_AnimatableClass_Slots ----

enum Mode { kOursImageTables, kOurs };

struct Op {
    uint8_t face; // index into kFaces
    uint8_t slot;
};
// Every slot the run calls (the deleting destructor at the end).
constexpr Op kOps[] = {
    {0, 20},                                                                       // primary
    {1, 0}, {1, 1}, {1, 2}, {1, 4},                                                // persist
    {2, 0}, {2, 1}, {2, 2},                                                        // placeable
    {3, 0}, {3, 1}, {3, 2},                                                        // spatial
    {4, 0}, {4, 1}, {4, 2},                                                        // illumination
    {5, 0}, {5, 1}, {5, 2},                                                        // aggregate
    {6, 0}, {6, 1}, {6, 2}, {6, 20}, {6, 25}, {6, 33}, {6, 35}, {6, 37}, {6, 39}, {6, 49}, {6, 54}, {6, 55}, {6, 68},
    {6, 76}, {6, 126}, {6, 134},                                                   // cIObject
    {7, 2}, {7, 3}, {7, 4}, {7, 5}, {7, 6}, {7, 7}, {7, 8}, {7, 14}, {7, 22}, {7, 23}, {7, 24}, {7, 25}, {7, 26},
    {7, 27}, {7, 28},                                                              // cIAnimatable
};
constexpr unsigned kOpCount = std::size(kOps);

constexpr uint32_t kIids[] = {nTSSG::cIAnimatable::kIid, 0x7d4f2bb8, 0x1d517d52, 0x0df8ec21, 0xaae90adb, 0x7a365015, 0xfa1c39ed,
                              0xfa1c39f7, 0x12345678, 0,          0xba477a89, 0x00000001};

uint8_t *MakeObject(Mode mode)
{
    auto *const self = reinterpret_cast<uint8_t *>(cAnimatable::Create()) - cAnimatable::kObjectFace;
    if (mode == kOursImageTables)
        for (unsigned f = 0; f < 8; ++f) *reinterpret_cast<void **>(self + kFaces[f]) = GameAddress<void>(kImageTables[f]);
    return self;
}

// A result word: an address in the object by its offset, a word equal to one of the object's by that word's offset,
// else as it is (the getters return a field, which may be a heap pointer, or its address).
void NoteResult(const char *label, const uint8_t *self, uint32_t got)
{
    const uint32_t base = drawfx::P(self);
    if (got >= base && got < base + kSize) {
        drawfx::Note(label, {1, got - base});
        return;
    }
    for (uint32_t at = 0; at < kSize; at += 4)
        if (got && Word(self, at) == got) {
            drawfx::Note(label, {2, at});
            return;
        }
    drawfx::Note(label, {0, got});
}

// The index of a request object, or 0xff.
uint32_t RequestIndex(uint32_t p)
{
    for (unsigned i = 0; i < kRequests; ++i)
        if (p == drawfx::P(&gw.requests[i])) return i;
    return p ? 0xff : 0xfe;
}

// One operation; `count`: the object's count as the run has it (a Release never takes it to 0); `listed`: the
// requests in the list, in order.
void RunOp(std::mt19937 &rng, uint8_t *self, const Op &op, uint32_t &count, unsigned *listed, unsigned &listedCount)
{
    World &w = gw;
    void *const face = self + kFaces[op.face];
    uint32_t a[4] = {};
    void *out = nullptr;
    drawfx::Note("op", {op.face, op.slot});
    if (op.face < 7) {
        switch (op.slot) {
        case 0: // QueryInterface; the cIObject face (6) reaches the body through our vtordisp thunk (image 0x2740b5)
            a[0] = kIids[rng() % std::size(kIids)];
            a[1] = rng() % 6 ? drawfx::P(&out) : 0u;
            {
                const uint32_t got = vtfaces::CallSlot(face, 0, 2, a) & 0xff;
                drawfx::Note("query", {got, drawfx::Ptr(out)});
                if (got && a[1]) ++count;
            }
            return;
        case 1:
            if (op.face == 0) break;
            count = vtfaces::CallSlot(face, 1, 0, a);
            drawfx::Note("count", count);
            return;
        case 2:
            if (op.face == 0) break;
            if (count > 1) {
                count = vtfaces::CallSlot(face, 2, 0, a);
                drawfx::Note("count", count);
            }
            return;
        }
    }
    if (op.face == 0) { // primary 20
        w.target.Returns(28, rng() % 3 ? uint32_t(rng()) : 0u);
        w.target.Returns(6, uint32_t(rng()));
        a[0] = drawfx::P(&w.target);
        drawfx::Note("primary 20", vtfaces::CallSlot(face, 20, 1, a));
        return;
    }
    if (op.face == 1) { // GetTypeInfo (the hidden out)
        cPersistTypeInfo info{};
        a[0] = drawfx::P(&info);
        drawfx::Note("returns out", vtfaces::CallSlot(face, 4, 1, a) == a[0]);
        sgfx::NoteTypeInfo("type info", &info);
        return;
    }
    if (op.face == 6) {
        switch (op.slot) {
        case 25:
            a[0] = kIids[rng() % std::size(kIids)];
            drawfx::Note("is kind of", vtfaces::CallSlot(face, 25, 1, a) & 0xff);
            return;
        case 126: {
            const float got = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, 126))(face, nullptr);
            drawfx::NoteFloat("float", got);
            return;
        }
        case 54: { // GetWorldTransform (the hidden out); ours reaches the body through our vtordisp thunk (image 0x270bd8)
            uint32_t world[16];
            std::memset(world, 0xcd, sizeof world);
            a[0] = drawfx::P(world);
            drawfx::Note("returns out", vtfaces::CallSlot(face, 54, 1, a) == a[0]);
            drawfx::Note("world", {world[0], world[1], world[2], world[3], world[4], world[5], world[6], world[7], world[8],
                                   world[9], world[10], world[11], world[12], world[13], world[14], world[15]});
            return;
        }
        case 49:
        case 55:
        case 76: drawfx::Note("value", vtfaces::CallSlot(face, op.slot, 0, a)); return;
        case 134: drawfx::Note("byte", vtfaces::CallSlot(face, 134, 0, a) & 0xff); return;
        default: NoteResult("getter", self, vtfaces::CallSlot(face, op.slot, 0, a)); return;
        }
    }
    // cIAnimatable.
    switch (op.slot) {
    case 2: { // PushBack: a request not yet listed (the game never lists one twice)
        unsigned pick = kRequests;
        for (unsigned i = 0, k = rng() % kRequests; i < kRequests && pick == kRequests; ++i) {
            const unsigned c = (k + i) % kRequests;
            bool in = false;
            for (unsigned j = 0; j < listedCount; ++j) in = in || listed[j] == c;
            if (!in) pick = c;
        }
        if (pick == kRequests) return;
        a[0] = drawfx::P(&w.requests[pick]);
        vtfaces::CallSlot(face, 2, 1, a);
        listed[listedCount++] = pick;
        return;
    }
    case 3: { // Remove: a listed request, or (rarely) one not in the list
        const unsigned pick = listedCount && rng() % 4 ? listed[rng() % listedCount] : rng() % kRequests;
        a[0] = drawfx::P(&w.requests[pick]);
        vtfaces::CallSlot(face, 3, 1, a);
        for (unsigned j = 0; j < listedCount; ++j)
            if (listed[j] == pick) {
                for (unsigned k = j + 1; k < listedCount; ++k) listed[k - 1] = listed[k];
                --listedCount;
                break;
            }
        return;
    }
    case 4: // SetUnidentified144 (0x2748e0)
    case 5: // SetLastSyncTick (0x2748c0)
        a[0] = rng() % 4 ? uint32_t(rng()) : cAnimatable::kNoTick;
        vtfaces::CallSlot(face, op.slot, 1, a);
        return;
    case 6: {
        const float v = float(int32_t(rng() % 20001) - 10000) / 64.0f;
        std::memcpy(&a[0], &v, 4);
        vtfaces::CallSlot(face, 6, 1, a);
        return;
    }
    case 7: { // SetLastAnimation: the pair, a name or none (the game's empty text)
        uint32_t pair[2] = {uint32_t(rng()), uint32_t(rng())};
        a[0] = drawfx::P(pair);
        a[1] = rng() % 6 ? drawfx::P(kNames[rng() % std::size(kNames)]) : 0u;
        vtfaces::CallSlot(face, 7, 2, a);
        return;
    }
    case 8: { // SetEventListener: one of two, or none
        const unsigned pick = rng() % 3;
        a[0] = pick < 2 ? drawfx::P(&w.listener[pick]) : 0u;
        vtfaces::CallSlot(face, 8, 1, a);
        return;
    }
    case 14: // RequestAt: unchecked, so an index in the list
        if (!listedCount) return;
        a[0] = rng() % listedCount;
        drawfx::Note("request at", RequestIndex(vtfaces::CallSlot(face, 14, 1, a)));
        return;
    case 22:
        a[0] = rng() % 5 ? drawfx::P(&w.requests[rng() % kRequests]) : uint32_t(rng() % 2 ? 0u : drawfx::P(&w.target));
        drawfx::Note("index of", vtfaces::CallSlot(face, 22, 1, a));
        return;
    case 26: {
        const float got = reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, 26))(face, nullptr);
        drawfx::NoteFloat("float", got);
        return;
    }
    case 28: { // LastAnimationName (0x274090): the name's text
        const char *const got = reinterpret_cast<const char *>(uintptr_t(vtfaces::CallSlot(face, 28, 0, a)));
        NoteResult("name at", self, drawfx::P(got));
        drawfx::Note("name length", uint32_t(std::strlen(got)));
        drawfx::Note("name hash", uint32_t(std::hash<std::string_view>{}(got)));
        return;
    }
    case 23: // Count
    case 24: // GetUnidentified144 (scalar tick: comparing raw value avoids false heap-address collisions in NoteResult)
    case 25: // GetLastSyncTick
        drawfx::Note("value", vtfaces::CallSlot(face, op.slot, 0, a));
        return;
    default: NoteResult("result", self, vtfaces::CallSlot(face, op.slot, 0, a)); return; // 27 (EventPair pointer)
    }
}

void RunSlots(Mode mode, std::mt19937 &rng, bool sweep)
{
    World &w = gw;
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    uint8_t *const self = MakeObject(mode);
    drawfx::AddRange(self, kSize, kObjectTag);
    drawfx::AddRange(w.requests, sizeof w.requests, kRequestsTag);
    uint32_t none[2] = {};
    uint32_t count = vtfaces::CallSlot(self + cAnimatable::kAggregateFace, 1, 0, none); // the creator leaves it at 0
    NoteObject("created", self);

    unsigned listed[kRequests], listedCount = 0;
    const unsigned ops = sweep ? kOpCount + rng() % 16 : 4 + rng() % 40;
    for (unsigned i = 0; i < ops; ++i) {
        const Op &op = kOps[sweep && i < kOpCount ? i : rng() % kOpCount];
        RunOp(rng, self, op, count, listed, listedCount);
        NoteObject("after", self);
    }
    NoteRefs();

    const void *known[4];
    const unsigned knownCount = Known(self, known);
    const unsigned end = rng() % 3;
    gDeletes->Release();
    if (end == 0) {
        gDeletes->Begin();
        none[0] = 1;
        drawfx::Note("deleting destructor returns self", vtfaces::CallSlot(self, 0, 1, none) == drawfx::P(self));
        gDeletes->End();
    } else {
        void *const counted = self + (end == 1 ? cAnimatable::kAggregateFace : cAnimatable::kObjectFace);
        for (uint32_t left = count; left > 1; --left) vtfaces::CallSlot(counted, 2, 0, none);
        gDeletes->Begin();
        drawfx::Note("last release", vtfaces::CallSlot(counted, 2, 0, none));
        gDeletes->End();
    }
    NoteDeletes(known, knownCount);
    gDeletes->Release();
    NoteRefs();
}

// ---- SG_AnimatableClass_Forwarders ----

// Every body the class's forwarders reach (an adapter or a Bodies member hooked at its RVA): a recorder stands in for the
// image's body at the RVA and for ours at once, typed as ours (so a byte or short argument is read as the callee reads
// it), recording which body, `this` and the argument words, and answering a drawn result.
constexpr unsigned kMaxWords = 32;
struct FwdCall {
    const void *who;
    uint32_t self;
    unsigned words;
    uint32_t a[kMaxWords];
};
FwdCall gFwdCalls[4];
unsigned gFwdCallCount;
uint32_t gFwdRet, gFwdOutSize;
float gFwdRetFloat;
uint8_t gFwdOutFill;

template <class T> uint32_t RawWord(T v)
{
    static_assert(sizeof(T) <= 4, "no argument wider than a word");
    uint32_t w = 0;
    std::memcpy(&w, &v, sizeof v);
    return w;
}
template <size_t> using Word32 = uint32_t;
template <size_t... I> uint32_t CallWords(const void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, Word32<I>...)>(const_cast<void *>(fn))(self, nullptr,
                                                                                                         a[I]...);
}
template <size_t... I> float CallWordsFloat(const void *fn, void *self, const uint32_t *a, std::index_sequence<I...>)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *, Word32<I>...)>(const_cast<void *>(fn))(self, nullptr,
                                                                                                      a[I]...);
}

template <auto F, class Fn = decltype(F)> struct FwdStand;
template <auto F, class R, class P0, class P1, class... A> struct FwdStand<F, R(__fastcall *)(P0, P1, A...)> {
    static inline char tag; // which body (writable, so never folded with another's)
    static constexpr unsigned kWords = sizeof...(A);
    static R __fastcall Run(P0 self, P1, A... a)
    {
        const std::array<uint32_t, kWords> w{RawWord(a)...};
        if (gFwdCallCount < std::size(gFwdCalls)) {
            FwdCall &c = gFwdCalls[gFwdCallCount];
            c.who = &tag;
            c.self = uint32_t(reinterpret_cast<uintptr_t>(self));
            c.words = kWords;
            for (unsigned i = 0; i < kWords; ++i) c.a[i] = w[i];
        }
        ++gFwdCallCount;
        if constexpr (std::is_void_v<R>) {
            return;
        } else if constexpr (std::is_floating_point_v<R>) {
            return gFwdRetFloat;
        } else if constexpr (std::is_pointer_v<R>) {
            if constexpr (kWords > 0)
                if (gFwdOutSize) { // a by-value result's hidden buffer
                    void *const out = reinterpret_cast<void *>(uintptr_t(w[0]));
                    std::memset(out, gFwdOutFill, gFwdOutSize);
                    return reinterpret_cast<R>(out);
                }
            return reinterpret_cast<R>(uintptr_t(gFwdRet));
        } else if constexpr (std::is_same_v<R, bool>) {
            return (gFwdRet & 1) != 0;
        } else {
            return static_cast<R>(gFwdRet);
        }
    }
    // A slot called with the words (float results as their bits).
    static uint32_t Call(const void *fn, void *self, const uint32_t *a)
    {
        if constexpr (std::is_floating_point_v<R>)
            return RawWord(CallWordsFloat(fn, self, a, std::make_index_sequence<kWords>{}));
        else
            return CallWords(fn, self, a, std::make_index_sequence<kWords>{});
    }
};

struct Fwd {
    const char *name;
    uint32_t rva;
    void *ours, *stand;
    const void *tag;
    unsigned words;
    uint32_t mask[kMaxWords]; // the bits of each word both the callee and the virtual read
    uint32_t floats;          // the float words (bit i)
    uint32_t retMask;
    bool retFloat, retBool, retVoid;
    uint32_t outSize; // a by-value result's size (its hidden buffer is word 0)
    uint32_t (*call)(const void *, void *, const uint32_t *);
    unsigned reached;
};

template <class R, class... A> struct Types {};
template <class R, class P0, class P1, class... A> Types<R, A...> AdapterTypes(R(__fastcall *)(P0, P1, A...));
template <class R, class C, class... A> Types<R, A...> MemberTypes(R (C::*)(A...));
template <class T> constexpr uint32_t MaskOf() { return sizeof(T) >= 4 ? ~0u : (1u << (8 * sizeof(T))) - 1; }

template <class RA, class... A, class RV, class... V> void FillShape(Fwd &f, Types<RA, A...>, Types<RV, V...>)
{
    static_assert(sizeof...(A) == sizeof...(V), "the virtual and its callee take the same words");
    unsigned i = 0;
    ((f.mask[i] = MaskOf<A>() & MaskOf<V>(),
      f.floats |= uint32_t(std::is_floating_point_v<A> || std::is_floating_point_v<V>) << i, ++i),
     ...);
    f.retVoid = std::is_void_v<RA> || std::is_void_v<RV>;
    if constexpr (!std::is_void_v<RA> && !std::is_void_v<RV>) {
        f.retMask = MaskOf<RA>() & MaskOf<RV>();
        f.retFloat = std::is_floating_point_v<RA>;
        f.retBool = std::is_same_v<RA, bool> || std::is_same_v<RV, bool>;
    }
}

template <auto F> Fwd MakeFwdBase(const char *name, uint32_t rva)
{
    using S = FwdStand<F>;
    Fwd f{};
    f.name = name;
    f.rva = rva;
    f.ours = shape::CodeOf(F);
    f.stand = shape::CodeOf(&S::Run);
    f.tag = &S::tag;
    f.words = S::kWords;
    f.call = &S::Call;
    return f;
}
// `member`: the virtual whose forwarder calls F (its argument and result types, with F's, give what is compared).
template <auto F, class M> Fwd MakeFwd(const char *name, uint32_t rva, M member)
{
    Fwd f = MakeFwdBase<F>(name, rva);
    FillShape(f, decltype(AdapterTypes(F)){}, decltype(MemberTypes(member)){});
    return f;
}
// A virtual with a by-value result of `size` bytes: F takes its buffer as word 0 and returns it.
template <auto F> Fwd MakeFwdOut(const char *name, uint32_t rva, uint32_t size)
{
    Fwd f = MakeFwdBase<F>(name, rva);
    FillShape(f, decltype(AdapterTypes(F)){}, decltype(AdapterTypes(F)){});
    f.outSize = size;
    return f;
}

// A non-virtual member body (thiscall) recorded as a fastcall of the same words: `Shape` gives the stand's types.
template <auto Shape, auto Member> Fwd MakeFwdMember(const char *name, uint32_t rva)
{
    Fwd f = MakeFwdBase<Shape>(name, rva);
    f.ours = shape::CodeOf(Member);
    FillShape(f, decltype(AdapterTypes(Shape)){}, decltype(AdapterTypes(Shape)){});
    return f;
}
// cObjectGraphNodeImpl::RemoveExtension's words (never called: the stand's shape).
void __fastcall RemoveExtensionShape(nGZSceneGraph::cObjectGraphNodeImpl *, void *, nGZSceneGraph::cIExtension *) {}

using nTSSG::animatable_faces::cAnimatableAdapters;
#define AC_FWD(fn, member, rva) MakeFwd<&fn>(#fn, rva, &cAnimatable::member)

std::vector<Fwd> MakeFwds()
{
    using nTSSG::cAnimatableLookAtBodies;
    using nTSSG::cAnimatablePlaybackBodies;
    using nTSSG::cAnimatableReachBodies;
    using nTSSG::cAnimatableStartAnimationBodies;
    using A = cAnimatableAdapters;
    return {
        AC_FWD(A::ReadFromStream, ReadFromStream, 0x271dc0),
        AC_FWD(A::WriteToStream, WriteToStream, 0x274520),
        AC_FWD(A::ReadRequest, ReadRequest, 0x275640),
        AC_FWD(A::WriteRequest, WriteRequest, 0x275df0),
        AC_FWD(A::ReadLookAtRequest, ReadLookAtRequest, 0x275890),
        AC_FWD(A::WriteLookAtRequest, WriteLookAtRequest, 0x275f80),
        AC_FWD(A::ReadListedRequest, ReadListedRequest, 0x2753d0),
        AC_FWD(A::WriteListedRequest, WriteListedRequest, 0x275a80),
        AC_FWD(A::RebindRequests, RebindRequests, 0x270fb0),
        AC_FWD(A::EventFraction, EventFraction, 0x273d30),
        AC_FWD(A::BlendMode, BlendMode, 0x26db80),
        AC_FWD(A::ParseAnimSpec, ParseAnimSpec, 0x26e2a0),
        AC_FWD(A::MakeBlend, MakeBlend, 0x26e100),
        AC_FWD(A::AnimNameParts, AnimNameParts, 0x26d150),
        AC_FWD(A::InteractionPrefixes, InteractionPrefixes, 0x26d320),
        AC_FWD(A::RefreshQueueNodes, RefreshQueueNodes, 0x274200),
        AC_FWD(A::SendEvent, SendEvent, 0x276060),
        AC_FWD(cAnimatableStartAnimationBodies::StartNamedAnimation, StartNamedAnimation, 0x276090),
        AC_FWD(cAnimatablePlaybackBodies::PlayAnimation, PlayAnimation, 0x277cf0),
        AC_FWD(cAnimatableStartAnimationBodies::StartKeyedAnimation, StartKeyedAnimation, 0x276ed0),
        AC_FWD(cAnimatablePlaybackBodies::StopAnimations, StopAnimations, 0x278b30),
        AC_FWD(cAnimatableLookAtBodies::StartLookAt, StartLookAt, 0x279630),
        AC_FWD(cAnimatableReachBodies::Reach, Reach, 0x27aae0),
        AC_FWD(A::BandCode, BandCode, 0x26e080),
        AC_FWD(cAnimatablePlaybackBodies::StopTrack, EndRequest, 0x26be70),
        AC_FWD(A::ClearRequests, ClearRequests, 0x271c00),
        MakeFwdOut<&A::WorldPosition>("A::WorldPosition", 0x270b60, sizeof(nGZCompGeom::Vec3)),
        AC_FWD(A::WorldHeading, WorldHeading, 0x2709e0),
        AC_FWD(A::AnimTableFor, AnimTableFor, 0x26e5d0),
        AC_FWD(A::LookUpSimAnimation, LookUpSimAnimation, 0x26fea0),
        AC_FWD(A::LookUpTableAnimation, LookUpTableAnimation, 0x2702f0),
        AC_FWD(A::LookUpPersonAnimation, LookUpPersonAnimation, 0x26ec50),
        AC_FWD(A::QueryInterface, QueryInterface, 0x2740d0),
        MakeFwdOut<&A::GetTypeInfo>("A::GetTypeInfo", 0x2751a0, sizeof(cPersistTypeInfo)),
        AC_FWD(A::SetFacing, SetFacing, 0x272570),
        AC_FWD(A::MoveTo, MoveTo, 0x272fa0),
        AC_FWD(A::PutInContainerSlot, PutInContainerSlot, 0x2725c0),
        AC_FWD(A::Detach, Detach, 0x273000),
        AC_FWD(A::ObjectRemoved, ObjectRemoved, 0x272210),
        AC_FWD(A::Activate, Activate, 0x272610),
        AC_FWD(A::UpdateRequests, UpdateRequests, 0x272680),
        AC_FWD(A::RunPrimitive, RunPrimitive, 0x273150),
        AC_FWD(A::IsKindOf, IsKindOf, 0x274bc0),
        AC_FWD(A::ResetOptions, ResetOptions, 0x270ca0),
        AC_FWD(A::LoadModel, LoadModel, 0x26dca0),
        AC_FWD(A::SyncPlacement, SyncPlacement, 0x270570),
        AC_FWD(A::ResetRootTransform, ResetRootTransform, 0x274250),
        AC_FWD(A::OnEvent, OnEvent, 0x273f20),
        AC_FWD(A::OnPostEvent, OnPostEvent, 0x273e60),
        AC_FWD(A::ShiftTimes, ShiftTimes, 0x26dbc0),
        AC_FWD(A::MakeRequest, MakeRequest, 0x26bfc0),
        AC_FWD(A::QueueEvent, QueueEvent, 0x26cae0),
        AC_FWD(A::PushBack, PushBack, 0x26bf00),
        AC_FWD(A::Remove, Remove, 0x271c80),
        AC_FWD(A::SetLastAnimation, SetLastAnimation, 0x274970),
        AC_FWD(A::SetEventListener, SetEventListener, 0x274860),
        AC_FWD(A::CarryOutTransfer, CarryOutTransfer, 0x274c20),
        AC_FWD(A::RestoreRequest, RestoreRequest, 0x273830),
        AC_FWD(A::PredictAnimation, PredictAnimation, 0x2752d0),
        AC_FWD(A::AnimationKeyFor, AnimationKeyFor, 0x2751f0),
        AC_FWD(A::PreloadAnimation, PreloadAnimation, 0x26ded0),
        AC_FWD(A::RequestAt, RequestAt, 0x26d530),
        AC_FWD(A::FindByFlags, FindByFlags, 0x26d5c0),
        AC_FWD(A::Find, Find, 0x26db00),
        AC_FWD(A::FindByName, FindByName, 0x26d9a0),
        AC_FWD(A::AnimRequestFor, AnimRequestFor, 0x26d550),
        AC_FWD(A::TopRequest, TopRequest, 0x26d850),
        AC_FWD(A::BestRequest, BestRequest, 0x26d630),
        AC_FWD(A::HasPendingRequestForBetty, HasPendingRequestForBetty, 0x2718e0),
        AC_FWD(A::IndexOf, IndexOf, 0x270c40),
        AC_FWD(A::Count, Count, 0x2721e0),
        AC_FWD(A::FindActionEvent, FindActionEvent, 0x26fdd0),
        AC_FWD(A::DumpChannels, DumpChannels, 0x26faf0),
        // cIObject slot 91 (the image's vtordisp thunk 0x274a3a) and slot 23 (thunk 0x2741ab, then adjustor 0x264320)
        AC_FWD(nTSSG::cObjectPlacementBodies::FindNamedNode, FindNamedNode, 0x267070),
        MakeFwdMember<&RemoveExtensionShape, &nGZSceneGraph::cObjectGraphNodeImpl::RemoveExtension>(
            "cObjectGraphNodeImpl::RemoveExtension", 0xa34870),
    };
}

// The body an image table entry reaches: its adjustor and vtordisp thunks and jumps followed until a listed RVA.
int ResolveEntry(const std::vector<Fwd> &fwds, const void *entry)
{
    const auto *p = static_cast<const uint8_t *>(entry);
    for (int step = 0; step < 8; ++step) {
        const uint32_t rva = uint32_t(p - GameAddress<uint8_t>(0));
        for (size_t i = 0; i < fwds.size(); ++i)
            if (fwds[i].rva == rva) return int(i);
        if (p[0] == 0x2b && p[1] == 0x49 && p[2] == 0xfc) // sub ecx,[ecx-4]
            p += 3;
        else if (p[0] == 0x83 && (p[1] == 0xe9 || p[1] == 0xc1)) // sub/add ecx,imm8
            p += 3;
        else if (p[0] == 0x81 && (p[1] == 0xe9 || p[1] == 0xc1)) // sub/add ecx,imm32
            p += 6;
        else if (p[0] == 0xe9) {
            int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            p += 5 + rel;
        } else
            return -1;
    }
    return -1;
}

// The body a recorded call reached, as the first listed one with the same code of ours (two of ours the linker folded
// are one stand-in), or -1.
int FwdOf(const std::vector<Fwd> &fwds, const void *who)
{
    for (size_t i = 0; i < fwds.size(); ++i)
        if (fwds[i].tag == who) {
            for (size_t j = 0; j < i; ++j)
                if (fwds[j].ours == fwds[i].ours) return int(j);
            return int(i);
        }
    return -1;
}

uint32_t DrawWord(std::mt19937 &rng, const Fwd &f, unsigned i)
{
    if (f.floats >> i & 1) {
        const float v = float(int32_t(rng() % 40001) - 20000) / 64.0f;
        return RawWord(v);
    }
    if (f.mask[i] == 0xff) return (rng() & 0xffffff00u) | (rng() % 3 ? rng() % 2 : rng() & 0xff);
    return rng() % 8 ? uint32_t(rng()) : 0u;
}

struct FwdSide {
    uint32_t result;
    unsigned calls;
    FwdCall call;
    uint8_t out[64];
};

// One slot on one side: the object's words before and after (they must not change), the calls recorded, the result.
FwdSide RunFwdSide(difftest::Context &ctx, uint8_t *self, const uint32_t *tables, unsigned face, unsigned slot,
                   const Fwd &f, const uint32_t *words, const char *side)
{
    for (unsigned t = 0; t < 8; ++t) std::memcpy(self + kFaces[t], &tables[t], 4);
    alignas(16) uint8_t before[kSize];
    std::memcpy(before, self, kSize);
    alignas(16) uint8_t out[64];
    std::memset(out, 0xee, sizeof out);
    uint32_t a[kMaxWords];
    std::memcpy(a, words, sizeof a);
    if (f.outSize) a[0] = drawfx::P(out);
    gFwdCallCount = 0;
    void *const at = self + kFaces[face];
    FwdSide s{};
    s.result = f.call(vtfaces::SlotOf(at, slot), at, a);
    s.calls = gFwdCallCount;
    s.call = gFwdCalls[0];
    std::memcpy(s.out, out, sizeof out);
    if (f.outSize) {
        if (s.result != drawfx::P(out)) ctx.Fail("%s: face +%#x slot %u (%s) returns not its buffer", side, kFaces[face], slot, f.name);
        s.result = 0;
        s.call.a[0] = 0;
    }
    if (std::memcmp(before, self, kSize) != 0) ctx.Fail("%s: face +%#x slot %u (%s) changed the object", side, kFaces[face], slot, f.name);
    return s;
}

void CompareFwd(difftest::Context &ctx, const std::vector<Fwd> &fwds, unsigned face, unsigned slot, const Fwd &f,
                const FwdSide &theirs, const FwdSide &ours)
{
    ++ctx.cases;
    const unsigned tf = kFaces[face];
    if (theirs.calls != 1 || ours.calls != 1) {
        ctx.Fail("face +%#x slot %u (%s): %u calls of the listed bodies through the image's table, %u through ours", tf,
                 slot, f.name, theirs.calls, ours.calls);
        return;
    }
    const int who = FwdOf(fwds, theirs.call.who), whoOurs = FwdOf(fwds, ours.call.who);
    if (who != whoOurs) {
        ctx.Fail("face +%#x slot %u: the image's reaches %s, ours %s", tf, slot, who < 0 ? "?" : fwds[who].name,
                 whoOurs < 0 ? "?" : fwds[whoOurs].name);
        return;
    }
    if (theirs.call.self != ours.call.self)
        ctx.Fail("face +%#x slot %u (%s): `this` 0x%08x, ours 0x%08x", tf, slot, f.name, theirs.call.self,
                 ours.call.self);
    for (unsigned i = 0; i < f.words; ++i)
        if ((theirs.call.a[i] ^ ours.call.a[i]) & f.mask[i])
            ctx.Fail("face +%#x slot %u (%s): argument %u 0x%08x, ours 0x%08x", tf, slot, f.name, i, theirs.call.a[i],
                     ours.call.a[i]);
    if (!f.retVoid && ((theirs.result ^ ours.result) & f.retMask))
        ctx.Fail("face +%#x slot %u (%s): returns 0x%08x, ours 0x%08x", tf, slot, f.name, theirs.result, ours.result);
    if (f.outSize && std::memcmp(theirs.out, ours.out, sizeof theirs.out) != 0)
        ctx.Fail("face +%#x slot %u (%s): the result's bytes differ", tf, slot, f.name);
}

// ---- SG_AnimatableClass_Adapters ----

// One of the four bodies cAnimatableClassAdapters stands for, called at its RVA (`original`) or through the adapter the
// hook table points at, on a planted object: the setters' face pointer is the cIAnimatable face, CancelAttachedRequest's the object.
void RunAdapters(bool original, std::mt19937 &rng)
{
    World &w = gw;
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    uint8_t *const self = MakeObject(kOurs);
    drawfx::AddRange(self, kSize, kObjectTag);
    auto *const a = reinterpret_cast<cAnimatable *>(self);
    a->mLastEndTick = int32_t(rng());
    a->mLastSyncTick = int32_t(rng());
    a->mLastName.mString.assign(kNames[rng() % std::size(kNames)]);
    void *const face = self + cAnimatable::kAnimatableFace;
    using SetTick = void(__fastcall *)(void *, void *, int32_t);
    using Name = const char *(__fastcall *)(void *, void *);
    using Primary = void(__fastcall *)(void *, void *, void *);
    using nTSSG::cAnimatableClassAdapters;
    const unsigned which = rng() % 4;
    drawfx::Note("adapter", which);
    switch (which) {
    case 0:
    case 1: {
        const int32_t tick = rng() % 4 ? int32_t(rng()) : int32_t(cAnimatable::kNoTick);
        const SetTick fn = original ? gCtx->Original<SetTick>(which ? 0x2748c0 : 0x2748e0)
                                    : which ? &cAnimatableClassAdapters::SetLastSyncTick : &cAnimatableClassAdapters::SetUnidentified144;
        fn(face, nullptr, tick);
        break;
    }
    case 2: {
        const Name fn = original ? gCtx->Original<Name>(0x274090) : &cAnimatableClassAdapters::LastAnimationName;
        const char *const got = fn(face, nullptr);
        NoteResult("name at", self, drawfx::P(got));
        drawfx::Note("name length", uint32_t(std::strlen(got)));
        break;
    }
    default: {
        w.target.Returns(28, rng() % 3 ? uint32_t(rng()) : 0u);
        w.target.Returns(6, uint32_t(rng()));
        const Primary fn = original ? gCtx->Original<Primary>(0x2741c0) : &cAnimatableClassAdapters::CancelAttachedRequest;
        fn(self, nullptr, &w.target);
        break;
    }
    }
    NoteObject("after", self);
    uint32_t flag[1] = {1};
    vtfaces::CallSlot(self, 0, 1, flag);
}

} // namespace

// Verifies: the constructor 0x26b9d0 and the destructor 0x26bc80.
DIFF_TEST(SG_AnimatableClass_Lifetime, 0x26b9d0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cAnimatable lifetime", 400, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunLifetime(original, rng);
                         ++ctx.cases;
                     });
}

// Our eight tables: none of their slots is the image's, each face holds that face's table, our vbtables have the image's
// entries; each slot in kOps does on our object what the image's slot of the same face does (every one first on some
// seeds, then drawn ones; the deleting destructor or the last Release at the end).
DIFF_TEST(SG_AnimatableClass_Slots, 0x2748e0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    {
        uint8_t *const self = MakeObject(kOurs);
        for (unsigned t = 0; t < 8; ++t) {
            const uint32_t word = Word(self, kFaces[t]);
            ++ctx.cases;
            if (VtWord(word) != drawfx::P(GameAddress<void>(kImageTables[t])))
                ctx.Fail("face +%#x holds 0x%08x, not the table of that face", kFaces[t], word);
            const auto *const table = *reinterpret_cast<void *const *const *>(self + kFaces[t]);
            for (unsigned i = 0; i < kTableSlots[t]; ++i, ++ctx.cases)
                if (InImage(table[i])) ctx.Fail("table +%#x slot %u is the image's", kFaces[t], i);
        }
        for (unsigned v = 0; v < 3; ++v) {
            const uint32_t word = Word(self, kVbptrs[v]);
            ++ctx.cases;
            if (VtWord(word) != drawfx::P(GameAddress<void>(kImageVbtables[v])))
                ctx.Fail("vbptr +%#x holds 0x%08x, not that face's vbtable", kVbptrs[v], word);
            const auto *ours = reinterpret_cast<const int32_t *>(uintptr_t(word));
            const auto *theirs = GameAddress<const int32_t>(kImageVbtables[v]);
            for (unsigned i = 0; i < kVbEntries[v]; ++i, ++ctx.cases)
                if (ours[i] != theirs[i])
                    ctx.Fail("vbtable +%#x entry %u: %d, the image's %d", kVbptrs[v], i, ours[i], theirs[i]);
        }
        const OwnVirtual own[] = {
            AC_OWN(ReadFromStream, 0x271dc0),      AC_OWN(WriteToStream, 0x274520),
            AC_OWN(ReadRequest, 0x275640),         AC_OWN(WriteRequest, 0x275df0),
            AC_OWN(ReadLookAtRequest, 0x275890),   AC_OWN(WriteLookAtRequest, 0x275f80),
            AC_OWN(ReadListedRequest, 0x2753d0),   AC_OWN(WriteListedRequest, 0x275a80),
            AC_OWN(RebindRequests, 0x270fb0),      AC_OWN(CancelAttachedRequest, 0x2741c0),
            AC_OWN(EventFraction, 0x273d30),       AC_OWN(BlendMode, 0x26db80),
            AC_OWN(ParseAnimSpec, 0x26e2a0),       AC_OWN(MakeBlend, 0x26e100),
            AC_OWN(AnimNameParts, 0x26d150),       AC_OWN(InteractionPrefixes, 0x26d320),
            AC_OWN(RefreshQueueNodes, 0x274200),   AC_OWN(SendEvent, 0x276060),
            AC_OWN(StartNamedAnimation, 0x276090), AC_OWN(PlayAnimation, 0x277cf0),
            AC_OWN(StartKeyedAnimation, 0x276ed0), AC_OWN(StopAnimations, 0x278b30),
            AC_OWN(StartLookAt, 0x279630),         AC_OWN(Reach, 0x27aae0),
            AC_OWN(BandCode, 0x26e080),            AC_OWN(EndRequest, 0x26be70),
            AC_OWN(ClearRequests, 0x271c00),       AC_OWN(WorldPosition, 0x270b60),
            AC_OWN(WorldHeading, 0x2709e0),        AC_OWN(AnimTableFor, 0x26e5d0),
            AC_OWN(LookUpSimAnimation, 0x26fea0),  AC_OWN(LookUpTableAnimation, 0x2702f0),
            AC_OWN(LookUpPersonAnimation, 0x26ec50),
        };
        const auto *const imagePrimary = GameAddress<void *const>(kImageTables[0]);
        for (const OwnVirtual &o : own) {
            ++ctx.cases;
            if (o.slot < 0 || o.slot >= int(kTableSlots[0]))
                ctx.Fail("%s: no primary slot read from its member pointer (%d)", o.name, o.slot);
            else if (imagePrimary[o.slot] != GameAddress<void>(o.rva))
                ctx.Fail("%s is our primary slot %d; the image's slot %d is not %#x", o.name, o.slot, o.slot, o.rva);
        }
        uint32_t flag[1] = {1};
        vtfaces::CallSlot(self, 0, 1, flag);
    }
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cAnimatable slots", 300, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         const bool sweep = rng() % 4 == 0;
                         RunSlots(original ? kOursImageTables : kOurs, rng, sweep);
                         ++ctx.cases;
                     });
}

// Every slot of the image's eight tables whose entry (through its thunks) is one of the bodies MakeFwds lists, called on
// one object through the image's table and then through ours, with a recorder standing in for that body on both sides:
// the same body reached once, with the same `this` and argument words (the bits both the body and the virtual read: a
// byte or short of either is compared as that), the same result (a by-value result's bytes), the object unchanged. Six
// drawn argument sets a slot. Every listed body must be some slot's.
DIFF_TEST(SG_AnimatableClass_Forwarders, 0x271dc0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    std::vector<Fwd> fwds = MakeFwds();
    uint8_t *const self = MakeObject(kOurs);
    uint32_t ours[8], image[8];
    for (unsigned t = 0; t < 8; ++t) {
        ours[t] = Word(self, kFaces[t]);
        image[t] = drawfx::P(GameAddress<void>(kImageTables[t]));
    }
    std::mt19937 rng(0x261127);
    {
        std::vector<std::unique_ptr<shape::CodePatch>> patches;
        for (const Fwd &f : fwds) {
            patches.push_back(std::make_unique<shape::CodePatch>(GameAddress<void>(f.rva), f.stand));
            patches.push_back(std::make_unique<shape::CodePatch>(f.ours, f.stand));
        }
        for (unsigned face = 0; face < 8; ++face)
            for (unsigned slot = 0; slot < kTableSlots[face]; ++slot) {
                const int k = ResolveEntry(fwds, GameAddress<void *const>(kImageTables[face])[slot]);
                if (k < 0) continue;
                Fwd &f = fwds[k];
                ++f.reached;
                for (int round = 0; round < 6; ++round) {
                    uint32_t words[kMaxWords] = {};
                    for (unsigned i = 0; i < f.words; ++i) words[i] = DrawWord(rng, f, i);
                    gFwdRet = f.retBool ? rng() % 2 : rng() % 4 ? uint32_t(rng()) : 0u;
                    gFwdRetFloat = float(int32_t(rng() % 40001) - 20000) / 32.0f;
                    gFwdOutSize = f.outSize;
                    gFwdOutFill = uint8_t(rng());
                    const FwdSide theirs = RunFwdSide(ctx, self, image, face, slot, f, words, "image");
                    const FwdSide mine = RunFwdSide(ctx, self, ours, face, slot, f, words, "ours");
                    CompareFwd(ctx, fwds, face, slot, f, theirs, mine);
                }
            }
        while (!patches.empty()) patches.pop_back();
    }
    for (unsigned t = 0; t < 8; ++t) std::memcpy(self + kFaces[t], &ours[t], 4);
    for (const Fwd &f : fwds) {
        ++ctx.cases;
        if (!f.reached) ctx.Fail("%s (%#x): no slot of the image's tables reaches it", f.name, f.rva);
    }
    uint32_t flag[1] = {1};
    vtfaces::CallSlot(self, 0, 1, flag);
}

// cAnimatableClassAdapters' four bodies (the hook table's entries for 0x2748e0, 0x2748c0, 0x274090 and 0x2741c0): each
// adapter against the original at its RVA, on a planted object (drawn ticks and name; CancelAttachedRequest's target answering drawn
// words): the object's words after, the result, the target's calls.
DIFF_TEST(SG_AnimatableClass_Adapters, 0x2748c0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    sgfx::CheckSides(ctx, "cAnimatable class adapters", 200, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunAdapters(original, rng);
                         ++ctx.cases;
                     });
}
