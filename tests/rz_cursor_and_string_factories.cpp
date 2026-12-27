// Differential tests for cRZCursorResource, cRZCursorResourceFactory, and cRZStringResourceFactory (lane 261215a).
//
// Coverage:
// - cRZCursorResource (0xe6153c +0, 0xe61574 +28): QueryInterface (0x9c5060 + thunk 0x9c50bf), DeletingDestructor (0x9c49a0),
//   SetCursor (folded 0x9c3d60), GetCursor (0x9c4ad0), QueryCursor (folded 0x9c1f70), LoadFromSerialRecord (0x9c4af0, both
//   system-cursor and software-buffer paths, cursor & icon types, hotspot clamping, invalid headers, CreateCursor IAT).
// - cRZCursorResourceFactory (0xe614f4 +0, 0xe61528 +16): QueryInterface (0x9c50d0 + thunk 0x9c50ff), DeletingDestructor
//   (0x9c49f0), CreateResource (0x9c4a10), ReadRecord (0x9c5110), WriteRecord (folded 0x1474b0), LoadFromSerialRecord (0x9c4fb0).
// - cRZStringResourceFactory (0xe5ffdc +0): DeletingDestructor (folded 0x9b3010), CreateResource (0x9b6330), ReadRecord
//   (0x9b6400), WriteRecord (0x9b6450).
// - Every hooked adapter is also verified directly on objects carrying trap vtables.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "game/original.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "gz/cIGZString.h"
#include "gz/cRZCursor.h"
#include "rz/StaticGetters.h"
#include "rz/cRZCursorResource.h"
#include "rz/cRZCursorResourceFactory.h"
#include "rz/cRZStringResource.h"
#include "rz/cRZStringResourceFactory.h"
#include "shape.h"
#include "vt_pairs.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using CurRes = cRZCursorResource;
using CurResFace = cIGZCursorResource;
using CurFactory = cRZCursorResourceFactory;
using CurFactoryFace = cIGZCursorResourceFactory;
using StrFactory = cRZStringResourceFactory;

constexpr uint32_t kIatCreateCursor = 0xd9a4c8;
constexpr uint32_t kFrameWorkW32Iid = 0x23ea70a1;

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

// ---- Fake cIGZBuffer ----

struct FakeBuffer {
    void *const *vtable;
    int id;
    uint32_t transparentColor;
    uint32_t pixels[32 * 32];
};

FakeBuffer gBuf[2];

