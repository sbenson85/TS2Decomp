// nTSSG::cApplyUserLightState (lane 261124l): see cApplyUserLightState.h.
#include "sg/cApplyUserLightState.h"

#include "compgeom/CompGeom.h"
#include "compgeom/Frames.h"
#include "compgeom/Matrix4.h"
#include "compgeom/SeparatingAxes.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceStateDX.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGShaderAttributes.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "sg/nTSSGLights.h"

#include <cstddef>
#include <cstring>

#pragma comment(linker, "/alternatename:_cApplyUserLightState_Constructor=??0cApplyUserLightState@nTSSG@@QAE@II@Z")

extern "C" const int cApplyUserLightState_Anchor = 1;

namespace nTSSG {

namespace {

using nGZGraphic4::cColorScalarState;
using nGZGraphic4::cFFTextureCoordsSourceState;
using nGZGraphic4::cFFTextureMatrixState;
using nGZGraphic4::cFFTextureTransformTypeState;
using nGZGraphic4::cIDeviceState;

constexpr uint8_t kColorScalarId = 0x1a, kCoordsSourceId = 0xe, kTransformTypeId = 0x10, kTextureMatrixId = 0xf;
// The texture coordinates' source on both stages: the camera space position (D3DTSS_TCI_CAMERASPACEPOSITION, index 1).
constexpr uint32_t kCameraSpacePosition = 0x101;
// The texture transform: three coordinates (D3DTTFF_COUNT3), or four projected (D3DTTFF_COUNT4 | D3DTTFF_PROJECTED).
constexpr uint8_t kCount3 = 3, kCount4 = 4;

void Send(cIDeviceState *state, const void *command)
{
    state->ApplyStateCommand(command);
}

// A colour channel as a byte: the float's low mantissa after adding 1.5 * 2^15 (round to nearest), clamped to 0..255.
uint32_t PackComponent(float c)
{
    const float biased = c + 49152.0f;
    int32_t v;
    std::memcpy(&v, &biased, sizeof v);
    v -= 0x47400000;
    return static_cast<uint8_t>((~(v >> 31) & v) | ((255 - v) >> 31));
}

void SendColour(cIDeviceState *state, uint32_t colour)
{
    auto command =
        nGZGraphic4::cStateHeader::Make<cColorScalarState>(kColorScalarId);
    command.mColor = colour;
    Send(state, &command);
}

// Both stages' coordinates from the camera space position, both stages' transform `count` (projected with four).
void SendProjection(cIDeviceState *state, uint8_t count)
{
    for (uint32_t stage = 0; stage < 2; ++stage) {
        auto source = nGZGraphic4::cStateHeader::Make<cFFTextureCoordsSourceState>(kCoordsSourceId);
        source.mStage = stage;
        source.mSource = kCameraSpacePosition;
        Send(state, &source);
    }
    for (uint32_t stage = 0; stage < 2; ++stage) {
        // The original stores a 16-bit value at +0xc and leaves +0xe..+0xf as its stack had them; ours are zero.
        auto type = nGZGraphic4::cStateHeader::Make<cFFTextureTransformTypeState>(kTransformTypeId);
        type.mStage = stage;
        type.mCount = count;
        type.mProjected = count == kCount4 ? 1 : 0;
        Send(state, &type);
    }
}

void SendMatrix(cIDeviceState *state, uint32_t stage, const float *matrix)
{
    auto command =
        nGZGraphic4::cStateHeader::Make<cFFTextureMatrixState>(kTextureMatrixId);
    command.mStage = stage;
    std::memcpy(command.mRows, matrix, sizeof command.mRows);
    Send(state, &command);
}

// The nibble n of the key words (n >> 3 the word): the end of light type n's run in the item's light table.
uint32_t Nibble(const uint32_t *key, uint32_t n) { return key[n >> 3] >> ((n & 7) << 2) & 0xf; }

// The fields of the game's light classes that are not ours yet, at their offsets from the light (the holder's word
// is the light's cILight face, +0x2c; a null face counts as a light at 0, as the original's adjustment does).
// nTSSG::cUserLight (types 7 and 9): its state command and whether it has one.
struct UserLightFields {
    uint8_t before[0x50];
    uint8_t mHasCommand;  // +0x50
    uint8_t pad[3];
    uint8_t mCommand[4]; // +0x54: a render state command (its size in its header)
};
// nTSSG::cProjectiveTextureLight (type 10, 0xe4 bytes): its texture and the two stages' matrices.
struct ProjectiveLightFields {
    uint8_t before[0x4c];
    nGZSceneGraph::cTextureHandle mTexture; // +0x4c
    float mStage0[16];                      // +0x50
    float mStage1[16];                      // +0x90
    bool mFourCoordinates;                  // +0xd0: the transform's four projected coordinates, else three
};
static_assert(offsetof(UserLightFields, mCommand) == 0x54);
static_assert(offsetof(ProjectiveLightFields, mStage1) == 0x90);
static_assert(offsetof(ProjectiveLightFields, mFourCoordinates) == 0xd0);

constexpr uintptr_t kLightFace = 0x2c; // cILight's offset in the light classes (cLightT<cILight>)
template <class Fields> const Fields *FieldsOf(const nGZSceneGraph::cILight *face)
{
    const uintptr_t at = reinterpret_cast<uintptr_t>(face);
    return reinterpret_cast<const Fields *>(at ? at - kLightFace : 0);
}

// The item's node (its +0x2c's first word): the drawn node, asked for its world transform.
nGZSceneGraph::cICompositionTreeNode *NodeOf(const nGZSceneGraph::ShaderFrame *item)
{
    return reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(*item->mNodeRecord);
}

nGZSceneGraph::cITexture *TextureOf(const nGZSceneGraph::cTextureHandle &handle)
{
    return static_cast<nGZSceneGraph::cITexture *>(handle.Get());
}

} // namespace

cApplyUserLightState::cApplyUserLightState(uint32_t kind, uint32_t index) : mKind(kind), mIndex(index) {}

bool cApplyUserLightState::Init(nGZGraphic4::cIDeviceEnum *caps, const nGZSceneGraph::ShaderKey *key, bool hardware, bool report)
{
    if (mKind < kUserLight || mKind > kLastKind) return false;
    const uint32_t *const words = key->w;
    if (!(mIndex < Nibble(words, mKind) - Nibble(words, mKind - 1))) return false;
    return cShaderControllerT<cIApplyUserLightState>::Init(caps, key, hardware, report);
}

uint32_t cApplyUserLightState::HashParams()
{
    const uint32_t kind = nGZSceneGraph::ShaderHashMix(mKind);
    return nGZSceneGraph::ShaderHashCombine(nGZSceneGraph::ShaderHashMix(mIndex), kind);
}

bool cApplyUserLightState::EqualParams(cIApplyUserLightState *otherArg)
{
    const auto *const other = static_cast<const cApplyUserLightState *>(otherArg);
    return mKind == other->mKind && mIndex == other->mIndex;
}

void cApplyUserLightState::Apply(nGZSceneGraph::cGeometryRenderContext *ctx, nGZSceneGraph::ShaderFrame *item)
{
    cIDeviceState *const state = ctx->mState;
    // The holder of the mIndex-th light of the kind: its run starts at the key's nibble mKind - 1.
    const auto *const holders = reinterpret_cast<nGZSceneGraph::cILight *const *const *>(item->mModulators);
    nGZSceneGraph::cILight *const face = *holders[mIndex + Nibble(&item->mModulatorRange, mKind - 1)];

    switch (mKind) {
    case kUserLight:
    case kUserLight9: {
        const auto *const light = FieldsOf<UserLightFields>(face);
        if (light->mHasCommand) Send(state, light->mCommand);
        break;
    }
    case kShadeLight: {
        const float *const v = static_cast<const cShadeLight *>(face)->mValues;
        SendColour(state, PackComponent(v[0]) << 24 | PackComponent(v[1]) << 16 | PackComponent(v[2]) << 8 |
                              PackComponent(v[3]));
        break;
    }
    case kProjectiveLight: {
        const auto *const light = FieldsOf<ProjectiveLightFields>(face);
        state->SetTexture(0, reinterpret_cast<cIGZUnknown *>(TextureOf(light->mTexture)->GetDeviceTexture(0)));
        SendProjection(state, light->mFourCoordinates ? kCount4 : kCount3);

        // The texture space: the item's frame inverted, followed by the node's world transform.
        nGZCompGeom::FramePlacement frame;
        std::memcpy(&frame, item->mTransform, sizeof frame);
        frame.Invert();
        const nGZSceneGraph::cRigidTransform world = NodeOf(item)->GetWorldTransform();
        frame.ComposeRigid(reinterpret_cast<const nGZCompGeom::RigidTransform3 *>(&world));

        float space[16], matrix[16];
        nGZCompGeom::Matrix4Multiply(matrix, nGZCompGeom::AsFrame(frame).ToMatrix4(space), light->mStage0);
        SendMatrix(state, 0, matrix);
        nGZCompGeom::Matrix4Multiply(matrix, nGZCompGeom::AsFrame(frame).ToMatrix4(space), light->mStage1);
        SendMatrix(state, 1, matrix);
        break;
    }
    case kTerrainShadeLight: {
        cIGZUnknown *const manager = static_cast<const cTerrainShadeLight *>(face)->mManager;
        float ambient[3] = {0.0f, 0.0f, 0.0f};
        const nGZSceneGraph::cRigidTransform world = NodeOf(item)->GetWorldTransform();
        // the ambient image at the node's x, y
        if (!As<nTSSG::cILightingManagerAmbient>(manager)->AmbientImageAt(world.Translation(), ambient)) break;
        SendColour(state, 0xffu << 24 | PackComponent(ambient[0]) << 16 | PackComponent(ambient[1]) << 8 |
                              PackComponent(ambient[2]));
        break;
    }
    default:
        break;
    }
}

void cApplyUserLightState::PrepareDevice(nGZGraphic4::cIDeviceState *state, const nGZSceneGraph::ShaderKey *)
{
    if (mKind != kProjectiveLight) return;
    const nGZSceneGraph::cTextureHandle white("DefaultWhiteA1Texture");
    TextureOf(white)->Restore();
    state->SetTexture(0, reinterpret_cast<cIGZUnknown *>(TextureOf(white)->GetDeviceTexture(0)));
    SendProjection(state, kCount4);

    // A fixed matrix: words 0, 6, 9 and 13 one, word 11 -0.1, the rest zero.
    float matrix[16] = {};
    matrix[0] = 1.0f;
    matrix[6] = 1.0f;
    matrix[9] = 1.0f;
    matrix[11] = -0.1f;
    matrix[13] = 1.0f;
    SendMatrix(state, 0, matrix);
    SendMatrix(state, 1, matrix);
}

} // namespace nTSSG
