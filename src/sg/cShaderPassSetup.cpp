// ShaderPass::Setup (0xaa53e0) and the part-vector hash (0xaa4fe0): a pass made from its cShaderInit descriptor. See
// src/sg/cShader.h. The calls follow the original's order and count (the tests compare the call streams): the managers are
// fetched again for each use, the name pools' counts are asked again on every turn, and counted pointers are taken and
// given back in the original's order.
#include "sg/cShader.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cStateBlockDX.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexFormat.h"
#include "misc/UtilitiesE.h"
#include "rz/cRZStd.h"
#include "sg/cGeometryNodeFormats.h"
#include "sg/cMaterialManager.h"
#include "sg/cShaderInit.h"
#include "sg/cStringPool.h"
#include "sg/cTextureImage.h"
#include "sg/cTextureManager.h"
#include "simantics/cTSBehaviorTree.h"

#include <cstdint>

namespace nGZSceneGraph {

using nGZGraphic4::cIDeviceDX;
using nGZGraphic4::cIDeviceEnum;
using nGZGraphic4::cIDeviceState;
using nGZGraphic4::cIShaderProgram;
using nGZGraphic4::cIStateBlock;
using nGZGraphic4::cIVertexDeclarationDX;
using nGZGraphic4::cIVertexDeclarationsManagerDX;
using nGZGraphic4::cIVertexFormat;
using nGZGraphic4::cIVertexFormatsManager;

namespace {

constexpr const char kShaderFile[] = "C:\\dev\\sims2remaster\\DL\\GZFrame\\SceneDB\\GZSceneGraph\\source\\GZSceneGraphShader.cpp";
constexpr const char kGroup[] = "Shader validation";

// A report line in the "Shader validation" group at level 4: a cRZStd for (mode 8, kShaderFile, line), then its Report
// through the table (as the original calls it).
template <class... A> void Say(uint32_t line, const char *format, A... args)
{
    cRZStd log(8, kShaderFile, line);
    cRZStd *const report = &log;
    report->Report(kGroup, 4, format, args...);
}

constexpr uint32_t kIidPartMapper = 0x2ced4fc6;  // what the descriptor's object +0 registers as (the pass's mStrategy)
constexpr uint32_t kIidController = 0x2d2df503;  // what each controller registers as
constexpr uint32_t kMostStreams = 0x10;
constexpr uint32_t kCapHardwareVp = 0;           // device processing caps asked
constexpr uint32_t kCapSoftwareVp = 3;
constexpr uint32_t kGolden = 0x9e3779b1;

cIVertexFormatsManager *Formats() { return static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached()); }
cIVertexDeclarationsManagerDX *Declarations()
{
    return static_cast<cIVertexDeclarationsManagerDX *>(nGZGraphic4::GetVertexDeclarationsManagerCached());
}
cIMaterialManager *Materials() { return static_cast<cIMaterialManager *>(GetCachedQueriedObject()); }

// A counted member set to `value`: nothing when it holds it already; else the new one is counted and stored, then the
// old one released.
template <class T> void CountedAssign(T *&member, T *value)
{
    T *const old = member;
    if (value == old) return;
    if (value) value->AddRef();
    member = value;
    if (old) old->Release();
}

// Release a counted pointer, clearing it before the call.
template <class T> void ReleaseFirst(T *&member)
{
    T *const p = member;
    if (p) {
        member = nullptr;
        p->Release();
    }
}

template <class T> void ReleaseIf(T *p)
{
    if (p) p->Release();
}

bool Holds(const ShaderPartVec &vec, const cIShaderComponent *p)
{
    for (cIShaderComponent *const *it = vec.mBegin; it != vec.mEnd; ++it)
        if (*it == p) return true;
    return false;
}

// The hardware flag as the callees' bool parameter. The pass stores the program's or the device's byte as it is and
// the original passes it on unchanged; both are 0 / 1 (cShaderProgramInfo::hardware is written from bools and 1 / 0,
// and the enumeration's processing[0] is DevCaps bit 16 or 0).
bool StoredFlag(const uint8_t &flag) { return flag != 0; }

int32_t Streams(cIVertexFormat *format) { return static_cast<int32_t>(format->GetStreamCount()); }

template <class T> uint32_t Scaled(const T *p)
{
    // Pointer address genuinely hashed as a 32-bit key (shifted + golden-ratio mixed).
    const uintptr_t bits = reinterpret_cast<uintptr_t>(p);
    return static_cast<uint32_t>(bits >> 2) * kGolden;
}

} // namespace

