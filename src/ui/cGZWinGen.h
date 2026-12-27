#pragma once
#include <cstddef>
#include <cstdint>
#include <map>

#include "game/owned.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinGen.h"
#include "gz/cGZWin.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cGZWinGenTitleBar.h"

class cIGZCursor;

// cGZWinGen: the general-purpose window (RVAs 1.18.0.187). It adds to cGZWin an optional title bar and side bar, a
// border that can be dragged to move or size the window, a background image, a client area inside the border, objects
// attached by id, and a window procedure (cIGZWinProc) that sees the window's messages first.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe54498, 174 slots), cIGZWinGen at +0xf8 (vtable 0xe54754, 32 slots). Size
// 0x144 (deleting destructor 0x937d0c frees 0x144). cTSWinGenTransl, cTSWinGenTransp and cGZWinIMECandidateList derive
// from it in the game's code and inherit its slots.
class cGZWinGen : public cGZWin, public cIGZWinGen {
public:
    static constexpr uint32_t kVTable = 0xe54498;    // cGZWin face (+0)
    static constexpr uint32_t kGenVTable = 0xe54754; // cIGZWinGen face (+0xf8)
    static constexpr uint32_t kSize = 0x144;
    static const void *OwnVTable();
    static const void *OwnGenVTable();

    // The messages this class sends its window procedure (our names; "handled" is the procedure's answer).
    static constexpr uint32_t kPaintMessage = 0xa2bf8acd;         // param1 the local area; handled: nothing else is painted
    static constexpr uint32_t kPaintedMessage = 0xa2bf8ace;       // param1 the local area
    static constexpr uint32_t kPaintFinishedMessage = 0xa2bf8acf; // the same, right after kPaintedMessage
    static constexpr uint32_t kActivateMessage = 0xa2bf8ad0;      // not handled: Activate fails
    static constexpr uint32_t kTeardownMessage = 0xa2bf8ad1;
    // Asks for the client area: param1 a SizeLimits and param2 the proposed cGZRect, both for the procedure to change.
    static constexpr uint32_t kClientAreaMessage = 0xa2bf8ad2;
    static constexpr uint32_t kLayoutMessage = 0xa2bf8ad3;  // the layout changed: param1 the client area, param2 the area
    // param1 the point, x in the high half and y in the low; param2 the address of an answer byte the procedure sets
    // when it answers (any nonzero byte is a hit).
    static constexpr uint32_t kHitTestMessage = 0xa2bf8ad4;
    static constexpr uint32_t kAttachedMessage = 0xa2bf8ad5; // the procedure was installed (SetWinProc)
    static constexpr uint32_t kDetachedMessage = 0xa2bf8ad6; // the procedure is about to be replaced
    // To the procedure: sent after kAttachedMessage. To this window, param1 its id: lay the client area out again.
    static constexpr uint32_t kUpdateLayoutMessage = 0xa2bf8ad8;

    // Ids of the window's own children, and the results it closes with.
    static constexpr uint32_t kTitleBarId = 0x42b7c351;
    static constexpr uint32_t kSideBarId = 0x42b7c352;
    static constexpr uint32_t kResultClose = 0x42b7c353;
    static constexpr uint32_t kResultGoBack = 0x42b7c356;

    // The part of the window a point is on; also what a drag moves.
    enum Region : uint32_t {
        kRegionNone = 0, // the client area, or a part that does nothing
        kRegionMove = 1,
        kRegionLeft = 2,
        kRegionRight = 3,
        kRegionTop = 4,
        kRegionBottom = 5,
        kRegionTopLeft = 6,
        kRegionTopRight = 7,
        kRegionBottomLeft = 8,
        kRegionBottomRight = 9,
    };

    // The client area sizes a window procedure allows (kClientAreaMessage).
    struct SizeLimits {
        int32_t minWidth = 0;
        int32_t minHeight = 0;
        int32_t maxWidth = 0x7fffffff;
        int32_t maxHeight = 0x7fffffff;
    };

    cGZWinGen();                    // 0x937b4c
    ~cGZWinGen() noexcept override; // 0x937c98 (deleting: slot 170, 0x937d0c)
    cGZWinGen(const cGZWinGen &) = delete;
    cGZWinGen &operator=(const cGZWinGen &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override;  // slot 0, 0x938d02
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619)

