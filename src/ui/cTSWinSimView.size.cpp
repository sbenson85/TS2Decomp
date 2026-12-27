#include "ui/cTSWinSimView.h"

#include "cas/AgeBits.h"
#include "compgeom/ConvexShapes.h"
#include "gz/PadSlots.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZDrawContext.h"
#include "gz/cIGZCOM.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cShapeRefNode.h"
#include "ui/cTSUIPropertyTable.h"

#include <cmath>
#include <cstring>
#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSWinSimView_vftable=??_7cTSWinSimView@@6BcITSWinSceneDBShape@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinSimView_win_vftable=??_7cTSWinSimView@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinSimView_simview_vftable=??_7cTSWinSimView@@6B@")

namespace {

constexpr uint32_t kPropertyChildId = 0x1089dbfc;
constexpr uint32_t kSimIid = 0x5a69d3d5;
constexpr uint32_t kOutfitClsid = 0xac598eac;
constexpr uint32_t kOutfitIid = 0xac598ea8;
constexpr uint32_t kShapeRefNodeClsid = 0x65245517;
constexpr uint32_t kTranslatedCuboidId = 0x3ce553fa;
constexpr uint32_t kSpeciesServiceId = 0xeb7d6513;
constexpr uint32_t kSpeciesServiceIid = 0xcb7d64f8;

constexpr float kPi = 3.1415927f;        // 0xda77d8
constexpr float kHalfTurnDeg = 180.0f;   // 0xdbe4ec
constexpr double kHalfPi = 1.5707963705062866; // 0xdb1dd0
constexpr float kZAxis[3] = {0.0f, 0.0f, 1.0f}; // 0x101f0c0

constexpr int16_t kPersonAttrAge = 0x3a;
constexpr int16_t kPersonAttrData51 = 0x51;

struct cSimViewCatalogInfo : padslots::PadAfter<cIGZUnknown, 8> {
    virtual uint32_t GetGuid() = 0; // slot 11 (0x2c)
};

struct cSimViewObjectDef : padslots::PadAfter<cIGZUnknown, 64> {
    virtual cSimViewCatalogInfo *GetCatalogInfo() = 0; // slot 67 (0x10c)
};

struct cSimViewModel : padslots::PadAfter<cIGZUnknown, 58> {
    virtual cSimViewObjectDef *GetObjectDef() = 0; // slot 61 (0xf4)
};

struct cSimViewPerson : padslots::PadAfter<cIGZUnknown, 5> {
    virtual cSimViewModel *GetModel() = 0; // slot 8 (0x20)
    virtual void UnidentifiedSlot9() = 0;
    virtual int16_t GetShortAttr(uint32_t index, uint32_t one) = 0; // slot 10 (0x28)
};

struct cSimViewOutfitKey {
    uint32_t mClsid;
    uint32_t mGuid;
    uint32_t mIndex;
    uint32_t mZero;
};

struct cSimViewOutfitService : padslots::PadAfter<cIGZUnknown, 2> {
    virtual bool GetResource(const cSimViewOutfitKey *key, uint32_t iid, void **out, uint32_t a4,
                             uint32_t a5) = 0; // slot 5 (0x14)
};

struct cSimViewSpeciesS22 : padslots::PadAfter<cIGZUnknown, 19> {
    virtual void SetAgeGender(uint32_t ageCode, uint32_t gender, uint32_t a3, uint32_t a4, uint32_t a5,
                              uint32_t a6) = 0; // slot 22 (0x58)
};

struct cSimViewSpeciesService : padslots::PadAfter<cSimViewSpeciesS22, 58> {
    virtual void ApplyToOutfit(uint32_t ageCode, uint32_t gender, cIGZUnknown *outfit) = 0; // slot 81 (0x144)
};

struct cSimViewOutfitS22 : padslots::PadAfter<cIGZUnknown, 19> {
    virtual uint32_t GetAgeFlags() = 0;     // slot 22 (0x58)
    virtual uint32_t GetGenderFlags() = 0;  // slot 23 (0x5c)
    virtual uint32_t GetSpeciesFlags() = 0; // slot 24 (0x60)
    virtual void UnidentifiedSlot25() = 0;
    virtual void UnidentifiedSlot26() = 0;
    virtual float GetScale() = 0; // slot 27 (0x6c)
};

struct cSimViewOutfitS41 : padslots::PadAfter<cSimViewOutfitS22, 13> {
    virtual uint32_t GetDefaultCategory() = 0; // slot 41 (0xa4)
    virtual void UnidentifiedSlot42() = 0;
    virtual void UnidentifiedSlot43() = 0;
    virtual bool HasPart(uint32_t partFlag, uint32_t category, uint32_t zero) = 0; // slot 44 (0xb0)
};

struct cSimViewOutfit : padslots::PadAfter<cSimViewOutfitS41, 43> {
    virtual void GetShapeNode(void **out) = 0; // slot 88 (0x160)
    virtual void UnidentifiedSlot89() = 0;
    virtual void BuildShape(cIGZUnknown *shape, uint32_t category, uint32_t outfitFlags, uint32_t one,
                            uint32_t zero) = 0; // slot 90 (0x168)
    virtual void UnidentifiedSlot91() = 0;
    virtual void ApplyPetParts(cIGZUnknown *shapeNode, cIGZUnknown *shape) = 0; // slot 92 (0x170)
};

void MakeZAxisQuat(float out[4], float halfAngle)
{
    const float len = static_cast<float>(
        std::sqrt(double(kZAxis[0] * kZAxis[0] + kZAxis[1] * kZAxis[1] + kZAxis[2] * kZAxis[2])));
    const float invLen = 1.0f / len;
    const float s = static_cast<float>(std::sin(double(halfAngle)));
    const float c = static_cast<float>(std::cos(double(halfAngle)));
    out[0] = invLen * kZAxis[0] * s;
    out[1] = invLen * kZAxis[1] * s;
    out[2] = invLen * kZAxis[2] * s;
    out[3] = c;
}

float GetPropertyFloat(const cTSUIPropertyTable &table, const char *key)
{
    return table.GetFloat(key);
}

const char *PoseAnimationName(uint32_t species, uint32_t ageCode)
{
    switch (species) {
    case 0u:
        if (ageCode == 0u) return "p-CAS-clothingPose_anim";
        if (ageCode == 1u) return "c-pose-neutral-stand_anim";
        return "a-pose-neutral-stand_anim";
    case 1u:
        if (ageCode == 0u || ageCode == 1u || ageCode == 2u || ageCode == 5u) return "w-pose-neutral-stand_anim";
        return "d-pose-neutral-stand_anim";
    case 2u:
        if (ageCode == 0u || ageCode == 1u || ageCode == 2u || ageCode == 5u) return "w-pose-neutral-stand_anim";
        return "l-pose-neutral-stand_anim";
    default: // 0xb5b700 only returns 0..3; 3 is cat.
        if (ageCode == 0u || ageCode == 1u || ageCode == 2u || ageCode == 5u) return "k-pose-neutral-stand_anim";
        return "f-pose-neutral-stand_anim";
    }
}

} // namespace

