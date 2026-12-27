#pragma once
#include <cstddef>
#include <cstdint>
#include <list>

#include "gz/cGZWin.h"
#include "rz/RZSystemServiceBase.h"
#include "ui/cIGZWinDragAndDropManager.h"
#include "ui/cIGZWinMessageFilter.h"

// cGZWinDragAndDropManager (0x12c bytes, 5 vtable faces; RVAs 1.18.0.187):
//   +0x00 (0xe5ad74, 14 slots): cIGZWinDragAndDropManager
//   +0x04 (0xe5adb0,  4 slots): cIGZWinMessageFilter
//   +0x08 (0xe5adc4, 13 slots): rz::cRZSystemService
//   +0x0c (0xe5adfc,  6 slots): cRZUnknownMT (embedded inside cRZSystemService)
//   +0x24 (0xe5ae18, 173 slots): cGZWin
//
// Manages UI drag-and-drop operations as both a system service (id 0x0c0874c6, priority 0x1312cf) and a floating
// drag-preview cGZWin attached to the main window while a drag is active. Registered with COM class 0xac0874d8
// (factory 0x92f74b).
class cGZWinDragAndDropManager : public cIGZWinDragAndDropManager,
                                 public cIGZWinMessageFilter,
                                 public rz::cRZSystemService,
                                 public cGZWin {
public:
    static constexpr uint32_t kClassId = 0xac0874d8u;
    static constexpr uint32_t kServiceId = 0x0c0874c6u;
    static constexpr int32_t kServicePriority = 0x1312cf;
    static constexpr uint32_t kSize = 0x12c;

    static constexpr uint32_t kVTable = 0xe5ad74u;        // +0x00 cIGZWinDragAndDropManager
    static constexpr uint32_t kFilterVTable = 0xe5adb0u;  // +0x04 cIGZWinMessageFilter
    static constexpr uint32_t kServiceVTable = 0xe5adc4u; // +0x08 cRZSystemService
    static constexpr uint32_t kUnknownVTable = 0xe5adfcu; // +0x0c cRZUnknownMT
    static constexpr uint32_t kWinVTable = 0xe5ae18u;     // +0x24 cGZWin

    // Drag-and-drop notification message IDs delivered via SendDragMessage (0x9701a9).
    static constexpr uint32_t kMsgDragEnter = 0xac085f43u;
    static constexpr uint32_t kMsgDragExit = 0x6c085f45u;
    static constexpr uint32_t kMsgDragMove = 0xac085f47u;
    static constexpr uint32_t kMsgDragDropped = 0x8c085f48u;
    static constexpr uint32_t kMsgDragCanceled = 0x8c0a1fccu;
    static constexpr uint32_t kMsgDragStarted = 0xac0fe76du;

    static cIGZSystemService *__cdecl Create();    // 0x92f74b (COM class 0xac0874d8 factory)
    cGZWinDragAndDropManager();                    // 0x96f35b
    ~cGZWinDragAndDropManager() override;          // 0x96f407 (deleting: 0x96f4e7)
    cGZWinDragAndDropManager(const cGZWinDragAndDropManager &) = delete;
    cGZWinDragAndDropManager &operator=(const cGZWinDragAndDropManager &) = delete;

    // ---- cIGZUnknown (shared across all 5 faces) ----
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x970065
    uint32_t AddRef() override;                              // folded 0x1b914d (overrides cGZWin::AddRef too)
    uint32_t Release() override;                             // folded 0x1b9517 (overrides cGZWin::Release too)

    // ---- cIGZWinDragAndDropManager (+0x00) & cIGZSystemService (+0x08 slots 8..9) ----
    bool Init() override;                                                        // 0x96ffcd
    bool Shutdown() override;                                                    // 0x970291
    bool BeginDrag(const cGZWinDragData *data, bool waitForMove) override;       // 0x970342
    bool CancelDrag() override;                                                  // 0x96f6ca
    bool EndDrag() override;                                                     // 0x96f9f1
    bool IsDragging() override;                                                  // 0x970052
    cGZWinDragData *GetDragData() override { return mDragData; }                 // slot 9 (folded shared_vf_707832; intentionally unhooked/untrapped)
    void SetDragData(const cGZWinDragData *data) override;                       // 0x970280
    void InitDragData(cGZWinDragData *out, uint32_t dragType, const cRZVariant *variant,
                      ifaces::cIGZWin *sourceWin, uint32_t buttonType, int32_t originX,
                      int32_t originY, cIGZBuffer *dragBuffer, cIGZBuffer *dropBuffer) override; // 0x96f778
    bool SetWindowDraggableByID(uint32_t windowId, ifaces::cIGZWin *root, bool enable) override; // 0x96f509
    bool SetWindowDraggable(ifaces::cIGZWin *window, bool enable) override;      // 0x96f546

    // ---- cIGZWinMessageFilter (+0x04) ----
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // 0x96f7e0 (compiled with /O2)

    // ---- cGZWin (+0x24) overrides ----
    bool Activate() override;                                                    // +36 slot 4 -> Init (0x96ffcd)
    bool Teardown() override;                                                    // +36 slot 5 -> Shutdown (0x970291)
    bool Draw() override;                                                        // +36 slot 101, 0x96ff38
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                   // +36 slot 151, 0x96fbd1
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;              // +36 slot 155, 0x96fbf4
    bool OnMouseDownR(int32_t x, int32_t y, uint32_t keys) override;             // +36 slot 156, 0x96fbf4
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;                // +36 slot 157, 0x96febf
    bool OnMouseUpR(int32_t x, int32_t y, uint32_t keys) override;               // +36 slot 158, 0x96fef9
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;              // +36 slot 159, 0x96fc10 (compiled with /O2)
    bool OnCaptureChanged(ifaces::cIGZWin *oldCapture, ifaces::cIGZWin *newCapture) override; // +36 slot 161, 0x96fba0

    // ---- Private helpers ----
    void AttachDragWindow();             // 0x96f5fb
    void ClearDragData();                // 0x96f72b
    void EnsureDragBuffers();            // 0x96fa2d
    void DetachFromParent();             // 0x9700d9
    void PrepareSourceBufferFlag();      // 0x9702f5

    static void __stdcall SendDragMessageStruct(ifaces::cIGZWin *target, ifaces::cIGZWin *source,
                                                WindowMessage *message); // 0x9700fb
    static void __stdcall SendDragMessage(ifaces::cIGZWin *target, ifaces::cIGZWin *source, uint32_t msgId,
                                          cGZWinDragData *data, int32_t x, int32_t y); // 0x9701a9
    // Slot 37 (ifaces::cIGZWin::VisitChildren) takes its callback as a raw word; route our typed visitor through one helper.
    static void *FindTargetVisitorWord() { return reinterpret_cast<void *>(&FindTargetVisitor); }
    static bool __cdecl FindTargetVisitor(ifaces::cIGZWin *parent, uint32_t childId, ifaces::cIGZWin *child,
                                          cGZWinDragAndDropManager *manager); // 0x9701e6

    bool mInitialized = false;                                  // +0x11c
    bool mSavedSourceOwnBuffer = false;                         // +0x11d
    cGZWinDragData *mDragData = nullptr;                        // +0x120
    std::list<cRZAutoRefCount<ifaces::cIGZWin>> mDragWindows;   // +0x124
};

static_assert(offsetof(cGZWinDragAndDropManager, mServiceId) == 0x14, "cGZWinDragAndDropManager: cRZSystemService at +8");
static_assert(offsetof(cGZWinDragAndDropManager, mWinMgr) == 0x28, "cGZWinDragAndDropManager: cGZWin at +36");
static_assert(offsetof(cGZWinDragAndDropManager, mInitialized) == 0x11c, "cGZWinDragAndDropManager layout");
static_assert(offsetof(cGZWinDragAndDropManager, mSavedSourceOwnBuffer) == 0x11d, "cGZWinDragAndDropManager layout");
static_assert(offsetof(cGZWinDragAndDropManager, mDragData) == 0x120, "cGZWinDragAndDropManager layout");
static_assert(offsetof(cGZWinDragAndDropManager, mDragWindows) == 0x124, "cGZWinDragAndDropManager layout");
static_assert(sizeof(cGZWinDragAndDropManager) == cGZWinDragAndDropManager::kSize,
              "cGZWinDragAndDropManager is 0x12c bytes");

struct cGZWinDragAndDropManagerAdapters {
    static cGZWinDragAndDropManager *__fastcall Construct(void *memory, void *edx); // 0x96f35b
};
