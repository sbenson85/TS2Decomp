// cTSUIThumbnailFactoryPhotoBooth: the pictures two sims have taken in a photo booth. The scene is the booth's model with
// a copy of each sim in it; four poses are drawn into the quarters of one picture.
#include "cas/BodyPartIds.h"
#include "cas/cTSSimOutfitData.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZRandom.h"
#include "sg/RoofFaces.h" // GetCachedSgSystem
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cCustomStatisticsTraversal.h" // nTSSG::cIPerson
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILightingManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightSettings.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSkinExtension.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

#include <algorithm>
#include <set>

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryPhotoBooth_vftable=??_7cTSUIThumbnailFactoryPhotoBooth@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryPhotoBooth_factory_vftable=??_7cTSUIThumbnailFactoryPhotoBooth@@6BcITSUIThumbnailFactory@@@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryPhotoBooth_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryPhotoBooth_factory_vftable;

using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIRenderTargetTexture;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using nTSCASCore::cITSSimOutfitData;
using thumbfactory::CreateObject;
using thumbfactory::kSkipFlag;
using thumbfactory::SceneObjectRef;
using thumbfactory::StateService;

namespace {

constexpr uint32_t kChoreoQueueClassId = 0xdaff3bda;
constexpr uint32_t kChoreoHandlerAnimClassId = 0xa9de6c9c;
constexpr uint32_t kChoreoHandlerEventClassId = 0x68ece76a;
constexpr uint32_t kSceneResourceType = 0xe519c933; // "_cres"
constexpr uint32_t kOutfitResourceType = 0xac598eac;
constexpr uint32_t kScenePersonIid = 0x1a34f3f4;    // nTSSG::cIPerson
constexpr uint32_t kPropertySetIid = 0x4bb0d269;    // cIGZPropertySetString

constexpr char kRoomResource[] = "photoBoothBackdrop_cres";
constexpr char kRoomViewer[] = "camera_thumbnail_photoBoothBackdrop";
constexpr char kSpotFormat[] = "photoboothbackdrop_slot_%d";
constexpr char kPoserNodeTag[] = "pXFNode";
constexpr char kSimsLayer[] = "Sims";

// The poses' animations. A pair's names end in the poser's part; the sims' ages are the letters in front.
constexpr const char *kMoodNames[cTSUIThumbnailFactoryPhotoBooth::kMoodCount] = {"normal", "romantic", "goofy"};
constexpr const char *kPairParts[] = {"", "-simA", "-simB", ""}; // by the poser's number
constexpr char kSinglePose[] = "%s-photoBooth-pose-%s-0%d_anim";
constexpr char kPairPose[] = "%s2%s-photoBooth-pose-%s-0%d%s_anim";
constexpr char kVampirePose[] = "%s-photoBooth-pose-vampire-0%d_anim";

// Person data.
constexpr uint32_t kAgeData = 0x3a;
constexpr uint32_t kBodyData = 0x51;     // ApplyOutfitMorphs' flags
constexpr uint32_t kCreatureData = 0x54;
constexpr uint32_t kVampireFlag = 4;
constexpr int16_t kOldestChild = 0xf;

constexpr uint32_t kSpotOfSingle = 3; // a sim alone stands on the third spot, in the middle

constexpr uint32_t kThumbnailRenderType = 0xb;
constexpr int32_t kChoreoSkipFlag = 0xf;
constexpr uint32_t kAnimNow = 0x80000100; // AttachAnimation: start right away
constexpr int32_t kPictureSize = 256;

using cPoser = cTSUIThumbnailFactoryPhotoBooth::cPoser;

cITSPersistSystem *PersistSystem() // 0xb390c0
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

nTSSG::cILightSettings *LightSettings()
{
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    return static_cast<nTSSG::cILightingManager *>(system->GetLightingManager())->LightSettings();
}

int16_t PersonData(cITSPerson *person, uint32_t index)
{
    return static_cast<int16_t>(person->GetPersonData(index, 1));
}

void AddChoreoHandler(cIChoreoQueue *queue, cRZAutoRefCount<cIChoreoHandler> &handler, uint32_t classId)
{
    CreateObject(classId, cIChoreoHandler::kIid, handler);
    if (handler) queue->AddHandler(handler.Get());
}

// The sim's own outfit resource, kept with its object definition.
bool FindOutfit(cITSPerson *person, cRZAutoRefCount<cITSSimOutfitData> &outfit)
{
    PersistSystem(); // 0x73b3b3 asks for the service before the group and again after
    const uint32_t group = person->GetSimObject()->GetObjectInfo()->GetSourceFileRef()->GetGroup();
    const uint32_t key[4] = {kOutfitResourceType, group, 1, 0};
    cITSPersistSystem *const resources = PersistSystem();
    return static_cast<uint8_t>(
               resources->GetResource(key, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0)) != 0;
}

bool ReadProperty(cIGZPropertySetString *set, const char *name, cIGZAny *value)
{
    const GZServiceString key(name);
    return set->GetPropertyValue(&key, value);
}

} // namespace

