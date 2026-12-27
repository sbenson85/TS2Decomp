// cTSWinProcSubNeighborhoodPreview (src/ui/cTSWinProcSubNeighborhoodPreview.h). Built /O1 as the game's.
#include "ui/cTSWinProcSubNeighborhoodPreview.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/HexParse.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinListBox.h"
#include "ui/cTSWinProcTutorialProgressDialog.h" // ui_text::SetChildCaption

#include <cstdlib>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSubNeighborhoodPreview_vftable=??_7cTSWinProcSubNeighborhoodPreview@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSubNeighborhoodPreview_face_vftable=??_7cTSWinProcSubNeighborhoodPreview@@6BcITSWinProcSubNeighborhoodPreview@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSubNeighborhoodPreview_Constructor=??0cTSWinProcSubNeighborhoodPreview@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSubNeighborhoodPreview_Destructor=??1cTSWinProcSubNeighborhoodPreview@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kKeyEnter = 0x0d;
constexpr uint32_t kKeyEscape = 0x1b;
constexpr uint32_t kDescriptionFlags = 0x8000; // cIGZWinTextEdit::SetFlagBits
constexpr uint32_t kNumberColumnWidth = 3;     // the list's first column: the number, without a text
constexpr uint32_t kKindWithCategories = 4;    // of cITSNeighborhoodInfo::GetKind

// The counted neighbourhoods that cITSNeighborhoodManager lists.
class NeighborhoodInfoList : public ServiceRefVector {
public:
    NeighborhoodInfoList() : ServiceRefVector{} {}
    NeighborhoodInfoList(const NeighborhoodInfoList &) = delete;
    NeighborhoodInfoList &operator=(const NeighborhoodInfoList &) = delete;
    ~NeighborhoodInfoList() { ReleaseAndFree(); }
    cITSNeighborhoodInfo *operator[](uint32_t index) const
    {
        return static_cast<cITSNeighborhoodInfo *>(mFirst[index]);
    }
};

bool BelongsInList(cITSNeighborhoodInfo *neighborhood, uint32_t kind, int32_t category)
{
    if (neighborhood->IsKind567()) return kind >= 5 && kind <= 7; // one list for the three
    if (neighborhood->GetKind() != kind) return false;
    return kind != kKindWithCategories || neighborhood->GetCategory() == category;
}

cITSNeighborhoodManager *NeighborhoodManager()
{
    return As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
}

} // namespace

cTSWinProcSubNeighborhoodPreview::cTSWinProcSubNeighborhoodPreview() {}

cTSWinProcSubNeighborhoodPreview::~cTSWinProcSubNeighborhoodPreview() noexcept {}

bool cTSWinProcSubNeighborhoodPreview::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid == cITSWinProcSubNeighborhoodPreview::kIID) {
        *ppv = static_cast<cITSWinProcSubNeighborhoodPreview *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// ---- Messages -------------------------------------------------------------------------------------------------------

bool cTSWinProcSubNeighborhoodPreview::DoWinProcMessage(Window *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyChar) {
        if (message->param1 == kKeyEscape) {
            CommitDescription();
            ServiceCallWithHeld(window, 0);
        } else if (message->param1 == kKeyEnter) {
            WindowMessage accept{};
            accept.id = WindowMessage::kCommand;
            accept.param1 = kCommandButtonClick;
            accept.param2 = kAcceptButton;
            accept.param3 = 1;
            return OnButtonClick(window, &accept);
        }
        return true;
    }
    if (message->id == kMessageEditKey) {
        if (message->param2 == kKeyEnter) {
            ServiceQueryHolder winMgr{};
            winMgr.QueryWithIdsA();
            static_cast<ifaces::cIGZWinMgr *>(winMgr.mObject)->SetFocus(mWindow.Get());
            winMgr.ReleaseObject();
        }
        return true;
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcSubNeighborhoodPreview::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, mDescription.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    if (mProperties.LoadFromChild(As<::cIGZWin>(mWindow.Get()), kProperties)) {
        LoadStyle();
        if (SetUpListBox(kList, cITSWinListBox::kIid, mList.AsPPVoid())) {
            mList->AddColumn(kNumberColumnWidth);
            mList->AddColumn(As<Window>(mList->AsIGZWin())->GetWidth() - kNumberColumnWidth);
        }
    }
    if (mDescription) mDescription->SetFlagBits(kDescriptionFlags);

    cRZAutoRefCount<cIGZBuffer> image;
    if (ui_image::LoadUIImageResource(kDefaultImage, cIGZBuffer::kIid, image.AsPPVoid(),
                                      cTSUIWinListBox::kImageGroupId)) {
        auto *const frame = static_cast<Window *>(mPicture->GetWindow());
        ui_image::ScaleBuffer(image.Get(), frame->GetWidth(), frame->GetHeight(), cIGZBuffer::kIid,
                              mDefaultImage.AsPPVoid(), 0);
    }
    return false;
}

void cTSWinProcSubNeighborhoodPreview::LoadStyle()
{
    using cTSUIWinListBoxAdapters::ParseColorProperty;
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    mColors.Load(mProperties);
    ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorNormal", &mNormalRowColor);
    ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorHighlited", &mHighlightedRowColor);
    ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorDisabled", &mDisabledRowColor);
    vacation_ui::LoadListFont(mProperties, mFont);
    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
}

bool cTSWinProcSubNeighborhoodPreview::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    constexpr int32_t kScrollbarPadding = 3;
    if (!mWindow) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!mWindow->GetChildInterfaceRecursive(id, cITSWinListBox::kIid, list.AsPPVoid())) return false;
    list->SetFont(As<cIGZFont>(mFont.Get()));
    list->SetRowHeight(mRowHeight);
    const auto height = static_cast<uint32_t>(As<Window>(list->AsIGZWin())->GetHeight());
    list->SetVisibleRowCount(height / list->GetRowHeight());
    list->SetTransparentBackground(true);
    if (mScrollbarArrows && mScrollbarContainer && mScrollbarThumb) {
        // ORIGINAL-BUG: the arrows are loaded and asked for, but the list is given none. (0x7dba1e)
        list->SetScrollbar(true, false, nullptr, mScrollbarContainer.Get(), mScrollbarThumb.Get(), kScrollbarPadding);
    }
    list->SetSelectedBgColor(mColors.mSelectedRow, true);
    list->SetHoverBgColor(mHighlightedRowColor, true);
    list->SetNormalBgColor(mNormalRowColor, true);
    list->SetDisabledBgColor(mDisabledRowColor, true);
    return list->QueryInterface(iid, out);
}

