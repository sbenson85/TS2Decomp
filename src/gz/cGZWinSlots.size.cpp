// cGZWin's slot bodies (all but slot 138, which is speed-built in cGZWinSlots.cpp): the manager's services,
// message dispatch, the child list, geometry, flags, drawing, colours, properties and message hooks. A call to
// another slot of this window goes through the window's vtable (Self()), so a derived window's override runs, as
// in the original.
#include "gz/cGZWin.h"
#include "gz/cGZFadeTmpWin.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZDrawContextEngine.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cRZCursor.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZVariant.h"

#include <algorithm>
#include <ctime>
#include <iterator>
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cIGZWinMessageFilter.h"

namespace {

ifaces::cIGZWin *AsWin(void *window)
{
    return static_cast<ifaces::cIGZWin *>(window);
}

// A window of the tree as the cGZWin it is: every window in a cGZWin tree is a cGZWin, its generated view the
// cIGZWin it derives from.
cGZWin *AsGZWin(ifaces::cIGZWin *window)
{
    return static_cast<cGZWin *>(As<cIGZWin>(window));
}

// The window's owner (+0x94, slot 146): a counted object (AddRef/Release) whose slot 14 is offered the key messages the window's
// handlers leave (slot 147).
// Slots 3-13 of the owner have no names to find. Nothing in the game sets an owner: SetOwner (0x932f51) has no call
// site, direct or through the vtable, so mOwner stays null in play and no owner class exists. Of slots 3-14 cGZWin
// calls only slot 14.
class cIGZWinOwner : public cIGZUnknown {
public:
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual bool HandleOwnedMessage(WindowMessage *message) = 0; // slot 14
};

// Asks `asked` for its face T (by T::kIid): whether it answered, the face (counted, or null) in `face`.
template <class T> bool QueryFace(cIGZUnknown *asked, T *&face)
{
    void *raw = nullptr;
    const bool answered = asked->QueryInterface(T::kIid, &raw);
    face = static_cast<T *>(raw);
    return answered;
}

// Rectangles are {left, top, right, bottom}.

// 0x5c69b3
bool IsEmptyRect(const int32_t *r)
{
    return !(r[0] < r[2] && r[1] < r[3]);
}

// 0x9309b0: `outer` holds all of `inner`.
bool RectContains(const int32_t *outer, const int32_t *inner)
{
    return outer[0] <= inner[0] && outer[2] >= inner[2] && outer[1] <= inner[1] && outer[3] >= inner[3];
}

// 0x930140: `r` grown to take in `other`.
void UnionRect(int32_t *r, const int32_t *other)
{
    r[0] = std::min(r[0], other[0]);
    r[1] = std::min(r[1], other[1]);
    r[2] = std::max(r[2], other[2]);
    r[3] = std::max(r[3], other[3]);
}

// 0x2144da
bool RectEquals(const int32_t *a, const int32_t *b)
{
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

void CopyRect(int32_t *to, const int32_t *from)
{
    to[0] = from[0];
    to[1] = from[1];
    to[2] = from[2];
    to[3] = from[3];
}

void OffsetRect(int32_t *r, int32_t dx, int32_t dy)
{
    r[0] += dx;
    r[2] += dx;
    r[1] += dy;
    r[3] += dy;
}

} // namespace

// ---- reference counting ----

// 0x932619 (30 bytes)
uint32_t cGZWin::Release()
{
    if (mRefCount > 1) return --mRefCount;
    ++mRefCount; // keeps the count above zero while the window deletes itself
    delete this;
    return 0;
}

// ---- the manager and its services ----

// 0x933fb1 (15 bytes)
bool cGZWin::AttachWinMgr(ifaces::cIGZWinMgr *winMgr)
{
    mWinMgr = winMgr;
    return winMgr != nullptr;
}

// 0x932f42 (15 bytes)
bool cGZWin::SetKeyboard(cIGZKeyboard *keyboard)
{
    mKeyboard = keyboard;
    return keyboard != nullptr;
}

// 0x93175b (8 bytes)
ifaces::cIGZWin *cGZWin::GetMainWindow()
{
    return AsWin(mWinMgr->GetMainWindow());
}

// 0x93061f (8 bytes)
bool cGZWin::DestroyWindow(ifaces::cIGZWin *window)
{
    return mWinMgr->DestroyWindow(window);
}

// 0x9317c4 (8 bytes)
ifaces::cIGZWin *cGZWin::WindowAtPoint(int32_t x, int32_t y)
{
    return AsWin(mWinMgr->WindowAtPoint(x, y));
}

// 0x931c2c (8 bytes)
bool cGZWin::IsWindowRegistered(ifaces::cIGZWin *window)
{
    return mWinMgr->IsWindowRegistered(window);
}

// 0x9321eb (21 bytes)
bool cGZWin::PostMessageStruct(ifaces::cIGZWin *target, WindowMessage *message)
{
    mWinMgr->PostWinMessageStruct(target, message);
    return true;
}

// 0x932200 (49 bytes): the five words as a message, posted through slot 169.
bool cGZWin::PostWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2,
                         uint32_t param3)
{
    WindowMessage posted{message, static_cast<int32_t>(param1), static_cast<int32_t>(param2), param3};
    return PostMessageStruct(target, &posted);
}

// 0x9328cd (49 bytes): the five words as a message, sent at once through slot 167.
bool cGZWin::SendWindowMessage(ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2,
                               uint32_t param3)
{
    WindowMessage sent{message, static_cast<int32_t>(param1), static_cast<int32_t>(param2), param3};
    return SendMessageStruct(target, &sent);
}

// 0x9328ab (34 bytes): delivered at once, to a registered window only.
bool cGZWin::SendMessageStruct(ifaces::cIGZWin *target, WindowMessage *message)
{
    return IsWindowRegistered(target) ? target->DoMessage(message) : false;
}

// 0x930f07 (18 bytes)
bool cGZWin::HasCapture()
{
    return AsWin(mWinMgr->GetCapture()) == Self();
}

// 0x930f61 (12 bytes)
bool cGZWin::ReleaseCapture()
{
    return mWinMgr->ReleaseCapture(this);
}

// 0x930f6d (12 bytes)
bool cGZWin::SetCapture()
{
    return mWinMgr->SetCapture(this);
}

// 0x931743 (11 bytes)
ifaces::cIGZWin *cGZWin::GetFocus()
{
    return AsWin(mWinMgr->GetFocus());
}

// 0x93169b (11 bytes)
cIGZCursorManager *cGZWin::GetCursorManager()
{
    return static_cast<cIGZCursorManager *>(mWinMgr->GetCursorManager());
}

// 0x932ee3 (15 bytes)
void cGZWin::TakeFocus()
{
    mWinMgr->SetFocus(this);
}

// 0x932ef2 (41 bytes)
bool cGZWin::SetFocusTo(ifaces::cIGZWin *window)
{
    bool registered = IsWindowRegistered(window);
    if (registered) mWinMgr->SetFocus(window);
    return registered;
}

// 0x930f19 (12 bytes): message 1's handler; the second word is not used.
bool cGZWin::DestroyFromMessage(ifaces::cIGZWin *window, uint32_t)
{
    return DestroyWindow(window);
}

// ---- messages ----

// 0x930c91: the message hooks first, then HandleMessage.
bool cGZWin::DoMessage(cGZMessage *message)
{
    WindowMessage *windowMessage = AsWindowMessage(message);
    if (CallMessageHooks(windowMessage)) return true;
    return HandleMessage(windowMessage);
}

// 0x93018f (20 bytes): offered to the owner, if there is one.
bool cGZWin::OwnerHandles(WindowMessage *message)
{
    return mOwner ? static_cast<cIGZWinOwner *>(mOwner)->HandleOwnedMessage(message) : false;
}

// 0x930a99 (461 bytes): the message to its handler slot by id; false for an id with no handler. A key the
// window's handler leaves goes to the owner.
bool cGZWin::HandleMessage(WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kDestroy:
        return DestroyFromMessage(AsWin(message->object), message->param2);
    case WindowMessage::kCommand:
        return OnCommand(message->param1, message->param2);
    case WindowMessage::kKeyChar:
        return OnKeyChar(static_cast<uint8_t>(message->param1));
    case WindowMessage::kKeyDown:
    case WindowMessage::kKeyUp: {
        bool handled = message->id == WindowMessage::kKeyDown ? OnKeyDown(message->param1, message->param2) : OnKeyUp(message->param1, message->param2);
        if (!mOwner || handled) return handled;
        return OwnerHandles(message);
    }
    case WindowMessage::kMouseDown:
        return OnMouseDown(message->MouseX(), message->MouseY(), message->Keys());
    case WindowMessage::kMouseDownR:
        return OnMouseDownR(message->MouseX(), message->MouseY(), message->Keys());
    case WindowMessage::kMouseUp:
        return OnMouseUp(message->MouseX(), message->MouseY(), message->Keys());
    case WindowMessage::kMouseUpR:
        return OnMouseUpR(message->MouseX(), message->MouseY(), message->Keys());
    case WindowMessage::kMouseMove:
        return OnMouseMove(message->MouseX(), message->MouseY(), message->Keys());
    case WindowMessage::kMouseWheel:
        return OnMouseWheel(message->param1, message->param2, message->Keys(), message->WheelDelta());
    case WindowMessage::kFocusLost:
        return OnFocusLost(AsWin(message->object));
    case WindowMessage::kFocusGained:
        return OnFocusGained(AsWin(message->object));
    case WindowMessage::kCaptureChanged:
        return OnCaptureChanged(AsWin(message->object), AsWin(message->object2));
    case WindowMessage::kMouseEnter:
        return OnMouseEnter(message->param1);
    case WindowMessage::kMouseExit:
        return OnMouseExit(message->param1);
    case WindowMessage::kTick:
        return OnTick(message->param1);
    default:
        return false;
    }
}

// 0x930f25 (28 bytes): a hidden window passes the focus on to its fallback (+0x5c, set by SetParent).
bool cGZWin::OnFocusGained(ifaces::cIGZWin *)
{
    if (!IsFlagSet(kFlagVisible)) SetFocusTo(FocusFallback());
    return false;
}

// 0x932462 (355 bytes): a mouse message (screen coordinates) to the frontmost visible child under the point
// that takes the mouse (an enabled one, except for a move), else to this window in its own coordinates. A
// button press brings the window to the front and takes the focus; a move updates the cursor.
bool cGZWin::RouteMouseMessage(WindowMessage *message)
{
    uint32_t id = message->id;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->IsVisible() && !child->IsFlagSet(kFlagIgnoresMouse) &&
            child->ContainsScreenPoint(message->param1, message->param2) && (id == WindowMessage::kMouseMove || child->IsEnabled())) {
            UnlockChildren(block);
            return child->RouteMouseMessage(message);
        }
    }
    UnlockChildren(block);
    if ((mFlags & kFlagIgnoresMouse) || !IsVisible()) return false;
    if (!IsEnabled()) {
        if (id != WindowMessage::kMouseMove) return false;
        ScreenToWindow(&message->param1, &message->param2);
    } else {
        if (id == WindowMessage::kMouseDown || id == WindowMessage::kMouseDownR || id == WindowMessage::kMouseDownM) {
            BringToFront();
            TakeFocus();
        }
        ScreenToWindow(&message->param1, &message->param2);
        if (id == WindowMessage::kMouseMove) UpdateCursor();
    }
    mWinMgr->SetMouseOverWindow(this);
    return DoMessage(AsTargetMessage(message));
}

