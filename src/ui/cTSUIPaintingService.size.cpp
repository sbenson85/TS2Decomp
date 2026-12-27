// cTSUIPaintingService in the standalone shape (lane KS; cleaned to typed interfaces and image helpers in lane 261219r).
// Built for size (/O1), matching the game's packed functions (0x6c0f3d..0x6c22cb and 0x741d03..0x7444d5).
#include "sg/cTextureManager.h"
#include "ui/cTSUIPaintingService.h"

#include "gz/PixelFormatConverter.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFont.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "gz/cRZCursor.h" // ColorFormatBits
#include "ifaces/cITSObjectSelector.h"
#include "misc/UtilitiesC.h"
#include "rz/MiscHelpersB.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZLanguageManager.h"
#include "rz/cRZLanguageUtility.h"
#include "rz/cRZString.h"
#include "sg/cImageData.h"
#include "sg/cTextureImage.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ui/cTSUIServiceManager.h"
#include "gz/PadSlots.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

using UnknownRef = cRZAutoRefCount<cIGZUnknown>;
using BufferRef = cRZAutoRefCount<cIGZBuffer>;
using DrawContextRef = cRZAutoRefCount<cIGZDrawContext>;
using ImageDataRef = cRZAutoRefCount<nGZSceneGraph::cIImageData>;
using TextureImageRef = cRZAutoRefCount<nGZSceneGraph::cITextureImage>;
using BufferResourceRef = cRZAutoRefCount<cIGZPersistBufferResource>;

// Minimal typed caller views for the three game interfaces without full C++ headers yet.
// Slot indices and argument counts match the game's verified class vtables (1.18.0.187).
class cITSUIThumbnailServiceView : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void SetFlag4(bool on) = 0;                                                         // slot 4 (0x72c497)
    virtual bool GetFlag5() = 0;                                                                // slot 5 (0x7263e4)
    virtual void PadThumb6() = 0;
    virtual void PadThumb7() = 0;
    virtual void PadThumb8() = 0;
    virtual void PadThumb9() = 0;
    virtual bool GetPortalThumbnail(cIGZUnknown *source, uint32_t width, uint32_t height,
                                    uint32_t iid, void **out, uint8_t a, uint8_t b) = 0;        // slot 10 (0x72a258)
    virtual void PadThumb11() = 0;
    virtual void PadThumb12() = 0;
    virtual void PadThumb13() = 0;
    virtual void PadThumb14() = 0;
    virtual void PadThumb15() = 0;
    virtual void PadThumb16() = 0;
    virtual void PadThumb17() = 0;
    virtual void PadThumb18() = 0;
    virtual void PadThumb19() = 0;
    virtual void PadThumb20() = 0;
    virtual void PadThumb21() = 0;
    virtual void PadThumb22() = 0;
    virtual void PadThumb23() = 0;
    virtual void PadThumb24() = 0;
    virtual void PadThumb25() = 0;
    virtual void PadThumb26() = 0;
    virtual void PadThumb27() = 0;
    virtual void PadThumb28() = 0;
    virtual void RenderObjectThumbnail(uint8_t *done, cIGZUnknown *source, uint32_t width,
                                       uint32_t height, uint32_t iid, void **out,
                                       uint8_t one, uint32_t option) = 0;                       // slot 29 (0x7277e5)
    virtual void PadThumb30() = 0;
    virtual void PadThumb31() = 0;
    virtual void PadThumb32() = 0;
    virtual void PadThumb33() = 0;
    virtual void PadThumb34() = 0;
    virtual void PadThumb35() = 0;
    virtual void PadThumb36() = 0;
    virtual void PadThumb37() = 0;
    virtual void PadThumb38() = 0;
    virtual void PadThumb39() = 0;
    virtual void PadThumb40() = 0;
    virtual bool GetProductThumbnail(const cIProductMaterial *product, uint32_t iid,
                                     void **out) = 0;                                           // slot 41 (0x728d95)
    virtual void PadThumb42() = 0;
    virtual void PadThumb43() = 0;
    virtual void PadThumb44() = 0;
    virtual void PadThumb45() = 0;
    virtual void PadThumb46() = 0;
    virtual void PadThumb47() = 0;
    virtual void PadThumb48() = 0;
    virtual void PadThumb49() = 0;
    virtual void PadThumb50() = 0;
    virtual void PadThumb51() = 0;
    virtual void PadThumb52() = 0;
    virtual void PadThumb53() = 0;
    virtual void PadThumb54() = 0;
    virtual void PadThumb55() = 0;
    virtual void PadThumb56() = 0;
    virtual void PadThumb57() = 0;
    virtual void PadThumb58() = 0;
    virtual bool GetResourceThumbnail(const cGZPersistResourceKey *key, uint32_t width,
                                      uint32_t height, uint32_t iid, void **out,
                                      uint8_t useCache) = 0;                                    // slot 59 (0x7264ef)
};

class cITSMemoryDefinitionView : public padslots::PadAfter<cIGZUnknown, 7> {
public:
    virtual const cGZPersistResourceKey *GetThumbnailKey() = 0;                                 // slot 10 (0x558330)
};

class cITSMemorySimulatorView : public padslots::PadAfter<cIGZUnknown, 3> {
public:
    virtual cITSMemoryDefinitionView *GetOrLoadDefinition(uint32_t guid) = 0;                   // slot 6 (0x499630)
};

