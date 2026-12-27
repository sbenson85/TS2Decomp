#pragma once
#include "ts/cITSSlot.h"

#include <cstddef>
#include <cstdint>

// The slot classes of an object (docs/standalone-shape.md): cTSSlot is a position, a flag word and a segment id, and the
// object, routing and target slots add what a placement, a route or a target needs. cTSSlotLoader builds them from the
// object's slot descriptors. Each derived slot has two faces, as in the original: the cITSSlot vtable at +0 and its own
// interface at +0x20 (cITSObjectSlot, cITSRoutingSlot, cITSTargetSlot), which the game hands out to its callers.
//
// Every face shares the one reference count at +4: the second face's AddRef and Release are the first face's, entered
// through the compiler's adjustor thunks. The creators (0x4db030, 0x4db160, 0x4db380) return the +0x20 face.

// cTSSlot (0x20 bytes, vtable RVA 0xdcd478): a position and flags. Nothing creates one on its own; the object, routing and
// target slots build on it.
class cTSSlot : public cITSSlot {
public:
    static constexpr uint32_t kVTable = 0xdcd478;

    cTSSlot();
    ~cTSSlot() override = default; // slot 16: deleting destructor 0x4dae80
    cTSSlot(const cTSSlot &) = delete;
    cTSSlot &operator=(const cTSSlot &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override;   // 0x4dbed0, slot 0
    uint32_t AddRef() override;                                 // 0x148fb0, slot 1 (shared)
    uint32_t Release() override;                                // 0x4dc520, slot 2
    bool InitFromDescriptor(cTSSlotDescriptor *descriptor) override; // 0x4db820, slot 3
    float GetX() override;                                      // 0x4db680, slot 4
    float GetY() override;                                      // 0x164260, slot 5 (shared)
    float GetZ() override;                                      // 0x2a3870, slot 6 (shared)
    int32_t GetSegmentId() override;                            // 0x149d00, slot 7 (shared)
    uint32_t GetFlags() override;                               // 0x148ba0, slot 8 (shared)
    uint32_t GetUnidentified1C() override;                      // 0x147d00, slot 9 (shared)
    void SetX(float x) override;                                // 0x4dca00, slot 10
    void SetY(float y) override;                                // 0x4dca10, slot 11 (shared)
    void SetZ(float z) override;                                // 0x4098a0, slot 12 (shared)
    void SetSegmentId(int32_t id) override;                     // 0x20daf0, slot 13 (shared)
    void SetFlags(uint32_t flags) override;                     // 0x47fc80, slot 14 (shared)
    void SetUnidentified1C(uint32_t value) override;            // 0x229f50, slot 15 (shared)

    // +0x00: cITSSlot vtable pointer
    uint32_t mRefCount;       // +0x04
    float mX;                 // +0x08
    float mY;                 // +0x0c
    float mZ;                 // +0x10
    int32_t mSegmentId;       // +0x14: -1 until the descriptor or the loader gives it one
    uint32_t mFlags;          // +0x18: the descriptor's flag word
    uint32_t mUnidentified1C; // +0x1c: the descriptor's +0x18 word
};

static_assert(sizeof(cTSSlot) == 0x20);
static_assert(offsetof(cTSSlot, mRefCount) == 0x04);
static_assert(offsetof(cTSSlot, mX) == 0x08);
static_assert(offsetof(cTSSlot, mY) == 0x0c);
static_assert(offsetof(cTSSlot, mZ) == 0x10);
static_assert(offsetof(cTSSlot, mSegmentId) == 0x14);
static_assert(offsetof(cTSSlot, mFlags) == 0x18);
static_assert(offsetof(cTSSlot, mUnidentified1C) == 0x1c);

// cTSObjectSlot (0x30 bytes, class id 0xfba4da53; vtables +0 0xdcd51c, +0x20 0xdcd568): a place on an object that another
// object can be put in. The placement kind decides the slot's height.
class cTSObjectSlot : public cTSSlot, public cITSObjectSlot {
public:
    static constexpr uint32_t kVTable = 0xdcd51c;
    static constexpr uint32_t kFaceVTable = 0xdcd568;
    static constexpr uint32_t kClassId = 0xfba4da53;

