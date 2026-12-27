// cTSObject Slice 13b (lane 261220z): the object-error report dialog and error-log writer cluster:
//   slot 342 ShowErrorReport (0x52a670)
//   DumpLotObjects           (0x527a30)
//   DumpCurrentCheats        (0x527bf0)
//   DumpDataTables           (0x527e70)
//   DumpInteraction          (0x528170)
//   DumpInventories          (0x528370)
//   DumpInventory            (0x528510)
//   DumpObjectDetails        (0x528740)
//   FormatDataTableValue     (0xb62d80)
//
// Field map and conventions: src/ts/cTSObject.h. All object calls go through typed interfaces, matching the original's
// virtual dispatch order, refcount balance, allocator boundaries, and log formatting.
#include "ts/cTSObject.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSObjectSlot.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSWinPictureDialog.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/RZFileStreams.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeStack.h"
#include "simantics/cTSInteraction.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"

#include <cstdint>
#include <cstring>
#include <list>

namespace {

constexpr int32_t kPersonKind = 2;
constexpr uint32_t kPersonIid = 0x5a69d3d5u;
constexpr uint32_t kSettingsServiceId = 0x0ac1887eu;
constexpr uint32_t kPropertySetStringIid = 0x4bb0d269u;
constexpr uint32_t kPictureDialogClassId = 0x2797d85au;
constexpr uint32_t kPictureDialogIid = 0x2797d85au;
constexpr uint32_t kErrorReportMessageId = 0x0e0bb1c7u;
constexpr uint32_t kDebugTraceMessageId = 0x85u;
constexpr uint32_t kLogsDirOptionId = 0x4d4896bau;
constexpr uint32_t kGlobalStringsGroup = 0x7fe59fd0u;

constexpr uint16_t kGlobalVarNamesTable = 0x81u;
constexpr uint16_t kMotiveNamesTable = 0x86u;
constexpr uint16_t kObjectDataNamesTable = 0x8du;
constexpr uint16_t kPersonDataNamesTable = 0xc8u;
constexpr uint16_t kAttributeNamesTable = 0x100u;
constexpr uint16_t kArrayNamesTable = 0x118u;

constexpr int32_t kGlobalVarCount = 0x3c;
constexpr int32_t kPersonDataCount = 0xe7;
constexpr int32_t kMotiveCount = 0x10;
constexpr int32_t kObjectDataCount = 0x72;
constexpr int32_t kTempCount = 8;

constexpr uint32_t kSimGlobalLotId = 10u;
constexpr uint32_t kPersonDataNeighborId = 0x1fu;
constexpr uint32_t kPersonDataFamilyId = 0x3du;

constexpr uint32_t kFlagDeleting = 0x10000u;
constexpr uint32_t kFlagPendingDelete = 0x20000u;
constexpr uint32_t kSecondaryFlagMarkedForDelete = 1u;

constexpr uint32_t kKeyEscape = 0x1bu;
constexpr uint8_t kDialogBgComponent = 0xc0u;

constexpr int32_t kChoiceTrace = 0;
constexpr int32_t kChoiceReset = 1;
constexpr int32_t kChoiceDelete = 2;

// Original Legacy 1.18.0.187 build timestamp (__DATE__ "," __TIME__ in the original binary at 0xa0dd0a08).
constexpr const char kBuildTimestamp[] = "Apr  7 2025,11:36:47";

int32_t &ShowErrorReportDepth()
{
    return ts2_rva_10dacf8;
}

// RAII reference holder for ifaces::cTSObject (AddRef slot 1 / Release slot 2).
class HeldTSObject {
public:
    explicit HeldTSObject(ifaces::cTSObject *obj) : mObject(obj)
    {
        if (mObject) mObject->AddRef();
    }
    ~HeldTSObject()
    {
        if (mObject) mObject->Release();
    }
    HeldTSObject(const HeldTSObject &) = delete;
    HeldTSObject &operator=(const HeldTSObject &) = delete;

private:
    ifaces::cTSObject *mObject;
};

// RAII wrapper around hook-shaped cTSString (Construct / Destruct).
class ScopedTSString {
public:
    ScopedTSString(uint16_t table, uint16_t entry, uint32_t group, uint8_t loadFlags, uint32_t resourceType)
    {
        mString.Construct(table, entry, group, loadFlags, resourceType);
    }
    ~ScopedTSString() { mString.Destruct(); }
    ScopedTSString(const ScopedTSString &) = delete;
    ScopedTSString &operator=(const ScopedTSString &) = delete;

    const cIGZString *AsInterface() const { return mString.AsInterface(); }

private:
    union {
        cTSString mString;
    };
};

} // namespace

