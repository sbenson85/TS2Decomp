// cTSUIWinHandler, cTSUITabGroup and the UI's wait cursors (src/ui/cTSUIWinHandler.h).
#include "ui/cTSUIWinHandler.h"

#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ts/cTSSimSystem.h"

#include <algorithm>
#include <new>

#pragma comment(linker, "/alternatename:_cTSUIWinHandler_Constructor=??0cTSUIWinHandler@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIWinHandler_Destructor=??1cTSUIWinHandler@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUITabGroup_Constructor=??0cTSUITabGroup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUITabGroup_Destructor=??1cTSUITabGroup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIWaitCursor_Constructor=??0cTSUIWaitCursor@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIWaitCursor_Destructor=??1cTSUIWaitCursor@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIWinHandler_vftable=??_7cTSUIWinHandler@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIWinHandler_face_vftable=??_7cTSUIWinHandler@@6BcITSUIWinHandler@@@")

namespace {

ifaces::cIGZWinMgr *WindowManager() { return static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr()); }

cIGZCursorManager *CursorsOf(ifaces::cIGZWinMgr *manager)
{
    return static_cast<cIGZCursorManager *>(manager->GetCursorManager());
}

cIGZCursorManager *FindCursorManager()
{
    ifaces::cIGZWinMgr *const manager = WindowManager();
    return manager ? CursorsOf(manager) : nullptr;
}

} // namespace

void ShowUICursor(uint32_t cursorId) { CursorsOf(WindowManager())->GetCursor(cursorId)->SetCursor(true); }

cTSUIWaitCursor::cTSUIWaitCursor()
{
    if (cIGZCursorManager *const cursors = FindCursorManager()) cursors->PushAutoCursor(cRZCursorManager::kWait);
}

cTSUIWaitCursor::~cTSUIWaitCursor() noexcept
{
    if (cIGZCursorManager *const cursors = FindCursorManager()) cursors->PopAutoCursor();
}

// ---- cTSUITabGroup ---------------------------------------------------------------------------------------------------

cTSUITabGroup::cTSUITabGroup() {}

cTSUITabGroup::~cTSUITabGroup() noexcept { Shutdown(); }

void cTSUITabGroup::Init(ifaces::cIGZWin *window, cGZWin *handler, uint32_t baseId, uint32_t count, uint32_t selectedId)
{
    Reset();
    mWindow.Assign(window);
    mHandler.Assign(handler);
    mTabCount = count;
    mBaseId = baseId;
    for (uint32_t i = 0; i < mTabCount; ++i) {
        const uint32_t id = mBaseId | i;
        auto *const child = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(id));
        if (!child) continue;
        As<cITSUIHandledWindow>(child)->SetHandler(handler);
        Tab tab;
        child->QueryInterface(cIGZWinBtn::kIID, tab.mButton.AsPPVoid());
        mTabs.emplace(id, tab);
    }
    Select(selectedId, true, false);
}

void cTSUITabGroup::Reset()
{
    mSelected = 0;
    mBaseId = 0;
    mTabCount = 0;
    mIsSwitching = false;
    mTabs.clear();
    mEnterHandlers.clear();
    mLeaveHandlers.clear();
}

void cTSUITabGroup::Shutdown()
{
    Reset();
    mHandler.Assign(nullptr);
    mWindow.Assign(nullptr);
}

bool cTSUITabGroup::Select(uint32_t id, bool clicked, bool runHandlers)
{
    bool isOurs = false;
    for (uint32_t i = 0; i < mTabCount && !isOurs; ++i) isOurs = (mBaseId | i) == id;
    if (!isOurs) return false;

    // Not a change: at most the selected button is turned back on.
    if (!runHandlers && (!clicked || id == mSelected)) {
        const auto tab = mTabs.find(id);
        if (tab != mTabs.end() && !clicked && id == mSelected && !tab->second.mButton->IsOn()) tab->second.mButton->SetOn();
        return true;
    }

    const uint32_t oldId = mSelected;
    mSelected = id;
    uint32_t turnedOffId = 0;
    if (oldId != id) {
        const auto oldTab = mTabs.find(oldId);
        if (oldTab != mTabs.end()) {
            const cRZAutoRefCount<cIGZWinBtn> button = oldTab->second.mButton;
            if (button && button->IsOn()) {
                button->SetOff();
                turnedOffId = button->GetButtonID();
            }
        }
    }
    const auto tab = mTabs.find(id);
    if (tab != mTabs.end() && id != turnedOffId) {
        cIGZWinBtn *const button = tab->second.mButton.Get();
        if (button && !button->IsOn()) button->SetOn();
        if (runHandlers) SwitchTabs(id, turnedOffId);
    }
    return true;
}

