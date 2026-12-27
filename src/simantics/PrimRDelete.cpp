#include "simantics/PrimR.h"

#include "app/AppInit.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "simantics/PrimRCommon.h"
#include "simantics/PrimRFindDeleteHelpers.h"
#include "world/WorldSupportChange.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <string>
#include <unordered_set>
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/WorldClock.h"

using namespace primr;

// ---------------------------------------------------------------------------------------------------------
// Opcode 0x12
// ---------------------------------------------------------------------------------------------------------

namespace {

using TypeSet = std::unordered_set<uint32_t>;
static_assert(sizeof(TypeSet) == 0x20, "the original's set is 0x20 bytes");

// The ids of the object types that are never deleted this way (the original keeps them in a function-local hash set
// it fills on first use; filled before every lookup, so its state is not observable).
const TypeSet &UndeletableTypes()
{
    static const TypeSet types = {0xcc7b08f8, 0x6c7b0905, 0xcc203477, 0x865a6812, 0x81e6bef9, 0xd20c0aee, 0x39ccf441};
    return types;
}

} // namespace

uint32_t PrimRObject::Prim12(void *frame, const PrimParamView *param)
{
    const int32_t mode = static_cast<int16_t>(Word(param, 4));
    if (mode < 0 || mode > 2) Raise(9);

    int16_t id;
    if (mode == 0) id = static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId());
    else if (mode == 1) id = static_cast<int16_t>(As<ifaces::cTSTreeStackElem>(frame)->GetStackObjectId());
    else id = 0;

    ifaces::GscObjectTable *const table = As<ifaces::cITSGlobals>(mContext)->GetObjectTable();
    void *object = table->FindObject(static_cast<int32_t>(id));
    if (!object) return 0;

    void *typeOwner = reinterpret_cast<void *>(As<ifaces::cTSObject>(object)->GetObjectInfo());
    const uint32_t type = As<ifaces::cITSObjectSelector>(typeOwner)->GetGUID();
    const TypeSet &typeSet = UndeletableTypes();
    if (typeSet.find(type) != typeSet.end()) return 0;

    ifaces::cTSObject *const deleted = As<ifaces::cTSObject>(object);
    nTSWorld::WorldPoint position;
    deleted->GetWorldPosition(reinterpret_cast<float *>(&position));
    ifaces::GscObjectTable *const manager = As<ifaces::GscObjectTable>(As<ifaces::cTSObject>(this)->GetObjectModule());
    // 0x57e520: bit 1 of param byte +6, inverted.
    const uint32_t keep = ((Byte(param, 6) >> 1) & 1) ^ 1;
    manager->DeleteObjectDeferred(static_cast<uint32_t>(static_cast<uint16_t>(id)), static_cast<uint8_t>(keep));

    if (deleted->IsKind5Object()) {
        nTSWorld::WorldPoint unused; // the original asks for the position again and passes the first
        deleted->GetWorldPosition(reinterpret_cast<float *>(&unused));
        nTSWorld::PostObjectSupportChange(deleted, &position, false);
    }

    if (As<ifaces::cITSGlobals>(mContext)->TestingCheatsEnabled()) {
        // The developer's deletion log ("OETreeDelete.xls" next to the folder the application gives).
        cRZString line;
        cRZString path;
        appinit::GetAppOptionText(0x4d4896ba, &path, 1, 0, 0xffffffffu);
        path.mString.append("OETreeDelete.xls");
        cRZOFStream stream(*path.AsInterface(), 0, 0, 0, 1);
        stream.GetError();

        ifaces::cTSTreeStackElem *const elem = As<ifaces::cTSTreeStackElem>(frame);
        void *treeObject = table->FindObject(static_cast<int16_t>(elem->GetWord18()));
        void *stackObject = table->FindObject(static_cast<int16_t>(elem->GetStackObjectId()));
        cRZString treeName;
        elem->GetTreeName(&treeName);

        const char *treeText;
        if (treeObject) {
            const char *treeOwnerName = As<ifaces::cTSObject>(treeObject)->GetName();
            const char *myName = As<ifaces::cTSObject>(this)->GetName();
            const uint32_t node = elem->GetNodeIndex();
            const int32_t treeId = static_cast<int16_t>(elem->GetTreeId());
            treeText = treeName.ToChar();
            const int32_t objectId = static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetObjectId());
            const char *objectName = As<ifaces::cTSObject>(object)->GetName();
            const uint32_t tick = As<ifaces::WorldClock>(reinterpret_cast<const ObjectClockView *>(this)->mClock)->GetTick();
            line.Sprintf("Object being deleted on tick\t%d\t:\t%s\tID\t%d, in tree\t%s\tID\t%d\t on node\t%d\t with object\t%s\tas me, and object\t%s\t as the tree owning object", tick, objectName, objectId, treeText, treeId, node, myName, treeOwnerName);
        } else {
            const char *myName = As<ifaces::cTSObject>(this)->GetName();
            const uint32_t node = elem->GetNodeIndex();
            const int32_t treeId = static_cast<int16_t>(elem->GetTreeId());
            treeText = treeName.ToChar();
            const int32_t objectId = static_cast<int16_t>(As<ifaces::cTSObject>(object)->GetObjectId());
            const char *objectName = As<ifaces::cTSObject>(object)->GetName();
            const uint32_t tick = As<ifaces::WorldClock>(reinterpret_cast<const ObjectClockView *>(this)->mClock)->GetTick();
            line.Sprintf("Object being deleted on tick\t%d\t:\t%s\tID\t%d, in tree\t%s\tID\t%d\t on node\t%d\t with object\t%s\tas me", tick, objectName, objectId, treeText, treeId, node, myName);
        }
        stream.SetRZCharStr(line.ToChar());

        if (stackObject) {
            const int32_t stackId = static_cast<int16_t>(As<ifaces::cTSObject>(stackObject)->GetObjectId());
            const char *stackName = As<ifaces::cTSObject>(stackObject)->GetName();
            line.Sprintf(", stack object\t%s\tID\t%d\n", stackName, stackId);
        } else {
            line.mString.assign("\n");
        }
        stream.SetRZCharStr(line.ToChar());
    }

    // The object is handed to the holder's slot 29 (looks like the removal queue) when it has that interface.
    Held removable;
    if (As<ifaces::cTSObject>(object)->QueryInterface(0x5a69d3d5u, &removable.mRef.mObject)) {
        ifaces::cITSNeighborhood *const neighborhood = As<ifaces::cITSGlobals>(mContext)->GetNeighborhood();
        neighborhood->CopyPersonToNeighbor(As<ifaces::cITSPerson>(removable.Get()));
    }

    // ORIGINAL-BUG: the answer of this query is not checked; when the object lacks the interface and is this
    // object itself, the call below reads through a null pointer.
    Held owner;
    As<ifaces::cTSObject>(object)->QueryInterface(0x99c7f5au, &owner.mRef.mObject);
    bool deletesSelf = false;
    if (id == static_cast<int16_t>(As<ifaces::cTSObject>(this)->GetObjectId())) {
        void *sub = static_cast<uint8_t *>(owner.Get()) + 4;
        deletesSelf = As<ifaces::cTSTreeSim>(sub)->GetRunFlag() != 0;
    }
    // `owner`, then `removable`, are released here.
    if (deletesSelf && (Byte(param, 6) & 1) == 0) return 2;
    return 1;
}
