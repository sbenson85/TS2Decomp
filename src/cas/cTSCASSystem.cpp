// nTSCASCore::cTSCASSystem (lanes IU, JI): the whole class in the standalone shape (src/cas/cTSCASSystem.h).
#include "cas/cTSCASSystem.h"
#include "cas/AgeBits.h"
#include "cas/CASFragmentFilters.h"
#include "cas/OutfitHelpers.h"     // SubsetNames, GetResource, IsSameId, the skins' flags
#include "cas/SkinTextureLayers.h" // DefaultGeneGuid
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSSimFragment.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinBase.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"

#include "game/game.h"
#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cGZAny.h" // gz::AnyBoolean
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h" // GZServiceString
#include "misc/HexParse.h"      // hexparse::ParseGuidText
#include "misc/UtilitiesC.h"    // MessageIdSet
#include "rz/MiscHelpersB.h"    // MessageIdSet
#include "rz/RZSystemServiceBase.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, TSGlobals
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/StaticGetters2.h"
#include "rz/cRZIniFile.h" // cRZIniStringHelpers::SplitOff
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cIPerson.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cObject.h" // cIEdithObjectAggregate
#include "sg/cSGResource.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "simantics/GscObjectFlags.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSConfigurationManager.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSFamily.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h" // CachedFrameworkService (ts2_rva_10f5194)
#include "ts/cTSSimDNA.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "ts/cTSWantSimulator.h"
#include "ui/MotiveSimKinds.h" // IsServoNeighbor
#include "ui/NeighborLookup.h"
#include "ui/NeighborOutfit.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cIGZSystemService.h"
#include "ifaces/cITSFamilyRelationshipArray.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSSaveGameInfo.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <iterator>
#include <map>
#include <memory>
#include <new>

TS2_OWNED_STATIC(void *, 10dac1c); // LoadResource's own cache of the persist system

namespace nTSCASCore {

using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIResourceNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;

namespace {

constexpr uint32_t kMessageIid = 0x65297976; // the message's interface
constexpr uint32_t kEnterCAS = 0xd9;
constexpr uint32_t kLeaveCASKeep = 0xda; // leaving CAS with the edited family: its members' outfits re-run
constexpr uint32_t kLeaveCAS = 0xdb;
constexpr uint32_t kRefreshUI = 0xb5;
constexpr uint32_t kContentChanged = 0x91a4f0d0;
constexpr uint32_t kAllFaceData = 0x1f;              // everything the body part system holds of the Sim it shows
constexpr uint32_t kOutfitResourceType = 0xac598eac; // a stored outfit
constexpr uint32_t kSkinResourceType = 0xebcf3e27;   // a skin (loaded as a cITSSkinEntry)
// The categories no skin is looked up for.
constexpr uint32_t kSkippedCategories = kCategorySkinTone | kCategoryTryOn | kCategoryNakedOverlay;
constexpr uint32_t kEveryCategory = kOutfitCategoryCount; // as a category's index: each but the skipped ones
constexpr uint32_t kSettingsId = 0x0ac1887e;              // the settings service (the framework's GetSystemService)
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr uint32_t kResourceIid = 0x456b8f1d; // cIGZPersistResource
constexpr uint32_t kCountedMembers = 3;       // the members of a family CountMembers is asked for
// FillNames: the fields of the character's definition it reads, the name string set's resource type and class, the name
// tables' resource type and group, the two name styles that format first names, and the count of languages with names.
constexpr uint32_t kFieldNamesId = 0x29, kFieldNameStyle = 0xcb, kFieldNamesFixed = 0x30;
constexpr uint32_t kNameSetType = 0x43545353, kNameSetClass = 0xdb4cb0f9;
constexpr uint32_t kNameTableType = 0x53545223, kNameTablesGroup = 0x7f96c284;
constexpr uint32_t kStyleA = 0x8ea1056c, kStyleB = 0xcf99cb2e;
constexpr uint32_t kFirstName = 1, kLastName = 3; // the name string set's entries
constexpr uint32_t kLanguageCount = 44;

// The attributes of a neighbour the job steppers read and write.
constexpr int32_t kAgeAttribute = cTSNeighbor::kAgeAttribute;
constexpr int32_t kGenderAttribute = cTSNeighbor::kGenderAttribute; // 0 male, 1 female
constexpr int32_t kFitnessAttribute = 0x51;                         // 0 neither, 1 fat, 0x10 fit
constexpr int32_t kBodyShapeAttribute = 0x52;                       // 0 fit, 500 neither, 1000 fat
constexpr int32_t kYoungAdultAttribute = cTSNeighbor::kFlagAttribute;
constexpr int32_t kSpeciesAttribute = cTSNeighbor::kSpeciesAttribute;
constexpr uint32_t kFemale = 1; // the gender bits of outfits and skins
constexpr uint32_t kMale = 2;

// A format text from the string tables (cTSString, group 0x7f96c284), destroyed at the end of its scope as cRZString's.
struct FormatText {
    union {
        cTSString value;
    };
    FormatText(uint16_t table, uint16_t entry, uint8_t flags)
    {
        value.Construct(table, entry, kNameTablesGroup, flags, cTSString::kStringTableType);
    }
    ~FormatText() { value.Destruct(); }
    FormatText(const FormatText &) = delete;
    FormatText &operator=(const FormatText &) = delete;
};

// The services CAS asks: cached getters of the image's shape with this class's own cells (OutfitHelpers.h's getters of the
// same services cache them elsewhere).
cITSCASBodyPartSystem *BodyParts()
{
    return CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}
cITSSkinCatalog *Skins() { return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>(); }
ifaces::cITSPersistSystem *Persist()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}
cITSBinCatalog *Bins() { return CachedService<cITSBinCatalog, ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>(); }
cITSContentRegistry *ContentRegistry()
{
    return CachedService<cITSContentRegistry, ts2_rva_10faf80, 0x0dc7057a, 0xcdb467ae>();
}
cITSUIThumbnailService *ThumbnailService()
{
    return static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
}
nTSGenetics::cITSGeneticsManager *Genetics(cITSGlobals *app)
{
    return static_cast<nTSGenetics::cITSGeneticsManager *>(app->GetGeneticsManager());
}
cIGZPersistResourceManager *ResourceManager(ifaces::cITSPersistSystem *persist)
{
    return As<cIGZPersistResourceManager>(persist->GetResourceManager());
}

const cGZPersistResourceKey *ResourceKey(const SkinKey *key) { return reinterpret_cast<const cGZPersistResourceKey *>(key); }

// 0x54d600 (__cdecl): whether the key matches an outfit saved with the lot being played.
bool IsCustomKey(const SkinKey *key) { return nTSUICAS::IsLotOutfitKey(ResourceKey(key)); }
// 0x4f8e50 (__cdecl): the static zero key.
const SkinKey *ZeroKey() { return AsSkinKey(GetZeroResourceKey()); }
bool KeysDiffer(const SkinKey *a, const SkinKey *b) { return !IsSameId(*ResourceKey(a), *ResourceKey(b)); }

// The definition of the character a neighbour is (uncounted).
cITSObjectSelector *CharacterOf(cITSNeighbor *neighbor)
{
    return static_cast<cITSObjectSelector *>(neighbor->GetPersonData());
}
cITSNeighbor *NeighborWithId(ifaces::cITSNeighborManager *neighbors, int32_t id)
{
    return As<cITSNeighbor>(neighbors->GetNeighbor(id, true));
}

// A neighbour's id as the results are filed by (a short, widened as the original does).
uint32_t SimId(cITSNeighbor *neighbor)
{
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(neighbor->GetId())));
}

// The key of the outfit stored with a character: in its file's group.
SkinKey OutfitKey(cITSObjectSelector *character)
{
    return {kOutfitResourceType, character->GetSourceFileRef()->GetGroup(), 1, 0};
}

// "<first> - <last>", the name a character's definition gets.
void NameCharacter(cITSObjectSelector *character)
{
    cRZString name;
    character->GetDisplayName(&name);
    name.mString.append(" - ", 3);
    cRZString last;
    character->CopyCatalogName(&last);
    name.mString.append(last.mString);
    character->SetNameText(name.ToChar());
}

// A pet's coat layers, a Sim's weighted genes and the body part system's items are one record under three names: two
// strings and an amount.
static_assert(sizeof(CoatLayer) == sizeof(BodyPartItem) && sizeof(CoatLayer) == sizeof(nTSGenetics::DNAWeightedGene));
const BodyPartItemVector *AsBodyPartItems(const CoatLayerVector *layers)
{
    return reinterpret_cast<const BodyPartItemVector *>(layers);
}
const nTSGenetics::DNAWeightedVector *AsWeightedGenes(const CoatLayerVector *layers)
{
    return reinterpret_cast<const nTSGenetics::DNAWeightedVector *>(layers);
}

// ShowFace's (and FindFaceOverlay's) pieces.
constexpr uint32_t kFaceDataType = 0xcccef852, kFaceDataIid = 0xaccef84c;
constexpr const char *kFaceName = "face";
// The material bindings of a shape's subsets, from the first.
class SubsetBindings {
public:
    explicit SubsetBindings(cIShape *shape) { shape->GetSubsetBindings(&mRange, nullptr); }
    ~SubsetBindings()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCursor) mRange.mCursor->Release();
    }
    SubsetBindings(const SubsetBindings &) = delete;
    SubsetBindings &operator=(const SubsetBindings &) = delete;

    bool AtEnd() const { return mRange.mCursor->IsEqual(mRange.mEnd); }
    nGZSceneGraph::cSubsetBinding Get() const
    {
        nGZSceneGraph::cSubsetBinding binding;
        mRange.mCursor->Get(&binding);
        return binding;
    }
    void Next() { mRange.mCursor->Next(); }

private:
    nGZSceneGraph::SubsetBindingRange mRange{};
};
// The mesh of a skin: by its resource key, else by that key in the skin's own group.
void LoadSkinMesh(ifaces::cITSPersistSystem *persist, cITSSkinEntry *skin, uint32_t group, cRZAutoRefCount<cIResourceNode> &mesh)
{
    const cGZPersistResourceKey meshKey = skin->GetResourceKey();
    if (GetResource(persist, &meshKey, cIResourceNode::kIid, mesh)) return;
    cGZPersistResourceKey grouped = meshKey;
    grouped.group = group;
    GetResource(persist, &grouped, cIResourceNode::kIid, mesh);
}

// 0xaeba70 (__cdecl): the node of the mesh that holds its shapes (uncounted; null for none).
cIShapeRefNode *ShapesOf(cIResourceNode *mesh)
{
    return static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mesh));
}

// FindFaceOverlay's pieces.
constexpr uint32_t kFaceOverlayCheck = 2; // its flags' bit 1
constexpr uint32_t kPreloadedParts[] = {kPartHair, kPartTop, kPartBottom, kPartBody, kPartAccessory}; // its other flags'
constexpr uint32_t kAnyCategory = 0xffff;
constexpr const char *kOverlayCountName = "cafNumOverlays";
constexpr const char *kOverlayName = "cafOverlay"; // "%s%d" with the index
// A cRZString a callee constructs (SplitOff's out): raw memory until then.
struct RawString {
    union {
        cRZString value;
    };
    RawString() {}
    ~RawString() { value.Destruct(); }
    RawString(const RawString &) = delete;
    RawString &operator=(const RawString &) = delete;
};

// ApplyMeshOverlay's pieces.
constexpr uint32_t kAccessorySubtype = 8; // a mesh overlay's GetSubtype
// The outfit's accessories of a category whose mesh overlay loads and `keep` says to keep.
template <class Keep> void KeepAccessories(cITSSimOutfitData *outfit, uint32_t category, ResourceKeyVector &kept, Keep keep)
{
    const ResourceKeyVector *const keys = outfit->FindPartKeys(kPartAccessory, category);
    if (!keys) return;
    for (const cGZPersistResourceKey &key : *keys) {
        cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
        GetResource(Persist(), &key, cITSMeshOverlayEntry::kInterfaceId, overlay);
        if (overlay && keep(overlay.Get())) kept.push_back(key);
    }
}
void StoreAccessories(cITSSimOutfitData *outfit, uint32_t category, const ResourceKeyVector &keys)
{
    outfit->ClearPartKeys(kPartAccessory, category);
    outfit->AddPartKeys(kPartAccessory, category, &keys);
}

constexpr uint32_t kChildOutfitKind = kSaveFaceSkins | kEveryAge; // the outfit job a child gets
constexpr uint32_t kFragmentResourceType = 0x0c560f39; // RefreshContent: the bins' stored fragments
constexpr uint32_t kMaternityDefinition = 0x6dd1d04b;  // FixOutfitParts: the character whose file has maternity outfits

} // namespace

// ---- construction ----

// 0x4ff850 (884 B): the service base, the containers in member order, the generator seeded from the clock, the five message
// ids, then the flags. +0x26, +0xc4..+0xcf and +0x13c are not written.
cTSCASSystem::cTSCASSystem() : rz::cRZSystemService(kServiceId, kPriority)
{
    mRandom.ConstructAt(0xffffffff, 0x4ff9e3); // the original's call returns to 0x4ff9e3
    for (uint32_t id : {kEnterCAS, kLeaveCASKeep, kLeaveCAS, kRefreshUI, kContentChanged}) mMessageIds.insert(id);
    mCachesFilled = false;
    mCacheTypes = true;
    mEditedSimId = 0xffffffff;
    mFreeWill = true; // one dword store in the original: +0x139..+0x13b zero
    mInCASMode = false;
    mSavedOption21 = 0;
    mObjectDetail = 3;
    mReflection = 0;
}

// 0x5006d0 (deleting, through the +4 thunk 0x50067a): the members in reverse order, then the service.
cTSCASSystem::~cTSCASSystem() noexcept = default;

// 0x502860: new 0x140 bytes, the constructor.
cTSCASSystem *__cdecl cTSCASSystem::Create() { return new cTSCASSystem; }

cTSCASSystem *__fastcall cTSCASSystemAdapters::Construct(void *memory, void *) { return ::new (memory) cTSCASSystem; }

bool __fastcall cTSCASSystemAdapters::LoadResource(cTSCASSystem *self, void *, const SkinKey *key, uint32_t iid, void **out)
{
    return self->cTSCASSystem::LoadResource(key, iid, out);
}

// ---- cIGZUnknown ----

// 0x50a910: cITSCASSystem -> +0x1c, cIGZMessageTarget2 -> +0x20 (counted through the primary face's AddRef), else the
// service's QueryInterface.
bool cTSCASSystem::QueryInterface(uint32_t riid, void **out)
{
    void *face;
    if (riid == kIid) face = static_cast<cITSCASSystem *>(this);
    else if (riid == kMessageTargetIid) face = static_cast<cIGZMessageTarget2 *>(this);
    else return rz::cRZSystemService::QueryInterface(riid, out);
    *out = face;
    AddRef();
    return true;
}

uint32_t cTSCASSystem::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSCASSystem::Release() { return rz::cRZSystemService::Release(); }

// ---- cIGZSystemService ----

// 0x5049d0: the generator seeded from the clock, a listener for each message id, then the framework's AddToTick gets the
// system. The base's Init (shared 0x144910) answers true without side effects: the original's early return is dead.
bool cTSCASSystem::Init()
{
    mRandom.Seed(ClockSeedAt(0x5049ef)); // clock(), as the original (seed control keys it by that site)
    cIGZMessageTarget2 *const target = this;
    mMessageIds.AddNotifications(target, nullptr);
    // The framework, cached in a global the first time (as the original does).
    void *&framework = CachedFrameworkService();
    if (!framework) framework = RZFramework();
    As<ifaces::cIGZFrameWork>(framework)->AddToTick(As<ifaces::cIGZSystemService>(static_cast<rz::cRZSystemService *>(this)));
    return true;
}

// 0x50bb10: the job queues emptied, the listeners dropped, the edited family released and its members forgotten, the
// caches reset.
bool cTSCASSystem::Shutdown()
{
    mNewSims.clear();
    mChildren.clear();
    mOutfitJobs.clear();
    cIGZMessageTarget2 *const target = this;
    mMessageIds.RemoveNotifications(target, nullptr);
    mEditedFamily.Assign(nullptr);
    mEditedMembers.clear();
    ResetCaches();
    return rz::cRZSystemService::Shutdown(); // the base's (shared): true
}

