#pragma once
// The cheat console service (cTSWinCheatConsole, 0xe0 bytes, service id 0x67780399, priority 0) that the log setup
// (app/AppDebugger.h) and cTSCommonCOMDirector (factory 0xcaaaf0, CLSID 0xe777f79d) create.
//
// Standalone-shape polymorphic C++ class across all 6 RTTI faces:
//   +0x00 cITSWinCheatConsole  (game vtable 0xeb5b44, 13 slots: 12 interface + FlushOutput)
//   +0x04 cIGZWinProc          (game vtable 0xeb5b7c, 5 slots)
//   +0x08 cIGZMessageTarget2   (game vtable 0xeb5b94, 4 slots)
//   +0x0c cRZTextOStream       (game vtable 0xeb5ba8, 24 slots)
//   +0x1c rz::cRZSystemService (game vtable 0xeb5c0c, 13 slots)
//   +0x20 cRZUnknownMT         (game vtable 0xeb5c44, 6 slots, subobject of cRZSystemService)
// RVAs are 1.18.0.187.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/RZFileStreams.h"
#include "rz/RZSystemServiceBase.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class cIGZString;
class cIGZWin;
class cIGZWinGen;
class cIGZWinTextEdit;
class cRZTextFile;
struct ScopedRef;

namespace nGZCommandParser {
class cICommand;
}

namespace appdebugger {

// cITSWinCheatConsole (iid 0x477803bc): the cheat console's primary 12-slot interface (pure table 0xeb5b10).
class cITSWinCheatConsole : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x477803bc;

    virtual bool SetVisible(bool visible) = 0;            // slot 3, 0xcabf10
    virtual bool ToggleExpanded() = 0;                    // slot 4, 0xcac140
    virtual bool IsVisible() = 0;                         // slot 5, 0xcab560
    virtual cIGZWin *GetWindow() = 0;                     // slot 6, 0xcaab60
    virtual bool Clear() = 0;                             // slot 7, 0xcaa0c0
    virtual void PrintHistory() = 0;                      // slot 8, folded 0x140fe0
    virtual void SetMaxHistory(uint32_t maxHistory) = 0;  // slot 9, folded 0x239740
    virtual void SetUnixHistoryStyle(bool unixStyle) = 0; // slot 10, 0xcabf00
    virtual void SetHistoryFile(const char *path) = 0;    // slot 11, 0xcabe30
};

class cTSWinCheatConsole : public cITSWinCheatConsole,
                           public cIGZWinProc,
                           public cIGZMessageTarget2,
                           public cRZTextOStream,
                           public rz::cRZSystemService {
public:
    static constexpr uint32_t kSize = 0xe0;
    static constexpr uint32_t kServiceId = 0x67780399;
    static constexpr uint32_t kInitialId = 0x8d504495; // message id that creates the console window
    static constexpr uint32_t kQueryIdA = 0xc51b11cb;  // cIGZOStream face iid
    static constexpr uint32_t kQueryIdB = 0x287fb697;  // cIGZSystemService face iid

    cTSWinCheatConsole();                   // 0xca9bf0
    ~cTSWinCheatConsole() noexcept override; // 0xca9e00; deleting 0xcaa060 (+12 slot 21 0xca9fe9, +32 slot 3 0xca9fe1)

    cTSWinCheatConsole(const cTSWinCheatConsole &) = delete;
    cTSWinCheatConsole &operator=(const cTSWinCheatConsole &) = delete;

    // 0xcaaaf0: COM factory registered in cTSCommonCOMDirector (0xcb4f1d); returns the cIGZSystemService (+0x1c) face.
    static cIGZSystemService *__cdecl Create();

    // cIGZUnknown (all 6 faces; AddRef/Release override cRZTextOStream's 0x148fb0 / 0x1b5fc4 on +12)
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcabbf0
    uint32_t AddRef() override;                              // 0xcaa090 -> 0x1b9640 -> 0x1b914d
    uint32_t Release() override;                             // 0xcabc70 -> 0x1b967a -> 0x1b9517

    // cITSWinCheatConsole (+0 face)
    bool SetVisible(bool visible) override;            // slot 3, 0xcabf10
    bool ToggleExpanded() override;                    // slot 4, 0xcac140
    bool IsVisible() override;                         // slot 5, 0xcab560
    cIGZWin *GetWindow() override;                     // slot 6, 0xcaab60
    bool Clear() override;                             // slot 7, 0xcaa0c0
    void PrintHistory() override;                      // slot 8, folded 0x140fe0
    void SetMaxHistory(uint32_t maxHistory) override;  // slot 9, folded 0x239740
    void SetUnixHistoryStyle(bool unixStyle) override; // slot 10, 0xcabf00
    void SetHistoryFile(const char *path) override;    // slot 11, 0xcabe30
    virtual void FlushOutput();                        // slot 12, 0xcab8e0

    // cIGZWinProc (+4 face)
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;              // slot 3, 0xcaa540
    bool HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override;      // slot 4, folded 0x18a5a0

    // cIGZMessageTarget2 (+8 face)
    bool DoMessage(void *message) override; // slot 3, 0xcaa170

    // cRZTextOStream (+12 face)
    uint32_t Flush() override;                        // slot 3, folded 0x140fe0
    uint8_t SetRZCharStr(const char *text) override;  // slot 14, 0xcabe70
    bool Reset() override;                            // slot 23, 0xcabf30 (shares Shutdown body)

    // cIGZSystemService (+28 face)
    bool Init() override;                   // slot 8, 0xcaab70
    bool Shutdown() override;               // slot 9, 0xcac130 -> 0xcabf30
    bool OnTick(uint32_t counter) override; // slot 10, 0xcaba10

    // Non-virtual console helpers
    bool CreateConsoleWindow();                                 // 0xcaaed0
    bool UpdateLayout(bool toggle);                             // 0xcab580
    void TabComplete(ifaces::cIGZWin *window, bool forward);    // 0xcaa220
    void LoadHistory();                                         // 0xcab700
    void SaveHistory();                                         // 0xcabca0

    MessageIdSet mIds;                                                 // +0x38
    bool mInitialized;                                                 // +0x40: set by Init (0xcaab70), cleared by Shutdown
    bool mShowPending;                                                 // +0x41: SetVisible(true); OnTick shows the window
    bool mHidePending;                                                 // +0x42: SetVisible(false); OnTick hides it
    bool mCommandEntered;                                              // +0x43: set by DoWinProcMessage on Enter
    int32_t mFontLineHeight;                                           // +0x44: init 10, font->GetLineHeight(0, 0) - 4
    uint32_t mConsoleColor;                                            // +0x48: winCtrlMgr->GetColor(0x68963f8a)
    cRZAutoRefCount<cIGZWinGen> mWindow;                               // +0x4c: console generic window
    cRZAutoRefCount<cIGZWinTextEdit> mInputWindow;                     // +0x50: single-line command input
    cRZAutoRefCount<cIGZWinTextEdit> mOutputWindow;                    // +0x54: scrollable output pane
    bool mExpanded;                                                    // +0x58: init true; toggled by UpdateLayout(true)
    int32_t mCompletionIndex;                                          // +0x5c: current index into mCompletions
    std::vector<std::string> mCompletions;                             // +0x60: tab-completion candidates
    cRZAutoRefCount<cIGZWin> mPreviousFocus;                           // +0x6c: window focused before showing console
    cRZStringVector mHistory;                                          // +0x70: typed command history
    uint32_t mHistoryCursor;                                           // +0x7c: current browse index in mHistory
    bool mBrowsingHistory;                                             // +0x80: true while stepping with Up/Down
    bool mUnixHistoryStyle;                                            // +0x81: true keeps consecutive duplicate entries
    uint32_t mHistoryLimit;                                            // +0x84: max history entries (default 100)
    uint32_t mOwnerThread;                                             // +0x88: thread id captured in constructor
    cRZString mOutputText;                                             // +0x8c: buffered output text under mLock
    cRZCriticalSection mLock;                                          // +0xac: guards mOutputText
    std::vector<cRZAutoRefCount<nGZCommandParser::cICommand>> mCommands; // +0xb4: registered console cheat commands
    cRZString mHistoryPath;                                            // +0xc0: file path for history load/save
};

