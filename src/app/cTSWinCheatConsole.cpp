#include "app/cTSWinCheatConsole.h"

#include "app/AppBase.h"
#include "app/AppDebugger.h" // StoreCurrentThreadId
#include "game/vtable.h"
#include "gz/cArguments.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZFontSys.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cInputEditFilter.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ifaces/cITSCheatSystem.h"
#include "rz/RZAutoRef.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZLock.h"
#include "rz/cRZTextFile.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cCheatCommand.h"
#include "ts/cITSCheatSystem.h"
#include "gz/cIGZBuffer.h"
#include "ui/cIGZWinGen.h"
#include "ui/cIGZWinTextEdit.h"

#include <algorithm>
#include <cstring>
#include <new>

namespace appdebugger {

namespace {

constexpr uint32_t kWinMgrServiceId = 0xa417445eu;
constexpr uint32_t kWinMgrIid = 0x5a4u;
constexpr uint32_t kConsoleColorId = 0x68963f8au;
constexpr uint32_t kWinFlagDontDestroy = 0x800u;

constexpr uint32_t kMsgTextEditKey = 0x9b1552d5u;
constexpr uint32_t kMsgTextEditChange = 0x9b1552d8u;
constexpr uint32_t kMsgWinProcHandledA = 0xa2bf8ad0u;
constexpr uint32_t kMsgWinProcHandledB = 0xa2bf8ad1u;
constexpr uint32_t kMsgWinResized = 0xa2bf8ad3u;

constexpr int32_t kCmdIdScrollA = static_cast<int32_t>(0x887113a3u);
constexpr int32_t kCmdIdScrollB = static_cast<int32_t>(0x887113a4u);

constexpr int32_t kExpandedHeight = 200;
constexpr int32_t kInputHeight = 16;
constexpr int32_t kOutputMargin = 5;
constexpr uint32_t kMaxOutputLines = 5000;
constexpr uint32_t kTrimOutputLines = 1000;

struct HeldServiceRef {
    ScopedRef mRef{};

    HeldServiceRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(serviceId, iid, &mRef.mObject);
    }
    ~HeldServiceRef() { mRef.ReleaseObject(); }
    HeldServiceRef(const HeldServiceRef &) = delete;
    HeldServiceRef &operator=(const HeldServiceRef &) = delete;
};

struct HeldAutoRef {
    RZAutoRef mRef{nullptr};

    HeldAutoRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(serviceId, iid, &mRef.mObject);
    }
    ~HeldAutoRef() { mRef.ReleaseObject(); }
    HeldAutoRef(const HeldAutoRef &) = delete;
    HeldAutoRef &operator=(const HeldAutoRef &) = delete;
};

// The four console cheat commands registered in cTSWinCheatConsole::Init (0xcaab70).
// Each derives from cCheatCommand (0x10 bytes with mConsole at +0x0c); their shared deleting destructor is 0xcaa000.

class cClearCheat : public cCheatCommand {
public:
    explicit cClearCheat(cTSWinCheatConsole *console) : mConsole(console) {}
    void Execute(nGZCommandParser::cIArguments *) override { mConsole->Clear(); }                    // 0xcaaa00
    const char *GetName() override { return "clear"; }                                              // 0xcab9d0
    // DEVIATION(prose): 0xcaa0e0 our wording
    const char *GetDescription() override { return "*Empties the console's output."; }       // 0xcaa0e0

    cTSWinCheatConsole *mConsole;
};
static_assert(sizeof(cClearCheat) == 0x10, "cClearCheat size");

class cHideCheat : public cCheatCommand {
public:
    explicit cHideCheat(cTSWinCheatConsole *console) : mConsole(console) {}
    void Execute(nGZCommandParser::cIArguments *) override { mConsole->SetVisible(false); }         // 0xcaaa20
    const char *GetName() override { return "hide"; }                                               // 0xcab9f0
    // DEVIATION(prose): 0xcaa100 our wording
    const char *GetDescription() override { return "*Closes the console from view."; }                    // 0xcaa100