constexpr uint32_t kDrawerClass = 0xae6320e;     // the 2D drawing context (cGZDrawContext)
constexpr uint32_t kOverlayResourceType = 0x856ddbac; // image persist resource type
constexpr uint32_t kOverlayInstance = 0x4bbd01b6;     // the overlay image's resource id and group
constexpr uint32_t kOverlayGroup = 0x499db772;
constexpr uint32_t kHeadlineFont = 0xadd1afd3;   // the font service's headline font id
constexpr uint32_t kStandardMessageIid = 0x65297976;
constexpr uint32_t kLockPixels = 0x800;
constexpr uint32_t kLockColor = 0x8010;
constexpr uint32_t kLockFill = 0x8001;
constexpr uint32_t kLockResample = 0x8040;
constexpr uint32_t kLockMaskTarget = 0x8080;

constexpr char kThumbnailNameFormat[] = "BalloonEffectThumbnail_0x%08x";
constexpr char kTextNameFormat[] = "HeadlineEffectTextTexture_%s";
constexpr char kMinusSign[] = "-";
constexpr char kPlusSign[] = "+";
constexpr cTSUIPaintingService::Color kWhite{1.0f, 1.0f, 1.0f};
constexpr cTSUIPaintingService::Color kZero{0.0f, 0.0f, 0.0f};

constexpr uint32_t kResourceManagerId = 0x056b906e;
constexpr uint32_t kResourceManagerIid = 0x656b8efc;
constexpr uint32_t kLanguageServiceId = 0x441e5070;

constexpr int32_t kFilterPhases = 16;
constexpr int32_t kFilterWeightScale = 0x4000;
constexpr float kFilterWeightScaleF = 16384.0f;

// A result tested in al (the original's `test al, al` on a slot it declares as a byte).
bool Byte(uint32_t value) { return static_cast<uint8_t>(value) != 0; }

// round-to-nearest of v, the original's way: v + 1.5 * 2^23 as a float, then its mantissa bits.
int32_t RoundBits(float v) { return std::bit_cast<int32_t>(v + 12582912.0f) - 0x4b400000; }

// ceil of v, matching the original's `RoundBits(v + 0.5f)` minus 1 when exact (0x744021..0x744074).
int32_t CeilBits(float v)
{
    int32_t rounded = RoundBits(v + 0.5f);
    if (static_cast<float>(rounded - 1) == v) rounded -= 1;
    return rounded;
}

cIGZPersistResourceManager *ResourceManager()
{
    return CachedService<cIGZPersistResourceManager, ts2_rva_10f51a8, kResourceManagerId, kResourceManagerIid>();
}

cIGZLanguageManager *LanguageService()
{
    return CachedService<cIGZLanguageManager, ts2_rva_10f51c8, kLanguageServiceId, cIGZLanguageManager::kIid>();
}

cIGZWinCtrlMgr *ControlManager() { return static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB()); }

// Load the shared balloon overlay image into `overlay` (0x743877).
void MakeOverlay(UnknownRef &overlay)
{
    ui_image::LoadUIImageResource(kOverlayInstance, cIGZBuffer::kIid, overlay.AsPPVoid(), kOverlayGroup);
}

// ---- Bicubic resampler internal helpers (0x741fde, 0x74160c, 0x7415af, 0x741696, 0x742783, 0x7427e4, 0x7445b1, 0x744685)

// 0x741fde: Catmull-Rom / Keys bicubic kernel (a = -0.5).
double CatmullRom(double x)
{
    const double ax = std::fabs(x);
    if (ax < 1.0) return ((1.5 * ax - 2.5) * ax * ax) + 1.0;
    if (ax < 2.0) return (((-0.5 * ax + 2.5) * ax - 4.0) * ax) + 2.0;
    return 0.0;
}

// 0x74160c: sample `kernel` across `taps` positions starting at `start` with stride `step`, normalized to `targetSum`.
void SampleFilterWeights(float start, float step, float *begin, float *end, float targetSum)
{
    float sum = 0.0f;
    float x = start;
    for (float *p = begin; p != end; ++p) {
        const float w = static_cast<float>(CatmullRom(static_cast<double>(x)));
        *p = w;
        sum += w;
        x += step;
    }
    const float norm = targetSum / sum;
    for (float *p = begin; p != end; ++p) {
        *p *= norm;
    }
}

// 0x7415af: quantize floating-point weights to int16_t values whose sum equals `targetSum`.
void QuantizeFilterWeights(const float *begin, const float *end, int16_t *out, int32_t targetSum)
{
    if (begin == end) return;
    int32_t sum = 0;
    int32_t count = 0;
    for (const float *p = begin; p != end; ++p) {
        sum += static_cast<int32_t>(*p);
        ++count;
    }
    int32_t err = sum - targetSum;
    for (const float *p = begin; p != end; ++p) {
        const int32_t adj = err < 0 ? (err - count + 1) / count : (err + count - 1) / count;
        *out++ = static_cast<int16_t>(static_cast<int32_t>(*p) + adj);
        err -= adj;
        --count;
    }
}

// 0x741696: build `phases` rows of `taps` quantized Catmull-Rom weights.
void BuildFilterTable(int32_t phases, int32_t taps, float supportScale, int16_t *out)
{
    const float negScale = -supportScale;
    const float phaseStep = negScale / static_cast<float>(phases);
    float phaseStart = static_cast<float>((taps >> 1) - 1) * negScale;
    std::vector<float> temp(static_cast<size_t>(taps));
    float *const begin = temp.data();
    float *const end = begin + taps;
    for (int32_t p = 0; p < phases; ++p) {
        SampleFilterWeights(phaseStart, supportScale, begin, end, kFilterWeightScaleF);
        QuantizeFilterWeights(begin, end, out + p * taps, kFilterWeightScale);
        phaseStart += phaseStep;
    }
}

inline uint8_t ClampByte(int32_t v)
{
    if (v < 0) return 0;
    if (v > 255) return 255;
    return static_cast<uint8_t>(v);
}

