#include "ui/cTSUIThumbnailFactorySimHead.h"

#include "cas/cTSSimOutfitData.h"
#include "compgeom/ConvexShapes.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/Quaternion.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGUtilities.h"
#include "sg/cIPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSPersistSystem.h"
#include "ui/NeighborOutfit.h"
#include "ui/SimHeadAccessories.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h" // CopyOutfitSkins
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"

#include <algorithm>
#include <cmath>

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySimHead_vftable=??_7cTSUIThumbnailFactorySimHead@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySimHead_factory_vftable=??_7cTSUIThumbnailFactorySimHead@@6BcITSUIThumbnailFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactorySimHead_message_vftable=??_7cTSUIThumbnailFactorySimHead@@6B@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySimHead_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySimHead_factory_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactorySimHead_message_vftable;

using math::Quaternion;
using nGZCompGeom::BoundBox;
using nGZCompGeom::cITranslatedCuboidBound;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using nGZSceneGraph::cRigidTransform;
using nTSCASCore::cITSSimOutfitData;
using thumbfactory::CreateObject;
using thumbfactory::kSkipFlag;

namespace {

constexpr int32_t kPictureSize = 256;

// The messages after which pictures are out of date.
constexpr uint32_t kMessageSimDeleted = 0x9d; // data 1: the neighbour's id
constexpr uint32_t kMessageLotUnloaded = 0xb5;
// The neighbourhood changed or was saved: sent by GoToLot (0xc3adc3), by the save controller's Step (0xc45a3d) and once
// the templates are set up (0xc31a9e).
constexpr uint32_t kMessageUnidentifiedBE = 0xbe;

constexpr uint32_t kOutfitResourceType = 0xac598eac;
constexpr uint32_t kSegmentIid = 0x656b8f0c;
constexpr uint32_t kPropertySetIid = 0x4bb0d269; // cIGZPropertySetString

constexpr char kHeadLightRig[] = "UIUCPHead";
constexpr char kHeadNode[] = "head";
constexpr char kGlassesGrip[] = "glasses_grip";
constexpr char kHatGrip[] = "hat_grip";

// The poses, numbered from 1: the letter is the age or the kind of pet; a sim's name goes on with its gender and what creature
// it is.
constexpr char kSimPose[] = "%c-UIPose-%s%s%02d_anim";
constexpr char kPetPose[] = "%c-UIPose-pose%d_anim";
constexpr char kHateLetterPose[] = "a-hateLetterPose-%02d_anim";
constexpr int32_t kHateLetterPoses = 2;
constexpr int32_t kTypeHateLetter = 1; // the "type" property

// Person data, also as a neighbour's attributes.
constexpr uint32_t kAgeData = 0x3a;
constexpr uint32_t kCreatureData = 0x54;
constexpr uint32_t kYoungAdultData = 0xaf;
constexpr uint32_t kZombieFlag = 0x1;
constexpr uint32_t kVampireFlag = 0x4;
constexpr uint32_t kWerewolfFlag = 0x40;

constexpr uint32_t kFemale = 1; // of the gender masks
constexpr uint32_t kMale = 2;

// The ages and kinds of pet (cITSPerson::GetAgeCategory, cITSNeighbor::GetLifeStage).
enum LifeStage : int32_t {
    kChildStage = 1,
    kToddlerStage = 2,
    kLargeDogStage = 5,
    kOldLargeDogStage = 6,
    kSmallDogStage = 7,
    kOldSmallDogStage = 8,
    kCatStage = 9,
    kOldCatStage = 10,
    kYoungDogStage = 11,
    kKittenStage = 12,
    kBabyStage = 13,
};

// The part of a model the picture shows, around its head: from `low` to `high`.
struct HeadBox {
    Vec3 low, high;
};
constexpr HeadBox BoxOf(float x, float y, float z) { return {{-x, -y, -z}, {x, y, z}}; }
constexpr HeadBox kHumanBox = {{-0.15f, -0.15f, -0.1f}, {0.15f, 0.15f, 0.2f}};
constexpr HeadBox kLargeDogBox = BoxOf(0.11f, 0.16f, 0.125f);
constexpr HeadBox kSmallDogBox = BoxOf(0.065f, 0.08f, 0.07f);
constexpr HeadBox kCatBox = BoxOf(0.085f, 0.085f, 0.085f);
constexpr HeadBox kPuppyBox = BoxOf(0.085f, 0.085f, 0.085f);
constexpr HeadBox kKittenBox = BoxOf(0.075f, 0.075f, 0.075f);

constexpr float kPetFovScale = 0.666f; // the pets' pictures leave room for less around the head
constexpr float kClosest = 0.01f;

// The models look away from the viewer: half a turn about z.
constexpr float kUpAxis[3] = {0.0f, 0.0f, 1.0f};
constexpr double kQuarterTurn = 1.5707963705062866; // the half angle, pi / 2 as a float

HeadBox HeadBoxOf(uint32_t species, uint32_t ages)
{
    using namespace nTSCASCore;
    if (species == kSpeciesHuman) return kHumanBox;
    if (ages == kAgeBaby) return (species & kSpeciesCat) != 0 ? kKittenBox : kPuppyBox;
    if ((species & kSpeciesLargeDog) != 0) return kLargeDogBox;
    if ((species & kSpeciesSmallDog) != 0) return kSmallDogBox;
    if ((species & kSpeciesCat) != 0) return kCatBox;
    return kHumanBox;
}

char PoseLetter(int32_t stage)
{
    switch (stage) {
    case kChildStage: return 'c';
    case kToddlerStage:
    case kBabyStage: return 'p';
    case kLargeDogStage:
    case kOldLargeDogStage: return 'd';
    case kSmallDogStage:
    case kOldSmallDogStage: return 'l';
    case kCatStage:
    case kOldCatStage: return 'f';
    case kYoungDogStage: return 'w';
    case kKittenStage: return 'k';
    default: return 'a';
    }
}

int32_t PetPoseCount(int32_t stage)
{
    switch (stage) {
    case kLargeDogStage:
    case kOldLargeDogStage: return 4;
    case kSmallDogStage:
    case kOldSmallDogStage: return 3;
    case kCatStage:
    case kOldCatStage: return 5;
    case kYoungDogStage:
    case kKittenStage: return 1;
    default: return 8;
    }
}

int32_t SimPoseCount(uint32_t creature)
{
    if ((creature & kZombieFlag) != 0) return 3;
    if ((creature & kVampireFlag) != 0) return 5;
    if ((creature & kWerewolfFlag) != 0) return 3;
    return 8;
}

const char *CreatureName(uint32_t creature)
{
    if ((creature & kWerewolfFlag) != 0) return "Werewolf";
    if ((creature & kZombieFlag) != 0) return "zombie";
    if ((creature & kVampireFlag) != 0) return "Vampire";
    return "";
}

cITSPersistSystem *PersistSystem() // 0xb390c0
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// The UI service manager, held while in scope.
class ServicesRef {
public:
    ServicesRef() { mRef.AcquireUIServiceManagerRef(); }
    ServicesRef(const ServicesRef &) = delete;
    ServicesRef &operator=(const ServicesRef &) = delete;
    ~ServicesRef() { mRef.ReleaseObject(); }

