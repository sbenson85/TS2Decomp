#pragma once
#include "sg/cActiveAnim.h"
#include "sg/cIUntypedFace.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cActiveAnimLoco (lane 261121g, row AN-6e; real C++ inheritance since lane 261122k): the active
// animation that drives locomotion through a list of locomotion cycles (cLocoCycle's cILocoCycle faces,
// src/sg/cLocoCycle.h; docs/subsystems/animation.md, section 3). The RTTI's bases: cActiveAnim, then virtual
// cIActiveAnimLoco. RVAs are 1.18.0.187.
//
// Layout (0x114 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe64da8, 20 slots): cActiveAnim's slots 0-8 (slot 0 the deleting destructor
//         0x9f9b10), then the class's 9-19 (ClearCycles ... MarkCycles)
//   +0x04 vbptr (the image's vbtable 0xe64e64): word 1 0xf4 (the cIGZUnknown at +0xf8), word 2 0xfc (the cIActiveAnim
//         face at +0x100), word 3 0x108 (the cIActiveAnimLoco part at +0x10c)
//   +0x08..+0x33 the cActiveAnim members
//   +0x34 the cycles, +0x40 the time, +0x44 the pose table, +0x48 / +0x4c two marks, +0x50 the slot values, +0xa0 the
//         slot objects, +0xf0 the blend (the members below)
//   +0xf4 vtordisp of the unknown, +0xf8 the unknown (the image's vtable 0xe64dfc)
//   +0xfc vtordisp of the face, +0x100 the face (0xe64e0c), +0x104 the face's own vbptr (0xe64e74)
//   +0x108 vtordisp of the part, +0x10c the cIActiveAnimLoco part (0xe64e5c), +0x110 the part's vbptr (0xe64e7c)
//
// The overrides of the virtual bases' slots run with `this` the base's static place (object + 0xf8, + 0x100, + 0x10c)
// behind the compiler's vtordisp thunks, as the image's bodies do; the hooks reach them through cActiveAnimLocoAdapters.
namespace nGZSceneDBAnim {

// The interface the factory hands out (iid 0x3c15313a): its own vtable (+0x10c in the class) of two slots, its own
// vbptr to cIActiveAnim and cIGZUnknown.
class cIActiveAnimLoco : public virtual cIActiveAnim {
public:
    // Slot 0 (0x9fdaa0 in the class, ret 8; 4,260 bytes): the plan that brings the request's walk to an end (see the
    // class's override). Two byte arguments in stack words; no answer (eax is whatever the last release left).
    virtual void PlanFromRequest(bool toEndPose, bool addStill) = 0;
    // Slot 1: the class's slots 9 (ClearCycles) and 10 (ClearSlots).
    virtual void Clear() = 0;
};

// C4250: cActiveAnim's overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cActiveAnimLoco : public cActiveAnim, public virtual cIActiveAnimLoco {
public:
    static constexpr uint32_t kSize = 0x114;
    static constexpr uint32_t kIid = 0x3c15313a; // cIActiveAnimLoco
    // The virtual bases' static places (the adapters' distances).
    static constexpr int32_t kFace = 0x100, kUnknown = 0xf8, kPart = 0x10c;
    static constexpr unsigned kSlots = 20;
    static constexpr int32_t kNoTime = int32_t(0x80000100);

    // 0x9faad0 (__cdecl, no arguments): the factory. A new object (operator new, 0x114; freed again, sized, if the
    // constructor throws), built most-derived, handed out as its cIActiveAnimLoco part's cIGZUnknown (through the
    // part's own vbptr).
    static void *__cdecl Create();

