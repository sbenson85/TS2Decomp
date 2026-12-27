#pragma once
// What lies on and around the lot, as far as lot_geometry knows it: the simulation's objects and the neighbourhood.
// Neither is loaded. Each answers what the lot's geometry asks; any other call stops the program and names itself.
//
//  - ObjectTable       cEdithObjectModule, the simulation's objects. The saved world keeps the ids of the objects on
//                      each tile; with no simulation, no id finds an object
//  - Simulator         cTSSimulator (not reimplemented): the time of day, which the lighting asks
//  - NeighborhoodInfo  the neighbourhood's record (cTSNeighborhoodInfo: its description's format is still the image's)
//  - Neighborhood      cTSNeighborhood (it still calls the original): its record and the one lot
#include "gz/cIGZString.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSSimulator.h"
#include "lot_geometry_catalog.h"
#include "rz/cRZString.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"

#include <cstdint>
#include <cstdlib>
#include <string>

namespace lotstandins {

using lotcatalog::Unasked;

class ObjectTable : public ifaces::GscObjectTable {
public:
    void *FindObject(int32_t) override { return nullptr; }
    ifaces::cTSObject *GetObjectById(int32_t) override { return nullptr; }
    ifaces::cITSPerson *GetSelectedPerson() override { return nullptr; }

