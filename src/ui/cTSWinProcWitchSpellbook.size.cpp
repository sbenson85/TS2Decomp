// cTSWinProcWitchSpellbook (src/ui/cTSWinProcWitchSpellbook.h). Built /O1 as the game's.
#include "ui/cTSWinProcWitchSpellbook.h"

#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/cTSBehavior.h"
#include "ts/NeighborQueries.h"
#include "ts/PersonOnLot.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/StandaloneDialogParts.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcStepFillBar.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcWitchSpellbook_Constructor=??0cTSWinProcWitchSpellbook@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWitchSpellbook_Destructor=??1cTSWinProcWitchSpellbook@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWitchSpellbook_vftable=??_7cTSWinProcWitchSpellbook@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWitchSpellbook_face_vftable=??_7cTSWinProcWitchSpellbook@@6BcITSWinProcWitchSpellbook@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWitchSpellbook_object_dialog_vftable=??_7cTSWinProcWitchSpellbook@@6BcITSObjectDialog@@@")

namespace {

using BitmapRef = cRZAutoRefCount<cIGZWinBitmap>;
using ConstantsRef = cRZAutoRefCount<cITSBehaviorConstants>;

constexpr uint32_t kCommandListSelection = 0x1949781a; // WindowMessage::kCommand, param1; param2 is the list box

constexpr uint32_t kNeighborIdData = 0x1f; // of a Sim's person data

// The object with the scripts about spells and reagents, and the one with the sides' limits.
constexpr uint32_t kSpellScriptsGuid = 0xb4b33ab5;
constexpr uint32_t kAlignmentLimitsGuid = 0xf4b346e3;

// The scripts answer in the target's arguments. The number of a spell or a reagent goes in as argument 0; its guid comes
// out in 0 and 1, the low half first.
constexpr char kSpellCountTree[] = "CT - Code - Get No Spells";
constexpr char kSpellGuidTree[] = "CT - Code - Get GUID By Spell Num";
constexpr char kReagentGuidTree[] = "CT - Code - Get in Temp 0,1 Guid of Reagent";
constexpr char kSpellConstantsTree[] = "CT - Code - Return Tuning And Type"; // a spell's own: the ids of its two tables
constexpr uint32_t kTreeSubject = 11; // UNKNOWN: 0x71e282 passes it with each script; what they take it for
constexpr int32_t kLastReagent = 0x16;

// The constants of kSpellScriptsGuid: the reagents' guids by number, each in two halves.
constexpr uint32_t kReagentGuids = 0x1004;

// The constants of the target object: from which alignment on it is a good witch's, and up to which an evil one's.
constexpr uint32_t kTargetConstants = 0x140;
constexpr int32_t kGoodFrom = 0x11;
constexpr int32_t kEvilTo = 0x12;

// The constants of kAlignmentLimitsGuid.
constexpr uint32_t kNeutralLimits = 0x1003;
constexpr int32_t kNeutralTo = 4;
constexpr int32_t kNeutralFrom = 5;

// The constants of a spell.
enum SpellInfo : int32_t {
    kSpellAlignment = 0, // -1000, 0 or 1000
    kSpellKind = 15,
    kSpellPlace = 16, // in the list
};
constexpr int16_t kSpellForList = 2;

constexpr int32_t kMostEvil = -1000;
constexpr int32_t kMostGood = 1000;
constexpr int32_t kMostProgress = 1000;
constexpr int32_t kProgressSteps = 10;

constexpr int32_t kBitsPerWord = 16;

cITSObjectSelector *DefinitionOf(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

ConstantsRef ConstantsOf(cITSBehavior *behavior, uint32_t id)
{
    ConstantsRef constants;
    behavior->GetConstants(id, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    return constants;
}

uint32_t GuidFrom(int16_t low, int16_t high)
{
    return static_cast<uint32_t>(static_cast<uint16_t>(high)) << 16 | static_cast<uint16_t>(low);
}

// Bit `index` of the words; what is beyond them goes by the last one.
template <size_t kWords> bool HasBit(const uint16_t (&words)[kWords], int32_t index)
{
    if (index < 0) return false;
    const auto word = std::min<int32_t>(index / kBitsPerWord, kWords - 1);
    return words[word] >> (index % kBitsPerWord) & 1;
}

void SetShown(const BitmapRef &control, bool shown)
{
    auto *const window = static_cast<cIGZWin *>(control->GetWindow());
    if (shown) window->SetVisible(1);
    else window->Hide();
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcWitchSpellbook::Spell::Spell() = default;

cTSWinProcWitchSpellbook::Spell::~Spell() = default;

cITSWinProcWitchSpellbook *__cdecl cTSWinProcWitchSpellbook::Create() { return new cTSWinProcWitchSpellbook; }

cTSWinProcWitchSpellbook::cTSWinProcWitchSpellbook() {}

cTSWinProcWitchSpellbook::~cTSWinProcWitchSpellbook() noexcept {}

bool cTSWinProcWitchSpellbook::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinProcWitchSpellbook::kIID) {
        *ppv = static_cast<cITSWinProcWitchSpellbook *>(this);
    } else if (riid == cITSObjectDialog::kIID) {
        *ppv = static_cast<cITSObjectDialog *>(this);
    } else {
        return cRZWinProc4::QueryInterface(riid, ppv);
    }
    AddRef();
    return true;
}

// ---- the window's messages -------------------------------------------------------------------------------------------

bool cTSWinProcWitchSpellbook::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id == WindowMessage::kKeyDown && message->param1 == standalone_dialog::kKeyEscape) return CloseDialog();
    if (message->id == WindowMessage::kFocusGained) return true;
    return cRZWinProc4::DoWinProcMessage(window, message);
}

