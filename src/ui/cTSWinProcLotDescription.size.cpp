// cTSWinProcLotDescription (src/ui/cTSWinProcLotDescription.h). Built /O1 as the game's.
#include "ui/cTSWinProcLotDescription.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/cTSFamily.h"
#include "ts/cTSString.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinSceneGraph.h" // UIMakeMoneyString

#pragma comment(linker, "/alternatename:_cTSWinProcLotDescription_Constructor=??0cTSWinProcLotDescription@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLotDescription_Destructor=??1cTSWinProcLotDescription@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotDescription_vftable=??_7cTSWinProcLotDescription@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotDescription_popup_vftable=??_7cTSWinProcLotDescription@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLotDescription_face_vftable=??_7cTSWinProcLotDescription@@6B@")

namespace {

constexpr uint16_t kLotTexts = 0x81, kSizeFormat = 0x18; // the format has places for the width and the depth

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }
cIGZWin *Child(cIGZWin *page, uint32_t id) { return As<cIGZWin>(page->GetChildWindowFromID(id)); }

void ShowText(cIGZWin *page, uint32_t control, const cIGZString *text)
{
    if (cIGZWin *const label = Child(page, control)) label->SetCaption(text);
}

// The picture at the size of the bitmap's window, cut to `mask` if there is one.
void ShowScaled(cIGZWinBitmap *bitmap, cIGZBuffer *picture, cIGZBuffer *mask)
{
    cIGZWin *const window = WindowOf(bitmap);
    cRZAutoRefCount<cIGZBuffer> scaled;
    if (!ui_image::ScaleBuffer(picture, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid, scaled.AsPPVoid(),
                               false)) {
        return;
    }
    if (mask) ui_image::ApplyAlphaMask(mask, scaled.Get());
    bitmap->SetImage(As<cIGZLegacyImage>(scaled.Get()));
    window->Invalidate();
    window->SetVisible(true);
}

} // namespace

cTSWinProcLotDescription::cTSWinProcLotDescription() {}

cTSWinProcLotDescription::~cTSWinProcLotDescription() noexcept {}

bool cTSWinProcLotDescription::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcLotDescription::kIid) return cTSWinProcPopup::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcLotDescription *>(this);
    AddRef();
    return true;
}

bool cTSWinProcLotDescription::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinBitmap> shape;
    As<cIGZWin>(window)->GetChildInterfaceRecursive(kHomePicture, cIGZWinBitmap::kIID, shape.AsPPVoid());
    if (shape) shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcLotDescription::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    return static_cast<uint32_t>(message->param1) == kButtonClicked && OnButtonClick(window, message);
}

void cTSWinProcLotDescription::OnBeforeShow()
{
    if (!mLot || !mLot->GetBaseLotInfo()) return;
    const uint32_t type = mLot->GetBaseLotInfo()->GetLotType();
    if (mLot->GetFamily()) ShowFamilyLot(mLot.Get());
    else if (type == nhood_ui::kCommunityLot) ShowCommunityLot(mLot.Get());
    else if (type == nhood_ui::kSecretSociety) ShowSocietyLot(mLot.Get());
    else ShowHomeLot(mLot.Get());
}

// Only this page of the four. Null when the script has no such page.
cIGZWin *cTSWinProcLotDescription::ShowPage(Control page)
{
    for (const Control each : {kFamilyPage, kHomePage, kCommunityPage, kSocietyPage})
        SetChildFlagNotify(As<ifaces::cIGZWin>(PopupWindow()), each, each == page, 0);
    return As<cIGZWin>(PopupWindow()->GetChildWindowFromIDRecursive(page));
}

void cTSWinProcLotDescription::ShowCommunityLot(cITSLotCatalogEntry *lot)
{
    if (!lot || !PopupWindow()) return;
    cIGZWin *const page = ShowPage(kCommunityPage);
    if (!page) return;
    ShowText(page, kCommunityName, lot->GetName());
    if (cIGZWin *const value = Child(page, kCommunityValue)) value->Hide();
    ShowSize(Child(page, kCommunitySize), lot->GetBaseLotInfo());
    ShowPicture(Child(page, kCommunityPicture), lot->GetThumbnail());
    ShowScrolledText(page, kCommunityDescription, lot->GetBaseLotInfo()->GetDescription());
}