// ---- children ----

// 0x933c35 (7 bytes)
cGZWin::ChildList *cGZWin::LockChildren()
{
    ++mChildren->lockCount;
    return mChildren;
}

// 0x933fea (61 bytes)
void cGZWin::UnlockChildren(ChildList *block)
{
    if (--block->lockCount != 0 || block == mChildren) return;
    for (ifaces::cIGZWin *window : block->windows) window->Release();
    delete block;
}

// 0x931252
uint32_t cGZWin::CountChildrenMatching(WindowFilter *filter)
{
    uint32_t count = 0;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows)
        if (filter->Matches(child)) ++count;
    UnlockChildren(block);
    return count;
}

// 0x9312aa
uint32_t cGZWin::CountChildrenWithID(uint32_t id)
{
    uint32_t count = 0;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows)
        if (child->GetID() == id) ++count;
    UnlockChildren(block);
    return count;
}

// 0x9312f7
uint32_t cGZWin::GetChildCount()
{
    return static_cast<uint32_t>(mChildren->windows.size());
}

// 0x931310: this window and its descendants.
uint32_t cGZWin::CountMatchingInTree(WindowFilter *filter)
{
    ChildList *block = LockChildren();
    uint32_t count = filter->Matches(Self()) ? 1 : 0;
    for (ifaces::cIGZWin *child : block->windows) count += child->CountMatchingInTree(filter);
    UnlockChildren(block);
    return count;
}

// 0x931370: this window and its descendants.
uint32_t cGZWin::CountWithIDInTree(uint32_t id)
{
    ChildList *block = LockChildren();
    uint32_t count = GetID() == id ? 1 : 0;
    for (ifaces::cIGZWin *child : block->windows) count += child->CountWithIDInTree(id);
    UnlockChildren(block);
    return count;
}

// 0x9313c7
uint32_t cGZWin::GetDescendantCount()
{
    ChildList *block = LockChildren();
    uint32_t count = static_cast<uint32_t>(block->windows.size());
    for (ifaces::cIGZWin *child : block->windows) count += child->GetDescendantCount();
    UnlockChildren(block);
    return count;
}

// 0x930676: asks the manager to destroy each child in turn (which removes it from the list); false if any
// could not be destroyed.
bool cGZWin::DestroyChildren()
{
    bool failed = false;
    for (;;) {
        ChildList *block = LockChildren();
        ifaces::cIGZWin *child = block->windows.empty() ? nullptr : block->windows.front();
        UnlockChildren(block);
        if (!child) break;
        if (!mWinMgr->DestroyWindow(child)) failed = true;
    }
    return !failed;
}

// 0x9306ba
bool cGZWin::HasChildWithID(uint32_t id)
{
    bool found = false;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->GetID() == id) {
            found = true;
            break;
        }
    }
    UnlockChildren(block);
    return found;
}

// 0x930704
bool cGZWin::HasChild(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child)) return false;
    ChildList *block = LockChildren();
    bool found = std::find(block->windows.begin(), block->windows.end(), child) != block->windows.end();
    UnlockChildren(block);
    return found;
}

// 0x931bbf
bool cGZWin::IsAncestorOf(ifaces::cIGZWin *window)
{
    bool found = false;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child == window || child->IsAncestorOf(window)) {
            found = true;
            break;
        }
    }
    UnlockChildren(block);
    return found;
}

// 0x9308de (27 bytes)
bool cGZWin::BringChildToFrontByID(uint32_t id)
{
    return BringChildToFront(GetChildWindowFromID(id));
}

// 0x9314f0
ifaces::cIGZWin *cGZWin::GetChildWindowFromID(uint32_t id)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->GetID() == id) {
            found = child;
            break;
        }
    }
    UnlockChildren(block);
    return found;
}

// 0x931546: depth first through the children, then this window.
ifaces::cIGZWin *cGZWin::GetChildWindowFromIDRecursive(uint32_t id)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        found = AsWin(child->GetChildWindowFromIDRecursive(id));
        if (found) break;
    }
    UnlockChildren(block);
    if (!found && GetID() == id) found = Self();
    return found;
}

// 0x931405
ifaces::cIGZWin *cGZWin::FindChild(WindowFilter *filter)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (filter->Matches(child)) {
            found = child;
            break;
        }
    }
    UnlockChildren(block);
    return found;
}

// 0x93162a: this window first, then depth first through the children.
ifaces::cIGZWin *cGZWin::FindInTree(WindowFilter *filter)
{
    if (filter->Matches(Self())) return Self();
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        found = AsWin(child->FindInTree(filter));
        if (found) break;
    }
    UnlockChildren(block);
    return found;
}

// 0x9311be (37 bytes)
bool cGZWin::GetMatchingChildInterface(WindowFilter *filter, uint32_t iid, void **out)
{
    ifaces::cIGZWin *child = AsWin(FindChild(filter));
    return child ? child->QueryInterface(iid, out) : false;
}

// 0x931208 (37 bytes)
bool cGZWin::GetMatchingInterfaceInTree(WindowFilter *filter, uint32_t iid, void **out)
{
    ifaces::cIGZWin *window = AsWin(FindInTree(filter));
    return window ? window->QueryInterface(iid, out) : false;
}

// 0x9315a7: the frontmost visible window under the point (screen coordinates), children before this one.
ifaces::cIGZWin *cGZWin::FindVisibleWindowAt(int32_t x, int32_t y)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->IsFlagSet(kFlagVisible)) {
            found = AsWin(child->FindVisibleWindowAt(x, y));
            if (found) break;
        }
    }
    UnlockChildren(block);
    if (!found && ContainsScreenPoint(x, y)) found = Self();
    return found;
}

// 0x931458: as FindVisibleWindowAt, skipping children with flag 0x200000 (which do not take the mouse).
ifaces::cIGZWin *cGZWin::FindActiveWindowAt(int32_t x, int32_t y)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->IsFlagSet(kFlagVisible) && !child->IsFlagSet(kFlagIgnoresMouse)) {
            found = AsWin(child->FindActiveWindowAt(x, y));
            if (found) break;
        }
    }
    UnlockChildren(block);
    if (!found && ContainsScreenPoint(x, y)) found = Self();
    return found;
}

// 0x9319f9: the first child whose key (slot 93) is the pair.
ifaces::cIGZWin *cGZWin::FindChildWithKey(uint32_t lo, uint32_t hi)
{
    ifaces::cIGZWin *found = nullptr;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->HasKey(lo, hi)) {
            found = child;
            break;
        }
    }
    UnlockChildren(block);
    return found;
}

// 0x933c3c (73 bytes): while a walk holds the list, a copy (each window counted again) becomes the list, and
// the walkers keep the old one.
cGZWin::ChildList *cGZWin::WritableChildren()
{
    if (mChildren->lockCount) {
        ChildList *copy = new ChildList{mChildren->windows, 0};
        for (ifaces::cIGZWin *window : copy->windows) window->AddRef();
        mChildren = copy;
    }
    return mChildren;
}

// 0x9334c2 (243 bytes; slot 19 jumps here): a registered window that is not yet a child goes at the front, once
// it takes this window as its parent and activates (undone if it cannot).
bool cGZWin::InsertChild(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child)) return false;
    ChildList *block = LockChildren();
    bool present = std::find(block->windows.begin(), block->windows.end(), child) != block->windows.end();
    UnlockChildren(block);
    if (present || !child->SetParent(this)) return false;
    if (!child->Activate()) {
        child->Teardown();
        child->SetParent(nullptr);
        return false;
    }
    WritableChildren()->windows.push_front(child);
    child->AddRef();
    child->UpdateScreenArea();
    child->SetActiveChain(child->IsFlagSet(kFlagOwnBuffer));
    child->UpdateClipInTree();
    if (child->IsFlagSet(kFlagDrawsItself)) MarkTreeDirty(mParent);
    return true;
}

// 0x93369f (137 bytes; slot 20 jumps here). A registered child is told of the removal (the manager first) and
// released; an unregistered one is only dropped from the list.
bool cGZWin::RemoveChild(ifaces::cIGZWin *child)
{
    bool registered = IsWindowRegistered(child);
    ChildList *children = WritableChildren();
    auto it = std::find(children->windows.begin(), children->windows.end(), child);
    if (it == children->windows.end()) return false;
    if (registered) {
        mWinMgr->OnWindowRemoved(child);
        child->SetParent(nullptr);
        child->Release();
    }
    children->windows.erase(it);
    SetNeedsRedraw();
    return true;
}

// 0x933c85 (25 bytes, cdecl): the window and each parent above it note that a descendant changed.
void cGZWin::MarkTreeDirty(ifaces::cIGZWin *window)
{
    for (; window; window = AsWin(window->GetParent())) AsGZWin(window)->mDescendantRootChanged = true;
}

// 0x932ff7: leaving a parent for another removes the window from the old one first. The focus fallback
// (FocusFallback) is the parent unless something else was set.
bool cGZWin::SetParent(ifaces::cIGZWin *parent)
{
    ifaces::cIGZWin *old = mParent;
    if (old == parent) return true;
    if (old && parent) {
        if (!old->RemoveChild(this)) return false;
        if (FocusFallback() == old) SetFocusFallback(nullptr);
    }
    if (!FocusFallback()) SetFocusFallback(parent);
    mParent = parent;
    return true;
}

// 0x930627: tears the child down, removes it and has the manager destroy it.
bool cGZWin::RemoveAndDestroyChild(ifaces::cIGZWin *child)
{
    bool tornDown = false;
    if (IsWindowRegistered(child)) {
        child->AddRef();
        tornDown = child->Teardown();
    }
    bool removed = cGZWin::RemoveChild(child);
    mWinMgr->DestroyWindow(child);
    // ORIGINAL-BUG: released even when it was not registered (and so not counted above).
    child->Release();
    return tornDown && removed;
}

// 0x9325c5
bool cGZWin::BringToFront()
{
    return mParent ? mParent->BringChildToFront(this) : false;
}

// 0x9328fe
bool cGZWin::MoveToEnd()
{
    return mParent ? mParent->MoveChildToEnd(this) : false;
}

// 0x9308f9: the parent comes to the front too. Only a child with flag 0x800 moves.
bool cGZWin::BringChildToFront(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child)) return false;
    ChildList *block = LockChildren();
    auto it = std::find(block->windows.begin(), block->windows.end(), child);
    bool first = it == block->windows.begin();
    bool present = it != block->windows.end();
    UnlockChildren(block);
    if (!present) return false;
    if (GetParent()) AsWin(GetParent())->BringChildToFront(this);
    if (!child->IsFlagSet(kFlagRaisable)) return false;
    if (!first) {
        ChildList *children = WritableChildren();
        children->windows.remove(child);
        children->windows.push_front(child);
    }
    return true;
}

// 0x93087e: only a child with flag 0x800 moves.
bool cGZWin::MoveChildToEnd(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child) || !HasChild(child) || !child->IsFlagSet(kFlagRaisable)) return false;
    ChildList *children = WritableChildren();
    children->windows.remove(child);
    children->windows.push_back(child);
    return true;
}

// 0x930828: one place toward the front.
bool cGZWin::MoveChildTowardStart(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child)) return false;
    std::list<ifaces::cIGZWin *> &windows = WritableChildren()->windows;
    auto it = std::find(windows.begin(), windows.end(), child);
    if (it == windows.end()) return false;
    if (it != windows.begin()) windows.splice(std::prev(it), windows, it);
    return true;
}