bool cTSWinProcWitchSpellbook::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kAcceptButton, cIGZWinBtn::kIID, mAcceptBtn.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNameText, cIGZWinText::kIID, mNameText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kSpellList, cITSWinListBox::kIid, mSpellListBox.AsPPVoid());
    mPortrait = static_cast<ifaces::cIGZWin *>(mWindow->GetChildWindowFromIDRecursive(kPortrait));

    cRZAutoRefCount<ifaces::cIGZWin> tabs;
    window->GetChildInterfaceRecursive(kTabs, cIGZWin::kIid, tabs.AsPPVoid());
    tabs->GetChildInterface(kGoodTab, cIGZWinBtn::kIID, mGoodTab.AsPPVoid());
    tabs->GetChildInterface(kEvilTab, cIGZWinBtn::kIID, mEvilTab.AsPPVoid());
    tabs->GetChildInterface(kNeutralTab, cIGZWinBtn::kIID, mNeutralTab.AsPPVoid());
    tabs->GetChildInterface(kReagentTab, cIGZWinBtn::kIID, mReagentTab.AsPPVoid());
    PressTab(nullptr);

    window->GetChildInterfaceRecursive(kSpellPage, cIGZWin::kIid, mSpellPage.AsPPVoid());
    window->GetChildInterface(kReagents, cIGZWinGen::kIID, mReagentWindow.AsPPVoid());
    mSpellPage->GetChildInterface(kSpellName, cIGZWinText::kIID, mSpellNameText.AsPPVoid());
    mSpellPage->GetChildInterface(kSpellDescription, cIGZWinText::kIID, mDescriptionText.AsPPVoid());
    mSpellPage->GetChildInterface(kReagentsTitle, cIGZWinText::kIID, mReagentsTitle.AsPPVoid());

    LoadToken();
    LoadSpells();
    CreateReagentGrid(window);
    LoadReagents();
    SetUpList(window);
    ShowAlignmentBars(window);
    ShowPortrait();
    ShowProgress(window);
    ShowName();
    ShowAlignmentPicture(window);

    ShowPage(kGoodPage);
    ShowSelectedSpell();
    return true;
}