    cTSWinCheatConsole *mConsole;
};
static_assert(sizeof(cHideCheat) == 0x10, "cHideCheat size");

class cExpandCheat : public cCheatCommand {
public:
    explicit cExpandCheat(cTSWinCheatConsole *console) : mConsole(console) {}
    void Execute(nGZCommandParser::cIArguments *) override { mConsole->ToggleExpanded(); }          // 0xcaaa10
    const char *GetName() override { return "expand"; }                                             // 0xcab9e0
    // DEVIATION(prose): 0xcaa0f0 our wording
    const char *GetDescription() override
    {
        return "Makes the console's output area taller or shorter.";
    } // 0xcaa0f0

    cTSWinCheatConsole *mConsole;
};
static_assert(sizeof(cExpandCheat) == 0x10, "cExpandCheat size");

class cHistoryCheat : public cCheatCommand {
public:
    explicit cHistoryCheat(cTSWinCheatConsole *console) : mConsole(console) {}
    void Execute(nGZCommandParser::cIArguments *args) override // 0xcaaa30
    {
        args->PositionalExactly(0);
        if (args->SwitchCount() <= 0) {
            mConsole->PrintHistory();
            args->CheckSwitchesUsed();
            return;
        }
        if (const char *const *maxArg = args->TakeSwitchArgumentsExactly("max", 1)) {
            auto *parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
            mConsole->SetMaxHistory(parser->EvalUint(*maxArg));
        }
        if (args->TakeSwitch("unix")) {
            mConsole->SetUnixHistoryStyle(true);
        } else if (args->TakeSwitch("dos")) {
            mConsole->SetUnixHistoryStyle(false);
        }
        if (const char *const *fileArg = args->TakeSwitchArgumentsExactly("file", 1)) {
            mConsole->SetHistoryFile(*fileArg);
        }
        args->CheckSwitchesUsed();
    }
    const char *GetName() override { return "history"; } // 0xcaba00
    // DEVIATION(prose): 0xcaa110 our wording
    const char *GetDescription() override
    {
        return "*Shows past commands; -file:<filename> loads or saves them, -max:<int> caps their number, "
               "-unix|-dos picks the history style";
    } // 0xcaa110

    cTSWinCheatConsole *mConsole;
};
static_assert(sizeof(cHistoryCheat) == 0x10, "cHistoryCheat size");

} // namespace

// ---- shared helpers ----

ScopedRef *AcquireCheatSystem(ScopedRef *out)
{
    out->mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework()) {
        framework->GetSystemService(cITSCheatSystem::kClsid, cITSCheatSystem::kIid, &out->mObject);
    }
    return out;
}

bool WriteTextFileLine(cRZTextFile *file, const cIGZString &line)
{
    const uint32_t length = line.Strlen();
    const char *text = line.Data();
    return file->WriteLine(text, length);
}

// ---- lifecycle & factory ----

cTSWinCheatConsole::cTSWinCheatConsole()
    : cRZTextOStream(),
      rz::cRZSystemService(kServiceId, 0),
      mIds(),
      mInitialized(false),
      mShowPending(false),
      mHidePending(false),
      mCommandEntered(false),
      mFontLineHeight(10),
      mConsoleColor(0),
      mWindow(),
      mInputWindow(),
      mOutputWindow(),
      mExpanded(true),
      mCompletionIndex(0),
      mCompletions(),
      mPreviousFocus(),
      mHistory{nullptr, nullptr, nullptr},
      mHistoryCursor(0),
      mBrowsingHistory(false),
      mUnixHistoryStyle(false),
      mHistoryLimit(100),
      mOutputText(),
      mLock(),
      mCommands(),
      mHistoryPath()
{
    mIds.insert(kInitialId);
    StoreCurrentThreadId(&mOwnerThread);
}

cTSWinCheatConsole::~cTSWinCheatConsole() noexcept
{
    SaveHistory();
    mHistory.Clear();
    mHistory.Tidy();
}

cIGZSystemService *__cdecl cTSWinCheatConsole::Create()
{
    auto *console = new (std::nothrow) cTSWinCheatConsole();
    return static_cast<cIGZSystemService *>(console);
}

