#pragma once
// Third-party DirectX 9.0 SDK Update (Summer 2004) D3DX9 / DxErr9 external-imports seam (user decision 2026-12-10).
//
// The game links these 16 SDK functions statically (every RVA below is byte-matched in db/library-matches.jsonl).
// - Hooked builds (ts2host, difftest): each wrapper calls OriginalFunction<Fn, RVA>(), hitting the exact statically
//   linked SDK body in the game image (and allowing difftests to patch or stand in at the RVA).
// - Standalone image-free builds (standalone/owned_graphics.cpp): `/alternatename` redirects every `OriginalEntry<RVA>`
//   symbol below straight to the real SDK `_D3DX...@N` / `_DXGetErrorString9A@4` import, with zero image references.
// - Keeping all 16 third-party calls in this one seam header keeps cGraphicSystemDX, cShaderProgramsDX, and
//   cImageManipDX free of raw OriginalFunction<> calls while tools/cleancore.py reports the external-imports count
//   alongside the strict clean core.
#include "game/original.h"

#include <cstdint>

struct IDirect3DBaseTexture9;
struct IDirect3DDevice9;
struct IDirect3DSurface9;
struct IDirect3DTexture9;
struct tagPALETTEENTRY;
struct tagRECT;

namespace nGZGraphic4::d3dx {
struct ID3DXBuffer;
struct ID3DXConstantTable;
struct ID3DXFragmentLinker;
} // namespace nGZGraphic4::d3dx