// 0x62797c (factory).
cITSWinSimView *__cdecl cTSWinSimView::Create()
{
    cTSWinSimView *obj = new cTSWinSimView();
    return static_cast<cITSWinSimView *>(obj);
}

// 0x627835.
cTSWinSimView::cTSWinSimView() = default;

// 0x6278bd (deleting 0x62792b).
cTSWinSimView::~cTSWinSimView() noexcept
{
    // Exact 0x6278bd release order: mOutfit (+0x174) before mSim (+0x170).
    mOutfit = nullptr;
    mSim = nullptr;
}

// 0x62792b (__thiscall, primary face; +4 slot 170 thunk 0x627923 adjusts ecx by -4 before jumping here).
cTSWinSimView *__fastcall cTSWinSimView::DeletingDestructor(cTSWinSimView *self, void *, uint32_t flags)
{
    self->cTSWinSimView::~cTSWinSimView();
    if ((flags & 1u) != 0u) {
        ::operator delete(self, sizeof(cTSWinSimView));
    }
    return self;
}

// 0x627d2b (+4 thunk 0x627d6e, +364 thunk 0x627d76).
bool cTSWinSimView::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) {
        return false;
    }
    if (riid == cITSWinSimView::kIID) {
        *ppv = static_cast<cITSWinSimView *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x627a07 (+0 slot 26; +364 slot 14 thunk 0x627a1b).
void cTSWinSimView::RotateYaw(float delta)
{
    cTSWinSceneDBShape::RotateYaw(delta);
}

// 0x627a26 (+4 slot 4).
bool cTSWinSimView::Activate()
{
    if (!cTSWinSceneDBShape::Activate()) {
        return false;
    }
    if (GetViewer() != nullptr) {
        auto *viewer = GetViewer();
        nGZSceneGraph::cViewerClearInfo clearInfo{0u, {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0u};
        viewer->GetClearInfo(&clearInfo);
        clearInfo.mFlags = 2u;
        viewer->SetClearInfo(&clearInfo);
    }
    return true;
}

// 0x62877e (+4 slot 5).
bool cTSWinSimView::Teardown()
{
    mSim = nullptr;
    mOutfit = nullptr;
    return cTSWinSceneDBShape::Teardown();
}

// 0x627d8c (+4 slot 63).
void cTSWinSimView::SetAreaRect(const int32_t *rect)
{
    cTSWinSceneDBShape::SetArea(rect[0], rect[1], rect[2], rect[3]);
    FrameShapeZoom(mZoomFactor, mCameraTilt);
}

// 0x6279c5 (+4 slot 101).
bool cTSWinSimView::Draw()
{
    mDrawContext->BeginBatch();
    UpdateScaledViewport();
    cTSWinSceneDBShape::Draw();
    mDrawContext->EndBatch();
    return true;
}

// 0x627a83 (+364 slot 5).
int32_t cTSWinSimView::LoadProperties()
{
    cTSUIPropertyTable table;
    if (!table.LoadFromChild(static_cast<cIGZWin *>(this), kPropertyChildId) || table.mProperties.empty()) {
        return 0;
    }

    int32_t count = 0;
    if (table.Has("kLightRig")) {
        LoadLighting(table.GetText("kLightRig"));
        ++count;
    }
    if (table.Has("kUpAxisRotationSpeed")) {
        const float speed = GetPropertyFloat(table, "kUpAxisRotationSpeed");
        SetRotationControl(true, false, speed, 1.0f);
        ++count;
    }
    if (table.Has("kFOV")) {
        const float fov = GetPropertyFloat(table, "kFOV");
        if (fov != 0.0f) {
            SetCameraAngle(fov);
        }
        ++count;
    }
    if (table.Has("kCameraTranslationFactor")) {
        const float factor = GetPropertyFloat(table, "kCameraTranslationFactor");
        if (factor != 0.0f) {
            SetZoomFactor(factor);
        }
        ++count;
    }
    if (table.Has("kZAxisRotation")) {
        const float angle = GetPropertyFloat(table, "kZAxisRotation");
        if (angle != 0.0f) {
            float quat[4];
            MakeZAxisQuat(quat, angle * 0.5f);
            SetViewerRotation(quat);
        }
        ++count;
    }

    InitAnimation(nullptr);
    return count;
}

// 0x62866b (+364 slot 6).
void cTSWinSimView::SetSim(cIGZUnknown *sim, uint32_t category, uint32_t outfitFlags)
{
    mSim = nullptr;
    mPersonAgeAttr = -1;
    mPersonDataAttr = -1;
    if (sim == nullptr) {
        return;
    }

    if (!sim->QueryInterface(kSimIid, mSim.AsPPVoid())) {
        return;
    }

    auto *outfitService = static_cast<cSimViewOutfitService *>(
        CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    auto *person = static_cast<cSimViewPerson *>(mSim.Get());
    cSimViewObjectDef *def = person->GetModel()->GetObjectDef();
    if (def == nullptr) {
        return;
    }

    const uint32_t catGuid = def->GetCatalogInfo()->GetGuid();
    cSimViewOutfitKey key{kOutfitClsid, catGuid, 1u, 0u};
    cRZAutoRefCount<cIGZUnknown> outfit;
    if (outfitService->GetResource(&key, kOutfitIid, outfit.AsPPVoid(), 0u, 0u)) {
        mPersonAgeAttr = static_cast<int32_t>(person->GetShortAttr(kPersonAttrAge, 1u));
        mPersonDataAttr = static_cast<int32_t>(person->GetShortAttr(kPersonAttrData51, 1u));
        SetOutfit(outfit.Get(), category, outfitFlags, true);
    }
}

// 0x627e26 (+364 slot 7).
void cTSWinSimView::SetOutfit(cIGZUnknown *outfit, uint32_t category, uint32_t outfitFlags, bool rotateHalfPi)
{
    if (outfit == nullptr) {
        return;
    }

    auto *outfitView = static_cast<cSimViewOutfit *>(outfit);
    mAgeCode = AgeFlagsToCode(outfitView->GetAgeFlags());
    mGender = GenderFlagsToCode(outfitView->GetGenderFlags());
    mSpecies = SpeciesFlagsToCode(outfitView->GetSpeciesFlags());

    if (mSpecies != 0u) {
        if (auto *svc = static_cast<cSimViewSpeciesService *>(
                CachedServiceGetter<ts2_rva_10faf70, kSpeciesServiceId, kSpeciesServiceIid>())) {
            svc->SetAgeGender(mAgeCode, mGender, 1u, 0u, 0u, 0u);
        }
    }

    SetShapeNodeSimple(nullptr, 0u);

    cRZAutoRefCount<cIGZUnknown> shapeNodeObj;
    GZCOM()->GetClassObject(kShapeRefNodeClsid, nGZSceneGraph::cIShapeRefNode::kIid, shapeNodeObj.AsPPVoid());

    cRZAutoRefCount<cIGZUnknown> shapeObj;
    outfitView->GetShapeNode(shapeObj.AsPPVoid());
    if (!shapeObj) {
        return;
    }

    if (category == 0u) {
        category = outfitView->GetDefaultCategory();
    }

    bool shouldBuild = false;
    if (mSpecies != 0u) {
        shouldBuild = true;
    } else if (outfitFlags == 0u || outfitFlags == 0xffffffffu) {
        shouldBuild = (outfitView->HasPart(4u, category, 0u) && outfitView->HasPart(0x10u, category, 0u)) ||
                      outfitView->HasPart(8u, category, 0u);
    } else {
        bool ok = true;
        if ((outfitFlags & 4u) != 0u) {
            ok = outfitView->HasPart(4u, category, 0u);
        }
        bool ok10 = true;
        if ((outfitFlags & 0x10u) != 0u) {
            ok10 = outfitView->HasPart(0x10u, category, 0u);
        }
        ok = ok && ok10;
        if ((outfitFlags & 8u) != 0u) {
            ok = outfitView->HasPart(8u, category, 0u) ? ok : false;
        }
        shouldBuild = ok;
    }

    if (shouldBuild) {
        outfitView->BuildShape(shapeObj.Get(), category, outfitFlags, 1u, 0u);
    }

    auto *shapeNode = static_cast<nGZSceneGraph::cICompositionTreeNode *>(shapeNodeObj.Get());
    auto *shape = static_cast<nGZSceneGraph::cICompositionTreeNode *>(shapeObj.Get());
    shapeNode->AddChild(shape);

    if (mSpecies != 0u) {
        outfitView->ApplyPetParts(shapeNodeObj.Get(), shapeObj.Get());
    }

    mOutfit = shapeObj;

    if (mSpecies != 0u) {
        ApplySpeciesSettings();
    }

    SetShapeNodeSimple(shapeNode, 0u);
    cTSWinSimView::ApplyBodyMorphs();

    nGZSceneDBAnim::cIChoreoQueue *choreoQueue = GetChoreoQueue();
    if (choreoQueue != nullptr && mAnimManager.Get() != nullptr) {
        choreoQueue->SetScale(1.0f);
        choreoQueue->ClearIKTargets();
        choreoQueue->CollectIKTargets(false);
        nGZSceneGraph::ScaleSkeleton(choreoQueue, outfitView->GetScale(), 1u);

        cRZString animName(PoseAnimationName(mSpecies, mAgeCode));
        PlayAnimation(&animName, 1u, 1u, 1.0f);

        mAnimManager->Update(true, true);

        RZAutoRef dynBehavior{nullptr};
        RZAutoRef animInstance{nullptr};
        if (nGZSceneGraph::MakeDynamicsBehaviors(choreoQueue, 0u, 0u, &dynBehavior.mObject)) {
            nGZSceneGraph::AttachAnimation(&animInstance.mObject, choreoQueue, nullptr, nullptr, dynBehavior.mObject,
                                           0, 0, 0.0f, 1.0f, 1u, 2u, 1.0f, nullptr, 0u, 1u, 1.0f, 0.0f, nullptr,
                                           nullptr, nullptr, 0u, 1u);
        }

        if (rotateHalfPi) {
            float quat[4];
            MakeZAxisQuat(quat, static_cast<float>(kHalfPi));
            SetViewerRotation(quat);
        }

        animInstance.ReleaseVirtualBase();
        dynBehavior.ReleaseVirtualBase();
    }

    cRZAutoRefCount<cIGZUnknown> pelvis(
        nGZSceneGraph::FindNodeByName("pelvis", shape, 0xf));
    if (pelvis) {
        float xform[7]{};
        nGZSceneGraph::RelativeTransform(
            xform, static_cast<nGZSceneGraph::cICompositionTreeNode *>(pelvis.Get()), shape);

        const float minX = xform[0] - 0.5f;
        const float maxX = xform[0] + 0.5f;
        const float minY = xform[1] - 1.0f;
        const float maxY = xform[1] + 1.0f;
        const float minZ = xform[2] - 0.1f;
        const float maxZ = xform[2] + 0.2f;

        cRZAutoRefCount<cIGZUnknown> boundObj;
        GZCOM()->GetClassObject(kTranslatedCuboidId, kTranslatedCuboidId, boundObj.AsPPVoid());
        if (boundObj) {
            const float cx = (maxX - minX) * 0.5f + minX;
            const float cy = (maxY - minY) * 0.5f + minY;
            const float cz = (maxZ - minZ) * 0.5f + minZ;
            const float hx = maxX - cx;
            const float hy = maxY - cy;
            const float hz = maxZ - cz;

            nGZCompGeom::TranslatedCuboid cuboid{};
            cuboid.cuboid.half = {hx, hy, hz};
            cuboid.position = {cx, cy, cz};

            auto *bound = static_cast<nGZCompGeom::cITranslatedCuboidBound *>(boundObj.Get());
            *bound->ShapeData() = cuboid;

            nGZCompGeom::BoundBox box{};
            bound->GetBoundBox(&box);
            mBoundSize[0] = box.max.x - box.min.x;
            mBoundSize[1] = box.max.y - box.min.y;
            mBoundSize[2] = box.max.z - box.min.z;
        }
    }

    auto *win = static_cast<cGZWin *>(this);
    win->SetAreaRect(win->GetAreaPtr());
}

// 0x3ad940 (__cdecl).
void __cdecl ApplyOutfitMorphs(int32_t ageAttr, uint32_t morphFlags, nGZSceneDBAnim::cIChoreoQueue *choreoQueue)
{
    if (choreoQueue == nullptr || choreoQueue->GetOwner() == nullptr) {
        return;
    }

    cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode> root;
    nGZSceneGraph::cIObjectGraphNode *owner = choreoQueue->GetOwner();
    if (!owner->QueryInterface(nGZSceneGraph::cICompositionTreeNode::kIid, root.AsPPVoid())) {
        return;
    }

    if (ageAttr <= 2) {
        return;
    }

    const float fat = static_cast<float>(morphFlags & 1u);
    float pregnant = -1.0f;
    if (static_cast<uint32_t>(ageAttr - 0x13) < 0x20u) {
        if ((morphFlags & 2u) != 0u) {
            pregnant = 1.0f;
        } else if ((morphFlags & 4u) != 0u) {
            pregnant = 0.5f;
        } else {
            pregnant = 0.0f;
        }
    }

    if (fat != -1.0f) {
        choreoQueue->SetMorphWeight("_fat", fat, true);
        nGZEvent::cFloatEvent fatEvent(fat);
        cIGZUnknown *traversalCache = nullptr;
        nGZSceneGraph::ApplyNamedPairs(root.Get(), 0xfu, 0x69c7eb40u, "topmorphs", "fattop",
                                       nGZEvent::AsAttributeValue(&fatEvent), &traversalCache);
        nGZSceneGraph::ApplyNamedPairs(root.Get(), 0xfu, 0x69c7eb40u, "botmorphs", "fatbot",
                                       nGZEvent::AsAttributeValue(&fatEvent), &traversalCache);
        if (pregnant != -1.0f) {
            choreoQueue->SetMorphWeight("_pregnant", pregnant, true);
            nGZEvent::cFloatEvent pregEvent(pregnant);
            nGZSceneGraph::ApplyNamedPairs(root.Get(), 0xfu, 0x69c7eb40u, "topmorphs", "pregtop",
                                           nGZEvent::AsAttributeValue(&pregEvent), &traversalCache);
            nGZSceneGraph::ApplyNamedPairs(root.Get(), 0xfu, 0x69c7eb40u, "botmorphs", "pregbot",
                                           nGZEvent::AsAttributeValue(&pregEvent), &traversalCache);
        }
        if (traversalCache != nullptr) {
            traversalCache->Release();
        }
    }
}

// 0x627958 (+364 slot 8).
void cTSWinSimView::ApplyBodyMorphs()
{
    if (auto *choreoQueue = GetChoreoQueue()) {
        if (mPersonAgeAttr != -1 && mPersonDataAttr != -1) {
            ApplyOutfitMorphs(mPersonAgeAttr, static_cast<uint32_t>(mPersonDataAttr), choreoQueue);
        }
    }
}

// 0x6279f7 (+364 slot 9, folded; overridden on class, never hooked).
bool cTSWinSimView::QueryOutfitInterface(uint32_t riid, void **ppv)
{
    return mOutfit ? mOutfit->QueryInterface(riid, ppv) : false;
}

// 0x6287a3 (+364 slot 10).
void cTSWinSimView::ApplySpeciesSettings()
{
    if (mSpecies != 0u && mOutfit) {
        if (auto *svc = static_cast<cSimViewSpeciesService *>(
                CachedServiceGetter<ts2_rva_10faf70, kSpeciesServiceId, kSpeciesServiceIid>())) {
            svc->ApplyToOutfit(mAgeCode, mGender, mOutfit.Get());
        }
    }
}

// 0x5c2b6c (+364 slot 11, folded; overridden on class, never hooked).
bool cTSWinSimView::SetCameraAngle(float degrees)
{
    auto *viewer = GetViewer();
    // Converts half-angle FOV in degrees to full vertical FOV in radians (2 * degrees * pi / 180).
    viewer->SetPerspective(0u, ((2.0f * degrees) * kPi) / kHalfTurnDeg);
    return true;
}

// 0x627dcc (+364 slot 12).
bool cTSWinSimView::SetZoomFactor(float factor)
{
    mZoomFactor = factor;
    return true;
}

// 0x627ddc (+364 slot 13).
bool cTSWinSimView::SetCameraTilt(float zoom, float tilt, bool updateNow)
{
    SetZoomFactor(zoom);
    mCameraTilt = tilt;
    if (updateNow) {
        FrameShapeZoom(zoom, tilt);
    }
    return true;
}