void cTSWinProcLotDescription::ShowFamilyLot(cITSLotCatalogEntry *lot)
{
    if (!lot || !PopupWindow()) return;
    cIGZWin *const page = ShowPage(kFamilyPage);
    if (!page) return;
    if (cITSFamily *const family = lot->GetFamily()) {
        ShowText(page, kFamilyName, family->GetName());
        // The funds and the value of the lot shown, whatever lot the argument is (0x5d98c5).
        ShowText(page, kFamilyWorth, UIMakeMoneyString(mLot->GetValue() + family->GetFunds()));
        ShowScrolledText(page, kFamilyStory, family->GetDescription());
    }
    ShowSize(Child(page, kFamilyLotSize), lot->GetBaseLotInfo());
    ShowText(page, kFamilyLotName, lot->GetName());
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!page->GetChildInterface(kFamilyPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    if (auto *const image = static_cast<cIGZBuffer *>(lot->GetPicture()))
        ShowScaled(picture.Get(), image, nullptr);
    else
        WindowOf(picture.Get())->Hide();
}

void cTSWinProcLotDescription::ShowSocietyLot(cITSLotCatalogEntry *lot)
{
    if (!lot || !PopupWindow()) return;
    cIGZWin *const page = ShowPage(kSocietyPage);
    if (!page) return;
    ShowText(page, kSocietyName, lot->GetName());
    ShowSize(Child(page, kSocietySize), lot->GetBaseLotInfo());
    ShowPicture(Child(page, kSocietyPicture), lot->GetThumbnail());
    UnionAvoidRect(page->GetScreenAreaPtr());
}

void cTSWinProcLotDescription::ShowHomeLot(cITSLotCatalogEntry *lot)
{
    if (!lot || !PopupWindow()) return;
    cIGZWin *const page = ShowPage(kHomePage);
    if (!page) return;
    ShowText(page, kHomeName, lot->GetName());
    if (cIGZWin *const value = Child(page, kHomeValue)) {
        if (lot->GetBaseLotInfo()->GetLotType() == nhood_ui::kDormitory) {
            const cRZString none;
            value->SetCaption(&none);
        } else {
            value->SetCaption(UIMakeMoneyString(lot->GetValue()));
        }
    }
    ShowSize(Child(page, kHomeSize), lot->GetBaseLotInfo());
    ShowPicture(Child(page, kHomePicture), lot->GetThumbnail());
}

// The text of an edit from its beginning. One that scrolls can be reached with the mouse without hiding the popup.
void cTSWinProcLotDescription::ShowScrolledText(cIGZWin *page, uint32_t control, const cIGZString *text)
{
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!page->GetChildInterface(control, cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;
    edit->SetText(text, false);
    edit->ScrollToTop();
    if (edit->IsHScrollbarVisible() || edit->IsVScrollbarVisible())
        UnionAvoidRect(static_cast<cIGZWin *>(edit->GetWindow())->GetScreenAreaPtr());
}

void cTSWinProcLotDescription::ShowSize(cIGZWin *text, cITSBaseLotInfo *lot)
{
    if (!text || !lot) return;
    int32_t width, depth;
    lot->GetInnerSize(&width, &depth);
    const nhood_ui::TableText format(kLotTexts, kSizeFormat);
    cRZString size;
    size.Sprintf(format.mString.ToChar(), width, depth);
    text->SetCaption(&size);
}

void cTSWinProcLotDescription::ShowPicture(cIGZWin *control, cIGZUnknown *thumbnail)
{
    if (!control) return;
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!control->QueryInterface(cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    if (thumbnail) ShowScaled(bitmap.Get(), static_cast<cIGZBuffer *>(thumbnail), mMask.Get());
    else WindowOf(bitmap.Get())->Hide();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcLotDescriptionAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
uint32_t __fastcall Adapters::GetScriptInstance(Self *self) { return self->Self::GetScriptInstance(); }
void __fastcall Adapters::OnBeforeShow(Self *self) { self->Self::OnBeforeShow(); }