// The original keeps the reagents' title, the token and the list box.
bool cTSWinProcWitchSpellbook::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mAcceptBtn = nullptr;
    mNameText = nullptr;
    mPortrait = nullptr;
    mDescriptionText = nullptr;
    mSpellNameText = nullptr;
    mPerson = nullptr;
    mGoodTab = nullptr;
    mEvilTab = nullptr;
    mNeutralTab = nullptr;
    mReagentTab = nullptr;
    mGoodBar = nullptr;
    mUnidentifiedBc = nullptr;
    mEvilBar = nullptr;
    mScrollbarArrows = nullptr;
    mScrollbarContainer = nullptr;
    mScrollbarThumb = nullptr;
    mReagentGrid = nullptr;
    mReagentWindow = nullptr;
    mUnidentifiedB4 = nullptr;
    mSpellPage = nullptr;
    mNewIcon = nullptr;

    mSelected = nullptr;
    ClearSpells(mGoodSpells);
    ClearSpells(mEvilSpells);
    ClearSpells(mNeutralSpells);
    ClearSpells(mReagentPage);
    ClearReagentCounts(mReagentCounts);
    return true;
}

bool cTSWinProcWitchSpellbook::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(standalone_dialog::kCommandButtonClick))
        return OnButtonClick(window, message);
    if (message->param1 == static_cast<int32_t>(kCommandListSelection) && message->param2 == kSpellList)
        ShowSelectedSpell();
    return false;
}

bool cTSWinProcWitchSpellbook::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kEvilTab: ShowPage(kEvilPage); return false;
    case kNeutralTab: ShowPage(kNeutralPage); return false;
    case kGoodTab: ShowPage(kGoodPage); return false;
    case kReagentTab: ShowPage(kReagentsPage); return false;
    case kAcceptButton: return CloseDialog();
    default: return false;
    }
}

// ---- what the Sim knows ----------------------------------------------------------------------------------------------

// Every witch has the token; ShowAlignmentPicture reads it without asking, as the original does.
void cTSWinProcWitchSpellbook::LoadToken()
{
    cITSNeighborhood *const neighborhood = TSGlobals()->GetNeighborhood();
    auto *const inventory =
        As<cITSInventory>(neighborhood->GetSimInventory(mPerson->GetPersonData(kNeighborIdData, 1)));
    if (inventory) {
        const auto end = inventory->TokensEnd();
        const auto token = std::find_if(inventory->TokensBegin(), end,
                                        [](const auto &entry) { return entry->GetGuid() == kTokenGuid; });
        if (token != end) mToken = token->Get();
    }
    mKnownSpells[0] = mToken->GetProperty(kKnownSpells);
    mKnownSpells[1] = mToken->GetProperty(kKnownSpells + 1);
    mKnownSpells[2] = mToken->GetProperty(kMoreKnownSpells);
    for (int16_t i = 0; i < 2; ++i) mKnownReagents[i] = mToken->GetProperty(kKnownReagents + i);
    for (int16_t i = 0; i < 3; ++i) mSeenSpells[i] = mToken->GetProperty(kSeenSpells + i);
    for (int16_t i = 0; i < 2; ++i) mSeenReagents[i] = mToken->GetProperty(kSeenReagents + i);
}

bool cTSWinProcWitchSpellbook::RunScript(cITSObjectSelector *definition, const char *name, uint32_t flag) const
{
    return As<cITSObject>(mTarget)->RunTreeByName(As<ifaces::TreeOwner>(definition->GetBehavior()), kTreeSubject, name,
                                                  nullptr, 0, flag, 0) != 0;
}

