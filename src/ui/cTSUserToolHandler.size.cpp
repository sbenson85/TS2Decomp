// cTSUserToolHandler (src/ui/cTSUserToolHandler.h).
#include "ui/cTSUserToolHandler.h"

#include "game/import_slots.h"
#include "game/vtable.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cRZKeyboard.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr

#define NOMINMAX
#include <windows.h>

namespace {

// The game's messages the tools are told of (0x76b963 lists them), by the buy and build tools' use and the
// accelerators: rotate, stop rotating, delete, cancel, next slot, quarter tiles, smaller octagon; the rest follow.
constexpr uint32_t kToolMessages[] = {
    0xacb3a629, 0x2fe3c0ce, 0xecb3fb43, 0x8ca297e2, 0x7075d7eb, 0xb1265ef3, 0x51462721,
    0x9146274c, 0x314798ac, 0x714798ee, 0x918c559d, 0x751487e9, 0x751487f5,
};

constexpr uint32_t kMouseUpM = 0xc;                    // the middle button, as kMouseUp
constexpr uint32_t kDrawMessage = 0x16;                // the window draws
constexpr uint32_t kRefreshPointerMessage = 0x4d116b43; // the tools look at what is under the pointer again
constexpr uint32_t kButtonCount = 3;                    // the bits kLeftButtonKey, kRightButtonKey and kMiddleButtonKey

bool IsButtonDown(int virtualKey)
{
    return (ImportSlot<decltype(&::GetKeyState), &ts2_rva_d9a5a4>()(virtualKey) & 0x8000) != 0;
}

bool IsModifier(int32_t virtualKey)
{
    return virtualKey == VK_SHIFT || virtualKey == VK_CONTROL || virtualKey == VK_MENU;
}

void SetToolActive(cITSUserTool *tool, bool active)
{
    if (tool) tool->SetActive(active);
}

// The pointer's place in `window`.
struct PointerPosition {
    int32_t x = 0, y = 0;
    explicit PointerPosition(cIGZUnknown *window)
    {
        As<cIGZWinMgr>(GetCachedWinMgr())->GetCursorPosIn(window, &x, &y);
    }
};

} // namespace

cTSUserToolHandler::cTSUserToolHandler()
{
    for (const uint32_t id : kToolMessages) mMessageIds.insert(id);
}

cTSUserToolHandler::~cTSUserToolHandler() {}

bool cTSUserToolHandler::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cITSUserToolHandler::kIid) {
        *out = nullptr;
        return false;
    }
    *out = static_cast<cITSUserToolHandler *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSUserToolHandler::Start(cIGZUnknown *window)
{
    if (!mStarted) {
        mStarted = true;
        mMessageIds.AddNotifications(this, nullptr);
    }
    for (const auto &[key, entry] : mTools) mRemovedTools.push_back(entry.mTool.Get());
    DropRemovedTools();
    mWindow = window;
    return true;
}

bool cTSUserToolHandler::Stop()
{
    if (mStarted) {
        mCurrentTool = nullptr;
        mAlwaysTool = nullptr;
        mStarted = false;
        for (const auto &[key, entry] : mTools) entry.mTool->Shutdown();
        mTools.clear();
        for (const QueuedMessage &queued : mMessages) queued.mMessage->Release();
        mMessages.clear();
        mRemovedTools.clear();
        mMessageIds.RemoveNotifications(this, nullptr);
    }
    mWindow = nullptr;
    return true;
}

