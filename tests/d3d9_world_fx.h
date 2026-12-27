#pragma once
// d3d9world: a whole fake Direct3D 9 for a test that runs the real DX layer (cGraphicSystemDX, cDeviceDX, the resource
// classes) over it, as the game runs it over d3d9.dll (Milestone O(a), tests/sg_render_object_full.cpp).
//
//   d3d9world::Win32Passthrough win32(ctx);   // the image's user32 / gdi32 imports (and a few kernel32 ones) go to the
//                                             // real functions while it lives: the canvas makes a real (hidden) window
//   d3d9world::Direct3DPatch d3d(ctx);        // Direct3DCreate9 hands out the world's IDirect3D9 fake
//   per side: d3d9world::gWorld.BeginSide();  // after drawfx::ResetAll (drawfx::Side's build)
//             ... the code under test ...
//             d3d9world::gWorld.NoteEnd();     // every fake's references, the resources made
//
// The world (one adapter, one 800x600 X8R8G8B8 mode, Shader Model 2 caps) answers every question the same way on both
// sides, so the stream the code under test sends it is what is compared:
// - IDirect3D9 and the device are drawfx fakes over fx_d3d9's slot tables (every call logged with its arguments, by the
//   tables' argument kinds); the Create* slots hand out fakes from a pool, ids in creation order, each resource with its
//   own zeroed storage sized by its format. A Lock gives a pointer into the storage; the Unlock notes the storage's
//   FNV-1a hash ({id, level or face, hash}): the vertex, index and texel bytes the code wrote. Shaders note a hash of
//   their tokens, declarations their elements.
// - State the code reads back (render, texture-stage and sampler states, transforms) is kept as the code set it.
// - CreateDevice and Reset note their present parameters with the window handle left out (each side's canvas makes its
//   own window); the window handle itself logs as a registered token (Window()).
// - Not stood in: the GPU. Draws log their arguments and draw nothing; queries answer S_OK at once.
#include "difftest.h"
#include "drawfx_core.h"
#include "fx_d3d9.h"
#include "impfx.h"

#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstring>
#include <map>
#include <utility>
#include <vector>

namespace d3d9world {

using drawfx::Fake;

inline uint32_t Fnv(const void *data, size_t size)
{
    uint32_t h = 0x811c9dc5u;
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 0x01000193u;
    return h;
}

// Bytes per texel, or per 4x4 block for the DXT formats (blocks: true).
inline uint32_t FormatBytes(uint32_t format, bool &blocks)
{
    blocks = false;
    switch (format) {
    case D3DFMT_DXT1: blocks = true; return 8;
    case D3DFMT_DXT2: case D3DFMT_DXT3: case D3DFMT_DXT4: case D3DFMT_DXT5: blocks = true; return 16;
    case D3DFMT_R5G6B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_X4R4G4B4:
    case D3DFMT_A8L8: case D3DFMT_V8U8: case D3DFMT_L16: case D3DFMT_D16: case D3DFMT_D16_LOCKABLE: case D3DFMT_R16F:
        return 2;
    case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_L8: case D3DFMT_A4L4: case D3DFMT_R3G3B2: return 1;
    case D3DFMT_A16B16G16R16: case D3DFMT_A16B16G16R16F: case D3DFMT_G32R32F: return 8;
    case D3DFMT_A32B32G32R32F: return 16;
    default: return 4;
    }
}

// One level of a surface-like resource (a texture level, a cube face's level, a surface).
struct Level {
    uint32_t width, height, pitch, offset, size;
};
struct Resource {
    D3DRESOURCETYPE type;
    uint32_t format, usage, pool, faces, levels;
    std::vector<Level> level; // levels per face
    std::vector<uint8_t> bytes;
    uint32_t parent; // a surface of a texture: the texture's pool index + 1
    uint32_t sub;    // that surface's face * levels + level
    Fake *surfaces[6 * 16];
};

constexpr unsigned kPool = 4096;
constexpr uint32_t kD3DId = 0xd3d00001, kDeviceId = 0xd3d00002, kFirstPoolId = 0xd3d00100;
constexpr uint32_t kWindowTag = 0x4e000000; // the window handle's token (drawfx::AddRange)
constexpr uint32_t kDesktopTag = 0x4d000000; // the desktop window's (the device enumeration probes a device on it)

struct World {
    Fake d3d, device, swap, back, depth;
    Fake pool[kPool];
    Resource res[kPool];
    unsigned used = 0;
    D3DPRESENT_PARAMETERS present{};
    HWND focus = nullptr;
    std::map<uint32_t, uint32_t> renderStates, stageStates, samplerStates;
    std::map<uint32_t, D3DMATRIX> transforms;

    void BeginSide();
    void NoteEnd();
    Fake &New(D3DRESOURCETYPE type, uint32_t format, uint32_t usage, uint32_t pool, uint32_t width, uint32_t height,
              uint32_t levels, uint32_t faces, uint32_t bufferSize = 0);
    unsigned IndexOf(const Fake &f) const { return unsigned(&f - pool); }
};
inline World gWorld;

inline uint32_t &Out(uint32_t word) { return *reinterpret_cast<uint32_t *>(uintptr_t(word)); }
template <class T> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }
inline uint32_t HandOut(Fake &f, uint32_t outWord)
{
    ++f.refs;
    if (outWord) Out(outWord) = drawfx::P(&f);
    return D3D_OK;
}