// ---- cIGZUnknown ----

bool cTSWinCheatConsole::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSWinCheatConsole::kIid) {
        *out = static_cast<cITSWinCheatConsole *>(this);
        AddRef();
        return true;
    }
    if (riid == kQueryIdA) {
        *out = static_cast<cRZTextOStream *>(this);
        AddRef();
        return true;
    }
    return rz::cRZSystemService::QueryInterface(riid, out);
}

uint32_t cTSWinCheatConsole::AddRef()
{
    return rz::cRZSystemService::AddRef();
}

uint32_t cTSWinCheatConsole::Release()
{
    return rz::cRZSystemService::Release();
}

// ---- cITSWinCheatConsole ----

bool cTSWinCheatConsole::SetVisible(bool visible)
{
    if (visible) mShowPending = true;
    else mHidePending = true;
    return true;
}

bool cTSWinCheatConsole::ToggleExpanded()
{
    return UpdateLayout(true);
}

bool cTSWinCheatConsole::IsVisible()
{
    return mWindow->GetWindow()->IsVisible();
}

cIGZWin *cTSWinCheatConsole::GetWindow()
{
    return mWindow ? mWindow->GetWindow() : nullptr;
}

bool cTSWinCheatConsole::Clear()
{
    if (mOutputWindow) mOutputWindow->SetTextRaw(nullptr, 0, false);
    return true;
}

void cTSWinCheatConsole::PrintHistory() {}

void cTSWinCheatConsole::SetMaxHistory(uint32_t maxHistory)
{
    mHistoryLimit = maxHistory;
}

void cTSWinCheatConsole::SetUnixHistoryStyle(bool unixStyle)
{
    mUnixHistoryStyle = unixStyle;
}

void cTSWinCheatConsole::SetHistoryFile(const char *path)
{
    mHistoryPath.mString.assign(path, std::strlen(path));
    LoadHistory();
}

void cTSWinCheatConsole::FlushOutput()
{
    if (!mOutputWindow) return;
    cRZLock lock(&mLock);
    if (!mOutputText.mString.empty()) {
        const uint32_t length = mOutputText.Strlen();
        const char *text = mOutputText.ToChar();
        mOutputWindow->InsertText(text, length, 0xffffffffu);
        mOutputText.mString.clear();
        if (mOutputWindow->GetLineCount() > kMaxOutputLines) {
            mOutputWindow->DeleteRangePos(0, 0, kTrimOutputLines, 0, nullptr);
        }
    }
}

// ---- cIGZWinProc ----

