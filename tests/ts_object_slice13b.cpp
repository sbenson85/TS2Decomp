// Differential tests for cTSObject Slice 13b (lane 261220z):
//   - cTSObject::FormatDataTableValue (0xb62d80)
//   - cTSObject::DumpDataTables       (0x527e70)
//   - cTSObject::DumpInteraction      (0x528170)
//   - cTSObject::DumpInventory        (0x528510)
//   - cTSObject::DumpInventories      (0x528370)
//   - cTSObject::DumpObjectDetails    (0x528740)
//   - cTSObject::DumpLotObjects       (0x527a30)
//   - cTSObject::DumpCurrentCheats    (0x527bf0)
//   - cTSObject::ShowErrorReport      (0x52a670, slot 342)
//
// All 9 functions are verified against the original image with zero unreplaced calls (original_calls: []).
// Stream helpers use a recording cIGZOStream verifying exact stream method, value, and interleaved virtual-call
// order. ShowErrorReport writes real cRZOFStream files to a sandbox temp directory on both sides and compares
// the written log files byte-for-byte alongside full call traces, sent messages, refcounts, reentrancy counter,
// and heap leak checks.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_string_fake.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZString.h"
#include "gz/cIGZWin.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/cIGZCOMStub.h"
#include "ifaces/cIGZFrameWorkStub.h"
#include "ifaces/cIGZMessageServer2Stub.h"
#include "ifaces/cIGZPersistResourceManagerStub.h"
#include "ifaces/cIGZPropertySetStringStub.h"
#include "ifaces/cIGZWinStub.h"
#include "ifaces/cITSAppCommonStub.h"
#include "ifaces/cITSDataTablesStub.h"
#include "ifaces/cITSGameStateControllerStub.h"
#include "ifaces/cITSGlobalsStub.h"
#include "ifaces/cITSInteractionStub.h"
#include "ifaces/cITSInventoryStub.h"
#include "ifaces/cITSInventoryTokenStub.h"
#include "ifaces/cITSNeighborManagerStub.h"
#include "ifaces/cITSNeighborStub.h"
#include "ifaces/cITSNeighborhoodInfoStub.h"
#include "ifaces/cITSNeighborhoodStub.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ifaces/cITSObjectSlotStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ifaces/cITSTreeStackStub.h"
#include "ifaces/cITSWinPictureDialogStub.h"
#include "ifaces/cTSObjectStub.h"
#include "ifaces/cTSSimulatorStub.h"
#include "ifaces/cTSTreeSimStub.h"
#include "ifaces/cTSTreeStackElemStub.h"
#include "rz/RZFileStreams.h"
#include "rz/RZMemory.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeStack.h"
#include "simantics/cTSInteraction.h"
#include "ts/DataTableValue.h"
#include "ts/cTSDataTables.h"
#include "ts/cITSDataTables.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSSimSystem.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"

#include <windows.h>

#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <list>
#include <new>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

namespace {

// ---- Trace logger (outside AllocationCounter via NotCounted) ----

std::vector<std::string> gTrace;

void Trace(const char *fmt, ...)
{
    difftest::NotCounted nc;
    char buf[2048];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    gTrace.emplace_back(buf);
}

[[noreturn]] void StubAbort(const char *iface, const char *slot)
{
    std::fprintf(stderr, "UNASKED STUB SLOT: %s::%s\n", iface, slot);
    std::abort();
}

bool CompareTraces(const std::vector<std::string> &orig, const std::vector<std::string> &ours, std::string &diff)
{
    if (orig == ours) return true;
    const size_t n = std::min(orig.size(), ours.size());
    for (size_t i = 0; i < n; ++i) {
        if (orig[i] != ours[i]) {
            char hdr[512];
            std::snprintf(hdr, sizeof(hdr), "first diff at line %zu (orig=%zu ours=%zu):\n  orig: %s\n  ours: %s", i,
                          orig.size(), ours.size(), orig[i].c_str(), ours[i].c_str());
            diff = hdr;
            return false;
        }
    }
    char hdr[160];
    std::snprintf(hdr, sizeof(hdr), "length diff (orig=%zu ours=%zu)", orig.size(), ours.size());
    diff = hdr;
    return false;
}

template <typename T> class SavedCell {
public:
    SavedCell(difftest::Context &ctx, uint32_t rva, T value) : mCell(ctx.image.At<T>(rva)), mSaved(*mCell)
    {
        *mCell = value;
    }
    ~SavedCell() { *mCell = mSaved; }
    SavedCell(const SavedCell &) = delete;
    SavedCell &operator=(const SavedCell &) = delete;

private:
    T *mCell;
    T mSaved;
};

// ---- Original CRT stdio & classic locale guards (matches tests/rz_file_streams.cpp) ----

constexpr uint32_t kStreamTableCell = 0x10dfcb4u;
constexpr uint32_t kInitializeStdio = 0x838d0du;
constexpr uint32_t kInitLocks = 0x821884u;
constexpr uint32_t kInitLocksCount = 0x104f49cu;
constexpr uint32_t kClassicLocale = 0x10df6ccu;
constexpr size_t kClassicLocaleSize = 8;

void PrepareOriginalStdio(difftest::Context &ctx)
{
    if (*ctx.image.At<int32_t>(kInitLocksCount) == -1) {
        uint32_t dummy = 0;
        ctx.Original<void *(__thiscall *)(void *)>(kInitLocks)(&dummy);
    }
    if (*ctx.image.At<void *>(kStreamTableCell) == nullptr) {
        ctx.Original<int(__cdecl *)()>(kInitializeStdio)();
    }
}

struct ClassicLocaleKept {
    uint8_t *object;
    uint8_t saved[kClassicLocaleSize];
    explicit ClassicLocaleKept(difftest::Context &ctx) : object(ctx.image.At<uint8_t>(kClassicLocale))
    {
        std::memcpy(saved, object, kClassicLocaleSize);
    }
    ~ClassicLocaleKept() { std::memcpy(object, saved, kClassicLocaleSize); }
};

// ---- Tracked GZ allocator service fake (0x10c95d4) ----

struct TrackedGzAllocator {
    void **vt = nullptr;
    std::unordered_map<void *, uint32_t> liveBlocks;
    uint32_t allocCount = 0;
    uint32_t freeCount = 0;
    bool wrongFree = false;
};

void *gGzAllocVt[8];
TrackedGzAllocator *gActiveGzAlloc = nullptr;

uint32_t __fastcall GzAllocAddRef(void *, void *) { return 1; }
uint32_t __fastcall GzAllocRelease(void *, void *) { return 0; }

void *__fastcall GzAllocAllocate(void *, void *, uint32_t bytes)
{
    difftest::NotCounted nc;
    void *const p = std::malloc(bytes ? bytes : 1u);
    if (gActiveGzAlloc) {
        gActiveGzAlloc->liveBlocks[p] = bytes;
        ++gActiveGzAlloc->allocCount;
    }
    return p;
}

void __fastcall GzAllocFree(void *, void *, void *mem)
{
    difftest::NotCounted nc;
    if (!mem) return;
    if (gActiveGzAlloc) {
        auto it = gActiveGzAlloc->liveBlocks.find(mem);
        if (it == gActiveGzAlloc->liveBlocks.end()) {
            gActiveGzAlloc->wrongFree = true;
            return;
        }
        gActiveGzAlloc->liveBlocks.erase(it);
        ++gActiveGzAlloc->freeCount;
    }
    std::free(mem);
}

void *__fastcall GzAllocReallocate(void *, void *, void *mem, uint32_t bytes)
{
    difftest::NotCounted nc;
    if (mem && gActiveGzAlloc) {
        auto it = gActiveGzAlloc->liveBlocks.find(mem);
        if (it == gActiveGzAlloc->liveBlocks.end()) {
            gActiveGzAlloc->wrongFree = true;
            return nullptr;
        }
        gActiveGzAlloc->liveBlocks.erase(it);
    }
    void *const p = std::realloc(mem, bytes ? bytes : 1u);
    if (gActiveGzAlloc && p) gActiveGzAlloc->liveBlocks[p] = bytes;
    return p;
}

struct ScopedGzAllocator {
    TrackedGzAllocator alloc;
    SavedCell<void *> cell;
    SavedCell<int32_t> guardCell;
    TrackedGzAllocator *prev;

    explicit ScopedGzAllocator(difftest::Context &ctx)
        : cell(ctx, 0x10c95d4u, &alloc), guardCell(ctx, 0x10c95d8u, static_cast<int32_t>(-2147483647 - 1)),
          prev(gActiveGzAlloc)
    {
        std::memset(gGzAllocVt, 0, sizeof(gGzAllocVt));
        gGzAllocVt[1] = reinterpret_cast<void *>(&GzAllocAddRef);
        gGzAllocVt[2] = reinterpret_cast<void *>(&GzAllocRelease);
        gGzAllocVt[3] = reinterpret_cast<void *>(&GzAllocAllocate);
        gGzAllocVt[4] = reinterpret_cast<void *>(&GzAllocFree);
        gGzAllocVt[5] = reinterpret_cast<void *>(&GzAllocReallocate);
        alloc.vt = gGzAllocVt;
        gActiveGzAlloc = &alloc;
    }
    ~ScopedGzAllocator() { gActiveGzAlloc = prev; }
};

// ---- Minimal string pool fake for DataTableValue::SetString / Clear (0x10faf64) ----

struct FakeStringPool {
    void **vt;
    static const char *__fastcall InternFn(void *, void *, const char *text) { return text; }
    static void __fastcall ReleaseFn(void *, void *, const char *) {}
};
struct FakeCommonSystem {
    void **vt;
    static FakeStringPool *__fastcall GetPoolFn(void *, void *);
};
void *gFakeStrPoolVt[12];
void *gFakeCommonVt[24];
FakeStringPool gFakeStrPool{gFakeStrPoolVt};
FakeCommonSystem gFakeCommon{gFakeCommonVt};
FakeStringPool *__fastcall FakeCommonSystem::GetPoolFn(void *, void *) { return &gFakeStrPool; }

struct ScopedStringPool {
    SavedCell<void *> commonCell;
    explicit ScopedStringPool(difftest::Context &ctx) : commonCell(ctx, 0x10faf64u, &gFakeCommon)
    {
        std::memset(gFakeStrPoolVt, 0, sizeof(gFakeStrPoolVt));
        gFakeStrPoolVt[6] = reinterpret_cast<void *>(&FakeStringPool::InternFn);
        gFakeStrPoolVt[7] = reinterpret_cast<void *>(&FakeStringPool::ReleaseFn);
        std::memset(gFakeCommonVt, 0, sizeof(gFakeCommonVt));
        gFakeCommonVt[20] = reinterpret_cast<void *>(&FakeCommonSystem::GetPoolFn);
    }
};

// ---- Tracked RZMemory stand-in (0x1be3b0 / 0x1be3a1) ----

std::unordered_map<void *, uint32_t> *gRzLive = nullptr;
bool gRzWrongFree = false;

void *__cdecl TrackedRzMalloc(uint32_t bytes)
{
    difftest::NotCounted nc;
    void *const p = std::malloc(bytes ? bytes : 1u);
    if (gRzLive) (*gRzLive)[p] = bytes;
    return p;
}

void __cdecl TrackedRzFree(void *p)
{
    difftest::NotCounted nc;
    if (!p) return;
    if (gRzLive) {
        auto it = gRzLive->find(p);
        if (it == gRzLive->end()) {
            gRzWrongFree = true;
            return;
        }
        gRzLive->erase(it);
    }
    std::free(p);
}

void *__cdecl CrtNew(size_t n) { return ::operator new(n); }
void __cdecl CrtDelete(void *p) { ::operator delete(p); }
void __cdecl CrtDeleteUnsized(void *p) { ::operator delete(p); }

// ---- Fake cRZVersion Win32 IAT environment ----

constexpr uint32_t kIatWsprintfA = 0xd9a5bcu;
constexpr uint32_t kIatGetFileVersionInfoA = 0xd9a5e8u;
constexpr uint32_t kIatVerQueryValueA = 0xd9a5ecu;
constexpr uint32_t kIatGetFileVersionInfoSizeA = 0xd9a5f0u;
constexpr uint32_t kModuleResolved = 0x10caeb5u;
constexpr uint32_t kModulePointer = 0x10caeb8u;
constexpr uint32_t kSystemCodePageCache = 0xff23a4u;

uint16_t gVerTranslation[2] = {0x0409, 0x04b0};
const char kFakeFileVersionText[] = "1.18.0.187-test";

DWORD WINAPI FakeVerSize(const char *, DWORD *handle)
{
    if (handle) *handle = 0;
    return 64;
}

BOOL WINAPI FakeVerInfo(const char *, DWORD, DWORD size, void *data)
{
    std::memset(data, 0x5a, size);
    return TRUE;
}

BOOL WINAPI FakeVerQuery(const void *, const char *subBlock, void **value, UINT *length)
{
    if (std::strcmp(subBlock, "\\VarFileInfo\\Translation") == 0) {
        *value = gVerTranslation;
        *length = sizeof(gVerTranslation);
        return TRUE;
    }
    *value = const_cast<char *>(kFakeFileVersionText);
    *length = static_cast<UINT>(sizeof(kFakeFileVersionText));
    return TRUE;
}

int __cdecl FakeWsprintfA(char *buf, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    int n = std::vsprintf(buf, fmt, args);
    va_end(args);
    return n;
}

DWORD WINAPI FakeGetModuleFileNameW(void *, wchar_t *buf, DWORD)
{
    static constexpr wchar_t kPath[] = L"C:\\Test\\Sims2EP9.exe";
    std::wcscpy(buf, kPath);
    return static_cast<DWORD>(std::wcslen(kPath));
}

struct ScopedVersionEnv {
    SavedCell<void *> wsprintfSlot;
    SavedCell<void *> verInfoSlot;
    SavedCell<void *> verQuerySlot;
    SavedCell<void *> verSizeSlot;
    SavedCell<uint8_t> modResolved;
    SavedCell<void *> modFn;
    SavedCell<int32_t> codePage;

