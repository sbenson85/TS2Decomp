// nTSSG::cTerrainCutoutObjectManager (lane 261206z): see the header.
#include "sg/cTerrainCutoutObjectManager.h"
#include "app/AppInit.h"            // HasOptionBits
#include "game/vtable.h"            // As
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "misc/ClassesRound4.h"     // BitMask
#include "misc/UtilitiesC.h"        // MessageIdSet
#include "rz/MiscHelpersB.h"        // MessageIdSet
#include "rz/RZMessageServer.h"     // GetCachedMessageServer
#include "rz/Singleton_20ddfb.h"    // TSGlobals
#include "rz/StaticGetters.h"       // GZCOM
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"

#include <new>

namespace nTSSG {

static_assert(sizeof(cTerrainCutoutObjectManager) == cTerrainCutoutObjectManager::kSize, "manager size");
static_assert(offsetof(cTerrainCutoutObjectManager, mMessageIds) == 0x0c, "mMessageIds");
static_assert(offsetof(cTerrainCutoutObjectManager, mInitialised) == 0x14, "mInitialised");
static_assert(offsetof(cTerrainCutoutObjectManager, mRefCount) == 0x18, "mRefCount");
static_assert(offsetof(cTerrainCutoutObjectManager, mShapeRef) == 0x1c, "mShapeRef");
static_assert(offsetof(cTerrainCutoutObjectManager, mGeometry) == 0x20, "mGeometry");
static_assert(offsetof(cTerrainCutoutObjectManager, mCutout) == 0x24, "mCutout");
static_assert(offsetof(cTerrainCutoutObjectManager, mShape) == 0x28, "mShape");
static_assert(offsetof(cTerrainCutoutObjectManager, mObjects) == 0x2c, "mObjects");
static_assert(offsetof(cTerrainCutoutObjectManager, mDirty) == 0x38, "mDirty");

namespace {
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
// The display-list flag kCull (cDisplayListSubsets.cpp): subsets outside the frustum are skipped.
constexpr uint16_t kCullSubsetsFlag = 0x80;
constexpr const char *kMaterialFormat = "%s_%d";
constexpr const char *kMaterialPrefix = "dirtPileMask";
constexpr const char *kRenderGroup = "Practical";

// Whether either cutout option bit is set (HasOptionBits answers in al).
bool CutoutsEnabled()
{
    return static_cast<uint8_t>(appinit::HasOptionBits(BitMask(cTerrainCutoutObjectManager::kCutoutOptionA))) ||
           static_cast<uint8_t>(appinit::HasOptionBits(BitMask(cTerrainCutoutObjectManager::kCutoutOptionB)));
}

// The object table's object for a message's first data word (a 16-bit object id, sign-extended); null when none.
cIGZUnknown *FindMessageObject(cIGZMessage2Standard *data)
{
    const int16_t id = static_cast<int16_t>(data->GetData1());
    return static_cast<cIGZUnknown *>(TSGlobals()->GetObjectTable()->FindObject(id));
}
} // namespace

cTerrainCutoutObjectManager::cTerrainCutoutObjectManager()
{
    mMessageIds.insert(kCutoutAddedMessage);
    mMessageIds.insert(kCutoutRemovedMessage);
    mMessageIds.insert(kCutoutChangedMessage);
}

// The objects, the shape, the cutout node, the geometry face and the shape ref node released, then the set.
cTerrainCutoutObjectManager::~cTerrainCutoutObjectManager() noexcept = default;

cTerrainCutoutObjectManager *__cdecl cTerrainCutoutObjectManager::Create() { return new cTerrainCutoutObjectManager; }

cTerrainCutoutObjectManager *__fastcall cTerrainCutoutObjectManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTerrainCutoutObjectManager;
}

// ---- cIGZUnknown ----

bool cTerrainCutoutObjectManager::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kUnknownIid || iid == cITerrainCutoutObjectManager::kIid) {
        *out = static_cast<cITerrainCutoutObjectManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTerrainCutoutObjectManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cITerrainCutoutObjectManager ----

bool cTerrainCutoutObjectManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialised = true;
    return true;
}

bool cTerrainCutoutObjectManager::Shutdown()
{
    if (mInitialised) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mInitialised = false;
    }
    return true;
}

