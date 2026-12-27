// cGZBufferResource, cGZBufferResourceFactory, and cGZDBRecordBitmapRes differential tests (lane 261214zi).
//
// Shared coverage:
// - Every target RVA is exercised against the original image with matching RNG seeds, checking return values,
//   side-effect call logs, output buffers, surface bytes, and freed block sizes (FreeRecorder).
// - Our side constructs real polymorphic objects (cGZBufferResource, cGZBufferResourceFactory, cGZDBRecordBitmapRes)
//   and dispatches through our compiler-emitted vtables (shape::CallSlot), while GZBufferResource_Adapters verifies
//   every hooked adapter directly on objects with trap vtables.
// - Stand-ins: GZCOM (0x1ae18d), Compress (0x9b6670), Decompress (0x9b6860), DecodeBmpPixels (0x9c44d0),
//   cGZDBSDFRecord file I/O (OpenFile 0x9a1c80, GetFieldVoid 0x9a1460, SetFieldVoid 0x9a28d0, Close 0x99ba60),
//   and the Win32 resource IAT slots (GetModuleHandleA, FindResourceA, SizeofResource, LoadResource, LockResource).
// - Narrowings: WriteBmp (0x9c4140) leaves 4-byte row padding bytes in its stack/heap buffer uninitialised in the
//   original, so pixel rows are compared over their written width * 3 bytes per row.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/original.h"
#include "gz/cGZBufferResource.h"
#include "gz/cGZBufferResourceFactory.h"
#include "gz/cGZDBRecordBitmapRes.h"
#include "gz/cGZDBSDFRecord.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "vt_pairs.h"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Res = cGZBufferResource;
using ResFace = cIGZBufferResource;
using Factory = cGZBufferResourceFactory;
using FactoryFace = cIGZBufferResourceFactory;
using BmpRec = cGZDBRecordBitmapRes;

constexpr uint32_t kIatGetModuleHandleA = 0xd9a114;
constexpr uint32_t kIatLockResource = 0xd9a3b0;
constexpr uint32_t kIatLoadResource = 0xd9a3b4;
constexpr uint32_t kIatSizeofResource = 0xd9a3b8;
constexpr uint32_t kIatFindResourceA = 0xd9a3bc;

std::vector<int64_t> gLog;
std::mt19937 gRng;
uint32_t Next() { return gRng(); }
template <typename... T> void Log(T... values) { (gLog.push_back(static_cast<int64_t>(values)), ...); }

uint32_t HashBytes(const void *data, size_t n)
{
    uint32_t h = 0x811c9dc5u;
    const auto *p = static_cast<const uint8_t *>(data);
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x01000193u;
    return h;
}

