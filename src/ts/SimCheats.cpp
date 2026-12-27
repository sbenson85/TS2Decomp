// The simulation's cheats (SimCheats.h).
#include "ts/SimCheats.h"

#include "app/AppInit.h"      // GetAppOptionText
#include "app/ReportFinish.h" // cRZVersion
#include "game/vtable.h"      // As
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "rz/RZFileStreams.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h"   // GetGameStateController
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/SimTraceLog.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSMotives.h" // IsStructurallyValidMotive
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h" // kPersonAspirationFixed
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <vector>

namespace {

cITSSimSystem *SimSystem() { return static_cast<cITSSimSystem *>(GetCachedSingletonC()); }

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// Null while the game is not up.
cITSSimulator *Simulator()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? static_cast<cITSSimulator *>(globals->GetSimulator()) : nullptr;
}

ifaces::GscObjectTable *ObjectTable() { return TSGlobals()->GetObjectTable(); }

// The Sims on the lot.
const std::vector<cITSPerson *> &Persons()
{
    return *static_cast<const std::vector<cITSPerson *> *>(ObjectTable()->GetPersonsVector());
}

// The command's first word after its name, as a switch: on, off and what else the parser takes for a truth value.
bool SwitchedOn(cCheatCommand *cheat, nGZCommandParser::cIArguments *args)
{
    return static_cast<nGZCommandParser::cIBaseParser *>(cheat->GetParser())->EvalBool(args->Argument(1));
}

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

// ---- Funds ----

constexpr int32_t kMaxFunds = 9999999;

int32_t ClampFunds(int32_t funds) { return std::clamp(funds, -kMaxFunds, kMaxFunds); }

bool HasSign(const char *number) { return *number == '+' || *number == '-'; }

// Funds were changed by a cheat: the lot has to be saved, and the family manager keeps the cheat's name in its log.
void ReportFundsCheat(const char *name)
{
    constexpr uint32_t kFundsCheatUsed = 0xcded7b51;
    if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) toolbar->MarkModified();
    const auto message = NewMessage(kFundsCheatUsed);
    message->SetString(new cRZString(name));
    MessageServer()->MessagePost(message.Get(), false);
}

cITSFamily *FindFamily(cITSFamilyManager *families, const cRZString &name)
{
    std::vector<int16_t, GZServiceAllocator<int16_t>> ids;
    families->GetFamilyIds(&ids);
    for (const int16_t id : ids) {
        cITSFamily *const family = families->GetFamily(id);
        if (family && name.IsEqual(*family->GetName(), false)) return family;
    }
    return nullptr;
}

} // namespace

bool __cdecl simcheats::IsWholeNumber(const char *text)
{
    if (!text || !*text) return false;
    if (HasSign(text)) ++text;
    if (!*text) return false;
    return std::all_of(text, text + std::strlen(text), [](unsigned char c) { return std::isdigit(c) != 0; });
}

int16_t __cdecl simcheats::FundsOverflow(const char *text)
{
    constexpr size_t kMaxDigits = 7;
    if (!IsWholeNumber(text)) return 0;
    const size_t digits = std::strlen(text) - (HasSign(text) ? 1 : 0);
    if (digits <= kMaxDigits) return 0;
    return *text == '-' ? -1 : 1;
}

// ---- money ----------------------------------------------------------------------------------------------------------

// The original has one more way, for a command without a value, that its first test leaves nothing for.
void cMoneyCheat::Execute(nGZCommandParser::cIArguments *args)
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator || args->Count() < 2) return;
    const char *const value = args->Argument(1);
    if (!simcheats::IsWholeNumber(value)) return;

    const bool tooLong = simcheats::FundsOverflow(value) != 0;
    if (HasSign(value)) {
        if (tooLong) return;
        simulator->SetActiveFamilyFunds(ClampFunds(simulator->GetFamilyFunds() + std::atoi(value)));
    } else {
        simulator->SetActiveFamilyFunds(tooLong ? kMaxFunds : std::atoi(value));
    }
    ReportFundsCheat(GetName());
}

const char *cMoneyCheat::GetName() { return "money"; }

// DEVIATION(prose): 0x417230 the game's own text is another one.
const char *cMoneyCheat::GetDescription()
{
    return "[value] gives the household these funds; [+value] and [-value] add to them and take from them";
}

