// cTSUserToolStandardAction (src/ts/cTSUserToolStandardAction.h): a click on another lot, which asks whether to visit it with
// the selected sim or to play it. Part of the click handler 0x68c624. Built for size, as the original is.
#include "ts/cTSUserToolStandardAction.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefRecord.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSPerson.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/NeighborQueries.h"
#include "ts/PersonOnLot.h"
#include "ts/StandardActionQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSGameStateControllerParts.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSString.h"
#include "ui/BoolSettings.h"
#include "ui/UIQueries.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

using namespace standardaction;

namespace {

// The object whose trees take sims to community lots.
constexpr uint32_t kTravelObject = 0xccae6590;

constexpr uint32_t kLotTypeCommunity = 1;
constexpr uint32_t kLotTypeHotel = 5;
constexpr uint32_t kLotTypeApartmentBase = 8;
constexpr uint32_t kUnvisitableLot = 0x40; // cITSBaseLotInfo::HasFlags

// Two more styles than cGZWinMsgBox has: yes and no are two ways to travel, for a witch the second is another one.
constexpr uint32_t kStyleTravel = 6;
constexpr uint32_t kStyleTravelWitch = 7;

constexpr int32_t kThumbnailSize = 100;

constexpr uint32_t kSaveFirst = 0x3800; // of the message that asks for a lot

constexpr uint32_t kLiveTextGroup = 0x7f96c284;
constexpr uint16_t kLotTable = 0xd2;
constexpr uint16_t kTravelTable = 0xf0;

struct TextId {
    uint16_t table;
    uint16_t entry;
};
constexpr TextId kVisitCommunityLot = {kLotTable, 1};
constexpr TextId kCommunityLot = {kLotTable, 2};
constexpr TextId kEmptyLot = {kLotTable, 4};
constexpr TextId kPlayFamily = {kLotTable, 6};
constexpr TextId kFamilyLivesHere = {kLotTable, 7};
constexpr TextId kSaveBeforeLeaving = {kLotTable, 9};
constexpr TextId kApartmentBuilding = {kLotTable, 0xb};
constexpr TextId kChooseTravel = {kTravelTable, 1};
constexpr TextId kNeedsAdult = {kTravelTable, 5};
constexpr TextId kChangeLodgings = {kTravelTable, 6};
constexpr TextId kNoLodgings = {kTravelTable, 7};
constexpr TextId kAlreadyAtVacationHome = {kTravelTable, 8};

struct LiveText : cTSString {
    explicit LiveText(const TextId &id) { Construct(id.table, id.entry, kLiveTextGroup, kStringTableType); }
};

// What a message box asks: a text about somebody or a lot, and the style (cGZWinMsgBox::Style and the two above).
struct Question {
    cRZString text;
    uint32_t style = cGZWinMsgBox::kStyleOK;

    void Set(const TextId &id, const cIGZString *name, uint32_t newStyle = cGZWinMsgBox::kStyleOK)
    {
        text.Sprintf(LiveText(id).AsInterface()->ToChar(), name->ToChar());
        style = newStyle;
    }
};

uint32_t Ask(const cIGZString *text, uint32_t style, cIGZBuffer *picture)
{
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    return toolbar->ShowDialog(text, toolbar->GetGameTitle()->AsInterface(), style, 0, picture);
}

cITSGameStateController *Controller() { return static_cast<cITSGameStateController *>(GetGameStateController()); }

cITSFamily *ActiveFamily() { return As<cITSFamily>(Controller()->GetActiveFamily()); }

const cIGZString *NameOf(cITSLotInfo *lot) { return static_cast<const cIGZString *>(lot->GetBaseName()); }

bool IsTeenOrOlder(ifaces::cITSPerson *person)
{
    return person && (person->IsTeen() || person->IsYoungAdult() || person->IsAdult() || person->IsElder());
}

// The trees of the travel object, run by the lot's global simulation object.
struct Travel {
    cITSObject *simulation = nullptr;
    ifaces::TreeOwner *trees = nullptr;

    bool Run(const char *treeName, cITSLotInfo *lot, bool otherWay) const
    {
        uint16_t arguments[4] = {static_cast<uint16_t>(Controller()->GetNeighborhoodInfo()->GetNumber()),
                                 static_cast<uint16_t>(lot->GetLotNumber()), 0, otherWay};
        return simulation->RunTreeByName(trees, 0, treeName, arguments, 0, 0, 0) != 0;
    }
};

// Who has to do with the lot.
struct LotUse {
    cITSFamily *residents = nullptr;
    bool inVacationHood = false;
    bool isOwnVacationHome = false; // the family being played owns it
    bool isFamilyOnVacation = false;
    bool isFamilyAtHome = false; // the lot being played is the family's

    explicit LotUse(cITSLotInfo *lot);
};

LotUse::LotUse(cITSLotInfo *lot)
{
    cITSNeighborhoodInfo *const hood = Controller()->GetNeighborhoodInfo();
    inVacationHood = hood && hood->IsKind567();
    cITSFamily *const played = ActiveFamily();
    if (auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager())) {
        residents = families->FindFamilyByLot(lot->GetLotNumber());
        if (!residents && inVacationHood) {
            residents = families->FindFamilyByBusinessLot(lot->GetLotNumber());
            const int32_t owner = residents ? 0 : lot->GetUnidentified4C();
            if (owner > 0) residents = FamilyOfNeighbor(owner);
        }
        if (played && inVacationHood && lot->GetLotType() == 0)
            isOwnVacationHome = families->IsObjectInFamily(played->GetFamilyId(), lot) != 0;
    }
    isFamilyOnVacation = played && static_cast<int32_t>(played->GetVacationLot()) > 0;
    // ORIGINAL-BUG: 0x68c624 does not check that there is a family being played while there is a lot.
    if (cITSLotInfo *const current = Controller()->CurrentLot())
        isFamilyAtHome = played->IsFamilyLot(current->GetLotNumber()) != 0;
}