    cTSObjectSlot();
    ~cTSObjectSlot() override = default; // slot 16: deleting destructor 0x4dadb0
    static cITSObjectSlot *Create();     // 0x4db030 (cdecl): the COM creator for kClassId; returns the +0x20 face

    bool QueryInterface(uint32_t riid, void **out) override;          // 0x4dbde0, slot 0 of both faces
    uint32_t AddRef() override;                                         // 0x148fb0 / thunk 0x4daf99
    uint32_t Release() override;                                        // 0x4dc520 / thunk 0x4dc537
    bool InitFromDescriptor(cTSSlotDescriptor *descriptor) override;   // 0x4db6b0, slot 3
    virtual uint32_t GetPlacementKindDirect();                          // +0 slot 17 (shared 0x15f390)

    cITSSlot *AsSlot() override;                                        // face slot 3 (shared 0x1f0880)
    int16_t GetOccupantId() override;                                   // face slot 4 (shared 0x4db550)
    uint32_t GetPlacementKind() override;                               // face slot 5 (shared 0x46390)
    uint32_t GetUnidentified2C() override;                              // face slot 6 (shared 0x145770)
    bool TestsFlagBit0() override;                                      // face slot 7 (0x4db970)
    void SetOccupantId(int16_t id) override;                            // face slot 8 (shared 0x2b7070)
    void SetPlacementKind(uint32_t kind) override;                      // face slot 9 (0x4dc850)
    void SetUnidentified2C(uint32_t value) override;                    // face slot 10 (shared 0x149c60)
    uint32_t GetMaskForKind(uint32_t kind) override;                    // face slot 11 (0x4db4c0)

    // +0x20: cITSObjectSlot vtable pointer
    uint16_t mOccupantId;       // +0x24
    uint32_t mPlacementKind;    // +0x28
    uint32_t mUnidentified2C;   // +0x2c: 0x32 in a new slot
};

static_assert(sizeof(cTSObjectSlot) == 0x30);
static_assert(offsetof(cTSObjectSlot, mOccupantId) == 0x24);
static_assert(offsetof(cTSObjectSlot, mPlacementKind) == 0x28);
static_assert(offsetof(cTSObjectSlot, mUnidentified2C) == 0x2c);

// cTSRoutingSlot (0x50 bytes, class id 0xfba4da54; vtables +0 0xdcd59c, +0x20 0xdcd5e4): how a route may approach, face and
// stand at a slot. The routing flag word at +0x30 holds the eight approach directions in its low byte and one bit for
// each named option above them.
class cTSRoutingSlot : public cTSSlot, public cITSRoutingSlot {
public:
    static constexpr uint32_t kVTable = 0xdcd59c;
    static constexpr uint32_t kFaceVTable = 0xdcd5e4;
    static constexpr uint32_t kClassId = 0xfba4da54;

    // The routing flag word's bits.
    static constexpr uint32_t kUsesWorldOrientation = 1u << 9;
    static constexpr uint32_t kFlagBit12 = 1u << 12;
    static constexpr uint32_t kIgnoresRoom = 1u << 11;
    static constexpr uint32_t kRandomizesScore = 1u << 13;
    static constexpr uint32_t kReportsFailure = 1u << 14;
    static constexpr uint32_t kAllowsUnevenGround = 1u << 15;
    static constexpr uint32_t kUsesFixedPosition = 1u << 16;
    static constexpr uint32_t kRejectsCurrentPosition = 1u << 18; // set when the slot does not prefer the current position
    static constexpr uint32_t kIgnoresWall = 1u << 19;
    static constexpr uint32_t kFallbackApproach = 1u << 20;
    static constexpr uint32_t kIsSeat = 1u << 21;
    static constexpr uint32_t kFlagBit22 = 1u << 22;
    static constexpr uint32_t kFlagBit23 = 1u << 23;
    static constexpr uint32_t kAllowsLowerLevel = 1u << 24;
    static constexpr uint32_t kIgnoresFence = 1u << 26;
    static constexpr uint32_t kNegatesActorRadius = 1u << 28;
    static constexpr uint32_t kIgnoresActorRadius = 1u << 29;
    static constexpr uint32_t kIsContainer = 0x2200000; // seat and bit 25 together
    static constexpr uint32_t kApproachMask = 0xff;
    static constexpr uint32_t kBlocksAnyApproach = 0x20000; // in the base slot's flag word

