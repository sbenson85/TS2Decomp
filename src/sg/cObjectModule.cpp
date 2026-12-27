#include "sg/cObjectModule.h"

#include "app/AppInit.h" // HasOptionBits
#include "game/original.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIPartitionManager.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cTSObject.h"
#include "misc/ClassesRound4.h" // BitMask
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"    // MessageIdSet
#include "rz/ServiceGetters.h"  // GetCachedEffectsManager (0xb39000)
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"   // GZCOM
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h" // cIPortalNode
#include "sg/SGUtilities.h"         // SetNodeTag
#include "sg/SgSystemService.h"     // GetCachedStateService
#include "sg/cIPerson.h"
#include "sg/cObject.h"             // cIEdithObjectAggregate, cIObject, cIPlaceable
#include "sg/cSeasonManager.h"      // cISeasonManager
#include "sg/cTSSGSystem.h"         // cITSSGSystem
#include "sg/cTSSGSystemRefs.h"     // CountedBase
#include "simantics/ServiceRefVector.h" // ServiceBlockVector
#include "ts/cTSEffectsManager.h"   // cITSEffectsManager
#include "ts/cTSObjectSelector.h"   // cITSObjectSelector
#include "world/WorldIterators.h"
#include "world/WorldObjectQueries.h" // 0x7e3520, 0x7e3690, 0x7e3730
#include "world/WorldService.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cstdint>
#include <new>
#include <vector>

#pragma comment(linker, "/alternatename:_L261123t_cObjectModule_Constructor=??0cObjectModule@nTSSG@@QAE@XZ")