static_assert(sizeof(cTSWinCheatConsole) == cTSWinCheatConsole::kSize, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mServiceId) == 0x28, "cTSWinCheatConsole layout: cRZSystemService at +0x1c");
static_assert(offsetof(cTSWinCheatConsole, mIds) == 0x38, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mInitialized) == 0x40, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mShowPending) == 0x41, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mHidePending) == 0x42, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mCommandEntered) == 0x43, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mFontLineHeight) == 0x44, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mConsoleColor) == 0x48, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mWindow) == 0x4c, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mInputWindow) == 0x50, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mOutputWindow) == 0x54, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mExpanded) == 0x58, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mCompletionIndex) == 0x5c, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mCompletions) == 0x60, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mPreviousFocus) == 0x6c, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mHistory) == 0x70, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mHistoryCursor) == 0x7c, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mBrowsingHistory) == 0x80, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mUnixHistoryStyle) == 0x81, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mHistoryLimit) == 0x84, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mOwnerThread) == 0x88, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mOutputText) == 0x8c, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mLock) == 0xac, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mCommands) == 0xb4, "cTSWinCheatConsole layout");
static_assert(offsetof(cTSWinCheatConsole, mHistoryPath) == 0xc0, "cTSWinCheatConsole layout");

// 0x1d0979: clears `*out` and queries the framework for cITSCheatSystem (0x2a4915ea, 0x4a490e00); returns `out`.
ScopedRef *AcquireCheatSystem(ScopedRef *out);

// 0x1c4323: writes `line` (Strlen, Data) via cRZTextFile::WriteLine.
bool WriteTextFileLine(cRZTextFile *file, const cIGZString &line);

// RVA hook adapters (__thiscall as __fastcall with dummy edx).
struct cTSWinCheatConsoleAdapters {
    static cTSWinCheatConsole *__fastcall Construct(void *memory, void *);                         // 0xca9bf0
    static void __fastcall Destruct(cTSWinCheatConsole *self, void *);                             // 0xca9e00
    static cTSWinCheatConsole *__fastcall DeletingDestructor(cTSWinCheatConsole *self, void *, uint32_t flags); // 0xcaa060
    static ScopedRef *__fastcall AcquireCheatSystemAdapter(ScopedRef *out, void *);                // 0x1d0979
    static bool __fastcall WriteTextFileLineAdapter(cRZTextFile *file, void *, const cIGZString *line); // 0x1c4323
};

} // namespace appdebugger
