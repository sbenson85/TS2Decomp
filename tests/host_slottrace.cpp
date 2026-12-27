// The runtime receiver map's recorder (src/hook/slottrace.h; a TS2_SLOTTRACE build only: this file is empty in every
// other build). Not a differential test (no original function): rva 0. Slot calls through each helper form, on fake
// objects whose vtables lie in a test-owned array the recorder is armed on (in place of the game image), must record the
// line of the call expression and the column of its object argument, once per distinct (place, class), the slot (-1 for
// a view), and the class as the vtable's offset in the armed range; a receiver whose vtable lies outside is only counted.
// A file-local helper whose object parameter is a SlotObject (as the converted ones in src/ are) records its caller's
// place, through any number of such helpers.
#if TS2_SLOTTRACE
#include "difftest.h"

#include "game/vtable.h"
#include "hook/slottrace.h"

#include <windows.h>

#include <cstdint>
#include <cstring>
#include <vector>

namespace {

// __thiscall bodies for the fake vtables (__fastcall with an unused edx: `this` in ecx, the stack arguments popped).
uint32_t __fastcall Seven(void *, void *) { return 7; }
uint32_t __fastcall PlusOne(void *, void *, uint32_t a) { return a + 1; }
uint32_t __fastcall Sum(void *, void *, uint32_t a, uint32_t b) { return a + b; }
uint32_t __fastcall WhoAmI(void *self, void *) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self) & 0xffff); }

constexpr int kSlots = 8;
constexpr int kClasses = 3;
using Row = void *[kSlots];
// The armed range: kClasses fake vtables. The class of an object is its vtable's offset here (its "rva").
Row gVtables[kClasses];
// A vtable outside the armed range (an object of our own, say): its calls are counted as foreign.
Row gOutside;

void Fill(Row &row)
{
    row[0] = reinterpret_cast<void *>(&Seven);
    row[1] = reinterpret_cast<void *>(&PlusOne);
    row[2] = reinterpret_cast<void *>(&Sum);
    row[3] = reinterpret_cast<void *>(&WhoAmI);
    for (int i = 4; i < kSlots; ++i) row[i] = reinterpret_cast<void *>(&Seven);
}

struct Fake {
    void **vtable;
    uint32_t pad = 0;
};

uint32_t RvaOf(int cls) { return static_cast<uint32_t>(cls * sizeof(Row)); }

using Fn0 = uint32_t(__thiscall *)(void *);
using Fn1 = uint32_t(__thiscall *)(void *, uint32_t);

// File-local helpers of the shapes src/ has (see the conversion in src/: the object parameter is a SlotObject).
// `Call(object, slot, args...)` with a runtime slot, through VirtualSlot (simantics Prim*Common.h, ts/*).
template <typename R, typename... A> inline R Call(SlotObject obj, int slot, A... args)
{
    return VirtualSlot<R(__thiscall *)(void *, A...)>(obj, slot)(const_cast<void *>(static_cast<const void *>(obj)), args...);
}
// `Call<kSlot, R>(object, args...)`, through VirtualCall (sg/cLotImposter*, ts/cTSObjectFolder.cpp...).
template <int kSlot, typename R = uint32_t, typename... A> __forceinline R CallK(SlotObject object, A... args)
{
    return VirtualCall<R(__thiscall *)(void *, A...), kSlot>(object, args...);
}
// A helper built on a helper (cas/cTSSkinCatalog.cpp's EntryMaskMatches on HalfAt): the outer call's place.
template <int Slot> uint32_t WordAt(MutableSlotObject object) { return CallK<Slot>(object); }
template <int Slot> bool WordIs(MutableSlotObject object, uint32_t want) { return WordAt<Slot>(object) == want; }

struct Iface {
    virtual uint32_t __thiscall S0() = 0;
};

struct Record {
    const char *file;
    uint32_t line, column;
    int slot;
    uint32_t rva;
};

void Collect(void *context, const char *file, uint32_t line, uint32_t column, int slot, uint32_t rva)
{
    static_cast<std::vector<Record> *>(context)->push_back({file, line, column, slot, rva});
}

std::vector<Record> Snapshot()
{
    std::vector<Record> out;
    slottrace::Visit(&Collect, &out);
    return out;
}

// How many records at (line, slot), and how many of them have class `rva` (any class: ~0u) and this file.
int Count(const std::vector<Record> &records, uint32_t line, int slot, uint32_t rva = ~0u)
{
    int n = 0;
    for (const Record &r : records)
        if (r.line == line && r.slot == slot && (rva == ~0u || r.rva == rva) && std::strcmp(r.file, __FILE__) == 0) ++n;
    return n;
}

