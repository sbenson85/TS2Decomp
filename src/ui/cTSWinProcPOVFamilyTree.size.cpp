// cTSWinProcPOVFamilyTree: its life and messages, who is in the tree, and the portraits
// (src/ui/cTSWinProcPOVFamilyTree.h).
#include "ui/cTSWinProcPOVFamilyTree.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinScrollbar2.h"
#include "gz/cRZCursor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamilyRelationshipArray.h"
#include "ui/FamilyTreeParts.h"
#include "ui/cGZWinGen.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcPOVFamilyTree_Constructor=??0cTSWinProcPOVFamilyTree@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcPOVFamilyTree_Destructor=??1cTSWinProcPOVFamilyTree@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPOVFamilyTree_vftable=??_7cTSWinProcPOVFamilyTree@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcPOVFamilyTree_face_vftable=??_7cTSWinProcPOVFamilyTree@@6BcITSWinProcPOVFamilyTree@@@")

using namespace family_tree;

namespace {

constexpr uint32_t kCancelled = 0xffffffff; // a modal result

// A neighbour's attribute, whose lowest bit is set for the dead.
constexpr int32_t kGhostFlagsAttribute = 0x44;
constexpr uint32_t kIsGhost = 1;

constexpr uint32_t kLockForPixels = 0x8080; // cIGZBuffer::Lock

constexpr int32_t kDefaultMargin = 5; // around the tree
constexpr int32_t kDefaultShadowX = 0x19;
constexpr int32_t kDefaultShadowY = 5;

using BitmapRef = cRZAutoRefCount<cIGZWinBitmap>;
using BufferRef = cRZAutoRefCount<cIGZBuffer>;

void ShowCursor(uint32_t cursorId)
{
    const WindowManagerRef windows;
    As<cIGZCursorManager>(windows->GetCursorManager())->GetCursor(cursorId)->SetCursor(true);
}

cITSNeighbor *GetNeighbor(uint16_t simId)
{
    return As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->GetNeighbor(simId, 1));
}

int32_t GetIntOr(const cTSUIPropertyTable &properties, const char *key, int32_t fallback)
{
    return properties.Has(key) ? properties.GetInt(key) : fallback;
}

uint32_t GetNumberOr(const cTSUIPropertyTable &properties, const char *key, uint32_t fallback)
{
    return properties.Has(key) ? properties.GetNumber(key, false) : fallback;
}

BitmapRef GetBitmap(ifaces::cIGZWin *window, uint32_t id)
{
    BitmapRef bitmap;
    window->GetChildInterfaceRecursive(id, cIGZWinBitmap::kIID, bitmap.AsPPVoid());
    return bitmap;
}

// The person data ids of those Sims who are neighbours still.
cTSWinProcPOVFamilyTree::IdVector GetPersonDataIds(const SimIdVector &sims)
{
    cTSWinProcPOVFamilyTree::IdVector ids;
    for (const uint16_t sim : sims) {
        if (cITSNeighbor *const neighbor = GetNeighbor(sim)) ids.push_back(neighbor->GetPersonDataId());
    }
    return ids;
}

void ShowPortrait(cITSUIThumbnailService &thumbnails, cITSNeighbor &neighbor, cIGZWinBitmap *bitmap, cIGZBuffer *mask)
{
    BufferRef portrait;
    thumbnails.GetSimThumbnail(neighbor.GetPersonDataId(), cIGZBuffer::kIid, portrait.AsPPVoid());
    if (!bitmap || !portrait) return;

    auto *const window = As<ifaces::cIGZWin>(bitmap->GetWindow());
    const auto width = static_cast<uint32_t>(window->GetWidth());
    const auto height = static_cast<uint32_t>(window->GetHeight());
    BufferRef picture;
    if (portrait->GetWidth() == width && portrait->GetHeight() == height) picture = portrait;
    else ui_image::FitBuffer(portrait.Get(), width, height, cIGZBuffer::kIid, picture.AsPPVoid());
    if (!picture) return;
    if (mask) ui_image::ApplyAlphaMask(mask, picture.Get());
    if (neighbor.GetAttribute(kGhostFlagsAttribute) & kIsGhost) cTSWinProcPOVFamilyTree::MakeGray(picture.Get());
    bitmap->SetImage(As<cIGZLegacyImage>(picture.Get()));
}

