// The user interface's cheats (ToolbarCheats.h): their registration, the switches, the picture's effects and the ones for
// the object catalog and the texts. Built for size, as the original is.
#include "ui/ToolbarCheats.h"

#include "app/cTSWinCheatConsole.h" // AcquireCheatSystem
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"     // GetCachedPersistResourceManager
#include "sg/cTSSGSystemHelpers.h" // RegisterCheatIfTestingEnabled
#include "simantics/cTSBehavior.h"
#include "ts/cITSCheatSystem.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSConfigurationChangeManager.h"
#include "ts/cTSCustomContentSupportProducts.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSTreeConstants.h"
#include "ts/NeighborQueries.h"
#include "ui/RewardProducts.h"
#include "ui/ToolbarCheatsInternal.h"

#include <iterator>

using nGZCommandParser::cIArguments;
using namespace toolbarcheats;

// ---- setQuarterTilePlacement, showHeadlines -------------------------------------------------------------------------

void cToggleQuarterTile::Execute(cIArguments *args)
{
    constexpr const char *kProperty = "quarterTilePlacementEnabled";
    uint32_t count = 0;
    const char *const *const words = args->Positional(&count, 1, 1);
    if (count != 1) return;
    Settings settings;
    const cRZString state(words[0]);
    if (state.IsEqual("on", false))
        settings.Set(kProperty, true);
    else if (state.IsEqual("off", false))
        settings.Set(kProperty, false);
}

const char *cToggleQuarterTile::GetName() { return "setQuarterTilePlacement"; }

// DEVIATION(prose): 0x76ed81 the game's own text is another one.
const char *cToggleQuarterTile::GetDescription() { return "[on|off] lets objects be placed at quarters of a tile"; }

void cShowHeadlinesCheat::Execute(cIArguments *args)
{
    if (args->Count() <= 1) return;
    const bool on = EvalBool(*this, args->Argument(1));
    Settings settings;
    if (settings) settings.Set("ShowHeadlines", on);
    cITSUIServiceManager *const ui = GetUIServiceManager();
    if (!ui) return;
    if (auto *const notifications = static_cast<cITSUINotificationService *>(ui->GetService0()))
        notifications->SetNotificationsVisible(on);
}

const char *cShowHeadlinesCheat::GetName() { return "showHeadlines"; }

// DEVIATION(prose): 0x76ed4d the game's own text is another one.
const char *cShowHeadlinesCheat::GetDescription()
{
    return "[on|off] shows the balloons above the Sims' heads and the notifications";
}

// ---- aging, disablePuppyKittenAging, bugJarTimeDecay ----------------------------------------------------------------

namespace {

// Reads the cheat's argument and has the simulation set `flag` to it; whoever records the cheats used is told its name.
void SwitchSimulationFlag(cCheatCommand &cheat, cIArguments *args, void (cITSSimSystem::*flag)(uint8_t))
{
    constexpr uint32_t kCheatUsed = 0xcded7b51;
    if (args->Count() <= 1) return;
    const Settings settings;
    if (!settings) return;
    const bool on = EvalBool(cheat, args->Argument(1));
    auto *const simulation = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (!simulation) return;
    (simulation->*flag)(on);
    const Message message = toolbar::NewMessage(kCheatUsed);
    message->SetString(new cRZString(cheat.GetName()));
    Post(message);
}

} // namespace

void cAgingCheat::Execute(cIArguments *args) { SwitchSimulationFlag(*this, args, &cITSSimSystem::SetFlagA9); }
const char *cAgingCheat::GetName() { return "aging"; }
// DEVIATION(prose): 0x76ecd9 the game's own text is another one.
const char *cAgingCheat::GetDescription() { return "[on|off] whether the Sims grow older"; }

void cDisablePuppyKittenAgingCheat::Execute(cIArguments *args)
{
    SwitchSimulationFlag(*this, args, &cITSSimSystem::SetFlagAA);
}
const char *cDisablePuppyKittenAgingCheat::GetName() { return "disablePuppyKittenAging"; }
// DEVIATION(prose): 0x76ed15 the game's own text is another one.
const char *cDisablePuppyKittenAgingCheat::GetDescription() { return "[on|off] keeps puppies and kittens young"; }

void cBugJarTimeDecayCheat::Execute(cIArguments *args)
{
    SwitchSimulationFlag(*this, args, &cITSSimSystem::SetFlagF4);
}
const char *cBugJarTimeDecayCheat::GetName() { return "bugJarTimeDecay"; }
// DEVIATION(prose): 0x76ece5 the game's own text is another one.
const char *cBugJarTimeDecayCheat::GetDescription() { return "[on|off] whether insects in a jar die with time"; }