    explicit operator bool() const { return mRef.mObject != nullptr; }
    cITSUIThumbnailService *Thumbnails() const
    {
        return static_cast<cITSUIThumbnailService *>(static_cast<cITSUIServiceManager *>(mRef.mObject)->GetService3());
    }

private:
    ScopedRef mRef;
};

void ForgetSim(int32_t neighborId)
{
    cITSGlobals *const globals = TSGlobals();
    const ServicesRef services;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    if (neighbors == nullptr) return;
    cITSUIThumbnailService *const thumbnails = services.Thumbnails();
    if (thumbnails == nullptr) return;
    if (ifaces::cITSNeighbor *const neighbor = neighbors->GetNeighbor(neighborId, 1))
        thumbnails->RemoveSimThumbnail(neighbor->GetPersonDataId());
}

bool ForgetAllSims()
{
    const ServicesRef services;
    if (!services) return false;
    cITSUIThumbnailService *const thumbnails = services.Thumbnails();
    if (thumbnails == nullptr) return false;
    thumbnails->ClearCache(cTSUIThumbnailService::kSimHeadType);
    thumbnails->ClearCache(cTSUIThumbnailService::kSimShadowType);
    return true;
}

} // namespace

uint32_t simhead::AgeOf(cITSNeighbor *neighbor)
{
    using namespace nTSCASCore;
    const auto age = static_cast<int16_t>(neighbor->GetAttribute(kAgeData));
    if (age <= 1) return kAgeBaby;
    if (age <= 2) return kAgeToddler;
    if (age <= 15) return kAgeChild;
    if (age <= 18) return kAgeTeen;
    if (age <= 50) return neighbor->GetAttribute(kYoungAdultData) != 0 ? kAgeYoungAdult : kAgeAdult;
    return kAgeElder;
}

