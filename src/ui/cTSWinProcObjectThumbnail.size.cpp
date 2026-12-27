// cTSWinProcObjectThumbnail (src/ui/cTSWinProcObjectThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcObjectThumbnail.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/NeighborhoodDialogParts.h" // UIServicesRef
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUICommandTargetWindow.h" // SendWindowMessageValues
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcObjectThumbnail_Constructor=??0cTSWinProcObjectThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcObjectThumbnail_Destructor=??1cTSWinProcObjectThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectThumbnail_vftable=??_7cTSWinProcObjectThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectThumbnail_face_vftable=??_7cTSWinProcObjectThumbnail@@6BcITSWinProcObjectThumbnail@@@")

namespace {

constexpr uint32_t kFlagVisible = 1; // the window's flags for SetFlag
constexpr uint32_t kFlagEnabled = 2;

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<ifaces::cIGZWin *>(bitmap->GetWindow()); }

} // namespace

cITSProduct *FindCatalogProduct(cITSObject *item)
{
    void *const found = TSGlobals()->GetCatalog()->FindObject(item->GetObjectInfo());
    if (!found) return nullptr;
    // cIContentProduct is the same face of the product as cITSProduct.
    return As<cITSProduct>(static_cast<cIContentProduct *>(static_cast<cIObjectProduct *>(found)));
}

int32_t __cdecl GetObjectPrice(cITSObject *item, bool business)
{
    if (business) {
        const bool isForSale = static_cast<uint8_t>(item->IsSlotBlocked1B()) != 0;
        return isForSale ? item->GetTableEntry1OrField12() : item->GetScaledAttribute29Or69();
    }
    if (cITSProduct *const product = FindCatalogProduct(item)) return product->GetPrice();
    return item->GetScaledAttribute29Or69();
}

cTSWinProcObjectThumbnail::cTSWinProcObjectThumbnail() {}

cTSWinProcObjectThumbnail::~cTSWinProcObjectThumbnail() noexcept {}

bool cTSWinProcObjectThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcObjectThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcObjectThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcObjectThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kBackground, cIGZWinBitmap::kIID, mBackground.AsPPVoid());
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    const nhood_ui::UIServicesRef services;
    if (services.Get()) mThumbnails = static_cast<cITSUIThumbnailService *>(services.Get()->GetService3());
    if (cITSGlobals *const globals = TSGlobals()) mObjectDefinitions = globals->GetObjectDefTable();
    return true;
}

bool cTSWinProcObjectThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mBackground = nullptr;
    mThumbnails = nullptr;
    mObjectDefinitions = nullptr;
    return true;
}

bool cTSWinProcObjectThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kCommandButton) return false;
    if (message->param2 == kButton) {
        SetSelected(message->param3 == 1);
        SendWindowMessageValues(static_cast<ifaces::cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand,
                                kCommandToggled, mObjectId, message->param3);
    }
    return true;
}

void cTSWinProcObjectThumbnail::SetObjectId(int32_t id)
{
    mObjectId = id;
    if (!mWindow) return;
    mWindow->SetFlag(kFlagVisible, id != 0);
    Refresh();
}

void cTSWinProcObjectThumbnail::SetSelected(bool selected)
{
    if (!mButton || mButton->IsOn() == selected) return;
    if (selected) {
        SetEnabled(true);
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

bool cTSWinProcObjectThumbnail::IsSelected() { return mButton && mButton->IsOn(); }

void cTSWinProcObjectThumbnail::SetEnabled(bool enabled)
{
    if (!mButton) return;
    mButton->GetWindow()->SetFlag(kFlagEnabled, enabled);
    if (!enabled) {
        SetFrame(kDisabledFrame);
    } else if (!IsSelected()) {
        SetFrame(kPlainFrame);
    }
}

void cTSWinProcObjectThumbnail::SetFrame(uint32_t frame)
{
    if (!mBackground) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (!mBackground->GetImage(cIGZBuffer::kIid, image.AsPPVoid())) return;
    const uint32_t width = image->GetWidth() / kFrameCount;
    const auto left = static_cast<int32_t>(frame * width);
    const int32_t rect[4] = {left, 0, left + static_cast<int32_t>(width), static_cast<int32_t>(image->GetHeight())};
    mBackground->SetImageRect(rect);
    WindowOf(mBackground.Get())->Invalidate();
}

void cTSWinProcObjectThumbnail::SetPriceOptions(bool showsPrice, bool business)
{
    mShowsPrice = showsPrice;
    mBusinessPrice = business;
}

void cTSWinProcObjectThumbnail::Refresh()
{
    if (!mWindow) return;
    cITSGlobals *const globals = TSGlobals();
    if (!mObjectDefinitions || !globals) return;
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    if (!objects) return;
    auto *const object = static_cast<cITSObject *>(objects->FindObject(mObjectId));
    if (!object || !object->GetObjectInfo()) return;
    if (mButton) UpdateTooltip(object);
    if (mPicture && mThumbnails) UpdatePicture(object);
}

void cTSWinProcObjectThumbnail::UpdateTooltip(cITSObject *object)
{
    cRZString name;
    object->GetObjectInfo()->CopyCatalogName(&name);
    if (mShowsPrice) {
        const cRZString price(*UIMakeMoneyString(GetObjectPrice(object, mBusinessPrice)));
        cRZString text;
        text.Sprintf("%s: %s", name.ToChar(), price.ToChar());
        mButton->SetTooltip(&text);
    } else {
        mButton->SetTooltip(&name);
    }
}

void cTSWinProcObjectThumbnail::UpdatePicture(cITSObject *object)
{
    ifaces::cIGZWin *const window = WindowOf(mPicture.Get());
    cRZAutoRefCount<cIGZBuffer> image;
    if (mThumbnails->RenderScaledObjectThumbnail(object, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                                 image.AsPPVoid(), true, 0)) {
        mPicture->SetImage(As<cIGZLegacyImage>(image.Get()));
        window->SetNeedsRedraw();
        window->SetVisible(1);
    } else {
        window->Hide();
    }
}

// ---- the hooks' adapters ---------------------------------------------------------------------------------------------

using Adapters = cTSWinProcObjectThumbnailAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcObjectThumbnail *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcObjectThumbnail::~cTSWinProcObjectThumbnail(); // not through the table: its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetObjectId(Face *face, void *, int32_t id) { static_cast<Self *>(face)->Self::SetObjectId(id); }
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
bool __fastcall Adapters::IsSelected(Face *face) { return static_cast<Self *>(face)->Self::IsSelected(); }
void __fastcall Adapters::SetEnabled(Face *face, void *, bool enabled)
{
    static_cast<Self *>(face)->Self::SetEnabled(enabled);
}
void __fastcall Adapters::SetFrame(Face *face, void *, uint32_t frame) { static_cast<Self *>(face)->Self::SetFrame(frame); }
void __fastcall Adapters::SetPriceOptions(Face *face, void *, bool showsPrice, bool business)
{
    static_cast<Self *>(face)->Self::SetPriceOptions(showsPrice, business);
}
void __fastcall Adapters::Refresh(Face *face) { static_cast<Self *>(face)->Self::Refresh(); }