// 0x9307d1: one place toward the end.
bool cGZWin::MoveChildTowardEnd(ifaces::cIGZWin *child)
{
    if (!IsWindowRegistered(child)) return false;
    std::list<ifaces::cIGZWin *> &windows = WritableChildren()->windows;
    auto it = std::find(windows.begin(), windows.end(), child);
    if (it == windows.end()) return false;
    auto next = std::next(it);
    if (next != windows.end()) windows.splice(it, windows, next);
    return true;
}

// 0x931c72 (46 bytes)
bool cGZWin::MoveNextTo(ifaces::cIGZWin *sibling, bool before)
{
    if (!GetParent()) return false;
    return AsWin(GetParent())->MoveChildNextTo(this, sibling, before);
}

// 0x930753: the child just before (or after) `sibling`, both children of this window.
bool cGZWin::MoveChildNextTo(ifaces::cIGZWin *child, ifaces::cIGZWin *sibling, bool before)
{
    if (!HasChild(child) || !HasChild(sibling)) return false;
    std::list<ifaces::cIGZWin *> &windows = WritableChildren()->windows;
    auto from = std::find(windows.begin(), windows.end(), child);
    auto to = std::find(windows.begin(), windows.end(), sibling);
    if (!before) ++to;
    if (to != from) windows.splice(to, windows, from);
    return true;
}

// 0x930cff: the visitor with each child (iid 0x22ba0121, cIGZWin) or each child's interface `iid` (children
// without it are skipped). True when no call returned false.
bool cGZWin::VisitChildren(uint32_t iid, ChildVisitor visitor, void *context)
{
    if (!visitor) return false;
    uint32_t failures = 0;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (iid == 0x22ba0121) {
            if (!visitor(this, child->GetID(), child, context)) ++failures;
            continue;
        }
        void *object = nullptr;
        if (child->QueryInterface(iid, &object)) {
            if (!visitor(this, child->GetID(), object, context)) ++failures;
            child->Release(); // the interface's reference (the same object)
        }
    }
    UnlockChildren(block);
    return failures == 0;
}

// 0x9311e3 (37 bytes)
bool cGZWin::GetChildInterface(uint32_t id, uint32_t iid, void **out)
{
    ifaces::cIGZWin *child = AsWin(GetChildWindowFromID(id));
    return child ? child->QueryInterface(iid, out) : false;
}

// 0x93122d (37 bytes)
bool cGZWin::GetChildInterfaceRecursive(uint32_t id, uint32_t iid, void **out)
{
    ifaces::cIGZWin *window = AsWin(GetChildWindowFromIDRecursive(id));
    return window ? window->QueryInterface(iid, out) : false;
}

// ---- geometry ----

// 0x933084 (39 bytes)
void cGZWin::SetWidth(int32_t width)
{
    SetArea(mArea[0], mArea[1], mArea[0] + width, mArea[3]);
}

// 0x932f1b (39 bytes)
void cGZWin::SetHeight(int32_t height)
{
    SetArea(mArea[0], mArea[1], mArea[2], mArea[1] + height);
}

// 0x933059 (43 bytes)
void cGZWin::SetSize(int32_t width, int32_t height)
{
    SetArea(mArea[0], mArea[1], mArea[0] + width, mArea[1] + height);
}

// 0x933045 (20 bytes): size is {width, height}.
void cGZWin::SetSizeFrom(const int32_t *size)
{
    SetSize(size[0], size[1]);
}

// 0x930f79 (53 bytes)
void cGZWin::MoveTo(int32_t x, int32_t y)
{
    SetArea(x, y, mArea[2] + (x - mArea[0]), mArea[3] + (y - mArea[1]));
}

// 0x930fae (55 bytes)
void cGZWin::MoveBy(int32_t dx, int32_t dy)
{
    SetArea(mArea[0] + dx, mArea[1] + dy, mArea[2] + dx, mArea[3] + dy);
}

// 0x930e70 (151 bytes): moves the rectangle (in this window's coordinates) inside the window, `margin` from
// its edges: a negative left or top becomes the margin, and a right or bottom past the window's size shifts
// the rectangle back. True if the rectangle, with the margin, now fits.
bool cGZWin::FitRect(int32_t *rect, int32_t margin)
{
    int32_t width = mArea[2] - mArea[0];
    int32_t height = mArea[3] - mArea[1];
    if (rect[0] < 0) rect[0] = margin;
    if (rect[1] < 0) rect[1] = margin;
    if (rect[2] > width) {
        rect[0] = rect[0] - rect[2] - margin + width;
        rect[2] = width - margin;
    }
    if (rect[3] > height) {
        rect[1] = rect[1] - rect[3] - margin + height;
        rect[3] = height - margin;
    }
    return rect[2] - rect[0] + margin <= width && rect[3] - rect[1] + margin <= height;
}

// 0x9332bd (106 bytes): the anchor area is the area, measured from the parent's right and bottom edges
// where the anchor flags say so (0x10 and 0x2000000 horizontally, 0x800000 and 0x1000000 vertically).
void cGZWin::UpdateAnchors()
{
    ifaces::cIGZWin *parent = AsWin(GetParent());
    mAnchorArea[0] = mArea[0];
    mAnchorArea[1] = mArea[1];
    mAnchorArea[2] = mArea[2];
    mAnchorArea[3] = mArea[3];
    if (!parent) return;
    int32_t parentWidth = parent->GetWidth();
    int32_t parentHeight = parent->GetHeight();
    uint32_t flags = mFlags;
    if (flags & kFlagStretchWidth) {
        mAnchorArea[2] -= parentWidth;
    } else if (flags & kFlagAnchorRight) {
        mAnchorArea[0] -= parentWidth;
        mAnchorArea[2] -= parentWidth;
    }
    if (flags & kFlagStretchHeight) {
        mAnchorArea[3] -= parentHeight;
    } else if (flags & kFlagAnchorBottom) {
        mAnchorArea[1] -= parentHeight;
        mAnchorArea[3] -= parentHeight;
    }
}

// 0x93282a (49 bytes): screen coordinates to window coordinates (slot 75's offset, subtracted).
void cGZWin::ScreenToWindow(int32_t *x, int32_t *y)
{
    int32_t dx = 0;
    int32_t dy = 0;
    AddOffset(&dx, &dy);
    *x -= dx;
    *y -= dy;
}

// 0x93333c (52 bytes): a point in this window's coordinates to `other`'s.
bool cGZWin::ConvertPointTo(ifaces::cIGZWin *other, int32_t *x, int32_t *y)
{
    if (other) {
        AddOffset(x, y);
        other->ScreenToWindow(x, y);
    }
    return other != nullptr;
}

// 0x930463: the area in screen coordinates (the parents' left and top added), then each child's.
void cGZWin::UpdateScreenArea()
{
    const int32_t *area = GetAreaPtr();
    int32_t rect[4] = {area[0], area[1], area[2], area[3]};
    for (ifaces::cIGZWin *parent = AsWin(GetParent()); parent; parent = AsWin(parent->GetParent())) {
        int32_t top = parent->GetTop();
        int32_t left = parent->GetLeft();
        rect[0] += left;
        rect[2] += left;
        rect[1] += top;
        rect[3] += top;
    }
    mScreenArea[0] = rect[0];
    mScreenArea[1] = rect[1];
    mScreenArea[2] = rect[2];
    mScreenArea[3] = rect[3];
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) child->UpdateScreenArea();
    UnlockChildren(block);
}

// 0x932a20 (77 bytes): the local area {0, 0, width, height}; then the buffer area; the clip area is
// the local area when the window draws from a buffer, otherwise the buffer area.
void cGZWin::UpdateLocalArea()
{
    mLocalArea[0] = 0;
    mLocalArea[1] = 0;
    mLocalArea[2] = mArea[2] - mArea[0];
    mLocalArea[3] = mArea[3] - mArea[1];
    UpdateBufferArea();
    const int32_t *clip = mBuffer ? mLocalArea : mBufferArea;
    mClipArea[0] = clip[0];
    mClipArea[1] = clip[1];
    mClipArea[2] = clip[2];
    mClipArea[3] = clip[3];
}

// 0x93050e (113 bytes): centres the window in the rectangle (parent coordinates).
void cGZWin::CenterIn(const int32_t *rect)
{
    int32_t left = (rect[2] - rect[0] - mArea[2] + mArea[0]) / 2 + rect[0];
    int32_t top = (rect[3] - mArea[3] - rect[1] + mArea[1]) / 2 + rect[1];
    SetArea(left, top, mArea[2] + (left - mArea[0]), mArea[3] + (top - mArea[1]));
}

// 0x93057f (123 bytes): CenterIn, nothing for a null rectangle.
void cGZWin::CenterInOptional(const int32_t *rect)
{
    if (!rect) return;
    int32_t left = (rect[2] - rect[0] - mArea[2] + mArea[0]) / 2 + rect[0];
    int32_t top = (rect[3] - mArea[3] - rect[1] + mArea[1]) / 2 + rect[1];
    SetArea(left, top, mArea[2] + (left - mArea[0]), mArea[3] + (top - mArea[1]));
}

// 0x931a60 (33 bytes): a point in the parent's coordinates.
bool cGZWin::ContainsParentPoint(int32_t x, int32_t y)
{
    return ContainsPoint(static_cast<uint32_t>(x - mArea[0]), static_cast<uint32_t>(y - mArea[1]));
}

// 0x62ab36: rect is {left, top, right, bottom}.
void cGZWin::SetAreaRect(const int32_t *rect)
{
    SetArea(rect[0], rect[1], rect[2], rect[3]);
}

// 0x932914 (268 bytes): a negative width or height becomes 0. A change of size re-anchors the children that
// are anchored to an edge (and restarts an active window's chain); the screen and local areas follow.
void cGZWin::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    int32_t width = std::max(right - left, 0);
    int32_t height = std::max(bottom - top, 0);
    bool resized = width != mArea[2] - mArea[0] || height != mArea[3] - mArea[1];
    mArea[0] = left;
    mArea[1] = top;
    mArea[2] = left + width;
    mArea[3] = top + height;
    if (resized) {
        ChildList *block = LockChildren();
        for (ifaces::cIGZWin *child : block->windows)
            if (child->IsFlagSet(kAnchorFlags)) child->SetAnchorArea(child->GetAnchorAreaPtr());
        UnlockChildren(block);
    }
    if ((mFlags & kFlagOwnBuffer) && resized) SetActiveChain(true);
    UpdateScreenArea();
    UpdateLocalAreaInTree();
}

// 0x932f82 (23 bytes)
void cGZWin::SetAnchorArea(const int32_t *rect)
{
    CopyRect(mAnchorArea, rect);
    ApplyAnchors();
}

// 0x933d91: the area from the anchor area, measured from the parent's right and bottom edges where the anchor
// flags say so (UpdateAnchors' inverse). Set only when it differs.
void cGZWin::ApplyAnchors()
{
    ifaces::cIGZWin *parent = AsWin(GetParent());
    int32_t area[4];
    CopyRect(area, mAnchorArea);
    if (parent) {
        int32_t parentWidth = parent->GetWidth();
        int32_t parentHeight = parent->GetHeight();
        if (mFlags & kFlagStretchWidth) {
            area[2] += parentWidth;
        } else if (mFlags & kFlagAnchorRight) {
            area[0] += parentWidth;
            area[2] += parentWidth;
        }
        if (mFlags & kFlagStretchHeight) {
            area[3] += parentHeight;
        } else if (mFlags & kFlagAnchorBottom) {
            area[1] += parentHeight;
            area[3] += parentHeight;
        }
    }
    if (!RectEquals(area, mArea)) SetArea(area[0], area[1], area[2], area[3]);
}