#define CHECK(cond)                                                                         \
    do {                                                                                    \
        ++ctx.cases;                                                                        \
        if (!(cond)) ctx.Fail("line %d: check failed: %s", __LINE__, #cond);                \
    } while (0)

#define CHECK_EQ(a, b)                                                                      \
    do {                                                                                    \
        ++ctx.cases;                                                                        \
        if (!((a) == (b))) ctx.Fail("line %d: mismatch: %s != %s", __LINE__, #a, #b);       \
    } while (0)

template <unsigned Slot, typename Ret, typename... Args> Ret CallSlot(void *obj, Args... args)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<Ret(__thiscall *)(void *, Args...)>(vt[Slot])(obj, args...);
}

inline ResFace *AsResFace(uint8_t *mem) { return static_cast<ResFace *>(reinterpret_cast<Res *>(mem)); }
inline FactoryFace *AsFactoryFace(uint8_t *mem) { return static_cast<FactoryFace *>(reinterpret_cast<Factory *>(mem)); }
inline cGZPersistDBRecord *AsBmpRecordFace(uint8_t *mem) { return static_cast<cGZPersistDBRecord *>(reinterpret_cast<BmpRec *>(mem)); }

std::vector<size_t> GetFreedSizes(difftest::FreeRecorder &rec)
{
    rec.Stop();
    size_t buf[256];
    const size_t n = rec.SortedSizes(buf, 256);
    return std::vector<size_t>(buf, buf + n);
}

// ---- Fake cIGZBuffer ----

constexpr int kMaxBuffers = 4;
constexpr size_t kSurfaceCap = 0x2000;

struct FakeBuffer {
    void *const *vtable;
    int id;
    uint32_t width, height, bpp, bytesPerPixel, stride, format, bits;
    cGZRect bounds;
    bool hasTransparency;
    uint32_t transparentColor;
    bool qiFail;
    bool initFail;
    bool lockFail;
    bool lockFailSecond;
    int lockCount;
    uint8_t *surfaceOverride;
};

FakeBuffer gBuf[kMaxBuffers];
alignas(16) uint8_t gSurface[kMaxBuffers][kSurfaceCap];
void *gBufTable[48];

int BufId(const void *p)
{
    for (int i = 0; i < kMaxBuffers; ++i)
        if (p == &gBuf[i]) return i;
    return -1;
}

bool __fastcall Buf_QI(FakeBuffer *self, void *, uint32_t riid, void **out)
{
    Log(100, self->id, riid, out != nullptr ? 1 : 0);
    if (self->qiFail) return false;
    if (out) *out = reinterpret_cast<void *>(0x44440000u + static_cast<uint32_t>(self->id) * 0x10u + (riid & 0xfu));
    return true;
}
uint32_t __fastcall Buf_AddRef(FakeBuffer *self, void *) { Log(101, self->id); return 2; }
uint32_t __fastcall Buf_Release(FakeBuffer *self, void *) { Log(102, self->id); return 1; }
bool __fastcall Buf_Init(FakeBuffer *self, void *, uint32_t w, uint32_t h, uint32_t fmt, uint32_t bits)
{
    Log(103, self->id, w, h, fmt, bits);
    if (self->initFail) return false;
    self->width = w;
    self->height = h;
    self->format = fmt;
    self->bits = bits;
    self->bpp = bits;
    self->bytesPerPixel = bits >> 3;
    return true;
}
bool __fastcall Buf_Shutdown(FakeBuffer *self, void *) { Log(104, self->id); return true; }
bool __fastcall Buf_Lock(FakeBuffer *self, void *, uint32_t flags)
{
    Log(106, self->id, flags);
    ++self->lockCount;
    if (self->lockFail) return false;
    if (self->lockFailSecond && self->lockCount >= 2) return false;
    return true;
}
bool __fastcall Buf_Unlock(FakeBuffer *self, void *, uint32_t flags) { Log(107, self->id, flags); return true; }
uint32_t __fastcall Buf_GetWidth(FakeBuffer *self, void *) { Log(109, self->id); return self->width; }
uint32_t __fastcall Buf_GetHeight(FakeBuffer *self, void *) { Log(110, self->id); return self->height; }
const cGZRect *__fastcall Buf_GetBoundsPtr(FakeBuffer *self, void *) { Log(112, self->id); return &self->bounds; }
cGZColorType *__fastcall Buf_GetNativeColorType(FakeBuffer *self, void *, cGZColorType *out)
{
    Log(115, self->id);
    out->format = self->format;
    out->bits = self->bits;
    return out;
}
uint32_t __fastcall Buf_GetBitsPerPixel(FakeBuffer *self, void *) { Log(116, self->id); return self->bpp; }
uint32_t __fastcall Buf_GetBytesPerPixel(FakeBuffer *self, void *) { Log(117, self->id); return self->bytesPerPixel; }
void __fastcall Buf_SetPixel(FakeBuffer *self, void *, uint32_t x, uint32_t y, uint32_t val)
{
    Log(122, self->id, x, y, val);
}
void __fastcall Buf_SetTransparency(FakeBuffer *self, void *, uint32_t color)
{
    Log(123, self->id, color);
    self->hasTransparency = true;
    self->transparentColor = color;
}
bool __fastcall Buf_GetTransparentColor(FakeBuffer *self, void *, uint32_t *out)
{
    Log(126, self->id);
    if (!self->hasTransparency) return false;
    *out = self->transparentColor;
    return true;
}
void __fastcall Buf_RemoveTransparency(FakeBuffer *self, void *)
{
    Log(127, self->id);
    self->hasTransparency = false;
}
bool __fastcall Buf_Blt(FakeBuffer *self, void *, cIGZBuffer *src, const cGZRect *sr, const cGZRect *dr, const cGZRect *clip)
{
    Log(129, self->id, BufId(src), sr ? sr->right : -1, dr ? dr->bottom : -1, clip != nullptr ? 1 : 0);
    return true;
}
uint32_t __fastcall Buf_RGBToNative(FakeBuffer *self, void *, uint8_t r, uint8_t g, uint8_t b)
{
    Log(130, self->id, r, g, b);
    return (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
}
bool __fastcall Buf_NativeToRGB(FakeBuffer *, void *, uint32_t val, uint8_t *r, uint8_t *g, uint8_t *b)
{
    *r = static_cast<uint8_t>((val >> 8) ^ 0x55u);
    *g = static_cast<uint8_t>((val & 0xffu) ^ 0xaau);
    *b = static_cast<uint8_t>((val * 7u) & 0xffu);
    return true;
}
void *__fastcall Buf_GetSurfaceBits(FakeBuffer *self, void *)
{
    Log(134, self->id);
    return self->surfaceOverride ? self->surfaceOverride : gSurface[self->id];
}
uint32_t __fastcall Buf_GetSurfaceStride(FakeBuffer *self, void *) { Log(135, self->id); return self->stride; }

void InitBufTable()
{
    static bool done = false;
    if (done) return;
    done = true;
    for (auto &slot : gBufTable) slot = nullptr;
    gBufTable[0] = reinterpret_cast<void *>(&Buf_QI);
    gBufTable[1] = reinterpret_cast<void *>(&Buf_AddRef);
    gBufTable[2] = reinterpret_cast<void *>(&Buf_Release);
    gBufTable[3] = reinterpret_cast<void *>(&Buf_Init);
    gBufTable[4] = reinterpret_cast<void *>(&Buf_Shutdown);
    gBufTable[6] = reinterpret_cast<void *>(&Buf_Lock);
    gBufTable[7] = reinterpret_cast<void *>(&Buf_Unlock);
    gBufTable[9] = reinterpret_cast<void *>(&Buf_GetWidth);
    gBufTable[10] = reinterpret_cast<void *>(&Buf_GetHeight);
    gBufTable[12] = reinterpret_cast<void *>(&Buf_GetBoundsPtr);
    gBufTable[15] = reinterpret_cast<void *>(&Buf_GetNativeColorType);
    gBufTable[16] = reinterpret_cast<void *>(&Buf_GetBitsPerPixel);
    gBufTable[17] = reinterpret_cast<void *>(&Buf_GetBytesPerPixel);
    gBufTable[22] = reinterpret_cast<void *>(&Buf_SetPixel);
    gBufTable[23] = reinterpret_cast<void *>(&Buf_SetTransparency);
    gBufTable[26] = reinterpret_cast<void *>(&Buf_GetTransparentColor);
    gBufTable[27] = reinterpret_cast<void *>(&Buf_RemoveTransparency);
    gBufTable[29] = reinterpret_cast<void *>(&Buf_Blt);
    gBufTable[30] = reinterpret_cast<void *>(&Buf_RGBToNative);
    gBufTable[31] = reinterpret_cast<void *>(&Buf_NativeToRGB);
    gBufTable[34] = reinterpret_cast<void *>(&Buf_GetSurfaceBits);
    gBufTable[35] = reinterpret_cast<void *>(&Buf_GetSurfaceStride);
}

void ResetBuffers()
{
    InitBufTable();
    for (int i = 0; i < kMaxBuffers; ++i) {
        std::memset(&gBuf[i], 0, sizeof(FakeBuffer));
        gBuf[i].vtable = gBufTable;
        gBuf[i].id = i;
        gBuf[i].width = 4;
        gBuf[i].height = 3;
        gBuf[i].bpp = 16;
        gBuf[i].bytesPerPixel = 2;
        gBuf[i].stride = 8;
        gBuf[i].format = 5;
        gBuf[i].bits = 16;
        gBuf[i].bounds = {0, 0, 4 + i, 3 + i};
        for (size_t j = 0; j < kSurfaceCap; ++j) gSurface[i][j] = static_cast<uint8_t>((i * 37 + j * 13 + 7) & 0xff);
    }
}

// ---- Fake GZCOM ----

struct FakeCOM {
    void *const *vtable;
};
FakeCOM gCom;
void *gComTable[8];
int gComNextBuf = 0;
bool gComFail = false;

uint32_t __fastcall Com_GetClassObject(FakeCOM *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Log(200, clsid, iid);
    if (gComFail || gComNextBuf >= kMaxBuffers) {
        *out = nullptr;
        return 0xab12cd00u; // non-zero upper bytes verify callers test al only
    }
    *out = &gBuf[gComNextBuf++];
    return 0xab12cd01u;
}

cIGZCOM *__cdecl FakeGZCOM()
{
    gComTable[3] = reinterpret_cast<void *>(&Com_GetClassObject);
    gCom.vtable = gComTable;
    return reinterpret_cast<cIGZCOM *>(&gCom);
}

// ---- Fake serial record (memory stream + write log) ----

struct StreamState {
    std::vector<uint8_t> in;
    size_t pos = 0;
    int failAfterReads = -1;
    int readCalls = 0;
    int failAfterWrites = -1;
    int writeCalls = 0;
    std::vector<uint8_t> out;
    bool bmpRowMask = false; // for WriteBmp: mask out uninitialized row padding
    uint32_t bmpRowBytes = 0;
    uint32_t bmpPixelRowBytes = 0;
    uint32_t bmpHeight = 0;

    void Reset()
    {
        in.clear();
        pos = 0;
        failAfterReads = -1;
        readCalls = 0;
        failAfterWrites = -1;
        writeCalls = 0;
        out.clear();
        out.reserve(131072);
        bmpRowMask = false;
    }

    template <typename T> void Push(const T &v)
    {
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        in.insert(in.end(), p, p + sizeof(T));
    }

    bool ReadRaw(void *dst, uint32_t size)
    {
        ++readCalls;
        if (failAfterReads >= 0 && readCalls > failAfterReads) return false;
        if (pos + size > in.size()) return false;
        if (size) std::memcpy(dst, in.data() + pos, size);
        pos += size;
        return true;
    }

    bool WriteRaw(const void *src, uint32_t size)
    {
        ++writeCalls;
        if (failAfterWrites >= 0 && writeCalls > failAfterWrites) return false;
        const auto *p = static_cast<const uint8_t *>(src);
        if (bmpRowMask && writeCalls == 3 && size == bmpRowBytes * bmpHeight) {
            for (uint32_t y = 0; y < bmpHeight; ++y) {
                const uint8_t *row = p + y * bmpRowBytes;
                out.insert(out.end(), row, row + bmpPixelRowBytes);
            }
        } else {
            out.insert(out.end(), p, p + size);
        }
        return true;
    }
};

StreamState gStream;

struct FakeRecord {
    void *const *vtable;
};
FakeRecord gRec;
void *gRecTable[64];

bool __fastcall Rec_GetUint32Array(FakeRecord *, void *, uint32_t *dst, uint32_t count)
{
    Log(312, count);
    return gStream.ReadRaw(dst, count * 4u);
}
bool __fastcall Rec_GetUint32(FakeRecord *, void *, uint32_t *dst)
{
    Log(313);
    return gStream.ReadRaw(dst, 4);
}
bool __fastcall Rec_GetSint32(FakeRecord *, void *, int32_t *dst)
{
    Log(315);
    return gStream.ReadRaw(dst, 4);
}
bool __fastcall Rec_GetVoid(FakeRecord *, void *, void *dst, uint32_t size)
{
    Log(327, size);
    return gStream.ReadRaw(dst, size);
}
bool __fastcall Rec_SetUint32(FakeRecord *, void *, uint32_t val)
{
    Log(337, val);
    return gStream.WriteRaw(&val, 4);
}
bool __fastcall Rec_SetSint32(FakeRecord *, void *, int32_t val)
{
    Log(339, val);
    return gStream.WriteRaw(&val, 4);
}
bool __fastcall Rec_SetVoid(FakeRecord *, void *, const void *src, uint32_t size)
{
    Log(351, size);
    return gStream.WriteRaw(src, size);
}

cIGZPersistDBSerialRecord *GetFakeRecord()
{
    static bool done = false;
    if (!done) {
        done = true;
        for (auto &s : gRecTable) s = nullptr;
        gRecTable[12] = reinterpret_cast<void *>(&Rec_GetUint32Array);
        gRecTable[13] = reinterpret_cast<void *>(&Rec_GetUint32);
        gRecTable[15] = reinterpret_cast<void *>(&Rec_GetSint32);
        gRecTable[27] = reinterpret_cast<void *>(&Rec_GetVoid);
        gRecTable[37] = reinterpret_cast<void *>(&Rec_SetUint32);
        gRecTable[39] = reinterpret_cast<void *>(&Rec_SetSint32);
        gRecTable[51] = reinterpret_cast<void *>(&Rec_SetVoid);
        gRec.vtable = gRecTable;
    }
    return reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRec);
}

// ---- Stand-in codecs & BMP pixel decoder ----

bool gCompressFail = false;
uint32_t gCompressOutSize = 0;

bool __stdcall FakeCompress(const void *src, uint32_t size, void *dst, uint32_t *outSize)
{
    Log(400, size, *outSize, HashBytes(src, size));
    if (gCompressFail) return false;
    const uint32_t n = gCompressOutSize ? gCompressOutSize : (size > 0 ? std::min<uint32_t>(size, 64u) : 4u);
    auto *d = static_cast<uint8_t *>(dst);
    for (uint32_t i = 0; i < n; ++i) d[i] = static_cast<uint8_t>((i * 29u + size) & 0xffu);
    *outSize = n;
    return true;
}

bool gDecompressFail = false;
int32_t gDecompressSizeDelta = 0;

bool __stdcall FakeDecompress(const void *src, uint32_t size, void *dst, uint32_t dstSize, uint32_t *outSize)
{
    Log(401, size, dstSize, *outSize, HashBytes(src, size));
    if (gDecompressFail) return false;
    auto *d = static_cast<uint8_t *>(dst);
    for (uint32_t i = 0; i < dstSize; ++i) d[i] = static_cast<uint8_t>((i * 19u + size + 3u) & 0xffu);
    *outSize = static_cast<uint32_t>(static_cast<int32_t>(dstSize) + gDecompressSizeDelta);
    return true;
}

bool gDecodeBmpResult = true;

bool __fastcall FakeDecodeBmpPixels(void *, void *, const void *bmi, const uint8_t *pixels)
{
    const auto *hdr = static_cast<const BITMAPINFOHEADER *>(bmi);
    const uint32_t rawBits = static_cast<uint32_t>(hdr->biBitCount) * static_cast<uint32_t>(hdr->biWidth);
    const uint32_t byteRow = (((rawBits - 1u) | 7u) + 1u) >> 3;
    const uint32_t paddedRow = ((byteRow - 1u) | 3u) + 1u;
    const uint32_t pixelBytes = paddedRow * static_cast<uint32_t>(hdr->biHeight);
    uint32_t palBytes = 0;
    if (hdr->biBitCount == 4) palBytes = hdr->biClrUsed ? hdr->biClrUsed * 4u : 0x40u;
    else if (hdr->biBitCount == 8) palBytes = hdr->biClrUsed ? hdr->biClrUsed * 4u : 0x400u;
    Log(402, hdr->biWidth, hdr->biHeight, hdr->biBitCount, hdr->biClrUsed,
        HashBytes(static_cast<const uint8_t *>(bmi) + sizeof(BITMAPINFOHEADER), palBytes),
        HashBytes(pixels, pixelBytes));
    return gDecodeBmpResult;
}

// ---- Stand-in cGZDBSDFRecord file I/O ----

bool gSdfOpenOk = true;
bool __fastcall FakeSdfOpenFile(void *, void *, const cGZPersistResourceKey *key, const cIGZString *path, uint32_t mode)
{
    Log(500, key ? key->type : 0xdeadbeefu, path ? path->Strlen() : 0u, mode);
    return gSdfOpenOk;
}
bool __fastcall FakeSdfGetFieldVoid(void *, void *, void *dst, uint32_t size)
{
    Log(501, size);
    return gStream.ReadRaw(dst, size);
}
bool __fastcall FakeSdfSetFieldVoid(void *, void *, const void *src, uint32_t size)
{
    Log(502, size);
    return gStream.WriteRaw(src, size);
}
bool __fastcall FakeSdfClose(void *, void *)
{
    Log(503);
    return true;
}

// ---- Stand-in Win32 resource IAT ----

struct FakeWinRes {
    HMODULE moduleHandle = reinterpret_cast<HMODULE>(0x12340000);
    HRSRC hrsrc = reinterpret_cast<HRSRC>(0x23450000);
    HGLOBAL hglobal = reinterpret_cast<HGLOBAL>(0x34560000);
    std::vector<uint8_t> payload;
    bool findFail = false;
    bool sizeZero = false;
    bool loadFail = false;
} gWinRes;

HMODULE WINAPI FakeGetModuleHandleA(LPCSTR name)
{
    Log(600, name != nullptr ? 1 : 0);
    return gWinRes.moduleHandle;
}
HRSRC WINAPI FakeFindResourceA(HMODULE mod, LPCSTR name, LPCSTR type)
{
    Log(601, reinterpret_cast<uintptr_t>(mod), reinterpret_cast<uintptr_t>(name), reinterpret_cast<uintptr_t>(type));
    return gWinRes.findFail ? nullptr : gWinRes.hrsrc;
}
DWORD WINAPI FakeSizeofResource(HMODULE mod, HRSRC res)
{
    Log(602, reinterpret_cast<uintptr_t>(mod), reinterpret_cast<uintptr_t>(res));
    return gWinRes.sizeZero ? 0 : static_cast<DWORD>(gWinRes.payload.size());
}
HGLOBAL WINAPI FakeLoadResource(HMODULE mod, HRSRC res)
{
    Log(603, reinterpret_cast<uintptr_t>(mod), reinterpret_cast<uintptr_t>(res));
    return gWinRes.loadFail ? nullptr : gWinRes.hglobal;
}
LPVOID WINAPI FakeLockResource(HGLOBAL res)
{
    Log(604, reinterpret_cast<uintptr_t>(res));
    return gWinRes.payload.data();
}

struct IatPatch {
    void **slot;
    void *saved;
    IatPatch(uint32_t rva, void *fn) : slot(GameAddress<void *>(rva)), saved(*slot)
    {
        DWORD old = 0;
        VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old);
        *slot = fn;
        VirtualProtect(slot, sizeof(void *), old, &old);
    }
    ~IatPatch()
    {
        DWORD old = 0;
        VirtualProtect(slot, sizeof(void *), PAGE_READWRITE, &old);
        *slot = saved;
        VirtualProtect(slot, sizeof(void *), old, &old);
    }
};

