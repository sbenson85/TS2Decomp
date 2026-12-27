// cTSWinProcNeighborhoodCreateNeighborhood: the dialog that adds a neighbourhood to the current one
// (src/ui/cTSWinProcNeighborhoodCreateNeighborhood.h).
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "misc/UtilitiesD.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIWinListBox.h"
#include "ui/cTSWinProcNeighborhoodImport.h"

#include <new>
#include <set>
#include <string>

#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodCreateNeighborhood_Constructor=??0cTSWinProcNeighborhoodCreateNeighborhood@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcNeighborhoodCreateNeighborhood_Destructor=??1cTSWinProcNeighborhoodCreateNeighborhood@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodCreateNeighborhood_vftable=??_7cTSWinProcNeighborhoodCreateNeighborhood@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcNeighborhoodCreateNeighborhood_face_vftable=??_7cTSWinProcNeighborhoodCreateNeighborhood@@6BcITSWinProcNeighborhoodCreateNeighborhood@@@")

using namespace nhood_ui;

namespace {

using Face = cITSWinProcNeighborhoodCreateNeighborhood;
using cTSUIWinListBoxAdapters::ParseColorProperty;

constexpr uint32_t kLayoutWindow = 0xd0872497; // of the layout script: this dialog's scripts
constexpr uint16_t kTexts = 0xdd;              // the string table of the row for every template
constexpr int32_t kEscape = 0x1b;
constexpr uint32_t kMarginOfFirstColumn = 3;

ifaces::cIGZWin *WindowOf(cIGZWinBitmap *picture) { return static_cast<ifaces::cIGZWin *>(picture->GetWindow()); }
ifaces::cIGZWin *WindowOf(cIGZWinTextEdit *edit) { return static_cast<ifaces::cIGZWin *>(edit->GetWindow()); }
ifaces::cIGZWin *WindowOf(cITSWinListBox *list) { return As<ifaces::cIGZWin>(list->AsIGZWin()); }

void CloseDialog(ifaces::cIGZWin *window) { ServiceCallWithHeld(window, 0); }

// Shows `text` from its start.
void ShowText(cIGZWinTextEdit *edit, const cIGZString *text)
{
    edit->SetText(text, false);
    edit->SetSelection(0, 0);
    edit->ScrollToTop();
}

cRZAutoRefCount<cITSNewNeighborhoodSpecification> NewSpecification()
{
    cRZAutoRefCount<cITSNewNeighborhoodSpecification> specification;
    GZCOM()->GetClassObject(cITSNewNeighborhoodSpecification::kClassId, cITSNewNeighborhoodSpecification::kIID,
                            specification.AsPPVoid());
    return specification;
}

cITSWinProcNeighborhoodImport *NewImportDialog() { return new cTSWinProcNeighborhoodImport; }

} // namespace

cTSWinProcNeighborhoodCreateNeighborhood::cTSWinProcNeighborhoodCreateNeighborhood() {}

cTSWinProcNeighborhoodCreateNeighborhood::~cTSWinProcNeighborhoodCreateNeighborhood() noexcept { mDescriptions.clear(); }