bool cTSWinCheatConsole::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool shiftHeld = (message->param2 & 1) != 0;
    const HeldServiceRef winMgr(kWinMgrServiceId, kWinMgrIid);
    bool handled = false;

    switch (message->id) {
    case WindowMessage::kCommand:
        if (message->param1 == kCmdIdScrollA || message->param1 == kCmdIdScrollB) {
            mWindow->GetWindow()->GetChildWindowFromID(static_cast<uint32_t>(message->param2));
        }
        break;

    case WindowMessage::kKeyChar:
        mBrowsingHistory = false;
        mHistoryCursor = static_cast<uint32_t>(mHistory.Count());
        if (message->param1 == 0x1b) {
            SetVisible(false);
        } else if (message->param1 == 0x60) {
            UpdateLayout(true);
        }
        break;

    case WindowMessage::kKeyUp:
        if (message->param1 == 9) {
            TabComplete(window, !shiftHeld);
            mBrowsingHistory = false;
            mHistoryCursor = static_cast<uint32_t>(mHistory.Count());
        } else {
            mCompletions.clear();
        }
        break;

    case WindowMessage::kMouseUp:
    case WindowMessage::kMouseUpR:
        As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject)->SetFocus(mInputWindow->GetWindow());
        break;

    case kMsgTextEditKey:
        if (message->param2 == 0x0d) {
            if (message->object == mInputWindow.Get()) {
                mCommandEntered = true;
                cRZString line;
                mInputWindow->GetText(line);
                SetRZCharStr(">");
                SetGZStr(&line);
                SetRZCharStr("\n");

                const bool wasExpanded = mExpanded;
                ScopedRef cheatSys{};
                AcquireCheatSystem(&cheatSys);
                const bool ok = As<ifaces::cITSCheatSystem>(cheatSys.mObject)->ExecuteCommand(line.ToChar());
                SaveHistory();

                if (!mExpanded && (!ok || _strnicmp(line.mString.c_str(), "help", 4) == 0)) {
                    ToggleExpanded();
                }

                if (line.Strlen() != 0) {
                    const bool skipDuplicate =
                        !mUnixHistoryStyle && mHistory.Count() != 0 && mHistory.mLast[-1].IsEqual(line, true);
                    if (!skipDuplicate) {
                        if (static_cast<uint32_t>(mHistory.Count()) >= mHistoryLimit) {
                            cRZString *out = nullptr;
                            mHistory.Erase(&out, mHistory.mFirst);
                        }
                        mHistory.PushBackAny(line);
                    }
                    mHistoryCursor = static_cast<uint32_t>(mHistory.Count());
                }

                if (!mExpanded && !wasExpanded) SetVisible(false);
                mInputWindow->SetTextRaw(nullptr, 0, false);
                mInputWindow->SetInsertIndex(0);
                As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject)->SetFocus(mInputWindow->GetWindow());
                cheatSys.ReleaseObject();
            }
        } else if (message->param2 == 0x26) {
            if (message->object == mInputWindow.Get() && mHistoryCursor != 0) {
                --mHistoryCursor;
                cRZString &entry = mHistory.mFirst[mHistoryCursor];
                const uint32_t length = entry.Strlen();
                const char *text = entry.ToChar();
                mInputWindow->SetTextRaw(text, length, false);
                mInputWindow->SetInsertIndex(0xffffffffu);
                mInputWindow->SetSelection(0xffffffffu, 0xffffffffu);
                mBrowsingHistory = true;
            }
        } else if (message->param2 == 0x28) {
            if (message->object == mInputWindow.Get()) {
                const uint32_t count = static_cast<uint32_t>(mHistory.Count());
                const uint32_t next = mHistoryCursor + 1;
                if (next < count) {
                    mHistoryCursor = next;
                    cRZString &entry = mHistory.mFirst[next];
                    const uint32_t length = entry.Strlen();
                    const char *text = entry.ToChar();
                    mInputWindow->SetTextRaw(text, length, false);
                    mInputWindow->SetInsertIndex(mHistory.mFirst[mHistoryCursor].Strlen());
                    mBrowsingHistory = true;
                } else if (next == count) {
                    mHistoryCursor = next;
                    mInputWindow->SetTextRaw(nullptr, 0, false);
                    mInputWindow->SetInsertIndex(0);
                    mBrowsingHistory = false;
                }
            }
        }
        break;

    case kMsgTextEditChange:
        mBrowsingHistory = false;
        mHistoryCursor = static_cast<uint32_t>(mHistory.Count());
        break;

    case kMsgWinProcHandledA:
    case kMsgWinProcHandledB:
        handled = true;
        break;

    case kMsgWinResized:
        if (mWindow && static_cast<const void *>(mWindow->GetWindow()) == static_cast<const void *>(window)) {
            UpdateLayout(false);
            handled = true;
        } else {
            As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject)->SetFocus(mInputWindow->GetWindow());
        }
        break;

    default:
        break;
    }

    return handled;
}

bool cTSWinCheatConsole::HandlesMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t)
{
    return false;
}

// ---- cIGZMessageTarget2 ----

bool cTSWinCheatConsole::DoMessage(void *message)
{
    if (!message) return false;
    void *stdMsgRaw = nullptr;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, &stdMsgRaw)) {
        if (static_cast<cIGZMessage2 *>(message)->GetType() == kInitialId) {
            CreateConsoleWindow();
            handled = true;
        }
    }
    if (stdMsgRaw) static_cast<cIGZMessage2Standard *>(stdMsgRaw)->Release();
    return handled;
}

// ---- cRZTextOStream ----

