// cTSUICASComponentPetBin (src/ui/cTSUICASComponentPetBin.h).
#include "ui/cTSUICASComponentPetBin.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitDataBreeds.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZCOM.h"
#include "misc/UtilitiesC.h" // ServiceQueryHolder
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/TopCallersA.h" // SetWindowEnabled
#include "rz/cRZFileName.h"
#include "ts/cTSArchiveDesc.h"
#include "ts/cTSArchiver.h"
#include "ts/cTSCustomContentSupport.h" // BreedNamesKey
#include "ts/cTSString.h"
#include "ui/CASPetPanelParts.h"
#include "ui/UIQueries.h" // GetWindowFlagProperty
#include "ui/cGZWinMsgBox.h"
#include "ui/cIGZWinFlatRect.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUICollectionsSupport.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUISimEditor.h"

#pragma comment(linker, "/alternatename:_ts2_PetBin_vftable=??_7cTSUICASComponentPetBin@nTSUICAS@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_PetBin_handler_vftable=??_7cTSUICASComponentPetBin@nTSUICAS@@6BcITSUIWinHandler@@@")
#pragma comment(linker, "/alternatename:_ts2_PetBin_component_vftable=??_7cTSUICASComponentPetBin@nTSUICAS@@6BcITSUICASComponent@1@@")
#pragma comment(linker, "/alternatename:_ts2_PetBin_filter_vftable=??_7cTSUICASComponentPetBin@nTSUICAS@@6BcIGZWinMessageFilter@@@")
#pragma comment(linker, "/alternatename:_ts2_PetBin_bin_vftable=??_7cTSUICASComponentPetBin@nTSUICAS@@6B@")

extern "C" const OwnedVTable ts2_PetBin_vftable;
extern "C" const OwnedVTable ts2_PetBin_handler_vftable;
extern "C" const OwnedVTable ts2_PetBin_component_vftable;
extern "C" const OwnedVTable ts2_PetBin_filter_vftable;
extern "C" const OwnedVTable ts2_PetBin_bin_vftable;

namespace nTSUICAS {

using namespace nTSCASCore;

namespace {

// What a breed and a coat are of an outfit.
constexpr uint32_t kCoatAspects = kAspectCoatLayers | kAspectEyeColor;
constexpr uint32_t kBreedAspects = kCoatAspects | kAspectCoatShape | kAspectCoatFlags;

// The name of a breed in its string set.
constexpr uint32_t kNameString = 1;
constexpr int32_t kAnyLanguage = -1;

constexpr uint32_t kArchiveDescClass = 0x71a37d3c;
// the high word is ignored: 0x5c529a and cGZWinMsgBox read only the low one
constexpr uint32_t kYesNoBox = 0x30000 | cGZWinMsgBox::kStyleYesNo;

// The texts of the panel.
struct PetBinText : cTSString {
    enum Entry : uint16_t {
        kExportTitle = 0xc,
        kExported = 0xd, // with the file's name and its folder
        kNotExported = 0x10,
        kDeleteCoatQuestion = 0x1c,
        kDeleteBreedQuestion = 0x1d,
        kDeleteCoatTitle = 0x1e,
        kDeleteBreedTitle = 0x1f,
    };
    static constexpr uint16_t kTable = 0x96;
    static constexpr uint32_t kGroup = 0x7f549c7f;