const Record *Find(const std::vector<Record> &records, uint32_t line, int slot)
{
    for (const Record &r : records)
        if (r.line == line && r.slot == slot) return &r;
    return nullptr;
}

struct Armed {
    explicit Armed(difftest::Context &ctx)
    {
        for (Row &row : gVtables) Fill(row);
        Fill(gOutside);
        slottrace::Disarm();
        if (!slottrace::Arm(reinterpret_cast<uintptr_t>(&gVtables[0]), sizeof(gVtables))) ctx.Fail("Arm failed");
    }
    ~Armed() { slottrace::Disarm(); }
};

} // namespace

// Each helper form records its call's line and the class; the column is the object argument's (1-based).
DIFF_TEST(HostSlotTrace_Forms, 0)
{
    Armed armed(ctx);
    Fake a{gVtables[0]}, b{gVtables[1]}, c{gVtables[2]};

    uint32_t sum = 0;
    sum += VirtualCall<Fn0, 0>(&a); const uint32_t lineVirtualCall = __LINE__;
    sum += RawSlot<1>(&b, 41u); const uint32_t lineRawSlot = __LINE__;
    sum += VirtualSlot<Fn1>(&c, 1)(&c, 1u); const uint32_t lineVirtualSlot = __LINE__;
    Iface *view = As<Iface>(&a); const uint32_t lineAs = __LINE__;
    sum += Call<uint32_t>(&b, 2, 3u, 4u); const uint32_t lineCall = __LINE__;
    sum += CallK<0>(&c); const uint32_t lineCallK = __LINE__;
    sum += WordIs<3>(&a, 0) ? 1 : 0; const uint32_t lineNested = __LINE__;
    if (sum != 7 + 42 + 2 + 7 + 7 && sum != 7 + 42 + 2 + 7 + 7 + 1) ctx.Fail("calls returned %u", sum);
    if (view != reinterpret_cast<Iface *>(&a)) ctx.Fail("As changed the pointer");

    const std::vector<Record> records = Snapshot();
    struct Want {
        const char *form;
        uint32_t line;
        int slot;
        uint32_t rva;
    } const wants[] = {
        {"VirtualCall", lineVirtualCall, 0, RvaOf(0)}, {"RawSlot", lineRawSlot, 1, RvaOf(1)},
        {"VirtualSlot", lineVirtualSlot, 1, RvaOf(2)}, {"As", lineAs, slottrace::kViewSlot, RvaOf(0)},
        {"Call", lineCall, 2, RvaOf(1)},               {"Call<kSlot>", lineCallK, 0, RvaOf(2)},
        {"helper on helper", lineNested, 3, RvaOf(0)},
    };
    for (const Want &w : wants) {
        ++ctx.cases;
        if (Count(records, w.line, w.slot, w.rva) != 1)
            ctx.Fail("%s: %d records at line %u slot %d class %x (of %zu)", w.form, Count(records, w.line, w.slot), w.line,
                     w.slot, w.rva, records.size());
    }
    if (records.size() != std::size(wants)) ctx.Fail("%zu records, want %zu", records.size(), std::size(wants));

    // The column: MSVC gives the object argument's, 1-based ("    sum += VirtualCall<Fn0, 0>(&a);": `&a` at 32).
    if (const Record *r = Find(records, lineVirtualCall, 0); !r || r->column != 32)
        ctx.Fail("VirtualCall column %u, want 32", r ? r->column : 0);
    if (const Record *r = Find(records, lineCall, 2); !r || r->column != 27)
        ctx.Fail("Call column %u, want 27", r ? r->column : 0);
    if (const Record *r = Find(records, lineNested, 3); !r || r->column != 22)
        ctx.Fail("nested helper column %u, want 22", r ? r->column : 0);
    const slottrace::Counts counts = slottrace::Read();
    if (counts.tuples != std::size(wants) || counts.foreign != 0 || counts.dropped != 0)
        ctx.Fail("counts %u %u %u", counts.tuples, counts.foreign, counts.dropped);
}

