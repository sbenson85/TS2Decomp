// nTSSG::cRugManager (lane 261207a): see the header.
#include "sg/cRugManager.h"
#include "game/vtable.h" // As
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cTSObject.h"
#include "misc/UtilitiesC.h" // MessageIdSet
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h" // cITSSGSystemSceneManager
#include "sg/SgSystemService.h"     // GetCachedStateService, GetCachedSceneManager
#include "sg/cGeometryNode.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstdlib>
#include <cstring>
#include <new>

namespace nTSSG {

static_assert(sizeof(cRugManager) == cRugManager::kSize, "rug manager size");
static_assert(sizeof(cRugManager::Level) == 0x14, "rug level size");
static_assert(offsetof(cRugManager, mLevels) == 0x08, "mLevels");
static_assert(offsetof(cRugManager, mPending) == 0x1c, "mPending");
static_assert(offsetof(cRugManager, mObjectByName) == 0x24, "mObjectByName");
static_assert(offsetof(cRugManager, mNameByObject) == 0x2c, "mNameByObject");
static_assert(offsetof(cRugManager, mMessageIds) == 0x34, "mMessageIds");
static_assert(offsetof(cRugManager, mMinLevel) == 0x3c, "mMinLevel");
static_assert(offsetof(cRugManager, mRefCount) == 0x44, "mRefCount");

namespace {
constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
// The display-list flag kCull (cDisplayListSubsets.cpp): subsets outside the frustum are skipped.
constexpr uint16_t kCullSubsetsFlag = 0x80;
constexpr uint32_t kAddMaterialFlags = 2;
constexpr uint16_t kEdithColorKind = 3; // the rug material kind that takes the Edith colour material
constexpr const char *kPageMarker = "_page";
constexpr const char *kTextureProperty = "stdMatBaseTextureName";
constexpr const char *kRugMaterialFormat = "RugMaterial_%s_%d_0x%X"; // texture, page, object address
constexpr const char *kRugMaterial = "RugMaterial";
constexpr const char *kRugMaterialEdithColor = "RugMaterialEdithColor";
constexpr const char *kPageProperty = "page";
constexpr const char *kRugTextureProperty = "rugTexture";

nGZSceneGraph::cIMaterialManager *Materials()
{
    return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedQueriedObject());
}

nGZSceneGraph::cIMaterialDefinition *DefinitionOf(const nGZSceneGraph::MaterialInfo &info)
{
    return static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material);
}

// 0x319d50: the page number a part name ends with. (A name without the marker, which AddSource never makes, gives 0.)
int32_t PageOfPartName(const std::string &name)
{
    const size_t at = name.find(kPageMarker);
    if (at == std::string::npos) return 0;
    return std::atoi(name.c_str() + at + std::string(kPageMarker).size());
}

// 0x31a380: the base texture of a loaded material; *texture untouched when it is not loaded.
void BaseTextureOf(const char *material, cRZString *texture)
{
    nGZSceneGraph::cIMaterialManager *const materials = Materials();
    if (!materials->IsLoaded(material)) return;
    const nGZSceneGraph::ShapeMaterialHandle handle(material);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(handle.mIndex);
    texture->mString = DefinitionOf(info)->FindProperty(kTextureProperty);
}

// 0x318b90: the name of the rug material for a texture page of one object into *name, the material made (a clone of
// the template with its page and texture set) when it is not loaded yet.
void RugMaterialFor(const char *texture, int32_t page, cRZString *name, ifaces::cTSObject *object)
{
    // The original formats the object's address bits directly into the per-object rug material name key.
    const uint32_t objectAddress = std::bit_cast<uint32_t>(object);
    name->Sprintf(kRugMaterialFormat, texture, page, objectAddress);
    nGZSceneGraph::cIMaterialManager *const materials = Materials();
    if (materials->IsLoaded(name->ToChar())) return;
    const nGZSceneGraph::ShapeMaterialHandle handle(
        object->GetRugMaterialKind() == kEdithColorKind ? kRugMaterialEdithColor : kRugMaterial);
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(handle.mIndex);
    cRZAutoRefCount<nGZSceneGraph::cIMaterialDefinition> clone(DefinitionOf(info)->Clone());
    clone->SetMaterialName(name->ToChar());
    cRZString number;
    number.Sprintf("%d", page);
    clone->SetProperty(kPageProperty, number.ToChar());
    clone->SetProperty(kRugTextureProperty, texture);
    materials->AddMaterial(clone.Get(), kAddMaterialFlags);
}
} // namespace

