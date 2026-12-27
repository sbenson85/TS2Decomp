#include "sg/cTSSGSystemHelpers.h"

#include "app/AppInit.h"
#include "gz/CommandParser.h"
#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSPersistSystem.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSimOutfitData.h"
#include "ifaces/cTSObject.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"
#include "sg/SGUtilities.h"
#include "sg/SgSystemService.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimatable.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cICustomAnimTimer2.h"
#include "sg/cILightingManager.h"
#include "sg/cIPerson.h"
#include "sg/cObject.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemRefs.h"
#include "ts/cITSCheatSystem.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>
#include <string>

namespace nTSSG {
namespace {

struct Key16 {
    uint32_t type;
    uint32_t group;
    uint32_t instance;
    uint32_t resource;
};

constexpr uint32_t kCheatSystemServiceId = 0x2a4915eau;
constexpr uint32_t kCheatSystemIid = 0x4a490e00u;
constexpr uint32_t kSgSystemServiceId = 0x9a353ce8u;
constexpr uint32_t kSgSystemIid = 0xfa353cdbu;
constexpr uint32_t kWorldDbServiceId = 0x4a037ee3u;
constexpr uint32_t kWorldDbIid = 0x49ff7d6fu;
constexpr uint32_t kPersistServiceId = 0x056b906eu;
constexpr uint32_t kPersistIid = 0x9af5e924u;
constexpr uint32_t kModelClassId = 0xfa1c39f7u;
constexpr uint32_t kOutfitDataType = 0xac598eacu;
constexpr uint32_t kOutfitDataIid = 0xac598ea8u;

struct HeldServiceRef {
    ScopedRef ref{};

    HeldServiceRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *fw = RZFramework()) fw->GetSystemService(serviceId, iid, &ref.mObject);
    }
    ~HeldServiceRef() { ref.ReleaseObject(); }
    HeldServiceRef(const HeldServiceRef &) = delete;
    HeldServiceRef &operator=(const HeldServiceRef &) = delete;
};

struct ScopedAutoRef {
    RZAutoRef ref{nullptr};
    ~ScopedAutoRef() { ref.ReleaseObject(); }
    ScopedAutoRef() = default;
    ScopedAutoRef(const ScopedAutoRef &) = delete;
    ScopedAutoRef &operator=(const ScopedAutoRef &) = delete;
};

// ORIGINAL-BUG: leaks `cheat` if the cheat service is absent (matches 0x3a18b0).
void RegisterCheatDirect(nGZCommandParser::cICommand *cheat)
{
    const HeldServiceRef cheats(kCheatSystemServiceId, kCheatSystemIid);
    if (cheats.ref.mObject) static_cast<cITSCheatSystem *>(cheats.ref.mObject)->AddCommand(cheat);
}

cRZString ValueAfterColon(const char *arg)
{
    cRZString value(arg);
    const int32_t colon = value.Find(":", 0, true);
    cRZString tail;
    Sub(value).Mid(&tail, static_cast<uint32_t>(colon + 1), 0xffffffffu);
    value.mString.assign(tail.mString);
    return value;
}

} // namespace

void cDisplayAnimListCheat::Execute(nGZCommandParser::cIArguments *arguments)
{
    const int32_t count = arguments->Count();
    bool ticker = false;
    bool active = false;
    bool noEvents = true;
    int32_t flagCount = 0;
    for (int32_t i = 1; i < count; ++i) {
        if (std::string(arguments->Argument(i)) == "-ticker" || std::string(arguments->Argument(i)) == "-t") {
            ticker = true;
            ++flagCount;
        }
        if (std::string(arguments->Argument(i)) == "-active" || std::string(arguments->Argument(i)) == "-a") {
            active = true;
            ++flagCount;
        }
        if (std::string(arguments->Argument(i)) == "-events" || std::string(arguments->Argument(i)) == "-e") {
            noEvents = false;
            ++flagCount;
        }
    }
    const char *names = nullptr;
    if (flagCount + 1 < count) names = arguments->Argument(count - 1);
    if (ticker) {
        SetTraceNames(names, noEvents ? 1u : 0u);
        return;
    }
    if (active) {
        DumpSystemTracks(names);
        return;
    }
    DumpTrackRecords(names, noEvents);
}
const char *cDisplayAnimListCheat::GetName() { return "displayAnimList"; }
// DEVIATION(prose): 0x3a0690 our wording
const char *cDisplayAnimListCheat::GetDescription()
{
    return "lists the latest 400 animations of all objects or the ones named (details in Sims2CheatExtras.doc)";
}