namespace nTSSG {

namespace {

// The ids it asks objects and messages for.
constexpr uint32_t kStandardMessageIid = 0x65297976;  // cIGZMessage2Standard
constexpr uint32_t kFloorChangeIid = 0x6ab8193d;      // the floor elevation change's data (its words 3-5: the tile)
constexpr uint32_t kWaterChangeIid = 0x4b70433e;      // the water elevation change's data (its words 2, 3: x, y)
constexpr uint32_t kObjectNodeKind = 0xfa1c39f7;      // an object's node (the kind an object keeps it under)
constexpr uint32_t kPortalNodeIid = 0xfa1c39ed;       // the nodes' face (cIPortalNode)
constexpr uint32_t kNodeObjectIid = 0x1d517d52;       // a node's object face (Flush: its slot 6)
constexpr uint32_t kRebuildClass = 0xb21be28b; // RebuildFromDirector's director class
constexpr uint32_t kRebuildIid = 0xd21be2b7;   // RebuildFromDirector's director interface
// The node classes the director makes for an object's kind.
constexpr uint32_t kNodeClassSim = 0xfa34f3eb;
constexpr uint32_t kNodeClassObject = 0xfa1c39f7;
constexpr uint32_t kNodeClassPortal = 0x7d4f2bb8;
constexpr uint32_t kNodeClassOther = 0xfd4f2ec7;
constexpr uint32_t kObjectFlags = 0x2a;              // an object's flag word (slot 13)
constexpr uint32_t kGameMode = 3;                    // the mode object's slot 17 in live mode
constexpr int32_t kEffectsBitA = 0xb, kEffectsBitB = 0x13; // the effects manager's debug bits the pause switches

// A counted interface local, released (slot 2) at scope end; Out() releases what it held before the out pointer is
// written, as the image's locals do.
template <class T> struct UnknownRef {
    T *p = nullptr;
    UnknownRef() = default;
    UnknownRef(const UnknownRef &) = delete;
    UnknownRef &operator=(const UnknownRef &) = delete;
    ~UnknownRef()
    {
        if (p) As<cIGZUnknown>(p)->Release();
    }
    void **Out()
    {
        if (T *const old = p) {
            p = nullptr;
            As<cIGZUnknown>(old)->Release();
        }
        return reinterpret_cast<void **>(&p);
    }
};

// Counted local for a node's cIPerson face, released through its virtual base (vbptr at +4, entry 1).
struct PersonLocal {
    void *raw = nullptr;
    PersonLocal() = default;
    PersonLocal(const PersonLocal &) = delete;
    PersonLocal &operator=(const PersonLocal &) = delete;
    ~PersonLocal()
    {
        if (raw) CountedBase(raw, 4)->Release();
    }
    cIPerson *Get() const { return static_cast<cIPerson *>(raw); }
    void **Out()
    {
        if (void *const old = raw) {
            raw = nullptr;
            CountedBase(old, 4)->Release();
        }
        return &raw;
    }
};

// A node local counted through its virtual base (the nodes the objects answer).
struct NodeLocal {
    cIPortalNode *p = nullptr;
    NodeLocal() = default;
    NodeLocal(const NodeLocal &) = delete;
    NodeLocal &operator=(const NodeLocal &) = delete;
    ~NodeLocal()
    {
        if (p) cObjectModule::ReleaseNode(p);
    }
    void **Out()
    {
        if (cIPortalNode *const old = p) {
            p = nullptr;
            cObjectModule::ReleaseNode(old);
        }
        return reinterpret_cast<void **>(&p);
    }
    bool FindFrom(void *object);
    bool QueryFrom(void *object);
};

bool NodeLocal::FindFrom(void *object)
{
    return As<ifaces::cTSObject>(object)->FindModelInterface(kObjectNodeKind, kPortalNodeIid, Out()) != 0;
}

bool NodeLocal::QueryFrom(void *object)
{
    return As<ifaces::cTSObject>(object)->QueryModelInterface(kObjectNodeKind, kPortalNodeIid, Out()) != 0;
}

// 0xb39000 (ours, GetCachedEffectsManager): the effects manager.
cITSEffectsManager *Effects()
{
    return static_cast<cITSEffectsManager *>(GetCachedEffectsManager());
}
// 0x7e3690 (ours since lane 261126e, worldobjects::TileObject): the tile's object `index` (footprints when asked), not
// counted.
void *TileObject(int32_t index, const nTSWorld::WorldTile *tile, int32_t footprints)
{
    return worldobjects::TileObject(index, tile, footprints);
}
// 0x7e3730 (ours since lane 261126e, worldobjects::ObjectAtVertex): the object at a point (three floats: the object
// index's vertex), not counted.
void *ObjectAt(const float *point)
{
    return worldobjects::ObjectAtVertex(reinterpret_cast<const nTSWorld::LayerVertex *>(point));
}

// The game's weather info object (cITSGlobals::GetWeatherInfo, slot 33).
ifaces::cITSWeatherInfo *WeatherInfo() { return As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo()); }

// Each object on `tile` (whose flag word, slot 13, passes `filter`) has its node's SettleOnGround (slot 98) run.
template <class Filter> void RefreshTile(nTSWorld::cIWorldDB *db, const nTSWorld::WorldTile *tile, Filter filter)
{
    if (!db->IsInside(tile)) return;
    const int32_t count = db->CountObjects(tile);
    for (int32_t i = 0; i < count; ++i) {
        void *const object = TileObject(i, tile, 1);
        if (object && filter(object)) {
            NodeLocal node;
            if (node.QueryFrom(object)) As<cIObject>(node.p)->SettleOnGround();
        }
    }
}

// The tag a node gets: the object's name and "_objt".
struct NodeTag {
    cRZString s;
    explicit NodeTag(const char *name) : s(name) {}
    NodeTag(const NodeTag &) = delete;
    NodeTag &operator=(const NodeTag &) = delete;
};

// The partition's tile records (16 bytes each: x, y, level, a word not read), freed at scope end.
struct TileRecords : ServiceBlockVector {
    TileRecords() : ServiceBlockVector{} {}
    TileRecords(const TileRecords &) = delete;
    TileRecords &operator=(const TileRecords &) = delete;
    ~TileRecords() { FreeBlock(); }
};

} // namespace

// ---- nodes --------------------------------------------------------------------------------------------------------

cIGZUnknown *cObjectModule::NodeUnknown(cIPortalNode *node)
{
    return node ? CountedBase(node, 4) : nullptr;
}
void cObjectModule::AddRefNode(cIPortalNode *node) { NodeUnknown(node)->AddRef(); }
void cObjectModule::ReleaseNode(cIPortalNode *node) { NodeUnknown(node)->Release(); }