// 0x742783: 14-bit fixed-point horizontal dot product of `taps` (even) ARGB pixels (scalar equivalent of MMX pmaddwd).
uint32_t ConvolveHorizontalPixel(const uint32_t *pixels, const int16_t *weights, int32_t taps)
{
    int32_t acc0 = 0x2000;
    int32_t acc1 = 0x2000;
    int32_t acc2 = 0x2000;
    int32_t acc3 = 0x2000;
    for (int32_t i = 0; i < taps; i += 2) {
        const uint32_t p0 = pixels[i];
        const uint32_t p1 = pixels[i + 1];
        const int32_t w0 = weights[i];
        const int32_t w1 = weights[i + 1];
        acc0 += static_cast<int32_t>(p0 & 0xffu) * w0 + static_cast<int32_t>(p1 & 0xffu) * w1;
        acc1 += static_cast<int32_t>((p0 >> 8) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 8) & 0xffu) * w1;
        acc2 += static_cast<int32_t>((p0 >> 16) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 16) & 0xffu) * w1;
        acc3 += static_cast<int32_t>((p0 >> 24) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 24) & 0xffu) * w1;
    }
    return static_cast<uint32_t>(ClampByte(acc0 >> 14)) |
           (static_cast<uint32_t>(ClampByte(acc1 >> 14)) << 8) |
           (static_cast<uint32_t>(ClampByte(acc2 >> 14)) << 16) |
           (static_cast<uint32_t>(ClampByte(acc3 >> 14)) << 24);
}

// 0x7445b1: resample one scanline horizontally into `dst`.
void FilterRowHorizontal(uint32_t *dst, const uint32_t *src, int32_t dstWidth, int32_t srcWidth,
                         const int16_t *weightTable, int32_t taps, int32_t pos, int32_t step, uint32_t *edgeBuf)
{
    for (int32_t x = 0; x < dstWidth; ++x) {
        const int32_t start = pos >> 16;
        const int16_t *const weights = weightTable + ((pos >> 12) & 0xf) * taps;
        const uint32_t *window = src + start;
        if (start < 0 || start > srcWidth - taps) {
            for (int32_t i = 0; i < taps; ++i) {
                const int32_t sx = start + i;
                const int32_t clamped = sx < 0 ? 0 : sx >= srcWidth ? srcWidth - 1 : sx;
                edgeBuf[i] = src[clamped];
            }
            window = edgeBuf;
        }
        dst[x] = ConvolveHorizontalPixel(window, weights, taps);
        pos += step;
    }
}

// 0x7427e4 + 0x744685: resample `taps` (even) horizontally-filtered rows vertically into `dst`.
void FilterColumnVertical(uint32_t *dst, uint32_t *const *rows, int32_t taps, const int16_t *weights, int32_t width)
{
    for (int32_t x = 0; x < width; ++x) {
        int32_t acc0 = 0x2000;
        int32_t acc1 = 0x2000;
        int32_t acc2 = 0x2000;
        int32_t acc3 = 0x2000;
        for (int32_t i = 0; i < taps; i += 2) {
            const uint32_t p0 = rows[i][x];
            const uint32_t p1 = rows[i + 1][x];
            const int32_t w0 = weights[i];
            const int32_t w1 = weights[i + 1];
            acc0 += static_cast<int32_t>(p0 & 0xffu) * w0 + static_cast<int32_t>(p1 & 0xffu) * w1;
            acc1 += static_cast<int32_t>((p0 >> 8) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 8) & 0xffu) * w1;
            acc2 += static_cast<int32_t>((p0 >> 16) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 16) & 0xffu) * w1;
            acc3 += static_cast<int32_t>((p0 >> 24) & 0xffu) * w0 + static_cast<int32_t>((p1 >> 24) & 0xffu) * w1;
        }
        dst[x] = static_cast<uint32_t>(ClampByte(acc0 >> 14)) |
                 (static_cast<uint32_t>(ClampByte(acc1 >> 14)) << 8) |
                 (static_cast<uint32_t>(ClampByte(acc2 >> 14)) << 16) |
                 (static_cast<uint32_t>(ClampByte(acc3 >> 14)) << 24);
    }
}

} // namespace

// ---- ui_image helpers ------------------------------------------------------------------------------------------------

namespace ui_image {

// 0x743877 (__cdecl): load {0x856ddbac, groupId, instanceId, 0} from the cached resource manager and query its buffer.
__declspec(noinline) bool __cdecl LoadUIImageResource(uint32_t instanceId, uint32_t iid, void **out, uint32_t groupId)
{
    if (!ResourceManager()) return false;
    const cGZPersistResourceKey key{kOverlayResourceType, groupId, instanceId, 0};
    BufferResourceRef resource;
    cIGZPersistResourceManager *const manager = ResourceManager();
    const uint32_t loaded = manager->GetResource(key, cIGZPersistBufferResource::kIid, resource.AsPPVoid(), 0, 0);
    if (!Byte(loaded)) return false;
    return resource->QueryBuffer(iid, out);
}

// 0x741d03 (__cdecl): multiply each pixel of `target` by the matching pixel's alpha from `mask`.
__declspec(noinline) bool __cdecl ApplyAlphaMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    if (!mask || !target) return false;
    if (mask->GetWidth() != target->GetWidth()) return false;
    if (mask->GetHeight() != target->GetHeight()) return false;
    if (!mask->Lock(kLockPixels)) return false;
    if (!target->Lock(kLockMaskTarget)) {
        mask->Unlock(kLockPixels);
        return false;
    }
    const uint32_t width = mask->GetWidth();
    const uint32_t height = mask->GetHeight();
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t mr = 0, mg = 0, mb = 0, ma = 0;
            mask->ConvertNativeValueToRGBA(mask->GetPixel(x, y), &mr, &mg, &mb, &ma);
            uint8_t tr = 0, tg = 0, tb = 0, ta = 0;
            target->ConvertNativeValueToRGBA(target->GetPixel(x, y), &tr, &tg, &tb, &ta);
            if (ma == 0) {
                target->SetPixel(x, y, 0);
            } else if (ma != 0xff) {
                const uint32_t a = ma;
                const uint8_t nr = static_cast<uint8_t>((static_cast<uint32_t>(tr) * a) / 0xffu);
                const uint8_t ng = static_cast<uint8_t>((static_cast<uint32_t>(tg) * a) / 0xffu);
                const uint8_t nb = static_cast<uint8_t>((static_cast<uint32_t>(tb) * a) / 0xffu);
                const uint8_t na = static_cast<uint8_t>((static_cast<uint32_t>(ta) * a) / 0xffu);
                target->SetPixel(x, y, target->ConvertRGBAValueToNative(nr, ng, nb, na));
            }
        }
    }
    target->Unlock(kLockMaskTarget);
    mask->Unlock(kLockPixels);
    return true;
}