    // cGZWin overrides (+0).
    bool DoMessage(cGZMessage *message) override;                              // slot 3, 0x937fb7
    bool Activate() override;                                                  // slot 4, 0x938841
    bool Teardown() override;                                                  // slot 5, 0x9394a0
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override; // slot 64, 0x938dc9
    // Slot 77, 0x938c51: the point in window coordinates, then this class's hit test (slot 134), both through the
    // vtable (the base 0x931a81 subtracts the screen corner itself and calls slot 134).
    bool ContainsScreenPoint(int32_t x, int32_t y) override;
    bool SetCaption(const cIGZString *text) override;                          // slot 90, 0x939083
    void SetCursor(cIGZCursor *cursor, bool apply) override;                   // slot 98, 0x9390bc
    bool Draw() override;                                                      // slot 101, 0x938397
    // Slot 134, 0x938c7e: a window procedure gets the say first (kHitTestMessage). Without one, or when it does not
    // answer, the base test (0x931a9c).
    bool ContainsPoint(uint32_t x, uint32_t y) override;
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;                 // slot 151, 0x9380d2
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;                   // slot 152, 0x938132
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;            // slot 155, 0x938167
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;              // slot 157, 0x938379
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;            // slot 159, 0x9381ad
    bool OnCommand(uint32_t commandId, uint32_t buttonId) override;            // slot 165, 0x9380a0
    virtual bool InstallWinProc(cIGZWinProc *proc);                            // slot 173, 0x939288: SetWinProc

    // cIGZWinGen (+0xf8).
    cIGZWin *GetWindow() override { return this; }                             // slot 3 (folded 0x5b8509)
    uint32_t GetWindowClassID() override { return kClassID; }                  // slot 4, 0x9386cf
    bool IsGenFlagSet(uint32_t mask) override { return (mGenFlags & mask) != 0; } // slot 5 (0x938824)
    bool SetGenFlag(uint32_t mask, bool on) override;                          // slot 6, 0x939293
    bool SetWinProc(cIGZWinProc *proc) override;                               // slot 7, 0x939392
    cIGZWinProc *GetWinProc() override { return mWinProc; }                    // slot 8 (folded 0x147800)
    bool GetWinProcInterface(uint32_t iid, void **out) override;               // slot 9, 0x938831
    bool GetClientArea(cGZRect *out) override;                                 // slot 10, 0x9387ca
    bool SetClientArea(const cGZRect *area) override;                          // slot 11, 0x93920a
    bool ReplaceBackImage(cIGZLegacyImage *image) override;                    // slot 12, 0x939017
    bool SetBackImage(int32_t type, cIGZLegacyImage *image) override;          // slot 13, 0x939045
    bool GetBackImage(cIGZLegacyImage **out) override;                         // slot 14, 0x9386a7
    bool GetBackImageInfo(int32_t *type, cIGZLegacyImage **image) override;    // slot 15, 0x938690
    bool SetBackImageType(int32_t type) override;                              // slot 16 (folded 0x1f5240)
    bool GetBackImageType(int32_t *out) override;                              // slot 17, 0x9386c1
    void SetAttachment(uint32_t id, cIGZUnknown *object) override;             // slot 18, 0x93921e
    bool SetGenUserData(uint32_t value) override;                              // slot 19 (folded 0x4a5dd0)
    bool SetKeyedUserData(uint32_t key, uint32_t value) override;              // slot 20, 0x939271
    bool GetAttachment(uint32_t id, uint32_t iid, void **out) override;        // slot 21, 0x9387de
    uint32_t GetGenUserData() override { return mGenUserData; }                // slot 22 (folded 0x1694c0)
    bool GetKeyedUserData(uint32_t key, uint32_t *out) override;               // slot 23, 0x938809
    void RemoveAttachment(uint32_t id) override;                               // slot 24, 0x938da9
    bool SetGutterRect(int32_t left, int32_t top, int32_t right, int32_t bottom) override;     // slot 25, 0x9390ea
    bool SetGutters(int32_t x, int32_t y) override;                            // slot 26, 0x9390fa
    bool GetGutterRect(int32_t *left, int32_t *top, int32_t *right, int32_t *bottom) override; // slot 27, 0x938709
    bool GetGutters(int32_t *x, int32_t *y) override;                          // slot 28, 0x9386f0
    bool AddBar(uint32_t id, uint8_t fitMode, uint8_t style, const cGZRect *area) override;    // slot 29, 0x937d50
    bool AddDivider(uint32_t id, int32_t y) override;                          // slot 30, 0x937ea5
    bool DestroyChildWithID(uint32_t id) override;                             // slot 31, 0x938d7e