// ---- life ---------------------------------------------------------------------------------------------------------

cObjectModule::cObjectModule()
{
    mMessageIds.insert(kLotObjectsMessage);
    mMessageIds.insert(kFloorChange2Message);
    mMessageIds.insert(kFloorChangeMessage);
    mMessageIds.insert(kWaterChangeMessage);
    mMessageIds.insert(kRefreshMessage);
    mMessageIds.insert(kModeDataMessage);
    mMessageIds.insert(kModeMessage);
    mMessageIds.insert(kResetMessage);
    mMessageIds.insert(kPauseMessage);
    mMessageIds.insert(kResumeMessage);
}

cObjectModule::~cObjectModule() = default;

uint32_t __cdecl cObjectModule::ClassId() { return kClsid; }

// ---- cIGZUnknown --------------------------------------------------------------------------------------------------

bool cObjectModule::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case cIEdithObjectModuleAggregate::kIid:
    case 1:
        *out = static_cast<cIEdithObjectModuleAggregate *>(this);
        break;
    case cIObjectModule::kIid:
        *out = static_cast<cIObjectModule *>(this);
        break;
    case kClsid:
        *out = this;
        break;
    default:
        return false;
    }
    static_cast<cIEdithObjectModuleAggregate *>(this)->AddRef();
    return true;
}

uint32_t cObjectModule::AddRef() { return ++mRefCount; }

uint32_t cObjectModule::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- messages -----------------------------------------------------------------------------------------------------

bool cObjectModule::DoMessage(void *message)
{
    if (!message) return false;
    UnknownRef<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kStandardMessageIid, standard.Out())) return false;
    cIGZMessage2Standard *const m = standard.p;
    switch (m->GetType()) {
    case kFloorChangeMessage: {
        UnknownRef<cIGZUnknown> change;
        // ORIGINAL-BUG: neither the message's data nor its answer is checked (a message without a floor change's data
        // crashes).
        m->GetIGZUnknown()->QueryInterface(kFloorChangeIid, change.Out());
        const int32_t *const words = reinterpret_cast<const int32_t *>(change.p);
        const int32_t tile[3] = {words[3], words[4], words[5]};
        RefreshTileObjects(tile);
        break;
    }
    case kLotObjectsMessage:
        RefreshById(m->GetData1() & 0xffff, 2);
        break;
    case kResetMessage:
        ResetNodes();
        mDirty = 0;
        [[fallthrough]];
    case kResumeMessage:
        Effects()->SetDebugBit(kEffectsBitA, true);
        Effects()->SetDebugBit(kEffectsBitB, false);
        if (!mDirty) Refresh();
        break;
    case kFloorChange2Message: {
        // The data is asked for and let go: nothing else happens.
        UnknownRef<cIGZUnknown> change;
        // ORIGINAL-BUG: the message's data is not checked.
        m->GetIGZUnknown()->QueryInterface(kFloorChangeIid, change.Out());
        break;
    }
    case kPauseMessage:
        Effects()->SetDebugBit(kEffectsBitA, false);
        Effects()->SetDebugBit(kEffectsBitB, true);
        if (mDirty) RebuildFromDirector();
        break;
    case kModeMessage: {
        ifaces::cITSWeatherInfo *const weather = WeatherInfo();
        if (weather->GetSeason() == kGameMode && weather->GetPrecipitationKind() == 1) Refresh();
        break;
    }
    case kRefreshMessage:
        Refresh();
        break;
    case kModeDataMessage: {
        ifaces::cITSWeatherInfo *const weather = WeatherInfo();
        const uint32_t data2 = m->GetData2();
        if (weather->GetSeason() == kGameMode && (weather->GetPrecipitationKind() == 1 || data2 == 1)) Refresh();
        break;
    }
    case kWaterChangeMessage: {
        UnknownRef<cIGZUnknown> change;
        // ORIGINAL-BUG: neither the message's data nor its answer is checked.
        m->GetIGZUnknown()->QueryInterface(kWaterChangeIid, change.Out());
        const int32_t *const words = reinterpret_cast<const int32_t *>(change.p);
        CollectTileObjectIds(words[2], words[3]);
        break;
    }
    default:
        break;
    }
    return true;
}

