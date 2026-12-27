// The members of a family (src/ui/cTSWinProcFamilyDetails.h). Built /O1 as the game's.
#include "ui/cTSWinProcFamilyDetails.h"

#include "gz/GZCOM.h"
#include "gz/cGZLegacyControl.h" // cIGZWinProcHost
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinProc.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "ts/NeighborQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSWantSimulator.h"
#include "ui/VacationDialogParts.h"
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits

#include <algorithm>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyDetails_vftable=??_7cTSWinProcFamilyDetails@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyDetails_face_vftable=??_7cTSWinProcFamilyDetails@@6BcITSWinProcFamilyDetails@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyDetails_Constructor=??0cTSWinProcFamilyDetails@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyDetails_Destructor=??1cTSWinProcFamilyDetails@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

// Children of the window that have an id of their own.
constexpr uint32_t kNameText = 0xc110;
constexpr uint32_t kLevelText = 0xc120;
constexpr uint32_t kAspirationBarWindow = 0xc200;
constexpr uint32_t kAspirationButton = 0xc299;

constexpr int32_t kBarLimit = 100;

constexpr uint32_t kSimsAndPets = 3; // cITSFamily::CountMembers

// Attributes of a neighbour.
constexpr int32_t kAspirationAttribute = 0x2e; // aspiration::Bits
constexpr int32_t kAgeAttribute = 0x3a;
constexpr int32_t kGenderAttribute = 0x41; // 0: male

constexpr uint16_t kToddler = 2;
constexpr uint16_t kChild = 3;
constexpr uint16_t kTeen = 0x10;
constexpr uint16_t kAdult = 0x13;
constexpr uint16_t kLastAdult = 0x32;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kAspirationTexts = 0x91;

// Each aspiration's icon, a child of the window, and its name in kAspirationTexts.
struct AspirationIcon {
    uint16_t mAspiration;
    uint32_t mWindow;
    uint16_t mName;
};
constexpr AspirationIcon kAspirationIcons[] = {
    {aspiration::kKnowledge, 0xc204, 0xc},  {aspiration::kRomance, 0xc206, 0xd},
    {aspiration::kFamily, 0xc201, 9},       {aspiration::kFortune, 0xc203, 0xb},
    {aspiration::kGrowUp, 0xc202, 0xe},     {aspiration::kPopularity, 0xc205, 0xa},
    {aspiration::kPleasure, 0xc207, 0x28},  {aspiration::kGrilledCheese, 0xc208, 0x29},
};
constexpr uint32_t kAspirationCount = 9; // the bits kRomance to kGrilledCheese, with one no aspiration has

// The texts about an aspiration level: a table for each age, and in it 13 for each aspiration, of which two are about each
// level, of a man and of a woman. Toddlers and children share a table and have no aspirations to tell apart.
struct LevelTexts {
    uint16_t mTable;
    uint32_t mFirst;
};
constexpr uint16_t kAdultTexts = 0x9a;
constexpr uint16_t kChildTexts = 0x9b;
constexpr uint16_t kTeenTexts = 0x9c;
constexpr uint16_t kElderTexts = 0x9d;

// 0 for the aspiration to grow up, which these ages do not have.
uint32_t FirstLevelText(int aspiration)
{
    switch (aspiration) {
    case aspiration::kRomance: return 1;
    case aspiration::kFamily: return 0xe;
    case aspiration::kPopularity: return 0x1b;
    case aspiration::kFortune: return 0x28;
    case aspiration::kKnowledge: return 0x35;
    case aspiration::kPleasure: return 0x42;
    case aspiration::kGrilledCheese: return 0x4f;
    default: return 0;
    }
}

// ORIGINAL-BUG: a young adult's age is a number above an elder's, so the dialog has an elder's texts for one.
LevelTexts LevelTextsFor(uint16_t age, int aspiration)
{
    if (age > kLastAdult) return {kElderTexts, FirstLevelText(aspiration)};
    if (age >= kAdult) return {kAdultTexts, FirstLevelText(aspiration)};
    if (age >= kTeen) return {kTeenTexts, FirstLevelText(aspiration)};
    if (age >= kChild) return {kChildTexts, 0xe};
    if (age == kToddler) return {kChildTexts, 1};
    return {0, 0};
}

cITSWantSimulator *WantSimulator()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetWantFearService() : nullptr;
}

uint16_t RandomAspiration()
{
    constexpr uint32_t kSeedFromClock = ~0u;
    cRZRandom random;
    random.ConstructAt(kSeedFromClock, 0x7b70a2);
    return static_cast<uint16_t>(1u << random.RandomUint32Uniform(kAspirationCount));
}

} // namespace

cTSWinProcFamilyDetails::cTSWinProcFamilyDetails() {}

cTSWinProcFamilyDetails::~cTSWinProcFamilyDetails() noexcept {}