// 0x506720 (744 B): one step of the first queue that has a job (children, then new sims, then outfits). A finished child
// or new sim queues its outfit job (or files false for its id when it failed); a finished outfit job files its outcome.
bool cTSCASSystem::OnTick(uint32_t counter)
{
    if (!mChildren.empty()) {
        ChildJob &job = mChildren.front();
        if (!StepChildJob(&job)) {
            if (job.done) {
                OutfitJob next(job.character->GetGUID(), kChildOutfitKind);
                next.neighbor = job.neighbor;
                next.outfit = job.outfit;
                next.character = job.character;
                mOutfitJobs.push_back(next);
            } else {
                mResults[SimId(job.neighbor.Get())] = false;
            }
            mChildren.pop_front();
        }
    } else if (!mNewSims.empty()) {
        NewSimJob &job = mNewSims.front();
        if (!StepNewSimJob(&job)) {
            if (job.done) {
                OutfitJob next(job.character->GetGUID(), job.outfitKind);
                next.neighbor = job.neighbor;
                next.outfit = job.outfit;
                next.character = job.character;
                mOutfitJobs.push_back(next);
            } else {
                mResults[SimId(job.neighbor.Get())] = false;
            }
            mNewSims.pop_front();
        }
    } else if (!mOutfitJobs.empty()) {
        OutfitJob &job = mOutfitJobs.front();
        if (!StepOutfitJob(&job)) {
            mResults[SimId(job.neighbor.Get())] = job.result;
            mOutfitJobs.pop_front();
        }
    }
    return rz::cRZSystemService::OnTick(counter); // the base's (shared): true
}

// ---- cIGZMessageTarget2 ----

// 0x5015c0: entering CAS fills the type caches, drops the face data and enters CAS mode; leaving it (keeping the edited
// family: its members' outfits re-run first and it is released; or dropping its id) clears the query and name caches and
// leaves CAS mode.
bool cTSCASSystem::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<ifaces::cIGZMessage2Standard> m;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMessageIid, m.AsPPVoid())) return false;
    switch (m->GetType()) {
    case kEnterCAS:
        FillTypeCaches();
        BodyParts()->ClearData(kAllFaceData);
        EnterCASMode();
        break;
    case kRefreshUI:
        BodyParts()->ClearData(kAllFaceData);
        break;
    case kContentChanged:
        ResetCaches();
        break;
    case kLeaveCASKeep:
        for (const uint32_t guid : mEditedMembers) RunOutfitJob(guid, kSaveFaceSkins | kEveryAge, nullptr, nullptr, 1);
        mEditedFamily.Assign(nullptr);
        mQueries.clear();
        mNamedKeysA.clear();
        LeaveCASMode();
        break;
    case kLeaveCAS:
        mEditedSimId = 0xffffffff;
        mQueries.clear();
        mNamedKeysA.clear();
        LeaveCASMode();
        break;
    default:
        return false;
    }
    return true;
}

// ---- CAS mode ----

namespace {
constexpr uint32_t kCASOption = 0x21; // the simulator's global CAS mode marks
constexpr uint32_t kCASOptionBits = 6;
constexpr uint32_t kCASObjectDetail = 3; // the display settings CAS mode wants
constexpr uint32_t kCASReflection = 1;
constexpr const char *kObjectDetail = "ObjectDetail";
constexpr const char *kReflection = "Reflection";
constexpr const char *kFreeWill = "freeWill";
using SettingsRef = cRZAutoRefCount<cIGZPropertySetString>;
// The settings service; none without a framework.
void QuerySettings(SettingsRef &settings)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kSettingsId, kSettingsIid, settings.AsPPVoid());
}
void SetSetting(cIGZPropertySetString *settings, const char *name, uint8_t value)
{
    GZServiceString text(name);
    gz::AnyBoolean any(value);
    settings->SetProperty(&text, static_cast<cIGZAny *>(&any));
}

// Whether the settings have `name`; its value (as it was when they do not).
bool GetSetting(cIGZPropertySetString *settings, const char *name, gz::AnyBoolean &value)
{
    GZServiceString text(name);
    return settings->GetPropertyValue(&text, static_cast<cIGZAny *>(&value));
}
ifaces::cTSSimulator *Simulator() { return static_cast<ifaces::cTSSimulator *>(GetCachedSimulator()); }
// The display settings, or none without an app.
cITSConfigurationManager *DisplaySettings()
{
    cITSGlobals *const app = TSGlobals();
    return app ? static_cast<cITSConfigurationManager *>(app->GetConfigurationManager()) : nullptr;
}
} // namespace

// 0x50b960 (424 B). The settings are used without a null test, as the original does.
void cTSCASSystem::EnterCASMode()
{
    SettingsRef settings;
    mInCASMode = true;
    QuerySettings(settings);
    {
        gz::AnyBoolean freeWill(0);
        GetSetting(settings.Get(), kFreeWill, freeWill); // found or not: the byte as it is
        mFreeWill = freeWill.mValue;
    }
    if (mFreeWill) SetSetting(settings.Get(), kFreeWill, 0);
    ifaces::cTSSimulator *const simulator = Simulator();
    mSavedOption21 = static_cast<uint16_t>(simulator->GetGlobal(kCASOption));
    simulator->SetGlobal(kCASOption, mSavedOption21 | kCASOptionBits);
    if (cITSConfigurationManager *const display = DisplaySettings()) {
        display->GetOptionValue(kObjectDetail, &mObjectDetail);
        display->GetOptionValue(kReflection, &mReflection);
        if (mObjectDetail != kCASObjectDetail) display->SetOptionValue(kObjectDetail, kCASObjectDetail);
        if (mReflection != kCASReflection) display->SetOptionValue(kReflection, kCASReflection);
    }
}

// 0x50b830 (293 B).
void cTSCASSystem::LeaveCASMode()
{
    SettingsRef settings;
    mInCASMode = false;
    QuerySettings(settings);
    if (mFreeWill) SetSetting(settings.Get(), kFreeWill, mFreeWill);
    Simulator()->SetGlobal(kCASOption, mSavedOption21);
    if (cITSConfigurationManager *const display = DisplaySettings()) {
        if (mObjectDetail != kCASObjectDetail) display->SetOptionValue(kObjectDetail, mObjectDetail);
        if (mReflection != kCASReflection) display->SetOptionValue(kReflection, mReflection);
    }
}

// ---- cITSCASSystem: implemented slots ----

// 0x50b590 (442 B): holds the family, forgets the members; with a family: its id, each object of its group 1 handed back
// to it, then the ids of its members it says it has are listed.
bool cTSCASSystem::SetEditedSim(void *family)
{
    mEditedFamily.Assign(static_cast<cITSFamily *>(family));
    mEditedMembers.clear();
    if (!mEditedFamily) return false;
    mEditedSimId = mEditedFamily->GetFamilyId();
    ServiceRefVector objects{};
    mEditedFamily->CollectObjectsOfGroup1(&objects);
    for (void **it = objects.mFirst; it != objects.mLast; ++it) mEditedFamily->AddObjectToGroup1(*it);
    const uint32_t count = mEditedFamily->CountMembers(kCountedMembers);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t guid = mEditedFamily->GetMemberId(static_cast<int32_t>(i));
        if (mEditedFamily->HasMemberId(guid)) mEditedMembers.push_back(guid);
    }
    objects.ReleaseAndFree();
    return true;
}

OutfitJob::OutfitJob(uint32_t guid_, uint32_t kind_) : guid(guid_), kind(kind_) {}

// 0x50b750 (211 B): an outfit job worked to the end at once, then what the outfit remembers of its parts forgotten; the
// job's outcome.
bool cTSCASSystem::RunOutfitJob(uint32_t guid, uint32_t kind, const SkinKey *hairTone, const SkinKey *skinTone,
                                uint32_t reloadRecord)
{
    OutfitJob job(guid, kind);
    job.hasHairTone = hairTone != nullptr;
    if (hairTone) job.hairTone = *hairTone;
    job.hasSkinTone = skinTone != nullptr;
    if (skinTone) job.skinTone = *skinTone;
    job.reloadRecord = static_cast<uint8_t>(reloadRecord);
    while (StepOutfitJob(&job)) {
    }
    if (job.outfit) job.outfit->ClearVariantCache();
    return job.result;
}

// 0x5008b0: no job queued.
bool cTSCASSystem::IsIdle() { return mChildren.empty() && mNewSims.empty() && mOutfitJobs.empty(); }

// 0x50b3d0 (437 B): a finished job's outcome by sim id (false and *out false when none was filed).
bool cTSCASSystem::GetResult(uint32_t simId, bool *out)
{
    *out = false;
    const auto it = mResults.find(simId);
    if (it == mResults.end()) return false;
    *out = it->second;
    return true;
}

// 0x504aa0 (522 B): cached by the key's group. The content registry answers first (the resource's entry, zero meaning "not
// the default"); else whether the resource, a skin's shared part or an outfit, has a creator.
bool cTSCASSystem::IsNotDefault(const SkinKey *key)
{
    const uint32_t group = key->group;
    const auto it = mNotDefault.find(group);
    if (it != mNotDefault.end()) return it->second;
    bool value = false;
    int16_t entry;
    if (ContentRegistry()->FindEntryForResource(ResourceKey(key), &entry)) {
        value = entry == 0;
    } else {
        CASRef resource;
        if (GetResource(Persist(), ResourceKey(key), kResourceIid, resource)) {
            cRZAutoRefCount<cITSSkinEntryBase> skin;
            cRZAutoRefCount<cITSSimOutfitData> outfit;
            if (resource->QueryInterface(cITSSkinEntryBase::kInterfaceId, skin.AsPPVoid()))
                value = KeysDiffer(AsSkinKey(skin->GetCreator()), ZeroKey());
            else if (resource->QueryInterface(cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid()))
                value = KeysDiffer(AsSkinKey(outfit->GetCreator()), ZeroKey());
        }
    }
    mNotDefault.emplace(key->group, value);
    return value;
}

// 0x500cd0: custom content, or not the default.
bool cTSCASSystem::IsCustomOrNotDefault(const SkinKey *key) { return IsCustomKey(key) || IsNotDefault(key); }

// 0x50a980: an outfit saved with the lot is taken out of the bin catalog; of other content, when it is not the default,
// everything its package holds is dropped (RefreshContent).
bool cTSCASSystem::DeleteContent(const SkinKey *key)
{
    if (IsCustomKey(key)) {
        if (!IsCustomKey(key)) return false;
        cITSBinCatalog *const catalog = Bins();
        return catalog && catalog->RemoveOutfit(key);
    }
    if (!IsNotDefault(key)) return false;
    return RefreshContent(key);
}

// 0x500d00: the type caches marked unfilled; the query, type and first name caches emptied (not the second).
bool cTSCASSystem::ResetCaches()
{
    mCachesFilled = false;
    mQueries.clear();
    mTypes.clear();
    mNamedKeysA.clear();
    return true;
}

// 0x50a970 -> 0x502dc0 (128 B): the skin catalog's entry, else the persist system's resource (cached in 0x10dac1c).
bool cTSCASSystem::LoadResource(const SkinKey *key, uint32_t iid, void **out)
{
    if (Skins()->ApplyEntry(key, iid, out)) return true;
    void *&persist = ts2_rva_10dac1c;
    if (!persist) persist = Persist();
    return static_cast<ifaces::cITSPersistSystem *>(persist)->GetResource(AsKey16(ResourceKey(key)), iid, out, 0u, 0u);
}

// 0x501d20 (164 B): the outfit's face shown, then written to a file as the face of its age (the first matching bit) and
// gender; then the face data is dropped.
bool cTSCASSystem::ExportFace(const char *path, void *outfit, uint32_t ages, uint32_t genders)
{
    cITSCASBodyPartSystem *const bodyParts = BodyParts();
    uint32_t age = 3;
    if (ages & kAgeToddler) age = 0;
    else if (ages & kAgeChild) age = 1;
    else if (ages & kAgeTeen) age = 2;
    else if (ages & kAgeYoungAdult) age = 7;
    else if (ages & kAgeAdult) age = 3;
    else if (ages & kAgeElder) age = 4;
    uint32_t gender = 2;
    if (genders & kFemale) gender = 1;
    else if (genders & kMale) gender = 0;
    ShowFace(outfit, 1);
    bodyParts->ExportFaceObj(path, age, gender);
    bodyParts->ClearData(kAllFaceData);
    return true;
}

// 0x500d30 (280 B): the record of the outfit stored with each member of the family (iid 0x8ceec300), its rollback ended.
void cTSCASSystem::ReloadOutfits(void *family)
{
    auto *const members = static_cast<cITSFamily *>(family);
    cITSGlobals *const app = TSGlobals();
    ifaces::cITSPersistSystem *const persist = Persist();
    ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
    if (!persist || !neighbors) return;
    const auto count = static_cast<int32_t>(members->CountMembers(kCountedMembers));
    for (int32_t i = 0; i < count; ++i) {
        auto *const neighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(members->GetMemberId(i)));
        if (!neighbor) continue;
        cITSObjectSelector *const character = CharacterOf(neighbor);
        if (!character) continue;
        const SkinKey key = OutfitKey(character);
        cRZAutoRefCount<cITSPersistDBSegmentWithRollback> record;
        persist->FindSegment(ResourceKey(&key), cITSPersistDBSegmentWithRollback::kIid, record.AsPPVoid());
        if (record) record->EndRollback();
    }
}

// 0x504910 (190 B): QueryFragments without a bin, into a vector of its own.
bool cTSCASSystem::HasFragments(uint32_t kind, int32_t a4, uint32_t a8, uint32_t a9, const SkinKey *keyA,
                                const SkinKey *keyB, uint32_t a7)
{
    CASItemVector items;
    return QueryFragments(nullptr, &items, kind, a4, keyA, keyB, a7, a8, a9, 0xfffffffe, 0) != 0;
}

// 0x5039b0 (1122 B): the fragments of a kind for these arguments (GetSkinFragments), remembered by kind when no bin is given: an
// earlier query with the same arguments (the zero key third, the custom-content setting) answers from its copy. The
// count of fragments.
int32_t cTSCASSystem::QueryFragments(void *bin, CASItemVector *out, uint32_t kind, int32_t a4, const SkinKey *keyA,
                                     const SkinKey *keyB, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10, uint32_t)
{
    std::list<FragmentQuery> &queries = mQueries[kind];
    FragmentQuery query{};
    query.allowCustom = AllowCustomContent();
    query.bin.Assign(static_cast<cIGZUnknown *>(bin));
    query.kind = kind;
    query.arg4 = a4;
    query.keyA = keyA ? *keyA : *ZeroKey();
    query.keyB = keyB ? *keyB : *ZeroKey();
    query.args[0] = a7;
    query.args[1] = a8;
    query.args[2] = a9;
    query.args[3] = a10;
    query.keyC = *ZeroKey();
    query.count = 0;
    if (!bin) {
        for (FragmentQuery &known : queries) {
            if (known.bin.Get() != query.bin.Get() || known.kind != query.kind || known.arg4 != query.arg4) continue;
            if (KeysDiffer(&known.keyA, &query.keyA) || KeysDiffer(&known.keyB, &query.keyB)) continue;
            if (std::memcmp(known.args, query.args, sizeof(query.args)) != 0) continue;
            if (KeysDiffer(&known.keyC, &query.keyC) || known.allowCustom != query.allowCustom) continue;
            if (out != &known.items) out->assign(known.items.begin(), known.items.end());
            return known.count;
        }
    }
    GetSkinFragments(bin, out, kind, uint32_t(a4), keyA, keyB, a7, a8, a9, a10, nullptr);
    query.count = int32_t(out->size());
    query.items.assign(out->begin(), out->end());
    if (!bin) queries.push_back(query);
    return query.count;
}

// 0x505de0 (449 B): the hair the key names worn in one category (by its index) or, for 13, in every one but the skipped
// ones: the skin FindSkinPart answers for the outfit's ages, genders and tones (asked in reverse), or none.
bool cTSCASSystem::ApplyParts(void *target, const SkinKey *key, uint32_t categoryIndex)
{
    if (!target) return false;
    auto *const outfit = static_cast<cITSSimOutfitData *>(target);
    cRZAutoRefCount<cITSSkinEntry> hair;
    const bool loaded = LoadResource(key, cITSSkinEntry::kInterfaceId, hair.AsPPVoid());
    if (!loaded) return false;
    const auto apply = [&](uint32_t category) {
        const SkinKey *const hairTone = AsSkinKey(outfit->GetHairTone());
        const SkinKey *const skinTone = AsSkinKey(outfit->GetSkinTone());
        const uint32_t genders = outfit->GetGenders();
        const uint32_t ages = outfit->GetAges();
        auto *const found =
            static_cast<cITSSkinEntry *>(FindSkinPart(category, hair.Get(), ages, genders, skinTone, hairTone, 1));
        if (found) outfit->SetPartKey(kPartHair, category, found->GetSkinEntryBase()->GetKey());
        else outfit->ClearPartKeys(kPartHair, category);
    };
    if (categoryIndex == kEveryCategory) {
        for (uint32_t i = 0; hair && i < kOutfitCategoryCount; ++i) {
            const uint32_t category = 1u << i;
            if (!(category & kSkippedCategories)) apply(category);
        }
    } else {
        apply(1u << (categoryIndex & 31));
    }
    return loaded;
}