// Slots 70..72 (the edge and centre bits are listed with them in cGZWin.h).
constexpr uint32_t kVerticalEdges = 0xf, kHorizontalEdges = 0xf0, kCentred = 0x100;

// 0x9301f3 (624 bytes): moves the window against `other`, both in screen coordinates. Each edge bit moves the
// window to put that edge in place, in bit order; the second edge of an axis (2, 0x20) stretches the window
// instead when the first (1, 0x10) has placed it. Centring moves the window on the axes no edge bit names (both
// named: the window takes the other's area). Then (dx, dy) is added, and the area set in the parent's
// coordinates if it changed.
void cGZWin::PlaceRelativeTo(ifaces::cIGZWin *other, uint32_t placement, int32_t dx, int32_t dy)
{
    if (!other || !placement) return;
    int32_t r[4];
    CopyRect(r, GetScreenAreaPtr());
    const int32_t *o = other->GetScreenAreaPtr();
    if (placement & 1) OffsetRect(r, 0, o[1] - r[1]);
    if (placement & 2) {
        if (placement & 1)
            r[3] = o[3];
        else
            OffsetRect(r, 0, o[3] - r[3]);
    }
    if (placement & 4) OffsetRect(r, 0, o[3] - r[1]);
    if (placement & 8) OffsetRect(r, 0, o[1] - r[3]);
    if (placement & 0x10) OffsetRect(r, o[0] - r[0], 0);
    if (placement & 0x20) {
        if (placement & 0x10)
            r[2] = o[2];
        else
            OffsetRect(r, o[2] - r[2], 0);
    }
    if (placement & 0x40) OffsetRect(r, o[2] - r[0], 0);
    if (placement & 0x80) OffsetRect(r, o[0] - r[2], 0);
    if (placement & kCentred) {
        const int32_t centreDx = (o[0] + o[2]) / 2 - (r[0] + r[2]) / 2;
        const int32_t centreDy = (o[1] + o[3]) / 2 - (r[1] + r[3]) / 2;
        const bool vertical = placement & kVerticalEdges, horizontal = placement & kHorizontalEdges;
        if (vertical && horizontal)
            CopyRect(r, o);
        else if (vertical)
            OffsetRect(r, centreDx, 0);
        else if (horizontal)
            OffsetRect(r, 0, centreDy);
        else
            OffsetRect(r, centreDx, centreDy);
    }
    OffsetRect(r, dx, dy);
    if (mParent) {
        mParent->ScreenToWindow(&r[0], &r[1]);
        mParent->ScreenToWindow(&r[2], &r[3]);
    }
    if (!RectEquals(r, GetAreaPtr())) SetAreaRect(r);
}

namespace {

// Slot 71 and 72's centre test, on the axes no edge bit of `edges` names. With both named, slot 71 asks for equal
// areas (`bothNamedEqual`), slot 72 for both centres.
bool CentredAs(const int32_t *r, const int32_t *o, uint32_t edges, bool bothNamedEqual)
{
    const bool xCentred = (r[0] + r[2]) / 2 == (o[0] + o[2]) / 2;
    const bool yCentred = (r[1] + r[3]) / 2 == (o[1] + o[3]) / 2;
    const bool vertical = edges & kVerticalEdges, horizontal = edges & kHorizontalEdges;
    if (vertical && horizontal) return bothNamedEqual ? RectEquals(r, o) : xCentred && yCentred;
    if (vertical) return xCentred;
    if (horizontal) return yCentred;
    return xCentred && yCentred;
}

// The edge bits that hold between the screen areas `r` and `o`.
uint32_t EdgesAligned(const int32_t *r, const int32_t *o)
{
    uint32_t edges = 0;
    if (r[1] == o[1]) edges |= 1;
    if (r[3] == o[3]) edges |= 2;
    if (r[1] == o[3]) edges |= 4;
    if (r[3] == o[1]) edges |= 8;
    if (r[0] == o[0]) edges |= 0x10;
    if (r[2] == o[2]) edges |= 0x20;
    if (r[0] == o[2]) edges |= 0x40;
    if (r[2] == o[0]) edges |= 0x80;
    return edges;
}

} // namespace

// 0x931892 (359 bytes): every edge bit in `mask` holds, and the centring if asked.
bool cGZWin::IsAlignedWith(ifaces::cIGZWin *other, uint32_t mask)
{
    if (!other) return false;
    const int32_t *r = GetScreenAreaPtr();
    const int32_t *o = other->GetScreenAreaPtr();
    const uint32_t edges = mask & (kVerticalEdges | kHorizontalEdges);
    if ((EdgesAligned(r, o) & edges) != edges) return false;
    return !(mask & kCentred) || CentredAs(r, o, mask, true);
}

// 0x930fe5 (420 bytes): the edge bits that hold, and 0x100 when the windows are centred as those bits say.
uint32_t cGZWin::GetAlignment(ifaces::cIGZWin *other)
{
    if (!other) return 0;
    const int32_t *r = GetScreenAreaPtr();
    const int32_t *o = other->GetScreenAreaPtr();
    uint32_t alignment = EdgesAligned(r, o);
    if (CentredAs(r, o, alignment, false)) alignment |= kCentred;
    return alignment;
}

// 0x9326b9 (369 bytes): the area becomes the union of the children's non-empty areas (fitted first when
// `recurse`). Without `allowShrink` the window only grows. If its left or top moves, the children move back by
// as much, so they stay where they were on screen. A window without a parent is left alone.
void cGZWin::FitToChildren(bool recurse, bool allowShrink)
{
    if (!GetChildCount()) return;
    std::list<ifaces::cIGZWin *> &windows = WritableChildren()->windows;
    int32_t fitted[4];
    bool any = false;
    for (ifaces::cIGZWin *child : windows) {
        if (recurse) child->FitToChildren(recurse, allowShrink);
        const int32_t *area = child->GetAreaPtr();
        if (IsEmptyRect(area)) continue;
        if (any) {
            UnionRect(fitted, area);
        } else {
            CopyRect(fitted, area);
            any = true;
        }
    }
    if (!any) return;
    const int32_t *mine = GetAreaPtr();
    OffsetRect(fitted, mine[0], mine[1]);
    if (RectEquals(mine, fitted)) return;
    if (!allowShrink && RectContains(mine, fitted)) return;
    int32_t dx = mine[0] - fitted[0];
    if (dx < 0 && !allowShrink) dx = 0;
    int32_t dy = mine[1] - fitted[1];
    if (dy < 0 && !allowShrink) dy = 0;
    if (!allowShrink) UnionRect(fitted, mine);
    SetAreaRect(fitted);
    if (dx || dy)
        for (ifaces::cIGZWin *child : windows) child->MoveBy(dx, dy);
}

// 0x931a81 (27 bytes)
bool cGZWin::ContainsScreenPoint(int32_t x, int32_t y)
{
    return ContainsPoint(static_cast<uint32_t>(x - mScreenArea[0]), static_cast<uint32_t>(y - mScreenArea[1]));
}

// 0x932a6d (60 bytes)
void cGZWin::UpdateLocalAreaInTree()
{
    UpdateLocalArea();
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) child->UpdateLocalAreaInTree();
    UnlockChildren(block);
}

// 0x933c9e: the local area moved by each window's left and top up to the one whose buffer is drawn into (the
// first parent with a buffer), or by a self-drawing window's screen position.
bool cGZWin::UpdateBufferArea()
{
    int32_t rect[4] = {0, 0, mArea[2] - mArea[0], mArea[3] - mArea[1]};
    ifaces::cIGZWin *window = Self();
    for (;;) {
        if (window->IsFlagSet(kFlagDrawsItself)) {
            const int32_t *screen = window->GetScreenAreaPtr();
            OffsetRect(rect, screen[0], screen[1]);
            break;
        }
        const int32_t *area = window->GetAreaPtr();
        OffsetRect(rect, area[0], area[1]);
        window = AsWin(window->GetParent());
        if (!window || window->GetBuffer()) break;
    }
    CopyRect(mBufferArea, rect);
    return true;
}

// 0x931a9c (240 bytes): a point in this window's coordinates, inside its size. With flag 0x80 the point must
// also be on a visible child; with 0x80000, on an opaque pixel of the buffer.
bool cGZWin::ContainsPoint(uint32_t x, uint32_t y)
{
    if (x >= static_cast<uint32_t>(mArea[2] - mArea[0]) || y >= static_cast<uint32_t>(mArea[3] - mArea[1]))
        return false;
    bool hit = true;
    if (mFlags & kFlagChildrenOnly) {
        hit = false;
        ChildList *block = LockChildren();
        for (ifaces::cIGZWin *child : block->windows) {
            if (child->IsFlagSet(kFlagVisible) && child->FindVisibleWindowAt(mScreenArea[0] + x, mScreenArea[1] + y)) {
                hit = true;
                break;
            }
        }
        UnlockChildren(block);
    }
    if (IsFlagSet(kFlagHitOpaqueOnly) && hit) hit = !IsBufferPixelTransparent(x, y);
    return hit;
}

// ---- flags and state ----

// 0x931b8c (11 bytes)
bool cGZWin::IsVisible()
{
    return IsFlagSet(kFlagVisible);
}

// 0x931b97: this window and all its parents are visible.
bool cGZWin::IsVisibleInTree()
{
    for (ifaces::cIGZWin *window = Self(); window; window = AsWin(window->GetParent()))
        if (!window->IsVisible()) return false;
    return true;
}

// 0x931a55 (11 bytes)
bool cGZWin::IsEnabled()
{
    return IsFlagSet(kFlagEnabled);
}

// 0x93186a (40 bytes): this window redraws, and so do the parents it draws into.
void cGZWin::Invalidate()
{
    SetNeedsRedraw();
    if (!IsFlagSet(kFlagDrawsItself)) InvalidateParents();
}

// 0x931819: while the window (then each parent) is visible, the next parent up redraws, stopping after a
// self-drawing one.
void cGZWin::InvalidateParents()
{
    bool visible = IsVisible();
    ifaces::cIGZWin *window = Self();
    while (visible) {
        window = AsWin(window->GetParent());
        if (!window) return;
        window->SetNeedsRedraw();
        if (window->IsFlagSet(kFlagDrawsItself)) return;
        visible = window->IsFlagSet(kFlagVisible);
    }
}