// ---- kaChing, motherLode --------------------------------------------------------------------------------------------

void cFixedMoneyCheat::Execute(nGZCommandParser::cIArguments *)
{
    cITSSimulator *const simulator = Simulator();
    if (!simulator) return;
    simulator->SetActiveFamilyFunds(std::min(simulator->GetFamilyFunds() + mAmount, kMaxFunds));
    ReportFundsCheat(GetName());
}

const char *cFixedMoneyCheat::GetName() { return mName; }

// The console's help leaves out the commands whose description starts with a '*' (cITSCheatSystem, slot 8).
// DEVIATION(prose): 0x4171e0 the game's own text is another one.
const char *cFixedMoneyCheat::GetDescription() { return "*adds a fixed sum to the household's funds"; }

// ---- familyFunds ----------------------------------------------------------------------------------------------------

void cFamilyFundsCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr int32_t kDefaultGift = 1000;
    if (args->Count() < 2) return;
    // Without a value this is what follows the last word in the arguments' buffer: nothing, or the rest of a longer
    // command given before. Only when that happens to be a number does the household get the default gift.
    const char *const value = args->Argument(2);
    if (!simcheats::IsWholeNumber(value)) return;
    const cRZString name(args->Argument(1));

    bool relative = true;
    int32_t amount = kDefaultGift;
    if (args->Count() != 2) {
        relative = HasSign(value);
        amount = simcheats::FundsOverflow(value) == 0 ? std::atoi(value) : 0;
        // ORIGINAL-BUG: 0x41806c 0 stands for a value that is too long, so a household's funds can't be set to 0.
        if (amount == 0) return;
    }

    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetFamilyManager() || !globals->GetObjectDefTable()) return;
    cITSFamily *const family = FindFamily(As<cITSFamilyManager>(globals->GetFamilyManager()), name);
    if (!family) return;
    const int32_t before = family->GetFunds();
    const int32_t funds = ClampFunds(relative ? before + amount : amount);
    if (funds == before) return;
    family->SetFunds(funds);
    family->SetField70(static_cast<uint32_t>(funds));
}

const char *cFamilyFundsCheat::GetName() { return "familyFunds"; }

// DEVIATION(prose): 0x4171d0 the game's own text is another one.
const char *cFamilyFundsCheat::GetDescription()
{
    return "[family name] [value] gives that household these funds; [+value] and [-value] add to them and take from them";
}

// ---- setHour --------------------------------------------------------------------------------------------------------

void cSetHourCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr uint32_t kLastHour = 23;
    constexpr int16_t kKeep = -1;
    cITSSimulator *const simulator = Simulator();
    if (!simulator || args->Count() < 2) return;
    const uint32_t hour = static_cast<nGZCommandParser::cIBaseParser *>(GetParser())->EvalUint(args->Argument(1));
    if (hour <= kLastHour) simulator->SetDateTime(static_cast<int16_t>(hour), 0, kKeep, kKeep, kKeep, kKeep);
}

const char *cSetHourCheat::GetName() { return "setHour"; }

// DEVIATION(prose): 0x417260 the game's own text is another one.
const char *cSetHourCheat::GetDescription() { return "[0-23] puts the clock to this hour"; }

// ---- modifyNeighborhoodTerrain --------------------------------------------------------------------------------------

void cModifyNeighborhoodTerrainCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr uint32_t kEditNeighborhoodTerrain = 0xdf;
    if (args->Count() < 2) return;
    const auto message = NewMessage(kEditNeighborhoodTerrain);
    message->SetData1(SwitchedOn(this, args) ? 1 : 0);
    MessageServer()->MessageSend(message.Get());
}

const char *cModifyNeighborhoodTerrainCheat::GetName() { return "modifyNeighborhoodTerrain"; }

// DEVIATION(prose): 0x417220 the game's own text is another one.
const char *cModifyNeighborhoodTerrainCheat::GetDescription()
{
    return "[on|off] lets the ground of the neighborhood be shaped: mark a part of it with the mouse, then press [ to "
           "raise it, ] to lower it, \\ to make it level or P to smooth it";
}

// ---- allMenus, debugSocial ------------------------------------------------------------------------------------------

