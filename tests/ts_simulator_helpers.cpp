// Differential tests for the three tiny sim-core helpers owned by cTSSimulator (lane 261219s):
//   - cTSExpenseReport (0x30 bytes, vtable 0xdcb674): 0x499870 ctor, 0x4998d0 dtor, 0x499910 deleting dtor,
//     0x499990 Create, 0x499a40 QI, 0x148fb0 AddRef (verified in cRZFastCompression3), 0x451970 Release
//     (shared_vf_451970, unhooked), 0x499a80 Add, 0x499a10 Get, 0x499a70 Set, 0x499940 Clear, 0x4998e0 CopyFrom,
//     0x499a30 GetIncome, 0x499a20 GetExpense.
//   - cAgeSimsCheat (0xc bytes, vtable 0xdcf8e0): 0x517b60 Create, 0x514fc0 Execute, 0x51c510 GetName,
//     0x514fa0 GetDescription (inherited cCheatCommand slots + deleting dtor 0x3a0650 exercised through our vtable).
//   - cFBACheat (0xc bytes, vtable 0xdcf828): 0x518dd0 Create, 0x515090 Execute, 0x51c520 GetName,
//     0x514fb0 GetDescription (inherited cCheatCommand slots + deleting dtor 0x3a0650 exercised through our vtable).
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cArguments.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZString.h"
#include "ts/cAgeSimsCheat.h"
#include "ts/cFBACheat.h"
#include "ts/cTSExpenseReport.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSExpenseReport_vftable;
extern "C" const uint8_t ts2_cAgeSimsCheat_vftable;
extern "C" const uint8_t ts2_cFBACheat_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSExpenseReport_vftable=??_7cTSExpenseReport@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cAgeSimsCheat_vftable=??_7cAgeSimsCheat@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cFBACheat_vftable=??_7cFBACheat@@6B@")