// 0x743fad (__cdecl): separable Catmull-Rom bicubic resampler in 14-bit fixed-point arithmetic.
void __cdecl BicubicResample(uint8_t *dstBits, int32_t dstStride, const uint8_t *srcBits, int32_t srcStride,
                             int32_t dstWidth, int32_t dstHeight, int32_t srcWidth, int32_t srcHeight,
                             const gzpixel::PixelFormatConverter *argbToDst,
                             const gzpixel::PixelFormatConverter *srcToArgb, uint8_t zeroTransparentRgb)
{
    if (dstWidth <= 0 || dstHeight <= 0 || srcWidth <= 0 || srcHeight <= 0) return;
    const float scaleX = static_cast<float>(srcWidth) / static_cast<float>(dstWidth);
    const float scaleY = static_cast<float>(srcHeight) / static_cast<float>(dstHeight);
    const float filterScaleX = scaleX >= 1.0f ? scaleX : 1.0f;
    const float filterScaleY = scaleY >= 1.0f ? scaleY : 1.0f;

    const int32_t xTaps = (CeilBits(filterScaleX * 4.0f) + 1) & ~1;
    const int32_t yTaps = (CeilBits(filterScaleY * 4.0f) + 1) & ~1;
    const int32_t xStep = static_cast<int32_t>(scaleX * 65536.0f);
    const int32_t yStep = static_cast<int32_t>(scaleY * 65536.0f);
    const int32_t xHalfSpan = (xTaps & ~1) * 0x8000;
    const int32_t xStart = (xStep >> 1) - xHalfSpan + 0x8000;
    // ORIGINAL-BUG: 0x7440d0 subtracts xTaps * 0x8000 instead of yTaps * 0x8000 for yStart, and 0x7440d2..0x7440d8
    // initializes prevY = -yTaps even when initial srcY > 0.
    int32_t yPos = (yStep >> 1) - xHalfSpan + 0x8000;
    int32_t prevY = -yTaps;

    const int32_t tempWidth = std::max(dstWidth, srcWidth);
    std::vector<uint32_t> tempRow(static_cast<size_t>(tempWidth));
    std::vector<uint32_t> edgeBuf(static_cast<size_t>(xTaps));
    std::vector<uint32_t> ringData(static_cast<size_t>(yTaps * dstWidth));
    std::vector<uint32_t *> rowPtrs(static_cast<size_t>(yTaps));
    std::vector<int16_t> xWeights(static_cast<size_t>(xTaps * kFilterPhases));
    std::vector<int16_t> yWeights(static_cast<size_t>(yTaps * kFilterPhases));

    BuildFilterTable(kFilterPhases, xTaps, 1.0f / filterScaleX, xWeights.data());
    BuildFilterTable(kFilterPhases, yTaps, 1.0f / filterScaleY, yWeights.data());

    for (int32_t i = 0; i < yTaps; ++i) {
        rowPtrs[static_cast<size_t>(i)] = ringData.data() + i * dstWidth;
    }

    for (int32_t dy = 0; dy < dstHeight; ++dy) {
        int32_t srcY = yPos >> 16;
        const int32_t loadCount = std::max(yTaps, srcY - prevY);
        const int32_t maxSrcY = srcHeight - 1;
        for (int32_t i = 0; i < loadCount; ++i) {
            const int32_t clampedY = srcY < maxSrcY ? (srcY > 0 ? srcY : 0) : (maxSrcY > 0 ? maxSrcY : 0);
            srcToArgb->Convert(reinterpret_cast<uint8_t *>(tempRow.data()), 0,
                               srcBits + clampedY * srcStride, 0, static_cast<uint32_t>(srcWidth), 1u);
            if (zeroTransparentRgb != 0) {
                for (int32_t x = 0; x < srcWidth; ++x) {
                    if (tempRow[static_cast<size_t>(x)] < 0x01000000u) tempRow[static_cast<size_t>(x)] = 0;
                }
            }
            for (int32_t j = 0; j < yTaps - 1; ++j) {
                std::swap(rowPtrs[static_cast<size_t>(j)], rowPtrs[static_cast<size_t>(j + 1)]);
            }
            FilterRowHorizontal(rowPtrs[static_cast<size_t>(yTaps - 1)], tempRow.data(), dstWidth, srcWidth,
                                xWeights.data(), xTaps, xStart, xStep, edgeBuf.data());
            ++srcY;
        }
        prevY = srcY;
        const int16_t *const colWeights = yWeights.data() + ((yPos >> 12) & 0xf) * yTaps;
        FilterColumnVertical(tempRow.data(), rowPtrs.data(), yTaps, colWeights, dstWidth);
        argbToDst->Convert(dstBits, dstStride, reinterpret_cast<const uint8_t *>(tempRow.data()), 0,
                           static_cast<uint32_t>(dstWidth), 1u);
        dstBits += dstStride;
        yPos += yStep;
    }
}

