#include "ui/cTSUICommandTargetWindow.h"

#include "game/vtable.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinTextEdit.h"

#include <bit>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSUICommandTargetWindow_vftable=??_7cTSUICommandTargetWindow@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommandTargetWindow_target_vftable=??_7cTSUICommandTargetWindow@@6BcITSUICommandTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommandTargetWindow_window_vftable=??_7cTSUICommandTargetWindow@@6B@")

namespace {

struct ScopedWinMgrQuery {
    ServiceQueryHolder holder{};

    ScopedWinMgrQuery() { holder.QueryWithIdsA(); }
    ~ScopedWinMgrQuery() { holder.ReleaseObject(); }

    ScopedWinMgrQuery(const ScopedWinMgrQuery &) = delete;
    ScopedWinMgrQuery &operator=(const ScopedWinMgrQuery &) = delete;

    ifaces::cIGZWinMgr *Get() const { return As<ifaces::cIGZWinMgr>(holder.mObject); }
};

cIGZWin *ResolveCommandWindow(cIGZWin *rootWindow, ifaces::cIGZWinMgr *winMgr, cITSUICommand *command)
{
    if (command->GetTargetObject() != nullptr) {
        cIGZWin *candidate = static_cast<cIGZWin *>(command->GetTargetObject());
        if (winMgr->IsWindowRegistered(candidate)) {
            return candidate;
        }
    }
    return As<cIGZWin>(rootWindow->GetChildWindowFromIDRecursive(command->GetParam1()));
}

} // namespace

// 0xb6e1f0.
bool __cdecl SendWindowMessageValues(ifaces::cIGZWin *window, uint32_t id, int32_t param1, int32_t param2,
                                     uint32_t param3)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = param1;
    message.param2 = param2;
    message.param3 = param3;
    return SendMessageToWindow(window, &message);
}

// 0x73cd65.
bool __cdecl FindWindowByCaptionVisitor(cIGZWin *, uint32_t, void *child, void *context)
{
    auto *ctx = static_cast<WindowSearchContext *>(context);
    auto *win = static_cast<cIGZWin *>(child);
    cIGZWin **out = ctx->mOutWindow;

    // Mirrors 0x73cd65: null check guards caption comparison only; VisitChildren below assumes non-null child.
    if (win != nullptr && win->GetCaption()->IsEqual(ctx->mCaption, true)) {
        if (*out != nullptr) return true;
        *out = win;
        win->AddRef();
    }
    if (*out == nullptr) {
        win->VisitChildren(cIGZWin::kIid, &FindWindowByCaptionVisitor, ctx);
    }
    return *out != nullptr;
}

// 0x73ccff.
bool __cdecl FindWindowByCaption(const cIGZString *caption, cIGZWin *root, cIGZWin **outWindow)
{
    WindowSearchContext ctx;
    ctx.mCaption = *caption;
    ctx.mOutWindow = outWindow;
    return root->VisitChildren(cIGZWin::kIid, &FindWindowByCaptionVisitor, &ctx);
}

// 0x73cfde.
bool __cdecl CollectWindowsByIdVisitor(cIGZWin *, uint32_t, void *child, void *context)
{
    auto *win = static_cast<cIGZWin *>(child);
    auto *ctx = static_cast<WindowSearchContext *>(context);

    if (win != nullptr && win->IsVisible()) {
        if (win->GetID() == ctx->mTargetId) {
            ctx->mMatches.push_back(win);
        } else if (!ctx->mDirectChildrenOnly) {
            win->VisitChildren(cIGZWin::kIid, &CollectWindowsByIdVisitor, ctx);
        }
    }
    return true;
}

// 0x73cdc4.
bool __cdecl FindWindowByIdPath(const std::list<uint32_t> *idPath, cIGZWin *root, uint32_t iid, void **out,
                                bool checkRoot)
{
    if (idPath->empty()) return false;

    std::list<uint32_t> remaining(*idPath);
    const uint32_t targetId = remaining.front();
    remaining.pop_front();
    const bool isLast = remaining.empty();

    if (checkRoot && root->GetID() == targetId) {
        if (isLast) return root->QueryInterface(iid, out);
        return FindWindowByIdPath(&remaining, root, iid, out, false);
    }

    WindowSearchContext ctx;
    ctx.mTargetId = targetId;
    ctx.mDirectChildrenOnly = true;
    root->VisitChildren(cIGZWin::kIid, &CollectWindowsByIdVisitor, &ctx);
    if (ctx.mMatches.empty()) {
        ctx.mDirectChildrenOnly = false;
        root->VisitChildren(cIGZWin::kIid, &CollectWindowsByIdVisitor, &ctx);
    }

    bool found = false;
    for (cIGZWin *match : ctx.mMatches) {
        if (isLast && match->GetID() == targetId) {
            found = match->QueryInterface(iid, out);
        } else {
            found = FindWindowByIdPath(&remaining, match, iid, out, false);
        }
        if (found) break;
    }
    return found;
}