    explicit ScopedVersionEnv(difftest::Context &ctx)
        : wsprintfSlot(ctx, kIatWsprintfA, reinterpret_cast<void *>(&FakeWsprintfA)),
          verInfoSlot(ctx, kIatGetFileVersionInfoA, reinterpret_cast<void *>(&FakeVerInfo)),
          verQuerySlot(ctx, kIatVerQueryValueA, reinterpret_cast<void *>(&FakeVerQuery)),
          verSizeSlot(ctx, kIatGetFileVersionInfoSizeA, reinterpret_cast<void *>(&FakeVerSize)),
          modResolved(ctx, kModuleResolved, 1),
          modFn(ctx, kModulePointer, reinterpret_cast<void *>(&FakeGetModuleFileNameW)),
          codePage(ctx, kSystemCodePageCache, 1252)
    {
    }
};

// ---- Fake COM Director for GZCOM() (0x1ae18d -> 0x14491b -> slot 12) ----

void *gFakeComDirectorVt[16];
void *gFakeComInstance = nullptr;

void *__fastcall FakeGetGZCOM(void *, void *) { return gFakeComInstance; }

int *ImageTlsBlock(difftest::Context &ctx)
{
    const uint32_t index = *ctx.image.At<uint32_t>(0x10df814u);
    const auto *tlsTable = reinterpret_cast<const uint8_t *>(static_cast<uintptr_t>(__readfsdword(0x2c)));
    int *block = nullptr;
    std::memcpy(&block, tlsTable + index * sizeof(void *), sizeof(block));
    return block;
}

struct ScopedComDirector {
    difftest::Context &ctx;
    void *savedVt;
    int savedGuard;
    int savedEpoch;
    void *prevCom;

    ScopedComDirector(difftest::Context &c, void *com) : ctx(c), prevCom(gFakeComInstance)
    {
        std::memset(gFakeComDirectorVt, 0, sizeof(gFakeComDirectorVt));
        gFakeComDirectorVt[12] = reinterpret_cast<void *>(&FakeGetGZCOM);
        gFakeComInstance = com;

        void **obj = ctx.image.At<void *>(0x10c9390u);
        savedVt = *obj;
        *obj = gFakeComDirectorVt;

        savedGuard = *ctx.image.At<int>(0x10c93f4u);
        *ctx.image.At<int>(0x10c93f4u) = 5;

        int *tls = ImageTlsBlock(ctx);
        savedEpoch = tls[1];
        tls[1] = 0x7fffffff;
    }

    ~ScopedComDirector()
    {
        *ctx.image.At<void *>(0x10c9390u) = savedVt;
        *ctx.image.At<int>(0x10c93f4u) = savedGuard;
        ImageTlsBlock(ctx)[1] = savedEpoch;
        gFakeComInstance = prevCom;
    }
};

// ---- Recording cIGZOStream fake ----

class FakeOStream : public cIGZOStream {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    uint32_t Flush() override { return 1; }
    uint32_t SetSint8(int8_t v) override { Trace("OS.i8(%d)", static_cast<int>(v)); return 1; }
    uint32_t SetUint8(uint8_t v) override { Trace("OS.u8(%u)", static_cast<unsigned>(v)); return 1; }
    uint32_t SetSint16(int16_t v) override { Trace("OS.i16(%d)", static_cast<int>(v)); return 1; }
    uint32_t SetUint16(uint16_t v) override { Trace("OS.u16(%u)", static_cast<unsigned>(v)); return 1; }
    uint32_t SetSint32(int32_t v) override { Trace("OS.i32(%d)", v); return 1; }
    uint32_t SetUint32(uint32_t v) override { Trace("OS.u32(%u)", v); return 1; }
    uint32_t SetSint64(int64_t) override { return 1; }
    uint32_t SetUint64(uint64_t) override { return 1; }
    uint32_t SetFloat32(float v) override
    {
        uint32_t bits = 0;
        std::memcpy(&bits, &v, sizeof(bits));
        Trace("OS.f32(%.6g,0x%08x)", static_cast<double>(v), bits);
        return 1;
    }
    uint32_t SetFloat64(double) override { return 1; }
    uint8_t SetRZCharStr(const char *s) override
    {
        Trace("OS.cstr(%s)", s ? s : "<null>");
        return 1;
    }
    uint32_t SetGZStr(const cIGZString *s) override
    {
        Trace("OS.gzstr(%s)", s ? s->ToChar() : "<null>");
        return 1;
    }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return 1; }
    uint32_t SetVoid(const void *, uint32_t) override { return 1; }
    uint32_t GetError() override { return 0; }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return true; }
    bool Reset() override { return true; }

    uint32_t mRefs = 1;
};

// ---- Helper to install tsfake::ManagerFixture returning deterministic key text ----

struct ScopedTSStringFake {
    tsfake::ManagerFixture fixture;
    explicit ScopedTSStringFake(difftest::Context &ctx) : fixture(ctx)
    {
        tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) -> bool {
            char buf[128];
            std::snprintf(buf, sizeof(buf), "RES(t=%08x,g=%08x,i=%08x,f=%d,r=%u,iid=%08x)", ask.type, ask.group,
                          ask.instance, ask.loadFlags, ask.reserved, ask.interfaceId);
            text = buf;
            return true;
        };
        fixture.InstallManagerOnly();
    }
};

// ---- Fake DataTables ----

class FakeDataTables : public cTSDataTables {
public:
    struct TableEntry {
        int32_t id = 0;
        std::string name;
        DataTableMap *map = nullptr;
    };

    void GetTableIds(TableIds *out) override
    {
        Trace("DT.GetTableIds");
        out->clear();
        for (const auto &t : mTables) out->push_back(t.id);
    }
    bool GetName(int32_t id, cIGZString *out) override
    {
        Trace("DT.GetName(%d)", id);
        for (const auto &t : mTables) {
            if (t.id == id) {
                out->FromChar(t.name.c_str());
                return true;
            }
        }
        return false;
    }
    const Entries *GetEntries(int32_t id) override
    {
        Trace("DT.GetEntries(%d)", id);
        for (const auto &t : mTables) {
            if (t.id == id) return reinterpret_cast<const Entries *>(t.map);
        }
        return nullptr;
    }

    std::vector<TableEntry> mTables;
};

// ---- Fake Interaction ----

class FakeNameString : public cRZString {
public:
    explicit FakeNameString(const char *s) : cRZString(s) {}
    uint32_t Strlen() const override
    {
        Trace("InterName.Strlen");
        return cRZString::Strlen();
    }
    const char *Data() const override
    {
        Trace("InterName.Data");
        return cRZString::Data();
    }
};

class FakeInteraction : public cTSInteraction {
public:
    explicit FakeInteraction(const char *name) : mFakeName(name) {}

    cIGZString *GetName() override
    {
        Trace("Inter.GetName");
        return &mFakeName;
    }
    int16_t GetActionTreeId() override
    {
        Trace("Inter.GetActionTreeId");
        return mTreeId;
    }
    int32_t GetInteractionIndex() override
    {
        Trace("Inter.GetIndex");
        return mIndex;
    }
    int16_t GetExtraObjectId() override
    {
        Trace("Inter.GetExtraObj");
        return mExtraObjId;
    }
    int16_t GetGroupObjectId() override
    {
        Trace("Inter.GetGroupObj");
        return mGroupObjId;
    }
    void GetParameters(uint32_t *outA, uint32_t *outB) override
    {
        Trace("Inter.GetParams");
        *outA = mIconGuid;
        *outB = mIconTableIndex;
    }

    FakeNameString mFakeName;
    int32_t mIndex = 0;
    int16_t mTreeId = 0;
    int16_t mExtraObjId = 0;
    int16_t mGroupObjId = 0;
    uint32_t mIconGuid = 0;
    uint32_t mIconTableIndex = 0;
};

// ---- Fake Inventory & Token ----

class FakeToken : public ifaces::cITSInventoryTokenStub<FakeToken> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }
    void vf1_cITSInventoryToken() override { ++mRefs; }
    void vf2_cITSInventoryToken() override { --mRefs; }

    uint32_t GetGuid() override
    {
        Trace("Tok.Guid");
        return mGuid;
    }
    uint16_t GetFlags() override
    {
        Trace("Tok.Flags");
        return static_cast<uint16_t>(mFlags);
    }
    int32_t GetPropertyCount() override
    {
        Trace("Tok.PropCount");
        return mPropCountOverride >= 0 ? mPropCountOverride : static_cast<int32_t>(mProps.size());
    }
    uint16_t GetProperty(int32_t idx) override
    {
        Trace("Tok.Prop(%d)", idx);
        return mProps[static_cast<size_t>(idx)];
    }

    uint32_t mGuid = 0;
    uint32_t mFlags = 0;
    int32_t mPropCountOverride = -1;
    std::vector<uint16_t> mProps;
    uint32_t mRefs = 10;
};

class FakeInventory : public cITSInventory {
public:
    bool QueryInterface(uint32_t, void **) override { StubAbort("cITSInventory", "QI"); }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    bool Write(ifaces::cIGZOStream *) override { StubAbort("cITSInventory", "Write"); }
    bool Read(ifaces::cIGZIStream *) override { StubAbort("cITSInventory", "Read"); }
    uint32_t GetGZCLSID() override { StubAbort("cITSInventory", "GetGZCLSID"); }
    void SetOwner(uint16_t, uint16_t) override { StubAbort("cITSInventory", "SetOwner"); }
    uint16_t GetOwnerKind() override { StubAbort("cITSInventory", "GetOwnerKind"); }
    uint16_t GetOwnerId() override { StubAbort("cITSInventory", "GetOwnerId"); }
    void ClearTokens(bool) override { StubAbort("cITSInventory", "ClearTokens"); }
    void ClearEntries() override { StubAbort("cITSInventory", "ClearEntries"); }
    void SetTokensDirty(bool) override { StubAbort("cITSInventory", "SetTokensDirty"); }
    void SetDirty(bool) override { StubAbort("cITSInventory", "SetDirty"); }
    bool AreTokensDirty() override { StubAbort("cITSInventory", "AreTokensDirty"); }
    bool IsDirty() override { StubAbort("cITSInventory", "IsDirty"); }
    int16_t AddToken(cITSInventoryToken *) override { StubAbort("cITSInventory", "AddToken"); }
    int32_t CreateToken(uint32_t, uint16_t, int16_t) override { StubAbort("cITSInventory", "CreateToken"); }
    bool RemoveTokensWithGuid(uint32_t) override { StubAbort("cITSInventory", "RemoveTokensWithGuid"); }
    bool RemoveTokens(uint32_t, int16_t, int16_t, int16_t) override { StubAbort("cITSInventory", "RemoveTokens"); }
    bool PurgeMarkedTokens() override { StubAbort("cITSInventory", "PurgeMarkedTokens"); }
    bool RemoveTokenAt(int16_t) override { StubAbort("cITSInventory", "RemoveTokenAt"); }
    Iterator TokenAt(int16_t) override { StubAbort("cITSInventory", "TokenAt"); }
    bool MoveTokenUp(int16_t) override { StubAbort("cITSInventory", "MoveTokenUp"); }
    bool MoveTokenDown(int16_t) override { StubAbort("cITSInventory", "MoveTokenDown"); }
    Iterator FindTokenByFlags(int16_t, uint16_t, uint16_t, bool, int16_t) override { StubAbort("cITSInventory", "FindTokenByFlags"); }
    Iterator FindToken(uint32_t, int16_t, uint16_t, uint16_t, bool, int16_t) override { StubAbort("cITSInventory", "FindToken"); }
    cITSInventoryToken *FindTokenIf(cITSInventoryTokenFilter *) override { StubAbort("cITSInventory", "FindTokenIf"); }
    cITSInventoryToken *GetTokenAt(int16_t) override { StubAbort("cITSInventory", "GetTokenAt"); }
    Iterator TokensBegin() override
    {
        Trace("Inv.TokensBegin");
        return mFakeTokens.begin();
    }
    Iterator TokensEnd() override
    {
        Trace("Inv.TokensEnd");
        return mFakeTokens.end();
    }
    int32_t CountTokens(uint16_t, uint16_t, int16_t) override { StubAbort("cITSInventory", "CountTokens"); }
    int32_t TokenCount() override { StubAbort("cITSInventory", "TokenCount"); }
    bool AddEntry(cITSInventoryToken *) override { StubAbort("cITSInventory", "AddEntry"); }
    bool AddEntryCount(uint32_t, uint16_t, uint16_t, int16_t) override { StubAbort("cITSInventory", "AddEntryCount"); }
    bool RemoveEntryCount(uint32_t, uint16_t, int16_t) override { StubAbort("cITSInventory", "RemoveEntryCount"); }
    bool RemoveEntry(uint32_t, uint16_t) override { StubAbort("cITSInventory", "RemoveEntry"); }
    bool RemoveEntryAt(int16_t) override { StubAbort("cITSInventory", "RemoveEntryAt"); }
    Iterator FindEntry(uint32_t, uint16_t) override { StubAbort("cITSInventory", "FindEntry"); }
    Iterator FindEntryByKey(int32_t, int16_t) override { StubAbort("cITSInventory", "FindEntryByKey"); }
    Iterator EntryAt(int16_t) override { StubAbort("cITSInventory", "EntryAt"); }
    bool MoveEntryUp(int16_t) override { StubAbort("cITSInventory", "MoveEntryUp"); }
    bool MoveEntryDown(int16_t) override { StubAbort("cITSInventory", "MoveEntryDown"); }
    Iterator EntriesBegin() override
    {
        Trace("Inv.EntriesBegin");
        return mFakeEntries.begin();
    }
    Iterator EntriesEnd() override
    {
        Trace("Inv.EntriesEnd");
        return mFakeEntries.end();
    }
    int32_t EntryCount() override { StubAbort("cITSInventory", "EntryCount"); }
    void SetOwnerGroup(uint32_t) override { StubAbort("cITSInventory", "SetOwnerGroup"); }
    uint32_t GetOwnerGroup() override { StubAbort("cITSInventory", "GetOwnerGroup"); }
    void ValidateTokens(KnownResourceIds *, int32_t *, int32_t *, int32_t *) override { StubAbort("cITSInventory", "ValidateTokens"); }
    bool TransferToken(cITSInventory *, int16_t, bool, bool) override { StubAbort("cITSInventory", "TransferToken"); }
    bool MergeEntryFrom(cITSInventory *, int16_t) override { StubAbort("cITSInventory", "MergeEntryFrom"); }

