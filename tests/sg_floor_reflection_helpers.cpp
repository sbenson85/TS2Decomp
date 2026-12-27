// Differential tests for floor reflection helpers (lane 261213t):
//   0x3adf40 nTSSG::SetReflectionFloorsEnabled
//   0x3adf80 nTSSG::ConfigureReflectionFloors
#include "difftest.h"
#include "misc/UtilitiesE.h"
#include "sg/cFloorManager.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"
#include "code_patch.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

struct LogEntry {
    std::string tag;
    std::string a;
    std::string b;
    uint32_t u = 0;
    bool operator==(const LogEntry &o) const { return tag == o.tag && a == o.a && b == o.b && u == o.u; }
};

std::vector<LogEntry> gLog;

void __fastcall UnexpectedSlot(void *, void *) { gLog.push_back({"UNEXPECTED", "", "", 0}); }

// ---- Fake cIMaterialParser (slot 0: SetPair) ----

struct FakeParser {
    void **vt;
};

void __fastcall ParserSetPair(FakeParser *, void *, const char *group, const char *name, const char *value)
{
    gLog.push_back({"SetPair", name ? name : "<null>", value ? value : "<null>", group ? 1u : 0u});
}

void *gParserVtbl[12];
FakeParser gParser{gParserVtbl};

nGZSceneGraph::cIMaterialParser *__cdecl StandParser()
{
    return reinterpret_cast<nGZSceneGraph::cIMaterialParser *>(&gParser);
}

// ---- Fake cIMaterialDefinition (slot 19: GetMaterialName, slot 20: GetMaterialType) ----

struct FakeMaterialDef {
    void **vt;
    const char *type = nullptr;
    const char *name = nullptr;
};

const char *__fastcall DefGetName(FakeMaterialDef *self, void *) { return self->name; }
const char *__fastcall DefGetType(FakeMaterialDef *self, void *) { return self->type; }

void *gDefVtbl[24];

// ---- Fake cIAttributeIDIterator (slot 2: Release, slot 4: IsEqual, slot 5: Get, slot 6: Next) ----

struct FakeIter {
    void **vt;
    int32_t pos = 0;
    int32_t tag = 0;
    uint32_t refs = 1;
};

uint32_t __fastcall IterRelease(FakeIter *self, void *)
{
    --self->refs;
    gLog.push_back({"IterRelease", "", "", static_cast<uint32_t>(self->tag)});
    return self->refs;
}

uint8_t __fastcall IterIsEqual(FakeIter *self, void *, FakeIter *other)
{
    return self->pos == other->pos ? 1 : 0;
}

uint32_t __fastcall IterGet(FakeIter *self, void *) { return static_cast<uint32_t>(self->pos); }
void __fastcall IterNext(FakeIter *self, void *) { ++self->pos; }

void *gIterVtbl[10];

// ---- Fake cIMaterialManager (slot 24: ReloadAll, slot 33: GetInfo, slot 34: EntryRange) ----

struct FakeMaterialManager {
    void **vt;
    std::vector<FakeMaterialDef *> entries;
    FakeIter cursor{gIterVtbl, 0, 1, 1};
    FakeIter begin{gIterVtbl, 0, 2, 1};
    FakeIter end{gIterVtbl, 0, 3, 1};
};

void __fastcall MgrReloadAll(FakeMaterialManager *, void *, const char *name, uint32_t flags)
{
    gLog.push_back({"ReloadAll", name ? name : "<null>", "", flags});
}

nGZSceneGraph::MaterialInfo *__fastcall MgrGetInfo(FakeMaterialManager *self, void *,
                                                   nGZSceneGraph::MaterialInfo *out, int32_t index)
{
    std::memset(out, 0, sizeof(*out));
    if (index >= 0 && static_cast<size_t>(index) < self->entries.size()) {
        out->material = self->entries[static_cast<size_t>(index)];
    }
    return out;
}

nGZSceneGraph::MaterialRange *__fastcall MgrEntryRange(FakeMaterialManager *self, void *,
                                                       nGZSceneGraph::MaterialRange *out)
{
    self->cursor.pos = 0;
    self->cursor.refs = 1;
    self->begin.pos = 0;
    self->begin.refs = 1;
    self->end.pos = static_cast<int32_t>(self->entries.size());
    self->end.refs = 1;
    out->cursor = reinterpret_cast<cIGZUnknown *>(&self->cursor);
    out->begin = reinterpret_cast<cIGZUnknown *>(&self->begin);
    out->end = reinterpret_cast<cIGZUnknown *>(&self->end);
    return out;
}

void *gMgrVtbl[40];
FakeMaterialManager *gActiveMgr = nullptr;

void *__cdecl StandMaterials() { return gActiveMgr; }

