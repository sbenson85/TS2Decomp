// cTSWinProcCustomObjectDialog (src/ui/cTSWinProcCustomObjectDialog.h). Built /O1 as the game's.
#include "ui/cTSWinProcCustomObjectDialog.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZAny.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZWin.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSGlobals.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersA.h"
#include "rz/RZFileStreams.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZFileName.h"
#include "ts/cTSString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIWinListBox.h" // ParseColorProperty

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomObjectDialog_vftable=??_7cTSWinProcCustomObjectDialog@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomObjectDialog_Constructor=??0cTSWinProcCustomObjectDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomObjectDialog_Destructor=??1cTSWinProcCustomObjectDialog@@UAE@XZ")

namespace {

constexpr uint32_t kStringTable = 0xfa;
constexpr uint32_t kStringGroup = 0x7fa7dc7c;

// Entries of the dialog's string table.
constexpr uint16_t kTextListFileHeader = 0x27;
constexpr uint16_t kTextKindFormat = 0x20, kTextDefinitionFormat = 0x21, kTextCatalogNameFormat = 0x22,
                   kTextCatalogTextFormat = 0x23;
constexpr uint16_t kTextReplacesShipped = 0x25, kTextNeighborhoods = 0x26, kTextBehaviors = 0x27,
                   kTextConstants = 0x28;

// FolderPackageInfo::mLists, as cTSObjectFolder fills them.
constexpr int kTreeTables = 0, kConstants = 1, kBehaviors = 2, kNeighborhoods = 3;

constexpr char kDisableKey[] = "disableCustomObjects";
constexpr char kDisabledKey[] = "customObjectsDisabled";
constexpr char kVerboseKey[] = "customObjectsDialogVerbose";

constexpr char kRule[] = "\n--------------------------------------------------------------------------\n";
constexpr char kSecondRule[] = "\n\n--------------------------------------------------------------------------\n";

// A text of the dialog's string table, loaded for one scope.
struct TableText {
    union {
        cTSString value;
    };
    explicit TableText(uint16_t entry)
    {
        value.Construct(kStringTable, entry, kStringGroup, cTSString::kStringTableType);
    }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
    ~TableText() { value.Destruct(); }
    const std::string &Text() const { return value.mString.mString; }
    const char *c_str() const { return Text().c_str(); }
};

// The file name and extension of a path, which GetFileName constructs in place.
struct PackageFileName {
    union {
        cRZString value;
    };
    explicit PackageFileName(cRZFileName &path) { path.GetFileName(&value); }
    PackageFileName(const PackageFileName &) = delete;
    PackageFileName &operator=(const PackageFileName &) = delete;
    ~PackageFileName() { value.Destruct(); }
};

// The string table entry naming a kind of object.
uint16_t KindTextEntry(const FolderPackageEntry &object)
{
    if (object.mA == 7) return object.mB != 0 ? 0xa : 0xb;
    if (object.mA >= 1 && object.mA <= 6) return static_cast<uint16_t>(0xb + object.mA);
    if (object.mA >= 8 && object.mA <= 0x13) return static_cast<uint16_t>(0xa + object.mA);
    return 0x1e;
}

// One tab-indented line per name.
void AppendNames(cRZString &text, const std::vector<FolderString, GZServiceAllocator<FolderString>> &names)
{
    for (const FolderString &name : names) {
        cRZString line;
        line.Sprintf("\t%s. \n", name.c_str());
        text.mString += line.mString;
    }
}

bool BoolSetting(cIGZPropertySetString *settings, const char *name)
{
    gz::AnyBoolean value(0);
    GZServiceString key(name);
    settings->GetPropertyValue(&key, &value);
    return value.mValue != 0;
}

} // namespace

// Both are what the members do by themselves.
cTSWinProcCustomObjectDialog::cTSWinProcCustomObjectDialog() {}

cTSWinProcCustomObjectDialog::~cTSWinProcCustomObjectDialog() noexcept {}

bool cTSWinProcCustomObjectDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow.Assign(window);
    if (!mWindow) return false;
    if (!mProperties.LoadFromChild(As<cIGZWin>(mWindow.Get()), kPropertiesId)) return true;

    const auto loadImage = [this](cRZAutoRefCount<cIGZLegacyImage> &image, const char *property) {
        void **const out = image.AsPPVoid();
        ui_image::LoadUIImageResource(mProperties.GetNumber(property, true), cIGZBuffer::kIid, out, kImageGroupId);
    };
    loadImage(mScrollbarThumb, "kListBoxScrollbarThumb");
    loadImage(mScrollbarArrows, "kListBoxScrollbarArrows");
    loadImage(mScrollbarContainer, "kListBoxScrollbarContainer");

    const auto loadColor = [this](const char *property, uint32_t *color) {
        cTSUIWinListBoxAdapters::ParseColorProperty(&mProperties, nullptr, property, color);
    };
    loadColor("kListBoxTextColorNormal", &mTextColors[0]);
    loadColor("kListBoxTextColorSelected", &mTextColors[1]);
    loadColor("kListBoxTextColorHighlited", &mTextColors[2]);
    loadColor("kListBoxTextColorDisabled", &mTextColors[3]);
    loadColor("kListBoxSelectedRowColor", &mSelectedRowColor);
    loadColor("kListBoxBgColorNormal", &mBgColorNormal);
    loadColor("kListBoxBgColorHighlited", &mBgColorHighlighted);
    loadColor("kListBoxBgColorDisabled", &mBgColorDisabled);

    mRowHeight = mProperties.GetNumber("kListBoxRowHeight", false);
    mColumnWidth = 5;

    // The warning icon, scaled to the row height less a margin, widens the first column.
    cRZAutoRefCount<cIGZBuffer> icon;
    ui_image::LoadUIImageResource(mProperties.GetNumber("kListBoxWarningIcon", true), cIGZBuffer::kIid,
                                  icon.AsPPVoid(), kImageGroupId);
    if (icon) {
        const uint32_t height = mRowHeight - 5;
        const float scale = static_cast<float>(height) / static_cast<float>(icon->GetHeight());
        void **const out = mWarningIcon.AsPPVoid();
        const float width = static_cast<float>(icon->GetWidth()) * scale;
        ui_image::ScaleBuffer(icon.Get(), static_cast<int32_t>(width), static_cast<int32_t>(height), cIGZBuffer::kIid,
                              out, 0);
        if (mWarningIcon) mColumnWidth += mWarningIcon->GetWidth();
    }

    ServiceQueryHolder ctrlMgrRef;
    ctrlMgrRef.QueryWithIdsC();
    if (auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(ctrlMgrRef.mObject)) {
        mFont.Assign(static_cast<cIGZFont *>(ctrlMgr->GetFont(mProperties.GetNumber("kListBoxFont", true))));
        if (!mFont) mFont.Assign(static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId)));
    }

    if (SetUpListBox(kListId, cITSWinListBox::kIid, mList.AsPPVoid())) {
        mList->AddColumn(mColumnWidth);
        mList->SetColumnAlignment(0, 2);
        const uint32_t width = mList->AsIGZWin()->GetWidth();
        mList->AddColumn(width - mColumnWidth);
        mList->AddSortCriterion(1, true, &CompareRows);
    }
    ctrlMgrRef.ReleaseObject();
    return true;
}

bool cTSWinProcCustomObjectDialog::SetUpListBox(uint32_t childId, uint32_t riid, void **out)
{
    if (!mWindow) return false;
    cRZAutoRefCount<cITSWinListBox> list;
    if (!mWindow->GetChildInterfaceRecursive(childId, cITSWinListBox::kIid, list.AsPPVoid())) return false;

    list->SetFont(mFont.Get());
    list->SetRowHeight(mRowHeight);
    cIGZWin *const listWindow = list->AsIGZWin();
    const uint32_t height = listWindow->GetHeight();
    list->SetVisibleRowCount(height / list->GetRowHeight());
    list->SetTransparentBackground(true);
    list->SetScrollbar(true, false, nullptr, mScrollbarContainer.Get(), mScrollbarThumb.Get(), 3);
    list->SetSelectedBgColor(mSelectedRowColor, true);
    list->SetHoverBgColor(mBgColorHighlighted, true);
    list->SetNormalBgColor(mBgColorNormal, true);
    list->SetDisabledBgColor(mBgColorDisabled, true);
    return list->QueryInterface(riid, out);
}

bool cTSWinProcCustomObjectDialog::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow.Assign(nullptr);
    mScript.Assign(nullptr);
    mList.Assign(nullptr);
    mFont.Assign(nullptr);
    mWarningIcon.Assign(nullptr);
    mScrollbarContainer.Assign(nullptr);
    mScrollbarArrows.Assign(nullptr);
    mScrollbarThumb.Assign(nullptr);
    return true;
}

bool cTSWinProcCustomObjectDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == kCommandListSelection) {
        uint32_t index = 0;
        if (message->param2 == kListId && mList->GetFirstSelectedRow() != -1) {
            mList->GetRowKey(mList->GetFirstSelectedRow(), &index);
        }
        ShowEntryDetails(index);
        return true;
    }
    if (message->param1 == kCommandControl) return OnButton(window, message);
    return false;
}

bool cTSWinProcCustomObjectDialog::OnButton(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    switch (message->param2) {
    case kBtnDisableCustom:
    case kBtnEnableCustom: {
        GZWinEnableOnlyInRange(mWindow.Get(), kBtnDisableCustom, 2, message->param2);
        ScopedRef settingsRef;
        AcquireSettingsService(&settingsRef);
        {
            GZServiceString key(kDisableKey);
            gz::AnyBoolean value(message->param2 == kBtnDisableCustom ? 1 : 0);
            static_cast<cIGZPropertySetString *>(settingsRef.mObject)->SetProperty(&key, &value);
        }
        settingsRef.ReleaseObject();
        return true;
    }
    case kBtnClose:
        ServiceCallWithHeld(window, 0);
        return true;
    default:
        return false;
    }
}

bool cTSWinProcCustomObjectDialog::LoadDialog()
{
    // AsOut lets go of the last script first.
    if (!LoadUIScript(kScriptInstance, nullptr, nullptr, mScript.AsOut(), true)) return false;
    if (!mScript) return false;
    mScript->SetOwnsWindows(false);
    ifaces::cIGZWin *const window = As<ifaces::cIGZWin>(mScript->GetWindowAt(0));
    if (window == nullptr) return false;
    if (window->GetParent() != nullptr) {
        static_cast<ifaces::cIGZWin *>(window->GetParent())->RemoveChild(window);
    }
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!window->QueryInterface(cIGZWinProcHost::kIID, host.AsPPVoid())) return false;
    return host->SetWinProc(this);
}

uint32_t cTSWinProcCustomObjectDialog::ShowModal(bool forceShow)
{
    if (mWindow && !mShowingModal) {
        ServiceQueryHolder winMgrRef;
        winMgrRef.QueryWithIdsA();
        if (auto *const winMgr = static_cast<cIGZWinMgr *>(winMgrRef.mObject)) {
            if (ReadCustomObjectSettings() || forceShow) {
                if (winMgr->GetMainWindow() != nullptr) {
                    // Centre the dialog in the main window.
                    ifaces::cIGZWin *const parent = As<ifaces::cIGZWin>(winMgr->GetMainWindow());
                    ifaces::cIGZWin *const screen = As<ifaces::cIGZWin>(winMgr->GetMainWindow());
                    ifaces::cIGZWin *const window = mWindow.Get();
                    const int32_t windowHeight = window->GetHeight();
                    const int32_t y = (parent->GetHeight() - windowHeight) / 2;
                    const int32_t screenWidth = screen->GetWidth();
                    const int32_t x = (screenWidth - window->GetWidth()) / 2;
                    window->MoveTo(x, y);
                }
                mShowingModal = true;
                const uint32_t result = winMgr->DoModal(As<cIGZUnknown>(mWindow.Get()));
                mWindow->Hide();
                mShowingModal = false;
                mWindow->Teardown();
                winMgrRef.ReleaseObject();
                return result;
            }
            mWindow->Teardown();
        }
        winMgrRef.ReleaseObject();
    }
    mShowingModal = false;
    return 0;
}

