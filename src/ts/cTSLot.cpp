#include "ts/cTSLot.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "ts/cITSPersistDBRecord.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

namespace {

constexpr uint32_t kUnknownIid = 0x00000001;
constexpr uint32_t kSerializableIid = 0xe4fda3d4;
constexpr uint32_t kMessageTarget2Iid = 0x452294aa;
constexpr uint32_t kPersistDBRecordIid = 0x3b2271c0;
constexpr uint32_t kPersonIid = 0x5a69d3d5;

constexpr uint32_t kObjectKindPerson = 2;
constexpr uint32_t kPersonDataVisitedFlag = 0x20;
constexpr uint32_t kSimGlobalHasDeckOrFlag = 0x16;
constexpr uint32_t kSimGlobalLotWidth = 0x17;
constexpr uint32_t kFamilyCountHumansAndPets = 3;

} // namespace

// ---- cTSLotStats ----

bool cTSLotStats::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != cITSLotStats::kIid) {
        return false;
    }
    // ORIGINAL-BUG: 0x49a129: out is not null-checked.
    *out = this;
    AddRef();
    return true;
}

// ---- cTSLot ----

cTSLot *__cdecl cTSLot::Create()
{
    return new cTSLot();
}

cTSLot::cTSLot()
{
    mMessageIds.insert(kMsgObjectAdded);
    mMessageIds.insert(kMsgObjectCreated);
    mMessageIds.insert(kMsgObjectRemoved);
    mMessageIds.insert(kMsgWorldChanged);
}

