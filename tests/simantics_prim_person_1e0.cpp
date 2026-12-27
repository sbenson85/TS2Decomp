// Differential test for PrimPersonObject::Prim1E0 (0x525520, SimAntics opcode 0x1e selector 0).
// Framework: tests/simantics_prims_person.h.
#include "simantics_prims_person.h"

#include "code_patch.h"
#include "fuzz_helpers.h"
#include "game/vtable.h"
#include "hook/hooks.h"
#include "rz/StaticGetters.h"
#include "shape.h"

namespace {

constexpr uint32_t kRvaPrim1E0 = 0x525520;
constexpr uint32_t kRvaStartInteraction = 0x520360;
constexpr uint32_t kRvaGZCOM = 0x1ae18d;

// StartInteraction (0x520360, already verified by tests/simantics_person_queue.cpp) is stood in on both sides so
// Prim1E0 is tested in isolation (its slot calls, argument ordering, error throws, counter updates, and unwind releases).
void __fastcall StartInteractionStandIn(void *self, void *, void *interaction)
{
    Tick();
    gTrace.push_back(0x80520360u);
    gTrace.push_back(Norm(reinterpret_cast<uint32_t>(self)));
    gTrace.push_back(Norm(reinterpret_cast<uint32_t>(interaction)));
}

// Fake cIGZCOM::GetClassObject (slot 3, ret 0xc): logs (classId, iid) and writes the created interaction fake to *ppv.
// Always succeeds because 0x525520 dereferences created.mObject in SetUp without a null check (valid game state always
// has the cTSInteraction class factory registered in GZCOM).
uint32_t __fastcall GetClassObjectFake(void *self, void *, uint32_t classId, uint32_t iid, void **ppv)
{
    Tick();
    gTrace.push_back(Off(self));
    gTrace.push_back(3u << 8 | 3u);
    gTrace.push_back(classId);
    gTrace.push_back(iid);
    gTrace.push_back(Norm(reinterpret_cast<uint32_t>(ppv)));
    *ppv = &gW->fk[kF7];
    return 1;
}

// Fake cTSObject::QueryInterface (slot 0, ret 8): logs iid and writes scripted tracker (or null) to *out.
uint32_t __fastcall TrackerQueryInterfaceFake(void *self, void *, uint32_t iid, void **out)
{
    Tick();
    gTrace.push_back(Off(self));
    gTrace.push_back(0u << 8 | 2u);
    gTrace.push_back(iid);
    gTrace.push_back(Norm(reinterpret_cast<uint32_t>(out)));
    const uint32_t target = Scripted(Off(self), 0);
    *out = reinterpret_cast<void *>(static_cast<uintptr_t>(target));
    return target != 0 ? 1u : 0u;
}

cIGZCOM *__cdecl StandGZCOM()
{
    return reinterpret_cast<cIGZCOM *>(&gW->fk[kF6]);
}

void Build1E0(WorldP &w, uint32_t seed)
{
    std::mt19937 r(seed * 2654435761u + 0x1e0);
    std::memset(&w, 0, sizeof(w));
    ResetScript(seed, r);
    w.canary = 0xC0DEC0DEu;
    FillRandom(w.obj, sizeof(w.obj), r);
    for (uint8_t &b : w.param) b = static_cast<uint8_t>(r());
    InitPerson(w);

    auto *self = reinterpret_cast<PrimPersonObject *>(w.obj);
    self->mEnvironment = &w.fk[kF1];

    auto chance = [&](uint32_t pct) { return (r() % 100) < pct; };

    // kF0: stack frame (slot 12 GetStackObjectId: 0 throws 0x15; called twice on non-zero).
    Use(w.fk[kF0].vt, 12, 0);
    const uint32_t frameId = chance(10) ? (r() & 0xffff0000u) : ((r() & 0xffff0000u) | (1u + r() % 500));
    RetValue(&w.fk[kF0], 12, frameId, w);

    // kF1: environment (slot 26 GetObjectTable -> kF2).
    Use(w.fk[kF1].vt, 26, 0);
    RetObject(&w.fk[kF1], 26, &w.fk[kF2], w);

    // kF2: object table (slot 29 FindObject: first for stackId, second for mActionParameterC).
    Use(w.fk[kF2].vt, 29, 1);
    EnqueueObject(&w.fk[kF2], 29, chance(10) ? nullptr : &w.fk[kF3], w);
    EnqueueObject(&w.fk[kF2], 29, chance(30) ? nullptr : &w.fk[kF12], w);

    // kF3: targetObj (slot 87 GetInteractionTable -> kF4 or null).
    Use(w.fk[kF3].vt, 87, 1);
    RetObject(&w.fk[kF3], 87, chance(10) ? nullptr : &w.fk[kF4], w);

    // this (primary vtable): slot 13 GetAttribute (-1 throws 0x91), slot 248 QueueTreeCall (0 throws 0x44f).
    Use(w.vtThis, 13, 1);
    const uint32_t attrIdx = chance(10) ? ((r() & 0xffff0000u) | 0xffffu) : ((r() & 0xffff0000u) | (r() % 64));
    RetValue(w.obj, 13, attrIdx, w);
    Use(w.vtThis, 248, 5);
    RetValue(w.obj, 248, NoiseAl(r, !chance(10)), w);

    // kF4: interactionTable (slot 13 FindEntry -> kF5 or null -> throws 0x16).
    Use(w.fk[kF4].vt, 13, 1);
    RetObject(&w.fk[kF4], 13, chance(10) ? nullptr : &w.fk[kF5], w);

    // kF5: interaction table entry (slot 76 GetActionTreeId).
    Use(w.fk[kF5].vt, 76, 0);
    RetValue(&w.fk[kF5], 76, Edge16(r) | (r() & 0xffff0000u), w);

    // kF6: COM director (slot 3 GetClassObject -> kF7).
    w.fk[kF6].vt[3] = reinterpret_cast<void *>(&GetClassObjectFake);

    // kF7: created cITSInteraction.
    Use(w.fk[kF7].vt, 2, 0);  // Release
    Use(w.fk[kF7].vt, 8, 5);  // SetUp
    Use(w.fk[kF7].vt, 16, 0); // GetStackObject
    Use(w.fk[kF7].vt, 24, 0); // GetTableEntry
    Use(w.fk[kF7].vt, 26, 1); // SetName
    Use(w.fk[kF7].vt, 27, 1); // SetArguments
    Use(w.fk[kF7].vt, 48, 1); // SetFlag10
    Use(w.fk[kF7].vt, 50, 1); // SetFlag11
    Use(w.fk[kF7].vt, 65, 1); // SetGroupObject
    Use(w.fk[kF7].vt, 72, 2); // SetParameters
    RetObject(&w.fk[kF7], 24, chance(15) ? nullptr : &w.fk[kF8], w);
    RetObject(&w.fk[kF7], 16, chance(15) ? nullptr : &w.fk[kF9], w);

    // kF8: tableEntry (slot 94 IsUseTracked).
    Use(w.fk[kF8].vt, 94, 0);
    RetValue(&w.fk[kF8], 94, NoiseAl(r, chance(80)), w);

    // kF9: stackObject (slot 98 ObjectKind, 64 GetAttributeTable, 104 ForwardsPrimitives, 0 QI, 61 GetObjectInfo, 109 GetUseCounters, 47 GetObjectId).
    Use(w.fk[kF9].vt, 98, 0);
    RetValue(&w.fk[kF9], 98, chance(15) ? 2u : (r() % 5 == 0 ? 0u : 1u + r() % 4), w);
    Use(w.fk[kF9].vt, 64, 0);
    RetObject(&w.fk[kF9], 64, &w.fk[kF10], w);
    Use(w.fk[kF9].vt, 104, 0);
    RetValue(&w.fk[kF9], 104, NoiseAl(r, chance(45)), w);
    w.fk[kF9].vt[0] = reinterpret_cast<void *>(&TrackerQueryInterfaceFake);
    RetObject(&w.fk[kF9], 0, chance(25) ? nullptr : &w.fk[kF11], w);
    Use(w.fk[kF9].vt, 61, 0);
    RetObject(&w.fk[kF9], 61, &w.fk[kF13], w);
    Use(w.fk[kF9].vt, 109, 0);
    RetObject(&w.fk[kF9], 109, chance(15) ? nullptr : &w.fk[kF14], w);
    Use(w.fk[kF9].vt, 47, 0);
    RetValue(&w.fk[kF9], 47, Edge16(r) | (r() & 0xffff0000u), w);

    // kF10: attributes (slot 3 GetFlags).
    Use(w.fk[kF10].vt, 3, 1);
    RetValue(&w.fk[kF10], 3, chance(75) ? ((r() & ~1u) | 1u) : (r() & ~1u), w);

    // kF11: tracker (slot 2 Release, slot 6 GetHost -> kF12).
    Use(w.fk[kF11].vt, 2, 0);
    Use(w.fk[kF11].vt, 6, 0);
    RetObject(&w.fk[kF11], 6, &w.fk[kF12], w);

    // kF12: trackerHost (slot 11 GetMainObject -> kF15).
    Use(w.fk[kF12].vt, 11, 0);
    RetObject(&w.fk[kF12], 11, &w.fk[kF15], w);

    // kF13: objectInfo / linkedInfo (slot 27 GetLinkedInfo -> kF13, slot 4 GetDefinition -> kF10).
    // Always non-null because 0x525520 calls linked->GetDefinition() unchecked on forwarding parts.
    Use(w.fk[kF13].vt, 27, 0);
    RetObject(&w.fk[kF13], 27, &w.fk[kF13], w);
    Use(w.fk[kF13].vt, 4, 0);
    RetObject(&w.fk[kF13], 4, &w.fk[kF10], w);

    // kF15: mainObject (slot 109 GetUseCounters -> kF14 or null, slot 47 GetObjectId).
    Use(w.fk[kF15].vt, 109, 0);
    RetObject(&w.fk[kF15], 109, chance(15) ? nullptr : &w.fk[kF14], w);
    Use(w.fk[kF15].vt, 47, 0);
    RetValue(&w.fk[kF15], 47, Edge16(r) | (r() & 0xffff0000u), w);

    // kF14: counters SimRowTable (slot 5 GetColumnCount, 6 CreateRow, 9 GetCell, 10 SetCell).
    Use(w.fk[kF14].vt, 5, 1);
    Use(w.fk[kF14].vt, 6, 3);
    Use(w.fk[kF14].vt, 9, 2);
    Use(w.fk[kF14].vt, 10, 3);
    const uint32_t colsFirst = chance(50) ? (r() % 2) : (2u + r() % 4);
    const uint32_t colsSecond = chance(30) ? (r() % 2) : (2u + r() % 4);
    EnqueueValue(&w.fk[kF14], 5, colsFirst, w);
    EnqueueValue(&w.fk[kF14], 5, colsSecond, w);
    const uint32_t curCount = chance(25) ? (99u + r() % 4) : (r() % 100);
    RetValue(&w.fk[kF14], 9, curCount, w);

    // person face: slot 57 GetSimRow.
    Use(w.vtPerson, 57, 0);
    RetValue(w.obj + 0x2f0, 57, Edge16(r) | (r() & 0xffff0000u), w);
}

} // namespace