// 0x5008e0 (197 B): the settings service's "allowCustomContent" (true when there is no service or no such setting).
uint8_t __cdecl cTSCASSystem::AllowCustomContent()
{
    SettingsRef settings;
    QuerySettings(settings);
    gz::AnyBoolean allow(0);
    if (settings && GetSetting(settings.Get(), "allowCustomContent", allow)) return allow.mValue; // the raw byte
    return 1;
}

// 0x506a10 (619 B): once (until ResetCaches), with the type cache on: every type CAS shows gathered (and cached) in the
// set's order.
bool cTSCASSystem::FillTypeCaches()
{
    if (mCachesFilled) return true;
    mCachesFilled = true;
    if (!mCacheTypes) return true;
    Bins();
    std::set<uint32_t> types;
    for (uint32_t type : {kBinClothing, kBinCosmetics, kBinModifier, kBinGameSim, kBinGenetics, kBinGamePetBreed,
                          kBinGamePetCoat, kBinGameBodyOptions, kBinSpecialOutfit})
        types.insert(type);
    for (uint32_t type : types) {
        CASItemVector items;
        GatherByType(&items, type, nullptr);
    }
    return true;
}

// 0x50a590 (511 B): the fragments of a bin (or of a type) whose outfit has a bit of each mask, has each tone given (unless
// its own is the zero key), and is not custom content when that is not allowed; each kept outfit gets the hair it misses.
bool cTSCASSystem::FilterFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t species,
                                   const SkinKey *skinTone, const SkinKey *hairTone, uint32_t type)
{
    if (!out) return false;
    out->clear();
    CASItemVector items;
    const bool gathered = bin ? GatherFromBin(&items, static_cast<cITSBinInfo *>(bin), nullptr)
                              : GatherByType(&items, type, nullptr);
    if (!gathered) return false;
    const uint8_t allowCustom = AllowCustomContent();
    for (const CASItem &item : items) {
        auto *const outfit = static_cast<cITSSimOutfitData *>(item.refs[CASItem::kRefOutfit].Get());
        if (!outfit) continue;
        if (!(ages & outfit->GetAges()) || !(genders & outfit->GetGenders()) || !(species & outfit->GetSpecies())) continue;
        if (skinTone && KeysDiffer(AsSkinKey(outfit->GetSkinTone()), ZeroKey()) &&
            KeysDiffer(skinTone, AsSkinKey(outfit->GetSkinTone())))
            continue;
        if (hairTone && KeysDiffer(AsSkinKey(outfit->GetHairTone()), ZeroKey()) &&
            KeysDiffer(hairTone, AsSkinKey(outfit->GetHairTone())))
            continue;
        if (!allowCustom && item.flag) continue;
        outfit->FillMissingHair();
        out->push_back(item);
    }
    return !out->empty();
}

// ---- the gathers ----
bool cTSCASSystem::GatherByType(CASItemVector *out, uint32_t type, cITSFragEntryFilter *filter)
{
    if (!out) return false;
    if (!mCachesFilled) FillTypeCaches();
    out->clear();
    auto cached = mTypes.find(type);
    if (mCacheTypes) {
        if (cached == mTypes.end()) {
            FillTypeCache(type);
            cached = mTypes.find(type);
        }
        if (cached == mTypes.end()) return false;
        const CASItemVector &items = cached->second;
        if (!filter) {
            if (out != &items) out->assign(items.begin(), items.end());
            return !out->empty();
        }
        for (const CASItem &item : items)
            if (filter->AcceptItem(&item)) out->push_back(item);
        return !out->empty();
    }
    Persist(); // asked for, not used
    cITSBinCatalog *const catalog = Bins();
    cTSCASBinFilter bins(type);
    BinList fragments;
    catalog->GetAllFragments(&fragments, &bins, filter->GetFilter());
    for (const BinRef &fragment : fragments) {
        CASItem item{};
        if (GatherItem(type, static_cast<cITSSimFragment *>(fragment.Get()), &item)) out->push_back(item);
    }
    return !out->empty();
}

bool cTSCASSystem::GatherFromBin(CASItemVector *out, cITSBinInfo *bin, cITSFragEntryFilter *filter)
{
    if (!out || !bin) return false;
    out->clear();
    Persist(); // asked for, not used
    cITSBinCatalog *const catalog = Bins();
    BinList fragments;
    if (!filter) {
        cTSDuplicateObjectFragmentFilter once;
        catalog->GetBinFragments(bin, &fragments, &once);
    } else {
        catalog->GetBinFragments(bin, &fragments, filter->GetFilter());
    }
    const uint32_t type = bin->GetTypeMask();
    for (const BinRef &fragment : fragments) {
        CASItem item{};
        if (GatherItem(type, static_cast<cITSSimFragment *>(fragment.Get()), &item)) out->push_back(item);
    }
    return !out->empty();
}

void cTSCASSystem::FillTypeCache(uint32_t type)
{
    if (!mCacheTypes) return;
    Persist(); // asked for, not used
    cITSBinCatalog *const catalog = Bins();
    cTSCASBinFilter bins(type);
    cTSDuplicateObjectFragmentFilter once;
    BinList fragments;
    catalog->GetAllFragments(&fragments, &bins, &once);
    CASItemVector &items = mTypes[type];
    items.clear();
    for (const BinRef &fragment : fragments) {
        CASItem item{};
        if (GatherItem(type, static_cast<cITSSimFragment *>(fragment.Get()), &item)) items.push_back(item);
    }
}

bool cTSCASSystem::GatherItem(uint32_t type, cITSSimFragment *fragment, CASItem *item)
{
    if (!fragment) return false;
    // The place is emptied first, then the fragment's key asked, then the resource loaded into the place.
    const auto load = [&](CASItem::RefSlot place, uint32_t iid) {
        void **const out = item->refs[place].AsPPVoid();
        return cTSCASSystem::LoadResource(AsSkinKey(&fragment->GetObjectKey()), iid, out);
    };
    bool loaded;
    switch (type) {
    case kBinGameSim: case kBinGameNpcSim: case kBinGamePetBreed: case kBinGamePetCoat: case kBinBreedCollection:
        loaded = load(CASItem::kRefOutfit, cITSSimOutfitData::kInterfaceId);
        break;
    case kBinCosmetics: loaded = load(CASItem::kRefOverlay, cITSSkinEntryBase::kInterfaceId); break;
    case kBinArchetype: loaded = load(CASItem::kRefArchetype, 0x8c93e358); break;
    case kBinModifier: loaded = load(CASItem::kRefModifier, 0x0c93e3da); break;
    case kBinClothing: loaded = load(CASItem::kRefBinSkin, cITSSkinEntry::kInterfaceId); break;
    case kBinGameBodyOptions: loaded = load(CASItem::kRefBodyOptions, 0xd1954459); break;
    case kBinGenetics:
        if (!load(CASItem::kRefSkinTone, 0x4c15807c) && !load(CASItem::kRefSkinToneAlt, 0x8c1580ae)) return false;
        loaded = true;
        break;
    case kBinSpecialOutfit: loaded = LoadByKeyType(AsSkinKey(&fragment->GetObjectKey()), item); break;
    default: return false;
    }
    if (!loaded) return false;
    item->refs[CASItem::kRefFragment].Assign(fragment);
    item->flag = fragment->GetProduct() == 0;
    return true;
}

bool cTSCASSystem::LoadByKeyType(const SkinKey *key, CASItem *item)
{
    const auto load = [&](CASItem::RefSlot place, uint32_t iid) {
        return cTSCASSystem::LoadResource(key, iid, item->refs[place].AsPPVoid());
    };
    switch (key->type) {
    case 0x0c93e3de: return load(CASItem::kRefModifier, 0x0c93e3da);
    case 0x2c1fd8a1: case 0x0c1fe246: return load(CASItem::kRefOverlay, cITSSkinEntryBase::kInterfaceId);
    case 0x4c158081: return load(CASItem::kRefSkinTone, 0x4c15807c);
    case 0x8c1580b5: return load(CASItem::kRefSkinToneAlt, 0x8c1580ae);
    case 0x8c93e35c: return load(CASItem::kRefArchetype, 0x8c93e358);
    case kOutfitResourceType: return load(CASItem::kRefOutfit, cITSSimOutfitData::kInterfaceId);
    case 0xd1954460: return load(CASItem::kRefBodyOptions, 0xd1954459);
    case kSkinResourceType: return load(CASItem::kRefBinSkin, cITSSkinEntry::kInterfaceId);
    default: return false;
    }
}

// 0x501dd0 (416 B): the bins the catalog lists through a name filter, in order until one answers: each bin's string set
// has the bin's name (read into one string reused for every bin); on a name equal to `name` without case, the bin's
// QueryInterface for `iid` is the answer.
bool cTSCASSystem::FindBinByName(const char *name, uint32_t iid, void **out)
{
    cITSBinCatalog *const catalog = Bins();
    ifaces::cITSPersistSystem *const persist = Persist();
    cTSBinNameFilter filter;
    cRZString binName; // freed after the list, as the original does
    BinList bins;
    catalog->GetBins(&bins, &filter);
    bool found = false;
    for (auto at = bins.begin(); at != bins.end() && !found; ++at) {
        auto *const bin = static_cast<cITSBinInfo *>(at->Get());
        cRZAutoRefCount<cITSStringSet> names;
        if (GetResource(persist, &bin->GetStringSetKey(), cITSStringSet::kIid, names)) {
            names->GetStringInto(&binName, bin->GetStringIndex(), -1);
            if (_stricmp(binName.ToChar(), name) == 0) found = bin->QueryInterface(iid, out);
        }
    }
    return found;
}

CASItem *__fastcall CASItemAdapters::GrowAndInsert(CASItemVector *self, void *, CASItem *where, const CASItem &item)
{
    return &*self->insert(self->begin() + (where - self->data()), item);
}
void __fastcall CASItemAdapters::CopyConstruct(void *, void *, CASItem *memory, const CASItem &item) { ::new (memory) CASItem(item); }
CASItem *__fastcall CASItemAdapters::Construct(CASItem *memory, void *, const CASItem &item) { return ::new (memory) CASItem(item); }
CASItem *__fastcall CASItemAdapters::Assign(CASItem *self, void *, const CASItem &item) { return &(*self = item); }
void __fastcall CASItemAdapters::Destroy(CASItem *self, void *) { self->~CASItem(); }
CASItem *__cdecl CASItemAdapters::Allocate(GZServiceAllocator<CASItem> &allocator, const uint32_t &count) { return allocator.allocate(count); }
CASItem *__cdecl CASItemAdapters::UninitializedCopy(const CASItem *first, const CASItem *last, CASItem *memory, GZServiceAllocator<CASItem> &)
{
    return std::uninitialized_copy(first, last, memory);
}

bool __fastcall cTSCASSystemAdapters::GatherByType(cTSCASSystem *self, void *, CASItemVector *out, uint32_t type,
                                                   cITSFragEntryFilter *filter)
{
    return self->GatherByType(out, type, filter);
}
bool __fastcall cTSCASSystemAdapters::GatherFromBin(cTSCASSystem *self, void *, CASItemVector *out, cIGZUnknown *bin,
                                                    cITSFragEntryFilter *filter)
{
    return self->GatherFromBin(out, static_cast<cITSBinInfo *>(bin), filter);
}
void __fastcall cTSCASSystemAdapters::FillTypeCache(cTSCASSystem *self, void *, uint32_t type) { self->FillTypeCache(type); }
bool __fastcall cTSCASSystemAdapters::LoadByKeyType(cTSCASSystem *self, void *, const SkinKey *key, CASItem *item)
{
    return self->LoadByKeyType(key, item);
}

// ---- cITSCASSystem: creating sims (slots 5 and 6, lane JS) ----

namespace {
// The templates the neighbour manager builds a Sim from, by species index (human, large dog, small dog, cat).
constexpr uint32_t kSpeciesTemplates[4] = {0x7fd96b54, 0x0f83c946, 0x111d8fff, 0x911d900a};
constexpr uint32_t kAnyKind = 0xffffffff;    // CreateSim / CreateChild: the template of the species
constexpr uint32_t kWorldModeA = 0x0bea28c2; // the game state controller's modes in which a created Sim is marked
constexpr uint32_t kWorldModeB = 0x2c1805b0;

// Whether the game is in one of those modes (the controller asked again for each test).
bool InMarkedWorld(cITSGlobals *app)
{
    if (!app->GetGameStateController()) return false;
    return app->GetGameStateController()->GetModeId() == kWorldModeA || app->GetGameStateController()->GetModeId() == kWorldModeB;
}

// Whether two outfits are for the same ages and genders, and for the same species.
bool IsForSameAgesAndGenders(cITSSimOutfitData *outfit, cITSSimOutfitData *other)
{
    const uint32_t otherAges = other->GetAges();
    if (outfit->GetAges() != otherAges) return false;
    const uint32_t otherGenders = other->GetGenders();
    return outfit->GetGenders() == otherGenders;
}
bool IsForSameSpecies(cITSSimOutfitData *outfit, cITSSimOutfitData *other)
{
    const uint32_t otherSpecies = other->GetSpecies();
    return outfit->GetSpecies() == otherSpecies;
}
} // namespace

// An outfit job for a new Sim worked to the end at once; `askCharacter`: after each step that leaves it running the job's
// neighbour is asked for its character (CreateSim only). Its outcome.
bool cTSCASSystem::RunOutfitNow(cITSNeighbor *neighbor, uint32_t kind, bool askCharacter)
{
    OutfitJob job(CharacterOf(neighbor)->GetGUID(), kind);
    while (StepOutfitJob(&job))
        if (askCharacter && job.neighbor) job.neighbor->GetPersonData();
    return job.result;
}

// 0x5011d0 (984 B; ret 0x20). The neighbour manager makes a neighbour from a template; none: -1. The job (species -1 as 0;
// `extra` in its list) is then either queued (an earlier outcome for the sim's id dropped) or, with `now`'s low byte,
// stepped to the end with its outfit job: -1 when either fails. The sim's id.
int32_t cTSCASSystem::CreateSim(int32_t species, uint32_t ages, uint32_t genders, uint32_t skinTone, uint32_t templateId,
                                uint32_t outfitKind, void *extra, uint32_t now)
{
    cITSGlobals *const app = TSGlobals();
    Persist(); // asked for, not used
    if (!app) return -1;
    ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
    app->GetObjectTable(); // asked, the answers not used
    app->GetGeneticsManager();
    const bool marked = InMarkedWorld(app);
    if (templateId == kAnyKind && static_cast<uint32_t>(species) < 4) templateId = kSpeciesTemplates[species];
    cRZAutoRefCount<cITSNeighbor> neighbor;
    neighbors->CreateUserNeighbor(neighbor.AsPPVoid(), templateId, marked, 1u, 0u);
    if (!neighbor) return -1;
    NewSimJob job{};
    job.species = species == -1 ? 0 : species;
    job.ages = ages;
    job.genders = genders;
    job.skinTone = skinTone;
    job.outfitKind = outfitKind;
    job.neighbor = neighbor;
    if (extra) job.extras.push_back(cRZAutoRefCount<cITSSimOutfitData>(static_cast<cITSSimOutfitData *>(extra)));
    if (static_cast<uint8_t>(now) == 0) {
        if (mResults.find(SimId(neighbor.Get())) != mResults.end()) mResults.erase(SimId(neighbor.Get()));
        mNewSims.push_back(job);
        return static_cast<int32_t>(SimId(neighbor.Get()));
    }
    while (StepNewSimJob(&job)) {
    }
    if (!job.done || !RunOutfitNow(neighbor.Get(), outfitKind, true)) return -1;
    return static_cast<int32_t>(SimId(neighbor.Get()));
}