    // Hands the message to the window procedure, if there is one: DoWinProcMessage, then, if that does not take it,
    // HandlesMessage with the message's words. True when either takes it. Inlined at every use in the original.
    bool NotifyWinProc(WindowMessage &message);
    // The same for a question the procedure answers through the message's pointers: HandlesMessage's last word is always 0.
    bool AskWinProc(WindowMessage &message);
    // Asks the procedure for the client area in place of `*client` (window coordinates), holds the answer to the limits
    // it gave, and gives the window area around it; false when the procedure leaves the matter to us.
    bool AskClientArea(cGZRect *client, cGZRect *windowArea);

    Region RegionAt(int32_t x, int32_t y);                                         // 0x9397d0
    bool ComputeClientArea(int32_t width, int32_t height, cGZRect *out);           // 0x9398c1
    bool AreaAroundClient(const cGZRect *client, cGZRect *out);                    // 0x93994b
    bool CreateSideBar();                                                          // 0x939a9e
    bool CreateTitleBar();                                                         // 0x939b93
    bool DestroySideBar();                                                         // 0x939ec3
    bool DestroyTitleBar();                                                        // 0x939ee3
    bool Close(uint32_t result);                                                   // 0x939fd8
    bool UpdateLayout();                                                           // 0x93a030
    bool UpdateDividers();                                                         // 0x93a1b2

    // The two halves of OnMouseMove.
    void ShowRegionCursor(Region region);
    void DragTo(int32_t x, int32_t y);

    uint32_t mGenFlags;             // +0xfc the kFlag* bits (cIGZWinGen)
    Region mDraggedRegion;          // +0x100 what the mouse is dragging
    Region mHoveredRegion;          // +0x104 what the cursor was last set for
    int32_t mMinWidth;              // +0x108 SetArea makes the window no smaller
    int32_t mMinHeight;             // +0x10c
    cGZWinGenTitleBar *mTitleBar;   // +0x110 counted
    int32_t mBackImageType;         // +0x114 a kBackImage* value
    cIGZLegacyImage *mBackImage;    // +0x118 counted
    cGZRect mClientArea;            // +0x11c window coordinates; not set by the constructor
    cIGZWinProc *mWinProc;          // +0x12c counted
    uint32_t mGenUserData;          // +0x130
    uint8_t mGutterX;               // +0x134 the border's width
    uint8_t mGutterY;               // +0x135 the border's height
    cRZAutoRefCount<cIGZCursor> mDefaultCursor;                  // +0x138 the cursor over the client area
    std::map<uint32_t, cRZAutoRefCount<cIGZUnknown>> mAttachments; // +0x13c by id
};
static_assert(offsetof(cGZWinGen, mGenFlags) == 0xfc, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mDraggedRegion) == 0x100, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mHoveredRegion) == 0x104, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mMinWidth) == 0x108, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mMinHeight) == 0x10c, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mTitleBar) == 0x110, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mBackImageType) == 0x114, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mBackImage) == 0x118, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mClientArea) == 0x11c, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mWinProc) == 0x12c, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mGenUserData) == 0x130, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mGutterX) == 0x134, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mGutterY) == 0x135, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mDefaultCursor) == 0x138, "cGZWinGen layout");
static_assert(offsetof(cGZWinGen, mAttachments) == 0x13c, "cGZWinGen layout");
static_assert(sizeof(cGZWinGen) == cGZWinGen::kSize, "cGZWinGen is 0x144 bytes");

extern "C" const uint8_t cGZWinGen_Constructor; // the constructor's address
extern "C" const OwnedVTable ts2_cGZWinGen_vftable;
extern "C" const OwnedVTable ts2_cGZWinGen_cIGZWinGen_vftable;
inline const void *cGZWinGen::OwnVTable() { return &ts2_cGZWinGen_vftable; }
inline const void *cGZWinGen::OwnGenVTable() { return &ts2_cGZWinGen_cIGZWinGen_vftable; }