// ---- IDirect3D9 ----
inline void FillCaps(D3DCAPS9 *caps)
{
    std::memset(caps, 0, sizeof(*caps));
    caps->DeviceType = D3DDEVTYPE_HAL;
    caps->AdapterOrdinal = 0;
    caps->Caps = 0x00020000;   // D3DCAPS_READ_SCANLINE
    caps->Caps2 = 0xe0020000;  // D3DCAPS2_CANAUTOGENMIPMAP | FULLSCREENGAMMA | DYNAMICTEXTURES | CANCALIBRATEGAMMA
    caps->Caps3 = 0x000003a0;
    caps->PresentationIntervals = 0x8000000f;
    caps->CursorCaps = 1;
    caps->DevCaps = 0x001bbef0; // HWTRANSFORMANDLIGHT, HWRASTERIZATION, DRAWPRIMITIVES2EX, ...
    caps->PrimitiveMiscCaps = 0x000ecef2;
    caps->RasterCaps = 0x07f32191;
    caps->ZCmpCaps = 0xff;
    caps->SrcBlendCaps = 0x3fff;
    caps->DestBlendCaps = 0x3fff;
    caps->AlphaCmpCaps = 0xff;
    caps->ShadeCaps = 0x00084208;
    caps->TextureCaps = 0x0001ecc5; // POW2 absent: any size
    caps->TextureFilterCaps = 0x03030700;
    caps->CubeTextureFilterCaps = 0x03030300;
    caps->VolumeTextureFilterCaps = 0x03030300;
    caps->TextureAddressCaps = 0x3f;
    caps->VolumeTextureAddressCaps = 0x3f;
    caps->LineCaps = 0x1f;
    caps->MaxTextureWidth = caps->MaxTextureHeight = 4096;
    caps->MaxVolumeExtent = 512;
    caps->MaxTextureRepeat = 8192;
    caps->MaxTextureAspectRatio = 4096;
    caps->MaxAnisotropy = 16;
    caps->MaxVertexW = 1e10f;
    caps->GuardBandLeft = caps->GuardBandTop = -1e8f;
    caps->GuardBandRight = caps->GuardBandBottom = 1e8f;
    caps->StencilCaps = 0x1ff;
    caps->FVFCaps = 0x00180008;
    caps->TextureOpCaps = 0x03ffffff;
    caps->MaxTextureBlendStages = 8;
    caps->MaxSimultaneousTextures = 8;
    caps->VertexProcessingCaps = 0x17b;
    caps->MaxActiveLights = 8;
    caps->MaxUserClipPlanes = 6;
    caps->MaxVertexBlendMatrices = 4;
    caps->MaxVertexBlendMatrixIndex = 0;
    caps->MaxPointSize = 256.0f;
    caps->MaxPrimitiveCount = 0x00ffffff;
    caps->MaxVertexIndex = 0x00ffffff;
    caps->MaxStreams = 16;
    caps->MaxStreamStride = 255;
    caps->VertexShaderVersion = D3DVS_VERSION(2, 0);
    caps->MaxVertexShaderConst = 256;
    caps->PixelShaderVersion = D3DPS_VERSION(2, 0);
    caps->PixelShader1xMaxValue = 65504.0f;
    caps->DevCaps2 = 0x51;
    caps->MasterAdapterOrdinal = 0;
    caps->AdapterOrdinalInGroup = 0;
    caps->NumberOfAdaptersInGroup = 1;
    caps->DeclTypes = 0x30f;
    caps->NumSimultaneousRTs = 1;
    caps->StretchRectFilterCaps = 0x03030000;
    caps->VS20Caps = {1, 24, 4, 1};
    caps->PS20Caps = {0, 32, 32, 96};
    caps->MaxVShaderInstructionsExecuted = 65535;
    caps->MaxPShaderInstructionsExecuted = 96;
    caps->MaxVertexShader30InstructionSlots = 0;
    caps->MaxPixelShader30InstructionSlots = 0;
}
inline void FillMode(D3DDISPLAYMODE *mode)
{
    mode->Width = 800;
    mode->Height = 600;
    mode->RefreshRate = 60;
    mode->Format = D3DFMT_X8R8G8B8;
}
inline void NotePresent(const char *label, const D3DPRESENT_PARAMETERS &pp)
{
    drawfx::Note(label, {pp.BackBufferWidth, pp.BackBufferHeight, uint32_t(pp.BackBufferFormat), pp.BackBufferCount,
                         uint32_t(pp.MultiSampleType), pp.MultiSampleQuality, uint32_t(pp.SwapEffect),
                         uint32_t(pp.hDeviceWindow != nullptr), uint32_t(pp.Windowed), uint32_t(pp.EnableAutoDepthStencil),
                         uint32_t(pp.AutoDepthStencilFormat), pp.Flags, pp.FullScreen_RefreshRateInHz,
                         pp.PresentationInterval});
}