// The sim whose picture is made.
struct cTSUIThumbnailFactorySimHead::cSubject {
    cITSNeighbor *mNeighbor = nullptr;
    cITSPerson *mPerson = nullptr; // on the lot; null when it is not there
    uint32_t mSpecies = nTSCASCore::kSpeciesHuman;
    uint32_t mParts = nTSCASCore::kHumanParts;
    uint32_t mAges = nTSCASCore::kAgeAdult;
    uint32_t mGenders = kMale;
    thumbfactory::SceneObjectRef<nTSSG::cIPerson> mScenePerson; // only for a picture of the live sim
    cRZAutoRefCount<cICompositionTreeNode> mModel;
};

const void *cTSUIThumbnailFactorySimHead::OwnVTable() { return &ts2_cTSUIThumbnailFactorySimHead_vftable; }
const void *cTSUIThumbnailFactorySimHead::OwnFactoryVTable() { return &ts2_cTSUIThumbnailFactorySimHead_factory_vftable; }
const void *cTSUIThumbnailFactorySimHead::OwnMessageVTable() { return &ts2_cTSUIThumbnailFactorySimHead_message_vftable; }

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactorySimHead::Create() { return new cTSUIThumbnailFactorySimHead; }

cTSUIThumbnailFactorySimHead::cTSUIThumbnailFactorySimHead()
{
    mRandom.ConstructAt(0xffffffff, 0x72cc09); // the original's call returns to 0x72cc09
    mDefaultWidth = kPictureSize;
    mDefaultHeight = kPictureSize;
    mMessageIds.insert(kMessageSimDeleted);
    mMessageIds.insert(kMessageUnidentifiedBE);
    mMessageIds.insert(kMessageLotUnloaded);
}

cTSUIThumbnailFactorySimHead::~cTSUIThumbnailFactorySimHead() noexcept {}

bool cTSUIThumbnailFactorySimHead::QueryInterface(uint32_t riid, void **out)
{
    return cTSUIThumbnailFactorySceneBased::QueryInterface(riid, out);
}
uint32_t cTSUIThumbnailFactorySimHead::AddRef() { return cTSUIThumbnailFactorySceneBased::AddRef(); }
uint32_t cTSUIThumbnailFactorySimHead::Release() { return cTSUIThumbnailFactorySceneBased::Release(); }

bool cTSUIThumbnailFactorySimHead::Init()
{
    if (!cTSUIThumbnailFactorySceneBased::Init()) return false;
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSUIThumbnailFactorySimHead::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    return cTSUIThumbnailFactorySceneBased::Shutdown();
}

bool cTSUIThumbnailFactorySimHead::DoMessage(void *message)
{
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;
    switch (standard->GetType()) {
    case kMessageSimDeleted:
        if (!standard->HasData1()) return false;
        ForgetSim(static_cast<int32_t>(standard->GetData1()));
        return true;
    case kMessageLotUnloaded: return standard->HasData1() && standard->GetData1() == 0 && ForgetAllSims();
    case kMessageUnidentifiedBE: return ForgetAllSims();
    default: return false;
    }
}

// ---- the picture's key and properties ----

void cTSUIThumbnailFactorySimHead::ResolveKey(cGZPersistResourceKey *key)
{
    cITSPersistSystem *const persist = PersistSystem();
    auto *const neighbor = As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->FindNeighborByKey(key->instance));
    if (neighbor == nullptr) return;
    auto *const personData = static_cast<cITSObjectSelector *>(neighbor->GetPersonData());
    if (personData == nullptr) return;
    const uint32_t group = personData->GetSourceFileRef()->GetGroup();

    const cGZPersistResourceKey outfitKey{kOutfitResourceType, group, 1, 0};
    cRZAutoRefCount<cIGZUnknown> segment;
    persist->FindSegment(&outfitKey.type, kSegmentIid, segment.AsPPVoid());
    if (!segment) return;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    persist->GetResource(&outfitKey.type, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0);
    *key = {simhead::kKeyType, group, outfit ? outfit->GetAges() : simhead::AgeOf(neighbor), 0};
}

bool cTSUIThumbnailFactorySimHead::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                                  uint32_t loadFlags, uint32_t reserved)
{
    auto *const properties = reinterpret_cast<cIGZUnknown *>(reserved);
    mOutfit = nullptr;
    mProperties = properties;
    mLoadFlags = loadFlags;
    if (properties != nullptr) properties->QueryInterface(cITSSimOutfitData::kInterfaceId, mOutfit.AsPPVoid());
    if (mOutfit && mOutfit->GetKeptSkinsModel() != nullptr) return false;
    return cTSUIThumbnailFactorySceneBased::CreateInstance(record, riid, out, loadFlags, reserved);
}