// 0xb62d80 (166 B, __fastcall adapter for __thiscall ret 4): formats a DataTableValue into `out` via Sprintf.
bool __fastcall cTSObject::FormatDataTableValue(const DataTableValue *value, void *, cIGZString *out)
{
    switch (value->GetKind()) {
    case DataTableValue::kFloat:
        out->Sprintf("%f", static_cast<double>(value->AsFloat()));
        return true;
    case DataTableValue::kInt:
    case DataTableValue::kUint:
        out->Sprintf("%d", value->AsInt());
        return true;
    case DataTableValue::kBool:
        out->Sprintf("%s", value->AsFlagByte() != 0 ? "true" : "false");
        return true;
    case DataTableValue::kString:
        out->Sprintf("%s", value->GetString());
        return true;
    default:
        return false;
    }
}

// 0x527e70 (763 B, __cdecl): dumps all tables and entries of `tables` to `stream`.
// 0x527e70 eax-ignored: callers in DumpObjectDetails (0x528740) ignore eax.
void __cdecl cTSObject::DumpDataTables(cITSDataTables *tables, cIGZOStream *stream)
{
    if (!tables) return;

    cITSDataTables::TableIds tableIds;
    tables->GetTableIds(&tableIds);
    for (int32_t tableId : tableIds) {
        cRZString tableName;
        tables->GetName(tableId, &tableName);
        stream->SetRZCharStr("Table: ");
        stream->SetRZCharStr(tableName.ToChar());
        stream->SetRZCharStr(" - ");
        stream->SetSint32(tableId);
        stream->SetRZCharStr("\n");

        const auto *const map = reinterpret_cast<const DataTableMap *>(tables->GetEntries(tableId));
        for (const auto &entry : *map) {
            cRZString keyText("<unknown>");
            cRZString valueText("<unknown>");
            FormatDataTableValue(&entry.first, nullptr, &keyText);
            FormatDataTableValue(&entry.second, nullptr, &valueText);
            stream->SetRZCharStr("\t");
            stream->SetRZCharStr(keyText.ToChar());
            stream->SetRZCharStr(" = ");
            stream->SetRZCharStr(valueText.ToChar());
            stream->SetRZCharStr("\n");
        }
    }
}

// 0x528170 (508 B, __cdecl): dumps one interaction's identifying fields to `stream`.
// 0x528170 eax-ignored: callers in DumpObjectDetails (0x528740) ignore eax.
void __cdecl cTSObject::DumpInteraction(cITSInteraction *interaction, cIGZOStream *stream)
{
    cIGZString *const nameIface = interaction->GetName();
    const uint32_t nameLen = nameIface->Strlen();
    const char *const nameData = nameIface->Data();
    cRZString nameCopy(nameData, nameLen);

    stream->SetRZCharStr("Name\t");
    stream->SetRZCharStr(nameCopy.ToChar());
    stream->SetRZCharStr("\n");

    stream->SetRZCharStr("Index\t");
    stream->SetSint32(interaction->GetInteractionIndex());
    stream->SetRZCharStr("\n");

    stream->SetRZCharStr("TreeID\t");
    stream->SetSint16(interaction->GetActionTreeId());
    stream->SetRZCharStr("\n");

    const int16_t initiatingObject = interaction->GetExtraObjectId();
    stream->SetRZCharStr("Initiating Object\t");
    stream->SetSint16(initiatingObject);
    stream->SetRZCharStr("\n");

    const int16_t currentIconObject = interaction->GetGroupObjectId();
    stream->SetRZCharStr("Current Icon Object\t");
    stream->SetSint16(currentIconObject);
    stream->SetRZCharStr("\n");

    uint32_t iconGuid = 0;
    uint32_t iconTableIndex = 0;
    interaction->GetParameters(&iconGuid, &iconTableIndex);
    stream->SetRZCharStr("Icon Table Index\t");
    stream->SetSint32(static_cast<int32_t>(iconTableIndex));
    stream->SetRZCharStr("\n");
    stream->SetRZCharStr("Icon GUID\t");
    stream->SetSint32(static_cast<int32_t>(iconGuid));
    stream->SetRZCharStr("\n\n");
}