void cObjectModule::Refresh()
{
    mDirty = 1;
    Notify(WeatherInfo());
}

void cObjectModule::Notify(void *mode)
{
    if (!mode) return;
    if (!static_cast<uint8_t>(appinit::HasOptionBits(BitMask(7)))) return;
    auto *const seasonManager = static_cast<cISeasonManager *>(As<cITSSGSystem>(GetCachedStateService())->GetSeasonManager());
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it) seasonManager->ApplySeasonToObject(it->p, mode);
}

void cObjectModule::RebuildFromDirector()
{
    UnknownRef<cIGZUnknown> director;
    mDirty = 0;
    GZCOM()->GetClassObject(kRebuildClass, kRebuildIid, director.Out());
    Notify(director.p);
}

void cObjectModule::ResetNodes()
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it)
        if (it->p) As<cIObject>(it->p)->UpdateRoom();
}

void cObjectModule::RefreshById(uint32_t id, uint32_t kind)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    void *const partitions = db->GetPartitions();
    TileRecords records;
    As<ifaces::cIPartitionManager>(partitions)->GetTiles(id, static_cast<ServiceBlockVector *>(&records), kind);
    const int32_t count = static_cast<int32_t>((static_cast<uint8_t *>(records.mLast) -
                                                static_cast<uint8_t *>(records.mFirst)) >> 4);
    const int32_t *record = static_cast<const int32_t *>(records.mFirst);
    for (int32_t r = 0; r < count; ++r, record += 4) {
        const nTSWorld::WorldTile tile{record[0], record[1], record[2], 0, {}};
        const int32_t objects = db->CountObjects(&tile);
        for (int32_t i = 0; i < objects; ++i) {
            void *const object = TileObject(i, &tile, 1);
            if (object) {
                As<cIGZUnknown>(object)->AddRef();
                NodeLocal node;
                if (node.FindFrom(object)) As<cIObject>(node.p)->UpdateLayerTags();
            }
            if (object) As<cIGZUnknown>(object)->Release();
        }
    }
}

void cObjectModule::RefreshTileObjects(const int32_t *tile)
{
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    worlditer::TileEdgeIterator edges{0, {tile[0], tile[1], tile[2]}};
    while (!reinterpret_cast<const worlditer::TileCornerIterator &>(edges).Done()) {
        worlditer::TileCoordQuadrant at;
        const worlditer::TileCoordQuadrant &edge = *edges.Get(&at);
        const nTSWorld::WorldTile here{edge.x, edge.y, edge.level, 0, {}};
        // Objects on the edge tile whose flag word's bit 7 is clear.
        RefreshTile(db, &here, [](void *object) {
            return static_cast<int8_t>(As<ifaces::cTSObject>(object)->GetAttribute(kObjectFlags)) >= 0;
        });
        // Every object on the tile below.
        const nTSWorld::WorldTile below{here.x, here.y, here.level - 1, 0, {}};
        RefreshTile(db, &below, [](void *) { return true; });
        ++edges.index;
    }
    float point[3];
    worldmath::TileToFloats(point, tile);
    if (void *const object = ObjectAt(point)) {
        NodeLocal node;
        if (node.QueryFrom(object)) As<cIObject>(node.p)->SettleOnGround();
    }
}