struct CommonPatches {
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &FakeGZCOM};
    shape::StandIn compress{0x9b6670, &CompressBuffer, &FakeCompress};
    shape::StandIn decompress{0x9b6860, &DecompressBuffer, &FakeDecompress};
    shape::StandIn decodeBmp{0x9c44d0, &Res::DecodeBmpPixels, &FakeDecodeBmpPixels};
    shape::StandIn sdfOpen{0x9a1c80, shape::OurVirtualBody<cGZDBSDFRecord>(&cGZDBSDFRecord::OpenFile), &FakeSdfOpenFile};
    shape::StandIn sdfRead{0x9a1460, shape::OurVirtualBody<cGZDBSDFRecord>(&cGZDBSDFRecord::GetFieldVoid), &FakeSdfGetFieldVoid};
    shape::StandIn sdfWrite{0x9a28d0, shape::OurVirtualBody<cGZDBSDFRecord>(&cGZDBSDFRecord::SetFieldVoid), &FakeSdfSetFieldVoid};
    shape::StandIn sdfClose{
        0x99ba60,
        shape::VirtualMemberCode(&cGZPersistDBRecord::Close,
                                 static_cast<void *const *>(const_cast<void *>(cGZDBSDFRecord::OwnRecordVTable()))),
        &FakeSdfClose};
    IatPatch iatMod{kIatGetModuleHandleA, reinterpret_cast<void *>(&FakeGetModuleHandleA)};
    IatPatch iatFind{kIatFindResourceA, reinterpret_cast<void *>(&FakeFindResourceA)};
    IatPatch iatSize{kIatSizeofResource, reinterpret_cast<void *>(&FakeSizeofResource)};
    IatPatch iatLoad{kIatLoadResource, reinterpret_cast<void *>(&FakeLoadResource)};
    IatPatch iatLock{kIatLockResource, reinterpret_cast<void *>(&FakeLockResource)};
    // Mirror our stand-in patches into cGZDBSDFRecord's own vtables too so virtual calls on our cGZDBSDFRecord match.
    vtpair::MirrorSlots mirrorSdf{cGZDBSDFRecord::kVTable, shape::GameVTable(cGZDBSDFRecord::kVTable), {4, 5, 14}};
    vtpair::MirrorSlots mirrorSdfSerial{cGZDBSDFRecord::kSerialVTable, shape::GameVTable(cGZDBSDFRecord::kSerialVTable), {27, 51}};
};

// Helper: construct an original cGZBufferResource in place (matching 0x9c1e90's inlined ctor).
void ConstructOriginalBufferResource(uint8_t *mem, cIGZBuffer *buf)
{
    std::memset(mem, 0, sizeof(Res));
    OriginalFunction<void *(__thiscall *)(void *), 0x9b5fd0>()(mem);
    shape::VTableAt(mem, 0) = shape::GameVTable(Res::kVTable);
    shape::VTableAt(mem, 0x1c) = shape::GameVTable(Res::kBufferFaceVTable);
    reinterpret_cast<Res *>(mem)->mBuffer = buf;
}

// Helper: construct our cGZBufferResource in place with a specific mBuffer.
Res *ConstructOurBufferResource(uint8_t *mem, cIGZBuffer *buf)
{
    const bool savedFail = gComFail;
    const size_t savedLog = gLog.size();
    gComFail = true;
    Res *r = ::new (mem) Res();
    gComFail = savedFail;
    gLog.resize(savedLog);
    r->mBuffer = buf;
    return r;
}

// Helper: construct an original cGZDBRecordBitmapRes in place.
void ConstructOriginalBitmapRes(uint8_t *mem)
{
    std::memset(mem, 0, sizeof(BmpRec));
    OriginalFunction<void *(__thiscall *)(void *, void *, uint32_t), 0x99b840>()(mem, nullptr, 1);
    shape::VTableAt(mem, 0) = shape::GameVTable(BmpRec::kVTable);
    shape::VTableAt(mem, 4) = shape::GameVTable(BmpRec::kRecordVTable);
    shape::VTableAt(mem, 0x20) = shape::GameVTable(BmpRec::kOStreamVTable);
    shape::VTableAt(mem, 0x30) = shape::GameVTable(BmpRec::kIStreamVTable);
}

// Helper: build a fake cIGZPersistResource for ReadRecord / WriteRecord tests.
struct FakePersistRes {
    void *const *vtable;
    uint32_t type;
    bool qiOk;
    bool rwOk;
    void *bufResIface;
};
FakePersistRes gFakeRes;
void *gFakeResTable[8];
struct FakeBufResIface {
    void *const *vtable;
};
FakeBufResIface gFakeBufRes;
void *gFakeBufResTable[8];

uint32_t __fastcall FakeBufRes_Release(FakeBufResIface *, void *) { Log(702); return 0; }
bool __fastcall FakeBufRes_Read(FakeBufResIface *, void *, void *rec, const cGZColorType *ct)
{
    Log(706, rec != nullptr ? 1 : 0, ct ? ct->format : 0u, ct ? ct->bits : 0u);
    return gFakeRes.rwOk;
}
bool __fastcall FakeBufRes_Write(FakeBufResIface *, void *, void *rec, uint32_t fmt)
{
    Log(707, rec != nullptr ? 1 : 0, fmt);
    return gFakeRes.rwOk;
}
bool __fastcall FakePersistRes_QI(FakePersistRes *self, void *, uint32_t riid, void **out)
{
    Log(710, riid);
    if (!self->qiOk) return false;
    *out = self->bufResIface;
    return true;
}
uint32_t __fastcall FakePersistRes_GetType(FakePersistRes *self, void *)
{
    Log(715);
    return self->type;
}

void InitFakePersistRes()
{
    static bool done = false;
    if (done) return;
    done = true;
    gFakeBufResTable[2] = reinterpret_cast<void *>(&FakeBufRes_Release);
    gFakeBufResTable[6] = reinterpret_cast<void *>(&FakeBufRes_Read);
    gFakeBufResTable[7] = reinterpret_cast<void *>(&FakeBufRes_Write);
    gFakeBufRes.vtable = gFakeBufResTable;
    gFakeResTable[0] = reinterpret_cast<void *>(&FakePersistRes_QI);
    gFakeResTable[5] = reinterpret_cast<void *>(&FakePersistRes_GetType);
    gFakeRes.vtable = gFakeResTable;
    gFakeRes.bufResIface = &gFakeBufRes;
}

} // namespace

// ============================================================================
// 1. cGZBufferResource slots (QI, SetBuffer, GetBuffer, QueryBuffer, SetKey/Type/Group/Instance, slots 13-15, dtor)
// ============================================================================
// Covers: 0x9c38b0, 0x9c1df0, 0x9c1f50, 0x9c3d60, 0x9c1f70, 0x9c390f
DIFF_TEST(GZBufferResource_Slots, 0x9c38b0)
{
    CommonPatches patches;

    const uint32_t iids[] = {1, cGZPersistResource::kIid, ResFace::kIid, cIGZBuffer::kIid, 0xdeadbeef};

    for (int trial = 0; trial < 40; ++trial) {
        const bool hasBuf = (trial & 1) != 0;
        const bool bufQiFail = (trial & 2) != 0;
        const bool nullOut = (trial & 4) != 0;
        const uint32_t riid = iids[trial % 5];

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].qiFail = bufQiFail;
            gBuf[1].qiFail = (trial & 8) != 0;
            gLog.clear();
            gLog.reserve(256);

            difftest::FreeRecorder freeRec;
            auto *mem = static_cast<uint8_t *>(::operator new(sizeof(Res)));
            if (ours) ConstructOurBufferResource(mem, hasBuf ? reinterpret_cast<cIGZBuffer *>(&gBuf[0]) : nullptr);
            else ConstructOriginalBufferResource(mem, hasBuf ? reinterpret_cast<cIGZBuffer *>(&gBuf[0]) : nullptr);

            // Primary QueryInterface (slot 0)
            void *out1 = reinterpret_cast<void *>(0x11111111);
            bool qi1 = false;
            if (!nullOut || riid == ResFace::kIid || (hasBuf && !bufQiFail)) {
                qi1 = CallSlot<0, bool>(mem, riid, nullOut ? nullptr : &out1);
            }
            if (out1 == mem) out1 = reinterpret_cast<void *>(0xaaaa0000);
            else if (out1 == AsResFace(mem)) out1 = reinterpret_cast<void *>(0xaaaa001c);
            Log(1, qi1, reinterpret_cast<uintptr_t>(out1));

            // Face +0x1c QueryInterface adjustor thunk (slot 0 on +0x1c)
            void *out2 = reinterpret_cast<void *>(0x22222222);
            bool qi2 = false;
            if (!nullOut || riid == ResFace::kIid || (hasBuf && !bufQiFail)) {
                qi2 = CallSlot<0, bool>(AsResFace(mem), riid, nullOut ? nullptr : &out2);
            }
            if (out2 == mem) out2 = reinterpret_cast<void *>(0xaaaa0000);
            else if (out2 == AsResFace(mem)) out2 = reinterpret_cast<void *>(0xaaaa001c);
            Log(2, qi2, reinterpret_cast<uintptr_t>(out2));

            // SetKey / SetType / SetGroup / SetInstance / GetKey (slots 3, 4, 8, 9, 10)
            cGZPersistResourceKey k{0x11, 0x22, 0x33, 0x44};
            Log(3, CallSlot<4, bool>(mem, &k));
            Log(4, CallSlot<8, bool>(mem, 0x101u));
            Log(5, CallSlot<9, bool>(mem, 0x202u));
            Log(6, CallSlot<10, bool>(mem, 0x303u));
            Log(7, CallSlot<5, uint32_t>(mem), CallSlot<6, uint32_t>(mem), CallSlot<7, uint32_t>(mem));

            // Unidentified slots 13, 14, 15
            Log(8, CallSlot<13, bool>(mem, 0x123u), CallSlot<14, bool>(mem, 0x456u),
                CallSlot<15, bool>(mem, 0x789u));

            // Face +0x1c: GetBuffer (slot 4), QueryBuffer (slot 5), SetBuffer (slot 3)
            cIGZBuffer *got = reinterpret_cast<cIGZBuffer *>(0x33333333);
            Log(9, CallSlot<4, bool>(AsResFace(mem), &got), reinterpret_cast<uintptr_t>(got));
            void *qbuf = reinterpret_cast<void *>(0x44444444);
            Log(10, CallSlot<5, bool>(AsResFace(mem), riid, &qbuf), reinterpret_cast<uintptr_t>(qbuf));

            cIGZBuffer *nextBuf = (trial % 3 == 0) ? nullptr : reinterpret_cast<cIGZBuffer *>(&gBuf[1]);
            Log(11, CallSlot<3, bool>(AsResFace(mem), nextBuf));
            got = reinterpret_cast<cIGZBuffer *>(0x55555555);
            Log(12, CallSlot<4, bool>(AsResFace(mem), &got), reinterpret_cast<uintptr_t>(got));

            // Deleting destructor (slot 12): flags 0 vs 1
            const uint32_t flags = (trial & 1) ? 1u : 0u;
            void *retDtor = CallSlot<12, void *>(mem, flags);
            Log(13, retDtor == mem ? 1 : 0);
            if (!(flags & 1)) {
                Log(14, reinterpret_cast<uintptr_t>(reinterpret_cast<Res *>(mem)->mBuffer));
                ::operator delete(mem, sizeof(Res));
            }
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 2. cGZBufferResource::Read (0x9c3030)
// ============================================================================
DIFF_TEST(GZBufferResource_Read, 0x9c3030)
{
    CommonPatches patches;

    const uint32_t kinds[] = {0x4d42u, 1u, 2u, Res::kResourceType, 0x9999u};
    for (int trial = 0; trial < 80; ++trial) {
        const uint32_t kind = kinds[trial % 5];
        const bool nullRec = (trial == 0);
        const bool nullBuf = (trial == 1);
        const bool paddedStride = (trial & 2) != 0;
        const bool initFail = (trial % 11 == 0);
        const bool lockFail = (trial % 13 == 0);
        const int failReads = (trial % 7 == 0) ? (trial % 5) : -1;

        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 1;
            gComFail = (trial % 17 == 0);
            gBuf[0].initFail = initFail;
            gBuf[0].lockFail = lockFail;
            gBuf[0].stride = paddedStride ? 12 : 8; // width=4, 16-bit -> rowBytes=8
            gDecompressFail = (trial % 9 == 0);
            gDecompressSizeDelta = (trial % 10 == 0) ? -1 : 0;
            gDecodeBmpResult = (trial & 4) != 0;

            gStream.Reset();
            gStream.failAfterReads = failReads;
            if (kind == 0x4d42u) {
                gStream.Push<uint32_t>(0x12344d42u);
                gStream.Push<uint32_t>(0u);
                uint8_t rest[6] = {1, 2, 3, 4, 5, 6};
                for (auto b : rest) gStream.Push(b);
                BITMAPINFOHEADER bmi{};
                bmi.biSize = sizeof(bmi);
                bmi.biWidth = 4;
                bmi.biHeight = 2;
                bmi.biPlanes = 1;
                bmi.biBitCount = 24;
                gStream.Push(bmi);
                for (int i = 0; i < 24; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 10));
            } else if (kind == 1u) {
                const uint32_t w = 4, h = 2;
                const uint32_t dataSize = paddedStride ? 24u : 16u;
                gStream.Push<uint32_t>(1u);
                gStream.Push<uint32_t>(dataSize);
                gStream.Push<uint32_t>(w);
                gStream.Push<uint32_t>(h);
                gStream.Push<int32_t>(5);
                for (uint32_t i = 0; i < dataSize; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i * 7 + 3));
            } else if (kind == 2u) {
                gStream.Push<uint32_t>(2u);
                gStream.Push<uint32_t>(12u);
                gStream.Push<uint32_t>(4u);
                gStream.Push<uint32_t>(2u);
                gStream.Push<int32_t>(5);
                for (int i = 0; i < 12; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i * 5 + 1));
            } else if (kind == Res::kResourceType) {
                const uint32_t w = (trial % 3 == 0) ? 0u : 3u;
                const uint32_t h = (trial % 4 == 0) ? 0u : 2u;
                gStream.Push<uint32_t>(Res::kResourceType);
                gStream.Push<uint32_t>(w);
                gStream.Push<uint32_t>(h);
                for (uint32_t i = 0; i < w * h; ++i) gStream.Push<uint32_t>(0x1000u + i * 17u);
            } else {
                gStream.Push<uint32_t>(kind);
                gStream.Push<uint32_t>(0u);
            }

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;
            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = nullBuf ? nullptr : reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            cGZColorType ct{5, 16};
            const bool res = CallSlot<6, bool>(AsResFace(mem), nullRec ? nullptr : GetFakeRecord(), &ct);
            Log(999, res, HashBytes(gSurface[0], 64));
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }

    // B7 guard (ORIGINAL-BUG 0x9c3370): packed dataSize = h * rowBytes with padded stride must clamp reads to dataSize
    // rather than over-reading past temp. (Our side only; original performs a heap over-read.)
    {
        ResetBuffers();
        gComNextBuf = 1;
        gComFail = false;
        gBuf[0].stride = 12; // width=4, 16-bit -> rowBytes=8, stride=12
        std::memset(gSurface[0], 0xcc, 64);

        gStream.Reset();
        const uint32_t w = 4, h = 3, dataSize = w * h * 2u; // 24 bytes packed
        gStream.Push<uint32_t>(1u);
        gStream.Push<uint32_t>(dataSize);
        gStream.Push<uint32_t>(w);
        gStream.Push<uint32_t>(h);
        gStream.Push<int32_t>(5);
        for (uint32_t i = 0; i < dataSize; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(0x10u + i));

        alignas(16) uint8_t mem[sizeof(Res)];
        ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        cGZColorType ct{5, 16};
        const bool readOk = CallSlot<6, bool>(AsResFace(mem), GetFakeRecord(), &ct);
        CHECK(readOk);
        // Row 0: srcOffset=0, copies 8 bytes (0x10..0x17) -> dst[0..7]
        for (uint32_t i = 0; i < 8; ++i) CHECK_EQ(gSurface[0][i], static_cast<uint8_t>(0x10u + i));
        // Row 1: srcOffset=12, copies 8 bytes (0x1c..0x23) -> dst[8..15]
        for (uint32_t i = 0; i < 8; ++i) CHECK_EQ(gSurface[0][8 + i], static_cast<uint8_t>(0x10u + 12 + i));
        // Row 2: srcOffset=24 == dataSize, skipped -> dst[16..23] untouched (0xcc)
        for (uint32_t i = 0; i < 8; ++i) CHECK_EQ(gSurface[0][16 + i], 0xccu);
        reinterpret_cast<Res *>(mem)->~Res();
    }
    // Partial last row: w=4, h=2, stride=12, dataSize=16 -> row 1 has avail=4 < rowBytes=8
    {
        ResetBuffers();
        gComNextBuf = 1;
        gComFail = false;
        gBuf[0].stride = 12;
        std::memset(gSurface[0], 0xdd, 64);

        gStream.Reset();
        gStream.Push<uint32_t>(1u);
        gStream.Push<uint32_t>(16u);
        gStream.Push<uint32_t>(4u);
        gStream.Push<uint32_t>(2u);
        gStream.Push<int32_t>(5);
        for (uint32_t i = 0; i < 16; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(0x20u + i));

        alignas(16) uint8_t mem[sizeof(Res)];
        ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        cGZColorType ct{5, 16};
        const bool readOk = CallSlot<6, bool>(AsResFace(mem), GetFakeRecord(), &ct);
        CHECK(readOk);
        for (uint32_t i = 0; i < 4; ++i) CHECK_EQ(gSurface[0][8 + i], static_cast<uint8_t>(0x20u + 12 + i));
        for (uint32_t i = 4; i < 8; ++i) CHECK_EQ(gSurface[0][8 + i], 0xddu);
        reinterpret_cast<Res *>(mem)->~Res();
    }
}