void InitVtables()
{
    for (auto &s : gParserVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gParserVtbl[0] = reinterpret_cast<void *>(&ParserSetPair);

    for (auto &s : gDefVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gDefVtbl[19] = reinterpret_cast<void *>(&DefGetName);
    gDefVtbl[20] = reinterpret_cast<void *>(&DefGetType);

    for (auto &s : gIterVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gIterVtbl[2] = reinterpret_cast<void *>(&IterRelease);
    gIterVtbl[4] = reinterpret_cast<void *>(&IterIsEqual);
    gIterVtbl[5] = reinterpret_cast<void *>(&IterGet);
    gIterVtbl[6] = reinterpret_cast<void *>(&IterNext);

    for (auto &s : gMgrVtbl) s = reinterpret_cast<void *>(&UnexpectedSlot);
    gMgrVtbl[24] = reinterpret_cast<void *>(&MgrReloadAll);
    gMgrVtbl[33] = reinterpret_cast<void *>(&MgrGetInfo);
    gMgrVtbl[34] = reinterpret_cast<void *>(&MgrEntryRange);
}

DIFF_TEST(Floor_ReflectionHelpers, 0x3adf40)
{
    // Also reached: nTSSG::ConfigureReflectionFloors (0x3adf80).
    InitVtables();
    shape::StandIn parserPatch{0xae8980u, &GetMaterialParserCached, &StandParser};
    shape::StandIn matPatch{0xae8900u, &GetCachedQueriedObject, &StandMaterials};

    auto origSetEnabled = ctx.Original<void(__cdecl *)(uint32_t)>(0x3adf40);
    auto origConfigure = ctx.Original<void(__cdecl *)(const char *, float, float)>(0x3adf80);

    const char *types[] = {nullptr, "FloorReflective", "floorreflective", "FLOORREFLECTIVE", "StandardMaterial", "Wall"};
    const char *names[] = {nullptr, "floor_marble", "floor_tile_01", "wall_brick", ""};
    const char *useVals[] = {"0", "1", "true", "false"};
    const float ratios[] = {0.0f, 0.5f, 1.0f, 1.25f, 2.5f, 100.0f};

    std::mt19937 rng(0x3adf40);
    for (int trial = 0; trial < 300; ++trial) {
        const size_t n = rng() % 7;
        std::vector<FakeMaterialDef> defs(n);
        std::vector<FakeMaterialDef *> ptrs(n);
        for (size_t i = 0; i < n; ++i) {
            if (rng() % 5 == 0) {
                ptrs[i] = nullptr;
            } else {
                defs[i].vt = gDefVtbl;
                defs[i].type = types[rng() % 6];
                defs[i].name = names[rng() % 5];
                ptrs[i] = &defs[i];
            }
        }

        // 1) SetReflectionFloorsEnabled (0x3adf40) with junk upper bytes
        {
            const bool enabled = (trial & 1) != 0;
            const uint32_t rawBool = static_cast<uint32_t>(enabled) | ((rng() & 0xffu) << 8);
            std::vector<LogEntry> logA, logB;
            for (int side = 0; side < 2; ++side) {
                FakeMaterialManager mgr{gMgrVtbl, ptrs};
                gActiveMgr = &mgr;
                gLog.clear();
                if (side == 0) {
                    origSetEnabled(rawBool);
                    logA = gLog;
                } else {
                    nTSSG::SetReflectionFloorsEnabled(enabled);
                    logB = gLog;
                }
                if (mgr.cursor.refs != 0 || mgr.begin.refs != 0 || mgr.end.refs != 0)
                    ctx.Fail("0x3adf40 iterator leak side=%d", side);
            }
            ++ctx.cases;
            if (logA != logB) {
                ctx.Fail("0x3adf40 mismatch trial=%d enabled=%d", trial, enabled);
                break;
            }
        }

        // 2) ConfigureReflectionFloors (0x3adf80) directly with varied ratios
        {
            const char *val = useVals[rng() % 4];
            const float rw = ratios[rng() % 6];
            const float rh = ratios[rng() % 6];
            std::vector<LogEntry> logA, logB;
            for (int side = 0; side < 2; ++side) {
                FakeMaterialManager mgr{gMgrVtbl, ptrs};
                gActiveMgr = &mgr;
                gLog.clear();
                if (side == 0) {
                    origConfigure(val, rw, rh);
                    logA = gLog;
                } else {
                    nTSSG::ConfigureReflectionFloors(val, rw, rh);
                    logB = gLog;
                }
                if (mgr.cursor.refs != 0 || mgr.begin.refs != 0 || mgr.end.refs != 0)
                    ctx.Fail("0x3adf80 iterator leak side=%d", side);
            }
            ++ctx.cases;
            if (logA != logB) {
                ctx.Fail("0x3adf80 mismatch trial=%d val=%s rw=%g rh=%g", trial, val, rw, rh);
                break;
            }
        }
    }
    gActiveMgr = nullptr;
}

} // namespace