    // 0x9f98b0 (__thiscall, ret 4: the most-derived flag): the vbptrs and the virtual bases' interface vtables when
    // most-derived, the base's constructor, the class's vtables and vtordisps, then the members (nothing after the base
    // can throw). The slot values (+0x50) are left as they are.
    cActiveAnimLoco();
    // 0x9f9a30: the class's vtables and vtordisps back, ClearChannels(0) (0x9fda40, called directly), the slot objects
    // released (last to first), +0x44 released, the cycles' vector destroyed, then the base destructor. The releases are
    // noexcept, as the original's frames are. A throw from ClearChannels leaves the image's frame at once; MSVC's
    // destructor would destroy the base on that unwind (docs/standalone-shape.md, "Converting a hand-built class": the
    // game never throws there, and the destructor tests do not draw it).
    ~cActiveAnimLoco() noexcept(false) override; // primary slot 0 (the deleting destructor 0x9f9b10)

    // ---- primary slots 9-19 ----
    // 0x9fd970, slot 9: each cycle, last to first (the vector's start read again each time, the count once), not kept
    // (its slot 34 answers 0) is told to clear (its slot 2); then the vector emptied (each released).
    virtual void ClearCycles();
    // 0x9fd9c0, slot 10: for each of the 20 slots, the value zeroed and the object, if any, nulled before it is
    // released (through its virtual base).
    virtual void ClearSlots();
    // 0x9fa9b0, slot 11 (ret 0x28): the two entries of the +0x44 table around (key, from, to) (its slot 9, the second
    // asked from the first's index): each entry's cycle (table slot 5) into *first and *second (both nulled first), the
    // first's value (table slot 6) into *firstValue, each cycle's rate (its slot 39) times `scale` into *firstRate and
    // *secondRate (the first's into both before the second is asked). Returns the word the table's slot 9 leaves in the
    // out word it is handed (see the .cpp on its start).
    virtual float FindCyclePair(float scale, uint32_t key, float from, float to, void **first, void **second,
                                float *firstValue, float *firstRate, float *secondRate, uint8_t *found);
    // 0x9f9dd0, slot 12 (ret 0x18; `this` not read): where `at` lies between two cycles' rates (their slot 39) as a
    // weight, the cycles' lengths (slot 41) blended by it (on the x87) and that blend's place in [low, high] into *out.
    // False (nothing stored) when a cycle is null, the range or the rates are not increasing, the weight is out of
    // [0, 1] or the blend out of [low, high].
    virtual bool BlendPlace(void *from, void *to, float at, float low, float high, float *out);
    // 0x9f9ef0, slot 13 (ret 0x18; `this` not read): two places `atLow`, `atHigh` between two cycles' lengths (their
    // slot 41) as clamped weights, each the cycles' rates (slot 39) blended by it, into *low and *high. False when `from`
    // is null (both zeroed), its length is not positive or `to` is null (both its length), or the lengths are not
    // increasing (*low its length, *high left).
    virtual bool BlendRates(void *from, void *to, float atLow, float atHigh, float *low, float *high);
    // 0x9fa050, slot 14 (ret 0x10; `this` not read): `at`'s clamped weight between two cycles' lengths (slot 41) into
    // *out; false with 1.0 there when a cycle is null, the first length not positive or the lengths not increasing.
    virtual bool LengthWeight(void *from, void *to, float at, float *out);
    // 0x9fa6d0, slot 15 (ret 0x10; 727 bytes). A turn in place for the request: its end heading less its start heading
    // (cIChoreoRequestLoco slots 20 and 19) wrapped into [-pi, 0.95 pi], the pair of kind 8 for that turn (slot 11);
    // with none, false. Else one cycle from `start` (slot 17, the found flag as its slot 21) and the slot cycles after
    // it (18); the request's end phase (the cycle's phase), duration (1.6 times the pair's value, as ms) and state 1,
    // and its face's blend: the cycle played once from `phase` (MakeAnimationBlend). Update hands it the owner's scale,
    // the path's start and the start phase.
    virtual bool TurnToward(void *request, float scale, float start, float phase);
    // 0x9fa0e0, slot 16 (ret 0x14; 1,505 bytes). A short straight walk over `distance` from `start` in the direction
    // `offset` (x, y; the heading atan2(-x, y)): up to two pairs of kind 9 (the second a quarter turn off the first's
    // turn when that is off the heading by more than 0.01), skipping a pair whose second rate is below the distance; a
    // pair whose first rate is above it blends from the still cycle (mark 1, else mark 0) instead, and the state goes
    // from 3 to 2. False with no pair taken. Each pair weighed (two: by the first's turn off the heading in quarter
    // turns) is a cycle (slot 17) with its slot cycles (18); the duration is 1.4 times the cycles' times by their
    // weights, times the first pair's value (as ms), and the face's blend MakeBlendForSource's. Update hands it the
    // owner's scale, the path's start, the distance and the path's displacement turned into the request's frame.
    virtual bool BlendFromSource(void *request, float scale, float start, float distance, const float *offset);
    // The settings slot 17 hands a new cycle, as the caller pushes them (21 words; floats as their bits).
    struct CycleSettings {
        uint32_t words[21];
    };
    // 0x9fd460, slot 17 (ret 0x54): a new cycle from the framework (class 0xaac27e64, cILocoCycle 0xaac27e5d; not
    // checked for null), handed the settings (its slots 3, 4, then 7 the blend (+0xf0), 8-21, 27, 23-26, each with the
    // next word in turn), added to the cycles' vector (counted) and returned (the local count released, so the vector's
    // is the one left).
    virtual void *AddCycle(CycleSettings settings);
    // 0x9fd6b0, slot 18 (ret 0xc): for each of the 20 slots, first to last, whose value is above zero (comiss: a NaN,
    // and a denormal under DAZ, are not) and whose object is set: a new cycle as slot 17 makes, handed the slot's
    // object, the blend, `rate`, `length` and fixed settings (the slot's value read again for its slot 15), added to the
    // vector, then linked after the last one (`last`'s slot 31: `link` for the first) and made the last. Returns the
    // last (`link` when no slot is taken).
    virtual void *AddSlotCycles(void *link, float rate, float length);
    // 0x9fd2e0, slot 19 (ret 4): three passes over the cycles not kept (last to first, the start read again each time):
    // the first marks each (its slot 22, 1) while the leading kinds allow it and takes the largest length (slot 48) of
    // those marked, and (with `pick`'s byte) the first one whose kind is 100-199; the second unmarks (slot 22, 0) each
    // that answers its slot 58 whose length is below that largest; the third hands the picked one to each cycle that
    // is kept (its slot 30).
    virtual void MarkCycles(uint32_t pick);

