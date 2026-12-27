#pragma once
// cTSUserToolStairsRailing (vtable 0xdeb68c, 55 slots; 0x68 bytes): the Build-mode tool that puts railings on stairs and
// takes them away. Modular stairs have a railing on either side of the whole flight. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ts/cTSObject.h"
#include "ts/cTSUserToolUndoableObjectModelSwap.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(uint32_t, 10de620); // the sound key ui_build_rail_plop

// The models of a stairs object, as its own tree numbers them.
enum StairsRailings : int16_t {
    kNoRailings = 1,
    kLeftRailing = 2,
    kRightRailing = 3,
    kBothRailings = 4,
};

class cTSUserToolStairsRailing : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x2c7bf690; // the catalogue's product too, whose price a railing costs
    static constexpr uint32_t kVTable = 0xdeb68c;

    enum Mode : int32_t { kAddRailing = 0, kRemoveRailing = 1 };

    cTSUserToolStairsRailing();                    // 0x6b2c5a
    ~cTSUserToolStairsRailing() noexcept override; // 0x6b2ca7 (deleting 0x6b2cf6)

    static cIGZUnknown *__cdecl Create(); // 0x6b304f: the COM director's factory: new, uncounted

    bool Init(uint32_t a1) override;                                     // 4: 0x6b3087
    bool Shutdown() override;                                            // 5: 0x6b32f7
    void UnidentifiedSlot11(uint32_t command) override;                  // 11: 0x6b3330: chooses the mode
    uint32_t UnidentifiedSlot15() override;                              // 15: 0x6b3081: the class id
    void OnButtonEvent(uint32_t eventType, const int32_t *pos) override; // 42: 0x6b3112: finds the stairs and the side
    void OnEventDown(const int32_t *pos) override;                       // 43: 0x6b31a4
    void OnEventUp(const int32_t *pos) override;                         // 44: 0x6b31bb: buys what the preview shows
    void OnEventMove(const int32_t *pos) override;                       // 45: 0x6b3262
    void OnDeactivateTool() override;                                    // 49: 0x6b3029
    void UnidentifiedSlot50() override;                                  // 50: 0x6b2d15: drops the preview

    void Preview(); // 0x6b3361: shows the railings changed, and the cost
    // 0x6b2dc8: changes the stairs' railings; those of every piece of modular stairs, unless something stands on one.
    void ChangeStairs();
    void ChangePiece(ifaces::cTSObject *stairs); // 0x6b2d22 (ret 4)
    // 0x6b3279 (__cdecl): the position is to the right of the middle of the stairs, as they face.
    static bool IsRightOf(ifaces::cTSObject *stairs, const float *position);

    int32_t mMode;                                             // +0x50 a Mode
    cRZAutoRefCount<cTSUserToolUndoableObjectModelSwap> mRecord; // +0x54
    cRZAutoRefCount<ifaces::cTSObject> mStairs;                // +0x58: under the mouse
    bool mOnRightSide;                                         // +0x5c: the mouse is
    int32_t mPrice;                                            // +0x60: of one railing
    uint32_t mCursorBefore;                                    // +0x64: what Shutdown puts back (set by Init)
};
static_assert(offsetof(cTSUserToolStairsRailing, mMode) == 0x50, "mMode offset");
static_assert(offsetof(cTSUserToolStairsRailing, mRecord) == 0x54, "mRecord offset");
static_assert(offsetof(cTSUserToolStairsRailing, mStairs) == 0x58, "mStairs offset");
static_assert(offsetof(cTSUserToolStairsRailing, mOnRightSide) == 0x5c, "mOnRightSide offset");
static_assert(offsetof(cTSUserToolStairsRailing, mPrice) == 0x60, "mPrice offset");
static_assert(offsetof(cTSUserToolStairsRailing, mCursorBefore) == 0x64, "mCursorBefore offset");
static_assert(sizeof(cTSUserToolStairsRailing) == 0x68, "cTSUserToolStairsRailing size");
