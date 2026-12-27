#pragma once

#include <cstdint>

#include "gz/cIGZUnknown.h"

class cIGZLegacyImage;
class cIGZWin;
class cIGZWinProc;
struct cGZRect;

// The generic window's face (iid 0x5386d516, the one cGZWinProcMgr asks windows for).
class cIGZWinGen : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x5386d516;
    static constexpr uint32_t kClassID = 0x4386d516; // the window class (cGZWinGen)
    // Slot 6's masks.
    static constexpr uint32_t kFlagMoveable = 0x1;
    static constexpr uint32_t kFlagSizeable = 0x2;
    static constexpr uint32_t kFlagDefaultKeys = 0x4;
    static constexpr uint32_t kFlagCloseVisible = 0x10;
    static constexpr uint32_t kFlagGoBackVisible = 0x20;
    static constexpr uint32_t kFlagMinMaxVisible = 0x40;
    static constexpr uint32_t kFlagCloseDisabled = 0x100;
    static constexpr uint32_t kFlagGoBackDisabled = 0x200;
    static constexpr uint32_t kFlagMinMaxDisabled = 0x400;
    static constexpr uint32_t kFlagNoTitleBar = 0x1000;
    static constexpr uint32_t kFlagNoFill = 0x2000;
    static constexpr uint32_t kFlagNoOutline = 0x4000;
    static constexpr uint32_t kFlagNoPaint = 0x8000;
    static constexpr uint32_t kFlagSideBar = 0x10000;
    // The kinds of back image (slot 13's `type`): how Draw puts the image on the window.
    static constexpr int32_t kBackImageTiled = 0;     // repeated at its own size
    static constexpr int32_t kBackImageStretched = 1; // stretched over the window
    static constexpr int32_t kBackImageEdge = 2;      // a 3x3 grid: corners, edges and centre
    virtual cIGZWin *GetWindow() = 0;          // 3
    virtual uint32_t GetWindowClassID() = 0;   // 4: the class id 0x4386d516
    // Slots 5, 6, 19 and 22 are named apart from cIGZWin's IsFlagSet, SetUserData and GetUserData (slots 82, 99, 100):
    // the window class has both faces, and one function of the same name and parameters would fill both slots.
    virtual bool IsGenFlagSet(uint32_t mask) = 0;          // 5
    virtual bool SetGenFlag(uint32_t mask, bool on) = 0;   // 6
    virtual bool SetWinProc(cIGZWinProc *proc) = 0;        // 7 (null clears it)
    virtual cIGZWinProc *GetWinProc() = 0;                 // 8 (not counted)
    virtual bool GetWinProcInterface(uint32_t iid, void **out) = 0; // 9: the window procedure queried for `iid`
    virtual bool GetClientArea(cGZRect *out) = 0;          // 10: the area inside gutters, title bar and side bar
    virtual bool SetClientArea(const cGZRect *area) = 0;   // 11
    virtual bool ReplaceBackImage(cIGZLegacyImage *image) = 0; // 12: the type kept
    virtual bool SetBackImage(int32_t type, cIGZLegacyImage *image) = 0; // 13 (blttype: 0 or 2 kept, else 1)
    virtual bool GetBackImage(cIGZLegacyImage **out) = 0;  // 14: counted for the caller
    virtual bool GetBackImageInfo(int32_t *type, cIGZLegacyImage **image) = 0; // 15: both, the image not counted
    virtual bool SetBackImageType(int32_t type) = 0;       // 16
    virtual bool GetBackImageType(int32_t *out) = 0;       // 17
    // Objects the window keeps for its users, by id (18, 21, 24).
    virtual void SetAttachment(uint32_t id, cIGZUnknown *object) = 0; // 18 (null: only removes the old one)
    virtual bool SetGenUserData(uint32_t value) = 0;       // 19 (userdata)
    virtual bool SetKeyedUserData(uint32_t key, uint32_t value) = 0;  // 20: slot 19 for key 0, else false
    virtual bool GetAttachment(uint32_t id, uint32_t iid, void **out) = 0; // 21: the object queried for `iid`
    virtual uint32_t GetGenUserData() = 0;                 // 22
    virtual bool GetKeyedUserData(uint32_t key, uint32_t *out) = 0;   // 23: slot 22 for key 0, else false
    virtual void RemoveAttachment(uint32_t id) = 0;        // 24
    virtual bool SetGutterRect(int32_t left, int32_t top, int32_t right, int32_t bottom) = 0; // 25: the first two count
    virtual bool SetGutters(int32_t x, int32_t y) = 0;     // 26 (gutters, 0xf004)
    virtual bool GetGutterRect(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) = 0; // 27
    virtual bool GetGutters(int32_t *x, int32_t *y) = 0;   // 28 (the writer ignores the answer)
    // 29 (bluebar): a new flat rectangle child `id` at `area`, with a fit mode and a style of cIGZWinFlatRect.
    virtual bool AddBar(uint32_t id, uint8_t fitMode, uint8_t style, const cGZRect *area) = 0;
    virtual bool AddDivider(uint32_t id, int32_t y) = 0;   // 30 (divider): a bar across the window at `y`
    virtual bool DestroyChildWithID(uint32_t id) = 0;      // 31
};