// 0x73e620.
cTSUICommandTargetWindow::cTSUICommandTargetWindow() = default;

// 0x73e668 (deleting 0x73e6b2).
cTSUICommandTargetWindow::~cTSUICommandTargetWindow() noexcept = default;

// 0x73ed25.
cITSUICommandTargetWindow *__cdecl cTSUICommandTargetWindow::Create()
{
    return new cTSUICommandTargetWindow();
}

// 0x73f19d.
bool cTSUICommandTargetWindow::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUICommandTargetWindow::kIID) {
        *out = static_cast<cITSUICommandTargetWindow *>(this);
        AddRef();
        return true;
    }
    return cTSUICommandTarget::QueryInterface(riid, out);
}

// 0x73e923.
void cTSUICommandTargetWindow::ExecuteCommand(cITSUICommand *command)
{
    if (command != nullptr && mWindow) {
        ScopedWinMgrQuery winMgrQuery;
        ifaces::cIGZWinMgr *winMgr = winMgrQuery.Get();
        if (winMgr == nullptr || !winMgr->IsWindowRegistered(mWindow.Get()) || !mWindow->IsVisible()) {
            mWindow = nullptr;
        } else {
            const uint32_t cmdId = command->GetCommandId();
            switch (cmdId) {
            case kCmdMouseEnter: {
                if (cIGZWin *target = ResolveCommandWindow(mWindow.Get(), winMgr, command)) {
                    SendWindowMessageValues(As<ifaces::cIGZWin>(target), WindowMessage::kMouseEnter, 0, 0, 0);
                }
                return;
            }
            case kCmdMouseExit: {
                if (cIGZWin *target = ResolveCommandWindow(mWindow.Get(), winMgr, command)) {
                    SendWindowMessageValues(As<ifaces::cIGZWin>(target), WindowMessage::kMouseExit, 0, 0, 0);
                }
                return;
            }
            case kCmdMouseDownLeft:
            case kCmdMouseDownRight:
            case kCmdMouseUpLeft:
            case kCmdMouseUpRight: {
                if (cIGZWin *target = ResolveCommandWindow(mWindow.Get(), winMgr, command)) {
                    uint32_t msgId = WindowMessage::kMouseDown;
                    if (cmdId == kCmdMouseDownRight) msgId = WindowMessage::kMouseDownR;
                    else if (cmdId == kCmdMouseUpLeft) msgId = WindowMessage::kMouseUp;
                    else if (cmdId == kCmdMouseUpRight) msgId = WindowMessage::kMouseUpR;

                    const int32_t y = target->GetHeight() / 2;
                    const int32_t x = target->GetWidth() / 2;
                    SendWindowMessageValues(As<ifaces::cIGZWin>(target), msgId, x, y, 0);
                }
                return;
            }
            case kCmdButtonClick: {
                const uint32_t buttonId = command->GetParam1();
                if (!SendWindowMessageValues(As<ifaces::cIGZWin>(mWindow.Get()), WindowMessage::kCommand,
                                             kCommandButtonClick, static_cast<int32_t>(buttonId), 1)) {
                    // Repo convention (cGZWinGenTitleBar.size.cpp:370): mWindow user data holds a cIGZWin * notify target.
                    cIGZWin *notifyTarget = std::bit_cast<cIGZWin *>(mWindow->GetUserData());
                    if (notifyTarget != nullptr) {
                        // Mirrors 0x73e923 calling GetParam1() a second time on the fallback path.
                        const uint32_t retryButtonId = command->GetParam1();
                        SendWindowMessageValues(As<ifaces::cIGZWin>(notifyTarget), WindowMessage::kCommand,
                                                kCommandButtonClick, static_cast<int32_t>(retryButtonId), 1);
                    }
                }
                return;
            }
            case kCmdSetText: {
                cRZAutoRefCount<cIGZWinTextEdit> textEdit;
                if (command->GetTargetObject() != nullptr) {
                    // Trusted cast matching 0x73e923: kCmdSetText commands store a cIGZWinTextEdit * in mTargetObject.
                    textEdit = static_cast<cIGZWinTextEdit *>(command->GetTargetObject());
                }
                if (!textEdit) {
                    mWindow->GetChildInterfaceRecursive(command->GetParam1(), cIGZWinTextEdit::kIID,
                                                        textEdit.AsPPVoid());
                }
                if (textEdit) {
                    textEdit->SetText(command->GetStringParam(), true);
                }
                return;
            }
            default:
                break;
            }
        }
    }
    cTSUICommandTarget::ExecuteCommand(command);
}

