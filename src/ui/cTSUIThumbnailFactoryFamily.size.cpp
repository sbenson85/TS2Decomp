// cTSUIThumbnailFactoryFamily (src/ui/cTSUIThumbnailFactoryFamily.h): the scene, the people in it and the messages. Who
// stands where, and how, is in cTSUIThumbnailFactoryFamilyPoses.size.cpp. Built /O1 as the game's.
#include "ui/cTSUIThumbnailFactoryFamily.h"

#include "cas/cTSSimOutfitData.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h" // ReleaseIteratorRange
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "misc/SmallVirtuals.h" // cBranchNodesIIDFilter
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "sg/cGeometryNode.h"
#include "sg/RoofFaces.h" // GetCachedSgSystem
#include "sg/SGUtilities.h"
#include "sg/cChoreoHandler.h"
#include "sg/cCompositionTreeIterators.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILightingManager.h"
#include "sg/cLightRefNode.h"
#include "sg/cLightSettings.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cShadowManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

#include <cstring>

#pragma comment(linker, "/alternatename:_cTSUIThumbnailFactoryFamily_Constructor=??0cTSUIThumbnailFactoryFamily@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUIThumbnailFactoryFamily_Destructor=??1cTSUIThumbnailFactoryFamily@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryFamily_vftable=??_7cTSUIThumbnailFactoryFamily@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryFamily_factory_vftable=??_7cTSUIThumbnailFactoryFamily@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryFamily_message_vftable=??_7cTSUIThumbnailFactoryFamily@@6B@")

TS2_OWNED_STATIC(nGZCommandParser::EvalFunctionTable, 10fb30c); // ParseVector3's functions: the built-in ones

using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cILightRefNode;
using nGZSceneGraph::cIShape;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nTSCASCore::cITSSimOutfitData;
using thumbfactory::CreateObject;

namespace {

constexpr uint32_t kChoreoQueueClassId = 0xdaff3bda;
constexpr uint32_t kChoreoHandlerAnimClassId = 0xa9de6c9c;
constexpr uint32_t kChoreoHandlerEventClassId = 0x68ece76a;
constexpr uint32_t kShapeClassId = 0xfc6eb1f7;
constexpr uint32_t kSceneResourceType = 0xe519c933; // "_cres"
constexpr uint32_t kOutfitResourceType = 0xac598eac;
constexpr uint32_t kBufferIid = 0x20732180; // cIGZBuffer

constexpr char kBackdropResource[] = "casNeighborhoodPose_cres";
constexpr char kPersonNodeTag[] = "pXFNode";
constexpr char kSimsLayer[] = "Sims";
constexpr char kShadowMaterial[] = "FamilyThumbnailShadow";
constexpr char kMakeShadowMaterial[] = "create FamilyThumbnailShadowMaterial()";

constexpr int32_t kPictureSize = 512;
constexpr int32_t kChoreoSkipFlag = 0xf;
constexpr uint32_t kShadowLayerTag = 1; // the ground's and the shadow light's
constexpr uint32_t kLivingMembers = 3;  // cITSFamily::CountMembers: sims and pets

// Neighbour attributes.
constexpr int32_t kAgeAttribute = 0x3a;
constexpr int32_t kBodyAttribute = 0x51; // ApplyOutfitMorphs' flags
constexpr int32_t kPregnantBody = 6;     // of those: either of the shapes of a pregnancy

// The messages. The first is sent after a lot was saved, the others carry the family's id.
constexpr uint32_t kMessageSaveEnd = 0xbf;
constexpr uint32_t kMessageFamilyDeleted = 0xa4;
constexpr uint32_t kMessageFamilyMade = 0xa5;

constexpr int32_t kFirstSpecialFamily = 32000; // the ids from here on are not households

// Shape attributes, by the kind their ids share.
constexpr uint32_t kVector2Attributes = 0x9f5fdb6;
constexpr uint32_t kFloatAttributes = 0x9f5fdb0;

cITSPersistSystem *PersistSystem() // 0xb390c0
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

nTSSG::cILightSettings *LightSettings()
{
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    return static_cast<nTSSG::cILightingManager *>(system->GetLightingManager())->LightSettings();
}

nTSSG::cIShadowManager *ShadowManager()
{
    return static_cast<nTSSG::cIShadowManager *>(thumbfactory::StateService()->GetShadowManager());
}

nGZSceneGraph::cIMaterialManager *MaterialManager()
{
    return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedMaterialManager());
}