void ShowShadow(cITSUIThumbnailService &thumbnails, cITSNeighbor &neighbor, cIGZWinBitmap *bitmap, cIGZBuffer *mask,
                const cTSUIPropertyTable &properties)
{
    if (!bitmap) return;
    const int32_t offsetX = GetIntOr(properties, "kShadowXOffset", kDefaultShadowX);
    const int32_t offsetY = GetIntOr(properties, "kShadowYOffset", kDefaultShadowY);
    auto *const window = As<ifaces::cIGZWin>(bitmap->GetWindow());
    BufferRef shadow;
    thumbnails.GetScaledSimShadow(neighbor.GetPersonDataId(), window->GetWidth(), window->GetHeight(), offsetX, offsetY,
                                  cIGZBuffer::kIid, shadow.AsPPVoid(), false, false);
    if (!shadow) return;
    if (mask) ui_image::ApplyAlphaMask(mask, shadow.Get());
    bitmap->SetImage(As<cIGZLegacyImage>(shadow.Get()));
}

} // namespace

// ---- life -----------------------------------------------------------------------------------------------------------

cTSWinProcPOVFamilyTree::cTSWinProcPOVFamilyTree() {}

cTSWinProcPOVFamilyTree::~cTSWinProcPOVFamilyTree() noexcept {}

cITSWinProcPOVFamilyTree *__cdecl cTSWinProcPOVFamilyTree::Create() { return new cTSWinProcPOVFamilyTree; }

bool cTSWinProcPOVFamilyTree::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcPOVFamilyTree::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcPOVFamilyTree *>(this);
    AddRef();
    return true;
}

void cTSWinProcPOVFamilyTree::SetView(cIGZUnknown *window, uint32_t personDataId)
{
    if (window) {
        mTreeWindow = As<ifaces::cIGZWin>(window);
        mTreeArea = AreaOf(mTreeWindow);
    }
    mPersonDataId = personDataId;
}

// ---- messages -------------------------------------------------------------------------------------------------------

// 0x5d4949
bool cTSWinProcPOVFamilyTree::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->id) {
    case WindowMessage::kKeyDown:
        if (message->param1 != kKeyEscape) break;
        OnCancel(window, 0);
        return true;
    case WindowMessage::kFocusGained:
        return true;
    case kScrollBarMoved: {
        const auto scrollBar = static_cast<uint32_t>(message->param2);
        const auto offset = static_cast<int32_t>(message->param3);
        if (scrollBar == kVerticalScrollBar) {
            mCanvas->MoveTo(mCanvas->GetLeft(), -offset);
        } else if (scrollBar == kHorizontalScrollBar) {
            mCanvas->MoveTo(-offset, mCanvas->GetTop());
        } else {
            break;
        }
        mCanvas->Invalidate();
        return true;
    }
    case cGZWinGen::kPaintMessage:
        CenterOnScreen();
        break;
    default:
        break;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

void cTSWinProcPOVFamilyTree::CenterOnScreen()
{
    const WindowManagerRef windows;
    auto *const main = As<ifaces::cIGZWin>(windows->GetMainWindow());
    const int32_t x = (main->GetWidth() - mWindow->GetWidth()) / 2;
    const int32_t y = (main->GetHeight() - mWindow->GetHeight()) / 2;
    if (x != mWindow->GetLeft() || y != mWindow->GetTop()) mWindow->MoveTo(x, y);
}

// 0x5d69bf
bool cTSWinProcPOVFamilyTree::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return true;
    mProperties.LoadFromWindow(As<cIGZWin>(mWindow));
    mGenerationGap = static_cast<int32_t>(GetNumberOr(mProperties, "kVerticalSpacing", kDefaultGenerationGap));
    mAncestorLevels = GetNumberOr(mProperties, "kNumLevelsRecurseAncestors", kGenerations);
    mDescendantLevels = GetNumberOr(mProperties, "kNumLevelsRecurseDescendants", kGenerations);
    mWindow->SetFlag(cGZWin::kFlagFades, 1);
    if (!mTreeWindow) mTreeWindow = mWindow;
    if (auto *const title = As<cIGZWin>(mWindow->GetChildWindowFromID(kTitle))) mTitleFormat = *title->GetCaption();
    ShowPerson(mPersonDataId);
    RegisterButton(kCancelButton, static_cast<ButtonHandler>(&cTSWinProcPOVFamilyTree::OnCancel));
    CenterOnScreen();
    return true;
}