std::unique_ptr<cTSWinProcWitchSpellbook::Spell>
cTSWinProcWitchSpellbook::LoadListItem(cITSObjectSelector *scripts, const char *guidTree, int32_t number) const
{
    mTarget->SetArgument(0, number);
    if (!RunScript(scripts, guidTree, 1)) return nullptr;
    const int16_t low = mTarget->GetArgument(0);
    const uint32_t guid = GuidFrom(low, mTarget->GetArgument(1));
    cITSObjectSelector *const definition = DefinitionOf(guid);
    if (!definition) return nullptr;
    auto item = std::make_unique<Spell>();
    item->mGuid = guid;
    item->mNumber = number;
    definition->GetCatalogName(item->mName.AsOut());
    definition->GetCatalogText(item->mDescription.AsOut());
    return item;
}

// Spells are numbered from 1. The original asks for a spell 0 as well, which no Sim can know.
void cTSWinProcWitchSpellbook::LoadSpells()
{
    cITSObjectSelector *const scripts = DefinitionOf(kSpellScriptsGuid);
    if (!RunScript(scripts, kSpellCountTree, 1)) return;
    const int16_t lastSpell = mTarget->GetArgument(0);
    if (lastSpell < 0) return;
    for (int32_t number = 0; number <= lastSpell; ++number) {
        auto spell = LoadListItem(scripts, kSpellGuidTree, number);
        if (!spell) continue;
        spell->mKnown = HasBit(mKnownSpells, number - 1);
        spell->mIsNew = spell->mKnown && !HasBit(mSeenSpells, number - 1);

        cITSObjectSelector *const definition = DefinitionOf(spell->mGuid);
        RunScript(definition, kSpellConstantsTree, 0);
        const auto infoId = static_cast<uint16_t>(mTarget->GetArgument(0));
        const auto reagentsId = static_cast<uint16_t>(mTarget->GetArgument(1));
        spell->mInfo = ConstantsOf(definition->GetBehavior(), infoId);
        spell->mReagentCounts = ConstantsOf(definition->GetBehavior(), reagentsId);
        AddByPlace(std::move(spell));
    }
    SortSpells();
}

// DEVIATION(leak): 0x71e282 never lets go of a spell that is not for the list.
void cTSWinProcWitchSpellbook::AddByPlace(std::unique_ptr<Spell> spell)
{
    cITSBehaviorConstants *const info = spell->mInfo.Get();
    if (info->GetConstant(kSpellKind) != kSpellForList) return;
    const int16_t alignment = info->GetConstant(kSpellAlignment);
    const int16_t place = info->GetConstant(kSpellPlace);
    auto &order = alignment == kMostEvil ? mEvilOrder : alignment == 0 ? mNeutralOrder : mGoodOrder;
    order.push_back(place);
    mSpellsByPlace[static_cast<uint16_t>(place)] = std::move(spell);
}

// Each spell of the game has a place of its own, whatever its side.
void cTSWinProcWitchSpellbook::SortSpells()
{
    const auto fill = [this](std::vector<int16_t> &order, SpellList &spells) {
        std::sort(order.begin(), order.end());
        for (const int16_t place : order) {
            if (auto &spell = mSpellsByPlace[static_cast<uint16_t>(place)]) spells.push_back(std::move(spell));
        }
    };
    fill(mGoodOrder, mGoodSpells);
    fill(mEvilOrder, mEvilSpells);
    fill(mNeutralOrder, mNeutralSpells);
}

void cTSWinProcWitchSpellbook::LoadReagents()
{
    cITSObjectSelector *const scripts = DefinitionOf(kSpellScriptsGuid);
    for (int32_t number = 0; number <= kLastReagent; ++number) {
        auto reagent = LoadListItem(scripts, kReagentGuidTree, number);
        if (!reagent) continue;
        reagent->mKnown = HasBit(mKnownReagents, number);
        reagent->mIsNew = reagent->mKnown && !HasBit(mSeenReagents, number);
        mReagentPage.push_back(std::move(reagent));
    }
}

// ---- the list --------------------------------------------------------------------------------------------------------

