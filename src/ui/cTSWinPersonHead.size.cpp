#include "ui/cTSWinPersonHead.h"

#include "compgeom/ConvexShapes.h"
#include "gz/GraphicServices.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cFloatEvents.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZCOM.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZAutoRef.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cIAnimManager.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cIPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cObject.h"
#include "sg/cShapeRefNode.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimSystem.h" // GetCachedWinMgr
#include "ui/cTSToolTipManager.h" // SetWindowUint32Property
#include "ui/SimHeadAccessories.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h" // CopyOutfitSkins
#include "ui/cTSWinSimView.h"                 // ApplyOutfitMorphs

#include <algorithm>
#include <cmath>
#include <cstring>

#pragma comment(linker, "/alternatename:_ts2_cTSWinPersonHead_vftable=??_7cTSWinPersonHead@@6BcITSWinSceneDBShape@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPersonHead_win_vftable=??_7cTSWinPersonHead@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinPersonHead_head_vftable=??_7cTSWinPersonHead@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cViewportBrush_vftable=??_7cViewportBrush@@6B@")

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIShapeRefNode;
using nTSCASCore::cITSSimOutfitData;
using nTSCASCore::cTSSimOutfitData;

namespace {

constexpr float kTwoPi = 6.2831855f;
constexpr float kPi = 3.1415927f;
constexpr float kHalfTurnDegrees = 180.0f;
constexpr double kQuarterTurn = 1.5707963705062866; // the half angle, pi / 2 as a float

constexpr float kAxisX[3] = {1.0f, 0.0f, 0.0f};
constexpr float kAxisY[3] = {0.0f, 1.0f, 0.0f};
constexpr float kAxisZ[3] = {0.0f, 0.0f, 1.0f};

// How the head follows the cursor.
constexpr float kYawLimit = 0.7853982f; // pi / 4
constexpr float kPitchLimit = 0.47123894f;
constexpr float kEyePitchScale = -0.09f;
constexpr float kEyeYawScale = -0.0795677f;
constexpr float kInitialPitch = -1.5707964f;
constexpr float kInitialYaw = 3.1415927f;
constexpr float kSettledAngle = 0.1f;
constexpr int32_t kSmoothSteps = 5;
constexpr int32_t kNoPoint = -1;
constexpr uint32_t kLongestFrame = 100; // milliseconds; a longer one counts as kUsualFrame
constexpr uint32_t kUsualFrame = 17;

constexpr uint32_t kEyeDirectionAttribute = 0x09f5fdb6; // a pair of floats
constexpr uint32_t kEyeStretchAttribute = 0x09f5fdb0;   // a float

// The round window.
constexpr int32_t kCircleSides = 64;
constexpr double kCircleStep = 0.09817477315664291; // 2 pi / 64
constexpr uint32_t kClearDepth = 2;
constexpr uint32_t kClearStencil = 4;
constexpr uint32_t kIidUnknown = 1;
constexpr uint32_t kIidBrush = 0xdc004962;
constexpr uint32_t kBrushStride = 5; // floats (words) from one vertex of a batch to the next

constexpr uint32_t kWindowProperty = 0x0300d422;
constexpr uint32_t kTimerServiceId = 0x68e9565a;
constexpr uint32_t kPersonModelClass = 0xfa1c39f7;
constexpr uint32_t kShapeRefNodeClass = 0x65245517;
constexpr int32_t kSkipFlag = 0xf;

constexpr uint32_t kAgeData = 0x3a;
constexpr uint32_t kFitnessData = 0x51;
constexpr uint32_t kOutfitSourceLowData = 0x77;
constexpr uint32_t kOutfitSourceHighData = 0x78;
constexpr uint32_t kSpeciesData = 0xba;

int16_t PersonData(const ScenePersonRef &person, uint32_t field)
{
    return static_cast<int16_t>(person->GetSimPerson()->GetPersonData(field, 1));
}

nTSSG::cIObject *SceneObjectOf(const ScenePersonRef &person) { return static_cast<nTSSG::cIObject *>(person.Get()); }

uint32_t GuidOf(const ScenePersonRef &person) { return SceneObjectOf(person)->GetOwner()->GetObjectInfo()->GetDataId(); }

cITSObjectSelector *FindSelector(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

uint32_t PackageOf(cITSObjectSelector *selector) { return selector->GetSourceFileRef()->GetGroup(); }

void CreateOutfit(cRZAutoRefCount<cITSSimOutfitData> &outfit)
{
    GZCOM()->GetClassObject(cTSSimOutfitData::kClassId, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid());
}

// Outfit `number` of a character's package: 1 is the one it was saved with.
bool LoadOutfit(uint32_t package, uint32_t number, cRZAutoRefCount<cITSSimOutfitData> &outfit)
{
    const cGZPersistResourceKey key{cTSSimOutfitData::kClassId, package, number, 0};
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    return static_cast<uint8_t>(
               persist->GetResource(&key.type, cITSSimOutfitData::kInterfaceId, outfit.AsPPVoid(), 0, 0)) != 0;
}

// Whether what says it is for `mask` (0: for everybody) suits a sim of `wanted`.
bool Suits(uint32_t mask, uint32_t wanted) { return mask == 0 || (mask & wanted) != 0; }

// The person as a model of its skeleton in the clothes of `category`.
float Dress(cITSSimOutfitData *outfit, uint32_t category, uint32_t parts, cRZAutoRefCount<cICompositionTreeNode> &model)
{
    outfit->LoadSkeletonModel(model.AsOut());
    outfit->ApplyParts(model.Get(), category, parts, true, false);
    return outfit->GetStretch();
}

// The first aim is reached at once, by the angle as it is given.
void Aim(cTSCameraSmoothFloat &value, float angle)
{
    value.mTarget = WrapHeadAngle(angle);
    if (value.mStarted) return;
    value.mCurrent = angle;
    value.mStarted = true;
}

bool HasSettled(const cTSCameraSmoothFloat &value) { return std::fabs(value.mCurrent - value.mTarget) < kSettledAngle; }

// Of the way from the middle of the view to a side, each -1 to 1.
float ClampToView(float offset) { return std::min(offset > -1.0f ? offset : -1.0f, 1.0f); }

// Null for a species without a pose.
const char *PoseOf(int16_t species, int16_t age)
{
    constexpr int16_t kOldestToddler = 2;
    constexpr int16_t kOldestChild = 0xf;
    constexpr int16_t kOldestPuppy = 0x12;
    const bool young = age <= kOldestPuppy;
    switch (species) {
    case 0:
        if (age <= kOldestToddler) return "p-CAS-clothingPose_anim";
        return age <= kOldestChild ? "c-pose-neutral-stand_anim" : "a-pose-neutral-stand_anim";
    case 1: return young ? "w-pose-neutral-stand_anim" : "d-pose-neutral-stand_anim";
    case 2: return young ? "w-pose-neutral-stand_anim" : "l-pose-neutral-stand_anim";
    case 3: return young ? "k-pose-neutral-stand_anim" : "f-pose-neutral-stand_anim";
    default: return nullptr;
    }
}

} // namespace

// ---- cViewportBrush -------------------------------------------------------------------------------------------------

// 0x5c23ac.
cViewportBrush::cViewportBrush() = default;

// 0x5c244e (deleting 0x5c24bf).
cViewportBrush::~cViewportBrush() = default;

bool cViewportBrush::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != kIidUnknown && riid != kIidBrush) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cViewportBrush::AddRef() { return ++mRefCount; }