// 0x5d6ce7
bool cTSWinProcPOVFamilyTree::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mTreeWindow = nullptr;
    mCanvas = nullptr;
    mPeople.clear();
    mButtonHandlers.clear();
    mProperties.mProperties.clear();
    return true;
}

bool cTSWinProcPOVFamilyTree::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<uint32_t>(message->param1) == kButtonClicked && OnButtonClick(window, message);
}

// 0x5d6ba9: one of the dialog's buttons, or the portrait of a Sim, whose tree it shows from here on.
bool cTSWinProcPOVFamilyTree::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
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
    if (buttonId != kPersonButton) {
        ShowPerson(buttonId);
        return false;
    }
    // The highlight's button stays pressed.
    if (auto *const highlight = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kHighlight))) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (highlight->GetChildInterfaceRecursive(kPersonButton, cIGZWinBtn::kIID, button.AsPPVoid())) button->SetOn();
    }
    return false;
}

void cTSWinProcPOVFamilyTree::RegisterButton(uint32_t buttonId, ButtonHandler handler)
{
    mButtonHandlers[buttonId] = handler;
}

void cTSWinProcPOVFamilyTree::OnCancel(ifaces::cIGZWin *, uint32_t) { ServiceCallWithHeld(mWindow, kCancelled); }

// 0x5d5d65
bool cTSWinProcPOVFamilyTree::ShowPerson(uint32_t personDataId)
{
    mPersonDataId = personDataId;
    CollectPeople();
    Build();
    const auto found = mPeople.find(personDataId);
    if (found == mPeople.end() || !mWindow) return false;
    if (auto *const title = As<cIGZWin>(mWindow->GetChildWindowFromID(kTitle))) {
        cRZString name;
        found->second.mNeighbor->BuildDisplayName(&name);
        cRZString caption;
        caption.Sprintf(mTitleFormat.ToChar(), name.ToChar());
        title->SetCaption(&caption);
    }
    return false;
}

// ---- who is in the tree ---------------------------------------------------------------------------------------------

// 0x5d37e0
void cTSWinProcPOVFamilyTree::CollectPeople()
{
    if (!TSGlobals()) return;
    mPeople.clear();
    mSiblings.clear();
    mSpouses.clear();
    if (!AddPerson(mPersonDataId, nullptr)) return;
    AddSpouse(mPersonDataId, &mSpouses);
    AddSiblings(mPersonDataId, &mSiblings);
}

// 0x5d390b. A Person is assigned by 0x5d3770 and destroyed by 0x5d366a, which the compiler makes.
bool cTSWinProcPOVFamilyTree::AddPerson(uint32_t id, IdVector *ids)
{
    cITSGlobals *const globals = TSGlobals();
    auto *const neighbors = globals->GetNeighborManager();
    auto *const allTies = As<cITSFamilyRelationshipArray>(globals->GetUnidentified84());
    if (!neighbors || !allTies) return false;
    if (mPeople.count(id)) return true;

    auto *const neighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(id));
    if (!neighbor) return false;
    Person person;
    person.mId = id;
    person.mNeighbor = neighbor;
    person.mTies = As<cITSFamilyRelationship>(allTies->GetRelationship(static_cast<uint16_t>(neighbor->GetId())));
    if (ids) ids->push_back(id);
    mPeople[id] = person;
    return true;
}

// 0x5d3a14
bool cTSWinProcPOVFamilyTree::AddSpouse(uint32_t id, IdVector *ids)
{
    const auto found = mPeople.find(id);
    if (!TSGlobals()->GetNeighborManager() || found == mPeople.end() || !found->second.mTies) return false;
    uint16_t spouse = 0;
    if (!found->second.mTies->GetTie(kFamilyTieSpouse, &spouse)) return false;
    cITSNeighbor *const neighbor = GetNeighbor(spouse);
    return neighbor && AddPerson(neighbor->GetPersonDataId(), ids);
}