    InventoryTokenList mFakeEntries;
    InventoryTokenList mFakeTokens;
    uint32_t mRefs = 10;
};

// ---- Fake FileRef, ObjectSelector, ObjectSlot, Neighbor, NeighborManager ----

struct FakeFileRef {
    void **vt;
    uint32_t mGroup = 0;
    FakeFileRef() { vt = sVt; }
    static uint32_t __fastcall GetGroupFn(FakeFileRef *self, void *)
    {
        Trace("FileRef.GetGroup");
        return self->mGroup;
    }
    static void *sVt[32];
    static void InitVt()
    {
        std::memset(sVt, 0, sizeof(sVt));
        sVt[11] = reinterpret_cast<void *>(&GetGroupFn);
    }
};
void *FakeFileRef::sVt[32];

class FakeObjectSelector : public ifaces::cITSObjectSelectorStub<FakeObjectSelector> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    uint32_t GetNameText() override
    {
        Trace("Sel.GetNameText");
        return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mNameText.c_str()));
    }
    void *GetFileRef() override
    {
        Trace("Sel.GetFileRef");
        return mFileRef;
    }

    void *mFileRef = nullptr;
    std::string mNameText = "SelectorObj";
};

class FakeObjectSlot : public ifaces::cITSObjectSlotStub<FakeObjectSlot> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    int16_t GetOccupantId() override
    {
        Trace("Slot.GetOccupantId");
        return mOccupantId;
    }

    int16_t mOccupantId = 0;
};

class FakeNeighbor : public ifaces::cITSNeighborStub<FakeNeighbor> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    ifaces::cITSDataTables *GetDataTables(uint8_t create) override
    {
        Trace("Nbr.GetRecord(%u)", static_cast<unsigned>(create));
        return reinterpret_cast<ifaces::cITSDataTables *>(mRecord);
    }

    void *mRecord = nullptr;
};

void *gLastDumpTreeStackStream = nullptr;

struct FakeNeighborManager {
    void **vt;
    void *mNeighbor = nullptr;
    FakeNeighborManager() { vt = sVt; }

    static void __fastcall IgnoreRequestFn(FakeNeighborManager *, void *, cIGZOStream *arg)
    {
        Trace("NbrMgr.IgnoreRequest(sameStream=%d,nz=%d)",
              arg == gLastDumpTreeStackStream ? 1 : 0, arg != nullptr ? 1 : 0);
    }
    static void *__fastcall GetNeighborFn(FakeNeighborManager *self, void *, int32_t id, uint8_t includeAll)
    {
        Trace("NbrMgr.GetNeighbor(%d,%u)", id, static_cast<unsigned>(includeAll));
        return self->mNeighbor;
    }

    static void *sVt[36];
    static void InitVt()
    {
        std::memset(sVt, 0, sizeof(sVt));
        sVt[13] = reinterpret_cast<void *>(&IgnoreRequestFn);
        sVt[16] = reinterpret_cast<void *>(&GetNeighborFn);
    }
};
void *FakeNeighborManager::sVt[36];

class FakeNeighborhood : public ifaces::cITSNeighborhoodStub<FakeNeighborhood> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    ifaces::cITSInventory *GetStateHelper() override
    {
        Trace("Nbhd.GetGlobalInv");
        return reinterpret_cast<ifaces::cITSInventory *>(mGlobalInv);
    }
    ifaces::cITSInventory *GetLotInventory(int32_t lotId) override
    {
        Trace("Nbhd.GetLotInv(%d)", lotId);
        return reinterpret_cast<ifaces::cITSInventory *>(mLotInv);
    }
    ifaces::cITSInventory *GetFamilyInventory(uint32_t famId) override
    {
        Trace("Nbhd.GetFamilyInv(%u)", famId);
        return reinterpret_cast<ifaces::cITSInventory *>(mFamilyInv);
    }
    ifaces::cITSInventory *GetSimInventory(uint32_t simId) override
    {
        Trace("Nbhd.GetSimInv(%u)", simId);
        return reinterpret_cast<ifaces::cITSInventory *>(mSimInv);
    }

    cITSInventory *mGlobalInv = nullptr;
    cITSInventory *mLotInv = nullptr;
    cITSInventory *mFamilyInv = nullptr;
    cITSInventory *mSimInv = nullptr;
};

class FakeNeighborhoodInfo : public ifaces::cITSNeighborhoodInfoStub<FakeNeighborhoodInfo> {
public:
    explicit FakeNeighborhoodInfo(const char *prefix) : mPrefix(prefix) {}
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    void *GetFilePrefix() override
    {
        Trace("NbhdInfo.GetFilePrefix");
        return &mPrefix;
    }

    cRZString mPrefix;
};

class FakeSimulator : public ifaces::cTSSimulatorStub<FakeSimulator> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }
    void vf1_cTSSimulator() override
    {
        Trace("Sim.AddRef");
        ++mRefs;
    }
    void vf2_cTSSimulator() override
    {
        Trace("Sim.Release");
        --mRefs;
    }
    int16_t GetGlobal(int32_t idx) override
    {
        Trace("Sim.GetGlobal(%d)", idx);
        const size_t u = static_cast<size_t>(idx);
        return static_cast<int16_t>(u < mGlobals.size() ? mGlobals[u] : (idx * 7 - 15));
    }
    int32_t GetSimulationTicks() override
    {
        Trace("Sim.GetTicks");
        return mTicks;
    }

    uint32_t mRefs = 10;
    int32_t mTicks = 12345;
    std::vector<int16_t> mGlobals;
};

class FakeObjectTable : public ifaces::GscObjectTableStub<FakeObjectTable> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    void *FindObject(int32_t id) override
    {
        Trace("ObjTbl.FindObject(%d)", id);
        return (mStackObj && id == mStackObjId) ? mStackObj : nullptr;
    }
    void *GetObjectList() override
    {
        Trace("ObjTbl.GetObjectList");
        return &mObjects;
    }
    void DeleteObject(uint32_t id) override
    {
        Trace("ObjTbl.DeleteObject(%u)", id);
    }
    void TryQueuedActionsWith(ifaces::cTSObject *obj) override
    {
        Trace("ObjTbl.TryQueuedActionsWith(same=%d)", obj == mExpectedObj ? 1 : 0);
    }

    std::list<ifaces::cTSObject *> mObjects;
    void *mStackObj = nullptr;
    int16_t mStackObjId = 0;
    void *mExpectedObj = nullptr;
};

class FakeGlobals : public ifaces::cITSGlobalsStub<FakeGlobals> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    void *GetSimulator() override
    {
        Trace("Globals.GetSimulator");
        return mSimulator;
    }
    ifaces::cITSNeighborhood *GetNeighborhood() override
    {
        Trace("Globals.GetNeighborhood");
        return mNeighborhood;
    }
    ifaces::cITSNeighborManager *GetNeighborManager() override
    {
        Trace("Globals.GetNeighborManager");
        return reinterpret_cast<ifaces::cITSNeighborManager *>(mNeighborMgr);
    }
    ifaces::GscObjectTable *GetObjectTable() override
    {
        Trace("Globals.GetObjectTable");
        return mObjectTable;
    }

    void *mSimulator = nullptr;
    ifaces::cITSNeighborhood *mNeighborhood = nullptr;
    void *mNeighborMgr = nullptr;
    ifaces::GscObjectTable *mObjectTable = nullptr;
};

class FakeGameStateController : public ifaces::cITSGameStateControllerStub<FakeGameStateController> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    ifaces::cITSNeighborhoodInfo *GetNeighborhoodInfo() override
    {
        Trace("GSC.GetNeighborhoodInfo");
        return reinterpret_cast<ifaces::cITSNeighborhoodInfo *>(mNbhdInfo);
    }

    void *mNbhdInfo = nullptr;
};

// ---- Fake Person ----

class FakePerson : public ifaces::cITSPersonStub<FakePerson> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }
    uint32_t AddRef() override
    {
        Trace("Person.AddRef");
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Trace("Person.Release");
        return --mRefs;
    }

    uint16_t GetPersonData(uint32_t idx, uint32_t flag) override
    {
        Trace("Person.GetData(%u,%u)", idx, flag);
        if (idx == 0x1fu) return mNeighborId;
        if (idx == 0x3du) return mFamilyId;
        return static_cast<uint16_t>(idx * 5 - 300);
    }
    float GetMotive(uint32_t idx) override
    {
        Trace("Person.GetMotive(%u)", idx);
        return static_cast<float>(static_cast<int32_t>(idx) * 12.5f - 100.0f);
    }
    ifaces::cTSInteraction *GetCurrentInteraction() override
    {
        Trace("Person.GetCurrentInter");
        return reinterpret_cast<ifaces::cTSInteraction *>(mCurrentInter);
    }
    ifaces::cTSInteraction *GetSelectedInteraction() override
    {
        Trace("Person.GetSelectedInter");
        return reinterpret_cast<ifaces::cTSInteraction *>(mNestedInter);
    }
    int16_t GetActionQueueCount() override
    {
        Trace("Person.GetActionQueueCount");
        return static_cast<int16_t>(mActionQueue.size());
    }
    ifaces::cTSInteraction *GetActionAt(uint32_t idx) override
    {
        Trace("Person.GetActionAt(%u)", idx);
        return reinterpret_cast<ifaces::cTSInteraction *>(mActionQueue[idx]);
    }
    int16_t GetPendingCount() override
    {
        Trace("Person.GetPendingCount");
        return static_cast<int16_t>(mPendingQueue.size());
    }
    ifaces::cTSInteraction *GetPendingAt(uint32_t idx) override
    {
        Trace("Person.GetPendingAt(%u)", idx);
        return reinterpret_cast<ifaces::cTSInteraction *>(mPendingQueue[idx]);
    }

    uint32_t mRefs = 10;
    uint16_t mNeighborId = 7;
    uint16_t mFamilyId = 3;
    void *mCurrentInter = nullptr;
    void *mNestedInter = nullptr;
    std::vector<void *> mPendingQueue;
    std::vector<void *> mActionQueue;
};

// ---- Fake TreeStackElem, TreeStack, TreeSim, and FakeTSObject ----

class FakeTreeStackElem : public ifaces::cTSTreeStackElemStub<FakeTreeStackElem> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    uint16_t GetStackObjectId() override
    {
        Trace("Frame.GetStackObjId");
        return mStackObjId;
    }

    uint16_t mStackObjId = 0;
};

