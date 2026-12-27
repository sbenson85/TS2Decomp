// Differential tests for the three cTSLotInfo free helpers (lane 261213t):
//   0x54a290 LookupObjectBconValue
//   0x55d4d0 LookupLotWeatherConstant
//   0x55d500 GetNeighborhoodInfoSlotValue
#include "difftest.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/BconTable.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "rz/Singleton_20ddfb.h"
#include "code_patch.h"
#include "ts/cTSLotInfo.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace {

struct Event {
    uint32_t kind;
    uint32_t a;
    uint32_t b;
    bool operator==(const Event &o) const { return kind == o.kind && a == o.a && b == o.b; }
};

std::vector<Event> gLog;

void Log(uint32_t kind, uint32_t a = 0, uint32_t b = 0) { gLog.push_back({kind, a, b}); }

// ---- Fakes for 0x54a290 & 0x55d4d0 ----

struct FakeBconTable {
    void **vt;
    int32_t count = 0;
    std::vector<int16_t> values;
    uint32_t refs = 1;
};

uint32_t __fastcall BconAddRef(FakeBconTable *self, void *) { Log(0x101, ++self->refs); return self->refs; }
uint32_t __fastcall BconRelease(FakeBconTable *self, void *) { Log(0x102, --self->refs); return self->refs; }
int32_t __fastcall BconGetCount(FakeBconTable *self, void *) { Log(0x103, static_cast<uint32_t>(self->count)); return self->count; }
int16_t __fastcall BconGetValue(FakeBconTable *self, void *, uint32_t idx)
{
    Log(0x104, idx);
    return idx < self->values.size() ? self->values[idx] : int16_t(0);
}
void __fastcall UnexpectedSlot(void *, void *) { Log(0xdead); }

void *gBconVtbl[16];

struct FakeTuningSource {
    void **vt;
    bool found = false;
    FakeBconTable *table = nullptr;
};

uint8_t __fastcall SourceGetTuningTable(FakeTuningSource *self, void *, uint32_t resId, uint32_t iid, void **out)
{
    Log(0x201, resId, iid);
    if (self->found && self->table) {
        *out = self->table;
        ++self->table->refs;
        return 1;
    }
    *out = nullptr;
    return 0;
}

void *gSourceVtbl[32];

struct FakeObjDef {
    void **vt;
    FakeTuningSource *source = nullptr;
    uint32_t refs = 1;
};

uint32_t __fastcall DefAddRef(FakeObjDef *self, void *) { Log(0x301, ++self->refs); return self->refs; }
uint32_t __fastcall DefRelease(FakeObjDef *self, void *) { Log(0x302, --self->refs); return self->refs; }
void *__fastcall DefGetSimDef(FakeObjDef *self, void *) { Log(0x303); return self->source; }

void *gDefVtbl[24];

struct FakeObjDefTable {
    void **vt;
    FakeObjDef *record = nullptr;
};

void *__fastcall DefTableFindRecord(FakeObjDefTable *self, void *, uint32_t guid)
{
    Log(0x401, guid);
    return self->record;
}

void *gDefTableVtbl[20];

// ---- Fakes for 0x55d500 ----

struct FakeNhoodInfo {
    void **vt;
    uint32_t refs = 1;
    int32_t slotAnswer = 0;
};

uint32_t __fastcall InfoAddRef(FakeNhoodInfo *self, void *) { Log(0x501, ++self->refs); return self->refs; }
uint32_t __fastcall InfoRelease(FakeNhoodInfo *self, void *) { Log(0x502, --self->refs); return self->refs; }
int32_t __fastcall InfoGetSlotValue(FakeNhoodInfo *self, void *, uint32_t idx)
{
    Log(0x503, idx);
    return self->slotAnswer;
}

void *gInfoVtbl[32];

struct FakeNhood {
    void **vt;
    FakeNhoodInfo *info = nullptr;
    uint32_t refs = 1;
};

uint32_t __fastcall NhoodAddRef(FakeNhood *self, void *) { Log(0x601, ++self->refs); return self->refs; }
uint32_t __fastcall NhoodRelease(FakeNhood *self, void *) { Log(0x602, --self->refs); return self->refs; }
void *__fastcall NhoodGetInfo(FakeNhood *self, void *) { Log(0x603); return self->info; }