cITSUIThumbnailService *ThumbnailService(cITSUIServiceManager *services)
{
    return static_cast<cITSUIThumbnailService *>(services->GetService3());
}

bool ShadowsAreOn()
{
    gz::AnyBoolean on(1);
    ScopedRef settings{};
    const GZServiceString name("thumbnailShadows");
    AcquireSettingsService(&settings);
    static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&name, &on);
    settings.ReleaseObject();
    return on.mValue;
}

void AddChoreoHandler(cIChoreoQueue *queue, cRZAutoRefCount<cIChoreoHandler> &handler, uint32_t classId)
{
    CreateObject(classId, cIChoreoHandler::kIid, handler);
    if (handler) queue->AddHandler(handler.Get());
}

// The model the outfit describes, in everyday (or maternity) clothes even while the sim wears something else.
void LoadModel(cITSSimOutfitData &outfit, int16_t body, cRZAutoRefCount<cICompositionTreeNode> &model)
{
    outfit.LoadSkeletonModel(model.AsOut());
    const bool wearsOverrides = outfit.WearsOverrides();
    outfit.SetWearOverrides(false);
    outfit.ApplyParts(model.Get(),
                      (body & kPregnantBody) != 0 ? nTSCASCore::kCategoryMaternity : nTSCASCore::kCategoryCasual1, 0, true,
                      false);
    outfit.SetWearOverrides(wearsOverrides);
}

// An iterator range, released when it goes out of scope.
template <class Range> struct HeldRange {
    Range range{};
    HeldRange() = default;
    HeldRange(const HeldRange &) = delete;
    HeldRange &operator=(const HeldRange &) = delete;
    ~HeldRange()
    {
        cIGZUnknown *const iterators[3] = {range.mCurrent, range.mBegin, range.mEnd};
        nGZEvent::ReleaseIteratorRange(iterators);
    }
};

// Calls visit(name, index) for each of the shape's attributes of a kind.
template <class Visit> void ForEachAttribute(cIShapeRefNode &shape, uint32_t kind, Visit visit)
{
    HeldRange<nGZSceneGraph::cArrayAttributeEntryRange> held;
    shape.MakeIterator51(&held.range, kind);
    uint32_t index = 0;
    for (auto *const entry = held.range.mCurrent; !entry->IsEqual(held.range.mEnd); entry->Next()) {
        visit(entry->Get().mName, index);
        ++index;
    }
}

void ResetEyesOfShape(cIShapeRefNode &shape)
{
    ForEachAttribute(shape, kVector2Attributes, [&shape](const char *name, uint32_t index) {
        if (_stricmp("eyedirection", name) != 0) return;
        const nGZEvent::cVector2fEvent ahead(0.0f, 0.0f);
        shape.SetAttribute(kVector2Attributes, index, nGZEvent::AsAttributeValue(&ahead));
    });
    ForEachAttribute(shape, kFloatAttributes, [&shape](const char *name, uint32_t index) {
        if (_stricmp("l_eyestretch", name) != 0 && _stricmp("r_eyestretch", name) != 0) return;
        const nGZEvent::cFloatEvent none(0.0f);
        shape.SetAttribute(kFloatAttributes, index, nGZEvent::AsAttributeValue(&none));
    });
}

} // namespace

// ---- cPerson ----