    // cIGZUnknown (this = object + 0xf8). 0x9fd900 (after its thunk 0x9fd8ef, ret 8): the cIActiveAnimLoco part (iid
    // 0x3c15313a), AddRef'd on the object's unknown; other iids go to cActiveAnim's. False only for a null ppv.
    bool QueryInterface(uint32_t riid, void **ppv) override;

    // cIActiveAnim (this = object + 0x100).
    // Slot 0, 0x9f9b80 (after its thunk 0x9f9b6b; ret 4): nothing when `now` is the time (+0x40) already; else the
    // time stored, the set (iid 0xdc1d0085, asked of the owner's unknown, counted) told the time (its face's slot 2),
    // each cycle updated (its slot 0: now, the target (the owner list's slot 10), the set; the count read once) and,
    // when any answered true (its low byte), the target told (its slot 1) and the count read again; then each cycle
    // with a negative weight (slot 50; comiss) or under the set's flag (its face's slot 60, low byte), unless kept
    // (slot 34), cleared (slot 2), the others checked for being found (slots 36, 37); with none found, the set's face's
    // slots 13 (2) and 60. The image leaves no value in eax (whatever its last call left); ours answers 0.
    uint32_t Advance(int32_t now) override;
    // Slot 1, 0x9feb50 (after its thunk 0x9feb44; ret 4): `delta` added to the time (+0x40) unless it is kNoTime, then
    // handed to each cycle (its slot 1, first to last; the count read once, the start each time), then cActiveAnim's
    // AddTime (0x300a0, called directly: an empty body).
    void AddTime(int32_t delta) override;
    // Slot 10, 0x9fab70 (after its thunk 0x9fab64; ret 0; 10 KB): the request-driven plan. The owner's locomotion
    // request (iid 0xdc1d0085) and its path; the set (+0x44) and the slot weights refreshed; then either a turn in place
    // (slot 15), a straight blend (slot 16) or the walk: a start pair and an end pair of cycles (slot 11), the moving
    // cycles bracketing the speed for each weighted slot, the distance split into start, hold and end parts, the cycles
    // added (slots 17, 18) and the request handed its transition blend and its source blend. The .cpp follows the
    // phases in order (docs/subsystems/animation.md, AN-LOCO-UPD).
    void Update() override;
    // Slot 11, 0x9fda40 (after its thunk; ret 4): cActiveAnim's ClearChannels(release), the class's slots 9
    // (ClearCycles) and 10 (ClearSlots), then +0x44 nulled and released.
    void ClearChannels(uint8_t release) override;

