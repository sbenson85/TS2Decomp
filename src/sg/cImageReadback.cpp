// nTSSG::cImageReadback (lane 261128b): src/sg/cImageReadback.h.
#include "sg/cImageReadback.h"

#include <bit>
#include <cstring>
#include <new>
#include <utility>

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cShaderProgramsDX.h"
#include "gz/cStateBlockDX.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "misc/UtilitiesC.h" // AffineTransform3
#include "ifaces/cIPixelFormatsManager.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"

namespace nTSSG {

using namespace nGZGraphic4;

namespace {

// The classes and interfaces the director makes the device objects from.
constexpr uint32_t kVertexArrayClass = 0xbbfffce5, kIndexArrayClass = 0x9c043807;
constexpr uint32_t kRenderTargetClass = 0x4dee64d7;
constexpr uint32_t kVertexArrayBytes = 0x370, kIndexArrayBytes = 0x18;
constexpr uint32_t kStateBlockGroups = 3; // CreateStateBlock's groups (and SetBaseStates' Reset)

// The vertex elements: a position (type 2, three floats) and texture coordinates (type 1, two floats).
constexpr uint32_t kPositionUsage = 0x5b830781, kTexCoordUsage = 0xbb8307ab;
constexpr uint32_t kPositionType = 2, kTexCoordType = 1;

// The render state ids (each state's mId).
constexpr uint8_t kRenderTargetsId = 0, kDepthRangeId = 2, kClippingId = 3, kCullModeId = 4, kFFLightingId = 9,
                  kDepthTestId = 0x14, kTextureBlendId = 0x19, kTextureAddressingId = 0x1c, kTextureFilterId = 0x1e;

// Mode 1's pixel shader: four taps (the Y sample and three chroma taps), each dotted with c0, then c1 added and the
// three results moved into the colour channels with c2..c4.
constexpr char kYuvPixelShader[] = "ps_1_1\n"
                                   "def c2,1,0,0,1\n"
                                   "def c3,0,1,0,0\n"
                                   "def c4,0,0,1,0\n"
                                   "tex t0\n"
                                   "tex t1\n"
                                   "tex t2\n"
                                   "tex t3\n"
                                   "dp3 r0,t0,c0\n"
                                   "dp3 r0.rgb,t1,c0\n"
                                   "mad r0,r0,c2,c1\n"
                                   "dp3 r1,t2,c0\n"
                                   "mad r0.rgb,r1.a,c3,r0\n"
                                   "dp3 r1,t3,c0\n"
                                   "mad r0.rgb,r1.a,c4,r0\n";
static_assert(sizeof(kYuvPixelShader) == 0xc5, "the length given to AssembleProgram counts the terminating null");

// The YUV conversion's constants (ITU-R BT.601, studio range) and the float rounding bias (1.5 * 2^23: a sum's low bits
// are the rounded value).
constexpr float kLumaScale = 1.16438f, kRedFromCr = 1.59603f, kGreenFromCr = 0.81297f, kBlueFromCb = 2.01723f,
                kGreenFromCb = 0.39176f;
constexpr float kRoundBias = 12582912.0f;
constexpr uint32_t kRoundBiasBits = 0x4b400000;
constexpr int32_t kChromaBias = 0x8000; // what the chroma entries add to each index

uint32_t Bits(float value) { return std::bit_cast<uint32_t>(value); }

void Apply(cIDeviceState *state, const void *command) { state->ApplyStateCommand(command); }

// The point (filter 0) or linear (1) filtering of a sampler.
void ApplyFilter(cIDeviceState *state, uint32_t sampler, uint8_t filter)
{
    cTextureFilterState command =
        nGZGraphic4::cStateHeader::Make<cTextureFilterState>(kTextureFilterId);
    command.mSampler = sampler;
    command.mMinFilter = filter;
    command.mMagFilter = filter;
    command.mMaxAnisotropy = 1;
    Apply(state, &command);
}

// The device's render targets: `target` alone, no depth target.
void ApplyRenderTarget(cIDeviceState *state, cIGZUnknown *target)
{
    cRenderTargetsState command = nGZGraphic4::cStateHeader::Make<cRenderTargetsState>(kRenderTargetsId);
    command.mTargets.surface[0] = target;
    command.mDepthTarget = nullptr;
    Apply(state, &command);
}

// A whole-surface lock, unlocked (and the surface let go) when it goes out of scope.
struct SurfaceLock {
    cSurfaceLock lock{};