void cStretchSkeletonCheat::Execute(nGZCommandParser::cIArguments *arguments)
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *const table = globals->GetObjectTable();
    if (!table) return;
    ifaces::cITSPerson *const person = table->GetSelectedPerson();
    if (!person) return;

    ScopedVirtualFace<cIPerson, cIEdithObjectAggregate> personComp;
    ifaces::cTSObject *const simObj = person->GetSimObject();
    if (!simObj->FindModelInterface(kModelClassId, cIPerson::kIid, &personComp.raw)) return;

    ScopedVirtualFace<nGZSceneDBAnim::cIChoreoQueue> queue;
    if (!static_cast<cIObject *>(personComp.Get())
             ->FindExtension(nGZSceneDBAnim::cIChoreoQueue::kIid, &queue.raw, nullptr))
        return;

    if (arguments->Count() >= 2) {
        auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
        const float raw = parser->EvalFloat(arguments->Argument(1));
        float clamped = (raw < 0.02f) ? 0.02f : raw;
        if (clamped > 50.0f) clamped = 50.0f;
        nGZSceneGraph::ScaleSkeleton(queue.Get(), clamped, 1);
    }
}
const char *cStretchSkeletonCheat::GetName() { return "stretchSkeleton"; }
// DEVIATION(prose): 0x3a06d0 our wording
const char *cStretchSkeletonCheat::GetDescription()
{
    return "[factor] scales the selected Sim's skeleton: 1.0 leaves it alone, less is shorter, more is taller.";
}

void cDisplayAnimBillboardCheat::Execute(nGZCommandParser::cIArguments *arguments)
{
    const char *const *const positional = arguments->PositionalExactly(2);
    uint8_t enabled = 0;
    if (_stricmp(positional[0], "on") == 0) {
        enabled = 1;
    } else if (_stricmp(positional[0], "off") == 0) {
        enabled = 0;
    } else {
        throw nGZCommandParser::cError("First argument to displayAnimBillboard cheat is not \"on\" or \"off\"!");
    }

    SetDumpNames(positional[1]);
    auto *const sg = static_cast<cITSSGSystem *>(
        CachedServiceGetter<ts2_rva_10cc458, kSgSystemServiceId, kSgSystemIid>());
    auto *const animMgr = static_cast<nGZSceneDBAnim::cIAnimManager *>(sg->GetAnimManager());
    if (!animMgr) return;

    const int32_t count = animMgr->QueueCount();
    for (int32_t i = 0; i < count; ++i) {
        nGZSceneDBAnim::cIChoreoQueue *const queue = animMgr->GetQueue(i);
        ScopedVirtualFace<cIAnimatable, cIEdithObjectAggregate> animatable;
        if (!queue || !queue->GetOwner()) continue;
        if (!queue->GetOwner()->QueryInterface(cIAnimatable::kIid, &animatable.raw)) continue;
        cIObject *const node = animatable.raw ? static_cast<cIObject *>(animatable.Get()) : nullptr;
        const char *const tag = nGZSceneGraph::GetNodeTag(node);
        if (tag && tag[0] != '\0' && DumpNameMatches(tag)) queue->SetBillboard(enabled);
    }
}
const char *cDisplayAnimBillboardCheat::GetName() { return "displayAnimBillboard"; }
// DEVIATION(prose): 0x3a0680 our wording
const char *cDisplayAnimBillboardCheat::GetDescription()
{
    return "<on|off> [object1] [object2]... Shows or hides a billboard naming what the given objects are animating.";
}