// 0x74437e (__cdecl): lock both buffers (0x8040), build ARGB converters, and resample `source` into `dst`.
bool __cdecl ResampleBuffer(cIGZBuffer *dst, cIGZBuffer *source, uint8_t zeroTransparentRgb)
{
    if (!source->Lock(kLockResample)) return false;
    if (!dst->Lock(kLockResample)) {
        source->Unlock(kLockResample);
        return false;
    }
    // Original calls GetBounds on both buffers and discards the returned rects (0x7443c1 / 0x7443cd).
    (void)source->GetBounds();
    (void)dst->GetBounds();

    const gzpixel::PixelFormatDesc argbDesc{32, {0xff000000u, 0x00ff0000u, 0x0000ff00u, 0x000000ffu}};
    const cGZColorType srcType = source->GetNativeColorType();
    const cGZColorType dstType = dst->GetNativeColorType();
    gzpixel::PixelFormatDesc srcDesc{};
    gzpixel::PixelFormatDesc dstDesc{};
    srcDesc.Assign(&srcType);
    dstDesc.Assign(&dstType);

    gzpixel::PixelFormatConverter srcToArgb;
    gzpixel::PixelFormatConverter argbToDst;
    srcToArgb.Build(&argbDesc, &srcDesc);
    argbToDst.Build(&dstDesc, &argbDesc);

    const uint32_t dstHeight = dst->GetHeight();
    const uint32_t dstWidth = dst->GetWidth();
    const uint32_t srcHeight = source->GetHeight();
    const uint32_t srcWidth = source->GetWidth();
    const uint32_t dstStride = dst->GetColorSurfaceStride();
    void *const dstBits = dst->GetColorSurfaceBits();
    const uint32_t srcStride = source->GetColorSurfaceStride();
    const void *const srcBits = source->GetColorSurfaceBits();

    BicubicResample(static_cast<uint8_t *>(dstBits), static_cast<int32_t>(dstStride),
                    static_cast<const uint8_t *>(srcBits), static_cast<int32_t>(srcStride),
                    static_cast<int32_t>(dstWidth), static_cast<int32_t>(dstHeight),
                    static_cast<int32_t>(srcWidth), static_cast<int32_t>(srcHeight),
                    &argbToDst, &srcToArgb, zeroTransparentRgb);

    dst->Unlock(kLockResample);
    source->Unlock(kLockResample);
    return true;
}

// 0x7444d5 (__cdecl): allocate a buffer of `width` x `height` in `source`'s format, resample, and QueryInterface.
__declspec(noinline) bool __cdecl ScaleBuffer(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out,
                                               uint8_t zeroTransparentRgb)
{
    if (!source || !out) return false;
    BufferRef dst;
    if (!Byte(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, dst.AsPPVoid()))) return false;
    const cGZColorType format = source->GetNativeColorType();
    if (!dst->Init(static_cast<uint32_t>(width), static_cast<uint32_t>(height), format.format, format.bits)) return false;
    if (!ResampleBuffer(dst.Get(), source, zeroTransparentRgb)) return false;
    return dst->QueryInterface(iid, out);
}

} // namespace ui_image

// ---- construction ----------------------------------------------------------------------------------------------------

cTSUIPaintingService::cTSUIPaintingService() : rz::cRZSystemService(kServiceId, 0)
{
    mMessageIds.insert(kMessageObjectChanged);
    mMessageIds.insert(kMessageClearDirty);
}

cTSUIPaintingService::~cTSUIPaintingService() noexcept = default;

cITSUIPaintingService *__cdecl cTSUIPaintingService::Create()
{
    return new cTSUIPaintingService;
}

// ---- cIGZUnknown -----------------------------------------------------------------------------------------------------

bool cTSUIPaintingService::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSUIPaintingService::kIID) return rz::cRZSystemService::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSUIPaintingService *>(this);
    AddRef();
    return true;
}

uint32_t cTSUIPaintingService::AddRef() { return rz::cRZSystemService::AddRef(); }
uint32_t cTSUIPaintingService::Release() { return rz::cRZSystemService::Release(); }

// ---- cIGZSystemService -----------------------------------------------------------------------------------------------

