// cTSInventoryManager (src/ts/cTSInventoryManager.h).
#include "ts/cTSInventoryManager.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/ObjectQueries.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"

#pragma comment(linker, "/alternatename:_ts2_cTSInventoryManager_vftable=??_7cTSInventoryManager@@6B@")
#pragma comment(linker, "/alternatename:_cTSInventoryManager_Constructor=??0cTSInventoryManager@@QAE@_N@Z")

namespace {

// The flags of an inventory's token.
constexpr uint16_t kTokenShown = 1;
constexpr uint16_t kTokenTaken = 4; // out in the world

constexpr uint16_t kOwnerSim = 3; // the kind of a sim's inventory, whose owner's id is the sim's row

// The tree of an object that wants to know when its item is deleted: Param 0 is the sim's row, or 0 in an inventory of
// any other kind, Param 1 the token's place in the inventory, from 1.
constexpr char kDeleteTree[] = "CT - Handle Delete For Personal Inventory";

constexpr uint32_t kObjectTypeField = 9; // of an object definition
enum ObjectType : int32_t {
    kTypePerson = 2,
    kTypeSimType = 0x10,
    kTypeTemplate = 0x11,
};

// Where an object loaded from its records goes: this, then the kind and id of the owner and the token's index.
constexpr uint16_t kIntoInventory = 1;

bool HasId(cITSObject *candidate, int16_t objectId)
{
    return candidate && candidate->GetObjectInfo() && static_cast<int16_t>(candidate->GetObjectId()) == objectId;
}

} // namespace

cTSInventoryManager::cTSInventoryManager(bool purgesTokens) : mPurgesTokens(purgesTokens) {}

cTSInventoryManager::~cTSInventoryManager() noexcept
{
    if (mPurgesTokens) Reset();
}

void cTSInventoryManager::Reset()
{
    if (mInventory) mInventory->PurgeMarkedTokens();
    if (mObjects.empty()) return;
    auto *const simSystem = static_cast<cITSSimSystem *>(GetCachedSingletonC());
    if (simSystem) simSystem->PushB0();
    for (const auto &[token, object] : mObjects) DeleteObject(token, object.Get());
    if (simSystem) simSystem->PopB0();
    mObjects.clear();
}

void cTSInventoryManager::DeleteObject(int16_t token, cITSObject *object)
{
    if (!object || object->IsAvailable() || !object->GetObjectInfo()) return;
    cRZString treeName(kDeleteTree);
    const auto treeId = static_cast<uint16_t>(object->GetTreeOwner()->FindTree(&treeName, false, false));
    if (!treeId) {
        TSGlobals()->GetObjectTable()->DeleteObjectDeferred(object->GetObjectId(), true);
        return;
    }
    uint16_t params[4] = {};
    if (mInventory->GetOwnerKind() == kOwnerSim) params[0] = mInventory->GetOwnerId();
    params[1] = static_cast<uint16_t>(token + 1);
    const uint16_t objectId = object->GetObjectId();
    object->GetTreeSim()->CallTree(As<ifaces::TreeOwner>(object->GetTreeOwner()), objectId, treeId, objectId, 3, params, 0, 0);
}

cITSObject *cTSInventoryManager::LoadObject(int16_t token)
{
    if (!mInventory) return nullptr;
    if (const auto made = mObjects.find(token); made != mObjects.end()) return made->second.Get();
    const uint16_t objectId = MakeObject(token);
    if (!objectId) return nullptr;
    cITSObject *const object = ObjectOf(static_cast<int16_t>(objectId));
    if (object) mObjects[token] = object;
    return object;
}

// The id of the new object, 0 for none.
uint16_t cTSInventoryManager::MakeObject(int16_t tokenIndex)
{
    cITSInventoryToken *const token = mInventory->GetTokenAt(tokenIndex);
    if (!token) return 0;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    if (!objects) return 0;

    uint16_t placement[] = {kIntoInventory, mInventory->GetOwnerKind(), mInventory->GetOwnerId(),
                            static_cast<uint16_t>(tokenIndex)};
    const auto recordId = static_cast<int32_t>(token->GetObjectId());
    const int16_t loaded = objects->LoadObjectFromRecords(recordId, mInventory->GetOwnerGroup(), nullptr, placement);
    if (loaded) return static_cast<uint16_t>(loaded);

    auto *const definition =
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
    cITSObjectSelector *const master = definition ? definition->GetMaster() : nullptr;
    if (!master || !master->GetDefinition()) return 0;
    const int32_t type = master->GetDefinition()->GetField(kObjectTypeField);
    if (type == kTypeSimType || type == kTypeTemplate || type == kTypePerson) return 0;
    return static_cast<uint16_t>(objects->CreateObject(master, 0, 0, 0));
}

int16_t cTSInventoryManager::FindToken(int16_t objectId)
{
    const cITSObject *const wanted = ObjectOf(objectId);
    for (const auto &[token, object] : mObjects) {
        if (object.Get() == wanted) return token;
    }
    return -1;
}

int16_t cTSInventoryManager::ReturnObject(int16_t objectId)
{
    if (!mInventory) return -1;
    const cRZAutoRefCount<cITSObject> stored(ObjectOf(objectId));
    if (!stored) return -1;
    for (const auto &[index, object] : mObjects) {
        if (!HasId(object.Get(), objectId)) continue;
        const cRZAutoRefCount<cITSInventoryToken> token(mInventory->GetTokenAt(index));
        if (!token) break;
        token->ClearFlags(kTokenTaken);
        token->AddFlags(kTokenShown);
        return index;
    }
    return StoreObject(stored.Get());
}

int16_t cTSInventoryManager::StoreObject(cITSObject *object)
{
    if (!object || !mInventory) return -1;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    const uint32_t group = mInventory->GetOwnerGroup();
    const auto recordId = static_cast<uint32_t>(objects->StoreObjectRecords(object->GetObjectId(), group, nullptr, 0));
    if (!recordId) return -1;

    cRZAutoRefCount<cITSInventoryToken> token;
    GZCOM()->GetClassObject(cTSInventoryToken::kClassId, cITSInventoryToken::kInterfaceId, token.AsPPVoid());
    token->SetGuid(static_cast<uint32_t>(object->GetObjectInfo()->GetMaster()->GetGUID()));
    token->SetFlags(kTokenShown);
    token->SetObjectId(recordId);
    const int16_t index = mInventory->AddToken(token.Get());
    if (index < 0) {
        objects->DeleteObjectRecords(recordId, group, nullptr);
    } else {
        mObjects[index] = object;
    }
    return index;
}