// 0x5083b0 (2081 B). The app (none: false), the persist system, the body part system and the app's neighbours, objects and
// genetics asked first. Each call runs the job's state and moves it on:
//   0: the character held; a new outfit made, keyed into the character's file and cached;
//   1: the outfit's species, the body part system told; ages / genders the outfit picks when -1, both set and written into
//      the neighbour's attributes; its skeleton; a personality drawn; the wants' aspiration score reset;
//   2: the outfit's look: the face taken from an extra outfit for the same Sims, a skin tone (1..4), what is missing at
//      random, those extras merged in (each released), the fitness attributes, and the face data kept when every face shown
//      succeeded;
//   3: for a human the outfit's hair put on in every category; 4: its genes: a DNA record of the outfit's look;
//   5: with kFillNames the names, then the character named "<first> - <last>"; 6: family ties of a Sim with that id dropped;
//   7: done (false).
bool cTSCASSystem::StepNewSimJob(NewSimJob *job)
{
    cITSGlobals *const app = TSGlobals();
    ifaces::cITSPersistSystem *const persist = Persist();
    cITSCASBodyPartSystem *const bodyParts = BodyParts();
    if (!app) return false;
    app->GetNeighborManager();
    app->GetObjectTable();
    nTSGenetics::cITSGeneticsManager *const genetics = Genetics(app);
    const auto simId = [job] { return static_cast<int16_t>(job->neighbor->GetId()); };
    const auto setAttribute = [job](int32_t index, uint32_t value) {
        job->neighbor->SetAttribute(index, static_cast<uint16_t>(value));
    };
    switch (job->state) {
    case 0: {
        ++job->state;
        job->character.Assign(CharacterOf(job->neighbor.Get()));
        cITSObjectFileRef *const file = job->character->GetSourceFileRef();
        GZCOM()->GetClassObject(kOutfitResourceType, cITSSimOutfitData::kInterfaceId, job->outfit.AsPPVoid());
        job->outfit->SetType(kOutfitResourceType);
        job->outfit->SetInstance(1u);
        job->outfit->SetGroup(file->GetGroup());
        job->outfit->SetContentGroup(file->GetGroup());
        ResourceManager(persist)->CacheResource(job->outfit.Get());
        break;
    }
    case 1: {
        ++job->state;
        job->outfit->SetSpecies(AgeIndexBit(static_cast<uint32_t>(job->species)));
        bodyParts->SetAge(job->outfit->GetSpecies());
        if (job->ages == UINT32_MAX) {
            job->outfit->SetValidParts(~uint32_t{kAspectAges});
            job->outfit->RandomizeMissing(kAnySkinFlags, kOneSimsOwn | kHidden);
            job->ages = job->outfit->GetAges();
        }
        if (job->genders == UINT32_MAX) {
            job->outfit->SetValidParts(~uint32_t{kAspectGenders});
            job->outfit->RandomizeMissing(kAnySkinFlags, kOneSimsOwn | kHidden);
            job->genders = job->outfit->GetGenders();
        }
        job->outfit->SetAges(job->ages);
        job->outfit->SetGenders(job->genders);
        setAttribute(kSpeciesAttribute, static_cast<uint32_t>(job->species));
        uint32_t age = 0x33;
        switch (job->ages) {
        case kAgeToddler: age = 2; break;
        case kAgeChild: age = 3; break;
        case kAgeTeen: age = 0x10; break;
        case kAgeAdult: age = 0x13; break;
        case kAgeBaby: age = 1; break;
        case kAgeYoungAdult: age = 0x13; break;
        }
        setAttribute(kAgeAttribute, age);
        if (job->ages == kAgeYoungAdult) setAttribute(kYoungAdultAttribute, 1);
        setAttribute(kGenderAttribute, job->genders == kFemale ? 1u : 0u);
        job->outfit->SelectDefaultSkeleton();
        genetics->RandomizePersonality(simId());
        if (app->GetWantFearService())
            app->GetWantFearService()->SetNeighborAspirationScore(As<ifaces::cITSNeighbor>(job->neighbor.Get()), 0, 1u);
        break;
    }
    case 2: {
        job->outfit->SetValidParts(~uint32_t{kAspectClothes});
        job->outfit->RandomizeMissing(kUseByDefault, 0u);
        job->outfit->SetValidParts(
            job->species == 0
                ? ~uint32_t{kAspectHairTone | kAspectHair | kAspectFace | kAspectAccessories | kAspectClothes}
                : ~uint32_t{kAspectFace | kAspectAccessories | kAspectClothes | kAspectCoatShape | kAspectCoatLayers | kAspectCoatFlags});
        // An extra for the same Sims that has a face: the outfit is taken to have one, so none is drawn.
        for (auto it = job->extras.begin(); it != job->extras.end(); ++it) {
            // ORIGINAL-BUG: every pass looks at the first extra, not the one the walk is at.
            cITSSimOutfitData *const extra = job->extras.front().Get();
            if (!extra || !IsForSameAgesAndGenders(job->outfit.Get(), extra)) continue;
            if (!IsForSameSpecies(job->outfit.Get(), extra)) continue;
            if (!(extra->GetValidParts() & kAspectFace)) continue;
            job->outfit->SetValidParts(job->outfit->GetValidParts() | kAspectFace);
            break;
        }
        job->outfit->RandomizeMissing(kAnySkinFlags, kOneSimsOwn | kHidden);
        if (job->skinTone - 1 < 4) {
            job->outfit->SetSkinTone({job->skinTone, 0, 0, 0});
            job->outfit->SetValidParts(job->outfit->GetValidParts() | kAspectSkinTone);
        } else {
            job->outfit->SetValidParts(~uint32_t{kAspectSkinTone});
            job->outfit->RandomizeMissing(kAnySkinFlags, kOneSimsOwn | kHidden);
        }
        // Each extra for the same Sims (first to last, released as it goes) is merged in; one with a face shows it.
        bool shown = true;
        while (!job->extras.empty()) {
            if (cITSSimOutfitData *const extra = job->extras.front().Get()) {
                if (IsForSameAgesAndGenders(extra, job->outfit.Get()) && IsForSameSpecies(job->outfit.Get(), extra)) {
                    job->outfit->MergeFrom(extra);
                    if (extra->GetValidParts() & kAspectFace) shown = Face()->ShowFace(extra, 1);
                }
            }
            job->extras.pop_front();
        }
        if (job->outfit->GetFitness() == 1) {
            setAttribute(kBodyShapeAttribute, 0);
            setAttribute(kFitnessAttribute, 0x10);
        } else if (job->outfit->GetFitness() == 0) {
            setAttribute(kBodyShapeAttribute, 500);
            setAttribute(kFitnessAttribute, 0);
        } else if (job->outfit->GetFitness() == kFitnessFat) {
            setAttribute(kBodyShapeAttribute, 1000);
            setAttribute(kFitnessAttribute, 1);
        }
        job->outfit->SelectSkinToneParts();
        if (shown) BodyParts()->SaveSnapshot(job->character->GetGUID());
        ++job->state;
        break;
    }
    case 3:
        ++job->state;
        if (job->species == 0) {
            const ResourceKeyVector *const hair = job->outfit->FindPartKeys(kPartHair, job->outfit->GetActiveCategory());
            if (hair && !hair->empty()) Face()->ApplyParts(job->outfit.Get(), AsSkinKey(hair->data()), kEveryCategory);
        }
        break;
    case 4: {
        ++job->state;
        cRZAutoRefCount<nTSGenetics::cITSSimDNA> dna;
        genetics->CreateDNA(dna.AsOut());
        genetics->SetDNA(simId(), dna.Get());
        dna->CaptureAppearance(job->outfit.Get(), UINT32_MAX);
        if (job->species == 0) genetics->RandomizeFacialFeatures(simId());
        genetics->SetDNA(simId(), dna.Get());
        break;
    }
    case 5:
        ++job->state;
        if (job->outfitKind & kFillNames) {
            const uint16_t gender = job->genders == kFemale ? 1 : 0;
            if (job->neighbor->GetAttribute(kGenderAttribute) != gender) setAttribute(kGenderAttribute, gender);
            Face()->FillNames(job->character.Get(), job->neighbor.Get());
        }
        NameCharacter(job->character.Get());
        break;
    case 6:
        ++job->state;
        if (app->GetUnidentified84())
            static_cast<ifaces::cITSFamilyRelationshipArray *>(app->GetUnidentified84())->RemoveRelationship(simId());
        break;
    case 7:
        job->done = true;
        ++job->state;
        return false;
    default:
        return false;
    }
    return true;
}

// 0x500e50 (857 B; ret 0x10). Either parent (a neighbour id) missing: -1. With template -1 it is the one of the species of a
// parent drawn at random (none for a neighbour of no or several species: -1), which the job also keeps (human otherwise).
// The neighbour and the job as CreateSim's.
int32_t cTSCASSystem::CreateChild(int32_t parentA, int32_t parentB, uint32_t templateId, uint32_t now)
{
    cITSGlobals *const app = TSGlobals();
    if (!app) return -1;
    ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
    cITSNeighbor *const neighborA = NeighborWithId(neighbors, parentA);
    cITSNeighbor *const neighborB = NeighborWithId(neighbors, parentB);
    if (!neighborA || !neighborB) return -1;
    uint32_t species = kSpeciesHuman;
    if (templateId == kAnyKind) {
        species = (mRandom.RandomUint32Uniform(100) > 50 ? neighborA : neighborB)->GetSpeciesMask();
        switch (species) {
        case kSpeciesHuman: templateId = kSpeciesTemplates[0]; break;
        case kSpeciesLargeDog: templateId = kSpeciesTemplates[1]; break;
        case kSpeciesSmallDog: templateId = kSpeciesTemplates[2]; break;
        case kSpeciesCat: templateId = kSpeciesTemplates[3]; break;
        default: return -1;
        }
    }
    const bool marked = InMarkedWorld(app);
    cRZAutoRefCount<cITSNeighbor> neighbor;
    neighbors->CreateUserNeighbor(neighbor.AsPPVoid(), templateId, marked, 1u, 0u);
    if (!neighbor) return -1;
    ChildJob job{};
    job.parentA = parentA;
    job.parentB = parentB;
    job.species = species;
    job.neighbor = neighbor;
    if (static_cast<uint8_t>(now) == 0) {
        if (mResults.find(SimId(neighbor.Get())) != mResults.end()) mResults.erase(SimId(neighbor.Get()));
        mChildren.push_back(job);
        return static_cast<int32_t>(SimId(neighbor.Get()));
    }
    while (StepChildJob(&job)) {
    }
    if (!job.done || !RunOutfitNow(neighbor.Get(), kChildOutfitKind, false)) return -1;
    return static_cast<int32_t>(SimId(neighbor.Get()));
}

namespace {
// Whether every skin of the list loads and is for the outfit's ages and genders, the category and the part.
bool AllSkinsFit(cITSSimOutfitData *outfit, const ResourceKeyVector &skins, uint32_t part, uint32_t category)
{
    ifaces::cITSPersistSystem *const persist = Persist();
    cRZAutoRefCount<cITSSkinEntry> skin;
    for (const cGZPersistResourceKey &key : skins) {
        if (!GetSkin(persist, &key, skin)) return false;
        const uint32_t ages = skin->GetSkinEntryBase()->GetAge();
        if (!(ages & outfit->GetAges())) return false;
        const uint32_t genders = skin->GetSkinEntryBase()->GetGender();
        if (!(genders & outfit->GetGenders())) return false;
        if (skin->GetCategory() != 0 && !(skin->GetCategory() & category)) return false;
        if (!(skin->GetSkinEntryBase()->GetParts() & part)) return false;
    }
    return true;
}
} // namespace

// 0x502120 (880 B, __cdecl).
bool __cdecl FixOutfitPart(cITSSimOutfitData *outfit, uint32_t part, uint32_t category, uint32_t pickOne)
{
    const ResourceKeyVector *const worn = outfit->FindPartKeys(part, category);
    if (worn && !worn->empty() && outfit->ArePartsAvailable(worn) && AllSkinsFit(outfit, *worn, part, category)) return false;
    const cRZAutoRefCount<cTSOutfitMatchSkinFilter> filter(new cTSOutfitMatchSkinFilter(FilterView(outfit), part, category));
    const bool pick = (pickOne & 0xff) != 0;
    filter->mRequireFlag4 = !pick;
    cITSSkinCatalog *const catalog = Skins();
    cITSSkinFilter *const face = filter.Get();
    if (pick) {
        SkinKey chosen{};
        if (!catalog || !catalog->PickRandomType1(&chosen, face)) return false;
        outfit->SetPartKey(part, category, *ResourceKey(&chosen));
        return true;
    }
    SkinPtrVector found; // not counted
    catalog->FindType1Matching(&found, face, false, -1);
    if (found.empty()) return false;
    outfit->SetPartKey(part, category, static_cast<cITSSkinEntry *>(found.front())->GetSkinEntryBase()->GetKey());
    return true;
}

// 0x502490 (973 B; ret 8).
bool cTSCASSystem::FixOutfitParts(uint32_t simId, uint32_t pickOne)
{
    cITSNeighbor *const neighbor = NeighborOfPersonData(simId);
    if (!neighbor) return false;
    if (neighbor->IsPet() || IsServoNeighbor(neighbor)) return true;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (!OutfitOfNeighbor(neighbor, outfit.AsPPVoid())) return false;
    if (!Skins()->HasType3(AsSkinKey(outfit->GetHairTone()))) {
        const cGZPersistResourceKey hairTone = outfit->GetAges() == kAgeElder ? kGreyHairTone : kBlackHairTone;
        outfit->SetHairTone(hairTone);
    }
    bool changedAny = false;
    bool changedHair = false; // the everyday hair
    uint32_t category = 1;
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i, category <<= 1) {
        if (category & kSkippedCategories) continue;
        if (category == 2 || category == 4) { // no categories of the game's
            outfit->ClearPartKeys(kAllParts, category);
            continue;
        }
        bool changed = false;
        if (category == kCategoryCasual1) {
            if (FixOutfitPart(outfit.Get(), kPartHair, kCategoryCasual1, pickOne)) {
                const SkinKey hair = *AsSkinKey(outfit->FindPartKeys(kPartHair, kCategoryCasual1)->data());
                ApplyParts(outfit.Get(), &hair, kEveryCategory);
                changed = true;
            }
        } else if (!outfit->HasPartKeys(kPartHair, category, false)) {
            outfit->CopyCategory(kCategoryCasual1, category, false, kPartHair);
            changed = true;
        }
        if (!outfit->HasPartKeys(kPartFace, category, false) && category != kCategoryCasual1)
            outfit->CopyCategory(kCategoryCasual1, category, false, kPartFace);
        const bool hasTop = outfit->HasPartKeys(kPartTop, category, false);
        const bool hasBottom = outfit->HasPartKeys(kPartBottom, category, false);
        if (hasTop && hasBottom) {
            changed |= FixOutfitPart(outfit.Get(), kPartTop, category, pickOne);
            changed |= FixOutfitPart(outfit.Get(), kPartBottom, category, pickOne);
        } else {
            changed |= FixOutfitPart(outfit.Get(), kPartBody, category, pickOne);
        }
        if (category == kCategoryMaternity) {
            const uint32_t genders = outfit->GetGenders();
            const uint32_t ages = outfit->GetAges();
            const cRZAutoRefCount<cITSSimOutfitData> drawn(
                static_cast<cITSSimOutfitData *>(PickRandomOutfit(kMaternityDefinition, simId, ages, genders)));
            if (drawn) {
                outfit->CopyPartsFrom(drawn.Get(), kCategoryMaternity, kCategoryMaternity, kPartBody, false);
                changed = true;
            }
        }
        changedAny |= changed;
        if (changed && category == kCategoryCasual1) changedHair = true;
    }
    if (!changedAny) return false;
    outfit->SelectSkinToneParts();
    Persist()->SaveResource(As<ifaces::cIGZPersistResource>(outfit.Get()), nullptr);
    if (changedHair) {
        cITSUIThumbnailService *const thumbnails = ThumbnailService();
        thumbnails->RemoveSimThumbnail(simId);
        cRZAutoRefCount<cIGZBuffer> picture; // made anew and stored; not used here
        thumbnails->GetSimThumbnail(simId, cIGZBuffer::kIid, picture.AsPPVoid());
    }
    return true;
}

