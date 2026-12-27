// Differential tests for cRZWinKeyAcceleratorRes (standalone shape, 0x28 bytes, /O2, vtables 0xe60cc0 +0 and
// 0xe60ce8 +4).
// Covers ReadLine (0x9bd4c0), Read (0x9bd720), RegisterResources (0x9bd670), GetClassName (0x9bd490),
// QueryInterface (0x9bd640 / thunk 0x9bd667), DeletingDestructor (0x9bd380 / thunk 0x9bd36f), all slots of both
// faces (including folded SetKey 0x4f3d80 and SetInstance 0x47d410), and the RVA adapters with trap vtables.
#include "difftest.h"
#include "game/game.h"
#include "gz/cGZPersistResource.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ui/cGZWinKeyAcceleratorResFactory.h"
#include "ui/cRZWinKeyAccelerator.h"
#include "ui/cRZWinKeyAcceleratorRes.h"

#include "factory_fixture.h" // after the classes: it brings windows.h, whose GetClassName is a macro
#undef GetClassName

#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kRvaResQueryInterface = 0x9bd640u;
constexpr uint32_t kRvaResFaceQueryInterface = 0x9bd667u;
constexpr uint32_t kRvaResRegisterResources = 0x9bd670u;
constexpr uint32_t kRvaResRead = 0x9bd720u;
constexpr uint32_t kRvaResGetClassName = 0x9bd490u;
constexpr uint32_t kRvaResReadLine = 0x9bd4c0u;
constexpr uint32_t kRvaResDeletingDtor = 0x9bd380u;
constexpr uint32_t kRvaResFaceDeletingDtor = 0x9bd36fu;
constexpr uint32_t kRvaFactoryCreateResource = 0x9bd3c0u;
constexpr uint32_t kResourceTypeKeyAccel = 0xa2e3d533u;

constexpr unsigned kPrimarySlots = 9u;
constexpr unsigned kResourceSlots = 13u;

template <class Fn> Fn ReadVTableSlot(const void *obj, unsigned slot)
{
    void *const *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    Fn fn = nullptr;
    std::memcpy(&fn, &vt[slot], sizeof(fn));
    return fn;
}

void WriteVTablePtr(void *obj, size_t offset, void *const *vt)
{
    std::memcpy(static_cast<uint8_t *>(obj) + offset, &vt, sizeof(vt));
}