// 0x932c88 (603 bytes): sets or clears the flags in `mask` (value's low byte). When that changes the flags and
// `mask` is one of the flags with side effects, they follow. Returns the flags.
uint32_t cGZWin::SetFlag(uint32_t mask, uint32_t value)
{
    bool on = static_cast<uint8_t>(value) != 0;
    uint32_t old = mFlags;
    mFlags = on ? old | mask : old & ~mask;
    if (mFlags == old) return mFlags;
    switch (mask) {
    case kFlagVisible:
        if (IsFlagSet(kFlagOwnBuffer))
            SetActiveChain(on);
        else
            SetActiveInChildren(on);
        if (!on) {
            if (GetFocus() == Self()) SetFocusTo(FocusFallback());
            for (ifaces::cIGZWin *window = AsWin(mWinMgr->GetMouseOverWindow()); window;
                 window = AsWin(window->GetParent())) {
                if (window == Self()) {
                    mWinMgr->SetMouseOverWindow(nullptr);
                    break;
                }
            }
        }
        if (mParent) {
            mFlags |= kFlagVisible; // the parent redraws the area the window covers, shown or hidden
            mParent->Invalidate();
            if (!on) mFlags &= ~kFlagVisible;
            if (mFlags & kFlagDrawsItself) MarkTreeDirty(mParent);
        }
        mFlags &= ~kFlagBufferDrawn;
        if (IsFlagSet(kFlagFades)) {
            if (on)
                FadeTo(0, static_cast<int32_t>(mDelays[0]));
            else
                FadeTo(0xff, 0);
        }
        break;
    case kFlagEnabled:
        if (!on) {
            if (HasCapture()) ReleaseCapture();
            if (GetFocus() == Self()) SetFocusTo(FocusFallback());
        }
        break;
    case kFlagFades:
        if (on)
            FadeTo(IsFlagSet(kFlagVisible) ? 0xff : 0, static_cast<int32_t>(mDelays[0]));
        else
            FadeTo(0xff, 0);
        break;
    case kFlagTimerWindow: // the manager keeps its timer windows in a set ordered by address
        if (on)
            mWinMgr->AddTimerWindow(this);
        else
            mWinMgr->RemoveTimerWindow(this);
        break;
    case kFlagOwnBuffer:
        SetActiveChain(on && IsVisible());
        break;
    case kFlagTransparent:
        if (IsFlagSet(kFlagOwnBuffer)) {
            ApplyBufferTransparency(on);
            Invalidate();
        }
        break;
    case kFlagDrawsItself:
        UpdateClipInTree();
        UpdateLocalAreaInTree();
        if (mParent) mParent->Invalidate();
        if (on) MarkTreeDirty(mParent);
        break;
    }
    return mFlags;
}

// 0x932bdd (8 bytes): the caption's assignment (cRZString slot 16). The original returns that call's eax,
// the string's address, as the bool; the result here is true.
bool cGZWin::SetCaption(const cIGZString *text)
{
    mCaption = *text;
    return true;
}

// 0x9305fa (32 bytes)
bool cGZWin::HasKey(uint32_t lo, uint32_t hi)
{
    return PackKey(lo, hi) == mKey;
}

// 0x93328a (51 bytes): shows this window's cursor, taking the manager's default (id 1) if it has none.
void cGZWin::UpdateCursor()
{
    cIGZCursorManager *cursors = static_cast<cIGZCursorManager *>(mWinMgr->GetCursorManager());
    if (!mCursor) {
        mCursor = cursors->GetCursor(1);
        if (!mCursor) return;
    }
    cursors->SetCurrentCursor(mCursor);
}

// 0x932c01 (23 bytes)
void cGZWin::SetDelays(uint32_t first, uint32_t second)
{
    mDelays[0] = first;
    mDelays[1] = second;
}

// 0x9316a6 (27 bytes)
void cGZWin::GetDelays(uint32_t *first, uint32_t *second)
{
    *first = mDelays[0];
    *second = mDelays[1];
}

// 0x932f51 (49 bytes)
void cGZWin::SetOwner(cIGZUnknown *owner)
{
    if (owner == mOwner) return;
    if (mOwner) mOwner->Release();
    mOwner = owner;
    if (owner) owner->AddRef();
}

// ---- drawing ----

namespace {

// The window's rectangles ({left, top, right, bottom}) as the buffer and draw context take them, and a rectangle's
// top-left corner as a point.
cGZRect RectOf(const int32_t (&r)[4])
{
    return cGZRect{r[0], r[1], r[2], r[3]};
}

cGZPoint CornerOf(const int32_t (&r)[4])
{
    return cGZPoint{r[0], r[1]};
}

// The message the window's hooks are offered before it draws (0x16; param1 the draw state).
constexpr uint32_t kDrawMessage = 0x16;

// A fading window's shader colour: white at full intensity, only the alpha changing.
constexpr uint8_t kFullIntensity = 0xff;

} // namespace

// 0x931cfc (48 bytes): the tree drawn with a fresh state, let go after.
bool cGZWin::DrawTree()
{
    WinDrawState state;
    return DrawTreeInto(&state);
}

// 0x930121 (31 bytes): the target let go (its transform and state popped); the members free the queue and the
// last reference.
cGZWin::WinDrawState::~WinDrawState()
{
    SetTarget(nullptr);
}

// 0x93285b (80 bytes): the old target's state and transform popped, then the new one's pushed. Each target is
// also sent BeginBatch (slot 43) when let go and EndBatch (slot 44) when taken.
void cGZWin::WinDrawState::SetTarget(cIGZDrawContext *context)
{
    if (target.Get() == context) return;
    if (cIGZDrawContext *old = target.Get()) {
        old->PopState();
        old->PopTransform();
        old->BeginBatch();
    }
    target.Assign(context);
    if (context) {
        context->EndBatch();
        context->PushTransform();
        context->PushState();
    }
}

// 0x9301dc (23 bytes)
void cGZWin::WinDrawState::Queue(ifaces::cIGZWin *window)
{
    queued.push_back(window);
    ++queuedCount;
}

// 0x932231 (561 bytes): with `on` (and every parent visible), flag 0x10000 and an own buffer the window's size,
// made when there is none of that size (then made transparent, cleared and the local areas updated; false when it
// cannot be made). Otherwise the buffer is let go: a ready buffer is shut down, unless the window fades out on
// hiding (flags 0x20 and 0x400000, without property 0xe6e998fe, every parent visible), when a fade window takes it
// over. The flag stays set either way. Then the clips, the children (as visible) and a redraw.
bool cGZWin::SetActiveChain(bool on)
{
    if (on) {
        for (ifaces::cIGZWin *parent = AsWin(GetParent()); parent; parent = AsWin(parent->GetParent())) {
            if (!parent->IsVisible()) {
                on = false;
                break;
            }
        }
    }
    bool made = true;
    if (on) {
        mFlags |= kFlagOwnBuffer;
        const int32_t width = mArea[2] - mArea[0], height = mArea[3] - mArea[1];
        const cGZRect *bounds = mBuffer ? mBuffer->GetBoundsPtr() : nullptr;
        if (!bounds || bounds->right - bounds->left != width || bounds->bottom - bounds->top != height) {
            made = CreateBuffer(width, height);
            if (made) {
                if (IsFlagSet(kFlagTransparent)) ApplyBufferTransparency(true);
                if (mFlags & kFlagClearBuffer) ClearBuffer();
                UpdateLocalAreaInTree();
            }
        }
    } else if (mBuffer) {
        bool handedOver = false;
        if (mBuffer->IsReady()) {
            if (IsFlagSet(kFlagFades) && IsFlagSet(kFlagBufferDrawn)) {
                bool fadeOut = false;
                ifaces::cIGZVariant *noFadeOut = nullptr;
                if (GetProperty(kNoFadeOutProperty, &noFadeOut))
                    noFadeOut->Release();
                else
                    fadeOut = true;
                SetFlag(kFlagBufferDrawn, 0);
                bool shown = true; // the parents are walked either way
                for (ifaces::cIGZWin *parent = AsWin(GetParent()); parent; parent = AsWin(parent->GetParent())) {
                    if (!parent->IsVisible()) {
                        shown = false;
                        break;
                    }
                }
                if (shown && fadeOut) {
                    cGZFadeTmpWin *fade = new cGZFadeTmpWin();
                    fade->SetFlag(kFlagBlended, 1);
                    fade->BeginFadeFrom(Self());
                    handedOver = true;
                }
            }
            if (!handedOver) mBuffer->Shutdown();
        }
        mBuffer->Release();
        mBuffer = nullptr;
    }
    UpdateClipInTree();
    SetActiveInChildren(IsFlagSet(kFlagVisible));
    Invalidate();
    return made;
}

// 0x9335b5 (234 bytes): each child with flag 0x10000 has its chain set (on: as the child is visible, a hidden
// one's children set off); the others pass it on to their children. A child turned on is moved where it is (its
// screen area follows). False when a chain could not be set.
bool cGZWin::SetActiveInChildren(bool on)
{
    bool failed = false;
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) {
        if (child->IsFlagSet(kFlagOwnBuffer)) {
            if (on) {
                if (child->IsVisible())
                    failed |= !child->SetActiveChain(true);
                else
                    AsGZWin(child)->SetActiveInChildren(false);
            } else {
                failed |= !child->SetActiveChain(false);
                continue;
            }
        } else {
            AsGZWin(child)->SetActiveInChildren(on);
            if (!on) continue;
        }
        const int32_t top = child->GetTop();
        const int32_t left = child->GetLeft();
        child->MoveTo(left, top);
    }
    UnlockChildren(block);
    return !failed;
}

// 0x931d2c (789 bytes): a hidden window draws only while it fades (and steps its fade). The hooks are offered the
// draw first (hooks removed meanwhile dropped after, outside nested calls); one that takes it ends the draw. A
// window that needs no redraw only queues the self-drawing windows below it that changed. Otherwise the buffer is
// cleared as asked, and the window sets up its draw context (the clip's origin; state words for blending and the
// tint) and draws, then its visible children from the front back: the self-drawing ones queued, the rest drawn.
bool cGZWin::DrawWindow(WinDrawState *state)
{
    if (mFlags & kFlagFades) {
        if (!(mFlags & kFlagVisible) && !IsFading()) return false;
        StepFade();
    } else if (!(mFlags & kFlagVisible)) {
        return false;
    }
    WindowMessage message{kDrawMessage};
    message.object = state;
    const bool nested = mCallingHooks;
    const bool taken = cGZWin::CallMessageHooks(&message);
    if (!nested) {
        for (const MessageHook &removed : mRemovedHooks) {
            MessageHook hook(removed);
            auto it = std::find_if(mMessageHooks.begin(), mMessageHooks.end(),
                                   [&](const MessageHook &each) { return each.Get() == hook.Get(); });
            // The original erases find()'s result unchecked. A hook noted twice in one round of hook calls (removed
            // twice) is gone by its second note, and erasing end() there would corrupt the list; ours skips it. A
            // hook noted once is always still hooked, so nothing else changes.
            if (it != mMessageHooks.end()) mMessageHooks.erase(it);
        }
        mRemovedHooks.clear();
    }
    if (taken) return true;
    if (!mNeedsRedraw) {
        if (mDescendantRootChanged) QueueDirtyDescendants(state);
        return true;
    }
    if (mBuffer) {
        if (mParent) mNeedsRedraw = false;
        if (mFlags & kFlagClearBuffer) ClearBuffer();
    }
    if (!(mFlags & kFlagChildrenOnly)) {
        if (cIGZDrawContext *context = mDrawContext) {
            state->SetTarget(context);
            const cGZPoint origin = CornerOf(mClipArea);
            context->SetOrigin(&origin);
            context->ResetClip();
            context->GetTransformDepth(); // read and dropped
            const uint32_t flags = mFlags;
            const bool ownBuffer = flags & kFlagOwnBuffer, tinted = flags & kFlagTinted;
            const bool blended = (flags & kFlagBlended) && !ownBuffer;
            context->ResetState();
            if (flags & kFlagCutOut) {
                context->SetBlendMode(ownBuffer ? cIGZDrawContext::kBlendNone : cIGZDrawContext::kBlendCutOut);
            } else {
                context->SetBlendMode(blended ? cIGZDrawContext::kBlendDefault : cIGZDrawContext::kBlendNone);
                context->SetPremultipliedAlpha(blended && (flags & kFlagBufferAlpha));
            }
            context->SetTextureModulate(blended);
            context->SetColor(tinted && !ownBuffer ? mTag : 0xffffffffu);
        }
        Draw();
    }
    if (mBuffer) mFlags |= kFlagBufferDrawn;
    if (mChildren->windows.empty()) return true;
    ChildList *block = LockChildren();
    for (auto it = block->windows.rbegin(); it != block->windows.rend(); ++it) {
        ifaces::cIGZWin *child = *it;
        const uint32_t childFlags = AsGZWin(child)->mFlags;
        if (!(childFlags & kFlagVisible)) continue;
        if (childFlags & kFlagDrawsItself)
            state->Queue(child);
        else
            child->DrawTreeInto(state);
    }
    UnlockChildren(block);
    return true;
}