void cAllMenusCheat::Execute(nGZCommandParser::cIArguments *args)
{
    if (args->Count() < 2) return;
    if (cITSSimSystem *const simulation = SimSystem()) simulation->SetFlag45(SwitchedOn(this, args));
}

const char *cAllMenusCheat::GetName() { return "allMenus"; }

// DEVIATION(prose): 0x417180 the game's own text is another one.
const char *cAllMenusCheat::GetDescription() { return "[on|off] the menus also list what can't be done at the moment"; }

void cDebugSocialCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr int16_t kDebugFlags = 0x19; // the simulator's global
    constexpr int16_t kChooseSocialOutcome = 2;
    cITSSimulator *const simulator = Simulator();
    if (!simulator || args->Count() < 2) return;
    const bool on = SwitchedOn(this, args);
    const int16_t flags = simulator->GetGlobal(kDebugFlags);
    simulator->SetGlobal(kDebugFlags, static_cast<int16_t>(on ? flags | kChooseSocialOutcome : flags & ~kChooseSocialOutcome));
}

const char *cDebugSocialCheat::GetName() { return "debugSocial"; }

// DEVIATION(prose): 0x417190 the game's own text is another one.
const char *cDebugSocialCheat::GetDescription() { return "[on|off] asks how every social interaction shall turn out"; }

// ---- dumpHappy ------------------------------------------------------------------------------------------------------

void cDumpHappyCheat::Execute(nGZCommandParser::cIArguments *args)
{
    if (!TSGlobals()->TestingCheatsEnabled()) return;
    const cRZString wanted(args->Argument(1));
    for (cITSPerson *const person : Persons()) {
        cITSObject *const sim = person->GetSimObject();
        cITSObjectSelector *const info = sim->GetObjectInfo();
        cRZString catalogName;
        info->CopyCatalogName(&catalogName);
        cRZString objectName;
        info->GetName(&objectName);
        if (wanted.CompareTo(catalogName, true) == 0 || wanted.CompareTo(objectName, true) == 0) {
            person->DumpScoredInteractions();
            return;
        }
    }
}

const char *cDumpHappyCheat::GetName() { return "dumpHappy"; }

// DEVIATION(prose): 0x4171a0 the game's own text is another one.
const char *cDumpHappyCheat::GetDescription() { return "[name] writes down how this Sim rates what it could do now"; }

// ---- DumpLotState ---------------------------------------------------------------------------------------------------

namespace {

// When the original was built, as its reports say it (cTSObject::ShowErrorReport has its own file's time).
constexpr const char kBuildTimestamp[] = "Apr  7 2025,11:37:24";

// The name of one of the simulator's globals, from the game's string tables.
class GlobalName {
public:
    explicit GlobalName(int32_t index)
    {
        constexpr uint16_t kGlobalNamesTable = 0x81;
        constexpr uint32_t kGlobalStringsGroup = 0x7fe59fd0;
        mString.Construct(kGlobalNamesTable, static_cast<uint16_t>(index + 1), kGlobalStringsGroup, 1,
                          cTSString::kStringTableType);
    }
    ~GlobalName() { mString.Destruct(); }
    GlobalName(const GlobalName &) = delete;
    GlobalName &operator=(const GlobalName &) = delete;