// ---- cPoser ----

cTSUIThumbnailFactoryPhotoBooth::cPoser::cPoser(cITSPerson *person, cITransformNode *transform,
                                                cICompositionTreeNode *model, cIChoreoQueue *queue, uint32_t number)
    : mTransform(transform), mModel(model), mQueue(queue), mPerson(person), mNumber(number)
{
}

cTSUIThumbnailFactoryPhotoBooth::cPoser::~cPoser() {}

// ---- cTSUIThumbnailFactoryPhotoBooth ----

const void *cTSUIThumbnailFactoryPhotoBooth::OwnVTable() { return &ts2_cTSUIThumbnailFactoryPhotoBooth_vftable; }
const void *cTSUIThumbnailFactoryPhotoBooth::OwnFactoryVTable()
{
    return &ts2_cTSUIThumbnailFactoryPhotoBooth_factory_vftable;
}

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryPhotoBooth::Create() { return new cTSUIThumbnailFactoryPhotoBooth; }

cTSUIThumbnailFactoryPhotoBooth::cTSUIThumbnailFactoryPhotoBooth()
{
    mDefaultWidth = 2 * kPictureSize;
    mDefaultHeight = 2 * kPictureSize;
}

cTSUIThumbnailFactoryPhotoBooth::~cTSUIThumbnailFactoryPhotoBooth() noexcept {}

bool cTSUIThumbnailFactoryPhotoBooth::Shutdown()
{
    mRoom.Assign(nullptr);
    mPersonIds.clear();
    mPosers.clear();
    mPoses.clear();
    return cTSUIThumbnailFactorySceneBased::Shutdown();
}

bool cTSUIThumbnailFactoryPhotoBooth::Render(uint32_t, uint32_t, uint32_t, void **) { return false; }

bool cTSUIThumbnailFactoryPhotoBooth::ClearPosers()
{
    mPersonIds.clear();
    mPosers.clear();
    return true;
}

// ---- the sims ----

bool cTSUIThumbnailFactoryPhotoBooth::AddPoser(cITSPerson *person)
{
    if (person == nullptr) return false;
    SceneObjectRef<nTSSG::cIPerson> scenePerson;
    cRZAutoRefCount<cICompositionTreeNode> model;
    person->GetSimObject()->QueryComponent(thumbfactory::kSceneObjectClassId, kScenePersonIid, scenePerson.AsPPVoid());
    if (!scenePerson) return false;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (FindOutfit(person, outfit)) {
        outfit->LoadSkeletonModel(model.AsOut());
        CopyOutfitSkins(static_cast<nTSSG::cIObject *>(scenePerson.Get()), model.Get(), nTSCASCore::kHumanParts);
    }
    if (!model) return false;

    const cRZAutoRefCount<cICompositionTreeNode> booth(mModel.Get());
    cRZAutoRefCount<cITransformNode> transform;
    CreateObject(thumbfactory::kTransformNodeClassId, cITransformNode::kIid, transform);
    nGZSceneGraph::SetNodeTag(transform.Get(), kPoserNodeTag);
    booth->AddChild(transform.Get());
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
    const int16_t age = PersonData(person, kAgeData);
    const int16_t body = PersonData(person, kBodyData);
    ApplyOutfitMorphs(age, static_cast<uint32_t>(body), queue.Get());
    mAnimManager->AddQueue(queue.Get());
    const uint32_t simsBit = nGZSceneGraph::RenderGroupRegistry()->BitOfName(kSimsLayer);
    nGZSceneGraph::SetLayerBitsInTree(transform.Get(), 1u << simsBit, 0);
    mPosers.push_back(
        cPoser(person, transform.Get(), model.Get(), queue.Get(), static_cast<uint32_t>(mPosers.size()) + 1));
    return true;
}