bool cTSUserToolHandler::DoWinMessage(const WindowMessage *message)
{
    if (!mWindow) return false;
    bool handled = false;
    mInWinMessage = true;
    switch (message->id) {
    case WindowMessage::kKeyDown:
    case WindowMessage::kKeyUp:
        if (IsModifier(message->param1) && mButtons == 0) ChooseTools();
        handled = GiveKeyEvent(mButtons, message->id == WindowMessage::kKeyDown ? kKeyPressed : kKeyReleased,
                               static_cast<uint32_t>(message->param1));
        ChooseTools();
        break;
    case WindowMessage::kMouseDown: PressButton(kLeftButtonKey, message); break;
    case WindowMessage::kMouseDownR: PressButton(kRightButtonKey, message); break;
    case WindowMessage::kMouseDownM: PressButton(kMiddleButtonKey, message); break;
    case WindowMessage::kMouseUp: ReleaseButton(kLeftButtonKey, message); break;
    case WindowMessage::kMouseUpR: ReleaseButton(kRightButtonKey, message); break;
    case kMouseUpM: ReleaseButton(kMiddleButtonKey, message); break;
    case WindowMessage::kMouseMove: {
        // A button may have gone down or up where the window did not see it.
        const uint32_t down = GetButtonKeys();
        for (uint32_t bit = 0; bit < kButtonCount; ++bit) {
            const uint32_t button = 1u << bit;
            if ((mButtons & button) != 0 && (down & button) == 0) ReleaseButton(button, message);
            else if ((mButtons & button) == 0 && (down & button) != 0) PressButton(button, message);
        }
        QueueMouseEventPerButton(kMouseMoved, static_cast<int16_t>(message->param1), static_cast<int16_t>(message->param2));
        break;
    }
    case WindowMessage::kMouseEnter: QueueMouseEventPerButton(kMouseEntered, 0, 0); break;
    case WindowMessage::kMouseExit: QueueMouseEventPerButton(kMouseLeft, 0, 0); break;
    case kDrawMessage: {
        ChooseTools();
        const PointerPosition pointer(mWindow);
        GiveMouseEventPerButton(kFrame, static_cast<int16_t>(pointer.x), static_cast<int16_t>(pointer.y));
        break;
    }
    case kRefreshPointerMessage: {
        const PointerPosition pointer(mWindow);
        QueueMouseEventPerButton(kPointerRefresh, static_cast<int16_t>(pointer.x), static_cast<int16_t>(pointer.y));
        break;
    }
    default: break;
    }
    mInWinMessage = false;
    DropRemovedTools();
    return handled;
}

bool cTSUserToolHandler::DoMessage(void *message)
{
    auto *const queued = static_cast<cIGZUnknown *>(message);
    queued->AddRef();
    mMessages.push_back({GetModifierKeys(), queued});
    return true;
}

// ---- the keys --------------------------------------------------------------------------------------------------------

uint32_t cTSUserToolHandler::GetModifierKeys()
{
    uint32_t keys = cRZKeyboard::AsyncKeyDown(cRZKeyboard::kShift) ? kShiftKey : 0;
    if (cRZKeyboard::AsyncKeyDown(cRZKeyboard::kControl)) keys |= kControlKey;
    if (cRZKeyboard::AsyncKeyDown(cRZKeyboard::kMenu)) keys |= kAltKey;
    constexpr uint32_t kShiftAndControl = kShiftKey | kControlKey;
    return (keys & kShiftAndControl) == kShiftAndControl ? kShiftAndControl : keys;
}

uint32_t cTSUserToolHandler::GetButtonKeys()
{
    uint32_t keys = IsButtonDown(VK_LBUTTON) ? kLeftButtonKey : 0;
    if (IsButtonDown(VK_MBUTTON)) keys |= kMiddleButtonKey;
    if (IsButtonDown(VK_RBUTTON)) keys |= kRightButtonKey;
    return keys;
}

void cTSUserToolHandler::PressButton(uint32_t button, const WindowMessage *message)
{
    if ((mButtons & button) != 0) return;
    mButtons |= button;
    QueueMouseEvent(kButtonPressed, GetModifierKeys() | button, static_cast<int16_t>(message->param1),
                    static_cast<int16_t>(message->param2));
    ChooseTools();
}

void cTSUserToolHandler::ReleaseButton(uint32_t button, const WindowMessage *message)
{
    if ((mButtons & button) == 0) return;
    QueueMouseEvent(kButtonReleased, GetModifierKeys() | button, static_cast<int16_t>(message->param1),
                    static_cast<int16_t>(message->param2));
    mButtons ^= button;
    ChooseTools();
}

// ---- the tools -------------------------------------------------------------------------------------------------------

bool cTSUserToolHandler::RegisterTool(uint32_t key, uint32_t toolClass, cIGZUnknown *argument, uint32_t view)
{
    if (!mWindow || !mStarted) return false;
    cRZAutoRefCount<cITSUserTool> tool;
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(toolClass, cITSUserTool::kIid, tool.AsPPVoid())) == 0) return false;
    if (!tool->SetSceneGraphWin(mWindow) || !tool->Init(ToolWord(argument))) return false;

    // The active tools stay alive until ChooseTools has replaced them.
    const cRZAutoRefCount<cITSUserTool> current(mCurrentTool), always(mAlwaysTool);
    {
        ToolEntry entry;
        entry.mTool = tool;
        entry.mView = view;
        mTools[key] = entry;
    }
    ChooseTools();
    return true;
}