// 0x528510 (555 B, __cdecl): dumps counted entries and singular tokens of `inventory` to `stream`.
// 0x528510 eax-ignored: callers in DumpInventories (0x528370) ignore eax.
void __cdecl cTSObject::DumpInventory(cITSInventory *inventory, cIGZOStream *stream)
{
    if (!inventory) return;

    stream->SetRZCharStr("\nCounted Tokens");
    const cITSInventory::Iterator entriesEnd = inventory->EntriesEnd();
    const cITSInventory::Iterator entriesBegin = inventory->EntriesBegin();
    for (cITSInventory::Iterator it = entriesBegin; it != entriesEnd; ++it) {
        cITSInventoryToken *const token = it->Get();
        stream->SetRZCharStr("\nToken GUID ");
        stream->SetSint32(static_cast<int32_t>(token->GetGuid()));
        stream->SetRZCharStr("\n");

        cITSInventoryToken *const tokenFlags = it->Get();
        stream->SetRZCharStr("Token Flags ");
        stream->SetSint16(static_cast<int16_t>(tokenFlags->GetFlags()));
        stream->SetRZCharStr("\n");

        const int32_t propCount = static_cast<int16_t>(it->Get()->GetPropertyCount());
        for (int32_t i = 0; i < propCount; ++i) {
            if (i == 0) {
                stream->SetRZCharStr("Token Count : ");
            } else if (i == 1) {
                stream->SetRZCharStr("Token Category : ");
            } else {
                stream->SetRZCharStr("Token Property ");
                stream->SetSint32(i);
                stream->SetRZCharStr(": ");
            }
            const uint16_t prop = it->Get()->GetProperty(static_cast<int16_t>(i));
            stream->SetSint16(static_cast<int16_t>(prop));
            stream->SetRZCharStr("\n");
        }
    }

    stream->SetRZCharStr("\nSingular Tokens");
    const cITSInventory::Iterator tokensEnd = inventory->TokensEnd();
    const cITSInventory::Iterator tokensBegin = inventory->TokensBegin();
    for (cITSInventory::Iterator it = tokensBegin; it != tokensEnd; ++it) {
        cITSInventoryToken *const token = it->Get();
        stream->SetRZCharStr("\nToken GUID ");
        stream->SetSint32(static_cast<int32_t>(token->GetGuid()));
        stream->SetRZCharStr("\n");

        cITSInventoryToken *const tokenFlags = it->Get();
        stream->SetRZCharStr("Token Flags ");
        stream->SetSint16(static_cast<int16_t>(tokenFlags->GetFlags()));
        stream->SetRZCharStr("\n");

        const int32_t propCount = static_cast<int16_t>(it->Get()->GetPropertyCount());
        for (int32_t i = 0; i < propCount; ++i) {
            stream->SetRZCharStr("Token Property ");
            stream->SetSint32(i);
            stream->SetRZCharStr(": ");
            const uint16_t prop = it->Get()->GetProperty(static_cast<int16_t>(i));
            stream->SetSint16(static_cast<int16_t>(prop));
            stream->SetRZCharStr("\n");
        }
    }
}

// 0x528370 (404 B, __cdecl): dumps global, lot, and (for kind-2 persons) family and personal inventories.
// 0x528370 eax-ignored: callers in DumpLotObjects (0x527a30) and ShowErrorReport (0x52a670) ignore eax.
void __cdecl cTSObject::DumpInventories(ifaces::cTSObject *object, cIGZOStream *stream)
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const neighborhood = globals->GetNeighborhood();
    cRZAutoRefCount<cIGZUnknown> simulatorRef(static_cast<cIGZUnknown *>(globals->GetSimulator()));

    stream->SetRZCharStr("\nGlobal Inventory\n");
    DumpInventory(static_cast<cITSInventory *>(neighborhood->GetStateHelperOrDelegated()), stream);

    stream->SetRZCharStr("\nLot Inventory\n");
    const uint16_t lotId =
        static_cast<uint16_t>(As<ifaces::cTSSimulator>(simulatorRef.Get())->GetGlobal(kSimGlobalLotId));
    DumpInventory(reinterpret_cast<cITSInventory *>(neighborhood->GetLotInventory(lotId)), stream);

    if (object->ObjectKind() == kPersonKind) {
        cRZAutoRefCount<cIGZUnknown> personRef;
        if (object->QueryInterface(kPersonIid, personRef.AsPPVoid()) != 0) {
            auto *const person = As<ifaces::cITSPerson>(personRef.Get());
            stream->SetRZCharStr("\nFamily Inventory\n");
            const uint16_t familyId = person->GetPersonData(kPersonDataFamilyId, 1);
            DumpInventory(reinterpret_cast<cITSInventory *>(neighborhood->GetFamilyInventory(familyId)), stream);

            stream->SetRZCharStr("\nPersonal Inventory for Person ");
            stream->SetRZCharStr(object->GetName());
            stream->SetRZCharStr("\n");
            const uint16_t neighborId = person->GetPersonData(kPersonDataNeighborId, 1);
            DumpInventory(reinterpret_cast<cITSInventory *>(neighborhood->GetSimInventory(neighborId)), stream);
        }
    }
}