    explicit PetBinText(Entry entry) { Construct(kTable, entry, kGroup, kStringTableType); }
};

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

bool GetOutfit(const cGZPersistResourceKey &key, cRZAutoRefCount<cITSSimOutfitData> &outfit)
{
    return static_cast<uint8_t>(
               clothing::PersistSystem()->GetResource(&key.type, clothing::kOutfitIid, outfit.AsPPVoid(), 0, 0)) != 0;
}

// What the message box says of a breed that was written to `path`.
void DescribeExport(const cRZString &path, cRZString *message)
{
    cRZFileName file(path);
    cRZString folder;
    cRZString name;
    folder.Destruct(); // the two are made in raw memory
    name.Destruct();
    file.GetDrivePath(&folder);
    file.GetFileName(&name);
    message->Sprintf(PetBinText(PetBinText::kExported).mString.ToChar(), name.ToChar(), folder.ToChar());
}

} // namespace

const void *cTSUICASComponentPetBin::OwnVTable() { return &ts2_PetBin_vftable; }
const void *cTSUICASComponentPetBin::OwnHandlerVTable() { return &ts2_PetBin_handler_vftable; }
const void *cTSUICASComponentPetBin::OwnComponentVTable() { return &ts2_PetBin_component_vftable; }
const void *cTSUICASComponentPetBin::OwnFilterVTable() { return &ts2_PetBin_filter_vftable; }
const void *cTSUICASComponentPetBin::OwnBinVTable() { return &ts2_PetBin_bin_vftable; }

cITSUICASComponent *__cdecl cTSUICASComponentPetBin::Create() { return new cTSUICASComponentPetBin; }

cTSUICASComponentPetBin::cTSUICASComponentPetBin() {}

cTSUICASComponentPetBin::~cTSUICASComponentPetBin() noexcept {}

bool cTSUICASComponentPetBin::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != kIid) return cTSUICASComponentBin::QueryInterface(riid, ppv);
    if (!ppv) return false;
    *ppv = this;
    cTSUICASComponentPetBin::AddRef();
    return true;
}

// ---- the panel ----

bool cTSUICASComponentPetBin::Init(cITSUISimEditor *editor)
{
    cTSUICASComponentBin::Init(editor);
    bool ofCoats = false;
    SetMode(GetWindowFlagProperty(Self(), kCoatsProperty, &ofCoats) && ofCoats ? kCoats : kBreeds);

    constexpr auto kOnSave = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnSave);
    constexpr auto kOnDelete = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnDelete);
    mButtonHandlers[kExportButton] = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnExport);
    mButtonHandlers[kUploadBreedButton] = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnUnusedButton);
    mButtonHandlers[kSaveBreedButton] = kOnSave;
    mButtonHandlers[kDeleteBreedButton] = kOnDelete;
    mButtonHandlers[kSaveCoatButton] = kOnSave;
    mButtonHandlers[kDeleteCoatButton] = kOnDelete;
    mButtonHandlers[kSaveRewardButton] = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnSaveAsReward);
    mButtonHandlers[kAllBreedsButton] = static_cast<cTSUIButtonHandler>(&cTSUICASComponentPetBin::OnShowAllBreeds);
    ShowChild(*this, kSaveRewardButton, false);
    // cGZWin::kFlagCanFocus: the panel has text edits.
    if (ifaces::cIGZWin *const window = GetWindow()) window->SetFlag(0x8000, 1);
    mIsReady = true;
    return true;
}

bool cTSUICASComponentPetBin::Update(uint32_t time)
{
    if (mItemsStale && !mIsListing) {
        mIsListing = true;
        SetItemsChanged(true);
        Open();
        mItemsStale = false;
        mIsListing = false;
    }
    return cTSUICASComponentBin::Update(time);
}

bool cTSUICASComponentPetBin::Open()
{
    if (mMode == kCoats) KeepOwnLook();
    mBreedNameKeys.clear();
    if (mMode == kBreeds) FindBreedNames();
    return cTSUICASComponentBin::Open();
}

bool cTSUICASComponentPetBin::Close()
{
    mBreedNames.clear();
    return cTSUICASComponentBin::Close();
}