namespace on {
inline uint32_t AdapterCount(Fake &, const uint32_t *) { return 1; }
inline uint32_t AdapterIdentifier(Fake &, const uint32_t *a)
{
    auto *id = At<D3DADAPTER_IDENTIFIER9>(a[2]);
    std::memset(id, 0, sizeof(*id));
    std::strcpy(id->Driver, "fake.dll");
    std::strcpy(id->Description, "Test adapter");
    std::strcpy(id->DeviceName, "\\\\.\\DISPLAY1");
    id->DriverVersion.QuadPart = 0x0006000e000a1234ll;
    id->VendorId = 0x10de;
    id->DeviceId = 0x0141;
    id->SubSysId = 0;
    id->Revision = 0xa2;
    id->WHQLLevel = 1;
    return D3D_OK;
}
inline uint32_t ModeCount(Fake &, const uint32_t *a) { return a[1] == D3DFMT_X8R8G8B8 ? 1u : 0u; }
inline uint32_t EnumModes(Fake &, const uint32_t *a)
{
    if (a[1] != D3DFMT_X8R8G8B8 || a[2] != 0) return D3DERR_INVALIDCALL;
    FillMode(At<D3DDISPLAYMODE>(a[3]));
    return D3D_OK;
}
inline uint32_t AdapterMode(Fake &, const uint32_t *a)
{
    FillMode(At<D3DDISPLAYMODE>(a[1]));
    return D3D_OK;
}
inline uint32_t MultiSample(Fake &, const uint32_t *a)
{
    if (a[4] != D3DMULTISAMPLE_NONE) return D3DERR_NOTAVAILABLE;
    if (a[5]) Out(a[5]) = 1;
    return D3D_OK;
}
inline uint32_t AdapterCaps(Fake &, const uint32_t *a)
{
    FillCaps(At<D3DCAPS9>(a[2]));
    return D3D_OK;
}
inline uint32_t AdapterMonitor(Fake &, const uint32_t *)
{
    return drawfx::P(::MonitorFromPoint(POINT{0, 0}, MONITOR_DEFAULTTOPRIMARY));
}
// A windowed device given a zero back-buffer width or height takes it from its window's client area, and D3D9 writes the
// size it chose back into the caller's present parameters.
inline void FillWindowedSize(D3DPRESENT_PARAMETERS &p, HWND focus)
{
    if (!p.Windowed || (p.BackBufferWidth && p.BackBufferHeight)) return;
    RECT r{};
    ::GetClientRect(p.hDeviceWindow ? p.hDeviceWindow : focus, &r);
    if (!p.BackBufferWidth) p.BackBufferWidth = UINT(r.right - r.left);
    if (!p.BackBufferHeight) p.BackBufferHeight = UINT(r.bottom - r.top);
}
inline uint32_t CreateDevice(Fake &, const uint32_t *a)
{
    gWorld.focus = reinterpret_cast<HWND>(uintptr_t(a[2]));
    FillWindowedSize(*At<D3DPRESENT_PARAMETERS>(a[4]), gWorld.focus);
    gWorld.present = *At<D3DPRESENT_PARAMETERS>(a[4]);
    NotePresent("create device present", gWorld.present);
    return HandOut(gWorld.device, a[5]);
}

// ---- the device ----
inline uint32_t TextureMem(Fake &, const uint32_t *) { return 256u << 20; }
inline uint32_t GetDirect3D(Fake &, const uint32_t *a) { return HandOut(gWorld.d3d, a[0]); }
inline uint32_t DeviceCaps(Fake &, const uint32_t *a)
{
    FillCaps(At<D3DCAPS9>(a[0]));
    return D3D_OK;
}
inline uint32_t DisplayMode(Fake &, const uint32_t *a)
{
    FillMode(At<D3DDISPLAYMODE>(a[1]));
    return D3D_OK;
}
inline uint32_t CreationParameters(Fake &, const uint32_t *a)
{
    auto *p = At<D3DDEVICE_CREATION_PARAMETERS>(a[0]);
    p->AdapterOrdinal = 0;
    p->DeviceType = D3DDEVTYPE_HAL;
    p->hFocusWindow = gWorld.focus;
    p->BehaviorFlags = D3DCREATE_HARDWARE_VERTEXPROCESSING;
    return D3D_OK;
}
inline uint32_t ResetDevice(Fake &, const uint32_t *a)
{
    FillWindowedSize(*At<D3DPRESENT_PARAMETERS>(a[0]), gWorld.focus);
    gWorld.present = *At<D3DPRESENT_PARAMETERS>(a[0]);
    NotePresent("reset present", gWorld.present);
    return D3D_OK;
}
inline uint32_t BackBuffer(Fake &, const uint32_t *a) { return HandOut(gWorld.back, a[3]); }
inline uint32_t SwapChain(Fake &, const uint32_t *a) { return a[0] == 0 ? HandOut(gWorld.swap, a[1]) : D3DERR_INVALIDCALL; }
inline uint32_t SwapBackBuffer(Fake &, const uint32_t *a) { return HandOut(gWorld.back, a[2]); }
inline uint32_t SwapGetPresentParameters(Fake &, const uint32_t *a)
{
    *At<D3DPRESENT_PARAMETERS>(a[0]) = gWorld.present;
    return D3D_OK;
}
// The device's own surfaces: the back buffer as the present parameters made it, the depth surface to match.
inline uint32_t DeviceSurfaceDesc(Fake &self, const uint32_t *a)
{
    auto *d = At<D3DSURFACE_DESC>(a[0]);
    const bool isBack = &self == &gWorld.back;
    const D3DPRESENT_PARAMETERS &p = gWorld.present;
    d->Format = isBack ? p.BackBufferFormat : p.AutoDepthStencilFormat;
    d->Type = D3DRTYPE_SURFACE;
    d->Usage = isBack ? D3DUSAGE_RENDERTARGET : D3DUSAGE_DEPTHSTENCIL;
    d->Pool = D3DPOOL_DEFAULT;
    d->MultiSampleType = p.MultiSampleType;
    d->MultiSampleQuality = p.MultiSampleQuality;
    d->Width = p.BackBufferWidth;
    d->Height = p.BackBufferHeight;
    return D3D_OK;
}
inline uint32_t RenderTarget(Fake &, const uint32_t *a) { return HandOut(gWorld.back, a[1]); }
inline uint32_t DepthSurface(Fake &, const uint32_t *a) { return HandOut(gWorld.depth, a[0]); }
inline uint32_t CreateTexture(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_TEXTURE, a[4], a[3], a[5], a[0], a[1], a[2], 1), a[6]);
}
inline uint32_t CreateCubeTexture(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_CUBETEXTURE, a[3], a[2], a[4], a[0], a[0], a[1], 6), a[5]);
}
inline uint32_t CreateVertexBuffer(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_VERTEXBUFFER, a[2], a[1], a[3], 0, 0, 1, 1, a[0]), a[4]);
}
inline uint32_t CreateIndexBuffer(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_INDEXBUFFER, a[2], a[1], a[3], 0, 0, 1, 1, a[0]), a[4]);
}
inline uint32_t CreateRenderTarget(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_SURFACE, a[2], D3DUSAGE_RENDERTARGET, D3DPOOL_DEFAULT, a[0], a[1], 1, 1), a[6]);
}
inline uint32_t CreateDepthStencil(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_SURFACE, a[2], D3DUSAGE_DEPTHSTENCIL, D3DPOOL_DEFAULT, a[0], a[1], 1, 1), a[6]);
}
inline uint32_t CreateOffscreen(Fake &, const uint32_t *a)
{
    return HandOut(gWorld.New(D3DRTYPE_SURFACE, a[2], 0, a[3], a[0], a[1], 1, 1), a[4]);
}
inline uint32_t CreateStateBlock(Fake &, const uint32_t *a);
inline uint32_t EndStateBlock(Fake &, const uint32_t *a);
inline uint32_t CreateDeclaration(Fake &, const uint32_t *a);
inline uint32_t CreateVertexShader(Fake &, const uint32_t *a);
inline uint32_t CreatePixelShader(Fake &, const uint32_t *a);
inline uint32_t CreateQuery(Fake &, const uint32_t *a);
inline uint32_t SetRenderState(Fake &, const uint32_t *a)
{
    gWorld.renderStates[a[0]] = a[1];
    return D3D_OK;
}
inline uint32_t GetRenderState(Fake &, const uint32_t *a)
{
    const auto it = gWorld.renderStates.find(a[0]);
    Out(a[1]) = it == gWorld.renderStates.end() ? 0 : it->second;
    return D3D_OK;
}
inline uint32_t SetStageState(Fake &, const uint32_t *a)
{
    gWorld.stageStates[a[0] << 8 | a[1]] = a[2];
    return D3D_OK;
}
inline uint32_t GetStageState(Fake &, const uint32_t *a)
{
    const auto it = gWorld.stageStates.find(a[0] << 8 | a[1]);
    Out(a[2]) = it == gWorld.stageStates.end() ? 0 : it->second;
    return D3D_OK;
}
inline uint32_t SetSamplerState(Fake &, const uint32_t *a)
{
    gWorld.samplerStates[a[0] << 8 | a[1]] = a[2];
    return D3D_OK;
}
inline uint32_t GetSamplerState(Fake &, const uint32_t *a)
{
    const auto it = gWorld.samplerStates.find(a[0] << 8 | a[1]);
    Out(a[2]) = it == gWorld.samplerStates.end() ? 0 : it->second;
    return D3D_OK;
}
inline uint32_t SetTransform(Fake &, const uint32_t *a)
{
    gWorld.transforms[a[0]] = *At<D3DMATRIX>(a[1]);
    return D3D_OK;
}
inline uint32_t GetTransform(Fake &, const uint32_t *a)
{
    const auto it = gWorld.transforms.find(a[0]);
    D3DMATRIX identity{};
    identity._11 = identity._22 = identity._33 = identity._44 = 1.0f;
    *At<D3DMATRIX>(a[1]) = it == gWorld.transforms.end() ? identity : it->second;
    return D3D_OK;
}