void cTSWinProcWitchSpellbook::SetUpList(ifaces::cIGZWin *window)
{
    mListProperties.LoadFromChild(As<cIGZWin>(window), kListProperties);
    cRZAutoRefCount<cIGZUnknown> font;
    vacation_ui::LoadListFont(mListProperties, font);
    mColors.Load(mListProperties);
    const uint32_t iconGutter = mListProperties.GetNumber("kListBoxIconGutter", true);
    mSpellListBox->SetSelectedBgColor(mColors.mSelectedRow, false);

    using vacation_ui::LoadPropertyImage;
    LoadPropertyImage(mListProperties, "kListBoxScrollbarArrows", mScrollbarArrows);
    LoadPropertyImage(mListProperties, "kListBoxScrollbarContainer", mScrollbarContainer);
    LoadPropertyImage(mListProperties, "kListBoxScrollbarThumb", mScrollbarThumb);
    LoadPropertyImage(mListProperties, "kListBoxIconNewSpell", mNewIcon);

    mSpellListBox->SetFont(As<cIGZFont>(font.Get()));
    mSpellListBox->SetScrollbar(true, false, mScrollbarArrows.Get(), mScrollbarContainer.Get(), mScrollbarThumb.Get(), 0);
    mSpellListBox->SetRowHeight(mListProperties.GetNumber("kListBoxRowHeight", false));
    mSpellListBox->SetVisibleRowCount(static_cast<uint32_t>(mSpellListBox->AsIGZWin()->GetHeight()) /
                                      mSpellListBox->GetRowHeight());
    mSpellListBox->SetTransparentBackground(true);
    const uint32_t iconColumn = mNewIcon->GetWidth() + iconGutter;
    mSpellListBox->AddColumn(iconColumn);
    mSpellListBox->AddColumn(static_cast<uint32_t>(mSpellListBox->AsIGZWin()->GetWidth()) - iconColumn);
    FillList(mNeutralSpells);
}

void cTSWinProcWitchSpellbook::ShowPage(Page page)
{
    mPage = page;
    switch (page) {
    case kEvilPage: PressTab(mEvilTab.Get()); FillList(mEvilSpells); break;
    case kNeutralPage: PressTab(mNeutralTab.Get()); FillList(mNeutralSpells); break;
    case kGoodPage: PressTab(mGoodTab.Get()); FillList(mGoodSpells); break;
    case kReagentsPage: PressTab(mReagentTab.Get()); FillList(mReagentPage); break;
    }
}

void cTSWinProcWitchSpellbook::PressTab(cIGZWinBtn *tab)
{
    for (cIGZWinBtn *const button : {mGoodTab.Get(), mNeutralTab.Get(), mEvilTab.Get(), mReagentTab.Get()}) {
        if (button == tab) button->SetOn();
        else button->SetOff();
    }
}

// What the Sim knows of `spells`; without any of it the rest of the page is hidden.
void cTSWinProcWitchSpellbook::FillList(const SpellList &spells)
{
    mSpellListBox->ClearRows(true);
    bool any = false;
    for (const auto &spell : spells) {
        if (!spell->mKnown) continue;
        any = true;
        const cRZString noText;
        mSpellListBox->AddTextRow(&noText, nullptr, 0, spell->mGuid);
        const uint32_t row = mSpellListBox->GetRowCount() - 1;
        mSpellListBox->AddTextCellWithColors(row, spell->mName.Get(), mColors.mText, nullptr, 0);
        if (spell->mIsNew) mSpellListBox->SetCellImage(row, 0, mNewIcon.Get());
    }
    if (any) {
        mSpellPage->SetVisible(1);
        mReagentWindow->GetWindow()->SetVisible(1);
        mSpellListBox->SelectRow(0, true, true, false);
    } else {
        mSpellPage->Hide();
        mReagentWindow->GetWindow()->Hide();
    }
}