void cTSUICASComponentPetBin::SetMode(Mode mode)
{
    if (mode == mMode) return;
    mMode = mode;
    mBin.Assign(nullptr);
    if (mMode == kBreeds) {
        mBinKey = GetBreedBinKey();
        mBinType = kBinGamePetBreed;
        if (mCatalog) {
            mCatalog->SetTypeMask(kBinBreedCollection);
            mCatalog->Refresh();
        }
        ShowChild(*this, kSaveBreedButton, true);
        ShowChild(*this, kDeleteBreedButton, true);
    } else if (mMode == kCoats) {
        mBinKey = pet_bin::GetCoatBinKey();
        mBinType = kBinGamePetCoat;
        ShowChild(*this, kSaveCoatButton, true);
        ShowChild(*this, kDeleteCoatButton, true);
    } else {
        mBinKey = {};
    }
}

bool cTSUICASComponentPetBin::ChooseBin()
{
    if (mMode == kNothing) return false;
    if (static_cast<uint8_t>(
            clothing::PersistSystem()->GetResource(&mBinKey.type, cITSBinInfo::kInterfaceId, mBin.AsPPVoid(), 0, 0)))
        return true;
    if (!mBin) CreatePetBin(mBinKey, mMode == kBreeds, mBin.AsOut()); // 0x604204
    return static_cast<bool>(mBin);
}

void cTSUICASComponentPetBin::KeepOwnLook()
{
    if (!mOwnLook) GZCOM()->GetClassObject(clothing::kOutfitTypeId, clothing::kOutfitIid, mOwnLook.AsPPVoid());
    if (!mOwnLook || IsActive()) return;
    mHasOwnLook = false;
    if (Outfit *const outfit = mSimEditor->GetOutfit()) {
        mOwnLook->CopyFrom(outfit, kCoatAspects | kAspectSpecies);
        mHasOwnLook = true;
    }
}

bool cTSUICASComponentPetBin::IsCollectionTabSelected() { return mCatalog && mCatalog->GetSelectedCollection(); }

void cTSUICASComponentPetBin::OnCollectionSelected(uint32_t)
{
    if (!mIsReady || !mCatalog) return;
    mPrefersCollection = mCatalog->GetSelectedCollection() != nullptr;
    FindChildAndSetEnabled(Self(), kAllBreedsButton, !mPrefersCollection);
    SetItemsChanged(true);
    RefreshItems();
}

void cTSUICASComponentPetBin::OnShowAllBreeds(uint32_t)
{
    FindChildAndSetEnabled(Self(), kAllBreedsButton, true);
    if (mCatalog) mCatalog->Deselect(false);
    mPrefersCollection = false;
    SetItemsChanged(true);
    RefreshItems();
}

void cTSUICASComponentPetBin::UpdateButtons()
{
    ShowChild(*this, kExportButton, mMode == kBreeds);
    ShowChild(*this, kUploadBreedButton, mMode == kBreeds);
    const cRZAutoRefCount<Outfit> outfit = GetSelectedOutfit();
    const bool isPlayers = outfit && outfit->GetProduct() == 0;
    const bool isPlayersBreed = mMode == kBreeds && isPlayers;
    SetWindowEnabled(GetWindow(), kExportButton, isPlayersBreed);
    SetWindowEnabled(GetWindow(), kUploadBreedButton, isPlayersBreed);
    SetWindowEnabled(GetWindow(), kDeleteBreedButton, isPlayersBreed);
    SetWindowEnabled(GetWindow(), kDeleteCoatButton, mMode == kCoats && isPlayers);
    cTSUICASComponent::UpdateButtons();
}

// ---- the look of the pet ----

cRZAutoRefCount<cITSSimOutfitData> cTSUICASComponentPetBin::GetSelectedOutfit()
{
    cRZAutoRefCount<Outfit> outfit;
    Key key{};
    if (GetSelectedKey(&key)) GetOutfit(key, outfit);
    return outfit;
}

void cTSUICASComponentPetBin::ApplyLook(Outfit *look, uint32_t aspects)
{
    mSimEditor->CopyLookFrom(look, aspects);
    mSimEditor->MarkChanged(kChangedLook);
    mSimEditor->Refresh(true, true);
}

