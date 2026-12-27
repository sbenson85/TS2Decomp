#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUICommandTarget.h"

#include <cstddef>
#include <cstdint>
#include <list>

// cITSUICommandTargetWindow (iid 0x2c3388b7, 6 slots): window-backed UI command target face.
class cITSUICommandTargetWindow : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2c3388b7;

    virtual cITSUICommandTarget *AsCommandTarget() = 0;                               // slot 3
    virtual bool SetWindow(cIGZWin *window, bool resolveWindowCommands) = 0;          // slot 4
    virtual cIGZWin *GetWindow() = 0;                                                 // slot 5
};

// Scratch context passed through cIGZWin::VisitChildren by FindWindowByCaption (0x73ccff)
// and FindWindowByIdPath (0x73cdc4). Destructor at 0x73ca47.
struct WindowSearchContext {
    uint32_t mTargetId = 0;                 // +0x00
    bool mDirectChildrenOnly = false;       // +0x04
    std::list<cIGZWin *> mMatches;          // +0x08
    cRZString mCaption;                     // +0x10
    cIGZWin **mOutWindow = nullptr;         // +0x30
};

static_assert(sizeof(WindowSearchContext) == 0x34, "WindowSearchContext size");
static_assert(offsetof(WindowSearchContext, mMatches) == 0x08, "WindowSearchContext::mMatches offset");
static_assert(offsetof(WindowSearchContext, mCaption) == 0x10, "WindowSearchContext::mCaption offset");
static_assert(offsetof(WindowSearchContext, mOutWindow) == 0x30, "WindowSearchContext::mOutWindow offset");

// 0xb6e1f0 (__cdecl): packs a WindowMessage on the stack and sends it via SendMessageToWindow (0xb6e1d0).
bool __cdecl SendWindowMessageValues(ifaces::cIGZWin *window, uint32_t id, int32_t param1, int32_t param2,
                                     uint32_t param3);

// 0x73cd65 (__cdecl, cIGZWin::ChildVisitor): finds the first descendant whose caption matches ctx->mCaption
// (case-sensitive), storing a counted reference in *ctx->mOutWindow.
bool __cdecl FindWindowByCaptionVisitor(cIGZWin *parent, uint32_t id, void *child, void *context);

// 0x73ccff (__cdecl): searches `root`'s descendants for a window matching `caption`, storing a counted reference
// in `*outWindow`.
bool __cdecl FindWindowByCaption(const cIGZString *caption, cIGZWin *root, cIGZWin **outWindow);

// 0x73cfde (__cdecl, cIGZWin::ChildVisitor): collects visible children (or descendants when !mDirectChildrenOnly)
// whose window id matches ctx->mTargetId.
bool __cdecl CollectWindowsByIdVisitor(cIGZWin *parent, uint32_t id, void *child, void *context);

// 0x73cdc4 (__cdecl): resolves a semicolon-separated window ID path rooted at `root`, querying `iid` into `*out`.
bool __cdecl FindWindowByIdPath(const std::list<uint32_t> *idPath, cIGZWin *root, uint32_t iid, void **out,
                                bool checkRoot);

// cTSUICommandTargetWindow (clsid 0x2c3388bb, 0x74 bytes, /O1): command target bound to a cIGZWin.
// Faces (RTTI order): +0 cTSUICommandTarget/cRZUnknown (game vtable 0xdf5bf4, 9 slots),
// +8 cITSUICommandTarget (game vtable 0xdf5c1c, 25 slots),
// +0x68 cITSUICommandTargetWindow (game vtable 0xdf5c84, 6 slots).
// Factory 0x73ed25 is registered by cTSUICOMDirector (src/rz/COMDirectorData.cpp).
class cTSUICommandTargetWindow : public cTSUICommandTarget, public cITSUICommandTargetWindow {
public:
    static constexpr uint32_t kClassId = 0x2c3388bb;
    static constexpr uint32_t kSize = 0x74;
    static constexpr uint32_t kOriginalVTable = 0xdf5bf4;
    static constexpr uint32_t kOriginalTargetVTable = 0xdf5c1c;
    static constexpr uint32_t kOriginalTargetWindowVTable = 0xdf5c84;