    static constexpr int32_t kFacingAny = -3;
    static constexpr int32_t kFacingAway = -2;
    static constexpr int32_t kFacingToward = -1;

    cTSRoutingSlot();
    ~cTSRoutingSlot() override = default; // slot 16: deleting destructor 0x4dae50
    static cITSRoutingSlot *Create();     // 0x4db160 (cdecl): the COM creator for kClassId; returns the +0x20 face

    bool QueryInterface(uint32_t riid, void **out) override;          // 0x4dbe70, slot 0 of both faces
    uint32_t AddRef() override;                                         // 0x148fb0 / thunk 0x4daf99
    uint32_t Release() override;                                        // 0x4dc520 / thunk 0x4dc537
    bool InitFromDescriptor(cTSSlotDescriptor *descriptor) override;   // 0x4db730, slot 3

    cITSSlot *AsSlot() override;                                        // face slot 3 (shared 0x1f0880)
    uint32_t GetRoutingFlags() override;                                // 4 (shared 0x149cf0)
    bool AllowsAnyApproach() override;                                  // 5 (0x4db940)
    void ClearApproachDirections() override;                            // 6 (shared 0x4dc940)
    bool HasApproachDirection(int32_t dir) override;                    // 7 (0x4db900)
    void AddApproachDirection(uint32_t dir) override;                   // 8 (0x4dafc0)
    bool IsFacingAny() override;                                        // 9 (0x4db8d0)
    void SetFacingAny() override;                                       // 10 (0x4dafb0)
    bool IsFacingAway() override;                                       // 11 (0x4db930)
    void SetFacingAway() override;                                      // 12 (0x4db020)
    bool IsFacingToward() override;                                     // 13 (0x4db920)
    void SetFacingToward() override;                                    // 14 (0x4db010)
    int32_t GetFacing() override;                                       // 15 (shared 0x15f390)
    void SetFacing(uint32_t dir) override;                              // 16 (0x4dc7f0)
    bool IgnoresRoom() override;                                        // 17 (0x4db4e0)
    void SetIgnoresRoom(bool value) override;                           // 18 (0x4dc8e0)
    bool IgnoresWall() override;                                        // 19 (0x4db500)
    void SetIgnoresWall(bool value) override;                           // 20 (0x4dc920)
    bool IgnoresFence() override;                                       // 21 (0x4db4f0)
    void SetIgnoresFence(bool value) override;                          // 22 (0x4dc900)
    bool NegatesActorRadius() override;                                 // 23 (0x4db630)
    void SetNegatesActorRadius(bool value) override;                    // 24 (0x4dc9b0)
    bool IgnoresActorRadius() override;                                 // 25 (0x4db4a0)
    void SetIgnoresActorRadius(bool value) override;                    // 26 (0x4dc690)
    bool HasFallbackApproachDirection() override;                       // 27 (0x4db480)
    void SetFallbackApproachDirection(bool value) override;             // 28 (0x4dc650)
    void SetRandomizesScore(bool value) override;                       // 29 (0x4dc810)
    bool RandomizesScore() override;                                    // 30 (0x4db690)
    void SetPrefersCurrentPosition(bool value) override;                // 31 (0x4dc830)
    bool PrefersCurrentPosition() override;                             // 32 (0x4db6a0)
    void SetReportsFailure(bool value) override;                        // 33 (0x4dc630)
    bool GetReportsFailure() override;                                  // 34 (0x4db470)
    void SetAllowsUnevenGround(bool value) override;                    // 35 (0x4dc610)
    bool GetAllowsUnevenGround() override;                              // 36 (shared 0x4db460)
    void SetAllowsLowerLevel(bool value) override;                      // 37 (0x4dc670)
    bool AllowsLowerLevel() override;                                   // 38 (0x4db490)
    void SetUsesFixedPosition(bool value) override;                     // 39 (0x4dc9e0)
    bool UsesFixedPosition() override;                                  // 40 (shared 0x4db670)
    void SetIsSeatSlot(bool value) override;                            // 41 (0x4dc950)
    bool IsSeatSlot() override;                                         // 42 (0x4db960)
    bool TestsFlagBit22() override;                                     // 43 (0x4db000)
    bool TestsFlagBit23() override;                                     // 44 (0x4daff0)
    bool IsContainerSlot() override;                                    // 45 (0x4db8e0)
    float GetMinDistance() override;                                    // 46 (shared 0x17b050)
    float GetDesiredDistance() override;                                // 47 (0x4db510)
    float GetPreferredDistance() override;                              // 48 (0x4db560)
    float GetStepDistance() override;                                   // 49 (shared 0x432e40)
    float GetDistanceWeight() override;                                 // 50 (shared 0x153f90)
    void SetDistanceWeight(float weight) override;                      // 51 (shared 0x375650)
    void SetDistances(float minDist, float desiredDist, float preferredDist) override; // 52 (0x4dc6b0)
    void SetStepDistance(float step) override;                          // 53 (shared 0x4b21f0)
    int32_t GetSlotParam(int32_t index) override;                       // 54 (0x4db520)
    void SetSlotParam(int32_t index, int32_t value) override;           // 55 (0x4dc970) eax-ignored: eax is just the stored value left in the register; no caller reads it
    uint32_t GetUnidentified34() override;                              // 56 (shared 0x149d00)
    bool TestsFlagBit12() override;                                     // 57 (0x4dca20)
    int32_t GetFirstApproachDirection() override;                       // 58 (0x4db640)
    bool UsesWorldOrientation() override;                               // 59 (0x4daf90)