// ============================================================================
// 3. cGZBufferResource::Write (0x9c3af0)
// ============================================================================
DIFF_TEST(GZBufferResource_Write, 0x9c3af0)
{
    CommonPatches patches;

    const uint32_t fmts[] = {Res::kWriteFormatCompressed, Res::kWriteFormatBmp, 0u, 99u};
    for (int trial = 0; trial < 24; ++trial) {
        const uint32_t fmt = fmts[trial % 4];
        const bool nullRec = (trial == 0);
        const bool nullBuf = (trial == 1);
        const bool lockFail = (trial % 5 == 0);

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].lockFail = lockFail;
            gBuf[0].bpp = (trial & 8) ? 32 : 16;
            gBuf[0].width = 4;
            gBuf[0].height = 2;
            gBuf[0].stride = 8;
            gCompressFail = (trial & 4) != 0;
            gStream.Reset();
            if (fmt == Res::kWriteFormatBmp) {
                gStream.bmpRowMask = true;
                gStream.bmpRowBytes = 12;
                gStream.bmpPixelRowBytes = 12;
                gStream.bmpHeight = 2;
            }
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = nullBuf ? nullptr : reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            const bool ok = CallSlot<7, bool>(AsResFace(mem), nullRec ? nullptr : GetFakeRecord(), fmt);
            Log(999, ok, HashBytes(gStream.out.data(), gStream.out.size()));
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 4. cGZBufferResource::ReadBmp (0x9c3dd0)
// ============================================================================
DIFF_TEST(GZBufferResource_ReadBmp, 0x9c3dd0)
{
    CommonPatches patches;

    const uint16_t bpps[] = {4, 8, 24, 1, 16, 32};
    for (int trial = 0; trial < 37; ++trial) {
        const bool bigHeap = (trial == 30 || trial == 31); // 200x120x24-bit = 72,000 > 0x10000 bytes
        const bool maxPalette = (trial == 36);             // exact 256-entry palette boundary (biClrUsed == 256)
        const uint16_t bitCount = bigHeap ? 24 : (maxPalette ? 8 : bpps[trial % 6]);
        const uint32_t w = bigHeap ? 200u : 5u;
        const uint32_t h = bigHeap ? 120u : 3u;
        const uint32_t clrUsed = maxPalette ? 256u : (((trial / 6) & 1) ? 0u : 6u);
        const uint32_t comp = (trial == 5) ? 1u : 0u;
        const int failReads = (!maxPalette && trial % 7 == 0) ? (trial % 4) : -1;

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].initFail = (trial == 10);
            gBuf[0].lockFail = (trial == 11);
            gDecodeBmpResult = maxPalette || (trial & 2) != 0;

            gStream.Reset();
            gStream.failAfterReads = failReads;
            BITMAPINFOHEADER bmi{};
            bmi.biSize = sizeof(bmi);
            bmi.biWidth = static_cast<LONG>(w);
            bmi.biHeight = static_cast<LONG>(h);
            bmi.biPlanes = 1;
            bmi.biBitCount = bitCount;
            bmi.biCompression = comp;
            bmi.biClrUsed = clrUsed;
            gStream.Push(bmi);
            uint32_t palBytes = 0;
            if (bitCount == 4) palBytes = clrUsed ? clrUsed * 4u : 0x40u;
            else if (bitCount == 8) palBytes = clrUsed ? clrUsed * 4u : 0x400u;
            for (uint32_t i = 0; i < palBytes; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i * 3 + 1));
            const uint32_t rawBits = uint32_t(bitCount) * w;
            const uint32_t byteRow = (((rawBits - 1u) | 7u) + 1u) >> 3;
            const uint32_t paddedRow = ((byteRow - 1u) | 3u) + 1u;
            const uint32_t pixelBytes = paddedRow * h;
            for (uint32_t i = 0; i < pixelBytes; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i * 11 + 5));

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;
            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            cGZColorType ct{5, 16};
            const bool ok = ours ? reinterpret_cast<Res *>(mem)->ReadBmp(GetFakeRecord(), &ct)
                                 : OriginalFunction<bool(__thiscall *)(void *, void *, const cGZColorType *), 0x9c3dd0>()(
                                       mem, GetFakeRecord(), &ct);
            Log(999, ok);
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }

    // B8 guard (ORIGINAL-BUG 0x9c3dd0): biClrUsed > 256 must be rejected before reading into bmi.palette[256]
    // to prevent stack buffer overflow UB. (Our side only; original overflows the stack.)
    for (uint16_t badBits : {uint16_t(4), uint16_t(8)}) {
        ResetBuffers();
        gDecodeBmpResult = true;
        gStream.Reset();
        BITMAPINFOHEADER bmi{};
        bmi.biSize = sizeof(bmi);
        bmi.biWidth = 4;
        bmi.biHeight = 2;
        bmi.biPlanes = 1;
        bmi.biBitCount = badBits;
        bmi.biCompression = 0;
        bmi.biClrUsed = 257;
        gStream.Push(bmi);
        for (int i = 0; i < 2048; ++i) gStream.Push<uint8_t>(0x55);

        alignas(16) uint8_t mem[sizeof(Res)];
        ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        cGZColorType ct{5, 16};
        CHECK(!reinterpret_cast<Res *>(mem)->ReadBmp(GetFakeRecord(), &ct));
        CHECK_EQ(gStream.pos, sizeof(BITMAPINFOHEADER));
        reinterpret_cast<Res *>(mem)->~Res();
    }
}