uint32_t cTSWinCheatConsole::Flush()
{
    return 0;
}

uint8_t cTSWinCheatConsole::SetRZCharStr(const char *text)
{
    cRZLock lock(&mLock);
    if (mInitialized && mOutputWindow) {
        mOutputText.mString.append(text, std::strlen(text));
    }
    return 1;
}

bool cTSWinCheatConsole::Reset()
{
    return Shutdown();
}

// ---- cIGZSystemService ----

bool cTSWinCheatConsole::Init()
{
    if (mInitialized) return true;
    mInitialized = true;
    mIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    RZFramework()->AddToTick(static_cast<cIGZSystemService *>(this));

    using CommandRef = cRZAutoRefCount<nGZCommandParser::cICommand>;
    mCommands.push_back(CommandRef(new (std::nothrow) cClearCheat(this)));
    mCommands.push_back(CommandRef(new (std::nothrow) cHideCheat(this)));
    mCommands.push_back(CommandRef(new (std::nothrow) cExpandCheat(this)));
    mCommands.push_back(CommandRef(new (std::nothrow) cHistoryCheat(this)));

    {
        const HeldServiceRef cheatSys(cITSCheatSystem::kClsid, cITSCheatSystem::kIid);
        if (cheatSys.mRef.mObject) {
            auto *cheats = As<ifaces::cITSCheatSystem>(cheatSys.mRef.mObject);
            for (const CommandRef &cmd : mCommands) {
                cheats->RegisterCheat(cmd.Get());
            }
        }
    }

    GZCOM()->GetClassObject(cIGZWinTextEdit::kClassID, cIGZWinTextEdit::kIID, mInputWindow.AsPPVoid());
    GZCOM()->GetClassObject(cIGZWinTextEdit::kClassID, cIGZWinTextEdit::kIID, mOutputWindow.AsPPVoid());
    return true;
}

bool cTSWinCheatConsole::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;

    {
        const HeldServiceRef cheatSys(cITSCheatSystem::kClsid, cITSCheatSystem::kIid);
        if (cheatSys.mRef.mObject) {
            auto *cheats = As<ifaces::cITSCheatSystem>(cheatSys.mRef.mObject);
            for (const auto &cmd : mCommands) {
                cheats->RemoveCommand(cmd.Get());
            }
        }
    }
    mCommands.clear();

    if (cIGZFrameWork *framework = RZFramework()) {
        framework->RemoveFromTick(static_cast<cIGZSystemService *>(this));
    }

    if (mWindow) {
        const HeldServiceRef winMgr(kWinMgrServiceId, kWinMgrIid);
        if (winMgr.mRef.mObject) {
            if (void *mainWin = As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject)->GetMainWindow()) {
                static_cast<cIGZWin *>(mainWin)->DestroyWindow(As<ifaces::cIGZWin>(mWindow->GetWindow()));
            }
        }
        mWindow->SetWinProc(nullptr);
        mWindow = nullptr;
    }

    if (mInputWindow) {
        static_cast<cIGZWin *>(mInputWindow->GetWindow())->SetUserData(0);
        mInputWindow = nullptr;
    }

    if (mOutputWindow) {
        static_cast<cIGZWin *>(mOutputWindow->GetWindow())->SetUserData(0);
        mOutputWindow = nullptr;
    }

    mCompletions.clear();
    mPreviousFocus = nullptr;
    mIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

bool cTSWinCheatConsole::OnTick(uint32_t /*counter*/)
{
    if (!mWindow) return true;

    cIGZWin *consoleWin = mWindow->GetWindow();
    const HeldServiceRef winMgr(kWinMgrServiceId, kWinMgrIid);
    auto *mgr = As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject);

    FlushOutput();

    if (mShowPending) {
        consoleWin->SetFlag(kWinFlagDontDestroy, 1);
        consoleWin->BringToFront();
        consoleWin->SetVisible(1);
        mPreviousFocus = static_cast<cIGZWin *>(mgr->GetFocus());
        mgr->SetFocus(mInputWindow->GetWindow());
        consoleWin->SetFlag(kWinFlagDontDestroy, 0);
        mShowPending = !consoleWin->IsVisible();
    }

    if (mHidePending) {
        consoleWin->SetFlag(kWinFlagDontDestroy, 1);
        consoleWin->MoveToEnd();
        consoleWin->Hide();
        if (mPreviousFocus) {
            if (mPreviousFocus->IsVisible()) mgr->SetFocus(mPreviousFocus.Get());
            mPreviousFocus = nullptr;
        }
        consoleWin->SetFlag(kWinFlagDontDestroy, 0);
        mHidePending = consoleWin->IsVisible();
    }

    return true;
}