// 0x528740 (2,463 B, __cdecl): dumps full object/person state, attributes, arrays, temps, and data tables.
// 0x528740 eax-ignored: callers in DumpLotObjects (0x527a30), ShowErrorReport (0x52a670), and cTSPerson ignore eax.
void __cdecl cTSObject::DumpObjectDetails(ifaces::cTSObject *object, cIGZOStream *stream)
{
    if (object->ObjectKind() == kPersonKind) {
        cRZAutoRefCount<cIGZUnknown> personRef;
        if (object->QueryInterface(kPersonIid, personRef.AsPPVoid()) != 0) {
            auto *const person = As<ifaces::cITSPerson>(personRef.Get());
            const char *const personName = object->GetName();
            stream->SetRZCharStr("Interaction details for Person\t");
            stream->SetRZCharStr(personName);
            stream->SetRZCharStr("\n");

            auto *const currentInteraction = reinterpret_cast<cITSInteraction *>(person->GetCurrentInteraction());
            stream->SetRZCharStr("Current Interaction\n");
            DumpInteraction(currentInteraction, stream);

            for (int32_t i = 0; i < person->GetPendingCount(); ++i) {
                DumpInteraction(reinterpret_cast<cITSInteraction *>(person->GetPendingAt(static_cast<uint32_t>(i))),
                                stream);
            }

            if (auto *const nestedInteraction =
                    reinterpret_cast<cITSInteraction *>(person->GetSelectedInteraction())) {
                stream->SetRZCharStr("Current Nested Interaction\n");
                DumpInteraction(nestedInteraction, stream);
                for (int32_t i = 0; i < person->GetActionQueueCount(); ++i) {
                    DumpInteraction(reinterpret_cast<cITSInteraction *>(person->GetActionAt(static_cast<uint32_t>(i))),
                                    stream);
                }
            }

            const char *const personNameForData = object->GetName();
            stream->SetRZCharStr("\nPerson Data for Person ");
            stream->SetRZCharStr(personNameForData);
            stream->SetRZCharStr("\n");
            for (int32_t i = 0; i < kPersonDataCount; ++i) {
                const ScopedTSString label(kPersonDataNamesTable, static_cast<uint16_t>(i + 1), kGlobalStringsGroup, 1,
                                           cTSString::kStringTableType);
                stream->SetSint32(i);
                stream->SetRZCharStr(", ");
                stream->SetGZStr(label.AsInterface());
                stream->SetRZCharStr(" = ");
                const uint16_t value = person->GetPersonData(static_cast<uint32_t>(i), 1);
                stream->SetSint16(static_cast<int16_t>(value));
                stream->SetRZCharStr("\n");
            }

            stream->SetRZCharStr("\nMotives:\n");
            for (int32_t i = 0; i < kMotiveCount; ++i) {
                const ScopedTSString label(kMotiveNamesTable, static_cast<uint16_t>(i + 1), kGlobalStringsGroup, 1,
                                           cTSString::kStringTableType);
                const float motive = person->GetMotive(static_cast<uint32_t>(i));
                stream->SetSint32(i);
                stream->SetRZCharStr(", ");
                stream->SetGZStr(label.AsInterface());
                stream->SetRZCharStr(" = ");
                stream->SetFloat32(motive);
                stream->SetRZCharStr("\n");
            }
        }
    }

    bool printedContainedHeader = false;
    for (int32_t i = 0; i < static_cast<int32_t>(object->GetSlotCount()); ++i) {
        auto *const slot = As<ifaces::cITSObjectSlot>(object->GetSlot(i));
        if (slot != nullptr && slot->GetOccupantId() != 0) {
            if (!printedContainedHeader) {
                stream->SetRZCharStr("\nContained Objects:\n");
                printedContainedHeader = true;
            }
            const int16_t occupantId = slot->GetOccupantId();
            stream->SetRZCharStr("  Slot ");
            stream->SetSint32(i);
            stream->SetRZCharStr(" contains object ");
            stream->SetSint16(occupantId);
            stream->SetRZCharStr("\n");
        }
    }

    stream->SetRZCharStr("\nData:\n");
    for (int32_t i = 0; i < kObjectDataCount; ++i) {
        const uint16_t index = static_cast<uint16_t>(i);
        const ScopedTSString label(kObjectDataNamesTable, static_cast<uint16_t>(index + 1), kGlobalStringsGroup, 1,
                                   cTSString::kStringTableType);
        stream->SetSint32(i);
        stream->SetRZCharStr(", ");
        stream->SetGZStr(label.AsInterface());
        stream->SetRZCharStr(" = ");
        const uint16_t value = object->GetAttribute(index);
        stream->SetSint16(static_cast<int16_t>(value));
        stream->SetRZCharStr("\n");
    }

    stream->SetRZCharStr("\nAttributes:\n");
    for (int32_t i = 0; i < object->GetOwnerWordCount(); ++i) {
        const uint16_t index = static_cast<uint16_t>(i);
        auto *const fileRef = static_cast<cITSObjectFileRef *>(object->GetSourceFileRef());
        const uint32_t group = fileRef->GetGroup();
        const ScopedTSString label(kAttributeNamesTable, static_cast<uint16_t>(index + 1), group, 1,
                                   cTSString::kStringTableType);
        const int16_t value = object->GetOwnerWord(index);
        stream->SetSint32(i);
        stream->SetRZCharStr(", ");
        stream->SetGZStr(label.AsInterface());
        stream->SetRZCharStr(" = ");
        stream->SetSint16(value);
        stream->SetRZCharStr("\n");
    }

    if (object->GetObjectInfo() != nullptr) {
        auto *const selector = reinterpret_cast<cITSObjectSelector *>(object->GetObjectInfo());
        if (selector->GetFileRef() != nullptr) {
            stream->SetRZCharStr("\nSemi Global Attributes:\n");
            for (int32_t i = 0; i < object->GetOwner2WordCount(); ++i) {
                const uint16_t index = static_cast<uint16_t>(i);
                auto *const sgSelector = reinterpret_cast<cITSObjectSelector *>(object->GetObjectInfo());
                cITSObjectFileRef *const sgFileRef = sgSelector->GetFileRef();
                const uint32_t group = sgFileRef->GetGroup();
                const ScopedTSString label(kAttributeNamesTable, static_cast<uint16_t>(index + 1), group, 1,
                                           cTSString::kStringTableType);
                stream->SetSint32(i);
                const int16_t value = object->GetOwner2Word(index);
                stream->SetRZCharStr(", ");
                stream->SetGZStr(label.AsInterface());
                stream->SetRZCharStr(" = ");
                stream->SetSint16(value);
                stream->SetRZCharStr("\n");
            }
        }
    }

    stream->SetRZCharStr("\nArrays:\n");
    for (int32_t i = 0; i < static_cast<int16_t>(object->GetCinematicTargetCount()); ++i) {
        const int16_t arrayIndex = static_cast<int16_t>(i);
        const int32_t arraySize = object->GetObjectArraySize(arrayIndex);
        {
            auto *const fileRef = static_cast<cITSObjectFileRef *>(object->GetSourceFileRef());
            const uint32_t group = fileRef->GetGroup();
            const ScopedTSString label(kArrayNamesTable, static_cast<uint16_t>(static_cast<uint16_t>(arrayIndex) + 1),
                                       group, 1, cTSString::kStringTableType);
            stream->SetSint32(i);
            stream->SetRZCharStr(", ");
            stream->SetGZStr(label.AsInterface());
            stream->SetRZCharStr(", num entries = ");
            stream->SetUint32(static_cast<uint32_t>(arraySize));
            stream->SetRZCharStr("\n");
        }
        for (uint32_t j = 0; j < static_cast<uint32_t>(arraySize); ++j) {
            const int16_t element = object->GetObjectArrayElement(arrayIndex, static_cast<int16_t>(j));
            stream->SetUint32(j);
            stream->SetRZCharStr(" = ");
            stream->SetSint16(element);
            stream->SetRZCharStr("\n");
        }
    }

    stream->SetRZCharStr("\nTemps:\n");
    for (int32_t i = 0; i < kTempCount; ++i) {
        const int16_t temp = object->GetArgument(static_cast<uint32_t>(i));
        stream->SetSint32(i);
        stream->SetRZCharStr(" = ");
        stream->SetSint16(temp);
        stream->SetRZCharStr("\n");
    }

    auto *const objectTables = static_cast<cITSDataTables *>(object->GetDataTables());
    stream->SetRZCharStr("Object Data Tables:\n");
    DumpDataTables(objectTables, stream);
    stream->SetRZCharStr("\n\n");

    if (object->ObjectKind() == kPersonKind) {
        cRZAutoRefCount<cIGZUnknown> personRef;
        if (object->QueryInterface(kPersonIid, personRef.AsPPVoid()) != 0) {
            auto *const person = As<ifaces::cITSPerson>(personRef.Get());
            auto *const neighborMgr = reinterpret_cast<cITSNeighborManager *>(TSGlobals()->GetNeighborManager());
            const int16_t neighborId = static_cast<int16_t>(person->GetPersonData(kPersonDataNeighborId, 1));
            if (auto *const neighbor = static_cast<cITSNeighbor *>(neighborMgr->GetNeighbor(neighborId, 1))) {
                cITSDataTables *const neighborTables = neighbor->GetRecord(1);
                stream->SetRZCharStr("Neighbor Data Tables:\n");
                DumpDataTables(neighborTables, stream);
                stream->SetRZCharStr("\n\n");
            }
        }
    }
}

