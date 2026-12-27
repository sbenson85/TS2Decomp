// nGZGraphic4::cDeviceStateDX slots 27-29 (the shader-validation debug drivers) and the validators they call:
//   slot 27, 0x181f00: can this device run ProcessVertices with the engine's declaration (software vertex processing)?
//   slot 28, 0x182220: is the cached state, as it stands, something the device can draw with (caps, textures,
//                      streams, then a one-triangle trial draw)?
//   slot 29, 0x1829d0: would the device's caps (hardware or software set) allow one state command?
// The validators (0x1865f0..0x189e40, static in the original) are in effect through these slots.
//
// Each reports what failed (only when the caller asks) through the framework's report object, with the messages the
// original carries in the image; the messages, categories and interface ids are read from there (rva table below).
#include <cstring>

#include <algorithm>
#include "game/game.h"
#include "game/owned.h"
#include "game/original.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceDX.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cDeviceStateDXDetail.h"
#include "gz/TextureSupportDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/cRZStd.h"

// The texts the reports use, owned statics (game/owned.h): the image's in hooked builds, the image-free program's own
// (standalone/owned_graphics.cpp) otherwise. The category, the validators' source files, then the messages.
TS2_OWNED_STATIC(const char, d9fad8)[];
TS2_OWNED_STATIC(const char, d9ff68)[];
TS2_OWNED_STATIC(const char, da00f0)[];
TS2_OWNED_STATIC(const char, da0290)[];
TS2_OWNED_STATIC(const char, da0410)[];
TS2_OWNED_STATIC(const char, da0518)[];
TS2_OWNED_STATIC(const char, da0600)[];
TS2_OWNED_STATIC(const char, da0798)[];
TS2_OWNED_STATIC(const char, da0940)[];
TS2_OWNED_STATIC(const char, d9fc68)[];
TS2_OWNED_STATIC(const char, d9fcb4)[];
TS2_OWNED_STATIC(const char, d9fce0)[];
TS2_OWNED_STATIC(const char, d9fd04)[];
TS2_OWNED_STATIC(const char, d9fd28)[];
TS2_OWNED_STATIC(const char, d9fd4c)[];
TS2_OWNED_STATIC(const char, d9fd70)[];
TS2_OWNED_STATIC(const char, d9fd84)[];
TS2_OWNED_STATIC(const char, d9fdb8)[];
TS2_OWNED_STATIC(const char, d9fe0c)[];
TS2_OWNED_STATIC(const char, d9fe34)[];
TS2_OWNED_STATIC(const char, d9fe58)[];
TS2_OWNED_STATIC(const char, d9fe7c)[];
TS2_OWNED_STATIC(const char, d9fea0)[];
TS2_OWNED_STATIC(const char, d9feac)[];
TS2_OWNED_STATIC(const char, d9feb8)[];
TS2_OWNED_STATIC(const char, d9ffcc)[];
TS2_OWNED_STATIC(const char, d9fff4)[];
TS2_OWNED_STATIC(const char, da001c)[];
TS2_OWNED_STATIC(const char, da0040)[];
TS2_OWNED_STATIC(const char, da0074)[];
TS2_OWNED_STATIC(const char, da0150)[];
TS2_OWNED_STATIC(const char, da0174)[];
TS2_OWNED_STATIC(const char, da01a4)[];
TS2_OWNED_STATIC(const char, da01f0)[];
TS2_OWNED_STATIC(const char, da02fc)[];
TS2_OWNED_STATIC(const char, da0340)[];
TS2_OWNED_STATIC(const char, da0370)[];
TS2_OWNED_STATIC(const char, da03a0)[];
TS2_OWNED_STATIC(const char, da0474)[];
TS2_OWNED_STATIC(const char, da04a0)[];
TS2_OWNED_STATIC(const char, da04c4)[];
TS2_OWNED_STATIC(const char, da0580)[];
TS2_OWNED_STATIC(const char, da0664)[];
TS2_OWNED_STATIC(const char, da07fc)[];
TS2_OWNED_STATIC(const char, da0824)[];
TS2_OWNED_STATIC(const char, da0844)[];
TS2_OWNED_STATIC(const char, da0868)[];
TS2_OWNED_STATIC(const char, da08a0)[];
TS2_OWNED_STATIC(const char, da08d8)[];
TS2_OWNED_STATIC(const char, da09a8)[];
TS2_OWNED_STATIC(const char, da09d4)[];
TS2_OWNED_STATIC(const char, da0a1c)[];
TS2_OWNED_STATIC(const char, da0a44)[];
TS2_OWNED_STATIC(const char, da0a84)[];
TS2_OWNED_STATIC(const char, da0ab0)[];
TS2_OWNED_STATIC(const char, da0af0)[];

