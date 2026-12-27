// cTSWinProcFamilyTree: its life, messages, buttons and drag and drop (src/ui/cTSWinProcFamilyTree.h).
#include "ui/cTSWinProcFamilyTree.h"

#include "game/vtable.h"
#include "gz/GraphicsClassIds.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZCursor.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ts/cTSNeighbor.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cGZWinDragAndDropManager.h"
#include "ui/cGZWinGen.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTSWinProcFamilyTree_Constructor=??0cTSWinProcFamilyTree@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyTree_Destructor=??1cTSWinProcFamilyTree@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyTree_vftable=??_7cTSWinProcFamilyTree@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyTree_face_vftable=??_7cTSWinProcFamilyTree@@6BcITSWinProcFamilyTree@@@")

using namespace family_tree;

namespace {

// Modal results.
constexpr uint32_t kAccepted = 1;
constexpr uint32_t kCancelled = 0xffffffff;

void ShowCursor(uint32_t cursorId)
{
    const WindowManagerRef windows;
    As<cIGZCursorManager>(windows->GetCursorManager())->GetCursor(cursorId)->SetCursor(true);
}

// The Sim of a portrait, by its button; 0 for another window.
uint32_t GetPersonId(ifaces::cIGZWin *button)
{
    uint32_t id = 0;
    GetWindowUint32(button, cTSWinProcFamilyTree::kPersonIdProperty, &id);
    return id;
}

bool IsButton(ifaces::cIGZWin *window)
{
    cRZAutoRefCount<cIGZWinBtn> button;
    return window->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid());
}

// The image of a bitmap window beside `button`.
bool GetSiblingImage(ifaces::cIGZWin *button, uint32_t id, cRZAutoRefCount<cIGZBuffer> &image)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    As<ifaces::cIGZWin>(button->GetParent())->GetChildInterface(id, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    return bitmap && bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
}

} // namespace

// ---- life -----------------------------------------------------------------------------------------------------------

cTSWinProcFamilyTree::Person &cTSWinProcFamilyTree::Person::operator=(const Person &other)
{
    mId = other.mId;
    mAge = other.mAge;
    mGender = other.mGender;
    mSpecies = other.mSpecies;
    mName = static_cast<const cIGZString &>(other.mName);
    mPortrait = other.mPortrait;
    mTies = other.mTies;
    mWindow = other.mWindow;
    mSiblingsArea = other.mSiblingsArea;
    mCoupleArea = other.mCoupleArea;
    return *this;
}

cTSWinProcFamilyTree::cTSWinProcFamilyTree() {}

cTSWinProcFamilyTree::~cTSWinProcFamilyTree() noexcept {}

cITSWinProcFamilyTree *__cdecl cTSWinProcFamilyTree::Create() { return new cTSWinProcFamilyTree; }

bool cTSWinProcFamilyTree::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcFamilyTree::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFamilyTree *>(this);
    AddRef();
    return true;
}

// 0x5d10f9
void cTSWinProcFamilyTree::Init(ifaces::cIGZWin *owner, ifaces::cIGZWin *treeWindow, const IdList &ids, bool center,
                                bool draggable)
{
    mOwner = owner;
    if (treeWindow) mTreeWindow = treeWindow;
    mTreeWindow->Hide();
    mTreeArea = AreaOf(mTreeWindow);
    mCenter = center;
    mDraggable = draggable;
    mFitWindow = true;
    mPeople.clear();

    cITSGlobals *const globals = TSGlobals();
    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const allTies = As<cITSFamilyRelationshipArray>(globals->GetUnidentified84());
    auto *const neighbors = globals->GetNeighborManager();
    auto *const thumbnails =
        As<cITSUIThumbnailService>(static_cast<cITSUIServiceManager *>(services.mObject)->GetService3());
    for (const uint32_t id : ids) {
        auto *const neighbor = As<cITSNeighbor>(neighbors->GetNeighbor(static_cast<int32_t>(id), 1));
        auto *const ties = As<cITSFamilyRelationship>(allTies->GetRelationship(static_cast<uint16_t>(id)));
        if (!neighbor) continue;
        Person person;
        person.mId = id;
        GZCOM()->GetClassObject(cTSFamilyRelationship::kClassId, cTSFamilyRelationship::kInterfaceId,
                                person.mTies.AsPPVoid());
        if (ties) CopyTies(ties, person.mTies.Get());
        thumbnails->GetSimThumbnail(neighbor->GetPersonDataId(), cIGZBuffer::kIid, person.mPortrait.AsPPVoid());
        person.mAge = static_cast<int16_t>(neighbor->GetAttribute(cTSNeighbor::kAgeAttribute));
        person.mGender = static_cast<int16_t>(neighbor->GetAttribute(cTSNeighbor::kGenderAttribute));
        person.mSpecies = neighbor->GetSpeciesMask();
        As<ifaces::NbrPersonData>(neighbor->GetPersonData())->GetFirstName(&person.mName);
        mPeople[id] = person;
    }
    services.ReleaseObject();
}