bool cTSWinProcFamilyDetails::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcFamilyDetails::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFamilyDetails *>(this);
    AddRef();
    return true;
}

bool cTSWinProcFamilyDetails::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mThumbnails.clear();
    for (uint32_t i = 0; i < kMaxMembers; ++i) AddThumbnail(i);
    CreateAspirationBar();
    return true;
}

void cTSWinProcFamilyDetails::AddThumbnail(uint32_t index)
{
    const uint32_t picture = mWindow->GetID() + kFirstPicture + index;
    const cRZAutoRefCount<cITSWinProcThumbnail> thumbnail(new cTSWinProcThumbnail);
    thumbnail->SetUseSmallIcon(false);
    thumbnail->SetUsesCache(true);
    thumbnail->AttachToChild(As<::cIGZWin>(mWindow.Get()), picture);
    mThumbnails.push_back(thumbnail);
    SetChildFlagNotify(mWindow.Get(), picture, false, false);
}

void cTSWinProcFamilyDetails::CreateAspirationBar()
{
    cRZAutoRefCount<cIGZWinProcHost> host;
    if (!mWindow->GetChildInterfaceRecursive(kAspirationBarWindow, cIGZWinProcHost::kIID, host.AsPPVoid())) return;
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid,
                                                      mAspirationBar.AsPPVoid())))
        return;
    mAspirationBar->SetOrientation(cITSWinProcFillBar::kVertical);
    mAspirationBar->SetMin(-kBarLimit);
    mAspirationBar->SetMax(kBarLimit);
    mAspirationBar->SetEditable(false);
    mAspirationBar->SetHostWindow(mWindow.Get());
    host->SetWinProc(mAspirationBar->AsWinProc());
}