// 0x527a30 (433 B, __cdecl): dumps all objects in the lot object table to `stream`.
// 0x527a30 eax-ignored: callers in ShowErrorReport (0x52a670), cDumpLotStateCheat, and cTSPerson ignore eax.
void __cdecl cTSObject::DumpLotObjects(cIGZOStream *stream, bool verbose)
{
    stream->SetRZCharStr("Lot Object Dump\n\n");
    ifaces::GscObjectTable *const objectTable = TSGlobals()->GetObjectTable();
    const auto *const objects = static_cast<const std::list<ifaces::cTSObject *> *>(objectTable->GetObjectList());
    for (ifaces::cTSObject *const obj : *objects) {
        auto *const selector = reinterpret_cast<cITSObjectSelector *>(obj->GetObjectInfo());
        stream->SetRZCharStr("Object Name : ");
        stream->SetRZCharStr(selector->GetNameText());
        stream->SetRZCharStr(" id : ");
        stream->SetSint16(static_cast<int16_t>(obj->GetObjectId()));

        if (obj->GetLinkedObject() != nullptr) {
            stream->SetRZCharStr("\tContained within object id\t");
            stream->SetUint16(static_cast<uint16_t>(obj->GetContainerId()));
            stream->SetRZCharStr("\tin slot\t");
            stream->SetSint16(obj->GetContainerSlot());
        }

        if (obj->TestFlags(kFlagPendingDelete) != 0 || obj->TestFlags(kFlagDeleting) != 0) {
            stream->SetRZCharStr("\tKilled");
        } else if (obj->TestSecondaryFlags(kSecondaryFlagMarkedForDelete) != 0) {
            stream->SetRZCharStr("\tMarked for delete when no longer in use");
        }

        const uint16_t room = obj->GetOwnerId();
        stream->SetRZCharStr("\tRoom: ");
        stream->SetSint16(static_cast<int16_t>(room));
        stream->SetRZCharStr("\n");

        if (verbose) {
            DumpObjectDetails(obj, stream);
            stream->SetRZCharStr("\n\n");
            stream->SetRZCharStr("Inventory contents:\n");
            DumpInventories(obj, stream);
            stream->SetRZCharStr("\n\n");
        }
    }
    stream->SetRZCharStr("\n");
}