void cSlowMotionCheat::Execute(nGZCommandParser::cIArguments *arguments)
{
    if (!TSGlobals()) return;
    if (!CachedServiceGetter<ts2_rva_10cc458, kSgSystemServiceId, kSgSystemIid>()) return;

    auto *const sg = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const timer = static_cast<cICustomAnimTimer2 *>(sg->GetAnimTimer());
    if (!timer || arguments->Count() < 2) return;

    auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(GetParser());
    const uint32_t speed = parser->EvalUint(arguments->Argument(1));
    int32_t maxDelta = 1;
    switch (speed) {
    case 0: maxDelta = 200; break;
    case 1: maxDelta = 84; break;
    case 2: maxDelta = 42; break;
    case 3: maxDelta = 25; break;
    case 4: maxDelta = 12; break;
    case 5: maxDelta = 6; break;
    case 6: maxDelta = 3; break;
    case 7: maxDelta = 2; break;
    default: maxDelta = 1; break;
    }
    timer->SetMaxDelta(maxDelta);
}
const char *cSlowMotionCheat::GetName() { return "slowMotion"; }
// DEVIATION(prose): 0x3a06c0 our wording
const char *cSlowMotionCheat::GetDescription() { return "[0-8] how much to slow animation down; 0 is full speed"; }

void cSetSimOverrideCheat::Execute(nGZCommandParser::cIArguments *arguments)
{
    ScopedAutoRef persistRef;
    if (cIGZFrameWork *const fw = RZFramework())
        fw->GetSystemService(kPersistServiceId, kPersistIid, &persistRef.ref.mObject);

    ScopedVirtualFace<cIPerson, cIEdithObjectAggregate> personComp;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    ifaces::GscObjectTable *const table = globals->GetObjectTable();
    if (!table) return;
    ifaces::cITSPerson *const person = table->GetSelectedPerson();
    if (!person) return;

    person->GetSimObject()->FindModelInterface(kModelClassId, cIPerson::kIid, &personComp.raw);
    if (!personComp.raw || arguments->SwitchCount() != 3) return;

    const char *const rawCategory = arguments->Argument(1);
    if (!rawCategory) return;
    const cRZString categoryStr = ValueAfterColon(rawCategory);

    uint32_t categoryMask = 1u;
    uint32_t categoryEnum = 0u;
    if (categoryStr.CompareTo("swimwear", false) == 0) {
        categoryMask = 0x8u;
        categoryEnum = 2u;
    } else if (categoryStr.CompareTo("sleep", false) == 0) {
        categoryMask = 0x10u;
        categoryEnum = 5u;
    } else if (categoryStr.CompareTo("formal", false) == 0) {
        categoryMask = 0x20u;
        categoryEnum = 4u;
    } else if (categoryStr.CompareTo("undies", false) == 0) {
        categoryMask = 0x40u;
        categoryEnum = 11u;
    } else if (categoryStr.CompareTo("maternity", false) == 0) {
        categoryMask = 0x100u;
        categoryEnum = 8u;
    } else if (categoryStr.CompareTo("athletic", false) == 0) {
        categoryMask = 0x200u;
        categoryEnum = 3u;
    } else if (categoryStr.CompareTo("tryon", false) == 0) {
        categoryMask = 0x400u;
        categoryEnum = 6u;
    } else if (categoryStr.CompareTo("outerwear", false) == 0) {
        categoryMask = 0x1000u;
        categoryEnum = 13u;
    }

    const char *const rawOutfit = arguments->Argument(2);
    if (!rawOutfit) return;
    const cRZString outfitStr = ValueAfterColon(rawOutfit);

    uint32_t partMask = 1u;
    if (outfitStr.CompareTo("top", false) == 0)
        partMask = 4u;
    else if (outfitStr.CompareTo("bottom", false) == 0)
        partMask = 0x10u;
    else if (outfitStr.CompareTo("body", false) == 0)
        partMask = 8u;

    const char *const rawKey = arguments->Argument(3);
    if (!rawKey) return;
    cRZString keyStr = ValueAfterColon(rawKey);
    if (keyStr.Find(",", 0, true) == -1) return;

    cRZString typeStr;
    reinterpret_cast<cRZIniStringHelpers *>(&keyStr)->SplitOff(&typeStr, ",");
    if (keyStr.Find(",", 0, true) == -1) return;

    cRZString groupStr;
    reinterpret_cast<cRZIniStringHelpers *>(&keyStr)->SplitOff(&groupStr, ",");
    const cRZString instanceStr(keyStr, 0, 0xffffffffu);

    const uint32_t instance = StringKeyParser::ParseNumber(instanceStr.ToChar());
    const uint32_t group = StringKeyParser::ParseNumber(groupStr.ToChar());
    const uint32_t type = StringKeyParser::ParseNumber(typeStr.ToChar());
    Key16 overrideKey{type, group, instance, 0u};

    const uint32_t simGroup = static_cast<cITSObjectFileRef *>(person->GetSimObject()->GetObjectInfo()->GetFileRef())->GetGroup();
    const Key16 simOutfitKey{kOutfitDataType, simGroup, 1u, 0u};

    auto *const persist = static_cast<ifaces::cITSPersistSystem *>(persistRef.ref.mObject);
    void *outfitRaw = nullptr;
    persist->GetResource(reinterpret_cast<const ::Key16 *>(&simOutfitKey), kOutfitDataIid, &outfitRaw, 0, 0);
    if (auto *const outfitData = static_cast<ifaces::cITSSimOutfitData *>(outfitRaw)) {
        outfitData->SetOutfitOverride(partMask, categoryMask, &overrideKey);
        // cITSSimOutfitData and cIGZPersistResource share offset 0 on cTSSimOutfitData.
        persist->SaveResource(reinterpret_cast<ifaces::cIGZPersistResource *>(outfitData), nullptr);
        personComp.Get()->ChangeOutfit(categoryEnum, false, 0, 0, true);
        outfitData->Release();
    }
}
const char *cSetSimOverrideCheat::GetName() { return "setSimOutfitOverride"; }
const char *cSetSimOverrideCheat::GetDescription() { return "-category:<type> -outfit:<type> -key:<persist key>"; }