// ============================================================================
// 5. cGZBufferResource::ReadCompressed (0x9c3fa0)
// ============================================================================
DIFF_TEST(GZBufferResource_ReadCompressed, 0x9c3fa0)
{
    CommonPatches patches;

    for (int trial = 0; trial < 32; ++trial) {
        const bool paddedStride = (trial & 1) != 0;
        const bool initFail = (trial == 2);
        const bool lockFail = (trial == 3);
        const bool readFail = (trial == 4);
        const bool decompFail = (trial == 5);
        const int32_t sizeDelta = (trial == 6) ? -2 : 0;
        const uint32_t h = (trial == 7) ? 0u : 3u;

        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 1;
            gComFail = (trial == 8);
            gBuf[0].initFail = initFail;
            gBuf[0].lockFail = lockFail;
            gBuf[0].stride = paddedStride ? 12 : 8;
            gDecompressFail = decompFail;
            gDecompressSizeDelta = sizeDelta;

            gStream.Reset();
            gStream.failAfterReads = readFail ? 0 : -1;
            for (int i = 0; i < 16; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i * 9 + 2));

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;
            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            Res::CompressedHeader hdr{2, 16, 4, h, (trial & 4) ? 8 : 5};
            cGZColorType ct{3, 16};
            const bool ok = ours ? reinterpret_cast<Res *>(mem)->ReadCompressed(GetFakeRecord(), &hdr, &ct)
                                 : OriginalFunction<bool(__thiscall *)(void *, void *, const Res::CompressedHeader *,
                                                                   const cGZColorType *),
                                                0x9c3fa0>()(mem, GetFakeRecord(), &hdr, &ct);
            Log(999, ok, HashBytes(gSurface[0], 128));
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 6. cGZBufferResource::WriteBmp (0x9c4140)
// ============================================================================
DIFF_TEST(GZBufferResource_WriteBmp, 0x9c4140)
{
    CommonPatches patches;

    struct Case { uint32_t bpp, w, h, stride; };
    const Case cases[] = {
        {8, 4, 2, 4},
        {32, 4, 2, 16},
        {16, 0, 2, 0},
        {16, 4, 0, 8},
        {16, 1, 2, 2},
        {16, 2, 3, 5}, // odd stride tests (stride & ~1)
        {16, 3, 2, 8},
        {16, 5, 4, 12},
        {16, 200, 120, 400}, // > 0x10000 heap path
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        const auto &c = cases[i];
        const uint32_t bmpRowBytes = ((c.w * 3u - 1u) | 3u) + 1u;

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].bpp = c.bpp;
            gBuf[0].width = c.w;
            gBuf[0].height = c.h;
            gBuf[0].stride = c.stride;
            // For the big heap case, keep surface pointer in range by setting stride = 0 on the fake surface
            if (c.w * c.h > 1000) gBuf[0].stride = 0;

            gStream.Reset();
            gStream.bmpRowMask = true;
            gStream.bmpRowBytes = bmpRowBytes;
            gStream.bmpPixelRowBytes = c.w * 3u;
            gStream.bmpHeight = c.h;

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;
            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            const bool ok = ours ? reinterpret_cast<Res *>(mem)->WriteBmp(GetFakeRecord())
                                 : OriginalFunction<bool(__thiscall *)(void *, void *), 0x9c4140>()(mem, GetFakeRecord());
            Log(999, ok, gStream.out.size(), HashBytes(gStream.out.data(), gStream.out.size()));
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 7. cGZBufferResource::WriteCompressed (0x9c4310)
// ============================================================================
DIFF_TEST(GZBufferResource_WriteCompressed, 0x9c4310)
{
    CommonPatches patches;

    for (int trial = 0; trial < 20; ++trial) {
        const bool paddedStride = (trial & 1) != 0;
        const bool compFail = (trial == 2);
        const int failWrite = (trial >= 3 && trial <= 8) ? (trial - 3) : -1;
        const uint32_t h = (trial == 9) ? 0u : 3u;

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].width = 4;
            gBuf[0].height = h;
            gBuf[0].bytesPerPixel = 2;
            gBuf[0].stride = paddedStride ? 12 : 8;
            gBuf[0].format = 5;
            gCompressFail = compFail;
            gCompressOutSize = 20;

            gStream.Reset();
            gStream.failAfterWrites = failWrite;
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Res)];
            cIGZBuffer *buf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (ours) ConstructOurBufferResource(mem, buf);
            else ConstructOriginalBufferResource(mem, buf);

            const bool ok = ours ? reinterpret_cast<Res *>(mem)->WriteCompressed(GetFakeRecord())
                                 : OriginalFunction<bool(__thiscall *)(void *, void *), 0x9c4310>()(mem, GetFakeRecord());
            Log(999, ok, HashBytes(gStream.out.data(), gStream.out.size()));
            if (ours) reinterpret_cast<Res *>(mem)->~Res();
            else OriginalFunction<void *(__thiscall *)(void *, uint32_t), 0x9c1df0>()(mem, 0);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 8. ConvertBufferColorFormat (0x9cdec0)
// ============================================================================
DIFF_TEST(GZBufferResource_ConvertColorFormat, 0x9cdec0)
{
    CommonPatches patches;

    for (int trial = 0; trial < 24; ++trial) {
        const uint32_t srcFmt = (trial % 4 == 0) ? 5u : 8u;
        const uint32_t dstFmt = 5u;
        const bool hasTrans = (trial & 1) != 0;
        const bool comFail = (trial == 2);
        const bool tempInitFail = (trial == 3);
        const bool tempLockFail = (trial == 4);
        const bool bufInitFail = (trial == 5);
        const bool bufLockFail = (trial == 6);

        auto run = [&](bool ours) {
            ResetBuffers();
            gBuf[0].format = srcFmt;
            gBuf[0].hasTransparency = hasTrans;
            gBuf[0].transparentColor = 0x1234u;
            gBuf[0].initFail = bufInitFail;
            gBuf[0].lockFail = bufLockFail;
            gBuf[1].initFail = tempInitFail;
            gBuf[1].lockFail = tempLockFail;
            gComNextBuf = 1;
            gComFail = comFail;
            gLog.clear();

            auto *buf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            const bool ok = ours ? ConvertBufferColorFormat(buf, dstFmt)
                                 : OriginalFunction<bool(__cdecl *)(cIGZBuffer *, uint32_t), 0x9cdec0>()(buf, dstFmt);
            Log(999, ok, gBuf[0].hasTransparency, gBuf[0].transparentColor);
            return gLog;
        };

        CHECK_EQ(run(true), run(false));
    }
}

// ============================================================================
// 9. cGZBufferResourceFactory ctor, QI, SetColorType, Push/Pop/GetWriteFormat, dtor
// ============================================================================
// Covers: 0x9c1c70, 0x9c3920, 0x9c1e40, 0x9c3d90, 0x9c3820, 0x9c3800, 0x9c2010, 0x9c394f
DIFF_TEST(GZBufferResourceFactory_ConstructAndStack, 0x9c1c70)
{

    const uint32_t iids[] = {1, cGZPersistResourceFactory::kIdFactory, FactoryFace::kIid, 0x12345678u};
    for (int trial = 0; trial < 16; ++trial) {
        auto run = [&](bool ours) {
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            auto *mem = static_cast<uint8_t *>(::operator new(sizeof(Factory)));
            std::memset(mem, 0xcd, sizeof(Factory));
            if (ours) ::new (mem) Factory();
            else OriginalFunction<void *(__thiscall *)(void *), 0x9c1c70>()(mem);

            // Check initial color type and default write format
            const auto *ct = &reinterpret_cast<const Factory *>(mem)->mColorType;
            Log(1, ct->format, ct->bits, CallSlot<12, uint32_t>(AsFactoryFace(mem)));

            // QueryInterface on primary (+0) and face (+0x10)
            for (uint32_t riid : iids) {
                void *out0 = reinterpret_cast<void *>(0x1111);
                bool ok0 = CallSlot<0, bool>(mem, riid, &out0);
                if (out0 == mem) out0 = reinterpret_cast<void *>(0xbbbb0000);
                else if (out0 == AsFactoryFace(mem)) out0 = reinterpret_cast<void *>(0xbbbb0010);
                Log(2, ok0, reinterpret_cast<uintptr_t>(out0));

                void *out1 = reinterpret_cast<void *>(0x2222);
                bool ok1 = CallSlot<0, bool>(AsFactoryFace(mem), riid, &out1);
                if (out1 == mem) out1 = reinterpret_cast<void *>(0xbbbb0000);
                else if (out1 == AsFactoryFace(mem)) out1 = reinterpret_cast<void *>(0xbbbb0010);
                Log(3, ok1, reinterpret_cast<uintptr_t>(out1));
            }

            // SetColorType (face slot 9)
            cGZColorType newCt{8, 32};
            CallSlot<9, void>(AsFactoryFace(mem), &newCt);
            Log(4, ct->format, ct->bits);

            // PopWriteFormat on 1-element stack -> false
            Log(5, CallSlot<11, bool>(AsFactoryFace(mem)), CallSlot<12, uint32_t>(AsFactoryFace(mem)));

            // Push enough formats to trigger _Growmap (> 4 elements)
            for (uint32_t i = 0; i < 10; ++i) {
                Log(6, CallSlot<10, bool>(AsFactoryFace(mem), 100u + i), CallSlot<12, uint32_t>(AsFactoryFace(mem)));
            }
            for (uint32_t i = 0; i < 12; ++i) {
                Log(7, CallSlot<11, bool>(AsFactoryFace(mem)), CallSlot<12, uint32_t>(AsFactoryFace(mem)));
            }

            // Test empty-stack GetWriteFormat returning 2
            if (trial == 15) {
                reinterpret_cast<Factory *>(mem)->mWriteFormatStack.clear();
                Log(8, CallSlot<12, uint32_t>(AsFactoryFace(mem)));
            }

            const uint32_t flags = (trial & 1) ? 1u : 0u;
            void *ret = CallSlot<7, void *>(mem, flags);
            Log(9, ret == mem ? 1 : 0);
            if (!(flags & 1)) ::operator delete(mem, sizeof(Factory));
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 10. cGZBufferResourceFactory CreateResource, ReadRecord, WriteRecord
// ============================================================================
// Covers: 0x9c1e90, 0x9c3c90, 0x9c3cf0
DIFF_TEST(GZBufferResourceFactory_PersistMethods, 0x9c1e90)
{
    CommonPatches patches;
    InitFakePersistRes();

    const uint32_t createTypes[] = {0u, Factory::kResourceType, 0x12345678u};
    const uint32_t createIids[] = {ResFace::kIid, cGZPersistResource::kIid, cIGZBuffer::kIid, 0xdeadbeefu};

    for (int trial = 0; trial < 24; ++trial) {
        const uint32_t type = createTypes[trial % 3];
        const uint32_t riid = createIids[trial % 4];
        const bool resTypeOk = (trial % 3 != 0);
        const bool resQiOk = (trial % 2 == 0);
        const bool rwOk = (trial % 4 < 2);

        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 0;
            gComFail = (trial % 5 == 0);
            gBuf[0].qiFail = (trial % 2 == 0);
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Factory)];
            if (ours) ::new (mem) Factory();
            else OriginalFunction<void *(__thiscall *)(void *), 0x9c1c70>()(mem);

            // CreateResource (slot 9)
            void *created = nullptr;
            const bool cOk = CallSlot<9, bool>(mem, type, riid, &created);
            Log(10, cOk, created != nullptr ? 1 : 0);
            if (cOk && created != nullptr && (reinterpret_cast<uintptr_t>(created) & 0xffff0000u) != 0x44440000u) {
                static_cast<cIGZUnknown *>(created)->Release();
            }

            // ReadRecord (slot 10)
            gFakeRes.type = resTypeOk ? Factory::kResourceType : 0x1111u;
            gFakeRes.qiOk = resQiOk;
            gFakeRes.rwOk = rwOk;
            cGZColorType ct{7, 16};
            CallSlot<9, void>(AsFactoryFace(mem), &ct);
            Log(20, CallSlot<10, bool>(mem, &gFakeRes, GetFakeRecord()));

            // WriteRecord (slot 11)
            CallSlot<10, bool>(AsFactoryFace(mem), Res::kWriteFormatBmp);
            Log(30, CallSlot<11, bool>(mem, &gFakeRes, GetFakeRecord()));

            CallSlot<7, void *>(mem, 0u);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 11. cGZBufferResourceFactory ReadBufferFromRecord (0x9c33e0) & WriteBufferToRecord (0x9c3b60)
// ============================================================================
// Covers: 0x9c33e0, 0x9c3b60
DIFF_TEST(GZBufferResourceFactory_RecordIO, 0x9c33e0)
{
    CommonPatches patches;

    const uint32_t kinds[] = {0x4d42u, 1u, 2u, Res::kResourceType, 0x7777u};
    for (int trial = 0; trial < 30; ++trial) {
        const uint32_t kind = kinds[trial % 5];
        const bool nullRec = (trial == 0);
        const bool comFail = (trial == 1);
        const bool qiFail = (trial % 4 == 0);

        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 0;
            gComFail = comFail;
            gBuf[0].qiFail = qiFail;
            gBuf[0].stride = (trial & 2) ? 12 : 8;
            gDecompressFail = false;
            gDecompressSizeDelta = 0;
            gDecodeBmpResult = true;
            gCompressFail = (trial % 6 == 0);
            gCompressOutSize = 16;

            gStream.Reset();
            if (kind == 0x4d42u) {
                gStream.Push<uint32_t>(0x00004d42u);
                gStream.Push<uint32_t>(0u);
                for (int i = 0; i < 6; ++i) gStream.Push<uint8_t>(0);
                BITMAPINFOHEADER bmi{};
                bmi.biSize = sizeof(bmi);
                bmi.biWidth = 4;
                bmi.biHeight = 2;
                bmi.biPlanes = 1;
                bmi.biBitCount = 24;
                gStream.Push(bmi);
                for (int i = 0; i < 24; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i));
            } else if (kind == 1u) {
                const uint32_t sz = (trial & 2) ? 24u : 16u;
                gStream.Push<uint32_t>(1u);
                gStream.Push<uint32_t>(sz);
                gStream.Push<uint32_t>(4u);
                gStream.Push<uint32_t>(2u);
                gStream.Push<int32_t>(5);
                for (uint32_t i = 0; i < sz; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 1));
            } else if (kind == 2u) {
                gStream.Push<uint32_t>(2u);
                gStream.Push<uint32_t>(12u);
                gStream.Push<uint32_t>(4u);
                gStream.Push<uint32_t>(2u);
                gStream.Push<int32_t>(5);
                for (int i = 0; i < 12; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 2));
            } else if (kind == Res::kResourceType) {
                gStream.Push<uint32_t>(Res::kResourceType);
                gStream.Push<uint32_t>(2u);
                gStream.Push<uint32_t>(2u);
                for (uint32_t i = 0; i < 4; ++i) gStream.Push<uint32_t>(0x200u + i);
            } else {
                gStream.Push<uint32_t>(kind);
                gStream.Push<uint32_t>(0u);
            }

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Factory)];
            if (ours) ::new (mem) Factory();
            else OriginalFunction<void *(__thiscall *)(void *), 0x9c1c70>()(mem);

            cIGZBuffer *outBuf = reinterpret_cast<cIGZBuffer *>(0x77777777);
            const bool rOk = CallSlot<7, bool>(AsFactoryFace(mem), &outBuf, nullRec ? nullptr : GetFakeRecord(), 0u);
            Log(800, rOk, reinterpret_cast<uintptr_t>(outBuf));

            // WriteBufferToRecord (slot 8)
            gStream.Reset();
            const uint32_t wFmt = (trial % 3 == 0) ? Res::kWriteFormatBmp : (trial % 3 == 1 ? Res::kWriteFormatCompressed : 99u);
            CallSlot<10, bool>(AsFactoryFace(mem), wFmt);
            if (wFmt == Res::kWriteFormatBmp) {
                gStream.bmpRowMask = true;
                gStream.bmpRowBytes = 12;
                gStream.bmpPixelRowBytes = 12;
                gStream.bmpHeight = 3;
            }
            gComNextBuf = 0;
            gComFail = false;
            gBuf[1].width = 4;
            gBuf[1].height = 3;
            gBuf[1].bpp = 16;
            gBuf[1].bytesPerPixel = 2;
            gBuf[1].stride = 8;
            gBuf[1].lockFail = (trial == 10);
            cIGZBuffer *inBuf = (trial == 2) ? nullptr : reinterpret_cast<cIGZBuffer *>(&gBuf[1]);
            const bool wOk = CallSlot<8, bool>(AsFactoryFace(mem), inBuf, nullRec ? nullptr : GetFakeRecord());
            Log(801, wOk, HashBytes(gStream.out.data(), gStream.out.size()));

            CallSlot<7, void *>(mem, 0u);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 12. cGZBufferResourceFactory File I/O (0x9c2100 ReadBufferFromFile, 0x9c3960 WriteBufferToFile)
// ============================================================================
// Covers: 0x9c2100, 0x9c3960
DIFF_TEST(GZBufferResourceFactory_FileIO, 0x9c2100)
{
    CommonPatches patches;

    const uint32_t kinds[] = {0x4d42u, 1u, 2u, Res::kResourceType};
    for (int trial = 0; trial < 20; ++trial) {
        const uint32_t kind = kinds[trial % 4];
        const bool openOk = (trial != 0);
        const bool qiFail = (trial % 5 == 0);

        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 0;
            gComFail = (trial == 1);
            gBuf[0].qiFail = qiFail;
            gBuf[0].stride = (trial & 2) ? 12 : 8;
            gSdfOpenOk = openOk;
            gDecompressFail = false;
            gDecompressSizeDelta = 0;
            gDecodeBmpResult = true;
            gCompressFail = false;
            gCompressOutSize = 16;

            gStream.Reset();
            if (kind == 0x4d42u) {
                gStream.Push<uint32_t>(0x00004d42u);
                gStream.Push<uint32_t>(0u);
                for (int i = 0; i < 6; ++i) gStream.Push<uint8_t>(0);
                BITMAPINFOHEADER bmi{};
                bmi.biSize = sizeof(bmi);
                bmi.biWidth = 4;
                bmi.biHeight = 2;
                bmi.biPlanes = 1;
                bmi.biBitCount = 24;
                gStream.Push(bmi);
                for (int i = 0; i < 24; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 1));
            } else if (kind == 1u) {
                const uint32_t sz = (trial & 2) ? 24u : 16u;
                gStream.Push<uint32_t>(1u);
                gStream.Push<uint32_t>(sz);
                gStream.Push<uint32_t>(4u);
                gStream.Push<uint32_t>(2u);
                gStream.Push<int32_t>(5);
                for (uint32_t i = 0; i < sz; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 3));
            } else if (kind == 2u) {
                gStream.Push<uint32_t>(2u);
                gStream.Push<uint32_t>(12u);
                gStream.Push<uint32_t>(4u);
                gStream.Push<uint32_t>(2u);
                gStream.Push<int32_t>(5);
                for (int i = 0; i < 12; ++i) gStream.Push<uint8_t>(static_cast<uint8_t>(i + 5));
            } else {
                gStream.Push<uint32_t>(Res::kResourceType);
                gStream.Push<uint32_t>(2u);
                gStream.Push<uint32_t>(2u);
                for (uint32_t i = 0; i < 4; ++i) gStream.Push<uint32_t>(0x300u + i);
            }

            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Factory)];
            if (ours) ::new (mem) Factory();
            else OriginalFunction<void *(__thiscall *)(void *), 0x9c1c70>()(mem);

            cRZString path("test.bmp", 8);
            cGZColorType ct{5, 16};
            cIGZBuffer *outBuf = reinterpret_cast<cIGZBuffer *>(0x88888888);
            const bool rOk = CallSlot<3, bool>(AsFactoryFace(mem), path.AsInterface(), &outBuf, 0u, &ct, 0u);
            Log(850, rOk, reinterpret_cast<uintptr_t>(outBuf));

            // WriteBufferToFile (slot 4)
            gStream.Reset();
            const uint32_t wFmt = (trial % 3 == 0) ? Res::kWriteFormatBmp : (trial % 3 == 1 ? Res::kWriteFormatCompressed : 42u);
            CallSlot<10, bool>(AsFactoryFace(mem), wFmt);
            if (wFmt == Res::kWriteFormatBmp) {
                gStream.bmpRowMask = true;
                gStream.bmpRowBytes = 12;
                gStream.bmpPixelRowBytes = 12;
                gStream.bmpHeight = 3;
            }
            gComNextBuf = 0;
            gComFail = false;
            gBuf[1].lockFail = (trial == 8);
            cIGZBuffer *inBuf = (trial == 2) ? nullptr : reinterpret_cast<cIGZBuffer *>(&gBuf[1]);
            const bool wOk = CallSlot<4, bool>(AsFactoryFace(mem), path.AsInterface(), inBuf);
            Log(851, wOk, HashBytes(gStream.out.data(), gStream.out.size()));

            CallSlot<7, void *>(mem, 0u);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 13. cGZDBRecordBitmapRes (0x9c1d60, 0x9c1e70, 0x9c1f90, 0x9c1fe0, 0x9c2040, 0x9c1ff0, 0x9c3db0)