// ---- non-virtual helpers ----

bool cTSWinCheatConsole::CreateConsoleWindow()
{
    if (mWindow) return true;

    const HeldServiceRef winMgr(kWinMgrServiceId, kWinMgrIid);
    auto *mgr = As<ifaces::cIGZWinMgr>(winMgr.mRef.mObject);
    void *prevFocus = mgr->GetFocus();

    GZCOM()->GetClassObject(cIGZWinGen::kClassID, cIGZWinGen::kIID, mWindow.AsPPVoid());

    const HeldServiceRef winCtrlMgr(cGZWinCtrlMgr::kServiceId, cIGZWinCtrlMgr::kIid);

    mWindow->SetWinProc(static_cast<cIGZWinProc *>(this));
    mWindow->SetGenFlag(cIGZWinGen::kFlagMoveable, false);
    mWindow->SetGenFlag(cIGZWinGen::kFlagSizeable, true);
    mWindow->SetGenFlag(cIGZWinGen::kFlagCloseVisible, false);
    mWindow->SetGenFlag(cIGZWinGen::kFlagDefaultKeys, false);
    mWindow->SetGenFlag(cIGZWinGen::kFlagNoTitleBar, true);
    mWindow->GetWindow()->MoveTo(0, 0);

    auto *mainWin = static_cast<cIGZWin *>(mgr->GetMainWindow());
    cIGZWin *consoleWin = mWindow->GetWindow();
    consoleWin->SetSize(mainWin->GetWidth(), kExpandedHeight);

    mWindow->GetWindow()->SetBackgroundColor(255, 255, 255);
    {
        cRZString caption("Debug Console");
        mWindow->GetWindow()->SetCaption(&caption);
    }
    mWindow->GetWindow()->SetActiveChain(false);
    static_cast<cIGZWin *>(mgr->GetMainWindow())->InsertChild(As<ifaces::cIGZWin>(mWindow->GetWindow()));

    mInputWindow->SetMaxText(0x100);
    static_cast<cIGZWin *>(mInputWindow->GetWindow())->SetHeight(kInputHeight);
    static_cast<cIGZWin *>(mInputWindow->GetWindow())->SetActiveChain(false);
    mInputWindow->SetFlagBits(0x200);
    mInputWindow->SetFlagBits(0x400);
    mInputWindow->SetFlagBits(0x800);
    mInputWindow->SetFlagBits(0x1000);
    mInputWindow->SetFlagBits(0x100);
    mInputWindow->SetColor(0, 0);
    mInputWindow->SetColor(1, 0xffffffffu);
    mInputWindow->SetColor(4, 0xffffffffu);
    mInputWindow->SetColor(5, 0);
    mWindow->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mInputWindow->GetWindow()));

    static_cast<cIGZWin *>(mOutputWindow->GetWindow())->SetActiveChain(false);
    mOutputWindow->ClearFlagBits(2);
    mOutputWindow->ClearFlagBits(0x20);
    mOutputWindow->ClearFlagBits(1);
    mOutputWindow->ClearFlagBits(0x40);
    mOutputWindow->ClearFlagBits(0x10);
    mOutputWindow->SetFlagBits(4);
    mOutputWindow->SetFlagBits(8);
    mOutputWindow->SetFlagBits(0x1000);
    mOutputWindow->SetColor(0, 0);
    mOutputWindow->SetColor(1, 0xffffffffu);
    mOutputWindow->SetColor(4, 0xffffffffu);
    mOutputWindow->SetColor(5, 0);

    cIGZFont *font = nullptr;
    {
        const HeldAutoRef fontSys(cIGZFontSys::kServiceId, cIGZFontSys::kIid);
        cRZString fontName("Letter Gothic Std");
        font = static_cast<cIGZFontSys *>(fontSys.mRef.mObject)->FindFont(&fontName, 0, 11, 0, true);
    }
    if (font) {
        const int32_t widthB = font->GetCharAdvance("b", 1);
        const int32_t widthSpace = font->GetCharAdvance(" ", 1);
        if (widthSpace != widthB) {
            font->Release();
            const HeldAutoRef fontSys(cIGZFontSys::kServiceId, cIGZFontSys::kIid);
            cRZString fallbackName("Lucida Sans Typewriter Std");
            font = static_cast<cIGZFontSys *>(fontSys.mRef.mObject)->FindFont(&fallbackName, 0, 11, 0, true);
        }
        if (font) {
            font->GetCharAdvance("b", 1);
            font->GetCharAdvance(" ", 1);
            font->SetQuality(1);
            mInputWindow->SetFontObject(font);
            mOutputWindow->SetFontObject(font);
            // Kept alive by mInputWindow and mOutputWindow, so GetLineHeight below still reads a live font.
            font->Release();
        }
    }

    mWindow->GetWindow()->InsertChild(As<ifaces::cIGZWin>(mOutputWindow->GetWindow()));

    auto *filter = new (std::nothrow) cInputEditFilter();
    static_cast<cIGZWin *>(mInputWindow->GetWindow())->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(filter));

    if (winCtrlMgr.mRef.mObject) {
        mConsoleColor = static_cast<cIGZWinCtrlMgr *>(winCtrlMgr.mRef.mObject)->GetColor(kConsoleColorId);
    }

    UpdateLayout(true);

    if (font) {
        mFontLineHeight = static_cast<int32_t>(font->GetLineHeight(0, 0)) - 4;
    }

    if (mHidePending) {
        mWindow->GetWindow()->Hide();
    }

    mgr->SetFocus(prevFocus);
    return static_cast<bool>(mWindow);
}