namespace nGZGraphic4 {

using namespace devstate;
using namespace devstate_detail;

namespace {

static_assert(offsetof(D3DCAPS9, PrimitiveMiscCaps) == 0x20 && offsetof(D3DCAPS9, RasterCaps) == 0x24 &&
                  offsetof(D3DCAPS9, ZCmpCaps) == 0x28 && offsetof(D3DCAPS9, SrcBlendCaps) == 0x2c &&
                  offsetof(D3DCAPS9, DestBlendCaps) == 0x30 && offsetof(D3DCAPS9, AlphaCmpCaps) == 0x34 &&
                  offsetof(D3DCAPS9, ShadeCaps) == 0x38 && offsetof(D3DCAPS9, TextureCaps) == 0x3c,
              "caps layout");
static_assert(offsetof(D3DCAPS9, TextureFilterCaps) == 0x40 && offsetof(D3DCAPS9, CubeTextureFilterCaps) == 0x44 &&
                  offsetof(D3DCAPS9, VolumeTextureFilterCaps) == 0x48 && offsetof(D3DCAPS9, TextureAddressCaps) == 0x4c &&
                  offsetof(D3DCAPS9, VolumeTextureAddressCaps) == 0x50 && offsetof(D3DCAPS9, MaxAnisotropy) == 0x6c &&
                  offsetof(D3DCAPS9, StencilCaps) == 0x88 && offsetof(D3DCAPS9, TextureOpCaps) == 0x90,
              "caps layout");
static_assert(offsetof(D3DCAPS9, MaxTextureBlendStages) == 0x94 && offsetof(D3DCAPS9, MaxSimultaneousTextures) == 0x98 &&
                  offsetof(D3DCAPS9, VertexProcessingCaps) == 0x9c && offsetof(D3DCAPS9, MaxStreams) == 0xbc &&
                  offsetof(D3DCAPS9, MaxStreamStride) == 0xc0 && offsetof(D3DCAPS9, DevCaps2) == 0xd4 &&
                  offsetof(D3DCAPS9, NumSimultaneousRTs) == 0xf0,
              "caps layout");

// What the reports use (owned statics, declared above): the category and the source files of the validators' reports.
constexpr const char *kCategory = ts2_rva_d9fad8;
constexpr const char *kFileTargets = ts2_rva_d9ff68, *kFileRaster = ts2_rva_da00f0, *kFileLighting = ts2_rva_da0290,
                     *kFileBlend = ts2_rva_da0410, *kFileDepth = ts2_rva_da0518, *kFileStencil = ts2_rva_da0600,
                     *kFileTexture = ts2_rva_da0798, *kFileSampler = ts2_rva_da0940;

// Held buffers the slots make (class id, interface id).
constexpr uint32_t kVertexHeldClass = 0x3bffec52, kVertexHeldIid = 0xfbffec42;
constexpr uint32_t kIndexHeldClass = 0x9bfff0ea, kIndexHeldIid = 0xdbfff0de;
constexpr uint32_t kVertexBufferId = 0x0998d7e9, kDeclarationId = 0x8b448b4c;


// A report: the object for (file, line), then the message (with its arguments).
template <class... A> void Say(const char *file, uint32_t line, const char *message, A... args)
{
    cRZStd log(8, file, line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report(kCategory, 4, message, args...);
}
// The same, the message carrying the text of a failed result (looked up after the report object is made).
void SayResult(const char *file, uint32_t line, const char *message, HRESULT hr)
{
    cRZStd log(8, file, line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report(kCategory, 4, message, QueryServiceValue(hr));
}
void LogResult(HRESULT hr, const char *file, uint32_t line)
{
    if (FAILED(hr)) LogD3DError(hr, file, line);
}

inline bool IsPow2(uint32_t x) { return (x & (x - 1)) == 0; }
inline bool Bit(uint32_t caps, uint32_t bit) { return ((caps >> bit) & 1) != 0; }
// The engine's texture operation (a byte) -> Direct3D's (0x144ba0's neighbours: tables at 0xda06a0, 0xda072c, 0xda0900).
constexpr uint32_t kOpToD3D[24] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 0xb, 0xa, 0x10, 0xc, 0xd, 0xe, 0x12, 0x14, 0x13, 0x15, 0x16, 0x17, 0x18, 0x19, 0x1a};
constexpr uint32_t D3DOpCapBit(uint32_t op) { return op == 0 ? 7u : (op <= 26 ? 1u << (op - 1) : 0u); }
constexpr uint32_t kArgToD3D[7] = {1, 5, 2, 0, 4, 3, 0};
inline uint32_t OpOf(uint32_t engineOp) { return engineOp < 24 ? kOpToD3D[engineOp] : 0; }
inline uint32_t ArgOf(uint32_t nibble) { return nibble < 7 ? kArgToD3D[nibble] : 0; }

// A render target or the depth-stencil surface: the device resource behind it.
inline bool IsCreated(cIGZUnknown *surface) { return static_cast<cIDeviceResource *>(surface)->IsCreated(); }

// --- Command validators (cdecl(command, caps, log) in the original) -----------------------------------------------------

bool RenderTargets(const cRenderTargetsState &state, const D3DCAPS9 *caps, bool log) // 0x1865f0
{
    cIGZUnknown *const *surface = state.mTargets.surface;
    bool ok = true;
    if (!surface[0]) {
        if (log) Say(kFileTargets, 44, ts2_rva_d9ffcc);
        ok = false;
    }
    for (uint32_t i = 0; i < 4; ++i) {
        if (!surface[i]) continue;
        if (!IsCreated(surface[i])) {
            if (log) Say(kFileTargets, 53, ts2_rva_d9fff4);
            ok = false;
        }
        if (i >= caps->NumSimultaneousRTs) {
            if (log) Say(kFileTargets, 60, ts2_rva_da001c);
            ok = false;
        }
    }
    if (state.mDepthTarget && !IsCreated(state.mDepthTarget)) {
        if (log) Say(kFileTargets, 68, ts2_rva_da0040);
        return false;
    }
    return ok;
}

bool Scissor(const cScissorTestState &state, const D3DCAPS9 *caps, bool log) // 0x1867c0
{
    if (state.mEnabled != 0 && !(caps->RasterCaps & D3DPRASTERCAPS_SCISSORTEST)) {
        if (log) Say(kFileTargets, 110, ts2_rva_da0074);
        return false;
    }
    return true;
}

bool ColorWriteEnable(const cColorWriteEnableState &state, const D3DCAPS9 *caps, bool log) // 0x186980
{
    const uint8_t *mask = state.mMasks.target;
    bool ok = true;
    if (!Bit(caps->PrimitiveMiscCaps, 7)) {
        for (uint32_t i = 0; i < 4; ++i)
            if (mask[i] != 0xf) {
                ok = false;
                break;
            }
    }
    for (uint32_t i = caps->NumSimultaneousRTs; i < 4; ++i)
        if (mask[i] != 0xf) {
            ok = false;
            break;
        }
    if (!ok && log) Say(kFileRaster, 209, ts2_rva_da01a4);
    return ok;
}

bool CullMode(const cCullModeState &state, const D3DCAPS9 *caps, bool log) // 0x186b30
{
    const uint32_t mode = state.mMode;
    if (mode <= 2 && Bit(caps->PrimitiveMiscCaps, 4 + mode)) return true;
    if (log) Say(kFileRaster, 61, ts2_rva_da0150);
    return false;
}

bool Fog(const cFogState &state, const D3DCAPS9 *caps, bool log) // 0x186ed0
{
    if (!state.mEnabled) return true;
    bool ok = true;
    const uint32_t r = caps->RasterCaps;
    if (state.mRangeFog) ok = (r & D3DPRASTERCAPS_FOGRANGE) != 0;
    if (state.mTableFog) {
        if (state.mMode && !(r & D3DPRASTERCAPS_FOGTABLE)) ok = false;
    } else {
        if (state.mMode && !(r & D3DPRASTERCAPS_FOGVERTEX)) ok = false;
    }
    if (!ok && log) Say(kFileRaster, 285, ts2_rva_da01f0);
    return ok;
}

bool ShadeMode(const cShadingState &, const D3DCAPS9 *caps, bool log) // 0x186fe0: only warns
{
    if (log && (caps->ShadeCaps & 0x84208) != 0x84208) Say(kFileRaster, 128, ts2_rva_da0174);
    return true;
}

bool Lighting(const cFFLightingState &state, const D3DCAPS9 *caps, bool log) // 0x187890
{
    if (state.mLocalViewer != 0 && !(caps->VertexProcessingCaps & D3DVTXPCAPS_LOCALVIEWER)) {
        if (log) Say(kFileLighting, 45, ts2_rva_da02fc);
        return false;
    }
    return true;
}

bool TexCoordsSource(const cFFTextureCoordsSourceState &state, const D3DCAPS9 *caps, bool log) // 0x187d20
{
    const uint32_t v = state.mSource;
    const bool ok = (v == 0x100 || v == 0x101 || v == 0x102) ? (caps->VertexProcessingCaps & 1) != 0 : v < 8;
    if (!ok && log) Say(kFileLighting, 342, ts2_rva_da0340);
    return ok;
}

bool TexTransformType(const cFFTextureTransformTypeState &state, const D3DCAPS9 *caps, bool log) // 0x187f40
{
    if (state.mProjected != 1) return true;
    const bool ok = Bit(caps->TextureCaps, 10);
    if (!ok && log) Say(kFileLighting, 429, ts2_rva_da0370);
    return ok;
}

bool AlphaBlend(const cAlphaBlendState &state, const D3DCAPS9 *caps, bool log) // 0x1880e0
{
    if (!state.mEnabled) return true;
    const uint32_t src = state.mSource, dst = state.mDest;
    const bool srcOk = src <= 10 && Bit(caps->SrcBlendCaps, src);
    const bool dstOk = dst <= 10 && Bit(caps->DestBlendCaps, dst);
    const bool opOk = state.mOperation == 0 || (caps->PrimitiveMiscCaps & D3DPMISCCAPS_BLENDOP) != 0;
    if (srcOk && dstOk && opOk) return true;
    if (log) Say(kFileBlend, 102, ts2_rva_da0474);
    return false;
}

bool AlphaTestFunction(const cAlphaTestFunction &state, const D3DCAPS9 *caps, bool log) // 0x188310
{
    const uint32_t v = state.mFunction;
    const bool ok = v <= 7 && Bit(caps->AlphaCmpCaps, v);
    if (!ok && log) Say(kFileBlend, 202, ts2_rva_da04c4);
    return ok;
}

bool AlphaTestState(const cAlphaTestState &state, const D3DCAPS9 *caps, bool log) // 0x188460
{
    if (state.mEnabled != 0 && (caps->AlphaCmpCaps & 0xffffff7e) == 0) {
        if (log) Say(kFileBlend, 143, ts2_rva_da04a0);
        return false;
    }
    return true;
}

bool DepthTestFunction(const cDepthTestFunction &state, const D3DCAPS9 *caps, bool log) // 0x188570
{
    const uint32_t v = state.mFunction;
    const bool ok = v <= 7 && Bit(caps->ZCmpCaps, v);
    if (!ok && log) Say(kFileDepth, 92, ts2_rva_da0580);
    return ok;
}

bool StencilOperation(const cStencilOperationState &state, const D3DCAPS9 *caps, bool log) // 0x1888e0
{
    bool ok = true;
    for (const uint32_t op : {state.mFailOp, state.mDepthFailOp, state.mPassOp})
        if (!(op <= 7 && Bit(caps->StencilCaps, op))) ok = false;
    if (!ok) {
        if (log) Say(kFileStencil, 166, ts2_rva_da0664);
        return false;
    }
    return true;
}

bool SpecularAdd(const cSpecularAddState &state, const D3DCAPS9 *caps, bool log) // 0x188c80
{
    if (state.mEnabled != 0 && !(caps->ShadeCaps & D3DPSHADECAPS_SPECULARGOURAUDRGB)) {
        if (log) Say(kFileTexture, 314, ts2_rva_da08d8);
        return false;
    }
    return true;
}

bool TextureBlend(const cTextureBlendState &state, const D3DCAPS9 *caps, bool log) // 0x188ec0
{
    const uint32_t colorOp = OpOf(state.mColorOp), alphaOp = OpOf(state.mAlphaOp);
    bool ok;
    if (colorOp == 1 && alphaOp == 1) return true;
    if (colorOp == 1 || alphaOp == 1) {
        ok = false;
    } else {
        ok = true;
        const uint32_t a = state.mResultArg;
        if (((a & 0xf0) | ArgOf(a & 0xf)) == 5) ok = ok && (caps->PrimitiveMiscCaps & D3DPMISCCAPS_TSSARGTEMP) != 0;
        ok = ok && (D3DOpCapBit(colorOp) & caps->TextureOpCaps) != 0;
        ok = ok && (D3DOpCapBit(alphaOp) & caps->TextureOpCaps) != 0;
        if (alphaOp - 0x12 <= 3) ok = false;
        for (const uint32_t arg : {state.mAlphaArg0, state.mAlphaArg1, state.mAlphaArg2})
            if (((ArgOf(arg & 0xf) | arg) & 0x20) != 0) ok = false;
        if (ok) return true;
    }
    if (log) Say(kFileTexture, 196, ts2_rva_da07fc);
    return false;
}

bool TextureAddressing(const cTextureAddressingState &state, const D3DCAPS9 *caps, bool log) // 0x189470
{
    const uint32_t m = caps->TextureAddressCaps | caps->VolumeTextureAddressCaps;
    const uint32_t u = state.mAddressU, v = state.mAddressV, w = state.mAddressW;
    const bool pair = u == v ? true : (m & D3DPTADDRESSCAPS_INDEPENDENTUV) != 0;
    const bool ok = pair && (u <= 3 && Bit(m, u)) && (v <= 3 && Bit(m, v)) && (w <= 3 && Bit(m, w));
    if (!ok && log) Say(kFileSampler, 101, ts2_rva_da09a8);
    return ok;
}

bool TextureFilter(const cTextureFilterState &state, const D3DCAPS9 *caps, bool log) // 0x189990
{
    const uint32_t f = caps->VolumeTextureFilterCaps | caps->CubeTextureFilterCaps | caps->TextureFilterCaps;
    const uint32_t minF = state.mMinFilter, magF = state.mMagFilter;
    bool ok = true;
    if (minF == 2 || magF == 2) ok = state.mMaxAnisotropy <= caps->MaxAnisotropy;
    const bool minBit = minF <= 2 && Bit(f, 24 + minF);
    const bool magBit = magF <= 2 && Bit(f, 8 + magF);
    ok = ok && minBit && magBit;
    if (!ok && log) Say(kFileSampler, 300, ts2_rva_da0a1c);
    return ok;
}

bool TextureMipFilter(const cTextureMipFilterState &state, const D3DCAPS9 *caps, bool log) // 0x189d70
{
    bool ok = true;
    if (state.mLodBias != 0.0f) ok = (caps->RasterCaps & D3DPRASTERCAPS_MIPMAPLODBIAS) != 0;
    const bool mips = (caps->TextureCaps & 0x1c000) != 0;
    const uint32_t f = caps->VolumeTextureFilterCaps | caps->CubeTextureFilterCaps | caps->TextureFilterCaps;
    switch (state.mMipFilter) {
    case 0: break;
    case 1: ok = ok && mips && (f & D3DPTFILTERCAPS_MIPFPOINT) != 0; break;
    case 2: ok = ok && mips && (f & D3DPTFILTERCAPS_MIPFLINEAR) != 0; break;
    default: ok = false; break;
    }
    if (!ok && log) Say(kFileSampler, 486, ts2_rva_da0a84);
    return ok;
}

// --- Validators of the cached state (cdecl(state, caps, log)) -----------------------------------------------------------

IDirect3DTexture9 *AsTexture(IDirect3DBaseTexture9 *texture)
{
    IDirect3DTexture9 *out = nullptr;
    texture->QueryInterface(__uuidof(IDirect3DTexture9), reinterpret_cast<void **>(&out));
    return out;
}
IDirect3DCubeTexture9 *AsCube(IDirect3DBaseTexture9 *texture)
{
    IDirect3DCubeTexture9 *out = nullptr;
    texture->QueryInterface(__uuidof(IDirect3DCubeTexture9), reinterpret_cast<void **>(&out));
    return out;
}
// The CheckDeviceFormat-based support checks (0x18c7f0, 0x18df30): gz/TextureSupportDX.h.
using nGZGraphic4::CubeTextureFilterSupported;
using nGZGraphic4::TextureFilterSupported;

bool VertexShaderDependent(cDeviceStateDX *state, const D3DCAPS9 *, bool log) // 0x187fa0
{
    if (!state->mWanted.vertexShader) return true;
    const uint32_t bad = state->mWanted.renderStates[11] & 0xfffffeff;
    if (bad != 0 && log) Say(kFileLighting, 448, ts2_rva_da03a0);
    return bad == 0;
}

bool StageChain(cDeviceStateDX *state, const D3DCAPS9 *caps, bool log) // 0x189010
{
    const DeviceState &w = state->mWanted;
    if (w.pixelShader) return true;
    bool ok = true;
    uint32_t used = 8;
    for (uint32_t i = 0; i < 8; ++i)
        if (w.stageStates[i][0] == 1 || w.stageStates[i][4] == 1) {
            used = i;
            break;
        }
    if (used > caps->MaxTextureBlendStages) {
        if (log) Say(kFileTexture, 227, ts2_rva_da0824);
        ok = false;
    }
    if (used != 0 && w.stageStates[used - 1][8] == 5) {
        if (log) Say(kFileTexture, 235, ts2_rva_da0844);
        ok = false;
    }
    for (uint32_t i = used; i < 8; ++i) {
        if (w.stageStates[i][0] == 1 && w.stageStates[i][4] == 1) continue;
        if (log) Say(kFileTexture, 248, ts2_rva_da0868);
        if (log) Say(kFileTexture, 256, ts2_rva_da08a0);
        return false;
    }
    if (!ok && log) Say(kFileTexture, 256, ts2_rva_da08a0);
    return ok;
}

bool NonPow2Textures(cDeviceStateDX *state, const D3DCAPS9 *caps, bool log) // 0x189240
{
    const DeviceState &w = state->mWanted;
    for (uint32_t i = 0; i < 16; ++i) {
        IDirect3DBaseTexture9 *texture = w.textures[i];
        if (!texture) continue;
        if (texture->GetType() != D3DRTYPE_TEXTURE || !(caps->TextureCaps & 2)) continue;
        IDirect3DTexture9 *level = AsTexture(texture);
        D3DSURFACE_DESC desc = {};
        if (level) LogResult(level->GetLevelDesc(0, &desc), kFileSampler, 651);
        const bool pow2 = IsPow2(desc.Width) && IsPow2(desc.Height);
        const bool fine =
            pow2 || !(caps->TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) || w.renderStates[1 + i] == 0;
        if (level) level->Release();
        if (fine) continue;
        if (log) Say(kFileSampler, 670, ts2_rva_da0af0);
        return false;
    }
    return true;
}

bool SamplerAddressing(cDeviceStateDX *state, const D3DCAPS9 *caps, bool log) // 0x1895c0
{
    const DeviceState &w = state->mWanted;
    bool flag = true;
    for (uint32_t i = 0; i < 16; ++i) {
        IDirect3DBaseTexture9 *texture = w.textures[i];
        if (!texture) continue;
        const uint32_t u = w.samplerStates[i][0], v = w.samplerStates[i][1], x = w.samplerStates[i][2];
        if (texture->GetType() == D3DRTYPE_CUBETEXTURE) {
            if (u == 3 && v == 3 && x == 3) continue;
            flag = false;
            break;
        }
        if (texture->GetType() == D3DRTYPE_TEXTURE && (caps->TextureCaps & 2)) {
            IDirect3DTexture9 *level = AsTexture(texture);
            D3DSURFACE_DESC desc = {};
            if (level) LogResult(level->GetLevelDesc(0, &desc), kFileSampler, 147);
            const bool pow2 = IsPow2(desc.Width) && IsPow2(desc.Height);
            if (level) level->Release();
            if (!pow2) {
                if (!(caps->TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL)) continue;
                if (u == 3 && v == 3) continue;
                flag = false;
                break;
            }
        }
        uint32_t m = 0;
        if (texture->GetType() == D3DRTYPE_TEXTURE)
            m = caps->TextureAddressCaps;
        // ORIGINAL-BUG: the volume test compares the type with a cap bit (D3DPTEXTURECAPS_VOLUMEMAP, 0x2000), not with
        // D3DRTYPE_VOLUMETEXTURE (4), so a volume texture gets no address caps and fails.
        else if (texture->GetType() == D3DPTEXTURECAPS_VOLUMEMAP)
            m = caps->VolumeTextureAddressCaps;
        bool now = flag;
        if (u != v) now = now && (m & 0x10) != 0;
        const auto allowed = [m](uint32_t mode) { return (mode - 1) <= 3 && Bit(m, mode - 1); };
        flag = now && allowed(u) && allowed(v) && allowed(x);
    }
    if (!flag && log) Say(kFileSampler, 223, ts2_rva_da09d4);
    return flag;
}

bool SamplerFilter(cDeviceStateDX *state, const D3DCAPS9 *caps, bool log) // 0x189a70
{
    const DeviceState &w = state->mWanted;
    bool flag = true;
    for (uint32_t i = 0; i < 16; ++i) {
        IDirect3DBaseTexture9 *texture = w.textures[i];
        if (!texture) continue;
        const uint32_t minF = w.samplerStates[i][4], magF = w.samplerStates[i][5], aniso = w.samplerStates[i][9];
        uint32_t f = 0x1000100;
        switch (texture->GetType()) {
        case D3DRTYPE_TEXTURE: {
            IDirect3DTexture9 *level = AsTexture(texture);
            if (TextureFilterSupported(level)) {
                f = caps->TextureFilterCaps;
                D3DSURFACE_DESC desc = {};
                LogResult(level->GetLevelDesc(0, &desc), kFileSampler, 339);
            }
            if (level) level->Release();
            break;
        }
        case D3DRTYPE_VOLUMETEXTURE: f = caps->VolumeTextureFilterCaps; break;
        case D3DRTYPE_CUBETEXTURE: {
            IDirect3DCubeTexture9 *cube = AsCube(texture);
            if (CubeTextureFilterSupported(cube)) f = caps->CubeTextureFilterCaps;
            if (cube) cube->Release();
            break;
        }
        default: return false;
        }
        if (minF == 3 || magF == 3) flag = flag && !(aniso > caps->MaxAnisotropy);
        const bool minBit = (minF - 1) <= 2 && Bit(f, 0x18 + minF - 1);
        const bool magBit = (magF - 1) <= 2 && Bit(f, 8 + magF - 1);
        flag = flag && minBit && magBit;
    }
    if (!flag && log) Say(kFileSampler, 411, ts2_rva_da0a44);
    return flag;
}

bool SamplerMipFilter(cDeviceStateDX *state, const D3DCAPS9 *caps, bool log) // 0x189e40
{
    const DeviceState &w = state->mWanted;
    bool flag = true;
    for (uint32_t i = 0; i < 16; ++i) {
        IDirect3DBaseTexture9 *texture = w.textures[i];
        if (!texture) continue;
        bool mips = false;
        uint32_t f = 0x10000;
        switch (texture->GetType()) {
        case D3DRTYPE_TEXTURE: {
            IDirect3DTexture9 *level = AsTexture(texture);
            D3DSURFACE_DESC desc = {};
            if (level) LogResult(level->GetLevelDesc(0, &desc), kFileSampler, 518);
            const bool pow2 = IsPow2(desc.Width) && IsPow2(desc.Height);
            if (pow2 || !(caps->TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL)) {
                mips = Bit(caps->TextureCaps, 14);
                if (TextureFilterSupported(level)) f = caps->TextureFilterCaps;
            }
            if (level) level->Release();
            break;
        }
        case D3DRTYPE_VOLUMETEXTURE:
            mips = Bit(caps->TextureCaps, 15);
            f = caps->VolumeTextureFilterCaps;
            break;
        case D3DRTYPE_CUBETEXTURE: {
            mips = Bit(caps->TextureCaps, 16);
            IDirect3DCubeTexture9 *cube = AsCube(texture);
            if (CubeTextureFilterSupported(cube)) f = caps->CubeTextureFilterCaps;
            if (cube) cube->Release();
            break;
        }
        default: return false;
        }
        bool ok;
        switch (w.samplerStates[i][6]) {
        case 0: ok = true; break;
        case 1: ok = mips && (f & 0x10000) != 0; break;
        case 2: ok = mips && (f & 0x20000) != 0; break;
        default: ok = false; break;
        }
        flag = flag && ok;
    }
    if (!flag && log) Say(kFileSampler, 584, ts2_rva_da0ab0);
    return flag;
}

// One state command against the caps, by the validator of its id (slot 29); the ids without one always pass.
bool ValidateState(const cStateHeader &header, const D3DCAPS9 *caps, bool log)
{
    switch (header.mId) {
    case 0: return RenderTargets(static_cast<const cRenderTargetsState &>(header), caps, log);
    case 4: return CullMode(static_cast<const cCullModeState &>(header), caps, log);
    case 6: return ShadeMode(static_cast<const cShadingState &>(header), caps, log);
    case 7: return ColorWriteEnable(static_cast<const cColorWriteEnableState &>(header), caps, log);
    case 8: return Fog(static_cast<const cFogState &>(header), caps, log);
    case 9: return Lighting(static_cast<const cFFLightingState &>(header), caps, log);
    case 14: return TexCoordsSource(static_cast<const cFFTextureCoordsSourceState &>(header), caps, log);
    case 16: return TexTransformType(static_cast<const cFFTextureTransformTypeState &>(header), caps, log);
    case 17: return AlphaBlend(static_cast<const cAlphaBlendState &>(header), caps, log);
    case 18: return AlphaTestState(static_cast<const cAlphaTestState &>(header), caps, log);
    case 19: return AlphaTestFunction(static_cast<const cAlphaTestFunction &>(header), caps, log);
    case 21: return DepthTestFunction(static_cast<const cDepthTestFunction &>(header), caps, log);
    case 24: return StencilOperation(static_cast<const cStencilOperationState &>(header), caps, log);
    case 25: return TextureBlend(static_cast<const cTextureBlendState &>(header), caps, log);
    case 27: return SpecularAdd(static_cast<const cSpecularAddState &>(header), caps, log);
    case 28: return TextureAddressing(static_cast<const cTextureAddressingState &>(header), caps, log);
    case 30: return TextureFilter(static_cast<const cTextureFilterState &>(header), caps, log);
    case 31: return TextureMipFilter(static_cast<const cTextureMipFilterState &>(header), caps, log);
    case 32: return Scissor(static_cast<const cScissorTestState &>(header), caps, log);
    default: return true;
    }
}

// Makes a new held buffer for slot 27 or 28 (the caller found the old one missing or unusable).
cIStaticVertexArray *CreateHeld(cIStaticVertexArray *&slot, uint32_t classId, uint32_t iid)
{
    cIGZCOM *com = GZCOM();
    if (slot) {
        cIStaticVertexArray *old = slot;
        slot = nullptr;
        old->Release();
    }
    com->GetClassObject(classId, iid, reinterpret_cast<void **>(&slot));
    return slot;
}

} // namespace

// Slot 27 (0x181f00): ProcessVertices into a buffer the device must be able to write (software vertex processing).
bool cDeviceStateDX::CheckVertexProcessing(cIGZUnknown *declaration, bool log)
{
    D3DDEVICE_CREATION_PARAMETERS params = {};
    Report(mD3D->GetCreationParameters(&params), 2909);
    if ((params.BehaviorFlags & 0xa0) == 0) {
        if (log) Say(ts2_rva_d9fba8, 2914, ts2_rva_d9fc68);
        return false;
    }
    if (mWanted.softwareVertexProcessing == 0) {
        if (log) Say(ts2_rva_d9fba8, 2921, ts2_rva_d9fcb4);
        return false;
    }
    cIStaticVertexArray *held = mValidationVertices;
    if (!(held && held->IsCreated())) {
        held = CreateHeld(mValidationVertices, kVertexHeldClass, kVertexHeldIid);
        const bool made = held->Create(mDevice, 0x400u, 2u);
        if (!made) {
            if (log) Say(ts2_rva_d9fba8, 2932, ts2_rva_d9fce0);
            return false;
        }
    }
    if (mPending.Any()) Flush(7);
    for (uint32_t s = 0; s < 8; ++s) {
        if (mWanted.stageStates[s][10] != s) Report(mD3D->SetTextureStageState(s, D3DTSS_TEXCOORDINDEX, s), 1778);
        if (mWanted.stageStates[s][11] != 0) Report(mD3D->SetTextureStageState(s, D3DTSS_TEXTURETRANSFORMFLAGS, 0), 1783);
    }
    if (mWanted.clipping != 0) Report(mD3D->SetRenderState(D3DRS_CLIPPING, 0), 1789);
    // ORIGINAL-BUG: the two interfaces the queries return are never released.
    IDirect3DVertexBuffer9 *buffer = nullptr;
    IDirect3DVertexDeclaration9 *decl = nullptr;
    mValidationVertices->QueryInterface(kVertexBufferId, reinterpret_cast<void **>(&buffer));
    declaration->QueryInterface(kDeclarationId, reinterpret_cast<void **>(&decl));
    const HRESULT hr = mD3D->ProcessVertices(0, 0, 1, buffer, decl, 0x800);
    if (FAILED(hr) && log) SayResult(ts2_rva_d9fba8, 2948, ts2_rva_d9fd04, hr);
    for (uint32_t s = 0; s < 8; ++s) {
        if (mWanted.stageStates[s][10] != s)
            Report(mD3D->SetTextureStageState(s, D3DTSS_TEXCOORDINDEX, mWanted.stageStates[s][10]), 1800);
        if (mWanted.stageStates[s][11] != 0)
            Report(mD3D->SetTextureStageState(s, D3DTSS_TEXTURETRANSFORMFLAGS, mWanted.stageStates[s][11]), 1805);
    }
    if (mWanted.clipping != 0) Report(mD3D->SetRenderState(D3DRS_CLIPPING, mWanted.clipping), 1811);
    return !FAILED(hr);
}

// Slot 28 (0x182220): the whole cached state against the device's current caps, then a one-triangle trial draw.
bool cDeviceStateDX::Validate(bool log)
{
    const char *const kFile = ts2_rva_d9fba8;
    Flush(kFlushAll);
    cIDeviceEnum *enumeration = static_cast<cIDeviceEnum *>(mDeviceEnum);
    const D3DCAPS9 *caps = enumeration->GetCurrentCaps();
    bool flag = true;
    const auto step = [&](bool (*validator)(cDeviceStateDX *, const D3DCAPS9 *, bool)) {
        const bool result = validator(this, caps, log);
        flag = flag && result;
    };
    step(VertexShaderDependent);
    step(StageChain);
    step(SamplerAddressing);
    step(NonPow2Textures);
    step(SamplerFilter);
    step(SamplerMipFilter);

    uint32_t textures = 0;
    for (uint32_t i = 0; i < 16; ++i) {
        IDirect3DBaseTexture9 *texture = mWanted.textures[i];
        if (!texture) continue;
        ++textures;
        const D3DRESOURCETYPE type = texture->GetType();
        if (type == D3DRTYPE_TEXTURE) continue;
        if (type == D3DRTYPE_VOLUMETEXTURE) {
            if (!(caps->TextureCaps & D3DPTEXTURECAPS_VOLUMEMAP)) {
                if (log) Say(kFile, 3015, ts2_rva_d9fd4c);
                flag = false;
            }
        } else if (type == D3DRTYPE_CUBETEXTURE) {
            if (!(caps->TextureCaps & D3DPTEXTURECAPS_CUBEMAP)) {
                if (log) Say(kFile, 3006, ts2_rva_d9fd28);
                flag = false;
            }
        } else {
            return false;
        }
    }
    if (!mWanted.pixelShader && textures > caps->MaxSimultaneousTextures) {
        if (log) Say(kFile, 3030, ts2_rva_d9fd70);
        flag = false;
    }

    uint32_t streams = 0, maxStride = 0, anyOffset = 0;
    for (uint32_t i = 0; i < 16; ++i) {
        const StreamSource &stream = mWanted.streams[i];
        if (stream.buffer) ++streams;
        if (stream.stride > maxStride) maxStride = stream.stride;
        anyOffset |= stream.offset;
        if (stream.buffer && mWanted.softwareVertexProcessing != 0) {
            D3DVERTEXBUFFER_DESC desc = {};
            const HRESULT hr = stream.buffer->GetDesc(&desc);
            if (FAILED(hr)) LogResult(hr, kFile, 3055);
            if (!(desc.Usage & D3DUSAGE_SOFTWAREPROCESSING)) {
                if (log) Say(kFile, 3059, ts2_rva_d9fd84, i);
                flag = false;
            }
        }
    }
    const uint32_t maxStreams = caps->MaxStreams == 0 ? 1 : caps->MaxStreams;
    if (streams > maxStreams || maxStride > caps->MaxStreamStride || (anyOffset != 0 && !(caps->DevCaps2 & 1))) {
        if (log) Say(kFile, 3071, ts2_rva_d9fdb8);
        flag = false;
    }

    if (mWanted.indices && mWanted.softwareVertexProcessing != 0) {
        D3DINDEXBUFFER_DESC desc = {};
        const HRESULT hr = mWanted.indices->GetDesc(&desc);
        if (FAILED(hr)) LogResult(hr, kFile, 3079);
        if (!(desc.Usage & D3DUSAGE_SOFTWAREPROCESSING)) {
            if (log) Say(kFile, 3083, ts2_rva_d9fe0c);
            return false;
        }
    }
    if (!flag) return false;

    if (!enumeration->HasFeature(1)) {
        DWORD passes = 0;
        const HRESULT hr = mD3D->ValidateDevice(&passes);
        if (hr != 0) {
            if (log) SayResult(kFile, 3114, ts2_rva_d9fe34, hr);
            return false;
        }
    }
    if (mWanted.vertexShader) return true;

    mDevice->BeginScene();
    HRESULT hr;
    if (mWanted.indices) {
        cIStaticVertexArray *held = mValidationIndices;
        if (!(held && held->IsCreated())) {
            const uint8_t hardware = enumeration->HasProcessingCap(0);
            held = CreateHeld(mValidationIndices, kIndexHeldClass, kIndexHeldIid);
            const bool made = held->Create(mDevice, 0x400u, hardware ? 1u : 2u);
            if (!made) {
                if (log) Say(kFile, 3147, ts2_rva_d9fe58);
                mDevice->EndScene();
                return false;
            }
            uint32_t *data = static_cast<uint32_t *>(held->Lock(1u, 0u, 0u));
            std::fill_n(data, 0x100, 0u);
            held->Unlock();
        }
        SetIndices(held);
        Flush(kFlushAll);
        hr = mD3D->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, 0, 0, 1, 0, 1);
    } else {
        Flush(kFlushAll);
        hr = mD3D->DrawPrimitive(D3DPT_TRIANGLELIST, 0, 1);
    }
    if (hr != 0 && log) SayResult(kFile, 3172, ts2_rva_d9fe7c, hr);
    mDevice->EndScene();
    return hr == 0;
}

// Slot 29 (0x1829d0): one state command (the engine's, as the command slot takes it) against the caps of the hardware
// or software processing set.
bool cDeviceStateDX::ValidateCommand(const void *command, bool hardware, bool log)
{
    const D3DCAPS9 *caps = static_cast<cIDeviceEnum *>(mDeviceEnum)->GetCaps(hardware);
    if (!caps) {
        if (log) Say(ts2_rva_d9fba8, 3209, ts2_rva_d9feb8, hardware ? ts2_rva_d9fea0 : ts2_rva_d9feac);
        return false;
    }
    return ValidateState(*static_cast<const cStateHeader *>(command), caps, log);
}

} // namespace nGZGraphic4