// 0x503e20. The library's part of it: the vector grows by 0x4fe430 (the old items copied by 0x4ff0c0 into a block from
// 0x31bf60), an item is copied by 0x50c7b0 and destroyed by 0x500050; CASItemAdapters has them for the game's callers.
bool cTSCASSystem::SpecialOutfitItems(const SkinKey *binKey, cITSSimOutfitData *outfit, uint32_t matchSkinTone, CASItemVector *out)
{
    cRZAutoRefCount<cITSBinInfo> bin;
    if (!GetResource(Persist(), ResourceKey(binKey), cITSBinInfo::kInterfaceId, bin) || bin->GetTypeMask() != kBinSpecialOutfit)
        return false;
    cTSSpecialOutfitFragFilter filter(*binKey, outfit, (matchSkinTone & 0xff) != 0);
    if (mCacheTypes) {
        auto cached = mTypes.find(kBinSpecialOutfit);
        if (cached == mTypes.end()) {
            FillTypeCache(kBinSpecialOutfit);
            cached = mTypes.find(kBinSpecialOutfit);
        }
        if (cached == mTypes.end()) return false;
        for (const CASItem &item : cached->second)
            if (filter.AcceptItem(&item)) out->push_back(item);
        return true;
    }
    BinList fragments;
    Bins()->GetBinFragments(bin.Get(), &fragments, &filter);
    for (const BinRef &entry : fragments) {
        auto *const fragment = static_cast<cITSSimFragment *>(entry.Get());
        CASItem item{};
        if (!fragment || !LoadByKeyType(AsSkinKey(&fragment->GetObjectKey()), &item)) continue;
        item.refs[CASItem::kRefFragment].Assign(fragment);
        item.flag = fragment->GetProduct() == 0;
        out->push_back(item);
    }
    return true;
}

namespace {
constexpr uint32_t kPersonModelClass = 0xfa1c39f7;    // the person's model component (nTSSG::cIPerson)
constexpr uint32_t kSpecialOutfitJob = kSaveFaceSkins | kArchetypeInstance0;
constexpr uint32_t kOutfitIndexData = 8;              // person data: the outfit worn, and the special outfit's id in two
constexpr uint32_t kSpecialIdLowData = 0x77, kSpecialIdHighData = 0x78; // halves

// A Sim's model, counted. It is a cIGZUnknown in two ways: as a node, and as an object aggregate, which it is released by.
class PersonModelRef {
public:
    PersonModelRef() = default;
    ~PersonModelRef()
    {
        if (mModel) static_cast<cIEdithObjectAggregate *>(Get())->Release();
    }
    PersonModelRef(const PersonModelRef &) = delete;
    PersonModelRef &operator=(const PersonModelRef &) = delete;

    void **AsPPVoid() { return &mModel; } // once, while empty
    nTSSG::cIPerson *Get() const { return static_cast<nTSSG::cIPerson *>(mModel); }

private:
    void *mModel = nullptr;
};
} // namespace

// 0x5009b0 (753 B): the Sim on the lot (counted here) and its stored outfit; the special-outfit items for the key put on it
// (`wear`'s low byte) or taken off. A skin goes in the outfit's lists; an overlay on the face, which the body part system
// is shown first when any item has one, and whose data it keeps then. An outfit job saves the outfit, a pending picture of
// the Sim is dropped from the bin catalog, and the model changes into the outfit it wears.
bool cTSCASSystem::ApplySpecialOutfit(const SkinKey *key, uint32_t simId, uint32_t wear)
{
    const cRZAutoRefCount<ifaces::cITSPerson> sim(As<ifaces::cITSPerson>(SimObjectOfPersonData(simId)));
    if (!sim) return false;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    gscflags::LoadSimOutfit(As<gscflags::cIPersonOverlayView>(sim.Get()), outfit.AsPPVoid());
    if (!outfit) return false;
    CASItemVector items;
    if (!SpecialOutfitItems(key, outfit.Get(), wear, &items) || items.empty()) return false;
    bool anyOverlay = false;
    for (const CASItem &item : items) {
        anyOverlay = static_cast<bool>(item.refs[CASItem::kRefOverlay]);
        if (anyOverlay) break;
    }
    cITSCASBodyPartSystem *bodyParts = nullptr;
    if (anyOverlay) {
        bodyParts = BodyParts();
        ShowFace(outfit.Get(), 1);
    }
    const bool putOn = (wear & 0xff) != 0;
    for (const CASItem &item : items) {
        if (auto *const overlay = static_cast<cITSSkinEntryBase *>(item.refs[CASItem::kRefOverlay].Get())) {
            const uint32_t *const guid = &overlay->GetFamily()->type;
            if (putOn) bodyParts->ApplyPartGuid(guid, static_cast<uint8_t>(wear), false);
            else bodyParts->ClearGuidPartWeights(guid);
        } else if (auto *const skin = static_cast<cITSSkinEntry *>(item.refs[CASItem::kRefBinSkin].Get())) {
            const cGZPersistResourceKey skinKey = skin->GetSkinEntryBase()->GetKey();
            const uint32_t parts = skin->GetSkinEntryBase()->GetParts();
            const uint32_t categories = skin->GetCategory();
            if (putOn) outfit->AddPartKey(parts, categories, skinKey);
            else outfit->RemovePartKey(parts, categories, skinKey);
        }
    }
    if (anyOverlay) bodyParts->SaveSnapshot(static_cast<int32_t>(simId));
    RunOutfitJob(simId, kSpecialOutfitJob, nullptr, nullptr, 0);
    if (cITSBinCatalog *const catalog = Bins()) {
        CASRef pending;
        catalog->TakePending(simId, pending.AsPPVoid(), false);
    }
    PersonModelRef model;
    sim->GetSimObject()->FindModelInterface(kPersonModelClass, nTSSG::cIPerson::kIid, model.AsPPVoid());
    if (model.Get()) {
        const auto index = static_cast<int16_t>(sim->GetPersonData(kOutfitIndexData, 1u));
        const uint16_t low = sim->GetPersonData(kSpecialIdLowData, 1u);
        const uint16_t high = sim->GetPersonData(kSpecialIdHighData, 1u);
        const uint32_t specialId = low | static_cast<uint32_t>(high) << 16;
        model.Get()->ChangeOutfit(static_cast<uint32_t>(static_cast<int32_t>(index)), specialId != 0, specialId, 0, true);
    }
    return true;
}

// 0x50a9f0 (2523 B; ret 4). The package the key's resource is in lists what it holds. Each listed key: the fragment types
// its resource type changes noted, outfits and skins kept by key; the not-default flag of the key's group dropped; then a
// skin resource taken out of the skin catalog, any other resource out of the persist system. Then the package itself is no
// source of the skin and bin catalogs any more; with outfits or skins kept, the stored fragments of the bins for one of
// them are removed (one for each key). The content registry forgets the package, the query and first named-key caches are
// emptied, and each noted type (ascending) is dropped from the type cache and gathered again when the cache is on.
bool cTSCASSystem::RefreshContent(const SkinKey *key)
{
    ifaces::cITSPersistSystem *const persist = Persist();
    cITSBinCatalog *const catalog = Bins();
    cITSSkinCatalog *const skins = Skins();
    if (!IsNotDefault(key)) return false;
    cRZAutoRefCount<cITSPersistDBSegment> content;
    if (!persist->FindSegment(ResourceKey(key), cITSPersistDBSegment::kIid, content.AsPPVoid())) return false;
    const auto package = [&] { return static_cast<cIGZPersistDBSegment *>(content->GetPersistDBSegment()); };
    cIGZPersistResourceKeyList keys;
    package()->GetResourceKeyList(&keys, nullptr);
    std::set<SkinKey, SkinKeyLess> kept; // outfits and skins
    std::set<uint32_t> types;            // the fragment types to gather again
    for (cGZPersistResourceKey &listed : keys) {
        bool inSkinCatalog = false;
        switch (listed.type) {
        case 0x8c1580b5: case 0x4c158081:
            inSkinCatalog = true;
            types.insert(kBinGenetics);
            break;
        case 0x2c1fd8a1: case 0x0c1fe246:
            inSkinCatalog = true;
            types.insert(kBinCosmetics);
            break;
        case 0x0c93e3de: case 0x6c93b566: case 0x8c93bf6c: case 0x8c93e35c:
            types.insert(kBinModifier);
            types.insert(kBinArchetype);
            inSkinCatalog = true;
            break;
        case kOutfitResourceType:
            kept.insert(*AsSkinKey(&listed));
            types.insert(kBinGameSim);
            types.insert(kBinGamePetBreed);
            types.insert(kBinGamePetCoat);
            break;
        case 0xd1954460:
            types.insert(kBinGameBodyOptions);
            inSkinCatalog = true;
            break;
        case kSkinResourceType: {
            kept.insert(*AsSkinKey(&listed));
            cRZAutoRefCount<cITSSkinEntry> skin;
            if (GetSkin(persist, &listed, skin) && !(skin->GetSkinEntryBase()->GetParts() & kPartFace) &&
                skin->GetCategory() != kCategorySkinTone)
                types.insert(kBinClothing);
            inSkinCatalog = true;
            break;
        }
        default: break;
        }
        mNotDefault.erase(listed.group);
        if (inSkinCatalog) {
            cRZAutoRefCount<cITSSkinEntryBase> entry;
            if (GetResource(persist, &listed, cITSSkinEntryBase::kInterfaceId, entry)) skins->RemoveResource(entry.Get());
        } else {
            persist->DeleteResource(&listed);
        }
    }
    if (skins->HasSource(package())) skins->RemoveSource(package());
    if (catalog->HasSource(package())) catalog->RemoveSource(package());
    if (!kept.empty()) {
        cIGZPersistResourceKeyList stored;
        ResourceManager(persist)->GetResourceKeyListOfType(&stored, kFragmentResourceType);
        cRZAutoRefCount<cITSSimFragment> fragment;
        for (const cGZPersistResourceKey &k : stored) {
            if (!GetResource(persist, &k, cITSSimFragment::kInterfaceId, fragment)) continue;
            if (kept.find(*AsSkinKey(&fragment->GetObjectKey())) == kept.end()) continue;
            kept.erase(*AsSkinKey(&fragment->GetObjectKey()));
            catalog->RemoveFragment(fragment.Get());
        }
    }
    ContentRegistry()->RemoveSegment(package());
    mQueries.clear();
    mNamedKeysA.clear();
    while (!types.empty()) {
        const uint32_t type = *types.begin();
        types.erase(types.begin());
        if (mCacheTypes) {
            mTypes.erase(type);
            CASItemVector items;
            GatherByType(&items, type, nullptr);
        }
    }
    return true;
}

// 0x506ee0 (1822 B): the character's name string set (resource 'CTSS' in its file's group, instance: its definition's field
// 0x29; made by the framework and keyed so when the persist system has none). Unless the definition's field 0x30 says
// otherwise, its first and last name get a text in each of the 44 languages, each name from one entry (drawn with the
// system's generator) of a string table 'STR#' for the neighbour's gender and being human or not; for the definition's name
// styles 0x8ea1056c / 0xcf99cb2e a first name goes through a format text (string tables 0xca / 0xcb). Otherwise the last
// names are emptied. Then the set is stored and the character's catalog resource let go, to be read anew.
bool cTSCASSystem::FillNames(void *sim, void *description)
{
    if (!sim || !description) return false;
    auto *const character = static_cast<cITSObjectSelector *>(sim);
    auto *const neighbor = static_cast<cITSNeighbor *>(description);
    ifaces::cITSObjectDefinition *const definition = character->GetDefinition();
    if (!definition) return false;
    ifaces::cITSPersistSystem *const persist = Persist();
    const auto namesId = static_cast<uint16_t>(definition->GetField(kFieldNamesId));
    const uint32_t group = character->GetSourceFileRef()->GetGroup();
    character->GetGUID(); // asked for, not used
    const auto style = static_cast<uint32_t>(definition->GetField(kFieldNameStyle));
    const cGZPersistResourceKey namesKey{kNameSetType, group, namesId, 0};
    cRZAutoRefCount<cITSStringSet> names;
    if (!GetResource(persist, &namesKey, cITSStringSet::kIid, names)) {
        GZCOM()->GetClassObject(kNameSetClass, cITSStringSet::kIid, names.AsPPVoid());
        names->GetPersistResource()->SetKey(namesKey);
    }
    const bool female = neighbor->GetAttribute(kGenderAttribute) == 1;
    if (definition->GetField(kFieldNamesFixed) == 0) {
        cRZAutoRefCount<cITSStringSet> table;
        const auto load = [&](uint32_t id) {
            const cGZPersistResourceKey key{kNameTableType, kNameTablesGroup, id, 0};
            GetResource(persist, &key, cITSStringSet::kIid, table);
        };
        load(neighbor->IsHuman() ? 0x96u + female : 0xeau + female);
        if (table) {
            const uint32_t pick = mRandom.RandomUint32Uniform(table->GetStringCount(0)) + 1;
            for (uint32_t language = 0; language != kLanguageCount; ++language) {
                cRZString text;
                table->GetStringInto(&text, pick, static_cast<int32_t>(language));
                if (style == kStyleA || style == kStyleB) {
                    const std::string name(text.ToChar(), text.Strlen());
                    uint16_t formats = 0xca, entry = female ? 2 : 1;
                    if (style == kStyleB) formats = 0xcb, entry = female ? 0x14 : 0x13;
                    FormatText format(formats, entry, static_cast<uint8_t>(language + 1));
                    text.Sprintf(format.value.mString.ToChar(), name.c_str());
                }
                names->SetString(&text, kFirstName, static_cast<int32_t>(language));
            }
        }
        load(neighbor->IsHuman() ? (female ? 0xccu : 0x98u) : 0xecu + female);
        if (table) {
            const uint32_t pick = mRandom.RandomUint32Uniform(table->GetStringCount(0)) + 1;
            for (uint32_t language = 0; language != kLanguageCount; ++language) {
                cRZString text;
                table->GetStringInto(&text, pick, static_cast<int32_t>(language));
                names->SetString(&text, kLastName, static_cast<int32_t>(language));
            }
        }
    } else {
        for (uint32_t language = 0; language != kLanguageCount; ++language) {
            cRZString text;
            names->SetString(&text, kLastName, static_cast<int32_t>(language));
        }
    }
    names->Commit();
    character->SetCatalogResource(nullptr);
    return true;
}

// ---- the filter slots (lane JM): a filter built on the stack, then the fragments of the bin, or of the slot's type ----

bool cTSCASSystem::GatherWith(void *bin, CASItemVector *out, uint32_t type, cITSFragEntryFilter &filter)
{
    return bin ? GatherFromBin(out, static_cast<cITSBinInfo *>(bin), &filter) : GatherByType(out, type, &filter);
}

// 0x50a0c0 (266 B): custom content as the settings allow.
bool cTSCASSystem::GetCosmetics(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles,
                                const SkinKey *keyB, const SkinKey *keyA, const SkinKey *keyC, uint32_t parts,
                                uint32_t flags)
{
    cTSCosmeticsFragFilter filter(ages, genders, styles, keyB, keyA, keyC, parts, flags);
    filter.mAllowCustom = AllowCustomContent();
    return GatherWith(bin, out, kBinCosmetics, filter);
}

// 0x509f60 (160 B).
bool cTSCASSystem::GetArchetypes(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles)
{
    cTSArchetypesFragFilter filter(ages, genders, styles, 0, 1);
    return GatherWith(bin, out, kBinArchetype, filter);
}

// 0x50a4f0 (160 B).
bool cTSCASSystem::GetModifiers(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles)
{
    cTSModifierFragFilter filter(ages, genders, styles, 0, 1);
    return GatherWith(bin, out, kBinModifier, filter);
}

// 0x50a790 (174 B): custom content as the settings allow.
bool cTSCASSystem::GetSkinTones(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles,
                                uint32_t flags)
{
    cTSSkinTonesFragFilter filter(ages, genders, styles, flags, 1);
    filter.mAllowCustom = AllowCustomContent();
    return GatherWith(bin, out, kBinGenetics, filter);
}

// 0x50a000 (177 B): custom content as the settings allow.
bool cTSCASSystem::GetBodyOptions(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, uint32_t styles,
                                  uint32_t flags)
{
    cTSBodyOptionsFragFilter filter(ages, genders, styles, flags, 1);
    filter.mAllowCustom = AllowCustomContent();
    return GatherWith(bin, out, kBinGameBodyOptions, filter);
}

// 0x50a840 (203 B): custom content as the settings allow.
bool cTSCASSystem::GetSkinFragments(void *bin, CASItemVector *out, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                                    const SkinKey *keyB, uint32_t styles, uint32_t categories, uint32_t parts,
                                    uint32_t allowedFlags, const SkinKey *keyC)
{
    cTSBinSkinFragFilter filter(ages, genders, keyA, keyB, styles, categories, parts, allowedFlags, keyC, 1);
    filter.mAllowCustom = AllowCustomContent();
    return GatherWith(bin, out, kBinClothing, filter);
}