    const cIGZString *Text() const { return mString.AsInterface(); }

private:
    union {
        cTSString mString;
    };
};

// LotState_<the neighbourhood's prefix>_t<tick>.txt in the folder of the logs.
cRZString LotStatePath(cITSGlobals *globals)
{
    constexpr uint32_t kLogsFolder = 0x4d4896ba; // the application's option
    cRZString neighborhood("NbhdUnknown");
    auto *const game = static_cast<cITSGameStateController *>(GetGameStateController());
    if (game->GetNeighborhoodInfo()) neighborhood.Copy(*game->GetNeighborhoodInfo()->GetFilePrefix());
    const int32_t tick = static_cast<cITSSimulator *>(globals->GetSimulator())->GetSimulationTicks();
    cRZString file;
    file.Sprintf("LotState_%s_t%d.txt", neighborhood.ToChar(), tick);
    cRZString path;
    appinit::GetAppOptionText(kLogsFolder, &path, 1, 0, -1);
    path.mString += file.mString;
    return path;
}

void WriteBuild(cIGZOStream *out)
{
    appbase::cRZVersion version;
    cRZString number;
    version.GetFileVersion(&number);
    out->SetRZCharStr("Build: ");
    out->SetGZStr(&number);
    out->SetRZCharStr("\nat ");
    out->SetRZCharStr(kBuildTimestamp);
    out->SetRZCharStr("\n\n");
}

void WriteGlobals(cITSGlobals *globals, cIGZOStream *out)
{
    constexpr int32_t kGlobalCount = 60;
    out->SetRZCharStr("\n\nGlobal Simulator Variables\n");
    for (int32_t i = 0; i < kGlobalCount; ++i) {
        auto *const simulator = static_cast<cITSSimulator *>(globals->GetSimulator());
        const GlobalName name(i);
        out->SetGZStr(name.Text());
        out->SetRZCharStr(" = ");
        out->SetSint16(simulator->GetGlobal(i));
        out->SetRZCharStr("\n");
    }
    out->SetRZCharStr("\n\n");
}

} // namespace

void cDumpLotStateCheat::Execute(nGZCommandParser::cIArguments *)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals->TestingCheatsEnabled()) return;
    cRZOFStream file(LotStatePath(globals), 0, 0, 0, 0);
    if (static_cast<uint8_t>(file.GetError()) != 0) return;
    WriteBuild(&file);
    WriteGlobals(globals, &file);
    cTSObject::DumpLotObjects(&file, false);
    file.SetRZCharStr("\n\nAll Objects with Details\n\n");
    cTSObject::DumpLotObjects(&file, true);
    As<cITSNeighborManager>(globals->GetNeighborManager())->IgnoreRequest(&file);
    cTSObject::DumpCurrentCheats(&file);
}

const char *cDumpLotStateCheat::GetName() { return "DumpLotState"; }

// DEVIATION(prose): 0x4171b0 the game's own text is another one.
const char *cDumpLotStateCheat::GetDescription() { return "writes what every object of the lot is doing to a LotState file"; }

// ---- simCheckTreeFullLogging ----------------------------------------------------------------------------------------

void simcheats::StartTraceLog(SimTraceLog *log)
{
    log->mEnabled = 1;
    log->mShowNodeText = 1;
}

void simcheats::StopTraceLog(SimTraceLog *log)
{
    log->mEnabled = 0;
    log->mActive = 0;
    log->mShowNodeText = 0;
}

void cSimCheckTreeLoggingFullCheat::Execute(nGZCommandParser::cIArguments *args)
{
    if (!TSGlobals()->TestingCheatsEnabled() || args->Count() < 2) return;
    const bool on = SwitchedOn(this, args);
    SimTraceLog *const log = SimTraceLog::Get();
    if (on == (log->mEnabled != 0)) return;
    if (on)
        simcheats::StartTraceLog(log);
    else
        simcheats::StopTraceLog(log);
}

const char *cSimCheckTreeLoggingFullCheat::GetName() { return "simCheckTreeFullLogging"; }

// DEVIATION(prose): 0x417270 the game's own text is another one.
const char *cSimCheckTreeLoggingFullCheat::GetDescription()
{
    return "[on|off] logs in full what the Sims check before they choose, to a file and to the console";
}

// ---- maxMotives, motiveDecay, lockAspiration ------------------------------------------------------------------------

void cMaxMotivesCheat::Execute(nGZCommandParser::cIArguments *)
{
    constexpr uint32_t kMotiveCount = 16, kNotRaised = 13;
    constexpr float kFull = 100.0f;
    for (cITSPerson *const person : Persons()) {
        if (!person) continue;
        for (uint32_t motive = 0; motive < kMotiveCount; ++motive) {
            if (IsStructurallyValidMotive(motive) && motive != kNotRaised) person->SetMotive(motive, kFull);
        }
    }
}

const char *cMaxMotivesCheat::GetName() { return "maxMotives"; }

// DEVIATION(prose): 0x417210 the game's own text is another one.
const char *cMaxMotivesCheat::GetDescription() { return "fills up the motives of everybody on the lot"; }

