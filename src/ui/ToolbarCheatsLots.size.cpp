// The user interface's cheats (ToolbarCheats.h) for the class and the type of the lot being played. Built for size, as the
// original is.
#include "app/AppInit.h" // HasOptionBits
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSBehavior.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimulator.h"
#include "ui/ToolbarCheats.h"
#include "ui/ToolbarCheatsInternal.h"
#include "ui/UIQueries.h" // FindGlobalSimulationObject

using nGZCommandParser::cError;
using nGZCommandParser::cIArguments;
using namespace toolbarcheats;

namespace {

enum LotType : uint32_t {
    kResidential = 0,
    kCommunity = 1,
    kDorm = 2,
    kGreekHouse = 3,
    kSecretSociety = 4,
    kHotel = 5,
    kSecretVacationLot = 6,
    kSecretHobbyLot = 7,
    kApartmentBase = 8,
    kApartmentSublot = 9,
    kSecretWitchLot = 10,
};

// The flag of a lot's class (cITSBaseLotInfo::GetFlags), and what the simulator's globals keep for the objects' trees.
constexpr uint32_t kLowClass = 0x1000, kMiddleClass = 0x2000, kHighClass = 0x4000;
constexpr int16_t kLotTypeGlobal = 0x29, kLotClassGlobal = 0x3b;

// The lot being played; throws elsewhere.
cITSLotInfo *CurrentLot()
{
    cITSGameStateController *const state = GameState();
    // DEVIATION(prose): 0x76f384, 0x76f6d9, 0x76fbca, 0x771180 the game's own sentence is another one.
    if (state->GetModeId() != kLotMode) throw cError("this cheat works on a lot only\n");
    // DEVIATION(prose): 0x76f178, 0x76f3f8, 0x76f9d6, 0x771046 the game's own sentence is another one.
    if (state->IsCasLot()) throw cError("this cheat does not work in Create-A-Sim\n");
    cITSLotInfo *const lot = state->GetCurrentLotInfo();
    // DEVIATION(prose): 0x76f18f, 0x76f412, 0x76f9ef, 0x77105c the game's own sentence is another one.
    if (!lot) throw cError("there is no lot here\n");
    return lot;
}

cITSBaseLotInfo *BaseOf(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(TSGlobals()->GetSimulator()); }

// The least worth of a lot of the middle and of the high class. The tuning has two factors for each, in a place by the
// type of lot.
struct LotClassLimits {
    explicit LotClassLimits(uint32_t lotType)
    {
        struct Places {
            int32_t middle, high, highFactor, middleFactor;
        };
        const Places at = lotType == kApartmentSublot ? Places{0xf, 0x10, 0x13, 0x12}
                          : lotType == kCommunity     ? Places{0x19, 0x1a, 0x1d, 0x1c}
                                                      : Places{0, 1, 4, 3};
        high = Tuning(at.high, 0);
        middle = Tuning(at.middle, 0);
        high *= Tuning(at.highFactor, 1);
        middle *= Tuning(at.middleFactor, 1);
    }

    int32_t middle, high;

private:
    static int32_t Tuning(int32_t index, int16_t fallback)
    {
        constexpr uint32_t kLotClassObject = 0x0cca243b, kTable = 0x101b;
        LookupObjectBconValue(kLotClassObject, kTable, index, &fallback);
        return fallback;
    }
};

} // namespace

// ---- changeLotClassification, printLotClass, clearLotClassValue -----------------------------------------------------

void cChangeLotClassificationCheat::Execute(cIArguments *args)
{
    if (args->PositionalCount() != 1) return;
    cITSLotInfo *const lot = CurrentLot();
    const LotClassLimits limits(BaseOf(lot)->GetLotType());
    const cRZString word(args->Argument(1));

    // The new worth is well inside the class.
    const int32_t halfway = (limits.high - limits.middle) / 2;
    uint32_t flag;
    int32_t worth;
    if (word.IsEqual("low", true)) {
        flag = kLowClass;
        worth = limits.middle / 2;
    } else if (word.IsEqual("middle", true)) {
        flag = kMiddleClass;
        worth = limits.middle + halfway;
    } else if (word.IsEqual("high", true)) {
        flag = kHighClass;
        worth = limits.high + halfway;
    } else {
        // DEVIATION(prose): 0x76f36d the game's own sentence is another one.
        throw cError("there is no such lot class\n");
    }
    if (BaseOf(lot)->GetLotType() == kApartmentBase) return;
    BaseOf(lot)->MarkChanged(flag);
    BaseOf(lot)->SetLotClass(static_cast<uint32_t>(worth), false);
    Simulator()->SetGlobal(kLotClassGlobal, static_cast<int16_t>(flag));
}

const char *cChangeLotClassificationCheat::GetName() { return "changeLotClassification"; }
const char *cChangeLotClassificationCheat::GetDescription() { return "[low | middle | high ]"; }