// 0x73e701.
cITSUICommand *cTSUICommandTargetWindow::CreateClickCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                                            const cIGZString &name, const cIGZString &description)
{
    cITSUICommand *cmd = cTSUICommandTarget::CreateCommand(commandId, param1, targetObject, name, description);
    if (cmd != nullptr) {
        constexpr uint32_t kClickSubDelay = 5;
        cmd->CreateSubCommand(kCmdMouseEnter, param1, targetObject, kClickSubDelay, cRZString("Mouse Enter"),
                              cRZString("Mouse Enter"));
        cmd->CreateSubCommand(kCmdMouseDownLeft, param1, targetObject, kClickSubDelay, cRZString("Mouse Down Left"),
                              cRZString("Mouse Down Left"));
        cmd->CreateSubCommand(kCmdMouseUpLeft, param1, targetObject, kClickSubDelay, cRZString("Mouse Up Left"),
                              cRZString("Mouse Up Left"));
        cmd->CreateSubCommand(kCmdMouseExit, param1, targetObject, kClickSubDelay, cRZString("Mouse Exit"),
                              cRZString("Mouse Exit"));
    }
    return cmd;
}

// 0x73f1ea.
cITSUICommand *cTSUICommandTargetWindow::CreateCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                                       const cIGZString &name, const cIGZString &description)
{
    if (commandId == kCmdClickWindow) {
        return CreateClickCommand(commandId, param1, targetObject, name, description);
    }
    return cTSUICommandTarget::CreateCommand(commandId, param1, targetObject, name, description);
}

// 0x73ed68.
cITSUICommand *cTSUICommandTargetWindow::FindCommand(const cIGZString &name)
{
    if (!mResolveWindowCommands) {
        return cTSUICommandTarget::FindCommand(name);
    }
    if (!mWindow) return nullptr;

    cRZAutoRefCount<cIGZWin> foundWin;
    cRZString query(name);

    if (query.StartsWith("0x", 2, true)) {
        std::list<uint32_t> idPath;
        cRZString remaining(query, 0, 0xffffffffu);
        while (!remaining.mString.empty()) {
            cRZString token;
            rzini::SplitOff(remaining, ";", token);
            if (token.mString.empty()) {
                token.mString.assign(remaining.mString);
                remaining.Erase(0, 0xffffffffu);
            }
            idPath.push_back(hexparse::ParseHex32(token.ToChar()));
        }

        cRZAutoRefCount<cIGZWin> candidate;
        if (FindWindowByIdPath(&idPath, mWindow.Get(), cIGZWin::kIid, candidate.AsPPVoid(), true)) {
            foundWin = candidate;
        } else {
            cRZAutoRefCount<cIGZWin> mainCandidate;
            cIGZWin *mainWin = As<cIGZWin>(mWindow->GetMainWindow());
            if (FindWindowByIdPath(&idPath, mainWin, cIGZWin::kIid, mainCandidate.AsPPVoid(), true)) {
                if (mainCandidate.Get() == mWindow.Get() ||
                    mainCandidate->IsDescendantOf(As<ifaces::cIGZWin>(mWindow.Get()))) {
                    foundWin = mainCandidate;
                }
            }
        }
    } else if (mWindow->GetCaption()->IsEqual(name, true)) {
        foundWin = mWindow;
    } else {
        FindWindowByCaption(&name, mWindow.Get(), foundWin.AsOut());
    }

    if (!foundWin) {
        if (std::strcmp(name.ToChar(), "String") == 0) {
            cRZAutoRefCount<cIGZWinTextEdit> textEdit;
            if (mWindow->QueryInterface(cIGZWinTextEdit::kIID, textEdit.AsPPVoid())) {
                foundWin = mWindow;
                cRZString caption("String");
                mWindow->SetCaption(&caption);
            }
        }
        if (!foundWin) return nullptr;
    }

    cRZAutoRefCount<cIGZWinTextEdit> textEdit;
    if (foundWin->QueryInterface(cIGZWinTextEdit::kIID, textEdit.AsPPVoid())) {
        // Mirrors 0x73ed68: calls GetCaption() twice (description, then name) before GetID().
        cIGZString *desc = foundWin->GetCaption();
        cIGZString *cmdName = foundWin->GetCaption();
        const uint32_t winId = foundWin->GetID();
        return CreateCommand(kCmdSetText, winId, textEdit.Get(), *cmdName, *desc);
    }

    // Mirrors 0x73ed68: non-TextEdit branch queries cIGZWinBtn::kIID (deliberate observable QI+Release) and invokes
    // CreateClickCommand whether or not the QI succeeds, calling GetCaption() twice before GetID().
    cRZAutoRefCount<cIGZUnknown> btn;
    (void)foundWin->QueryInterface(cIGZWinBtn::kIID, btn.AsPPVoid());
    cIGZString *desc = foundWin->GetCaption();
    cIGZString *cmdName = foundWin->GetCaption();
    const uint32_t winId = foundWin->GetID();
    return CreateClickCommand(kCmdClickWindow, winId, foundWin.Get(), *cmdName, *desc);
}

// 0x73e6d9.
cITSUICommandTarget *cTSUICommandTargetWindow::AsCommandTarget()
{
    return static_cast<cITSUICommandTarget *>(this);
}

// 0x73e6e5.
bool cTSUICommandTargetWindow::SetWindow(cIGZWin *window, bool resolveWindowCommands)
{
    mWindow = window;
    mResolveWindowCommands = resolveWindowCommands;
    return true;
}