bool __fastcall Buf_QI(FakeBuffer *self, void *, uint32_t riid, void **out)
{
    Log(10, self->id, riid);
    if (riid == cIGZBuffer::kIid || riid == 1) {
        if (out) *out = self;
        return true;
    }
    return false;
}
uint32_t __fastcall Buf_AddRef(FakeBuffer *self, void *) { Log(11, self->id); return 1; }
uint32_t __fastcall Buf_Release(FakeBuffer *self, void *) { Log(12, self->id); return 0; }
bool __fastcall Buf_Init(FakeBuffer *self, void *, uint32_t w, uint32_t h, uint32_t fmt, uint32_t bits)
{
    Log(13, self->id, w, h, fmt, bits);
    return true;
}
void __fastcall Buf_SetPixel(FakeBuffer *self, void *, uint32_t x, uint32_t y, uint32_t val)
{
    if (x < 32 && y < 32) self->pixels[y * 32 + x] = val;
}
void __fastcall Buf_SetTransparency(FakeBuffer *self, void *, uint32_t c)
{
    Log(15, self->id, c);
    self->transparentColor = c;
}
uint32_t __fastcall Buf_ConvertRGB(FakeBuffer *self, void *, uint8_t r, uint8_t g, uint8_t b)
{
    const uint32_t v = (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b;
    Log(16, self->id, r, g, b);
    return v;
}
void __fastcall Buf_Trap(void *, void *) { std::abort(); }

void *gBufVTable[40];
cIGZBuffer *AsBuf(int i) { return reinterpret_cast<cIGZBuffer *>(&gBuf[i]); }

// ---- Fake cIGZCursor ----

struct FakeCursor {
    void *const *vtable;
    int id;
    bool useSystem;
    bool qiFail;
    uint32_t extraIid;
    cIGZBuffer *buffer;
};

FakeCursor gCursor[2];

bool __fastcall Cur_QI(FakeCursor *self, void *, uint32_t riid, void **out)
{
    Log(20, self->id, riid);
    if (!self->qiFail && (riid == cIGZCursor::kIid || (self->extraIid != 0 && riid == self->extraIid))) {
        if (out) *out = self;
        return true;
    }
    return false;
}
uint32_t __fastcall Cur_AddRef(FakeCursor *self, void *) { Log(21, self->id); return 2; }
uint32_t __fastcall Cur_Release(FakeCursor *self, void *) { Log(22, self->id); return 1; }
void __fastcall Cur_SetCursorHandle(FakeCursor *self, void *, void *h)
{
    Log(23, self->id, reinterpret_cast<uintptr_t>(h));
}
void __fastcall Cur_SetCursorBuffer(FakeCursor *self, void *, cIGZBuffer *b)
{
    const int bid = (b == AsBuf(0)) ? 0 : (b == AsBuf(1) ? 1 : -1);
    Log(24, self->id, bid);
    self->buffer = b;
}
bool __fastcall Cur_UsesSystemCursor(FakeCursor *self, void *)
{
    Log(25, self->id, self->useSystem ? 1 : 0);
    return self->useSystem;
}
cIGZBuffer *__fastcall Cur_GetCursorBuffer(FakeCursor *self, void *)
{
    Log(26, self->id);
    return self->buffer;
}

void *gCurVTable[15];
cIGZCursor *AsCur(int i) { return reinterpret_cast<cIGZCursor *>(&gCursor[i]); }

// ---- Fake cIGZGraphicSystem ----

struct FakeGfx {
    void *const *vtable;
    bool createNull;
} gGfx;

uint32_t __fastcall Gfx_CreateBuffer(FakeGfx *self, void *, void **out)
{
    Log(30, self->createNull ? 0 : 1);
    if (!self->createNull) *out = AsBuf(1);
    return self->createNull ? 0u : 1u;
}

void *gGfxVTable[16];
ifaces::cIGZGraphicSystem *__cdecl FakeGetGraphicSystem()
{
    Log(31);
    return reinterpret_cast<ifaces::cIGZGraphicSystem *>(&gGfx);
}

// ---- Fake cIGZFrameWorkW32 + cIGZFrameWork + cIGZCOM ----

struct FakeFwW32 {
    void *const *vtable;
    HINSTANCE hinst;
} gFwW32;

uint32_t __fastcall FwW32_Release(FakeFwW32 *, void *) { Log(40); return 0; }
void *__fastcall FwW32_GetWindowsInstance(FakeFwW32 *self, void *)
{
    Log(41, reinterpret_cast<uintptr_t>(self->hinst));
    return self->hinst;
}
void *gFwW32VTable[8];

struct FakeFw {
    void *const *vtable;
    bool qiFail;
    bool qiNullOut;
} gFw;

bool __fastcall Fw_QI(FakeFw *self, void *, uint32_t riid, void **out)
{
    Log(42, riid);
    if (!self->qiFail && riid == kFrameWorkW32Iid) {
        *out = self->qiNullOut ? nullptr : &gFwW32;
        return true;
    }
    return false;
}
void *gFwVTable[8];

struct FakeCOM {
    void *const *vtable;
    bool failCreate;
} gCOM;

uint32_t __fastcall COM_GetClassObject(FakeCOM *self, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Log(43, clsid, iid);
    if (!self->failCreate && clsid == CurRes::kCursorClsid && iid == cIGZCursor::kIid) {
        *out = AsCur(0);
        return 1;
    }
    return 0;
}
cIGZFrameWork *__fastcall COM_FrameWork(FakeCOM *, void *)
{
    Log(44);
    return reinterpret_cast<cIGZFrameWork *>(&gFw);
}
void *gCOMVTable[8];
cIGZCOM *__cdecl FakeGZCOM() { return reinterpret_cast<cIGZCOM *>(&gCOM); }

// ---- Fake CreateCursor IAT ----

HCURSOR gFakeCursorRet = reinterpret_cast<HCURSOR>(0x11223344);
HCURSOR WINAPI FakeCreateCursor(HINSTANCE hInst, int xHot, int yHot, int w, int h, const void *andPlane, const void *xorPlane)
{
    Log(50, reinterpret_cast<uintptr_t>(hInst), xHot, yHot, w, h, HashBytes(andPlane, 128), HashBytes(xorPlane, 128));
    return gFakeCursorRet;
}

// ---- Fake cIGZPersistDBSerialRecord ----

struct FakeSerialRecord {
    void *const *vtable;
    std::vector<uint8_t> data;
    uint32_t pos;
    bool stringOpResult;
    std::string lastString;
} gRecord;

bool __fastcall Rec_GetUint8Array(FakeSerialRecord *self, void *, uint8_t *dst, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        dst[i] = (self->pos < self->data.size()) ? self->data[self->pos++] : 0;
    }
    return true;
}
bool __fastcall Rec_GetUint16Array(FakeSerialRecord *self, void *, uint16_t *dst, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        uint16_t v = 0;
        if (self->pos + 2 <= self->data.size()) {
            std::memcpy(&v, self->data.data() + self->pos, 2);
            self->pos += 2;
        }
        dst[i] = v;
    }
    return true;
}
bool __fastcall Rec_GetUint32Array(FakeSerialRecord *self, void *, uint32_t *dst, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t v = 0;
        if (self->pos + 4 <= self->data.size()) {
            std::memcpy(&v, self->data.data() + self->pos, 4);
            self->pos += 4;
        }
        dst[i] = v;
    }
    return true;
}
bool __fastcall Rec_GetFieldString(FakeSerialRecord *self, void *, cIGZString *dst)
{
    Log(60, dst != nullptr ? 1 : 0);
    if (self->stringOpResult && dst != nullptr) {
        dst->FromChar(self->lastString.c_str(), static_cast<uint32_t>(self->lastString.size()));
    }
    return self->stringOpResult;
}
bool __fastcall Rec_SetFieldString(FakeSerialRecord *self, void *, const cIGZString *src)
{
    Log(61, src != nullptr ? static_cast<int64_t>(src->Strlen()) : -1);
    if (src != nullptr) self->lastString.assign(src->Data(), src->Strlen());
    return self->stringOpResult;
}
bool __fastcall Rec_SeekAbsolute(FakeSerialRecord *self, void *, uint32_t pos)
{
    Log(62, pos);
    self->pos = pos;
    return true;
}
bool __fastcall Rec_SeekRelative(FakeSerialRecord *self, void *, int32_t off)
{
    Log(63, off);
    self->pos = static_cast<uint32_t>(static_cast<int32_t>(self->pos) + off);
    return true;
}
void *gRecVTable[64];