// 0x932041 (426 bytes): the own buffer drawn into the parent's draw context over the buffer area (a self-drawing
// window's buffer is drawn by whoever draws it). The colour is the tint (flag 8) or white, or the buffer's shader
// colour when it has one: its alpha with the tint's colour or its own.
bool cGZWin::DrawBuffer(WinDrawState *state)
{
    if (!mBuffer) return true;
    int32_t target[4];
    CopyRect(target, mBufferArea);
    if (!mParent || (mFlags & kFlagDrawsItself)) return true;
    cIGZDrawContext *context = static_cast<cIGZDrawContext *>(mParent->GetDrawContext());
    if (!context) return true;
    state->SetTarget(context);
    const uint32_t flags = mFlags;
    const bool blended = flags & kFlagBlended;
    context->ResetClip();
    const cGZPoint origin{0, 0};
    context->SetOrigin(&origin);
    if (flags & kFlagCutOut) {
        context->SetBlendMode(cIGZDrawContext::kBlendCutOut);
    } else {
        context->SetBlendMode(blended ? cIGZDrawContext::kBlendDefault : cIGZDrawContext::kBlendNone);
        context->SetPremultipliedAlpha(blended && (flags & kFlagBufferAlpha));
    }
    context->SetTextureModulate(blended);
    context->SetColor((mFlags & kFlagTinted) ? mTag : 0xffffffffu);
    cIGZBufferShader *shader = nullptr;
    uint8_t red = 0, green = 0, blue = 0, alpha = 0;
    if (QueryFace(mBuffer, shader) && shader->GetColor(&red, &green, &blue, &alpha)) {
        const uint32_t colour = IsFlagSet(kFlagTinted) ? mTag & 0xffffff
                                                    : static_cast<uint32_t>(red) << 16 | green << 8 | blue;
        context->SetColor(static_cast<uint32_t>(alpha) << 24 | colour);
    }
    const cGZRect source = RectOf(mLocalArea), destination = RectOf(target);
    context->DrawTextureStretched(mBuffer, &source, &destination);
    if (shader) shader->Release();
    return true;
}

// 0x9333ca (154 bytes): queues the visible self-drawing children (front to back) and looks further down the
// changed ones; the changed mark (draw flag 2) is cleared when nothing was found. Returns the mark.
bool cGZWin::QueueDirtyDescendants(WinDrawState *state)
{
    bool found = false;
    if (!mChildren->windows.empty()) {
        ChildList *block = LockChildren();
        for (auto it = block->windows.rbegin(); it != block->windows.rend(); ++it) {
            cGZWin *child = AsGZWin(*it);
            if (!(child->mFlags & kFlagVisible)) continue;
            if (child->mFlags & kFlagDrawsItself) {
                state->Queue(*it);
                found = true;
            } else if (child->mDescendantRootChanged && child->QueueDirtyDescendants(state)) {
                found = true;
            }
        }
        UnlockChildren(block);
    }
    if (!found) mDescendantRootChanged = false;
    return mDescendantRootChanged;
}

// 0x933a37 (242 bytes): the own buffer filled with its transparent colour, or, without one, cleared to colour 0
// through its draw context (state reset, no origin, clip or texture). False without a buffer or its lock.
bool cGZWin::ClearBuffer()
{
    if (!mBuffer || !mBuffer->Lock(0x8001)) return false;
    uint32_t transparent;
    if (mBuffer->GetTransparentColor(&transparent)) {
        const cGZRect area = RectOf(mLocalArea);
        mBuffer->FillRect(transparent, &area, nullptr);
    } else {
        cIGZDrawContextAsBuffer *asBuffer = nullptr;
        if (QueryFace(mBuffer, asBuffer)) {
            cIGZDrawContext *context = asBuffer->LockContext();
            context->ResetState();
            const cGZPoint origin{0, 0};
            context->SetOrigin(&origin);
            context->ResetClip();
            context->ClearTexture();
            context->SetBlendMode(cIGZDrawContext::kBlendNone);
            context->SetColor(0);
            const cGZRect area = RectOf(mLocalArea);
            context->FillRect(&area);
            asBuffer->UnlockContext();
        }
        if (asBuffer) asBuffer->Release();
    }
    mBuffer->Unlock(0x8001);
    return true;
}

// ---- fades ----

// 0x9339e8 (79 bytes): a fading window with a buffer whose duration is set. Only the duration's low byte is tested,
// so a fade of a multiple of 256 ticks reads as not fading.
bool cGZWin::IsFading()
{
    if (!(mFlags & kFlagFades) || !(mFlags & kFlagOwnBuffer)) return false;
    ifaces::cIGZVariant *duration = nullptr;
    uint8_t fading = 0;
    if (GetProperty(kFadeDurationProperty, &duration)) {
        fading = static_cast<uint8_t>(*duration->AsSint32Ref());
        duration->Release();
    }
    return fading != 0;
}

// 0x933806 (482 bytes): the buffer's shader alpha for the clock() ticks since the start, from the start alpha by
// 255 per duration. Past 0..255 the fade ends (duration 0) at 0 or 255.
void cGZWin::StepFade()
{
    if (!(mFlags & kFlagFades) || !(mFlags & kFlagOwnBuffer)) return;
    ifaces::cIGZVariant *value = nullptr;
    if (!GetProperty(kFadeDurationProperty, &value)) return;
    const int32_t duration = *value->AsSint32Ref();
    value->Release();
    value = nullptr;
    if (!duration || !GetProperty(kFadeAlphaProperty, &value)) return;
    const uint8_t from = *value->AsUint8Ref();
    value->Release();
    value = nullptr;
    if (!GetProperty(kFadeStartProperty, &value)) return;
    const uint32_t start = *value->AsUint32Ref();
    value->Release();
    value = nullptr;
    const uint32_t elapsed = static_cast<uint32_t>(std::clock()) - start;
    const double level = static_cast<double>(elapsed) * 255.0 / duration + from;
    uint8_t alpha;
    if (level >= 0.0 && level < 256.0) {
        alpha = static_cast<uint8_t>(static_cast<int32_t>(level));
    } else {
        GetProperty(kFadeDurationProperty, &value); // there: read above
        value->SetValSint32(0);
        value->Release();
        value = nullptr;
        alpha = level < 0.0 ? 0 : 0xff;
    }
    if ((mFlags & (kFlagFades | kFlagOwnBuffer)) != (kFlagFades | kFlagOwnBuffer) || !mBuffer) return;
    cIGZBufferShader *shader = nullptr;
    if (!QueryFace(mBuffer, shader)) return;
    shader->SetColor(kFullIntensity, kFullIntensity, kFullIntensity, alpha);
    shader->Release();
    Invalidate();
}

// 0x933e31 (260 bytes): a window with a buffer starts at `alpha`; a fading one (flag 0x20) records the alpha, the
// clock() and the duration for StepFade (new variants, held by the properties).
void cGZWin::FadeTo(uint8_t alpha, int32_t duration)
{
    if (!(mFlags & kFlagOwnBuffer)) return;
    if (mFlags & kFlagFades) {
        cRZVariant *from = new cRZVariant();
        from->SetValUint8(alpha);
        SetProperty(kFadeAlphaProperty, As<ifaces::cIGZVariant>(from));
        const uint32_t now = static_cast<uint32_t>(std::clock());
        cRZVariant *start = new cRZVariant();
        start->SetValUint32(now);
        SetProperty(kFadeStartProperty, As<ifaces::cIGZVariant>(start));
        cRZVariant *length = new cRZVariant();
        length->SetValSint32(duration);
        SetProperty(kFadeDurationProperty, As<ifaces::cIGZVariant>(length));
    }
    if (!mBuffer) return;
    cIGZBufferShader *shader = nullptr;
    if (QueryFace(mBuffer, shader))
        shader->SetColor(kFullIntensity, kFullIntensity, kFullIntensity, alpha);
    if (shader) shader->Release();
}

// 0x933184 (214 bytes): the fade window takes the source's place (next to it under its parent, else at its screen
// area under the main window) and its buffer, then fades out over the source's second delay.
bool cGZWin::BeginFadeFrom(ifaces::cIGZWin *source)
{
    if (source->GetParent()) {
        AsWin(source->GetParent())->InsertChild(this);
        SetAreaRect(source->GetAreaPtr());
        MoveNextTo(source, false);
    } else {
        GetMainWindow()->InsertChild(this);
        SetAreaRect(source->GetScreenAreaPtr());
    }
    mFlags = (mFlags & ~kFlagClearBuffer) | kFlagVisible | kFlagFades | kFlagOwnBuffer | kFlagTransparent | kFlagIgnoresMouse;
    mBuffer = static_cast<cIGZBuffer *>(source->GetBuffer());
    if (mBuffer) mBuffer->AddRef();
    UpdateClip();
    uint32_t first, second;
    source->GetDelays(&first, &second);
    FadeTo(0xff, -static_cast<int32_t>(second));
    return true;
}

// 0x932aa9 (248 bytes): the buffer drawn into is the window's own, else the first parent's up to a
// self-drawing one, else the graphics system's draw buffer (flag byte 1 clear: the screen). Then that buffer's
// draw context and the local areas.
void cGZWin::UpdateClip()
{
    mTargetBuffer = static_cast<cIGZBuffer *>(GetBuffer());
    mDrawsIntoWindowBuffer = true;
    if (!mTargetBuffer) {
        if (!IsFlagSet(kFlagDrawsItself)) {
            for (ifaces::cIGZWin *parent = AsWin(GetParent()); parent; parent = AsWin(parent->GetParent())) {
                if (cIGZBuffer *buffer = static_cast<cIGZBuffer *>(parent->GetBuffer())) {
                    mTargetBuffer = buffer;
                    break;
                }
                if (parent->IsFlagSet(kFlagDrawsItself)) break;
            }
        }
        if (!mTargetBuffer) {
            ScopedRef graphics;
            AcquireGraphicSystem(&graphics);
            if (graphics.mObject) {
                mTargetBuffer = static_cast<nGZGraphic4::cIGZGraphicSystem *>(graphics.mObject)->ActiveDrawBuffer();
                mDrawsIntoWindowBuffer = false;
            }
            graphics.ReleaseObject();
        }
    }
    cIGZDrawContextAsBuffer *asBuffer = nullptr;
    mDrawContext = nullptr;
    if (mTargetBuffer) {
        if (QueryFace(mTargetBuffer, asBuffer))
            mDrawContext = asBuffer->GetContext();
        if (asBuffer) asBuffer->Release();
    }
    UpdateLocalAreaInTree();
}