    SurfaceLock() = default;
    SurfaceLock(const SurfaceLock &) = delete;
    SurfaceLock &operator=(const SurfaceLock &) = delete;
    ~SurfaceLock()
    {
        if (lock.surface) {
            lock.surface->Unlock(&lock);
            if (cILockableSurface *const surface = std::exchange(lock.surface, nullptr)) surface->Release();
            lock.bits = nullptr;
            lock.rowBytes = 0;
            lock.pitch = 0;
            lock.rows = 0;
        }
        if (lock.surface) lock.surface->Release();
    }
};


// The director's object of `classId` (answering `iid`) when `slot` holds none.
template <class T> void MakeIfNone(cRZAutoRefCount<T> &slot, uint32_t classId, uint32_t iid)
{
    if (slot) return;
    cIGZCOM *const director = GZCOM();
    director->GetClassObject(classId, iid, slot.AsPPVoid());
}

template <class T> bool IsMade(const cRZAutoRefCount<T> &slot) { return slot && slot->IsCreated(); }

} // namespace

cImageReadback::cImageReadback() { BuildYuvTables(); }

cImageReadback::~cImageReadback() = default;

bool cImageReadback::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1) return false;
    *out = this;
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

uint32_t cImageReadback::AddRef() { return ++mRefCount; }