// 0x527bf0 (638 B, __cdecl): dumps all properties in the settings/cheats property set to `stream`.
// 0x527bf0 eax-ignored: callers in ShowErrorReport (0x52a670) and cDumpLotStateCheat ignore eax.
void __cdecl cTSObject::DumpCurrentCheats(cIGZOStream *stream)
{
    GZServiceString key;
    cRZString line;
    stream->SetRZCharStr("\nDumping all current cheats\n");

    cRZAutoRefCount<cIGZPropertySetString> propSet;
    if (cIGZFrameWork *const framework = RZFramework()) {
        framework->GetSystemService(kSettingsServiceId, kPropertySetStringIid, propSet.AsPPVoid());
    }

    void *rawValue = nullptr;
    for (bool ok = propSet->GetFirst(&key, &rawValue); ok; ok = propSet->GetNext(&key, &rawValue)) {
        auto *const value = static_cast<cIGZAny *>(rawValue);
        const uint32_t type = value->GetType();
        switch (type) {
        case gzany::kTypeSint32:
        case gzany::kTypeUint32:
            line.Sprintf("%-20s = %d\n", key.c_str(), static_cast<const gz::AnySint32 *>(value)->mValue);
            break;
        case gzany::kTypeFloat32:
            line.Sprintf("%-20s = %g\n", key.c_str(),
                         static_cast<double>(static_cast<const gz::AnyFloat32 *>(value)->mValue));
            break;
        case gzany::kTypeBoolean:
            line.Sprintf("%-20s = %s\n", key.c_str(),
                         static_cast<const gz::AnyBoolean *>(value)->mValue != 0 ? "true" : "false");
            break;
        case gzany::kTypeString:
            line.Sprintf("%-20s = %s\n", key.c_str(),
                         static_cast<const gz::AnyString *>(value)->mString->ToChar());
            break;
        default:
            line.Sprintf("%-20s = UNKNOWN TYPE 0x%08x\n", key.c_str(), value->GetType());
            break;
        }
        stream->SetRZCharStr(line.ToChar());
    }
    stream->SetRZCharStr("\n");
}