//
// Both first take the entry itself when it fits; else, by the text of its family (0x4fdd30), the keys of the stand-ins
// found for that text before (mNamedKeysA for skins, mNamedKeysB for mesh overlays), loaded through the persist system,
// the first that fits and is of the same family; else the skin catalog's candidates, the one taken remembered under the
// text. The answer is not counted (a loaded one is released before it is handed back, as the original does).

namespace {
constexpr uint8_t kAnySpecies = 0xff, kAnyGender = 0xff;

// 0x4fdd30 (__thiscall on the key, ret 4): the key as text (game code shared by the CAS UI and the genetics).
void KeyName(const cGZPersistResourceKey *key, GZServiceString *out) { SkinKeyToText(key, out); }

// Skins (cITSSkinEntry) and mesh overlays (cITSMeshOverlayEntry) answer the same questions.
template <class Entry> bool IsForAgesAndGenders(Entry *entry, uint32_t ages, uint32_t genders)
{
    return (ages & entry->GetSkinEntryBase()->GetAge()) && (genders & entry->GetSkinEntryBase()->GetGender());
}

// Whether the entry goes with every skin tone, or with `want` (none: any will do).
template <class Entry> bool SkinToneFits(Entry *entry, const cGZPersistResourceKey *want)
{
    return !want || IsZero(*entry->GetSkinTone()) || IsSameId(*want, *entry->GetSkinTone());
}
template <class Entry> bool HairToneFits(Entry *entry, const cGZPersistResourceKey *want)
{
    return !want || IsZero(*entry->GetHairTone()) || IsSameId(*want, *entry->GetHairTone());
}

// Whether the entry is for every category, or for one of `categories`.
template <class Entry> bool CategoryFits(Entry *entry, uint32_t categories)
{
    return entry->GetCategory() == 0 || (categories & entry->GetCategory()) != 0;
}

// An entry made for one Sim is taken only when nothing else is.
template <class Entry> bool IsOneSimsOwn(Entry *entry)
{
    return (entry->GetSkinEntryBase()->GetFlags() & kOneSimsOwn) != 0;
}

// The entry's own key, remembered.
template <class Entry> void Remember(std::set<SkinKey, SkinKeyLess> &known, Entry *entry)
{
    const cGZPersistResourceKey key = entry->GetSkinEntryBase()->GetKey();
    known.insert(*AsSkinKey(&key));
}

// One of the five hair tones the game names (black to grey).
bool IsNamedHairTone(const cGZPersistResourceKey &tone)
{
    return tone.group == 0 && tone.instance == 0 && tone.resource == 0 && tone.type - 1 <= 4;
}
} // namespace

// 0x502e40 (1848 B): a skin for the categories `parts` (ApplyParts asks), the ages / genders masks and the tones
// (`keyA`, the skin tone, may be none; `keyB` is the hair tone). The skin itself when it fits (with `strict`, a hair tone
// that is not one of the five the game names also lets it through). Else a stand-in of its family.
void *cTSCASSystem::FindSkinPart(uint32_t parts, void *part, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                                 const SkinKey *keyB, uint32_t strict)
{
    if (!part || !keyB) return nullptr;
    auto *const skin = static_cast<cITSSkinEntry *>(part);
    const cGZPersistResourceKey *const skinTone = ResourceKey(keyA);
    const cGZPersistResourceKey *const hairTone = ResourceKey(keyB);
    if (IsForAgesAndGenders(skin, ages, genders) && SkinToneFits(skin, skinTone) && CategoryFits(skin, parts)) {
        if (HairToneFits(skin, hairTone)) return skin;
        if (static_cast<uint8_t>(strict) && !IsNamedHairTone(*skin->GetHairTone())) return skin;
    }
    const cGZPersistResourceKey *const family = skin->GetFamily();
    GZServiceString name;
    KeyName(family, &name);
    std::set<SkinKey, SkinKeyLess> &known = mNamedKeysA[std::string(name.c_str())];
    if (!known.empty()) { // a skin found for this text before
        ifaces::cITSPersistSystem *const persist = Persist();
        cRZAutoRefCount<cITSSkinEntry> loaded;
        for (const SkinKey &key : known) {
            if (!GetSkin(persist, ResourceKey(&key), loaded)) continue;
            cITSSkinEntry *const candidate = loaded.Get();
            if (IsForAgesAndGenders(candidate, ages, genders) && SkinToneFits(candidate, skinTone) &&
                HairToneFits(candidate, hairTone) && CategoryFits(candidate, parts) &&
                IsSameId(*family, *candidate->GetFamily()))
                return candidate; // released (loaded's destructor) before the name is freed
        }
    }
    cITSSkinCatalog *const catalog = Skins();
    const auto ageBits = static_cast<uint8_t>(ages);
    const auto genderBits = static_cast<uint8_t>(genders);
    const auto categories = static_cast<uint16_t>(parts);
    SkinPtrVector candidates;
    catalog->FindType1(&candidates, ageBits, genderBits, keyA, keyB, kSpeciesHuman, kPartHair, categories, nullptr);
    if (!candidates.empty()) {
        // One of the skin's own family: the first not made for one Sim, else the last; remembered.
        cITSSkinEntry *same = nullptr;
        for (void *const found : candidates) {
            auto *const candidate = static_cast<cITSSkinEntry *>(found);
            if (!IsSameId(*candidate->GetFamily(), *family)) continue;
            same = candidate;
            if (!IsOneSimsOwn(candidate)) break;
        }
        if (same) {
            Remember(known, same);
            return same;
        }
        // Else one not made for one Sim of the hair tone asked for, or the last such one of any.
        cITSSkinEntry *other = nullptr;
        for (void *const found : candidates) {
            auto *const candidate = static_cast<cITSSkinEntry *>(found);
            if (IsOneSimsOwn(candidate)) continue;
            other = candidate;
            if (IsSameId(*candidate->GetHairTone(), *hairTone)) return candidate;
        }
        if (other) return other;
    }
    // Else, for each hair tone the catalog has for the masks, its skins of that tone: one of the skin's own family
    // (remembered), or the last one not made for one Sim.
    SkinPtrVector tones;
    catalog->FindType3(&tones, ageBits, genderBits, kAnySpecies, kAnySkinFlags, nullptr);
    cITSSkinEntry *other = nullptr;
    for (void *const tone : tones) {
        catalog->FindType1(&candidates, ageBits, genderBits, keyA,
                           AsSkinKey(static_cast<cITSHairToneEntry *>(tone)->GetFamily()), kSpeciesHuman, kPartHair,
                           categories, nullptr);
        for (void *const found : candidates) {
            auto *const candidate = static_cast<cITSSkinEntry *>(found);
            if (IsSameId(*candidate->GetFamily(), *family)) {
                Remember(known, candidate);
                return candidate;
            }
            if (!IsOneSimsOwn(candidate)) other = candidate;
        }
    }
    return other;
}

// 0x503580 (1069 B): a mesh overlay for the categories `parts`, the ages / genders masks and the tones (`keyA` skin,
// `keyB` hair; either may be none): the overlay itself when it fits, else a stand-in of its family: one found before, or
// the catalog's first not made for one Sim (else its last), remembered.
void *cTSCASSystem::FindMeshOverlay(uint32_t parts, void *overlay, uint32_t ages, uint32_t genders, const SkinKey *keyA,
                                    const SkinKey *keyB)
{
    if (!overlay) return nullptr;
    auto *const mesh = static_cast<cITSMeshOverlayEntry *>(overlay);
    const auto fits = [&](cITSMeshOverlayEntry *entry) {
        return IsForAgesAndGenders(entry, ages, genders) && SkinToneFits(entry, ResourceKey(keyA)) &&
               HairToneFits(entry, ResourceKey(keyB)) && CategoryFits(entry, parts);
    };
    if (fits(mesh)) return mesh;
    const cGZPersistResourceKey *const family = mesh->GetFamily();
    GZServiceString name;
    KeyName(family, &name);
    std::set<SkinKey, SkinKeyLess> &known = mNamedKeysB[std::string(name.c_str())];
    if (!known.empty()) {
        ifaces::cITSPersistSystem *const persist = Persist();
        cRZAutoRefCount<cITSMeshOverlayEntry> loaded;
        for (const SkinKey &key : known) {
            if (!GetResource(persist, ResourceKey(&key), cITSMeshOverlayEntry::kInterfaceId, loaded)) continue;
            if (fits(loaded.Get()) && IsSameId(*family, *loaded->GetFamily())) return loaded.Get();
        }
    }
    SkinPtrVector candidates;
    Skins()->FindType5(&candidates, static_cast<uint8_t>(ages), static_cast<uint8_t>(genders), kSpeciesHuman, keyA, keyB,
                       AsSkinKey(family), kPartAccessory, static_cast<uint16_t>(parts));
    if (candidates.empty()) return nullptr;
    cITSMeshOverlayEntry *taken = nullptr;
    for (void *const candidate : candidates) {
        taken = static_cast<cITSMeshOverlayEntry *>(candidate);
        if (!IsOneSimsOwn(taken)) break;
    }
    Remember(known, taken);
    return taken;
}

// 0x505fb0 (1890 B). The accessories the outfit has for a category (`parts`, its index; 13: each but the skipped ones) are
// rewritten with those whose mesh overlay loads and is of another bin:
// - a zero `key`: than `excludeId`; false.
// - another: than the mesh overlay `key` names, and only when that is an accessory (else, or not loaded, false). The overlay
//   FindMeshOverlay finds for the category and the outfit is added, and the accessories are stored only when it finds one.
//   True.
bool cTSCASSystem::ApplyMeshOverlay(void *sim, const SkinKey *key, uint32_t parts, uint32_t excludeId)
{
    if (!sim) return false;
    auto *const outfit = static_cast<cITSSimOutfitData *>(sim);
    if (key->type == 0 && key->group == 0 && key->instance == 0 && key->resource == 0) {
        const auto rewrite = [&](uint32_t category) {
            ResourceKeyVector kept;
            KeepAccessories(outfit, category, kept, [&](cITSMeshOverlayEntry *worn) { return worn->GetBin() != excludeId; });
            StoreAccessories(outfit, category, kept);
        };
        if (parts == kEveryCategory) {
            for (uint32_t i = 0; i < kOutfitCategoryCount; ++i)
                if (!((1u << i) & kSkippedCategories)) rewrite(1u << i);
        } else {
            rewrite(1u << (parts & 31));
        }
        return false;
    }
    cRZAutoRefCount<cITSMeshOverlayEntry> overlay;
    if (!GetResource(Persist(), ResourceKey(key), cITSMeshOverlayEntry::kInterfaceId, overlay)) return false;
    if (overlay->GetSubtype() != kAccessorySubtype) return false;
    const auto rewrite = [&](uint32_t category) {
        ResourceKeyVector kept;
        KeepAccessories(outfit, category, kept, [&](cITSMeshOverlayEntry *worn) {
            const uint32_t bin = worn->GetBin();
            return bin != overlay->GetBin();
        });
        const SkinKey *const hairTone = AsSkinKey(outfit->GetHairTone());
        const SkinKey *const skinTone = AsSkinKey(outfit->GetSkinTone());
        const uint32_t genders = outfit->GetGenders();
        const uint32_t ages = outfit->GetAges();
        auto *const found = static_cast<cITSMeshOverlayEntry *>(
            FindMeshOverlay(category, overlay.Get(), ages, genders, skinTone, hairTone));
        if (!found) return;
        kept.push_back(found->GetSkinEntryBase()->GetKey());
        StoreAccessories(outfit, category, kept);
    };
    if (parts == kEveryCategory) {
        for (uint32_t i = 0; overlay && i < kOutfitCategoryCount; ++i)
            if (!((1u << i) & kSkippedCategories)) rewrite(1u << i);
    } else {
        rewrite(1u << (parts & 31));
    }
    return true;
}

// 0x501f80 (__cdecl, 404 B; ShowFace and FindFaceOverlay). Nothing is done without a model or a name.
void __cdecl FindNamedPart(cIShapeRefNode *model, const char *name, cIShape **shape, cIGeometryNode **mesh)
{
    if (!model || !name) return;
    *shape = nullptr;
    *mesh = nullptr;
    const nGZSceneGraph::cShapeRange shapes = model->GetShapes();
    for (cIShape **it = shapes.mFirst; it != shapes.mEnd; ++it) {
        cIShape *const candidate = *it;
        auto *const geometry = static_cast<cIGeometryNode *>(candidate->FirstPartObject2());
        if (!geometry) continue;
        for (SubsetNames subsets(geometry); !subsets.AtEnd(); subsets.Next()) {
            if (_stricmp(subsets.Get(), name) != 0) continue;
            *shape = candidate;
            candidate->AddRef();
            *mesh = geometry;
            geometry->AddRef();
            return;
        }
    }
}

namespace {
// The model of a face skin: its mesh and the node with its shapes (none when the skin or the mesh does not load).
struct FaceModel {
    cRZAutoRefCount<cITSSkinEntry> skin;
    cRZAutoRefCount<cIResourceNode> mesh;
    cRZAutoRefCount<cIShapeRefNode> shapes;

    FaceModel(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &key)
    {
        if (!GetSkin(persist, &key, skin)) return;
        LoadSkinMesh(persist, skin.Get(), key.group, mesh);
        if (mesh && mesh->HasChildren()) shapes.Assign(ShapesOf(mesh.Get()));
    }
};
} // namespace

// 0x501730 (1515 B): an outfit's face shown in CAS. The body part system gets the outfit's species. The first face skin of
// the active category whose model has a "face" gives the name of the mesh (its key as "%d:%d:%d:" text) and the material of
// the face. With `show`, the body part system gets a human's stored face data under that name, or all of a pet's look; it
// then applies the material (a human's after the tones, and with `show` the mesh's name as a morph). Whether the face has a
// material.
bool cTSCASSystem::ShowFace(void *sim, uint32_t show)
{
    if (!sim) return false;
    auto *const outfit = static_cast<cITSSimOutfitData *>(sim);
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedSceneGraphSystem()->GetMaterialManager();
    ifaces::cITSPersistSystem *const persist = Persist();
    cITSCASBodyPartSystem *const bodyParts = BodyParts();
    bodyParts->SetAge(outfit->GetSpecies());
    const ResourceKeyVector *const skins = outfit->FindPartKeys(kPartFace, outfit->GetActiveCategory());
    if (!skins || skins->empty()) return false;
    const bool showing = (show & 0xff) != 0;
    cRZString meshName;
    cRZAutoRefCount<cIShape> face;
    uint32_t group = 0;
    for (const cGZPersistResourceKey &key : *skins) {
        const FaceModel model(persist, key);
        cRZAutoRefCount<cIGeometryNode> geometry;
        FindNamedPart(model.shapes.Get(), kFaceName, face.AsOut(), geometry.AsOut());
        if (!face) continue;
        group = key.group;
        const cGZPersistResourceKey mesh = model.mesh->GetResource()->GetPersistResource()->GetKey();
        meshName.Sprintf("%d:%d:%d:", mesh.type, mesh.group, mesh.instance);
        break;
    }
    if (!face) return false;
    const char *material = nullptr;
    SubsetBindings bindings(face.Get());
    for (; !bindings.AtEnd() && !material; bindings.Next()) {
        const nGZSceneGraph::cSubsetBinding binding = bindings.Get();
        if (_stricmp(binding.mName, kFaceName) == 0)
            material = materials->GetInfo(static_cast<int32_t>(binding.mMaterial)).name;
    }
    const auto isHuman = [outfit] { return outfit->GetSpecies() == kSpeciesHuman; };
    if (showing) {
        if (isHuman()) {
            for (const uint32_t instance : {2u, 1u}) {
                const cGZPersistResourceKey dataKey{kFaceDataType, group, instance, 0};
                CASRef data;
                if (!GetResource(persist, &dataKey, kFaceDataIid, data)) continue;
                bodyParts->ImportPartData(data.Get(), meshName.ToChar());
                break;
            }
        } else {
            bodyParts->CopyFrom(outfit, true, true, true, true, true, true);
        }
    }
    if (!material) return false;
    if (isHuman()) {
        const cGZPersistResourceKey skinTone = *outfit->GetSkinTone();
        const cGZPersistResourceKey hairTone = *outfit->GetHairTone();
        if (!IsZero(skinTone)) bodyParts->StoreBlockB8(&skinTone);
        if (!IsZero(hairTone)) bodyParts->StoreBlockC8(&hairTone);
        bodyParts->ApplyOutfitProperties(material, true);
        if (showing) bodyParts->AddMorph(meshName.ToChar(), 1.0f, true);
    } else {
        if (!showing) bodyParts->CopyFrom(outfit, true, true, false, false, true, true);
        bodyParts->ApplyOutfitProperties(material, false);
    }
    return true;
}