void cOverrideLotLightingState::Execute(nGZCommandParser::cIArguments *arguments)
{
    if (arguments->Count() != 2) return;
    cRZString fileName(arguments->Argument(1));
    if (fileName.Strlen() == 0) return;

    auto *const worldDb = static_cast<nTSWorld::cIWorldDB *>(
        CachedServiceGetter<ts2_rva_10cc45c, kWorldDbServiceId, kWorldDbIid>());
    if (!worldDb) return;

    worldDb->SetName(&fileName);
    auto *const sg = static_cast<cITSSGSystem *>(GetCachedStateService());
    auto *const lighting = static_cast<cILightingManager *>(sg->GetLightingManager());
    lighting->FindLightingFile(fileName.ToChar());
}
const char *cOverrideLotLightingState::GetName() { return "setLotLightingFile"; }
// DEVIATION(prose): 0x3a06a0 our wording
const char *cOverrideLotLightingState::GetDescription()
{
    return "[filename.txt] or [clear] layers a file from the lights folder over lighting.txt; clear removes it";
}

void __cdecl RegisterTSSGCheats()
{
    const HeldServiceRef initialCheats(kCheatSystemServiceId, kCheatSystemIid);
    RegisterCheatIfTestingEnabled(new cDisplayAnimListCheat());
    RegisterCheatDirect(new cStretchSkeletonCheat());
    RegisterCheatIfTestingEnabled(new cDisplayAnimBillboardCheat());
    RegisterCheatDirect(new cSlowMotionCheat());
    RegisterCheatIfTestingEnabled(new cSetSimOverrideCheat());
    RegisterCheatDirect(new cOverrideLotLightingState());
}

} // namespace nTSSG