uint32_t __stdcall ShaderPartVecHash(const ShaderPartVec *vec)
{
    uint32_t h = 0;
    for (cIShaderComponent *const *it = vec->mBegin; it != vec->mEnd; ++it) {
        const uint32_t scaled = Scaled(*it);
        const uint32_t high = ShaderHashMix(h);
        h = ShaderHashCombine(ShaderHashMix(scaled), high);
    }
    return h;
}

// 0xaa53e0
bool ShaderPass::Setup(cIDeviceDX *device, uint32_t index, const ShaderInitData *init, const ShaderKey *key, bool report)
{
    cIDeviceState *const state = static_cast<cIDeviceState *>(device->GetStateConst());
    cIDeviceEnum *const caps = static_cast<cIDeviceEnum *>(device->GetDeviceEnumConst());
    const ShaderDescriptor *const desc = init->mDescs.mBegin + index;

    mHardware = desc->mUseGeomVertexData;
    mModifiedEachFrame = desc->mModifiedEachFrame;
    mRenderEachFrame = desc->mRenderEachFrame;
    mClipAlways = desc->mClipAlways;
    CountedAssign(mPreprocessProgram, As<cIShaderProgram>(desc->mPreprocessProgram));
    mLayer = init->mAttribute;
    CountedAssign(mVertexProgram, As<cIShaderProgram>(desc->mVertexProgram));
    CountedAssign(mPixelProgram, As<cIShaderProgram>(desc->mPixelProgram));
    if (desc->mPartMapper) {
        cIMaterialManager *const materials = Materials();
        ReleaseFirst(mStrategy);
        void *raw = nullptr;
        materials->Register(As<cIGZUnknown>(desc->mPartMapper), kIidPartMapper, &raw);
        mStrategy = static_cast<cIShaderPreRenderStrategy *>(raw);
    }
    // A single descriptor without a preprocess program clears mAlwaysApplyStateBlock.
    if (init->mDescs.mEnd - init->mDescs.mBegin == 1 && !mPreprocessProgram)
        mAlwaysApplyStateBlock = 0;
    if (mPreprocessProgram)
        mHardware = 0;
    else if (index == 0 || mStrategy)
        mHardware = 1;

    ShaderKey mapped;
    if (mStrategy) {
        ShaderKey scratch;
        mapped = *mStrategy->MapKey(&scratch, key);
    } else {
        mapped = *key;
    }

    const uint8_t hardware = mVertexProgram ? mVertexProgram->GetInfo()->hardware : caps->HasProcessingCap(kCapHardwareVp);
    mHardwareVertexProcessing = hardware;
    if (hardware && !(mapped.w[2] & 1)) {
        if (report) Say(0x72, "...failed due to missing hw vp support at pass %d\n", index);
        return false;
    }
    if ((((mapped.w[2] >> 2) | (mapped.w[2] >> 1)) & 1) && mHardware) mWholeVertexFormat = 1;
    mApply = ApplyFor((mPreprocessProgram ? 1u : 0u) | (mHardware ? 2u : 0u) | (mStrategy ? 4u : 0u));

    cIVertexFormat *const format = Formats()->GetFormat((mapped.w[2] >> 4) & 0x7f);
    if (Streams(format) > static_cast<int32_t>(kMostStreams)) {
        if (report) Say(0xa2, "...failed due to too many components in vertex format at pass %d\n", index);
        return false;
    }
    {
        cIVertexDeclarationsManagerDX *const declarations = Declarations();
        ReleaseFirst(mDeclaration);
        if (!declarations->GetDeclaration(device, format, &mDeclaration)) {
            if (report)
                Say(0xa7, "...failed to create vertex declaration for the preprocess vertex program at pass %d\n", index);
            return false;
        }
    }

    // From here every exit gives the stream format back.
    cIVertexFormat *stream = format;
    stream->AddRef();
    const bool ok = [&]() -> bool {
        if (!mWholeVertexFormat) {
            ReleaseFirst(stream);
            MakeStreamVertexFormat(&stream, format, 0, 0);
        }
        if (mHardwareVertexProcessing) {
            cIVertexFormat *deviceFormat = nullptr;
            bool made = false;
            if (!MakeDeviceVertexFormat(&deviceFormat, device, stream)) {
                if (report) Say(0xb5, "...failed to create hw vertex format for at pass %d\n", index);
            } else if (Streams(deviceFormat) > static_cast<int32_t>(kMostStreams)) {
                if (report) Say(0xba, "...failed due to too many components in hw vertex format at pass %d\n", index);
            } else {
                cIVertexDeclarationsManagerDX *const declarations = Declarations();
                ReleaseFirst(mHardwareDeclaration);
                if (declarations->GetDeclaration(device, deviceFormat, &mHardwareDeclaration))
                    made = true;
                else if (report)
                    Say(0xbf, "...failed to create hw vertex declaration at pass %d\n", index);
            }
            ReleaseIf(deviceFormat);
            if (!made) return false;
        } else {
            cIVertexDeclarationsManagerDX *const declarations = Declarations();
            ReleaseFirst(mHardwareDeclaration);
            if (!declarations->GetDeclaration(device, stream, &mHardwareDeclaration)) {
                if (report) Say(0xc6, "...failed to create vertex declaration at pass %d\n", index);
                return false;
            }
        }

        // A preprocess program needs its output format, and is the only thing that may have parts of the first kind.
        cIVertexFormat *const output = As<cIVertexFormat>(desc->mOutputFormat);
        if (mPreprocessProgram ? !output : output != nullptr) {
            if (report) Say(0xcf, "...failed due to missing preprocess vertex program or output vertex format at pass %d\n", index);
            return false;
        }
        if (!mPreprocessProgram && desc->mPartsA.mBegin != desc->mPartsA.mEnd) {
            if (report) Say(0xd5, "...failed due to missing preprocess vertex program at pass %d\n", index);
            return false;
        }
        if (mPreprocessProgram && !caps->HasProcessingCap(kCapSoftwareVp)) {
            if (report) Say(0xdb, "...failed, preprocess vertex program requires device SW VP support at pass %d\n", index);
            return false;
        }
        if (mPreprocessProgram && !mPreprocessProgram->IsCreated()) {
            if (report) Say(0xe1, "...failed to initialize preprocess vertex program at pass %d\n", index);
            return false;
        }
        if (mVertexProgram && !mVertexProgram->IsCreated()) {
            if (report) Say(0xe7, "...failed to initialize vertex program at pass %d\n", index);
            return false;
        }
        if (mPixelProgram && !mPixelProgram->IsCreated()) {
            if (report) Say(0xed, "...failed to initialize pixel program at pass %d\n", index);
            return false;
        }
        for (uint32_t i = 0; i < init->mNames.Count(); ++i)
            if (!state->ValidateCommand(init->mNames.CommandAt(i), StoredFlag(mHardwareVertexProcessing), report))
                return false;
        for (uint32_t i = 0; i < desc->mNames.Count(); ++i)
            if (!state->ValidateCommand(desc->mNames.CommandAt(i), StoredFlag(mHardwareVertexProcessing), report))
                return false;

        if (output) {
            cIVertexFormat *outputFormat = output;
            outputFormat->AddRef();
            const bool made = [&]() -> bool {
                if (mHardwareVertexProcessing) {
                    ReleaseFirst(outputFormat);
                    if (!MakeDeviceVertexFormat(&outputFormat, device, output)) {
                        if (report) Say(0x10d, "...failed to create hw vertex format for preprocess vertex program at pass %d\n", index);
                        return false;
                    }
                    if (Streams(outputFormat) > static_cast<int32_t>(kMostStreams)) {
                        if (report)
                            Say(0x112, "...failed due to too many components in preprocess output vertex format at pass %d\n", index);
                        return false;
                    }
                }
                cIVertexDeclarationsManagerDX *const declarations = Declarations();
                ReleaseFirst(mPreprocessDeclaration);
                if (declarations->GetDeclaration(device, outputFormat, &mPreprocessDeclaration)) return true;
                if (report) Say(0x118, "...failed to create preprocess output vertex declaration at pass %d\n", index);
                return false;
            }();
            ReleaseIf(outputFormat);
            if (!made) return false;
        }

        // The preprocess program's controllers: static state only (flags exactly 1), kept in mPreprocessControllers.
        for (cIShaderObject *const *it = desc->mPartsA.mBegin; it != desc->mPartsA.mEnd; ++it) {
            cIShaderComponent *const controller = As<cIShaderComponent>(*it);
            if (!controller->Init(caps, &mapped, false, report)) {
                if (report) Say(0x122, "...failed on cIShaderController::InitDeviceResourcesAndValidate() at pass %d\n", index);
                return false;
            }
            if (controller->GetDynamicStateFlags() != 1) {
                if (report)
                    Say(0x12a,
                            "...failed due to illegal shader controller dynamic state flags for preprocess vertex program at pass %d\n",
                            index);
                return false;
            }
            void *raw = nullptr;
            cIMaterialManager *const materials = Materials();
            materials->Register(As<cIGZUnknown>(*it), kIidController, &raw);
            cIShaderComponent *registered = static_cast<cIShaderComponent *>(raw);
            cIShaderComponent *copy = registered;
            if (copy) copy->AddRef();
            mPreprocessControllers.PushBack(&copy);
            ReleaseIf(copy);
            ReleaseIf(registered);
        }

        // The init's controllers, then the descriptor's: the dynamic ones (any flag) once each in mDynamicControllers (bit 1 also in mEndStateControllers),
        // every one in mControllers.
        const ObjectVec *const lists[2] = {&init->mObjects, &desc->mPartsB};
        const uint32_t failLines[2] = {0x138, 0x156};
        const uint32_t duplicateLines[2] = {0x144, 0x162};
        for (uint32_t l = 0; l < 2; ++l) {
            for (cIShaderObject *const *it = lists[l]->mBegin; it != lists[l]->mEnd; ++it) {
                if (!As<cIShaderComponent>(*it)->Init(caps, &mapped, StoredFlag(mHardwareVertexProcessing), report)) {
                    if (report)
                        Say(failLines[l], "...failed on cIShaderController::InitDeviceResourcesAndValidate() at pass %d\n", index);
                    return false;
                }
                void *raw = nullptr;
                cIMaterialManager *const materials = Materials();
                materials->Register(As<cIGZUnknown>(*it), kIidController, &raw);
                cIShaderComponent *registered = static_cast<cIShaderComponent *>(raw);
                const uint32_t flags = registered->GetDynamicStateFlags();
                if (flags) {
                    if (Holds(mDynamicControllers, registered)) {
                        if (report) Say(duplicateLines[l], "...failed due to duplicate dynamic shader controller at pass %d\n", index);
                        ReleaseIf(registered);
                        return false;
                    }
                    mDynamicControllers.PushBack(&registered);
                    if (flags & 2) mEndStateControllers.PushBack(&registered);
                }
                cIShaderComponent *copy = registered;
                if (copy) copy->AddRef();
                mControllers.PushBack(&copy);
                ReleaseIf(copy);
                ReleaseIf(registered);
            }
        }

        for (uint32_t i = 0; i < 16; ++i) {
            cTextureHandle *const handle = cTextureHandle::At(&mHandles[i]);
            handle->Assign(cTextureHandle::At(&desc->mTextures[i].mHandle));
            cITexture *const texture = static_cast<cITexture *>(handle->Get());
            if (!texture) continue;
            texture->Restore();
            if (texture->IsCreated()) continue;
            if (report) {
                cITextureManager *const textures = TextureManager();
                const TextureInfo info = textures->GetInfo(mHandles[i]);
                Say(0x17d, "...failed to initialize device resources for texture '%s'\n", info.name);
            }
            return false;
        }

        // Record the pass's state into a state block.
        state->Reset(1);
        state->SetVertexShader(mVertexProgram);
        state->SetPixelShader(mPixelProgram);
        for (uint32_t i = 0; i < init->mNames.Count(); ++i) state->ApplyStateCommand(init->mNames.CommandAt(i));
        for (uint32_t i = 0; i < desc->mNames.Count(); ++i) state->ApplyStateCommand(desc->mNames.CommandAt(i));
        for (uint32_t i = 0; i < 16; ++i) {
            cITexture *const texture = static_cast<cITexture *>(cTextureHandle::At(&mHandles[i])->Get());
            state->SetTexture(i, texture ? texture->GetDeviceTexture(desc->mTextures[i].mValue) : nullptr);
        }
        for (cIShaderComponent **it = mControllers.mBegin; it != mControllers.mEnd; ++it) (*it)->RecordState(state, &mapped);
        ReleaseFirst(mStateBlock);
        state->CreateStateBlock(1, &mStateBlock);
        if (!mStateBlock || !mStateBlock->IsCreated()) {
            if (report) Say(0x1ac, "...failed to create state block at pass %d\n", index);
            return false;
        }

        uint32_t bits = mAlwaysApplyStateBlock;
        for (uint8_t b : {mHardware, mHardwareVertexProcessing, mWholeVertexFormat, mModifiedEachFrame, mRenderEachFrame, mClipAlways}) bits = (bits << 1) | b;
        uint32_t h[9];
        h[0] = ShaderHashMix(bits);
        h[1] = Scaled(mStrategy);
        h[2] = Scaled(mPreprocessProgram);
        h[3] = Scaled(mPreprocessDeclaration);
        h[4] = ShaderPartVecHash(&mPreprocessControllers);
        h[5] = Scaled(mStateBlock);
        h[6] = ShaderPartVecHash(&mDynamicControllers);
        h[7] = ShaderPartVecHash(&mEndStateControllers);
        h[8] = ShaderHashMix(mLayer);
        mHash = JenkinsHash(h, sizeof(h), 0);
        return true;
    }();
    ReleaseIf(stream);
    return ok;
}

} // namespace nGZSceneGraph