bool cTSWinProcCustomObjectDialog::ReadCustomObjectSettings()
{
    if (!mWindow) return false;
    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    auto *const settings = static_cast<cIGZPropertySetString *>(settingsRef.mObject);
    bool any;
    {
        const bool disable = BoolSetting(settings, kDisableKey);
        GZWinEnableOnlyInRange(mWindow.Get(), kBtnDisableCustom, 2, disable ? kBtnDisableCustom : kBtnEnableCustom);

        const bool disabled = BoolSetting(settings, kDisabledKey);
        SetChildFlagNotify(mWindow.Get(), kShownWhenOnId, disabled ? 0 : 1, 0);
        SetChildFlagNotify(mWindow.Get(), kShownWhenOffId, disabled ? 1 : 0, 0);
        SetChildFlagNotify(mWindow.Get(), kShownWhenOnId2, disabled ? 0 : 1, 0);
        SetChildFlagNotify(mWindow.Get(), kShownWhenOffId2, disabled ? 1 : 0, 0);

        As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable())->GetPackageInfos(&mPackageInfos);
        const bool verbose = BoolSetting(settings, kVerboseKey);

        const TableText header(kTextListFileHeader);
        cRZString markedText, otherText;
        const uint32_t count = static_cast<uint32_t>(mPackageInfos.size());
        for (uint32_t index = 0; index < count; ++index) {
            bool marked = false;
            cRZString details;
            cRZString name;
            BuildEntryDetails(index, &details, verbose, &marked);
            GetEntryName(index, &name, &marked);
            const uint32_t self = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(this));
            if (marked && mWarningIcon) {
                mList->AddImageRow(mWarningIcon.Get(), self, index, false);
            } else {
                const cRZString empty;
                mList->AddTextRow(&empty, nullptr, self, index);
            }
            (marked ? markedText : otherText).mString += details.mString;
            mList->AddTextCellWithColors(mList->GetRowCount() - 1, &name, mTextColors, nullptr, self);
        }

        cRZString path;
        appinit::GetAppOptionText(kListFileOptionId, &path, 1, 0, -1);
        path.mString += "CustomContentObjects.txt";
        cRZOFStream file(path, 0, 0, 0, 0);
        if (file.GetError() == 0) {
            file.SetRZCharStr(header.c_str());
            file.SetRZCharStr(kRule);
            file.SetRZCharStr(markedText.mString.c_str());
            file.SetRZCharStr(kSecondRule);
            file.SetRZCharStr(otherText.mString.c_str());
        }

        if (mList->GetRowCount() != 0) {
            mList->Sort();
            mList->SelectRow(mList->GetTopRow(), true, true, false);
        } else {
            SetChildFlagNotify(mWindow.Get(), kListId, 0, 0);
            SetChildFlagNotify(mWindow.Get(), kDetailsTextId, 0, 0);
            SetChildFlagNotify(mWindow.Get(), kDetailsExtraId, 0, 0);
        }
        any = !mPackageInfos.empty();
    }
    settingsRef.ReleaseObject();
    return any;
}

void cTSWinProcCustomObjectDialog::ShowEntryDetails(uint32_t index)
{
    if (!mWindow || index >= mPackageInfos.size()) return;
    auto *const text = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kDetailsTextId));
    if (text == nullptr) return;

    ScopedRef settingsRef;
    AcquireSettingsService(&settingsRef);
    {
        const bool verbose = BoolSetting(static_cast<cIGZPropertySetString *>(settingsRef.mObject), kVerboseKey);
        cRZString details;
        bool marked;
        BuildEntryDetails(index, &details, verbose, &marked);
        text->SetCaption(static_cast<cIGZString *>(&details));

        cRZAutoRefCount<cIGZWinTextEdit> edit;
        if (text->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) edit->ScrollToTop();
    }
    settingsRef.ReleaseObject();
}

bool cTSWinProcCustomObjectDialog::HasIssues(const FolderPackageInfo &info)
{
    if (!info.mLists[kNeighborhoods].empty() || info.mFlag) return true;
    return info.mEntries.empty() && (!info.mLists[kBehaviors].empty() || !info.mLists[kTreeTables].empty() ||
                                     !info.mLists[kConstants].empty());
}

void cTSWinProcCustomObjectDialog::GetEntryName(uint32_t index, cRZString *name, bool *hasIssues)
{
    *hasIssues = false;
    if (index >= mPackageInfos.size()) return;
    const FolderPackageInfo &info = mPackageInfos[index];

    cRZFileName path(cRZString(info.mName.c_str()));
    const PackageFileName fileName(path);
    name->mString.assign(fileName.value.mString);
    if (HasIssues(info)) *hasIssues = true;
}