    // +0x20: cITSRoutingSlot vtable pointer
    int32_t mSlotParam[3];       // +0x24: three values the descriptor carries per approach
    uint32_t mRoutingFlags;      // +0x30: approach directions (low byte) and option bits
    uint32_t mUnidentified34;    // +0x34: -1 in a new slot
    float mMinDistance;          // +0x38
    float mDesiredDistance;      // +0x3c
    float mPreferredDistance;    // +0x40
    float mDistanceWeight;       // +0x44: 0.1875 in a new slot
    int32_t mFacing;             // +0x48: a direction 0..7 or kFacingAny / kFacingAway / kFacingToward
    float mStepDistance;         // +0x4c

private:
    void SetRoutingFlag(uint32_t mask, bool on);
};

static_assert(sizeof(cTSRoutingSlot) == 0x50);
static_assert(offsetof(cTSRoutingSlot, mSlotParam) == 0x24);
static_assert(offsetof(cTSRoutingSlot, mRoutingFlags) == 0x30);
static_assert(offsetof(cTSRoutingSlot, mUnidentified34) == 0x34);
static_assert(offsetof(cTSRoutingSlot, mMinDistance) == 0x38);
static_assert(offsetof(cTSRoutingSlot, mDesiredDistance) == 0x3c);
static_assert(offsetof(cTSRoutingSlot, mPreferredDistance) == 0x40);
static_assert(offsetof(cTSRoutingSlot, mDistanceWeight) == 0x44);
static_assert(offsetof(cTSRoutingSlot, mFacing) == 0x48);
static_assert(offsetof(cTSRoutingSlot, mStepDistance) == 0x4c);

// cTSTargetSlot (0x24 bytes, class id 0xfba4da58; vtables +0 0xdcd4c0, +0x20 0xdcd508): a slot a route aims at. It adds
// nothing to cTSSlot but its face; its own QueryInterface answers only the target interface.
class cTSTargetSlot : public cTSSlot, public cITSTargetSlot {
public:
    static constexpr uint32_t kVTable = 0xdcd4c0;
    static constexpr uint32_t kFaceVTable = 0xdcd508;
    static constexpr uint32_t kClassId = 0xfba4da58;

    cTSTargetSlot();
    ~cTSTargetSlot() override = default; // slot 16: deleting destructor 0x4daf60
    static cITSTargetSlot *Create();     // 0x4db380 (cdecl): the COM creator for kClassId; returns the +0x20 face

    bool QueryInterface(uint32_t riid, void **out) override; // 0x4dbf70, slot 0 of both faces
    uint32_t AddRef() override;                               // 0x148fb0 / thunk 0x4daf99
    uint32_t Release() override;                              // 0x4dc520 / thunk 0x4dc537
    cITSSlot *AsSlot() override;                              // face slot 3 (shared 0x1f0880)
};

static_assert(sizeof(cTSTargetSlot) == 0x24);