void cTSUICASComponentPetBin::SelectOutfit(Outfit *outfit)
{
    if (!outfit || mMode == kNothing || mIsSelecting) return;
    mIsSelecting = true;
    ApplyLook(outfit, mMode == kBreeds ? kBreedAspects : kCoatAspects);
    mHasPicked = true;
    mSelectedOutfit.Assign(outfit);
    mSimEditor->NotifyComponentChange(kChangedLook);
    mSelectedOutfit.Assign(outfit); // the panels that were told may have selected another
    mSimEditor->QueueEvent(cTSUISimEditor::kUsedSimBin, 0);
    UpdateAcceptButton();
    UpdateToggles();
    if (mMode == kBreeds) mSimEditor->RecordUndoStep(kChangedCoat);
    mIsSelecting = false;
}

void cTSUICASComponentPetBin::Accept(uint32_t)
{
    if (mHasPicked && mMode == kCoats) mSimEditor->RecordUndoStep(kChangedCoat);
    Close();
}

void cTSUICASComponentPetBin::Cancel(uint32_t)
{
    if (mHasPicked && mMode == kCoats) {
        if (mOwnLook && mHasOwnLook) {
            ApplyLook(mOwnLook.Get(), kCoatAspects);
            mSimEditor->NotifyComponentChange(kChangedLook);
        }
        mHasPicked = false;
    }
    Close();
}

// ---- the names of the breeds ----

void cTSUICASComponentPetBin::FindBreedNames()
{
    if (!mBin) ChooseBin();
    if (!mBin) return;
    const uint32_t ages = PartKindBit(GetEditedPartKind());
    const uint32_t genders = PartSubKindCode(GetEditedPartSubKind());
    const uint32_t species = AgeIndexBit(GetEditedAgeIndex());
    const uint32_t types = mBin->GetTypeMask();
    CASItemVector found;
    mCASSystem->FilterFragments(mBin.Get(), &found, ages, genders, species,
                                As<SkinKey>(mShowsWholeSims ? nullptr : GetEditedSkinTone()), nullptr, types);
    for (const CASItem &item : found) {
        auto *const fragment = static_cast<cITSSimFragment *>(item.refs[CASItem::kRefFragment].Get());
        auto *const outfit = static_cast<Outfit *>(item.refs[CASItem::kRefOutfit].Get());
        if (fragment && outfit) mBreedNameKeys[outfit->GetKey()] = custom_content::BreedNamesKey(fragment->GetKey().group);
    }
}

void cTSUICASComponentPetBin::AddThumbnail(const cIGZString *name, uint32_t id, bool toggles, bool isOn, uint32_t scriptId,
                                           void **out, cITSUIThumbnailFactoryCASContext *context, const cIGZString *tooltip,
                                           uint16_t productVersion, cIGZBuffer *image, bool custom)
{
    cTSUICASComponentBin::AddThumbnail(name, id, toggles, isOn, scriptId, out, context, tooltip, productVersion, image, custom);
    if (mMode != kBreeds || !out || !*out) return;

    const clothing::WindowRef thumbnail(static_cast<ifaces::cIGZWin *>(*out));
    cRZAutoRefCount<cIGZWinFlatRect> rect;
    if (!thumbnail->QueryInterface(cIGZWinFlatRect::kIID, rect.AsPPVoid())) return;
    const clothing::WindowRef editWindow(clothing::FindChild(As<ifaces::cIGZWin>(rect->GetWindow()), kNameEdit));
    cRZAutoRefCount<cIGZWinTextEdit> edit;
    if (!editWindow || !editWindow->QueryInterface(cIGZWinTextEdit::kIID, edit.AsPPVoid())) return;

    auto *const window = static_cast<ifaces::cIGZWin *>(edit->GetWindow());
    window->SetVisible(1);
    // The edit is editable and tells when it loses the focus (cGZWinTextEdit::kStyleEditable, kStyleNotifyFocusLost).
    edit->SetFlagBits(0x1);
    edit->SetFlagBits(0x8000);
    edit->SetFlagBits(0x400);
    if (const cRZAutoRefCount<Outfit> outfit{context->GetOutfit()}) {
        const auto names = mBreedNameKeys.find(outfit->GetKey());
        if (names != mBreedNameKeys.end() && !clothing::IsZeroKey(names->second)) ShowBreedName(id, edit.Get(), names->second);
    }
    SetUserDataOfTree(window, GetWindow());
}