// Memory-backed fake cIGZPersistDBSerialRecord implementing GetFieldVoid (slot 27).
class FakeSerialRecord : public cIGZPersistDBSerialRecord {
public:
    explicit FakeSerialRecord(std::string data) : mData(std::move(data)) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZPersistDBRecord *AsPersistDBRecord() override { return nullptr; }
    bool GetFieldUint8Array(uint8_t *, uint32_t) override { return false; }
    bool GetFieldUint8(uint8_t *) override { return false; }
    bool GetFieldSint8Array(int8_t *, uint32_t) override { return false; }
    bool GetFieldSint8(int8_t *) override { return false; }
    bool GetFieldUint16Array(uint16_t *, uint32_t) override { return false; }
    bool GetFieldUint16(uint16_t *) override { return false; }
    bool GetFieldSint16Array(int16_t *, uint32_t) override { return false; }
    bool GetFieldSint16(int16_t *) override { return false; }
    bool GetFieldUint32Array(uint32_t *, uint32_t) override { return false; }
    bool GetFieldUint32(uint32_t *) override { return false; }
    bool GetFieldSint32Array(int32_t *, uint32_t) override { return false; }
    bool GetFieldSint32(int32_t *) override { return false; }
    bool GetFieldUint64Array(uint64_t *, uint32_t) override { return false; }
    bool GetFieldUint64(uint64_t *) override { return false; }
    bool GetFieldSint64Array(int64_t *, uint32_t) override { return false; }
    bool GetFieldSint64(int64_t *) override { return false; }
    bool GetFieldFloat32Array(float *, uint32_t) override { return false; }
    bool GetFieldFloat32(float *) override { return false; }
    bool GetFieldFloat64Array(double *, uint32_t) override { return false; }
    bool GetFieldFloat64(double *) override { return false; }
    bool GetFieldString(cIGZString *) override { return false; }
    bool GetFieldResKey(cGZPersistResourceKey *) override { return false; }
    bool GetFieldVariant(cRZVariant **) override { return false; }
    bool GetFieldVoid(void *dst, uint32_t size) override
    {
        if (mPos + size > mData.size()) return false;
        std::memcpy(dst, mData.data() + mPos, size);
        mPos += size;
        return true;
    }
    bool SetFieldUint8Array(const uint8_t *, uint32_t) override { return false; }
    bool SetFieldUint8(uint8_t) override { return false; }
    bool SetFieldSint8Array(const int8_t *, uint32_t) override { return false; }
    bool SetFieldSint8(int8_t) override { return false; }
    bool SetFieldUint16Array(const uint16_t *, uint32_t) override { return false; }
    bool SetFieldUint16(uint16_t) override { return false; }
    bool SetFieldSint16Array(const int16_t *, uint32_t) override { return false; }
    bool SetFieldSint16(int16_t) override { return false; }
    bool SetFieldUint32Array(const uint32_t *, uint32_t) override { return false; }
    bool SetFieldUint32(uint32_t) override { return false; }
    bool SetFieldSint32Array(const int32_t *, uint32_t) override { return false; }
    bool SetFieldSint32(int32_t) override { return false; }
    bool SetFieldUint64Array(const uint64_t *, uint32_t) override { return false; }
    bool SetFieldUint64(uint64_t) override { return false; }
    bool SetFieldSint64Array(const int64_t *, uint32_t) override { return false; }
    bool SetFieldSint64(int64_t) override { return false; }
    bool SetFieldFloat32Array(const float *, uint32_t) override { return false; }
    bool SetFieldFloat32(float) override { return false; }
    bool SetFieldFloat64Array(const double *, uint32_t) override { return false; }
    bool SetFieldFloat64(double) override { return false; }
    bool SetFieldString(const cIGZString *) override { return false; }
    bool SetFieldResKey(const cGZPersistResourceKey *) override { return false; }
    bool SetFieldVariant(const cRZVariant *) override { return false; }
    bool SetFieldVoid(const void *, uint32_t) override { return false; }
    uint32_t GetSize() override { return static_cast<uint32_t>(mData.size()); }
    bool SetSize(uint32_t) override { return false; }
    uint32_t GetPosition() override { return static_cast<uint32_t>(mPos); }
    bool SeekAbsolute(uint32_t) override { return false; }
    bool SeekRelative(int32_t) override { return false; }
    bool GetFieldBlob(void *, uint32_t, uint32_t) override { return false; }
    bool SetFieldBlob(const void *, uint32_t, uint32_t) override { return false; }
    cIGZOStream *SetFieldStringThenOStream(const cIGZString *) override { return nullptr; }
    cIGZOStream *GetOStream(uint32_t) override { return nullptr; }
    cIGZIStream *GetFieldStringThenIStream(cIGZString *) override { return nullptr; }

    std::string mData;
    size_t mPos = 0;
};

// Recording fake cIGZWinKeyAccelerator for RegisterResources (slot 3).
class FakeAccelerator : public cIGZWinKeyAccelerator {
public:
    std::vector<std::pair<uint32_t, cGZMessage>> added;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return false; }
    bool Shutdown() override { return false; }
    bool AddKey(uint32_t keyCombination, const cGZMessage &message) override
    {
        added.emplace_back(keyCombination, message);
        return true;
    }
    bool AddKeyMessageId(uint32_t, uint32_t) override { return false; }
    bool RemoveKey(uint32_t) override { return false; }
    bool IsKeyAccelerated(uint32_t, bool, bool) override { return false; }
    bool TranslateKeyToMessage(uint32_t, uint32_t, bool, cGZMessage *) override { return false; }
    bool TranslateKeyToMessageId(uint32_t, uint32_t, bool, uint32_t *) override { return false; }
    bool TranslateMessageToMessage(const WindowMessage &, cGZMessage *) override { return false; }
    bool TranslateMessageToMessageId(const WindowMessage &, uint32_t *) override { return false; }
    uint32_t GetKeysForMessage(uint32_t, uint32_t *, uint32_t *) override { return 0; }
    bool ProcessKeyMessage(const WindowMessage &) override { return false; }
};

template <class Fn> Fn ImageFn(const difftest::Context &ctx, uint32_t rva)
{
    void *addr = ctx.image.At(rva);
    Fn fn = nullptr;
    std::memcpy(&fn, &addr, sizeof(fn));
    return fn;
}

// Creates an original-side cRZWinKeyAcceleratorRes via cGZWinKeyAcceleratorResFactory::vf9 (0x9bd3c0).
cRZWinKeyAcceleratorRes *OrigCreateRes(const difftest::Context &ctx)
{
    uint32_t dummyFactory = 0;
    void *out = nullptr;
    auto fn = ImageFn<bool(__thiscall *)(void *, uint32_t, uint32_t, void **)>(ctx, kRvaFactoryCreateResource);
    fn(&dummyFactory, kResourceTypeKeyAccel, cIGZWinKeyAcceleratorRes::kIid, &out);
    return static_cast<cRZWinKeyAcceleratorRes *>(out);
}