const cTSWinProcWitchSpellbook::SpellList &cTSWinProcWitchSpellbook::GetShownList() const
{
    if (mGoodTab->IsOn()) return mGoodSpells;
    if (mEvilTab->IsOn()) return mEvilSpells;
    if (mReagentTab->IsOn()) return mReagentPage;
    return mNeutralSpells;
}

void cTSWinProcWitchSpellbook::ShowSelectedSpell()
{
    const SpellList &spells = GetShownList();
    const uint32_t guid = mSpellListBox->GetFirstSelectedRowKey();
    const auto selected =
        std::find_if(spells.begin(), spells.end(), [guid](const auto &spell) { return spell->mGuid == guid; });
    if (selected == spells.end()) return;
    mSelected = selected->get();
    mSpellNameText->SetCaption(mSelected->mName.Get());
    mDescriptionText->SetCaption(mSelected->mDescription.Get());
    if (mReagentTab->IsOn()) mReagentsTitle->GetWindow()->Hide();
    else mReagentsTitle->GetWindow()->SetVisible(1);
    ShowReagents();
}

// ---- the reagents of the selected spell --------------------------------------------------------------------------------

void cTSWinProcWitchSpellbook::CreateReagentGrid(ifaces::cIGZWin *window)
{
    mGridProperties.LoadFromChild(As<cIGZWin>(window), kGridProperties);
    mReagentGrid = new cTSWinProcReagentGrid;
    mReagentGrid->UnidentifiedSlot6(true);
    mReagentGrid->SetDialog(this);
    mReagentGrid->SetThumbnailScript(cTSWinProcReagentGrid::kThumbnailScript);
    mReagentGrid->SetLayout(mGridProperties.GetNumber("kExpandedRows", false),
                            mGridProperties.GetNumber("kExpandedColumns", false));
    mReagentWindow->SetWinProc(mReagentGrid->AsWinProc());
    mReagentGrid->RebuildCells();
    SetChildFlagNotify(window, kReagents, standalone_dialog::kFlagVisible, 1);
}

void cTSWinProcWitchSpellbook::ClearSpells(SpellList &spells) { spells.clear(); }

void cTSWinProcWitchSpellbook::ClearReagentCounts(cITSWinProcReagentGrid::ReagentList &reagents)
{
    for (const WitchReagentCount *const reagent : reagents) delete reagent;
    reagents.clear();
}

// DEVIATION(leak): 0x71e889 never lets go of the entry of a reagent that the spell takes none of.
void cTSWinProcWitchSpellbook::ShowReagents()
{
    const ConstantsRef guids = ConstantsOf(DefinitionOf(kSpellScriptsGuid)->GetBehavior(), kReagentGuids);
    ClearReagentCounts(mReagentCounts);
    if (!mReagentTab->IsOn()) {
        cITSBehaviorConstants *const counts = mSelected->mReagentCounts.Get();
        const auto reagents = static_cast<int32_t>(counts->GetCount());
        for (int32_t i = 0; i < reagents; ++i) {
            const int16_t low = guids->GetConstant(2 * i);
            const uint32_t guid = GuidFrom(low, guids->GetConstant(2 * i + 1));
            const int16_t count = counts->GetConstant(i);
            if (count > 0) mReagentCounts.push_back(new WitchReagentCount{guid, count});
        }
    }
    mReagentGrid->SetReagents(&mReagentCounts);
    mReagentGrid->UpdateLayout();
}

// ---- the Sim ---------------------------------------------------------------------------------------------------------

void cTSWinProcWitchSpellbook::ShowName()
{
    if (!mPerson) return;
    cRZString name;
    As<ifaces::cITSNeighbor>(NeighborOfPerson(mPerson.Get()))->GetDisplayName(&name);
    mNameText->SetCaption(&name);
}