namespace {

const vtpair::Entry kSimHelperPairs[] = {
    {"cTSExpenseReport", cTSExpenseReport::kVTable, []() -> const void * { return &ts2_cTSExpenseReport_vftable; }},
    {"cAgeSimsCheat", cAgeSimsCheat::kVTable, []() -> const void * { return &ts2_cAgeSimsCheat_vftable; }},
    {"cFBACheat", cFBACheat::kVTable, []() -> const void * { return &ts2_cFBACheat_vftable; }},
};
REGISTER_VT_PAIRS(kSimHelperPairs);

template <class Fn> Fn Image(uint32_t rva) { return reinterpret_cast<Fn>(GameAddress<void>(rva)); }

bool IsTable(uint32_t word, int side, uint32_t rva)
{
    return vtpair::IsTableOf(word, side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, rva);
}

bool gFailNew = false;
void *__cdecl MaybeNew(size_t n)
{
    if (gFailNew) return nullptr;
    return ::operator new(n);
}
void *__cdecl MaybeNewNoThrow(size_t n, const std::nothrow_t &) noexcept
{
    if (gFailNew) return nullptr;
    return ::operator new(n);
}
using NewNoThrowFn = void *(__cdecl *)(size_t, const std::nothrow_t &);
void *NewNoThrowTarget()
{
    return reinterpret_cast<void *>(static_cast<NewNoThrowFn>(&::operator new));
}

uint32_t SlotCall(const void *obj, unsigned slot)
{
    void *const *vt = *static_cast<void *const *const *>(obj);
    return reinterpret_cast<uint32_t(__thiscall *)(const void *)>(vt[slot])(obj);
}
uint32_t SlotCall1(const void *obj, unsigned slot, uint32_t a)
{
    void *const *vt = *static_cast<void *const *const *>(obj);
    return reinterpret_cast<uint32_t(__thiscall *)(const void *, uint32_t)>(vt[slot])(obj, a);
}
uint32_t SlotCall2(const void *obj, unsigned slot, uint32_t a, uint32_t b)
{
    void *const *vt = *static_cast<void *const *const *>(obj);
    return reinterpret_cast<uint32_t(__thiscall *)(const void *, uint32_t, uint32_t)>(vt[slot])(obj, a, b);
}

struct ExpenseState {
    bool vtOk = false;
    uint32_t words[11] = {};
    bool operator==(const ExpenseState &o) const
    {
        return vtOk == o.vtOk && std::memcmp(words, o.words, sizeof(words)) == 0;
    }
};

ExpenseState DumpExpense(const void *p, int side)
{
    ExpenseState s{};
    const auto *w = static_cast<const uint32_t *>(p);
    s.vtOk = IsTable(w[0], side, cTSExpenseReport::kVTable);
    std::memcpy(s.words, w + 1, sizeof(s.words));
    return s;
}

// Recording fake cITSExpenseReport for CopyFrom.
class FakeExpenseSource : public cITSExpenseReport {
public:
    int32_t values[kCategoryCount] = {};
    std::vector<uint32_t> calls;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void Add(uint32_t, int32_t) override {}
    int32_t Get(uint32_t category) override
    {
        calls.push_back(category);
        return values[category];
    }
    void Set(uint32_t, int32_t) override {}
    void Clear() override {}
    cITSExpenseReport *CopyFrom(cITSExpenseReport *) override { return this; }
    int32_t GetIncome() override { return 0; }
    int32_t GetExpense() override { return 0; }
};

// Fakes for cAgeSimsCheat and cFBACheat.
struct CheatLog {
    std::vector<std::string> entries;
};
CheatLog *gCheatLog = nullptr;
const char *gPositionalArg = "on";
uint32_t gEvalBoolRet = 0;
int32_t gEvalIntRet = 1;
void *gSettingsReturn = nullptr;

class FakeArgs : public nGZCommandParser::cIArguments {
public:
    void Parse(const char *, uint8_t, uint8_t) override {}
    bool TakeSwitch(const char *) override { return false; }
    const char *const *TakeSwitchArguments(const char *, uint32_t *, uint32_t, uint32_t) override { return nullptr; }
    const char *const *TakeSwitchArgumentsExactly(const char *, uint32_t) override { return nullptr; }
    const char *Argument(uint32_t) override { return nullptr; }
    void GetAll(int32_t *, const char *const **) override {}
    int32_t ArgumentLength(uint32_t) override { return 0; }
    int32_t Count() override { return 0; }
    uint32_t PositionalCount() override { return 1; }
    int32_t SwitchCount() override { return 0; }
    const char *const *Positional(uint32_t *, uint32_t, uint32_t) override { return &gPositionalArg; }
    const char *const *PositionalExactly(uint32_t count) override
    {
        gCheatLog->entries.push_back("pos:" + std::to_string(count));
        return &gPositionalArg;
    }
    bool HasSwitch(const char *) override { return false; }
    int32_t UnusedSwitchCount() override { return 0; }
    void GetUnusedSwitches(nGZCommandParser::NameVector *) override {}
    void CheckSwitchesUsed() override {}
};

struct FakeParser {
    void *const *vt;
};
uint32_t __fastcall ParserEvalBool(FakeParser *, void *, const char *text)
{
    gCheatLog->entries.push_back(std::string("evalBool:") + (text ? text : "<null>"));
    return gEvalBoolRet;
}
int32_t __fastcall ParserEvalInt(FakeParser *, void *, const char *text)
{
    gCheatLog->entries.push_back(std::string("evalInt:") + (text ? text : "<null>"));
    return gEvalIntRet;
}
void *kParserSlots[36] = {};
FakeParser gFakeParser{kParserSlots};

void InitParserFake()
{
    kParserSlots[30] = reinterpret_cast<void *>(&ParserEvalBool); // 0x78 / 4
    kParserSlots[32] = reinterpret_cast<void *>(&ParserEvalInt);  // 0x80 / 4
}

struct FakeSettings {
    void *const *vt;
};
uint32_t __fastcall SettingsAddRef(FakeSettings *, void *)
{
    gCheatLog->entries.push_back("settings:AddRef");
    return 2;
}
uint32_t __fastcall SettingsRelease(FakeSettings *, void *)
{
    gCheatLog->entries.push_back("settings:Release");
    return 1;
}
uint32_t __fastcall SettingsSetProperty(FakeSettings *, void *, const GZServiceString *key, const void *any)
{
    const auto *bytes = static_cast<const uint8_t *>(any);
    gCheatLog->entries.push_back(std::string("setProp:") + key->c_str() + "=" + std::to_string(bytes[4]));
    return 1;
}
void *kSettingsSlots[16] = {};
FakeSettings gFakeSettings{kSettingsSlots};

struct FakeFramework {
    void *const *vt;
};
uint8_t __fastcall FrameworkGetService(FakeFramework *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    gCheatLog->entries.push_back("getSvc:" + std::to_string(clsid) + ":" + std::to_string(iid));
    if (out) *out = gSettingsReturn;
    return gSettingsReturn != nullptr ? 1 : 0;
}
void *kFrameworkSlots[16] = {};
FakeFramework gFakeFramework{kFrameworkSlots};

void InitServiceFakes()
{
    InitParserFake();
    kSettingsSlots[1] = reinterpret_cast<void *>(&SettingsAddRef);
    kSettingsSlots[2] = reinterpret_cast<void *>(&SettingsRelease);
    kSettingsSlots[3] = reinterpret_cast<void *>(&SettingsSetProperty);
    kFrameworkSlots[5] = reinterpret_cast<void *>(&FrameworkGetService);
}

bool SameStr(const char *a, const char *b)
{
    if (!a || !b) return a == b;
    return std::strcmp(a, b) == 0;
}

} // namespace