// 0x932ba1 (60 bytes)
void cGZWin::UpdateClipInTree()
{
    UpdateClip();
    ChildList *block = LockChildren();
    for (ifaces::cIGZWin *child : block->windows) child->UpdateClipInTree();
    UnlockChildren(block);
}

// 0x933b37 (254 bytes): a buffer with a transparent colour answers itself; otherwise, with flag 0x40, the
// pixel's alpha (or colour 0 in format 2) decides.
bool cGZWin::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    if (!mBuffer) return false;
    uint32_t px = static_cast<uint32_t>(x);
    uint32_t py = static_cast<uint32_t>(y);
    if (mBuffer->GetTransparency()) {
        if (!mBuffer->Lock(0x800)) return false;
        bool transparent = mBuffer->IsPixelTransparent(px, py);
        mBuffer->Unlock(0x800);
        return transparent;
    }
    if (!(mFlags & kFlagBufferAlpha) || !mBuffer->Lock(0x800)) return false;
    uint32_t pixel = mBuffer->GetPixel(px, py);
    mBuffer->Unlock(0x800);
    switch (mBuffer->GetNativeColorType().format) {
    case 2: return pixel == 0;
    case 6: return !(pixel & 0x8000);
    case 7: return !(pixel & 0xf000);
    case 9: return !(pixel & 0xff000000);
    default: return false;
    }
}

// 0x933728 (222 bytes): a new offscreen buffer of that size (format 1) from the draw system, or from the
// graphics system without one. An empty size only drops the buffer.
bool cGZWin::CreateBuffer(int32_t width, int32_t height)
{
    if (width < 1 && height < 1) {
        if (mBuffer) {
            mBuffer->Release();
            mBuffer = nullptr;
        }
        return false;
    }
    ScopedRef drawSystem{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(cIGZDrawSystem::kServiceId, cIGZDrawSystem::kIid, &drawSystem.mObject);
    bool created = false;
    if (drawSystem.mObject) {
        if (mBuffer) {
            mBuffer->Shutdown();
            mBuffer->Release();
            mBuffer = nullptr;
        }
        created = static_cast<cIGZDrawSystem *>(drawSystem.mObject)
                      ->CreateBuffer(&mBuffer, static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1);
    } else {
        if (mBuffer) {
            mBuffer->Shutdown();
        } else if (ifaces::cIGZGraphicSystem *graphics = GetGraphicSystem()) {
            graphics->CreateBuffer(&mBuffer);
        }
        if (mBuffer) {
            if (mBuffer->Init(static_cast<uint32_t>(width), static_cast<uint32_t>(height), 1, ColorFormatBits(1))) {
                created = true;
            } else {
                mBuffer->Release();
                mBuffer = nullptr;
            }
        }
    }
    drawSystem.ReleaseObject();
    return created;
}

// ---- colours ----

// 0x9316c1 (46 bytes)
uint32_t cGZWin::GetNativeBackgroundColor()
{
    return GetGraphicSystem()->ConvertRGBToNative(static_cast<uint8_t>(mBackgroundColor >> 16),
                                                  static_cast<uint8_t>(mBackgroundColor >> 8),
                                                  static_cast<uint8_t>(mBackgroundColor));
}

// 0x932c3a (63 bytes)
void cGZWin::SetNativeBackgroundColor(uint32_t native)
{
    uint8_t red, green, blue;
    GetGraphicSystem()->ConvertNativeToRGB(native, &red, &green, &blue);
    SetBackgroundColor(red, green, blue);
}

// 0x931c34 (45 bytes): through the window's colour converter, else the graphics system (0 without one).
uint32_t cGZWin::ConvertRGBToNative(uint8_t red, uint8_t green, uint8_t blue)
{
    if (mTargetBuffer) return mTargetBuffer->ConvertRGBValueToNative(red, green, blue);
    ifaces::cIGZGraphicSystem *graphics = GetGraphicSystem();
    return graphics ? graphics->ConvertRGBToNative(red, green, blue) : 0;
}

// 0x930a40 (89 bytes): ConvertRGBToNative of 0x??rrggbb.
uint32_t cGZWin::ColorFromRGB(uint32_t color)
{
    uint8_t red = static_cast<uint8_t>(color >> 16);
    uint8_t green = static_cast<uint8_t>(color >> 8);
    uint8_t blue = static_cast<uint8_t>(color);
    if (mTargetBuffer) return mTargetBuffer->ConvertRGBValueToNative(red, green, blue);
    ifaces::cIGZGraphicSystem *graphics = GetGraphicSystem();
    return graphics ? graphics->ConvertRGBToNative(red, green, blue) : 0;
}

// 0x9309db (101 bytes): a native colour as 0xffrrggbb. Without a converter the original returns whatever its
// uninitialised stack bytes held; here those are 0.
uint32_t cGZWin::ColorToRGB(uint32_t native)
{
    uint8_t red = 0, green = 0, blue = 0;
    if (mTargetBuffer) {
        mTargetBuffer->ConvertNativeValueToRGB(native, &red, &green, &blue);
    } else if (ifaces::cIGZGraphicSystem *graphics = GetGraphicSystem()) {
        graphics->ConvertNativeToRGB(native, &red, &green, &blue);
    }
    return 0xff000000u | (static_cast<uint32_t>(red) << 16) | (static_cast<uint32_t>(green) << 8) | blue;
}

// ---- properties and message hooks ----

// 0x931763 (47 bytes): the property, counted for the caller.
bool cGZWin::GetProperty(uint32_t id, ifaces::cIGZVariant **out)
{
    auto it = mProperties.find(id);
    if (it == mProperties.end()) return false;
    *out = it->second;
    it->second->AddRef();
    return true;
}

// 0x932f99 (94 bytes): replaces the property; a null value removes it.
bool cGZWin::SetProperty(uint32_t id, ifaces::cIGZVariant *value)
{
    auto it = mProperties.find(id);
    if (it != mProperties.end()) {
        if (it->second) it->second->Release();
        mProperties.erase(it);
    }
    if (value) {
        value->AddRef();
        mProperties.insert({id, value});
    }
    return true;
}

// 0x930dd8 (72 bytes)
bool cGZWin::VisitProperties(PropertyVisitor visitor, void *context)
{
    for (auto &property : mProperties)
        if (!visitor(this, property.first, property.second, context)) return false;
    return true;
}

// 0x9301a3 (57 bytes)
bool cGZWin::AddMessageHook(ifaces::cIGZWinMessageFilter *hook)
{
    MessageHook ref(hook);
    mMessageHooks.push_back(ref);
    return true;
}

// 0x932637 (130 bytes): while the hooks are being called (CallMessageHooks), the hook is only noted in
// mRemovedHooks, and stays in the list.
bool cGZWin::RemoveMessageHook(ifaces::cIGZWinMessageFilter *hook)
{
    MessageHook ref(hook);
    auto it = std::find_if(mMessageHooks.begin(), mMessageHooks.end(),
                           [&](const MessageHook &each) { return each.Get() == ref.Get(); });
    if (it == mMessageHooks.end()) return false;
    if (mCallingHooks)
        mRemovedHooks.push_back(*it);
    else
        mMessageHooks.erase(it);
    return true;
}

// 0x930cba (69 bytes): each hook in turn until one takes the message.
bool cGZWin::CallMessageHooks(WindowMessage *message)
{
    bool wasCalling = mCallingHooks;
    mCallingHooks = true;
    bool taken = false;
    for (auto it = mMessageHooks.begin(); it != mMessageHooks.end() && !taken; ++it)
        taken = (*it)->FilterMessage(Self(), message);
    mCallingHooks = wasCalling;
    return taken;
}

// Hook-table adapters (src/hook/tables/cGZWin.cpp) for the members defined in this file.
uint32_t __fastcall cGZWinAdapters::Release(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::Release();
}

bool __fastcall cGZWinAdapters::AttachWinMgr(cGZWin *self, void *, ifaces::cIGZWinMgr *winMgr)
{
    [[msvc::forceinline_calls]] return self->cGZWin::AttachWinMgr(winMgr);
}

bool __fastcall cGZWinAdapters::SetKeyboard(cGZWin *self, void *, cIGZKeyboard *keyboard)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetKeyboard(keyboard);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::GetMainWindow(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetMainWindow();
}

bool __fastcall cGZWinAdapters::DestroyWindow(cGZWin *self, void *, ifaces::cIGZWin *window)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DestroyWindow(window);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::WindowAtPoint(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::WindowAtPoint(x, y);
}

bool __fastcall cGZWinAdapters::PostMessageStruct(cGZWin *self, void *, ifaces::cIGZWin *target, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::PostMessageStruct(target, message);
}

bool __fastcall cGZWinAdapters::PostWindowMessage(cGZWin *self, void *, ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3)
{
    [[msvc::forceinline_calls]] return self->cGZWin::PostWindowMessage(target, message, param1, param2, param3);
}

uint32_t __fastcall cGZWinAdapters::CountChildrenMatching(cGZWin *self, void *, cGZWin::WindowFilter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CountChildrenMatching(filter);
}

uint32_t __fastcall cGZWinAdapters::CountChildrenWithID(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CountChildrenWithID(id);
}

uint32_t __fastcall cGZWinAdapters::GetChildCount(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetChildCount();
}

uint32_t __fastcall cGZWinAdapters::CountMatchingInTree(cGZWin *self, void *, cGZWin::WindowFilter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CountMatchingInTree(filter);
}

uint32_t __fastcall cGZWinAdapters::CountWithIDInTree(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CountWithIDInTree(id);
}

uint32_t __fastcall cGZWinAdapters::GetDescendantCount(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetDescendantCount();
}

bool __fastcall cGZWinAdapters::DestroyChildren(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DestroyChildren();
}

bool __fastcall cGZWinAdapters::HasChildWithID(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::HasChildWithID(id);
}

bool __fastcall cGZWinAdapters::HasChild(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::HasChild(child);
}

bool __fastcall cGZWinAdapters::IsAncestorOf(cGZWin *self, void *, ifaces::cIGZWin *window)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsAncestorOf(window);
}

bool __fastcall cGZWinAdapters::BringChildToFrontByID(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::BringChildToFrontByID(id);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::GetChildWindowFromID(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetChildWindowFromID(id);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::GetChildWindowFromIDRecursive(cGZWin *self, void *, uint32_t id)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetChildWindowFromIDRecursive(id);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::FindChild(cGZWin *self, void *, cGZWin::WindowFilter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FindChild(filter);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::FindInTree(cGZWin *self, void *, cGZWin::WindowFilter *filter)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FindInTree(filter);
}

bool __fastcall cGZWinAdapters::GetMatchingChildInterface(cGZWin *self, void *, cGZWin::WindowFilter *filter, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetMatchingChildInterface(filter, iid, out);
}

bool __fastcall cGZWinAdapters::GetMatchingInterfaceInTree(cGZWin *self, void *, cGZWin::WindowFilter *filter, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetMatchingInterfaceInTree(filter, iid, out);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::FindVisibleWindowAt(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FindVisibleWindowAt(x, y);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::FindActiveWindowAt(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FindActiveWindowAt(x, y);
}

ifaces::cIGZWin *__fastcall cGZWinAdapters::FindChildWithKey(cGZWin *self, void *, uint32_t lo, uint32_t hi)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FindChildWithKey(lo, hi);
}

void __fastcall cGZWinAdapters::SetWidth(cGZWin *self, void *, int32_t width)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetWidth(width);
}

void __fastcall cGZWinAdapters::SetHeight(cGZWin *self, void *, int32_t height)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetHeight(height);
}

void __fastcall cGZWinAdapters::SetSize(cGZWin *self, void *, int32_t width, int32_t height)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetSize(width, height);
}