namespace {
// Whether the overlay is of the family and custom content.
template <class Overlay> bool IsCustomOverlay(Overlay *overlay, const cGZPersistResourceKey &family)
{
    return IsSameId(*overlay->GetFamily(), family) && overlay->GetSkinEntryBase()->IsCustomContent();
}
} // namespace

// 0x504230 (1756 B; `this` unused). Flags without bit 1: when non-zero, the outfit's parts of every category are asked for,
// and the answer is false. With bit 1: the material of the "face" of the outfit's first face skin that has one (none:
// false) names the overlays the face wears ("cafOverlay<i>", i below "cafNumOverlays": a family's GUID before a comma).
// Whether one of them is custom content among the overlays the skin catalog has for the outfit.
bool cTSCASSystem::FindFaceOverlay(void *sim, uint32_t flags)
{
    if (!sim) return false;
    auto *const outfit = static_cast<cITSSimOutfitData *>(sim);
    ifaces::cITSPersistSystem *const persist = Persist();
    if (!(flags & kFaceOverlayCheck)) {
        if (flags) {
            for (const uint32_t part : kPreloadedParts)
                for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) outfit->FindPartKeys(part, 1u << i);
        }
        return false;
    }
    const ResourceKeyVector *const skins = outfit->FindPartKeys(kPartFace, outfit->GetActiveCategory());
    if (!skins || skins->empty()) return false;
    const char *materialName = nullptr;
    for (const cGZPersistResourceKey &key : *skins) {
        const FaceModel model(persist, key);
        cRZAutoRefCount<cIShape> face;
        cRZAutoRefCount<cIGeometryNode> geometry;
        FindNamedPart(model.shapes.Get(), kFaceName, face.AsOut(), geometry.AsOut());
        if (face) materialName = face->MaterialNameOf(kFaceName);
        if (materialName) break;
    }
    if (!materialName) return false;
    nGZSceneGraph::cIMaterialManager *const materials = GetCachedSceneGraphSystem()->GetMaterialManager();
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(materials->FindOrLoad(materialName)));
    auto *const material = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material);
    cITSSkinCatalog *const catalog = Skins();
    SkinPtrVector overlays; // not counted
    const SkinKey *const hairTone = AsSkinKey(outfit->GetHairTone());
    const SkinKey *const skinTone = AsSkinKey(outfit->GetSkinTone());
    const uint32_t species = outfit->GetSpecies();
    const uint32_t genders = outfit->GetGenders();
    const uint32_t ages = outfit->GetAges();
    catalog->FindOverlayProps(&overlays, static_cast<uint8_t>(ages), static_cast<uint8_t>(genders),
                              static_cast<uint8_t>(species), skinTone, hairTone, nullptr, kAnyCategory);
    const char *const countText = material->FindPropertyNoCase(kOverlayCountName);
    if (!countText) return false;
    const int32_t count = std::atoi(countText);
    for (int32_t i = 0; i < count; ++i) {
        cRZString name;
        name.Sprintf("%s%d", kOverlayName, i);
        const char *const value = material->FindPropertyNoCase(name.ToChar());
        if (!value) continue;
        cRZString text(value);
        RawString familyText;
        reinterpret_cast<cRZIniStringHelpers *>(&text)->SplitOff(&familyText.value, ",");
        cGZPersistResourceKey family;
        hexparse::ParseGuidText(&family, familyText.value.ToChar());
        for (void *const entry : overlays) {
            auto *const overlay = static_cast<cITSSkinEntryBase *>(entry);
            cRZAutoRefCount<cITSTextureOverlayEntry> texture;
            cRZAutoRefCount<cITSMeshOverlayEntry> mesh;
            if (overlay->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, texture.AsPPVoid())) {
                if (IsCustomOverlay(texture.Get(), family)) return true;
            } else if (overlay->QueryInterface(cITSMeshOverlayEntry::kInterfaceId, mesh.AsPPVoid())) {
                if (IsCustomOverlay(mesh.Get(), family)) return true;
            }
        }
    }
    return false;
}

// 0x5028d0 (813 B): the outfits stored in the file of an object definition that are for one of the ages and genders (or for
// all); with two or more, a generator seeded with `seed` picks one, else the only one (or none). The pointer comes back
// uncounted: the kept references are all dropped before the return.
void *cTSCASSystem::PickRandomOutfit(uint32_t definitionId, uint32_t seed, uint32_t ages, uint32_t genders)
{
    ifaces::cITSPersistSystem *const persist = Persist();
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    std::vector<cRZAutoRefCount<cITSSimOutfitData>> kept;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (auto *const definition = static_cast<cITSObjectSelector *>(definitions->FindRecord(definitionId))) {
        const uint32_t group = definition->GetSourceFileRef()->GetGroup();
        ResourceKeyVector keys;
        persist->ListKeys(&keys, group, kOutfitResourceType);
        for (const cGZPersistResourceKey &key : keys) {
            if (!GetResource(persist, &key, cITSSimOutfitData::kInterfaceId, outfit)) continue;
            const bool agesFit = outfit->GetAges() == 0 || (ages & outfit->GetAges()) != 0;
            if (agesFit && (outfit->GetGenders() == 0 || (genders & outfit->GetGenders()) != 0)) kept.push_back(outfit);
            else outfit.Assign(nullptr);
        }
        if (kept.size() >= 2) {
            cRZRandom random;
            random.ConstructAt(seed, 0x502a5c); // the original's constructor call returns to 0x502a5c
            outfit = kept[random.RandomUint32Uniform(static_cast<uint32_t>(kept.size()))];
        } else if (kept.empty()) {
            outfit.Assign(nullptr);
        } else {
            const cRZAutoRefCount<cITSSimOutfitData> only = kept.front(); // counted once more while it is taken
            outfit = only;
        }
    }
    return outfit.Get();
}

// ---- StepChildJob 0x507600 (lane JU) ----