class FakeTreeStack : public cITSTreeStack {
public:
    bool QueryInterface(uint32_t, void **) override { StubAbort("cITSTreeStack", "QI"); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Reset(uint32_t) override { StubAbort("cITSTreeStack", "Reset"); }
    uint8_t NewFrame(uint32_t, void **) override { StubAbort("cITSTreeStack", "NewFrame"); }
    void Push(cTSTreeStackElem *, uint32_t, void *) override { StubAbort("cITSTreeStack", "Push"); }
    void Pop(uint32_t, void *) override { StubAbort("cITSTreeStack", "Pop"); }
    void Clear() override { StubAbort("cITSTreeStack", "Clear"); }
    int32_t Count() override
    {
        Trace("Stack.Count");
        return mCount;
    }
    cTSTreeStackElem *GetAt(int32_t idx) override
    {
        Trace("Stack.GetAt(%d)", idx);
        return reinterpret_cast<cTSTreeStackElem *>(mTopFrame);
    }
    const cTSTreeStackElem *GetAt(int32_t) const override { StubAbort("cITSTreeStack", "GetAtConst"); }
    cITSTreeStack *AsTreeStack() override { return this; }
    const cITSTreeStack *AsTreeStack() const override { return this; }
    void ClearAll() override { StubAbort("cITSTreeStack", "ClearAll"); }
    uint8_t Write(void *, void *) override { StubAbort("cITSTreeStack", "Write"); }
    uint8_t Read(void *, void *, uint32_t) override { StubAbort("cITSTreeStack", "Read"); }

    int32_t mCount = 3;
    void *mTopFrame = nullptr;
};

class FakeTreeSim : public cITSTreeSim {
public:
    bool QueryInterface(uint32_t, void **) override { StubAbort("cITSTreeSim", "QI"); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cITSTreeStack *GetStack() override
    {
        Trace("TreeSim.GetStack");
        return static_cast<cITSTreeStack *>(mStack);
    }
    const cITSTreeStack *GetStack() const override { StubAbort("cITSTreeSim", "GetStackConst"); }
    uint8_t NewFrame(uint32_t, void **) override { StubAbort("cITSTreeSim", "NewFrame"); }
    int32_t RunNode(cTSTreeStackElem *, ifaces::cTSBehaviorNode *) override { StubAbort("cITSTreeSim", "RunNode"); }
    uint16_t ReadOperand(uint32_t, uint32_t, void *, void *, void *, uint32_t, uint32_t) override { StubAbort("cITSTreeSim", "ReadOperand"); }
    uint32_t HandleError(uint32_t) override { StubAbort("cITSTreeSim", "HandleError"); }
    void OnFramePopped() override { StubAbort("cITSTreeSim", "OnFramePopped"); }
    void GetPosition(uint16_t *, uint16_t *) override { StubAbort("cITSTreeSim", "GetPosition"); }
    uint32_t StartTree(ifaces::TreeOwner *, uint32_t, uint32_t) override { StubAbort("cITSTreeSim", "StartTree"); }
    uint8_t PushTree(ifaces::TreeOwner *, uint16_t *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t) override { StubAbort("cITSTreeSim", "PushTree"); }
    uint32_t DoNodeAction(cTSTreeStackElem *, uint32_t) override { StubAbort("cITSTreeSim", "DoNodeAction"); }
    uint32_t ResumeFrame(cTSTreeStackElem *, ifaces::cTSBehaviorNode *) override { StubAbort("cITSTreeSim", "ResumeFrame"); }
    uint8_t CallTree(ifaces::TreeOwner *, uint32_t, uint32_t, uint32_t, uint32_t, uint16_t *, uint32_t, uint32_t) override { StubAbort("cITSTreeSim", "CallTree"); }
    void PrepareStack(uint32_t, uint16_t *) override { StubAbort("cITSTreeSim", "PrepareStack"); }
    uint16_t GetErrorCode() override { StubAbort("cITSTreeSim", "GetErrorCode"); }
    void ClearErrorCode() override
    {
        Trace("TreeSim.ClearErrorCode");
    }
    cTSTreeStackElem *FindOwnerBaseFrame() override { StubAbort("cITSTreeSim", "FindOwnerBaseFrame"); }
    cTSTreeStackElem *GetTopFrame() override { StubAbort("cITSTreeSim", "GetTopFrame"); }
    cTSTreeStackElem *FindLastRealFrame() override { StubAbort("cITSTreeSim", "FindLastRealFrame"); }
    cTSTreeStackElem *GetFrameAt(int32_t) override { StubAbort("cITSTreeSim", "GetFrameAt"); }
    int32_t GetFrameCount() override { StubAbort("cITSTreeSim", "GetFrameCount"); }
    uint32_t GetCurrentOpcode() override { StubAbort("cITSTreeSim", "GetCurrentOpcode"); }
    uint32_t GetStepCount() override { StubAbort("cITSTreeSim", "GetStepCount"); }
    uint32_t GetResult() override { StubAbort("cITSTreeSim", "GetResult"); }
    void ClearResult() override { StubAbort("cITSTreeSim", "ClearResult"); }
    uint8_t ReturnedTrue() override { StubAbort("cITSTreeSim", "ReturnedTrue"); }
    uint8_t GetLastBranch() override { StubAbort("cITSTreeSim", "GetLastBranch"); }
    int32_t GetStepLimit() override { StubAbort("cITSTreeSim", "GetStepLimit"); }
    void SetStepLimit(int32_t) override { StubAbort("cITSTreeSim", "SetStepLimit"); }
    void ClearReplayCache(uint32_t) override { StubAbort("cITSTreeSim", "ClearReplayCache"); }
    uint8_t GetRunFlag() override { StubAbort("cITSTreeSim", "GetRunFlag"); }
    cITSTreeSim *AsTreeSim() override { return this; }
    const cITSTreeSim *AsTreeSim() const override { return this; }
    uint8_t RunToCompletion(uint32_t, uint32_t, uint32_t) override { StubAbort("cITSTreeSim", "RunToCompletion"); }
    void Detach() override { StubAbort("cITSTreeSim", "Detach"); }

    // Pad from +0x04 to +0x3c so fields sit at exact cTSTreeSim offsets (+0x3c, +0x40, +0x44):
    uint8_t mPad[0x38] = {};
    void *mContext = nullptr;      // +0x3c (object +0x40)
    void *mDebugService = nullptr; // +0x40 (object +0x44)
    void *mServiceC = nullptr;     // +0x44 (object +0x48)

    void *mStack = nullptr;
};
static_assert(offsetof(FakeTreeSim, mContext) == offsetof(cTSTreeSim, mContext), "FakeTreeSim::mContext offset");
static_assert(offsetof(FakeTreeSim, mDebugService) == offsetof(cTSTreeSim, mDebugService), "FakeTreeSim::mDebugService");
static_assert(offsetof(FakeTreeSim, mServiceC) == offsetof(cTSTreeSim, mServiceC), "FakeTreeSim::mServiceC");

class FakeTSObject : public ifaces::cTSObjectStub<FakeTSObject> {
public:
    // Must be first member so it lives at offset +0x04, matching cTSObject::mTreeSim!
    FakeTreeSim mTreeSim;

    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    uint8_t QueryInterface(uint32_t iid, void **out) override
    {
        Trace("Obj.QI(0x%08x)", iid);
        if (iid == 0x5a69d3d5u && mPerson != nullptr) {
            mPerson->AddRef();
            *out = mPerson;
            return 1;
        }
        return 0;
    }
    uint32_t AddRef() override
    {
        Trace("Obj.AddRef");
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Trace("Obj.Release");
        return --mRefs;
    }

    uint16_t GetObjectId() override
    {
        Trace("Obj.GetObjectId");
        return mObjectId;
    }
    uint16_t GetAttribute(uint32_t idx) override
    {
        Trace("Obj.GetAttr(%u)", idx);
        return static_cast<uint16_t>(idx * 13 - 200);
    }
    int16_t GetOwnerWordCount() override
    {
        Trace("Obj.GetOwnerWordCount");
        return static_cast<int16_t>(mOwnerWords.size());
    }
    int16_t GetOwnerWord(uint32_t idx) override
    {
        Trace("Obj.GetOwnerWord(%u)", idx);
        return mOwnerWords[idx];
    }
    int16_t GetOwner2WordCount() override
    {
        Trace("Obj.GetOwner2WordCount");
        return static_cast<int16_t>(mOwner2Words.size());
    }
    int16_t GetOwner2Word(uint32_t idx) override
    {
        Trace("Obj.GetOwner2Word(%u)", idx);
        return mOwner2Words[idx];
    }
    int16_t GetArgument(uint32_t idx) override
    {
        Trace("Obj.GetTemp(%u)", idx);
        return static_cast<int16_t>(idx * 111 - 333);
    }
    uint8_t TestFlags(uint32_t mask) override
    {
        Trace("Obj.TestFlags(0x%x)", mask);
        return (mFlags & mask) != 0 ? 1u : 0u;
    }
    uint8_t TestSecondaryFlags(uint32_t mask) override
    {
        Trace("Obj.TestSecFlags(0x%x)", mask);
        return (mSecondaryFlags & mask) != 0 ? 1u : 0u;
    }
    ifaces::TokenObjectInfo *GetObjectInfo() override
    {
        Trace("Obj.GetObjectInfo");
        return reinterpret_cast<ifaces::TokenObjectInfo *>(mObjectInfo);
    }
    void *GetSourceFileRef() override
    {
        Trace("Obj.GetSourceFileRef");
        return mSourceFileRef;
    }
    ifaces::ObjectModule *GetObjectModule() override
    {
        Trace("Obj.GetObjectModule");
        return reinterpret_cast<ifaces::ObjectModule *>(mObjectModule);
    }
    const char *GetName() override
    {
        Trace("Obj.GetName");
        return mName.c_str();
    }
    uint16_t GetOwnerId() override
    {
        Trace("Obj.GetOwnerId");
        return mOwnerId;
    }
    int32_t ObjectKind() override
    {
        Trace("Obj.ObjectKind");
        return static_cast<int32_t>(mObjectKind);
    }
    ifaces::cTSObject *GetLinkedObject() override
    {
        Trace("Obj.GetLinkedObj");
        return reinterpret_cast<ifaces::cTSObject *>(mLinkedObject);
    }
    int16_t GetContainerId() override
    {
        Trace("Obj.GetContainerId");
        return static_cast<int16_t>(mContainerId);
    }
    int16_t GetContainerSlot() override
    {
        Trace("Obj.GetContainerSlot");
        return mContainerSlot;
    }
    uint32_t GetSlotCount() override
    {
        Trace("Obj.GetSlotCount");
        return static_cast<uint32_t>(mSlots.size());
    }
    void *GetSlot(int32_t idx) override
    {
        Trace("Obj.GetSlot(%d)", idx);
        return mSlots[static_cast<size_t>(idx)];
    }
    void TryStartQueuedAction(void *a, uint32_t b) override
    {
        Trace("Obj.TryStartQueuedAction(null=%d,b=%u)", a == nullptr ? 1 : 0, b);
    }
    void *GetDataTables() override
    {
        Trace("Obj.GetDataTables");
        return mDataTables;
    }
    int32_t GetCinematicTargetCount() override
    {
        Trace("Obj.GetArrayCount");
        return mArrayCountOverride >= 0 ? mArrayCountOverride : static_cast<int32_t>(mArrays.size());
    }
    int16_t GetObjectArraySize(int16_t idx) override
    {
        Trace("Obj.GetArraySize(%d)", static_cast<int>(idx));
        return static_cast<int16_t>(mArrays[static_cast<size_t>(idx)].size());
    }
    int16_t GetObjectArrayElement(int16_t arr, int16_t idx) override
    {
        Trace("Obj.GetArrayElem(%d,%d)", static_cast<int>(arr), static_cast<int>(idx));
        return mArrays[static_cast<size_t>(arr)][static_cast<size_t>(idx)];
    }
    void UnidentifiedSlot335() override
    {
        Trace("Obj.Slot335");
    }
    void GetTreeErrorText(void *outRaw) override
    {
        Trace("Obj.GetTreeErrorText");
        static_cast<cIGZString *>(outRaw)->FromChar(mErrorText.c_str());
    }
    void DumpTreeStack(void *streamRaw) override
    {
        Trace("Obj.DumpTreeStack");
        gLastDumpTreeStackStream = streamRaw;
        static_cast<cIGZOStream *>(streamRaw)->SetRZCharStr("FakeTreeStackDump\n");
    }

    uint32_t mRefs = 10;
    uint16_t mObjectId = 42;
    uint32_t mObjectKind = 0;
    uint32_t mFlags = 0;
    uint32_t mSecondaryFlags = 0;
    uint16_t mOwnerId = 5;
    uint16_t mContainerId = 0;
    int16_t mContainerSlot = -1;
    void *mLinkedObject = nullptr;
    void *mObjectInfo = nullptr;
    void *mSourceFileRef = nullptr;
    void *mObjectModule = nullptr;
    void *mDataTables = nullptr;
    FakePerson *mPerson = nullptr;
    std::string mName = "TestObject";
    std::string mErrorText = "Bad gosub tree number.";
    std::vector<int16_t> mOwnerWords;
    std::vector<int16_t> mOwner2Words;
    std::vector<void *> mSlots;
    int32_t mArrayCountOverride = -1;
    std::vector<std::vector<int16_t>> mArrays;
};
static_assert(offsetof(FakeTSObject, mTreeSim) == 4, "FakeTSObject::mTreeSim offset");

// ---- Fake PropertySetString, Framework, CmdLine, AppCommon, MessageServer, COM, Win, Dialog, Toolbar, SimSystem ----

class FakePropertySet : public ifaces::cIGZPropertySetStringStub<FakePropertySet> {
public:
    struct Item {
        std::string key;
        cIGZAny *val = nullptr;
    };

    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }

    bool GetFirst(void *keyRaw, void **valOut) override
    {
        Trace("PropSet.GetFirst");
        mCursor = 0;
        if (mItems.empty()) return false;
        *static_cast<GZServiceString *>(keyRaw) = mItems[0].key.c_str();
        *valOut = mItems[0].val;
        return true;
    }
    bool GetNext(void *keyRaw, void **valOut) override
    {
        Trace("PropSet.GetNext");
        ++mCursor;
        if (mCursor >= mItems.size()) return false;
        *static_cast<GZServiceString *>(keyRaw) = mItems[mCursor].key.c_str();
        *valOut = mItems[mCursor].val;
        return true;
    }

    std::vector<Item> mItems;
    size_t mCursor = 0;
    uint32_t mRefs = 10;
};

class FakeCmdLine : public cIGZCmdLine {
public:
    bool QueryInterface(uint32_t, void **) override { StubAbort("cIGZCmdLine", "QI"); }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    int32_t ArgC() const override { StubAbort("cIGZCmdLine", "ArgC"); }
    const char *ArgV(int32_t) const override { StubAbort("cIGZCmdLine", "ArgV"); }
    bool GetCommandLineText(cIGZString &) const override { StubAbort("cIGZCmdLine", "GetCmdLineText"); }
    int32_t Find(const cIGZString &, bool) const override { StubAbort("cIGZCmdLine", "Find"); }
    int32_t FindSubString(const cIGZString &, bool) const override { StubAbort("cIGZCmdLine", "FindSub"); }
    bool IsSwitchPresent(char, cIGZString &, bool) const override { StubAbort("cIGZCmdLine", "IsSwitchChar"); }
    bool IsSwitchPresent(const cIGZString &) const override { StubAbort("cIGZCmdLine", "IsSwitch1"); }
    bool IsSwitchPresent(const cIGZString &sw, cIGZString &param, bool trimQuotes) const override
    {
        Trace("CmdLine.IsSwitch(%s,trim=%d)", sw.ToChar(), trimQuotes ? 1 : 0);
        if (!mHasSwitch) return false;
        param.FromChar(mSwitchValue.c_str());
        return true;
    }
    int32_t GetIndexOfSwitch(char, int32_t) const override { StubAbort("cIGZCmdLine", "GetIdxChar"); }
    int32_t GetIndexOfSwitch(const cIGZString &, int32_t) const override { StubAbort("cIGZCmdLine", "GetIdxStr"); }
    bool InsertArgument(const cIGZString &, int32_t) override { StubAbort("cIGZCmdLine", "Insert"); }
    bool EraseArgument(int32_t) override { StubAbort("cIGZCmdLine", "Erase"); }

    bool mHasSwitch = false;
    std::string mSwitchValue;
    uint32_t mRefs = 10;
};

class FakeFramework : public ifaces::cIGZFrameWorkStub<FakeFramework> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **out) override
    {
        Trace("FW.GetSysSvc(0x%08x,0x%08x)", serviceId, iid);
        if (serviceId == 0x0ac1887eu && iid == 0x4bb0d269u && mPropSet != nullptr) {
            mPropSet->AddRef();
            *out = mPropSet;
            return true;
        }
        *out = nullptr;
        return false;
    }
    void *CommandLine() override
    {
        Trace("FW.CommandLine");
        return mCmdLine;
    }

    FakePropertySet *mPropSet = nullptr;
    FakeCmdLine *mCmdLine = nullptr;
};

class FakeAppCommon : public ifaces::cITSAppCommonStub<FakeAppCommon> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    bool GetOptionText(uint32_t id, void *outRaw, uint32_t a, uint32_t b, int32_t mask) override
    {
        Trace("AppCommon.GetOptText(0x%08x,%u,%u,%d)", id, a, b, mask);
        static_cast<cIGZString *>(outRaw)->FromChar(mLogsDir.c_str());
        return true;
    }

    std::string mLogsDir;
};

void *gExpectedSelf = nullptr;
void *gExpectedTopFrame = nullptr;

class FakeMessageServer : public ifaces::cIGZMessageServer2Stub<FakeMessageServer> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    bool MessageSend(void *msgRaw) override
    {
        auto *msg = static_cast<cIGZMessage2Standard *>(msgRaw);
        const uint32_t type = msg->GetType();
        if (type == 0x0e0bb1c7u) {
            auto *errStr = static_cast<cIGZString *>(msg->GetVoid1());
            Trace("MsgSrv.Send(0x%08x,err=%s,sameSelf=%d,sameFrame=%d)", type, errStr ? errStr->ToChar() : "<null>",
                  msg->GetVoid2() == gExpectedSelf ? 1 : 0, msg->GetVoid3() == gExpectedTopFrame ? 1 : 0);
        } else {
            Trace("MsgSrv.Send(0x%08x,d1=%u,d2=%u)", type, msg->GetData1(), msg->GetData2());
        }
        return true;
    }
};

class FakeWin : public ifaces::cIGZWinStub<FakeWin> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    bool Teardown() override
    {
        Trace("Win.Teardown");
        return true;
    }
    void SetNativeBackgroundColor(uint32_t native) override
    {
        Trace("Win.SetNativeBg(0x%08x)", native);
    }
    uint32_t ConvertRGBToNative(uint8_t r, uint8_t g, uint8_t b) override
    {
        Trace("Win.ConvertRGB(%u,%u,%u)", static_cast<unsigned>(r), static_cast<unsigned>(g), static_cast<unsigned>(b));
        return (static_cast<uint32_t>(r) << 16) | (static_cast<uint32_t>(g) << 8) | b | 0xff000000u;
    }
};

class FakeDialog : public ifaces::cITSWinPictureDialogStub<FakeDialog> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    uint32_t AddRef() override
    {
        Trace("Dlg.AddRef");
        return ++mRefs;
    }
    uint32_t Release() override
    {
        Trace("Dlg.Release");
        return --mRefs;
    }
    void *GetWindow() override
    {
        Trace("Dlg.GetWindow");
        return mWin;
    }
    void AddButton(void *labelRaw, int32_t id) override
    {
        Trace("Dlg.AddButton(%s,%d)", static_cast<cIGZString *>(labelRaw)->ToChar(), id);
    }
    void SetMessage(void *msgRaw) override
    {
        Trace("Dlg.SetMessage(%s)", static_cast<cIGZString *>(msgRaw)->ToChar());
    }
    void SetKeyForButton(int32_t id, uint32_t key) override
    {
        Trace("Dlg.SetKeyForButton(%d,0x%x)", id, key);
    }
    void SetTitle(void *titleRaw) override
    {
        Trace("Dlg.SetTitle(%s)", static_cast<cIGZString *>(titleRaw)->ToChar());
    }

    void *mWin = nullptr;
    uint32_t mRefs = 10;
};

class FakeCOM : public ifaces::cIGZCOMStub<FakeCOM> {
public:
    [[noreturn]] void Unasked(const char *i, const char *s) const { StubAbort(i, s); }

    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void *outRaw) override
    {
        Trace("COM.GetClassObj(0x%08x,0x%08x)", clsid, iid);
        auto **out = static_cast<void **>(outRaw);
        if (!mSucceed) return 0;
        if (mDialog) mDialog->AddRef();
        *out = mDialog;
        return 1;
    }

    bool mSucceed = true;
    FakeDialog *mDialog = nullptr;
};

// Minimal raw-vtable fakes for cITSMainToolbar (slot 81) and cITSSimSystem (slots 1, 2, 29, 41, 53, 55, 69)
struct FakeToolbar {
    void **vt;
    void *mExpectedWin = nullptr;
    int32_t mReturnChoice = 0;
    int32_t mSecondReturnChoice = 0;
    int mCalls = 0;

    FakeToolbar() { vt = sVt; }

    static uint32_t __fastcall RunPausedFn(FakeToolbar *self, void *, void *win, uint8_t paused, uint32_t unused)
    {
        const int callIdx = self->mCalls++;
        Trace("Toolbar.RunPaused(sameWin=%d,paused=%u,unused=%u,call=%d)", win == self->mExpectedWin ? 1 : 0,
              static_cast<unsigned>(paused), unused, callIdx);
        return static_cast<uint32_t>(callIdx == 0 ? self->mReturnChoice : self->mSecondReturnChoice);
    }

    static void *sVt[96];
    static void InitVt()
    {
        std::memset(sVt, 0, sizeof(sVt));
        sVt[81] = reinterpret_cast<void *>(&RunPausedFn);
    }
};
void *FakeToolbar::sVt[96];

struct FakeSimSystem {
    void **vt;
    uint32_t mRefs = 10;
    uint8_t mFlag41 = 0;
    uint8_t mFlag45 = 0;
    cRZRandom mRng;

    FakeSimSystem() { vt = sVt; }

    static uint32_t __fastcall AddRefFn(FakeSimSystem *self, void *) { return ++self->mRefs; }
    static uint32_t __fastcall ReleaseFn(FakeSimSystem *self, void *) { return --self->mRefs; }
    static void __fastcall SetStringD4Fn(FakeSimSystem *, void *, const cIGZString *s)
    {
        Trace("SimSys.SetStringD4(%s)", s ? s->ToChar() : "<null>");
    }
    static uint8_t __fastcall GetFlag41Fn(FakeSimSystem *self, void *)
    {
        Trace("SimSys.GetFlag41");
        return self->mFlag41;
    }
    static uint8_t __fastcall GetFlag45Fn(FakeSimSystem *self, void *)
    {
        Trace("SimSys.GetFlag45");
        return self->mFlag45;
    }
    static cRZRandom *__fastcall GetRandomFn(FakeSimSystem *self, void *)
    {
        Trace("SimSys.GetRandom");
        return &self->mRng;
    }
    static void __fastcall SetFlag164Fn(FakeSimSystem *, void *, uint8_t v)
    {
        Trace("SimSys.SetFlag164(%u)", static_cast<unsigned>(v));
    }

    static void *sVt[80];
    static void InitVt()
    {
        std::memset(sVt, 0, sizeof(sVt));
        sVt[1] = reinterpret_cast<void *>(&AddRefFn);
        sVt[2] = reinterpret_cast<void *>(&ReleaseFn);
        sVt[29] = reinterpret_cast<void *>(&SetStringD4Fn);
        sVt[41] = reinterpret_cast<void *>(&GetFlag41Fn);
        sVt[53] = reinterpret_cast<void *>(&GetFlag45Fn);
        sVt[55] = reinterpret_cast<void *>(&GetRandomFn);
        sVt[69] = reinterpret_cast<void *>(&SetFlag164Fn);
    }
};
void *FakeSimSystem::sVt[80];

struct DummyUnknown : public cIGZUnknown {
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override { return --mRefs; }
    uint32_t mRefs = 10;
};

struct FakeUnknownAny : public cIGZAny {
    bool Assign(const cIGZAny &) override { return false; }
    int32_t Compare(const cIGZAny &) const override { return 0; }
    cIGZAny *Clone() const override { return nullptr; }
    uint32_t GetType() const override
    {
        Trace("Any.GetType(0x%08x)", mType);
        return mType;
    }
    const char *GetTypeName() const override { return "FakeUnknownAny"; }
    uint32_t mType = 0x12345678u;
};

// ---- Helpers for temp directory and file reading ----

struct TempDirGuard {
    std::string validDirPath;   // exists inside difftest file sandbox, ends with backslash
    std::string missingDirPath; // does not exist, still inside difftest file sandbox, ends with backslash
    TempDirGuard()
    {
        auto narrow = [](const std::wstring &w) {
            std::string s;
            s.reserve(w.size());
            for (wchar_t c : w) s.push_back(static_cast<char>(c));
            return s;
        };
        validDirPath = narrow(difftest::SandboxPath(L"slice13b_logs")) + "\\";
        missingDirPath = narrow(difftest::SandboxPath(L"slice13b_nonexistent_dir")) + "\\";
        CreateDirectoryA(validDirPath.c_str(), nullptr);
    }
    ~TempDirGuard()
    {
        if (!validDirPath.empty()) RemoveDirectoryA(validDirPath.c_str());
    }
};