bool MapsEqual(const std::map<uint32_t, cGZMessage> &a, const std::map<uint32_t, cGZMessage> &b)
{
    if (a.size() != b.size()) return false;
    auto ia = a.begin();
    auto ib = b.begin();
    for (; ia != a.end(); ++ia, ++ib) {
        if (ia->first != ib->first) return false;
        if (std::memcmp(&ia->second, &ib->second, sizeof(cGZMessage)) != 0) return false;
    }
    return true;
}

uint32_t gTrapHits = 0;
uint32_t gAddRefStubHits = 0;

uint32_t __fastcall StubAddRef(void *, void *)
{
    return ++gAddRefStubHits;
}

} // namespace

DIFF_TEST(RZWinKeyAcceleratorRes_ReadLine, 0x9bd4c0)
{
    auto orig = ImageFn<bool(__stdcall *)(cIGZPersistDBSerialRecord *, std::string *)>(ctx, kRvaResReadLine);

    const std::string inputs[] = {
        "",
        "\r\n\r\n\n\r",
        "single line without newline",
        "line1\nline2\r\n\r\nline3\rline4\n",
        "a very long line exceeding sixteen bytes for small string optimization growth test\r\n"
        "second very long line exceeding thirty two bytes to trigger multiple reallocations!\n",
    };

    for (const std::string &in : inputs) {
        FakeSerialRecord recA(in);
        FakeSerialRecord recB(in);
        std::string lineA("preset_garbage_for_clear_check");
        std::string lineB = lineA;
        for (;;) {
            bool ra = orig(&recA, &lineA);
            bool rb = cRZWinKeyAcceleratorRes::ReadLine(&recB, &lineB);
            if (ra != rb || lineA != lineB || recA.mPos != recB.mPos) {
                return ctx.Fail("ReadLine mismatch");
            }
            if (!ra) break;
        }
    }
    return;
}