void __fastcall cGZWinAdapters::SetSizeFrom(cGZWin *self, void *, const int32_t *size)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetSizeFrom(size);
}

void __fastcall cGZWinAdapters::MoveTo(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveTo(x, y);
}

void __fastcall cGZWinAdapters::MoveBy(cGZWin *self, void *, int32_t dx, int32_t dy)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveBy(dx, dy);
}

void __fastcall cGZWinAdapters::UpdateAnchors(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateAnchors();
}

void __fastcall cGZWinAdapters::ScreenToWindow(cGZWin *self, void *, int32_t *x, int32_t *y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ScreenToWindow(x, y);
}

bool __fastcall cGZWinAdapters::ConvertPointTo(cGZWin *self, void *, ifaces::cIGZWin *other, int32_t *x, int32_t *y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ConvertPointTo(other, x, y);
}

void __fastcall cGZWinAdapters::UpdateScreenArea(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateScreenArea();
}

void __fastcall cGZWinAdapters::UpdateLocalArea(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateLocalArea();
}

void __fastcall cGZWinAdapters::CenterIn(cGZWin *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CenterIn(rect);
}

void __fastcall cGZWinAdapters::CenterInOptional(cGZWin *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CenterInOptional(rect);
}

bool __fastcall cGZWinAdapters::ContainsParentPoint(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ContainsParentPoint(x, y);
}

bool __fastcall cGZWinAdapters::IsVisible(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsVisible();
}

bool __fastcall cGZWinAdapters::IsVisibleInTree(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsVisibleInTree();
}

bool __fastcall cGZWinAdapters::IsEnabled(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsEnabled();
}

bool __fastcall cGZWinAdapters::SetCaption(cGZWin *self, void *, const cIGZString *text)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetCaption(text);
}

bool __fastcall cGZWinAdapters::HasKey(cGZWin *self, void *, uint32_t lo, uint32_t hi)
{
    [[msvc::forceinline_calls]] return self->cGZWin::HasKey(lo, hi);
}

void __fastcall cGZWinAdapters::UpdateCursor(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateCursor();
}

void __fastcall cGZWinAdapters::SetDelays(cGZWin *self, void *, uint32_t first, uint32_t second)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetDelays(first, second);
}

void __fastcall cGZWinAdapters::GetDelays(cGZWin *self, void *, uint32_t *first, uint32_t *second)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetDelays(first, second);
}

void __fastcall cGZWinAdapters::SetOwner(cGZWin *self, void *, cIGZUnknown *owner)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetOwner(owner);
}

uint32_t __fastcall cGZWinAdapters::GetNativeBackgroundColor(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetNativeBackgroundColor();
}

void __fastcall cGZWinAdapters::SetNativeBackgroundColor(cGZWin *self, void *, uint32_t native)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetNativeBackgroundColor(native);
}

uint32_t __fastcall cGZWinAdapters::ConvertRGBToNative(cGZWin *self, void *, uint8_t red, uint8_t green, uint8_t blue)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ConvertRGBToNative(red, green, blue);
}

uint32_t __fastcall cGZWinAdapters::ColorFromRGB(cGZWin *self, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ColorFromRGB(color);
}

uint32_t __fastcall cGZWinAdapters::ColorToRGB(cGZWin *self, void *, uint32_t native)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ColorToRGB(native);
}

bool __fastcall cGZWinAdapters::GetProperty(cGZWin *self, void *, uint32_t id, ifaces::cIGZVariant **out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetProperty(id, out);
}

bool __fastcall cGZWinAdapters::SetProperty(cGZWin *self, void *, uint32_t id, ifaces::cIGZVariant *value)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetProperty(id, value);
}

bool __fastcall cGZWinAdapters::VisitProperties(cGZWin *self, void *, cGZWin::PropertyVisitor visitor, void *context)
{
    [[msvc::forceinline_calls]] return self->cGZWin::VisitProperties(visitor, context);
}

bool __fastcall cGZWinAdapters::AddMessageHook(cGZWin *self, void *, ifaces::cIGZWinMessageFilter *hook)
{
    [[msvc::forceinline_calls]] return self->cGZWin::AddMessageHook(hook);
}

bool __fastcall cGZWinAdapters::RemoveMessageHook(cGZWin *self, void *, ifaces::cIGZWinMessageFilter *hook)
{
    [[msvc::forceinline_calls]] return self->cGZWin::RemoveMessageHook(hook);
}

bool __fastcall cGZWinAdapters::CallMessageHooks(cGZWin *self, void *, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CallMessageHooks(message);
}

bool __fastcall cGZWinAdapters::FitRect(cGZWin *self, void *, int32_t *rect, int32_t margin)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FitRect(rect, margin);
}

bool __fastcall cGZWinAdapters::SendWindowMessage(cGZWin *self, void *, ifaces::cIGZWin *target, uint32_t message, uint32_t param1, uint32_t param2, uint32_t param3)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SendWindowMessage(target, message, param1, param2, param3);
}

bool __fastcall cGZWinAdapters::SendMessageStruct(cGZWin *self, void *, ifaces::cIGZWin *target, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SendMessageStruct(target, message);
}

bool __fastcall cGZWinAdapters::DoMessage(cGZWin *self, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DoMessage(message);
}

bool __fastcall cGZWinAdapters::OwnerHandles(cGZWin *self, void *, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::OwnerHandles(message);
}

bool __fastcall cGZWinAdapters::HandleMessage(cGZWin *self, void *, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::HandleMessage(message);
}

bool __fastcall cGZWinAdapters::OnFocusGained(cGZWin *self, void *, ifaces::cIGZWin *previous)
{
    [[msvc::forceinline_calls]] return self->cGZWin::OnFocusGained(previous);
}

bool __fastcall cGZWinAdapters::RouteMouseMessage(cGZWin *self, void *, WindowMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWin::RouteMouseMessage(message);
}

bool __fastcall cGZWinAdapters::InsertChild(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::InsertChild(child);
}

bool __fastcall cGZWinAdapters::RemoveChild(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::RemoveChild(child);
}

bool __fastcall cGZWinAdapters::SetParent(cGZWin *self, void *, ifaces::cIGZWin *parent)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetParent(parent);
}

bool __fastcall cGZWinAdapters::RemoveAndDestroyChild(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::RemoveAndDestroyChild(child);
}

bool __fastcall cGZWinAdapters::BringToFront(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::BringToFront();
}

bool __fastcall cGZWinAdapters::MoveToEnd(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveToEnd();
}

bool __fastcall cGZWinAdapters::BringChildToFront(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::BringChildToFront(child);
}

bool __fastcall cGZWinAdapters::MoveChildToEnd(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveChildToEnd(child);
}

bool __fastcall cGZWinAdapters::MoveChildTowardStart(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveChildTowardStart(child);
}

bool __fastcall cGZWinAdapters::MoveChildTowardEnd(cGZWin *self, void *, ifaces::cIGZWin *child)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveChildTowardEnd(child);
}

bool __fastcall cGZWinAdapters::MoveNextTo(cGZWin *self, void *, ifaces::cIGZWin *sibling, bool before)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveNextTo(sibling, before);
}

bool __fastcall cGZWinAdapters::MoveChildNextTo(cGZWin *self, void *, ifaces::cIGZWin *child, ifaces::cIGZWin *sibling, bool before)
{
    [[msvc::forceinline_calls]] return self->cGZWin::MoveChildNextTo(child, sibling, before);
}

bool __fastcall cGZWinAdapters::VisitChildren(cGZWin *self, void *, uint32_t iid, cGZWin::ChildVisitor visitor, void *context)
{
    [[msvc::forceinline_calls]] return self->cGZWin::VisitChildren(iid, visitor, context);
}

bool __fastcall cGZWinAdapters::GetChildInterface(cGZWin *self, void *, uint32_t id, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetChildInterface(id, iid, out);
}

bool __fastcall cGZWinAdapters::GetChildInterfaceRecursive(cGZWin *self, void *, uint32_t id, uint32_t iid, void **out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetChildInterfaceRecursive(id, iid, out);
}

void __fastcall cGZWinAdapters::SetAreaRect(cGZWin *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetAreaRect(rect);
}

void __fastcall cGZWinAdapters::SetArea(cGZWin *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetArea(left, top, right, bottom);
}

void __fastcall cGZWinAdapters::SetAnchorArea(cGZWin *self, void *, const int32_t *rect)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetAnchorArea(rect);
}

void __fastcall cGZWinAdapters::FitToChildren(cGZWin *self, void *, bool recurse, bool allowShrink)
{
    [[msvc::forceinline_calls]] return self->cGZWin::FitToChildren(recurse, allowShrink);
}

bool __fastcall cGZWinAdapters::ContainsScreenPoint(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ContainsScreenPoint(x, y);
}

void __fastcall cGZWinAdapters::UpdateLocalAreaInTree(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateLocalAreaInTree();
}

bool __fastcall cGZWinAdapters::ContainsPoint(cGZWin *self, void *, uint32_t x, uint32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::ContainsPoint(x, y);
}

void __fastcall cGZWinAdapters::Invalidate(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::Invalidate();
}

uint32_t __fastcall cGZWinAdapters::SetFlag(cGZWin *self, void *, uint32_t mask, uint32_t value)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetFlag(mask, value);
}

bool __fastcall cGZWinAdapters::DrawTree(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DrawTree();
}

void __fastcall cGZWinAdapters::UpdateClip(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateClip();
}

void __fastcall cGZWinAdapters::UpdateClipInTree(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::UpdateClipInTree();
}

bool __fastcall cGZWinAdapters::IsBufferPixelTransparent(cGZWin *self, void *, int32_t x, int32_t y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsBufferPixelTransparent(x, y);
}

bool __fastcall cGZWinAdapters::CreateBuffer(cGZWin *self, void *, int32_t width, int32_t height)
{
    [[msvc::forceinline_calls]] return self->cGZWin::CreateBuffer(width, height);
}

void __fastcall cGZWinAdapters::PlaceRelativeTo(cGZWin *self, void *, ifaces::cIGZWin *other, uint32_t placement, int32_t dx, int32_t dy)
{
    [[msvc::forceinline_calls]] return self->cGZWin::PlaceRelativeTo(other, placement, dx, dy);
}

bool __fastcall cGZWinAdapters::IsAlignedWith(cGZWin *self, void *, ifaces::cIGZWin *other, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsAlignedWith(other, mask);
}

uint32_t __fastcall cGZWinAdapters::GetAlignment(cGZWin *self, void *, ifaces::cIGZWin *other)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetAlignment(other);
}

bool __fastcall cGZWinAdapters::SetActiveChain(cGZWin *self, void *, bool on)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetActiveChain(on);
}

bool __fastcall cGZWinAdapters::DrawWindow(cGZWin *self, void *, cGZWin::WinDrawState *state)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DrawWindow(state);
}

bool __fastcall cGZWinAdapters::DrawBuffer(cGZWin *self, void *, cGZWin::WinDrawState *state)
{
    [[msvc::forceinline_calls]] return self->cGZWin::DrawBuffer(state);
}