bool cTSWinProcSubNeighborhoodPreview::OnGenMessage6(Window *window, WindowMessage *message)
{
    mWindow = nullptr;
    mList = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mDescription = nullptr;
    mPicture = nullptr;
    mDefaultImage = nullptr;
    mSelected = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcSubNeighborhoodPreview::OnCommand(Window *window, WindowMessage *message)
{
    if (message->param1 == kCommandButtonClick) return OnButtonClick(window, message);
    if (message->param1 != kCommandRowSelected) return false;
    if (!mList || message->param2 != kList) return true;

    CommitDescription();
    if (auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD())) winMgr->SetFocus(mWindow.Get());
    const int32_t row = mList->GetFirstSelectedRow();
    mSelected = nullptr;
    uint32_t number = 0;
    if (row >= 0 && mList->GetRowKey(static_cast<uint32_t>(row), &number)) {
        mSelected = static_cast<cITSNeighborhoodInfo *>(NeighborhoodManager()->GetById(number));
        if (mSelected) ShowSelected();
    }
    mWindow->Invalidate();
    return true;
}

void cTSWinProcSubNeighborhoodPreview::ShowSelected()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    auto *const thumbnails = services != nullptr ? As<cITSUIThumbnailService>(services->GetService3()) : nullptr;
    if (mPicture && thumbnails != nullptr) {
        auto *const frame = static_cast<Window *>(mPicture->GetWindow());
        cRZAutoRefCount<cIGZLegacyImage> image;
        const bool found = thumbnails->GetScaledNeighborhoodThumbnail(
            mSelected.Get(), static_cast<uint32_t>(frame->GetWidth()), static_cast<uint32_t>(frame->GetHeight()),
            cIGZBuffer::kIid, image.AsPPVoid());
        mPicture->SetImage(found ? image.Get() : mDefaultImage.Get());
        frame->SetVisible(1);
    }
    if (mDescription) {
        mDescription->SetText(mSelected->GetDescription(), false);
        mDescription->ScrollToTop();
        mDescription->SetSelection(0, 0);
    }
}

bool cTSWinProcSubNeighborhoodPreview::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    if (message->param2 != kAcceptButton && message->param2 != kCancelButton) return false;
    CommitDescription();
    ServiceCallWithHeld(window, message->param2 == kAcceptButton ? 1 : 0);
    return true;
}

void cTSWinProcSubNeighborhoodPreview::CommitDescription()
{
    if (mSelected && mDescription) mSelected->SetDescription(mDescription->GetInitialValue());
}

// ---- Choosing -------------------------------------------------------------------------------------------------------

bool cTSWinProcSubNeighborhoodPreview::GetTextReference(const cTSUIPropertyTable &properties, const char *key,
                                                        uint16_t *table, uint16_t *entry, uint32_t *group)
{
    const char *const value = properties.GetText(key);
    if (value == nullptr) return false;
    cRZString rest(value);
    cRZString tableText;
    cRZString entryText;
    rest.SplitAt(',', tableText);
    rest.SplitAt(',', entryText);
    *table = static_cast<uint16_t>(std::atoi(tableText.ToChar()));
    *entry = static_cast<uint16_t>(std::atoi(entryText.ToChar()));
    *group = hexparse::ParseHex32(rest.ToChar());
    return true;
}