void cTSWinProcCustomObjectDialog::BuildEntryDetails(uint32_t index, cRZString *outText, bool verbose,
                                                     bool *hasIssues)
{
    *hasIssues = false;
    if (index >= mPackageInfos.size()) return;
    const FolderPackageInfo &info = mPackageInfos[index];

    cRZString text(info.mName.c_str());
    text.mString += "\n";
    for (const FolderPackageEntry &object : info.mEntries) {
        cRZString kind;
        kind.mString = TableText(KindTextEntry(object)).Text();
        cRZString line;
        if (verbose) {
            line.Sprintf(TableText(kTextKindFormat).c_str(), kind.mString.c_str());
            text.mString += line.mString;
            text.mString += "\n";
            line.Sprintf(TableText(kTextDefinitionFormat).c_str(), object.mText[0].c_str());
            text.mString += line.mString;
            text.mString += "\n";
        }
        line.Sprintf(TableText(kTextCatalogNameFormat).c_str(), object.mText[1].c_str());
        text.mString += line.mString;
        text.mString += "\n";
        line.Sprintf(TableText(kTextCatalogTextFormat).c_str(), object.mText[2].c_str());
        text.mString += line.mString;
        text.mString += "\n";
    }

    if (info.mFlag) {
        text.mString += TableText(kTextReplacesShipped).Text();
        text.mString += "\n";
    }
    if (!info.mLists[kNeighborhoods].empty()) {
        text.mString += TableText(kTextNeighborhoods).Text();
        if (verbose) {
            text.mString += ":\n";
            AppendNames(text, info.mLists[kNeighborhoods]);
        } else {
            text.mString += "\n";
        }
    }
    if (info.mEntries.empty()) {
        // Behaviour or tables with no object of their own. Outside verbose mode a neighbourhood warning stands for it.
        if ((verbose || info.mLists[kNeighborhoods].empty()) &&
            (!info.mLists[kBehaviors].empty() || !info.mLists[kTreeTables].empty())) {
            text.mString += TableText(kTextBehaviors).Text();
            if (verbose && !info.mLists[kBehaviors].empty()) {
                text.mString += ":\n";
                AppendNames(text, info.mLists[kBehaviors]);
            } else {
                text.mString += "\n";
            }
        }
        if (!info.mLists[kConstants].empty()) {
            text.mString += TableText(kTextConstants).Text();
            if (verbose) {
                text.mString += ":\n";
                AppendNames(text, info.mLists[kConstants]);
            } else {
                text.mString += "\n";
            }
        }
    }
    text.mString += "\n";
    outText->mString.assign(text.mString);
    if (HasIssues(info)) *hasIssues = true;
}

int8_t __cdecl cTSWinProcCustomObjectDialog::CompareRows(uint32_t cellDataA, uint32_t cellDataB, uint32_t rowKeyA,
                                                         uint32_t rowKeyB, bool)
{
    if (cellDataA == 0 || cellDataB == 0) return 0;
    auto *const dialog = reinterpret_cast<cTSWinProcCustomObjectDialog *>(static_cast<uintptr_t>(cellDataA));

    cRZString nameA;
    bool markedA = false;
    dialog->GetEntryName(rowKeyA, &nameA, &markedA);
    cRZString nameB;
    bool markedB = false;
    dialog->GetEntryName(rowKeyB, &nameB, &markedB);

    if (markedA && !markedB) return -1;
    if (!markedA && markedB) return 1;
    return static_cast<int8_t>(nameA.CompareTo(nameB, true));
}

using Adapters = cTSWinProcCustomObjectDialogAdapters;
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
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
bool __fastcall Adapters::OnButton(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnButton(window, message);
}
bool __fastcall Adapters::LoadDialog(Self *self) { return self->Self::LoadDialog(); }
uint32_t __fastcall Adapters::ShowModal(Self *self, void *, uint32_t forceShow)
{
    return self->Self::ShowModal(static_cast<uint8_t>(forceShow) != 0);
}
void __fastcall Adapters::GetEntryName(Self *self, void *, uint32_t index, cRZString *name, bool *hasIssues)
{
    self->Self::GetEntryName(index, name, hasIssues);
}
bool __fastcall Adapters::ReadCustomObjectSettings(Self *self) { return self->ReadCustomObjectSettings(); }
bool __fastcall Adapters::SetUpListBox(Self *self, void *, uint32_t childId, uint32_t riid, void **out)
{
    return self->SetUpListBox(childId, riid, out);
}
void __fastcall Adapters::BuildEntryDetails(Self *self, void *, uint32_t index, cRZString *outText, uint32_t verbose,
                                            bool *hasIssues)
{
    self->BuildEntryDetails(index, outText, static_cast<uint8_t>(verbose) != 0, hasIssues);
}
void __fastcall Adapters::ShowEntryDetails(Self *self, void *, uint32_t index) { self->ShowEntryDetails(index); }