void cObjectModule::CollectTileObjectIds(int32_t x, int32_t y)
{
    std::vector<uint16_t> ids;
    nTSWorld::cIWorldDB *const db = worldsvc::CachedWorldDB();
    cITSGlobals *const app = TSGlobals();
    ifaces::GscObjectDefTable *const lots = app->GetObjectDefTable();
    worlditer::TileEdgeIterator edges{0, {x, y, 0}};
    while (!reinterpret_cast<const worlditer::TileCornerIterator &>(edges).Done()) {
        worlditer::TileCoordQuadrant at;
        const worlditer::TileCoordQuadrant &edge = *edges.Get(&at);
        const nTSWorld::WorldTile here{edge.x, edge.y, edge.level, 0, {}};
        if (db->IsInside(&here)) {
            const int32_t count = db->CountObjects(&here);
            for (int32_t i = 0; i < count; ++i) {
                void *const object = TileObject(i, &here, 1);
                if (!object || !((As<ifaces::cTSObject>(object)->GetAttribute(kObjectFlags) >> 14) & 1))
                    continue;
                NodeLocal node;
                if (node.QueryFrom(object)) {
                    const bool held = As<cIObject>(node.p)->RaiseToTerrain() != 0;
                    if (lots && lots->IsSelected(As<ifaces::cTSObject>(object)->GetObjectInfo()) != 0) continue;
                    if (!held) {
                        const uint16_t id = As<ifaces::cTSObject>(object)->GetObjectId();
                        if (std::find(ids.begin(), ids.end(), id) == ids.end()) ids.push_back(id);
                    }
                }
            }
        }
        ++edges.index;
    }
    if (ids.empty()) return;
    if (ifaces::GscObjectTable *const handler = app->GetObjectTable())
        for (auto it = ids.begin(); it != ids.end(); ++it) handler->DeleteObject(static_cast<uint32_t>(*it));
}

// ---- the queue ----------------------------------------------------------------------------------------------------

void cObjectModule::Flush()
{
    for (auto it = mPending.begin(); it != mPending.end(); ++it) {
        if (it->p->GetOwner()) {
            cIPortalNode *const node = it->p;
            As<ifaces::cTSObject>(node->GetOwner())->RemoveAggregate(NodeUnknown(node));
            As<cIEdithObjectAggregate>(NodeUnknown(it->p))->SetEdithObject(nullptr);
            UnknownRef<cIGZUnknown> object;
            NodeUnknown(it->p)->QueryInterface(kNodeObjectIid, object.Out());
            // ORIGINAL-BUG: the node's object face is used unchecked.
            As<cIPlaceable>(object.p)->Unplace();
        }
        RemoveObject(it->p);
    }
    mPending.clear();
}

void cObjectModule::RemoveObject(cIPortalNode *node)
{
    for (auto it = mObjects.begin(); it != mObjects.end();) {
        if (it->p == node)
            it = mObjects.erase(it);
        else
            ++it;
    }
}

// ---- cIEdithObjectModuleAggregate ---------------------------------------------------------------------------------

bool cObjectModule::UnidentifiedEdithSlot3(uint32_t, void **, cITSObjectSelector *, cIGZUnknown *) { return false; }

void cObjectModule::AddTSObject(void *object)
{
    const char *const name = As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo())->GetNameText();
    uint32_t nodeClass;
    switch (static_cast<uint32_t>(As<ifaces::cTSObject>(object)->ObjectKind())) {
    case 2:
    case 0x10:
        nodeClass = kNodeClassSim;
        break;
    case 4:
    case 5:
    case 7:
    case 10:
    case 11:
    case 12:
    case 13:
    case 0x12:
    case 0x13:
        switch (static_cast<uint32_t>(
            As<cITSObjectSelector>(As<ifaces::cTSObject>(object)->GetObjectInfo())->GetDefinitionField99())) {
        case 0:
            nodeClass = kNodeClassObject;
            As<ifaces::cTSObject>(object)->SetWalkPending(0u);
            break;
        case 1:
            nodeClass = kNodeClassPortal;
            break;
        case 2:
            nodeClass = kNodeClassOther;
            break;
        default:
            return;
        }
        break;
    case 8:
    case 9:
        nodeClass = kNodeClassPortal;
        break;
    default:
        As<ifaces::cTSObject>(object)->SetWalkPending(0u);
        return;
    }
    NodeLocal node;
    GZCOM()->GetClassObject(nodeClass, kPortalNodeIid, node.Out());
    NodeTag tag(name);
    tag.s.mString.append("_objt");
    nGZSceneGraph::SetNodeTag(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(node.p), tag.s.ToChar());
    mObjects.emplace_back(node.p); // one reference added for the vector's copy
    // ORIGINAL-BUG: a node the director could not make is used anyway.
    As<cIObject>(node.p)->ResetOptions();
    As<cIEdithObjectAggregate>(NodeUnknown(node.p))
        ->SetEdithObject(static_cast<cIGZUnknown *>(As<ifaces::cTSObject>(object)->GetEdithObject()));
    As<ifaces::cTSObject>(object)->AddAggregate(kObjectNodeKind, NodeUnknown(node.p));
}