// Slot 342, 0x52a670 (4,649 B, __thiscall, ret 4): writes the object error log, sends error notifications,
// displays the Object Error dialog (or applies -objecterror), and executes Trace/Cancel, Reset, or Delete.
uint8_t cTSObject::ShowErrorReport(uint32_t mode)
{
    if (ShowErrorReportDepth() != 0) return 0;

    auto *const self = As<ifaces::cTSObject>(this);
    const HeldTSObject heldSelf(self);
    ++ShowErrorReportDepth();

    cRZString errorText;
    self->GetTreeErrorText(&errorText);

    auto *const msgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    cRZAutoRefCount<cRZMessage2Standard> errorMsg(new cRZMessage2Standard());
    errorMsg->SetType(kErrorReportMessageId);
    errorMsg->SetVoid1(&errorText);
    errorMsg->SetVoid2(this);
    {
        cITSTreeStack *const stackForCount = As<cITSTreeSim>(static_cast<cEdithObject *>(this))->GetStack();
        cITSTreeStack *const stackForElem = As<cITSTreeSim>(static_cast<cEdithObject *>(this))->GetStack();
        const int32_t frameCount = stackForCount->Count();
        errorMsg->SetVoid3(stackForElem->GetAt(frameCount - 1));
    }
    msgServer->MessageSend(errorMsg.Get());

    cRZString dialogBody;
    {
        const int16_t objectId = static_cast<int16_t>(self->GetObjectId());
        const char *const objectName = self->GetName();
        dialogBody.Sprintf("An error occurred in object \"%s\" #%d, \n", objectName, static_cast<int32_t>(objectId));
    }

    cRZString neighborhoodPrefix("NbhdUnknown");
    auto *const gameState = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (gameState->GetNeighborhoodInfo() != nullptr) {
        auto *const nbhdInfo = reinterpret_cast<cITSNeighborhoodInfo *>(gameState->GetNeighborhoodInfo());
        neighborhoodPrefix.Copy(*nbhdInfo->GetFilePrefix());
    }

    cRZString logFileName;
    {
        auto *const simulator = As<ifaces::cTSSimulator>(mContext->GetSimulator());
        int32_t stamp = simulator->GetSimulationTicks();
        if (stamp == 0 && mServiceC.Get() != nullptr) {
            cRZRandom *const rng = As<cITSSimSystem>(mServiceC.Get())->GetRandom();
            stamp = rng->RandomSint32RangeUniform(1, 0x7fffffff);
        }
        logFileName.Sprintf("ObjectError_%s_t%d.txt", neighborhoodPrefix.ToChar(), stamp);
    }

    cRZString logPath;
    appinit::GetAppOptionText(kLogsDirOptionId, &logPath, 1, 0, -1);
    logPath.mString.append(logFileName.mString.c_str(), logFileName.mString.size());

    cRZOFStream logStream(logPath, 0, 0, 0, 0);
    if ((logStream.GetError() & 0xffu) == 0) {
        appbase::cRZVersion version;
        cRZString fileVersion;
        version.GetFileVersion(&fileVersion);

        cIGZOStream *const out = &logStream;
        out->SetRZCharStr("Build: ");
        out->SetGZStr(&fileVersion);
        out->SetRZCharStr("\nat ");
        out->SetRZCharStr(kBuildTimestamp);
        out->SetRZCharStr("\n\n");

        self->DumpTreeStack(out);

        out->SetRZCharStr("\n\nGlobal Simulator Variables\n");
        for (int32_t i = 0; i < kGlobalVarCount; ++i) {
            auto *const simulator = As<ifaces::cTSSimulator>(mContext->GetSimulator());
            const uint16_t index = static_cast<uint16_t>(i);
            const ScopedTSString varName(kGlobalVarNamesTable, static_cast<uint16_t>(index + 1), kGlobalStringsGroup, 1,
                                         cTSString::kStringTableType);
            const int16_t value = simulator->GetGlobal(index);
            out->SetGZStr(varName.AsInterface());
            out->SetRZCharStr(" = ");
            out->SetSint16(value);
            out->SetRZCharStr("\n");
        }

        out->SetRZCharStr("\n\n");
        out->SetRZCharStr("Other Simulator Details:\n");
        auto *const simSystem = As<cITSSimSystem>(mServiceC.Get());
        out->SetRZCharStr("All Menus On = ");
        out->SetRZCharStr(simSystem->GetFlag45() != 0 ? "true\n" : "false\n");
        const bool moveObjectsOn = As<cITSSimSystem>(mServiceC.Get())->GetFlag41() != 0;
        out->SetRZCharStr("Move Objects On = ");
        out->SetRZCharStr(moveObjectsOn ? "true\n" : "false\n");
        out->SetRZCharStr("\n\n");

        out->SetRZCharStr("My Object:\n");
        DumpObjectDetails(self, out);
        out->SetRZCharStr("\n\n");

        out->SetRZCharStr("Inventory contents:\n");
        DumpInventories(self, out);
        out->SetRZCharStr("\n\n");

        {
            cITSTreeStack *const stackForCount = As<cITSTreeSim>(static_cast<cEdithObject *>(this))->GetStack();
            cITSTreeStack *const stackForElem = As<cITSTreeSim>(static_cast<cEdithObject *>(this))->GetStack();
            cTSTreeStackElem *const topFrame = stackForElem->GetAt(stackForCount->Count() - 1);
            auto *const objectModule = As<ifaces::GscObjectTable>(self->GetObjectModule());
            const int16_t stackObjId = static_cast<int16_t>(topFrame->GetStackObjectId());
            if (auto *const stackObj = static_cast<ifaces::cTSObject *>(objectModule->FindObject(stackObjId))) {
                out->SetRZCharStr("Current Stack Object:\n");
                DumpObjectDetails(stackObj, out);
                out->SetRZCharStr("\n\n");
            }
        }

        DumpLotObjects(out, false);

        auto *const neighborMgr = reinterpret_cast<cITSNeighborManager *>(mContext->GetNeighborManager());
        neighborMgr->IgnoreRequest(out);

        DumpCurrentCheats(out);

        dialogBody.mString.append("Error: ", 7);
        const char *const errChars = errorText.ToChar();
        dialogBody.mString.append(errChars, std::strlen(errChars));
        dialogBody.mString.append("\n", 1);
        dialogBody.mString.append(" The stack trace is saved in \"", 30);
        dialogBody.mString.append(logPath.mString.c_str(), logPath.mString.size());
        dialogBody.mString.append("\".", 2);
    } else {
        dialogBody.mString.append(" The stack trace could not be saved.", 36);
    }

    cRZAutoRefCount<ifaces::cITSWinPictureDialog> dialog;
    if (mServiceC.Get() != nullptr) {
        {
            cRZAutoRefCount<ifaces::cITSWinPictureDialog> createdDialog;
            cIGZCOM *const com = GZCOM();
            if (com->GetClassObject(kPictureDialogClassId, kPictureDialogIid, createdDialog.AsPPVoid()) &&
                createdDialog.Get() != nullptr) {
                dialog.Assign(createdDialog.Get());
            }
        }

        if (dialog.Get() != nullptr && mServiceC.Get() != nullptr) {
            As<cITSSimSystem>(mServiceC.Get())->SetFlag164(1);

            auto *const winForColor = static_cast<cIGZWin *>(dialog->GetWindow());
            auto *const winForSet = static_cast<cIGZWin *>(dialog->GetWindow());
            const uint32_t nativeBg =
                winForColor->ConvertRGBToNative(kDialogBgComponent, kDialogBgComponent, kDialogBgComponent);
            winForSet->SetNativeBackgroundColor(nativeBg);

            {
                cRZString title("Object Error");
                dialog->SetTitle(&title);
            }
            {
                cRZString bodyCopy(dialogBody.mString.c_str());
                dialog->SetMessage(&bodyCopy);
            }

            if (mDebugService.Get() != nullptr) {
                if (mode == 0) {
                    cRZString traceLabel("Trace");
                    dialog->AddButton(&traceLabel, kChoiceTrace);
                } else if (mode == 1) {
                    dialog->SetKeyForButton(kChoiceTrace, kKeyEscape);
                    cRZString cancelLabel("Cancel");
                    dialog->AddButton(&cancelLabel, kChoiceTrace);
                } else if (mode == 2) {
                    cRZString doneLabel("Done Tracing");
                    dialog->AddButton(&doneLabel, kChoiceTrace);
                }
            } else {
                cRZString cancelLabel("Cancel");
                dialog->AddButton(&cancelLabel, kChoiceTrace);
            }

            if (mode == 0) {
                dialog->SetKeyForButton(kChoiceReset, kKeyEscape);
                {
                    cRZString resetLabel("Reset");
                    dialog->AddButton(&resetLabel, kChoiceReset);
                }
                {
                    cRZString deleteLabel("Delete");
                    dialog->AddButton(&deleteLabel, kChoiceDelete);
                }
            }

            int32_t choice = kChoiceTrace;
            cIGZCmdLine *const cmdLine = RZFramework()->CommandLine();
            cRZString switchValue;
            bool hasSwitch = false;
            {
                cRZString switchName("objecterror");
                hasSwitch = cmdLine->IsSwitchPresent(switchName, switchValue, true);
            }

            if (hasSwitch) {
                bool matched = false;
                {
                    cRZString traceTok("trace");
                    matched = switchValue.IsEqual(&traceTok, false);
                }
                if (matched) {
                    choice = kChoiceTrace;
                } else {
                    {
                        cRZString resetTok("reset");
                        matched = switchValue.IsEqual(&resetTok, false);
                    }
                    if (matched) {
                        choice = kChoiceReset;
                    } else {
                        cRZString deleteTok("delete");
                        if (switchValue.IsEqual(&deleteTok, false)) {
                            choice = kChoiceDelete;
                        }
                    }
                }
            } else if (mDebugService.Get() == nullptr || mode != 2) {
                if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                    choice = static_cast<int32_t>(toolbar->RunPaused(dialog->GetWindow(), true, 0));
                }
            }

            if (mode == 1 && mServiceC.Get() != nullptr) {
                As<cITSSimSystem>(mServiceC.Get())->SetFlag164(0);
            } else if (mServiceC.Get() != nullptr) {
                if (choice == kChoiceTrace) {
                    if (mDebugService.Get() != nullptr) {
                        auto *const dbgMsgServer = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
                        cRZAutoRefCount<cRZMessage2Standard> dbgMsg(new cRZMessage2Standard());
                        dbgMsg->SetType(kDebugTraceMessageId);
                        dbgMsg->SetData1(static_cast<uint32_t>(static_cast<int16_t>(self->GetObjectId())));
                        dbgMsg->SetData2(mode);
                        dbgMsgServer->MessageSend(dbgMsg.Get());
                    }
                    As<cITSTreeSim>(static_cast<cEdithObject *>(this))->ClearErrorCode();
                    if (mode == 2) {
                        if (auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB())) {
                            dialog->SetKeyForButton(kChoiceTrace, kKeyEscape);
                            toolbar->RunPaused(dialog->GetWindow(), true, 0);
                            As<cITSSimSystem>(mServiceC.Get())->SetFlag164(0);
                        }
                    } else {
                        As<cITSSimSystem>(mServiceC.Get())->SetFlag164(0);
                    }
                } else if (choice == kChoiceReset) {
                    self->UnidentifiedSlot335();
                    As<ifaces::GscObjectTable>(self->GetObjectModule())->TryQueuedActionsWith(self);
                    self->TryStartQueuedAction(nullptr, 0);
                    As<cITSSimSystem>(mServiceC.Get())->SetFlag164(0);
                } else if (choice == kChoiceDelete) {
                    self->UnidentifiedSlot335();
                    As<cITSSimSystem>(mServiceC.Get())->SetFlag164(0);
                    auto *const objectModule = As<ifaces::GscObjectTable>(self->GetObjectModule());
                    const uint16_t objectId = self->GetObjectId();
                    objectModule->DeleteObject(objectId);
                }
            }

            static_cast<cIGZWin *>(dialog->GetWindow())->Teardown();
        }
    }

    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    {
        cRZString empty;
        simSystem->SetStringD4(&empty);
    }

    --ShowErrorReportDepth();
    return 1;
}