// Covers 0x499870 0x4998d0 0x499910 0x499940 0x499990 0x4998e0 0x499a10 0x499a20 0x499a30 0x499a40 0x499a70 0x499a80
// 0x451970
DIFF_TEST(TSExpenseReport_CreateAndLifecycle, 0x499990)
{
    svcfx::AllocatorScope allocator;
    shape::CodePatch news{0x824632, shape::CodeOf(&MaybeNew)};
    shape::CodePatch newsOurs{NewNoThrowTarget(), shape::CodeOf(&MaybeNewNoThrow)};
    shape::DeleteRecorder deletes;
    for (int fail = 0; fail < 2; ++fail) {
        gFailNew = (fail != 0);
        void *orig = Image<void *(__cdecl *)()>(0x499990)();
        cTSExpenseReport *ours = cTSExpenseReport::Create();
        if (fail) {
            if (orig != nullptr || ours != nullptr) ctx.Fail("expected null on OOM (fail=%d)", fail);
            continue;
        }
        if (!orig || !ours) {
            ctx.Fail("expected non-null on Create");
            continue;
        }
        if (!(DumpExpense(orig, 0) == DumpExpense(ours, 1))) ctx.Fail("Create state mismatch");

        // Deleting destructor with flags=0 must not free; Release at ref=1 must free.
        SlotCall1(orig, 10, 0);
        SlotCall1(ours, 10, 0);
        if (!(DumpExpense(orig, 0) == DumpExpense(ours, 1))) ctx.Fail("dtor(0) state mismatch");

        // AddRef to 2 then Release back to 1 (no delete), then Release to 0 (delete).
        const uint32_t a0 = SlotCall(orig, 1), a1 = SlotCall(ours, 1);
        const uint32_t b0 = SlotCall(orig, 1), b1 = SlotCall(ours, 1);
        if (a0 != a1 || b0 != b1 || a0 != 1 || b0 != 2) ctx.Fail("AddRef mismatch");
        deletes.Begin();
        const uint32_t r0 = SlotCall(orig, 2);
        const int origDel1 = deletes.Count();
        deletes.Release();
        deletes.Begin();
        const uint32_t r1 = SlotCall(ours, 2);
        const int ourDel1 = deletes.Count();
        deletes.Release();
        if (r0 != r1 || origDel1 != 0 || ourDel1 != 0) ctx.Fail("Release 2->1 mismatch");

        deletes.Begin();
        const uint32_t z0 = SlotCall(orig, 2);
        const int origDel2 = deletes.Count();
        deletes.Release();
        deletes.Begin();
        const uint32_t z1 = SlotCall(ours, 2);
        const int ourDel2 = deletes.Count();
        deletes.Release();
        if (z0 != z1 || z0 != 0 || origDel2 != 1 || ourDel2 != 1) ctx.Fail("Release 1->0 delete mismatch");
    }
    gFailNew = false;

    // Constructor & Destruct directly on prefilled memory (verifies 0x499870 and 0x4998d0).
    alignas(8) uint8_t bufOrig[cTSExpenseReport::kSize], bufOurs[cTSExpenseReport::kSize];
    std::memset(bufOrig, 0xcd, sizeof(bufOrig));
    std::memset(bufOurs, 0xcd, sizeof(bufOurs));
    void *c0 = Image<void *(__thiscall *)(void *)>(0x499870)(bufOrig);
    cTSExpenseReport *c1 = new (bufOurs) cTSExpenseReport();
    if (c0 != bufOrig || c1 != reinterpret_cast<cTSExpenseReport *>(bufOurs)) ctx.Fail("ctor return mismatch");
    if (!(DumpExpense(bufOrig, 0) == DumpExpense(bufOurs, 1))) ctx.Fail("ctor state mismatch");

    // Non-virtual adapter Destruct check on a copy.
    std::memset(bufOrig, 0xab, sizeof(bufOrig));
    std::memset(bufOurs, 0xab, sizeof(bufOurs));
    Image<void(__thiscall *)(void *)>(0x4998d0)(bufOrig);
    cTSExpenseReportAdapters::Destruct(reinterpret_cast<cTSExpenseReport *>(bufOurs), nullptr);
    if (!IsTable(*reinterpret_cast<uint32_t *>(bufOrig), 0, cTSExpenseReport::kVTable) ||
        !IsTable(*reinterpret_cast<uint32_t *>(bufOurs), 1, cTSExpenseReport::kVTable)) {
        ctx.Fail("dtor vtable mismatch");
    }
    if (std::memcmp(bufOrig + 4, bufOurs + 4, cTSExpenseReport::kSize - 4) != 0) ctx.Fail("dtor modified body");
}