void cObjectModule::FlushPending(cITSObject *) { Flush(); }

void cObjectModule::UnidentifiedEdithSlot6(cITSObject *) {}

void cObjectModule::RemoveTSObject(void *object)
{
    NodeLocal node;
    if (node.FindFrom(object)) {
        As<cIObject>(node.p)->Unload();
        As<cIEdithObjectAggregate>(NodeUnknown(node.p))->SetEdithObject(nullptr);
        RemoveObject(node.p);
    }
}

bool cObjectModule::UnidentifiedEdithSlot8() { return false; }
bool cObjectModule::UnidentifiedEdithSlot9(cITSObjectFileRef *) { return true; }
bool cObjectModule::UnidentifiedEdithSlot10(cITSObjectFileRef *) { return true; }
bool cObjectModule::UnidentifiedEdithSlot11(void *) { return true; }
bool cObjectModule::UnidentifiedEdithSlot12(void *) { return true; }
cObjectModule *cObjectModule::GetModule() { return this; }
cObjectModule *cObjectModule::GetModuleAgain() { return this; }

// ---- cIObjectModule -----------------------------------------------------------------------------------------------

void cObjectModule::Register()
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
}

void cObjectModule::Shutdown()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    Flush();
    mObjects.clear();
}

void cObjectModule::Show()
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it)
        if (it->p) As<cIObject>(it->p)->Update();
}

void cObjectModule::Hide()
{
    for (auto it = mObjects.begin(); it != mObjects.end(); ++it)
        if (it->p) As<cIObject>(it->p)->ZeroLastDetailFrame();
}

void cObjectModule::AddPending(cIPortalNode *node)
{
    const NodeRef local(node);
    mPending.push_back(local);
}

void cObjectModule::RefreshNodes()
{
    for (const NodeRef &ref : mObjects)
        if (ref.p) As<cIObject>(ref.p)->UpdateLayerTags();
}

void cObjectModule::UpdatePositions()
{
    for (const NodeRef &ref : mObjects) {
        if (!ref.p) continue;
        void *const owner = ref.p->GetOwner();
        if (worldobjects::IsPlaced(As<ifaces::cTSObject>(owner))) {
            float position[3];
            As<ifaces::cTSObject>(owner)->GetDefinitionKey(position);
            uint32_t level = static_cast<uint32_t>(As<ifaces::cTSObject>(owner)->GetFacingNotch());
            As<cIObject>(ref.p)->CallPrimary9(position, &level);
        }
    }
}

void cObjectModule::SetNodesParameter(uint32_t value)
{
    for (const NodeRef &ref : mObjects)
        if (ref.p) As<cIObject>(ref.p)->ShiftTimes(value);
}

void cObjectModule::SetNodesEnabled(uint8_t enabled)
{
    for (const NodeRef &ref : mObjects) {
        if (!ref.p) continue;
        PersonLocal person;
        if (NodeUnknown(ref.p)->QueryInterface(cIPerson::kIid, person.Out())) {
            if (!enabled)
                person.Get()->StartDynamics();
            else
                person.Get()->StopDynamics();
        }
    }
}

void cObjectModule::GetNodes(void *out)
{
    auto *const nodes = static_cast<NodeVector *>(out);
    if (nodes && nodes != &mObjects) *nodes = mObjects;
}

// ---- the hooks' entry points --------------------------------------------------------------------------------------

cIEdithObjectModuleAggregate *__cdecl cObjectModuleAdapters::Create()
{
    auto *const module = new (std::nothrow) cObjectModule;
    return module ? static_cast<cIEdithObjectModuleAggregate *>(static_cast<cIObjectModule *>(module)) : nullptr;
}

} // namespace nTSSG