cTSUIThumbnailFactoryFamily::cPerson::cPerson(cITSNeighbor *neighbor, cITransformNode *transform,
                                              cICompositionTreeNode *model, cIChoreoQueue *queue)
    : mTransform(transform), mModel(model), mQueue(queue), mNeighbor(neighbor)
{
}

cTSUIThumbnailFactoryFamily::cPerson::~cPerson() {}

cTSUIThumbnailFactoryFamily::cPerson &cTSUIThumbnailFactoryFamily::cPerson::operator=(const cPerson &other)
{
    mTransform = other.mTransform;
    mModel = other.mModel;
    mQueue = other.mQueue;
    mNeighbor = other.mNeighbor;
    mInUnit = other.mInUnit;
    mSpot = other.mSpot;
    mPose.mString = other.mPose.mString;
    mDisgruntled = other.mDisgruntled;
    return *this;
}

int32_t cTSUIThumbnailFactoryFamily::cPerson::GetAge() const
{
    const auto stage = static_cast<int16_t>(mNeighbor->GetLifeStage());
    return stage == kYoungAdult ? kAdult : stage;
}

// ---- cTSUIThumbnailFactoryFamily ----

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryFamily::Create() { return new cTSUIThumbnailFactoryFamily; }

cTSUIThumbnailFactoryFamily::cTSUIThumbnailFactoryFamily()
{
    mMessageIds.insert(kMessageSaveEnd);
    mMessageIds.insert(kMessageFamilyDeleted);
    mMessageIds.insert(kMessageFamilyMade);
    mDefaultWidth = kPictureSize;
    mDefaultHeight = kPictureSize;
}

cTSUIThumbnailFactoryFamily::~cTSUIThumbnailFactoryFamily() noexcept {}

bool cTSUIThumbnailFactoryFamily::Init()
{
    if (!cTSUIThumbnailFactorySceneBased::Init()) return false;
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSUIThumbnailFactoryFamily::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mBackdrop.Assign(nullptr);
    Clear();
    return cTSUIThumbnailFactorySceneBased::Shutdown();
}

void cTSUIThumbnailFactoryFamily::Clear()
{
    mPeople.clear();
    mUnits.clear();
    mUnitOf.clear();
    mCouples.clear();
    for (std::list<cPerson *> &people : mByAge) people.clear();
    for (std::deque<uint32_t> &spots : mFreeSpots) spots.clear();
}

// ---- the messages ----

bool cTSUIThumbnailFactoryFamily::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    const uint32_t type = standard->GetType();
    if (type != kMessageSaveEnd && type != kMessageFamilyDeleted && type != kMessageFamilyMade) return false;
    cITSGlobals *const globals = TSGlobals();
    cITSUIServiceManager *const services = GetUIServiceManager();

    if (type != kMessageSaveEnd) {
        if (globals && services && ThumbnailService(services) && standard->HasData1())
            ThumbnailService(services)->RemoveFamilyThumbnail(standard->GetData1());
        return false;
    }

    // The family that is played may look different now: its picture is made anew, so that the neighbourhood has it.
    if (!globals || !globals->GetGameStateController()) return false;
    auto *const state = As<cITSGameStateController>(globals->GetGameStateController());
    if (state->IsCasLot() || state->IsCommunityLot()) return false;
    if (!services || !ThumbnailService(services)) return false;
    auto *const family = As<cITSFamily>(state->GetActiveFamily());
    if (!family) return false;
    const auto id = static_cast<int32_t>(family->GetFamilyId());
    if (id <= 0 || id >= kFirstSpecialFamily) return false;
    cITSUIThumbnailService *const thumbnails = ThumbnailService(services);
    thumbnails->RemoveFamilyThumbnail(static_cast<uint32_t>(id));
    cRZAutoRefCount<cIGZUnknown> picture;
    thumbnails->GetFamilyThumbnail(static_cast<uint32_t>(id), kBufferIid, picture.AsPPVoid());
    return true;
}

// ---- the scene ----