DIFF_TEST(RZWinKeyAcceleratorRes_ReadParser, 0x9bd720)
{
    // Exhaustively tests every key name, modifier, comment, double-'=', quote truncation, RHS field, and fallback.
    const std::string kScript =
        "; semicolon comment = 0x100\n"
        "// slash comment = 0x101\n"
        "   \t  \r\n"
        "no_hex_on_this_line = 1234\n"
        "no_equals_0x1234\n"
        "a = 0x1001 10 -20 0xdeadbeef 99999 \"trailing comment ignored\n"
        "A = 0x9999\n" // duplicate key: first wins
        "0 = 0x1002 \" 777\n" // quote truncation before 2nd numeric field
        "z up = 0x1003 -9999999999 2 3\n" // negative underflow distinguishes strtol vs strtoul
        "x down = 0x1004\n" // ORIGINAL-BUG fallthrough: sets VK_DOWN (0x28)
        "control shift alt b = 0x1005 -1 0x20 077 junk\n"
        "all c = 0x1006 42\n"
        "all up d = 0x1007\n"
        "control = 0x1008\n"
        "shift = 0x1009\n"
        "alt = 0x100a\n"
        "unknown_only_token = 0x100b\n"
        "= = 0x100c\n"
        "shift = = 0x100d\n"
        "==0x100e\n"
        "a // midcomment = 0x100f\n"
        "0x4a = 0x1010 12abc 99\n" // partial numeric token rejected by endPtr check
        "75 = 0x1011\n"
        "numlock = 0x2001\n"
        "capslock = 0x2002\n"
        "scrolllock = 0x2003\n"
        "back = 0x2004\n"
        "tab = 0x2005\n"
        "return = 0x2006\n"
        "shift enter = 0x2007\n"
        "pause = 0x2008\n"
        "break = 0x2009\n"
        "shift cancel = 0x200a\n"
        "esc = 0x200b\n"
        "space = 0x200c\n"
        "pageup = 0x200d\n"
        "pagedown = 0x200e\n"
        "end = 0x200f\n"
        "home = 0x2010\n"
        "left = 0x2011\n"
        "up = 0x2012\n"
        "right = 0x2013\n"
        "down = 0x2014\n"
        "printscreen = 0x2015\n"
        "insert = 0x2016\n"
        "delete = 0x2017\n"
        "help = 0x2018\n"
        "` = 0x2020\n"
        "shift ~ = 0x2021\n"
        "- = 0x2022\n"
        "shift _ = 0x2023\n"
        "+ = 0x2024\n"
        "[ = 0x2025\n"
        "shift { = 0x2026\n"
        "] = 0x2027\n"
        "shift } = 0x2028\n"
        "\\ = 0x2029\n"
        "shift | = 0x202a\n"
        ";key = 0x202b\n"
        ": = 0x202c\n"
        "shift semicolon = 0x202d\n"
        "' = 0x202e\n"
        "shift \" = 0x202f\n"
        ", = 0x2030\n"
        "shift < = 0x2031\n"
        ". = 0x2032\n"
        "shift > = 0x2033\n"
        "/ = 0x2034\n"
        "shift ? = 0x2035\n"
        "f1 = 0x2040\n"
        "f12 = 0x2041\n"
        "fx = 0x2042\n"
        "numpad0 = 0x2050\n"
        "numpad9 = 0x2051\n"
        "numpad* = 0x2052\n"
        "numpad+ = 0x2053\n"
        "numpad- = 0x2054\n"
        "numpad. = 0x2055\n"
        "numpad/ = 0x2056\n"
        "numpad = 0x2057\n"
        "numpadfoo = 0x2058\n";

    cRZWinKeyAcceleratorRes *a = OrigCreateRes(ctx);
    auto *b = new cRZWinKeyAcceleratorRes();
    b->AddRef();

    FakeSerialRecord recA(kScript);
    FakeSerialRecord recB(kScript);

    auto readA = ReadVTableSlot<bool(__thiscall *)(void *, cIGZPersistDBSerialRecord *)>(a, 4);
    auto readB = ReadVTableSlot<bool(__thiscall *)(void *, cIGZPersistDBSerialRecord *)>(b, 4);
    if (readA(a, &recA) != readB(b, &recB)) return ctx.Fail("Read return mismatch");
    if (!MapsEqual(a->mAccelerators, b->mAccelerators)) return ctx.Fail("Read parsed map mismatch");
    if (b->mAccelerators.size() < 60) return ctx.Fail("Read parsed unexpectedly few entries");

    // RegisterResources (0x9bd670) on the populated maps
    FakeAccelerator accA, accB;
    auto regA = ReadVTableSlot<bool(__thiscall *)(void *, cIGZWinKeyAccelerator *)>(a, 3);
    auto regB = ReadVTableSlot<bool(__thiscall *)(void *, cIGZWinKeyAccelerator *)>(b, 3);
    if (regA(a, &accA) != regB(b, &accB)) return ctx.Fail("RegisterResources return mismatch");
    if (accA.added.size() != accB.added.size() || accB.added.size() != b->mAccelerators.size()) {
        return ctx.Fail("RegisterResources count mismatch");
    }
    for (size_t i = 0; i < accA.added.size(); ++i) {
        if (accA.added[i].first != accB.added[i].first ||
            std::memcmp(&accA.added[i].second, &accB.added[i].second, sizeof(cGZMessage)) != 0) {
            return ctx.Fail("RegisterResources entry mismatch");
        }
    }

    // Release both (exercises 0x9bd36f -> 0x9bd380 deleting destructor)
    a->Release();
    b->Release();
    return;
}

