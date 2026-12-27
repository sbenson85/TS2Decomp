#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cTSSlotDescriptor;

// cITSSlot (interface id 0xfba4da4c): an object's slot, a position (x, y, z) plus a flag word and a segment id, filled
// from a slot descriptor. cTSSlot implements it at +0 (vtable RVA 0xdcd478), and so do the object, routing and target
// slots (0xdcd51c, 0xdcd59c, 0xdcd4c0). The slot order is the original's: the deleting destructor is slot 16.
class cITSSlot : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfba4da4c;

    // 3 (cTSSlot 0x4db820, cTSObjectSlot 0x4db6b0, cTSRoutingSlot 0x4db730): copies the descriptor's position, flags and
    // segment; true.
    virtual bool InitFromDescriptor(cTSSlotDescriptor *descriptor) = 0;
    virtual float GetX() = 0;                   // 4
    virtual float GetY() = 0;                   // 5 (the game's Y axis points the other way: ReadObjectVector negates it)
    virtual float GetZ() = 0;                   // 6
    virtual int32_t GetSegmentId() = 0;         // 7: -1 until a descriptor or the loader gives it one
    virtual uint32_t GetFlags() = 0;            // 8: bit 0x20000 marks a routing slot with catalog names (cTSObject slot 81)
    virtual uint32_t GetUnidentified1C() = 0;   // 9 (0x147d00): + 1, the slot's names entry in string table 0x90
    virtual void SetX(float x) = 0;             // 10
    virtual void SetY(float y) = 0;             // 11
    virtual void SetZ(float z) = 0;             // 12
    virtual void SetSegmentId(int32_t id) = 0;  // 13: the loader numbers segment-less slots by their index
    virtual void SetFlags(uint32_t flags) = 0;  // 14
    virtual void SetUnidentified1C(uint32_t value) = 0; // 15
    virtual ~cITSSlot() = default;              // 16: deleting destructor
};

// cITSObjectSlot (interface id 0xfba4da4d): the object-slot face of cTSObjectSlot, at +0x20 (vtable RVA 0xdcd568): a
// place on an object that another object can be put in. Slot 3 is the way back to the cITSSlot at +0.
class cITSObjectSlot : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfba4da4d;

    virtual cITSSlot *AsSlot() = 0;                       // 3 (folded 0x1f0880): the cITSSlot face at +0 (this - 0x20)
    virtual int16_t GetOccupantId() = 0;                  // 4 (folded 0x4db550)
    virtual uint32_t GetPlacementKind() = 0;              // 5 (folded 0x46390): what GetMaskForKind turns into a mask
    virtual uint32_t GetUnidentified2C() = 0;             // 6 (folded 0x145770)
    virtual bool TestsFlagBit0() = 0;                     // 7 (0x4db970): the slot's flag word, bit 0
    virtual void SetOccupantId(int16_t id) = 0;           // 8 (folded 0x2b7070)
    virtual void SetPlacementKind(uint32_t kind) = 0;     // 9 (0x4dc850): also sets the slot's height for the kind
    virtual void SetUnidentified2C(uint32_t value) = 0;   // 10 (folded 0x149c60)
    virtual uint32_t GetMaskForKind(uint32_t kind) = 0;   // 11 (0x4db4c0): one bit per kind 1..12, all bits for 13
};