bool cTSUIThumbnailFactoryFamily::AddSubject(uint32_t familyId, uint32_t)
{
    Clear();
    cITSGlobals *const globals = TSGlobals();
    if (!globals || !globals->GetFamilyManager() || !globals->GetNeighborManager()) return false;
    if (!mBackdrop) LoadBackdrop();
    auto *const neighbors = As<cITSNeighborManager>(globals->GetNeighborManager());
    auto *const families = As<cITSFamilyManager>(globals->GetFamilyManager());

    bool posed = false;
    if (cITSFamily *const family = families->GetFamily(static_cast<int32_t>(familyId))) {
        cRZAutoRefCount<cIShapeRefNode> holder;
        if (CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) {
            SetModel(holder.Get(), nullptr);
            if (mBackdrop) {
                if (SetUpAnimation()) {
                    const auto count = static_cast<int32_t>(family->CountMembers(kLivingMembers));
                    for (int32_t i = 0; i < count; ++i) {
                        void *const neighbor = neighbors->FindNeighborByKey(family->GetMemberId(i));
                        if (neighbor) AddPerson(static_cast<cITSNeighbor *>(neighbor));
                    }
                    PoseEveryone();
                    posed = true;
                }
                if (ShadowsAreOn()) AddShadow(*holder.Get(), posed);
                LightSettings()->Apply(mBackdrop.Get());
                holder->AddChild(mBackdrop.Get());
            }
        }
    }
    Clear();
    return posed;
}

void cTSUIThumbnailFactoryFamily::LoadBackdrop()
{
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, kBackdropResource, kSceneResourceType, nullptr);
    const cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
    static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager())
        ->GetPrivateResource(key, cICompositionTreeNode::kIid, mBackdrop.AsPPVoid(), 0, 0);
}

__declspec(noinline) bool cTSUIThumbnailFactoryFamily::AddPerson(cITSNeighbor *neighbor)
{
    auto *const selector = static_cast<cITSObjectSelector *>(neighbor->GetPersonData());
    if (!selector) return false;
    cITSObjectFileRef *const file = selector->GetSourceFileRef();
    const auto body = static_cast<int16_t>(neighbor->GetAttribute(kBodyAttribute));

    const cRZAutoRefCount<cICompositionTreeNode> scene(mModel);
    cRZAutoRefCount<cITransformNode> transform;
    CreateObject(thumbfactory::kTransformNodeClassId, cITransformNode::kIid, transform);
    nGZSceneGraph::SetNodeTag(transform.Get(), kPersonNodeTag);

    cRZAutoRefCount<cICompositionTreeNode> model;
    cITSPersistSystem *const resources = PersistSystem();
    const uint32_t key[4] = {kOutfitResourceType, file->GetGroup(), 1, 0};
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (static_cast<uint8_t>(resources->GetResource(key, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0)))
        LoadModel(*outfit.Get(), body, model);
    if (!model) return false;

    scene->AddChild(transform.Get());
    transform->AddChild(model.Get());
    cRZAutoRefCount<cIChoreoQueue> queue;
    CreateObject(kChoreoQueueClassId, cIChoreoQueue::kIid, queue);
    transform->AddExtension(queue.Get());
    queue->SetSkipFlag(kChoreoSkipFlag);
    queue->CollectIKTargets(false);
    if (outfit) nGZSceneGraph::ScaleSkeleton(queue.Get(), outfit->GetStretch(), 1);
    cRZAutoRefCount<cIChoreoHandler> animHandler;
    AddChoreoHandler(queue.Get(), animHandler, kChoreoHandlerAnimClassId);
    cRZAutoRefCount<cIChoreoHandler> eventHandler;
    AddChoreoHandler(queue.Get(), eventHandler, kChoreoHandlerEventClassId);
    const auto age = static_cast<int16_t>(neighbor->GetAttribute(kAgeAttribute));
    ApplyOutfitMorphs(age, static_cast<uint32_t>(static_cast<int32_t>(body)), queue.Get());

    cPerson &person = mPeople[neighbor->GetId()];
    person = cPerson(neighbor, transform.Get(), model.Get(), queue.Get());
    mByAge[person.GetAge()].push_back(&person);
    const uint32_t simsBit = nGZSceneGraph::RenderGroupRegistry()->BitOfName(kSimsLayer);
    nGZSceneGraph::SetLayerBitsInTree(transform.Get(), 1u << simsBit, 0);
    return true;
}