DIFF_TEST(RZWinKeyAcceleratorRes_Slots, 0x9bd640)
{
    // Exercises every slot of both vtables (+0: 0xe60cc0, 9 slots; +4: 0xe60ce8, 13 slots) through both tables.
    // Covers 0x9bd640 0x9bd667 0x9bd670 0x9bd490 0x9bd380 0x9bd36f + inherited 0x4f3d80 0x47d410.
    cRZWinKeyAcceleratorRes *a = OrigCreateRes(ctx);
    auto *b = new cRZWinKeyAcceleratorRes();
    b->AddRef();

    cGZPersistResource *resA = a->ResourceFace();
    cGZPersistResource *resB = b->ResourceFace();

    // +0 slot 0 & +4 slot 0: QueryInterface for kIid, cIGZPersistResource::kIid, 1, unknown
    const uint32_t iids[] = {cIGZWinKeyAcceleratorRes::kIid, cGZPersistResource::kIid, 1u, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        void *oA = nullptr, *oB = nullptr;
        bool r0A = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(a, 0)(a, iid, &oA);
        bool r0B = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(b, 0)(b, iid, &oB);
        if (r0A != r0B || a->mRefCount != b->mRefCount) return ctx.Fail("+0 QI mismatch");
        if (r0A) {
            ptrdiff_t offA = static_cast<uint8_t *>(oA) - reinterpret_cast<uint8_t *>(a);
            ptrdiff_t offB = static_cast<uint8_t *>(oB) - reinterpret_cast<uint8_t *>(b);
            if (offA != offB) return ctx.Fail("+0 QI face offset mismatch");
        }

        void *fA = nullptr, *fB = nullptr;
        bool r4A = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(resA, 0)(resA, iid, &fA);
        bool r4B = ReadVTableSlot<bool(__thiscall *)(void *, uint32_t, void **)>(resB, 0)(resB, iid, &fB);
        if (r4A != r4B || a->mRefCount != b->mRefCount) return ctx.Fail("+4 QI mismatch");
        if (r4A) {
            ptrdiff_t offA = static_cast<uint8_t *>(fA) - reinterpret_cast<uint8_t *>(a);
            ptrdiff_t offB = static_cast<uint8_t *>(fB) - reinterpret_cast<uint8_t *>(b);
            if (offA != offB) return ctx.Fail("+4 QI face offset mismatch");
        }
    }

    // +0 slot 1/2 and +4 slot 1/2: AddRef / Release
    if (ReadVTableSlot<uint32_t(__thiscall *)(void *)>(a, 1)(a) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(b, 1)(b) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 1)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 1)(resB) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(a, 2)(a) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(b, 2)(b) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 2)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 2)(resB)) {
        return ctx.Fail("AddRef/Release slot mismatch");
    }

    // +0 slot 3: RegisterResources (empty)
    FakeAccelerator accA, accB;
    if (ReadVTableSlot<bool(__thiscall *)(void *, cIGZWinKeyAccelerator *)>(a, 3)(a, &accA) !=
        ReadVTableSlot<bool(__thiscall *)(void *, cIGZWinKeyAccelerator *)>(b, 3)(b, &accB)) {
        return ctx.Fail("+0 slot 3 mismatch");
    }

    // +0 slot 5, 6, 8: Write, UnidentifiedSlot6, UnidentifiedSlot8 (all folded 0x18a7a0 -> false)
    if (ReadVTableSlot<bool(__thiscall *)(void *, cIGZPersistDBSerialRecord *)>(a, 5)(a, nullptr) !=
            ReadVTableSlot<bool(__thiscall *)(void *, cIGZPersistDBSerialRecord *)>(b, 5)(b, nullptr) ||
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(a, 6)(a, 0x1234u) !=
            ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(b, 6)(b, 0x1234u) ||
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(a, 8)(a, 0x5678u) !=
            ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(b, 8)(b, 0x5678u)) {
        return ctx.Fail("+0 slots 5/6/8 mismatch");
    }

    // +0 slot 7: GetClassName (0x9bd490)
    cRZString nameA("old"), nameB("old");
    if (ReadVTableSlot<bool(__thiscall *)(void *, cIGZString *)>(a, 7)(a, &nameA) !=
            ReadVTableSlot<bool(__thiscall *)(void *, cIGZString *)>(b, 7)(b, &nameB) ||
        nameA.mString != nameB.mString || nameB.mString != "cRZWinKeyAcceleratorRes") {
        return ctx.Fail("+0 slot 7 GetClassName mismatch");
    }

    // +4 slots 3..11: cGZPersistResource key getters/setters & GetRefCount (including 0x4f3d80 & 0x47d410)
    cGZPersistResourceKey k{0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
    if (ReadVTableSlot<bool(__thiscall *)(void *, const cGZPersistResourceKey &)>(resA, 4)(resA, k) !=
            ReadVTableSlot<bool(__thiscall *)(void *, const cGZPersistResourceKey &)>(resB, 4)(resB, k) ||
        std::memcmp(&a->mKey, &b->mKey, sizeof(k)) != 0) {
        return ctx.Fail("+4 slot 4 SetKey mismatch");
    }
    if (ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resA, 8)(resA, 0xaaaa1111u) !=
            ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resB, 8)(resB, 0xaaaa1111u) ||
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resA, 9)(resA, 0xbbbb2222u) !=
            ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resB, 9)(resB, 0xbbbb2222u) ||
        ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resA, 10)(resA, 0xcccc3333u) !=
            ReadVTableSlot<bool(__thiscall *)(void *, uint32_t)>(resB, 10)(resB, 0xcccc3333u)) {
        return ctx.Fail("+4 slots 8/9/10 mismatch");
    }
    cGZPersistResourceKey gotA{}, gotB{};
    ReadVTableSlot<void(__thiscall *)(void *, cGZPersistResourceKey *)>(resA, 3)(resA, &gotA);
    ReadVTableSlot<void(__thiscall *)(void *, cGZPersistResourceKey *)>(resB, 3)(resB, &gotB);
    if (std::memcmp(&gotA, &gotB, sizeof(gotA)) != 0 ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 5)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 5)(resB) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 6)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 6)(resB) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 7)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 7)(resB) ||
        ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resA, 11)(resA) !=
            ReadVTableSlot<uint32_t(__thiscall *)(void *)>(resB, 11)(resB)) {
        return ctx.Fail("+4 getter slots mismatch");
    }

    // Drain extra refs and destroy via +4 slot 12 deleting destructor (flags = 1)
    while (a->mRefCount > 1) a->Release();
    while (b->mRefCount > 1) b->Release();
    a->Release();
    b->Release();
    return;
}

