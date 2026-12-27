// The scene graph's small shader parts (lane 261226h): see ShaderControllers.h.
#include "sg/ShaderControllers.h"

#include "compgeom/CompGeom.h" // NearlyEqual
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/cRZStd.h"
#include "rz/cRZString.h"
#include "sg/ShaderFrame.h"
#include "sg/cDisplayList.h" // Pass, NodeRecord
#include "sg/cIGeometryRender.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cMaterialManager.h" // VariantHash::Mix
#include "sg/cStringPool.h"      // JenkinsHash
#include "sg/cVideoBroadcastManager.h"

#include <algorithm>
#include <bit>

namespace nGZSceneGraph {

namespace {
using nGZGraphic4::cColorScalarState;
using nGZGraphic4::cCullModeState;
using nGZGraphic4::cDepthTestFunction;
using nGZGraphic4::cFillModeState;
using nGZGraphic4::cFogState;
using nGZGraphic4::cIDeviceState;
using nGZGraphic4::cStencilFunctionState;
using nGZGraphic4::cStencilOperationState;
using nGZGraphic4::cStencilState;

// The states' ids (the device's command table).
constexpr uint8_t kCullModeId = 4, kFillModeId = 5, kFogId = 8, kDepthTestFunctionId = 0x15, kStencilId = 0x16,
                  kStencilFunctionId = 0x17, kStencilOperationId = 0x18, kColorScalarId = 0x1a;
// Depth and stencil test functions (D3DCMPFUNC less one), and a stencil operation (D3DSTENCILOP less one).
constexpr uint8_t kCompareNever = 0, kCompareAlways = 7, kStencilKeep = 0, kStencilReplace = 2;
// The fog's linear mode (D3DFOG_LINEAR).
constexpr uint8_t kFogLinear = 3;

constexpr const char kControllersFile[] =
    "C:\\dev\\sims2remaster\\DL\\GZFrame\\SceneDB\\GZSceneGraph\\source\\GZSceneGraphShaderControllers.cpp";

// A report line in the "Shader validation" group at level 4 (as cApplyRenderTarget's).
void Say(uint32_t line, const char *text)
{
    cRZStd log(8, kControllersFile, line);
    cRZStd *const report = &log;
    report->Report("Shader validation", 4, text);
}

cIDeviceState *StateOf(nGZGraphic4::cIDeviceEnum *caps)
{
    return static_cast<nGZGraphic4::cIDeviceDX *>(caps->GetDevice())->GetState();
}

// Nibble n of the key's words: the end of light type n's run in the item's light table (its start is nibble n - 1).
uint32_t Nibble(const uint32_t *key, uint32_t n) { return key[n >> 3] >> ((n & 7) << 2) & 0xf; }

// The holder of the item's index-th light of the type: a pointer to the light, null for none.
// ORIGINAL-BUG: an ambient light (type 0) would take its start from the nibble before the first and read far off; the
// scripts can name it (-lightRadiance ambient).
template <class Light> Light *const *LightHolder(const ShaderFrame *item, uint32_t type, uint32_t index)
{
    const void *const holder = item->mModulators[index + Nibble(&item->mModulatorRange, type - 1)];
    return static_cast<Light *const *>(holder);
}

cIViewerRefNodeBase *ViewerOf(const cGeometryRenderContext *ctx) { return reinterpret_cast<const Pass *>(ctx)->mViewer; }

cIBoundedNode *NodeOf(const ShaderFrame *item) { return reinterpret_cast<const NodeRecord *>(item->mNodeRecord)->mNode; }

cDepthTestFunction DepthFunction(int32_t function)
{
    auto command = nGZGraphic4::cStateHeader::Make<cDepthTestFunction>(kDepthTestFunctionId);
    command.mFunction = static_cast<uint8_t>(function);
    return command;
}

cStencilState StencilOn()
{
    auto command = nGZGraphic4::cStateHeader::Make<cStencilState>(kStencilId);
    command.mEnabled = 1;
    command.mWriteMask = 0xffffffff;
    return command;
}

cStencilFunctionState StencilAlways(uint32_t reference)
{
    auto command = nGZGraphic4::cStateHeader::Make<cStencilFunctionState>(kStencilFunctionId);
    command.mFunction = kCompareAlways;
    command.mReference = reference;
    command.mMask = 0xffffffff;
    return command;
}

cStencilOperationState StencilReplace()
{
    auto command = nGZGraphic4::cStateHeader::Make<cStencilOperationState>(kStencilOperationId);
    command.mFailOp = kStencilKeep;
    command.mDepthFailOp = kStencilKeep;
    command.mPassOp = kStencilReplace;
    return command;
}

// Linear, range-based vertex fog. cFogState's names for the last three words are tentative and disagree with what is
// stored here (+0x18 always 1, +0x1c the near distance, +0x20 the far one): they look to be density, start and end.
cFogState LinearFog(const nGZGraphic4::Float3 &color, float nearDistance, float farDistance)
{
    auto command = nGZGraphic4::cStateHeader::Make<cFogState>(kFogId);
    command.mEnabled = 1;
    command.mRangeFog = 1;
    command.mTableFog = 0;
    command.mMode = kFogLinear;
    command.mColor = color;
    command.mStart = 1.0f;
    command.mEnd = nearDistance;
    command.mDensity = farDistance;
    return command;
}

// The fog the device is asked about and starts from: white, from 1 to 10.
cFogState DefaultFog() { return LinearFog({1.0f, 1.0f, 1.0f}, 1.0f, 10.0f); }

// What cILinearFogLight::GetNearFar points at: the distances, then the light's colour.
struct FogLightParams {
    float mNear, mFar;
    nGZGraphic4::Float3 mColor;
};
static_assert(sizeof(FogLightParams) == 0x14);

// A colour channel as a byte: the low mantissa bits of the float plus 1.5 * 2^15 (its nearest integer), clamped.
uint32_t ColorByte(float channel)
{
    const uint32_t bits = std::bit_cast<uint32_t>(channel + 49152.0f);
    return static_cast<uint32_t>(std::clamp(static_cast<int32_t>(bits - 0x47400000u), 0, 255));
}

// The hash two of the parts share (0x3a5770, folded with nTSSG::cApplyUserLightState's).
uint32_t HashPair(uint32_t first, uint32_t second)
{
    const uint32_t mixed = ShaderHashMix(first);
    return ShaderHashCombine(ShaderHashMix(second), mixed);
}
} // namespace

// ---- cApplyColorScalarRadiance ----

// The compiler makes the constructor (0xabd750) and the destructor (0xabe1f0).
cIGZUnknown *__cdecl cApplyColorScalarRadiance::Create() { return new cApplyColorScalarRadiance; }

uint32_t cApplyColorScalarRadiance::GetDynamicStateFlags() { return mLightType != kNoLightType ? 1 : 0; }

void cApplyColorScalarRadiance::Apply(cGeometryRenderContext *ctx, ShaderFrame *item)
{
    cIStandardLight *const *const holder = LightHolder<cIStandardLight>(item, mLightType, mIndex);
    if (!holder) return;
    float radiance[8];
    (*holder)->GetParams(radiance, item);
    auto command = nGZGraphic4::cStateHeader::Make<cColorScalarState>(kColorScalarId);
    command.mColor = ColorByte(radiance[0] * mScale[0]) << 16 | ColorByte(radiance[1] * mScale[1]) << 8 |
                     ColorByte(radiance[2] * mScale[2]);
    ctx->mState->ApplyStateCommand(&command);
}

void cApplyColorScalarRadiance::SetLightRadiance(int32_t lightType, uint32_t index, const float *scale)
{
    mLightType = lightType;
    mIndex = index;
    std::copy_n(scale, 3, mScale);
}

uint32_t cApplyColorScalarRadiance::HashParams()
{
    return cMaterialManager::VariantHash::Mix(mLightType, mIndex, JenkinsHash(mScale, sizeof mScale, 0));
}

bool cApplyColorScalarRadiance::EqualParams(cIApplyColorScalarRadiance *other)
{
    const auto *const same = static_cast<const cApplyColorScalarRadiance *>(other);
    return mLightType == same->mLightType && mIndex == same->mIndex &&
           nGZCompGeom::NearlyEqual(mScale[0], same->mScale[0]) &&
           nGZCompGeom::NearlyEqual(mScale[1], same->mScale[1]) && nGZCompGeom::NearlyEqual(mScale[2], same->mScale[2]);
}

// ---- cApplyForceDepthTestFailCondition ----

// The compiler makes the constructor (0xabd7b0) and the destructor (0xabe210).
cIGZUnknown *__cdecl cApplyForceDepthTestFailCondition::Create() { return new cApplyForceDepthTestFailCondition; }

bool cApplyForceDepthTestFailCondition::Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware,
                                             bool report)
{
    cIDeviceState *const state = StateOf(caps);
    if (mCondition == kNotViewersBound) {
        const auto fail = DepthFunction(kCompareNever);
        bool supported = state->ValidateCommand(&fail, hardware, report);
        if (mElse != kNoElse) {
            const auto otherwise = DepthFunction(mElse);
            if (!state->ValidateCommand(&otherwise, hardware, report)) supported = false;
        }
        if (!supported) {
            if (report) Say(2165, "...failed -- unsupported depth test function state object\n");
            return false;
        }
    }
    return cShaderControllerT::Init(caps, key, hardware, report);
}