// ---- bloom, vignette, filmGrain, letterBox --------------------------------------------------------------------------

void __cdecl toolbarcheats::Clamp(float *value, float low, float high)
{
    if (*value < low) *value = low;
    if (*value > high) *value = high;
}

namespace {

// The effects of the picture; null outside a game.
class CameraEffects {
public:
    CameraEffects() { mGlobals.AcquireFromService(); }
    ~CameraEffects() { mGlobals.ReleaseObject(); }
    CameraEffects(const CameraEffects &) = delete;
    CameraEffects &operator=(const CameraEffects &) = delete;

    cITSConfigurationChangeManager *Get() const
    {
        auto *const globals = static_cast<cITSGlobals *>(mGlobals.mObject);
        return globals ? static_cast<cITSConfigurationChangeManager *>(globals->GetConfigurationChangeManager()) : nullptr;
    }

private:
    ScopedRef mGlobals;
};

// Reads as many numbers as `values` holds, each brought between 0 and `most`. False with another number of arguments.
template <uint32_t kCount> bool ReadAmounts(cCheatCommand &cheat, cIArguments *args, float (&values)[kCount], float most)
{
    if (args->PositionalCount() != kCount) return false;
    const char *const *const words = args->PositionalExactly(kCount);
    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(cheat.mParser);
    for (uint32_t i = 0; i < kCount; ++i) values[i] = parser->EvalFloat(words[i]);
    for (float &value : values) Clamp(&value, 0.0f, most);
    return true;
}

} // namespace

void cBloomCheat::Execute(cIArguments *args)
{
    float amounts[4]; // red, green, blue, how much
    if (!ReadAmounts(*this, args, amounts, 1.0f)) return;
    const CameraEffects effects;
    if (auto *const camera = effects.Get()) camera->SetBloomParams(amounts[0], amounts[1], amounts[2], amounts[3]);
}
const char *cBloomCheat::GetName() { return "bloom"; }
// DEVIATION(prose): 0x76ecdf the game's own text is another one.
const char *cBloomCheat::GetDescription()
{
    return "[R G B X] makes bright places glow in the given color; X is how much. All from 0 to 1. Needs "
           "'boolProp enablePostProcessing true'.";
}

void cVignetteCheat::Execute(cIArguments *args)
{
    float amounts[3]; // where, how much
    if (!ReadAmounts(*this, args, amounts, 1.0f)) return;
    const CameraEffects effects;
    if (auto *const camera = effects.Get()) camera->SetVignetteParams(amounts[0], amounts[1], amounts[2]);
}
const char *cVignetteCheat::GetName() { return "vignette"; }
// DEVIATION(prose): 0x76ed8d the game's own text is another one.
const char *cVignetteCheat::GetDescription()
{
    return "[centerX centerY X] blurs the picture away from the point (0,0 is its upper left corner, 1,1 its lower right "
           "one); X is how much, from 0 to 1. Needs 'boolProp enablePostProcessing true'.";
}

void cFilmGrainCheat::Execute(cIArguments *args)
{
    float amount[1];
    if (!ReadAmounts(*this, args, amount, 1.0f)) return;
    const CameraEffects effects;
    if (auto *const camera = effects.Get()) camera->SetFilmGrainParam(amount[0]);
}
const char *cFilmGrainCheat::GetName() { return "filmGrain"; }
// DEVIATION(prose): 0x76ed21 the game's own text is another one.
const char *cFilmGrainCheat::GetDescription()
{
    return "[X] makes the picture grainy; X is how much, from 0 to 1. Needs 'boolProp enablePostProcessing true'.";
}

void cLetterboxCheat::Execute(cIArguments *args)
{
    constexpr float kMostLetterbox = 0.4f;
    float amount[1];
    if (!ReadAmounts(*this, args, amount, kMostLetterbox)) return;
    const CameraEffects effects;
    if (auto *const camera = effects.Get()) camera->SetLetterboxParam(amount[0]);
}
const char *cLetterboxCheat::GetName() { return "letterBox"; }
// DEVIATION(prose): 0x76ed3b the game's own text is another one.
const char *cLetterboxCheat::GetDescription()
{
    return "[X] puts black bars above and below the picture; X is their height, from 0 to 0.4. Needs "
           "'boolProp enablePostProcessing true'.";
}

// ---- unlockCareerRewards --------------------------------------------------------------------------------------------

bool __cdecl toolbarcheats::MoveCareerRewardToken(cITSProduct *product, bool giveBack)
{
    const cRZAutoRefCount<cIObjectProduct> object = ObjectProductOf(product);
    return object && ::MoveCareerRewardToken(object->GetSelector(), giveBack);
}