DIFF_TEST(RZWinKeyAcceleratorRes_Adapters, 0x9bd380)
{
    // Tests every hooked adapter in cRZWinKeyAcceleratorResAdapters on an original-built object whose vtables
    // are replaced with trap tables, proving no adapter dispatches back through its own slot.
    void *trapVt0[kPrimarySlots];
    void *trapVt4[kResourceSlots];
    const unsigned words0[kPrimarySlots] = {2, 0, 0, 1, 1, 1, 1, 1, 1};
    const unsigned words4[kResourceSlots] = {2, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0, 1};
    for (unsigned s = 0; s < kPrimarySlots; ++s) trapVt0[s] = shape::TrapFor<shape::Count<gTrapHits>>(words0[s]);
    for (unsigned s = 0; s < kResourceSlots; ++s) trapVt4[s] = shape::TrapFor<shape::Count<gTrapHits>>(words4[s]);
    // Slot 1 (AddRef) is legitimately called virtually by QueryInterface (0x9bd65f).
    void *addRefStub = nullptr;
    auto stubPtr = &StubAddRef;
    std::memcpy(&addRefStub, &stubPtr, sizeof(addRefStub));
    trapVt0[1] = addRefStub;
    trapVt4[1] = addRefStub;

    {
        difftest::AllocationCounter ac;
        {
            cRZWinKeyAcceleratorRes *obj = OrigCreateRes(ctx);
            WriteVTablePtr(obj, 0, trapVt0);
            WriteVTablePtr(obj, cRZWinKeyAcceleratorRes::kResourceOffset, trapVt4);
            gTrapHits = 0;
            gAddRefStubHits = 0;

            void *out = nullptr;
            if (!cRZWinKeyAcceleratorResAdapters::QueryInterface(obj, nullptr, cIGZWinKeyAcceleratorRes::kIid, &out) ||
                out != obj || gAddRefStubHits != 1) {
                return ctx.Fail("adapter QueryInterface failed");
            }
            if (!cRZWinKeyAcceleratorResAdapters::FaceQueryInterface(obj->ResourceFace(), nullptr,
                                                                     cGZPersistResource::kIid, &out) ||
                out != obj->ResourceFace() || gAddRefStubHits != 2) {
                return ctx.Fail("adapter FaceQueryInterface failed");
            }

            FakeSerialRecord rec("a = 0x1234\n");
            if (!cRZWinKeyAcceleratorResAdapters::Read(obj, nullptr, &rec) || obj->mAccelerators.size() != 1) {
                return ctx.Fail("adapter Read failed");
            }

            FakeAccelerator acc;
            if (!cRZWinKeyAcceleratorResAdapters::RegisterResources(obj, nullptr, &acc) || acc.added.size() != 1) {
                return ctx.Fail("adapter RegisterResources failed");
            }

            cRZString name;
            if (!cRZWinKeyAcceleratorResAdapters::GetClassName(obj, nullptr, &name) ||
                name.mString != "cRZWinKeyAcceleratorRes") {
                return ctx.Fail("adapter GetClassName failed");
            }

            if (cRZWinKeyAcceleratorResAdapters::FaceDeletingDestructor(obj->ResourceFace(), nullptr, 1u) != obj) {
                return ctx.Fail("adapter FaceDeletingDestructor failed");
            }
            if (gTrapHits != 0) return ctx.Fail("adapter dispatched through trap vtable");
        }
        if (ac.Blocks() != 0) return ctx.Fail("adapter test leaked block");
    }

    // Verify FaceDeletingDestructor(flags=1) and DeletingDestructor(flags=1) actually free the 0x28 object block.
    {
        difftest::AllocationCounter ac;
        cRZWinKeyAcceleratorRes *obj = OrigCreateRes(ctx);
        WriteVTablePtr(obj, 0, trapVt0);
        WriteVTablePtr(obj, cRZWinKeyAcceleratorRes::kResourceOffset, trapVt4);
        if (cRZWinKeyAcceleratorResAdapters::FaceDeletingDestructor(obj->ResourceFace(), nullptr, 1u) != obj) {
            return ctx.Fail("adapter FaceDeletingDestructor(1) failed");
        }
        if (ac.Blocks() != 0) return ctx.Fail("adapter FaceDeletingDestructor(1) leaked block");
    }
    {
        difftest::AllocationCounter ac;
        cRZWinKeyAcceleratorRes *obj2 = OrigCreateRes(ctx);
        WriteVTablePtr(obj2, 0, trapVt0);
        WriteVTablePtr(obj2, cRZWinKeyAcceleratorRes::kResourceOffset, trapVt4);
        if (cRZWinKeyAcceleratorResAdapters::DeletingDestructor(obj2, nullptr, 1u) != obj2) {
            return ctx.Fail("adapter DeletingDestructor(1) failed");
        }
        if (ac.Blocks() != 0) return ctx.Fail("adapter DeletingDestructor(1) leaked block");
    }
    if (gTrapHits != 0) return ctx.Fail("DeletingDestructor dispatched through trap vtable");

    return;
}