    // cIActiveAnimLoco (this = object + 0x10c).
    // Slot 0, 0x9fdaa0 (after its thunk 0x9fda98; ret 8; 4,260 bytes): the end of the request's walk. The owner's
    // request (iid 0xdc1d0085) and source (0xdc152dbf) and the source's node; nothing unless the request's state is 5 or
    // 6 or its face cannot fade. With no node or no fade the request stops (face mode 2, no blends); else the longest
    // cycle with a resource not slower than the request's time is chosen (marked 0). A moving chosen cycle (kind
    // 100-199) not yet at its end (with `toEndPose`), or a kind 7 one, leaves everything; else every cycle not leading
    // to it is cleared and removed and, with a set, either the end pose (with `toEndPose`, or kind 6: the end pair of
    // kind 7, slot 11, as a cycle with its slot cycles after the chosen one runs to its next half) or the next window
    // (the chosen cycle run on to phase 1/6 or 2/3, its length eased), then the still cycle (mark 0, with `addStill`
    // and not to the end pose), the request's transition blend, its face's source blend (mode 4) and the path's
    // fraction. MarkCycles(0) last, except after the early exits.
    void PlanFromRequest(bool toEndPose, bool addStill) override;
    // Slot 1, 0x9fd2c0 (after its thunk 0x9fd2ab): ClearCycles, then ClearSlots (the vtable read again).
    void Clear() override;

    UntypedFaceVector &Cycles() { return mCycles.vector; }

    // The members. The vector sits in a union and the counted pointers are plain, so that the destructor releases and
    // destroys them itself, in the image's order (cActiveAnim::Manual; the image's frame does not unwind them).
    Manual<UntypedFaceVector> mCycles;   // +0x34 counted cILocoCycle faces (each through the face's virtual base)
    int32_t mTime = kNoTime;             // +0x40 the time face slot 0 last saw (kNoTime when none yet)
    void *mCycle = nullptr;              // +0x44 the cILocoSet FindCyclePair asks, counted through its virtual base
    int32_t mMark0 = -1, mMark1 = -1;    // +0x48, +0x4c
    uint32_t mSlotValues[kSlots];        // +0x50 the slots' values (floats as bits; not set by the constructor)
    void *mSlotObjects[kSlots] = {};     // +0xa0 the slots' objects, counted through their virtual bases
    float mBlend = 0.2f;                 // +0xf0 (slot 17 hands it to each new cycle's slot 7)
};
#pragma warning(pop)

static_assert(sizeof(cActiveAnimLoco) == cActiveAnimLoco::kSize && offsetof(cActiveAnimLoco, mCycles) == 0x34 &&
                  offsetof(cActiveAnimLoco, mTime) == 0x40 && offsetof(cActiveAnimLoco, mCycle) == 0x44 &&
                  offsetof(cActiveAnimLoco, mMark0) == 0x48 && offsetof(cActiveAnimLoco, mSlotValues) == 0x50 &&
                  offsetof(cActiveAnimLoco, mSlotObjects) == 0xa0 && offsetof(cActiveAnimLoco, mBlend) == 0xf0,
              "cActiveAnimLoco layout");