cRugManager::cRugManager()
{
    mMessageIds.insert(kRugAddedMessage);
    mMessageIds.insert(kRugRemovedMessage);
    mMessageIds.insert(kRugChangedMessage);
}

cRugManager::~cRugManager() noexcept = default;

cRugManager *__cdecl cRugManager::Create() { return new cRugManager; }

cRugManager *__fastcall cRugManagerAdapters::Construct(void *memory, void *) { return ::new (memory) cRugManager; }

bool cRugManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kUnknownIid || iid == cIRugManager::kIid) {
        *out = static_cast<cIRugManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cRugManager::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

bool cRugManager::Init()
{
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    mInitialised = true;
    return true;
}

bool cRugManager::Shutdown()
{
    if (mInitialised) {
        cIGZMessageTarget2 *const target = this;
        mMessageIds.RemoveNotifications(target, nullptr);
        mInitialised = false;
    }
    return true;
}

void cRugManager::Clear()
{
    ClearLevels();
}

void cRugManager::ClearLevels()
{
    auto *const system = static_cast<cITSSGSystemSceneManager *>(GetCachedStateService());
    auto *const scene = static_cast<cISceneManager *>(system->GetSceneManager());
    const int32_t last = scene->LastFrame();
    const int32_t first = scene->FirstFrame();
    const int32_t count = static_cast<int32_t>(mLevels.size());
    for (int32_t i = 0; i < count; ++i) {
        if (first + i <= last) scene->RemoveNodeFromFrame(mLevels[i].mShapeRef.Get(), first + i);
    }
    mLevels.clear();
    mPending.clear();
    mObjectByName.clear();
    mNameByObject.clear();
}

void cRugManager::Update()
{
    for (uint32_t i = 0; i < mLevels.size(); ++i) {
        if (!mLevels[i].mDirty) continue;
        mLevels[i].mGeometry->Rebuild();
        BindLevelMaterials(i);
        mLevels[i].mDirty = false;
    }
}

void cRugManager::CreateLevel(int32_t level)
{
    Level &entry = mLevels[static_cast<size_t>(level - worldsvc::GetWorldDB()->GetMinLevel())];
    entry.mShapeRef = nullptr;
    GZCOM()->GetClassObject(kShapeRefNodeClass, nGZSceneGraph::cIShapeRefNode::kIid, entry.mShapeRef.AsPPVoid());
    entry.mShape = nullptr;
    GZCOM()->GetClassObject(nGZSceneGraph::cShape::kClassId, nGZSceneGraph::cIShape::kIid, entry.mShape.AsPPVoid());
    entry.mShapeRef->AddShape(entry.mShape.Get());
    if (auto *const scene = static_cast<cISceneManager *>(GetCachedSceneManager())) {
        scene->AddNodeToFrame(entry.mShapeRef.Get(), level);
    }
    entry.mShapeRef->SetShapeFlags(kCullSubsetsFlag);
    entry.mRugs = nullptr;
    GZCOM()->GetClassObject(cRugGeometryNode::kTypeId, cIRugGeometryNode::kIid, entry.mRugs.AsPPVoid());
    entry.mGeometry = nullptr;
    entry.mRugs->QueryInterface(nGZSceneGraph::cIGeometryNode::kIid, entry.mGeometry.AsPPVoid());
    entry.mShape->AddPart(entry.mGeometry.Get(), 0);
}

void cRugManager::Load()
{
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    mLevels.resize(static_cast<size_t>(world->GetLevelCount()));
    mMinLevel = world->GetMinLevel();
    for (int32_t level = mMinLevel; level <= world->GetMaxLevel(); ++level) CreateLevel(level);
}

void cRugManager::SetLevels(int32_t minLevel, int32_t maxLevel)
{
    const int32_t oldMin = mMinLevel;
    const int32_t oldEnd = oldMin + static_cast<int32_t>(mLevels.size());
    if (oldMin == minLevel && oldEnd - 1 == maxLevel) return;
    mMinLevel = minLevel;
    if (oldEnd > oldMin && maxLevel >= oldMin && minLevel <= oldEnd - 1) {
        // ORIGINAL-BUG: levels the range loses are popped without taking their shape refs out of the scene's frames
        // (only ClearLevels does that, 0x319f80 calls it just on the other path); the frames keep the nodes.
        const int32_t below = minLevel - oldMin;
        if (below < 0) {
            for (int32_t i = 0; i < -below; ++i) mLevels.emplace_front();
            for (int32_t i = 1; i <= -below; ++i) CreateLevel(oldMin - i);
        } else {
            for (int32_t i = 0; i < below; ++i) mLevels.pop_front();
        }
        const int32_t above = maxLevel - (oldEnd - 1);
        if (above > 0) {
            for (int32_t i = 0; i < above; ++i) mLevels.emplace_back();
            for (int32_t i = 0; i < above; ++i) CreateLevel(oldEnd + i);
        } else {
            for (int32_t i = 0; i < -above; ++i) mLevels.pop_back();
        }
    } else {
        Clear();
        const int32_t count = maxLevel - minLevel + 1;
        mLevels.resize(static_cast<size_t>(count));
        for (int32_t i = 0; i < count; ++i) CreateLevel(minLevel + i);
    }
}

ifaces::cTSObject *cRugManager::FindObjectByName(const char *material)
{
    const auto it = mObjectByName.find(std::string(material));
    if (it == mObjectByName.end()) return nullptr;
    return TSGlobals()->GetObjectTable()->GetObjectById(it->second);
}

void cRugManager::ForgetObjectName(uint32_t id)
{
    const auto it = mNameByObject.find(id);
    if (it == mNameByObject.end()) return;
    mObjectByName.erase(it->second);
    mNameByObject.erase(it);
}

bool cRugManager::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> data;
    static_cast<cIGZMessage2 *>(message)->QueryInterface(cIGZMessage2Standard::kIid, data.AsPPVoid());
    if (!data) return false;
    const uint32_t type = data->GetType();
    if (type != kRugAddedMessage && type != kRugRemovedMessage && type != kRugChangedMessage) return false;
    auto *const raw = static_cast<cIGZUnknown *>(data->GetVoid1());
    if (!raw) return false;
    auto *const object = As<ifaces::cTSObject>(raw);

    int32_t tile[3];
    object->GetDefinitionKey(tile);
    const int32_t minLevel = worldsvc::GetWorldDB()->GetMinLevel();
    const uint32_t index = static_cast<uint32_t>(tile[2] - minLevel);
    // An object on a level the manager has none for is not handled by the original either (unchecked).
    Level &level = mLevels[index];
    if (type != kRugAddedMessage) level.mRugs->RemoveSource(raw);
    if (type != kRugRemovedMessage) {
        level.mRugs->AddSource(raw);
        mPending.emplace(index, cRZAutoRefCount<cIGZUnknown>(raw));
    }
    if (type != kRugAddedMessage) ForgetObjectName(static_cast<int16_t>(object->GetObjectId()));
    level.mDirty = true;
    return false;
}