    void vf1_GscObjectTable() override {} // the globals' reference counts it up and down
    void vf2_GscObjectTable() override {}
    bool StepLoadObjects(void *, uint8_t *) override { return Unasked("object table", "StepLoadObjects"); }
    void SetObjectsLoaded(uint8_t) override { Unasked("object table", "SetObjectsLoaded"); }
    void RunPostLoadPass(uint32_t) override { Unasked("object table", "RunPostLoadPass"); }
    int16_t CreateObject(void *, uint32_t, uint32_t, uint32_t) override
    {
        return Unasked("object table", "CreateObject");
    }
    void DeleteObject(uint32_t) override { Unasked("object table", "DeleteObject"); }
    void DeleteObjectDeferred(uint32_t, uint8_t) override { Unasked("object table", "DeleteObjectDeferred"); }
    void FlushPendingDeletes() override { Unasked("object table", "FlushPendingDeletes"); }
    void *GetObjectList() override { return Unasked("object table", "GetObjectList"); }
    void *GetAllObjectsVector() override { return Unasked("object table", "GetAllObjectsVector"); }
    void *GetObjectsOfDefinition(ifaces::NbrPersonData *) override
    {
        return Unasked("object table", "GetObjectsOfDefinition");
    }
    ifaces::cTSObject *FindObjectWithGuid(uint32_t) override { return Unasked("object table", "FindObjectWithGuid"); }
    void *FindObjectByHandle(uint32_t) override { return Unasked("object table", "FindObjectByHandle"); }
    void *GetPersonsVector() override { return Unasked("object table", "GetPersonsVector"); }
    void *GetRoutingSlots() override { return Unasked("object table", "GetRoutingSlots"); }
    void RefreshEditorObjectsA(uint32_t, uint8_t, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("object table", "RefreshEditorObjectsA");
    }
    void RefreshEditorObjectsB(uint32_t, uint8_t, uint32_t, uint32_t, uint32_t) override
    {
        Unasked("object table", "RefreshEditorObjectsB");
    }
    void ReadObjectRef(ifaces::cIGZIStream *, void *) override { Unasked("object table", "ReadObjectRef"); }
    void WriteObjectRef(ifaces::cIGZOStream *, void *) override { Unasked("object table", "WriteObjectRef"); }
    void ComputeLotObjectMetrics(int32_t *, int32_t *, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override
    {
        Unasked("object table", "ComputeLotObjectMetrics");
    }
    void AccumulateLotStats(void *) override { Unasked("object table", "AccumulateLotStats"); }
    void NotifyObjectReset(int32_t, int32_t) override { Unasked("object table", "NotifyObjectReset"); }
    uint32_t NotifyObjectError(int32_t, uint32_t, uint32_t) override
    {
        return Unasked("object table", "NotifyObjectError");
    }
    uint32_t GetTileDirectionMask(uint8_t *, int32_t) override
    {
        return Unasked("object table", "GetTileDirectionMask");
    }
    ifaces::cITSObjectGroup *GetObjectGroup(uint32_t) override { return Unasked("object table", "GetObjectGroup"); }
    void *GetObjectsOfFunction(uint32_t) override { return Unasked("object table", "GetObjectsOfFunction"); }
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_GscObjectTable() override { Unasked("object table", "slot " #slot); }
    LOT_UNASKED(0)
    LOT_UNASKED(3)
    LOT_UNASKED(4)
    LOT_UNASKED(5)
    LOT_UNASKED(6)
    LOT_UNASKED(9)
    LOT_UNASKED(11)
    LOT_UNASKED(12)
    LOT_UNASKED(13)
    LOT_UNASKED(14)
    LOT_UNASKED(15)
    void RequestObjectDelete(uint32_t) override { Unasked("object table", "RequestObjectDelete"); }
    LOT_UNASKED(20)
    LOT_UNASKED(22)
    LOT_UNASKED(23)
    LOT_UNASKED(24)
    bool TickEnded(bool) override { return Unasked("object table", "TickEnded"); }
    void NewMinute() override { Unasked("object table", "NewMinute"); }
    void NewHour() override { Unasked("object table", "NewHour"); }
    void NewDay() override { Unasked("object table", "NewDay"); }
    void BeginFrame() override { Unasked("object table", "BeginFrame"); }
    bool AnyoneAwake() override { return Unasked("object table", "AnyoneAwake"); }
    LOT_UNASKED(37)
    LOT_UNASKED(38)
    void SetSelectedPerson(void *) override { Unasked("object table", "SetSelectedPerson"); }
    LOT_UNASKED(41)
    int32_t GetObjectCount() override { return Unasked("object table", "GetObjectCount"); }
    void *GetPersonVector() override { return Unasked("object table", "GetPersonVector"); }
    LOT_UNASKED(47)
    LOT_UNASKED(48)
    LOT_UNASKED(49)
    void TryQueuedActionsWith(ifaces::cTSObject *) override { Unasked("object table", "TryQueuedActionsWith"); }
    LOT_UNASKED(51)
    LOT_UNASKED(53)
    void BroadcastTreeEvent(void *, uint32_t, uint32_t, uint32_t, uint32_t) override { Unasked("object table", "BroadcastTreeEvent"); }
    LOT_UNASKED(56)
    LOT_UNASKED(58)
    LOT_UNASKED(59)
    LOT_UNASKED(60)
    LOT_UNASKED(63)
    LOT_UNASKED(64)
    LOT_UNASKED(67)
    LOT_UNASKED(68)
    LOT_UNASKED(69)
    LOT_UNASKED(70)
    void ResetObjectAndNotify(int32_t) override { Unasked("object table", "ResetObjectAndNotify"); }
    int32_t UnidentifiedSlot73(int32_t) override { return Unasked("object table", "UnidentifiedSlot73"); }
    bool TestObjectFlag(int32_t, uint32_t) override { return Unasked("object table", "TestObjectFlag"); }
    void *GetRunEntry(void *) override { return Unasked("object table", "GetRunEntry"); }
    LOT_UNASKED(77)
    void RunOperation(void *, void *, void *, uint32_t) override { Unasked("object table", "RunOperation"); }
    LOT_UNASKED(79)
    LOT_UNASKED(80)
    LOT_UNASKED(81)
    LOT_UNASKED(84)
    LOT_UNASKED(85)
#undef LOT_UNASKED
    uint8_t RunObjectTreeByName(int32_t, char *, void *, uint32_t) override
    {
        return Unasked("object table", "RunObjectTreeByName");
    }
    int32_t StoreObjectRecords(uint32_t, uint32_t, void *, uint32_t) override
    {
        return Unasked("object table", "StoreObjectRecords");
    }
    int16_t LoadObjectFromRecords(int32_t, uint32_t, void *, uint16_t *) override
    {
        return Unasked("object table", "LoadObjectFromRecords");
    }
    uint8_t ReadObjectRecordIds(int32_t, void *, uint32_t, void *) override
    {
        return Unasked("object table", "ReadObjectRecordIds");
    }
    uint8_t DeleteObjectRecords(uint32_t, uint32_t, void *) override
    {
        return Unasked("object table", "DeleteObjectRecords");
    }
};

// The clock of a lot that has just been opened and is paused, at the day's first light set ("day").
class Simulator final : public ifaces::cTSSimulator {
public:
    int16_t GetGlobal(int32_t index) override
    {
        if (index != kTimeOfDay) Unasked("simulator", "GetGlobal of another global");
        return kDay;
    }
    int32_t GetSimulationTicks() override { return 0; }
    bool IsPaused() override { return true; }
    int32_t GetGameSpeed() override { return 1; } // stand-in value: no clock runs here

    void vf1_cTSSimulator() override {} // the globals' reference counts it up and down
    void vf2_cTSSimulator() override {}
    void ResetForNewLot() override { Unasked("simulator", "ResetForNewLot"); }
    void SetPaused(uint32_t) override { Unasked("simulator", "SetPaused"); }
    void SetGlobal(uint32_t, int32_t) override { Unasked("simulator", "SetGlobal"); }
    void SetLotMode(uint32_t) override { Unasked("simulator", "SetLotMode"); }
    void SetActiveFamilyFunds(int32_t) override { Unasked("simulator", "SetActiveFamilyFunds"); }
    void SetValueA4(int32_t) override { Unasked("simulator", "SetValueA4"); }
    void SetValueA8(int32_t) override { Unasked("simulator", "SetValueA8"); }
    int32_t GetValueA4() override { return Unasked("simulator", "GetValueA4"); }
    int32_t GetValueA8() override { return Unasked("simulator", "GetValueA8"); }
    int32_t GetValueAC() override { return Unasked("simulator", "GetValueAC"); }
    void SetValueAC(int32_t) override { Unasked("simulator", "SetValueAC"); }
    int32_t GetValueA0() override { return Unasked("simulator", "GetValueA0"); }
    void SetValueA0(int32_t) override { Unasked("simulator", "SetValueA0"); }
    int32_t GetLotValue(bool) override { return Unasked("simulator", "GetLotValue"); }
    void ResetSimulationState() override { Unasked("simulator", "ResetSimulationState"); }
    uint16_t NextLinkId() override { return Unasked("simulator", "NextLinkId"); }
    void SetClockState(uint32_t) override { Unasked("simulator", "SetClockState"); }
    uint32_t GetClockState() override { return Unasked("simulator", "GetClockState"); }
    void AdvanceCounters(int32_t) override { Unasked("simulator", "AdvanceCounters"); }
    void ResetTime(uint32_t) override { Unasked("simulator", "ResetTime"); }
    void SetDateTime(uint32_t, uint32_t, int32_t, int32_t, int32_t, int32_t) override
    {
        Unasked("simulator", "SetDateTime");
    }
#define LOT_UNASKED(slot)                                                                                              \
    void vf##slot##_cTSSimulator() override { Unasked("simulator", "slot " #slot); }
    LOT_UNASKED(0)
    LOT_UNASKED(3)
    LOT_UNASKED(4)
    LOT_UNASKED(5)
    LOT_UNASKED(6)
    LOT_UNASKED(7)
    LOT_UNASKED(8)
    LOT_UNASKED(10)
    LOT_UNASKED(11)
    LOT_UNASKED(12)
    uint8_t GetTickFlags() override { return Unasked("simulator", "GetTickFlags"); }
    LOT_UNASKED(17)
    LOT_UNASKED(19)
    void SetGameSpeed(int32_t, int32_t) override { Unasked("simulator", "SetGameSpeed"); }
    LOT_UNASKED(22)
    LOT_UNASKED(23)
    LOT_UNASKED(27)
    LOT_UNASKED(28)
    int32_t GetActiveFamilyFunds() override { return Unasked("simulator", "GetActiveFamilyFunds"); }
    LOT_UNASKED(35)
    void AdjustActiveFamilyFunds(uint32_t, int32_t) override { Unasked("simulator", "AdjustActiveFamilyFunds"); }
    LOT_UNASKED(45)
    LOT_UNASKED(46)
    LOT_UNASKED(47)
    LOT_UNASKED(48)
    LOT_UNASKED(51)
#undef LOT_UNASKED

private:
    static constexpr int32_t kTimeOfDay = 4;
    static constexpr int16_t kDay = 0;
};

// A main neighbourhood, so the lot is lit as one at home, not as one on holiday.
class NeighborhoodInfo final : public cITSNeighborhoodInfo {
public:
    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != cTSNeighborhoodInfo::kInterfaceId) return false;
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    uint32_t GetKind() override { return kMainNeighborhood; }
    bool IsKind567() override { return false; } // the holiday kinds

    void SetName(const char *) override { Unasked("neighbourhood record", "SetName"); }
    cRZString *GetName() override { return Unasked("neighbourhood record", "GetName"); }
    void SetDescription(const char *) override { Unasked("neighbourhood record", "SetDescription"); }
    cRZString *GetDescription() override { return Unasked("neighbourhood record", "GetDescription"); }
    void SetFilePrefix(const char *) override { Unasked("neighbourhood record", "SetFilePrefix"); }
    cRZString *GetFilePrefix() override { return Unasked("neighbourhood record", "GetFilePrefix"); }
    void SetTextD(const char *) override { Unasked("neighbourhood record", "SetTextD"); }
    cRZString *GetTextD() override { return Unasked("neighbourhood record", "GetTextD"); }
    void SetNumber(int32_t) override { Unasked("neighbourhood record", "SetNumber"); }
    int32_t GetNumber() override { return Unasked("neighbourhood record", "GetNumber"); }
    void SetFlags(uint32_t, bool) override { Unasked("neighbourhood record", "SetFlags"); }
    bool HasFlags(uint32_t) override { return Unasked("neighbourhood record", "HasFlags"); }
    bool IsNumber(int32_t) override { return Unasked("neighbourhood record", "IsNumber"); }
    bool MatchesName(const char *) override { return Unasked("neighbourhood record", "MatchesName"); }
    void SetKind(uint32_t) override { Unasked("neighbourhood record", "SetKind"); }
    void SetFieldAC(uint32_t) override { Unasked("neighbourhood record", "SetFieldAC"); }
    uint32_t GetFieldAC() override { return Unasked("neighbourhood record", "GetFieldAC"); }
    void SetCategory(int32_t) override { Unasked("neighbourhood record", "SetCategory"); }
    int32_t GetCategory() override { return Unasked("neighbourhood record", "GetCategory"); }
    cIGZSerializable *AsSerializable() override { return Unasked("neighbourhood record", "AsSerializable"); }
    cIGZPersistResource *AsPersistResource() override { return Unasked("neighbourhood record", "AsPersistResource"); }
    void LoadTexts() override { Unasked("neighbourhood record", "LoadTexts"); }
    void Unload() override { Unasked("neighbourhood record", "Unload"); }
    bool StoreTexts() override { return Unasked("neighbourhood record", "StoreTexts"); }
    bool GetRecord(void **) override { return Unasked("neighbourhood record", "GetRecord"); }
    int32_t GetSlotValue(uint32_t) override { return Unasked("neighbourhood record", "GetSlotValue"); }
    void SetSlotValue(uint32_t, uint32_t) override { Unasked("neighbourhood record", "SetSlotValue"); }
    bool IsCategory13WithFlag4() override { return Unasked("neighbourhood record", "IsCategory13WithFlag4"); }
    bool IsCategory16WithFlag4() override { return Unasked("neighbourhood record", "IsCategory16WithFlag4"); }

private:
    static constexpr uint32_t kMainNeighborhood = 1;
};

class Neighborhood final : public cITSNeighborhood {
public:
    explicit Neighborhood(cITSNeighborhoodInfo *info) : mInfo(info) {}

    void SetLot(int32_t number, void *lotInfo)
    {
        mLotNumber = number;
        mLotInfo = lotInfo;
    }

    bool QueryInterface(uint32_t iid, void **out) override
    {
        if (iid != 1 && iid != kIid) return false;
        *out = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void *GetOwner() override { return mInfo; }
    float GetTerrainCellSize() override { return 10.0f; } // stand-in value: the original's constant (0x47a4a0)
    void *GetLot(int32_t number) override { return number == mLotNumber ? mLotInfo : nullptr; }

    bool Write(ifaces::cIGZOStream *) override { return Unasked("neighbourhood", "Write"); }
    bool Read(ifaces::cIGZIStream *) override { return Unasked("neighbourhood", "Read"); }
    uint32_t GetGZCLSID() override { return Unasked("neighbourhood", "GetGZCLSID"); }
    uint8_t Initialize(void *) override { return Unasked("neighbourhood", "Initialize"); }
    uint8_t Shutdown() override { return Unasked("neighbourhood", "Shutdown"); }
    uint8_t Save() override { return Unasked("neighbourhood", "Save"); }
    uint8_t GetFlag0() override { return Unasked("neighbourhood", "GetFlag0"); }
    void SetFlag0() override { Unasked("neighbourhood", "SetFlag0"); }
    void *GetDelegate() override { return Unasked("neighbourhood", "GetDelegate"); }
    void SetDelegate(void *) override { Unasked("neighbourhood", "SetDelegate"); }
    void *GetSecondOwner() override { return Unasked("neighbourhood", "GetSecondOwner"); }
    void SetSecondOwner(void *) override { Unasked("neighbourhood", "SetSecondOwner"); }
    cIGZPersistResource *GetPersistResource() override { return Unasked("neighbourhood", "GetPersistResource"); }
    void RunLotResetCommands(void *, void *, void *) override { Unasked("neighbourhood", "RunLotResetCommands"); }
    uint8_t LoadLots() override { return Unasked("neighbourhood", "LoadLots"); }
    void ResetLots() override { Unasked("neighbourhood", "ResetLots"); }
    uint8_t SaveLots() override { return Unasked("neighbourhood", "SaveLots"); }
    uint8_t RemoveLotReferences(int32_t) override { return Unasked("neighbourhood", "RemoveLotReferences"); }
    uint8_t SaveLot(void *) override { return Unasked("neighbourhood", "SaveLot"); }
    uint16_t GetCodeWord(int32_t) override { return Unasked("neighbourhood", "GetCodeWord"); }
    void SetCodeWord(int32_t, uint16_t) override { Unasked("neighbourhood", "SetCodeWord"); }
    void RefreshLotFlags() override { Unasked("neighbourhood", "RefreshLotFlags"); }
    void RemoveListedObjects(void *) override { Unasked("neighbourhood", "RemoveListedObjects"); }
    void CopyNeighborToPerson(ifaces::cITSPerson *) override { Unasked("neighbourhood", "CopyNeighborToPerson"); }
    void CopyPersonToNeighbor(ifaces::cITSPerson *) override { Unasked("neighbourhood", "CopyPersonToNeighbor"); }
    uint8_t GetSyncTableEntry(int32_t, uint16_t *, uint16_t *) override
    {
        return Unasked("neighbourhood", "GetSyncTableEntry");
    }
    uint32_t GetSyncTableCount() override { return Unasked("neighbourhood", "GetSyncTableCount"); }
    uint32_t GetGlobalWord() override { return Unasked("neighbourhood", "GetGlobalWord"); }
    float GetGlobalFloatB() override { return Unasked("neighbourhood", "GetGlobalFloatB"); }
    float GetGlobalFloatA() override { return Unasked("neighbourhood", "GetGlobalFloatA"); }
    void ValidateInventories() override { Unasked("neighbourhood", "ValidateInventories"); }
    void *GetStateHelperOrDelegated() override { return Unasked("neighbourhood", "GetStateHelperOrDelegated"); }
    ifaces::cITSInventory *GetLotInventory(int32_t) override { return Unasked("neighbourhood", "GetLotInventory"); }
    ifaces::cITSInventory *GetFamilyInventory(uint32_t) override
    {
        return Unasked("neighbourhood", "GetFamilyInventory");
    }
    ifaces::cITSInventory *GetSimInventory(uint32_t) override { return Unasked("neighbourhood", "GetSimInventory"); }
    void ClearMemberMap1() override { Unasked("neighbourhood", "ClearMemberMap1"); }
    void ClearMemberMap2() override { Unasked("neighbourhood", "ClearMemberMap2"); }
    void ClearMemberMap3() override { Unasked("neighbourhood", "ClearMemberMap3"); }
    void NotifyMembers(uint32_t) override { Unasked("neighbourhood", "NotifyMembers"); }
    void **MemberMap1Begin(void **) override { return Unasked("neighbourhood", "MemberMap1Begin"); }
    void **MemberMap1End(void **) override { return Unasked("neighbourhood", "MemberMap1End"); }
    void **MemberMap2Begin(void **) override { return Unasked("neighbourhood", "MemberMap2Begin"); }
    void **MemberMap2End(void **) override { return Unasked("neighbourhood", "MemberMap2End"); }
    void **MemberMap3Begin(void **) override { return Unasked("neighbourhood", "MemberMap3Begin"); }
    void **MemberMap3End(void **) override { return Unasked("neighbourhood", "MemberMap3End"); }
    void SetSize(uint32_t, uint32_t) override { Unasked("neighbourhood", "SetSize"); }
    uint32_t GetWidth() override { return Unasked("neighbourhood", "GetWidth"); }
    uint32_t GetHeight() override { return Unasked("neighbourhood", "GetHeight"); }
    void *RewindLots() override { return Unasked("neighbourhood", "RewindLots"); }
    void *NextLot() override { return Unasked("neighbourhood", "NextLot"); }
    ifaces::cITSLotInfo *FindLotByName(const cIGZString *) override
    {
        return Unasked("neighbourhood", "FindLotByName");
    }
    void *FindLotAt(int32_t, int32_t) override { return Unasked("neighbourhood", "FindLotAt"); }
    void *FindLotOverlapping(const int32_t *) override { return Unasked("neighbourhood", "FindLotOverlapping"); }
    void CollectLotsOverlapping(const int32_t *, LotRecordVector *) override
    {
        Unasked("neighbourhood", "CollectLotsOverlapping");
    }
    uint8_t AddLot(void *) override { return Unasked("neighbourhood", "AddLot"); }
    uint8_t RemoveLot(int32_t) override { return Unasked("neighbourhood", "RemoveLot"); }
    uint8_t RenameLot(ifaces::cITSLotInfo *, const cIGZString *) override
    {
        return Unasked("neighbourhood", "RenameLot");
    }
    std::string &SetNameText(const char *) override { Unasked("neighbourhood", "SetNameText"); std::abort(); }
    const char *GetNameText() override { return Unasked("neighbourhood", "GetNameText"); }
    void DebugDrawFamilyArches(void *) override { Unasked("neighbourhood", "DebugDrawFamilyArches"); }
    void UnregisterRenderIds() override { Unasked("neighbourhood", "UnregisterRenderIds"); }
    int32_t NextFreeLotNumber() override { return Unasked("neighbourhood", "NextFreeLotNumber"); }
    uint8_t FormatNumber(cRZString *, uint32_t, void *) override { return Unasked("neighbourhood", "FormatNumber"); }
    uint8_t FormatNumberOf(cRZString *, void *, void *) override { return Unasked("neighbourhood", "FormatNumberOf"); }
    uint8_t GetFlagByte() override { return Unasked("neighbourhood", "GetFlagByte"); }
    void SetFlagByte(uint8_t) override { Unasked("neighbourhood", "SetFlagByte"); }
    void *GetStringTable() override { return Unasked("neighbourhood", "GetStringTable"); }
    int32_t AdjustCounter(int32_t) override { return Unasked("neighbourhood", "AdjustCounter"); }
    uint8_t LookupEntryText(int32_t, void *) override { return Unasked("neighbourhood", "LookupEntryText"); }
    uint8_t GetLotValue(int32_t, int32_t *, uint8_t *, uint8_t *, uint8_t) override
    {
        return Unasked("neighbourhood", "GetLotValue");
    }

private:
    static constexpr uint32_t kIid = 0x7aa51c46;

    cITSNeighborhoodInfo *mInfo;
    void *mLotInfo = nullptr;
    int32_t mLotNumber = 0;
};

} // namespace lotstandins