// ---- Fake resource for ReadRecord / WriteRecord tests ----

struct FakePersistRes {
    void *const *vtable;
    uint32_t type;
    bool qiOk;
    bool loadOk;
    cIGZString *strTarget;
} gFakeRes;

bool __fastcall FakeRes_QI(FakePersistRes *self, void *, uint32_t riid, void **out)
{
    Log(70, riid);
    if (!self->qiOk) return false;
    if (riid == CurResFace::kIid) {
        *out = self;
        return true;
    }
    if (riid == StrFactory::kStringIid) {
        *out = self->strTarget ? static_cast<void *>(self->strTarget) : static_cast<void *>(self);
        return true;
    }
    return false;
}
uint32_t __fastcall FakeRes_Release(FakePersistRes *, void *) { Log(71); return 0; }
uint32_t __fastcall FakeRes_GetType(FakePersistRes *self, void *) { Log(72, self->type); return self->type; }
bool __fastcall FakeRes_LoadFromSerialRecord(FakePersistRes *self, void *, cIGZPersistDBSerialRecord *rec)
{
    Log(73, rec == reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord) ? 1 : 0);
    return self->loadOk;
}
void *gFakeResVTable[16];

// ---- Trap vtable for adapter checks ----

int gTrapHits = 0;
void __fastcall TrapSlot(void *, void *) { ++gTrapHits; }