void cTSWinProcWitchSpellbook::ShowPortrait()
{
    if (!mPortrait) return;
    BitmapRef picture;
    if (!mPortrait->GetChildInterface(kPortraitMask, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cRZAutoRefCount<cIGZBuffer> mask;
    if (!picture->GetImage(cIGZBuffer::kIid, mask.AsPPVoid())) return;
    if (!mPortrait->GetChildInterface(kPortraitPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return;
    cRZAutoRefCount<cIGZBuffer> portrait;
    if (!thumbnails->GetScaledPersonThumbnail(As<cITSPerson>(mPerson.Get()), mask->GetWidth(), mask->GetHeight(),
                                              cIGZBuffer::kIid, portrait.AsPPVoid(), true, true))
        return;
    ui_image::ApplyAlphaMask(mask.Get(), portrait.Get());
    picture->SetImage(As<cIGZLegacyImage>(portrait.Get()));
    mPortrait->SetVisible(1);
}

void cTSWinProcWitchSpellbook::ShowProgress(ifaces::cIGZWin *window)
{
    const auto progress = static_cast<int16_t>(mToken->GetProperty(kProgress));
    cRZAutoRefCount<cIGZWinGen> host;
    if (!window->GetChildInterfaceRecursive(kProgressBar, cIGZWinGen::kIID, host.AsPPVoid())) return;
    cITSWinProcStepFillBar *const bar = new cTSWinProcStepFillBar;
    bar->SetOrientation(cITSWinProcFillBar::kHorizontal);
    bar->SetStyle(cITSWinProcFillBar::kFromLeft);
    bar->SetMin(0);
    bar->SetMax(kMostProgress);
    bar->SetStep(kProgressSteps);
    bar->SetEditable(false);
    host->SetWinProc(bar->AsWinProc());
    bar->SetValue(progress, false, false);
    bar->SetChanged(false);
}

void cTSWinProcWitchSpellbook::CreateAlignmentBar(uint32_t id, uint32_t style, cRZAutoRefCount<cITSWinProcFillBar> &bar)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(id, cIGZWinGen::kIID, host.AsPPVoid())) return;
    GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, bar.AsPPVoid());
    if (!bar) return;
    bar->SetOrientation(cITSWinProcFillBar::kHorizontal);
    bar->SetMax(kMostGood);
    bar->SetMin(0);
    bar->SetUpperLimit(kMostGood);
    bar->SetLowerLimit(0);
    bar->SetStyle(style);
    bar->SetEditable(false);
    bar->SetHostWindow(mWindow.Get());
    host->SetWinProc(bar->AsWinProc());
}

// Two bars that grow away from each other, one of them empty. One mark shows in the neutral range and one at either end.
void cTSWinProcWitchSpellbook::ShowAlignmentBars(ifaces::cIGZWin *window)
{
    const auto findMark = [window](uint32_t id) {
        BitmapRef mark;
        window->GetChildInterfaceRecursive(id, cIGZWinBitmap::kIID, mark.AsPPVoid());
        return mark;
    };
    const BitmapRef evilMark = findMark(kEvilMark);
    const BitmapRef goodMark = findMark(kGoodMark);
    const BitmapRef neutralMark = findMark(kNeutralMark);
    const auto alignment = static_cast<int16_t>(mToken->GetProperty(kAlignment));

    CreateAlignmentBar(kGoodBar, cITSWinProcFillBar::kFromLeft, mGoodBar);
    CreateAlignmentBar(kEvilBar, cITSWinProcFillBar::kFromRight, mEvilBar);
    if (!mGoodBar || !mEvilBar) return;

    int16_t neutralTo = 0;
    int16_t neutralFrom = 0;
    if (const ConstantsRef limits = ConstantsOf(DefinitionOf(kAlignmentLimitsGuid)->GetBehavior(), kNeutralLimits)) {
        neutralTo = limits->GetConstant(kNeutralTo);
        neutralFrom = limits->GetConstant(kNeutralFrom);
    }
    if (neutralMark) SetShown(neutralMark, alignment >= neutralFrom && alignment <= neutralTo);
    if (evilMark) SetShown(evilMark, alignment <= kMostEvil);
    if (goodMark) SetShown(goodMark, alignment >= kMostGood);

    if (alignment > 0) {
        mGoodBar->SetValue(alignment, true, true);
        mEvilBar->SetValue(0, true, false);
    } else if (alignment < 0) {
        mEvilBar->SetValue(-alignment, true, true);
        mGoodBar->SetValue(0, true, false);
    } else {
        mEvilBar->SetValue(0, false, true);
        mGoodBar->SetValue(0, false, true);
    }
    mGoodBar->SetChanged(false);
    mEvilBar->SetChanged(false);
}

// The picture of the side that the target object counts the Sim to.
void cTSWinProcWitchSpellbook::ShowAlignmentPicture(ifaces::cIGZWin *window)
{
    const auto findPicture = [window](uint32_t id) {
        BitmapRef picture;
        window->GetChildInterface(id, cIGZWinBitmap::kIID, picture.AsPPVoid());
        return picture;
    };
    const BitmapRef good = findPicture(kGoodPicture);
    const BitmapRef evil = findPicture(kEvilPicture);
    const BitmapRef neutral = findPicture(kNeutralPicture);

    const auto alignment = static_cast<int16_t>(mToken->GetProperty(kAlignment));
    const ConstantsRef limits = ConstantsOf(As<cITSObject>(mTarget)->GetTreeOwner(), kTargetConstants);
    if (!limits) return;
    const bool isEvil = alignment <= limits->GetConstant(kEvilTo);
    const bool isGood = !isEvil && alignment >= limits->GetConstant(kGoodFrom);
    SetShown(evil, isEvil);
    SetShown(good, isGood);
    SetShown(neutral, !isEvil && !isGood);
}

// ---- the dialog ------------------------------------------------------------------------------------------------------

// What the Sim knows by now is no longer new the next time.
bool cTSWinProcWitchSpellbook::CloseDialog()
{
    if (!standalone_dialog::EndModal(mWindow.Get(), 1)) return false;
    mState = kCommandA;
    if (!mToken) return true;
    for (int16_t i = 0; i < 3; ++i) mToken->SetProperty(kSeenSpells + i, mKnownSpells[i]);
    for (int16_t i = 0; i < 2; ++i) mToken->SetProperty(kSeenReagents + i, mKnownReagents[i]);
    return true;
}

bool cTSWinProcWitchSpellbook::LoadDialog()
{
    if (!mWindow) vacation_ui::LoadScriptWindow(mScriptInstance, this);
    return static_cast<bool>(mWindow);
}

// ---- cITSObjectDialog ------------------------------------------------------------------------------------------------

void cTSWinProcWitchSpellbook::SetTarget(cTSObject *target)
{
    mState = kIdle;
    mTarget = As<ifaces::cTSObject>(target);
}

cTSObject *cTSWinProcWitchSpellbook::GetTarget() { return As<cTSObject>(mTarget); }

void cTSWinProcWitchSpellbook::Bind(cITSObjectHandle *object, const void *)
{
    if (!mTarget || !object) return;
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetObjectTable()) return;
    mPerson = FindPersonOnLot(mTarget->GetArgument(0));
    mTarget->SetArgument(0, 0);
    mState = kIdle;
}

// mShowing stays set, so a dialog shows once.
bool cTSWinProcWitchSpellbook::Show()
{
    if (!LoadDialog() || !mWindow || mShowing) return false;
    return standalone_dialog::RunPaused(mWindow.Get(), [this](ifaces::cIGZWinMgr *manager) {
        mShowing = true;
        if (mWindow) manager->DoModal(mWindow.Get());
        if (mWindow) mWindow->Teardown();
    });
}

void cTSWinProcWitchSpellbook::Accept()
{
    CloseDialog();
    mState = kClosed;
}

void cTSWinProcWitchSpellbook::MarkClosed() { mState = kClosed; }

cRZString &cTSWinProcWitchSpellbook::GetName()
{
    static cRZString name;
    return name;
}