bool cTSWinCheatConsole::UpdateLayout(bool toggle)
{
    if (!mWindow) return true;

    cGZRect clientRect{};
    mWindow->GetClientArea(&clientRect);

    if (toggle) {
        mExpanded = !mExpanded;
        const int32_t winHeight = mWindow->GetWindow()->GetHeight();
        const int32_t clientHeight = clientRect.bottom - clientRect.top;
        if (mExpanded) {
            mWindow->GetWindow()->SetHeight(kExpandedHeight);
        } else {
            auto *inputWin = static_cast<cIGZWin *>(mInputWindow->GetWindow());
            cIGZWin *consoleWin = mWindow->GetWindow();
            const int32_t inputHeight = inputWin->GetHeight();
            consoleWin->SetHeight(inputHeight + (winHeight - clientHeight));
        }
        mWindow->GetClientArea(&clientRect);
    }

    auto *inputWin = static_cast<cIGZWin *>(mInputWindow->GetWindow());
    auto *outputWin = static_cast<cIGZWin *>(mOutputWindow->GetWindow());

    if (mExpanded) {
        const int32_t inputHeight = static_cast<cIGZWin *>(mInputWindow->GetWindow())->GetHeight();
        const int32_t inputTop = clientRect.bottom - inputHeight;
        inputWin->SetArea(clientRect.left, inputTop, clientRect.right, clientRect.bottom);
        const int32_t outBottom = std::max(clientRect.top, inputTop - kOutputMargin);
        const int32_t outRight = std::max(clientRect.left, clientRect.right - kOutputMargin);
        outputWin->SetArea(clientRect.left, clientRect.top, outRight, outBottom);
        outputWin->SetVisible(1);
        return true;
    }

    inputWin->SetAreaRect(&clientRect.left);
    outputWin->Hide();
    return true;
}

