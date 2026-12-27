#pragma once
// nTSSG::cImageReadback (lane 261128b, animation recorder R1; docs/subsystems/animation/recorder.md): reads a rendered
// frame (a texture) back into a 24-bit BGR buffer for the animation recorder (nTSSG::cAnimationRecorder, which makes one
// in its slot 3, reads each frame through it in slot 5 and lets its resources go in slot 4).
//
// Begin(width, height) makes the device objects: a dynamic vertex array and index array, a lockable render target, and
// one of two setups:
// - mode 2 (plain copy): one state block (stage 0 passing the texture through, point filtering); ReadFrame draws the
//   texture's rectangle into the render target, locks it and copies its pixels out (the low three bytes of each).
// - mode 1 (YUV): a ps_1_1 pixel shader (four taps, dot products with the constants c0/c1 ReadYuv sets) and two
//   state blocks (point and linear filtering). ReadFrame has ReadYuv render the frame into Y, Cr and Cb planes
//   (4:2:0) in a quarter-width target, reads them into the scratch buffer and converts them back to BGR on the CPU
//   through the lookup tables the constructor builds.
// Mode 1 is tried first; when its device limits (pixel shader 1.1, four texture stages) or blocks fail, mode 2.
//
// The constructor is hooked, and every function its callers reach (Begin, IsMode1, ReadFrame, ReadYuv, ReleaseAll and IsReady)
// is hooked; the rest are reached only from these (in effect through callers).
// The class has no virtual destructor: Release destroys and frees it at a count of 1.
//
// Layout (0xf8c): +0 vtable, +4 the vertex format's position offset, +8 its four texture coordinate offsets, +0x18 the
// stride, +0x1c..+0x3c nine counted device objects, +0x40 width, +0x44 height, +0x48 mode (0 none, 1 YUV, 2 copy),
// +0x4c reference count, +0x50 the scratch vector, +0x5c the YUV tables (see BuildYuvTables).
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace nGZGraphic4 {
class cIDeviceDX;
class cIDeviceState;
class cIDynamicVertexArray;
class cILockableRenderTarget;
class cIShaderProgramDX;
class cIStateBlock;
class cITextureBase;
class cIVertexDeclarationDX;
class cIVertexFormat;
} // namespace nGZGraphic4

namespace nTSSG {

class cImageReadback : public cIGZUnknown {
public:
    static constexpr uint32_t kSize = 0xf8c;

    cImageReadback();  // 0x401f10: the device objects null, count 0, the YUV tables built (size and mode left unset)
    ~cImageReadback(); // 0x401fb0: the scratch buffer freed, then the device objects (the target first)

    bool QueryInterface(uint32_t riid, void **out) override; // 0x402cb0: id 1 only (out not checked)
    uint32_t AddRef() override;                              // 0x4020e0
    uint32_t Release() override;                             // 0x403e70: at a count of 1 destroyed and freed

    // 0x402360: keeps the size and makes the device objects (CreateResources); when that fails everything is let go
    // (ReleaseAll) and false returned.
    bool Begin(uint32_t width, uint32_t height);
    bool IsMode1() const { return mMode == 1; } // 0x402ca0
    // 0x402ce0: the rectangle (left, top, right, bottom) of `texture` read into `dst` (BGR rows, `pitch` apart). Mode 2:
    // only when everything is ready and the rectangle fits the size Begin was given. Mode 1: through ReadYuv.
    bool ReadFrame(uint8_t *dst, int32_t pitch, nGZGraphic4::cITextureBase *texture, const int32_t *rect);
    // 0x403340 (also called by the recorder's CaptureFrame for its YUV path): the rectangle of `texture` rendered into
    // the three planes (Y `width` x `height`, Cr and Cb half that each way, rounded down) and read back; false unless
    // mode 1, ready, and the rectangle (its width rounded up to 8, height to 4) fits the size Begin was given. The
    // rectangle must not be empty the wrong way round (a negative height that rounds up to 0 copies rows without end,
    // as the original).
    bool ReadYuv(uint8_t *y, int32_t yPitch, uint8_t *cr, int32_t crPitch, uint8_t *cb, int32_t cbPitch,
                 nGZGraphic4::cITextureBase *texture, const int32_t *rect);
    // 0x404080 (and the jump 0x404070 to it): the setups let go (ReleaseTargets), then the target, the index and vertex
    // arrays and the device.
    void ReleaseAll();
    // 0x404150: the device ready and every object the mode needs made.
    bool IsReady();

    // 0x401f00: the address rounded up to 16.
    static uint8_t *AlignUp16(void *p);
    // 0x402bb0 (__cdecl): a row of `count` (even) chroma samples from count / 2 + 1 source samples: the ends copied, each
    // pair between two samples weighted 3:1 and 1:3 (rounded).
    static void __cdecl Upsample2xRow(uint8_t *dst, const uint8_t *src, int32_t count);
    // 0x402c10 (__cdecl): a row between two rows: four bytes at a time the rounded-up average of `a` and `b`, then that
    // averaged with `b` again (about 1:3); the last count % 4 bytes (a + 3b + 2) / 4.
    static void __cdecl AverageRows(uint8_t *dst, const uint8_t *a, const uint8_t *b, int32_t count);

private:
    friend struct cImageReadbackLayout;
    friend struct cImageReadbackTestAccess;

