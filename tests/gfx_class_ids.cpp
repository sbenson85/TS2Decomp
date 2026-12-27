// Differential test of the graphics COM directors' class id functions (src/gz/GraphicsClassIds.h): each original is
// called with no arguments and its eax compared with ours. Also checks the id each returns against the class's creator
// pairing listed in the header (the constant in the comment), so a mistyped id fails even if both sides were patched.
#include "difftest.h"

#include "gz/GraphicsClassIds.h"

namespace {
struct IdCase {
    uint32_t rva;
    uint32_t (*ours)();
    uint32_t id;
    const char *name;
};

const IdCase kCases[] = {
    {0x147760, gfxclassid::cGZGraphicSystemId, 0x20732180, "cGZGraphicSystem"},
    {0x1496b0, gfxclassid::cGZCanvasId, 0x445fabbb, "cGZCanvas"},
    {0x14f320, gfxclassid::cDraw2DSystemServiceId, 0x4c9282f8, "cDraw2DSystemService"},
    {0x153a10, gfxclassid::Class_dc012582Id, 0xdc012582, "Class_dc012582"},
    {0x153a20, gfxclassid::Class_9c1d3c77Id, 0x9c1d3c77, "Class_9c1d3c77"},
    {0x153a30, gfxclassid::Class_5c0ac4afId, 0x5c0ac4af, "Class_5c0ac4af"},
    {0x155e10, gfxclassid::cCanvasW32Id, 0xbb637286, "cCanvasW32"},
    {0x159a20, gfxclassid::cGraphicSystemDXId, 0x855227cd, "cGraphicSystemDX"},
    {0x154610, gfxclassid::cDisplayMonitorW32Id, 0x7b64ce01, "cDisplayMonitorW32"},
    {0x15eb00, gfxclassid::cPixelFormatIteratorId, 0xbb782354, "cPixelFormatIterator"},
    {0x161e70, gfxclassid::cImageSurfaceDXId, 0x3b75b71b, "cImageSurfaceDX"},
    {0x161e60, gfxclassid::cDepthStencilSurfaceDXId, 0x7b75b73a, "cDepthStencilSurfaceDX"},
    {0x161e90, gfxclassid::cRenderTargetDXId, 0x5b75b757, "cRenderTargetDX"},
    {0x161e80, gfxclassid::cLockableRenderTargetDXId, 0x4dee64d7, "cLockableRenderTargetDX"},
    {0x1636b0, gfxclassid::cTextureDXId, 0xbb892198, "cTextureDX"},
    {0x164950, gfxclassid::cCubeTextureDXId, 0xe944343d, "cCubeTextureDX"},
    {0x166080, gfxclassid::cStaticVertexComponentArrayDXId, 0x3bffec52, "cStaticVertexComponentArrayDX"},
    {0x166060, gfxclassid::cDynamicVertexComponentArrayDXId, 0xbbfffce5, "cDynamicVertexComponentArrayDX"},
    {0x166090, gfxclassid::cStaticVertexIndexArrayDXId, 0x9bfff0ea, "cStaticVertexIndexArrayDX"},
    {0x166070, gfxclassid::cDynamicVertexIndexArrayDXId, 0x9c043807, "cDynamicVertexIndexArrayDX"},
    {0x8bf910, gfxclassid::cGZDrawContextId, 0x0ae6320e, "cGZDrawContext"},
    {0x8c09f0, gfxclassid::cGZDrawSystemId, 0xab2ea3aa, "cGZDrawSystem"},
    {0x8c2340, gfxclassid::cGZDrawContextAsBufferId, 0xab300b20, "cGZDrawContextAsBuffer"},
    {0x8c33b0, gfxclassid::cGZDrawFontRendererId, 0x8b3255f9, "cGZDrawFontRenderer"},
    {0x8c7610, gfxclassid::cGZBufferId, 0xc470d325, "cGZBuffer"},
    {0x8c7690, gfxclassid::cGZTransientBufferId, 0x6cf55d22, "cGZTransientBuffer"},
};
} // namespace

DIFF_TEST(GraphicsClassIds, 0x147760)
{
    for (const IdCase &c : kCases) {
        uint32_t original = ctx.Original<uint32_t (*)()>(c.rva)();
        uint32_t ours = c.ours();
        ++ctx.cases;
        if (original != ours || ours != c.id)
            ctx.Fail("%s (0x%x): original 0x%08x, ours 0x%08x, listed 0x%08x", c.name, c.rva, original, ours, c.id);
    }
}