// One record per distinct (place, class): a call that sees two classes has two, a repeated call with one class one, two
// calls on one line differ by column, and a receiver outside the armed range (or a null view) is counted, not recorded.
DIFF_TEST(HostSlotTrace_Distinct, 0)
{
    Armed armed(ctx);
    Fake a{gVtables[0]}, b{gVtables[1]}, a2{gVtables[0]}, out{gOutside};

    Fake *const receivers[] = {&a, &b, &a2, &a, &b};
    uint32_t sum = 0;
    for (Fake *f : receivers) sum += RawSlot<0>(f); const uint32_t lineLoop = __LINE__;
    sum += RawSlot<0>(&a) + RawSlot<0>(&a); const uint32_t lineTwice = __LINE__;
    sum += RawSlot<0>(&out); const uint32_t lineOutside = __LINE__;
    Iface *none = As<Iface>(nullptr); const uint32_t lineNullView = __LINE__;
    Iface *outsideView = As<Iface>(&out); const uint32_t lineOutsideView = __LINE__;
    if (sum != 7 * 8 || none || outsideView != reinterpret_cast<Iface *>(&out)) ctx.Fail("calls returned %u", sum);

    const std::vector<Record> records = Snapshot();
    ++ctx.cases;
    if (Count(records, lineLoop, 0) != 2 || Count(records, lineLoop, 0, RvaOf(0)) != 1 || Count(records, lineLoop, 0, RvaOf(1)) != 1)
        ctx.Fail("loop: %d records, want one per class", Count(records, lineLoop, 0));
    ++ctx.cases;
    if (Count(records, lineTwice, 0) != 2) ctx.Fail("two calls on one line: %d records", Count(records, lineTwice, 0));
    uint32_t columns[2] = {}, n = 0;
    for (const Record &r : records)
        if (r.line == lineTwice && n < 2) columns[n++] = r.column;
    if (n == 2 && (columns[0] == columns[1] || columns[0] == 0 || columns[1] == 0))
        ctx.Fail("two calls on one line share column %u", columns[0]);
    ++ctx.cases;
    if (Count(records, lineOutside, 0) || Count(records, lineNullView, slottrace::kViewSlot) ||
        Count(records, lineOutsideView, slottrace::kViewSlot))
        ctx.Fail("a receiver outside the range was recorded");
    const slottrace::Counts counts = slottrace::Read();
    if (counts.tuples != 4 || counts.foreign != 2 || counts.dropped != 0)
        ctx.Fail("counts %u %u %u, want 4 2 0", counts.tuples, counts.foreign, counts.dropped);
    if (records.size() != 4) ctx.Fail("%zu records, want 4", records.size());

    // Unarmed: nothing is recorded.
    slottrace::Disarm();
    sum += RawSlot<0>(&a);
    if (slottrace::Read().tuples != 0 || !Snapshot().empty()) ctx.Fail("recorded while disarmed");
}

namespace {

// The host range in place of ts2host.exe: two fake vtables of "our own classes".
Row gHostRows[2];

// A class of ours with two bases (real C++ vtables, in this exe's .rdata): a call through the second base passes the
// base subobject, whose first word is the vtable for that base.
struct BaseA {
    virtual uint32_t __thiscall A0() { return 1; }
};
struct BaseB {
    virtual uint32_t __thiscall B0() { return 2; }
};
struct Both : BaseA, BaseB {
    uint32_t __thiscall A0() override { return 3; }
    uint32_t __thiscall B0() override { return 4; }
};

uintptr_t FirstWord(const void *p) { return *static_cast<const uintptr_t *>(p); }

} // namespace