// ---- resources ----
inline Resource &Res(Fake &f) { return gWorld.res[gWorld.IndexOf(f)]; }
inline uint32_t Device(Fake &, const uint32_t *a) { return HandOut(gWorld.device, a[0]); }
inline uint32_t TypeOf(Fake &self, const uint32_t *) { return uint32_t(Res(self).type); }
// QueryInterface by GUID, as d3d9's resources answer it: IUnknown, IDirect3DResource9, IDirect3DBaseTexture9 for the
// texture types, and the resource's own interface (a cube texture is no IDirect3DTexture9). The fake's own
// QueryInterface matches iids by value, which a REFIID never is.
inline uint32_t ResourceQueryInterface(Fake &self, const uint32_t *a)
{
    const GUID &iid = *reinterpret_cast<const GUID *>(uintptr_t(a[0]));
    void **out = reinterpret_cast<void **>(uintptr_t(a[1]));
    const D3DRESOURCETYPE type = Res(self).type;
    const bool texture = type == D3DRTYPE_TEXTURE || type == D3DRTYPE_CUBETEXTURE;
    bool ok = iid == __uuidof(IUnknown);
    if (type <= D3DRTYPE_INDEXBUFFER) ok = ok || iid == __uuidof(IDirect3DResource9);
    if (texture) ok = ok || iid == __uuidof(IDirect3DBaseTexture9);
    switch (type) {
    case D3DRTYPE_TEXTURE: ok = ok || iid == __uuidof(IDirect3DTexture9); break;
    case D3DRTYPE_CUBETEXTURE: ok = ok || iid == __uuidof(IDirect3DCubeTexture9); break;
    case D3DRTYPE_SURFACE: ok = ok || iid == __uuidof(IDirect3DSurface9); break;
    case D3DRTYPE_VERTEXBUFFER: ok = ok || iid == __uuidof(IDirect3DVertexBuffer9); break;
    case D3DRTYPE_INDEXBUFFER: ok = ok || iid == __uuidof(IDirect3DIndexBuffer9); break;
    default: break;
    }
    if (!ok) {
        if (out) *out = nullptr;
        return uint32_t(E_NOINTERFACE);
    }
    ++self.refs;
    if (out) *out = &self;
    return uint32_t(S_OK);
}
inline uint32_t LevelCount(Fake &self, const uint32_t *) { return Res(self).levels; }
inline uint32_t Zero(Fake &, const uint32_t *) { return 0; }
inline void Describe(const Resource &r, const Level &l, D3DSURFACE_DESC *d)
{
    d->Format = D3DFORMAT(r.format);
    d->Type = D3DRTYPE_SURFACE;
    d->Usage = r.usage;
    d->Pool = D3DPOOL(r.pool);
    d->MultiSampleType = D3DMULTISAMPLE_NONE;
    d->MultiSampleQuality = 0;
    d->Width = l.width;
    d->Height = l.height;
}
inline uint32_t LevelDesc(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    if (a[0] >= r.levels) return D3DERR_INVALIDCALL;
    Describe(r, r.level[a[0]], At<D3DSURFACE_DESC>(a[1]));
    return D3D_OK;
}
inline uint32_t Lock(Resource &r, unsigned sub, uint32_t lockedWord)
{
    if (sub >= r.level.size()) return D3DERR_INVALIDCALL;
    auto *locked = At<D3DLOCKED_RECT>(lockedWord);
    locked->Pitch = INT(r.level[sub].pitch);
    locked->pBits = r.bytes.data() + r.level[sub].offset;
    return D3D_OK;
}
inline uint32_t Unlock(Fake &self, Resource &r, unsigned sub)
{
    if (sub >= r.level.size()) return D3DERR_INVALIDCALL;
    drawfx::Note("texels", {self.id, sub, Fnv(r.bytes.data() + r.level[sub].offset, r.level[sub].size)});
    return D3D_OK;
}
// A level (or a cube face's level) as a surface fake of its own, made once.
inline uint32_t SurfaceOf(Fake &self, unsigned sub, uint32_t outWord)
{
    Resource &r = Res(self);
    if (sub >= r.level.size()) return D3DERR_INVALIDCALL;
    if (!r.surfaces[sub]) {
        const Level l = r.level[sub];
        Fake &s = gWorld.New(D3DRTYPE_SURFACE, r.format, r.usage, r.pool, l.width, l.height, 1, 1);
        Resource &sr = Res(s);
        sr.parent = gWorld.IndexOf(self) + 1;
        sr.sub = sub;
        r.surfaces[sub] = &s;
        s.refs = 1000; // owned by the texture: its references are the callers'
    }
    return HandOut(*r.surfaces[sub], outWord);
}
// A surface's bytes: its own, or its texture's level.
inline Resource &Backing(Fake &self, unsigned &sub)
{
    Resource &r = Res(self);
    sub = 0;
    if (!r.parent) return r;
    sub = r.sub;
    return gWorld.res[r.parent - 1];
}
inline uint32_t TextureSurface(Fake &self, const uint32_t *a) { return SurfaceOf(self, a[0], a[1]); }
inline uint32_t TextureLock(Fake &self, const uint32_t *a) { return Lock(Res(self), a[0], a[1]); }
inline uint32_t TextureUnlock(Fake &self, const uint32_t *a) { return Unlock(self, Res(self), a[0]); }
inline uint32_t CubeSurface(Fake &self, const uint32_t *a) { return SurfaceOf(self, a[0] * Res(self).levels + a[1], a[2]); }
inline uint32_t CubeLock(Fake &self, const uint32_t *a) { return Lock(Res(self), a[0] * Res(self).levels + a[1], a[2]); }
inline uint32_t CubeUnlock(Fake &self, const uint32_t *a) { return Unlock(self, Res(self), a[0] * Res(self).levels + a[1]); }
inline uint32_t SurfaceDesc(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    Describe(r, r.level[0], At<D3DSURFACE_DESC>(a[0]));
    return D3D_OK;
}
inline uint32_t SurfaceLock(Fake &self, const uint32_t *a)
{
    unsigned sub;
    Resource &r = Backing(self, sub);
    return Lock(r, sub, a[0]);
}
inline uint32_t SurfaceUnlock(Fake &self, const uint32_t *)
{
    unsigned sub;
    Resource &r = Backing(self, sub);
    Fake &owner = Res(self).parent ? gWorld.pool[Res(self).parent - 1] : self;
    return Unlock(owner, r, sub);
}
inline uint32_t SurfaceContainer(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    if (!r.parent) return E_NOINTERFACE;
    return HandOut(gWorld.pool[r.parent - 1], a[1]);
}
inline uint32_t BufferLock(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    if (a[0] > r.bytes.size()) return D3DERR_INVALIDCALL;
    Out(a[2]) = drawfx::P(r.bytes.data() + a[0]);
    return D3D_OK;
}
inline uint32_t BufferUnlock(Fake &self, const uint32_t *)
{
    Resource &r = Res(self);
    drawfx::Note(r.type == D3DRTYPE_VERTEXBUFFER ? "vertices" : "indices", {self.id, Fnv(r.bytes.data(), r.bytes.size())});
    return D3D_OK;
}
inline uint32_t VertexBufferDesc(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    auto *d = At<D3DVERTEXBUFFER_DESC>(a[0]);
    d->Format = D3DFMT_VERTEXDATA;
    d->Type = D3DRTYPE_VERTEXBUFFER;
    d->Usage = r.usage;
    d->Pool = D3DPOOL(r.pool);
    d->Size = UINT(r.bytes.size());
    d->FVF = r.format;
    return D3D_OK;
}
inline uint32_t IndexBufferDesc(Fake &self, const uint32_t *a)
{
    Resource &r = Res(self);
    auto *d = At<D3DINDEXBUFFER_DESC>(a[0]);
    d->Format = D3DFORMAT(r.format);
    d->Type = D3DRTYPE_INDEXBUFFER;
    d->Usage = r.usage;
    d->Pool = D3DPOOL(r.pool);
    d->Size = UINT(r.bytes.size());
    return D3D_OK;
}
inline uint32_t QueryData(Fake &, const uint32_t *a)
{
    if (a[0] && a[1]) std::memset(At<uint8_t>(a[0]), 0xff, a[1] < 4 ? a[1] : 4); // an event query's TRUE
    return S_OK;
}
inline uint32_t QueryDataSize(Fake &, const uint32_t *) { return 4; }
inline uint32_t QueryType(Fake &self, const uint32_t *) { return self.value[0]; }

