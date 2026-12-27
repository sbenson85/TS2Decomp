#pragma once
#include "sg/cIChoreoRequestAnim.h"

#include <cstdint>

// nGZSceneDBAnim::cIChoreoRequestLookAt (lane 261125a): the view of a look-at request (cChoreoRequestLookAt), on the
// virtual cIChoreoRequestAnim: its own vtable (18 slots) and then its vbptr (words: the cIGZUnknown, the
// cIChoreoRequest, the cIChoreoRequestAnim). The IK handler makes one for a look-at (cChoreoHandlerIK) and the look-at
// animation reads and moves its fields as it runs (cActiveAnimLookAt, its Advance). RVAs are 1.18.0.187.
//
// The slot names after 0 and 9 are the ones the callers already use (the generated ifaces::cIChoreoRequestLookAt, from
// the setters' and getters' fields); what the callers make of them: LookSpeed the turn speed towards the target,
// ReturnSpeed the speed back, LookHoldTime the hold time a look starts with and LookHoldTimeLeft what is left of it,
// KeepLooking keep looking, LookState the look-at's state (0x26ac..0x26b2), TurnBody turn the body too, ShowBoxes (set
// from the scene graph system's flag at its cell 69) draws the look-at's two debug boxes (Anim_LookAtBoxMaterial1 / 2).
namespace nGZSceneDBAnim {

class cIChoreoRequestLookAt : public virtual cIChoreoRequestAnim {
public:
    static constexpr uint32_t kIid = 0x0a6f2e8d;

    virtual void *SetName(const char *name) = 0; // 0: the target's name (null as ""); the name string back
    virtual void SetLookSpeed(float value) = 0;   // 1
    virtual void SetReturnSpeed(float value) = 0;   // 2
    virtual void SetLookHoldTime(uint32_t value) = 0; // 3
    virtual void SetKeepLooking(uint8_t value) = 0;  // 4
    virtual void SetLookState(uint32_t state) = 0; // 5
    virtual void SetLookHoldTimeLeft(uint32_t value) = 0; // 6
    virtual void SetTurnBody(uint8_t value) = 0;  // 7
    virtual void SetShowBoxes(uint8_t value) = 0;  // 8
    virtual const char *Name() = 0;              // 9: the name's text
    virtual float LookSpeed() = 0;                // 10
    virtual float ReturnSpeed() = 0;                // 11
    virtual uint32_t LookHoldTime() = 0;              // 12
    virtual uint8_t KeepLooking() = 0;               // 13
    virtual uint32_t LookState() = 0;            // 14
    virtual uint32_t LookHoldTimeLeft() = 0;              // 15
    virtual uint8_t TurnBody() = 0;               // 16
    virtual uint8_t ShowBoxes() = 0;               // 17
};

} // namespace nGZSceneDBAnim