// ---- cGZWinKeyAcceleratorResFactory: the persist resource factory that makes them ----

namespace {

constexpr vtpair::Entry kFactoryPairs[] = {
    {"cGZWinKeyAcceleratorResFactory", cGZWinKeyAcceleratorResFactory::kVTable, &cGZWinKeyAcceleratorResFactory::OwnVTable},
};
REGISTER_VT_PAIRS(kFactoryPairs);

using ResFactory = cGZWinKeyAcceleratorResFactory;

void *MakeResFactory(const difftest::Context &ctx, int side)
{
    return side == 0 ? ctx.Original<void *(__cdecl *)()>(0x9b3190)() : ResFactory::Create();
}

// A resource whose primary table answers slots 4 (read) and 5 (write), and says what it was asked.
struct RecordingResource {
    static bool __fastcall Read(void *self, void *, void *record) { return Asked(self, 4, record); }
    static bool __fastcall Write(void *self, void *, void *record) { return Asked(self, 5, record); }
    static bool Asked(void *self, uint32_t slot, void *record)
    {
        auto *const resource = static_cast<RecordingResource *>(self);
        resource->slot = slot;
        resource->record = record;
        ++resource->calls;
        return resource->answer;
    }
    RecordingResource(bool answers, uint32_t &trapped) : answer(answers)
    {
        gFactoryTraps = &trapped;
        for (void *&entry : table) entry = reinterpret_cast<void *>(&Trap);
        table[4] = reinterpret_cast<void *>(&Read);
        table[5] = reinterpret_cast<void *>(&Write);
    }
    static bool __fastcall Trap(void *, void *, void *) { return ++*gFactoryTraps, false; }
    static inline uint32_t *gFactoryTraps = nullptr;

    void *const *vtable = table;
    void *const *resourceFace = nullptr; // +4: what the factory is handed
    void *table[kPrimarySlots];
    void *record = nullptr;
    uint32_t slot = 0, calls = 0;
    bool answer;
};

} // namespace

DIFF_TEST(cGZWinKeyAcceleratorResFactory_Create, 0x9b3190)
{
    factoryfx::Run(ctx, {.label = "cGZWinKeyAcceleratorResFactory",
                         .rva = 0x9b3190,
                         .ours = []() -> void * { return ResFactory::Create(); },
                         .size = sizeof(ResFactory),
                         .face = 0,
                         .tables = {{0, ResFactory::kVTable}},
                         .pointers = {0xc},
                         .ids = {cGZPersistResourceFactory::kIdFactory, 1}});
}