inline uint32_t CreateStateBlock(Fake &, const uint32_t *a)
{
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x101), a[0], 0, 0, 0, 0, 0, 0);
    return HandOut(f, a[1]);
}
inline uint32_t EndStateBlock(Fake &, const uint32_t *a)
{
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x101), 0, 0, 0, 0, 0, 0, 0);
    return HandOut(f, a[0]);
}
inline uint32_t CreateDeclaration(Fake &, const uint32_t *a)
{
    std::vector<uint32_t> words;
    for (const auto *e = At<D3DVERTEXELEMENT9>(a[0]); e->Stream != 0xff; ++e) {
        words.push_back(e->Stream << 16 | e->Offset);
        words.push_back(uint32_t(e->Type) << 24 | uint32_t(e->Method) << 16 | uint32_t(e->Usage) << 8 | e->UsageIndex);
    }
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x102), 0, 0, 0, 0, 0, 0, 0);
    drawfx::Note("declaration", {f.id, uint32_t(words.size() / 2), Fnv(words.data(), words.size() * 4)});
    return HandOut(f, a[1]);
}
inline uint32_t ShaderTokens(const uint32_t *tokens)
{
    size_t n = 0;
    while (tokens[n] != 0x0000ffff) ++n;
    return Fnv(tokens, (n + 1) * 4);
}
inline uint32_t CreateVertexShader(Fake &, const uint32_t *a)
{
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x103), 0, 0, 0, 0, 0, 0, 0);
    drawfx::Note("vertex shader", {f.id, ShaderTokens(At<uint32_t>(a[0]))});
    return HandOut(f, a[1]);
}
inline uint32_t CreatePixelShader(Fake &, const uint32_t *a)
{
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x104), 0, 0, 0, 0, 0, 0, 0);
    drawfx::Note("pixel shader", {f.id, ShaderTokens(At<uint32_t>(a[0]))});
    return HandOut(f, a[1]);
}
inline uint32_t CreateQuery(Fake &, const uint32_t *a)
{
    if (!a[1]) return D3D_OK; // the support question
    Fake &f = gWorld.New(D3DRESOURCETYPE(0x105), a[0], 0, 0, 0, 0, 0, 0);
    f.value[0] = a[0];
    return HandOut(f, a[1]);
}
} // namespace on