DIFF_TEST(TSExpenseReport_Slots, 0x499a80)
{
    svcfx::AllocatorScope allocator;
    std::mt19937 rng(0x499a80u);
    alignas(8) uint8_t bufOrig[cTSExpenseReport::kSize], bufOurs[cTSExpenseReport::kSize];
    alignas(8) uint8_t bufAdap[cTSExpenseReport::kSize];
    std::memset(bufOrig, 0x55, sizeof(bufOrig));
    std::memset(bufOurs, 0x55, sizeof(bufOurs));
    std::memset(bufAdap, 0x55, sizeof(bufAdap));
    Image<void *(__thiscall *)(void *)>(0x499870)(bufOrig);
    new (bufOurs) cTSExpenseReport();
    cTSExpenseReportAdapters::Construct(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr);

    // QueryInterface: iid 1, iid kIid, and foreign iid.
    const uint32_t kIids[] = {0u, 1u, cITSExpenseReport::kIid, cITSExpenseReport::kIid + 1u, 0xffffffffu};
    for (uint32_t iid : kIids) {
        void *o0 = reinterpret_cast<void *>(0x11111111u);
        void *o1 = reinterpret_cast<void *>(0x11111111u);
        void *o2 = reinterpret_cast<void *>(0x11111111u);
        const uint8_t r0 = static_cast<uint8_t>(SlotCall2(bufOrig, 0, iid, reinterpret_cast<uint32_t>(&o0)));
        const uint8_t r1 = static_cast<uint8_t>(SlotCall2(bufOurs, 0, iid, reinterpret_cast<uint32_t>(&o1)));
        const uint8_t r2 = static_cast<uint8_t>(
            cTSExpenseReportAdapters::QueryInterface(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr, iid, &o2));
        if (r0 != r1 || r1 != r2) ctx.Fail("QI return mismatch for iid=0x%x", iid);
        const bool wantHit = (iid == 1u || iid == cITSExpenseReport::kIid);
        if (wantHit && (o0 != bufOrig || o1 != bufOurs || o2 != bufAdap)) ctx.Fail("QI out mismatch for iid=0x%x", iid);
        if (!wantHit && (o0 != o1 || o1 != o2)) ctx.Fail("QI modified out on miss");
    }

    // Exercise Set, Add, Get, GetIncome, GetExpense, Clear across 500 random steps.
    for (uint32_t step = 0; step < 500; ++step) {
        const uint32_t op = rng() % 6;
        const uint32_t cat = rng() % cITSExpenseReport::kCategoryCount;
        const int32_t val = static_cast<int32_t>(rng() % 20001u) - 10000;
        switch (op) {
        case 0:
            SlotCall2(bufOrig, 3, cat, static_cast<uint32_t>(val));
            SlotCall2(bufOurs, 3, cat, static_cast<uint32_t>(val));
            cTSExpenseReportAdapters::Add(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr, cat, val);
            break;
        case 1: {
            const uint32_t g0 = SlotCall1(bufOrig, 4, cat);
            const uint32_t g1 = SlotCall1(bufOurs, 4, cat);
            const uint32_t g2 = static_cast<uint32_t>(
                cTSExpenseReportAdapters::Get(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr, cat));
            if (g0 != g1 || g1 != g2) ctx.Fail("Get mismatch step=%u cat=%u", step, cat);
            break;
        }
        case 2:
            SlotCall2(bufOrig, 5, cat, static_cast<uint32_t>(val));
            SlotCall2(bufOurs, 5, cat, static_cast<uint32_t>(val));
            cTSExpenseReportAdapters::Set(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr, cat, val);
            break;
        case 3:
            if (rng() % 8 == 0) {
                SlotCall(bufOrig, 6);
                SlotCall(bufOurs, 6);
                cTSExpenseReportAdapters::Clear(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr);
            }
            break;
        case 4: {
            const uint32_t i0 = SlotCall(bufOrig, 8);
            const uint32_t i1 = SlotCall(bufOurs, 8);
            const uint32_t i2 = static_cast<uint32_t>(
                cTSExpenseReportAdapters::GetIncome(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr));
            if (i0 != i1 || i1 != i2) ctx.Fail("GetIncome mismatch step=%u", step);
            break;
        }
        case 5: {
            const uint32_t e0 = SlotCall(bufOrig, 9);
            const uint32_t e1 = SlotCall(bufOurs, 9);
            const uint32_t e2 = static_cast<uint32_t>(
                cTSExpenseReportAdapters::GetExpense(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr));
            if (e0 != e1 || e1 != e2) ctx.Fail("GetExpense mismatch step=%u", step);
            break;
        }
        }
        if (!(DumpExpense(bufOrig, 0) == DumpExpense(bufOurs, 1)) ||
            !(DumpExpense(bufOrig, 0) == DumpExpense(bufAdap, 1))) {
            ctx.Fail("state mismatch at step=%u op=%u", step, op);
            break;
        }
    }

    // Targeted per-category check for GetIncome (1,2,8,9 negated) and GetExpense (0,3,4,5,6) and category 7 (neither).
    for (uint32_t cat = 0; cat < cITSExpenseReport::kCategoryCount; ++cat) {
        SlotCall(bufOrig, 6);
        SlotCall(bufOurs, 6);
        const int32_t amount = static_cast<int32_t>(100 + cat * 37);
        SlotCall2(bufOrig, 5, cat, static_cast<uint32_t>(amount));
        SlotCall2(bufOurs, 5, cat, static_cast<uint32_t>(amount));
        if (SlotCall(bufOrig, 8) != SlotCall(bufOurs, 8)) ctx.Fail("GetIncome cat=%u mismatch", cat);
        if (SlotCall(bufOrig, 9) != SlotCall(bufOurs, 9)) ctx.Fail("GetExpense cat=%u mismatch", cat);
    }

    // CopyFrom using a recording fake source; verify return value equals `this` and call order matches.
    FakeExpenseSource src0, src1, src2;
    for (uint32_t i = 0; i < cITSExpenseReport::kCategoryCount; ++i) {
        const int32_t v = static_cast<int32_t>(rng()) - 0x40000000;
        src0.values[i] = src1.values[i] = src2.values[i] = v;
    }
    const uint32_t ret0 = SlotCall1(bufOrig, 7, reinterpret_cast<uint32_t>(&src0));
    const uint32_t ret1 = SlotCall1(bufOurs, 7, reinterpret_cast<uint32_t>(&src1));
    cITSExpenseReport *const ret2 =
        cTSExpenseReportAdapters::CopyFrom(reinterpret_cast<cTSExpenseReport *>(bufAdap), nullptr, &src2);
    if (ret0 != reinterpret_cast<uint32_t>(bufOrig) || ret1 != reinterpret_cast<uint32_t>(bufOurs) ||
        ret2 != reinterpret_cast<cITSExpenseReport *>(bufAdap)) {
        ctx.Fail("CopyFrom return pointer mismatch");
    }
    if (src0.calls != src1.calls || src1.calls != src2.calls) ctx.Fail("CopyFrom call order mismatch");
    if (!(DumpExpense(bufOrig, 0) == DumpExpense(bufOurs, 1)) ||
        !(DumpExpense(bufOrig, 0) == DumpExpense(bufAdap, 1))) {
        ctx.Fail("CopyFrom state mismatch");
    }
}