// 0x5d3854
bool cTSWinProcPOVFamilyTree::AddSiblings(uint32_t id, IdVector *ids)
{
    const auto found = mPeople.find(id);
    if (!TSGlobals()->GetNeighborManager() || found == mPeople.end() || !found->second.mTies) return false;
    SimIdVector siblings;
    if (!found->second.mTies->GetSiblings(&siblings)) return false;
    bool all = true;
    for (const uint32_t sibling : GetPersonDataIds(siblings)) {
        if (!AddPerson(sibling, ids)) all = false;
    }
    return all;
}

// 0x5d4f80
cTSWinProcPOVFamilyTree::Person *cTSWinProcPOVFamilyTree::FindPerson(uint32_t id)
{
    auto found = mPeople.find(id);
    if (found == mPeople.end()) {
        if (id == kNobody || !AddPerson(id, nullptr)) return nullptr;
        found = mPeople.find(id);
    }
    return &found->second;
}

// 0x5d3a94
bool cTSWinProcPOVFamilyTree::AreSpouses(uint32_t first, uint32_t second)
{
    const auto isMarriedTo = [this](uint32_t id, uint32_t other) {
        const auto found = mPeople.find(id);
        if (found == mPeople.end() || !found->second.mTies) return false;
        uint16_t spouse = 0;
        if (!found->second.mTies->GetTie(kFamilyTieSpouse, &spouse)) return false;
        cITSNeighbor *const neighbor = GetNeighbor(spouse);
        return neighbor && neighbor->GetPersonDataId() == other;
    };
    return TSGlobals()->GetNeighborManager() && isMarriedTo(first, second) && isMarriedTo(second, first);
}

// 0x5d4ee4
bool cTSWinProcPOVFamilyTree::GetParents(uint32_t id, uint32_t *mother, uint32_t *father)
{
    const Person *const person = FindPerson(id);
    if (!TSGlobals()->GetNeighborManager() || !person || !person->mTies) return false;
    const auto getParent = [person](FamilyTieType type, uint32_t *out) {
        uint16_t parent = 0;
        if (!person->mTies->GetTie(type, &parent)) return false;
        cITSNeighbor *const neighbor = GetNeighbor(parent);
        if (neighbor) *out = neighbor->GetPersonDataId();
        return neighbor != nullptr;
    };
    const bool hasMother = getParent(kFamilyTieMother, mother);
    const bool hasFather = getParent(kFamilyTieFather, father);
    return hasMother || hasFather;
}

// 0x5d4cac
bool cTSWinProcPOVFamilyTree::CollectChildren(uint32_t first, uint32_t second, IdVector &children, bool notShared)
{
    children.clear();
    const Person *const parent = FindPerson(first);
    const Person *const other = FindPerson(second);
    if (!TSGlobals()->GetNeighborManager() || !parent || !parent->mTies) return false;
    SimIdVector sims;
    parent->mTies->GetChildren(&sims);
    children = GetPersonDataIds(sims);
    if (other) {
        SimIdVector otherSims;
        // DEVIATION(guard): the original crashes on a second Sim without ties (0x5d4e0c).
        if (other->mTies) other->mTies->GetChildren(&otherSims);
        const IdVector others = GetPersonDataIds(otherSims);
        const auto isUnwanted = [&others, notShared](uint32_t child) {
            const bool isShared = std::find(others.begin(), others.end(), child) != others.end();
            return isShared == notShared;
        };
        children.erase(std::remove_if(children.begin(), children.end(), isUnwanted), children.end());
    }
    return !children.empty();
}

// ---- the portraits --------------------------------------------------------------------------------------------------