void *gNhoodVtbl[20];

// ---- Fake TSGlobals ----

struct FakeGlobals {
    void **vt;
    FakeNhood *nhood = nullptr;
    FakeObjDefTable *defTable = nullptr;
};

void *__fastcall GlobalsGetNhood(FakeGlobals *self, void *) { Log(0x701); return self->nhood; }
void *__fastcall GlobalsGetDefTable(FakeGlobals *self, void *) { Log(0x702); return self->defTable; }

void *gGlobalsVtbl[28];
FakeGlobals *gActiveGlobals = nullptr;

cITSGlobals *__cdecl StandTSGlobals() { return reinterpret_cast<cITSGlobals *>(gActiveGlobals); }

void InitVtables()
{
    for (auto &s : gBconVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gBconVtbl[1] = reinterpret_cast<void *>(&BconAddRef);
    gBconVtbl[2] = reinterpret_cast<void *>(&BconRelease);
    gBconVtbl[9] = reinterpret_cast<void *>(&BconGetCount);
    gBconVtbl[11] = reinterpret_cast<void *>(&BconGetValue);

    for (auto &s : gSourceVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gSourceVtbl[29] = reinterpret_cast<void *>(&SourceGetTuningTable);

    for (auto &s : gDefVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gDefVtbl[1] = reinterpret_cast<void *>(&DefAddRef);
    gDefVtbl[2] = reinterpret_cast<void *>(&DefRelease);
    gDefVtbl[18] = reinterpret_cast<void *>(&DefGetSimDef);

    for (auto &s : gDefTableVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gDefTableVtbl[14] = reinterpret_cast<void *>(&DefTableFindRecord);

    for (auto &s : gInfoVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gInfoVtbl[1] = reinterpret_cast<void *>(&InfoAddRef);
    gInfoVtbl[2] = reinterpret_cast<void *>(&InfoRelease);
    gInfoVtbl[29] = reinterpret_cast<void *>(&InfoGetSlotValue);

    for (auto &s : gNhoodVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gNhoodVtbl[1] = reinterpret_cast<void *>(&NhoodAddRef);
    gNhoodVtbl[2] = reinterpret_cast<void *>(&NhoodRelease);
    gNhoodVtbl[15] = reinterpret_cast<void *>(&NhoodGetInfo);

    for (auto &s : gGlobalsVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gGlobalsVtbl[6] = reinterpret_cast<void *>(&GlobalsGetNhood);
    gGlobalsVtbl[24] = reinterpret_cast<void *>(&GlobalsGetDefTable);
}

DIFF_TEST(cTSLotInfo_Helpers, 0x54a290)
{
    // Also reached: LookupLotWeatherConstant (0x55d4d0), GetNeighborhoodInfoSlotValue (0x55d500).
    InitVtables();
    shape::StandIn globalsPatch{0x20ddfbu, &TSGlobals, &StandTSGlobals};

    auto origLookupBcon = ctx.Original<uint8_t(__cdecl *)(uint32_t, uint32_t, int32_t, int16_t *)>(0x54a290);
    auto origLookupWeather = ctx.Original<void(__cdecl *)(int32_t, int16_t *)>(0x55d4d0);
    auto origGetNhoodSlot = ctx.Original<uint8_t(__cdecl *)(uint32_t, int32_t *)>(0x55d500);

    std::mt19937 rng(0x54a290);
    for (int trial = 0; trial < 500; ++trial) {
        const uint32_t guid = rng();
        const uint32_t resId = rng() & 0xffffu;
        const int32_t count = static_cast<int32_t>(rng() % 6);
        const int32_t index = static_cast<int32_t>(rng() % 10) - 2; // covers <0, 0..count-1, ==count, >count
        const bool hasDef = (rng() % 4) != 0;
        const bool hasTable = (rng() % 3) != 0;
        std::vector<int16_t> vals(static_cast<size_t>(count));
        for (int32_t k = 0; k < count; ++k) vals[static_cast<size_t>(k)] = static_cast<int16_t>(rng());
        const uint32_t sentinel = rng();

        // 1) LookupObjectBconValue (0x54a290)
        {
            uint32_t outBufA = sentinel, outBufB = sentinel;
            std::vector<Event> logA, logB;
            bool retA = false, retB = false;
            for (int side = 0; side < 2; ++side) {
                FakeBconTable table{gBconVtbl, count, vals, 1};
                FakeTuningSource source{gSourceVtbl, hasTable, &table};
                FakeObjDef def{gDefVtbl, &source, 1};
                FakeObjDefTable defTable{gDefTableVtbl, hasDef ? &def : nullptr};
                FakeGlobals globals{gGlobalsVtbl, nullptr, &defTable};
                gActiveGlobals = &globals;
                gLog.clear();
                if (side == 0) {
                    retA = origLookupBcon(guid, resId, index, reinterpret_cast<int16_t *>(&outBufA)) != 0;
                    logA = gLog;
                } else {
                    retB = LookupObjectBconValue(guid, resId, index, reinterpret_cast<int16_t *>(&outBufB));
                    logB = gLog;
                }
                if (def.refs != 1 || table.refs != 1)
                    ctx.Fail("0x54a290 refcount leak side=%d def=%u table=%u", side, def.refs, table.refs);
            }
            ++ctx.cases;
            if (retA != retB || outBufA != outBufB || logA != logB) {
                ctx.Fail("0x54a290 mismatch trial=%d ret=(%d,%d) out=(%#x,%#x)", trial, retA, retB, outBufA, outBufB);
                break;
            }
        }

        // 2) LookupLotWeatherConstant (0x55d4d0)
        {
            uint32_t outBufA = sentinel, outBufB = sentinel;
            std::vector<Event> logA, logB;
            for (int side = 0; side < 2; ++side) {
                FakeBconTable table{gBconVtbl, count, vals, 1};
                FakeTuningSource source{gSourceVtbl, hasTable, &table};
                FakeObjDef def{gDefVtbl, &source, 1};
                FakeObjDefTable defTable{gDefTableVtbl, hasDef ? &def : nullptr};
                FakeGlobals globals{gGlobalsVtbl, nullptr, &defTable};
                gActiveGlobals = &globals;
                gLog.clear();
                if (side == 0) {
                    origLookupWeather(index, reinterpret_cast<int16_t *>(&outBufA));
                    logA = gLog;
                } else {
                    LookupLotWeatherConstant(index, reinterpret_cast<int16_t *>(&outBufB));
                    logB = gLog;
                }
            }
            ++ctx.cases;
            if (outBufA != outBufB || logA != logB) {
                ctx.Fail("0x55d4d0 mismatch trial=%d out=(%#x,%#x)", trial, outBufA, outBufB);
                break;
            }
        }

        // 3) GetNeighborhoodInfoSlotValue (0x55d500)
        {
            const bool hasNhood = (rng() % 4) != 0;
            const bool hasInfo = (rng() % 3) != 0;
            const uint32_t slotIdx = rng() % 8;
            const int32_t slotVal = static_cast<int32_t>(rng());
            int32_t outA = static_cast<int32_t>(sentinel), outB = static_cast<int32_t>(sentinel);
            std::vector<Event> logA, logB;
            bool retA = false, retB = false;
            for (int side = 0; side < 2; ++side) {
                FakeNhoodInfo info{gInfoVtbl, 1, slotVal};
                FakeNhood nhood{gNhoodVtbl, hasInfo ? &info : nullptr, 1};
                FakeGlobals globals{gGlobalsVtbl, hasNhood ? &nhood : nullptr, nullptr};
                gActiveGlobals = &globals;
                gLog.clear();
                if (side == 0) {
                    retA = origGetNhoodSlot(slotIdx, &outA) != 0;
                    logA = gLog;
                } else {
                    retB = GetNeighborhoodInfoSlotValue(slotIdx, &outB);
                    logB = gLog;
                }
                if (nhood.refs != 1 || info.refs != 1)
                    ctx.Fail("0x55d500 refcount leak side=%d nhood=%u info=%u", side, nhood.refs, info.refs);
            }
            ++ctx.cases;
            if (retA != retB || outA != outB || logA != logB) {
                ctx.Fail("0x55d500 mismatch trial=%d ret=(%d,%d) out=(%d,%d)", trial, retA, retB, outA, outB);
                break;
            }
        }
    }
    gActiveGlobals = nullptr;
}

} // namespace