uint32_t cViewportBrush::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

nGZGraphic4::cIDeviceResource *cViewportBrush::GetStateBlock(nGZGraphic4::cIDraw2D *, nGZGraphic4::cIDeviceDX *)
{
    return nullptr;
}

// 0x5c2524.
void cViewportBrush::Draw(nGZGraphic4::cIDraw2D *draw2d, uint32_t, uint32_t count, const float *points, const float *)
{
    using namespace nGZGraphic4;
    cDeviceStateDX *const state = GetCurrentDeviceCached()->GetStateConst();
    auto depthTest = cStateHeader::Make<cDepthTestState>(0x14);
    depthTest.mTestEnabled = 1;
    depthTest.mWriteEnabled = 1;
    state->ApplyStateCommand(&depthTest);
    auto depthFunction = cStateHeader::Make<cDepthTestFunction>(0x15);
    depthFunction.mFunction = 7;
    state->ApplyStateCommand(&depthFunction);
    const auto noAlphaTest = cStateHeader::Make<cAlphaTestState>(0x12);
    state->ApplyStateCommand(&noAlphaTest);

    const auto corners = static_cast<int32_t>(count);
    const int32_t triangles = corners - 2;
    float *positions;
    uint32_t *colours;
    float *uvs; // left as they are
    uint16_t *indices;
    if (!draw2d->LockBatch(count, static_cast<uint32_t>(triangles * 3), &positions, &colours, &uvs, &indices)) return;
    for (int32_t i = 0; i < corners; ++i) {
        positions[0] = points[i * 2];
        positions[1] = points[i * 2 + 1];
        *colours = 0;
        positions += kBrushStride;
        colours += kBrushStride;
    }
    for (int32_t i = 0; i < triangles; ++i) {
        *indices++ = 0;
        *indices++ = static_cast<uint16_t>(i + 1);
        *indices++ = static_cast<uint16_t>(i + 2);
    }
    draw2d->DrawBatch();
}