// 0x5d5e8a
void cTSWinProcPOVFamilyTree::Build()
{
    for (auto &[id, person] : mPeople) person.mWindow = nullptr;
    // The highlight goes on in the next tree: out of this one before its windows are destroyed.
    auto *const highlight = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kHighlight));
    if (highlight) {
        if (auto *const parent = As<ifaces::cIGZWin>(highlight->GetParent())) parent->RemoveChild(highlight);
    }
    mTreeWindow->DestroyChildren();
    if (mPeople.empty()) return;

    cRZAutoRefCount<cIGZWinFlatRect> background;
    GZCOM()->GetClassObject(cIGZWinFlatRect::kClassID, cIGZWinFlatRect::kIID, background.AsPPVoid());
    background->GetWindow()->SetFlag(cGZWin::kFlagOwnBuffer, 0);
    background->SetStyle(cIGZWinFlatRect::kNoFill);
    mCanvas = As<ifaces::cIGZWin>(background->GetWindow());
    mCanvas->SetSize(1, 1);
    mTreeWindow->InsertChild(mCanvas.Get());

    // One window for the size of a portrait.
    CreatePersonWindow(FindPerson(mPersonDataId), 0, 0);
    mCanvas->DestroyChildren();
    Layout(0, 0);

    const int32_t marginX = GetIntOr(mProperties, "kXMargin", kDefaultMargin);
    const int32_t marginY = GetIntOr(mProperties, "kYMargin", kDefaultMargin);
    auto *const canvas = As<cIGZWin>(mCanvas.Get());
    canvas->VisitChildren(cIGZWin::kIid, &GrowToHoldChild, nullptr);
    cGZRect area = AreaOf(mCanvas.Get());
    area = {area.left - marginX, area.top - marginY, area.right + marginX, area.bottom + marginY};
    canvas->SetAreaRect(As<int32_t>(&area));
    canvas->VisitChildren(cIGZWin::kIid, &MoveIntoParent, nullptr);

    // In the middle of the tree window.
    mCanvas->MoveTo(0, 0);
    area = AreaOf(mCanvas.Get());
    const cGZRect view = AreaOf(mTreeWindow);
    const int32_t width = area.right - area.left;
    const int32_t height = area.bottom - area.top;
    const int32_t viewWidth = view.right - view.left;
    const int32_t viewHeight = view.bottom - view.top;
    const int32_t dx = (viewWidth - width) / 2 - area.left;
    const int32_t dy = (viewHeight - height) / 2 - area.top;
    mCanvas->MoveTo(mCanvas->GetLeft() + dx, mCanvas->GetTop() + dy);

    if (highlight) ShowHighlight(highlight);
    SetScrollRange(kVerticalScrollBar, height, viewHeight, -dy);
    SetScrollRange(kHorizontalScrollBar, width, viewWidth, -dx);
}

// Puts the highlight over the middle of the portrait of the Sim whose tree it is.
void cTSWinProcPOVFamilyTree::ShowHighlight(ifaces::cIGZWin *highlight)
{
    const Person *const person = FindPerson(mPersonDataId);
    FillPersonWindow(person, highlight);
    // Its button keeps the id by which OnButtonClick knows it.
    if (auto *const button = As<ifaces::cIGZWin>(highlight->GetChildWindowFromIDRecursive(mPersonDataId))) {
        button->SetID(kPersonButton);
    }
    ifaces::cIGZWin *const window = person->mWindow.Get();
    const int32_t x = window->GetLeft() + (window->GetWidth() - highlight->GetWidth()) / 2;
    const int32_t y = window->GetTop() + (window->GetHeight() - highlight->GetHeight()) / 2;
    mCanvas->InsertChild(highlight);
    highlight->MoveTo(x, y);
}

void cTSWinProcPOVFamilyTree::SetScrollRange(uint32_t scrollBarId, int32_t content, int32_t view, int32_t offset)
{
    cRZAutoRefCount<cIGZWinScrollbar2> scrollBar;
    if (!mWindow->GetChildInterfaceRecursive(scrollBarId, cIGZWinScrollbar2::kIID, scrollBar.AsPPVoid())) return;
    scrollBar->SetMinValue(0, true);
    scrollBar->SetMaxValue(content, false);
    scrollBar->SetValue(offset, false);
    scrollBar->SetVisibleRange(view, false);
    scrollBar->SetIncrement(1);
    scrollBar->GetWindow()->SetFlag(cGZWin::kFlagEnabled, content > view);
}