bool cTSWinProcFamilyDetails::OnGenMessage6(Window *window, WindowMessage *message)
{
    mAspirationBar = nullptr;
    mWindow = nullptr;
    mMembers.clear();
    mThumbnails.clear();
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcFamilyDetails::OnCommand(Window *window, WindowMessage *message)
{
    return message->param1 == static_cast<int32_t>(kCommandButtonClick) && OnButtonClick(window, message);
}

bool cTSWinProcFamilyDetails::OnButtonClick(Window *window, WindowMessage *message)
{
    if (window == nullptr) return false;
    const uint32_t firstButton = mWindow->GetID() + kFirstButton;
    const auto button = static_cast<uint32_t>(message->param2);
    if (button >= firstButton && button < firstButton + kMaxMembers) {
        mSelected = button - firstButton;
        ShowSelectedMember();
    }
    return true;
}

void cTSWinProcFamilyDetails::SetFamily(cITSFamily *family)
{
    mMembers.clear();
    if (family != nullptr) {
        cITSGlobals *const globals = TSGlobals();
        if (ifaces::cITSNeighborManager *const neighbors = globals ? globals->GetNeighborManager() : nullptr) {
            for (uint32_t i = 0; i < family->CountMembers(kSimsAndPets); ++i) {
                auto *const member = As<cITSNeighbor>(neighbors->FindNeighborByKey(family->GetMemberId(i)));
                if (member != nullptr) mMembers.emplace_back(member);
            }
        }
        ShowMembers();
    }
    SetSelectedMember(0);
    ShowSelectedMember();
}

void cTSWinProcFamilyDetails::ShowMembers()
{
    const uint32_t count = std::min(MemberCount(), kMaxMembers);
    for (uint32_t i = 0; i < count; ++i) {
        cITSNeighbor *const member = mMembers[i].Get();
        if (member == nullptr || member->GetPersonData() == nullptr) continue;
        cRZString name;
        member->BuildDisplayName(&name);
        mThumbnails[i]->SetObjectInfo(As<cITSObjectSelector>(member->GetPersonData()));

        cRZAutoRefCount<cIGZWinBtn> button;
        if (mWindow->GetChildInterfaceRecursive(mWindow->GetID() + kFirstButton + i, cIGZWinBtn::kIID, button.AsPPVoid()))
            button->SetTooltip(&name);
        cRZAutoRefCount<Window> picture;
        if (mWindow->GetChildInterfaceRecursive(mWindow->GetID() + kFirstPicture + i, cIGZWin::kIid, picture.AsPPVoid()))
            picture->SetCaption(&name);
    }
}

void cTSWinProcFamilyDetails::UpdateMemberButtons()
{
    for (uint32_t i = 0; i < kMaxMembers; ++i) {
        const uint32_t button = mWindow->GetID() + kFirstButton + i;
        const uint32_t picture = mWindow->GetID() + kFirstPicture + i;
        const bool hasMember = i < MemberCount();
        const bool isOnlyToLookAt = mWindow->GetID() >= kFirstWindowToLookAt;
        const bool canPick = hasMember && !isOnlyToLookAt;

        SetChildFlagNotify(mWindow.Get(), picture, hasMember, false);
        SetWindowEnabled(mWindow.Get(), button, canPick);
        cRZAutoRefCount<cIGZWinBtn> memberButton;
        if (mWindow->GetChildInterfaceRecursive(button, cIGZWinBtn::kIID, memberButton.AsPPVoid()))
            memberButton->GetWindow()->SetFlag(cGZWin::kFlagIgnoresMouse, !canPick);
        if (isOnlyToLookAt) {
            cRZAutoRefCount<Window> memberPicture;
            if (mWindow->GetChildInterfaceRecursive(picture, cIGZWin::kIid, memberPicture.AsPPVoid()))
                memberPicture->SetFlag(cGZWin::kFlagIgnoresMouse, true);
        } else {
            FindChildAndSetEnabled(mWindow.Get(), button, i == mSelected);
        }
    }
}

void cTSWinProcFamilyDetails::ShowSelectedMember()
{
    UpdateMemberButtons();
    if (mMembers.empty()) return;
    cITSNeighbor *const member = mMembers[mSelected].Get();
    if (member == nullptr) return;
    if (member->GetPersonData() != nullptr) ShowName(member);

    const bool isHuman = member->IsHuman() != 0;
    uint16_t aspiration = isHuman ? member->GetAttribute(kAspirationAttribute) : aspiration::kNone;
    const int16_t secondary = SecondaryAspirationOfNeighbor(member);
    if (secondary > 0) aspiration ^= static_cast<uint16_t>(secondary);
    // A Sim made without an aspiration gets one when it is first shown.
    if (aspiration == aspiration::kNone && isHuman) {
        member->SetAttribute(kAspirationAttribute, RandomAspiration());
        aspiration = member->GetAttribute(kAspirationAttribute);
    }
    ShowAspiration(aspiration, isHuman);
    ShowLevel(member, static_cast<int16_t>(aspiration));
    if (mAspirationBar) ShowAspirationBar(member, isHuman);
}

void cTSWinProcFamilyDetails::ShowName(cITSNeighbor *member)
{
    cRZString name;
    member->BuildDisplayName(&name);
    cRZAutoRefCount<cIGZWinText> text;
    if (mWindow->GetChildInterfaceRecursive(kNameText, cIGZWinText::kIID, text.AsPPVoid())) text->SetCaption(&name);
}

void cTSWinProcFamilyDetails::ShowAspiration(uint16_t aspiration, bool isHuman)
{
    for (const AspirationIcon &icon : kAspirationIcons) {
        SetChildFlagNotify(mWindow.Get(), icon.mWindow, icon.mAspiration == aspiration, false);
    }
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterfaceRecursive(kAspirationButton, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    cRZString tooltip;
    if (isHuman) {
        for (const AspirationIcon &icon : kAspirationIcons) {
            if (icon.mAspiration == aspiration)
                tooltip = vacation_ui::TableText(kAspirationTexts, icon.mName, kTextGroup).ToChar();
        }
    }
    button->SetTooltip(&tooltip);
}

void cTSWinProcFamilyDetails::ShowLevel(cITSNeighbor *member, int aspiration)
{
    cRZAutoRefCount<cIGZWinText> text;
    if (!mWindow->GetChildInterface(kLevelText, cIGZWinText::kIID, text.AsPPVoid())) return;
    if (member == nullptr) return;
    text->GetWindow()->SetVisible(member->IsHuman());
    if (member->IsPet()) return;

    const LevelTexts texts = LevelTextsFor(member->GetAttribute(kAgeAttribute), aspiration);
    uint32_t entry = texts.mFirst;
    if (cITSWantSimulator *const wants = WantSimulator()) entry += 2 * wants->LevelForObject(member);
    if (member->GetAttribute(kGenderAttribute) != 0) ++entry;
    text->SetCaption(vacation_ui::TableText(texts.mTable, static_cast<uint16_t>(entry), kTextGroup).AsInterface());
    text->SizeToText(false, false);
}

void cTSWinProcFamilyDetails::ShowAspirationBar(cITSNeighbor *member, bool isHuman)
{
    if (isHuman) {
        if (cITSWantSimulator *const wants = WantSimulator())
            mAspirationBar->SetValue(static_cast<int32_t>(wants->ScoreMotiveA2(member, true)), false, false);
    }
    const bool hasAspirations = isHuman && static_cast<int16_t>(member->GetAttribute(kAgeAttribute)) >= kToddler;
    SetChildFlagNotify(mWindow.Get(), kAspirationBarWindow, hasAspirations, false);
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcFamilyDetailsAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnButtonClick(window, message);
}
void __fastcall Adapters::SetFamily(cITSWinProcFamilyDetails *face, void *, cITSFamily *family)
{
    static_cast<Self *>(face)->Self::SetFamily(family);
}