// Slot 9 (0x9bd3c0): the resource asked for by its own interface, its resource face's and the unknown one; an interface
// it does not answer (the resource is left behind, on both sides); and another type.
DIFF_TEST(cGZWinKeyAcceleratorResFactory_CreateResource, 0x9bd3c0)
{
    constexpr uint32_t kIds[] = {cIGZWinKeyAcceleratorRes::kIid, cGZPersistResource::kIid, 1u, 0x7badbeefu};
    uint32_t made = 0, refused = 0, unanswered = 0;
    for (uint32_t seed : fuzz::Seeds(48)) {
        std::mt19937 rng(seed);
        const uint32_t type = rng() % 3 ? ResFactory::kResourceType : rng() % 2 ? uint32_t(rng()) : 0u;
        const uint32_t iid = kIds[seed % 4];
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side([] {}, [&] {
                heappoison::Scope poison(ctx, 0xcd);
                void *const factory = MakeResFactory(ctx, side);
                difftest::AllocationCounter heap;
                void *resource = reinterpret_cast<void *>(uintptr_t(0xcdcdcdcd));
                const bool answered = factoryfx::Slot<bool>(factory, 9, type, iid, &resource);
                const bool stored = answered || type != ResFactory::kResourceType;
                drawfx::Note("answer", {answered, stored ? drawfx::Ptr(resource) : drawfx::P(resource)});
                drawfx::Note("heap", {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
                if (answered) {
                    auto *const object = static_cast<uint8_t *>(resource) - (iid == cIGZWinKeyAcceleratorRes::kIid ? 0 : 4);
                    const vtpair::Side vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
                    if (!vtpair::IsTableOf(vtpair::WordAt(object), vtSide, 0xe60cc0) ||
                        !vtpair::IsTableOf(vtpair::WordAt(object, 4), vtSide, 0xe60ce8))
                        ctx.Fail("CreateResource seed %u side %d: the resource's tables", seed, side);
                    factoryfx::NoteObject(object, sizeof(cRZWinKeyAcceleratorRes), {0x20}, 0xcd);
                    drawfx::Note("Release", factoryfx::Slot<uint32_t>(resource, 2));
                    drawfx::Note("heap after", {uint32_t(heap.Blocks()), uint32_t(heap.Bytes())});
                    ++made;
                } else {
                    ++(type == ResFactory::kResourceType ? unanswered : refused);
                }
                heap.Stop();
                factoryfx::Slot<uint32_t>(factory, 2);
            });
            logs[side] = std::move(out.first);
            errors.insert(errors.end(), out.second.begin(), out.second.end());
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "CreateResource", seed, errors)) return;
    }
    fuzz::RequireOccurred(ctx, "a resource made", made);
    fuzz::RequireOccurred(ctx, "another type refused", refused);
    fuzz::RequireOccurred(ctx, "an interface the resource does not answer", unanswered);
}

// Slots 10 (0x9bd6f0) and 11 (0x9beb10): the resource, from its face at +4, is asked to read or write the record.
DIFF_TEST(cGZWinKeyAcceleratorResFactory_Records, 0x9bd6f0, 0x9beb10)
{
    for (uint32_t seed : fuzz::Seeds(16)) {
        const unsigned slot = seed % 2 ? 11 : 10;
        const bool answer = (seed & 2) != 0;
        for (int side = 0; side < 2; ++side) {
            uint32_t trapped = 0;
            RecordingResource resource(answer, trapped);
            uint32_t record = seed;
            void *const factory = MakeResFactory(ctx, side);
            const bool result = factoryfx::Slot<bool>(factory, slot, static_cast<void *>(&resource.resourceFace),
                                                      static_cast<void *>(&record));
            factoryfx::Slot<uint32_t>(factory, 2);
            ++ctx.cases;
            if (result != answer || resource.calls != 1 || resource.slot != slot - 6 || resource.record != &record || trapped)
                ctx.Fail("slot %u seed %u side %d: answered %d, %u calls (the last to slot %u), %u traps", slot, seed, side,
                         result, resource.calls, resource.slot, trapped);
        }
    }
}

// Slot 7, the folded deleting destructor 0x9b3010 (ours in our table): flag 0 keeps the block, 1 frees it.
DIFF_TEST(cGZWinKeyAcceleratorResFactory_DeletingDestructor, 0x9b3010)
{
    for (uint32_t flags : {0u, 1u}) {
        long long left[2];
        for (int side = 0; side < 2; ++side) {
            difftest::AllocationCounter heap;
            void *const factory = MakeResFactory(ctx, side);
            if (factoryfx::Slot<void *>(factory, 7, flags) != factory)
                ctx.Fail("deleting destructor side %d: did not return the object", side);
            heap.Stop();
            left[side] = heap.Bytes();
            if (!flags) ::operator delete(factory);
        }
        ++ctx.cases;
        if (left[0] != left[1] || left[1] != (flags ? 0 : (long long)(sizeof(ResFactory))))
            ctx.Fail("deleting destructor, flags %u: %lld bytes left, ours %lld", flags, left[0], left[1]);
    }
}