void cTSWinProcFamilyTree::Clear()
{
    mSelected = kNobody;
    mPeople.clear();
}

// ---- messages -------------------------------------------------------------------------------------------------------

// 0x5cfc0d
bool cTSWinProcFamilyTree::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kKeyDown:
        if (message->param1 != kKeyEscape) break;
        OnCancel(window, 0);
        return true;
    case WindowMessage::kFocusGained:
        return true;
    case cGZWinGen::kPaintMessage:
        if (mFitWindow) {
            const cGZRect area = AreaOf(mTreeWindow);
            if (!(area == mTreeArea)) GrowWithTree(area);
        }
        CenterOnScreen();
        break;
    default:
        break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// The dialog grows by what the tree window did, and its two buttons keep their place under the tree.
void cTSWinProcFamilyTree::GrowWithTree(const cGZRect &area)
{
    const int32_t dx = (area.right - area.left) - (mTreeArea.right - mTreeArea.left);
    const int32_t dy = (area.bottom - area.top) - (mTreeArea.bottom - mTreeArea.top);
    mWindow->SetSize(mWindow->GetWidth() + dx, mWindow->GetHeight() + dy);
    mTreeArea = area;
    for (const uint32_t id : {kCancelButton, kAcceptButton}) {
        if (auto *const button = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromID(id))) {
            button->MoveTo(button->GetLeft() + dx / 2, button->GetTop() + dy);
        }
    }
}

// Puts the dialog in the middle of the main window, and its background over all of that.
void cTSWinProcFamilyTree::CenterOnScreen()
{
    const WindowManagerRef windows;
    auto *const main = As<ifaces::cIGZWin>(windows->GetMainWindow());
    const cGZRect screen = AreaOf(main);
    const int32_t x = (main->GetWidth() - mWindow->GetWidth()) / 2;
    const int32_t y = (main->GetHeight() - mWindow->GetHeight()) / 2;
    if (x != mWindow->GetLeft() || y != mWindow->GetTop()) mWindow->MoveTo(x, y);

    if (auto *const background = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kBackground))) {
        const int32_t left = mWindow->GetLeft();
        const int32_t top = mWindow->GetTop();
        background->SetArea(-left, -top, screen.right - screen.left - left, screen.bottom - screen.top - top);
    }
}

// 0x5d2a76
bool cTSWinProcFamilyTree::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return true;
    mWindow->Hide();
    if (!mTreeWindow) mTreeWindow = mWindow;
    mTreeWindow->SetVisible(1);
    RegisterButton(kAcceptButton, static_cast<ButtonHandler>(&cTSWinProcFamilyTree::OnAccept));
    RegisterButton(kCancelButton, static_cast<ButtonHandler>(&cTSWinProcFamilyTree::OnCancel));

    mDragFilter = new cTSWinDragAndDropMessageFilter;
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragStarted, &OnDragStarted, this);
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragDropped, &OnDragDropped, this);
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragCanceled, &OnDragCanceled, this);
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragMove, &OnDragMoved, this);
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragEnter, &OnDragEntered, this);
    mDragFilter->SetHandler(cGZWinDragAndDropManager::kMsgDragExit, &OnDragExited, this);
    mDragFilter->SetHandler(WindowMessage::kMouseEnter, &OnMouseOver, this);
    mDragFilter->SetHandler(WindowMessage::kMouseExit, &OnMouseOver, this);

    Rebuild();
    CenterOnScreen();
    return true;
}

