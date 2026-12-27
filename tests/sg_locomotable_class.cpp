// Differential tests of nTSSG::cLocomotable's construction, tables and small bodies (lane 261127y; src/sg/cLocomotable.*).
//
// SG_LocomotableClass_Lifetime: the constructor (0x27d550) with the most-derived flag 1, or 0 with the vbptrs already
// set (to cLocomotable's own vbtables, or to cPerson's five, as cPerson's constructor calls it: the virtual bases then
// sit at cPerson's offsets), then both walk records filled (their seven counted references, each set or not, the step
// list kept, replaced or none, drawn values), and the destructor 0x27d9a0 against ours. Then the walk record's own
// destructor 0x27dab0 against ours on a standalone record. Compared: every constructed word over 0x400 bytes (our
// tables and vbtables recorded as the image's of the same face; pointers by what they point at; narrowed for lane
// 261208b: inherited cAnimatable::mPlacedTransform +0x17c..+0x197, which 0x26b9d0 leaves unset and ours value-inits to
// 0, is zeroed on the original side before noting), the fakes' log (the
// director's GetClassObject calls, the step lists' Clear and Release, the references' Release through their virtual
// base, in order), every delete in order (which block, the size), the counts left, and the records' words after the
// destructor.
//
// SG_LocomotableClass_Slots: our object (cLocomotable::Create) through the image's nine tables (written over ours)
// against our own tables: drawn calls through every face (QueryInterface, AddRef and Release on the six IUnknown faces;
// GetTypeInfo; the aggregate's Detach, UpdateRequests and RunPrimitive; cIObject's IsKindOf, ShiftTimes and the getters
// behind the vtordisp thunks; cIAnimatable's slots as cAnimatable's test calls them; cILocomotable's eight getters;
// primary 61 NotAdvancing), each in a sweep on some seeds, then the object destroyed through the deleting destructor
// (primary slot 0) or the last Release through the aggregate or the cIObject face. The bodies those reach that other
// groups verified (EndStep, FollowOneStep, CheckCollisions, ChangeWalkStyle; cAnimatable's Detach, UpdateRequests and
// RunPrimitive) are stood in at their RVA and at our function at once, recording `this` and the arguments. The
// object's words after each call, the results, the fakes' log, the deletes and the counts are compared. It also checks
// that no slot of our nine tables is the image's, that our four vbtables have the image's entries, that each face holds
// the table of that face, and that the slot our compiler gave each primary virtual is the image's slot of that body.
//
// SG_LocomotableClass_Forwarders: the slots that reach the heavier bodies (cAnimatable's 73 forwarders' bodies, the
// Locomotable*Bodies groups' bodies, and cLocomotable's own four the persist test verifies (lane 261128a): ReadFromStream
// 0x286530, WriteToStream 0x287820, ObjectRemoved 0x287050, UpdateLayerTags 0x287cc0). Each is patched at its image RVA
// and at our function (for the four, our member's body: the code our own table's entry reaches through its thunks) with
// a recorder typed from its signature; then every image table
// entry that resolves to one of them is called on one object, with the image's tables and then with ours, on drawn
// arguments: one call each side, the same body, the same `this` (which face), the arguments and the result (masked to
// the bytes both the virtual and the body define), the object unchanged; every listed body reached by some slot except
// cAnimatable's eleven cLocomotable overrides.
//
// SG_LocomotableClass_Adapters: the hook table's adapters (Create 0x284990, the deleting destructor 0x27dbc0,
// QueryInterface 0x2876e0, GetTypeInfo 0x288000, Detach 0x2873b0, UpdateRequests 0x287300, RunPrimitive 0x287460,
// IsKindOf 0x287f60, ShiftTimes 0x27f3f0, NotAdvancing 0x285c50 and the six getters 0x284f50, 0x284ec0, 0x284ea0,
// 0x284ee0, 0x285070, 0x284f40) against the original bodies at their RVAs, on a planted object.
//
// The allocations come from one heap on both sides (the image's operator new 0x824632 jumps to ours), poisoned with a
// drawn byte (heappoison) so a word one side leaves unwritten shows. The director (0x1ae18d and our
// GZCOM) is stood in: its GetClassObject hands out step lists (fakes) in turn.
//
// Not compared (the original does not define more, or nothing reads it):
//   - the object's memory after its destructor ran outside cLocomotable's own data (+0x1a4..+0x34f): cAnimatable's
//     destructor runs after and its own test compares its part;
//   - the upper bits of byte and bool results (the callers read al), and of cAnimatable's RunPrimitive's answer that
//     RunPrimitive 0x287460 returns.
// Narrowings:
//   - (notes/decisions.md, 2026-11-26 destructor rule) no reference's or step list's Release throws;
//   - CheckCollisions' name argument is compared by its text (each side passes its own copy of "OnPreSimulatorTick");
//   - the ChangeWalkStyle stand-in answers a whole word 0 or 1 (0x287460 stores the callee's eax into *result; ours
//     stores the byte the member returns: the body, 0x288120, verified by its own group, returns a bool in al).
#include "code_patch.h"
#include "heap_poison.h"
#include "sg_animatable_fx.h"
#include "sgfx.h"
#include "vtable_faces.h"

#include "rz/StaticGetters.h"
#include "sg/AnimatableLookAt.h"
#include "sg/AnimatablePlayback.h"
#include "sg/AnimatableReach.h"
#include "sg/AnimatableStartAnimation.h"
#include "sg/LocomotableBeginFollow.h"
#include "sg/LocomotableFollow.h"
#include "sg/LocomotableMotion.h"
#include "sg/LocomotableSegments.h"
#include "sg/LocomotableWalkStyle.h"
#include "sg/LocomotableWalkStyleChange.h"
#include "sg/cAnimatable.h"
#include "sg/cAnimatableFaces.h"
#include "sg/cLocomotable.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <memory>
#include <random>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#define LC_TABLES(X)                                                                                                    \
    X(LcPrimary,                                                                                                        \
      "??_7cLocomotable@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIObjectV@nTSSG@@UcObjectBehaviorTraits@2@@nGZEvent@@@",   \
      0xdb17ac)                                                                                                         \
    X(LcPersist, "??_7cLocomotable@nTSSG@@6BcIGZPersistSerializableReferent@@@", 0xdb18c8)                              \
    X(LcPlaceable, "??_7cLocomotable@nTSSG@@6BcIPlaceable@1@@", 0xdb18e8)                                               \
    X(LcSpatial, "??_7cLocomotable@nTSSG@@6BcISpatialDataSource@1@@", 0xdb190c)                                         \
    X(LcIllumination, "??_7cLocomotable@nTSSG@@6BcIIlluminationDataSource@1@@", 0xdb1934)                               \
    X(LcAggregate, "??_7cLocomotable@nTSSG@@6BcIEdithObjectAggregate@@@", 0xdb194c)                                     \
    X(LcObject, "??_7cLocomotable@nTSSG@@6BcIBoundedNode@nGZSceneGraph@@@", 0xdb19a0)                                   \
    X(LcAnimatable, "??_7cLocomotable@nTSSG@@6B@", 0xdb1bc0)                                                            \
    X(LcLocomotable, "??_7cLocomotable@nTSSG@@6BcILocomotable@1@@", 0xdb1c40)                                           \
    X(LcVbtable, "??_8cLocomotable@nTSSG@@7BcIObjectV@1@@", 0xdb1c90)                                                   \
    X(LcObjectVbtable, "??_8cLocomotable@nTSSG@@7BcIObject@1@@", 0xdb1ca4)                                              \
    X(LcAnimatableVbtable, "??_8cLocomotable@nTSSG@@7BcIAnimatable@1@@", 0xdb1cac)                                      \
    X(LcLocomotableVbtable, "??_8cLocomotable@nTSSG@@7B@", 0xdb1cb8)