bool ReadAndRemoveFile(const std::string &path, std::string &contents)
{
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) return false;
    contents.assign((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    in.close();
    DeleteFileA(path.c_str());
    return true;
}

DataTableValue MakeRawDataTableValue(uint32_t kind, uint32_t payload)
{
    DataTableValue v;
    const uint32_t words[2] = {kind, payload};
    std::memcpy(&v, words, sizeof(words));
    return v;
}

// ============================================================================
// 1. FormatDataTableValue (0xb62d80)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_FormatDataTableValue, 0xb62d80)
{
    ScopedGzAllocator gzAlloc(ctx);
    ScopedStringPool strPool(ctx);

    using OrigFn = bool(__thiscall *)(const DataTableValue *, cIGZString *);
    auto orig = ctx.Original<OrigFn>(0xb62d80u);

    auto runCase = [&](const char *label, const DataTableValue &val) {
        std::string origStr, oursStr;
        bool origRet = false;
        bool oursRet = false;
        int64_t leaked = 0;
        {
            difftest::AllocationCounter ac;
            {
                cRZString origOut("<unknown>");
                cRZString oursOut("<unknown>");
                origRet = orig(&val, &origOut);
                oursRet = cTSObject::FormatDataTableValue(&val, nullptr, &oursOut);
                {
                    difftest::NotCounted nc;
                    origStr = origOut.ToChar();
                    oursStr = oursOut.ToChar();
                }
            }
            leaked = ac.Blocks();
        }
        ++ctx.cases;
        if (origRet != oursRet || origStr != oursStr || leaked != 0) {
            ctx.Fail("FormatDataTableValue[%s]: ret orig=%d ours=%d, out orig='%s' ours='%s', leaked=%lld", label,
                     origRet ? 1 : 0, oursRet ? 1 : 0, origStr.c_str(), oursStr.c_str(),
                     static_cast<long long>(leaked));
        }
    };

    // Floats
    for (float f : {0.0f, -0.0f, 1.5f, -12345.625f, 1e-5f, 1e12f}) {
        DataTableValue v;
        v.SetFloat(f);
        runCase("float", v);
    }
    // Ints
    for (int32_t n : {0, 1, -1, 42, -2147483647 - 1, 2147483647}) {
        DataTableValue v;
        v.SetInt(n);
        runCase("int", v);
    }
    // Uints (including high bit -> formatted signed %d)
    for (uint32_t u : {0u, 1u, 123456u, 0x80000000u, 0xffffffffu}) {
        DataTableValue v;
        v.SetUint(u);
        runCase("uint", v);
    }
    // Bools (including non-zero low byte with junk upper bytes)
    {
        DataTableValue v;
        v.SetBool(false);
        runCase("bool_false", v);
        v.SetBool(true);
        runCase("bool_true", v);
        runCase("bool_junk_zero_low", MakeRawDataTableValue(DataTableValue::kBool, 0x12345600u));
        runCase("bool_highbit_low", MakeRawDataTableValue(DataTableValue::kBool, 0x00000080u));
    }
    // Strings
    for (const char *s : {"", "abc", "%s %d", "a very long data table value string exceeding 15 chars 0123456789"}) {
        DataTableValue v;
        v.SetString(s);
        runCase("string", v);
    }
    // Table (returns false, leaves out untouched)
    runCase("table", MakeRawDataTableValue(DataTableValue::kTable, 0u));
    // Invalid kinds (>5 and negative)
    for (uint32_t rawKind : {6u, 7u, 0x7fffffffu, 0xffffffffu}) {
        runCase("invalid_kind", MakeRawDataTableValue(rawKind, 0u));
    }
}

// ============================================================================
// 2. DumpDataTables (0x527e70)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpDataTables, 0x527e70)
{
    ScopedGzAllocator gzAlloc(ctx);
    ScopedStringPool strPool(ctx);

    using OrigFn = void(__cdecl *)(cITSDataTables *, cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x527e70u);

    auto runCase = [&](const char *label, cITSDataTables *tables) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        int64_t leaked = 0;
        size_t gzBefore = gzAlloc.alloc.liveBlocks.size();
        bool gzWrong = false;
        gTrace.clear();
        orig(tables, &stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpDataTables(tables, &stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        size_t gzAfter = gzAlloc.alloc.liveBlocks.size();
        gzWrong = gzAlloc.alloc.wrongFree;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0 || gzBefore != gzAfter || gzWrong) {
            ctx.Fail("DumpDataTables[%s]: %s (leaked=%lld gz=%zu->%zu wrong=%d)", label, diff.c_str(),
                     static_cast<long long>(leaked), gzBefore, gzAfter, gzWrong ? 1 : 0);
        }
    };

    runCase("null", nullptr);

    FakeDataTables dt;
    runCase("empty", &dt);

    DataTableMap emptyMap;
    dt.mTables.push_back({10, "EmptyTable", &emptyMap});
    runCase("one_empty_table", &dt);

    DataTableMap richMap;
    {
        DataTableValue k, v;
        k.SetInt(-7);
        v.SetFloat(3.5f);
        richMap.emplace(k, v);
    }
    {
        DataTableValue k, v;
        k.SetUint(0x80000001u);
        v.SetBool(true);
        richMap.emplace(k, v);
    }
    {
        DataTableValue k, v;
        k.SetBool(false);
        v.SetString("LongValueExceedingShortStringOptimization12345");
        richMap.emplace(k, v);
    }
    DataTableValue *patchedValToClear = nullptr;
    DataTableValue *patchedKeyToClear = nullptr;
    {
        DataTableValue k, v;
        k.SetString("LongKeyExceedingShortStringOptimization12345");
        v.SetUint(0u);
        auto it = richMap.emplace(k, v).first;
        patchedValToClear = &it->second;
        const uint8_t tableTag = static_cast<uint8_t>(DataTableValue::kTable);
        std::memcpy(patchedValToClear, &tableTag, 1);
    }
    {
        DataTableValue k, v;
        k.SetUint(0xdeadbeefu);
        v.SetInt(999);
        auto it = richMap.emplace(k, v).first;
        patchedKeyToClear = const_cast<DataTableValue *>(&it->first);
        const uint8_t tableTag = static_cast<uint8_t>(DataTableValue::kTable);
        std::memcpy(patchedKeyToClear, &tableTag, 1);
    }
    dt.mTables.push_back({-42, "LongTableNameExceedingSSO12345678", &richMap});
    runCase("multi_table_all_kinds", &dt);
    // Restore patched kTable tags to kUint before richMap destruction so ~DataTableValue doesn't free null table pool.
    {
        const uint8_t uintTag = static_cast<uint8_t>(DataTableValue::kUint);
        if (patchedValToClear) std::memcpy(patchedValToClear, &uintTag, 1);
        if (patchedKeyToClear) std::memcpy(patchedKeyToClear, &uintTag, 1);
    }
}

// ============================================================================
// 3. DumpInteraction (0x528170)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpInteraction, 0x528170)
{
    using OrigFn = void(__cdecl *)(cITSInteraction *, cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x528170u);

    auto runCase = [&](const char *label, const char *name, int32_t idx, int16_t treeId, int16_t extraObj,
                       int16_t groupObj, uint32_t iconGuid, uint32_t iconTableIndex) {
        FakeInteraction inter(name);
        inter.mIndex = idx;
        inter.mTreeId = treeId;
        inter.mExtraObjId = extraObj;
        inter.mGroupObjId = groupObj;
        inter.mIconGuid = iconGuid;
        inter.mIconTableIndex = iconTableIndex;

        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        int64_t leaked = 0;
        gTrace.clear();
        orig(reinterpret_cast<cITSInteraction *>(&inter), &stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpInteraction(reinterpret_cast<cITSInteraction *>(&inter), &stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0) {
            ctx.Fail("DumpInteraction[%s]: %s (leaked=%lld)", label, diff.c_str(), static_cast<long long>(leaked));
        }
    };

    runCase("short", "Sit", 1, 0x1002, 12, 34, 0x11223344u, 7u);
    runCase("empty", "", 0, 0, 0, 0, 0u, 0u);
    runCase("long_negative", "LongInteractionNameExceedingShortStringBuf", -99, -32768, -1, -55, 0x80000001u,
            0xfffffffeu);
}

// ============================================================================
// 4. DumpInventory (0x528510)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpInventory, 0x528510)
{
    ScopedGzAllocator gzAlloc(ctx);
    using OrigFn = void(__cdecl *)(cITSInventory *, cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x528510u);

    auto runCase = [&](const char *label, cITSInventory *inv) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        int64_t leaked = 0;
        gTrace.clear();
        orig(inv, &stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpInventory(inv, &stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0) {
            ctx.Fail("DumpInventory[%s]: %s (leaked=%lld)", label, diff.c_str(), static_cast<long long>(leaked));
        }
    };

    runCase("null", nullptr);

    FakeInventory inv;
    runCase("empty", &inv);

    FakeToken tCounted0, tCounted4, tCountedNeg;
    tCounted0.mGuid = 0x11111111u;
    tCounted0.mFlags = 0x0001u;

    tCounted4.mGuid = 0x80000002u;
    tCounted4.mFlags = 0xffffu;
    tCounted4.mProps = {10, 20, 0x8003, 0xffff};

    tCountedNeg.mGuid = 0x33333333u;
    tCountedNeg.mFlags = 2;
    tCountedNeg.mPropCountOverride = 0x0000ffff; // int16_t(-1) -> 0 iterations

    FakeToken tSing0, tSing3, tSingHighWord;
    tSing0.mGuid = 0x44444444u;
    tSing0.mFlags = 0;

    tSing3.mGuid = 0x90000005u;
    tSing3.mFlags = 0x8004u;
    tSing3.mProps = {100, 200, 300};

    tSingHighWord.mGuid = 0x55555555u;
    tSingHighWord.mFlags = 7;
    tSingHighWord.mProps = {42, 43};
    tSingHighWord.mPropCountOverride = 0x00010002; // int16_t(2) -> 2 iterations

    inv.mFakeEntries.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tCounted0));
    inv.mFakeEntries.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tCounted4));
    inv.mFakeEntries.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tCountedNeg));
    inv.mFakeTokens.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tSing0));
    inv.mFakeTokens.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tSing3));
    inv.mFakeTokens.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tSingHighWord));

    runCase("populated_counted_and_singular", &inv);
}

// ============================================================================
// 5. DumpInventories (0x528370)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpInventories, 0x528370)
{
    ScopedGzAllocator gzAlloc(ctx);
    using OrigFn = void(__cdecl *)(ifaces::cTSObject *, cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x528370u);

    FakeSimulator sim;
    sim.mGlobals.assign(16, 0);
    sim.mGlobals[10] = static_cast<int16_t>(0x8123); // verifies zero-extension to 0x8123

    FakeToken tokG, tokL, tokF, tokP;
    tokG.mGuid = 0x101u;
    tokL.mGuid = 0x202u;
    tokF.mGuid = 0x303u;
    tokP.mGuid = 0x404u;

    FakeInventory invG, invL, invF, invP;
    invG.mFakeTokens.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tokG));
    invL.mFakeEntries.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tokL));
    invF.mFakeTokens.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tokF));
    invP.mFakeEntries.emplace_back(reinterpret_cast<cITSInventoryToken *>(&tokP));

    FakeNeighborhood nbhd;
    nbhd.mGlobalInv = &invG;
    nbhd.mLotInv = &invL;
    nbhd.mFamilyInv = &invF;
    nbhd.mSimInv = &invP;

    FakeGlobals globals;
    globals.mSimulator = &sim;
    globals.mNeighborhood = &nbhd;

    SavedCell<void *> savedGlobals(ctx, 0x10cc288u, &globals);

    auto runCase = [&](const char *label, FakeTSObject &obj) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        const uint32_t simRefsBefore = sim.mRefs;
        const uint32_t personRefsBefore = obj.mPerson ? obj.mPerson->mRefs : 0;
        int64_t leaked = 0;
        gTrace.clear();
        orig(&obj, &stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpInventories(&obj, &stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        const uint32_t simRefsAfter = sim.mRefs;
        const uint32_t personRefsAfter = obj.mPerson ? obj.mPerson->mRefs : 0;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0 || simRefsBefore != simRefsAfter ||
            personRefsBefore != personRefsAfter) {
            ctx.Fail("DumpInventories[%s]: %s (leaked=%lld simRefs=%u->%u pRefs=%u->%u)", label, diff.c_str(),
                     static_cast<long long>(leaked), simRefsBefore, simRefsAfter, personRefsBefore, personRefsAfter);
        }
    };

    FakeTSObject nonPerson;
    nonPerson.mObjectKind = 1;
    runCase("non_person", nonPerson);

    FakeTSObject personQiFail;
    personQiFail.mObjectKind = 2;
    personQiFail.mPerson = nullptr;
    runCase("person_qi_fail", personQiFail);

    FakePerson person;
    person.mFamilyId = 0x8055u;
    person.mNeighborId = 0x9077u;
    FakeTSObject personOk;
    personOk.mObjectKind = 2;
    personOk.mName = "Bella Goth";
    personOk.mPerson = &person;
    runCase("person_ok", personOk);

    // Also test null inventories
    nbhd.mGlobalInv = nullptr;
    nbhd.mLotInv = nullptr;
    nbhd.mFamilyInv = nullptr;
    nbhd.mSimInv = nullptr;
    runCase("person_null_invs", personOk);
}