uint32_t cImageReadback::Release()
{
    if (mRefCount == 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

uint8_t *cImageReadback::AlignUp16(void *p)
{
    return reinterpret_cast<uint8_t *>((reinterpret_cast<uintptr_t>(p) + 15) & ~uintptr_t(15));
}

void cImageReadback::BuildYuvTables()
{
    // Luma: where the scaled luma lands on the ramp, less the bias the chroma entries add. The chroma entries: the colour term in the low half, the green term in the high half, each 0x8000 above
    // its value (the low half's bias carries nothing into the high half for the values the tables hold).
    for (int32_t index = 0; index < 256; ++index) {
        const int32_t luma = index - 16;
        mLuma[index] = reinterpret_cast<const uint8_t *>(
            reinterpret_cast<uintptr_t>(mYuvClamp) + kRamp - kChromaBias +
            int32_t(Bits(float(luma) * kLumaScale + kRoundBias) - kRoundBiasBits));
        const float chroma = float(luma - 0x70);
        mRed[index] = Bits(chroma * kRedFromCr + kRoundBias) + 0xf4c08000u +
                      ((Bits(kRoundBias - chroma * kGreenFromCr) - kRoundBiasBits) << 16);
        mBlue[index] = Bits(chroma * kBlueFromCb + kRoundBias) + 0xf4c08000u +
                       ((Bits(kRoundBias - chroma * kGreenFromCb) - kRoundBiasBits) << 16);
        mYuvClamp[kRamp + index] = static_cast<uint8_t>(index);
    }
    std::memset(mYuvClamp, 0, kRamp);
    std::memset(mYuvClamp + kRamp + 0x100, 0xff, sizeof(mYuvClamp) - kRamp - 0x100);
}

void __cdecl cImageReadback::Upsample2xRow(uint8_t *dst, const uint8_t *src, int32_t count)
{
    *dst++ = *src;
    if (count - 2 > 0) {
        for (uint32_t pairs = ((uint32_t(count) - 3) >> 1) + 1; pairs != 0; --pairs) {
            dst[0] = static_cast<uint8_t>((src[1] + src[0] * 3u + 2) >> 2);
            dst[1] = static_cast<uint8_t>((src[0] + 2 + src[1] * 3u) >> 2);
            dst += 2;
            ++src;
        }
    }
    *dst = *src;
}

void __cdecl cImageReadback::AverageRows(uint8_t *dst, const uint8_t *a, const uint8_t *b, int32_t count)
{
    // Four bytes at a time: the rounded-up average of the bytes (without carries between them), twice.
    while (count - 4 >= 0) {
        uint32_t wa, wb;
        std::memcpy(&wa, a, 4);
        std::memcpy(&wb, b, 4);
        const uint32_t half = (wa | wb) - (((wa ^ wb) >> 1) & 0x7f7f7f7f);
        const uint32_t out = (half | wb) - (((half ^ wb) >> 1) & 0x7f7f7f7f);
        std::memcpy(dst, &out, 4);
        a += 4;
        b += 4;
        dst += 4;
        count -= 4;
    }
    for (; count > 0; --count) *dst++ = static_cast<uint8_t>((*a++ + 2 + *b++ * 3u) >> 2);
}

void cImageReadback::ConvertYuvToRgb(uint8_t *dst, int32_t pitch, const uint8_t *y, int32_t yPitch, const uint8_t *cr,
                                     int32_t crPitch, const uint8_t *cb, int32_t cbPitch, uint32_t width,
                                     uint32_t height)
{
    // Six rows of upsampled chroma: the two output rows (Cr, Cb) and two pairs of source rows, swapped as they go.
    const uint32_t rowBytes = (width + 15) & ~15u;
    std::vector<char> scratch(rowBytes * 6 + 15);
    uint8_t *const crOut = AlignUp16(scratch.data());
    uint8_t *const cbOut = crOut + rowBytes;
    uint8_t *crNear = cbOut + rowBytes;
    uint8_t *cbNear = crNear + rowBytes;
    uint8_t *crFar = cbNear + rowBytes;
    uint8_t *cbFar = crFar + rowBytes;
    const uint32_t chromaWidth = (width + 1) & ~1u;

    Upsample2xRow(crFar, cr, int32_t(chromaWidth));
    Upsample2xRow(cbFar, cb, int32_t(chromaWidth));
    std::memcpy(crNear, crFar, chromaWidth);
    std::memcpy(cbNear, cbFar, chromaWidth);

    for (uint32_t row = 0; row < height; ++row) {
        if ((row & 1) == 0) {
            std::swap(crNear, crFar);
            std::swap(cbNear, cbFar);
        } else {
            if (row < height - 1) {
                cr += crPitch;
                cb += cbPitch;
            }
            Upsample2xRow(crFar, cr, int32_t(chromaWidth));
            Upsample2xRow(cbFar, cb, int32_t(chromaWidth));
        }
        AverageRows(crOut, crFar, crNear, int32_t(chromaWidth));
        AverageRows(cbOut, cbFar, cbNear, int32_t(chromaWidth));

        uint8_t *out = dst;
        for (uint32_t x = 0; x < width; ++x) {
            const uint32_t red = mRed[crOut[x]];
            const uint32_t blue = mBlue[cbOut[x]];
            const uintptr_t luma = reinterpret_cast<uintptr_t>(mLuma[y[x]]);
            const auto clamped = [luma](uint32_t offset) { return *reinterpret_cast<const uint8_t *>(luma + offset); };
            out[0] = clamped(blue & 0xffff);
            // ORIGINAL-BUG: the halves are added as one word, so the low halves' carry (0x8000 + 0x8000 biases plus
            // the terms) can reach the green sum.
            out[1] = clamped((blue + red) >> 16);
            out[2] = clamped(red & 0xffff);
            out += 3;
        }
        dst += pitch;
        y += yPitch;
    }
}

bool cImageReadback::Begin(uint32_t width, uint32_t height)
{
    mWidth = width;
    mHeight = height;
    if (!CreateResources()) {
        ReleaseAll();
        return false;
    }
    return true;
}

bool cImageReadback::CreateResources()
{
    mDevice.Assign(GetCurrentDeviceCached());

    // ORIGINAL-BUG: when the director makes no array, IsCreated is called through the null pointer.
    MakeIfNone(mVertices, kVertexArrayClass, kIidDynamicVertexComponentArray);
    if (!mVertices->IsCreated() && !mVertices->Create(mDevice.Get(), kVertexArrayBytes, 1)) return false;
    MakeIfNone(mIndices, kIndexArrayClass, kIidDynamicVertexIndexArray);
    if (!mIndices->IsCreated() && !mIndices->Create(mDevice.Get(), kIndexArrayBytes, 1)) return false;

    // Mode 1 first, then (when it failed, or the object had no mode yet) mode 2. A setup that fails lets go of what the
    // setups made and leaves the mode 0.
    // ORIGINAL-BUG: on a new object the mode is read before anything set it (the constructor leaves it unset).
    if (mMode != 2 && !SetupMode1()) ReleaseTargets();
    if (mMode != 1 && !SetupMode2()) ReleaseTargets();
    if (mMode == 0) return false;

    MakeIfNone(mTarget, kRenderTargetClass, kIidLockableRenderTarget);
    if (mTarget->IsCreated()) return true;
    void *const format = As<ifaces::cIPixelFormatsManager>(GetPixelFormatsManagerCached())->GetARGB(0x20, 8, 8, 8, 8);
    if (!format) return false;
    uint32_t width = mWidth, height = mHeight;
    if (mMode == 1) {
        // The planes side by side: a quarter of the width (four samples a pixel), Y over Cr and Cb (1.5 times).
        width = (width + 3) >> 2;
        height = ((height + 1) & ~1u) * 3 >> 1;
    }
    return mTarget->Create(mDevice.Get(), width, height, format);
}

bool cImageReadback::SetupMode2()
{
    if (!EnsureVertexDecl(1)) return false;
    cIDeviceState *const state = mDevice->GetStateConst();
    if (!IsMade(mBlockA)) {
        SetBaseStates(state);
        cTextureBlendState blend =
            nGZGraphic4::cStateHeader::Make<cTextureBlendState>(kTextureBlendId);
        blend.mStage = 0;
        blend.mResultArg = 0;
        blend.mColorOp = 1;
        blend.mColorArg1 = 2;
        blend.mColorArg2 = 3;
        blend.mColorArg0 = 0;
        blend.mAlphaOp = 1;
        blend.mAlphaArg1 = 2;
        blend.mAlphaArg2 = 3;
        blend.mAlphaArg0 = 0;
        Apply(state, &blend);
        ApplyFilter(state, 0, 0);
        state->CreateStateBlock(kStateBlockGroups, mBlockA.AsPPVoid());
    }
    mMode = 2;
    return true;
}

bool cImageReadback::SetupMode1()
{
    if (!EnsureVertexDecl(4)) return false;
    if (!IsMade(mShader)) {
        // Pixel shader 1.1 or later, and four texture stages.
        cIDeviceEnum *const limits = As<cIDeviceEnum>(mDevice->GetDeviceEnumConst());
        const int32_t major = int32_t(limits->GetLimit(8));
        const int32_t minor = int32_t(limits->GetLimit(9));
        if (major < 1 || (major == 1 && minor < 1)) return false;
        if (limits->GetLimit(3) < 4) return false;
        cRZString errors;
        auto *const shaders = static_cast<cIShaderProgramsManager *>(GetShaderProgramsManagerCached());
        cIDeviceDX *const device = mDevice.Get();
        auto **const slot = reinterpret_cast<cIShaderProgramDX **>(mShader.AsPPVoid());
        if (shaders->AssembleProgram(device, kYuvPixelShader, sizeof(kYuvPixelShader), slot,
                                     errors.AsInterface(), 1) != 0)
            return false;
    }
    cIDeviceState *const state = mDevice->GetStateConst();
    // Block A point filtering on the four samplers, block B linear.
    if (!IsMade(mBlockA)) {
        SetBaseStates(state);
        for (uint32_t sampler = 0; sampler < 4; ++sampler) ApplyFilter(state, sampler, 0);
        state->CreateStateBlock(kStateBlockGroups, mBlockA.AsPPVoid());
        if (!state->Validate(false)) return false;
    }
    if (!IsMade(mBlockB)) {
        SetBaseStates(state);
        for (uint32_t sampler = 0; sampler < 4; ++sampler) ApplyFilter(state, sampler, 1);
        state->CreateStateBlock(kStateBlockGroups, mBlockB.AsPPVoid());
        if (!state->Validate(false)) return false;
    }
    mMode = 1;
    return true;
}

bool cImageReadback::EnsureVertexDecl(int32_t texCoords)
{
    if (!mFormat) {
        auto *const formats = static_cast<cIVertexFormatsManager *>(GetVertexFormatsManagerCached());
        formats->BeginFormat();
        formats->AddElement(0, kPositionType, kPositionUsage, 0);
        for (int32_t i = 0; i < texCoords; ++i) formats->AddElement(0, kTexCoordType, kTexCoordUsage, uint8_t(i));
        formats->EndFormat(reinterpret_cast<cIVertexFormat **>(mFormat.AsPPVoid()));
        mStride = mFormat->GetStreamSize(0);
    }
    if (IsMade(mDeclaration)) return true;
    auto *const declarations = static_cast<cIVertexDeclarationsManagerDX *>(GetVertexDeclarationsManagerCached());
    auto **const slot = reinterpret_cast<cIVertexDeclarationDX **>(mDeclaration.AsPPVoid());
    if (!declarations->GetDeclaration(mDevice.Get(), mFormat.Get(), slot)) return false;
    mPositionOffset = mFormat->GetOffsetAny(kPositionUsage, 0);
    for (int32_t i = 0; i < texCoords; ++i) mTexCoordOffsets[i] = mFormat->GetOffsetAny(kTexCoordUsage, uint8_t(i));
    return true;
}

void cImageReadback::SetBaseStates(cIDeviceState *state)
{
    state->Reset(kStateBlockGroups);
    for (uint32_t sampler = 0; sampler < 4; ++sampler) {
        cTextureAddressingState address =
            nGZGraphic4::cStateHeader::Make<cTextureAddressingState>(kTextureAddressingId);
        address.mSampler = sampler;
        address.mAddressU = 2; // clamp
        address.mAddressV = 2;
        address.mAddressW = 0;
        Apply(state, &address);
    }
    cDepthTestState depth = nGZGraphic4::cStateHeader::Make<cDepthTestState>(kDepthTestId);
    depth.mTestEnabled = 0;
    depth.mWriteEnabled = 0;
    Apply(state, &depth);
    cFFLightingState lighting = nGZGraphic4::cStateHeader::Make<cFFLightingState>(kFFLightingId);
    lighting.mEnabled = 0;
    lighting.mLocalViewer = 1;
    lighting.mNormalizeNormals = 0;
    Apply(state, &lighting);
    cCullModeState cull = nGZGraphic4::cStateHeader::Make<cCullModeState>(kCullModeId);
    cull.mMode = 0;
    Apply(state, &cull);

    // Identity transforms: the projection matrix, and the world transform (a scale word, the rotation rows, the
    // translation).
    D3DMATRIX projection{};
    projection._11 = projection._22 = projection._33 = projection._44 = 1.0f;
    state->SetProjection(&projection);
    AffineTransform3 world{};
    world.mMatrix[0] = world.mMatrix[4] = world.mMatrix[8] = 1.0f;
    state->SetWorld(&world);

    state->SetVertexShader(nullptr);
    state->SetPixelShader(mShader.Get());
    state->SetStreamSource(0, mVertices.Get(), mStride, 0);
    state->SetIndices(mIndices.Get());
    state->SetVertexDeclaration(mDeclaration.Get());
}

void cImageReadback::ReleaseTargets()
{
    mBlockA.Assign(nullptr);
    mBlockB.Assign(nullptr);
    mShader.Assign(nullptr);
    mDeclaration.Assign(nullptr);
    mFormat.Assign(nullptr);
    mMode = 0;
}

void cImageReadback::ReleaseAll()
{
    ReleaseTargets();
    mTarget.Assign(nullptr);
    mIndices.Assign(nullptr);
    mVertices.Assign(nullptr);
    mDevice.Assign(nullptr);
}

bool cImageReadback::IsReady()
{
    if (!mDevice || !mDevice->IsDeviceReady()) return false;
    if (!mFormat) return false;
    if (!IsMade(mVertices) || !IsMade(mIndices) || !IsMade(mTarget) || !IsMade(mDeclaration) || !IsMade(mBlockA))
        return false;
    if (mMode != 1) return true;
    return IsMade(mBlockB) && IsMade(mShader);
}

bool cImageReadback::ReadFrame(uint8_t *dst, int32_t pitch, cITextureBase *texture, const int32_t *rect)
{
    const uint32_t width = uint32_t(rect[2] - rect[0]);
    const uint32_t height = uint32_t(rect[3] - rect[1]);

    if (mMode == 2) {
        if (!IsReady() || width > mWidth || height > mHeight) return false;

        cIDeviceState *const state = mDevice->GetStateConst();
        state->Reset(0x7f);
        ApplyRenderTarget(state, mTarget.Get());
        cClippingState clipping = nGZGraphic4::cStateHeader::Make<cClippingState>(kClippingId);
        clipping.mEnabled = 1;
        Apply(state, &clipping);
        cDepthRangeState range = nGZGraphic4::cStateHeader::Make<cDepthRangeState>(kDepthRangeId);
        range.mMin = 0.0f;
        range.mMax = 1.0f;
        Apply(state, &range);

        // A quad over the target's top left `width` x `height` pixels (offset half a pixel), textured with the
        // rectangle.
        mVertices->Reserve(mStride, 4);
        uint8_t *const vertices = static_cast<uint8_t *>(mVertices->Lock(1, 0, 0));
        const float texelU = 1.0f / float(int32_t(texture->GetWidth(0)));
        const float texelV = 1.0f / float(int32_t(texture->GetHeight(0)));
        const float u0 = float(rect[0]) * texelU;
        const float v0 = float(rect[1]) * texelV;
        const float pixelX = 2.0f / float(int32_t(mTarget->GetWidth()));
        const float pixelY = -2.0f / float(int32_t(mTarget->GetHeight()));
        const float x0 = -1.0f - pixelX * 0.5f;
        const float y0 = 1.0f - pixelY * 0.5f;
        const float u1 = float(int32_t(width)) * texelU + u0;
        const float x1 = float(int32_t(width)) * pixelX + x0;
        const float v1 = float(int32_t(height)) * texelV + v0;
        const float y1 = float(int32_t(height)) * pixelY + y0;
        const float corners[4][4] = {{x0, y0, u0, v0}, {x0, y1, u0, v1}, {x1, y1, u1, v1}, {x1, y0, u1, v0}};
        for (uint32_t i = 0; i < 4; ++i) {
            uint8_t *const vertex = vertices + i * mStride;
            const float position[3] = {corners[i][0], corners[i][1], 0.0f};
            std::memcpy(vertex + mPositionOffset, position, sizeof(position));
            std::memcpy(vertex + mTexCoordOffsets[0], &corners[i][2], 2 * sizeof(float));
        }
        mVertices->Unlock();

        // Two triangles: 0 1 2 and 2 3 0 (the span's twelve bytes; the rest zero).
        mIndices->Reserve(2, 12);
        uint32_t *const indices = static_cast<uint32_t *>(mIndices->Lock(1, 0, 0));
        indices[0] = 0x10000;
        indices[1] = 2;
        indices[2] = 0x30002;
        indices[3] = 0;
        indices[4] = 0;
        indices[5] = 0;
        mIndices->Unlock();

        const uint32_t vertexOffset = mVertices->GetOffset();
        const uint32_t stride = mStride;
        const uint32_t indexOffset = mIndices->GetOffset();
        mDevice->BeginScene();
        state->ApplyStateBlock(mBlockA.Get());
        state->SetTexture(0, texture);
        mDevice->DrawIndexedPrimitive(3, 2, int32_t(vertexOffset / stride), 0, 4, indexOffset >> 1);
        ApplyRenderTarget(state, mDevice->GetBackBuffer(0));
        mDevice->EndScene();

        // The target's pixels (A8R8G8B8) copied out as B, G, R.
        SurfaceLock locked;
        mTarget->Lock(&locked.lock, true);
        const uint8_t *source = static_cast<const uint8_t *>(locked.lock.bits);
        for (uint32_t row = 0; row < height; ++row) {
            const uint32_t *const pixels = reinterpret_cast<const uint32_t *>(source);
            for (uint32_t x = 0; x < width; ++x) {
                const uint32_t pixel = pixels[x];
                dst[x * 3] = uint8_t(pixel);
                dst[x * 3 + 2] = uint8_t(pixel >> 16);
                dst[x * 3 + 1] = uint8_t(pixel >> 8);
            }
            dst += pitch;
            source += locked.lock.pitch;
        }
        return true;
    }

    if (mMode == 1) {
        // The three planes in the scratch buffer (16-byte aligned): Y at the even size, Cr and Cb a quarter each.
        const uint32_t chromaWidth = (width + 1) & ~1u;
        const uint32_t lumaBytes = ((height + 1) & ~1u) * chromaWidth;
        const uint32_t needed = uint32_t(int32_t(lumaBytes * 3) / 2 + 15);
        if (mScratch.size() < needed) mScratch.resize(needed);
        uint8_t *const y = AlignUp16(mScratch.data());
        uint8_t *const cr = y + lumaBytes;
        uint8_t *const cb = cr + (int32_t(lumaBytes) >> 2);
        const int32_t chromaPitch = int32_t(chromaWidth) >> 1;
        if (ReadYuv(y, int32_t(chromaWidth), cr, chromaPitch, cb, chromaPitch, texture, rect)) {
            ConvertYuvToRgb(dst, pitch, y, int32_t(chromaWidth), cr, chromaPitch, cb, chromaPitch, width, height);
            return true;
        }
    }
    return false;
}

namespace {

// ReadYuv's quads, in target pixels (and texture pixels relative to the rectangle's top left): the position's corners
// (x0, y0, x1, y1), the texture coordinates' corners for the first tap (u0, v0, u1, v1) and the step between taps (in
// texels; each quad has four taps at u, u + step, u + 2 step, u + 3 step).
struct YuvQuad {
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
    float step;
};

// The pixel shader's constants for each pass: c0 the dot product's weights (BT.601 studio range, from R, G, B) and c1
// the bias added (16/255 for Y, 128/255 for the chroma), as their bit patterns.
constexpr uint32_t kLumaConstants[8] = {0x3e83fdd6, 0x3f01902a, 0x3dc94c44, 0, // 0.2578 0.5061 0.0983
                                        0x3d808073, 0x3d808073, 0x3d808073, 0x3d808073}; // 0.0627
constexpr uint32_t kCrConstants[8] = {0x3ee0e0eb, 0xbebc4eb5, 0xbd926070, 0, // 0.4392 -0.3678 -0.0715
                                      0x3f008084, 0x3f008084, 0x3f008084, 0x3f008084}; // 0.5020
constexpr uint32_t kCbConstants[8] = {0xbe186013, 0xbe94fce7, 0x3ee0e0eb, 0, // -0.1488 -0.2910 0.4392
                                      0x3f008084, 0x3f008084, 0x3f008084, 0x3f008084};

void SetPixelConstants(cIDeviceState *state, const uint32_t (&constants)[8])
{
    std::memcpy(state->LockPixelFloatConstants(0, 2), constants, sizeof(constants));
}

void StoreFloats(uint8_t *at, float a, float b)
{
    std::memcpy(at, &a, sizeof(a));
    std::memcpy(at + 4, &b, sizeof(b));
}

} // namespace

// The target holds the planes one under the other: the Y plane (a quarter of the width: each target pixel packs four
// luma samples, one a channel) over the Cr and Cb planes (each an eighth of the width and a quarter of the height:
// a target pixel packs four chroma samples of one row, and each target row holds two chroma rows side by side). Pass
// 1 draws the Y quad with point filtering; passes 2 (Cr) and 3 (Cb) draw two quads each with linear filtering, the
// left one an even chroma row and the right one an odd row, each tap averaging a 2x2 block of the frame.
bool cImageReadback::ReadYuv(uint8_t *y, int32_t yPitch, uint8_t *cr, int32_t crPitch, uint8_t *cb, int32_t cbPitch,
                             cITextureBase *texture, const int32_t *rect)
{
    if (mMode != 1 || !IsReady()) return false;

    const int32_t width = rect[2] - rect[0];
    const int32_t height = rect[3] - rect[1];
    const int32_t width8 = (width + 7) & ~7;   // the luma rows in whole target pixels of each chroma plane
    const int32_t height4 = (height + 3) & ~3; // the chroma planes' rows in whole quarters
    if (uint32_t(width8) > mWidth || uint32_t(height4) > mHeight) return false;

    cIDeviceState *const state = mDevice->GetStateConst();
    state->Reset(0x7f);
    ApplyRenderTarget(state, mTarget.Get());
    cClippingState clipping = nGZGraphic4::cStateHeader::Make<cClippingState>(kClippingId);
    clipping.mEnabled = 1;
    Apply(state, &clipping);
    cDepthRangeState range = nGZGraphic4::cStateHeader::Make<cDepthRangeState>(kDepthRangeId);
    range.mMin = 0.0f;
    range.mMax = 1.0f;
    Apply(state, &range);

    // Five quads of four vertices.
    mVertices->Reserve(mStride, 20);
    uint8_t *vertex = static_cast<uint8_t *>(mVertices->Lock(1, 0, 0));
    const float texelU = 1.0f / float(int32_t(texture->GetWidth(0)));
    const float texelV = 1.0f / float(int32_t(texture->GetHeight(0)));

    const float lumaWidth = float(width8 >> 2), chromaWidth = float(width8 >> 3);
    const float chromaTop = float(height4), crBottom = float((height4 >> 2) + height4);
    const float cbBottom = float((height4 >> 1) + height4);
    const float frameWidth = float(width8), frameHeight = float(height4);
    const YuvQuad quads[5] = {
        // Y: four horizontal neighbours a pixel apart (starting a pixel and a half left, the texel centre).
        {0.0f, 0.0f, lumaWidth, frameHeight, -1.5f, 0.0f, frameWidth - 1.5f, frameHeight, 1.0f},
        // Cr, even rows (left) and odd rows (right): taps two pixels apart, a row above or below.
        {0.0f, chromaTop, chromaWidth, crBottom, -3.0f, -1.0f, frameWidth - 3.0f, frameHeight - 1.0f, 2.0f},
        {chromaWidth, chromaTop, lumaWidth, crBottom, -3.0f, 1.0f, frameWidth - 3.0f, frameHeight + 1.0f, 2.0f},
        // Cb, the same under them.
        {0.0f, crBottom, chromaWidth, cbBottom, -3.0f, -1.0f, frameWidth - 3.0f, frameHeight - 1.0f, 2.0f},
        {chromaWidth, crBottom, lumaWidth, cbBottom, -3.0f, 1.0f, frameWidth - 3.0f, frameHeight + 1.0f, 2.0f},
    };

    const float u0 = float(rect[0]) * texelU;
    const float v0 = float(rect[1]) * texelV;
    const float pixelX = 2.0f / float(int32_t(mTarget->GetWidth()));
    const float pixelY = -2.0f / float(int32_t(mTarget->GetHeight()));
    const float x0 = -1.0f - pixelX * 0.5f;
    const float y0 = 1.0f - pixelY * 0.5f;

    for (const YuvQuad &quad : quads) {
        const float step = texelU * quad.step;
        const float left = texelU * quad.u0 + u0, right = texelU * quad.u1 + u0;
        const float top = texelV * quad.v0 + v0, bottom = texelV * quad.v1 + v0;
        // Tap k at u + k steps; texture coordinate set i takes tap 3 - i.
        const float leftTaps[4] = {left, left + step, left + step + step, left + step + step + step};
        const float rightTaps[4] = {right, right + step, right + step + step, right + step + step + step};
        const float xLeft = pixelX * quad.x0 + x0, xRight = pixelX * quad.x1 + x0;
        const float yTop = pixelY * quad.y0 + y0, yBottom = pixelY * quad.y1 + y0;
        // The corners: top left, bottom left, bottom right, top right.
        struct Corner {
            float x, y, v;
            const float *taps;
        };
        const Corner corners[4] = {{xLeft, yTop, top, leftTaps},
                                   {xLeft, yBottom, bottom, leftTaps},
                                   {xRight, yBottom, bottom, rightTaps},
                                   {xRight, yTop, top, rightTaps}};
        for (const Corner &corner : corners) {
            const float position[3] = {corner.x, corner.y, 0.0f};
            std::memcpy(vertex + mPositionOffset, position, sizeof(position));
            for (uint32_t set = 0; set < 4; ++set) StoreFloats(vertex + mTexCoordOffsets[set], corner.taps[3 - set], corner.v);
            vertex += mStride;
        }
    }
    mVertices->Unlock();

    // Two triangles a quad: 0 1 2 and 0 2 3, then the same for the next quad (each draw starts at its own vertex).
    mIndices->Reserve(2, 12);
    uint16_t *const indices = static_cast<uint16_t *>(mIndices->Lock(1, 0, 0));
    const uint16_t order[12] = {0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7};
    std::memcpy(indices, order, sizeof(order));
    mIndices->Unlock();

    const uint32_t firstVertex = mVertices->GetOffset() / mStride;
    const uint32_t firstIndex = mIndices->GetOffset() >> 1;
    mDevice->BeginScene();
    // Pass 1: Y (point filtering).
    state->ApplyStateBlock(mBlockA.Get());
    for (uint32_t stage = 0; stage < 4; ++stage) state->SetTexture(stage, texture);
    SetPixelConstants(state, kLumaConstants);
    mDevice->DrawIndexedPrimitive(3, 2, int32_t(firstVertex), 0, 4, firstIndex);
    // Passes 2 and 3: Cr and Cb (linear filtering), two quads each.
    state->ApplyStateBlock(mBlockB.Get());
    for (uint32_t stage = 0; stage < 4; ++stage) state->SetTexture(stage, texture);
    SetPixelConstants(state, kCrConstants);
    mDevice->DrawIndexedPrimitive(3, 4, int32_t(firstVertex + 4), 0, 8, firstIndex);
    SetPixelConstants(state, kCbConstants);
    mDevice->DrawIndexedPrimitive(3, 4, int32_t(firstVertex + 0xc), 0, 8, firstIndex);
    ApplyRenderTarget(state, mDevice->GetBackBuffer(0));
    mDevice->EndScene();

    // The planes copied out of the target. (The pixel format is asked for and not used.)
    mTarget->GetPixelFormat();
    SurfaceLock locked;
    mTarget->Lock(&locked.lock, true);
    const int32_t pitch = locked.lock.pitch;
    const uint8_t *source = static_cast<const uint8_t *>(locked.lock.bits);
    for (uint32_t row = 0; row < uint32_t(height); ++row) {
        std::memcpy(y, source, uint32_t(width));
        source += pitch;
        y += yPitch;
    }
    // Each chroma target row: an even chroma row on the left, the odd row after it on the right.
    const uint32_t chromaRows = uint32_t(height >> 1);
    const uint32_t chromaBytes = uint32_t(width >> 1);
    const int32_t rightHalf = (width8 >> 3) * 4;
    const auto copyChroma = [&](uint8_t *plane, int32_t planePitch, const uint8_t *from) {
        for (uint32_t row = 0; row < chromaRows;) {
            std::memcpy(plane, from, chromaBytes);
            plane += planePitch;
            if (++row >= chromaRows) break;
            std::memcpy(plane, from + rightHalf, chromaBytes);
            from += pitch;
            plane += planePitch;
            ++row;
        }
    };
    const uint8_t *const bits = static_cast<const uint8_t *>(locked.lock.bits);
    copyChroma(cr, crPitch, bits + pitch * height4);
    copyChroma(cb, cbPitch, bits + pitch * ((height4 >> 2) + height4));
    return true;
}

cImageReadback *__fastcall cImageReadbackAdapters::Construct(cImageReadback *memory, void *)
{
    return new (memory) cImageReadback();
}

} // namespace nTSSG