// A receiver whose vtable lies in the host range (and not in the armed one) is recorded with its offset from the host
// base and kHostBit; one outside both is still only counted; without ArmHost the host range is empty; a view records
// the host class too; and with two bases, the vtable the call used (the base subobject's) is the one recorded.
DIFF_TEST(HostSlotTrace_Host, 0)
{
    Armed armed(ctx);
    for (Row &row : gHostRows) Fill(row);
    const uintptr_t hostLo = reinterpret_cast<uintptr_t>(&gHostRows[0]);
    Fake h0{gHostRows[0]}, h1{gHostRows[1]}, g{gVtables[2]}, out{gOutside};

    uint32_t sum = RawSlot<0>(&h1); const uint32_t lineUnarmedHost = __LINE__;
    ++ctx.cases;
    if (Count(Snapshot(), lineUnarmedHost, 0) || slottrace::Read().foreign != 1)
        ctx.Fail("a host-range receiver was recorded before ArmHost (foreign %u)", slottrace::Read().foreign);

    slottrace::ArmHost(hostLo, sizeof(gHostRows));
    sum += RawSlot<0>(&h0); const uint32_t lineHost0 = __LINE__;
    sum += RawSlot<1>(&h1, 1u); const uint32_t lineHost1 = __LINE__;
    sum += RawSlot<0>(&g); const uint32_t lineImage = __LINE__;
    sum += RawSlot<0>(&out); const uint32_t lineOutside = __LINE__;
    Iface *view = As<Iface>(&h1); const uint32_t lineView = __LINE__;
    if (sum != 7 + 7 + 2 + 7 + 7 || view != reinterpret_cast<Iface *>(&h1)) ctx.Fail("calls returned %u", sum);

    const std::vector<Record> records = Snapshot();
    const uint32_t row = static_cast<uint32_t>(sizeof(Row));
    ++ctx.cases;
    if (Count(records, lineHost0, 0, slottrace::kHostBit | 0) != 1) ctx.Fail("host class 0: not recorded with its offset");
    ++ctx.cases;
    if (Count(records, lineHost1, 1, slottrace::kHostBit | row) != 1) ctx.Fail("host class 1: not recorded with its offset");
    ++ctx.cases;
    if (Count(records, lineImage, 0, RvaOf(2)) != 1) ctx.Fail("an image class beside the host range: not its rva");
    ++ctx.cases;
    if (Count(records, lineOutside, 0)) ctx.Fail("a receiver outside both ranges was recorded");
    ++ctx.cases;
    if (Count(records, lineView, slottrace::kViewSlot, slottrace::kHostBit | row) != 1) ctx.Fail("a host view: not recorded");
    const slottrace::Counts counts = slottrace::Read();
    if (counts.tuples != 4 || counts.foreign != 2 || counts.dropped != 0)
        ctx.Fail("counts %u %u %u, want 4 2 0", counts.tuples, counts.foreign, counts.dropped);

    // A real class of ours with two bases, the host range this exe's image.
    HMODULE self = nullptr;
    if (!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                            reinterpret_cast<LPCWSTR>(&FirstWord), &self)) {
        ctx.Fail("no module for this test");
        return;
    }
    const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS *>(reinterpret_cast<const uint8_t *>(self) +
                                                                reinterpret_cast<const IMAGE_DOS_HEADER *>(self)->e_lfanew);
    const uintptr_t base = reinterpret_cast<uintptr_t>(self);
    slottrace::ArmHost(base, nt->OptionalHeader.SizeOfImage);
    Both both;
    BaseB *asB = &both;
    BaseA *asA = &both;
    sum = RawSlot<0>(asB); const uint32_t lineBaseB = __LINE__;
    sum += RawSlot<0>(asA); const uint32_t lineBaseA = __LINE__;
    if (sum != 4 + 3) ctx.Fail("two bases: calls returned %u", sum);
    const std::vector<Record> after = Snapshot();
    const uint32_t offB = static_cast<uint32_t>(FirstWord(asB) - base) | slottrace::kHostBit;
    const uint32_t offA = static_cast<uint32_t>(FirstWord(asA) - base) | slottrace::kHostBit;
    ++ctx.cases;
    if (offA == offB || Count(after, lineBaseB, 0, offB) != 1 || Count(after, lineBaseA, 0, offA) != 1)
        ctx.Fail("two bases: the call through BaseB did not record BaseB's vtable (%x, %x)", offB, offA);
}

// A full table: kMaxTuples distinct tuples are kept; each later new one is counted as dropped (the run's file header
// shows it) and the caller carries on; a tuple already kept is still found, not dropped.
DIFF_TEST(HostSlotTrace_Full, 0)
{
    Armed armed(ctx);
    static const char kFile[] = "full.cpp";
    constexpr uint32_t kOver = 37;
    for (uint32_t i = 0; i < slottrace::kMaxTuples + kOver; ++i) slottrace::Record(kFile, 1 + i / 7, 1 + i % 7, 3, i);
    ++ctx.cases;
    slottrace::Counts c = slottrace::Read();
    if (c.tuples != slottrace::kMaxTuples || c.dropped != kOver)
        ctx.Fail("full: %u tuples %u dropped, want %u %u", c.tuples, c.dropped, slottrace::kMaxTuples, kOver);
    ++ctx.cases;
    slottrace::Record(kFile, 1, 1, 3, 0); // the first one: kept
    slottrace::Record(kFile, 1, 1, 3, 0);
    c = slottrace::Read();
    if (c.tuples != slottrace::kMaxTuples || c.dropped != kOver) ctx.Fail("a kept tuple was dropped (%u)", c.dropped);
    ++ctx.cases;
    std::vector<Record> records = Snapshot();
    if (records.size() != slottrace::kMaxTuples || records.front().line != 1 || records.front().rva != 0 ||
        records.back().rva != slottrace::kMaxTuples - 1)
        ctx.Fail("full: %zu records, in claim order", records.size());
}
#endif
