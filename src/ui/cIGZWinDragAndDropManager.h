#pragma once
#include <cstddef>
#include <cstdint>

#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZVariant.h"

namespace ifaces {
class cIGZWin;
} // namespace ifaces

// Active drag-and-drop payload and tracking state (0x44 bytes, allocated by cGZWinDragAndDropManager::Init).
struct cGZWinDragData {
    static constexpr uint32_t kButtonLeft = 0xac0c7f4au;
    static constexpr uint32_t kButtonRight = 0x0c0c7f51u;
    static constexpr uint32_t kDefaultDragType = 0xcc0cae33u;

    cGZWinDragData();                                          // 0x96f321
    ~cGZWinDragData();                                         // 0x96f3cb
    cGZWinDragData(const cGZWinDragData &) = default;
    cGZWinDragData &operator=(const cGZWinDragData &other);    // 0x96f44a

    uint32_t mDragType = 0;                                    // +0x00 (0 = not dragging)
    cRZVariant mVariant;                                       // +0x04 (0x14 bytes)
    cRZAutoRefCount<ifaces::cIGZWin> mSourceWin;               // +0x18
    int32_t mOriginX = 0;                                      // +0x1c (source window coordinates)
    int32_t mOriginY = 0;                                      // +0x20
    cRZAutoRefCount<ifaces::cIGZWin> mTargetWin;               // +0x24 (current drop target under cursor)
    int32_t mCurrentX = 0;                                     // +0x28 (screen coordinates)
    int32_t mCurrentY = 0;                                     // +0x2c
    cRZAutoRefCount<cIGZBuffer> mDragBuffer;                   // +0x30 (buffer drawn when mDropState != 1)
    cRZAutoRefCount<cIGZBuffer> mDropBuffer;                   // +0x34 (buffer drawn when mDropState == 1)
    uint32_t mDropState = 0;                                   // +0x38 (0 = normal, 1 = drop target)
    bool mPendingDrag = false;                                 // +0x3c (true while waiting for >3 px movement)
    uint32_t mButtonType = kButtonLeft;                        // +0x40 (kButtonLeft or kButtonRight)
};

static_assert(offsetof(cGZWinDragData, mDragType) == 0x00, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mVariant) == 0x04, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mSourceWin) == 0x18, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mOriginX) == 0x1c, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mOriginY) == 0x20, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mTargetWin) == 0x24, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mCurrentX) == 0x28, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mCurrentY) == 0x2c, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mDragBuffer) == 0x30, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mDropBuffer) == 0x34, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mDropState) == 0x38, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mPendingDrag) == 0x3c, "cGZWinDragData layout");
static_assert(offsetof(cGZWinDragData, mButtonType) == 0x40, "cGZWinDragData layout");
static_assert(sizeof(cGZWinDragData) == 0x44, "cGZWinDragData is 0x44 bytes");

// cIGZWinDragAndDropManager (iid 0x4c0874d7, 14 slots): primary interface of cGZWinDragAndDropManager.
class cIGZWinDragAndDropManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c0874d7u;

    virtual bool Init() = 0;                                                                // slot 3
    virtual bool Shutdown() = 0;                                                            // slot 4
    virtual bool BeginDrag(const cGZWinDragData *data, bool waitForMove) = 0;               // slot 5
    virtual bool CancelDrag() = 0;                                                          // slot 6
    virtual bool EndDrag() = 0;                                                             // slot 7
    virtual bool IsDragging() = 0;                                                          // slot 8
    virtual cGZWinDragData *GetDragData() = 0;                                              // slot 9
    virtual void SetDragData(const cGZWinDragData *data) = 0;                               // slot 10
    virtual void InitDragData(cGZWinDragData *out, uint32_t dragType, const cRZVariant *variant,
                              ifaces::cIGZWin *sourceWin, uint32_t buttonType, int32_t originX,
                              int32_t originY, cIGZBuffer *dragBuffer, cIGZBuffer *dropBuffer) = 0; // slot 11
    virtual bool SetWindowDraggableByID(uint32_t windowId, ifaces::cIGZWin *root, bool enable) = 0; // slot 12
    virtual bool SetWindowDraggable(ifaces::cIGZWin *window, bool enable) = 0;              // slot 13
};
