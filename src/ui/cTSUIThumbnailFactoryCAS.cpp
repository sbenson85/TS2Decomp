// cTSUIThumbnailFactoryCAS: the pictures of Create-a-Sim. RenderWithProperties dresses a Sim for the picture, poses it in
// front of the viewer the picture's framing asks for, and draws one frame.
#include "ui/cTSUIThumbnailFactoryCAS.h"

#include "cas/AgeBits.h"
#include "cas/CASFragmentFilters.h" // IsZeroKey
#include "cas/SkinTextureLayers.h"  // DefaultGeneGuid
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystem.h" // PartKindBit, PartSubKindCode
#include "cas/cTSCASSystem.h"         // HairColorKey
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "game/vtable.h"
#include "gz/cIGZPersistResourceManager.h"
#include "misc/HexParse.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/RoofFaces.h" // GetCachedSgSystem
#include "sg/SGUtilities.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandler.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILightingManager.h"
#include "sg/cLightSettings.h"
#include "sg/cMaterialManager.h"
#include "sg/cShapeRefNode.h"
#include "simantics/GscObjectFlags.h" // ResourceKeysDiffer
#include "ts/cTSSimDNA.h"             // SkinKeyToGZString
#include "ui/cTSUIThumbnailFactoryObjPhotoInternal.h"
#include "ui/cTSWinSimView.h" // ApplyOutfitMorphs

#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryCAS_vftable=??_7cTSUIThumbnailFactoryCAS@@6BcGZPersistResourceFactory@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUIThumbnailFactoryCAS_factory_vftable=??_7cTSUIThumbnailFactoryCAS@@6BcITSUIThumbnailFactory@@@")

extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryCAS_vftable;
extern "C" const OwnedVTable ts2_cTSUIThumbnailFactoryCAS_factory_vftable;

using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoHandler;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShapeRefNode;
using nGZSceneGraph::cITransformNode;
using thumbfactory::CreateObject;
using thumbfactory::StateService;
using namespace nTSCASCore;

struct cTSUIThumbnailFactoryCAS::Look {
    bool mAddDefaultParts = false; // the model also gets the parts the outfit goes without
    bool mCopyCoat = true;         // the body part system takes the pet's shape and coat from the outfit
    bool mCopyPaccNames = false;   // and the names of its accessories (cITSSimOutfitData::GetPaccNames)
};