//     & cGZBufferResourceFactory BitmapRes I/O (0x9c2b20, 0x9c2610)
// ============================================================================
// Covers: 0x9c1d60, 0x9c1e70, 0x9c1f90, 0x9c1fe0, 0x9c2040, 0x9c1ff0, 0x9c3db0, 0x9c2b20, 0x9c2610
DIFF_TEST(GZBufferResourceFactory_BitmapResIO, 0x9c2b20)
{
    CommonPatches patches;

    // Build a valid 4x2 24-bit DIB payload (BITMAPINFOHEADER + 24 bytes pixels)
    std::vector<uint8_t> dibPayload;
    {
        BITMAPINFOHEADER bmi{};
        bmi.biSize = sizeof(bmi);
        bmi.biWidth = 4;
        bmi.biHeight = 2;
        bmi.biPlanes = 1;
        bmi.biBitCount = 24;
        const auto *p = reinterpret_cast<const uint8_t *>(&bmi);
        dibPayload.insert(dibPayload.end(), p, p + sizeof(bmi));
        for (int i = 0; i < 24; ++i) dibPayload.push_back(static_cast<uint8_t>(i * 7 + 11));
    }

    // Part A: cGZDBRecordBitmapRes direct methods through vtable
    for (int trial = 0; trial < 10; ++trial) {
        auto run = [&](bool ours) {
            gWinRes.payload = dibPayload;
            gWinRes.findFail = (trial == 1);
            gWinRes.sizeZero = (trial == 2);
            gWinRes.loadFail = (trial == 3);
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            auto *mem = static_cast<uint8_t *>(::operator new(sizeof(BmpRec)));
            if (ours) ::new (mem) BmpRec();
            else ConstructOriginalBitmapRes(mem);

            // Before open: GetSize, GetDataSize, GetFieldVoid, AdvancePosition, SetFieldVoid (51), SetSize (53), GetPosition (54)
            uint32_t ds = 0xdeadbeefu;
            uint8_t tmp[16] = {};
            Log(1, CallSlot<52, uint32_t>(mem), CallSlot<63, bool>(mem, &ds), ds);
            Log(2, CallSlot<27, bool>(mem, tmp, 4u), CallSlot<64, bool>(mem, 4));
            Log(10, CallSlot<51, bool>(mem, static_cast<const void *>(tmp), 4u), CallSlot<53, bool>(mem, 100u),
                CallSlot<54, uint32_t>(mem));

            // OpenBitmapResource (slot 62)
            const bool opened = CallSlot<62, bool>(mem, reinterpret_cast<HMODULE>(0x77770000), 0x12340042u);
            Log(3, opened);
            // Second open must fail when already open
            Log(4, CallSlot<62, bool>(mem, reinterpret_cast<HMODULE>(0x77770000), 0x42u));

            // After open: GetSize, GetDataSize, GetFieldVoid (header + overflow), AdvancePosition,
            // and slots 51/53/54 after AdvancePosition when mSize != mPosition.
            Log(5, CallSlot<52, uint32_t>(mem), CallSlot<63, bool>(mem, &ds), ds);
            const bool rd1 = CallSlot<27, bool>(mem, tmp, 14u);
            Log(6, rd1, HashBytes(tmp, 14));
            Log(7, CallSlot<64, bool>(mem, 4));
            Log(11, CallSlot<51, bool>(mem, static_cast<const void *>(tmp), 4u), CallSlot<53, bool>(mem, 200u),
                CallSlot<54, uint32_t>(mem));
            const bool rd2 = CallSlot<27, bool>(mem, tmp, 8u);
            Log(8, rd2, HashBytes(tmp, 8));
            // Overflow read
            Log(9, CallSlot<27, bool>(mem, tmp, 1000u));

            // Deleting destructor via +4 slot 19
            const uint32_t flags = (trial & 1) ? 1u : 0u;
            CallSlot<19, void *>(AsBmpRecordFace(mem), flags);
            if (!(flags & 1)) ::operator delete(mem, sizeof(BmpRec));
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }

    // Part B: Factory ReadBufferFromBitmapResource (0x9c2b20) & ReadBufferFromModuleBitmapResource (0x9c2610)
    for (int trial = 0; trial < 12; ++trial) {
        auto run = [&](bool ours) {
            ResetBuffers();
            gComNextBuf = 0;
            gComFail = (trial == 1);
            gBuf[0].qiFail = (trial == 2);
            gDecodeBmpResult = (trial != 3);
            gWinRes.payload = dibPayload;
            gWinRes.findFail = (trial == 4);
            gWinRes.sizeZero = (trial == 5);
            gWinRes.loadFail = (trial == 6);
            gLog.clear();
            gLog.reserve(512);
            difftest::FreeRecorder freeRec;

            alignas(16) uint8_t mem[sizeof(Factory)];
            if (ours) ::new (mem) Factory();
            else OriginalFunction<void *(__thiscall *)(void *), 0x9c1c70>()(mem);

            cIGZBuffer *out1 = reinterpret_cast<cIGZBuffer *>(0x99990001);
            const bool ok1 = CallSlot<5, bool>(AsFactoryFace(mem), reinterpret_cast<HMODULE>(0x55550000), 0x10042u, &out1);
            Log(900, ok1, reinterpret_cast<uintptr_t>(out1));

            gComNextBuf = 0;
            cGZColorType ct{8, 32};
            cIGZBuffer *out2 = reinterpret_cast<cIGZBuffer *>(0x99990002);
            const bool ok2 = CallSlot<6, bool>(AsFactoryFace(mem), 0x20077u, &out2, 0u, &ct, 0u);
            Log(901, ok2, reinterpret_cast<uintptr_t>(out2));

            CallSlot<7, void *>(mem, 0u);
            return std::make_pair(gLog, GetFreedSizes(freeRec));
        };

        auto orig = run(false);
        auto ours = run(true);
        CHECK_EQ(ours.first, orig.first);
        CHECK_EQ(ours.second, orig.second);
    }
}

// ============================================================================
// 14. Hooked adapters with trap vtables (proving zero virtual self-dispatch)
// ============================================================================
// Covers: 0x9c38b0, 0x9c1df0, 0x9c1f50, 0x9c3030, 0x9c3af0, 0x9c3dd0, 0x9c3fa0, 0x9c4140, 0x9c4310, 0x9c1c70,
//         0x9c3920, 0x9c1e40, 0x9c1e90, 0x9c3c90, 0x9c3cf0, 0x9c2100, 0x9c3960, 0x9c2b20, 0x9c2610, 0x9c33e0,
//         0x9c3b60, 0x9c3d90, 0x9c3820, 0x9c3800, 0x9c2010, 0x9c1d60, 0x9c1e70, 0x9c1f90, 0x9c1fe0, 0x9c2040,
//         0x9c1ff0, 0x9c3db0
DIFF_TEST(GZBufferResource_Adapters, 0x9c38b0)
{
    CommonPatches patches;
    InitFakePersistRes();

    // Trap vtable: slots that should NOT be called by the adapter trap; legitimate callee slots (AddRef, GetWriteFormat, GetSize) log.
    static int gTrapHits = 0;
    gTrapHits = 0;
    static void *trapTable[65];
    for (auto &s : trapTable) s = shape::TrapFor<shape::Count<gTrapHits>>(0);
    auto fakeAddRef = +[](void *, void *) -> uint32_t { Log(9901); return 2; };
    auto fakeGetWriteFormat = +[](void *, void *) -> uint32_t { Log(9912); return Res::kWriteFormatCompressed; };
    auto fakeGetSize = +[](void *, void *) -> uint32_t { Log(9952); return 77u; };
    trapTable[1] = reinterpret_cast<void *>(fakeAddRef);
    trapTable[12] = reinterpret_cast<void *>(fakeGetWriteFormat);
    trapTable[52] = reinterpret_cast<void *>(fakeGetSize);

    // 1. cGZBufferResourceAdapters
    {
        ResetBuffers();
        gLog.clear();
        alignas(16) uint8_t mem[sizeof(Res)];
        ConstructOriginalBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        shape::VTableAt(mem, 0) = trapTable;
        shape::VTableAt(mem, 0x1c) = trapTable;

        auto *self = reinterpret_cast<Res *>(mem);
        auto *face = AsResFace(mem);
        gBuf[0].qiFail = true;
        void *out = nullptr;
        CHECK(cGZBufferResourceAdapters::QueryInterface(self, nullptr, ResFace::kIid, &out));
        CHECK_EQ(out, static_cast<void *>(face));
        gBuf[0].qiFail = false;
        cIGZBuffer *gb = nullptr;
        CHECK(cGZBufferResourceAdapters::GetBuffer(face, nullptr, &gb));
        cGZColorType ct{5, 16};
        CHECK(!cGZBufferResourceAdapters::Read(face, nullptr, nullptr, &ct));
        CHECK(!cGZBufferResourceAdapters::Write(face, nullptr, nullptr, 2));
        gStream.Reset();
        CHECK(!cGZBufferResourceAdapters::ReadBmp(self, nullptr, GetFakeRecord(), &ct));
        Res::CompressedHeader hdr{2, 4, 4, 2, 5};
        gBuf[0].initFail = true;
        CHECK(!cGZBufferResourceAdapters::ReadCompressed(self, nullptr, GetFakeRecord(), &hdr, &ct));
        gBuf[0].bpp = 8;
        CHECK(!cGZBufferResourceAdapters::WriteBmp(self, nullptr, GetFakeRecord()));
        gCompressFail = true;
        CHECK(!cGZBufferResourceAdapters::WriteCompressed(self, nullptr, GetFakeRecord()));
        CHECK_EQ(cGZBufferResourceAdapters::DeletingDestructor(self, nullptr, 0), self);
        auto *heapMem = static_cast<uint8_t *>(::operator new(sizeof(Res)));
        ConstructOriginalBufferResource(heapMem, nullptr);
        shape::VTableAt(heapMem, 0) = trapTable;
        shape::VTableAt(heapMem, 0x1c) = trapTable;
        difftest::FreeRecorder fr;
        CHECK_EQ(cGZBufferResourceAdapters::DeletingDestructor(reinterpret_cast<Res *>(heapMem), nullptr, 1),
                 reinterpret_cast<Res *>(heapMem));
        CHECK(fr.Freed(heapMem));
    }

    // 2. cGZBufferResourceFactoryAdapters
    {
        ResetBuffers();
        gLog.clear();
        alignas(16) uint8_t mem[sizeof(Factory)];
        Factory *self = cGZBufferResourceFactoryAdapters::Construct(mem, nullptr);
        CHECK_EQ(self, reinterpret_cast<Factory *>(mem));
        auto *face = static_cast<FactoryFace *>(self);
        shape::VTableAt(mem, 0) = trapTable;
        shape::VTableAt(mem, 0x10) = trapTable;

        void *out = nullptr;
        CHECK(cGZBufferResourceFactoryAdapters::QueryInterface(self, nullptr, FactoryFace::kIid, &out));
        CHECK_EQ(out, static_cast<void *>(face));
        CHECK(!cGZBufferResourceFactoryAdapters::CreateResource(self, nullptr, 0u, ResFace::kIid, &out));
        gFakeRes.type = 0u;
        CHECK(!cGZBufferResourceFactoryAdapters::ReadRecord(self, nullptr, reinterpret_cast<cIGZUnknown *>(&gFakeRes), nullptr));
        CHECK(!cGZBufferResourceFactoryAdapters::WriteRecord(self, nullptr, reinterpret_cast<cIGZUnknown *>(&gFakeRes), nullptr));
        gSdfOpenOk = false;
        cRZString path("a.bmp", 5);
        cGZColorType ct{5, 16};
        cIGZBuffer *outBuf = nullptr;
        CHECK(!cGZBufferResourceFactoryAdapters::ReadBufferFromFile(face, nullptr, path.AsInterface(), &outBuf, 0, &ct, 0));
        CHECK(!cGZBufferResourceFactoryAdapters::WriteBufferToFile(face, nullptr, path.AsInterface(), nullptr));
        gWinRes.findFail = true;
        CHECK(!cGZBufferResourceFactoryAdapters::ReadBufferFromBitmapResource(face, nullptr, nullptr, 1, &outBuf));
        CHECK(!cGZBufferResourceFactoryAdapters::ReadBufferFromModuleBitmapResource(face, nullptr, 1, &outBuf, 0, &ct, 0));
        CHECK(!cGZBufferResourceFactoryAdapters::ReadBufferFromRecord(face, nullptr, &outBuf, nullptr, 0));
        CHECK(!cGZBufferResourceFactoryAdapters::WriteBufferToRecord(face, nullptr, nullptr, nullptr));
        cGZBufferResourceFactoryAdapters::SetColorType(face, nullptr, ct);
        CHECK(cGZBufferResourceFactoryAdapters::PushWriteFormat(face, nullptr, 99u));
        CHECK_EQ(cGZBufferResourceFactoryAdapters::GetWriteFormat(face, nullptr), 99u);
        CHECK(cGZBufferResourceFactoryAdapters::PopWriteFormat(face, nullptr));
        CHECK_EQ(cGZBufferResourceFactoryAdapters::DeletingDestructor(self, nullptr, 0), self);
    }

    // 3. cGZDBRecordBitmapResAdapters
    {
        gLog.clear();
        alignas(16) uint8_t mem[sizeof(BmpRec)];
        auto *self = ::new (mem) BmpRec();
        shape::VTableAt(mem, 0) = trapTable;
        uint8_t tmp[4] = {};
        CHECK(!cGZDBRecordBitmapResAdapters::GetFieldVoid(self, nullptr, tmp, 4));
        CHECK_EQ(cGZDBRecordBitmapResAdapters::GetSize(self, nullptr), 0u);
        gWinRes.findFail = true;
        CHECK(!cGZDBRecordBitmapResAdapters::OpenBitmapResource(self, nullptr, nullptr, 1));
        uint32_t ds = 0;
        CHECK(cGZDBRecordBitmapResAdapters::GetDataSize(self, nullptr, &ds));
        CHECK_EQ(ds, 77u);
        CHECK(!cGZDBRecordBitmapResAdapters::AdvancePosition(self, nullptr, 4));
        CHECK_EQ(cGZDBRecordBitmapResAdapters::DeletingDestructor(self, nullptr, 0), self);

        // B5: directly exercise cGZDBRecordBitmapResAdapters::Destruct (0x9c1d60) with an owned buffer
        alignas(16) uint8_t mem2[sizeof(BmpRec)];
        auto *self2 = ::new (mem2) BmpRec();
        auto *owned = new uint8_t[16];
        self2->mData = owned;
        shape::VTableAt(mem2, 0) = trapTable;
        difftest::FreeRecorder fr;
        cGZDBRecordBitmapResAdapters::Destruct(self2, nullptr);
        CHECK(fr.Freed(owned));
        CHECK_EQ(self2->mData, nullptr);
    }
    CHECK_EQ(gTrapHits, 0);
}

// -----------------------------------------------------------------------------
// Direct differential tests for DecodeBmpPixels (0x9c44d0), CompressBuffer (0x9b6670), DecompressBuffer (0x9b6860)
// -----------------------------------------------------------------------------

DIFF_TEST(GZBufferResource_DecodeBmpPixels, 0x9c44d0)
{
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &FakeGZCOM};
    auto orig = ctx.Original<bool(__thiscall *)(void *, const Res::BmpInfoWithPalette *, const uint8_t *)>(0x9c44d0);

    // Exhaustive matrix over srcBits (4, 8, 24, 1, 16, 32) x dstBpp (8, 16, 24, 32, 4, 0) x heights/widths/strides.
    const uint16_t srcBitCases[] = {4, 8, 24, 1, 16, 32};
    const uint32_t dstBppCases[] = {8, 16, 24, 32, 4, 0};

    for (uint32_t seed = 0; seed < 260; ++seed) {
        gRng.seed(0x9c44d0u ^ seed);
        const uint16_t srcBits = srcBitCases[seed < 36 ? (seed / 6) : (Next() % 6)];
        const uint32_t dstBpp = dstBppCases[seed < 36 ? (seed % 6) : (Next() % 6)];

        const int32_t width = (seed % 11 == 0) ? 0 : static_cast<int32_t>((Next() % 11) + 1);
        int32_t height = (seed % 13 == 0) ? 0 : static_cast<int32_t>((Next() % 7) + 1);
        // Ensure enough stride & buffer space for all paths including 24->32 ORIGINAL-BUG offset math.
        const uint32_t minStride = (width == 0) ? 4u : (((static_cast<uint32_t>(width) * (dstBpp ? dstBpp : 8u) + 7u) / 8u) + 4u);
        uint32_t stride = minStride + (Next() % 9);
        if (dstBpp == 16 && (seed % 5 == 0)) stride |= 1u; // exercise odd stride rounding (stride >> 1) * 2
        if (dstBpp == 32) stride = (stride + 3u) & ~3u;
        // For 24->32, H=1 or oversized stride overflows exact-size buffers in original (ORIGINAL-BUG 0x9c452b);
        // keep differential trials in-bounds and test H=1 / tight-bound clipping on our side below.
        if (srcBits == 24 && dstBpp == 32 && height > 0 && width > 0) {
            if (height == 1) height = 2;
            stride = static_cast<uint32_t>(width) * 4u;
        }

        Res::BmpInfoWithPalette bmi{};
        bmi.header.biSize = sizeof(Res::BmpInfoHeader);
        bmi.header.biWidth = width;
        bmi.header.biHeight = height;
        bmi.header.biPlanes = 1;
        bmi.header.biBitCount = srcBits;
        bmi.header.biCompression = 0;
        for (uint32_t i = 0; i < Res::kMaxPaletteEntries; ++i) bmi.palette[i] = Next();

        // Generous pixel source buffer so even 24->32 ORIGINAL-BUG pointer math stays in-bounds on both sides.
        alignas(16) uint8_t srcPixels[0x2000];
        for (auto &b : srcPixels) b = static_cast<uint8_t>(Next());

        alignas(16) uint8_t initSurface[0x2000];
        for (auto &b : initSurface) b = static_cast<uint8_t>(Next());

        auto run = [&](bool useOrig) {
            ResetBuffers();
            gLog.clear();
            gBuf[0].width = static_cast<uint32_t>(width);
            gBuf[0].height = static_cast<uint32_t>(height);
            gBuf[0].bpp = dstBpp;
            gBuf[0].bytesPerPixel = dstBpp >> 3;
            gBuf[0].stride = stride;
            std::memcpy(gSurface[0], initSurface, sizeof(initSurface));

            alignas(16) uint8_t mem[sizeof(Res)];
            auto *fakeBuf = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
            if (useOrig) {
                ConstructOriginalBufferResource(mem, fakeBuf);
            } else {
                ::new (mem) Res();
                reinterpret_cast<Res *>(mem)->mBuffer = fakeBuf;
                gLog.clear();
            }

            bool ret = false;
            if (useOrig) {
                ret = orig(mem, &bmi, srcPixels);
            } else {
                ret = reinterpret_cast<Res *>(mem)->DecodeBmpPixels(&bmi, srcPixels);
            }
            // Clear mBuffer before destruction so fake doesn't log Release in diff.
            reinterpret_cast<Res *>(mem)->mBuffer = nullptr;
            if (!useOrig) reinterpret_cast<Res *>(mem)->~Res();
            return std::make_pair(ret, std::make_pair(gLog, HashBytes(gSurface[0], sizeof(initSurface))));
        };

        auto a = run(true);
        auto b = run(false);
        CHECK_EQ(a.first, b.first);
        CHECK_EQ(a.second.first, b.second.first);
        CHECK_EQ(a.second.second, b.second.second);
    }

    // B1 guard (ORIGINAL-BUG 0x9c452b): 24->32 at H = 1 with exact-size allocations must clip reads/writes to
    // min(ceil4(3 * width) * height, stride * height) instead of overflowing heap buffers. (Ours-only; original OOBs.)
    {
        // Case 1: W=4, H=1, stride=16 -> pixelBytes=12 < surfaceBytes=16, step=4, rowOffset=4; copies [4..11] only.
        ResetBuffers();
        std::vector<uint8_t> exactSrc(12);
        for (size_t i = 0; i < exactSrc.size(); ++i) exactSrc[i] = static_cast<uint8_t>(0x10u + i);
        std::vector<uint8_t> exactDst(16, 0xaa);
        gBuf[0].width = 4;
        gBuf[0].height = 1;
        gBuf[0].bpp = 32;
        gBuf[0].bytesPerPixel = 4;
        gBuf[0].stride = 16;
        gBuf[0].surfaceOverride = exactDst.data();

        Res::BmpInfoWithPalette bmi{};
        bmi.header.biSize = sizeof(Res::BmpInfoHeader);
        bmi.header.biWidth = 4;
        bmi.header.biHeight = 1;
        bmi.header.biPlanes = 1;
        bmi.header.biBitCount = 24;

        alignas(16) uint8_t mem[sizeof(Res)];
        auto *res = ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        CHECK(res->DecodeBmpPixels(&bmi, exactSrc.data()));
        for (size_t i = 0; i < 4; ++i) CHECK_EQ(exactDst[i], 0xaau);
        for (size_t i = 4; i < 12; ++i) {
            const uint8_t expected = ((i & 3u) == 3u) ? 0xffu : static_cast<uint8_t>(0x10u + i);
            CHECK_EQ(exactDst[i], expected);
        }
        for (size_t i = 12; i < 16; ++i) CHECK_EQ(exactDst[i], 0xaau);
        res->mBuffer = nullptr;
        res->~Res();

        // Case 2: W=1, H=1, stride=4 -> pixelBytes=4, surfaceBytes=4, rowOffset=1; off+4=5 > 4 -> 0 writes.
        ResetBuffers();
        std::vector<uint8_t> tinySrc = {1, 2, 3, 4};
        std::vector<uint8_t> tinyDst(4, 0xbb);
        gBuf[0].width = 1;
        gBuf[0].height = 1;
        gBuf[0].bpp = 32;
        gBuf[0].bytesPerPixel = 4;
        gBuf[0].stride = 4;
        gBuf[0].surfaceOverride = tinyDst.data();
        bmi.header.biWidth = 1;
        res = ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        CHECK(res->DecodeBmpPixels(&bmi, tinySrc.data()));
        for (size_t i = 0; i < 4; ++i) CHECK_EQ(tinyDst[i], 0xbbu);
        res->mBuffer = nullptr;
        res->~Res();

        // Case 3: W=4, H=1, stride=8 -> surfaceBytes=8 < pixelBytes=12, step=2, rowOffset=2; copies [2..5] only.
        ResetBuffers();
        std::vector<uint8_t> narrowDst(8, 0xcc);
        gBuf[0].width = 4;
        gBuf[0].height = 1;
        gBuf[0].bpp = 32;
        gBuf[0].bytesPerPixel = 4;
        gBuf[0].stride = 8;
        gBuf[0].surfaceOverride = narrowDst.data();
        bmi.header.biWidth = 4;
        res = ConstructOurBufferResource(mem, reinterpret_cast<cIGZBuffer *>(&gBuf[0]));
        CHECK(res->DecodeBmpPixels(&bmi, exactSrc.data()));
        CHECK_EQ(narrowDst[0], 0xccu);
        CHECK_EQ(narrowDst[1], 0xccu);
        CHECK_EQ(narrowDst[2], 0x12u);
        CHECK_EQ(narrowDst[3], 0x13u);
        CHECK_EQ(narrowDst[4], 0x14u);
        CHECK_EQ(narrowDst[5], 0xffu);
        CHECK_EQ(narrowDst[6], 0xccu);
        CHECK_EQ(narrowDst[7], 0xccu);
        res->mBuffer = nullptr;
        res->~Res();
    }

    // Adapter check with trap vtable
    static int decodeTrapHits = 0;
    auto trapFn = +[](void *, void *) { ++decodeTrapHits; };
    void *trapTable[32];
    for (auto &s : trapTable) s = reinterpret_cast<void *>(trapFn);
    decodeTrapHits = 0;
    alignas(16) uint8_t mem[sizeof(Res)];
    auto *self = ::new (mem) Res();
    self->mBuffer = reinterpret_cast<cIGZBuffer *>(&gBuf[0]);
    gBuf[0].bpp = 16;
    shape::VTableAt(mem, 0) = trapTable;
    shape::VTableAt(mem, 0x1c) = trapTable;
    Res::BmpInfoWithPalette bmi{};
    bmi.header.biBitCount = 1; // unsupported
    uint8_t dummy[16] = {};
    CHECK(!cGZBufferResourceAdapters::DecodeBmpPixels(self, nullptr, &bmi, dummy));
    CHECK_EQ(decodeTrapHits, 0);
    self->mBuffer = nullptr;
}