// ============================================================================
// 6. DumpObjectDetails (0x528740)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpObjectDetails, 0x528740)
{
    FakeFileRef::InitVt();
    FakeNeighborManager::InitVt();
    ScopedGzAllocator gzAlloc(ctx);
    ScopedStringPool strPool(ctx);
    ScopedTSStringFake tsStrFake(ctx);

    FakeNeighbor nbr;
    FakeNeighborManager nbrMgr;
    FakeGlobals globals;
    globals.mNeighborMgr = &nbrMgr;
    SavedCell<void *> savedGlobals(ctx, 0x10cc288u, &globals);

    using OrigFn = void(__cdecl *)(ifaces::cTSObject *, cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x528740u);

    auto runCase = [&](const char *label, FakeTSObject &obj) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        const uint32_t personRefsBefore = obj.mPerson ? obj.mPerson->mRefs : 0;
        int64_t leaked = 0;
        gTrace.clear();
        orig(&obj, &stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpObjectDetails(&obj, &stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        const uint32_t personRefsAfter = obj.mPerson ? obj.mPerson->mRefs : 0;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0 || personRefsBefore != personRefsAfter) {
            ctx.Fail("DumpObjectDetails[%s]: %s (leaked=%lld pRefs=%u->%u)", label, diff.c_str(),
                     static_cast<long long>(leaked), personRefsBefore, personRefsAfter);
        }
    };

    FakeFileRef objFileRef, sgFileRef;
    objFileRef.mGroup = 0x11223344u;
    sgFileRef.mGroup = 0x55667788u;

    FakeObjectSelector selNoFileRef, selWithFileRef;
    selNoFileRef.mFileRef = nullptr;
    selWithFileRef.mFileRef = &sgFileRef;

    // Minimal non-person: 0 slots, 0 attrs, null objectInfo, 0 arrays, null dataTables
    {
        FakeTSObject obj;
        obj.mObjectKind = 0;
        obj.mSourceFileRef = &objFileRef;
        runCase("minimal_non_person", obj);
    }

    // ObjectInfo present, GetFileRef == nullptr
    {
        FakeTSObject obj;
        obj.mObjectKind = 1;
        obj.mSourceFileRef = &objFileRef;
        obj.mObjectInfo = &selNoFileRef;
        obj.mArrayCountOverride = 0x00010000; // int16_t(0) -> 0 array iterations
        runCase("object_info_null_fileref", obj);
    }

    // Rich non-person: slots (null, 0, nonzero, negative), attrs, semiglobal attrs, arrays, data tables
    {
        FakeObjectSlot slotZero, slotPos, slotNeg;
        slotZero.mOccupantId = 0;
        slotPos.mOccupantId = 42;
        slotNeg.mOccupantId = -5;

        DataTableMap objMap;
        {
            DataTableValue k, v;
            k.SetInt(1);
            v.SetString("ObjVal");
            objMap.emplace(k, v);
        }
        FakeDataTables objTables;
        objTables.mTables.push_back({100, "ObjTbl", &objMap});

        FakeTSObject obj;
        obj.mObjectKind = 1;
        obj.mSourceFileRef = &objFileRef;
        obj.mObjectInfo = &selWithFileRef;
        obj.mSlots = {nullptr, &slotZero, &slotPos, &slotNeg};
        obj.mOwnerWords = {10, -20, 300};
        obj.mOwner2Words = {77, -88};
        obj.mArrays = {{}, {1, -2, 3}};
        obj.mDataTables = &objTables;
        runCase("rich_non_person", obj);
    }

    // Person: QI fails (skips both top and bottom person blocks)
    {
        FakeTSObject obj;
        obj.mObjectKind = 2;
        obj.mPerson = nullptr;
        obj.mSourceFileRef = &objFileRef;
        runCase("person_qi_fail", obj);
    }

    // Person: QI succeeds, no nested interaction, null neighbor
    {
        FakeInteraction curInter("Walk");
        curInter.mIndex = 2;
        curInter.mTreeId = 0x1005;

        FakePerson person;
        person.mCurrentInter = &curInter;
        person.mNestedInter = nullptr;
        nbrMgr.mNeighbor = nullptr;

        FakeTSObject obj;
        obj.mObjectKind = 2;
        obj.mName = "Mortimer";
        obj.mPerson = &person;
        obj.mSourceFileRef = &objFileRef;
        runCase("person_no_nested_no_nbr", obj);
    }

    // Person: full queues (pending + nested + actionQueue), neighbor with null record then populated record
    {
        FakeInteraction curInter("Cook"), pend0("Eat"), pend1("Clean"), nested("Chop"), act0("Stir"), act1("Serve");
        curInter.mIndex = 1;
        pend0.mIndex = 2;
        pend1.mIndex = 3;
        nested.mIndex = 4;
        act0.mIndex = 5;
        act1.mIndex = 6;

        FakePerson person;
        person.mCurrentInter = &curInter;
        person.mPendingQueue = {&pend0, &pend1};
        person.mNestedInter = &nested;
        person.mActionQueue = {&act0, &act1};
        person.mNeighborId = 19;

        FakeTSObject obj;
        obj.mObjectKind = 2;
        obj.mName = "Cassandra";
        obj.mPerson = &person;
        obj.mSourceFileRef = &objFileRef;

        nbr.mRecord = nullptr;
        nbrMgr.mNeighbor = &nbr;
        runCase("person_full_nbr_null_record", obj);

        DataTableMap nbrMap;
        {
            DataTableValue k, v;
            k.SetString("Career");
            v.SetInt(5);
            nbrMap.emplace(k, v);
        }
        FakeDataTables nbrTables;
        nbrTables.mTables.push_back({7, "NbrTbl", &nbrMap});
        nbr.mRecord = &nbrTables;
        runCase("person_full_nbr_populated", obj);
    }
}

// ============================================================================
// 7. DumpLotObjects (0x527a30)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpLotObjects, 0x527a30)
{
    FakeFileRef::InitVt();
    ScopedGzAllocator gzAlloc(ctx);
    ScopedStringPool strPool(ctx);
    ScopedTSStringFake tsStrFake(ctx);

    FakeSimulator sim;
    sim.mGlobals.assign(16, 4);
    FakeNeighborhood nbhd;
    FakeObjectTable objTable;
    FakeGlobals globals;
    globals.mSimulator = &sim;
    globals.mNeighborhood = &nbhd;
    globals.mObjectTable = &objTable;
    SavedCell<void *> savedGlobals(ctx, 0x10cc288u, &globals);

    using OrigFn = void(__cdecl *)(cIGZOStream *, bool);
    auto orig = ctx.Original<OrigFn>(0x527a30u);

    auto runCase = [&](const char *label, bool verbose) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        int64_t leaked = 0;
        gTrace.clear();
        orig(&stream, verbose);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpLotObjects(&stream, verbose);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0) {
            ctx.Fail("DumpLotObjects[%s]: %s (leaked=%lld)", label, diff.c_str(), static_cast<long long>(leaked));
        }
    };

    runCase("empty_false", false);
    runCase("empty_true", true);

    FakeObjectSelector sel1, sel2, sel3, sel4, sel5;
    sel1.mNameText = "Chair";
    sel2.mNameText = "Mug";
    sel3.mNameText = "Plate";
    sel4.mNameText = "Lamp";
    sel5.mNameText = "Sofa";

    FakeTSObject o1, o2, o3, o4, o5;
    int dummyLinked = 1;

    // Uncontained, no flags
    o1.mObjectInfo = &sel1;
    o1.mObjectId = 10;
    o1.mOwnerId = 1;

    // Contained (high-bit containerId -> verifies SetUint16 vs SetSint16), PendingDelete (0x20000) -> Killed
    o2.mObjectInfo = &sel2;
    o2.mObjectId = 20;
    o2.mLinkedObject = &dummyLinked;
    o2.mContainerId = 0x8042u;
    o2.mContainerSlot = -2;
    o2.mFlags = 0x20000u;
    o2.mSecondaryFlags = 1u;
    o2.mOwnerId = 2;

    // Deleting (0x10000) -> Killed (skips secondary flag)
    o3.mObjectInfo = &sel3;
    o3.mObjectId = 30;
    o3.mFlags = 0x10000u;
    o3.mSecondaryFlags = 1u;
    o3.mOwnerId = 3;

    // Secondary flag 1 -> Marked for delete when no longer in use
    o4.mObjectInfo = &sel4;
    o4.mObjectId = 40;
    o4.mFlags = 0u;
    o4.mSecondaryFlags = 1u;
    o4.mOwnerId = 4;

    // Negative object id & negative room id
    o5.mObjectInfo = &sel5;
    o5.mObjectId = 0xfffbu; // -5
    o5.mOwnerId = 0xffffu;  // -1

    objTable.mObjects = {&o1, &o2, &o3, &o4, &o5};
    runCase("five_objects_non_verbose", false);

    // Verbose with 1 object (exercises DumpObjectDetails + DumpInventories)
    objTable.mObjects = {&o1};
    runCase("one_object_verbose", true);
}

// ============================================================================
// 8. DumpCurrentCheats (0x527bf0)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_DumpCurrentCheats, 0x527bf0)
{
    ScopedGzAllocator gzAlloc(ctx);

    FakePropertySet propSet;
    FakeFramework fw;
    fw.mPropSet = &propSet;
    SavedCell<void *> savedFw(ctx, 0x10c9378u, &fw);

    using OrigFn = void(__cdecl *)(cIGZOStream *);
    auto orig = ctx.Original<OrigFn>(0x527bf0u);

    auto runCase = [&](const char *label) {
        FakeOStream stream;
        std::vector<std::string> origTrace, oursTrace;
        const uint32_t psRefsBefore = propSet.mRefs;
        const size_t gzBefore = gzAlloc.alloc.liveBlocks.size();
        int64_t leaked = 0;
        gTrace.clear();
        orig(&stream);
        origTrace = gTrace;

        gTrace.clear();
        {
            difftest::AllocationCounter ac;
            cTSObject::DumpCurrentCheats(&stream);
            leaked = ac.Blocks();
        }
        oursTrace = gTrace;
        const uint32_t psRefsAfter = propSet.mRefs;
        const size_t gzAfter = gzAlloc.alloc.liveBlocks.size();
        const bool gzWrong = gzAlloc.alloc.wrongFree;
        ++ctx.cases;
        std::string diff;
        if (!CompareTraces(origTrace, oursTrace, diff) || leaked != 0 || psRefsBefore != psRefsAfter ||
            gzBefore != gzAfter || gzWrong) {
            ctx.Fail("DumpCurrentCheats[%s]: %s (leaked=%lld psRefs=%u->%u gz=%zu->%zu wrong=%d)", label, diff.c_str(),
                     static_cast<long long>(leaked), psRefsBefore, psRefsAfter, gzBefore, gzAfter, gzWrong ? 1 : 0);
        }
    };

    runCase("empty");

    gz::AnySint32 vI32(-42);
    gz::AnyUint32 vU32(0x80000005u);
    gz::AnyFloat32 vF32(3.25f);
    gz::AnyBoolean vBoolTrue(1);
    gz::AnyBoolean vBoolFalse(0);
    gz::AnyBoolean vBoolHigh(0x80);
    cRZString strVal("testingCheatsValue");
    strVal.mRefCount = 10;
    gz::AnyString vStr;
    vStr.mString = &strVal;
    FakeUnknownAny vUnk;
    vUnk.mType = 0x12345678u;

    propSet.mItems = {
        {"intProp", &vI32},
        {"uintProp", &vU32},
        {"floatProp", &vF32},
        {"boolPropTestingCheatsEnabled", &vBoolTrue},
        {"boolFalse", &vBoolFalse},
        {"boolHigh", &vBoolHigh},
        {"stringPropLongNameKey12345", &vStr},
        {"unknownProp", &vUnk},
    };
    runCase("all_types");
    vStr.mString = nullptr; // avoid ~AnyString releasing stack strVal
}

// ============================================================================
// 9. ShowErrorReport (0x52a670, slot 342)
// ============================================================================