void cTSWinCheatConsole::TabComplete(ifaces::cIGZWin * /*window*/, bool forward)
{
    if (mCompletions.empty()) {
        const HeldServiceRef cheatSys(cITSCheatSystem::kClsid, cITSCheatSystem::kIid);
        ServiceBlockVector matches{nullptr, nullptr, nullptr};
        cRZString inputText;
        mInputWindow->GetText(inputText);

        if (As<ifaces::cITSCheatSystem>(cheatSys.mRef.mObject)
                ->GetMatchingCommands(inputText.mString.c_str(), &matches)) {
            auto *first = static_cast<const char *const *>(matches.mFirst);
            auto *last = static_cast<const char *const *>(matches.mLast);
            const size_t count = static_cast<size_t>(last - first);
            mCompletions.resize(count);
            for (size_t i = 0; i < count; ++i) {
                mCompletions[i].assign(first[i], std::strlen(first[i]));
            }
            if (!forward && !mCompletions.empty()) {
                mCompletionIndex = static_cast<int32_t>(mCompletions.size()) - 1;
            } else {
                mCompletionIndex = 0;
            }
        }
        if (matches.mFirst) {
            FreeThroughAllocatorService(matches.mFirst, 0);
            matches.mFirst = nullptr;
            matches.mLast = nullptr;
            matches.mEnd = nullptr;
        }
    }

    if (!mCompletions.empty()) {
        const std::string &choice = mCompletions[static_cast<size_t>(mCompletionIndex)];
        const uint32_t length = static_cast<uint32_t>(choice.size());
        mInputWindow->SetTextRaw(choice.c_str(), length, false);
        mInputWindow->SetInsertIndex(length);
        if (forward) {
            ++mCompletionIndex;
            if (mCompletionIndex == static_cast<int32_t>(mCompletions.size())) mCompletionIndex = 0;
        } else {
            --mCompletionIndex;
            if (mCompletionIndex == -1) mCompletionIndex = static_cast<int32_t>(mCompletions.size()) - 1;
        }
    }
}

void cTSWinCheatConsole::LoadHistory()
{
    if (mHistoryPath.mString.empty()) return;

    cRZTextFile file(mHistoryPath);
    if (!file.mOpen && !file.Open(1, 2, 1)) return;

    cRZString line;
    while (file.ReadLine(line)) {
        if (static_cast<uint32_t>(mHistory.Count()) >= mHistoryLimit) {
            cRZString *out = nullptr;
            mHistory.Erase(&out, mHistory.mFirst);
        }
        mHistory.PushBackAny(line);
        mHistoryCursor = static_cast<uint32_t>(mHistory.Count());
    }
}

void cTSWinCheatConsole::SaveHistory()
{
    if (mHistoryPath.mString.empty()) return;

    cRZTextFile file(mHistoryPath);
    if (!file.Open(2, 1, 0)) return;

    const int32_t count = mHistory.Count();
    for (int32_t i = 0; i < count; ++i) {
        WriteTextFileLine(&file, mHistory.mFirst[i]);
    }
}

// ---- adapters ----

cTSWinCheatConsole *__fastcall cTSWinCheatConsoleAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWinCheatConsole();
}

void __fastcall cTSWinCheatConsoleAdapters::Destruct(cTSWinCheatConsole *self, void *)
{
    self->cTSWinCheatConsole::~cTSWinCheatConsole();
}

cTSWinCheatConsole *__fastcall cTSWinCheatConsoleAdapters::DeletingDestructor(cTSWinCheatConsole *self, void *,
                                                                              uint32_t flags)
{
    self->cTSWinCheatConsole::~cTSWinCheatConsole();
    if (flags & 1) ::operator delete(self, sizeof(cTSWinCheatConsole));
    return self;
}

ScopedRef *__fastcall cTSWinCheatConsoleAdapters::AcquireCheatSystemAdapter(ScopedRef *out, void *)
{
    return AcquireCheatSystem(out);
}

bool __fastcall cTSWinCheatConsoleAdapters::WriteTextFileLineAdapter(cRZTextFile *file, void *, const cIGZString *line)
{
    return WriteTextFileLine(file, *line);
}

} // namespace appdebugger
