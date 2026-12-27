#pragma once
#include "game/owned.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cIGZWinListBox.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cIGZWinTreeView.h"

#include <cstddef>
#include <cstdint>
#include <deque>

// The developers' UI browser: a window with a tree of every window on screen. The selected one gets a red frame, its
// details as text, a check box for each window flag, and edit boxes and buttons that move and resize it; a list keeps
// bookmarks and a search walks the windows with an id. RVAs are 1.18.0.187.
//
// Only the COM factory (Create, hooked) makes one, so every object is ours and everything else here is in effect through it.

// cITSWinProcUITool: the tool's own interface; it adds nothing to cIGZUnknown.
class cITSWinProcUITool : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xebaffbc1;
};

// cTSWinProcUITool (0xb4 bytes): the window procedure of that window.
//   +0x000 cRZWinProc4 (game vtable 0xde7c9c, 26 slots)
//   +0x008 cITSWinProcUITool (0xde7d08)
class cTSWinProcUITool : public cRZWinProc4, public cITSWinProcUITool {
public:
    static constexpr uint32_t kSize = 0xb4;
    static constexpr uint32_t kOriginalVTable = 0xde7c9c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde7d08;
    static constexpr uint32_t kFlagCount = 13;     // the flag check boxes
    static constexpr uint32_t kNoNode = 0xffffffffu; // of the tree

    // The search: finds the n-th window with an id (game vtable 0xde7c94, 1 slot). It counts the windows with the id mID and
    // accepts the mIndex-th (from 0), or every one while mIndex is negative.
    class cSearchFilter : public cIGZWin::WindowFilter {
    public:
        static constexpr uint32_t kVTable = 0xde7c94;

        cSearchFilter();                                // 0x6754d8
        bool Matches(ifaces::cIGZWin *window) override; // slot 0, 0x676aac

        void SetSearch(uint32_t id, bool option); // 0x677f6b
        uint32_t GetSearch(bool *option) const;   // 0x675ed7: the id
        void SetIndex(int32_t index);             // 0x677f5c
        void Restart();                           // 0x6777eb

        uint32_t mID = 0;    // +0x04
        int32_t mIndex = -1; // +0x08
        int32_t mCount = 0;  // +0x0c: the windows with the id met since Restart
        bool mOption = false; // +0x10: the search's check box; nothing sets or reads it here
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcUITool();                    // 0x6754f0
    ~cTSWinProcUITool() noexcept override; // 0x675572 (deleting destructor 0x67561c, slot 5)
    cTSWinProcUITool(const cTSWinProcUITool &) = delete;
    cTSWinProcUITool &operator=(const cTSWinProcUITool &) = delete;

    static cITSWinProcUITool *__cdecl Create(); // 0x675df2: the COM factory; not counted

    // cIGZUnknown, for both faces
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x676ccb
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x675a7e
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x678187: the window is there
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7 (folded 0x6322b6): it goes
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x678ae0
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 15, 0x678c42
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x678db5

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x6786ac

    // The tree and the caption, read anew.
    void Refresh();                                       // 0x676d10
    void SelectWindow(ifaces::cIGZWin *window);           // 0x677f2a: null for none
    void ShowDetails();                                   // 0x6770a4: of the selected window, in all the controls
    void ShowNumber(uint32_t editId);                     // 0x677f8a: one of its coordinates, in the edit box `editId`
    void BookmarkWindow(ifaces::cIGZWin *window);         // 0x675963
    void SetTrackMouse(bool track) { mTrackMouse = track; } // 0x677f80 (folded)

    // The tree.
    void AddWindowNode(ifaces::cIGZWin *window);                       // 0x675676: with everything in it
    uint32_t FindNode(ifaces::cIGZWin *window, uint32_t node);         // 0x675d68: at or under `node`, or kNoNode
    void ShowNode(ifaces::cIGZWin *window);                            // 0x676c89: scrolls to it and selects it
    void SetNodeVisible(bool visible, uint32_t node);                  // 0x6780db: a hidden window's text is paler
    static bool __cdecl AddChildNode(cIGZWin *window, uint32_t id, void *child, void *tool); // 0x67816c, a ChildVisitor

    // The search.
    bool ReadSearch(uint32_t *id, bool *option); // 0x675e38: false when nothing is typed
    void FindNext();                             // 0x676ae1