void cRugManager::BindLevelMaterials(uint32_t index)
{
    if (index >= mLevels.size()) return;
    const int32_t minLevel = worldsvc::GetWorldDB()->GetMinLevel();
    const auto range = mPending.equal_range(index);
    for (auto it = range.first; it != range.second; ++it) {
        cIGZUnknown *const raw = it->second.Get();
        auto *const object = As<ifaces::cTSObject>(raw);
        GeometrySubsetNames names;
        Level &level = mLevels[index];
        if (!level.mRugs->ListSubsetNames(raw, &names)) continue;
        for (const GeometrySubsetName &entry : names) {
            const char *const subset = entry.mName.c_str();
            const int32_t page = PageOfPartName(std::string(subset));
            cRZString texture;
            BaseTextureOf(entry.mMaterial.c_str(), &texture);
            cRZString material;
            RugMaterialFor(texture.ToChar(), page, &material, object);
            // Both GetObjectId() calls are kept to match the original's call log.
            mObjectByName.insert({std::string(material.ToChar()), static_cast<int16_t>(object->GetObjectId())});
            mNameByObject.emplace(static_cast<int16_t>(object->GetObjectId()), std::string(material.ToChar()));
            level.mShape->BindMaterial(material.ToChar(), subset);
            level.mShape->AddRenderGroup("NoHMShadow", subset);
            if (static_cast<int32_t>(index) + minLevel == 0) {
                level.mShape->AddRenderGroup("GroundCanvas", subset);
                level.mShape->AddRenderGroup("GroundNoCanvas", subset);
            } else {
                // A second time: the original adds NoHMShadow again off the ground floor.
                level.mShape->AddRenderGroup("NoHMShadow", subset);
                level.mShape->AddRenderGroup("Floors", subset);
            }
        }
    }
    mPending.erase(index);
}

} // namespace nTSSG
