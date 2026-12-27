// The dialogs of a business (src/ui/cTSWinProcBusinessDialogs.h). Built /O1 as the game's.
#include "ui/cTSWinProcBusinessDialogs.h"

#include "game/vtable.h"
#include "gz/GZCOM.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/GameAllocator.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "ts/BusinessLotQueries.h"
#include "ts/cTSBadge.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSWinSceneGraph.h"

#include <vector>

#pragma comment(linker, "/alternatename:_cTSWinProcManageBusinessDialog_Constructor=??0cTSWinProcManageBusinessDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcManageBusinessDialog_Destructor=??1cTSWinProcManageBusinessDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusinessDialog_vftable=??_7cTSWinProcManageBusinessDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusinessDialog_objectdialog_vftable=??_7cTSWinProcManageBusinessDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcManageBusinessDialog_face_vftable=??_7cTSWinProcManageBusinessDialog@@6B@")

#pragma comment(linker, "/alternatename:_cTSWinProcSetWageDialog_Constructor=??0cTSWinProcSetWageDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSetWageDialog_Destructor=??1cTSWinProcSetWageDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetWageDialog_vftable=??_7cTSWinProcSetWageDialog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetWageDialog_priceface_vftable=??_7cTSWinProcSetWageDialog@@6BcITSWinProcSetPriceDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSetWageDialog_face_vftable=??_7cTSWinProcSetWageDialog@@6B@")

#pragma comment(linker, "/alternatename:_cTSWinProcOfferJobDialog_Constructor=??0cTSWinProcOfferJobDialog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcOfferJobDialog_Destructor=??1cTSWinProcOfferJobDialog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOfferJobDialog_vftable=??_7cTSWinProcOfferJobDialog@@6BcTSWinProcBaseDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOfferJobDialog_objectdialog_vftable=??_7cTSWinProcOfferJobDialog@@6BcITSObjectDialog@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcOfferJobDialog_face_vftable=??_7cTSWinProcOfferJobDialog@@6B@")

namespace {

// Bind's operand: the byte that says which local of the calling tree is the number of the lot, and what is thrown when the
// tree has fewer locals.
constexpr uint32_t kLotLocalByte = 0xf;
constexpr int kLocalMissing = 0x7c;

// The two arguments of the tree that opens the wage dialog.
constexpr uint32_t kArgumentLevel = 0; // 0 to 6; the answer too
constexpr uint32_t kArgumentFairWage = 1;

constexpr uint32_t kBusinessWindowClass = 0x70889d37; // cTSWinProcManageBusiness
constexpr uint32_t kBadgeScript = 0xabba4004;

constexpr uint32_t kTextGroup = 0x7f96c284;
constexpr uint16_t kBusinessTextTable = 0x88;
constexpr uint16_t kNoJobText = 8;

// The dialog's levels start at 1, the tree's at 0.
uint32_t LevelOfArgument(int32_t argument) { return static_cast<uint32_t>(argument + 1); } // 0x6f5599
uint32_t ArgumentOfLevel(uint32_t level) { return level - 1; }                             // 0x6f54b9

} // namespace

// ---- cTSWinProcManageBusinessDialog ----------------------------------------------------------------------------------

cITSWinProcManageBusinessDialog *__cdecl cTSWinProcManageBusinessDialog::Create() { return new cTSWinProcManageBusinessDialog; }

cTSWinProcManageBusinessDialog::cTSWinProcManageBusinessDialog() {}

cTSWinProcManageBusinessDialog::~cTSWinProcManageBusinessDialog() noexcept {}

bool cTSWinProcManageBusinessDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcManageBusinessDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcManageBusinessDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcManageBusinessDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    // The object is the frame of the tree that runs the primitive.
    auto *const frame = As<ifaces::cTSTreeStackElem>(object);
    const int32_t lotLocal = static_cast<const uint8_t *>(parameters)[kLotLocalByte];
    if (frame->GetLocalCount() < lotLocal + 1) throw kLocalMissing;
    mLotNumber = static_cast<int16_t>(frame->GetLocal(lotLocal));
}

void cTSWinProcManageBusinessDialog::FillDialog()
{
    GZCOM()->GetClassObject(kBusinessWindowClass, cITSWinProcManageBusiness::kIid, mBusiness.AsPPVoid());
    if (!Window() || !mBusiness) return;
    mBusiness->Attach(static_cast<cIGZUnknown *>(Window()->GetChildWindowFromIDRecursive(kBusinessWindow)), mLotNumber, false);
}

bool cTSWinProcManageBusinessDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mBusiness = nullptr;
    return cTSWinProcBaseDialog::OnGenMessage6(window, message);
}

bool cTSWinProcManageBusinessDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandPickWindow)) {
        switch (message->param2) {
        case kAcceptButton: return OnCommandA();
        case kCancelButton: return OnCommandB();
        default: break;
        }
    }
    return cTSWinProcBaseDialog::OnCommand(window, message);
}

// ---- cTSWinProcSetWageDialog -----------------------------------------------------------------------------------------

cITSWinProcSetWageDialog *__cdecl cTSWinProcSetWageDialog::Create() { return new cTSWinProcSetWageDialog; }

cTSWinProcSetWageDialog::cTSWinProcSetWageDialog() { mAllowsCustomPrice = false; }

cTSWinProcSetWageDialog::~cTSWinProcSetWageDialog() noexcept {}