    cRZString WindowTypeName(ifaces::cIGZWin *window); // 0x67648a
    cRZString WinProcName(cIGZWinProc *procedure);     // 0x675eea

    // 0x6777f0: adds what a window's pictures take, or with `wholeTree` those of everything under it, the tool's own windows
    // left out: the buffers windows draw into, the share of them that goes to the screen directly, and the images. False
    // without a window.
    bool AddMemoryUsage(ifaces::cIGZWin *window, uint32_t *bufferBytes, uint32_t *videoBytes, uint32_t *imageBytes,
                        bool wholeTree);
    static bool __cdecl CollectWindow(cIGZWin *window, uint32_t id, void *child, void *windows); // 0x67563e, a ChildVisitor

    // Parts of the above with no RVA of their own.
    void DescribeSelected(cRZString &text); // ShowDetails' text
    void FrameSelected();                   // the frame shown around the selected window
    void MoveSelected(int32_t dx, int32_t dy);
    void AnchorControls();

    ifaces::cIGZWin *mWindow = nullptr;            // +0x0c: the tool's, not counted
    // DEVIATION(init): <0x6754f0> the original leaves the next three as the memory was; Refresh sets them before any use.
    ifaces::cIGZWin *mSelected = nullptr;          // +0x10: not counted; the window manager is asked if it still exists
    int32_t mOriginalLeft = 0;                     // +0x14: where the selected window was when it was selected
    int32_t mOriginalTop = 0;                      // +0x18
    cRZString mTitle;                              // +0x1c: the caption the script gave the window
    bool mTrackMouse = false;                      // +0x3c: the window under the mouse is selected
    bool mInModal = false;                         // +0x3d: a modal loop of the tool's own runs
    cRZAutoRefCount<cIGZWinTreeView> mTree;        // +0x40: a node's data is its window
    cRZAutoRefCount<cIGZWinTextEdit> mDetails;     // +0x44
    cRZAutoRefCount<cIGZWinFlatRect> mFrame;       // +0x48: around the selected window
    cRZAutoRefCount<cIGZWinListBox> mBookmarks;    // +0x4c: an element's data is its window
    cRZAutoRefCount<cIGZWinTextEdit> mSearchText;  // +0x50
    uint32_t mFlagMasks[kFlagCount];               // +0x54: the window flag of each check box; OnGenMessage5 sets them
    std::deque<uint32_t> mParentNodes;             // +0x88: AddWindowNode's path from the root
    cSearchFilter mSearch;                         // +0x9c
    uint32_t mMatchCount = 0;                      // +0xb0: the windows mSearch accepts
};

static_assert(sizeof(cTSWinProcUITool::cSearchFilter) == 0x14, "size");
static_assert(offsetof(cTSWinProcUITool::cSearchFilter, mID) == 0x04, "layout");
static_assert(offsetof(cTSWinProcUITool::cSearchFilter, mIndex) == 0x08, "layout");
static_assert(offsetof(cTSWinProcUITool::cSearchFilter, mCount) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcUITool::cSearchFilter, mOption) == 0x10, "layout");

static_assert(sizeof(cTSWinProcUITool) == cTSWinProcUITool::kSize, "size");
static_assert(offsetof(cTSWinProcUITool, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcUITool, mSelected) == 0x10, "layout");
static_assert(offsetof(cTSWinProcUITool, mOriginalLeft) == 0x14, "layout");
static_assert(offsetof(cTSWinProcUITool, mTitle) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcUITool, mTrackMouse) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcUITool, mInModal) == 0x3d, "layout");
static_assert(offsetof(cTSWinProcUITool, mTree) == 0x40, "layout");
static_assert(offsetof(cTSWinProcUITool, mSearchText) == 0x50, "layout");
static_assert(offsetof(cTSWinProcUITool, mFlagMasks) == 0x54, "layout");
static_assert(offsetof(cTSWinProcUITool, mParentNodes) == 0x88, "layout");
static_assert(offsetof(cTSWinProcUITool, mSearch) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcUITool, mMatchCount) == 0xb0, "layout");

// Our vtables as C names (cTSWinProcUITool.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSWinProcUITool_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcUITool_face_vftable;
inline const void *cTSWinProcUITool::OwnVTable() { return &ts2_cTSWinProcUITool_vftable; }
inline const void *cTSWinProcUITool::OwnFaceVTable() { return &ts2_cTSWinProcUITool_face_vftable; }
