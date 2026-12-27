// cTSWinProcInventoryPopup (src/ui/cTSWinProcInventoryPopup.h).
#include "ui/cTSWinProcInventoryPopup.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cGZClipboardManagerClipboard.h" // AcquireMessageServer
#include "gz/cGZMessageServer.h"
#include "gz/cGZPropertyManager.h" // cIGZPropertySetString
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZIniFile.h" // rzini::SplitOff
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/GZWinHelpers.h" // GZWinTooltipRequest
#include "ui/ObjectPicture.h"
#include "ui/ObjectRewards.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSToolTipManager.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIThumbnailServiceProducts.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPopup_vftable=??_7cTSWinProcInventoryPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPopup_popup_vftable=??_7cTSWinProcInventoryPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcInventoryPopup_inventory_vftable=??_7cTSWinProcInventoryPopup@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcInventoryPopup_Constructor=??0cTSWinProcInventoryPopup@@QAE@I@Z")

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kMakerAttribute = 99; // the neighbour who crafted the object, 0 for a bought one
constexpr uint32_t kObjectPicture = 2;   // the instance of an object's own picture in its package
constexpr int32_t kPathGap = 5;
constexpr int32_t kPointerOverlap = 2;
constexpr int32_t kFrameOffset = 2;

// A fireplace product, which names the object that stands for it in the world.
class FireplaceObjectProduct : public thumbproduct::Product<7, uint32_t> {
public:
    static constexpr uint32_t kInterfaceId = thumbproduct::FireplaceProduct::kInterfaceId;
    virtual const char *GetObjectName() = 0; // 7
};

// The developers' setting that shows the file an object comes from.
bool IsPathShown()
{
    ScopedRef service{};
    AcquireSettingsService(&service);
    gz::AnyBoolean shown(false);
    bool isSet = false;
    if (service.mObject) {
        const GZServiceString name("showObjectPath");
        isSet = static_cast<cIGZPropertySetString *>(service.mObject)->GetPropertyValue(&name, &shown);
    }
    service.ReleaseObject();
    return isSet && shown.mValue;
}

void HideAllTooltips()
{
    GZWinTooltipRequest request;
    ScopedRef server{};
    AcquireMessageServer(&server);
    cGZMessage message{cTSToolTipManager::kMsgHideAll, reinterpret_cast<uintptr_t>(&request), nullptr, 0};
    static_cast<cIGZMessageServer *>(server.mObject)->MessageSend(&message);
    server.ReleaseObject();
}

ifaces::cIGZWin *WindowOf(cIGZWinText *text) { return As<ifaces::cIGZWin>(text->GetWindow()); }

void MoveBelow(cIGZWinText *text, int32_t top)
{
    ifaces::cIGZWin *const window = WindowOf(text);
    window->MoveTo(window->GetLeft(), top);
}

// The answer is where the text ends.
int32_t SetText(cIGZWinText *text, const cIGZString &caption)
{
    text->SetCaption(&caption);
    text->SizeToText(false, false);
    return WindowOf(text)->GetBottom();
}

} // namespace

cTSWinProcInventoryPopup::cTSWinProcInventoryPopup(uint32_t scriptInstance) : mScriptInstance(scriptInstance) {}

cTSWinProcInventoryPopup::~cTSWinProcInventoryPopup() noexcept {}

bool cTSWinProcInventoryPopup::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcInventoryPopup::kIID) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcInventoryPopup *>(this);
    AddRef();
    return true;
}

bool cTSWinProcInventoryPopup::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    mMinHeight = Window()->GetHeight();
    return true;
}

bool cTSWinProcInventoryPopup::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    ForgetItem();
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcInventoryPopup::ForgetItem()
{
    mProduct.Assign(nullptr);
    mObject = nullptr;
    mObjectInfo = nullptr;
}

void cTSWinProcInventoryPopup::SetItem(cITSProduct *product, cITSObject *object, const cIGZString *name,
                                       const cIGZString *description)
{
    mProduct.Assign(product);
    mObject = object;
    mName = *name;
    mDescription = *description;
    if (!object || IsAspirationReward(object)) return;
    const auto price = static_cast<int16_t>(object->GetScaledAttribute29Or69());
    if (price <= 0) return;
    mName += "   ";
    mName.Append(*UIMakeMoneyString(price));
}

cITSObjectSelector *cTSWinProcInventoryPopup::FindObjectInfo() const
{
    if (mObject) return mObject->GetObjectInfo();
    cRZAutoRefCount<thumbproduct::ObjectProduct> object;
    if (Product()->QueryInterface(thumbproduct::ObjectProduct::kInterfaceId, object.AsPPVoid()))
        return object ? object->GetSelector() : nullptr;

    cRZAutoRefCount<FireplaceObjectProduct> fireplace;
    if (!Product()->QueryInterface(FireplaceObjectProduct::kInterfaceId, fireplace.AsPPVoid()) || !fireplace) return nullptr;
    ifaces::GscObjectDefTable *const definitions = TSGlobals() ? TSGlobals()->GetObjectDefTable() : nullptr;
    const char *const name = definitions ? fireplace->GetObjectName() : nullptr;
    return name && *name ? static_cast<cITSObjectSelector *>(definitions->SelectByName(name)) : nullptr;
}