// Asks whether to send the selected sim to a community lot, a hotel or its family's vacation home.
void AskToVisit(cITSLotInfo *lot, const LotUse &use, ifaces::cITSPerson *person, const Travel &travel, bool canLeave)
{
    const cIGZString *const name = NameOf(lot);
    Question question;
    if (!canLeave || static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->HasFlags(kUnvisitableLot)) {
        question.Set(kCommunityLot, name);
    } else if (!IsTeenOrOlder(person)) {
        question.Set(kNeedsAdult, name);
    } else if (!travel.simulation) {
        question.Set(kCommunityLot, name);
    } else if (use.isFamilyAtHome) {
        question.Set(kChooseTravel, name, IsWitch(person) ? kStyleTravelWitch : kStyleTravel);
    } else if (!use.inVacationHood || use.isFamilyOnVacation) {
        question.Set(kVisitCommunityLot, name, cGZWinMsgBox::kStyleYesNo);
    } else if (lot->GetLotType() == kLotTypeHotel || use.isOwnVacationHome) {
        question.Set(kChangeLodgings, name, cGZWinMsgBox::kStyleYesNo);
    } else {
        question.Set(kNoLodgings, name);
    }

    const uint32_t answer = Ask(question.text.AsInterface(), question.style, nullptr);
    const bool otherWay = use.isFamilyAtHome && answer == cGZWinMsgBox::kButtonNo;
    if ((answer == cGZWinMsgBox::kButtonYes || otherWay) && person && travel.simulation)
        travel.Run("CT - Goto Community Lot", lot, otherWay);
}

// Has the game leave this lot and load the other.
void RequestLot(cITSLotInfo *lot, bool saveFirst)
{
    const cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(gsc::kMsgRequestLotFromScript);
    message->SetData1(saveFirst ? kSaveFirst : 0);
    const cRZAutoRefCount<cRZString> lotNumber(new cRZString);
    lotNumber->Sprintf("*%d", lot->GetLotNumber());
    message->SetString(lotNumber->AsInterface());
    message->SetData2(static_cast<uint32_t>(-1));
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

// Asks whether to play the family that lives on the lot, when that can be.
void AskToPlay(cITSLotInfo *lot, const LotUse &use, bool canLeave)
{
    cITSFamily *const family = use.residents;
    Question question;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!family) {
        question.Set(lot->GetLotType() == kLotTypeApartmentBase ? kApartmentBuilding : kEmptyLot, NameOf(lot));
    } else {
        const bool canPlay = (!Controller()->IsLotFlagsLocked() || use.isFamilyAtHome) && canLeave &&
                             family->IsFamilyLot(lot->GetLotNumber());
        if (canPlay) {
            question.Set(kPlayFamily, family->GetName()->AsInterface(), cGZWinMsgBox::kStyleYesNo);
        } else if (use.isOwnVacationHome) {
            question.Set(kAlreadyAtVacationHome, NameOf(lot));
        } else {
            question.Set(kFamilyLivesHere, family->GetName()->AsInterface());
        }
        cITSUIServiceManager *const services = GetUIServiceManager();
        if (auto *const thumbnails = services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr)
            thumbnails->GetFittedFamilyThumbnail(family->GetFamilyId(), kThumbnailSize, kThumbnailSize, cIGZBuffer::kIid,
                                                 picture.AsPPVoid());
    }
    if (Ask(question.text.AsInterface(), question.style, picture.Get()) != cGZWinMsgBox::kButtonYes) return;

    const uint32_t answer = Ask(LiveText(kSaveBeforeLeaving).AsInterface(), cGZWinMsgBox::kStyleYesNoCancel, nullptr);
    if (answer != cGZWinMsgBox::kButtonCancel) RequestLot(lot, answer == cGZWinMsgBox::kButtonYes);
}

} // namespace

void cTSUserToolStandardAction::VisitLotAt(const int32_t *pos)
{
    cITSNeighborhoodInfo *const hood = Controller()->GetNeighborhoodInfo();
    if (hood && hood->MatchesName("Tutorial")) return;
    bool clickable = true;
    ReadBoolSetting("clickableLotImposters", &clickable);
    if (!clickable) return;
    float point[3];
    cRZAutoRefCount<cITSLotInfo> lot;
    if (PickLotImposter(pos, point, mSceneGraphWin, kLotInfoIid, lot.AsPPVoid())) VisitLot(lot.Get());
}

void cTSUserToolStandardAction::VisitLot(cITSLotInfo *lot)
{
    const cRZAutoRefCount<Person> person(SelectedPerson());
    const bool canLeave = Controller()->HasPendingSaveTransition();

    Travel travel;
    auto *const record = static_cast<ifaces::GscObjectDefRecord *>(TSGlobals()->GetObjectDefTable()->FindRecord(kTravelObject));
    if (record) travel.trees = static_cast<ifaces::TreeOwner *>(record->GetBehavior());
    travel.simulation = FindGlobalSimulationObject();
    if (travel.trees && travel.simulation && !travel.Run("CT - Goto Community Lot TEST", lot, false)) return;

    const LotUse use(lot);
    mTooltipShown = false;
    const uint32_t type = lot->GetLotType();
    const bool isVisited = type == kLotTypeCommunity || (type == kLotTypeHotel && (!use.inVacationHood || !use.residents)) ||
                           (use.isOwnVacationHome && !use.isFamilyOnVacation);
    if (isVisited) {
        AskToVisit(lot, use, person.Get(), travel, canLeave);
    } else {
        AskToPlay(lot, use, canLeave && IsTeenOrOlder(person.Get()));
    }
}