namespace {

constexpr uint32_t kChoreoQueueClassId = 0xdaff3bda;
constexpr uint32_t kChoreoHandlerAnimClassId = 0xa9de6c9c;
constexpr uint32_t kChoreoHandlerEventClassId = 0x68ece76a;
constexpr uint32_t kSceneResourceType = 0xe519c933; // "_cres"
constexpr uint32_t kAnimNow = 0x80000100;           // AttachAnimation: start right away
constexpr int32_t kPictureSize = 256;
constexpr int32_t kBodySnapshot = static_cast<int32_t>(0xec7ec439); // the body part system's state meanwhile

constexpr char kRoomResource[] = "casThumbnailCameras2_cres";
constexpr char kSimNodeTag[] = "pXFNode";
constexpr char kDefaultViewer[] = "camera_thumbnail_adult_entireSim_cropH";

constexpr char kDefaultSkinToneText[] = "6eea47c7-8a35-4be7-9242-dcd082f53b55";
constexpr char kBlackHairText[] = "00000001-0000-0000-0000-000000000000";
constexpr char kGreyHairText[] = "00000005-0000-0000-0000-000000000000";

constexpr uint32_t kFitnessNormal = 1;
constexpr uint32_t kPlainCoatFlags = 1;
constexpr uint32_t kFullAmount = 0xff; // CoatLayer::mMaskAmount
constexpr uint8_t kAnyAge = 0xff;
constexpr uint8_t kAnyGender = 0xff;
constexpr uint16_t kAny = 0xffff; // of parts and categories, in the catalogue's queries

// Which default fur of a species (DefaultGeneGuid).
constexpr uint32_t kBaseFur = 0;
constexpr uint32_t kMarkingFur = 2;

// Subtypes of overlays. UNKNOWN: what the game calls them, and what the mesh overlays 0, 1 and 0xb are; the others are
// named by what is done with them here.
constexpr uint32_t kTextureEyebrows = 1;
constexpr uint32_t kTextureCoat = 10;
constexpr uint32_t kTextureMarking = 0xc;
constexpr uint32_t kMeshSubtype0 = 0;
constexpr uint32_t kMeshSubtype1 = 1;
constexpr uint32_t kMeshSubtypeB = 0xb;

cITSCASBodyPartSystem *BodyPartSystem() // 0xb38ea0
{
    return CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

cITSSkinCatalog *SkinCatalog() // 0xb39110
{
    return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

nGZSceneGraph::cIMaterialManager *MaterialManager()
{
    return static_cast<nGZSceneGraph::cIMaterialManager *>(GetCachedMaterialManager());
}

nTSSG::cILightSettings *LightSettings()
{
    auto *const system = static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    return static_cast<nTSSG::cILightingManager *>(system->GetLightingManager())->LightSettings();
}

void AddChoreoHandler(cIChoreoQueue *queue, cRZAutoRefCount<cIChoreoHandler> &handler, uint32_t classId)
{
    CreateObject(classId, cIChoreoHandler::kIid, handler);
    if (handler) queue->AddHandler(handler.Get());
}

// ---- keys ----

const SkinKey *AsSkinKey(const cGZPersistResourceKey *key) { return reinterpret_cast<const SkinKey *>(key); }

cGZPersistResourceKey KeyOfText(const char *guid)
{
    cGZPersistResourceKey key{};
    hexparse::ParseGuidText(&key, guid);
    return key;
}

cRZString TextOfKey(const SkinKey &key)
{
    cRZString text;
    SkinKeyToGZString(&key.type, &text);
    return text;
}

CoatLayer BaseFur(uint32_t species)
{
    return CoatLayer{TextOfKey(DefaultGeneGuid(species, kBaseFur)), cRZString(), kFullAmount};
}

template <class Entry> Entry *FirstOf(const SkinPtrVector &found) { return static_cast<Entry *>(found.front()); }

// The ages, genders and species of an outfit, as the catalogue's queries take them.
struct Wearer {
    explicit Wearer(cITSSimOutfitData *outfit)
        : mAges(static_cast<uint8_t>(outfit->GetAges())), mGenders(static_cast<uint8_t>(outfit->GetGenders())),
          mSpecies(static_cast<uint8_t>(outfit->GetSpecies()))
    {
    }

    uint8_t mAges;
    uint8_t mGenders;
    uint8_t mSpecies;
};

// `parts` with the lowest of the `shown` parts of `group` in place of its own of that group, unless it has one of them.
uint32_t WithPartOf(uint32_t parts, uint32_t shown, uint32_t group)
{
    const uint32_t wanted = shown & group;
    if (wanted == 0 || (parts & wanted) != 0) return parts;
    const uint32_t lowest = wanted & (0u - wanted);
    return (parts & ~group) | lowest;
}

// ---- viewers and poses ----

const char *HumanViewer(uint32_t framing)
{
    switch (framing) {
    case caspicture::kFaceAndHair: return "camera_thumbnail_%s_face_hair_square";
    case caspicture::kFullFace:
    case caspicture::kFullFaceToo: return "camera_thumbnail_%s_face_fullFace_cropH";
    case caspicture::kTops: return "camera_thumbnail_%s_clothes_tops_square";
    case caspicture::kBottoms: return "camera_thumbnail_%s_clothes_bottoms_cropH";
    case caspicture::kFullBody: return "camera_thumbnail_%s_clothes_fullbody_cropH";
    case caspicture::kNose: return "camera_thumbnail_%s_face_nose_cropH";
    case caspicture::kBrow: return "camera_thumbnail_%s_face_brow_square";
    case caspicture::kLips: return "camera_thumbnail_%s_face_lips_cropV";
    case caspicture::kChin: return "camera_thumbnail_%s_face_chin_cropV";
    case caspicture::kEyes: return "camera_thumbnail_%s_face_eyes_cropV";
    case caspicture::kLeftEarring: return "camera_thumbnail_%s_face_earring_left_square";
    case caspicture::kRightEarring: return "camera_thumbnail_%s_face_earring_right_square";
    case caspicture::kNecklace: return "camera_thumbnail_%s_necklace_square";
    case caspicture::kRightHand:
    case caspicture::kRightHandToo: return "camera_thumbnail_%s_hand_right_square";
    case caspicture::kLeftHand:
    case caspicture::kLeftHandToo: return "camera_thumbnail_%s_hand_left_square";
    default: return "camera_thumbnail_%s_entireSim_cropH";
    }
}

const char *PetViewer(uint32_t framing)
{
    switch (framing) {
    case caspicture::kPetCranium:
    case caspicture::kPetCraniumToo: return "camera_thumbnail_%s_cranium";
    case caspicture::kPetEyes: return "camera_thumbnail_%s_eyes";
    case caspicture::kPetSnout: return "camera_thumbnail_%s_snout";
    case caspicture::kPetFace: return "camera_thumbnail_%s_face";
    case caspicture::kPetEars: return "camera_thumbnail_%s_ears";
    case caspicture::kPetTail: return "camera_thumbnail_%s_tail";
    default: return "camera_thumbnail_%s_entiresim";
    }
}

const char *AgeName(uint32_t age)
{
    switch (age) {
    case caspicture::kToddler: return "toddler";
    case caspicture::kChild: return "child";
    case caspicture::kTeen: return "teen";
    default: return "adult";
    }
}

const char *PetName(uint32_t species)
{
    switch (species) {
    case caspicture::kSmallDog: return "smalldog";
    case caspicture::kCat: return "cat";
    default: return "dog";
    }
}

const char *HumanPose(uint32_t framing, uint32_t age)
{
    const bool bottoms = framing == caspicture::kBottoms;
    switch (age) {
    case caspicture::kToddler: return "p-CAS-clothingPose_anim";
    case caspicture::kChild: return bottoms ? "c-CAS-lowerBody-pose_anim" : "c-pose-neutral-stand-CAS_anim";
    default: return bottoms ? "a-CAS-lowerBody-pose_anim" : "a-pose-neutral-stand-CAS_anim";
    }
}

const char *PetPose(bool standing, uint32_t species)
{
    switch (species) {
    case caspicture::kLargeDog: return standing ? "d-pose-neutral-stand" : "d-idle-sit-pose";
    case caspicture::kSmallDog: return standing ? "l-idle-stand-pose" : "l-idle-sit-pose";
    case caspicture::kCat: return standing ? "f-neutral-pose-stand" : "f-idle-sit-pose";
    default: return "";
    }
}

// The person data "age" of a Sim with this age bit, which ApplyOutfitMorphs goes by.
int32_t AgeOfBit(uint32_t age)
{
    switch (age) {
    case kAgeBaby: return 1;
    case kAgeToddler: return 2;
    case kAgeChild: return 0xf;
    case kAgeTeen: return 0x12;
    case kAgeAdult:
    case kAgeYoungAdult: return 0x32;
    case kAgeElder: return 0x33;
    default: return 0;
    }
}

// ---- cEyeBrowFilter ----

// The game's own eyebrows (those with no creator) that suit an outfit's Sim and the tones the body part system shows.
class cEyeBrowFilter : public cITSSkinBaseFilter {
public:
    explicit cEyeBrowFilter(cITSSimOutfitData *outfit) : mOutfit(outfit), mBody(BodyPartSystem()) {}
    ~cEyeBrowFilter(); // 0x738ab0

    // It lives on the stack and is not counted.
    bool QueryInterface(uint32_t, void **) override { return false; } // 0x1474b0 (folded)
    uint32_t AddRef() override { return 1; }                          // 0x886f4 (folded)
    uint32_t Release() override { return 1; }                         // 0x886f4 (folded)
    bool Accept(cITSSkinEntryBase *entry) override;                   // slot 3 (0x738da7)

private:
    cRZAutoRefCount<cITSSimOutfitData> mOutfit;   // +0x04
    cRZAutoRefCount<cITSCASBodyPartSystem> mBody; // +0x08
};
static_assert(sizeof(cEyeBrowFilter) == 0xc, "cEyeBrowFilter: 0xc bytes");

cEyeBrowFilter::~cEyeBrowFilter() {}

bool SuitsTone(const cGZPersistResourceKey *tone, const void *shown)
{
    return IsZeroKey(AsSkinKey(tone)) || !gscflags::ResourceKeysDiffer(AsSkinKey(tone), static_cast<const SkinKey *>(shown));
}

bool cEyeBrowFilter::Accept(cITSSkinEntryBase *entry)
{
    if (entry == nullptr) return false;
    if ((mOutfit->GetAges() & entry->GetAge()) == 0 || (mOutfit->GetGenders() & entry->GetGender()) == 0 ||
        mOutfit->GetSpecies() != entry->GetSpecies())
        return false;
    if ((entry->GetFlags() & 1) != 0 || !IsZeroKey(AsSkinKey(entry->GetCreator()))) return false;
    cRZAutoRefCount<cITSTextureOverlayEntry> overlay;
    entry->QueryInterface(cITSTextureOverlayEntry::kInterfaceId, overlay.AsPPVoid());
    return overlay && SuitsTone(overlay->GetSkinTone(), mBody->GetBlockB8()) &&
           SuitsTone(overlay->GetHairTone(), mBody->GetBlockC8()) && overlay->GetSubtype() == kTextureEyebrows;
}

} // namespace

__declspec(noinline) void __cdecl nTSCASCore::FindPetBodyOptions(uint32_t species, uint32_t parts,
                                                                 cGZPersistResourceKey *families)
{
    SkinPtrVector found;
    SkinCatalog()->FindType10(&found, kAnyAge, kAnyGender, static_cast<uint8_t>(species), kAny, nullptr);
    for (uint32_t option = 0; option < kPetBodyOptionCount; ++option) {
        families[option] = {};
        const uint32_t wanted = parts & (option == kPetEars ? kEarParts : kTailParts);
        for (void *const item : found) {
            auto *const entry = static_cast<cITSPartBodyOptionEntry *>(item);
            if (entry == nullptr || (entry->GetSkinEntryBase()->GetParts() & wanted) == 0) continue;
            families[option] = *entry->GetFamily();
            break;
        }
    }
}

// ---- cTSUIThumbnailFactoryCAS ----

const void *cTSUIThumbnailFactoryCAS::OwnVTable() { return &ts2_cTSUIThumbnailFactoryCAS_vftable; }
const void *cTSUIThumbnailFactoryCAS::OwnFactoryVTable() { return &ts2_cTSUIThumbnailFactoryCAS_factory_vftable; }

cITSUIThumbnailFactory *__cdecl cTSUIThumbnailFactoryCAS::Create() { return new cTSUIThumbnailFactoryCAS; }

cTSUIThumbnailFactoryCAS::cTSUIThumbnailFactoryCAS()
{
    mDefaultWidth = kPictureSize;
    mDefaultHeight = kPictureSize;
}

cTSUIThumbnailFactoryCAS::~cTSUIThumbnailFactoryCAS() noexcept {}

bool cTSUIThumbnailFactoryCAS::Init()
{
    bool made = true;
    if (!mOutfit) {
        made = CreateObject(cTSSimOutfitData::kClassId, cITSSimOutfitData::kInterfaceId, mOutfit);
        if (mOutfit) {
            mOutfit->SetSpecies(kSpeciesHuman);
            mOutfit->SetSkinTone(KeyOfText(kDefaultSkinToneText));
            mOutfit->SetPartFlags(0, false);
        }
    }
    return cTSUIThumbnailFactorySceneBased::Init() && made;
}

bool cTSUIThumbnailFactoryCAS::Shutdown()
{
    mRoom.Assign(nullptr);
    mOutfit.Assign(nullptr);
    mSimModel.Assign(nullptr);
    mSimQueue.Assign(nullptr);
    return cTSUIThumbnailFactorySceneBased::Shutdown();
}

bool cTSUIThumbnailFactoryCAS::AddSubject(uint32_t, uint32_t) { return false; }

// ---- the picture ----

void cTSUIThumbnailFactoryCAS::LoadRoom()
{
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, kRoomResource, kSceneResourceType, nullptr);
    const cGZPersistResourceKey key{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
    // A private copy: the factory hangs it in its own scenes.
    auto *const resources = static_cast<cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
    resources->GetPrivateResource(key, cICompositionTreeNode::kIid, mRoom.AsPPVoid(), 0, 0);
}

bool cTSUIThumbnailFactoryCAS::RenderWithProperties(uint32_t, cIGZUnknown *properties, uint32_t, uint32_t, uint32_t iid,
                                                    void **out)
{
    if (!mRoom) LoadRoom();
    bool rendered = false;
    if (properties != nullptr && mRoom) {
        cRZAutoRefCount<cPicture> picture;
        if (properties->QueryInterface(cPicture::kIid, picture.AsPPVoid())) rendered = DrawPicture(picture.Get(), iid, out);
    }
    MaterialManager()->FlushPending();
    return rendered;
}

// The room and the dressed Sim under a node of their own, drawn.
bool cTSUIThumbnailFactoryCAS::DrawPicture(cPicture *picture, uint32_t iid, void **out)
{
    cRZAutoRefCount<cIShapeRefNode> holder;
    if (!CreateObject(thumbfactory::kShapeRefNodeClassId, cIShapeRefNode::kIid, holder)) return false;
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    const bool keepBody = picture->GetKeepBody();
    if (keepBody) body->SaveSnapshot(kBodySnapshot);

    LightSettings()->Apply(mRoom.Get());
    holder->AddChild(mRoom.Get());
    cRZAutoRefCount<cITransformNode> parent;
    CreateObject(thumbfactory::kTransformNodeClassId, cITransformNode::kIid, parent);
    nGZSceneGraph::SetNodeTag(parent.Get(), kSimNodeTag);
    if (mOutfit) {
        DressSim(parent.Get(), picture);
        holder->AddChild(parent.Get());
    }
    bool rendered = false;
    if (SetUpScene()) {
        SetModel(holder.Get(), nullptr);
        rendered = TakePicture(picture, parent.Get(), iid, out);
        CleanUpScene();
    }
    holder->RemoveChild(mRoom.Get());

    if (keepBody) {
        body->RestoreSnapshot(kBodySnapshot);
        body->ApplyAll(picture->GetAge(), picture->GetGender(), 1, 0, 0, 0);
    }
    return rendered;
}

bool cTSUIThumbnailFactoryCAS::TakePicture(cPicture *picture, cITransformNode *parent, uint32_t iid, void **out)
{
    cRZString viewer;
    GetViewerName(picture, &viewer);
    LoadViewer(mRoom.Get(), viewer.ToChar(), kDefaultViewer);
    if (SetUpAnimation()) {
        PoseSim(picture, parent);
        UpdateAnimation();
    }
    MaterialManager()->FlushPending();
    const bool rendered = RenderFrame(iid, out);
    if (mSimQueue) {
        mSimQueue->Stop(true);
        mAnimManager->RemoveQueue(mSimQueue.Get());
        mSimQueue.Assign(nullptr);
    }
    return rendered;
}

bool cTSUIThumbnailFactoryCAS::GetViewerName(cPicture *picture, cIGZString *name)
{
    if (picture == nullptr) return false;
    if (picture->GetSpecies() == caspicture::kHuman)
        name->Sprintf(HumanViewer(picture->GetFraming()), AgeName(picture->GetAge()));
    else
        name->Sprintf(PetViewer(picture->GetFraming()), PetName(picture->GetSpecies()));
    return true;
}

// ---- the pose ----

void cTSUIThumbnailFactoryCAS::PoseSim(cPicture *picture, cITransformNode *parent)
{
    CreateObject(kChoreoQueueClassId, cIChoreoQueue::kIid, mSimQueue);
    if (!mSimQueue) return;
    mSimQueue->SetSkipFlag(thumbfactory::kSkipFlag);
    cRZAutoRefCount<cIChoreoHandler> handler;
    AddChoreoHandler(mSimQueue.Get(), handler, kChoreoHandlerAnimClassId);
    AddChoreoHandler(mSimQueue.Get(), handler, kChoreoHandlerEventClassId);
    mAnimManager->AddQueue(mSimQueue.Get());
    parent->AddExtension(mSimQueue.Get());
    mSimQueue->CollectIKTargets(false);
    nGZSceneGraph::ScaleSkeleton(mSimQueue.Get(), mOutfit->GetStretch(), 1);
    mSimQueue->RefreshNodes();

    const uint32_t framing = picture->GetFraming();
    if (picture->GetSpecies() == caspicture::kHuman) {
        const cRZString pose(HumanPose(framing, picture->GetAge()));
        PlayPose(&pose, mSimQueue.Get());
        if (mOutfit->GetFitness() == kFitnessFat) ApplyOutfitMorphs(AgeOfBit(mOutfit->GetAges()), 1, mSimQueue.Get());
    } else {
        const bool standing = framing == caspicture::kPetTail || framing == caspicture::kWholePet;
        const cRZString pose(PetPose(standing, picture->GetSpecies()));
        if (pose.Strlen() != 0) PlayPose(&pose, mSimQueue.Get());
    }
}

bool cTSUIThumbnailFactoryCAS::PlayPose(const cIGZString *name, cIChoreoQueue *queue)
{
    if (!mSimModel || !mModel || !mChoreoQueue || !mAnimTimer) return false;
    cRZAutoRefCount<cIAnimResource> animation;
    if (!StateService()->FindAnimation(name->ToChar(), animation.AsPPVoid(), 0)) return false;

    RZAutoRef instance{nullptr};
    cICompositionTreeNode *const parent = mSimModel->GetParent();
    const auto &placement = mSimModel->GetLocalTransform();
    const bool attached = nGZSceneGraph::AttachAnimation(
        &instance.mObject, queue, nullptr, nullptr, animation.Get(), static_cast<int32_t>(kAnimNow),
        mAnimTimer->GetTicks(), 0.0f, 1.0f, 3, 1, 1.0f, nullptr, 0, 1, 1.0f, 0.0f,
        reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&placement), parent, nullptr, 0, 1);
    if (instance.mObject != nullptr) instance.ReleaseVirtualBase(); // the queue keeps it
    return attached;
}

// ---- the Sim ----

void cTSUIThumbnailFactoryCAS::DressSim(cITransformNode *parent, cPicture *picture)
{
    if (parent == nullptr || picture == nullptr) return;
    cITSCASBodyPartSystem *const body = BodyPartSystem();
    const bool human = picture->GetSpecies() == caspicture::kHuman;
    mBodyCleared = false;
    ResetOutfit(picture);
    const uint32_t oldSpecies = body->AgeMask();
    body->SetAge(AgeIndexBit(picture->GetSpecies()));
    Look look;
    WearSubject(picture, body, &look);

    cGZPersistResourceKey oldOptions[kPetBodyOptionCount]{};
    for (uint32_t option = 0; option < kPetBodyOptionCount; ++option)
        oldOptions[option] = *static_cast<const cGZPersistResourceKey *>(body->GetKey(option));
    if (human)
        SetHumanBody(picture, body);
    else
        SetPetBody(picture, body, look);
    body->ApplyAll(picture->GetAge(), picture->GetGender(), 1, 0, 0, 0);

    mOutfit->LoadSkeletonModel(mSimModel.AsOut());
    if (mSimModel) {
        parent->AddChild(mSimModel.Get());
        mOutfit->ApplyParts(mSimModel.Get(), picture->GetCategory(), kAllParts, true, true);
        if (look.mAddDefaultParts) {
            mOutfit->ApplyDefaultParts(parent, mSimModel.Get());
            if (!human) body->ApplyToChildren(picture->GetAge(), picture->GetGender(), parent);
        }
    }

    body->SetAge(oldSpecies);
    body->StoreByte10C(0);
    if (human) return;
    for (uint32_t option = 0; option < kPetBodyOptionCount; ++option) body->StoreKey(option, &oldOptions[option]);
}

void cTSUIThumbnailFactoryCAS::SetSimKind(cPicture *picture)
{
    mOutfit->SetSpecies(AgeIndexBit(picture->GetSpecies()));
    mOutfit->SetAges(PartKindBit(picture->GetAge()));
    mOutfit->SetGenders(PartSubKindCode(picture->GetGender()));
}

// The outfit of a plain Sim of the picture's kind that wears nothing.
void cTSUIThumbnailFactoryCAS::ResetOutfit(cPicture *picture)
{
    SetSimKind(picture);
    mOutfit->SetFitness(kFitnessNormal);
    mOutfit->ResetPetBodyOptions();
    if (picture->GetSpecies() == caspicture::kHuman) {
        mOutfit->SetSkinTone(KeyOfText(kDefaultSkinToneText));
        mOutfit->SetHairTone(*picture->GetHairTone());
    } else {
        const cGZPersistResourceKey &none = *GetZeroResourceKey();
        mOutfit->SetSkinTone(none);
        mOutfit->SetHairTone(none);
        mOutfit->SetAltEyeColor(none);
        mOutfit->SetEyeColor(none);
        mOutfit->SetCoatFlags(kPlainCoatFlags);
        mOutfit->SetPsdNames({});
        mOutfit->SetPbdNames({});
        mOutfit->SetPaccNames({});
        mOutfit->SetCoatShapeMod({});
        mOutfit->SetCoatLayers({BaseFur(mOutfit->GetSpecies())});
    }
    mOutfit->SelectDefaultSkeleton();
    mOutfit->ClearAllPartKeys();
    mOutfit->SelectSkinToneParts();
}

void cTSUIThumbnailFactoryCAS::WearSubject(cPicture *picture, cITSCASBodyPartSystem *body, Look *look)
{
    const bool human = picture->GetSpecies() == caspicture::kHuman;
    switch (picture->GetSubject()) {
    case caspicture::kOverlay:
        look->mAddDefaultParts = true;
        if (!human) break; // ShowOnPlainCoat does it
        ClearBody(body);
        body->ApplyPartGuid(&picture->GetOverlayFamily()->type, 1, 0);
        break;
    case caspicture::kOutfit:
        if (human)
            WearHumanOutfit(picture, look);
        else
            WearPetOutfit(picture, look);
        break;
    case caspicture::kSkin:
        look->mAddDefaultParts = true;
        look->mCopyCoat = false;
        ClearBody(body);
        mOutfit->SetPartKey(picture->GetParts(), picture->GetCategory(), *picture->GetSkin());
        break;
    case caspicture::kMorph:
        look->mAddDefaultParts = true;
        ClearBody(body);
        body->AddMorph(picture->GetMorphName(), 1.0f, 1);
        if (!human) {
            OutfitNameVector names;
            body->ExportModifierTexts(&names);
            mOutfit->SetPsdNames(names);
        }
        break;
    case caspicture::kPetBodyOption:
        look->mAddDefaultParts = true;
        WearPetBodyOption(picture);
        break;
    }
}

void cTSUIThumbnailFactoryCAS::ClearBody(cITSCASBodyPartSystem *body)
{
    mBodyCleared = true;
    body->ClearStacks();
}

void cTSUIThumbnailFactoryCAS::WearHumanOutfit(cPicture *picture, Look *look)
{
    cITSSimOutfitData *const shown = picture->GetOutfit();
    if ((shown->GetValidParts() & kAspectSkinTone) != 0) mOutfit->SetSkinTone(*shown->GetSkinTone());
    mOutfit->MergeFrom(shown);
    mOutfit->SetPartFlags(0, false);
    const uint32_t choice = picture->GetDefaultParts(1);
    look->mAddDefaultParts =
        choice == caspicture::kWithDefaultParts ||
        (choice == caspicture::kDefaultPartsIfFaceless &&
         !mOutfit->HasPartKeys(kPartFace, shown->GetActiveCategory(), false));
}

void cTSUIThumbnailFactoryCAS::WearPetOutfit(cPicture *picture, Look *look)
{
    mOutfit->CopyAllFrom(picture->GetOutfit());
    SetSimKind(picture);
    mOutfit->SelectDefaultSkeleton();
    look->mCopyPaccNames = true;
    look->mAddDefaultParts = true;
}

void cTSUIThumbnailFactoryCAS::WearPetBodyOption(cPicture *picture)
{
    const cGZPersistResourceKey family = *picture->GetPetBodyOption();
    const Wearer wearer(mOutfit.Get());
    SkinPtrVector found;
    SkinCatalog()->FindType10(&found, wearer.mAges, wearer.mGenders, wearer.mSpecies, kAny, AsSkinKey(&family));
    if (!found.empty()) mOutfit->SetPetBodyOption(FirstOf<cITSPartBodyOptionEntry>(found)->GetSubtype(), family);
}

// ---- what the body part system shows on the Sim ----

void cTSUIThumbnailFactoryCAS::SetHumanBody(cPicture *picture, cITSCASBodyPartSystem *body)
{
    body->StoreBlockB8(mOutfit->GetSkinTone());
    const SkinKey *const hairTone = AsSkinKey(mOutfit->GetHairTone());
    if (!IsZeroKey(hairTone)) {
        SkinKey hairColor;
        body->StoreBlockC8(HairColorKey(&hairColor, mOutfit->GetAges(), mOutfit->GetGenders(), hairTone));
    } else {
        const cGZPersistResourceKey hairColor =
            KeyOfText(mOutfit->GetAges() == kAgeElder ? kGreyHairText : kBlackHairText);
        body->StoreBlockC8(&hairColor);
    }
    if (picture->GetSubject() != caspicture::kMorph) return;

    // The bare face of a shape's picture gets eyebrows.
    SkinPtrVector found;
    cEyeBrowFilter filter(mOutfit.Get());
    SkinCatalog()->FindType4Matching(&found, &filter, false, 1);
    if (!found.empty()) body->ApplyPartGuid(&FirstOf<cITSTextureOverlayEntry>(found)->GetFamily()->type, 1, 0);
}

void cTSUIThumbnailFactoryCAS::SetPetBody(cPicture *picture, cITSCASBodyPartSystem *body, const Look &look)
{
    body->StoreBlockB8(GetZeroResourceKey());
    body->StoreBlockC8(GetZeroResourceKey());
    body->CopyFrom(mOutfit.Get(), !mBodyCleared, look.mCopyCoat, look.mCopyCoat, look.mCopyCoat, look.mCopyCoat,
                   look.mCopyPaccNames);
    mBodyCleared = true;
    if (picture->GetSubject() != caspicture::kOutfit) ShowOnPlainCoat(picture, body);
}

// A pet of one colour, with the picture's overlay on it.
void cTSUIThumbnailFactoryCAS::ShowOnPlainCoat(cPicture *picture, cITSCASBodyPartSystem *body)
{
    body->StoreDword108(kPlainCoatFlags);
    CoatLayerVector layers{BaseFur(mOutfit->GetSpecies())};
    if (picture->GetSubject() == caspicture::kOverlay) {
        const cGZPersistResourceKey family = *picture->GetOverlayFamily();
        const Wearer wearer(mOutfit.Get());
        SkinPtrVector found;
        SkinCatalog()->FindType4(&found, wearer.mAges, wearer.mGenders, wearer.mSpecies, nullptr, nullptr,
                                 AsSkinKey(&family), kAny, kAny);
        const uint32_t subtype = found.empty() ? 0 : FirstOf<cITSTextureOverlayEntry>(found)->GetSubtype();
        if (found.empty()) {
            SuitPetMeshOverlay(family, body);
            body->ApplyPartGuid(&family.type, 1, 0);
        } else if (subtype == kTextureCoat) {
            layers.clear();
            layers.push_back(CoatLayer{TextOfKey(*AsSkinKey(&family)), cRZString(), kFullAmount});
        } else if (subtype == kTextureMarking) {
            // The species' fur for markings, where the marking is.
            const SkinKey fur = DefaultGeneGuid(mOutfit->GetSpecies(), kMarkingFur);
            layers.push_back(CoatLayer{TextOfKey(fur), TextOfKey(*AsSkinKey(&family)), kFullAmount});
        } else {
            body->ApplyPartGuid(&family.type, 1, 0);
        }
    }
    body->PushKind5(&layers);
}

// Gives the pet ears and a tail that the mesh overlay `family` is made for, when it is one.
void cTSUIThumbnailFactoryCAS::SuitPetMeshOverlay(const cGZPersistResourceKey &family, cITSCASBodyPartSystem *body)
{
    const Wearer wearer(mOutfit.Get());
    SkinPtrVector found;
    SkinCatalog()->FindType5(&found, wearer.mAges, wearer.mGenders, wearer.mSpecies, nullptr, nullptr, AsSkinKey(&family),
                             0, 0);
    if (found.empty()) return;

    uint32_t shown = 0;
    for (void *const entry : found) shown |= static_cast<cITSMeshOverlayEntry *>(entry)->GetSkinEntryBase()->GetParts();
    uint32_t parts = mOutfit->GetAllowedParts();
    parts = WithPartOf(parts, shown, kEarParts);
    parts = WithPartOf(parts, shown, kTailParts);
    cGZPersistResourceKey options[kPetBodyOptionCount]{};
    FindPetBodyOptions(mOutfit->GetSpecies(), parts, options);
    mOutfit->SetPetBodyOption(kPetEars, options[kPetEars]);
    mOutfit->SetPetBodyOption(kPetTail, options[kPetTail]);
    body->CopyFrom(mOutfit.Get(), 0, 0, 1, 0, 0, 0);
    const uint32_t subtype = FirstOf<cITSMeshOverlayEntry>(found)->GetSubtype();
    if (subtype == kMeshSubtype0 || subtype == kMeshSubtype1 || subtype == kMeshSubtypeB) body->StoreByte10C(1);
}