void cTerrainCutoutObjectManager::Clear()
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    if (auto *const scene = static_cast<cISceneManager *>(system->GetSceneManager())) {
        scene->RemoveNodeFromFrame(mShapeRef.Get(), 0);
    }
    mShapeRef = nullptr;
    mGeometry = nullptr;
    mCutout = nullptr;
    mShape = nullptr;
    mDirty = false;
}

void cTerrainCutoutObjectManager::Update()
{
    if (mDirty && mGeometry) mGeometry->Rebuild();
    if (!mObjects.empty()) {
        BindMaterials();
        if (mDirty) {
            cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
            message->SetType(kCutoutBoundMessage);
            for (const cRZAutoRefCount<cIGZUnknown> &object : mObjects) {
                const int16_t id = static_cast<int16_t>(As<ifaces::cTSObject>(object.Get())->GetObjectId());
                message->SetData1(static_cast<uint32_t>(int32_t{id}));
                static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message.Get());
            }
        }
        mObjects.clear();
    }
    mDirty = false;
}

void cTerrainCutoutObjectManager::Load()
{
    // The first read is not null-checked, the second is: the original inlines the scene cache's fill here and calls
    // through it as it is, and calls the getter (which it checks) for AddNodeToFrame.
    if (static_cast<cISceneManager *>(GetCachedSceneManager())->FirstFrame() >= 1 || mShapeRef) return;
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, mShapeRef.AsPPVoid());
    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, mShape.AsPPVoid());
    mShapeRef->AddShape(mShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(mShapeRef.Get(), 0);
    }
    mShapeRef->SetShapeFlags(kCullSubsetsFlag);
    GZCOM()->GetClassObject(cTerrainCutoutObjectGeometryNode::kTypeId, cITerrainCutoutObjectGeometryNode::kIid,
                            mCutout.AsPPVoid());
    // The result is not checked: the cutout node always answers.
    mCutout->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, mGeometry.AsPPVoid());
    mShape->AddPart(mGeometry.Get(), 0);
}

// ---- cIGZMessageTarget2 ----

bool cTerrainCutoutObjectManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    // Narrowing (tests): with no cutout node (before Load, or after Clear until the next Load) an added or removed
    // cutout crashes the original, which calls through the null node; so does Update with objects waiting (its
    // BindMaterials). The tests send those messages, and run Update with objects waiting, only while the node exists.
    switch (data->GetType()) {
    case kCutoutAddedMessage:
        if (cIGZUnknown *const object = FindMessageObject(data.Get())) {
            // The object table answers the cTSObject itself (its +0 is the cIGZUnknown face): the original calls the
            // attribute getter on the pointer FindObject returned, unconverted.
            if (As<ifaces::cTSObject>(object)->GetAttribute(kCutoutAttribute) == kCutoutKind && CutoutsEnabled()) {
                mCutout->AddSource(object);
                mObjects.emplace_back(object);
                mDirty = true;
            }
        }
        break;
    case kCutoutRemovedMessage:
        if (cIGZUnknown *const object = FindMessageObject(data.Get())) {
            if (CutoutsEnabled()) {
                mCutout->RemoveSource(object);
                mDirty = true;
            }
        }
        break;
    case kCutoutChangedMessage:
        if (cIGZUnknown *const object = FindMessageObject(data.Get())) mObjects.emplace_back(object);
        break;
    }
    return false;
}

// ---- the helper ----

void cTerrainCutoutObjectManager::BindMaterials()
{
    // ORIGINAL-BUG: the list is not emptied between objects, so each object binds again every entry the earlier ones
    // listed, with its own attribute 0 in the material name (the last object's name wins on a shared subset).
    GeometrySubsetNames names;
    for (const cRZAutoRefCount<cIGZUnknown> &object : mObjects) {
        if (!mCutout->ListSubsetNames(object.Get(), &names)) continue;
        for (const GeometrySubsetName &entry : names) {
            const char *const subset = entry.mName.c_str();
            const int16_t value = static_cast<int16_t>(As<ifaces::cTSObject>(object.Get())->GetAttribute(0));
            cRZString material;
            material.Sprintf(kMaterialFormat, kMaterialPrefix, int32_t{value});
            mShape->BindMaterial(material.ToChar(), subset);
            mShape->AddRenderGroup(kRenderGroup, subset);
        }
    }
}

} // namespace nTSSG