void cMotiveDecayCheat::Execute(nGZCommandParser::cIArguments *args)
{
    constexpr uint32_t kDecays = 0, kStays = 2; // from 2 on, nothing changes the motives on its own
    if (!ObjectTable() || !args || args->Count() < 2) return;
    const bool on = SwitchedOn(this, args);
    for (cITSPerson *const person : Persons()) {
        if (person) person->SetPersonData(cTSPersonITS::kPersonData1D, on ? kDecays : kStays, 1);
    }
}

const char *cMotiveDecayCheat::GetName() { return "motiveDecay"; }

// DEVIATION(prose): 0x417240 the game's own text is another one.
const char *cMotiveDecayCheat::GetDescription() { return "[on|off] whether the motives of the Sims go down with time"; }

void cLockAspirationCheat::Execute(nGZCommandParser::cIArguments *args)
{
    if (!ObjectTable() || !args || args->Count() < 2) return;
    const bool on = SwitchedOn(this, args);
    for (cITSPerson *const person : Persons()) {
        if (person) person->SetPersonData(wantsim::kPersonAspirationFixed, on ? 1 : 0, 1);
    }
}

const char *cLockAspirationCheat::GetName() { return "lockAspiration"; }

// DEVIATION(prose): 0x417200 the game's own text is another one.
const char *cLockAspirationCheat::GetDescription() { return "[on|off] keeps the aspiration score of every Sim where it is"; }

// ---- PlumbBobToggle, forcetwins -------------------------------------------------------------------------------------

void cPlumbBobToggle::Execute(nGZCommandParser::cIArguments *)
{
    constexpr uint32_t kPlumbBobGuid = 0xf37e5ae0;
    if (!SimSystem()) return;
    // The object has a tree of this name that does it; the slot runs it.
    if (auto *const object = As<cITSObject>(ObjectTable()->FindObjectWithGuid(kPlumbBobGuid)))
        object->ReportAnimError("PlumbBobToggle - Cheat", false);
}

const char *cPlumbBobToggle::GetName() { return "PlumbBobToggle"; }

// DEVIATION(prose): 0x417250 the game's own text is another one.
const char *cPlumbBobToggle::GetDescription() { return "shows or hides the plumb bob"; }

void cForceTwins::Execute(nGZCommandParser::cIArguments *)
{
    if (!SimSystem()) return;
    auto *const selected = As<cITSPerson>(ObjectTable()->GetSelectedPerson());
    if (!selected) return;
    cITSObject *const sim = selected->GetSimObject();
    sim->RunTreeByName(As<ifaces::TreeOwner>(sim->GetTreeOwner()), sim->GetObjectId(), "DEBUG - Force Twins", nullptr, 0, 0, 0);
}

const char *cForceTwins::GetName() { return "forcetwins"; }

// DEVIATION(prose): 0x4171f0 the game's own text is another one.
const char *cForceTwins::GetUnusedDescription() { return "the selected Sim, when pregnant, will have twins"; }

// ---- addNeighborToFamilyCheat ---------------------------------------------------------------------------------------

void cAddNeighborToFamily::Execute(nGZCommandParser::cIArguments *args)
{
    const char *const *const arg = args->PositionalExactly(1);
    gz::AnyBoolean on(static_cast<nGZCommandParser::cIBaseParser *>(GetParser())->EvalBool(*arg));
    ScopedRef settings{nullptr};
    AcquireSettingsService(&settings);
    const GZServiceString name("bAddNeighborToFamilyCheat");
    static_cast<cIGZPropertySetString *>(settings.mObject)->SetProperty(&name, &on);
    settings.ReleaseObject();
}

const char *cAddNeighborToFamily::GetName() { return "addNeighborToFamilyCheat"; }
const char *cAddNeighborToFamily::GetDescription() { return "Usage:  addNeighborToFamilyCheat <on|off>"; }

// ---- dumpObjectInstances --------------------------------------------------------------------------------------------

// Whatever wrote the list out was left out of the released game; asking for it has no effect.
void cDumpObjectInstancesCheat::Execute(nGZCommandParser::cIArguments *) { ObjectTable()->GetObjectList(); }

const char *cDumpObjectInstancesCheat::GetName() { return "dumpObjectInstances"; }

// DEVIATION(prose): 0x4171c0 the game's own text is another one.
const char *cDumpObjectInstancesCheat::GetDescription() { return "lists the objects that are there"; }