cITSWinProcNeighborhoodCreateNeighborhood *__fastcall cTSWinProcNeighborhoodCreateNeighborhood::Create(void *)
{
    return new cTSWinProcNeighborhoodCreateNeighborhood;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != Face::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<Face *>(this);
    AddRef();
    return true;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::Run(uint32_t kind, uint32_t category, SpecificationList *specifications,
                                                   uint32_t *count)
{
    *count = mCount;
    mKinds.push_back(kind);
    if (kind == kFirstVacation) {
        mKinds.push_back(kFirstVacation + 1);
        mKinds.push_back(kLastVacation);
    }
    mCategory = category;
    mSpecifications = specifications;
    if (mSpecifications) *mSpecifications = SpecificationList();

    uint32_t script;
    {
        cTSUIPropertyTable layout;
        LoadLayoutProperties(kLayoutWindow, layout);
        script = layout.GetNumber(PropertyName("Script_%d_%d", kind, category).ToChar(), true);
    }
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    if (!LoadUIScript(script, nullptr, nullptr, controls.AsOut(), true)) return false;
    const cRZAutoRefCount<cIGZWinGen> host = TakeDialogWindow(controls.Get());
    if (!host) return false;

    bool accepted = false;
    host->SetWinProc(this);
    if (mWindow) {
        const WindowManagerRef manager;
        if (manager) {
            vacation_ui::CenterInMainWindow(manager.Get(), mWindow.Get());
            FillList();
            const bool nothingToChoose = kind != kFirstVacation && (!mList || mList->GetRowCount() == 0);
            accepted = nothingToChoose ? RunImport(kind) : manager->DoModal(mWindow.Get()) != 0;
            *count = mCount;
            mWindow->Teardown();
        }
    }
    host->SetWinProc(nullptr); // which may let go of the last reference to this
    return accepted;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());

    cRZAutoRefCount<cIGZWinTextEdit> description;
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, description.AsPPVoid());
    if (description) {
        mDescriptions.push_back(description);
        mNoDescription = *static_cast<const cIGZString *>(WindowOf(mDescriptions[0].Get())->GetCaption());
        if (mKinds[0] == kDowntown || mKinds[0] == kTemplate) {
            // The caption has a place for the main neighbourhood's name.
            const cRZString format(mNoDescription);
            cRZString name;
            if (cITSNeighborhoodInfo *const current = GameStateController()->GetNeighborhoodInfo()) {
                auto *const main = static_cast<cITSNeighborhoodInfo *>(
                    NeighborhoodManager()->GetByName(current->GetFilePrefix()->ToChar()));
                if (main) name = static_cast<const cIGZString &>(*main->GetName());
            }
            mNoDescription.Sprintf(format.ToChar(), name.ToChar());
            mDescriptions[0]->SetText(&mNoDescription, false);
            mDescriptions[0]->ScrollToTop();
        }
    }

    if (mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kProperties)) {
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
        vacation_ui::LoadPropertyImage(mProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
        mColors.Load(mProperties);
        ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorNormal", &mNormalRowColor);
        ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorHighlited", &mHighlightedRowColor);
        ParseColorProperty(&mProperties, nullptr, "kListBoxBgColorDisabled", &mDisabledRowColor);
        vacation_ui::LoadListFont(mProperties, mFont);
        mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);

        if (SetUpListBox(kTemplateList, cITSWinListBox::kIid, mList.AsPPVoid())) {
            mList->AddColumn(kMarginOfFirstColumn);
            mList->AddColumn(WindowOf(mList.Get())->GetWidth() - kMarginOfFirstColumn);
        }
        cRZAutoRefCount<cIGZBuffer> picture;
        LoadPicture(kDefaultPicture, picture);
        if (picture && mPicture) ScaleToWindow(picture.Get(), WindowOf(mPicture.Get()), mDefaultPicture);
    }
    mHasListToggle = mWindow->GetChildWindowFromIDRecursive(kListToggle) != nullptr;
    return true;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mList = nullptr;
    mFont = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarThumb = nullptr;
    mDefaultPicture = nullptr;
    mPicture = nullptr;
    mDescriptions.clear();
    mUnidentified68 = nullptr;
    mWindow = nullptr;
    return true;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::SetUpListBox(uint32_t id, uint32_t iid, void **out)
{
    if (!mWindow) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!mWindow->GetChildInterfaceRecursive(id, cITSWinListBox::kIid, list.AsPPVoid())) return false;
    list->SetFont(As<cIGZFont>(mFont.Get()));
    list->SetRowHeight(mRowHeight);
    list->SetVisibleRowCount(static_cast<uint32_t>(WindowOf(list.Get())->GetHeight()) / list->GetRowHeight());
    list->SetTransparentBackground(true);
    // ORIGINAL-BUG: 0x7bc58b gives the scroll bar no image for its arrows, though it is only set with one loaded.
    if (mScrollbarArrows && mScrollbarContainer && mScrollbarThumb)
        list->SetScrollbar(true, false, nullptr, mScrollbarContainer.Get(), mScrollbarThumb.Get(), 3);
    list->SetSelectedBgColor(mColors.mSelectedRow, true);
    list->SetHoverBgColor(mHighlightedRowColor, true);
    list->SetNormalBgColor(mNormalRowColor, true);
    list->SetDisabledBgColor(mDisabledRowColor, true);
    return list->QueryInterface(iid, out);
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param3 != kEscape) return false;
    CloseDialog(window);
    return true;
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (static_cast<uint32_t>(message->param2)) {
    case kAcceptButton:
        AcceptSelection();
        CloseDialog(window);
        return true;
    case kCancelButton:
        CloseDialog(window);
        return true;
    case kImportButton:
        if (RunImport(mKinds[0])) CloseDialog(window);
        return true;
    case kImportFirstVacationButton:
        if (RunImport(kFirstVacation)) CloseDialog(window);
        return true;
    case kImportSecondVacationButton:
        if (RunImport(kFirstVacation + 1)) CloseDialog(window);
        return true;
    case kImportThirdVacationButton:
        if (RunImport(kLastVacation)) CloseDialog(window);
        return true;
    case kListToggle:
        if (mList) {
            const bool templates = FindChildIsOn(mWindow.Get(), kListToggle);
            mList->SelectRow(templates ? 0 : -1, true, true, false);
            WindowOf(mList.Get())->Hide();
        }
        return true;
    default:
        return false;
    }
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandButtonClick)) return OnButtonClick(window, message);
    if (message->param1 != static_cast<int32_t>(kCommandSelectionChanged)) return false;
    if (!mList || message->param2 != kTemplateList) return true;

    if (GetCachedServiceObjectD()) FocusWindow(mWindow.Get());
    const int32_t row = mList->GetFirstSelectedRow();
    NeighborhoodList templates;
    ListTemplates(&templates);
    if (row >= 0 && static_cast<uint32_t>(row) < templates.size()) {
        ShowTemplate(templates[row].Get(), row);
    } else if (!OffersAllTemplates()) {
        ShowNoTemplate();
    } else if (templates.empty()) {
        ShowDescription(0x12);
    } else {
        // ORIGINAL-BUG: the row for every template is templates.size(), so the default picture is never shown for it
        // (0x7bd8e7), and without a selection the dialog can be accepted all the same.
        if (static_cast<uint32_t>(row) == templates.size() + 1) mPicture->SetImage(As<cIGZLegacyImage>(mDefaultPicture.Get()));
        SetWindowEnabled(mWindow.Get(), kAcceptButton, 1);
        WindowOf(mPicture.Get())->SetVisible(1);
        SetChildFlagNotify(mWindow.Get(), kNothingSelected, 0, 0);
        ShowDescription(row == 3 ? 0x14 : 0x15);
    }
    mWindow->Invalidate();
    return true;
}