// 0x6c2219: the overlay dropped, the message ids registered with the message server.
bool cTSUIPaintingService::Init()
{
    mOverlay.Assign(nullptr);
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x6c2295: the overlay dropped, the colour cache and the dirty ids emptied, the message ids unregistered.
bool cTSUIPaintingService::Shutdown()
{
    mOverlay.Assign(nullptr);
    mLotColors.clear();
    mDirtyThumbnails.clear();
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// ---- cITSUIPaintingService -------------------------------------------------------------------------------------------

// 0x6c1ea4. Looks up a pattern product in the catalog (kind 1 -> type 1, kind 2 -> type 0), renders its thumbnail via
// the UI thumbnail service (slot 41), averages opaque pixel colours, and caches the result by lowercased CRC32.
void cTSUIPaintingService::GetLotColor(int32_t kind, const char *name, float *rgb)
{
    if (!rgb || !name) return;
    const uint32_t key = StringKeyParser::Crc32(name, 1);
    const auto cached = mLotColors.find(key);
    if (cached != mLotColors.end()) {
        const Color &c = cached->second;
        rgb[0] = c.r;
        rgb[1] = c.g;
        rgb[2] = c.b;
        return;
    }
    cITSGlobals *const app = TSGlobals();
    cITSCatalog *catalog = nullptr;
    if (app && (catalog = app->GetCatalog()) != nullptr) {
        // ORIGINAL-BUG: for kind != 1 && kind != 2, original 0x6c1f33 executes `mov ebx, [ebp + 0x10]`, passing the
        // `rgb` pointer word as the `list` index into cTSCatalog::GetPatternCount / GetPatternAt (0xc12fc4 / 0xc14398),
        // which multiplies by 0xc and reads out of bounds. Narrowed here to valid callers' contract (kind in {1, 2}).
        const uint32_t list = kind == 1 ? 1 : 0;
        const uint32_t count = catalog->GetPatternCount(list);
        for (uint32_t i = 0; i < count; ++i) {
            auto *const pattern = static_cast<cIPatternProduct *>(catalog->GetPatternAt(list, i));
            if (!pattern || !pattern->PatternName()) continue;
            if (key != StringKeyParser::Crc32(pattern->PatternName(), 1)) continue;
            cITSUIServiceManager *const dialogs = GetUIServiceManager();
            if (!dialogs) continue;
            auto *const ui = static_cast<cITSUIThumbnailServiceView *>(dialogs->GetService3());
            if (!ui) continue;
            BufferRef image;
            const auto *const productKey = static_cast<const cIProductMaterial *>(pattern);
            if (!ui->GetProductThumbnail(productKey, cIGZBuffer::kIid, image.AsPPVoid())) continue;
            if (!image->Lock(kLockColor)) continue;
            uint32_t opaque = 0;
            float sumR = 0.0f, sumG = 0.0f, sumB = 0.0f;
            for (uint32_t y = 0; y < image->GetHeight(); ++y) {
                for (uint32_t x = 0; x < image->GetWidth(); ++x) {
                    uint8_t r = 0, g = 0, b = 0, a = 0;
                    // Return value unchecked as in original (0x6c20ce); zero-init prevents indeterminate reads on failure.
                    image->ConvertNativeValueToRGBA(image->GetPixel(x, y), &r, &g, &b, &a);
                    if (a) {
                        ++opaque;
                        sumR = static_cast<float>(r) / 255.0f + sumR;
                        sumG = static_cast<float>(g) / 255.0f + sumG;
                        sumB = static_cast<float>(b) / 255.0f + sumB;
                    }
                }
            }
            image->Unlock(kLockColor);
            Color color;
            if (opaque == 0) {
                color = kZero;
            } else {
                const float scale = static_cast<float>(1.0 / static_cast<double>(opaque));
                color = {sumR * scale, sumG * scale, sumB * scale};
            }
            mLotColors[key] = color;
            rgb[0] = color.r;
            rgb[1] = color.g;
            rgb[2] = color.b;
            return;
        }
    }
    rgb[0] = kWhite.r * 0.5f;
    rgb[1] = kWhite.g * 0.5f;
    rgb[2] = kWhite.b * 0.5f;
}

// 0x6c1595. Unless `rebuild`, a texture already registered under the name is handed out. Otherwise a 128x128 canvas in the
// first layer's format, the drawing context on it, and each layer scaled (ui_image::ScaleBuffer) to round(scale * 128),
// the overlay blended on when the layer asks, then drawn at its alignment: the first with blend mode 0, the rest with 3.
uint32_t cTSUIPaintingService::ComposeLayers(cTSUIPaintLayers layers, cIGZString *name, bool rebuild)
{
    uint32_t result = 0;
    if (!rebuild) {
        nGZSceneGraph::cITextureManager *const manager = nGZSceneGraph::TextureManager();
        if (manager->Has(name->ToChar())) return nGZSceneGraph::TextureManager()->FindOrLoad(name->ToChar());
    }
    if (layers.empty() || !layers.front().mImage) return result;
    DrawContextRef drawer;
    if (!Byte(GZCOM()->GetClassObject(kDrawerClass, cIGZDrawContext::kIid, drawer.AsPPVoid()))) return result;
    BufferRef canvas;
    if (!Byte(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, canvas.AsPPVoid()))) return result;
    const cGZColorType first = static_cast<cIGZBuffer *>(layers.front().mImage)->GetNativeColorType();
    if (!canvas->Init(0x80u, 0x80u, first.format, first.bits)) return result;
    if (!mOverlay) MakeOverlay(mOverlay);
    uint32_t blend = cIGZDrawContext::kBlendNone;
    drawer->SetTarget(canvas.Get());
    drawer->SetTextureModulate(1u);
    for (const cTSUIPaintLayer &layer : layers) {
        cIGZUnknown *const source = layer.mImage;
        if (!source) continue;
        BufferRef scaled(static_cast<cIGZBuffer *>(source));
        const int32_t size = RoundBits(layer.mScale * 128.0f);
        ui_image::ScaleBuffer(static_cast<cIGZBuffer *>(source), size, size, cIGZBuffer::kIid, scaled.AsPPVoid(), 0);
        if (layer.mOverlay && mOverlay) ui_image::ApplyAlphaMask(static_cast<cIGZBuffer *>(mOverlay.Get()), scaled.Get());
        drawer->SetBlendMode(blend);
        drawer->SetPremultipliedAlpha(0u);
        drawer->SetColor(UINT32_MAX);
        // ORIGINAL-BUG: 0x6c179f dereferences the scaled copy unchecked (ScaleBuffer failing leaves it null).
        cGZRect rect = *scaled->GetBoundsPtr();
        uint32_t y = 0;
        switch (layer.mVAlign) {
        case 1: y = 0; break;
        case 2: { const uint32_t h = canvas->GetHeight(); y = h - scaled->GetHeight(); break; }
        case 3: { const uint32_t h = canvas->GetHeight(); y = (h - scaled->GetHeight()) >> 1; break; }
        }
        uint32_t x = 0;
        switch (layer.mHAlign) {
        case 4: x = 0; break;
        case 5: { const uint32_t w = canvas->GetWidth(); x = w - scaled->GetWidth(); break; }
        case 6: { const uint32_t w = canvas->GetWidth(); x = (w - scaled->GetWidth()) >> 1; break; }
        }
        const int32_t dx = static_cast<int32_t>(x) - rect.left;
        const int32_t dy = static_cast<int32_t>(y) - rect.top;
        rect.right += dx;
        rect.top += dy;
        rect.bottom += dy;
        rect.left += dx;
        drawer->DrawTextureStretched(scaled.Get(), scaled->GetBoundsPtr(), &rect);
        blend = cIGZDrawContext::kBlendAlpha;
    }
    return CreateTexture(canvas.Get(), name, rebuild);
}

// 0x6c1325. Unless `rebuild`, a texture already registered under the name is handed out. Otherwise a texture of the image's
// size gets every pixel the image's ConvertNativeValueToRGBA accepts (a, r, g, b in 0..1), and a texture holder made of it
// is registered with the texture manager under the name.
uint32_t cTSUIPaintingService::CreateTexture(cIGZUnknown *image, cIGZString *name, bool rebuild)
{
    if (!rebuild) {
        nGZSceneGraph::cITextureManager *const manager = nGZSceneGraph::TextureManager();
        if (manager->Has(name->ToChar())) return nGZSceneGraph::TextureManager()->FindOrLoad(name->ToChar());
    }
    if (!image) return UINT32_MAX;
    cIGZBuffer *const buffer = static_cast<cIGZBuffer *>(image);
    const uint32_t width = buffer->GetWidth();
    const uint32_t height = buffer->GetHeight();
    ImageDataRef texture;
    if (!Byte(GZCOM()->GetClassObject(nGZSceneGraph::cImageData::kClassId, nGZSceneGraph::cIImageData::kIid,
                                      texture.AsPPVoid())))
        return UINT32_MAX;
    texture->Init(static_cast<int32_t>(width), static_cast<int32_t>(height), 1u, 1, 1.0f, 1u);
    if (buffer->Lock(kLockPixels)) {
        for (uint32_t x = 0; x < width; ++x) {
            for (uint32_t y = 0; y < height; ++y) {
                uint8_t r, g, b, a;
                if (buffer->ConvertNativeValueToRGBA(buffer->GetPixel(x, y), &r, &g, &b, &a)) {
                    float color[4] = {static_cast<float>(a) / 255.0f, static_cast<float>(r) / 255.0f,
                                      static_cast<float>(g) / 255.0f, static_cast<float>(b) / 255.0f};
                    texture->SetPixel(static_cast<int32_t>(x), static_cast<int32_t>(y), color, 0);
                }
            }
        }
        buffer->Unlock(kLockPixels);
    }
    TextureImageRef holder;
    if (!Byte(GZCOM()->GetClassObject(nGZSceneGraph::cTextureImage::kTextureClassId,
                                      nGZSceneGraph::cITextureImage::kIid, holder.AsPPVoid())))
        return UINT32_MAX;
    holder->Load(texture.Get(), 1u);
    nGZSceneGraph::cITextureManager *const manager = nGZSceneGraph::TextureManager();
    return manager->Add(holder.Get(), name->ToChar(), 1u);
}

// 0x6c1092. The name becomes the source's thumbnail name (its GUID). A portal source whose id is waiting for a rebuild
// skips the texture manager's cache; otherwise a texture of that name is handed out. The image comes from the UI
// thumbnail service (cITSUIServiceManager::GetService3).
uint32_t cTSUIPaintingService::CreateThumbnailTexture(cIGZString *name, cIGZUnknown *source, bool fromLot, uint32_t option)
{
    if (!source) return UINT32_MAX;
    auto *const selector = As<ifaces::cITSObjectSelector>(source);
    name->Sprintf(kThumbnailNameFormat, selector->GetGUID());
    bool rebuild = false;
    bool dirty = false;
    if (selector->IsPortalType()) {
        const int32_t id = static_cast<int32_t>(selector->GetGUID());
        const auto it = mDirtyThumbnails.find(id);
        if (it != mDirtyThumbnails.end()) {
            rebuild = true;
            mDirtyThumbnails.erase(it);
            dirty = true;
        }
    }
    if (!dirty) {
        nGZSceneGraph::cITextureManager *const manager = nGZSceneGraph::TextureManager();
        if (manager->Has(name->ToChar())) return nGZSceneGraph::TextureManager()->FindOrLoad(name->ToChar());
    }
    cITSUIServiceManager *const dialogs = GetUIServiceManager();
    if (!dialogs || !dialogs->GetService3()) return UINT32_MAX;
    auto *const ui = static_cast<cITSUIThumbnailServiceView *>(dialogs->GetService3());
    BufferRef image;
    if (selector->IsPortalType()) {
        if (ui->GetPortalThumbnail(source, 0x80u, 0x80u, cIGZBuffer::kIid, image.AsPPVoid(), 1u, 0u)) {
            if (!mOverlay) MakeOverlay(mOverlay);
            if (mOverlay) ui_image::ApplyAlphaMask(static_cast<cIGZBuffer *>(mOverlay.Get()), image.Get());
        }
    } else if (fromLot) {
        if (TSGlobals() && TSGlobals()->GetMemorySimulator()) {
            auto *const memories = static_cast<cITSMemorySimulatorView *>(TSGlobals()->GetMemorySimulator());
            cITSMemoryDefinitionView *const def = memories->GetOrLoadDefinition(selector->GetGUID());
            if (def) {
                const bool saved = ui->GetFlag5();
                ui->SetFlag4(true);
                ui->GetResourceThumbnail(def->GetThumbnailKey(), 0x80u, 0x80u, cIGZBuffer::kIid, image.AsPPVoid(), 1u);
                ui->SetFlag4(saved);
            }
        }
    } else {
        const bool saved = ui->GetFlag5();
        ui->SetFlag4(true);
        // Original re-queries dialogs->GetService3() here (0x6c12cf..0x6c12d3).
        auto *const view = static_cast<cITSUIThumbnailServiceView *>(dialogs->GetService3());
        uint8_t done = 0;
        view->RenderObjectThumbnail(&done, source, 0x80u, 0x80u, cIGZBuffer::kIid, image.AsPPVoid(), 1u, option);
        ui->SetFlag4(saved);
    }
    if (!image) return UINT32_MAX;
    return CreateTexture(image.Get(), name, rebuild);
}

// 0x6c1c3b. "+" or "-" and the language's digits for |value| (FormatInteger), drawn by CreateTextTexture.
uint32_t cTSUIPaintingService::CreateNumberTexture(int32_t value, cIGZString *name)
{
    cIGZLanguageManager *const langMgr = LanguageService();
    if (!langMgr || !langMgr->GetLanguageUtility(0)) return UINT32_MAX;
    cRZString sign;
    cRZString number;
    cIGZLanguageUtility *language;
    if (value < 0) {
        sign.mString = std::string(kMinusSign);
        language = LanguageService()->GetLanguageUtility(0);
        // Wrap in unsigned 32-bit to match original `neg edi; cdq` (0x6c1cda) without signed overflow UB at INT32_MIN.
        value = static_cast<int32_t>(0u - static_cast<uint32_t>(value));
    } else {
        sign.mString = std::string(kPlusSign);
        language = LanguageService()->GetLanguageUtility(0);
    }
    language->FormatInteger(static_cast<int64_t>(value), &number);
    number.mString = sign.mString + number.mString;
    return CreateTextTexture(number.AsInterface(), name);
}

// 0x6c1917. Unless the name's texture exists already: the text measured in the headline font, a 256x256 image filled
// white, the font scaled down when the text is wider or taller than 256 (the height rounded up), the text drawn at the
// left edge, centred vertically, the font's scale put back, and the image made a texture.
uint32_t cTSUIPaintingService::CreateTextTexture(cIGZString *text, cIGZString *name)
{
    if (!text->Strlen()) return UINT32_MAX;
    name->Sprintf(kTextNameFormat, text->ToChar());
    nGZSceneGraph::cITextureManager *const manager = nGZSceneGraph::TextureManager();
    if (manager->Has(name->ToChar())) return nGZSceneGraph::TextureManager()->FindOrLoad(name->ToChar());
    cIGZWinCtrlMgr *const ctrlMgr = ControlManager();
    if (!ctrlMgr) return UINT32_MAX;
    auto *const font = static_cast<cIGZFont *>(ctrlMgr->GetFont(kHeadlineFont));
    if (!font) return UINT32_MAX;
    const uint32_t length = text->Strlen();
    const uint32_t textWidth = font->GetWidth(text->ToChar(), length);
    const uint32_t textHeight = font->GetLineHeight(0u, 0u);
    BufferRef image;
    if (!Byte(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, image.AsPPVoid()))) return UINT32_MAX;
    const uint32_t bits = ColorFormatBits(9); // 0x5ba211, ours
    if (!image->Init(0x100u, 0x100u, 9u, bits)) return UINT32_MAX;
    if (image->Lock(kLockFill)) {
        image->Fill(image->ConvertRGBAValueToNative(0xffu, 0xffu, 0xffu, 0u), nullptr);
        image->Unlock(kLockFill);
    }
    float scaleX, scaleY;
    font->GetScale(&scaleX, &scaleY);
    const float savedX = scaleX, savedY = scaleY;
    uint32_t height = textHeight;
    if (textWidth > 0x100 || textHeight > 0x100) {
        float factor = 1.0f;
        if (textWidth > 0x100)
            factor = 256.0f / static_cast<float>(static_cast<double>(textWidth));
        else if (textHeight > 0x100)
            factor = 256.0f / static_cast<float>(static_cast<double>(textHeight));
        scaleX = scaleX * factor;
        scaleY = factor * scaleY;
        const float scaled = static_cast<float>(static_cast<double>(textHeight)) * factor;
        height = static_cast<uint32_t>(CeilBits(scaled));
    }
    // Unsigned subtraction matches the original's `(0x100 - height) >> 1` (0x6c1b70), wrapping if height > 256.
    const uint32_t top = (0x100u - height) >> 1;
    font->SetScale(scaleX, scaleY);
    const uint32_t color = image->ConvertRGBValueToNative(0xffu, 0xffu, 0xffu);
    const uint32_t drawLength = text->Strlen();
    const char *const chars = text->ToChar();
    font->DrawText(image.Get(), 0, static_cast<int32_t>(top), chars, drawLength, color, 0x8000000u, nullptr, nullptr);
    font->SetScale(savedX, savedY);
    return CreateTexture(image.Get(), name, false);
}

// ---- cIGZMessageTarget2 ----------------------------------------------------------------------------------------------

// 0x6c1d9e: message 0xc5 empties the dirty ids; 0xc7 with both data words, data1 kDirtyKind, adds data2.
bool cTSUIPaintingService::DoMessage(void *message)
{
    if (!message) return false;
    auto *const generic = static_cast<cIGZMessage2 *>(message);
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    bool handled = false;
    if (generic->QueryInterface(kStandardMessageIid, standard.AsPPVoid())) {
        const uint32_t type = generic->GetType();
        if (type == kMessageClearDirty) {
            mDirtyThumbnails.clear();
            handled = true;
        } else if (type == kMessageObjectChanged && standard->HasData1() && standard->HasData2() &&
                   standard->GetData1() == kDirtyKind) {
            mDirtyThumbnails.insert(static_cast<int32_t>(standard->GetData2()));
            handled = true;
        }
    }
    return handled;
}