// Covers 0x517b60 0x514fc0 0x51c510 0x514fa0
DIFF_TEST(AgeSimsCheat_All, 0x514fc0)
{
    svcfx::AllocatorScope allocator;
    InitServiceFakes();
    shape::CodePatch news{0x824632, shape::CodeOf(&MaybeNew)};
    shape::CodePatch newsOurs{NewNoThrowTarget(), shape::CodeOf(&MaybeNewNoThrow)};
    shape::DeleteRecorder deletes;
    uint8_t *const frameworkCell = GameAddress<uint8_t>(0x10c9378);
    void *savedFramework = nullptr;
    std::memcpy(&savedFramework, frameworkCell, 4);

    // OOM check on Create.
    gFailNew = true;
    if (Image<void *(__cdecl *)()>(0x517b60)() != nullptr || cAgeSimsCheat::Create() != nullptr) {
        ctx.Fail("AgeSimsCheat Create expected null on OOM");
    }
    gFailNew = false;

    void *orig = Image<void *(__cdecl *)()>(0x517b60)();
    cAgeSimsCheat *ours = cAgeSimsCheat::Create();
    if (!orig || !ours) {
        ctx.Fail("AgeSimsCheat Create failed");
        return;
    }
    if (!IsTable(*static_cast<uint32_t *>(orig), 0, cAgeSimsCheat::kVTable) ||
        !IsTable(*reinterpret_cast<uint32_t *>(ours), 1, cAgeSimsCheat::kVTable)) {
        ctx.Fail("AgeSimsCheat vtable pair mismatch");
    }

    // GetName / GetDescription / GetHelp / ChecksSwitches / GetLevelOffset.
    if (!SameStr(reinterpret_cast<const char *>(SlotCall(orig, 5)), ours->GetName())) ctx.Fail("GetName mismatch");
    if (!SameStr(reinterpret_cast<const char *>(SlotCall(orig, 10)), ours->GetDescription()))
        ctx.Fail("GetDescription mismatch");
    if (!SameStr(reinterpret_cast<const char *>(SlotCall1(orig, 6, 0)), ours->GetHelp(0))) ctx.Fail("GetHelp mismatch");
    if (static_cast<uint8_t>(SlotCall(orig, 7)) != static_cast<uint8_t>(ours->ChecksSwitches()))
        ctx.Fail("ChecksSwitches mismatch");
    if (SlotCall(orig, 8) != ours->GetLevelOffset()) ctx.Fail("GetLevelOffset mismatch");

    // SetContext / GetParser.
    SlotCall2(orig, 3, reinterpret_cast<uint32_t>(&gFakeParser), 0x12345678u);
    ours->SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&gFakeParser),
                     reinterpret_cast<void *>(0x12345678u));
    if (SlotCall(orig, 11) != reinterpret_cast<uint32_t>(ours->GetParser())) ctx.Fail("GetParser mismatch");

    // Execute across false/true (with junk upper bytes) and arg strings.
    const char *kArgs[] = {"on", "off", "1", "0"};
    const uint32_t kBools[] = {0u, 1u, 0xabcdef00u, 0x12345601u};
    FakeArgs args;
    for (int i = 0; i < 4; ++i) {
        gPositionalArg = kArgs[i];
        gEvalBoolRet = kBools[i];
        gSettingsReturn = &gFakeSettings;
        void *fw = &gFakeFramework;
        std::memcpy(frameworkCell, &fw, 4);

        CheatLog log0, log1;
        gCheatLog = &log0;
        SlotCall1(orig, 4, reinterpret_cast<uint32_t>(&args));
        gCheatLog = &log1;
        ours->Execute(&args);
        gCheatLog = nullptr;
        if (log0.entries != log1.entries) {
            ctx.Fail("AgeSimsCheat Execute log mismatch case=%d (%zu vs %zu)", i, log0.entries.size(),
                     log1.entries.size());
        }
    }

    // Inherited AddRef / QueryInterface / Release / deleting dtor.
    void *q0 = nullptr, *q1 = nullptr;
    if (static_cast<uint8_t>(SlotCall2(orig, 0, cCheatCommand::kIid, reinterpret_cast<uint32_t>(&q0))) !=
            static_cast<uint8_t>(ours->QueryInterface(cCheatCommand::kIid, &q1)) ||
        q0 != orig || q1 != ours) {
        ctx.Fail("AgeSimsCheat QI mismatch");
    }
    deletes.Begin();
    const uint32_t r0 = SlotCall(orig, 2);
    const int d0 = deletes.Count();
    deletes.Release();
    deletes.Begin();
    const uint32_t r1 = ours->Release();
    const int d1 = deletes.Count();
    deletes.Release();
    if (r0 != r1 || r0 != 0 || d0 != 1 || d1 != 1) ctx.Fail("AgeSimsCheat Release delete mismatch");

    std::memcpy(frameworkCell, &savedFramework, 4);
}