// A new pool fake of the right interface; storage for a surface-like resource or a buffer, zeroed.
inline Fake &World::New(D3DRESOURCETYPE type, uint32_t format, uint32_t usage, uint32_t poolKind, uint32_t width,
                        uint32_t height, uint32_t levels, uint32_t faces, uint32_t bufferSize)
{
    difftest::NotCounted bookkeeping;
    if (used == kPool) {
        drawfx::gErrors.emplace_back("d3d9world: the resource pool is full");
        used = kPool - 1;
    }
    const unsigned i = used++;
    Fake &f = pool[i];
    Resource &r = res[i];
    r = Resource{};
    r.type = type;
    r.format = format;
    r.usage = usage;
    r.pool = poolKind;
    r.faces = faces;
    const uint32_t id = kFirstPoolId + i;
    switch (type) {
    case D3DRTYPE_TEXTURE: f.Reset<fx_d3d9::IDirect3DTexture9>(id); break;
    case D3DRTYPE_CUBETEXTURE: f.Reset<fx_d3d9::IDirect3DCubeTexture9>(id); break;
    case D3DRTYPE_SURFACE: f.Reset<fx_d3d9::IDirect3DSurface9>(id); break;
    case D3DRTYPE_VERTEXBUFFER: f.Reset<fx_d3d9::IDirect3DVertexBuffer9>(id); break;
    case D3DRTYPE_INDEXBUFFER: f.Reset<fx_d3d9::IDirect3DIndexBuffer9>(id); break;
    case 0x101: f.Reset<fx_d3d9::IDirect3DStateBlock9>(id); break;
    case 0x102: f.Reset<fx_d3d9::IDirect3DVertexDeclaration9>(id); break;
    case 0x103: f.Reset<fx_d3d9::IDirect3DVertexShader9>(id); break;
    case 0x104: f.Reset<fx_d3d9::IDirect3DPixelShader9>(id); break;
    default: f.Reset<fx_d3d9::IDirect3DQuery9>(id); break;
    }
    if (type <= D3DRTYPE_INDEXBUFFER) f.On(0, on::ResourceQueryInterface);
    if (type == D3DRTYPE_VERTEXBUFFER || type == D3DRTYPE_INDEXBUFFER) {
        r.levels = 1;
        r.bytes.assign(bufferSize, 0);
        r.level.push_back({bufferSize, 1, bufferSize, 0, bufferSize});
        f.On(3, on::Device);
        f.On(10, on::TypeOf);
        f.On(11, on::BufferLock);
        f.On(12, on::BufferUnlock);
        f.On(13, type == D3DRTYPE_VERTEXBUFFER ? on::VertexBufferDesc : on::IndexBufferDesc);
        return f;
    }
    if (type == D3DRTYPE_TEXTURE || type == D3DRTYPE_CUBETEXTURE || type == D3DRTYPE_SURFACE) {
        if (!levels) {
            levels = 1;
            for (uint32_t s = width > height ? width : height; s > 1; s >>= 1) ++levels;
        }
        if (levels > 16) levels = 16;
        r.levels = levels;
        bool blocks;
        const uint32_t bpp = FormatBytes(format, blocks);
        uint32_t offset = 0;
        for (uint32_t face = 0; face < faces; ++face)
            for (uint32_t l = 0; l < levels; ++l) {
                const uint32_t w = width >> l ? width >> l : 1, h = height >> l ? height >> l : 1;
                const uint32_t pitch = blocks ? ((w + 3) / 4) * bpp : w * bpp;
                const uint32_t rows = blocks ? (h + 3) / 4 : h;
                r.level.push_back({w, h, pitch, offset, pitch * rows});
                offset += pitch * rows;
            }
        r.bytes.assign(offset, 0);
        f.On(3, on::Device);
        f.On(10, on::TypeOf);
        if (type == D3DRTYPE_SURFACE) {
            f.On(11, on::SurfaceContainer);
            f.On(12, on::SurfaceDesc);
            f.On(13, on::SurfaceLock);
            f.On(14, on::SurfaceUnlock);
        } else {
            f.On(13, on::LevelCount);
            f.On(17, on::LevelDesc);
            f.On(18, type == D3DRTYPE_TEXTURE ? on::TextureSurface : on::CubeSurface);
            f.On(19, type == D3DRTYPE_TEXTURE ? on::TextureLock : on::CubeLock);
            f.On(20, type == D3DRTYPE_TEXTURE ? on::TextureUnlock : on::CubeUnlock);
        }
        return f;
    }
    if (type == 0x105) {
        f.On(4, on::QueryType);
        f.On(5, on::QueryDataSize);
        f.On(7, on::QueryData);
    }
    return f;
}

inline void World::BeginSide()
{
    difftest::NotCounted bookkeeping;
    namespace dev = fx_d3d9::dev;
    for (unsigned i = 0; i < used; ++i) res[i] = Resource{};
    used = 0;
    present = {};
    focus = nullptr;
    renderStates.clear();
    stageStates.clear();
    samplerStates.clear();
    transforms.clear();

    d3d.Reset<fx_d3d9::IDirect3D9>(kD3DId);
    d3d.On(4, on::AdapterCount);
    d3d.On(5, on::AdapterIdentifier);
    d3d.On(6, on::ModeCount);
    d3d.On(7, on::EnumModes);
    d3d.On(8, on::AdapterMode);
    d3d.On(11, on::MultiSample);
    d3d.On(14, on::AdapterCaps);
    d3d.On(15, on::AdapterMonitor);
    d3d.On(16, on::CreateDevice);
    // CreateDevice's focus window as an address (each side's canvas has its own window; Window() names it).
    d3d.settledKinds[16] = "uuauaa";

    device.Reset<fx_d3d9::IDirect3DDevice9>(kDeviceId);
    device.On(dev::GetAvailableTextureMem, on::TextureMem);
    device.On(dev::GetDirect3D, on::GetDirect3D);
    device.On(dev::GetDeviceCaps, on::DeviceCaps);
    device.On(dev::GetDisplayMode, on::DisplayMode);
    device.On(dev::GetCreationParameters, on::CreationParameters);
    device.On(dev::Reset, on::ResetDevice);
    device.On(dev::GetBackBuffer, on::BackBuffer);
    device.On(dev::GetSwapChain, on::SwapChain);
    device.On(dev::CreateTexture, on::CreateTexture);
    device.On(dev::CreateCubeTexture, on::CreateCubeTexture);
    device.On(dev::CreateVertexBuffer, on::CreateVertexBuffer);
    device.On(dev::CreateIndexBuffer, on::CreateIndexBuffer);
    device.On(dev::CreateRenderTarget, on::CreateRenderTarget);
    device.On(dev::CreateDepthStencilSurface, on::CreateDepthStencil);
    device.On(dev::CreateOffscreenPlainSurface, on::CreateOffscreen);
    device.On(dev::GetRenderTarget, on::RenderTarget);
    device.On(dev::GetDepthStencilSurface, on::DepthSurface);
    device.On(dev::SetRenderState, on::SetRenderState);
    device.On(dev::GetRenderState, on::GetRenderState);
    device.On(dev::SetTextureStageState, on::SetStageState);
    device.On(dev::GetTextureStageState, on::GetStageState);
    device.On(dev::SetSamplerState, on::SetSamplerState);
    device.On(dev::GetSamplerState, on::GetSamplerState);
    device.On(dev::SetTransform, on::SetTransform);
    device.On(dev::GetTransform, on::GetTransform);
    device.On(dev::CreateStateBlock, on::CreateStateBlock);
    device.On(dev::EndStateBlock, on::EndStateBlock);
    device.On(dev::CreateVertexDeclaration, on::CreateDeclaration);
    device.On(dev::CreateVertexShader, on::CreateVertexShader);
    device.On(dev::CreatePixelShader, on::CreatePixelShader);
    device.On(dev::CreateQuery, on::CreateQuery);

    // The back buffer and the depth surface: the device's own, 256 x 256 (the canvas's client size).
    back.Reset<fx_d3d9::IDirect3DSurface9>(0xd3d00003);
    depth.Reset<fx_d3d9::IDirect3DSurface9>(0xd3d00004);
    back.On(12, on::DeviceSurfaceDesc);
    depth.On(12, on::DeviceSurfaceDesc);
    swap.Reset<fx_d3d9::IDirect3DSwapChain9>(0xd3d00005);
    swap.On(5, on::SwapBackBuffer);
    swap.On(9, on::SwapGetPresentParameters);
}