void cTSUIThumbnailFactoryFamily::AddShadow(cIShapeRefNode &holder, bool posed)
{
    if (!MaterialManager()->IsLoaded(kShadowMaterial))
        GetCachedSceneGraphSystem()->GetMaterialParser()->RunLine(kMakeShadowMaterial);
    const nGZSceneGraph::ShapeMaterialHandle material(kShadowMaterial);
    const nGZSceneGraph::MaterialInfo info = MaterialManager()->GetInfo(material.mIndex);
    if (!info.name) return;

    float lightDirection[3] = {1.0f, 1.0f, 2.0f};
    auto *const definition = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material);
    if (const char *const text = definition->FindProperty("lightDirection")) ParseVector3(text, lightDirection);
    UpdateAnimation(); // the shadow of the people in their poses
    if (!posed) return;
    cRZAutoRefCount<cIGZUnknown> shadow; // a light node that projects the shadow's picture
    const bool made = ShadowManager()->MakeStaticShadow(lightDirection, mModel.Get(), shadow.AsOut()) != 0;
    if (made) AddGround(holder, static_cast<cILightRefNode *>(shadow.Get()));
}

void cTSUIThumbnailFactoryFamily::AddGround(cIShapeRefNode &holder, cILightRefNode *shadow)
{
    cRZAutoRefCount<cIShapeRefNode> ground;
    CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, ground);
    cRZAutoRefCount<cIShape> shape;
    CreateObject(kShapeClassId, cIShape::kIid, shape);
    const float center[3] = {1.0f, 0.0f, 0.0f};
    const float size[2] = {8.0f, 8.0f};
    cRZAutoRefCount<nGZSceneGraph::cIGeometryNode> quad;
    nGZSceneGraph::MakePlainQuadMesh(quad.AsOut(), center, size, false);
    ground->AddShape(shape.Get());
    shape->AddPart(quad.Get(), 0);
    shape->BindMaterial(kShadowMaterial, "layer");
    ground->SetLayerTag(kShadowLayerTag);
    if (shadow) {
        shadow->SetLayerTag(kShadowLayerTag);
        shadow->SetLightFlag(0);
        holder.AddChild(shadow);
    }
    holder.AddChild(ground.Get());
}

bool cTSUIThumbnailFactoryFamily::UpdateAnimation()
{
    const bool updated = cTSUIThumbnailFactorySceneBased::UpdateAnimation();
    ResetEyes(mScene.Get());
    return updated;
}

void __stdcall ResetEyes(cICompositionTreeNode *root)
{
    if (!root) return;
    nRZSceneGraph::cBranchNodesIIDFilter shapes(cIShapeRefNode::kIid);
    HeldRange<nGZSceneGraph::cCompositionTreeNodeRange> held;
    root->MakeIterator44(&held.range, 0, &shapes);
    for (auto *const node = held.range.mCurrent; !node->IsEqual(held.range.mEnd); node->Next()) {
        cRZAutoRefCount<cIShapeRefNode> shape;
        node->Get()->QueryInterface(cIShapeRefNode::kIid, shape.AsPPVoid());
        if (shape) ResetEyesOfShape(*shape.Get());
    }
}

bool __cdecl ParseVector3(const char *text, float *out)
{
    try {
        gzexpr::Value value;
        nGZCommandParser::ExpressionEvaluator::Of(&ts2_rva_10fb30c)->Evaluate(&value, text);
        if (value.type != 3) return false;
        std::memcpy(out, value.v, 3 * sizeof(float));
        return true;
    } catch (const nGZCommandParser::cError &) {
        return false;
    }
}