static_assert(sizeof(UntypedFaceVector) == 0xc, "the cycles' vector is three words");

// The hook entries' targets: the image's entry points, each the class's member called qualified (no dispatch).
struct cActiveAnimLocoAdapters {
    static void __fastcall Destruct(cActiveAnimLoco *self, void *);
    static cActiveAnimLoco *__fastcall DeletingDestructor(cActiveAnimLoco *self, void *, uint32_t flags);
    // The primary slots (this = the object).
    static void __fastcall ClearCycles(cActiveAnimLoco *self, void *);
    static void __fastcall ClearSlots(cActiveAnimLoco *self, void *);
    static float __fastcall FindCyclePair(cActiveAnimLoco *self, void *, float scale, uint32_t key, float from, float to,
                                          void **first, void **second, float *firstValue, float *firstRate,
                                          float *secondRate, uint8_t *found);
    static bool __fastcall BlendPlace(cActiveAnimLoco *self, void *, void *from, void *to, float at, float low,
                                      float high, float *out);
    static bool __fastcall BlendRates(cActiveAnimLoco *self, void *, void *from, void *to, float atLow, float atHigh,
                                      float *low, float *high);
    static bool __fastcall LengthWeight(cActiveAnimLoco *self, void *, void *from, void *to, float at, float *out);
    static void *__fastcall AddCycle(cActiveAnimLoco *self, void *, cActiveAnimLoco::CycleSettings settings);
    static void *__fastcall AddSlotCycles(cActiveAnimLoco *self, void *, void *link, float rate, float length);
    static void __fastcall MarkCycles(cActiveAnimLoco *self, void *, uint32_t pick);
    static bool __fastcall TurnToward(cActiveAnimLoco *self, void *, void *request, float scale, float start,
                                      float phase);
    static bool __fastcall BlendFromSource(cActiveAnimLoco *self, void *, void *request, float scale, float start,
                                           float distance, const float *offset);
    // The face's bodies (face = object + 0x100), the unknown's (unknown = object + 0xf8) and the part's (part = object +
    // 0x10c).
    static uint32_t __fastcall Advance(void *face, void *, int32_t now);
    static void __fastcall AddTime(void *face, void *, int32_t delta);
    static void __fastcall Update(void *face, void *);
    static void __fastcall ClearChannels(void *face, void *, uint32_t release);
    static bool __fastcall QueryInterface(void *unknown, void *, uint32_t riid, void **ppv);
    static void __fastcall Clear(void *part, void *);
    // The bytes in their stack words' low bytes (the image reads only those).
    static void __fastcall PlanFromRequest(void *part, void *, uint32_t toEndPose, uint32_t addStill);
};

// 0x1a7910 (__cdecl; the float on the x87 stack; its only caller is face slot 10): the heading about z that the
// rotation `q` (x, y, z, w) gives the axis `forward`. Both `forward` and `side` are rotated by q (0x1a6c40, on copies),
// and their squared lengths in the xy plane taken (y y + x x, SSE). When side's is not above 100 times forward's (comiss:
// a NaN takes this branch), forward's xy direction (each component times 1 / its length: the square root in double,
// rounded to float); otherwise side's xy direction turned a quarter (-y, x, 0, each times 1 / its length), negated
// when forward's dot product with it (0x18fbf0, stored to float) is below 0. The angle is atan2(-x, y) through the
// CRT's x87 atan2 (0x831270), stored to float: 0 for +y, turning toward -x.
float __cdecl HeadingOf(const float *q, const float *forward, const float *side);

// The compiler's constructor (`??0cActiveAnimLoco@nGZSceneDBAnim@@QAE@XZ`, thiscall with the most-derived flag, ret 4),
// named for the linker (docs/standalone-shape.md, lane OE): the hook on 0x9f98b0.
extern "C" const uint8_t AN_cActiveAnimLoco_Constructor;

} // namespace nGZSceneDBAnim