void cTSWinProcNeighborhoodCreateNeighborhood::ShowTemplate(cITSNeighborhoodInfo *info, uint32_t row)
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (info && mPicture && services && services->GetService3()) {
        const int32_t *const area = WindowOf(mPicture.Get())->GetAreaPtr(); // left, top, right, bottom
        cRZAutoRefCount<cIGZBuffer> picture;
        const bool found = As<cITSNeighborhoodThumbnailSource>(services->GetService3())
                               ->GetScaledNeighborhoodThumbnail(info, area[2] - area[0], area[3] - area[1], cIGZBuffer::kIid,
                                                                picture.AsPPVoid());
        mPicture->SetImage(As<cIGZLegacyImage>(found ? picture.Get() : mDefaultPicture.Get()));
        while (mDescriptions.size() <= row) {
            cRZAutoRefCount<cIGZWinTextEdit> description;
            mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, description.AsPPVoid());
            mDescriptions.push_back(description);
        }
        ShowText(mDescriptions[row].Get(), info->GetDescription());
    }
    SetWindowEnabled(mWindow.Get(), kAcceptButton, 1);
    WindowOf(mPicture.Get())->SetVisible(1);
    SetChildFlagNotify(mWindow.Get(), kNothingSelected, 0, 0);
}

// The text for the row that takes every template.
void cTSWinProcNeighborhoodCreateNeighborhood::ShowDescription(uint16_t entry)
{
    const TableText text(kTexts, entry);
    cRZAutoRefCount<cIGZWinTextEdit> description;
    mWindow->GetChildInterfaceRecursive(kDescription, cIGZWinTextEdit::kIID, description.AsPPVoid());
    ShowText(description.Get(), text.AsInterface());
}