// 0x5d330d
bool cTSWinProcFamilyTree::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mTreeWindow = nullptr;
    mButtonHandlers.clear();
    mPeople.clear();
    mBands.clear();
    mDragFilter = nullptr;
    return true;
}

// 0x5d327b
bool cTSWinProcFamilyTree::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (static_cast<uint32_t>(message->param1)) {
    case kButtonClicked:
        return OnButtonClick(window, message);
    case kRebuildTree:
        Rebuild();
        return true;
    default:
        return false;
    }
}

// 0x5d3157: one of the dialog's buttons, or a Sim's portrait.
bool cTSWinProcFamilyTree::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!mWindow) return false;
    const auto buttonId = static_cast<uint32_t>(message->param2);
    const auto found = mButtonHandlers.find(buttonId);
    if (found != mButtonHandlers.end()) {
        const ButtonHandler handler = found->second;
        ShowCursor(cRZCursorManager::kWait);
        (this->*handler)(window, buttonId);
        ShowCursor(cRZCursorManager::kArrow);
        return true;
    }
    if (!Select(buttonId)) return false;
    if (mOwner) DeliverNewMessage(mOwner, WindowMessage::kCommand, kSimSelected, mSelected, 0);
    return true;
}

bool cTSWinProcFamilyTree::Select(uint32_t id)
{
    if (!FindPerson(id)) return false;
    mSelected = id;
    return true;
}

void cTSWinProcFamilyTree::RegisterButton(uint32_t buttonId, ButtonHandler handler)
{
    mButtonHandlers[buttonId] = handler;
}

// 0x5d101d
void cTSWinProcFamilyTree::OnAccept(ifaces::cIGZWin *, uint32_t)
{
    if (mOwner) {
        auto *const allTies = As<cITSFamilyRelationshipArray>(TSGlobals()->GetUnidentified84());
        for (const auto &[id, person] : mPeople) {
            allTies->SetRelationship(static_cast<uint16_t>(id), As<ifaces::cITSFamilyRelationship>(person.mTies.Get()));
        }
        WindowMessage accepted{};
        accepted.id = WindowMessage::kCommand;
        accepted.param1 = static_cast<int32_t>(kTiesAccepted);
        accepted.object2 = static_cast<cITSWinProcFamilyTree *>(this);
        DeliverMessage(mOwner, &accepted);
    }
    ServiceCallWithHeld(mWindow, kAccepted);
}

void cTSWinProcFamilyTree::OnCancel(ifaces::cIGZWin *, uint32_t) { ServiceCallWithHeld(mWindow, kCancelled); }

// ---- drag and drop --------------------------------------------------------------------------------------------------

// 0x5d2001
void cTSWinProcFamilyTree::SetEditing(bool editing, ifaces::cIGZWin *source)
{
    mEditing = editing;
    if (source) source->SetFlag(cGZWin::kFlagEnabled, !editing);
}

// 0x5ce328. The original looks both Sims up, and answers true whatever it finds.
bool cTSWinProcFamilyTree::CanRelate(uint32_t, uint32_t) { return true; }

// 0x5d0235: the portrait in its frame is what the player drags about.
bool __cdecl cTSWinProcFamilyTree::OnDragStarted(void *, DragMessage *message, void *context)
{
    if (!context) return false;
    auto *const drag = static_cast<cGZWinDragData *>(message->mData);
    static_cast<cTSWinProcFamilyTree *>(context)->SetEditing(true, drag->mSourceWin.Get());

    cRZAutoRefCount<cIGZBuffer> portrait;
    cRZAutoRefCount<cIGZBuffer> frame;
    if (!GetSiblingImage(drag->mSourceWin.Get(), kPersonPortrait, portrait) ||
        !GetSiblingImage(drag->mSourceWin.Get(), kPersonFrame, frame)) {
        return false;
    }
    cRZAutoRefCount<cIGZDrawContext> drawing;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(gfxclassid::cGZDrawContextId(), cIGZDrawContext::kIid, drawing.AsPPVoid()))) {
        return false;
    }
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!ui_image::CopyBuffer(frame.Get(), cIGZBuffer::kIid, picture.AsPPVoid())) return false;

    drawing->SetTarget(picture.Get());
    drawing->SetBlendMode(cIGZDrawContext::kBlendAlpha);
    drawing->SetTextureModulate(1);
    drawing->SetPremultipliedAlpha(1);
    drawing->SetColor(0xffffffff);
    // The portrait goes in the middle of the frame, which is no smaller.
    const cGZRect &source = *portrait->GetBoundsPtr();
    const auto left = static_cast<int32_t>((picture->GetWidth() - portrait->GetWidth()) / 2);
    const auto top = static_cast<int32_t>((picture->GetHeight() - portrait->GetHeight()) / 2);
    const cGZRect target = {left, top, left + (source.right - source.left), top + (source.bottom - source.top)};
    drawing->DrawTextureStretched(portrait.Get(), &source, &target);
    drag->mDragBuffer = picture;
    drag->mDropBuffer = picture;
    return false;
}