DIFF_TEST(TSObjectSlice13b_ShowErrorReport, 0x52a670)
{
    FakeFileRef::InitVt();
    FakeNeighborManager::InitVt();
    FakeToolbar::InitVt();
    FakeSimSystem::InitVt();

    PrepareOriginalStdio(ctx);
    ClassicLocaleKept localeGuard(ctx);
    ScopedVersionEnv verEnv(ctx);
    ScopedGzAllocator gzAlloc(ctx);
    ScopedStringPool strPool(ctx);
    TempDirGuard tmpDir;

    std::unordered_map<void *, uint32_t> rzLive;
    gRzLive = &rzLive;
    gRzWrongFree = false;
    struct RzLiveReset {
        ~RzLiveReset() { gRzLive = nullptr; }
    } rzReset;

    shape::StandIn rzMalloc(0x1be3b0u, &RZMemory::Malloc, &TrackedRzMalloc);
    shape::StandIn rzFree(0x1be3a1u, &RZMemory::Free, &TrackedRzFree);

    ScopedTSStringFake tsStrFake(ctx);
    FakePropertySet propSet;
    FakeCmdLine cmdLine;
    FakeFramework fw;
    fw.mPropSet = &propSet;
    fw.mCmdLine = &cmdLine;
    FakeAppCommon appCommon;
    FakeMessageServer msgServer;
    FakeWin win;
    FakeDialog dialog;
    dialog.mWin = &win;
    FakeCOM com;
    com.mDialog = &dialog;
    FakeToolbar toolbar;
    toolbar.mExpectedWin = &win;
    FakeSimSystem simSystem;
    FakeSimSystem cachedSimSystem;
    FakeGameStateController gsc;
    FakeNeighborhoodInfo nbhdInfo("N001");
    FakeSimulator simulator;
    simulator.mGlobals.assign(0x40, 0);
    for (int i = 0; i < 0x3c; ++i) simulator.mGlobals[static_cast<size_t>(i)] = static_cast<int16_t>(i * 3 - 50);
    FakeNeighborhood nbhd;
    FakeNeighborManager nbrMgr;
    FakeObjectTable objTable;
    FakeGlobals globals;
    globals.mSimulator = &simulator;
    globals.mNeighborhood = &nbhd;
    globals.mNeighborMgr = &nbrMgr;
    globals.mObjectTable = &objTable;

    SavedCell<int32_t> savedDepth(ctx, 0x10dacf8u, 0);
    SavedCell<void *> savedFw(ctx, 0x10c9378u, &fw);
    SavedCell<void *> savedGlobals(ctx, 0x10cc288u, &globals);
    SavedCell<void *> savedToolbar(ctx, 0x10cc28cu, &toolbar);
    SavedCell<void *> savedSimSysC(ctx, 0x10cc290u, &cachedSimSystem);
    SavedCell<void *> savedGsc(ctx, 0x10cc2a8u, &gsc);
    SavedCell<void *> savedAppCommon(ctx, 0x10cc040u, &appCommon);
    SavedCell<void *> savedMsgSrv(ctx, 0x10f519cu, &msgServer);
    ScopedComDirector comDir(ctx, &com);

    using OrigFn = uint8_t(__thiscall *)(cTSObject *, uint32_t);
    auto orig = ctx.Original<OrigFn>(0x52a670u);

    FakeTreeStackElem topFrame;
    topFrame.mStackObjId = 77;
    FakeTreeStack stack;
    stack.mCount = 3;
    stack.mTopFrame = &topFrame;
    DummyUnknown debugService;

    FakeTSObject stackObj;
    stackObj.mObjectId = 77;
    stackObj.mName = "StackTarget";

    struct Scenario {
        const char *label;
        uint32_t mode = 0;
        int32_t initialDepth = 0;
        bool validLogsDir = false;
        bool hasNbhdInfo = true;
        int32_t simTicks = 4242;
        bool flag45 = false;
        bool flag41 = false;
        bool hasStackObj = false;
        bool hasServiceC = true;
        bool comSucceeds = true;
        bool dialogNonNull = true;
        bool hasDebugService = false;
        bool hasSwitch = false;
        const char *switchVal = "";
        bool hasToolbar = true;
        int32_t toolbarChoice = 0;
        int32_t toolbarSecondChoice = 0;
    };

    auto runScenario = [&](const Scenario &sc) {
        FakeTSObject obj;
        obj.mObjectId = 123;
        obj.mName = "ErrorObj";
        obj.mErrorText = "Missing neighbor for data access.";
        obj.mObjectModule = &objTable;
        obj.mTreeSim.mStack = &stack;
        obj.mTreeSim.mContext = &globals;
        obj.mTreeSim.mDebugService = sc.hasDebugService ? &debugService : nullptr;
        obj.mTreeSim.mServiceC = sc.hasServiceC ? &simSystem : nullptr;

        gExpectedSelf = &obj;
        gExpectedTopFrame = &topFrame;
        objTable.mExpectedObj = &obj;
        objTable.mStackObj = sc.hasStackObj ? &stackObj : nullptr;
        objTable.mStackObjId = 77;
        objTable.mObjects.clear();

        appCommon.mLogsDir = sc.validLogsDir ? tmpDir.validDirPath : tmpDir.missingDirPath;
        gsc.mNbhdInfo = sc.hasNbhdInfo ? &nbhdInfo : nullptr;
        simulator.mTicks = sc.simTicks;
        simSystem.mFlag45 = sc.flag45 ? 1 : 0;
        simSystem.mFlag41 = sc.flag41 ? 1 : 0;
        com.mSucceed = sc.comSucceeds;
        com.mDialog = sc.dialogNonNull ? &dialog : nullptr;
        cmdLine.mHasSwitch = sc.hasSwitch;
        cmdLine.mSwitchValue = sc.switchVal;
        *ctx.image.At<void *>(0x10cc28cu) = sc.hasToolbar ? static_cast<void *>(&toolbar) : nullptr;
        toolbar.mReturnChoice = sc.toolbarChoice;
        toolbar.mSecondReturnChoice = sc.toolbarSecondChoice;

        // Compute expected log filename when validLogsDir is set (for deterministic ticks or fixed RNG seed).
        auto computeLogPath = [&](int32_t stamp) {
            char name[128];
            std::snprintf(name, sizeof(name), "ObjectError_%s_t%d.txt", sc.hasNbhdInfo ? "N001" : "NbhdUnknown", stamp);
            return tmpDir.validDirPath + name;
        };

        auto runSide = [&](bool runOurs, std::vector<std::string> &outTrace, std::string &outFile, bool &outFileRead,
                           uint8_t &outRet, int32_t &outDepth, int64_t &outLeaked) {
            *ctx.image.At<int32_t>(0x10dacf8u) = sc.initialDepth;
            simSystem.mRng.Seed(0x13572468u);
            toolbar.mCalls = 0;
            gLastDumpTreeStackStream = nullptr;

            // Compute expected stamp for this run before RNG advances
            int32_t expectedStamp = sc.simTicks;
            if (expectedStamp == 0 && sc.hasServiceC) {
                cRZRandom probe;
                probe.Seed(0x13572468u);
                expectedStamp = probe.RandomSint32RangeUniform(1, 0x7fffffff);
            }
            const std::string expectedPath = sc.validLogsDir ? computeLogPath(expectedStamp) : std::string();
            if (!expectedPath.empty()) DeleteFileA(expectedPath.c_str());

            gTrace.clear();
            {
                difftest::AllocationCounter ac;
                if (runOurs) {
                    outRet = reinterpret_cast<cTSObject *>(&obj)->cTSObject::ShowErrorReport(sc.mode);
                } else {
                    outRet = orig(reinterpret_cast<cTSObject *>(&obj), sc.mode);
                }
                outLeaked = ac.Blocks();
            }
            outTrace = gTrace;
            outDepth = *ctx.image.At<int32_t>(0x10dacf8u);
            outFileRead = false;
            outFile.clear();
            if (!expectedPath.empty()) {
                outFileRead = ReadAndRemoveFile(expectedPath, outFile);
            }
        };

        const uint32_t objRefsBefore = obj.mRefs;
        const uint32_t dlgRefsBefore = dialog.mRefs;
        const uint32_t simSysRefsBefore = simSystem.mRefs;
        const uint32_t dbgRefsBefore = debugService.mRefs;
        const size_t rzBefore = rzLive.size();
        const size_t gzBefore = gzAlloc.alloc.liveBlocks.size();

        std::vector<std::string> origTrace, oursTrace;
        std::string origFile, oursFile;
        bool origFileRead = false, oursFileRead = false;
        uint8_t origRet = 0, oursRet = 0;
        int32_t origDepth = 0, oursDepth = 0;
        int64_t origLeaked = 0, oursLeaked = 0;

        runSide(false, origTrace, origFile, origFileRead, origRet, origDepth, origLeaked);
        runSide(true, oursTrace, oursFile, oursFileRead, oursRet, oursDepth, oursLeaked);

        ++ctx.cases;
        std::string diff;
        const bool traceOk = CompareTraces(origTrace, oursTrace, diff);
        const bool fileOk = (!sc.validLogsDir) || (origFileRead && oursFileRead && origFile == oursFile);
        const bool refsOk = (obj.mRefs == objRefsBefore && dialog.mRefs == dlgRefsBefore &&
                             simSystem.mRefs == simSysRefsBefore && debugService.mRefs == dbgRefsBefore);
        const bool memOk = (oursLeaked == 0 && rzLive.size() == rzBefore && !gRzWrongFree &&
                            gzAlloc.alloc.liveBlocks.size() == gzBefore && !gzAlloc.alloc.wrongFree);
        if (!traceOk || !fileOk || origRet != oursRet || origDepth != oursDepth || !refsOk || !memOk) {
            ctx.Fail("ShowErrorReport[%s]: ret=%u/%u depth=%d/%d traceOk=%d(%s) fileOk=%d(r=%d/%d,sz=%zu/%zu) "
                     "refsOk=%d memOk=%d(oursLeak=%lld rz=%zu->%zu gz=%zu->%zu)",
                     sc.label, origRet, oursRet, origDepth, oursDepth, traceOk ? 1 : 0, diff.c_str(), fileOk ? 1 : 0,
                     origFileRead ? 1 : 0, oursFileRead ? 1 : 0, origFile.size(), oursFile.size(), refsOk ? 1 : 0,
                     memOk ? 1 : 0, static_cast<long long>(oursLeaked), rzBefore, rzLive.size(), gzBefore,
                     gzAlloc.alloc.liveBlocks.size());
        }
    };

    // 1. Reentrancy guard
    {
        Scenario sc;
        sc.label = "reentrant_depth_nonzero";
        sc.initialDepth = 1;
        runScenario(sc);
    }

    // 2. Invalid logs dir + mServiceC == nullptr (skips dialog)
    {
        Scenario sc;
        sc.label = "log_fail_no_serviceC";
        sc.validLogsDir = false;
        sc.hasServiceC = false;
        runScenario(sc);
    }

    // 3. Valid log file write (byte-for-byte), ticks != 0, NbhdInfo != null, stackObj != null, flags true/false,
    //    COM GetClassObject fails
    {
        Scenario sc;
        sc.label = "log_ok_nbhd_stackobj_flags_tf_com_fail";
        sc.validLogsDir = true;
        sc.hasNbhdInfo = true;
        sc.simTicks = 98765;
        sc.flag45 = true;
        sc.flag41 = false;
        sc.hasStackObj = true;
        sc.comSucceeds = false;
        runScenario(sc);
    }

    // 4. Valid log file write, ticks == 0 (RNG fallback), NbhdInfo == null (NbhdUnknown), flags false/true,
    //    stackObj == null, COM succeeds with null dialog
    {
        Scenario sc;
        sc.label = "log_ok_rng_unknown_nbhd_flags_ft_null_dlg";
        sc.validLogsDir = true;
        sc.hasNbhdInfo = false;
        sc.simTicks = 0;
        sc.flag45 = false;
        sc.flag41 = true;
        sc.hasStackObj = false;
        sc.comSucceeds = true;
        sc.dialogNonNull = false;
        runScenario(sc);
    }

    // 5. Dialog button combos + switch branches (-objecterror trace/reset/delete/other)
    {
        Scenario sc;
        sc.label = "switch_trace_dbg_mode0";
        sc.mode = 0;
        sc.hasDebugService = true;
        sc.hasSwitch = true;
        sc.switchVal = "TrAcE";
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "switch_reset_nodbg_mode0";
        sc.mode = 0;
        sc.hasDebugService = false;
        sc.hasSwitch = true;
        sc.switchVal = "ReSeT";
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "switch_delete_dbg_mode0";
        sc.mode = 0;
        sc.hasDebugService = true;
        sc.hasSwitch = true;
        sc.switchVal = "DeLeTe";
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "switch_other_nodbg_mode0";
        sc.mode = 0;
        sc.hasDebugService = false;
        sc.hasSwitch = true;
        sc.switchVal = "unknown";
        runScenario(sc);
    }

    // 6. Mode 1 (Cancel + Esc + early SetFlag164(0)) with debug service
    {
        Scenario sc;
        sc.label = "dbg_mode1_cancel";
        sc.mode = 1;
        sc.hasDebugService = true;
        sc.toolbarChoice = 0;
        runScenario(sc);
    }

    // 7. Mode 2 with debug service (Done Tracing, skips first RunPaused, sends msg 0x85, ClearErrorCode,
    //    second RunPaused with toolbar != null and toolbar == null)
    {
        Scenario sc;
        sc.label = "dbg_mode2_toolbar_ok";
        sc.mode = 2;
        sc.hasDebugService = true;
        sc.hasToolbar = true;
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "dbg_mode2_toolbar_null";
        sc.mode = 2;
        sc.hasDebugService = true;
        sc.hasToolbar = false;
        runScenario(sc);
    }

    // 8. Mode 2 without debug service (runs first RunPaused -> choice 0 -> ClearErrorCode -> second RunPaused)
    {
        Scenario sc;
        sc.label = "nodbg_mode2_toolbar_ok";
        sc.mode = 2;
        sc.hasDebugService = false;
        sc.hasToolbar = true;
        sc.toolbarChoice = 0;
        runScenario(sc);
    }

    // 9. Mode 3 with debug service (no Trace/Cancel/Done button, no Reset/Delete)
    {
        Scenario sc;
        sc.label = "dbg_mode3_default_choice";
        sc.mode = 3;
        sc.hasDebugService = true;
        sc.toolbarChoice = 99;
        runScenario(sc);
    }

    // 10. Toolbar RunPaused returning 0, 1, 2, 99, and toolbar == null
    {
        Scenario sc;
        sc.label = "toolbar_null_mode0";
        sc.mode = 0;
        sc.hasDebugService = true;
        sc.hasToolbar = false;
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "toolbar_reset_mode0";
        sc.mode = 0;
        sc.hasDebugService = false;
        sc.toolbarChoice = 1;
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "toolbar_delete_mode0";
        sc.mode = 0;
        sc.hasDebugService = false;
        sc.toolbarChoice = 2;
        runScenario(sc);
    }
    {
        Scenario sc;
        sc.label = "toolbar_unknown_choice_mode0";
        sc.mode = 0;
        sc.hasDebugService = false;
        sc.toolbarChoice = 99;
        runScenario(sc);
    }
}

} // namespace