// Each fake's references past what the world holds (0: every reference the code took is released), and how many
// resources were made.
inline void World::NoteEnd()
{
    drawfx::Note("d3d references", {uint32_t(d3d.refs - 1000), uint32_t(device.refs - 1000), uint32_t(swap.refs - 1000),
                                    uint32_t(back.refs - 1000), uint32_t(depth.refs - 1000)});
    drawfx::Note("resources made", used);
    for (unsigned i = 0; i < used; ++i)
        if (pool[i].refs != 1000) drawfx::Note("resource still held", {pool[i].id, uint32_t(pool[i].refs - 1000)});
}

// ---- the imports ----
// Patches IAT cells of the mapped image to real functions; every cell is restored when it goes.
class IatPatches {
public:
    IatPatches() = default;
    IatPatches(const IatPatches &) = delete;
    IatPatches &operator=(const IatPatches &) = delete;
    ~IatPatches()
    {
        for (auto it = saved_.rbegin(); it != saved_.rend(); ++it) *GameAddress<void *>(it->first) = it->second;
    }
    void Set(uint32_t rva, void *fn)
    {
        saved_.emplace_back(rva, *GameAddress<void *>(rva));
        *GameAddress<void *>(rva) = fn;
    }

private:
    std::vector<std::pair<uint32_t, void *>> saved_;
};

// The window imports to the real functions: every user32 and gdi32 import but the message boxes (a box would wait for a
// person), and the process-local kernel32 ones the framework layer's start-up asks for.
class Win32Passthrough : public IatPatches {
public:
    Win32Passthrough()
    {
        auto *base = GameAddress<uint8_t>(0);
        const auto *dos = reinterpret_cast<const IMAGE_DOS_HEADER *>(base);
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + dos->e_lfanew);
        const IMAGE_DATA_DIRECTORY &dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_IMPORT];
        // Beyond the harness's own passthrough list (harness/image.cpp): process-local synchronisation (the event
        // system's events and D3DX's lock), the locale and the module's resources (the canvas's icon).
        static const char *const kKernel[] = {"CreateEventA", "CreateEventW", "SetEvent", "ResetEvent", "CloseHandle",
                                              "WaitForSingleObject", "WaitForMultipleObjects", "Sleep",
                                              "CreateMutexA", "CreateMutexW", "ReleaseMutex", "CreateSemaphoreA",
                                              "ReleaseSemaphore", "GetLocaleInfoA", "EnumResourceNamesA", "EnumResourceNamesW",
                                              "FindResourceA", "FindResourceW", "LoadResource", "LockResource",
                                              "SizeofResource",
                                              // the D3DX shader assembler's lock (D3DXShader::Enter/Leave, 0x42819)
                                              "InitializeCriticalSection", "EnterCriticalSection",
                                              "LeaveCriticalSection", "DeleteCriticalSection",
                                              "InterlockedCompareExchange", "InterlockedExchange"};
        for (auto *d = reinterpret_cast<const IMAGE_IMPORT_DESCRIPTOR *>(base + ImportsRva(dir)); d->Name; ++d) {
            const char *dll = reinterpret_cast<const char *>(base + d->Name);
            const bool user = _stricmp(dll, "user32.dll") == 0, gdi = _stricmp(dll, "gdi32.dll") == 0,
                       kernel = _stricmp(dll, "kernel32.dll") == 0;
            if (_stricmp(dll, "advapi32.dll") == 0 && d->OriginalFirstThunk) {
                // D3DX's settings lookups (GetD3DRegValue, isMMXprocessor) open keys under HKLM: none, as on a machine
                // without Direct3D debug settings, so both sides read the same defaults whatever this machine has.
                const auto *names = reinterpret_cast<const IMAGE_THUNK_DATA32 *>(base + d->OriginalFirstThunk);
                for (uint32_t i = 0; names[i].u1.AddressOfData; ++i) {
                    if (IMAGE_SNAP_BY_ORDINAL32(names[i].u1.Ordinal)) continue;
                    const char *name = reinterpret_cast<const char *>(
                        reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names[i].u1.AddressOfData)->Name);
                    if (std::strcmp(name, "RegOpenKeyA") == 0) Set(d->FirstThunk + i * 4, reinterpret_cast<void *>(&NoKey));
                    if (std::strcmp(name, "RegOpenKeyExA") == 0) Set(d->FirstThunk + i * 4, reinterpret_cast<void *>(&NoKeyEx));
                }
                continue;
            }
            if ((!user && !gdi && !kernel) || !d->OriginalFirstThunk) continue;
            const HMODULE module = ::LoadLibraryA(dll);
            const auto *names = reinterpret_cast<const IMAGE_THUNK_DATA32 *>(base + d->OriginalFirstThunk);
            for (uint32_t i = 0; names[i].u1.AddressOfData; ++i) {
                if (IMAGE_SNAP_BY_ORDINAL32(names[i].u1.Ordinal)) continue;
                const char *name = reinterpret_cast<const char *>(
                    reinterpret_cast<const IMAGE_IMPORT_BY_NAME *>(base + names[i].u1.AddressOfData)->Name);
                if (std::strncmp(name, "MessageBox", 10) == 0) continue;
                if (user && QuietWindow(d->FirstThunk + i * 4, name)) continue;
                if (kernel && std::strcmp(name, "SetThreadExecutionState") == 0) {
                    // Power state is system-wide: answer "was continuous only" without touching it.
                    Set(d->FirstThunk + i * 4, reinterpret_cast<void *>(&QuietExecutionState));
                    continue;
                }
                if (kernel && std::strcmp(name, "LoadLibraryA") == 0) {
                    // D3DX's shader validator (Direct3DShaderValidatorCreate9) and debug mute load d3d9.dll by name:
                    // the real module (process-local code; the device itself stays the world's fake).
                    Set(d->FirstThunk + i * 4, reinterpret_cast<void *>(&D3d9Only));
                    continue;
                }
                if (kernel) {
                    bool listed = false;
                    for (const char *k : kKernel) listed = listed || std::strcmp(k, name) == 0;
                    if (!listed) continue;
                }
                if (void *fn = reinterpret_cast<void *>(::GetProcAddress(module, name))) Set(d->FirstThunk + i * 4, fn);
            }
        }
    }