DIFF_TEST(PrimPerson_Prim1E0, kRvaPrim1E0)
{
    shape::StandIn framework(kRvaGZCOM, &GZCOM, &StandGZCOM);
    CodePatch patchOrig(ctx, kRvaStartInteraction, reinterpret_cast<void *>(&StartInteractionStandIn));
    CodePatch patchOurs(MemberAddress(&PrimPersonObject::StartInteraction), reinterpret_cast<void *>(&StartInteractionStandIn));
    auto original = ctx.Original<OrigFn>(kRvaPrim1E0);

    uint32_t ret0 = 0, ret3 = 0, err15 = 0, err91 = 0, err16 = 0, err44f = 0, injected = 0, bumped = 0, forwarded = 0;
    RunSeeds(
        ctx, 12000, [](WorldP &w, uint32_t seed) { Build1E0(w, seed + fuzz::SeedOffset()); },
        [&](uint8_t *o, void *f, const void *p) { return original(o, f, p); },
        [&](uint8_t *o, void *f, const void *p) {
            return reinterpret_cast<PrimPersonObject *>(o)->Prim1E0(f, static_cast<const PrimParamView *>(p));
        },
        [&](WorldP &w, const Trial &t) {
            const Outcome &o = t.oa;
            if (o.thrown == 0x15) ++err15;
            else if (o.thrown == 0x91) ++err91;
            else if (o.thrown == 0x16) ++err16;
            else if (o.thrown == 0x44f) ++err44f;
            else if (o.thrown == 0x66) ++injected;
            else if (o.thrown < 0) {
                if (o.ret == 0) ++ret0;
                else if (o.ret == 3) ++ret3;
                const uint32_t countersOff = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&w.fk[kF14]) - reinterpret_cast<uintptr_t>(&w));
                const uint32_t trackerOff = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&w.fk[kF11]) - reinterpret_cast<uintptr_t>(&w));
                for (size_t i = 0; i + 1 < o.trace.size(); ++i) {
                    if (o.trace[i] == countersOff && o.trace[i + 1] == (10u << 8 | 3u)) { ++bumped; break; }
                }
                for (size_t i = 0; i + 1 < o.trace.size(); ++i) {
                    if (o.trace[i] == trackerOff && o.trace[i + 1] == (6u << 8 | 0u)) { ++forwarded; break; }
                }
            }
        });
    if (ret0 < 500 || ret3 < 2000 || err15 < 500 || err91 < 300 || err16 < 300 || err44f < 300 ||
        injected < 500 || bumped < 500 || forwarded < 200) {
        ctx.Fail("coverage: ret0 %u ret3 %u err15 %u err91 %u err16 %u err44f %u injected %u bumped %u forwarded %u",
                 ret0, ret3, err15, err91, err16, err44f, injected, bumped, forwarded);
    }
}