DIFF_TEST(GZBufferResource_CompressAndDecompress, 0x9b6670)
{
    auto origComp = ctx.Original<bool(__stdcall *)(const void *, uint32_t, void *, uint32_t *)>(0x9b6670);
    auto origDecomp = ctx.Original<bool(__stdcall *)(const void *, uint32_t, void *, uint32_t, uint32_t *)>(0x9b6860);

    const uint32_t sizes[] = {0, 1, 2, 3, 4, 7, 16, 64, 255, 512, 2048, 8192};
    for (uint32_t idx = 0; idx < 60; ++idx) {
        gRng.seed(0x9b6670u ^ idx);
        const uint32_t srcSize = (idx < 12) ? sizes[idx] : (Next() % 4096);
        std::vector<uint8_t> src(srcSize);
        if (idx % 3 == 0) {
            // Repetitive pattern (exercises RefPack back-references)
            for (uint32_t i = 0; i < srcSize; ++i) src[i] = static_cast<uint8_t>((i / 3) ^ (i & 7));
        } else if (idx % 3 == 1) {
            // Constant fill
            const uint8_t fill = static_cast<uint8_t>(Next());
            std::fill(src.begin(), src.end(), fill);
        } else {
            // Random incompressible bytes
            for (auto &b : src) b = static_cast<uint8_t>(Next());
        }

        const uint32_t compCap = (srcSize * 15u) / 10u + 0x400u;
        std::vector<uint8_t> compA(compCap, 0xCC), compB(compCap, 0xCC);
        uint32_t compSizeA = 0xdeadbeefu, compSizeB = 0xdeadbeefu;

        const bool okCompA = origComp(src.data(), srcSize, compA.data(), &compSizeA);
        const bool okCompB = CompressBuffer(src.data(), srcSize, compB.data(), &compSizeB);
        CHECK_EQ(okCompA, okCompB);
        CHECK_EQ(compSizeA, compSizeB);
        CHECK(compSizeA <= compCap);
        CHECK(std::memcmp(compA.data(), compB.data(), compSizeA) == 0);

        // Verify the 4-byte total size prefix matches compSize
        uint32_t prefix = 0;
        std::memcpy(&prefix, compB.data(), sizeof(prefix));
        CHECK_EQ(prefix, compSizeB);

        // Now decompress with both original and ours
        const uint32_t dstCap = srcSize + 16u;
        std::vector<uint8_t> decA(dstCap, 0x55), decB(dstCap, 0x55);
        uint32_t decSizeA = 0xdeadbeefu, decSizeB = 0xdeadbeefu;
        const bool okDecA = origDecomp(compA.data(), compSizeA, decA.data(), srcSize, &decSizeA);
        const bool okDecB = DecompressBuffer(compB.data(), compSizeB, decB.data(), srcSize, &decSizeB);
        CHECK_EQ(okDecA, okDecB);
        CHECK_EQ(decSizeA, decSizeB);
        CHECK_EQ(decSizeB, srcSize);
        if (srcSize > 0) {
            CHECK(std::memcmp(decA.data(), decB.data(), srcSize) == 0);
            CHECK(std::memcmp(decB.data(), src.data(), srcSize) == 0);
        }
    }

    // ORIGINAL-BUG guard on DecompressBuffer: dstSize smaller than decompressed output must fail cleanly without overflow.
    {
        uint8_t src[64];
        for (int i = 0; i < 64; ++i) src[i] = static_cast<uint8_t>(i * 7);
        uint8_t comp[256] = {};
        uint32_t compSize = 0;
        CHECK(CompressBuffer(src, sizeof(src), comp, &compSize));
        uint8_t tiny[16];
        std::memset(tiny, 0xAA, sizeof(tiny));
        uint32_t outSize = 999;
        CHECK(!DecompressBuffer(comp, compSize, tiny, 8, &outSize));
        CHECK_EQ(outSize, 0u);
    }
}