// cAnimatable's (the destructor's cAnimatable part stores them).
#define LCAC_TABLES(X)                                                                                                  \
    X(LcAcPrimary,                                                                                                      \
      "??_7cAnimatable@nTSSG@@6B?$cAbstractBehaviorTypeST@VcIObjectV@nTSSG@@UcObjectBehaviorTraits@2@@nGZEvent@@@",    \
      0xdb0d14)                                                                                                         \
    X(LcAcPersist, "??_7cAnimatable@nTSSG@@6BcIGZPersistSerializableReferent@@@", 0xdb0dc8)                             \
    X(LcAcPlaceable, "??_7cAnimatable@nTSSG@@6BcIPlaceable@1@@", 0xdb0de8)                                              \
    X(LcAcSpatial, "??_7cAnimatable@nTSSG@@6BcISpatialDataSource@1@@", 0xdb0e0c)                                        \
    X(LcAcIllumination, "??_7cAnimatable@nTSSG@@6BcIIlluminationDataSource@1@@", 0xdb0e34)                              \
    X(LcAcAggregate, "??_7cAnimatable@nTSSG@@6BcIEdithObjectAggregate@@@", 0xdb0e4c)                                    \
    X(LcAcObject, "??_7cAnimatable@nTSSG@@6BcIBoundedNode@nGZSceneGraph@@@", 0xdb0ea0)                                  \
    X(LcAcAnimatable, "??_7cAnimatable@nTSSG@@6B@", 0xdb10c0)                                                           \
    X(LcAcVbtable, "??_8cAnimatable@nTSSG@@7BcIObjectV@1@@", 0xdb113c)                                                  \
    X(LcAcObjectVbtable, "??_8cAnimatable@nTSSG@@7BcIObject@1@@", 0xdb114c)                                             \
    X(LcAcAnimatableVbtable, "??_8cAnimatable@nTSSG@@7BcIAnimatable@1@@", 0xdb1154)
VTFACES_TABLES(LC_TABLES);
VTFACES_TABLES(LCAC_TABLES);