bool cTSUserToolHandler::SetToolView(uint32_t key, uint32_t otherKey, uint32_t view)
{
    if (!mWindow || !mStarted) return false;
    const auto found = mTools.find(key);
    if (found == mTools.end()) return false;
    const cRZAutoRefCount<cITSUserTool> current(mCurrentTool), always(mAlwaysTool);
    mTools[otherKey].mTool = found->second.mTool;
    mTools[otherKey].mView = view != 0 ? view : found->second.mView;
    ChooseTools();
    return true;
}

bool cTSUserToolHandler::UnregisterTool(uint32_t key, uint32_t toolClass)
{
    const auto found = mTools.find(key);
    if (found == mTools.end()) return false;
    cITSUserTool *const tool = found->second.mTool.Get();
    if (toolClass != 0 && tool->UnidentifiedSlot15() != toolClass) return false;
    if (mInWinMessage) {
        mRemovedTools.push_back(tool);
        return true;
    }
    if (mCurrentTool == tool) {
        tool->SetActive(false);
        mCurrentTool = nullptr;
    }
    if (mAlwaysTool == tool) {
        tool->SetActive(false);
        mAlwaysTool = nullptr;
    }
    tool->Shutdown();
    mTools.erase(key); // looked up again: shutting down may have changed the map
    return true;
}

void cTSUserToolHandler::DropRemovedTools()
{
    bool &dropping = ts2_rva_10de924;
    if (dropping) return;
    dropping = true;
    for (cITSUserTool *const removed : mRemovedTools) {
        for (auto entry = mTools.begin(); entry != mTools.end(); ++entry) {
            const cRZAutoRefCount<cITSUserTool> tool(entry->second.mTool);
            if (tool.Get() != removed) continue;
            if (mCurrentTool == removed) {
                mCurrentTool->SetActive(false);
                mCurrentTool = nullptr;
            }
            if (mAlwaysTool == removed) {
                mAlwaysTool->SetActive(false);
                mAlwaysTool = nullptr;
            }
            mTools.erase(entry);
            tool->Shutdown();
            break; // each time a tool was removed takes it off one key
        }
    }
    mRemovedTools.clear();
    dropping = false;
}

cTSUserToolHandler::ToolEntry *cTSUserToolHandler::FindEntry(uint32_t key)
{
    const auto found = mTools.find(key);
    return found != mTools.end() ? &found->second : nullptr;
}

cITSUserTool *cTSUserToolHandler::FindTool(uint32_t key, uint32_t *view)
{
    for (const uint32_t button : {uint32_t{kLeftButtonKey}, uint32_t{kRightButtonKey}, uint32_t{kMiddleButtonKey}, 0u}) {
        if (const ToolEntry *const entry = FindEntry(key | button)) {
            *view = entry->mView;
            return entry->mTool.Get();
        }
    }
    return nullptr;
}

void cTSUserToolHandler::ChooseTools()
{
    const uint32_t keys = GetModifierKeys();
    uint32_t view = 0;
    cITSUserTool *const current = FindTool(keys, &view);
    if (current != mCurrentTool) {
        SetToolActive(mCurrentTool, false);
        mCurrentTool = current;
        SetToolActive(current, true);
        mCurrentView = 0;
    }
    if (mCurrentTool && mCurrentView != view) {
        mCurrentView = view;
        mCurrentTool->UnidentifiedSlot11(view);
    }
    cITSUserTool *const always = FindTool(keys | kAlwaysKey, &view);
    if (always != mAlwaysTool) {
        SetToolActive(mAlwaysTool, false);
        mAlwaysTool = always;
        SetToolActive(always, true);
    }
}

void cTSUserToolHandler::UpdateCurrentTool()
{
    if (mCurrentTool) mCurrentTool->UnidentifiedSlot12();
}

// ---- the events ------------------------------------------------------------------------------------------------------