// cITSRoutingSlot (interface id 0xfba4da4f): the routing face of cTSRoutingSlot, at +0x20 (vtable RVA 0xdcd5e4): how a
// route may approach, face and stand at a slot. What cTSObject's slot list and the object module's slot vector hand out.
// The routing flag word is a bit set; the slots below each test or set one named bit of it. The slot names follow what
// the callers use them for; the ones nothing calls are named after the bit.
class cITSRoutingSlot : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfba4da4f;

    virtual cITSSlot *AsSlot() = 0;                       // 3 (folded 0x1f0880): the cITSSlot face at +0 (this - 0x20)
    virtual uint32_t GetRoutingFlags() = 0;               // 4 (folded 0x149cf0): the whole routing flag word
    virtual bool AllowsAnyApproach() = 0;                 // 5 (0x4db940)
    virtual void ClearApproachDirections() = 0;           // 6 (folded 0x4dc940): clears the low byte, the eight directions
    virtual bool HasApproachDirection(int32_t dir) = 0;   // 7 (0x4db900)
    virtual void AddApproachDirection(uint32_t dir) = 0;  // 8 (0x4dafc0): only directions 0..7
    virtual bool IsFacingAny() = 0;                       // 9 (0x4db8d0): facing is -3
    virtual void SetFacingAny() = 0;                      // 10 (0x4dafb0)
    virtual bool IsFacingAway() = 0;                      // 11 (0x4db930): facing is -2, the default
    virtual void SetFacingAway() = 0;                     // 12 (0x4db020)
    virtual bool IsFacingToward() = 0;                    // 13 (0x4db920): facing is -1
    virtual void SetFacingToward() = 0;                   // 14 (0x4db010)
    virtual int32_t GetFacing() = 0;                      // 15 (folded 0x15f390)
    virtual void SetFacing(uint32_t dir) = 0;             // 16 (0x4dc7f0): only directions 0..7
    virtual bool IgnoresRoom() = 0;                       // 17: bit 11
    virtual void SetIgnoresRoom(bool value) = 0;          // 18
    virtual bool IgnoresWall() = 0;                       // 19: bit 19
    virtual void SetIgnoresWall(bool value) = 0;          // 20
    virtual bool IgnoresFence() = 0;                      // 21: bit 26
    virtual void SetIgnoresFence(bool value) = 0;         // 22
    virtual bool NegatesActorRadius() = 0;                // 23: bit 28
    virtual void SetNegatesActorRadius(bool value) = 0;   // 24
    virtual bool IgnoresActorRadius() = 0;                // 25: bit 29
    virtual void SetIgnoresActorRadius(bool value) = 0;   // 26
    virtual bool HasFallbackApproachDirection() = 0;      // 27: bit 20
    virtual void SetFallbackApproachDirection(bool value) = 0; // 28
    virtual void SetRandomizesScore(bool value) = 0;      // 29: bit 13
    virtual bool RandomizesScore() = 0;                   // 30
    virtual void SetPrefersCurrentPosition(bool value) = 0; // 31: bit 18, stored inverted
    virtual bool PrefersCurrentPosition() = 0;            // 32
    virtual void SetReportsFailure(bool value) = 0;       // 33: bit 14
    virtual bool GetReportsFailure() = 0;                 // 34
    virtual void SetAllowsUnevenGround(bool value) = 0;   // 35: bit 15
    virtual bool GetAllowsUnevenGround() = 0;             // 36 (folded 0x4db460)
    virtual void SetAllowsLowerLevel(bool value) = 0;     // 37: bit 24
    virtual bool AllowsLowerLevel() = 0;                  // 38
    virtual void SetUsesFixedPosition(bool value) = 0;    // 39: bit 16
    virtual bool UsesFixedPosition() = 0;                 // 40 (folded 0x4db670)
    virtual void SetIsSeatSlot(bool value) = 0;           // 41: bit 21
    virtual bool IsSeatSlot() = 0;                        // 42
    virtual bool TestsFlagBit22() = 0;                    // 43
    virtual bool TestsFlagBit23() = 0;                    // 44
    virtual bool IsContainerSlot() = 0;                   // 45: bits 21 and 25 together
    virtual float GetMinDistance() = 0;                   // 46 (folded 0x17b050)
    virtual float GetDesiredDistance() = 0;               // 47 (0x4db510)
    virtual float GetPreferredDistance() = 0;             // 48 (0x4db560)
    virtual float GetStepDistance() = 0;                  // 49 (folded 0x432e40)
    virtual float GetDistanceWeight() = 0;                // 50 (folded 0x153f90)
    virtual void SetDistanceWeight(float weight) = 0;     // 51 (folded 0x375650)
    virtual void SetDistances(float minDist, float desiredDist, float preferredDist) = 0; // 52 (0x4dc6b0)
    virtual void SetStepDistance(float step) = 0;         // 53 (folded 0x4b21f0)
    virtual int32_t GetSlotParam(int32_t index) = 0;      // 54 (0x4db520): the three approach values, index 0..2
    virtual void SetSlotParam(int32_t index, int32_t value) = 0; // 55 (0x4dc970) eax-ignored: eax is just the stored value left in the register; no caller reads it
    virtual uint32_t GetUnidentified34() = 0;             // 56 (folded 0x149d00): the descriptor's +0x3c word
    virtual bool TestsFlagBit12() = 0;                    // 57 (0x4dca20)
    virtual int32_t GetFirstApproachDirection() = 0;      // 58 (0x4db640): the lowest set direction, 0 when none
    virtual bool UsesWorldOrientation() = 0;              // 59 (0x4daf90): bit 9
};

// cITSTargetSlot (interface id 0xfba4da57): the target face of cTSTargetSlot, at +0x20 (vtable RVA 0xdcd508).
class cITSTargetSlot : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfba4da57;

    virtual cITSSlot *AsSlot() = 0; // 3 (folded 0x1f0880): the cITSSlot face at +0 (this - 0x20)
};