// ---- the helpers ----------------------------------------------------------------------------------------------------

void ScenePersonRef::Reset()
{
    if (mPerson == nullptr) return;
    auto *const person = static_cast<cIEdithObjectAggregate *>(Get());
    mPerson = nullptr;
    person->Release();
}

// 0x5c2a0a.
float __stdcall WrapHeadAngle(float angle)
{
    while (angle < 0.0f) angle += kTwoPi;
    while (angle >= kTwoPi) angle -= kTwoPi;
    return angle;
}

// 0x5c2455.
void HeadAttrRange::Assign(const HeadAttrRange &other)
{
    mCursor = other.mCursor->Clone();
    mBegin = other.mBegin;
    mEnd = other.mEnd;
}

// 0x5c2a4a.
void HeadAttrRange::ResetToBegin()
{
    if (!mCursor->IsEqual(mBegin.Get())) mCursor = mBegin->Clone();
}

// 0x5c250a.
nGZSceneGraph::cArrayAttributeEntryName __cdecl ReadHeadAttrIdName(nGZSceneGraph::cIArrayAttributeEntryIterator *cursor)
{
    return cursor->Get();
}

// ---- cTSWinPersonHead -----------------------------------------------------------------------------------------------

// 0x5c2686.
cITSWinPersonHead *__cdecl cTSWinPersonHead::Create() { return new cTSWinPersonHead; }

// 0x5c224f.
cTSWinPersonHead::cTSWinPersonHead()
{
    mBaseRotation = {0.0f, 0.0f, 0.0f, 1.0f};
    Aim(mPitchSmooth, kInitialPitch);
    mPitchSmooth.mSteps = kSmoothSteps;
    Aim(mYawSmooth, kInitialYaw);
    mYawSmooth.mSteps = kSmoothSteps;
    SetWindowUint32Property(static_cast<cIGZWin *>(this), kWindowProperty, 2);
}

// 0x5c23b9 (deleting 0x5c249d).
cTSWinPersonHead::~cTSWinPersonHead() noexcept = default;

// 0x5c2a6d (+4 thunk 0x5c2a9b, +364 thunk 0x5c2aa3).
bool cTSWinPersonHead::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSWinPersonHead::kIID) {
        *out = static_cast<cITSWinPersonHead *>(this);
        AddRef();
        return true;
    }
    if (riid == kIid) {
        *out = this;
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, out);
}

// 0x5c435c.
bool cTSWinPersonHead::ClearPerson()
{
    if (mPerson) {
        SetShapeNodeSimple(nullptr, 0);
        mPerson.Reset();
    }
    return true;
}

// 0x5c29ee.
bool cTSWinPersonHead::Activate()
{
    if (!cTSWinSceneDBShape::Activate()) return false;
    SetAnimate(false);
    return true;
}

// 0x5c3af6.
bool cTSWinPersonHead::Teardown()
{
    ClearPerson();
    mShapeNode = nullptr;
    return cTSWinSceneDBShape::Teardown();
}