bool cTSUIThumbnailFactorySimHead::RenderWithProperties(uint32_t loadFlags, cIGZUnknown *properties, uint32_t, uint32_t,
                                                        uint32_t, void **)
{
    mOutfit = nullptr;
    mLoadFlags = loadFlags;
    mProperties = properties;
    if (properties != nullptr && properties->QueryInterface(cITSSimOutfitData::kInterfaceId, mOutfit.AsPPVoid()) &&
        mOutfit->GetKeptSkinsModel() == nullptr)
        mOutfit = nullptr;
    return false;
}

void cTSUIThumbnailFactorySimHead::RemoveSubject(uint32_t, uint32_t)
{
    mOutfit = nullptr;
    mProperties = nullptr;
}

// ---- the sim ----

bool cTSUIThumbnailFactorySimHead::AddSubject(uint32_t instance, uint32_t)
{
    cITSGlobals *const globals = TSGlobals();
    if (globals == nullptr) return false;
    ifaces::cITSNeighborManager *const neighbors = globals->GetNeighborManager();
    if (neighbors == nullptr) return false;
    cSubject subject;
    subject.mNeighbor = As<cITSNeighbor>(neighbors->FindNeighborByKey(instance));
    if (subject.mNeighbor == nullptr) return false;
    subject.mPerson =
        static_cast<cITSPerson *>(globals->GetObjectTable()->FindObjectByHandle(subject.mNeighbor->GetPersonDataId()));
    subject.mSpecies = subject.mPerson != nullptr ? subject.mPerson->BodyKind() : subject.mNeighbor->GetSpeciesMask();
    subject.mParts = subject.mSpecies == nTSCASCore::kSpeciesHuman ? nTSCASCore::kHumanParts : nTSCASCore::kPetParts;
    if (!LoadModel(subject)) return false;

    cRZAutoRefCount<cIShapeRefNode> holder;
    if (!CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) return false;
    LoadLightRig(kHeadLightRig);
    holder->AddChild(subject.mModel.Get());
    const cRZAutoRefCount<cITransformNode> head(
        nGZSceneGraph::FindNodeByName(kHeadNode, subject.mModel.Get(), kSkipFlag));
    if (!head) return false;
    SetModel(holder.Get(), nullptr);
    if (!SetUpAnimation()) return false;
    const cRZString pose = ChoosePose(subject);
    PlayAnimation(&pose);
    UpdateAnimation();

    if (subject.mScenePerson) {
        auto *const worn = static_cast<nTSSG::cIObject *>(subject.mScenePerson.Get());
        CopyGripObjects(kGlassesGrip, worn, subject.mModel.Get());
        if ((subject.mParts & nTSCASCore::kPartHair) != 0) CopyGripObjects(kHatGrip, worn, subject.mModel.Get());
    }
    return FrameHead(subject, head.Get());
}

bool cTSUIThumbnailFactorySimHead::LoadModel(cSubject &subject)
{
    if (mLoadFlags == kLiveSim && subject.mPerson != nullptr && !LoadLiveModel(subject)) return false;
    if (!subject.mModel) {
        if (!mOutfit) {
            if (!LoadStoredModel(subject)) return false;
        } else {
            subject.mModel = static_cast<cICompositionTreeNode *>(mOutfit->GetKeptSkinsModel());
            subject.mAges = mOutfit->GetAges();
            subject.mGenders = mOutfit->GetGenders();
            mOutfit = nullptr;
        }
    }
    return static_cast<bool>(subject.mModel);
}

// The stored skeleton in the skins the sim's scene object wears; no model when the sim is not in the scene.
bool cTSUIThumbnailFactorySimHead::LoadLiveModel(cSubject &subject)
{
    subject.mPerson->GetSimObject()->QueryComponent(thumbfactory::kSceneObjectClassId, nTSSG::cIPerson::kIid,
                                                    subject.mScenePerson.AsPPVoid());
    if (!subject.mScenePerson) return true;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (!OutfitOfNeighbor(subject.mNeighbor, outfit.AsPPVoid())) return false;
    outfit->LoadSkeletonModel(subject.mModel.AsOut());
    CopyOutfitSkins(static_cast<nTSSG::cIObject *>(subject.mScenePerson.Get()), subject.mModel.Get(), subject.mParts);
    return true;
}

// The stored outfit in everyday clothes, without what is only put on over them for now.
bool cTSUIThumbnailFactorySimHead::LoadStoredModel(cSubject &subject)
{
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (!OutfitOfNeighbor(subject.mNeighbor, outfit.AsPPVoid())) return false;
    outfit->LoadSkeletonModel(subject.mModel.AsOut());
    const bool wearsOverrides = outfit->WearsOverrides();
    outfit->SetWearOverrides(false);
    outfit->ApplyParts(subject.mModel.Get(), nTSCASCore::kCategoryCasual1, 0, true, false);
    outfit->SetWearOverrides(wearsOverrides);
    subject.mAges = outfit->GetAges();
    subject.mGenders = outfit->GetGenders();
    return true;
}