void cApplyForceDepthTestFailCondition::Apply(cGeometryRenderContext *ctx, ShaderFrame *item)
{
    if (mCondition != kNotViewersBound) return;
    cIBoundedNode *const node = NodeOf(item);
    cIViewerRefNodeBase *const viewer = ViewerOf(ctx);
    if (!viewer || !node) return;
    const bool fail = viewer->GetBound() != node;
    if (!fail && mElse == kNoElse) return;
    const auto command = DepthFunction(fail ? kCompareNever : mElse);
    ctx->mState->ApplyStateCommand(&command);
}

uint32_t cApplyForceDepthTestFailCondition::HashParams() { return HashPair(mCondition, mElse); }

bool cApplyForceDepthTestFailCondition::EqualParams(cIApplyForceDepthTestFailCondition *other)
{
    const auto *const same = static_cast<const cApplyForceDepthTestFailCondition *>(other);
    return mCondition == same->mCondition && mElse == same->mElse;
}

// ---- cApplyNonStandardLightState ----

// The compiler makes the constructor (0xabd7e0) and the destructor (0xabe220).
cIGZUnknown *__cdecl cApplyNonStandardLightState::Create() { return new cApplyNonStandardLightState; }

bool cApplyNonStandardLightState::Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key, bool hardware, bool report)
{
    cIDeviceState *const state = StateOf(caps);
    switch (mLightType) {
    case cILight::kEnvironmentCube:
        if (report) Say(2678, "...failed -- not implemented yet\n");
        return false;
    case cILight::kLinearFog: {
        const cFogState fog = DefaultFog();
        if (!state->ValidateCommand(&fog, hardware, report)) return false;
        break;
    }
    case cILight::kDrawState:
        break;
    default:
        if (report) Say(2683, "...failed -- unsupported light type\n");
        return false;
    }
    const uint32_t count = Nibble(key->w, mLightType) - Nibble(key->w, mLightType - 1);
    if (mIndex >= count) {
        if (report) Say(2691, "...failed -- out of range light index\n");
        return false;
    }
    return cShaderControllerT::Init(caps, key, hardware, report);
}