__declspec(noinline) void __cdecl CopyOutfitSkins(nGZSceneGraph::cIObjectGraphNode *source, cICompositionTreeNode *model,
                                                  uint32_t parts)
{
    using namespace nTSCASCore;
    std::set<uint32_t> words;
    if ((parts & kPartFace) != 0) words.insert(kSkinWordFace);
    if ((parts & kPartHair) != 0) words.insert(kSkinWordHairExtra);
    if ((parts & kPartTop) != 0) words.insert(kSkinWordTop);
    if ((parts & kPartBottom) != 0) words.insert(kSkinWordBottom);
    if ((parts & kPartBody) != 0) words.insert(kSkinWordBody);
    if ((parts & kPartAccessory) != 0) words.insert(kSkinWordAccessory);
    if ((parts & kTailParts) != 0) words.insert(kSkinWordTail);
    if ((parts & kEarParts) != 0) words.insert(kSkinWordEars);

    nGZSceneGraph::SkinVector skins;
    nGZSceneGraph::cISkinExtension *skin = nullptr;
    while ((skin = nGZSceneGraph::NextSkinExtension(source, skin)) != nullptr)
        if (words.find(skin->GetWord()) != words.end()) skins.push_back(skin);
    nGZSceneGraph::LoadPersonPart(model, &skins, kSkipFlag);
}

// ---- the poses ----

void cTSUIThumbnailFactoryPhotoBooth::ChoosePose(cPoser *poser, int32_t pose)
{
    if (poser == nullptr || poser->mNumber == 0) return;
    const char *const age = PersonData(poser->mPerson.Get(), kAgeData) <= kOldestChild ? "c" : "a";
    cRZString &name = poser->mAnimation;
    if (mPoserCount != 1)
        name.Sprintf(kPairPose, age, age, kMoodNames[mMood], pose, kPairParts[poser->mNumber]);
    else if ((poser->mPerson->GetPersonData(kCreatureData, 1) & kVampireFlag) != 0 && mMood == kNormal)
        name.Sprintf(kVampirePose, age, pose);
    else
        name.Sprintf(kSinglePose, age, kMoodNames[mMood], pose);
}

void cTSUIThumbnailFactoryPhotoBooth::PlacePoser(cPoser *poser)
{
    const cRZAutoRefCount<cITransformNode> transform(poser->mTransform);
    const cRZAutoRefCount<cIChoreoQueue> queue(poser->mQueue);
    if (mPoserCount == 1) poser->mNumber = kSpotOfSingle;
    cRZString spotName;
    spotName.Sprintf(kSpotFormat, poser->mNumber);
    cITransformNode *const spot = nGZSceneGraph::FindNodeByName(spotName.ToChar(), mRoom.Get(), kSkipFlag);
    if (spot == nullptr || !transform || !queue || !mAnimManager || poser->mAnimation.Strlen() == 0) return;

    transform->SetTranslation(spot->GetWorldTransform().Translation());
    transform->SetRotation(spot->GetWorldTransform().Rotation());
    queue->RefreshNodes();
    queue->DeactivateAll();
    cRZAutoRefCount<cIAnimResource> animation;
    StateService()->FindAnimation(poser->mAnimation.ToChar(), animation.AsPPVoid(), 0);
    if (!animation) return;

    const uint32_t priority = animation->RecordField8Bits8To11();
    RZAutoRef instance{nullptr};
    cICompositionTreeNode *const parent = transform->GetParent();
    const cRigidTransform placement = transform->GetLocalTransform();
    // Half way into the animation: that is the pose.
    nGZSceneGraph::AttachAnimation(&instance.mObject, queue.Get(), nullptr, nullptr, animation.Get(),
                                   static_cast<int32_t>(kAnimNow), 0, 0.5f, 1.0f, 5, priority, 1.0f, nullptr, 0, 1, 1.0f,
                                   0.0f, reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&placement), parent,
                                   nullptr, 0, 1);
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase(); // the queue keeps it
}

bool cTSUIThumbnailFactoryPhotoBooth::AddSubject(uint32_t instance, uint32_t)
{
    if (TSGlobals() == nullptr || !mModel) return false;
    const int32_t pose = mPoses[instance];
    for (cPoser &poser : mPosers) {
        ChoosePose(&poser, pose);
        PlacePoser(&poser);
    }
    return true;
}

// ---- the pictures ----

void cTSUIThumbnailFactoryPhotoBooth::LoadRoom()
{
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, kRoomResource, kSceneResourceType, nullptr);
    const cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
    // A private copy: the sims are added to it.
    auto *const resources = static_cast<cIGZPersistResourceManager *>(PersistSystem()->GetResourceManager());
    resources->GetPrivateResource(key, cICompositionTreeNode::kIid, mRoom.AsPPVoid(), 0, 0);
}