#define LCFX_IFACE(var, name, n, slots)                                                                                 \
    inline constexpr auto var##Slots = slots;                                                                           \
    inline constexpr drawfx::Iface var{name, n, var##Slots.data(), false, drawfx::kTestTable}

namespace {

using drawfx::Fake;
using drawfx::Ret;
using drawfx::Slot;
using nTSSG::cAnimatable;
using nTSSG::cLocomotable;
using nTSSG::LocoWalkState;

// cIPath (the walk's +0x04, its own table): 22 Length (WalkLength 0x284f50).
LCFX_IFACE(kPath, "cIPath", 23, ([] {
               auto r = animfx::NoneSlots<23>();
               r[22] = {0, Ret::Float, true, "Length", ""};
               return r;
           }()));
// The step events list (the walk's +0x20): 1 AddRef, 2 Release (counted), 11 Clear.
LCFX_IFACE(kEvents, "StepEvents", 14, ([] {
               auto r = animfx::NoneSlots<14>();
               r[1] = {0, Ret::Int, true, "AddRef", ""};
               r[2] = {0, Ret::Int, true, "Release", ""};
               r[11] = {0, Ret::Int, true, "Clear", ""};
               return r;
           }()));
// cTSBehaviorNode (ifaces/cTSBehaviorNode.h): 3 GetOpcode (a short), 16 GetParam.
LCFX_IFACE(kNode, "cTSBehaviorNode", 17, ([] {
               auto r = animfx::NoneSlots<17>();
               r[3] = {0, Ret::Int, true, "GetOpcode", ""};
               r[16] = {0, Ret::Int, true, "GetParam", ""};
               return r;
           }()));

constexpr uint32_t kSize = cLocomotable::kSize;
constexpr uint32_t kBlock = 0x500, kNoted = 0x400; // the lifetime block (cPerson's layout reaches past 0x3bc)
constexpr unsigned kRefs = 7, kSteps = 6, kRequests = 4;
constexpr uint32_t kObjectTag = 0x7e000000, kBlockTag = 0x7e100000, kRefsTag = 0x7e200000, kRequestsTag = 0x7e300000,
                   kBufTag = 0x7e400000, kRecordTag = 0x7e500000;
constexpr uint32_t kWalk = 0x1a4, kSaved = 0x278, kRecordSize = 0xd4;

constexpr uint32_t kFaces[9] = {0,
                                0xc,
                                0x70,
                                0x74,
                                0x78,
                                cLocomotable::kAggregateFace,
                                cLocomotable::kObjectFace,
                                cLocomotable::kAnimatableFace,
                                cLocomotable::kLocomotableFace};
constexpr uint32_t kImageTables[9] = {0xdb17ac, 0xdb18c8, 0xdb18e8, 0xdb190c, 0xdb1934,
                                      0xdb194c, 0xdb19a0, 0xdb1bc0, 0xdb1c40};
constexpr unsigned kTableSlots[9] = {70, 7, 8, 9, 5, 20, 135, 31, 20};
constexpr uint32_t kVbptrs[4] = {4, 0x360, 0x36c, 0x378};
constexpr uint32_t kImageVbtables[4] = {0xdb1c90, 0xdb1ca4, 0xdb1cac, 0xdb1cb8};
constexpr unsigned kVbEntries[4] = {5, 2, 3, 4};
// cPerson's (its constructor plants them before it calls 0x27d550 with flag 0).
constexpr uint32_t kPersonVbptrs[5] = {4, 0x394, 0x3a0, 0x3ac, 0x3b8};
constexpr uint32_t kPersonVbtables[5] = {0xdb28bc, 0xdb28d4, 0xdb28dc, 0xdb28e8, 0xdb28f8};

// The slot our compiler gave a virtual member: the member pointer's code is a vcall thunk (`mov eax,[ecx]` then
// `jmp [eax+disp]`), behind incremental-link jumps or not; -1 when it is no such thunk.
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

struct OwnVirtual {
    const char *name;
    int slot;
    uint32_t rva;
};
#define LC_OWN(fn, rva) OwnVirtual{#fn, OwnSlot(&cLocomotable::fn), rva}
#define LC_OWNT(fn, type, rva) OwnVirtual{#fn, OwnSlot(static_cast<type>(&cLocomotable::fn)), rva}

struct World {
    alignas(16) uint8_t block[kBlock]; // the lifetime test's object
    alignas(16) uint8_t record[kRecordSize + 0xc];
    animfx::VbObj refs[2][kRefs]; // each record's +4..+0x1c
    Fake own[2][kRefs], base[2][kRefs];
    Fake steps[kSteps], com, node;
    animfx::VbObj requests[kRequests];
    Fake request[kRequests], requestBase[kRequests];
    Fake listener[2];
    alignas(16) uint8_t elem[16], params[16];
    int32_t result[2];
    uint32_t stepRet, styleRet, primRet;
};
World gl;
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
uint32_t VtWord(uint32_t w) { return VTFACES_MAP(LC_TABLES, w, VTFACES_MAP(LCAC_TABLES, w, w)); }

// The director's GetClassObject (class, iid, out): the next step list into *out.
uint32_t ComCreate(Fake &self, const uint32_t *args)
{
    *reinterpret_cast<void **>(uintptr_t(args[2])) = &gl.steps[self.value[0]++ % kSteps];
    return 1;
}
void *__cdecl StandFramework() { return &gl.com; }

void ResetFakes()
{
    World &w = gl;
    for (unsigned r = 0; r < 2; ++r)
        for (unsigned i = 0; i < kRefs; ++i) {
            if (i == 0)
                w.own[r][i].Reset<kPath>(800 + 20 * r + i);
            else
                w.own[r][i].Reset<animfx::kOpaque>(800 + 20 * r + i);
            w.base[r][i].Reset<animfx::kUnknown>(810 + 20 * r + i);
            animfx::InitVb(w.refs[r][i], &w.own[r][i], &w.base[r][i], nullptr);
        }
    for (unsigned i = 0; i < kSteps; ++i) w.steps[i].Reset<kEvents>(850 + i);
    w.com.Reset<animfx::kCom>(860);
    w.com.On(3, &ComCreate);
    w.node.Reset<kNode>(861);
    for (unsigned i = 0; i < kRequests; ++i) {
        w.request[i].Reset<animfx::kRequest>(870 + i);
        w.requestBase[i].Reset<animfx::kUnknown>(880 + i);
        animfx::InitVb(w.requests[i], &w.request[i], &w.requestBase[i], nullptr);
    }
    w.listener[0].Reset<animfx::kUnknown>(890);
    w.listener[1].Reset<animfx::kUnknown>(891);
}

void AddRanges()
{
    drawfx::AddRange(gl.refs, sizeof gl.refs, kRefsTag);
    drawfx::AddRange(gl.requests, sizeof gl.requests, kRequestsTag);
    drawfx::AddRange(gl.elem, sizeof gl.elem + sizeof gl.params + sizeof gl.result, kBufTag);
}

// Pointer words of the object: cAnimatable's, and each walk record's +4..+0x20.
bool PointerAt(const uint8_t *self, uint32_t at)
{
    for (const uint32_t r : {kWalk, kSaved})
        if (at >= r + 4 && at <= r + 0x20) return true;
    return at == 0x88 || at == 0x8c || at == 0x90 || (at == 0xa0 && Word(self, 0xb4) > 15) ||
           (at >= 0xbc && at <= 0xd0) || at == 0x100 || (at >= 0x138 && at <= 0x140) ||
           (at == 0x15c && Word(self, 0x170) > 15) || at == 0x178 || at == 0x1a0;
}

// The object's words (in notes of eight, each led by its offset): a table of ours as the image's, the pointer members by
// what they point at, the rest as they are.
void NoteObject(const char *label, const uint8_t *self, uint32_t size = kSize, uint32_t from = 0)
{
    for (uint32_t row = from; row < size; row += 0x20) {
        drawfx::Call c;
        c.note = label;
        c.words.push_back(row);
        for (uint32_t at = row; at < row + 0x20 && at < size; at += 4) {
            const uint32_t w = Word(self, at), mapped = VtWord(w);
            c.words.push_back(mapped != w ? mapped : PointerAt(self, at) ? drawfx::Ptr(w) : w);
        }
        drawfx::gLog.push_back(std::move(c));
    }
}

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
    World &w = gl;
    drawfx::Call c;
    c.note = "refs";
    for (unsigned r = 0; r < 2; ++r)
        for (unsigned i = 0; i < kRefs; ++i) c.words.push_back(uint32_t(w.base[r][i].refs));
    for (unsigned i = 0; i < kSteps; ++i) c.words.push_back(uint32_t(w.steps[i].refs));
    for (unsigned i = 0; i < kRequests; ++i) c.words.push_back(uint32_t(w.requestBase[i].refs));
    c.words.push_back(uint32_t(w.listener[0].refs));
    c.words.push_back(uint32_t(w.listener[1].refs));
    c.words.push_back(gl.com.value[0]);
    drawfx::gLog.push_back(std::move(c));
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

int32_t DrawTick(std::mt19937 &rng) { return rng() % 3 ? int32_t(rng()) : int32_t(cLocomotable::kNoTick); }
float DrawFloat(std::mt19937 &rng) { return float(int32_t(rng() % 20001) - 10000) / 64.0f; }

// A walk record's references (each set or not, counted), its step list (kept, one of the fakes, or none) and values.
void PlantRecord(std::mt19937 &rng, LocoWalkState &walk, unsigned r)
{
    World &w = gl;
    void **const words = &walk.mSteps;
    for (unsigned i = 0; i < kRefs; ++i)
        if (rng() % 3) {
            words[i] = &w.refs[r][i];
            ++w.base[r][i].refs;
        } else {
            words[i] = nullptr;
        }
    switch (rng() % 4) {
    case 0: walk.mStepEvents = nullptr; break;
    case 1: walk.mStepEvents = &w.steps[rng() % kSteps]; break;
    default: break; // the director's
    }
    walk.mKind = rng() % 9;
    walk.mTick = DrawTick(rng);
    walk.mSegmentEndTick = uint32_t(DrawTick(rng));
    walk.mDelay = DrawFloat(rng);
    walk.mStartKey = DrawFloat(rng);
    walk.mSpeed = DrawFloat(rng);
    walk.mEndFacing = DrawFloat(rng);
    walk.mDurationMs = DrawFloat(rng);
    walk.mScale = DrawFloat(rng);
    walk.mEndPhase = DrawFloat(rng);
    walk.mResumeTick = DrawTick(rng);
    w.own[r][0].ReturnsFloat(22, DrawFloat(rng));
}

using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
using Dtor = void(__fastcall *)(void *, void *);

// ---- stand-ins (the bodies other groups verified, at their RVA and at ours) ----
void __fastcall StandEndStep(void *self, void *, void *walk, uint32_t flag, void **targets)
{
    drawfx::Note("EndStep", {drawfx::Ptr(self), drawfx::Ptr(walk), flag, drawfx::P(targets)});
}
int32_t __fastcall StandFollowOneStep(void *self, void *, void *walk, uint32_t stepArg, uint32_t flag)
{
    drawfx::Note("FollowOneStep", {drawfx::Ptr(self), drawfx::Ptr(walk), stepArg, flag});
    return int32_t(gl.stepRet);
}
void __fastcall StandCheckCollisions(void *face, void *, int32_t tick, const char *name)
{
    drawfx::Note("CheckCollisions", {drawfx::Ptr(face), uint32_t(tick), uint32_t(std::strlen(name)),
                                     uint32_t(std::hash<std::string_view>{}(name))});
}
uint32_t __fastcall StandChangeWalkStyle(void *self, void *, void *sim, const uint8_t *operands)
{
    drawfx::Note("ChangeWalkStyle", {drawfx::Ptr(self), drawfx::Ptr(sim), drawfx::Ptr(operands)});
    return gl.styleRet;
}
void __fastcall StandAcDetach(void *face, void *) { drawfx::Note("cAnimatable Detach", drawfx::Ptr(face)); }
void __fastcall StandAcUpdateRequests(void *face, void *, uint32_t word)
{
    drawfx::Note("cAnimatable UpdateRequests", {drawfx::Ptr(face), word});
}
uint32_t __fastcall StandAcRunPrimitive(void *face, void *, void *elem, void *node, int32_t *result)
{
    drawfx::Note("cAnimatable RunPrimitive", {drawfx::Ptr(face), drawfx::Ptr(elem), drawfx::Ptr(node), drawfx::Ptr(result)});
    return gl.primRet;
}

using nTSSG::animatable_faces::cAnimatableAdapters;
struct Stands {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn endStep{0x285d60, &nTSSG::cLocomotableFollowAdapters::EndStep, &StandEndStep};
    shape::StandIn followOneStep{0x2839f0, &nTSSG::cLocomotableFollowAdapters::FollowOneStep, &StandFollowOneStep};
    shape::StandIn checkCollisions{0x280db0, &nTSSG::cLocomotableSegmentsBodies::CheckCollisions, &StandCheckCollisions};
    shape::StandIn changeWalkStyle{0x288120, &nTSSG::cLocomotableWalkStyleChangeBodies::ChangeWalkStyle,
                                   &StandChangeWalkStyle};
    shape::StandIn acDetach{0x273000, &cAnimatableAdapters::Detach, &StandAcDetach};
    shape::StandIn acUpdateRequests{0x272680, &cAnimatableAdapters::UpdateRequests, &StandAcUpdateRequests};
    shape::StandIn acRunPrimitive{0x273150, &cAnimatableAdapters::RunPrimitive, &StandAcRunPrimitive};
};

void DrawAnswers(std::mt19937 &rng)
{
    gl.stepRet = rng() % 3 ? rng() % 2 : uint32_t(rng());
    gl.styleRet = rng() % 2;
    gl.primRet = (rng() & 0xffffff00u) | (rng() % 3 ? rng() % 2 : rng() & 0xff);
    gl.node.Returns(3, (rng() & 0xffff0000u) |
                           (rng() % 2 ? cLocomotable::kWalkStylePrimitive : rng() % 3 ? rng() & 0xffff : 0x73u));
    gl.node.Returns(16, gl.params);
    gl.result[0] = gl.result[1] = int32_t(rng());
    for (uint8_t &b : gl.params) b = uint8_t(rng());
}

// ---- SG_LocomotableClass_Lifetime ----

enum LifeMode { kComplete, kBaseOwnVbtables, kBasePersonVbtables };

void RunLifetime(bool original, std::mt19937 &rng)
{
    World &w = gl;
    const uint8_t pattern = rng() % 2 ? 0xcd : 0x5a;
    heappoison::Scope poison(*gCtx, pattern);
    uint8_t *const self = w.block;
    std::memset(w.block, pattern, sizeof w.block);
    drawfx::AddRange(w.block, sizeof w.block, kBlockTag);
    AddRanges();
    const LifeMode mode = LifeMode(rng() % 3);
    drawfx::Note("mode", uint32_t(mode));
    if (mode == kBaseOwnVbtables)
        for (unsigned v = 0; v < 4; ++v) *reinterpret_cast<void **>(self + kVbptrs[v]) = GameAddress<void>(kImageVbtables[v]);
    else if (mode == kBasePersonVbtables)
        for (unsigned v = 0; v < 5; ++v)
            *reinterpret_cast<void **>(self + kPersonVbptrs[v]) = GameAddress<void>(kPersonVbtables[v]);
    const uint32_t flag = mode == kComplete ? 1u : 0u;
    const Ctor ctor = original ? gCtx->Original<Ctor>(0x27d550) : reinterpret_cast<Ctor>(&cLocomotable_Constructor);
    drawfx::Note("constructor returns this", ctor(self, nullptr, flag) == self);
    // Narrowing (lane 261208b): inherited cAnimatable::cAnimatable (0x26b9d0) leaves mPlacedTransform (+0x17c, 7 floats)
    // unset while ours value-initialises it to 0.
    if (original) std::memset(self + 0x17c, 0, 0x1c);
    NoteObject("constructed", self, kNoted);
    NoteRefs();

    auto *const l = reinterpret_cast<cLocomotable *>(self);
    PlantRecord(rng, l->mWalk, 0);
    PlantRecord(rng, l->mSaved, 1);
    l->mSavedKind = rng() % 8;
    const void *known[4];
    const unsigned count = Known(self, known);
    NoteObject("filled", self, kNoted);

    gDeletes->Release();
    gDeletes->Begin();
    (original ? gCtx->Original<Dtor>(0x27d9a0) : reinterpret_cast<Dtor>(&cLocomotable_Destructor))(self, nullptr);
    gDeletes->End();
    NoteDeletes(known, count);
    gDeletes->Release();
    NoteRefs();
    // cLocomotable's own data as its destructor leaves it (cAnimatable's destructor, which runs after, does not touch it).
    NoteObject("destroyed", self, cLocomotable::kSize - 0x2c, kWalk);

    // The walk record's destructor alone, on a record of drawn words.
    std::memset(w.record, pattern, sizeof w.record);
    drawfx::AddRange(w.record, sizeof w.record, kRecordTag);
    auto *const rec = reinterpret_cast<LocoWalkState *>(w.record);
    PlantRecord(rng, *rec, rng() % 2);
    rec->mStepEvents = rng() % 3 ? &w.steps[rng() % kSteps] : nullptr; // (the planted one may be the poison)
    gDeletes->Begin();
    (original ? gCtx->Original<Dtor>(0x27dab0) : reinterpret_cast<Dtor>(&cLocomotable_WalkRecordDestructor))(rec, nullptr);
    gDeletes->End();
    drawfx::Note("record deletes", uint32_t(gDeletes->Count()));
    gDeletes->Release();
    NoteRefs();
    drawfx::Call c;
    c.note = "record";
    for (uint32_t at = 0; at < kRecordSize; at += 4) {
        const uint32_t word = Word(w.record, at);
        c.words.push_back(at >= 4 && at <= 0x20 ? drawfx::Ptr(word) : word);
    }
    drawfx::gLog.push_back(std::move(c));
}

// ---- SG_LocomotableClass_Slots ----

enum Mode { kOursImageTables, kOurs };

struct Op {
    uint8_t face; // index into kFaces
    uint8_t slot;
};
constexpr Op kOps[] = {
    {0, 61},                                                                       // primary
    {1, 0}, {1, 1}, {1, 2}, {1, 4},                                                // persist
    {2, 0}, {2, 1}, {2, 2},                                                        // placeable
    {3, 0}, {3, 1}, {3, 2},                                                        // spatial
    {4, 0}, {4, 1}, {4, 2},                                                        // illumination
    {5, 0}, {5, 1}, {5, 2}, {5, 6}, {5, 14}, {5, 15},                              // aggregate
    {6, 0}, {6, 1}, {6, 2}, {6, 20}, {6, 25}, {6, 33}, {6, 35}, {6, 37}, {6, 39}, {6, 49}, {6, 55}, {6, 68}, {6, 76},
    {6, 88}, {6, 126}, {6, 134},                                                   // cIObject
    {7, 2}, {7, 3}, {7, 4}, {7, 5}, {7, 6}, {7, 7}, {7, 8}, {7, 14}, {7, 22}, {7, 23}, {7, 24}, {7, 25}, {7, 26},
    {7, 27}, {7, 28},                                                              // cIAnimatable
    {8, 11}, {8, 12}, {8, 13}, {8, 14}, {8, 15}, {8, 16}, {8, 17}, {8, 18},        // cILocomotable
};
constexpr unsigned kOpCount = std::size(kOps);

constexpr uint32_t kIids[] = {nTSSG::cILocomotable::kIid, cLocomotable::kClassId, nTSSG::cIAnimatable::kIid,
                              0x7d4f2bb8, 0x1d517d52, 0x0df8ec21, 0xaae90adb, 0x7a365015, 0xfa1c39ed, 0xfa1c39f7,
                              0x12345678, 0,          0xba477a89, 0x00000001, 0x5d4f2ed3, 0xfd4f2ec6};

const char *const kNames[] = {"", "a2o-stand-idle", "an animation name past the inline buffer", "fifteen chars!!",
                              "sixteen chars!!!"};

uint8_t *MakeObject(Mode mode)
{
    auto *const self = reinterpret_cast<uint8_t *>(cLocomotable::Create()) - cLocomotable::kObjectFace;
    if (mode == kOursImageTables)
        for (unsigned f = 0; f < 9; ++f) *reinterpret_cast<void **>(self + kFaces[f]) = GameAddress<void>(kImageTables[f]);
    return self;
}

void PlantObject(std::mt19937 &rng, uint8_t *self)
{
    auto *const l = reinterpret_cast<cLocomotable *>(self);
    PlantRecord(rng, l->mWalk, 0);
    PlantRecord(rng, l->mSaved, 1);
    l->mSavedKind = rng() % 8;
}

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

uint32_t RequestIndex(uint32_t p)
{
    for (unsigned i = 0; i < kRequests; ++i)
        if (p == drawfx::P(&gl.requests[i])) return i;
    return p ? 0xff : 0xfe;
}

float CallFloat(void *face, unsigned slot)
{
    return reinterpret_cast<float(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, slot))(face, nullptr);
}

// cIAnimatable's slots, as cAnimatable's own test calls them.
void RunAnimatableOp(std::mt19937 &rng, uint8_t *self, void *face, unsigned slot, unsigned *listed, unsigned &listedCount)
{
    World &w = gl;
    uint32_t a[4] = {};
    switch (slot) {
    case 2: {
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
    case 3: {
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
    case 4:
    case 5:
        a[0] = rng() % 4 ? uint32_t(rng()) : cAnimatable::kNoTick;
        vtfaces::CallSlot(face, slot, 1, a);
        return;
    case 6: {
        const float v = DrawFloat(rng);
        std::memcpy(&a[0], &v, 4);
        vtfaces::CallSlot(face, 6, 1, a);
        return;
    }
    case 7: {
        uint32_t pair[2] = {uint32_t(rng()), uint32_t(rng())};
        a[0] = drawfx::P(pair);
        a[1] = rng() % 6 ? drawfx::P(kNames[rng() % std::size(kNames)]) : 0u;
        vtfaces::CallSlot(face, 7, 2, a);
        return;
    }
    case 8: {
        const unsigned pick = rng() % 3;
        a[0] = pick < 2 ? drawfx::P(&w.listener[pick]) : 0u;
        vtfaces::CallSlot(face, 8, 1, a);
        return;
    }
    case 14:
        if (!listedCount) return;
        a[0] = rng() % listedCount;
        drawfx::Note("request at", RequestIndex(vtfaces::CallSlot(face, 14, 1, a)));
        return;
    case 22:
        a[0] = rng() % 5 ? drawfx::P(&w.requests[rng() % kRequests]) : uint32_t(rng() % 2 ? 0u : drawfx::P(&w.node));
        drawfx::Note("index of", vtfaces::CallSlot(face, 22, 1, a));
        return;
    case 26: drawfx::NoteFloat("float", CallFloat(face, 26)); return;
    case 28: {
        const char *const got = reinterpret_cast<const char *>(uintptr_t(vtfaces::CallSlot(face, 28, 0, a)));
        NoteResult("name at", self, drawfx::P(got));
        drawfx::Note("name length", uint32_t(std::strlen(got)));
        drawfx::Note("name hash", uint32_t(std::hash<std::string_view>{}(got)));
        return;
    }
    default: NoteResult("result", self, vtfaces::CallSlot(face, slot, 0, a)); return; // 23, 24, 25, 27
    }
}

void RunOp(std::mt19937 &rng, uint8_t *self, const Op &op, uint32_t &count, unsigned *listed, unsigned &listedCount)
{
    World &w = gl;
    void *const face = self + kFaces[op.face];
    uint32_t a[4] = {};
    void *out = nullptr;
    drawfx::Note("op", {op.face, op.slot});
    DrawAnswers(rng);
    if (op.face >= 1 && op.face <= 6 && op.slot <= 2) {
        switch (op.slot) {
        case 0:
            a[0] = kIids[rng() % std::size(kIids)];
            a[1] = rng() % 6 ? drawfx::P(&out) : 0u;
            {
                const uint32_t got = vtfaces::CallSlot(face, 0, 2, a) & 0xff;
                NoteResult("query", self, drawfx::P(out));
                drawfx::Note("query answers", got);
                if (got && a[1]) ++count;
            }
            return;
        case 1:
            count = vtfaces::CallSlot(face, 1, 0, a);
            drawfx::Note("count", count);
            return;
        default:
            if (count > 1) {
                count = vtfaces::CallSlot(face, 2, 0, a);
                drawfx::Note("count", count);
            }
            return;
        }
    }
    switch (op.face) {
    case 0: // NotAdvancing (a walk record of the object's)
        a[0] = drawfx::P(self + (rng() % 2 ? kWalk : kSaved));
        drawfx::Note("not advancing", vtfaces::CallSlot(face, 61, 1, a) & 0xff);
        return;
    case 1: { // GetTypeInfo (the hidden out)
        cPersistTypeInfo info{};
        a[0] = drawfx::P(&info);
        drawfx::Note("returns out", vtfaces::CallSlot(face, 4, 1, a) == a[0]);
        sgfx::NoteTypeInfo("type info", &info);
        return;
    }
    case 5:
        switch (op.slot) {
        case 6: vtfaces::CallSlot(face, 6, 0, a); return;
        case 14:
            a[0] = uint32_t(rng());
            vtfaces::CallSlot(face, 14, 1, a);
            return;
        default:
            a[0] = drawfx::P(w.elem);
            a[1] = drawfx::P(&w.node);
            a[2] = drawfx::P(w.result);
            drawfx::Note("run primitive", vtfaces::CallSlot(face, 15, 3, a) & 0xff);
            drawfx::Note("result", {uint32_t(w.result[0]), uint32_t(w.result[1])});
            return;
        }
    case 6:
        switch (op.slot) {
        case 25:
            a[0] = kIids[rng() % std::size(kIids)];
            drawfx::Note("is kind of", vtfaces::CallSlot(face, 25, 1, a) & 0xff);
            return;
        case 88:
            a[0] = rng() % 4 ? uint32_t(rng()) : 0u;
            vtfaces::CallSlot(face, 88, 1, a);
            return;
        case 126: drawfx::NoteFloat("float", CallFloat(face, 126)); return;
        case 134: drawfx::Note("byte", vtfaces::CallSlot(face, 134, 0, a) & 0xff); return;
        default: NoteResult("getter", self, vtfaces::CallSlot(face, op.slot, 0, a)); return;
        }
    case 7: RunAnimatableOp(rng, self, face, op.slot, listed, listedCount); return;
    default: // cILocomotable's getters
        if (op.slot == 13)
            drawfx::Note("segmentEndTick", vtfaces::CallSlot(face, 13, 0, a));
        else
            drawfx::NoteFloat("getter", CallFloat(face, op.slot));
        return;
    }
}

void RunSlots(Mode mode, std::mt19937 &rng, bool sweep)
{
    World &w = gl;
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    AddRanges();
    uint8_t *const self = MakeObject(mode);
    drawfx::AddRange(self, kSize, kObjectTag);
    uint32_t none[2] = {};
    uint32_t count = vtfaces::CallSlot(self + cLocomotable::kAggregateFace, 1, 0, none); // the creator leaves it at 0
    NoteObject("created", self);
    PlantObject(rng, self);
    NoteObject("planted", self);

    unsigned listed[kRequests], listedCount = 0;
    const unsigned ops = sweep ? kOpCount + rng() % 16 : 4 + rng() % 40;
    for (unsigned i = 0; i < ops; ++i) {
        const Op &op = kOps[sweep && i < kOpCount ? i : rng() % kOpCount];
        RunOp(rng, self, op, count, listed, listedCount);
        NoteObject("after", self);
    }
    NoteRefs();
    (void)w;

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
        void *const counted = self + (end == 1 ? cLocomotable::kAggregateFace : cLocomotable::kObjectFace);
        for (uint32_t left = count; left > 1; --left) vtfaces::CallSlot(counted, 2, 0, none);
        gDeletes->Begin();
        drawfx::Note("last release", vtfaces::CallSlot(counted, 2, 0, none));
        gDeletes->End();
    }
    NoteDeletes(known, knownCount);
    gDeletes->Release();
    NoteRefs();
}

// ---- SG_LocomotableClass_Forwarders ----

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
    static inline char tag;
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
                if (gFwdOutSize) {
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
    uint32_t mask[kMaxWords];
    uint32_t floats;
    uint32_t retMask;
    bool retFloat, retBool, retVoid;
    uint32_t outSize;
    uint32_t (*call)(const void *, void *, const uint32_t *);
    unsigned reached;
    bool member; // `ours` is the body our own table reaches (OurBodies)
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
template <auto F, class M> Fwd MakeFwd(const char *name, uint32_t rva, M member)
{
    Fwd f = MakeFwdBase<F>(name, rva);
    FillShape(f, decltype(AdapterTypes(F)){}, decltype(MemberTypes(member)){});
    return f;
}
template <auto F> Fwd MakeFwdOut(const char *name, uint32_t rva, uint32_t size)
{
    Fwd f = MakeFwdBase<F>(name, rva);
    FillShape(f, decltype(AdapterTypes(F)){}, decltype(AdapterTypes(F)){});
    f.outSize = size;
    return f;
}
// A cLocomotable virtual our table reaches directly (no body function between): F (its hook adapter) gives the recorder
// its type; `ours` is filled in by OurBodies from our own table, as the code its entry reaches.
template <auto F, class M> Fwd MakeFwdMember(const char *name, uint32_t rva, M member)
{
    Fwd f = MakeFwd<F>(name, rva, member);
    f.ours = nullptr;
    f.member = true;
    return f;
}

#define AC_FWD(fn, member, rva) MakeFwd<&fn>(#fn, rva, &cAnimatable::member)
#define LC_FWD(fn, member, rva) MakeFwd<&fn>(#fn, rva, &cLocomotable::member)
#define LC_FWDT(fn, member, type, rva) MakeFwd<&fn>(#fn, rva, static_cast<type>(&cLocomotable::member))

// cAnimatable's bodies cLocomotable overrides: no slot of cLocomotable's tables reaches them.
constexpr uint32_t kOverridden[] = {0x271dc0, 0x274520, 0x2740d0, 0x2751a0, 0x273000, 0x272210,
                                    0x272680, 0x273150, 0x274bc0, 0x270ca0, 0x26dbc0};

std::vector<Fwd> MakeFwds()
{
    using nTSSG::cAnimatableLookAtBodies;
    using nTSSG::cAnimatablePlaybackBodies;
    using nTSSG::cAnimatableReachBodies;
    using nTSSG::cAnimatableStartAnimationBodies;
    using A = cAnimatableAdapters;
    using LA = nTSSG::cLocomotableClassAdapters;
    using F = nTSSG::cLocomotableFollowAdapters;
    using S = nTSSG::cLocomotableSegmentsBodies;
    using M = nTSSG::cLocomotableMotionBodies;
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
        // cLocomotable's: the primary table's own slots (44-69).
        LC_FWDT(F::FollowOneStep, FollowOneStep, int32_t (cLocomotable::*)(LocoWalkState *, uint32_t, uint32_t), 0x2839f0),
        LC_FWDT(F::Advance, Advance, uint8_t (cLocomotable::*)(LocoWalkState *, int32_t, const char *, uint32_t), 0x282730),
        LC_FWDT(F::IsWalking, IsWalking, uint8_t (cLocomotable::*)(LocoWalkState *), 0x285c20),
        LC_FWDT(F::IsFollowing, IsFollowing, uint8_t (cLocomotable::*)(LocoWalkState *), 0x285c90),
        LC_FWD(S::CanPlace, CanPlace, 0x2869a0),
        LC_FWD(F::EndStep, EndStep, 0x285d60),
        LC_FWD(F::EndPose, EndPose, 0x284590),
        LC_FWD(F::TurnNotches, TurnNotches, 0x2813a0),
        LC_FWD(F::MakeWalkRequest, MakeWalkRequest, 0x281aa0),
        LC_FWD(F::StopWalk, StopWalk, 0x285a60),
        LC_FWD(F::SaveWalk, SaveWalk, 0x2814e0),
        LC_FWD(S::FinishWalk, FinishWalk, 0x286e10),
        LC_FWD(nTSSG::cLocomotableWalkStyleBodies::LoadWalkStyles, LoadWalkStyles, 0x27ec20),
        LC_FWD(nTSSG::cLocomotableWalkStyleChangeBodies::ChangeWalkStyle, ChangeWalkStyle, 0x288120),
        LC_FWD(S::TakeSegmentFrom08, TakeSegmentFrom08, 0x280c30),
        LC_FWD(S::TakeSegmentFrom14, TakeSegmentFrom14, 0x27f600),
        LC_FWD(S::TakeSegmentFrom18, TakeSegmentFrom18, 0x27f4d0),
        LC_FWD(M::PositionAt, ObjectPositionAt, 0x285740),
        LC_FWDT(M::DirectionAt, DirectionAt, float *(cLocomotable::*)(float *, LocoWalkState *, int32_t), 0x285080),
        LC_FWD(M::DistanceAt, DistanceAt, 0x282430),
        LC_FWD(M::PointsMeet, PointsMeet, 0x283830),
        LC_FWD(M::FirstCollision, FirstCollision, 0x282c20),
        LC_FWD(M::DistanceToObject, DistanceToObject, 0x282a30),
        LC_FWD(F::FollowAnimationTick, FollowAnimationTick, 0x2811a0),
        LC_FWD(F::MakeStepEvents, MakeStepEvents, 0x281870),
        // cIObject 77; the cILocomotable face's.
        LC_FWD(S::ResetOptions, ResetOptions, 0x285940),
        LC_FWD(nTSSG::cLocomotableBeginFollowBodies::BeginFollow, BeginFollow, 0x27f720),
        LC_FWDT(S::FaceFollowOneStep, FollowOneStep, int32_t (cLocomotable::*)(uint32_t, uint32_t), 0x284550),
        LC_FWDT(S::FaceAdvance, Advance, uint8_t (cLocomotable::*)(int32_t, const char *, uint32_t), 0x2829f0),
        LC_FWD(S::CheckCollisions, CheckCollisions, 0x280db0),
        LC_FWDT(S::FaceIsWalking, IsWalking, uint8_t (cLocomotable::*)(), 0x285c30),
        LC_FWDT(S::FaceIsFollowing, IsFollowing, uint8_t (cLocomotable::*)(), 0x285ce0),
        LC_FWD(S::FacePositionAt, PositionAt, 0x285430),
        LC_FWD(S::FaceSavedPositionAt, SavedPositionAt, 0x2855c0),
        LC_FWDT(S::FaceDirectionAt, DirectionAt, float *(cLocomotable::*)(float *, int32_t), 0x2853b0),
        LC_FWD(S::FaceSavedDirectionAt, SavedDirectionAt, 0x2853f0),
        LC_FWD(S::PathPointAt, PathPointAt, 0x284f80),
        LC_FWD(S::WalkPhase, WalkPhase, 0x284ef0),
        // cLocomotable's own (lane 261128a), reached through our table directly.
        MakeFwdMember<&LA::ReadFromStream>("LA::ReadFromStream", 0x286530, &cLocomotable::ReadFromStream),
        MakeFwdMember<&LA::WriteToStream>("LA::WriteToStream", 0x287820, &cLocomotable::WriteToStream),
        MakeFwdMember<&LA::ObjectRemoved>("LA::ObjectRemoved", 0x287050, &cLocomotable::ObjectRemoved),
        MakeFwdMember<&LA::UpdateLayerTags>("LA::UpdateLayerTags", 0x287cc0, &cLocomotable::UpdateLayerTags),
    };
}

int ResolveEntry(const std::vector<Fwd> &fwds, const void *entry)
{
    const auto *p = static_cast<const uint8_t *>(entry);
    for (int step = 0; step < 8; ++step) {
        const uint32_t rva = uint32_t(p - GameAddress<uint8_t>(0));
        for (size_t i = 0; i < fwds.size(); ++i)
            if (fwds[i].rva == rva) return int(i);
        if (p[0] == 0x2b && p[1] == 0x49 && p[2] == 0xfc)
            p += 3;
        else if (p[0] == 0x83 && (p[1] == 0xe9 || p[1] == 0xc1))
            p += 3;
        else if (p[0] == 0x81 && (p[1] == 0xe9 || p[1] == 0xc1))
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

// The code one of our table entries reaches past its thunks (the `this` adjustments and jumps ResolveEntry skips).
void *OurBody(void *entry)
{
    auto *p = static_cast<uint8_t *>(entry);
    for (int step = 0; step < 8; ++step) {
        if (p[0] == 0x2b && p[1] == 0x49 && p[2] == 0xfc)
            p += 3;
        else if (p[0] == 0x83 && (p[1] == 0xe9 || p[1] == 0xc1))
            p += 3;
        else if (p[0] == 0x81 && (p[1] == 0xe9 || p[1] == 0xc1))
            p += 6;
        else if (p[0] == 0xe9) {
            int32_t rel;
            std::memcpy(&rel, p + 1, 4);
            p += 5 + rel;
        } else
            break;
    }
    return p;
}

// The member entries' `ours`: the body our table's entry at the slot the image's table reaches its RVA from. Every
// such slot must reach the same body of ours.
void OurBodies(difftest::Context &ctx, std::vector<Fwd> &fwds, const uint32_t *ours)
{
    for (unsigned face = 0; face < 9; ++face)
        for (unsigned slot = 0; slot < kTableSlots[face]; ++slot) {
            const int k = ResolveEntry(fwds, GameAddress<void *const>(kImageTables[face])[slot]);
            if (k < 0 || !fwds[k].member) continue;
            void *const body = OurBody(reinterpret_cast<void *const *>(uintptr_t(ours[face]))[slot]);
            if (!fwds[k].ours)
                fwds[k].ours = body;
            else if (fwds[k].ours != body)
                ctx.Fail("%s: our tables reach two bodies (face %u slot %u)", fwds[k].name, face, slot);
        }
    for (const Fwd &f : fwds)
        if (f.member && !f.ours) ctx.Fail("%s: no slot of ours found", f.name);
}

// The body a recorded call reached, as the first listed one with the same code of ours (two of ours the linker folded
// are one stand-in; the game's bodies have no code of ours), or -1.
int FwdOf(const std::vector<Fwd> &fwds, const void *who)
{
    for (size_t i = 0; i < fwds.size(); ++i)
        if (fwds[i].tag == who) {
            if (fwds[i].ours)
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

FwdSide RunFwdSide(difftest::Context &ctx, uint8_t *self, const uint32_t *tables, unsigned face, unsigned slot,
                   const Fwd &f, const uint32_t *words, const char *side)
{
    for (unsigned t = 0; t < 9; ++t) std::memcpy(self + kFaces[t], &tables[t], 4);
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

// ---- SG_LocomotableClass_Adapters ----

using nTSSG::cLocomotableClassAdapters;
constexpr unsigned kAdapters = 16;

void DestroyObject(uint8_t *self)
{
    uint32_t flag[1] = {1};
    vtfaces::CallSlot(self, 0, 1, flag);
}

void RunAdapters(bool original, std::mt19937 &rng)
{
    World &w = gl;
    heappoison::Scope poison(*gCtx, rng() % 2 ? 0xcd : 0x5a);
    AddRanges();
    DrawAnswers(rng);
    const unsigned which = rng() % kAdapters;
    drawfx::Note("adapter", which);
    using Adapters = cLocomotableClassAdapters;
    if (which == 0) { // Create
        using Create = nTSSG::cIObject *(__cdecl *)();
        const Create fn = original ? gCtx->Original<Create>(0x284990) : &Adapters::Create;
        auto *const self = reinterpret_cast<uint8_t *>(fn()) - cLocomotable::kObjectFace;
        drawfx::AddRange(self, kSize, kObjectTag);
        // Narrowing (lane 261208b): inherited cAnimatable::cAnimatable (0x26b9d0) leaves mPlacedTransform (+0x17c, 7 floats)
        // unset while ours value-initialises it to 0.
        if (original) std::memset(self + 0x17c, 0, 0x1c);
        NoteObject("created", self);
        NoteRefs();
        DestroyObject(self);
        return;
    }
    uint8_t *const self = MakeObject(kOurs);
    drawfx::AddRange(self, kSize, kObjectTag);
    PlantObject(rng, self);
    auto *const l = reinterpret_cast<cLocomotable *>(self);
    l->mLastEndTick = int32_t(rng());
    l->mLastSyncTick = rng() % 3 ? int32_t(rng()) : int32_t(cAnimatable::kNoTick);
    uint32_t got = 0;
    switch (which) {
    case 1: { // the deleting destructor, flags 0 or 1
        using Fn = void *(__fastcall *)(void *, void *, uint32_t);
        const Fn fn = original ? gCtx->Original<Fn>(0x27dbc0) : &Adapters::DeletingDestructor;
        const uint32_t flags = rng() % 2;
        const void *known[4];
        const unsigned count = Known(self, known);
        gDeletes->Release();
        gDeletes->Begin();
        drawfx::Note("returns self", fn(self, nullptr, flags) == self);
        gDeletes->End();
        NoteDeletes(known, count);
        gDeletes->Release();
        NoteRefs();
        if (!flags) ::operator delete(self);
        return;
    }
    case 2: {
        using Fn = bool(__fastcall *)(void *, void *, uint32_t, void **);
        const Fn fn = original ? gCtx->Original<Fn>(0x2876e0) : &Adapters::QueryInterface;
        void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        got = RawWord(fn(self + 0xc, nullptr, iid, rng() % 6 ? &out : nullptr)) & 0xff;
        NoteResult("query", self, drawfx::P(out));
        break;
    }
    case 3: {
        using Fn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
        const Fn fn = original ? gCtx->Original<Fn>(0x288000) : &Adapters::GetTypeInfo;
        cPersistTypeInfo info{};
        got = fn(self + 0xc, nullptr, &info) == &info;
        sgfx::NoteTypeInfo("type info", &info);
        break;
    }
    case 4: {
        using Fn = void(__fastcall *)(void *, void *);
        (original ? gCtx->Original<Fn>(0x2873b0) : &Adapters::Detach)(self + cLocomotable::kAggregateFace, nullptr);
        break;
    }
    case 5: {
        using Fn = void(__fastcall *)(void *, void *, uint32_t);
        (original ? gCtx->Original<Fn>(0x287300) : &Adapters::UpdateRequests)(self + cLocomotable::kAggregateFace,
                                                                             nullptr, uint32_t(rng()));
        break;
    }
    case 6: {
        using Fn = uint8_t(__fastcall *)(void *, void *, void *, void *, int32_t *);
        const Fn fn = original ? gCtx->Original<Fn>(0x287460) : &Adapters::RunPrimitive;
        got = fn(self + cLocomotable::kAggregateFace, nullptr, w.elem, &w.node, w.result);
        drawfx::Note("result", {uint32_t(w.result[0]), uint32_t(w.result[1])});
        break;
    }
    case 7: {
        using Fn = bool(__fastcall *)(void *, void *, uint32_t);
        const Fn fn = original ? gCtx->Original<Fn>(0x287f60) : &Adapters::IsKindOf;
        got = RawWord(fn(self + cLocomotable::kObjectFace, nullptr, kIids[rng() % std::size(kIids)])) & 0xff;
        break;
    }
    case 8: {
        using Fn = void(__fastcall *)(void *, void *, uint32_t);
        (original ? gCtx->Original<Fn>(0x27f3f0) : &Adapters::ShiftTimes)(self + cLocomotable::kObjectFace, nullptr,
                                                                         rng() % 4 ? uint32_t(rng()) : 0u);
        break;
    }
    case 9: {
        using Fn = uint8_t(__fastcall *)(void *, void *, LocoWalkState *);
        const Fn fn = original ? gCtx->Original<Fn>(0x285c50) : &Adapters::NotAdvancing;
        got = fn(self, nullptr, reinterpret_cast<LocoWalkState *>(self + (rng() % 2 ? kWalk : kSaved)));
        break;
    }
    default: { // the getters on the cILocomotable face
        using Fn = float(__fastcall *)(void *, void *);
        static constexpr uint32_t kRvas[6] = {0x284f50, 0x284ec0, 0x284ea0, 0x284ee0, 0x285070, 0x284f40};
        static constexpr Fn kOurs[6] = {&Adapters::WalkLength, &Adapters::StartKey, &Adapters::Speed,
                                         &Adapters::EndPhase,   &Adapters::Speed4C,  &Adapters::EndFacing};
        const unsigned k = which - 10;
        const Fn fn = original ? gCtx->Original<Fn>(kRvas[k]) : kOurs[k];
        drawfx::NoteFloat("getter", fn(self + cLocomotable::kLocomotableFace, nullptr));
        break;
    }
    }
    drawfx::Note("result", got & 0xff);
    NoteObject("after", self);
    NoteRefs();
    DestroyObject(self);
}

} // namespace

// Verifies: the constructor 0x27d550, the destructor 0x27d9a0 and the walk record's destructor 0x27dab0.
DIFF_TEST(SG_LocomotableClass_Lifetime, 0x27d550)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    Stands stands;
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cLocomotable lifetime", 400, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunLifetime(original, rng);
                         ++ctx.cases;
                     });
}

// Our nine tables: none of their slots is the image's, each face holds that face's table, our vbtables have the image's
// entries, our primary virtuals sit in the image's slots of their bodies; each slot in kOps does on our object what
// the image's slot of the same face does (every one first on some seeds, then drawn ones; the deleting destructor or
// the last Release at the end).
DIFF_TEST(SG_LocomotableClass_Slots, 0x285c50)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    Stands stands;
    {
        drawfx::ResetAll();
        ResetFakes();
        uint8_t *const self = MakeObject(kOurs);
        for (unsigned t = 0; t < 9; ++t) {
            const uint32_t word = Word(self, kFaces[t]);
            ++ctx.cases;
            if (VtWord(word) != drawfx::P(GameAddress<void>(kImageTables[t])))
                ctx.Fail("face +%#x holds 0x%08x, not the table of that face", kFaces[t], word);
            const auto *const table = *reinterpret_cast<void *const *const *>(self + kFaces[t]);
            for (unsigned i = 0; i < kTableSlots[t]; ++i, ++ctx.cases)
                if (InImage(table[i])) ctx.Fail("table +%#x slot %u is the image's", kFaces[t], i);
        }
        for (unsigned v = 0; v < 4; ++v) {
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
#define AC_OWN(fn, rva) OwnVirtual{#fn, OwnSlot(&cAnimatable::fn), rva}
        using W = LocoWalkState;
        using L = cLocomotable;
        const OwnVirtual own[] = {
            LC_OWN(ReadFromStream, 0x286530),
            LC_OWN(WriteToStream, 0x287820),
            AC_OWN(ReadRequest, 0x275640),
            AC_OWN(WriteRequest, 0x275df0),
            AC_OWN(ReadLookAtRequest, 0x275890),
            AC_OWN(WriteLookAtRequest, 0x275f80),
            AC_OWN(ReadListedRequest, 0x2753d0),
            AC_OWN(WriteListedRequest, 0x275a80),
            AC_OWN(RebindRequests, 0x270fb0),
            AC_OWN(CancelAttachedRequest, 0x2741c0),
            AC_OWN(EventFraction, 0x273d30),
            AC_OWN(BlendMode, 0x26db80),
            AC_OWN(ParseAnimSpec, 0x26e2a0),
            AC_OWN(MakeBlend, 0x26e100),
            AC_OWN(AnimNameParts, 0x26d150),
            AC_OWN(InteractionPrefixes, 0x26d320),
            AC_OWN(RefreshQueueNodes, 0x274200),
            AC_OWN(SendEvent, 0x276060),
            AC_OWN(StartNamedAnimation, 0x276090),
            AC_OWN(PlayAnimation, 0x277cf0),
            AC_OWN(StartKeyedAnimation, 0x276ed0),
            AC_OWN(StopAnimations, 0x278b30),
            AC_OWN(StartLookAt, 0x279630),
            AC_OWN(Reach, 0x27aae0),
            AC_OWN(BandCode, 0x26e080),
            AC_OWN(EndRequest, 0x26be70),
            AC_OWN(ClearRequests, 0x271c00),
            AC_OWN(WorldPosition, 0x270b60),
            AC_OWN(WorldHeading, 0x2709e0),
            AC_OWN(AnimTableFor, 0x26e5d0),
            AC_OWN(LookUpSimAnimation, 0x26fea0),
            AC_OWN(LookUpTableAnimation, 0x2702f0),
            AC_OWN(LookUpPersonAnimation, 0x26ec50),
            LC_OWNT(FollowOneStep, int32_t (L::*)(W *, uint32_t, uint32_t), 0x2839f0),
            LC_OWNT(Advance, uint8_t (L::*)(W *, int32_t, const char *, uint32_t), 0x282730),
            LC_OWNT(IsWalking, uint8_t (L::*)(W *), 0x285c20),
            LC_OWNT(IsFollowing, uint8_t (L::*)(W *), 0x285c90),
            LC_OWN(CanPlace, 0x2869a0),
            LC_OWN(EndStep, 0x285d60),
            LC_OWN(EndPose, 0x284590),
            LC_OWN(TurnNotches, 0x2813a0),
            LC_OWN(MakeWalkRequest, 0x281aa0),
            LC_OWN(StopWalk, 0x285a60),
            LC_OWN(SaveWalk, 0x2814e0),
            LC_OWN(FinishWalk, 0x286e10),
            LC_OWN(LoadWalkStyles, 0x27ec20),
            LC_OWN(ChangeWalkStyle, 0x288120),
            LC_OWN(TakeSegmentFrom08, 0x280c30),
            LC_OWN(TakeSegmentFrom14, 0x27f600),
            LC_OWN(TakeSegmentFrom18, 0x27f4d0),
            LC_OWN(NotAdvancing, 0x285c50),
            LC_OWN(ObjectPositionAt, 0x285740),
            LC_OWNT(DirectionAt, float *(L::*)(float *, W *, int32_t), 0x285080),
            LC_OWN(DistanceAt, 0x282430),
            LC_OWN(PointsMeet, 0x283830),
            LC_OWN(FirstCollision, 0x282c20),
            LC_OWN(DistanceToObject, 0x282a30),
            LC_OWN(FollowAnimationTick, 0x2811a0),
            LC_OWN(MakeStepEvents, 0x281870),
        };
#undef AC_OWN
        const auto *const imagePrimary = GameAddress<void *const>(kImageTables[0]);
        for (const OwnVirtual &o : own) {
            ++ctx.cases;
            if (o.slot < 0 || o.slot >= int(kTableSlots[0]))
                ctx.Fail("%s: no primary slot read from its member pointer (%d)", o.name, o.slot);
            else if (imagePrimary[o.slot] != GameAddress<void>(o.rva))
                ctx.Fail("%s is our primary slot %d; the image's slot %d is not %#x", o.name, o.slot, o.slot, o.rva);
        }
        DestroyObject(self);
    }
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cLocomotable slots", 300, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         const bool sweep = rng() % 4 == 0;
                         RunSlots(original ? kOursImageTables : kOurs, rng, sweep);
                         ++ctx.cases;
                     });
}

// Every slot of the image's nine tables whose entry (through its thunks) is one of the bodies MakeFwds lists, called on
// one object through the image's table and then through ours, with a recorder standing in for that body on both sides:
// the same body reached once, with the same `this` and argument words, the same result, the object unchanged. Six
// drawn argument sets a slot. Every listed body must be some slot's, but cAnimatable's eleven cLocomotable overrides.
DIFF_TEST(SG_LocomotableClass_Forwarders, 0x2873b0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    drawfx::ResetAll();
    ResetFakes();
    std::vector<Fwd> fwds = MakeFwds();
    uint8_t *const self = MakeObject(kOurs);
    uint32_t ours[9], image[9];
    for (unsigned t = 0; t < 9; ++t) {
        ours[t] = Word(self, kFaces[t]);
        image[t] = drawfx::P(GameAddress<void>(kImageTables[t]));
    }
    OurBodies(ctx, fwds, ours);
    std::mt19937 rng(0x261127);
    {
        std::vector<std::unique_ptr<shape::CodePatch>> patches;
        for (const Fwd &f : fwds) {
            patches.push_back(std::make_unique<shape::CodePatch>(GameAddress<void>(f.rva), f.stand));
            if (f.ours) patches.push_back(std::make_unique<shape::CodePatch>(f.ours, f.stand));
        }
        for (unsigned face = 0; face < 9; ++face)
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
    for (unsigned t = 0; t < 9; ++t) std::memcpy(self + kFaces[t], &ours[t], 4);
    for (const Fwd &f : fwds) {
        ++ctx.cases;
        bool overridden = false;
        for (const uint32_t rva : kOverridden) overridden = overridden || rva == f.rva;
        if (!f.reached && !overridden) ctx.Fail("%s (%#x): no slot of the image's tables reaches it", f.name, f.rva);
        if (f.reached && overridden) ctx.Fail("%s (%#x): reached, but cLocomotable overrides it", f.name, f.rva);
    }
    DestroyObject(self);
}

// cLocomotableClassAdapters' bodies (the hook table's entries but the constructor and destructors): each adapter
// against the original at its RVA, on a planted object: the object's words after, the result, the fakes' log.
DIFF_TEST(SG_LocomotableClass_Adapters, 0x2876e0)
{
    gCtx = &ctx;
    shape::CodePatch gameNew{GameAddress<void>(0x824632), shape::CodeOf(&GameNew)};
    Stands stands;
    shape::DeleteRecorder deletes;
    gDeletes = &deletes;
    sgfx::CheckSides(ctx, "cLocomotable class adapters", 400, [&](uint32_t, drawfx::Cells &cells) {
                         ResetFakes();
                         sgfx::gPool.Reset(cells);
                     },
                     [&](bool original, std::mt19937 &rng) {
                         RunAdapters(original, rng);
                         ++ctx.cases;
                     });
}