void cUnlockCareerRewardsCheat::Execute(cIArguments *)
{
    cITSCatalog *const catalog = TSGlobals() ? TSGlobals()->GetCatalog() : nullptr;
    if (!catalog) return;
    const auto count = static_cast<int32_t>(catalog->GetObjectCount());
    for (int32_t i = 0; i < count; ++i) {
        auto *const object = static_cast<cIObjectProduct *>(catalog->GetObjectAt(i));
        // cIContentProduct is the same face of the product as cITSProduct.
        auto *const product = As<cITSProduct>(static_cast<cIContentProduct *>(object));
        if (IsCareerReward(product) && !IsCareerRewardUnlocked(product)) toolbarcheats::MoveCareerRewardToken(product, true);
    }
}

const char *cUnlockCareerRewardsCheat::GetName() { return "unlockCareerRewards"; }

// DEVIATION(prose): 0x76ed87 the game's own text is another one.
const char *cUnlockCareerRewardsCheat::GetDescription()
{
    return "gives the selected sim the rewards of every career";
}

// ---- integrationVersion, dumpNPCCount -------------------------------------------------------------------------------

void cIntegrationVersionCheat::Execute(cIArguments *)
{
    const toolbar::TableText marker(0x9a, 0x14);
    Log(0x17ed, "IntegrationVersion", 4, "%s\n", marker.ToChar());
}

const char *cIntegrationVersionCheat::GetName() { return "integrationVersion"; }

// DEVIATION(prose): 0x76ed33 the game's own text is another one.
const char *cIntegrationVersionCheat::GetHelp(uint32_t) { return "logs which state of the translations this build has"; }

void cDumpNPCCountCheat::Execute(cIArguments *)
{
    constexpr uint32_t kFamilyData = 0x3d, kNPCTypeData = 0x9b; // person data
    constexpr int16_t kNPCFamily = 0x7fff;
    constexpr int32_t kTypes = 100;
    constexpr uint32_t kConstantsType = 0x5452434e, kNPCNames = 0x132;

    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    if (!neighbors) return;
    int16_t counts[kTypes] = {};
    cITSNeighbor *last = nullptr;
    for (int16_t id = neighbors->NextNeighborId(0, 0); id != 0; id = neighbors->NextNeighborId(id, 0)) {
        auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->GetNeighbor(id, 0));
        last = neighbor;
        int16_t family = 0, type = 0;
        if (auto *const person = As<cITSPerson>(PersonOfNeighbor(neighbor))) {
            family = static_cast<int16_t>(person->GetPersonData(kFamilyData, 1));
            type = static_cast<int16_t>(person->GetPersonData(kNPCTypeData, 1));
        } else if (neighbor) {
            family = static_cast<int16_t>(neighbor->GetAttribute(kFamilyData));
            type = static_cast<int16_t>(neighbor->GetAttribute(kNPCTypeData));
        }
        // ORIGINAL-BUG: a type past the array is counted outside it; ours leaves it out.
        if (family == kNPCFamily && type > 0 && type < kTypes) ++counts[type];
    }

    // The names of the types are meant to come from a table of the Sims' semi-globals.
    // ORIGINAL-BUG: where that table is there, each name is looked up and nothing is logged. It is read from the last
    // neighbor, unchecked: without any neighbor the game crashes; ours logs nothing.
    if (!last) return;
    cRZAutoRefCount<cITSTreeConstants> names;
    const cRZAutoRefCount<cITSBehavior> behavior(static_cast<cITSObjectSelector *>(last->GetPersonData())->GetBehavior());
    static_cast<cITSSimSystem *>(GetCachedSingletonC())
        ->GetObjectResource(behavior.Get(), kConstantsType, kNPCNames, cITSTreeConstants::kIid, names.AsPPVoid());
    if (names) return;
    for (int32_t type = 0; type < kTypes; ++type) {
        if (counts[type] != 0) Log(0x1c80, "NPC Count", 4, " NPC ID: %d -- Count = %d\n", type, counts[type]);
    }
}

const char *cDumpNPCCountCheat::GetName() { return "dumpNPCCount"; }

// DEVIATION(prose): 0x76ed1b the game's own text is another one.
const char *cDumpNPCCountCheat::GetDescription() { return "logs how many neighbors there are of each NPC type"; }

// ---- textDebugging --------------------------------------------------------------------------------------------------

// The dialogs' and the object texts of the group, when they are loaded or can be.
void cTextDebuggingCheat::SwitchStringSets(uint32_t group, bool on)
{
    constexpr uint32_t kStringSetType = 0x53545223; // STR#
    constexpr uint32_t kInstances[] = {0x12d, 0x12e};
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    StringSetRef strings;
    for (const uint32_t instance : kInstances) {
        const cGZPersistResourceKey key{kStringSetType, group, instance, 0};
        if (!static_cast<uint8_t>(resources->GetResource(key, cITSStringSet::kIid, strings.AsPPVoid(), 0, 0))) continue;
        strings->SetShowSource(on);
        mStringSets.insert(strings);
    }
}