void cTSUITabGroup::AddWindowToShow(uint32_t id, uint32_t windowId) { mTabs[id].mWindowsToShow.push_back(windowId); }
void cTSUITabGroup::AddWindowToHide(uint32_t id, uint32_t windowId) { mTabs[id].mWindowsToHide.push_back(windowId); }

void cTSUITabGroup::SwitchTabs(uint32_t id, uint32_t oldId)
{
    mIsSwitching = oldId != 0;
    LeaveTab(oldId);
    EnterTab(id);
    mIsSwitching = false;
}

void cTSUITabGroup::LeaveTab(uint32_t id)
{
    const auto handler = mLeaveHandlers.find(id);
    if (handler != mLeaveHandlers.end()) (mHandler.Get()->*handler->second)(id);
    HideTabWindows(id);
}

void cTSUITabGroup::EnterTab(uint32_t id)
{
    const auto handler = mEnterHandlers.find(id);
    if (handler != mEnterHandlers.end()) (mHandler.Get()->*handler->second)(id);
    ShowTabWindows(id);
}

void cTSUITabGroup::HideTabWindows(uint32_t id)
{
    const auto tab = mTabs.find(id);
    if (tab == mTabs.end()) return;
    for (const uint32_t windowId : tab->second.mWindowsToHide) {
        const cRZAutoRefCount<ifaces::cIGZWin> window(
            As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(windowId)));
        if (window && window->IsVisible()) window->Hide();
    }
}

void cTSUITabGroup::ShowTabWindows(uint32_t id)
{
    const auto tab = mTabs.find(id);
    if (tab == mTabs.end()) return;
    for (const uint32_t windowId : tab->second.mWindowsToShow) {
        const cRZAutoRefCount<ifaces::cIGZWin> window(
            As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(windowId)));
        if (window && !window->IsVisible()) window->SetVisible(true);
    }
}

// ---- cTSUIWinHandler -------------------------------------------------------------------------------------------------

cTSUIWinHandler::cTSUIWinHandler() {}

cTSUIWinHandler::~cTSUIWinHandler() noexcept {}

bool cTSUIWinHandler::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSUIWinHandler::kIid) return cGZWin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = static_cast<cITSUIWinHandler *>(this);
    AddRef();
    return true;
}

bool cTSUIWinHandler::DoMessage(cGZMessage *message)
{
    if (!IsActivated()) return false;
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == WindowMessage::kCommand) {
        const uint32_t controlId = static_cast<uint32_t>(command.param2);
        bool handled = false;
        if (command.param1 == kSliderChanged || command.param1 == kSliderReleased) {
            handled = HandleSlider(controlId, command.param1 == kSliderReleased);
        } else if (command.param1 == kButtonClicked) {
            ShowUICursor(cRZCursorManager::kWait);
            handled = HandleButton(controlId);
            for (auto group = mTabGroups.begin(); !handled && group != mTabGroups.end(); ++group) {
                const uint32_t baseId = (*group)->GetBaseId();
                if ((controlId & baseId) == baseId) handled = (*group)->Select(controlId, true, true);
            }
            ShowUICursor(cRZCursorManager::kArrow);
        }
        if (handled) return true;
    }
    return cGZWin::DoMessage(message);
}

bool cTSUIWinHandler::Activate() { return IsActivated() || cGZWin::Activate(); }

bool cTSUIWinHandler::Teardown()
{
    if (IsActivated()) {
        mButtonHandlers.clear();
        mSliderHandlers.clear();
        for (cTSUITabGroup *const group : mTabGroups) group->Shutdown();
        mTabGroups.clear();
    }
    return cGZWin::Teardown();
}

void cTSUIWinHandler::SetProperty(const char *key, const char *value) { mProperties.SetProperty(key, value); }

bool cTSUIWinHandler::HandleButton(uint32_t buttonId)
{
    const auto found = mButtonHandlers.find(buttonId);
    if (found == mButtonHandlers.end()) return false;
    const cTSUIButtonHandler handler = found->second; // it may drop itself from the map
    ShowUICursor(cRZCursorManager::kWait);
    (this->*handler)(buttonId);
    ShowUICursor(cRZCursorManager::kArrow);
    return true;
}