void InitFakes()
{
    for (auto &s : gBufVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gBufVTable[0] = reinterpret_cast<void *>(&Buf_QI);
    gBufVTable[1] = reinterpret_cast<void *>(&Buf_AddRef);
    gBufVTable[2] = reinterpret_cast<void *>(&Buf_Release);
    gBufVTable[3] = reinterpret_cast<void *>(&Buf_Init);
    gBufVTable[22] = reinterpret_cast<void *>(&Buf_SetPixel);
    gBufVTable[23] = reinterpret_cast<void *>(&Buf_SetTransparency);
    gBufVTable[30] = reinterpret_cast<void *>(&Buf_ConvertRGB);

    for (auto &s : gCurVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gCurVTable[0] = reinterpret_cast<void *>(&Cur_QI);
    gCurVTable[1] = reinterpret_cast<void *>(&Cur_AddRef);
    gCurVTable[2] = reinterpret_cast<void *>(&Cur_Release);
    gCurVTable[10] = reinterpret_cast<void *>(&Cur_SetCursorHandle);
    gCurVTable[11] = reinterpret_cast<void *>(&Cur_SetCursorBuffer);
    gCurVTable[12] = reinterpret_cast<void *>(&Cur_UsesSystemCursor);
    gCurVTable[13] = reinterpret_cast<void *>(&Cur_GetCursorBuffer);

    for (auto &s : gGfxVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gGfxVTable[3] = reinterpret_cast<void *>(&Gfx_CreateBuffer);
    gGfx.vtable = gGfxVTable;

    for (auto &s : gFwW32VTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gFwW32VTable[2] = reinterpret_cast<void *>(&FwW32_Release);
    gFwW32VTable[4] = reinterpret_cast<void *>(&FwW32_GetWindowsInstance);
    gFwW32.vtable = gFwW32VTable;
    gFwW32.hinst = reinterpret_cast<HINSTANCE>(0x400000);

    for (auto &s : gFwVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gFwVTable[0] = reinterpret_cast<void *>(&Fw_QI);
    gFw.vtable = gFwVTable;
    gFw.qiFail = false;
    gFw.qiNullOut = false;

    for (auto &s : gCOMVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gCOMVTable[3] = reinterpret_cast<void *>(&COM_GetClassObject);
    gCOMVTable[4] = reinterpret_cast<void *>(&COM_FrameWork);
    gCOM.vtable = gCOMVTable;

    for (auto &s : gRecVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gRecVTable[4] = reinterpret_cast<void *>(&Rec_GetUint8Array);
    gRecVTable[8] = reinterpret_cast<void *>(&Rec_GetUint16Array);
    gRecVTable[12] = reinterpret_cast<void *>(&Rec_GetUint32Array);
    gRecVTable[24] = reinterpret_cast<void *>(&Rec_GetFieldString);
    gRecVTable[48] = reinterpret_cast<void *>(&Rec_SetFieldString);
    gRecVTable[55] = reinterpret_cast<void *>(&Rec_SeekAbsolute);
    gRecVTable[56] = reinterpret_cast<void *>(&Rec_SeekRelative);
    gRecord.vtable = gRecVTable;

    for (auto &s : gFakeResVTable) s = reinterpret_cast<void *>(&Buf_Trap);
    gFakeResVTable[0] = reinterpret_cast<void *>(&FakeRes_QI);
    gFakeResVTable[2] = reinterpret_cast<void *>(&FakeRes_Release);
    gFakeResVTable[5] = reinterpret_cast<void *>(&FakeRes_GetType);
    gFakeResVTable[6] = reinterpret_cast<void *>(&FakeRes_LoadFromSerialRecord);
    gFakeRes.vtable = gFakeResVTable;

    for (int i = 0; i < 2; ++i) {
        gBuf[i] = {};
        gBuf[i].vtable = gBufVTable;
        gBuf[i].id = i;
        gCursor[i] = {};
        gCursor[i].vtable = gCurVTable;
        gCursor[i].id = i;
    }
}

struct CommonPatches {
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &FakeGZCOM};
    shape::StandIn gfx{0x9c5a05, &GetGraphicSystem, &FakeGetGraphicSystem};
    IatPatch createCursor{kIatCreateCursor, reinterpret_cast<void *>(&FakeCreateCursor)};
};

inline CurResFace *AsCurResFace(uint8_t *mem) { return static_cast<CurResFace *>(reinterpret_cast<CurRes *>(mem)); }
inline CurFactoryFace *AsCurFactoryFace(uint8_t *mem)
{
    return static_cast<CurFactoryFace *>(reinterpret_cast<CurFactory *>(mem));
}

void ConstructOrigCursorRes(uint8_t *mem, cIGZCursor *cur)
{
    std::memset(mem, 0, sizeof(CurRes));
    OriginalFunction<void *(__thiscall *)(void *), 0x9b5fd0>()(mem);
    void *vt0 = GameAddress(CurRes::kVTable);
    void *vt28 = GameAddress(CurRes::kCursorFaceVTable);
    std::memcpy(mem, &vt0, sizeof(vt0));
    std::memcpy(AsCurResFace(mem), &vt28, sizeof(vt28));
    reinterpret_cast<CurRes *>(mem)->mCursor = cur;
}

void ConstructOrigCursorFactory(uint8_t *mem)
{
    std::memset(mem, 0, sizeof(CurFactory));
    OriginalFunction<void *(__thiscall *)(void *), 0x9b6010>()(mem);
    void *vt0 = GameAddress(CurFactory::kVTable);
    void *vt16 = GameAddress(CurFactory::kFactoryFaceVTable);
    std::memcpy(mem, &vt0, sizeof(vt0));
    std::memcpy(AsCurFactoryFace(mem), &vt16, sizeof(vt16));
}

void ConstructOrigStringFactory(uint8_t *mem)
{
    std::memset(mem, 0, sizeof(StrFactory));
    OriginalFunction<void *(__thiscall *)(void *), 0x9b6010>()(mem);
    void *vt0 = GameAddress(StrFactory::kVTable);
    std::memcpy(mem + 0, &vt0, sizeof(vt0));
}

std::vector<uint8_t> BuildCursorBlob(uint16_t reserved, uint16_t type, uint16_t count, uint8_t width, uint8_t height,
                                     uint8_t colorCount, uint16_t hotX, uint16_t hotY, uint32_t headerSize,
                                     std::mt19937 &rng)
{
    std::vector<uint8_t> out;
    auto push16 = [&](uint16_t v) {
        out.push_back(static_cast<uint8_t>(v & 0xff));
        out.push_back(static_cast<uint8_t>(v >> 8));
    };
    auto push32 = [&](uint32_t v) {
        for (int i = 0; i < 4; ++i) out.push_back(static_cast<uint8_t>((v >> (i * 8)) & 0xff));
    };
    push16(reserved);
    push16(type);
    push16(count);
    out.push_back(width);
    out.push_back(height);
    out.push_back(colorCount);
    out.push_back(0); // reserved
    if (type == 2) {
        push16(hotX);
        push16(hotY);
    }
    const uint32_t maskBytes = (static_cast<uint32_t>(width) * static_cast<uint32_t>(height)) >> 2;
    const uint32_t bytesInRes = headerSize + 8u + maskBytes;
    push32(bytesInRes);
    const uint32_t imageOffset = static_cast<uint32_t>(out.size() + 4 + 4); // +4 for imageOffset, +4 slack
    push32(imageOffset);
    push32(0xdeadbeefu); // slack skipped by SeekAbsolute
    for (uint32_t i = 0; i < headerSize; ++i) out.push_back(static_cast<uint8_t>(rng()));
    // 2-entry BGRA palette (8 bytes)
    for (int i = 0; i < 8; ++i) out.push_back(static_cast<uint8_t>(rng()));
    // XOR + AND masks (128 + 128 bytes for 32x32)
    for (uint32_t i = 0; i < maskBytes; ++i) out.push_back(static_cast<uint8_t>(rng()));
    return out;
}

} // namespace

// -----------------------------------------------------------------------------
// cRZCursorResource: vtable slots + LoadFromSerialRecord + DeletingDestructor
// -----------------------------------------------------------------------------

DIFF_TEST(RZCursorResource_Slots, 0x9c5060)
{
    InitFakes();
    CommonPatches patches;
    const uint32_t iids[] = {CurResFace::kIid, cIGZCursor::kIid, 0x456b8f1d, 1, 0xdeadbeefu, 0x77777777u};

    for (uint32_t seed = 0; seed < 120; ++seed) {
        gRng.seed(0x9c5060u ^ seed);
        const bool hasCursor = (seed % 5) != 0;
        const bool qiFail = (seed % 3) == 0;
        const uint32_t riid = iids[seed % 6];
        const bool nullOut = (riid == CurResFace::kIid) && ((seed % 3) == 0);
        const bool fromFace = (seed & 1) != 0;

        auto run = [&](bool useOrig) {
            InitFakes();
            gLog.clear();
            gCursor[0].qiFail = qiFail;
            gCursor[0].extraIid = 0x77777777u;
            gCOM.failCreate = !hasCursor;

            alignas(16) uint8_t mem[sizeof(CurRes)];
            if (useOrig) {
                ConstructOrigCursorRes(mem, hasCursor ? AsCur(0) : nullptr);
            } else {
                ::new (mem) CurRes();
                // Clear log from ctor's GZCOM call so both sides start clean
                gLog.clear();
            }

            void *facePtr = AsCurResFace(mem);
            void *target = fromFace ? facePtr : static_cast<void *>(mem);
            void *out = reinterpret_cast<void *>(0x12345678);
            const bool qiRes = CallSlot<0, bool>(target, riid, nullOut ? nullptr : &out);
            const int outKind = (out == mem) ? 1 : (out == facePtr) ? 2 : (out == AsCur(0)) ? 3 : 0;

            // Exercise AddRef (slot 1) and Release (slot 2) on both primary (+0) and secondary (+28) faces
            // without letting refcount drop to 0 on stack memory.
            const uint32_t ar0 = CallSlot<1, uint32_t>(mem);
            const uint32_t ar1 = CallSlot<1, uint32_t>(facePtr);
            const uint32_t ar2 = CallSlot<1, uint32_t>(mem);
            const uint32_t rel1 = CallSlot<2, uint32_t>(facePtr);
            const uint32_t rel0 = CallSlot<2, uint32_t>(mem);
            Log(80, ar0, ar1, ar2, rel1, rel0);

            // Exercise GetCursor (face slot 4), QueryCursor (face slot 5), SetCursor (face slot 3)
            void *gotCur = nullptr;
            const bool getOk = CallSlot<4, bool>(facePtr, &gotCur);
            void *qCur = nullptr;
            const bool qOk = CallSlot<5, bool>(facePtr, 0x77777777u, &qCur);
            const bool setOk = CallSlot<3, bool>(facePtr, (seed & 2) ? AsCur(1) : nullptr);

            // Deleting destructor (slot 12, flags = 0)
            void *dtorRet = CallSlot<12, void *>(mem, 0u);
            return std::make_tuple(qiRes, outKind, getOk, gotCur == AsCur(0), qOk, qCur == AsCur(0), setOk,
                                   dtorRet == mem, gLog);
        };

        auto a = run(true);
        auto b = run(false);
        CHECK_EQ(a, b);
    }

    // Heap deleting destructor (flags = 1) with FreeRecorder
    for (int hasCur = 0; hasCur < 2; ++hasCur) {
        auto runHeap = [&](bool useOrig) {
            InitFakes();
            gLog.clear();
            gCOM.failCreate = (hasCur == 0);
            void *mem = ::operator new(sizeof(CurRes));
            if (useOrig) {
                ConstructOrigCursorRes(static_cast<uint8_t *>(mem), hasCur ? AsCur(0) : nullptr);
            } else {
                ::new (mem) CurRes();
                gLog.clear();
            }
            difftest::FreeRecorder fr;
            void *ret = CallSlot<12, void *>(mem, 1u);
            const bool freed = fr.Freed(mem);
            return std::make_tuple(ret == mem, freed, gLog);
        };
        auto a = runHeap(true);
        auto b = runHeap(false);
        CHECK_EQ(a, b);
        CHECK(std::get<1>(b));
    }
}

DIFF_TEST(RZCursorResource_LoadFromSerialRecord, 0x9c4af0)
{
    InitFakes();
    CommonPatches patches;

    for (uint32_t seed = 0; seed < 120; ++seed) {
        gRng.seed(0x9c4af0u ^ seed);
        const bool useSystem = (seed % 2) == 0;
        uint16_t reserved = (seed == 0 || seed == 1) ? 1u : 0u;
        uint16_t type = (seed == 2 || seed == 3) ? 3u : ((seed % 3 == 0) ? 1u : 2u);
        uint16_t count = (seed == 4 || seed == 5) ? 0u : static_cast<uint16_t>((Next() % 3) + 1);
        uint8_t width = (seed == 6 || seed == 7) ? 16u : 32u;
        uint8_t height = (seed == 8 || seed == 9) ? 16u : 32u;
        uint8_t colorCount = (seed == 10 || seed == 11) ? 4u : static_cast<uint8_t>(Next() % 3);
        uint16_t hotX = (seed % 5 == 0) ? 40u : static_cast<uint16_t>(Next() % 33);
        uint16_t hotY = (seed % 7 == 0) ? 40u : static_cast<uint16_t>(Next() % 33);
        const bool fwQiFail = (seed % 11 == 0);
        const bool createCurNull = (seed % 13 == 0);
        const bool initBufNull = (seed % 9 == 0);
        const bool createBufNull = (seed % 17 == 0);

        std::mt19937 blobRng(seed ^ 0x12345u);
        const std::vector<uint8_t> blob = BuildCursorBlob(reserved, type, count, width, height, colorCount, hotX, hotY, 40, blobRng);

        auto run = [&](bool useOrig) {
            InitFakes();
            gLog.clear();
            gCursor[0].useSystem = useSystem;
            gCursor[0].buffer = initBufNull ? nullptr : AsBuf(0);
            gGfx.createNull = createBufNull;
            gFw.qiFail = fwQiFail;
            gFakeCursorRet = createCurNull ? nullptr : reinterpret_cast<HCURSOR>(0x11223344);
            gRecord.data = blob;
            gRecord.pos = 0;

            alignas(16) uint8_t mem[sizeof(CurRes)];
            if (useOrig) {
                ConstructOrigCursorRes(mem, AsCur(0));
            } else {
                gCOM.failCreate = false;
                ::new (mem) CurRes();
                gLog.clear();
            }

            const bool ok = CallSlot<6, bool>(AsCurResFace(mem), reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord));
            const uint32_t h0 = HashBytes(gBuf[0].pixels, sizeof(gBuf[0].pixels));
            const uint32_t h1 = HashBytes(gBuf[1].pixels, sizeof(gBuf[1].pixels));
            // Clean up without logging Release
            reinterpret_cast<CurRes *>(mem)->mCursor = nullptr;
            if (!useOrig) reinterpret_cast<CurRes *>(mem)->~CurRes();
            return std::make_tuple(ok, gRecord.pos, h0, h1, gLog);
        };

        auto a = run(true);
        auto b = run(false);
        CHECK_EQ(a, b);
    }

    // P3 & P4 guards (ours-only; original dereferences null pointers):
    // 1. CreateBuffer leaves buffer null on software-cursor path with valid header -> returns false cleanly.
    {
        InitFakes();
        gLog.clear();
        gCursor[0].useSystem = false;
        gCursor[0].buffer = nullptr;
        gGfx.createNull = true;
        std::mt19937 blobRng(0x3333u);
        gRecord.data = BuildCursorBlob(0, 2, 1, 32, 32, 2, 4, 5, 40, blobRng);
        gRecord.pos = 0;

        alignas(16) uint8_t mem[sizeof(CurRes)];
        gCOM.failCreate = false;
        ::new (mem) CurRes();
        gLog.clear();
        const bool okNullBuf =
            CallSlot<6, bool>(AsCurResFace(mem), reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord));
        CHECK(!okNullBuf);
        reinterpret_cast<CurRes *>(mem)->mCursor = nullptr;
        reinterpret_cast<CurRes *>(mem)->~CurRes();
    }
    // 2. FrameWork::QueryInterface(kFrameWorkW32Iid) returns true with null out pointer -> returns false cleanly.
    {
        InitFakes();
        gLog.clear();
        gCursor[0].useSystem = true;
        gFw.qiFail = false;
        gFw.qiNullOut = true;
        std::mt19937 blobRng(0x4444u);
        gRecord.data = BuildCursorBlob(0, 2, 1, 32, 32, 2, 4, 5, 40, blobRng);
        gRecord.pos = 0;

        alignas(16) uint8_t mem[sizeof(CurRes)];
        gCOM.failCreate = false;
        ::new (mem) CurRes();
        gLog.clear();
        const bool okNullBuf =
            CallSlot<6, bool>(AsCurResFace(mem), reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord));
        CHECK(!okNullBuf);
        reinterpret_cast<CurRes *>(mem)->mCursor = nullptr;
        reinterpret_cast<CurRes *>(mem)->~CurRes();
    }
}

// -----------------------------------------------------------------------------
// cRZCursorResourceFactory: all slots + LoadFromSerialRecord + DeletingDestructor
// -----------------------------------------------------------------------------

DIFF_TEST(RZCursorResourceFactory_All, 0x9c4a10)
{
    InitFakes();
    CommonPatches patches;
    const uint32_t iids[] = {CurFactoryFace::kIid, 0xa56b8f17, 1, 0xdeadbeefu};

    for (uint32_t seed = 0; seed < 80; ++seed) {
        gRng.seed(0x9c4a10u ^ seed);
        const uint32_t riid = iids[seed % 4];
        const bool fromFace = (seed & 1) != 0;
        const uint32_t type = (seed % 3 == 0) ? 0x12345678u : CurRes::kResourceType;
        const uint32_t createIid = (seed % 4 == 0) ? CurResFace::kIid
                                 : (seed % 4 == 1) ? cIGZCursor::kIid
                                 : (seed % 4 == 2) ? 0x456b8f1du
                                                   : 0xbad00001u;
        const bool comFail = (seed % 5 == 0);
        const bool resQiOk = (seed % 2 == 0);
        const bool loadOk = (seed % 3 != 0);

        auto run = [&](bool useOrig) {
            InitFakes();
            gLog.clear();
            gCOM.failCreate = comFail;
            gFakeRes.type = type;
            gFakeRes.qiOk = resQiOk;
            gFakeRes.loadOk = loadOk;

            alignas(16) uint8_t mem[sizeof(CurFactory)];
            if (useOrig) {
                ConstructOrigCursorFactory(mem);
            } else {
                ::new (mem) CurFactory();
            }

            // 1. QueryInterface (slot 0 primary & +16 face thunk)
            void *facePtr = AsCurFactoryFace(mem);
            void *target = fromFace ? facePtr : static_cast<void *>(mem);
            void *out = nullptr;
            const bool qiOk = CallSlot<0, bool>(target, riid, &out);
            const int qiKind = (out == mem) ? 1 : (out == facePtr) ? 2 : 0;

            // Exercise AddRef (slot 1) and Release (slot 2) on both primary (+0) and secondary (+16) faces.
            const uint32_t ar0 = CallSlot<1, uint32_t>(mem);
            const uint32_t ar1 = CallSlot<1, uint32_t>(facePtr);
            const uint32_t ar2 = CallSlot<1, uint32_t>(mem);
            const uint32_t rel1 = CallSlot<2, uint32_t>(facePtr);
            const uint32_t rel0 = CallSlot<2, uint32_t>(mem);
            Log(81, ar0, ar1, ar2, rel1, rel0);

            // 2. CreateResource (slot 9)
            void *created = nullptr;
            const bool crOk = CallSlot<9, bool>(mem, type, createIid, &created);
            if (crOk && created != nullptr && created != AsCur(0)) {
                // Release our newly allocated cRZCursorResource (avoid leaking)
                static_cast<cIGZUnknown *>(created)->Release();
            }

            // 3. ReadRecord (slot 10)
            const bool rrOk = CallSlot<10, bool>(mem, reinterpret_cast<cIGZUnknown *>(&gFakeRes),
                                                        reinterpret_cast<ifaces::cIGZPersistDBSerialRecord *>(&gRecord));

            // 4. WriteRecord (slot 11, folded 0x1474b0 -> false)
            const bool wrOk = CallSlot<11, bool>(mem, reinterpret_cast<cIGZUnknown *>(&gFakeRes),
                                                        reinterpret_cast<ifaces::cIGZPersistDBSerialRecord *>(&gRecord));

            // 5. LoadFromSerialRecord (face +16 slot 3)
            std::mt19937 blobRng(seed ^ 0x55aa55u);
            gCOM.failCreate = false;
            gCursor[0].useSystem = true;
            gFakeCursorRet = (seed % 4 == 0) ? nullptr : reinterpret_cast<HCURSOR>(0x55667788);
            gRecord.data = BuildCursorBlob(0, 2, 1, 32, 32, 2, 4, 5, 40, blobRng);
            gRecord.pos = 0;
            void *loadedCur = reinterpret_cast<void *>(0x99999999);
            const bool lfOk =
                CallSlot<3, bool>(facePtr, &loadedCur, reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord));

            // 6. DeletingDestructor (slot 7, flags = 0)
            void *dtorRet = CallSlot<7, void *>(mem, 0u);
            return std::make_tuple(qiOk, qiKind, crOk, created != nullptr, rrOk, wrOk, lfOk, loadedCur == AsCur(0),
                                   dtorRet == mem, gLog);
        };

        auto a = run(true);
        auto b = run(false);
        CHECK_EQ(a, b);
    }

    // Heap deleting destructor (flags = 1)
    auto runHeap = [&](bool useOrig) {
        void *mem = ::operator new(sizeof(CurFactory));
        if (useOrig) {
            ConstructOrigCursorFactory(static_cast<uint8_t *>(mem));
        } else {
            ::new (mem) CurFactory();
        }
        difftest::FreeRecorder fr;
        void *ret = CallSlot<7, void *>(mem, 1u);
        return std::make_pair(ret == mem, fr.Freed(mem));
    };
    CHECK_EQ(runHeap(true), runHeap(false));
    CHECK(runHeap(false).second);
}

// -----------------------------------------------------------------------------
// cRZStringResourceFactory: CreateResource, ReadRecord, WriteRecord, DeletingDestructor
// -----------------------------------------------------------------------------

DIFF_TEST(RZStringResourceFactory_All, 0x9b6330)
{
    InitFakes();
    const uint32_t createIids[] = {0x456b8f1du, StrFactory::kStringIid, 1u, 0xbad00002u};

    for (uint32_t seed = 0; seed < 80; ++seed) {
        gRng.seed(0x9b6330u ^ seed);
        const uint32_t type = Next();
        const uint32_t ciid = createIids[seed % 4];
        const bool qiOk = (seed % 3) != 0;
        const bool strOpOk = (seed % 2) == 0;

        auto run = [&](bool useOrig) {
            InitFakes();
            gLog.clear();
            cRZString targetStr("hello_ts2", 9);
            // Hold extra refs so ReadRecord/WriteRecord's Release() never destroys the stack cRZString.
            targetStr.AddRef();
            targetStr.AddRef();
            targetStr.AddRef();
            gFakeRes.qiOk = qiOk;
            gFakeRes.strTarget = targetStr.AsInterface();
            gRecord.stringOpResult = strOpOk;
            gRecord.lastString = "from_record";

            alignas(16) uint8_t mem[sizeof(StrFactory)];
            if (useOrig) {
                ConstructOrigStringFactory(mem);
            } else {
                ::new (mem) StrFactory();
            }

            // 1. CreateResource (slot 9)
            void *created = nullptr;
            const bool crOk = CallSlot<9, bool>(mem, type, ciid, &created);
            uint32_t createdRefs = 0;
            if (crOk && created != nullptr) {
                // AddRef then Release twice to verify refcount & cleanly destroy
                createdRefs = static_cast<cIGZUnknown *>(created)->AddRef();
                static_cast<cIGZUnknown *>(created)->Release();
                static_cast<cIGZUnknown *>(created)->Release();
            }

            // 2. ReadRecord (slot 10)
            const bool rrOk = CallSlot<10, bool>(mem, reinterpret_cast<cIGZUnknown *>(&gFakeRes),
                                                        reinterpret_cast<ifaces::cIGZPersistDBSerialRecord *>(&gRecord));
            const std::string afterRead(targetStr.Data(), targetStr.Strlen());

            // 3. WriteRecord (slot 11)
            gRecord.lastString.clear();
            const bool wrOk = CallSlot<11, bool>(mem, reinterpret_cast<cIGZUnknown *>(&gFakeRes),
                                                        reinterpret_cast<ifaces::cIGZPersistDBSerialRecord *>(&gRecord));
            const std::string written = gRecord.lastString;

            // 4. DeletingDestructor (slot 7, folded 0x9b3010, flags = 0)
            void *dtorRet = CallSlot<7, void *>(mem, 0u);
            const uint32_t postDtorRefs = reinterpret_cast<const StrFactory *>(mem)->mRefCount;
            return std::make_tuple(crOk, created != nullptr, createdRefs, rrOk, afterRead, wrOk, written, dtorRet == mem,
                                   postDtorRefs, gLog);
        };

        auto a = run(true);
        auto b = run(false);
        CHECK_EQ(a, b);
    }

    // Heap deleting destructor (flags = 1)
    auto runHeap = [&](bool useOrig) {
        void *mem = ::operator new(sizeof(StrFactory));
        if (useOrig) {
            ConstructOrigStringFactory(static_cast<uint8_t *>(mem));
        } else {
            ::new (mem) StrFactory();
        }
        difftest::FreeRecorder fr;
        void *ret = CallSlot<7, void *>(mem, 1u);
        return std::make_pair(ret == mem, fr.Freed(mem));
    };
    CHECK_EQ(runHeap(true), runHeap(false));
    CHECK(runHeap(false).second);
}

// -----------------------------------------------------------------------------
// Adapter checks with trap vtables for all 3 classes
// -----------------------------------------------------------------------------

DIFF_TEST(RZCursorAndStringFactories_Adapters, 0x9c50d0)
{
    InitFakes();
    CommonPatches patches;
    void *trapTable[32];
    for (auto &s : trapTable) s = reinterpret_cast<void *>(&TrapSlot);
    gTrapHits = 0;

    // 1. cRZCursorResourceAdapters
    static auto dummyAddRef = +[](void *, void *) -> uint32_t { return 2u; };
    trapTable[1] = reinterpret_cast<void *>(dummyAddRef);
    {
        gCOM.failCreate = true;
        auto *heapMem = static_cast<uint8_t *>(::operator new(sizeof(CurRes)));
        auto *self = ::new (heapMem) CurRes();
        auto *face = static_cast<CurResFace *>(self);
        shape::VTableAt(heapMem, 0) = trapTable;
        shape::VTableAt(heapMem, 0x1c) = trapTable;

        void *out = nullptr;
        CHECK(!cRZCursorResourceAdapters::QueryInterface(self, nullptr, CurResFace::kIid, nullptr));
        CHECK(cRZCursorResourceAdapters::QueryInterface(self, nullptr, CurResFace::kIid, &out));
        CHECK_EQ(out, static_cast<void *>(face));
        CHECK(!cRZCursorResourceAdapters::GetCursor(face, nullptr, &out));

        self->mCursor = AsCur(0);
        gCursor[0].useSystem = false;
        gCursor[0].buffer = nullptr;
        gGfx.createNull = true;
        gRecord.data.assign(16, 0xff); // invalid reserved != 0
        gRecord.pos = 0;
        CHECK(!cRZCursorResourceAdapters::LoadFromSerialRecord(face, nullptr,
                                                               reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord)));
        difftest::FreeRecorder fr;
        CHECK_EQ(cRZCursorResourceAdapters::DeletingDestructor(self, nullptr, 1u), self);
        CHECK(fr.Freed(heapMem));
    }

    // 2. cRZCursorResourceFactoryAdapters
    {
        auto *heapMem = static_cast<uint8_t *>(::operator new(sizeof(CurFactory)));
        auto *self = ::new (heapMem) CurFactory();
        auto *face = static_cast<CurFactoryFace *>(self);
        shape::VTableAt(heapMem, 0) = trapTable;
        shape::VTableAt(heapMem, 0x10) = trapTable;

        void *out = nullptr;
        CHECK(cRZCursorResourceFactoryAdapters::QueryInterface(self, nullptr, CurFactoryFace::kIid, &out));
        CHECK_EQ(out, static_cast<void *>(face));
        CHECK(!cRZCursorResourceFactoryAdapters::CreateResource(self, nullptr, 0u, CurResFace::kIid, &out));
        gFakeRes.type = 0u;
        CHECK(!cRZCursorResourceFactoryAdapters::ReadRecord(self, nullptr, reinterpret_cast<cIGZUnknown *>(&gFakeRes), nullptr));
        gCOM.failCreate = false;
        gCursor[0].useSystem = false;
        gCursor[0].buffer = nullptr;
        gGfx.createNull = true;
        gRecord.data.assign(16, 0xff);
        gRecord.pos = 0;
        CHECK(!cRZCursorResourceFactoryAdapters::LoadFromSerialRecord(face, nullptr, &out,
                                                                      reinterpret_cast<cIGZPersistDBSerialRecord *>(&gRecord)));
        difftest::FreeRecorder fr;
        CHECK_EQ(cRZCursorResourceFactoryAdapters::DeletingDestructor(self, nullptr, 1u), self);
        CHECK(fr.Freed(heapMem));
    }

    // 3. cRZStringResourceFactoryAdapters
    {
        alignas(16) uint8_t mem[sizeof(StrFactory)];
        auto *self = ::new (mem) StrFactory();
        shape::VTableAt(mem, 0) = trapTable;

        void *out = nullptr;
        CHECK(cRZStringResourceFactoryAdapters::CreateResource(self, nullptr, 0u, StrFactory::kStringIid, &out));
        CHECK(out != nullptr);
        static_cast<cIGZUnknown *>(out)->Release();
        gFakeRes.qiOk = false;
        CHECK(!cRZStringResourceFactoryAdapters::ReadRecord(self, nullptr, reinterpret_cast<cIGZUnknown *>(&gFakeRes), nullptr));
        CHECK(!cRZStringResourceFactoryAdapters::WriteRecord(self, nullptr, reinterpret_cast<cIGZUnknown *>(&gFakeRes), nullptr));
    }

    CHECK_EQ(gTrapHits, 0);
}