void cTextDebuggingCheat::Execute(cIArguments *args)
{
    constexpr uint32_t kCommonGroup = 0x7fd46cd0;
    constexpr uint32_t kTreeTableType = 0x54544142; // TTAB
    if (args->Count() < 2) return;
    const bool on = EvalBool(*this, args->Argument(1));
    if (TSGlobals()->TextDebuggingEnabled() == on) return;
    TSGlobals()->SetTextDebuggingEnabled(on);
    mStringSets.clear();
    SwitchStringSets(kCommonGroup, on);

    // Every definition's tree table goes, so that the second pass reads it with the texts as they are now.
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    auto *const definitions = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
    const int32_t count = definitions->GetAllObjectCount();
    for (int32_t i = 0; i < count; ++i) {
        auto *const definition = static_cast<cITSObjectSelector *>(definitions->GetObjectAt(i));
        cITSBehavior *const behavior = definition->GetBehavior();
        SwitchStringSets(behavior->GetPrivateGroup(), on);
        SwitchStringSets(behavior->GetSemiGlobalGroup(), on);
        const auto table = static_cast<uint32_t>(static_cast<int16_t>(definition->GetTreeTableId()));
        definition->SetTreeTable(nullptr);
        resources->ForgetResource({kTreeTableType, behavior->GetPrivateGroup(), table, 0});
        if (auto *const portal = static_cast<cITSObjectSelector *>(definitions->GetPortalAt(definition->GetPortalIndex()))) {
            portal->SetTreeTable(nullptr);
            resources->ForgetResource({kTreeTableType, behavior->GetSemiGlobalGroup(), table, 0});
        }
    }
    for (int32_t i = 0; i < count; ++i) {
        auto *const definition = static_cast<cITSObjectSelector *>(definitions->GetObjectAt(i));
        definition->GetTreeTable(true);
        if (auto *const portal = static_cast<cITSObjectSelector *>(definitions->GetPortalAt(definition->GetPortalIndex())))
            portal->GetTreeTable(true);
    }
}

cTextDebuggingCheat::cTextDebuggingCheat() = default;
cTextDebuggingCheat::~cTextDebuggingCheat() = default;

const char *cTextDebuggingCheat::GetName() { return "textDebugging"; }

// DEVIATION(prose): 0x76ed79 the game's own text is another one.
const char *cTextDebuggingCheat::GetHelp(uint32_t)
{
    return "[true/false] shows with each text of an object where it comes from";
}

// ---- registration ---------------------------------------------------------------------------------------------------

namespace {

void AddCheat(cCheatCommand *cheat)
{
    ScopedRef system{nullptr};
    appdebugger::AcquireCheatSystem(&system);
    if (system.mObject)
        static_cast<cITSCheatSystem *>(system.mObject)->AddCommand(cheat);
    else
        delete cheat; // without the system the original leaks it
    system.ReleaseObject();
}

} // namespace

void __cdecl toolbarcheats::RegisterCheats()
{
    nTSSG::RegisterCheatIfTestingEnabled(new cQuitCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cCreateNeighborhoodCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cDeleteNeighborhoodCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cInstallNeighborhoodCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cChangeNeighborhoodTypeCheat);
    AddCheat(new cChangeLotZoningCheat);
    AddCheat(new cDeleteAllCharactersCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cLoadLotCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cSimDNACheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cSimOutfitCheat);
    AddCheat(new cAgingCheat);
    AddCheat(new cDisablePuppyKittenAgingCheat);
    AddCheat(new cBloomCheat);
    AddCheat(new cVignetteCheat);
    AddCheat(new cFilmGrainCheat);
    AddCheat(new cLetterboxCheat);
    AddCheat(new cShowHeadlinesCheat);
    AddCheat(new cUnlockCareerRewardsCheat);
    AddCheat(new cIntegrationVersionCheat);
    AddCheat(new cTextDebuggingCheat);
    AddCheat(new cBugJarTimeDecayCheat);
    nTSSG::RegisterCheatIfTestingEnabled(new cInstallAllVacationNeighborhoodCheat);
    AddCheat(new cDumpNPCCountCheat);
    AddCheat(new cChangeLotClassificationCheat);
    AddCheat(new cPrintLotClassCheat);
    AddCheat(new cClearLotClassValueCheat);
    AddCheat(new cToggleQuarterTile);
}