void cTSWinProcNeighborhoodCreateNeighborhood::ShowNoTemplate()
{
    SetWindowEnabled(mWindow.Get(), kAcceptButton, 0);
    if (mPicture) WindowOf(mPicture.Get())->Hide();
    // DEVIATION(ub-fix): without a description's text box, 0x7bda74 looks for it once more and writes to an empty list.
    if (!mDescriptions.empty()) ShowText(mDescriptions[0].Get(), &mNoDescription);
    SetChildFlagNotify(mWindow.Get(), kNothingSelected, 1, 0);
}

bool cTSWinProcNeighborhoodCreateNeighborhood::OffersAllTemplates() const
{
    return (appinit::HasOptionBits(kOptionAllTemplates) & 0xff) != 0 && (mCategory == 10 || mCategory == 1);
}

void cTSWinProcNeighborhoodCreateNeighborhood::ListTemplates(NeighborhoodList *templates)
{
    cITSNeighborhoodManager *const manager = NeighborhoodManager();
    templates->clear();
    for (const uint32_t kind : mKinds) manager->Filter(AsServiceList(*templates), kind, -1);

    const cRZString prefix(static_cast<const cIGZString &>(*GameStateController()->GetNeighborhoodInfo()->GetFilePrefix()));
    std::set<std::string> used; // the file prefixes of the templates the current neighbourhood's others were made from
    NeighborhoodList existing;
    manager->GetNamedList(prefix.ToChar(), AsServiceList(existing));
    for (const auto &info : existing) {
        if (!info->GetTextD()->IsEmpty()) used.insert(info->GetTextD()->ToChar());
    }
    std::erase_if(*templates, [&](const auto &info) { return used.contains(info->GetFilePrefix()->ToChar()); });
}

// A row with an empty first cell and `text` in the second.
void cTSWinProcNeighborhoodCreateNeighborhood::AddRow(const cIGZString *text, uint32_t key)
{
    const cRZString blank;
    mList->AddTextRow(&blank, nullptr, 0, key);
    mList->AddTextCellWithColors(mList->GetRowCount() - 1, text, mColors.mText, nullptr, 0);
}

void cTSWinProcNeighborhoodCreateNeighborhood::FillList()
{
    if (!mList) return;
    mList->ClearRows(true);
    NeighborhoodList templates;
    ListTemplates(&templates);
    uint32_t count = 0;
    for (const auto &info : templates) AddRow(info->GetName(), count++);
    if (OffersAllTemplates() && count != 0) {
        const TableText all(kTexts, count == 3 ? 0xf : 0x10);
        AddRow(all.AsInterface(), count++);
    }
    SetChildFlagNotify(mWindow.Get(), kTemplateList, !mHasListToggle && count != 0, 0);
    SetChildFlagNotify(mWindow.Get(), kNothingLeftLabel, count == 0, 0);
    SetChildFlagNotify(mWindow.Get(), kNothingLeftPicture, count == 0, 0);
    if (mList->GetRowCount() != 0) mList->SelectRow(0, true, true, false);
}