// 0x5c26cf.
bool cTSWinPersonHead::Draw()
{
    UpdateAnimation();
    if (mTrackMouse) UpdateHeadOrientation();
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (device == nullptr || !device->IsDeviceReady()) return false;

    mDrawContext->BeginBatch();
    if (!mUseRoundClip) {
        nGZSceneGraph::cViewerClearInfo clearInfo{0, {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0};
        GetViewer()->GetClearInfo(&clearInfo);
        clearInfo.mFlags = kClearDepth;
        GetViewer()->SetClearInfo(&clearInfo);
    } else {
        // The window's depth goes to the near plane, where nothing is seen, except in a disc.
        auto *const draw2d = static_cast<nGZGraphic4::cIDraw2D *>(nGZGraphic4::GetDraw2DCached());
        const cGZRect window{0, 0, mArea[2] - mArea[0], mArea[3] - mArea[1]};
        draw2d->PushClip(mScreenArea[0], mScreenArea[1], &window, false, 1.0f);
        constexpr float kRed[4] = {1.0f, 0.0f, 0.0f, 0.0f};
        device->Clear(kClearDepth | kClearStencil, kRed, 0.0f, 0);

        const cRZAutoRefCount<cViewportBrush> brush(new cViewportBrush);
        draw2d->SetMaterial(brush.Get());
        const double centerX = double(float(window.right) * 0.5f) + 0.5;
        const double centerY = double(float(window.bottom) * 0.5f) + 0.5;
        const double radius = double(std::min(float(window.right), float(window.bottom)) * 0.5f);
        const auto x = [&](int32_t side) { return int32_t(std::cos(side * kCircleStep) * radius + centerX); };
        const auto y = [&](int32_t side) { return int32_t(centerY - std::sin(side * kCircleStep) * radius); };
        // One side more than the circle has.
        for (int32_t side = 0; side <= kCircleSides; ++side)
            draw2d->FillTriangle(int32_t(centerX), int32_t(centerY), x(side), y(side), x(side + 1), y(side + 1));
        draw2d->SetMaterial(nullptr);
        draw2d->PopClip();
    }

    UpdateScaledViewport();
    cTSWinSceneDBShape::Draw();
    mDrawContext->EndBatch();
    return true;
}

// 0x5c3b16.
void cTSWinPersonHead::UpdateHeadOrientation()
{
    if (!mHeadNode) return;

    auto *const winMgr = static_cast<ifaces::cIGZWinMgr *>(GetCachedWinMgr());
    int32_t lookX = mLookAtX;
    int32_t lookY = mLookAtY;
    bool snap = false;
    if (lookX == kNoPoint && lookY == kNoPoint) {
        winMgr->GetCursorPos(&lookX, &lookY);
        snap = !mSmoothSnapPending;
    }

    const cGZRect &view = *GetViewRect();
    const int32_t width = view.right - view.left;
    const int32_t height = view.bottom - view.top;
    const auto size = static_cast<float>(std::min(width, height));
    const float yaw = ClampToView(static_cast<float>(lookX - (view.left + width / 2)) / size) * kYawLimit;
    const float pitch = ClampToView(static_cast<float>(view.top + height / 2 - lookY) / size) * kPitchLimit;
    Aim(mPitchSmooth, pitch);
    Aim(mYawSmooth, yaw);

    // A pet's skeleton has its head and eyes the other way round.
    bool isHuman = true;
    if (mPerson && mPerson->GetSimPerson() != nullptr) isHuman = mPerson->GetSimPerson()->IsHuman();

    if (mShapeNode) {
        const cRZAutoRefCount<cIShapeRefNode> face(
            static_cast<cIShapeRefNode *>(nGZSceneGraph::ShapeRefOfNodeOrSubtree(mShapeNode.Get())));
        if (face) {
            const nGZEvent::cVector2fEvent direction =
                isHuman ? nGZEvent::cVector2fEvent(pitch * kEyePitchScale, -yaw * kEyeYawScale)
                        : nGZEvent::cVector2fEvent(yaw * kEyeYawScale, pitch * kEyePitchScale);
            HeadAttrRange names;
            face->MakeIterator51(&names, kEyeDirectionAttribute);
            names.ResetToBegin();
            for (uint32_t i = 0; !names.mCursor->IsEqual(names.mEnd.Get()); names.mCursor->Next(), ++i) {
                if (_stricmp("eyedirection", ReadHeadAttrIdName(names.mCursor.Get()).mName) == 0)
                    face->SetAttribute(kEyeDirectionAttribute, i, nGZEvent::AsAttributeValue(&direction));
            }

            const nGZEvent::cFloatEvent stretch(0.0f);
            {
                HeadAttrRange stretchNames;
                face->MakeIterator51(&stretchNames, kEyeStretchAttribute);
                names.Assign(stretchNames);
            }
            names.ResetToBegin();
            for (uint32_t i = 0; !names.mCursor->IsEqual(names.mEnd.Get()); names.mCursor->Next(), ++i) {
                if (_stricmp("l_eyestretch", ReadHeadAttrIdName(names.mCursor.Get()).mName) == 0 ||
                    _stricmp("r_eyestretch", ReadHeadAttrIdName(names.mCursor.Get()).mName) == 0)
                    face->SetAttribute(kEyeStretchAttribute, i, nGZEvent::AsAttributeValue(&stretch));
            }
        }
    }

    if (snap) {
        mPitchSmooth.mCurrent = pitch;
        mYawSmooth.mCurrent = yaw;
    } else {
        cRZAutoRefCount<cIGZTimerService> timer;
        QueryServiceInto<kTimerServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
        const uint32_t now = timer->GetTime();
        uint32_t elapsed = now - mLastTickMs;
        if (elapsed > kLongestFrame && mLastTickMs != 0) elapsed = kUsualFrame;
        mLastTickMs = now;
        mPitchSmooth.StepAngle(elapsed);
        mYawSmooth.StepAngle(elapsed);
    }
    if (HasSettled(mPitchSmooth) && HasSettled(mYawSmooth)) mSmoothSnapPending = false;

    using math::Quaternion;
    const Quaternion turn = Quaternion::FromAxisHalfAngle(isHuman ? kAxisY : kAxisZ, mYawSmooth.mCurrent * 0.5f);
    Quaternion nod =
        Quaternion::FromAxisHalfAngle(kAxisX, (isHuman ? -mPitchSmooth.mCurrent : mPitchSmooth.mCurrent) * 0.5f);
    nod.PreMultiplyNormalised(&turn);
    Quaternion rotation = mBaseRotation;
    rotation.PreMultiplyNormalised(&nod);
    mHeadNode->SetRotation(&rotation.x);
    FrameShapeZoom(mZoomScale, 0.0f);
}

// 0x5c2de9.
bool cTSWinPersonHead::SetPersonHead(cIGZUnknown *person, uint32_t category, uint32_t parts)
{
    ClearPerson();
    cRZAutoRefCount<cITSObject> object;
    if (person == nullptr) return false;
    person->QueryInterface(cTSObject::kIidITSObject, object.AsPPVoid());
    if (!object || !object->QueryComponent(kPersonModelClass, nTSSG::cIPerson::kIid, mPerson.AsPPVoid())) return false;
    if (category == 0) category = nTSCASCore::kCategoryCasual1;

    // The character whose clothes it wears, itself when that is none (or not there).
    const auto low = static_cast<uint16_t>(PersonData(mPerson, kOutfitSourceLowData));
    const auto high = static_cast<uint16_t>(PersonData(mPerson, kOutfitSourceHighData));
    uint32_t source = low | static_cast<uint32_t>(high) << 16;
    if (source == 0) source = GuidOf(mPerson);
    cITSObjectSelector *selector = FindSelector(source);
    if (selector == nullptr) selector = FindSelector(GuidOf(mPerson));
    if (selector == nullptr) return false;
    const uint32_t package = PackageOf(selector);

    cRZAutoRefCount<cICompositionTreeNode> model;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (mOutfitData) {
        CreateOutfit(outfit);
        outfit->CopyFrom(mOutfitData.Get(), 0xffffffff);
    } else if (!LoadOutfit(package, 1, outfit)) {
        return false;
    }

    float stretch;
    if (outfit->HasAllValidParts()) {
        stretch = Dress(outfit.Get(), category, parts, model);
    } else {
        // Clothes only: the person's own outfit under the first of the character's that suits its age and gender.
        cRZAutoRefCount<cITSSimOutfitData> merged;
        CreateOutfit(merged);
        merged->SetContentGroup(package);
        cRZAutoRefCount<cITSSimOutfitData> own;
        if (!LoadOutfit(PackageOf(FindSelector(GuidOf(mPerson))), 1, own)) return false;
        merged->MergeFrom(own.Get());
        for (uint32_t number = 2; outfit; ++number) {
            if (Suits(outfit->GetAges(), own->GetAges()) && Suits(outfit->GetGenders(), own->GetGenders())) {
                merged->MergeFrom(outfit.Get());
                break;
            }
            LoadOutfit(package, number, outfit);
        }
        stretch = Dress(merged.Get(), category, parts, model);
    }
    return model && AttachHead(model.Get(), stretch);
}

// 0x5c2ba8.
bool cTSWinPersonHead::SetPersonOutfit(cIGZUnknown *person, uint32_t parts)
{
    ClearPerson();
    cRZAutoRefCount<cITSObject> object;
    if (person == nullptr) return false;
    person->QueryInterface(cTSObject::kIidITSObject, object.AsPPVoid());
    if (!object || !object->QueryComponent(kPersonModelClass, nTSSG::cIPerson::kIid, mPerson.AsPPVoid())) return false;

    cITSObjectSelector *const selector = FindSelector(GuidOf(mPerson));
    if (selector == nullptr) return false;
    cRZAutoRefCount<cICompositionTreeNode> model;
    cRZAutoRefCount<cITSSimOutfitData> outfit;
    if (!LoadOutfit(PackageOf(selector), 1, outfit)) return false;
    const float stretch = outfit->GetStretch();
    outfit->LoadSkeletonModel(model.AsOut());
    if (!model) return false;

    if (parts == 0) parts = outfit->GetHeadParts();
    CopyOutfitSkins(SceneObjectOf(mPerson), model.Get(), parts);
    const bool attached = AttachHead(model.Get(), stretch);
    if ((parts & nTSCASCore::kPartFace) != 0) CopyGripObjects("glasses_grip", SceneObjectOf(mPerson), model.Get());
    if ((parts & nTSCASCore::kPartHair) != 0) CopyGripObjects("hat_grip", SceneObjectOf(mPerson), model.Get());
    return attached;
}

// 0x5c3362.
bool cTSWinPersonHead::AttachHead(cICompositionTreeNode *model, float stretch)
{
    mShapeNode = model;
    if (!mShapeNode || !mPerson) return false;

    cRZAutoRefCount<cIShapeRefNode> holder;
    GZCOM()->GetClassObject(kShapeRefNodeClass, cIShapeRefNode::kIid, holder.AsPPVoid());
    holder->AddChild(mShapeNode.Get());
    mHeadNode = nGZSceneGraph::FindNodeByName("head", mShapeNode.Get(), kSkipFlag);
    if (!mHeadNode) return false;

    const bool shown = SetShapeNodeSimple(holder.Get(), 0);
    const int16_t age = PersonData(mPerson, kAgeData);
    const int16_t fitness = PersonData(mPerson, kFitnessData);
    if (nGZSceneDBAnim::cIChoreoQueue *const queue = GetChoreoQueue()) {
        ApplyOutfitMorphs(age, static_cast<uint32_t>(fitness), queue);
        PoseModel(queue, stretch);
    }
    CenterHead();
    return shown;
}

void cTSWinPersonHead::PoseModel(nGZSceneDBAnim::cIChoreoQueue *queue, float stretch)
{
    queue->SetScale(1.0f);
    queue->ClearIKTargets();
    queue->CollectIKTargets(false);
    nGZSceneGraph::ScaleSkeleton(queue, stretch, 1);
    const int16_t age = PersonData(mPerson, kAgeData);
    if (const char *const pose = PoseOf(PersonData(mPerson, kSpeciesData), age)) {
        const cRZString name(pose);
        PlayAnimation(&name, 1, 1, 1.0f);
    }
    mAnimManager->Update(true, true);

    // Hair, ears and tails hang by their physics.
    RZAutoRef dynamics{nullptr};
    RZAutoRef animation{nullptr};
    if (nGZSceneGraph::MakeDynamicsBehaviors(queue, 0, 0, &dynamics.mObject)) {
        nGZSceneGraph::AttachAnimation(&animation.mObject, queue, nullptr, nullptr, dynamics.mObject, 0, 0, 0.0f, 1.0f,
                                       1, 2, 1.0f, nullptr, 0, 1, 1.0f, 0.0f, nullptr, nullptr, nullptr, 0, 1);
    }
    animation.ReleaseVirtualBase();
    dynamics.ReleaseVirtualBase();
}

// The box around the head goes to the middle of the scene, and the viewer in front of it.
void cTSWinPersonHead::CenterHead()
{
    using nGZCompGeom::Vec3;
    nGZSceneGraph::cRigidTransform place;
    nGZSceneGraph::RelativeTransform(place.mValues, mHeadNode.Get(), mShapeNode.Get());
    const float *const at = place.Translation();
    const Vec3 low = {at[0] - 0.15f, at[1] - 0.15f, at[2] - 0.1f};
    const Vec3 high = {at[0] + 0.15f, at[1] + 0.15f, at[2] + 0.2f};
    const Vec3 middle = {(high.x - low.x) * 0.5f + low.x, (high.y - low.y) * 0.5f + low.y,
                         (high.z - low.z) * 0.5f + low.z};
    cRZAutoRefCount<nGZCompGeom::cITranslatedCuboidBound> bound;
    GZCOM()->GetClassObject(nGZCompGeom::cITranslatedCuboidBound::kInterfaceId,
                            nGZCompGeom::cITranslatedCuboidBound::kInterfaceId, bound.AsPPVoid());
    *bound->ShapeData() = {{{high.x - middle.x, high.y - middle.y, high.z - middle.z}}, middle};

    const math::Quaternion halfTurn = math::Quaternion::FromAxisHalfAngle(kAxisZ, kQuarterTurn);
    SetViewerRotation(&halfTurn.x);
    const nGZSceneGraph::cRigidTransform headPlace = mHeadNode->GetLocalTransform();
    const float *const turned = headPlace.Rotation();
    mBaseRotation = {turned[0], turned[1], turned[2], turned[3]};

    nGZCompGeom::BoundBox box;
    bound->GetBoundBox(&box);
    mBoundSize[0] = box.max.x - box.min.x;
    mBoundSize[1] = box.max.y - box.min.y;
    mBoundSize[2] = box.max.z - box.min.z;
    const float toOrigin[3] = {-(mBoundSize[0] * 0.5f + box.min.x), -(mBoundSize[1] * 0.5f + box.min.y),
                               -(mBoundSize[2] * 0.5f + box.min.z)};
    mRootNode->SetTranslation(toOrigin);
    SetAreaRect(GetAreaPtr());
}

// 0x5c29bf.
bool cTSWinPersonHead::SetLightingMode(bool full)
{
    ScaleLightIntensities(full ? 1.0f : 0.5f);
    return true;
}

// 0x5c32d5.
bool cTSWinPersonHead::SetTrackMouse(bool track)
{
    mTrackMouse = track;
    SetLightingMode(track);
    return true;
}

// 0x5c32e7.
bool cTSWinPersonHead::SetLookAtPoint(int32_t x, int32_t y)
{
    if (x == kNoPoint && y == kNoPoint && mLookAtX != kNoPoint && mLookAtY != kNoPoint) mSmoothSnapPending = true;
    mLookAtX = x;
    mLookAtY = y;
    return true;
}

// 0x5c2b6c (folded; never hooked): half the field of view, in degrees.
bool cTSWinPersonHead::SetCameraAngle(float degrees)
{
    GetViewer()->SetPerspective(0, (degrees + degrees) * kPi / kHalfTurnDegrees);
    return true;
}

// 0x5c2b60.
bool cTSWinPersonHead::SetRoundClip(bool round)
{
    mUseRoundClip = round;
    return true;
}

// 0x5c2b50.
bool cTSWinPersonHead::SetZoomScale(float scale)
{
    mZoomScale = scale;
    return true;
}

// 0x5c2b30.
void cTSWinPersonHead::SetNeedsUpdate(bool value)
{
    mUnidentified18D = value;
    mNeedsUpdate = true;
}

// 0x5c29ad (folded; never hooked).
void cTSWinPersonHead::GetBaseRotation(math::Quaternion *out) { *out = mBaseRotation; }

// 0x5c2b3e (folded; never hooked).
void cTSWinPersonHead::SetBaseRotation(const math::Quaternion *q) { mBaseRotation = *q; }

// 0x5c3314.
void cTSWinPersonHead::SetOutfitData(cITSSimOutfitData *outfit, uint32_t, uint32_t)
{
    if (outfit == nullptr) return;
    if (!mOutfitData) CreateOutfit(mOutfitData);
    if (mOutfitData) mOutfitData->CopyFrom(outfit, 0xffffffff);
}