// The booth's model with the sims in it, under `holder` in the scene; and which pose each picture shows.
void cTSUIThumbnailFactoryPhotoBooth::SetUpBooth(cRZAutoRefCount<cIShapeRefNode> &holder)
{
    if (!CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) return;
    SetModel(holder.Get(), nullptr);
    if (!mRoom || !SetUpAnimation()) return;
    LightSettings()->Apply(mRoom.Get());
    holder->AddChild(mRoom.Get());
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    for (const uint32_t id : mPersonIds) {
        cRZAutoRefCount<cITSPerson> person;
        auto *const object = static_cast<cIGZUnknown *>(objects->FindObject(static_cast<int32_t>(id)));
        if (object != nullptr && object->QueryInterface(cITSPerson::kIid, person.AsPPVoid())) AddPoser(person.Get());
    }
    mPoserCount = static_cast<int32_t>(mPosers.size());
    PickPoses();
}

// Every pose once, in a random order.
void cTSUIThumbnailFactoryPhotoBooth::PickPoses()
{
    cRZRandom random;
    random.Construct(ClockSeedAt(0x73baf6)); // clock(), as the original (seed control keys it by that site)
    while (mPoses.size() < kPoseCount) {
        const auto pose = static_cast<int32_t>(random.RandomUint32Uniform(kPoseCount) + 1);
        if (std::find(mPoses.begin(), mPoses.end(), pose) == mPoses.end()) mPoses.push_back(pose);
    }
}

// Draws each pose into its quarter of the render target, then reads the whole back.
bool cTSUIThumbnailFactoryPhotoBooth::TakePictures(uint32_t iid, void **out)
{
    if (!mViewer || !HasTarget()) return false;
    auto *const target = static_cast<cIRenderTargetTexture *>(mViewer->GetHandleTexture());
    if (target == nullptr) return false;
    const float transparentBlack[4] = {};
    target->Clear(nullptr, transparentBlack, 1.0f, 0);
    mViewer->SetRenderType(kThumbnailRenderType);
    LoadViewer(mRoom.Get(), kRoomViewer, nullptr);
    for (uint32_t picture = 0; picture < kPoseCount; ++picture) {
        if (!AddSubject(picture, 0)) continue;
        UpdateAnimation();
        const int32_t left = static_cast<int32_t>(picture % 2) * kPictureSize;
        const int32_t top = static_cast<int32_t>(picture / 2) * kPictureSize;
        mPictureRect = {left, top, left + kPictureSize, top + kPictureSize};
        UpdateViewport();
        mViewer->Render();
    }
    mPictureRect = {0, 0, mDefaultWidth, mDefaultHeight};
    return ReadBackPixels(iid, out);
}

bool cTSUIThumbnailFactoryPhotoBooth::RenderWithProperties(uint32_t, cIGZUnknown *properties, uint32_t, uint32_t,
                                                           uint32_t iid, void **out)
{
    cRZAutoRefCount<cIGZPropertySetString> set;
    if (properties == nullptr || !properties->QueryInterface(kPropertySetIid, set.AsPPVoid())) return false;
    gz::AnyBoolean successCase(0);
    gz::AnySint32 mood(0);
    gz::AnySint32 simA(0);
    gz::AnySint32 simB(0);
    // Each is asked for, also when one before it is missing.
    bool complete = ReadProperty(set.Get(), "successCase", &successCase);
    complete &= ReadProperty(set.Get(), "type", &mood);
    complete &= ReadProperty(set.Get(), "simA", &simA);
    complete &= ReadProperty(set.Get(), "simB", &simB);
    if (!complete) return false;
    mSuccessCase = successCase.mValue;
    mMood = static_cast<uint32_t>(mood.mValue);
    if (mMood >= kMoodCount) return false;

    mPersonIds.clear();
    mPosers.clear();
    mPoses.clear();
    mPersonIds.push_back(static_cast<uint32_t>(simA.mValue));
    mPersonIds.push_back(static_cast<uint32_t>(simB.mValue));
    if (!mRoom) LoadRoom();
    bool rendered = false;
    if (SetUpScene()) {
        cRZAutoRefCount<cIShapeRefNode> holder;
        SetUpBooth(holder);
        rendered = TakePictures(iid, out);
        CleanUpScene();
    }
    mPosers.clear();
    mPersonIds.clear();
    return rendered;
}