bool cTSWinProcSubNeighborhoodPreview::LoadWindow(uint32_t scriptInstance,
                                                  cRZAutoRefCount<cIGZScriptableControlSet> &controls,
                                                  cRZAutoRefCount<cIGZWinProcHost> &host)
{
    if (!LoadUIScript(scriptInstance, nullptr, nullptr, controls.AsOut(), true)) return false;
    auto *const window = As<Window>(controls->GetWindowAt(0));
    if (window == nullptr) return false;
    if (auto *const parent = static_cast<Window *>(window->GetParent())) parent->RemoveChild(window);
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    // The window comes back through OnGenMessage5.
    return host->SetWinProc(static_cast<cRZWinProc4 *>(this)) && mWindow;
}

void cTSWinProcSubNeighborhoodPreview::FillList(cITSNeighborhoodInfo *parent, uint32_t kind, int32_t category)
{
    if (cITSNeighborhoodManager *const manager = NeighborhoodManager()) {
        NeighborhoodInfoList attached;
        manager->GetNamedList(parent->GetFilePrefix()->ToChar(), &attached);
        for (uint32_t i = 0; i < attached.Size(); ++i) {
            cITSNeighborhoodInfo *const neighborhood = attached[i];
            if (!BelongsInList(neighborhood, kind, category)) continue;
            const cRZString empty;
            mList->AddTextRow(&empty, nullptr, 0, static_cast<uint32_t>(neighborhood->GetNumber()));
            mList->AddTextCellWithColors(mList->GetRowCount() - 1, neighborhood->GetName(), mColors.mText, nullptr, 0);
        }
    }
    mList->SelectRow(0, true, true, false);
}

cITSNeighborhoodInfo *cTSWinProcSubNeighborhoodPreview::Choose(cITSNeighborhoodInfo *parent, uint32_t kind,
                                                               int32_t category)
{
    if (parent == nullptr) return nullptr;
    cTSUIPropertyTable index;
    cRZAutoRefCount<cIGZScriptableControlSet> indexScript;
    if (LoadUIScript(kIndexScript, nullptr, nullptr, indexScript.AsOut(), true)) {
        index.LoadFromWindow(As<::cIGZWin>(indexScript->FindWindowById(kIndexWindow)));
    }
    cRZString key;
    key.Sprintf("Script_%d_%d", kind, category);
    const uint32_t scriptInstance = index.GetNumber(key.ToChar(), true);
    key.Sprintf("TitleText_%d_%d", kind, category);
    uint16_t table = 0;
    uint16_t entry = 0;
    uint32_t group = 0;
    GetTextReference(index, key.ToChar(), &table, &entry, &group);
    // The dialog's script owns its window, which goes with the last reference to it: it is kept until the player has chosen.
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    const vacation_ui::TableText title(table, entry, group);
    indexScript = nullptr; // the index's own windows go before the dialog comes

    cRZAutoRefCount<cIGZWinProcHost> host;
    if (scriptInstance == 0 || !LoadWindow(scriptInstance, controls, host)) return nullptr;
    if (mList && TSGlobals() != nullptr) FillList(parent, kind, category);
    if (!title.mString.IsEmpty()) {
        cRZString caption;
        caption.Sprintf(title.ToChar(), parent->GetName()->ToChar());
        ui_text::SetChildCaption(mWindow.Get(), kTitle, &caption);
    }

    ServiceQueryHolder winMgrHolder{};
    winMgrHolder.QueryWithIdsA();
    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(winMgrHolder.mObject);
    if (winMgr == nullptr) return nullptr;
    vacation_ui::CenterInMainWindow(winMgr, mWindow.Get());
    const bool accepted = winMgr->DoModal(mWindow.Get()) != 0;
    // Read while the window is there: OnGenMessage6 forgets the selection when it goes.
    cITSNeighborhoodInfo *const chosen = accepted ? mSelected.Get() : nullptr;
    winMgrHolder.ReleaseObject();
    return chosen;
}

// ---- Hook adapters --------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSubNeighborhoodPreviewAdapters;

bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
cITSNeighborhoodInfo *__fastcall Adapters::Choose(Face *face, void *, cITSNeighborhoodInfo *parent, uint32_t kind,
                                                  int32_t category)
{
    return static_cast<Self *>(face)->Self::Choose(parent, kind, category);
}
void __fastcall Adapters::CommitDescription(Self *self) { self->Self::CommitDescription(); }
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t id, uint32_t iid, void **out)
{
    return self->Self::SetUpListBox(id, iid, out);
}
bool __fastcall Adapters::GetTextReference(const cTSUIPropertyTable *properties, void *, const char *key, uint16_t *table,
                                           uint16_t *entry, uint32_t *group)
{
    return Self::GetTextReference(*properties, key, table, entry, group);
}