namespace d3dx9 {

using nGZGraphic4::d3dx::ID3DXBuffer;
using nGZGraphic4::d3dx::ID3DXConstantTable;
using nGZGraphic4::d3dx::ID3DXFragmentLinker;

// ---- DxErr9 / mesh helpers (src/gz/cGraphicSystemDX.cpp) ----

inline const char *GetErrorString9A(long hr)
{
    return OriginalFunction<const char *(__stdcall *)(long), 0xd5663>()(hr);
}

inline long CreateMeshFVF(uint32_t faces, uint32_t vertices, uint32_t options, uint32_t fvf, IDirect3DDevice9 *device,
                          void **mesh)
{
    return OriginalFunction<long(__stdcall *)(uint32_t, uint32_t, uint32_t, uint32_t, IDirect3DDevice9 *, void **),
                            0x1c087>()(faces, vertices, options, fvf, device, mesh);
}

inline long OptimizeFaces(const void *indices, uint32_t faces, uint32_t vertices, int32_t indices32, uint32_t *remap)
{
    return OriginalFunction<long(__stdcall *)(const void *, uint32_t, uint32_t, int32_t, uint32_t *), 0x1c0e1>()(
        indices, faces, vertices, indices32, remap);
}

inline long OptimizeVertices(const void *indices, uint32_t faces, uint32_t vertices, int32_t indices32, uint32_t *remap)
{
    return OriginalFunction<long(__stdcall *)(const void *, uint32_t, uint32_t, int32_t, uint32_t *), 0x1546d>()(
        indices, faces, vertices, indices32, remap);
}

// ---- Shader compiler / fragment linker (src/gz/cShaderProgramsDX.cpp) ----

inline long AssembleShader(const char *text, unsigned int size, const void *defines, void *include, unsigned long flags,
                           ID3DXBuffer **shader, ID3DXBuffer **errors)
{
    using Fn = long(__stdcall *)(const char *, unsigned int, const void *, void *, unsigned long, ID3DXBuffer **,
                                 ID3DXBuffer **);
    return OriginalFunction<Fn, 0x1e89e>()(text, size, defines, include, flags, shader, errors);
}

inline long CompileShader(const char *text, unsigned int size, const void *defines, void *include, const char *entry,
                          const char *profile, unsigned long flags, ID3DXBuffer **shader, ID3DXBuffer **errors,
                          ID3DXConstantTable **constantTable)
{
    using Fn = long(__stdcall *)(const char *, unsigned int, const void *, void *, const char *, const char *,
                                 unsigned long, ID3DXBuffer **, ID3DXBuffer **, ID3DXConstantTable **);
    return OriginalFunction<Fn, 0x1e981>()(text, size, defines, include, entry, profile, flags, shader, errors,
                                           constantTable);
}

inline long GatherFragments(const char *text, unsigned int size, const void *defines, void *include, unsigned long flags,
                            ID3DXBuffer **fragments, ID3DXBuffer **errors)
{
    using Fn = long(__stdcall *)(const char *, unsigned int, const void *, void *, unsigned long, ID3DXBuffer **,
                                 ID3DXBuffer **);
    return OriginalFunction<Fn, 0x22220>()(text, size, defines, include, flags, fragments, errors);
}

inline long CreateFragmentLinker(IDirect3DDevice9 *device, unsigned int shaderCacheSize,
                                 ID3DXFragmentLinker **linker)
{
    using Fn = long(__stdcall *)(IDirect3DDevice9 *, unsigned int, ID3DXFragmentLinker **);
    return OriginalFunction<Fn, 0x28c0c>()(device, shaderCacheSize, linker);
}

inline long DisassembleShader(const unsigned long *function, int enableColorCode, const char *comments,
                              ID3DXBuffer **text)
{
    using Fn = long(__stdcall *)(const unsigned long *, int, const char *, ID3DXBuffer **);
    return OriginalFunction<Fn, 0x2168f>()(function, enableColorCode, comments, text);
}

inline long GetShaderConstantTable(const unsigned long *function, ID3DXConstantTable **table)
{
    using Fn = long(__stdcall *)(const unsigned long *, ID3DXConstantTable **);
    return OriginalFunction<Fn, 0x1eca8>()(function, table);
}

// ---- Surface / texture / normal-map helpers (src/gz/cImageManipDX.cpp) ----

inline long LoadSurfaceFromSurface(IDirect3DSurface9 *target, const tagPALETTEENTRY *targetPalette,
                                   const tagRECT *targetRect, IDirect3DSurface9 *source,
                                   const tagPALETTEENTRY *sourcePalette, const tagRECT *sourceRect, unsigned long filter,
                                   unsigned long colorKey)
{
    using Fn = long(__stdcall *)(IDirect3DSurface9 *, const tagPALETTEENTRY *, const tagRECT *, IDirect3DSurface9 *,
                                 const tagPALETTEENTRY *, const tagRECT *, unsigned long, unsigned long);
    return OriginalFunction<Fn, 0x1e310>()(target, targetPalette, targetRect, source, sourcePalette, sourceRect, filter,
                                           colorKey);
}

inline long LoadSurfaceFromMemory(IDirect3DSurface9 *target, const tagPALETTEENTRY *palette, const tagRECT *targetRect,
                                  const void *bits, uint32_t format, unsigned int pitch,
                                  const tagPALETTEENTRY *sourcePalette, const tagRECT *sourceRect, unsigned long filter,
                                  unsigned long colorKey)
{
    using Fn = long(__stdcall *)(IDirect3DSurface9 *, const tagPALETTEENTRY *, const tagRECT *, const void *, uint32_t,
                                 unsigned int, const tagPALETTEENTRY *, const tagRECT *, unsigned long, unsigned long);
    return OriginalFunction<Fn, 0x1d57c>()(target, palette, targetRect, bits, format, pitch, sourcePalette, sourceRect,
                                           filter, colorKey);
}

inline long LoadSurfaceFromFileInMemory(IDirect3DSurface9 *target, const tagPALETTEENTRY *palette,
                                        const tagRECT *targetRect, const void *data, unsigned int size,
                                        const tagRECT *sourceRect, unsigned long filter, unsigned long colorKey,
                                        void *imageInfo)
{
    using Fn = long(__stdcall *)(IDirect3DSurface9 *, const tagPALETTEENTRY *, const tagRECT *, const void *,
                                 unsigned int, const tagRECT *, unsigned long, unsigned long, void *);
    return OriginalFunction<Fn, 0x1e256>()(target, palette, targetRect, data, size, sourceRect, filter, colorKey,
                                           imageInfo);
}

inline long SaveSurfaceToFileA(const char *file, uint32_t fileFormat, IDirect3DSurface9 *surface,
                               const tagPALETTEENTRY *palette, const tagRECT *rect)
{
    using Fn = long(__stdcall *)(const char *, uint32_t, IDirect3DSurface9 *, const tagPALETTEENTRY *, const tagRECT *);
    return OriginalFunction<Fn, 0x1d73e>()(file, fileFormat, surface, palette, rect);
}

inline long FilterTexture(IDirect3DBaseTexture9 *texture, const tagPALETTEENTRY *palette, unsigned int srcLevel,
                          unsigned long filter)
{
    using Fn = long(__stdcall *)(IDirect3DBaseTexture9 *, const tagPALETTEENTRY *, unsigned int, unsigned long);
    return OriginalFunction<Fn, 0x1e5ac>()(texture, palette, srcLevel, filter);
}

inline long ComputeNormalMap(IDirect3DTexture9 *target, IDirect3DTexture9 *heights, const tagPALETTEENTRY *palette,
                             unsigned long flags, unsigned long channel, float amplitude)
{
    using Fn = long(__stdcall *)(IDirect3DTexture9 *, IDirect3DTexture9 *, const tagPALETTEENTRY *, unsigned long,
                                 unsigned long, float);
    return OriginalFunction<Fn, 0x1d884>()(target, heights, palette, flags, channel, amplitude);
}

} // namespace d3dx9