void cTSWinProcNeighborhoodCreateNeighborhood::AcceptSelection()
{
    if (!mList) return;
    const int32_t row = mList->GetFirstSelectedRow();
    NeighborhoodList templates;
    ListTemplates(&templates);
    if (row < 0) return;
    if (static_cast<uint32_t>(row) < templates.size()) {
        mCount = 1;
        AddTemplate(row, true);
    } else if (OffersAllTemplates()) {
        mCount = static_cast<uint32_t>(templates.size());
        for (uint32_t i = 0; i < templates.size(); ++i) AddTemplate(i, false);
    }
}

// `editedDescription`: with the player's text for it rather than the template's own.
void cTSWinProcNeighborhoodCreateNeighborhood::AddTemplate(uint32_t index, bool editedDescription)
{
    NeighborhoodList templates;
    ListTemplates(&templates);
    cITSNeighborhoodInfo *const info = templates[index].Get();
    cRZString description(static_cast<const cIGZString &>(*info->GetDescription()));
    if (editedDescription && index < mDescriptions.size()) mDescriptions[index]->GetText(description);

    cRZAutoRefCount<cIGZBuffer> thumbnail;
    cITSUIServiceManager *const services = GetUIServiceManager();
    if (auto *const thumbnails = services ? As<cITSNeighborhoodThumbnailSource>(services->GetService3()) : nullptr)
        thumbnails->GetNeighborhoodThumbnail(info, cIGZBuffer::kIid, thumbnail.AsPPVoid());

    const cRZAutoRefCount<cITSNewNeighborhoodSpecification> specification = NewSpecification();
    if (!specification) return;
    specification->SetName(info->GetName());
    specification->SetDescription(&description);
    specification->SetTemplate(info);
    specification->SetKind(info->GetKind());
    specification->SetCategory(mCategory);
    if (thumbnail) specification->SetThumbnail(thumbnail.Get());
    AddSpecification(specification.Get());
}

bool cTSWinProcNeighborhoodCreateNeighborhood::RunImport(uint32_t kind)
{
    const cRZAutoRefCount<cITSWinProcNeighborhoodImport> dialog(NewImportDialog());
    cRZAutoRefCount<cIGZScriptableControlSet> controls;
    dialog->Init(controls.AsOut(), kind, mCategory);
    if (dialog->Run() != cITSWinProcNeighborhoodImport::kCreate) return false;

    const cRZAutoRefCount<cITSNewNeighborhoodSpecification> specification = NewSpecification();
    cRZString terrainFile;
    if (!specification || !dialog->GetTerrainFile(&terrainFile)) return false;
    cRZString name, description, terrainType;
    dialog->GetName(&name);
    dialog->GetDescription(&description);
    dialog->GetTerrainType(&terrainType);
    cIGZUnknown *const thumbnail = dialog->GetThumbnail();
    specification->SetName(&name);
    specification->SetDescription(&description);
    specification->SetTerrainType(&terrainType);
    specification->SetTerrainFile(&terrainFile);
    specification->SetThumbnail(thumbnail);
    specification->SetKind(kind);
    specification->SetCategory(mCategory);
    AddSpecification(specification.Get());
    mCount = 1;
    return true;
}

// ORIGINAL-BUG: 0x7bc94f and 0x7bc42c count the specification once more than they let it go, so it is never freed.
void cTSWinProcNeighborhoodCreateNeighborhood::AddSpecification(cITSNewNeighborhoodSpecification *specification)
{
    if (!mSpecifications) return;
    mSpecifications->push_back(cRZAutoRefCount<cITSNewNeighborhoodSpecification>(specification));
    specification->AddRef();
}