bool cTSWinProcSetWageDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcSetWageDialog::kIid) return cTSWinProcSetPriceDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSetWageDialog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcSetWageDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcSetPriceDialog::OnGenMessage5(window, message)) return false;
    cTSObject *const target = GetTarget();
    if (!target) return false;
    SelectLevel(LevelOfArgument(static_cast<int16_t>(target->GetArgument(kArgumentLevel))));
    return true;
}

void cTSWinProcSetWageDialog::LoadPrice()
{
    cTSObject *const target = GetTarget();
    if (!target || !mObject) return;
    cRZAutoRefCount<cITSPerson> person;
    if (!mObject->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) return;
    mBasePrice = static_cast<int16_t>(target->GetArgument(kArgumentFairWage));

    // What each wage level does to the fair wage, out of the behaviour constants.
    WageFactors multipliers;
    if (!GetWageFactors(&multipliers)) return;
    for (uint32_t i = 0; i < multipliers.size(); ++i) SetMultiplier(i, multipliers[i]);
}

void cTSWinProcSetWageDialog::SetMultiplier(uint32_t index, float multiplier)
{
    if (index < kLevelCount) mMultipliers[index] = multiplier;
}

void cTSWinProcSetWageDialog::ChoosePage() { SelectPage(kWagePage); }

void cTSWinProcSetWageDialog::ApplyPrice()
{
    if (cTSObject *const target = GetTarget()) target->SetArgument(kArgumentLevel, ArgumentOfLevel(mSelection));
}

void cTSWinProcSetWageDialog::UpdateControls()
{
    for (uint32_t level = 1; level <= kLevelCount; ++level) {
        SetChildFlagNotify(mPage.Get(), kLevelLabels + level, level == mSelection, 0);
        SetChildFlagNotify(mPage.Get(), kLevelMarkers + level, level == mSelection, 0);
        SetButton(kLevelButtons + level, level <= mSelection); // lit up to the selected one
    }
}

// ---- cTSWinProcOfferJobDialog ----------------------------------------------------------------------------------------

cITSWinProcOfferJobDialog *__cdecl cTSWinProcOfferJobDialog::Create() { return new cTSWinProcOfferJobDialog; }

cTSWinProcOfferJobDialog::cTSWinProcOfferJobDialog() {}

cTSWinProcOfferJobDialog::~cTSWinProcOfferJobDialog() noexcept {}

bool cTSWinProcOfferJobDialog::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcOfferJobDialog::kIid) return cTSWinProcBaseObjectDialog::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcOfferJobDialog *>(this);
    AddRef();
    return true;
}

void cTSWinProcOfferJobDialog::Bind(cITSObjectHandle *object, const void *parameters)
{
    cTSWinProcBaseObjectDialog::Bind(object, parameters);
    if (mObject) static_cast<cIGZUnknown *>(mObject)->QueryInterface(cITSPerson::kIid, mPerson.AsPPVoid());
}

bool cTSWinProcOfferJobDialog::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcBaseDialog::OnGenMessage5(window, message) || !Window() || !mPerson) return false;
    auto *const person = As<ifaces::cITSPerson>(mPerson.Get());

    if (ifaces::cIGZWin *const text = FindChild(kNameText)) {
        cRZString name = GetPersonName();
        text->SetCaption(&name);
    }
    if (ifaces::cIGZWin *const text = FindChild(kWageText)) {
        text->SetCaption(UIMakeMoneyString(business_ui::FairWageOfPerson(person)));
    }
    if (ifaces::cIGZWin *const text = FindChild(kJobText)) {
        cRZString title = GetJobTitle();
        text->SetCaption(&title);
    }

    mSkills.Attach(Window(), kFirstSkillBar, cTSUISkillsCtrl::kHorizontal);
    mSkills.ShowPerson(person);

    cRZAutoRefCount<cIGZWinGen> host;
    if (Window()->GetChildInterfaceRecursive(kBadgesWindow, cIGZWinGen::kIID, host.AsPPVoid())) {
        mBadges = new cTSWinProcBadgeGrid;
        mBadges->Attach(As<ifaces::cIGZWinGen>(host.Get()), kBadgeScript);
        BadgeList badges;
        CollectBadges(mPerson->GetSimRow(), &badges, true);
        mBadges->SetBadges(&badges);
    }
    return true;
}

bool cTSWinProcOfferJobDialog::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mPerson = nullptr;
    mSkills.Detach();
    return cTSWinProcBaseDialog::OnGenMessage6(window, message);
}

bool cTSWinProcOfferJobDialog::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 == static_cast<int32_t>(kCommandPickWindow)) return OnButtonClick(window, message);
    return cTSWinProcBaseDialog::OnCommand(window, message);
}

bool cTSWinProcOfferJobDialog::OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!window) return false;
    switch (message->param2) {
    case kAcceptButton: return OnCommandA();
    case kCancelButton: return OnCommandB();
    default: return false;
    }
}

ifaces::cIGZWin *cTSWinProcOfferJobDialog::FindChild(uint32_t id, bool) const
{
    return Window() ? static_cast<ifaces::cIGZWin *>(Window()->GetChildWindowFromIDRecursive(id)) : nullptr;
}

cRZString cTSWinProcOfferJobDialog::GetPersonName() const
{
    cRZString name;
    if (mPerson) mPerson->GetSimObject()->GetNameInto(&name, false);
    return name;
}

cRZString cTSWinProcOfferJobDialog::GetJobTitle() const
{
    if (!mPerson) return cRZString();
    if (const char *const title = mPerson->GetLinkedText1()) return cRZString(title);
    return cRZString(vacation_ui::TableText(kBusinessTextTable, kNoJobText, kTextGroup).ToChar());
}