// 0x5cff7f
bool __cdecl cTSWinProcFamilyTree::OnDragDropped(void *window, DragMessage *message, void *context)
{
    auto *const tree = static_cast<cTSWinProcFamilyTree *>(context);
    const auto *const drag = static_cast<const cGZWinDragData *>(message->mData);
    ifaces::cIGZWin *const target = drag->mTargetWin.Get();
    if (target == window) {
        tree->EditRelationship(GetPersonId(drag->mSourceWin.Get()), GetPersonId(target));
        WindowMessage leave{};
        leave.id = WindowMessage::kMouseExit;
        target->DoMessage(&leave);
    }
    if (tree) tree->SetEditing(false, drag->mSourceWin.Get());
    return true;
}

// 0x5cff60
bool __cdecl cTSWinProcFamilyTree::OnDragCanceled(void *, DragMessage *message, void *context)
{
    const auto *const drag = static_cast<const cGZWinDragData *>(message->mData);
    if (context) static_cast<cTSWinProcFamilyTree *>(context)->SetEditing(false, drag->mSourceWin.Get());
    return true;
}

bool __cdecl cTSWinProcFamilyTree::OnDragMoved(void *, DragMessage *, void *) { return true; }

// 0x5d001b: the portrait under the dragged one lights up as if the mouse were over it.
bool __cdecl cTSWinProcFamilyTree::OnDragEntered(void *window, DragMessage *message, void *context)
{
    const auto *const drag = static_cast<const cGZWinDragData *>(message->mData);
    ifaces::cIGZWin *const target = drag->mTargetWin.Get();
    if (target != window || !IsButton(target)) return false;
    if (static_cast<cTSWinProcFamilyTree *>(context)->CanRelate(GetPersonId(drag->mSourceWin.Get()),
                                                                GetPersonId(target))) {
        WindowMessage enter{};
        enter.id = WindowMessage::kMouseEnter;
        target->DoMessage(&enter);
    }
    return true;
}

// 0x5d00ed
bool __cdecl cTSWinProcFamilyTree::OnDragExited(void *window, DragMessage *message, void *)
{
    const auto *const drag = static_cast<const cGZWinDragData *>(message->mData);
    if (drag->mSourceWin.Get() == window || drag->mTargetWin.Get() == window) return false;
    auto *const left = As<ifaces::cIGZWin>(window);
    if (!IsButton(left)) return false;
    WindowMessage leave{};
    leave.id = WindowMessage::kMouseExit;
    left->DoMessage(&leave);
    return true;
}

// 0x5d017f: a hand over the portraits, unless one is being dragged.
bool __cdecl cTSWinProcFamilyTree::OnMouseOver(void *window, DragMessage *message, void *context)
{
    if (!window || !context || static_cast<cTSWinProcFamilyTree *>(context)->IsEditing()) return false;
    if (message->mId != WindowMessage::kMouseEnter && message->mId != WindowMessage::kMouseExit) return false;
    const WindowManagerRef windows;
    const uint32_t cursor =
        message->mId == WindowMessage::kMouseEnter ? cRZCursorManager::kHand : cRZCursorManager::kArrow;
    As<ifaces::cIGZWin>(window)->SetCursor(As<cIGZCursorManager>(windows->GetCursorManager())->GetCursor(cursor), true);
    return false;
}