bool cTSUIWinHandler::HandleSlider(uint32_t sliderId, bool released)
{
    const auto found = mSliderHandlers.find(sliderId);
    if (found == mSliderHandlers.end()) return false;
    (this->*found->second)(sliderId, released);
    return true;
}

void cTSUIWinHandler::LoadProperties(uint32_t childId) { mProperties.LoadFromChild(this, childId); }

void cTSUIWinHandler::SetButtonHandler(uint32_t buttonId, cTSUIButtonHandler handler) { mButtonHandlers[buttonId] = handler; }

void cTSUIWinHandler::AddTabGroup(cTSUITabGroup *group)
{
    if (!group || std::find(mTabGroups.begin(), mTabGroups.end(), group) != mTabGroups.end()) return;
    mTabGroups.push_back(group);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

bool __fastcall cTSUIWinHandlerAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUIWinHandler::QueryInterface(riid, ppv);
}
bool __fastcall cTSUIWinHandlerAdapters::DoMessage(Self *self, void *, cGZMessage *message)
{
    return self->cTSUIWinHandler::DoMessage(message);
}
bool __fastcall cTSUIWinHandlerAdapters::Activate(Self *self) { return self->cTSUIWinHandler::Activate(); }
bool __fastcall cTSUIWinHandlerAdapters::Teardown(Self *self) { return self->cTSUIWinHandler::Teardown(); }
cTSUIWinHandler *__fastcall cTSUIWinHandlerAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSUIWinHandler::~cTSUIWinHandler();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
void __fastcall cTSUIWinHandlerAdapters::SetProperty(cITSUIWinHandler *face, void *, const char *key, const char *value)
{
    static_cast<Self *>(face)->cTSUIWinHandler::SetProperty(key, value);
}
bool __fastcall cTSUIWinHandlerAdapters::HandleButton(Self *self, void *, uint32_t buttonId)
{
    return self->HandleButton(buttonId);
}
bool __fastcall cTSUIWinHandlerAdapters::HandleSlider(Self *self, void *, uint32_t sliderId, bool released)
{
    return self->HandleSlider(sliderId, released);
}
void __fastcall cTSUIWinHandlerAdapters::LoadProperties(Self *self, void *, uint32_t childId)
{
    self->LoadProperties(childId);
}

void __fastcall cTSUIWinHandlerAdapters::SetButtonHandler(Self *self, void *, uint32_t buttonId, cTSUIButtonHandler handler)
{
    self->SetButtonHandler(buttonId, handler);
}
void __fastcall cTSUIWinHandlerAdapters::AddTabGroup(Self *self, void *, cTSUITabGroup *group) { self->AddTabGroup(group); }
void __fastcall cTSUITabGroupAdapters::Init(Self *self, void *, ifaces::cIGZWin *window, cGZWin *handler, uint32_t baseId,
                                            uint32_t count, uint32_t selectedId)
{
    self->Init(window, handler, baseId, count, selectedId);
}
void __fastcall cTSUITabGroupAdapters::Reset(Self *self) { self->Reset(); }
void __fastcall cTSUITabGroupAdapters::Shutdown(Self *self) { self->Shutdown(); }
bool __fastcall cTSUITabGroupAdapters::Select(Self *self, void *, uint32_t id, bool clicked, bool runHandlers)
{
    return self->Select(id, clicked, runHandlers);
}
void __fastcall cTSUITabGroupAdapters::AddWindowToShow(Self *self, void *, uint32_t id, uint32_t windowId)
{
    self->AddWindowToShow(id, windowId);
}
void __fastcall cTSUITabGroupAdapters::AddWindowToHide(Self *self, void *, uint32_t id, uint32_t windowId)
{
    self->AddWindowToHide(id, windowId);
}
void __fastcall cTSUITabGroupAdapters::SwitchTabs(Self *self, void *, uint32_t id, uint32_t oldId)
{
    self->SwitchTabs(id, oldId);
}
void __fastcall cTSUITabGroupAdapters::LeaveTab(Self *self, void *, uint32_t id) { self->LeaveTab(id); }
void __fastcall cTSUITabGroupAdapters::EnterTab(Self *self, void *, uint32_t id) { self->EnterTab(id); }
void __fastcall cTSUITabGroupAdapters::HideTabWindows(Self *self, void *, uint32_t id) { self->HideTabWindows(id); }
void __fastcall cTSUITabGroupAdapters::ShowTabWindows(Self *self, void *, uint32_t id) { self->ShowTabWindows(id); }