private:
    // The canvas's window, shown without taking activation. Whether a newly shown window is activated depends on
    // whether the test process may take the foreground (a console run may; a run from a background job may not). The
    // first side's window would get WM_ACTIVATE / WM_ACTIVATEAPP and the second's not, and the canvas asks the framework
    // for its service on each. So the window is created hidden, the activating show commands become their
    // non-activating twins, SetWindowPos never activates, and SetActiveWindow (the canvas's SetActive) leaves the active
    // window as it is: only the process's first window would also take the foreground, and lose it again at teardown.
    // No window ever activates, on both sides alike.
    bool QuietWindow(uint32_t cell, const char *name)
    {
        void *fn = nullptr;
        if (std::strcmp(name, "CreateWindowExA") == 0) fn = reinterpret_cast<void *>(&CreateHiddenA);
        if (std::strcmp(name, "CreateWindowExW") == 0) fn = reinterpret_cast<void *>(&CreateHiddenW);
        if (std::strcmp(name, "ShowWindow") == 0) fn = reinterpret_cast<void *>(&ShowQuietly);
        if (std::strcmp(name, "SetWindowPos") == 0) fn = reinterpret_cast<void *>(&PlaceQuietly);
        if (std::strcmp(name, "SetActiveWindow") == 0) fn = reinterpret_cast<void *>(&KeepActive);
        if (fn) Set(cell, fn);
        return fn != nullptr;
    }
    static HWND __stdcall CreateHiddenA(DWORD exStyle, const char *cls, const char *title, DWORD style, int x, int y,
                                        int w, int h, HWND parent, HMENU menu, HINSTANCE instance, void *param)
    {
        return ::CreateWindowExA(exStyle, cls, title, style & ~WS_VISIBLE, x, y, w, h, parent, menu, instance, param);
    }
    static HWND __stdcall CreateHiddenW(DWORD exStyle, const wchar_t *cls, const wchar_t *title, DWORD style, int x, int y,
                                        int w, int h, HWND parent, HMENU menu, HINSTANCE instance, void *param)
    {
        return ::CreateWindowExW(exStyle, cls, title, style & ~WS_VISIBLE, x, y, w, h, parent, menu, instance, param);
    }
    static BOOL __stdcall ShowQuietly(HWND window, int command)
    {
        switch (command) {
        case SW_SHOWNORMAL:
        case SW_SHOWDEFAULT:
        case SW_RESTORE: command = SW_SHOWNOACTIVATE; break;
        case SW_SHOW: command = SW_SHOWNA; break;
        case SW_SHOWMINIMIZED: command = SW_SHOWMINNOACTIVE; break;
        default: break; // hide, the no-activate kinds, and maximize (which has no non-activating twin)
        }
        return ::ShowWindow(window, command);
    }
    static BOOL __stdcall PlaceQuietly(HWND window, HWND after, int x, int y, int w, int h, UINT flags)
    {
        return ::SetWindowPos(window, after, x, y, w, h, flags | SWP_NOACTIVATE);
    }
    static HWND __stdcall KeepActive(HWND) { return ::GetActiveWindow(); }
    static EXECUTION_STATE __stdcall QuietExecutionState(EXECUTION_STATE) { return ES_CONTINUOUS; }
    static LONG __stdcall NoKey(HKEY, const char *, HKEY *out)
    {
        if (out) *out = nullptr;
        return ERROR_FILE_NOT_FOUND;
    }
    static LONG __stdcall NoKeyEx(HKEY, const char *, DWORD, REGSAM, HKEY *out)
    {
        if (out) *out = nullptr;
        return ERROR_FILE_NOT_FOUND;
    }
    static HMODULE __stdcall D3d9Only(const char *name)
    {
        if (name && _stricmp(name, "d3d9.dll") == 0) return ::LoadLibraryA(name);
        ::SetLastError(ERROR_MOD_NOT_FOUND);
        return nullptr;
    }
    static uint32_t ImportsRva(const IMAGE_DATA_DIRECTORY &dir) { return dir.VirtualAddress; }
};

// Direct3DCreate9 hands out the world's IDirect3D9 (counted, as d3d9.dll's is).
inline IDirect3D9 *__stdcall FakeDirect3DCreate9(UINT sdk)
{
    drawfx::Note("Direct3DCreate9", sdk);
    ++gWorld.d3d.refs;
    return reinterpret_cast<IDirect3D9 *>(&gWorld.d3d);
}
class Direct3DPatch : public IatPatches {
public:
    Direct3DPatch() { Set(impfx::FindImport("Direct3DCreate9"), reinterpret_cast<void *>(&FakeDirect3DCreate9)); }
};

// The window handle as a token in the log (a canvas's window is each side's own).
inline void Window(void *hwnd) { drawfx::AddRange(hwnd, 1, kWindowTag); }
// The desktop window as a token too: the device enumeration's probe device is created on it.
inline void Desktop() { drawfx::AddRange(::GetDesktopWindow(), 1, kDesktopTag); }

} // namespace d3d9world