// Covers 0x518dd0 0x515090 0x51c520 0x514fb0
DIFF_TEST(FBACheat_All, 0x515090)
{
    svcfx::AllocatorScope allocator;
    InitServiceFakes();
    shape::CodePatch news{0x824632, shape::CodeOf(&MaybeNew)};
    shape::CodePatch newsOurs{NewNoThrowTarget(), shape::CodeOf(&MaybeNewNoThrow)};
    shape::DeleteRecorder deletes;
    uint8_t *const flagOrig = GameAddress<uint8_t>(0x1014414);

    // OOM check on Create.
    gFailNew = true;
    if (Image<void *(__cdecl *)()>(0x518dd0)() != nullptr || cFBACheat::Create() != nullptr) {
        ctx.Fail("FBACheat Create expected null on OOM");
    }
    gFailNew = false;

    void *orig = Image<void *(__cdecl *)()>(0x518dd0)();
    cFBACheat *ours = cFBACheat::Create();
    if (!orig || !ours) {
        ctx.Fail("FBACheat Create failed");
        return;
    }
    if (!IsTable(*static_cast<uint32_t *>(orig), 0, cFBACheat::kVTable) ||
        !IsTable(*reinterpret_cast<uint32_t *>(ours), 1, cFBACheat::kVTable)) {
        ctx.Fail("FBACheat vtable pair mismatch");
    }

    if (!SameStr(reinterpret_cast<const char *>(SlotCall(orig, 5)), ours->GetName())) ctx.Fail("GetName mismatch");
    // cFBACheat's description is a sentence of our own (DEVIATION(prose)): that there is one, other than the game's,
    // with the same option syntax in front, and that the help is it.
    const char *const theirs = reinterpret_cast<const char *>(SlotCall(orig, 10)), *const mine = ours->GetDescription();
    if (!theirs || !mine || std::strcmp(theirs, mine) == 0 || std::strncmp(theirs, mine, std::strlen("[FBA (1-2)]")) != 0)
        ctx.Fail("GetDescription: the syntax differs, or the prose is the game's");
    if (ours->GetHelp(0) != mine) ctx.Fail("GetHelp is not the description");

    SlotCall2(orig, 3, reinterpret_cast<uint32_t>(&gFakeParser), 0u);
    ours->SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(&gFakeParser), nullptr);

    FakeArgs args;
    const int32_t kValues[] = {-1, 0, 1, 2, 3, 0x102, 0x7fffffff};
    const uint8_t kStarts[] = {0u, 0x5au};
    for (uint8_t start : kStarts) {
        for (int32_t val : kValues) {
            *flagOrig = start;
            cFBACheat::UseExperimental() = start;
            gPositionalArg = "arg";
            gEvalIntRet = val;
            CheatLog log0, log1;
            gCheatLog = &log0;
            SlotCall1(orig, 4, reinterpret_cast<uint32_t>(&args));
            const uint8_t out0 = *flagOrig;
            gCheatLog = &log1;
            ours->Execute(&args);
            const uint8_t out1 = cFBACheat::UseExperimental();
            gCheatLog = nullptr;
            if (log0.entries != log1.entries) ctx.Fail("FBACheat Execute log mismatch val=%d", val);
            if (out0 != out1) ctx.Fail("FBACheat flag mismatch val=%d (%u vs %u)", val, out0, out1);
            const uint8_t want = (val == 2) ? 1u : 0u;
            if (out1 != want) ctx.Fail("FBACheat flag value unexpected val=%d got=%u", val, out1);
        }
    }

    // Release to zero frees both.
    SlotCall(orig, 1);
    ours->AddRef();
    deletes.Begin();
    const uint32_t r0 = SlotCall(orig, 2);
    const int d0 = deletes.Count();
    deletes.Release();
    deletes.Begin();
    const uint32_t r1 = ours->Release();
    const int d1 = deletes.Count();
    deletes.Release();
    if (r0 != r1 || r0 != 0 || d0 != 1 || d1 != 1) ctx.Fail("FBACheat Release delete mismatch");
}