void cApplyNonStandardLightState::Apply(cGeometryRenderContext *ctx, ShaderFrame *item)
{
    if (mLightType == cILight::kLinearFog) {
        cILinearFogLight *const light = *LightHolder<cILinearFogLight>(item, mLightType, mIndex);
        const auto *const params = reinterpret_cast<const FogLightParams *>(light->GetNearFar());
        const cFogState fog = LinearFog(params->mColor, params->mNear, params->mFar);
        ctx->mState->ApplyStateCommand(&fog);
    } else if (mLightType == cILight::kDrawState) {
        const uint8_t *const flags = (*LightHolder<cIDrawStateLight>(item, mLightType, mIndex))->GetFlags();
        auto cull = nGZGraphic4::cStateHeader::Make<cCullModeState>(kCullModeId);
        cull.mMode = flags[0];
        ctx->mState->ApplyStateCommand(&cull);
        auto fill = nGZGraphic4::cStateHeader::Make<cFillModeState>(kFillModeId);
        fill.mMode = flags[1];
        ctx->mState->ApplyStateCommand(&fill);
    }
}

void cApplyNonStandardLightState::PrepareDevice(cIDeviceState *state, const ShaderKey *)
{
    if (mLightType != cILight::kLinearFog) return;
    const cFogState fog = DefaultFog();
    state->ApplyStateCommand(&fog);
}