// ---- the pose ----

cRZString cTSUIThumbnailFactorySimHead::ChoosePose(const cSubject &subject)
{
    cITSNeighbor *const neighbor = subject.mNeighbor;
    cITSPerson *const person = subject.mPerson;
    const int32_t stage = person != nullptr ? static_cast<int32_t>(person->GetAgeCategory())
                                            : static_cast<int16_t>(neighbor->GetLifeStage());
    const uint32_t creature =
        person != nullptr ? person->GetPersonData(kCreatureData, 1) : neighbor->GetAttribute(kCreatureData);
    const int32_t count = neighbor->IsPet() ? PetPoseCount(stage) : SimPoseCount(creature);
    const int32_t number = mRandom.RandomSint32RangeUniform(1, count + 1);

    cRZString pose;
    if (neighbor->IsHuman())
        pose.Sprintf(kSimPose, PoseLetter(stage), subject.mGenders == kFemale ? "F" : "M", CreatureName(creature), number);
    else
        pose.Sprintf(kPetPose, PoseLetter(stage), number);

    cRZAutoRefCount<cIGZPropertySetString> properties;
    if (mProperties && mProperties->QueryInterface(kPropertySetIid, properties.AsPPVoid())) {
        gz::AnySint32 type(0);
        const GZServiceString name("type");
        properties->GetPropertyValue(&name, &type);
        if (type.mValue == kTypeHateLetter)
            pose.Sprintf(kHateLetterPose, mRandom.RandomSint32RangeUniform(1, kHateLetterPoses + 1));
    }
    return pose;
}

// ---- the camera ----

// The box around the head goes to the middle of the scene, and the viewer in front of it, near enough for it to fill the
// picture.
bool cTSUIThumbnailFactorySimHead::FrameHead(const cSubject &subject, cITransformNode *head)
{
    cRigidTransform headPlace;
    nGZSceneGraph::RelativeTransform(headPlace.mValues, head, subject.mModel.Get());
    const float *const at = headPlace.Translation();
    const HeadBox box = HeadBoxOf(subject.mSpecies, subject.mAges);
    const Vec3 low = {at[0] + box.low.x, at[1] + box.low.y, at[2] + box.low.z};
    const Vec3 high = {at[0] + box.high.x, at[1] + box.high.y, at[2] + box.high.z};

    cRZAutoRefCount<cITranslatedCuboidBound> bound;
    if (!CreateObject(cITranslatedCuboidBound::kInterfaceId, cITranslatedCuboidBound::kInterfaceId, bound)) return false;
    const Vec3 middle = {(high.x - low.x) * 0.5f + low.x, (high.y - low.y) * 0.5f + low.y,
                         (high.z - low.z) * 0.5f + low.z};
    *bound->ShapeData() = {{{high.x - middle.x, high.y - middle.y, high.z - middle.z}}, middle};

    const Quaternion halfTurn = Quaternion::FromAxisHalfAngle(kUpAxis, kQuarterTurn);
    const Quaternion viewerTurn = {-halfTurn.x, -halfTurn.y, -halfTurn.z, halfTurn.w};
    mViewer->SetRotation(&viewerTurn.x);

    BoundBox bounds;
    bound->GetBoundBox(&bounds);
    const Vec3 size = {bounds.max.x - bounds.min.x, bounds.max.y - bounds.min.y, bounds.max.z - bounds.min.z};
    const float toOrigin[3] = {-(size.x * 0.5f + bounds.min.x), -(size.y * 0.5f + bounds.min.y),
                               -(size.z * 0.5f + bounds.min.z)};
    mTransform->SetTranslation(toOrigin);

    const float extent = size.x / size.z < 1.0f ? size.z : size.x;
    const float fovScale = subject.mSpecies == nTSCASCore::kSpeciesHuman ? 1.0f : kPetFovScale;
    const float halfFov = fovScale * mViewer->GetEntry(0)->mFov * 0.5f;
    const float slope = static_cast<float>(std::tan(static_cast<double>(halfFov)));
    const float distance = std::max(extent / (slope + slope), kClosest);
    const float away = size.y + size.y + distance;
    const float offset[3] = {-0.0f, -away, -0.0f};
    MoveViewer(offset);
    mViewer->SetNearFar(0, distance * 0.8f, away * 1.2f);
    return true;
}