bool cTSLot::QueryInterface(uint32_t riid, void **out)
{
    if (riid == kMessageTarget2Iid) {
        // ORIGINAL-BUG: 0x49a0e8: out is not null-checked.
        *out = static_cast<cIGZMessageTarget2 *>(this);
        AddRef();
        return true;
    }
    if (riid == kUnknownIid || riid == cITSLot::kIid || riid == kSerializableIid) {
        // ORIGINAL-BUG: 0x49a0cf: out is not null-checked.
        *out = static_cast<cITSLot *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSLot::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSLot::Write(ifaces::cIGZOStream *stream)
{
    // ORIGINAL-BUG: 0x49a331: stream is not null-checked.
    auto *metadata = new cRZVariant(kVersion);
    stream->SetMetadata(metadata);
    stream->SetUint32(kCLSID);
    stream->SetUint32(kVersion);
    stream->SetUint32(0);
    stream->SetGZStr(&mName);
    return stream->GetError() == 0;
}

bool cTSLot::Read(ifaces::cIGZIStream *stream)
{
    // ORIGINAL-BUG: 0x49a166: stream is not null-checked.
    uint32_t classId = 0;
    uint32_t version = 0;
    uint32_t reserved = 0;
    stream->GetUint32(&classId);
    stream->GetUint32(&version);
    stream->GetUint32(&reserved);

    auto *metadata = new cRZVariant(version);
    stream->SetMetadata(metadata);

    if (version >= 0x3f && classId == kCLSID) {
        stream->GetGZStr(&mName);
    } else if (version >= 0x13) {
        cRZAutoRefCount<cITSPersistDBRecord> record;
        if (stream->QueryInterface(kPersistDBRecordIid, record.AsPPVoid())) {
            record->GetPaddedCString(&mName);
        }
    }

    if (version >= 0x26 && version <= 0x47) {
        int32_t discarded = 0;
        for (int i = 0; i < 12; ++i) {
            stream->GetSint32(&discarded);
        }
    }

    return stream->GetError() == 0;
}

bool cTSLot::Init()
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

bool cTSLot::Shutdown()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

void cTSLot::SetName(const cIGZString &name)
{
    mName.Copy(name);
}

bool cTSLot::GetLotStats(cITSLotStats **out)
{
    cITSLotStats *stats = new cTSLotStats();
    stats->AddRef();
    stats->SetUnidentified14(0);
    stats->SetUnidentified10(0);
    stats->SetUnidentified08(0);

    // ORIGINAL-BUG: 0x499fee: GetWorldDB() is not null-checked.
    auto *world = static_cast<nTSWorld::cIWorldDB *>(GetWorldDB());
    stats->SetLevelCount(static_cast<uint32_t>(world->GetLevelCount()));

    const int32_t width = world->GetWidth();
    uint32_t sizeClass = 2;
    if (width < 40) {
        sizeClass = 0;
    } else if (width < 50) {
        sizeClass = 1;
    }
    stats->SetSizeClass(sizeClass);

    // ORIGINAL-BUG: 0x49a02b / 0x49a033 / 0x49a04b: TSGlobals(), GetObjectTable(), and GetGameStateController() are
    // not null-checked.
    cITSGlobals *globals = TSGlobals();
    globals->GetObjectTable()->AccumulateLotStats(stats);
    // 0x49a03b: intentional side-effect call matching original (return value discarded).
    (void)globals->GetFamilyManager();

    ifaces::cITSFamily *family = globals->GetGameStateController()->GetActiveFamily();
    stats->SetMemberCount(family != nullptr ? family->CountMembers(kFamilyCountHumansAndPets) : 0);

    // ORIGINAL-BUG: 0x49a06a / 0x49a07f: out is not null-checked.
    *out = stats;
    return true;
}

void cTSLot::UpdateLotMetrics()
{
    // ORIGINAL-BUG: 0x499b5f / 0x499b6d / 0x499bb9 / 0x499c0a: TSGlobals(), GetObjectTable(),
    // GetGameStateController(), and GetSimulator() are not null-checked.
    cITSGlobals *globals = TSGlobals();

    int32_t furnishedValue = 0;
    int32_t unfurnishedValue = 0;
    uint8_t hasFlagA = 0;
    uint8_t hasFlagB = 0;
    uint8_t hasFlagC = 0;
    uint8_t hasFlagD = 0;
    globals->GetObjectTable()->ComputeLotObjectMetrics(&furnishedValue, &unfurnishedValue, &hasFlagA, &hasFlagB,
                                                       &hasFlagC, &hasFlagD);

    const int32_t archValue = worldlot::ComputeArchitectureValue();
    const bool hasArch = worldlot::HasLotArchitecture();
    const int32_t hasDeckOrFlag = (hasArch || hasFlagD != 0) ? 1 : 0;

    ifaces::cITSGameStateController *gsc = globals->GetGameStateController();
    if (ifaces::cITSFamily *family = gsc->GetCurrentFamily()) {
        if (!gsc->IsLotFlagsLocked()) {
            family->SetFlagBit0(hasFlagA);
            family->SetFlagBit1(hasFlagB);
            family->SetFlagBit3(hasFlagC);
        }
    }

    auto *sim = static_cast<ifaces::cTSSimulator *>(globals->GetSimulator());
    sim->SetValueA8(furnishedValue);
    sim->SetValueA4(unfurnishedValue);
    sim->SetValueAC(archValue);

    if (auto *lotInfo = static_cast<ifaces::cITSLotInfo *>(gsc->GetNeighborhoodSubInfo())) {
        int32_t rect[4] = {};
        lotInfo->GetInnerBounds(rect);
        const int32_t dy = static_cast<int32_t>(static_cast<float>(rect[3] - rect[1]) * 10.0f);
        const int32_t dx = static_cast<int32_t>(static_cast<float>(rect[2] - rect[0]) * 10.0f);
        const int32_t landValue = worldlot::ComputeLandValue(dx, dy);
        sim->SetValueA0(landValue);
    }

    // ORIGINAL-BUG: 0x499cd3: CachedWorldDB() is not null-checked.
    nTSWorld::cIWorldDB *world = worldsvc::CachedWorldDB();
    const uint16_t widthU16 = static_cast<uint16_t>(static_cast<int32_t>(world->GetWidthF()));
    sim->SetGlobal(kSimGlobalLotWidth, static_cast<int32_t>(widthU16));
    sim->SetGlobal(kSimGlobalHasDeckOrFlag, hasDeckOrFlag);
}

bool cTSLot::DoMessage(void *message)
{
    // 0x499d1d: TSGlobals() is called before the null check of message.
    cITSGlobals *globals = TSGlobals();
    if (message == nullptr) {
        return false;
    }

    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid())) {
        return false;
    }

    switch (stdMsg->GetType()) {
    case kMsgObjectAdded:
    case kMsgObjectRemoved:
    case kMsgWorldChanged:
        UpdateLotMetrics();
        return true;

    case kMsgObjectCreated: {
        // ORIGINAL-BUG: 0x499d8f / 0x499d9e: TSGlobals() and GetObjectTable() are not null-checked.
        ifaces::GscObjectTable *objects = globals->GetObjectTable();
        const int32_t objectId = static_cast<int32_t>(stdMsg->GetData1());
        if (auto *obj = static_cast<ifaces::cTSObject *>(objects->FindObject(objectId))) {
            if (obj->ObjectKind() == kObjectKindPerson) {
                cRZAutoRefCount<cIGZUnknown> personRef;
                if (obj->QueryInterface(kPersonIid, personRef.AsPPVoid())) {
                    auto *person = As<ifaces::cITSPerson>(personRef.Get());
                    if (person->GetPersonData(kPersonDataVisitedFlag, 1) == 0) {
                        person->SetPersonData(kPersonDataVisitedFlag, 1, 1);
                    }
                }
                // ORIGINAL-BUG: 0x499e0b: GetNeighborhood() is not null-checked.
                As<ifaces::cITSNeighborhood>(globals->GetNeighborhood())->RefreshLotFlags();
            }
        }
        return true;
    }

    default:
        return false;
    }
}