    // 0x4020f0: the planes (Y full size, Cr and Cb half size each way) converted into BGR rows.
    void ConvertYuvToRgb(uint8_t *dst, int32_t pitch, const uint8_t *y, int32_t yPitch, const uint8_t *cr,
                         int32_t crPitch, const uint8_t *cb, int32_t cbPitch, uint32_t width, uint32_t height);
    bool CreateResources(); // 0x402390
    bool SetupMode2();      // 0x402550
    bool SetupMode1();      // 0x402680
    // 0x402940: the vertex format (a position and `texCoords` texture coordinates) and its declaration.
    bool EnsureVertexDecl(int32_t texCoords);
    void BuildYuvTables();                                 // 0x402a60
    void SetBaseStates(nGZGraphic4::cIDeviceState *state); // 0x403ea0
    void ReleaseTargets();                                 // 0x4040e0: the setups' objects, mode 0
    uint32_t mPositionOffset;                                     // +4
    uint32_t mTexCoordOffsets[4];                                 // +8
    uint32_t mStride;                                             // +0x18
    cRZAutoRefCount<nGZGraphic4::cIDeviceDX> mDevice;             // +0x1c
    cRZAutoRefCount<nGZGraphic4::cIShaderProgramDX> mShader;      // +0x20 (mode 1)
    cRZAutoRefCount<nGZGraphic4::cIVertexFormat> mFormat;         // +0x24
    cRZAutoRefCount<nGZGraphic4::cIVertexDeclarationDX> mDeclaration; // +0x28
    cRZAutoRefCount<nGZGraphic4::cIDynamicVertexArray> mVertices; // +0x2c
    cRZAutoRefCount<nGZGraphic4::cIDynamicVertexArray> mIndices;  // +0x30
    cRZAutoRefCount<nGZGraphic4::cIStateBlock> mBlockA;           // +0x34 (mode 1: point filtering)
    cRZAutoRefCount<nGZGraphic4::cIStateBlock> mBlockB;           // +0x38 (mode 1: linear filtering)
    cRZAutoRefCount<nGZGraphic4::cILockableRenderTarget> mTarget; // +0x3c
    uint32_t mWidth;                                              // +0x40
    uint32_t mHeight;                                             // +0x44
    uint32_t mMode;                                               // +0x48 (not set by the constructor: see Begin)
    uint32_t mRefCount = 0;                                       // +0x4c
    std::vector<char> mScratch;                                   // +0x50 (mode 1's planes)
    // The YUV tables, indexed by a sample value. mYuvClamp holds a ramp 0..255 at kRamp, with 0s below and 255s
    // above to clamp. Luma: the address of the value's scaled luma on the ramp, less the 0x8000 the chroma entries carry
    // (the original stores ramp - 0x8000 + y, an address outside the object, so it is computed and used as a
    // uintptr_t). Red and blue: the chroma's red (blue) term in the low half and its green term in the high half, biased
    // so that adding them to a luma entry lands in mYuvClamp again: luma spans -19..278 and a colour offset -258..256
    // (green less), so every index used is within 3..814.
    const uint8_t *mLuma[256];  // +0x5c
    uint32_t mBlue[256];        // +0x45c
    uint32_t mRed[256];         // +0x85c
    static constexpr uint32_t kRamp = 0x118;
    uint8_t mYuvClamp[kRamp + 0x100 + 0x118]; // +0xc5c (the ramp at +0xd74)
};

struct cImageReadbackLayout {
    static_assert(sizeof(cImageReadback) == cImageReadback::kSize, "cImageReadback: 0xf8c bytes");
    static_assert(offsetof(cImageReadback, mPositionOffset) == 4 && offsetof(cImageReadback, mStride) == 0x18, "layout");
    static_assert(offsetof(cImageReadback, mDevice) == 0x1c && offsetof(cImageReadback, mTarget) == 0x3c, "layout");
    static_assert(offsetof(cImageReadback, mVertices) == 0x2c && offsetof(cImageReadback, mBlockA) == 0x34, "layout");
    static_assert(offsetof(cImageReadback, mWidth) == 0x40 && offsetof(cImageReadback, mMode) == 0x48, "layout");
    static_assert(offsetof(cImageReadback, mRefCount) == 0x4c && offsetof(cImageReadback, mScratch) == 0x50, "layout");
    static_assert(offsetof(cImageReadback, mLuma) == 0x5c && offsetof(cImageReadback, mBlue) == 0x45c, "layout");
    static_assert(offsetof(cImageReadback, mRed) == 0x85c && offsetof(cImageReadback, mYuvClamp) == 0xc5c, "layout");
};

// The hook: the constructor (thiscall, no arguments; returns this).
struct cImageReadbackAdapters {
    static cImageReadback *__fastcall Construct(cImageReadback *memory, void *);
};

} // namespace nTSSG