// 0x5d46f8
ifaces::cIGZWin *cTSWinProcPOVFamilyTree::CreatePersonWindow(const Person *person, int32_t x, int32_t y)
{
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    LoadUIScript(kPersonScript, nullptr, nullptr, controls.AsOut(), true);
    controls->SetOwnsWindows(false);
    auto *const window = As<ifaces::cIGZWin>(controls->GetWindowAt(0));
    mPersonWidth = window->GetWidth();
    mPersonHeight = window->GetHeight();
    if (x != -1 && y != -1) window->MoveTo(x, y);
    FillPersonWindow(person, window);
    mCanvas->InsertChild(window);
    return window;
}

// 0x5d632f
void cTSWinProcPOVFamilyTree::FillPersonWindow(const Person *person, ifaces::cIGZWin *window)
{
    if (!person || !window) return;
    cITSNeighbor &neighbor = *person->mNeighbor.Get();
    window->SetFlag(cGZWin::kFlagRaisable, 1);

    if (auto *const buttonWindow = As<cIGZWin>(window->GetChildWindowFromID(kPersonButton))) {
        const uint32_t id = neighbor.GetPersonDataId();
        // The name is the tooltip: the button is under the portrait and shows no caption.
        cRZString name;
        neighbor.BuildDisplayName(&name);
        buttonWindow->SetCaption(&name);
        buttonWindow->SetID(id);
        cRZAutoRefCount<cIGZWinBtn> button;
        if (buttonWindow->QueryInterface(cIGZWinBtn::kIID, button.AsPPVoid())) {
            button->SetTooltip(&name);
            if (id == mPersonDataId) button->SetOn();
            button->SetStyle(cIGZWinBtn::kStyleCaption, 0);
        }
    }

    const BitmapRef frame = GetBitmap(window, kPersonFrame);
    const BitmapRef portrait = GetBitmap(window, kPersonPortrait);
    const BitmapRef shadow = GetBitmap(window, kPersonShadow);
    ScopedRef services{};
    services.AcquireUIServiceManagerRef();
    auto *const thumbnails =
        As<cITSUIThumbnailService>(static_cast<cITSUIServiceManager *>(services.mObject)->GetService3());
    if (thumbnails) {
        // The frame cuts the pictures to its shape.
        BufferRef mask;
        if (frame) frame->GetImage(cIGZBuffer::kIid, mask.AsPPVoid());
        ShowPortrait(*thumbnails, neighbor, portrait.Get(), mask.Get());
        ShowShadow(*thumbnails, neighbor, shadow.Get(), mask.Get(), mProperties);
    }
    services.ReleaseObject();
}

// 0x5d44cb
bool __cdecl cTSWinProcPOVFamilyTree::MakeGray(cIGZBuffer *buffer)
{
    if (!buffer || !buffer->Lock(kLockForPixels)) return false;
    const uint32_t width = buffer->GetWidth();
    const uint32_t height = buffer->GetHeight();
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t red = 0;
            uint8_t green = 0;
            uint8_t blue = 0;
            uint8_t alpha = 0;
            buffer->ConvertNativeValueToRGBA(buffer->GetPixel(x, y), &red, &green, &blue, &alpha);
            if (alpha == 0) continue;
            const float sum = static_cast<float>(red) + static_cast<float>(green) + static_cast<float>(blue);
            const auto gray = static_cast<uint8_t>(static_cast<int32_t>(sum * 0.33333334f));
            buffer->SetPixel(x, y, buffer->ConvertRGBAValueToNative(gray, gray, gray, alpha));
        }
    }
    return buffer->Unlock(kLockForPixels);
}

bool __cdecl cTSWinProcPOVFamilyTree::GrowToHoldChild(cIGZWin *parent, uint32_t, void *child, void *)
{
    cGZRect area = AreaOf(As<ifaces::cIGZWin>(parent));
    Unite(area, AreaOf(As<ifaces::cIGZWin>(child)));
    parent->SetAreaRect(As<int32_t>(&area));
    return true;
}

bool __cdecl cTSWinProcPOVFamilyTree::MoveIntoParent(cIGZWin *parent, uint32_t, void *child, void *)
{
    auto *const window = As<ifaces::cIGZWin>(child);
    window->MoveTo(window->GetLeft() - parent->GetLeft(), window->GetTop() - parent->GetTop());
    return true;
}