namespace {
constexpr uint32_t kQueueWaitMs = 60000;
constexpr int32_t kRetiredAttribute = 0xa5; // set by the neighbour manager when it retires a neighbour
constexpr uint16_t kBabyNameTable = 0x95, kPetNameTable = 0xe6;
constexpr uint32_t kEyebrowSubtype = 1;     // a texture overlay's GetSubtype
// What a newborn's outfit gets at random: everything but its hair and clothes.
constexpr uint32_t kChildAspects = kAspectSkinTone | kAspectHairTone | kAspectFace | kAspectAccessories | kAspectFitness |
                                   kAspectAges | kAspectGenders | kAspectSpecies;

// 0x54b6e0 (38 B, __cdecl; called only by 0x507600, so in effect through it): a species' index (any other 0).
uint32_t SpeciesIndex(uint32_t species)
{
    switch (species) {
    case kSpeciesLargeDog: return 1;
    case kSpeciesSmallDog: return 2;
    case kSpeciesCat: return 3;
    default: return 0;
    }
}

// A text of the name tables (cTSString's flagless loader 0x1d0e90, group 0x7f96c284) copied into a cRZString; the loader is
// destroyed once copied, the copy at the end of the scope.
struct TableText {
    union {
        cRZString value;
    };
    TableText(uint16_t table, uint16_t entry)
    {
        alignas(cTSString) uint8_t storage[sizeof(cTSString)];
        cTSString *const text = reinterpret_cast<cTSString *>(storage);
        value.Construct(text->Construct(table, entry, kNameTablesGroup, cTSString::kStringTableType)->mString, 0, UINT32_MAX);
        text->Destruct();
    }
    ~TableText() { value.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
};
bool IsRetired(cITSNeighbor *neighbor) { return neighbor->GetAttribute(kRetiredAttribute) != 0; }
// The parent a child follows: the only one there is, else the one still around while the other is retired (each asked again
// as the original does); 0 for neither, 1 for A, 2 for B.
int PickParent(cITSNeighbor *parentA, cITSNeighbor *parentB)
{
    if (!parentA) return parentB ? 2 : 0;
    if (!parentB) return 1;
    if (!IsRetired(parentA) && IsRetired(parentB)) return 1;
    if (!IsRetired(parentB) && IsRetired(parentA)) return 2;
    return 0;
}

// The face data stored with a parent, wanted soon.
cGZPersistResourceKey FaceDataKey(cITSNeighbor *parent)
{
    return {kFaceDataType, CharacterOf(parent)->GetSourceFileRef()->GetGroup(), 1, 0};
}

// The families of the eye colours the catalog has for a baby of the outfit's species and tones, as texts.
std::vector<std::string> EyeColorNames(cITSSimOutfitData *outfit, const SkinKey &hairTone)
{
    SkinPtrVector overlays; // not counted
    cITSSkinCatalog *const catalog = Skins();
    const SkinKey skinTone = *AsSkinKey(outfit->GetSkinTone());
    const uint32_t species = outfit->GetSpecies();
    catalog->FindType4(&overlays, kAgeBaby, kAnyGender, static_cast<uint8_t>(species), &skinTone, &hairTone, nullptr,
                       kAnyCategory, kAnyCategory);
    std::vector<std::string> names; // the original's vector of cRZString
    for (void *const entry : overlays) {
        auto *const overlay = static_cast<cITSTextureOverlayEntry *>(entry);
        if (overlay->GetSubtype() != kEyebrowSubtype || IsOneSimsOwn(overlay)) continue;
        GZServiceString text;
        KeyName(overlay->GetFamily(), &text);
        names.emplace_back(text.c_str());
    }
    return names;
}
} // namespace

bool cHairColorFilter::Accept(cITSSkinEntryBase *entry)
{
    if (!entry) return false;
    const cGZPersistResourceKey *const family = entry->GetFamily();
    return std::memcmp(family, &mFamily, sizeof(mFamily)) == 0;
}

__declspec(noinline) SkinKey *__cdecl HairColorKey(SkinKey *out, uint32_t ages, uint32_t /*genders*/, const SkinKey *key)
{
    if (ages == kAgeElder) {
        *out = *AsSkinKey(&kGreyHairTone);
        return out;
    }
    cHairColorFilter filter(*key);
    SkinPtrVector found;
    Skins()->FindType3Matching(&found, &filter, false, 1);
    if (found.empty()) *out = *key;
    else *out = *AsSkinKey(static_cast<cITSHairToneEntry *>(found.front())->GetProxy());
    return out;
}

// 0x507600 (3440 B). The persist system and the app (used unchecked) asked first. Each call runs the job's state and moves it
// on:
//   0: the character held; for a human with both parents, each parent's stored face data queued for loading;
//   1: the child's gender: the opposite of the parent PickParent names, else a coin (but the one parent's when both are the
//      same); the neighbour's attributes, the outfit object made and set up from the job (a baby's), cached;
//   2: the body part system told; the genetics breed the child of its parents (the one PickParent names in both places)
//      under the character's id; with its DNA found: a human's hair and skin tones, eye colour and then a random one of the
//      eye colours for babies, else, when the outfit has no coat, the species' default coat set on it and on the DNA;
//   3: the outfit's parts dropped, its skin tone's put on and what is missing drawn; 4: the child's name
//      "<first> - <title>" (string tables 0x95 / 0xe6), the parents' last name, family ties of that id dropped;
//   5: a human's aspiration score reset; 6: done (false).
bool cTSCASSystem::StepChildJob(ChildJob *job)
{
    ifaces::cITSPersistSystem *const persist = Persist();
    cITSGlobals *const app = TSGlobals();
    const auto simId = [job] { return static_cast<int16_t>(job->neighbor->GetId()); };
    const auto setAttribute = [job](int32_t index, uint32_t value) {
        job->neighbor->SetAttribute(index, static_cast<uint16_t>(value));
    };
    switch (job->state) {
    case 0: {
        ++job->state;
        job->character.Assign(CharacterOf(job->neighbor.Get()));
        ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
        cITSNeighbor *const parentA = NeighborWithId(neighbors, job->parentA);
        cITSNeighbor *const parentB = NeighborWithId(neighbors, job->parentB);
        if (parentA && parentB && job->species == kSpeciesHuman) {
            const cGZPersistResourceKey faceA = FaceDataKey(parentA);
            const cGZPersistResourceKey faceB = FaceDataKey(parentB);
            persist->QueueResourceLoad(AsKey16(&faceA), 0, kQueueWaitMs, 0, 0);
            persist->QueueResourceLoad(AsKey16(&faceB), 0, kQueueWaitMs, 0, 0);
        }
        return true;
    }
    case 1: {
        ++job->state;
        ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
        cITSNeighbor *const parentA = NeighborWithId(neighbors, job->parentA);
        cITSNeighbor *const parentB = NeighborWithId(neighbors, job->parentB);
        cITSNeighbor *follow = nullptr;
        uint32_t genders = 0;
        switch (PickParent(parentA, parentB)) {
        case 1:
            follow = parentA;
            mRandom.RandomDoubleUniform(); // a draw the original throws away
            break;
        case 2:
            follow = parentB;
            mRandom.RandomDoubleUniform();
            break;
        default:
            genders = mRandom.RandomDoubleUniform() > 0.5 ? kMale : kFemale;
            if (job->parentA == job->parentB && parentA) follow = parentA;
            break;
        }
        if (follow) genders = follow->GetAttribute(kGenderAttribute) == 1 ? kMale : kFemale;
        setAttribute(kAgeAttribute, 1);
        setAttribute(kSpeciesAttribute, SpeciesIndex(job->species));
        setAttribute(kGenderAttribute, genders == kFemale ? 1u : 0u);
        setAttribute(kBodyShapeAttribute, 500);
        setAttribute(kFitnessAttribute, 0);
        GZCOM()->GetClassObject(kOutfitResourceType, cITSSimOutfitData::kInterfaceId, job->outfit.AsPPVoid());
        job->outfit->SetAges(kAgeBaby);
        job->outfit->SetGenders(genders);
        job->outfit->SetSpecies(job->species);
        job->outfit->SetStretch(1.0f);
        job->outfit->SetFitness(0);
        job->outfit->SetType(kOutfitResourceType);
        job->outfit->SetInstance(1);
        job->outfit->SetGroup(job->character->GetSourceFileRef()->GetGroup());
        job->outfit->SelectDefaultSkeleton();
        ResourceManager(persist)->CacheResource(job->outfit.Get());
        return true;
    }
    case 2: {
        ++job->state;
        nTSGenetics::cITSGeneticsManager *const genetics = Genetics(app);
        cITSCASBodyPartSystem *const bodyParts = BodyParts();
        bodyParts->SetAge(job->outfit->GetSpecies());
        job->outfit->GetGenders(); // asked, not used
        int32_t idA = job->parentA;
        int32_t idB = job->parentB;
        ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
        cITSNeighbor *const parentA = NeighborWithId(neighbors, idA);
        cITSNeighbor *const parentB = NeighborWithId(neighbors, idB);
        switch (PickParent(parentA, parentB)) {
        case 1: idB = idA; break;
        case 2: idA = idB; break;
        }
        cRZString name;
        name.Sprintf("%d", job->character->GetGUID());
        genetics->Breed(static_cast<int32_t>(job->species), static_cast<int16_t>(idA), static_cast<int16_t>(idB), simId(),
                        name.ToChar(), true);
        cRZAutoRefCount<nTSGenetics::cITSSimDNA> dna;
        if (genetics->GetDNA(simId(), dna.AsOut())) {
            dna->ApplyAppearance(job->outfit.Get());
            bodyParts->ClearStacks();
            if (job->species == kSpeciesHuman) {
                SkinKey hairTone;
                const SkinKey *const ownHairTone = AsSkinKey(job->outfit->GetHairTone());
                HairColorKey(&hairTone, kAgeBaby, job->outfit->GetGenders(), ownHairTone);
                bodyParts->StoreBlockB8(job->outfit->GetSkinTone());
                bodyParts->StoreBlockC8(&hairTone);
                GZServiceString eyeColor;
                KeyName(job->outfit->GetEyeColor(), &eyeColor);
                bodyParts->ApplyGuidText(eyeColor.c_str(), 1, 0);
                const std::vector<std::string> names = EyeColorNames(job->outfit.Get(), hairTone);
                if (!names.empty())
                    bodyParts->ApplyGuidText(
                        names[mRandom.RandomUint32Uniform(static_cast<uint32_t>(names.size()))].c_str(), 1, 0);
            } else {
                if (job->outfit->GetCoatLayers()->empty()) {
                    const SkinKey guid = DefaultGeneGuid(job->outfit->GetSpecies(), 0);
                    GZServiceString text;
                    KeyName(ResourceKey(&guid), &text);
                    CoatLayer coat;
                    coat.mTexture.mString.assign(text.c_str(), std::strlen(text.c_str()));
                    coat.mMaskAmount = 0xff;
                    CoatLayerVector coats;
                    coats.push_back(coat);
                    job->outfit->SetCoatLayers(coats);
                    dna->SetWeightedGenes(AsWeightedGenes(&coats), true);
                }
                bodyParts->CopyFrom(job->outfit.Get(), true, true, true, true, true, false);
            }
        }
        if (job->species == kSpeciesHuman) bodyParts->AddMorph(name.ToChar(), 1.0f, true);
        bodyParts->SaveSnapshot(job->character->GetGUID());
        return true;
    }
    case 3:
        ++job->state;
        job->outfit->ClearAllPartKeys();
        job->outfit->SelectSkinToneParts();
        job->outfit->SetValidParts(kChildAspects);
        job->outfit->RandomizeMissing(kAnySkinFlags, kHidden);
        return true;
    case 4: {
        ++job->state;
        auto *const names = As<cITSCatalogResource>(job->character->GetCatalogResource());
        const uint32_t genders = job->outfit->GetGenders();
        uint16_t table = kPetNameTable, entry = 0;
        switch (job->outfit->GetSpecies()) {
        case kSpeciesHuman: table = kBabyNameTable, entry = genders != kMale ? 2 : 1; break;
        case kSpeciesLargeDog:
        case kSpeciesSmallDog: entry = genders == kMale ? 0x38 : 0x37; break;
        case kSpeciesCat: entry = genders != kMale ? 0x44 : 0x43; break;
        }
        TableText title(table, entry);
        cRZString last;
        ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
        cITSNeighbor *const parentA = NeighborWithId(neighbors, job->parentA);
        cITSNeighbor *const parentB = NeighborWithId(neighbors, job->parentB);
        if (parentA && parentB)
            As<cITSCatalogResource>(CharacterOf(parentA)->GetCatalogResource())->CopyFamilyName(&last);
        names->SetName(&title.value);
        names->SetFamilyName(&last);
        cRZString full;
        job->character->GetDisplayName(&full);
        full.mString.append(" - ", 3);
        full.mString.append(title.value.mString.data(), title.value.mString.size());
        job->character->SetNameText(full.ToChar());
        app->GetUnidentified84(); // asked, not used
        static_cast<ifaces::cITSFamilyRelationshipArray *>(app->GetUnidentified84())->RemoveRelationship(simId());
        return true;
    }
    case 5:
        ++job->state;
        if (app->GetWantFearService() && job->species == kSpeciesHuman)
            app->GetWantFearService()->SetNeighborAspirationScore(As<ifaces::cITSNeighbor>(job->neighbor.Get()), 0, 1u);
        return true;
    case 6:
        job->done = true;
        ++job->state;
        return false;
    default:
        return false;
    }
}

// ---- StepOutfitJob 0x508c60 (lane JV) ----

namespace {
constexpr uint32_t kSaveGameInfoClass = 0xcdcbe0e3, kSaveGameInfoIid = 0xcdcbe0dd; // state 6
constexpr uint32_t kUnusedCategories = 2 | 4; // no categories of the game's
// The groups of parts a pet's skins are put on by.
constexpr uint32_t kPetPartGroups[] = {kPartFace, kPartBody, kTailParts, kEarParts};
// The resource types a character's file is cleared of in state 0 (each deleted through the persist system).
constexpr uint32_t kStaleTypes[] = {kSkinResourceType, kOutfitResourceType, 0xe519c933, 0xfc700d40, 0x7ba3838c, 0xfc6eb1f7,
                                    0x65245517, 0x49596978, 0x1c4a276c, 0xac506764, 0x856ddbac};

// The body part system's index of an outfit's age.
uint32_t AgeIndex(uint32_t ages)
{
    switch (ages) {
    case kAgeToddler: return 0;
    case kAgeChild: return 1;
    case kAgeTeen: return 2;
    case kAgeElder: return 4;
    case kAgeBaby: return 5;
    case kAgeYoungAdult: return 7;
    default: return 3;
    }
}

// The persist database segment of a character's file (the one with its outfit).
void FindCharacterFile(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey &outfitKey,
                       cRZAutoRefCount<cIGZPersistDBSegment> &file)
{
    persist->FindSegment(&outfitKey, cIGZPersistDBSegment::kIID, file.AsPPVoid());
}
void RegisterFile(ifaces::cITSPersistSystem *persist, cIGZPersistDBSegment *file)
{
    persist->RegisterSegment(As<ifaces::cIGZPersistDBSegment>(file));
}

// The outfit's eye colour (when it has one) put on unless the body part system has it for the age and gender.
void ApplyEyeColor(cITSCASBodyPartSystem *bodyParts, cITSSimOutfitData *outfit, uint32_t ageIndex, uint32_t genderIndex)
{
    GZServiceString text;
    KeyName(outfit->GetEyeColor(), &text);
    if (!KeysDiffer(AsSkinKey(outfit->GetEyeColor()), ZeroKey())) return;
    if (bodyParts->IsGuidApplied(ageIndex, genderIndex, text.c_str()) == 0) bodyParts->ApplyGuidText(text.c_str(), 1, 0);
}

// The body part system, which holds the Sim's snapshot, given the look of a human's outfit: eye colour, stored face data
// (when it has the face as a morph only) and mesh overlays; or a pet's coat and eye colour. Then all of it applied.
void ApplyOutfitLook(OutfitJob *job, cITSCASBodyPartSystem *bodyParts, ifaces::cITSPersistSystem *persist, uint32_t group)
{
    if (job->outfit->GetSpecies() == kSpeciesHuman) {
        ApplyEyeColor(bodyParts, job->outfit.Get(), job->ageIndex, job->genderIndex);
        cRZString name;
        name.Sprintf("%d", job->guid);
        if (bodyParts->HasActiveMorph(name.ToChar()) && !bodyParts->HasAgeName(name.ToChar())) {
            const cGZPersistResourceKey faceKey{kFaceDataType, group, 1, 0};
            CASRef face;
            GetResource(persist, &faceKey, kFaceDataIid, face);
            if (face) bodyParts->ImportPartData(face.Get(), name.ToChar());
        }
        job->outfit->ApplyMeshOverlays(kAllCategories);
    } else {
        const CoatLayerVector *const coat = job->outfit->GetCoatLayers();
        if (!bodyParts->ItemsMatchNewestKind5(AsBodyPartItems(coat))) bodyParts->PushKind5(coat);
        ApplyEyeColor(bodyParts, job->outfit.Get(), job->ageIndex, job->genderIndex);
    }
    bodyParts->ApplyAll(job->ageIndex, job->genderIndex, 1, 0, 0, 0);
}

// State 0 after the character: the outfit (loaded when the job has none), the body part system told its species and tones
// and, when it has a snapshot of the Sim, its look. The character named and saved, its file cleared of skins and other
// stale resources and, with kSaveFaceSkins, given the face skins made from the look.
void SetUpOutfit(OutfitJob *job, cITSCASBodyPartSystem *bodyParts, ifaces::cITSPersistSystem *persist)
{
    const uint32_t group = job->character->GetSourceFileRef()->GetGroup();
    const cGZPersistResourceKey outfitKey{kOutfitResourceType, group, 1, 0};
    if (!job->outfit) GetResource(persist, &outfitKey, cITSSimOutfitData::kInterfaceId, job->outfit);
    job->ageIndex = AgeIndex(job->outfit->GetAges());
    job->genderIndex = job->outfit->GetGenders() == kMale ? 0u : 1u;
    const SkinKey ownHairTone = *AsSkinKey(job->outfit->GetHairTone());
    const SkinKey ownSkinTone = *AsSkinKey(job->outfit->GetSkinTone());
    SkinKey hairTone = job->hasHairTone ? job->hairTone : ownHairTone;
    if (job->outfit->GetSpecies() == kSpeciesHuman) {
        const uint32_t genders = job->outfit->GetGenders();
        const uint32_t ages = job->outfit->GetAges();
        SkinKey color;
        hairTone = *HairColorKey(&color, ages, genders, &hairTone);
    }
    bodyParts->SetAge(job->outfit->GetSpecies());
    bodyParts->StoreBlockC8(&hairTone);
    const SkinKey skinTone = job->hasSkinTone ? job->skinTone : ownSkinTone;
    bodyParts->StoreBlockB8(&skinTone);
    const bool hasLook = bodyParts->RestoreSnapshot(static_cast<int32_t>(job->guid));
    if (hasLook) ApplyOutfitLook(job, bodyParts, persist, group);
    NameCharacter(job->character.Get());
    auto *const names = As<cITSCatalogResource>(job->character->GetCatalogResource());
    ifaces::cITSObjectDefinition *const definition = job->character->GetDefinition();
    const auto namesId = static_cast<uint32_t>(definition->GetField(kFieldNamesId));
    names->Save(job->character->GetSourceFileRef(), namesId);
    job->character->Save();
    cRZAutoRefCount<cIGZPersistDBSegment> file;
    FindCharacterFile(persist, outfitKey, file);
    cIGZPersistResourceKeyList keys;
    const uint32_t count = file->GetResourceKeyList(&keys, nullptr);
    for (uint32_t i = 0; i < count; ++i)
        if (std::find(std::begin(kStaleTypes), std::end(kStaleTypes), keys[i].type) != std::end(kStaleTypes))
            persist->DeleteResource(&keys[i]);
    if (hasLook && (job->kind & kSaveFaceSkins)) {
        const uint32_t archetype = (job->kind & kArchetypeInstance0) ? 0u : (job->kind & kArchetypeInstance2) ? 2u : 1u;
        job->outfit->SaveFaceSkins(file.Get(), group, false, !(job->kind & kEveryAge), ResourceKey(&hairTone),
                                   ResourceKey(&skinTone), archetype);
        RegisterFile(persist, file.Get());
    }
}

// The skins added to the outfit's parts of the category.
void WearSkins(cITSSimOutfitData *outfit, uint32_t parts, uint32_t category, const ResourceKeyVector &skins)
{
    for (const cGZPersistResourceKey &key : skins) outfit->AddPartKey(parts, category, key);
}

// State 1: the skins in the character's file for exactly the outfit's age and gender, by the part they are for (a human's are
// all faces), put on in each category in place of what the outfit has there; the skipped categories are only cleared.
void WearStoredSkins(OutfitJob *job, ifaces::cITSPersistSystem *persist)
{
    const SkinKey outfitKey = OutfitKey(job->character.Get());
    cRZAutoRefCount<cIGZPersistDBSegment> file;
    FindCharacterFile(persist, *ResourceKey(&outfitKey), file);
    std::map<uint32_t, ResourceKeyVector> skinsOfPart;
    cIGZPersistResourceKeyList keys;
    const uint32_t count = file->GetResourceKeyList(&keys, nullptr);
    cITSSimOutfitData *const outfit = job->outfit.Get();
    for (uint32_t i = 0; i < count; ++i) {
        const cGZPersistResourceKey &key = keys[i];
        if (key.type != kSkinResourceType) continue;
        cRZAutoRefCount<cITSSkinEntry> skin;
        if (!GetSkin(persist, &key, skin)) continue;
        cITSSkinEntryBase *base = skin->GetSkinEntryBase();
        const uint32_t ages = outfit->GetAges();
        if (base->GetAge() != ages) continue;
        base = skin->GetSkinEntryBase();
        const uint32_t genders = outfit->GetGenders();
        if (base->GetGender() != genders) continue;
        if (outfit->GetSpecies() == kSpeciesHuman) {
            skinsOfPart[kPartFace].push_back(key);
            continue;
        }
        const uint32_t parts = skin->GetSkinEntryBase()->GetParts();
        for (uint32_t part = 1; part; part <<= 1)
            if (parts & part) skinsOfPart[part].push_back(key);
    }
    const bool human = outfit->GetSpecies() == kSpeciesHuman;
    for (uint32_t i = 0; i < kOutfitCategoryCount; ++i) {
        const uint32_t category = 1u << i;
        const bool skipped = (category & kSkippedCategories) != 0;
        if (human) {
            outfit->ClearPartKeys(kPartFace, category);
            if (!skipped) WearSkins(outfit, kPartFace, category, skinsOfPart[kPartFace]);
            continue;
        }
        for (const uint32_t group : kPetPartGroups) {
            outfit->ClearPartKeys(group, category);
            if (skipped) continue;
            const uint32_t parts = outfit->GetAllowedParts() & group;
            if (parts) WearSkins(outfit, parts, category, skinsOfPart[parts]);
        }
    }
}
} // namespace

// 0x508c60 (3752 B). The app (used unchecked: its neighbours, objects and genetics asked), the body part system and the
// persist system asked first. Each call runs the job's state and moves it on:
//   0: without a neighbour, the one with the job's GUID and its character (none, or not placed: the result false and done);
//      then SetUpOutfit;
//   1: WearStoredSkins; 2: the parts of the two categories the game does not use dropped;
//   3: the outfit saved, all of it valid, into the character's file, which is registered;
//   4: when its look may have changed (kSaveFaceSkins, kEveryAge) the outfit cached and the Sim's thumbnail made anew;
//   5: the file's rollback ended (when asked) and the file flushed (the job's result); the edited family told;
//   6: the character's file marked saved in the save-game info; 7: done (false).
bool cTSCASSystem::StepOutfitJob(OutfitJob *job)
{
    cITSGlobals *const app = TSGlobals();
    cITSCASBodyPartSystem *const bodyParts = BodyParts();
    ifaces::cITSPersistSystem *const persist = Persist();
    ifaces::cITSNeighborManager *const neighbors = app->GetNeighborManager();
    app->GetObjectTable();
    app->GetGeneticsManager();
    switch (job->state) {
    case 0:
        ++job->state;
        if (!job->neighbor) {
            job->neighbor.Assign(As<cITSNeighbor>(neighbors->FindNeighborByKey(job->guid)));
            job->character.Assign(CharacterOf(job->neighbor.Get()));
            if (!job->character || !job->character->IsPlacementFlagSet()) {
                job->result = false;
                return false;
            }
        }
        SetUpOutfit(job, bodyParts, persist);
        return true;
    case 1:
        ++job->state;
        WearStoredSkins(job, persist);
        return true;
    case 2:
        ++job->state;
        job->outfit->ClearPartKeys(kAllParts, kUnusedCategories);
        return true;
    case 3: {
        ++job->state;
        const SkinKey outfitKey = OutfitKey(job->character.Get());
        cRZAutoRefCount<cIGZPersistDBSegment> file;
        FindCharacterFile(persist, *ResourceKey(&outfitKey), file);
        job->outfit->SetValidParts(UINT32_MAX);
        persist->SaveResource(As<ifaces::cIGZPersistResource>(job->outfit.Get()), file.Get());
        RegisterFile(persist, file.Get());
        return true;
    }
    case 4: {
        ++job->state;
        cITSUIThumbnailService *const thumbnails = ThumbnailService();
        if (!(job->kind & (kSaveFaceSkins | kEveryAge))) return true;
        ResourceManager(persist)->CacheResource(job->outfit.Get());
        thumbnails->RemoveSimThumbnail(job->guid);
        cRZAutoRefCount<cIGZBuffer> picture; // made anew and stored; not used here
        thumbnails->GetSimThumbnail(job->guid, cIGZBuffer::kIid, picture.AsPPVoid());
        return true;
    }
    case 5: {
        ++job->state;
        if (job->reloadRecord) {
            cRZAutoRefCount<cITSPersistDBSegmentWithRollback> rollback;
            const cGZPersistResourceKey key = job->outfit->GetKey();
            persist->FindSegment(&key, cITSPersistDBSegmentWithRollback::kIid, rollback.AsPPVoid());
            rollback->EndRollback();
        }
        cRZAutoRefCount<cIGZPersistDBSegment> file;
        FindCharacterFile(persist, job->outfit->GetKey(), file);
        const bool saved = file->Flush();
        if (mEditedFamily) mEditedFamily->ImportLotIntoGroup1(job->guid);
        job->result = saved;
        return true;
    }
    case 6: {
        ++job->state;
        cRZAutoRefCount<ifaces::cITSSaveGameInfo> info;
        GZCOM()->GetClassObject(kSaveGameInfoClass, kSaveGameInfoIid, info.AsPPVoid());
        if (info) {
            info->Fill();
            info->Save(job->outfit->GetGroup(), 1);
        }
        return true;
    }
    case 7:
        ++job->state;
        return false;
    default:
        return false;
    }
}

} // namespace nTSCASCore