cRZAutoRefCount<cIGZWinText> cTSWinProcInventoryPopup::TextControl(uint32_t id) const
{
    cRZAutoRefCount<cIGZWinText> text;
    Window()->GetChildInterface(id, cIGZWinText::kIID, text.AsPPVoid());
    return text;
}

void cTSWinProcInventoryPopup::OnBeforeShow()
{
    if ((!mProduct.Get() && !mObject) || !Window()) return;
    HideAllTooltips();
    mObjectInfo = FindObjectInfo();

    const cRZAutoRefCount<cIGZWinText> name = TextControl(kNameText);
    const cRZAutoRefCount<cIGZWinText> description = TextControl(kDescriptionText);
    const cRZAutoRefCount<cIGZWinText> maker = TextControl(kMakerText);
    const cRZAutoRefCount<cIGZWinText> path = TextControl(kPathText);
    for (const uint32_t id : {kUnusedWindow1, kUnusedWindow2}) {
        cRZAutoRefCount<ifaces::cIGZWin> unused;
        Window()->GetChildInterface(id, kWindowIid, unused.AsPPVoid());
        if (unused) unused->Hide();
    }

    // The texts stand below each other, and the window grows with them.
    int32_t bottom = 0;
    if (name) bottom = SetText(name.Get(), mName);
    if (description) {
        MoveBelow(description.Get(), bottom);
        bottom = SetText(description.Get(), mDescription);
    }
    if (maker) bottom = ShowMaker(maker.Get(), bottom);
    if (path) bottom = ShowPath(path.Get(), bottom);
    int32_t height = bottom;
    if (name) height += WindowOf(name.Get())->GetTop();
    if (PointerWindow()) height += PointerWindow()->GetHeight() - kPointerOverlap;
    Window()->SetHeight(std::max(height, mMinHeight));
    UpdateLayout();

    ShowPicture();
    CenterPictureFrame();
}

// "Made by" the neighbour whose craft the object is; hidden for any other object.
int32_t cTSWinProcInventoryPopup::ShowMaker(cIGZWinText *text, int32_t top)
{
    WindowOf(text)->Hide();
    if (!mObject) return top;
    const uint16_t maker = mObject->GetAttribute(kMakerAttribute);
    if (!maker) return top;
    WindowOf(text)->SetVisible(1);
    MoveBelow(text, top);
    if (ifaces::cITSNeighbor *const neighbor = TSGlobals()->GetNeighborManager()->GetNeighbor(static_cast<int16_t>(maker), 1)) {
        cRZString firstName;
        neighbor->GetPersonData()->GetFirstName(&firstName);
        text->SetCaption(&firstName);
    }
    text->SizeToText(false, false);
    return WindowOf(text)->GetBottom();
}

int32_t cTSWinProcInventoryPopup::ShowPath(cIGZWinText *text, int32_t top)
{
    const cRZString path = GetPathText();
    if (path.IsEmpty()) {
        WindowOf(text)->Hide();
        return top;
    }
    WindowOf(text)->SetVisible(1);
    MoveBelow(text, top + kPathGap);
    return SetText(text, path);
}

// Where the object comes from: its package's path without the first of the parts that '+' separates, each of the others on
// a line of its own. Of a product without an object, the name of its file.
cRZString cTSWinProcInventoryPopup::GetPathText() const
{
    cRZString text;
    if (!IsPathShown()) return text;
    if (!mObjectInfo) {
        const char *const file = mProduct.Get() ? Product()->GetFileName() : nullptr;
        if (file) text += file;
        return text;
    }
    cITSObjectFileRef *const package = mObjectInfo->GetSourceFileRef();
    if (!package) return text;
    cRZString rest;
    package->GetPath(&rest);
    cRZString part;
    rzini::SplitOff(rest, "+", part);
    while (!rest.IsEmpty()) {
        rzini::SplitOff(rest, "+", part);
        const bool isLast = part.IsEmpty();
        if (isLast && rest.IsEmpty()) break;
        text.Append(isLast ? rest : part);
        text += "\n";
        if (isLast) break;
    }
    return text;
}

void cTSWinProcInventoryPopup::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!Window()->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return;
    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (mObject) {
        picture = MakeObjectPicture(thumbnails, control.Get(), mObject.Get(), kObjectPicture);
    } else {
        thumbnails->GetScaledProductThumbnail(As<cIProductMaterial>(mProduct.Get()), static_cast<uint32_t>(window->GetWidth()),
                                              static_cast<uint32_t>(window->GetHeight()), cIGZBuffer::kIid, picture.AsPPVoid(),
                                              false);
    }
    if (picture) {
        window->SetVisible(1);
        control->SetImage(As<cIGZLegacyImage>(picture.Get()));
    } else {
        window->Hide();
    }
}

void cTSWinProcInventoryPopup::CenterPictureFrame()
{
    const cRZAutoRefCount<ifaces::cIGZWin> frame(static_cast<ifaces::cIGZWin *>(Window()->GetChildWindowFromID(kPictureFrame)));
    if (!frame) return;
    const int32_t pointerHeight = PointerWindow() ? PointerWindow()->GetHeight() : 0;
    const int32_t space = Window()->GetHeight() - pointerHeight - frame->GetHeight();
    frame->MoveTo(frame->GetLeft(), space / 2 + kFrameOffset);
}