// A breed without a name gets the one for those.
void cTSUICASComponentPetBin::ShowBreedName(uint32_t id, cIGZWinTextEdit *edit, const Key &namesKey)
{
    constexpr uint32_t kStringSetClass = 0xdb4cb0f9;
    constexpr uint16_t kUnnamedTable = 0x97;
    constexpr uint16_t kUnnamed = 0x2b;

    cRZAutoRefCount<cITSStringSet> names;
    GZCOM()->GetClassObject(kStringSetClass, cITSStringSet::kIid, names.AsPPVoid());
    names->SetKey(&namesKey.type);
    names->Load();
    cRZString name;
    if (names->GetStringExact(&name, kNameString, kAnyLanguage)) {
        edit->SetText(&name, false);
    } else {
        cTSString unnamed;
        unnamed.Construct(kUnnamedTable, kUnnamed, PetBinText::kGroup, cTSString::kStringTableType);
        edit->SetText(unnamed.AsInterface(), false);
        names->SetString(unnamed.AsInterface(), kNameString, kAnyLanguage);
        names->Commit();
    }
    mBreedNames[id] = names;
}

bool cTSUICASComponentPetBin::DoMessage(cGZMessage *message)
{
    constexpr uint32_t kEditKey = 0x9b1552d5;   // param2: the key pressed in a text edit
    constexpr uint32_t kEditLeft = 0x9b1552d9;  // param1: the text edit
    constexpr uint32_t kEnterKey = 0xd;

    if (!IsActivated()) return false;
    const WindowMessage &command = *AsWindowMessage(message);
    if (command.id == kEditKey) {
        if (command.param2 == kEnterKey) {
            // The text edit loses the keyboard, and so is left.
            ServiceQueryHolder windows{};
            windows.QueryWithIdsA();
            static_cast<cIGZWinMgr *>(windows.mObject)->SetFocus(As<cIGZUnknown>(GetWindow()));
            windows.ReleaseObject();
        }
        return true;
    }
    if (command.id == kEditLeft) {
        auto *const edit = reinterpret_cast<cIGZWinTextEdit *>(command.param1);
        if (edit && static_cast<ifaces::cIGZWin *>(edit->GetWindow())->GetID() == kNameEdit) {
            OnBreedNameTyped(edit);
            return true;
        }
    }
    return cTSUICASComponentBin::DoMessage(message);
}

void cTSUICASComponentPetBin::OnBreedNameTyped(cIGZWinTextEdit *edit)
{
    ifaces::cIGZWin *const thumbnail =
        static_cast<ifaces::cIGZWin *>(static_cast<ifaces::cIGZWin *>(edit->GetWindow())->GetParent());
    const uint32_t id = thumbnail ? thumbnail->GetID() : 0;
    if (id == 0) return;
    const cRZString typed(edit->GetInitialValue());
    const cRZAutoRefCount<cITSStringSet> names = mBreedNames[id];
    if (!names) return;
    cRZString name;
    if (names->GetStringExact(&name, kNameString, kAnyLanguage) && name.mString == typed.mString) return;
    names->SetString(&typed, kNameString, kAnyLanguage);
    names->Commit();
}

// ---- the player's own ----

bool cTSUICASComponentPetBin::SaveLook(bool asReward, Key *savedKey)
{
    Outfit *const outfit = mSimEditor->GetOutfit();
    if (!outfit) return false;
    mBin.Assign(nullptr);
    pet_bin::SaveRequest request;
    request.mPet = outfit;
    request.mLook = mMode == kBreeds ? pet_bin::SavedLook::kBreed : pet_bin::SavedLook::kCoat;
    request.mBinKey = mBinKey;
    request.mAsReward = asReward;
    return pet_bin::SavePetOutfit(request, mBin, savedKey);
}