void cApplyNonStandardLightState::SetLightState(int32_t lightType, uint32_t index)
{
    mLightType = lightType;
    mIndex = index;
}

uint32_t cApplyNonStandardLightState::HashParams() { return HashPair(mLightType, mIndex); }

bool cApplyNonStandardLightState::EqualParams(cIApplyNonStandardLightState *other)
{
    const auto *const same = static_cast<const cApplyNonStandardLightState *>(other);
    return mLightType == same->mLightType && mIndex == same->mIndex;
}

// ---- cApplyStencilStateForOverlappingReflections ----

// The compiler makes the constructor (0xabd950) and the destructor (0xabe2b0).
cIGZUnknown *__cdecl cApplyStencilStateForOverlappingReflections::Create()
{
    return new cApplyStencilStateForOverlappingReflections;
}

bool cApplyStencilStateForOverlappingReflections::Init(nGZGraphic4::cIDeviceEnum *caps, const ShaderKey *key,
                                                       bool hardware, bool report)
{
    cIDeviceState *const state = StateOf(caps);
    const auto on = StencilOn();
    const auto mark = StencilAlways(1), clear = StencilAlways(0);
    const auto replace = StencilReplace();
    // Each is tried, so that the device reports every state it lacks.
    bool supported = true;
    for (const nGZGraphic4::cStateHeader *command : {static_cast<const nGZGraphic4::cStateHeader *>(&on),
                                                     static_cast<const nGZGraphic4::cStateHeader *>(&mark),
                                                     static_cast<const nGZGraphic4::cStateHeader *>(&clear),
                                                     static_cast<const nGZGraphic4::cStateHeader *>(&replace)}) {
        if (!state->ValidateCommand(command, hardware, report)) supported = false;
    }
    return supported && cShaderControllerT::Init(caps, key, hardware, report);
}

void cApplyStencilStateForOverlappingReflections::Apply(cGeometryRenderContext *ctx, ShaderFrame *item)
{
    cIBoundedNode *const node = NodeOf(item);
    cIViewerRefNodeBase *const viewer = ViewerOf(ctx);
    if (!viewer || !node) return;
    const auto on = StencilOn();
    ctx->mState->ApplyStateCommand(&on);
    const auto function = StencilAlways(viewer->GetBound() == node ? 1 : 0);
    ctx->mState->ApplyStateCommand(&function);
    const auto replace = StencilReplace();
    ctx->mState->ApplyStateCommand(&replace);
}

// ---- cShaderControllerNotify ----

cIGZUnknown *__cdecl cShaderControllerNotify::Create() { return new cShaderControllerNotify; }

cShaderControllerNotify::cShaderControllerNotify()
    : mMessageServer(static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()))
{
}

cShaderControllerNotify::~cShaderControllerNotify() noexcept = default;

uint32_t cShaderControllerNotify::GetDynamicStateFlags() { return mText.Get() ? 1 : 0; }

void cShaderControllerNotify::Apply(cGeometryRenderContext *, ShaderFrame *)
{
    cRZAutoRefCount<cIGZMessage2Standard> message;
    mMessageServer->CreateMessage(cGZMessageServer2::kStandardMessageClsid, cIGZMessage2Standard::kIid,
                                  message.AsPPVoid()); // no check in the original
    message->SetType(nTSSG::cVideoBroadcastManager::kTimerMessage);
    message->SetString(mText.Get());
    mMessageServer->MessagePost(message.Get(), false);
}

void cShaderControllerNotify::SetNotifyString(const char *text) { mText = new cRZString(text); }

uint32_t cShaderControllerNotify::HashParams()
{
    if (!mText.Get() || mText->Strlen() == 0) return 0;
    const uint32_t length = mText->Strlen();
    return JenkinsHash(mText->ToChar(), length, 0);
}

bool cShaderControllerNotify::EqualParams(cIShaderControllerNotify *other)
{
    cIGZString *const theirs = static_cast<cShaderControllerNotify *>(other)->mText.Get();
    if (!mText.Get()) return theirs == nullptr;
    return theirs != nullptr && mText->IsEqual(*theirs, true);
}

} // namespace nGZSceneGraph