    static constexpr uint32_t kCmdMouseEnter = 0x4c34bdb7;
    static constexpr uint32_t kCmdMouseExit = 0x4c34bdbc;
    static constexpr uint32_t kCmdMouseDownLeft = 0x2c33dc6b;
    static constexpr uint32_t kCmdMouseDownRight = 0x2c33dc71;
    static constexpr uint32_t kCmdMouseUpLeft = 0x2c33dc76;
    static constexpr uint32_t kCmdMouseUpRight = 0x2c33dc7a;
    static constexpr uint32_t kCmdClickWindow = 0x4c34d4a9;
    static constexpr uint32_t kCmdButtonClick = 0x6c338215;
    static constexpr uint32_t kCmdSetText = 0xec338576;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;

    static const void *OwnVTable();
    static const void *OwnTargetVTable();
    static const void *OwnTargetWindowVTable();

    cTSUICommandTargetWindow();                    // 0x73e620
    ~cTSUICommandTargetWindow() noexcept override; // 0x73e668 (deleting 0x73e6b2)

    cTSUICommandTargetWindow(const cTSUICommandTargetWindow &) = delete;
    cTSUICommandTargetWindow &operator=(const cTSUICommandTargetWindow &) = delete;

    // 0x73ed25 (__cdecl): allocates and constructs a cTSUICommandTargetWindow, returning its +0x68 face.
    static cITSUICommandTargetWindow *__cdecl Create();

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x73f19d (+8 thunk 0x73f1da, +0x68 thunk 0x73f1e2)
    uint32_t AddRef() override { return cTSUICommandTarget::AddRef(); }
    uint32_t Release() override { return cTSUICommandTarget::Release(); }

    // Primary face overrides & new slot
    void ExecuteCommand(cITSUICommand *command) override; // slot 7 (0x73e923)
    virtual cITSUICommand *CreateClickCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                              const cIGZString &name, const cIGZString &description); // slot 8 (0x73e701)

    // cITSUICommandTarget overrides
    cITSUICommand *CreateCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                 const cIGZString &name, const cIGZString &description) override; // slot 11 (0x73f1ea)
    cITSUICommand *FindCommand(const cIGZString &name) override;                                  // slot 15 (0x73ed68)

    // cITSUICommandTargetWindow
    cITSUICommandTarget *AsCommandTarget() override;                         // slot 3 (0x73e6d9)
    bool SetWindow(cIGZWin *window, bool resolveWindowCommands) override;    // slot 4 (0x73e6e5)
    cIGZWin *GetWindow() override { return mWindow.Get(); }                  // slot 5 (folded 0x147a30)

    cRZAutoRefCount<cIGZWin> mWindow;     // +0x6c (face +104 + +0x04)
    bool mResolveWindowCommands = false;  // +0x70 (face +104 + +0x08)
};

static_assert(sizeof(cTSUICommandTargetWindow) == cTSUICommandTargetWindow::kSize, "cTSUICommandTargetWindow size");
static_assert(offsetof(cTSUICommandTargetWindow, mWindow) == 0x6c, "cTSUICommandTargetWindow::mWindow offset");
static_assert(offsetof(cTSUICommandTargetWindow, mResolveWindowCommands) == 0x70,
              "cTSUICommandTargetWindow::mResolveWindowCommands offset");

extern "C" const OwnedVTable ts2_cTSUICommandTargetWindow_vftable;
extern "C" const OwnedVTable ts2_cTSUICommandTargetWindow_target_vftable;
extern "C" const OwnedVTable ts2_cTSUICommandTargetWindow_window_vftable;
inline const void *cTSUICommandTargetWindow::OwnVTable() { return &ts2_cTSUICommandTargetWindow_vftable; }
inline const void *cTSUICommandTargetWindow::OwnTargetVTable() { return &ts2_cTSUICommandTargetWindow_target_vftable; }
inline const void *cTSUICommandTargetWindow::OwnTargetWindowVTable()
{
    return &ts2_cTSUICommandTargetWindow_window_vftable;
}