void cTSUICASComponentPetBin::OnSave(uint32_t)
{
    if (!mSimEditor || mMode == kNothing) return;
    Key savedKey{};
    if (!SaveLook(false, &savedKey)) return;
    if (mMode == kBreeds && mCatalog) {
        if (cITSBinInfo *const collection = mCatalog->GetSelectedCollection()) {
            const CollectionItemId item{savedKey.type, savedKey.group, savedKey.instance, savedKey.resource};
            if (auto *const collections = static_cast<cITSUICollectionsSupport *>(GetUIServiceManager()->GetService7()))
                collections->AddItemToCollection(collection, &item);
        }
    }
    mItemsStale = true;
}

void cTSUICASComponentPetBin::OnSaveAsReward(uint32_t)
{
    if (mSimEditor && mMode == kBreeds && SaveLook(true, nullptr)) mItemsStale = true;
}

void cTSUICASComponentPetBin::OnDelete(uint32_t buttonId)
{
    Key key{};
    if (!GetSelectedKey(&key) || !mBin) return;
    const bool isCoat = buttonId == kDeleteCoatButton;
    const PetBinText question(isCoat ? PetBinText::kDeleteCoatQuestion : PetBinText::kDeleteBreedQuestion);
    const PetBinText title(isCoat ? PetBinText::kDeleteCoatTitle : PetBinText::kDeleteBreedTitle);
    if (Toolbar()->ShowDialog(question.AsInterface(), title.AsInterface(), kYesNoBox, 0, nullptr) == cGZWinMsgBox::kButtonNo)
        return;
    const cTSUIWaitCursor waitCursor;
    mCASSystem->DeleteContent(clothing::AsSkinKey(&key));
    mItemsStale = true;
}

void cTSUICASComponentPetBin::OnExport(uint32_t)
{
    if (mMode != kBreeds) return;
    const cRZAutoRefCount<Outfit> outfit = GetSelectedOutfit();
    if (!outfit) return;
    if (!mNameDialog) mNameDialog.Assign(new cTSWinProcNameArchiveDialog(true));
    mNameDialog->SetKind(cTSWinProcNameArchiveDialog::kBreed, true);
    if (!mNameDialog->Run()) return;
    cRZString name;
    mNameDialog->GetName(&name);
    cRZString description;
    mNameDialog->GetDescription(&description);

    const cTSUIWaitCursor waitCursor;
    cRZAutoRefCount<cITSArchiveDesc> archive;
    GZCOM()->GetClassObject(kArchiveDescClass, cTSArchiveDesc::kIid, archive.AsPPVoid());
    archive->SetString(cTSArchiver::kSimNameKey, &name);
    archive->SetString(cTSArchiver::kSimDescriptionKey, &description);
    cRZAutoRefCount<cITSArchiver> archiver;
    GZCOM()->GetClassObject(cITSArchiver::kClassId, cITSArchiver::kIID, archiver.AsPPVoid());
    const bool failed = archiver->Archive(outfit.Get(), archive.Get()) != 0;

    const PetBinText title(PetBinText::kExportTitle);
    cRZString message;
    if (failed) {
        message.mString = PetBinText(PetBinText::kNotExported).mString.mString;
    } else {
        cRZString path;
        archive->GetString(cTSArchiver::kArchivePathKey, &path);
        DescribeExport(path, &message);
    }
    Toolbar()->ShowDialog(&message, title.AsInterface(), 0, 0, nullptr);
}

bool __fastcall cTSUICASComponentPetBinAdapters::QueryInterface(cTSUICASComponentPetBin *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSUICASComponentPetBin::QueryInterface(riid, ppv);
}

} // namespace nTSUICAS