void cPrintLotClassCheat::Execute(cIArguments *)
{
    cITSBaseLotInfo *const lot = BaseOf(CurrentLot());
    const char *name = "";
    if (lot->HasFlags(kHighClass))
        name = "High Class";
    else if (lot->HasFlags(kMiddleClass))
        name = "Middle Class";
    else if (lot->HasFlags(kLowClass))
        name = "Low Class";
    cRZString text;
    text.Sprintf("Lot Classification: %s  %d\n", name, lot->GetLotClass());
    auto *const notifications = static_cast<cITSUINotificationService *>(GetUIServiceManager()->GetService0());
    notifications->CreateTextNotification(1, &text, nullptr, 0);
}

const char *cPrintLotClassCheat::GetName() { return "printLotClass"; }
const char *cPrintLotClassCheat::GetDescription() { return "[low | middle | high ]"; }

void cClearLotClassValueCheat::Execute(cIArguments *args)
{
    cITSLotInfo *const lot = CurrentLot();
    BaseOf(lot)->ResetLotClass();
    const LotClassLimits limits(BaseOf(lot)->GetLotType());
    BaseOf(lot)->ClearFlags(kLowClass);
    BaseOf(lot)->ClearFlags(kMiddleClass);
    BaseOf(lot)->ClearFlags(kHighClass);
    // The class of a lot that is worth nothing.
    const uint32_t flag = limits.middle > 0 ? kLowClass : limits.high > 0 ? kMiddleClass : kHighClass;
    BaseOf(lot)->MarkChanged(flag);
    Simulator()->SetGlobal(kLotClassGlobal, static_cast<int16_t>(flag));
    cPrintLotClassCheat().Execute(args);
}

const char *cClearLotClassValueCheat::GetName() { return "clearLotClassValue"; }

// DEVIATION(prose): 0x76ecfd the game's own text is another one.
const char *cClearLotClassValueCheat::GetDescription()
{
    return "drops the class given with changeLotClassification: the lot is classed by its worth";
}

// ---- changeLotZoning ------------------------------------------------------------------------------------------------

namespace {

// Has the lot's apartments checked and tells the player of one that is not valid; else the sign of the lot changes.
void TurnIntoApartments()
{
    constexpr uint32_t kControllerDefinition = 0xd4b48aa2, kSign = 0x39ccf441;
    uint16_t arguments[8] = {};
    auto *const definitions = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
    cITSBehavior *const behavior =
        static_cast<cITSObjectSelector *>(definitions->FindObject(kControllerDefinition))->GetBehavior();
    cITSObject *const simulation = FindGlobalSimulationObject();
    simulation->RunTreeByName(As<ifaces::TreeOwner>(behavior), 0, "CT - Any Invalid Apartment?", arguments, 0, 0, 0);
    const int16_t anyInvalid = simulation->GetArgument(0);
    if (anyInvalid == 1) {
        const toolbar::TableText text(0x321, 0x12);
        Toolbar()->ShowDialog(&text.mString, Toolbar()->GetGameTitle(), 0, 0, nullptr);
    } else if (anyInvalid == 0) {
        auto *const objects = As<cIEdithObjectModule>(TSGlobals()->GetObjectTable());
        // The slot runs the object's own tree of this name.
        if (auto *const sign = As<cITSObject>(objects->FindObjectWithGuid(kSign))) sign->ReportAnimError("CT - Change Graphic", false);
    }
}

} // namespace

void cChangeLotZoningCheat::Execute(cIArguments *args)
{
    struct TypeWord {
        const char *word;
        LotType type;
    };
    constexpr TypeWord kTypes[] = {{"residential", kResidential},       {"community", kCommunity},
                                   {"greek", kGreekHouse},              {"dorm", kDorm},
                                   {"secretsociety", kSecretSociety},   {"secretvacationlot", kSecretVacationLot},
                                   {"hotel", kHotel},                   {"secrethobbylot", kSecretHobbyLot},
                                   {"apartmentbase", kApartmentBase},   {"secretwitchlot", kSecretWitchLot}};
    constexpr uint32_t kApartmentLife = 0x10000;
    if (args->PositionalCount() != 1) return;
    cITSLotInfo *const lot = CurrentLot();
    const cRZString word(args->Argument(1));
    const TypeWord *chosen = nullptr;
    for (const TypeWord &entry : kTypes) {
        if (!word.IsEqual(entry.word, true)) continue;
        chosen = &entry;
        break;
    }
    // DEVIATION(prose): 0x76f6c2 the game's own sentence is another one.
    if (!chosen) throw cError("there is no such lot type\n");

    uint32_t type = chosen->type;
    if (type == kApartmentBase) {
        if (static_cast<uint8_t>(appinit::HasOptionBits(kApartmentLife)))
            TurnIntoApartments();
        else
            type = BaseOf(lot)->GetLotType();
    }
    BaseOf(lot)->SetLotType(type);
    Simulator()->SetGlobal(kLotTypeGlobal, static_cast<int16_t>(type));
}

const char *cChangeLotZoningCheat::GetName() { return "changeLotZoning"; }

// DEVIATION(prose): 0x76ecf1 the game's own text is another one.
const char *cChangeLotZoningCheat::GetDescription()
{
    return "[residential | community | greek | dorm | secretsociety | secretvacationlot | hotel | secrethobbylot | "
           "apartmentbase | apartmentsublot | secretwitchlot ] makes the current lot one of this type";
}