template <class Event> bool cTSUserToolHandler::GiveToTools(uint32_t key, Event event)
{
    bool handled = false;
    for (const uint32_t toolKey : {key, key | kAlwaysKey}) {
        const auto found = mTools.find(toolKey);
        if (found == mTools.end()) continue;
        const cRZAutoRefCount<cITSUserTool> tool(found->second.mTool);
        // Slot 14 is true once the tool has finished its work.
        if (!tool->UnidentifiedSlot14() && static_cast<uint8_t>(event(tool.Get(), handled)) != 0) handled = true;
        if (tool->UnidentifiedSlot14()) mRemovedTools.push_front(tool.Get());
    }
    return handled;
}

bool cTSUserToolHandler::GiveMessage(uint32_t key, cIGZUnknown *message)
{
    return GiveToTools(key, [message](cITSUserTool *tool, bool handled) {
        return TellTool(tool, message, handled);
    });
}

uint32_t cTSUserToolHandler::ToolWord(cIGZUnknown *object) { return reinterpret_cast<uint32_t>(object); }

bool cTSUserToolHandler::TellTool(cITSUserTool *tool, cIGZUnknown *message, bool handled)
{
    return static_cast<uint8_t>(tool->UnidentifiedSlot10(ToolWord(message), handled)) != 0; // the answer is in al
}

bool cTSUserToolHandler::GiveKeyEvent(uint32_t key, uint32_t type, uint32_t virtualKey)
{
    return GiveToTools(key, [=](cITSUserTool *tool, bool handled) { return tool->OnKeyEvent(key, type, virtualKey, handled); });
}

bool cTSUserToolHandler::GiveMouseEvent(uint32_t key, uint32_t type, const int32_t *position)
{
    return GiveToTools(key, [=](cITSUserTool *tool, bool handled) { return tool->OnMouseEvent(key, type, position, handled); });
}

void cTSUserToolHandler::GiveMouseEventPerButton(uint32_t type, int16_t x, int16_t y)
{
    const int32_t position[2] = {x, y};
    if (mButtons == 0) GiveMouseEvent(GetModifierKeys(), type, position);
    for (uint32_t bit = 0; bit < kButtonCount; ++bit) {
        const uint32_t button = 1u << bit;
        if ((mButtons & button) != 0) GiveMouseEvent(GetModifierKeys() | button, type, position);
    }
}

void cTSUserToolHandler::QueueMouseEventPerButton(uint32_t type, int16_t x, int16_t y)
{
    if (mButtons == 0) QueueMouseEvent(type, GetModifierKeys(), x, y);
    for (uint32_t bit = 0; bit < kButtonCount; ++bit) {
        const uint32_t button = 1u << bit;
        if ((mButtons & button) != 0) QueueMouseEvent(type, GetModifierKeys() | button, x, y);
    }
}

void cTSUserToolHandler::QueueMouseEvent(uint32_t type, uint32_t key, int16_t x, int16_t y)
{
    MouseEvent event{type, key, {x, y}};
    ServiceQueryHolder windowManager{};
    windowManager.QueryWithIdsA();
    if (windowManager.mObject)
        As<cIGZWinMgr>(windowManager.mObject)->ScaleUp(&event.mPosition[0], &event.mPosition[1]);
    // Only the last of a run of moves counts.
    if (type == kMouseMoved && !mMouseEvents.empty() && mMouseEvents.back().mType == kMouseMoved) mMouseEvents.pop_back();
    mMouseEvents.push_back(event);
    windowManager.ReleaseObject();
}

void cTSUserToolHandler::DispatchMouseEvents()
{
    while (!mMouseEvents.empty()) {
        const MouseEvent event = mMouseEvents.front();
        mMouseEvents.pop_front();
        GiveMouseEvent(event.mKey, event.mType, event.mPosition);
    }
}

void cTSUserToolHandler::DispatchMessages()
{
    while (!mMessages.empty()) {
        const QueuedMessage queued = mMessages.front();
        mMessages.pop_front();
        GiveMessage(queued.mKey, queued.mMessage);
        queued.mMessage->Release();
    }
}

void cTSUserToolHandler::DispatchQueued()
{
    DispatchMouseEvents();
    DispatchMessages();
    const cRZAutoRefCount<cITSUserTool> current(mCurrentTool);
    if (current) current->UnidentifiedSlot13();
}
