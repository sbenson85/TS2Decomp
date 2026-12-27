// bhav_run: standalone zero-image-ref SimAntics BHAV loader & interpreter proof (lane 261219j).
// Opens shipped objects.package read-only through our real cGZDBSegmentPackedFile, parses shipped BHAV & BCON
// resources through our real cTSBehaviorTree::Read / cTSBehaviorNode / XPrimParam / cTSBehavior, and executes
// 9 deterministic shipped behavior scenarios (manifest #1-#8 and #10 from notes/feedback/261219b.md; manifest #9
// GenericSimCall 0x036b is omitted while PrimGenericSimCall{D,G,H,I,K,L}.cpp still hold image refs) through our real
// cTSTreeSim / TreeFrame / TreeStack / OperandReader / DispatchPrimitive / verified primitive set with ZERO
// game-image references (trap not linked).
//
// Usage:
//   bhav_run [--help] [objects.package] [--skip-bulk]
//
// Default package path: local/game/Base/TSData/Res/Objects/objects.package (resolved relative to CWD or main checkout).

#include "bhav_run_env.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <sstream>
#include <string>
#include <vector>

// Owned statics shared with hood_load/lot_route (10cc290) and ui_tree/owned_graphics (10f51b4): defined locally here
// rather than in standalone/owned_statics.cpp to avoid LNK2005 duplicate definitions across the other 7 standalone gates.
TS2_OWNED_STATIC(void *, 10cc288);   // TSGlobals cache (defined in standalone/owned_statics.cpp)
TS2_OWNED_STATIC(void *, 10cc290){}; // GetCachedSingletonC cache (src/rz/StaticGetters2.size.cpp)
TS2_OWNED_STATIC(void *, 10f51b4){}; // GetCachedSoundProbe cache (src/rz/ServiceGetters.h)

namespace {

using namespace bhavrun;

constexpr uint32_t kDefaultSeed = 0x51a71c5u;
constexpr uint32_t kPrivatePlantGroup = 0x7f1b1df5u;
constexpr uint32_t kEmitObjectGuid = 0x4cc7949bu;
// Shipped Base objects.package holds 17,274 BHAV records (audited in notes/feedback/261219b.md).
constexpr uint32_t kMinShippedBhavCount = 17000u;

void ResetCachedServiceGlobals()
{
    ts2_rva_10cc288 = nullptr;
    ts2_rva_10cc290 = nullptr;
    ts2_rva_10f51b4 = nullptr;
}

std::string TreeNameOrHex(BhavRuntime &rt, uint32_t group, uint16_t instance)
{
    if (cITSBehaviorTree *const tree = rt.ServiceC().GetTreeDirect(group, instance)) {
        if (cIGZString *const name = tree->GetName()) {
            if (const char *const text = name->ToChar(); text && text[0] != '\0') return text;
        }
    }
    char buf[16];
    std::snprintf(buf, sizeof buf, "0x%04x", unsigned(instance));
    return buf;
}

struct SuiteResult {
    bool ok = true;
    uint32_t passed = 0;
    uint32_t total = 0;
    std::string summary;
};

// Convenience helper: call a tree synchronously via real cTSTreeSim::CallTree and assert zero error code.
bool CallSync(BhavObject &runner, cTSBehavior *behavior, uint16_t treeId, uint16_t stackObjId, uint16_t *args,
              bool *outReturnedTrue, std::string &err)
{
    runner.mTreeSim.ClearErrorCode();
    runner.mTreeSim.ResetStats();
    const uint8_t ret = runner.mTreeSim.CallTree(As<ifaces::TreeOwner>(behavior), stackObjId, treeId,
                                                 runner.mObjectId, 0u, args, 0u, 0u);
    if (runner.mTreeSim.GetErrorCode() != 0) {
        char buf[128];
        std::snprintf(buf, sizeof buf, "tree 0x%04x threw error 0x%04x", unsigned(treeId),
                      unsigned(runner.mTreeSim.GetErrorCode()));
        err = buf;
        return false;
    }
    *outReturnedTrue = (ret != 0);
    return true;
}

// Helper: push a tree over a CallTree-style sentinel bottom frame so a tick loop can step across Idle yields.
bool PushForTickLoop(BhavObject &runner, cTSBehavior *behavior, uint16_t treeId, uint16_t stackObjId, uint16_t *args)
{
    runner.mTreeSim.ClearErrorCode();
    runner.mTreeSim.ResetStats();
    runner.mTreeSim.GetStack()->Clear();

    void *bottomVoid = nullptr;
    if (!runner.mTreeSim.NewFrame(cTSTreeStackElem::kIidFrame, &bottomVoid) || !bottomVoid) return false;
    auto *const bottom = static_cast<cTSTreeStackElem *>(bottomVoid);
    bottom->SetNodeIndex(0);
    bottom->SetResumeState(1);
    bottom->SetOwner(nullptr);
    bottom->SetTreeId(0xffffffffu);
    bottom->SetStackObjectId(0);
    bottom->SetLocalCount(0);
    bottom->SetArgCount(0);
    bottom->SetFlag16(0);
    bottom->SetWord18(runner.mObjectId);
    bottom->SetWord1a(stackObjId);
    bottom->SetWord1c(0);
    runner.mTreeSim.GetStack()->Push(bottom, 0u, nullptr);
    bottom->Release();

    if (!runner.mTreeSim.PushTree(As<ifaces::TreeOwner>(behavior), args, treeId, 0u, runner.mObjectId, stackObjId, 0u)) {
        runner.mTreeSim.GetStack()->Clear();
        return false;
    }
    runner.mTreeSim.GetTopFrame()->SetStackObjectId(stackObjId);
    return true;
}

// Scenario 1 (manifest #1): 0x7fd46cd0:0x026f (0x8007, 14 nodes, 3 args, 4 locals: Expression + Random)
bool RunScenario1(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    rt.ObjectTable().Register(1, &runner);

    // Low boundary: skill <= min -> immediate FALSE in 1 primitive node.
    bool rLow = true;
    uint16_t argsLow[8] = {10, 20, 5};
    if (!CallSync(runner, globalBeh, 0x026fu, 1, argsLow, &rLow, err)) return false;
    if (rLow || runner.mTreeSim.mPrimitivesRun != 1u) {
        err = "expected FALSE in 1 primitive for skill <= min";
        return false;
    }

    // High boundary: skill >= max -> immediate TRUE in 2 primitive nodes.
    bool rHigh = false;
    uint16_t argsHigh[8] = {10, 20, 25};
    if (!CallSync(runner, globalBeh, 0x026fu, 1, argsHigh, &rHigh, err)) return false;
    if (!rHigh || runner.mTreeSim.mPrimitivesRun != 2u) {
        err = "expected TRUE in 2 primitives for skill >= max";
        return false;
    }

    // Mid ramp: 200 seeded trials with min=0, max=100, skill=50 -> verify exact match against independent cRZRandom
    // oracle (draw in [0, 101) < 50) and exact 14 primitives executed per trial (200 * 14 = 2800).
    rt.ServiceC().SeedRandom(kDefaultSeed);
    cRZRandom oracleRng;
    oracleRng.Seed(kDefaultSeed);
    uint32_t passCount = 0;
    uint32_t expectedPassCount = 0;
    uint32_t totalPrims = 0;
    for (uint32_t i = 0; i < 200; ++i) {
        bool rMid = false;
        uint16_t argsMid[8] = {0, 100, 50};
        if (!CallSync(runner, globalBeh, 0x026fu, 1, argsMid, &rMid, err)) return false;
        const bool expected = oracleRng.RandomUint32Uniform(101u) < 50u;
        if (rMid != expected) {
            char buf[96];
            std::snprintf(buf, sizeof buf, "0x026f trial %u diverged from RNG oracle: got=%d want=%d", i, rMid ? 1 : 0,
                          expected ? 1 : 0);
            err = buf;
            return false;
        }
        if (rMid) ++passCount;
        if (expected) ++expectedPassCount;
        totalPrims += runner.mTreeSim.mPrimitivesRun;
    }
    if (passCount != expectedPassCount || totalPrims != 200u * 14u) {
        err = "0x026f mid-ramp pass count or executed node count mismatch";
        return false;
    }
    out << "  [1] 0x7fd46cd0:0x026f \"" << TreeNameOrHex(rt, kGroupGlobal, 0x026fu) << "\": low=" << rLow
        << " high=" << rHigh << " mid50=" << passCount << "/200 prims=" << totalPrims << "\n";
    return true;
}

// Scenario 2 (manifest #2): 0x7fd46cd0:0x01d2 (legacy 0x8006 format, 2 nodes, 0 args, 1 local: Random + Expression)
bool RunScenario2(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    rt.ObjectTable().Register(1, &runner);

    cITSBehaviorTree *const tree = rt.ServiceC().GetTreeDirect(kGroupGlobal, 0x01d2u);
    if (!tree || static_cast<uint16_t>(tree->GetFormatVersion()) != 0x8006u) {
        err = "0x01d2 did not parse as legacy 0x8006 format";
        return false;
    }

    const uint32_t seed = kDefaultSeed ^ 0x1234u;
    rt.ServiceC().SeedRandom(seed);
    cRZRandom oracleRng;
    oracleRng.Seed(seed);
    uint32_t heads = 0;
    uint64_t pattern = 0;
    uint64_t expectedPattern = 0;
    for (uint32_t i = 0; i < 64; ++i) {
        bool r = false;
        if (!CallSync(runner, globalBeh, 0x01d2u, 1, nullptr, &r, err)) return false;
        const bool expected = oracleRng.RandomUint32Uniform(2u) == 0u;
        if (r) {
            ++heads;
            pattern |= (1ull << i);
        }
        if (expected) expectedPattern |= (1ull << i);
    }
    if (pattern != expectedPattern || heads == 0 || heads == 64) {
        err = "0x01d2 outcomes did not match independent cRZRandom oracle";
        return false;
    }
    char line[200];
    std::snprintf(line, sizeof line, "  [2] 0x7fd46cd0:0x01d2 \"%s\" (0x8006): heads=%u/64 mask=0x%016llx\n",
                  TreeNameOrHex(rt, kGroupGlobal, 0x01d2u).c_str(), heads, static_cast<unsigned long long>(pattern));
    out << line;
    return true;
}

// Scenario 3 (manifest #3): 0x7fd46cd0:0x0354 (0x8007, 14 nodes, Temp-indexed Global BCON 0x2f: 0x0140 & 0x0141)
bool RunScenario3(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    rt.ObjectTable().Register(1, &runner);

    BhavBconTable *const bconLog10 = rt.ServiceC().GetBconDirect(kGroupGlobal, 0x0140u);
    BhavBconTable *const bconLn = rt.ServiceC().GetBconDirect(kGroupGlobal, 0x0141u);
    if (!bconLog10 || !bconLn || bconLog10->GetCount() != 15 || bconLn->GetCount() != 15) {
        err = "expected 15-entry Global BCONs 0x0140 and 0x0141";
        return false;
    }

    // Verify both BCON tables (Param 1 = 0 -> 0x0140, Param 1 = 1 -> 0x0141) and index clamping (Param 2 = 25 -> 14).
    struct Probe {
        int16_t base;
        int16_t mode;
        int16_t level;
    };
    const Probe probes[] = {{100, 0, 1}, {100, 0, 8}, {100, 0, 25}, {100, 1, 8}, {100, 1, 25}};
    int16_t results[5] = {};
    for (size_t i = 0; i < 5; ++i) {
        const Probe &p = probes[i];
        uint16_t args[8] = {static_cast<uint16_t>(p.base), static_cast<uint16_t>(p.mode),
                            static_cast<uint16_t>(p.level)};
        bool ret = false;
        if (!CallSync(runner, globalBeh, 0x0354u, 1, args, &ret, err)) return false;
        if (!ret) {
            err = "0x0354 returned FALSE";
            return false;
        }
        // Compute expected result from the runtime-loaded BCON entry using the BHAV's exact int16 arithmetic.
        const int16_t idx = (p.level - 1) <= 14 ? static_cast<int16_t>(p.level - 1) : int16_t(14);
        const int16_t factor = (p.mode == 0 ? bconLog10 : bconLn)->GetValue(static_cast<uint32_t>(idx));
        int16_t local0 = static_cast<int16_t>((p.base / 10) * factor);
        if (local0 < 0) local0 = 32000;
        const int16_t expected = static_cast<int16_t>((local0 / 10) + p.base);
        if (runner.mTemps[0] != expected) {
            char buf[128];
            std::snprintf(buf, sizeof buf, "0x0354 probe %u: got Temp0=%d expected=%d", unsigned(i),
                          int(runner.mTemps[0]), int(expected));
            err = buf;
            return false;
        }
        results[i] = runner.mTemps[0];
    }
    if (!(results[0] <= results[1] && results[1] <= results[2] && results[3] != results[1])) {
        err = "0x0354 log10/ln outputs did not show expected progression/distinction";
        return false;
    }
    out << "  [3] 0x7fd46cd0:0x0354 \"" << TreeNameOrHex(rt, kGroupGlobal, 0x0354u) << "\" (BCON 0x2f): log10=("
        << results[0] << "," << results[1] << "," << results[2] << ") ln=(" << results[3] << "," << results[4]
        << ")\n";
    return true;
}

// Scenario 4 (manifest #4): 0x7fd46cd0:0x0142 (0x8007, 10 nodes, StackObj attributes 0x04)
bool RunScenario4(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    BhavObject target(2, &rt.ObjectTable());
    rt.ObjectTable().Register(1, &runner);
    rt.ObjectTable().Register(2, &target);

    struct Case {
        int16_t attr0f;
        int16_t attr27;
        int16_t expected56;
    };
    const Case cases[] = {{0, 10, 0}, {1, 10, 50}, {0, 25, 30}, {1, 25, 80}};
    int16_t observed[4] = {};
    for (size_t i = 0; i < 4; ++i) {
        target.mAttributes[0x0f] = cases[i].attr0f;
        target.mAttributes[0x27] = cases[i].attr27;
        target.mAttributes[0x56] = -999;
        uint16_t args[8] = {30, 50, 20};
        bool ret = false;
        if (!CallSync(runner, globalBeh, 0x0142u, 2, args, &ret, err)) return false;
        if (!ret || target.mAttributes[0x56] != cases[i].expected56) {
            char buf[128];
            std::snprintf(buf, sizeof buf, "0x0142 case %u: ret=%d attr[0x56]=%d expected=%d", unsigned(i), ret ? 1 : 0,
                          int(target.mAttributes[0x56]), int(cases[i].expected56));
            err = buf;
            return false;
        }
        observed[i] = target.mAttributes[0x56];
    }
    if (target.mStateChangedCount == 0) {
        err = "0x0142 did not invoke cTSObject::NotifyStateChanged on attribute write";
        return false;
    }
    out << "  [4] 0x7fd46cd0:0x0142 \"" << TreeNameOrHex(rt, kGroupGlobal, 0x0142u) << "\" (attrs 0x04): attr[0x56]=("
        << observed[0] << "," << observed[1] << "," << observed[2] << "," << observed[3] << ")\n";
    return true;
}

// Scenario 5 (manifest #5): 0x7fd46cd0:0x01b0 -> 0x01af (nested Global call, PersonData 0x13, Global BCON 0x0110)
bool RunScenario5(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavBconTable *const ageBcon = rt.ServiceC().GetBconDirect(kGroupGlobal, 0x0110u);
    if (!ageBcon || ageBcon->GetCount() != 6) {
        err = "expected 6-entry Global BCON 0x0110";
        return false;
    }
    // Derive test ages directly from the runtime-loaded BCON thresholds (no hardcoded tuning values).
    const int16_t t0 = ageBcon->GetValue(0);
    const int16_t t1 = ageBcon->GetValue(1);
    const int16_t t3 = ageBcon->GetValue(3);
    const int16_t t4 = ageBcon->GetValue(4);
    if (!(t0 < t1 && t1 < t3 && t3 < t4)) {
        err = "BCON 0x0110 thresholds are not strictly increasing";
        return false;
    }

    BhavObject runner(1, &rt.ObjectTable());
    BhavObject simA(2, &rt.ObjectTable(), /*isPerson=*/true);
    BhavObject simB(3, &rt.ObjectTable(), /*isPerson=*/true);
    BhavObject simC(4, &rt.ObjectTable(), /*isPerson=*/true);
    simA.mPersonFace.mPersonData[0x3a] = t0;                         // bracket [t0, t1) -> 0x01af returns t0 in Temp 0
    simB.mPersonFace.mPersonData[0x3a] = static_cast<int16_t>(t1 - 1); // same bracket [t0, t1) -> Temp 0 == t0
    simC.mPersonFace.mPersonData[0x3a] = t3;                         // bracket [t3, t4) -> 0x01af returns t3 in Temp 0
    rt.ObjectTable().Register(1, &runner);
    rt.ObjectTable().Register(2, &simA);
    rt.ObjectTable().Register(3, &simB);
    rt.ObjectTable().Register(4, &simC);

    bool sameAB = false;
    uint16_t argsAB[8] = {2, 3};
    if (!CallSync(runner, globalBeh, 0x01b0u, 1, argsAB, &sameAB, err)) return false;
    const int32_t maxDepthAB = runner.mTreeSim.mMaxDepthSeen;
    const int16_t ageBTemp0 = runner.mTemps[0];
    if (!sameAB || maxDepthAB != 3 || ageBTemp0 != t0) {
        err = "expected SameAge(A,B)==TRUE, maxDepth==3, Temp0==BCON[0x0110][0]";
        return false;
    }

    bool sameAC = true;
    uint16_t argsAC[8] = {2, 4};
    if (!CallSync(runner, globalBeh, 0x01b0u, 1, argsAC, &sameAC, err)) return false;
    const int32_t maxDepthAC = runner.mTreeSim.mMaxDepthSeen;
    const int16_t ageCTemp0 = runner.mTemps[0];
    if (sameAC || maxDepthAC != 3 || ageCTemp0 != t3) {
        err = "expected SameAge(A,C)==FALSE, maxDepth==3, Temp0==BCON[0x0110][3]";
        return false;
    }

    out << "  [5] 0x7fd46cd0:0x01b0->0x01af \"" << TreeNameOrHex(rt, kGroupGlobal, 0x01b0u) << "\": sameAB=" << sameAB
        << " sameAC=" << sameAC << " temp0=(" << ageBTemp0 << "," << ageCTemp0 << ") maxDepth=" << maxDepthAB << "\n";
    return true;
}

// Scenario 6 (manifest #6): 0x7fd46cd0:0x016f -> 0x0118 (nested call + Idle yield/resume tick loop)
bool RunScenario6(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    rt.ObjectTable().Register(1, &runner);
    rt.Simulator().mTickFlags = 0x02u;

    uint16_t args[8] = {2}; // 2 minutes * 30 ticks/min = 60 ticks
    if (!PushForTickLoop(runner, globalBeh, 0x016fu, 1, args)) {
        err = "PushForTickLoop failed for 0x016f";
        return false;
    }

    uint32_t yieldTicks = 0;
    int32_t peakDepth = 0;
    bool completed = false;
    for (uint32_t tick = 0; tick < 120 && !completed; ++tick) {
        for (;;) {
            if (runner.mTreeSim.GetFrameCount() > peakDepth) peakDepth = runner.mTreeSim.GetFrameCount();
            cTSTreeStackElem *const top = runner.mTreeSim.GetTopFrame();
            if (!top) {
                err = "0x016f stack emptied unexpectedly";
                return false;
            }
            if (top->mTreeWord == 0xffffu) {
                runner.mTreeSim.GetStack()->Pop(0u, nullptr);
                runner.mTreeSim.OnFramePopped();
                completed = true;
                break;
            }
            uint32_t step = 0;
            try {
                step = runner.mTreeSim.DoNodeAction(top, 0u);
            } catch (int16_t code) {
                char buf[96];
                std::snprintf(buf, sizeof buf, "0x016f threw error 0x%04x on tick %u",
                              unsigned(static_cast<uint16_t>(code)), tick);
                err = buf;
                return false;
            }
            if (step == cTSTreeSim::kStepStackEmpty || step == cTSTreeSim::kStepYield) {
                ++yieldTicks;
                break;
            }
        }
    }

    if (!completed || yieldTicks != 60u || !runner.mTreeSim.ReturnedTrue() || runner.mTreeSim.GetFrameCount() != 0 ||
        peakDepth != 3) {
        char buf[128];
        std::snprintf(buf, sizeof buf, "0x016f mismatch: done=%d yields=%u (want 60) true=%u frames=%d peak=%d",
                      completed ? 1 : 0, yieldTicks, unsigned(runner.mTreeSim.ReturnedTrue()),
                      runner.mTreeSim.GetFrameCount(), peakDepth);
        err = buf;
        return false;
    }
    out << "  [6] 0x7fd46cd0:0x016f->0x0118 \"" << TreeNameOrHex(rt, kGroupGlobal, 0x016fu)
        << "\" (2 min): yieldTicks=" << yieldTicks << " peakDepth=" << peakDepth << " returnedTrue=1\n";
    return true;
}

// Scenario 7 (manifest #7): 0x7fd46cd0:0x014b (Set To Next 0x1f mode 0x1e + StackObj assign)
bool RunScenario7(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    BhavObject liveSim(2, &rt.ObjectTable(), /*isPerson=*/true);
    BhavObject chair(3, &rt.ObjectTable(), /*isPerson=*/false);
    BhavObject hiddenSim(4, &rt.ObjectTable(), /*isPerson=*/true);
    hiddenSim.mStateFlags = kFlagHidden;
    rt.ObjectTable().Register(1, &runner);
    rt.ObjectTable().Register(2, &liveSim);
    rt.ObjectTable().Register(3, &chair);
    rt.ObjectTable().Register(4, &hiddenSim);

    bool rLive = false, rChair = true, rHidden = true, rMissing = true;
    uint16_t aLive[8] = {2}, aChair[8] = {3}, aHidden[8] = {4}, aMissing[8] = {99};
    if (!CallSync(runner, globalBeh, 0x014bu, 1, aLive, &rLive, err)) return false;
    if (!CallSync(runner, globalBeh, 0x014bu, 1, aChair, &rChair, err)) return false;
    if (!CallSync(runner, globalBeh, 0x014bu, 1, aHidden, &rHidden, err)) return false;
    if (!CallSync(runner, globalBeh, 0x014bu, 1, aMissing, &rMissing, err)) return false;

    if (!rLive || rChair || rHidden || rMissing) {
        err = "0x014b person verification did not match expected live/chair/hidden/missing results";
        return false;
    }
    out << "  [7] 0x7fd46cd0:0x014b \"" << TreeNameOrHex(rt, kGroupGlobal, 0x014bu) << "\" (SetToNext 0x1e): live="
        << rLive << " obj=" << rChair << " hidden=" << rHidden << " missing=" << rMissing << "\n";
    return true;
}

// Scenario 8 (manifest #8): 0x7fd46cd0:0x02ce (Set To Next 0x1f mode 0x06 by category -> Temp 0)
bool RunScenario8(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavObject runner(1, &rt.ObjectTable());
    BhavObject o10(10, &rt.ObjectTable());
    BhavObject o11(11, &rt.ObjectTable());
    BhavObject o12(12, &rt.ObjectTable());
    BhavObject o13(13, &rt.ObjectTable());
    BhavObject o15(15, &rt.ObjectTable());
    o10.mAttributes[kAttrCategory] = 42;
    o11.mAttributes[kAttrCategory] = 99;
    o12.mAttributes[kAttrCategory] = 42;
    o13.mAttributes[kAttrCategory] = 42;
    o13.mStateFlags = kFlagDeleted; // deleted object must be skipped by Set To Next
    o15.mAttributes[kAttrCategory] = 42;

    rt.ObjectTable().Register(1, &runner);
    rt.ObjectTable().Register(10, &o10);
    rt.ObjectTable().Register(11, &o11);
    rt.ObjectTable().Register(12, &o12);
    rt.ObjectTable().Register(13, &o13);
    rt.ObjectTable().Register(15, &o15);

    std::vector<int16_t> found;
    uint16_t cursor = 0;
    for (int iter = 0; iter < 10; ++iter) {
        uint16_t args[8] = {42u, cursor};
        bool ret = false;
        if (!CallSync(runner, globalBeh, 0x02ceu, 1, args, &ret, err)) return false;
        if (!ret) break;
        found.push_back(runner.mTemps[0]);
        cursor = static_cast<uint16_t>(runner.mTemps[0]);
    }

    const std::vector<int16_t> expected = {10, 12, 15};
    if (found != expected) {
        err = "0x02ce category iteration did not yield {10, 12, 15}";
        return false;
    }
    out << "  [8] 0x7fd46cd0:0x02ce \"" << TreeNameOrHex(rt, kGroupGlobal, 0x02ceu) << "\" (SetToNext 0x06): cat42=[";
    for (size_t i = 0; i < found.size(); ++i) out << (i ? "," : "") << found[i];
    out << "]\n";
    return true;
}

// Scenario 9 (manifest #10): 0x7fd46cd0:0x039f (TestObjectType 0x20 + Global BCON 0x0102)
//                            + 0x7f1b1df5:0x1001 -> 0x1008 -> 0x0118 (Private->Private+BCON & Global via cTSBehavior)
bool RunScenario9(BhavRuntime &rt, cTSBehavior *globalBeh, std::ostringstream &out, std::string &err)
{
    ObjectTableScope scope(rt.ObjectTable());
    BhavBconTable *const bcon0102 = rt.ServiceC().GetBconDirect(kGroupGlobal, 0x0102u);
    BhavBconTable *const privBcon = rt.ServiceC().GetBconDirect(kPrivatePlantGroup, 0x1001u);
    if (!bcon0102 || bcon0102->GetCount() <= 0x16 || !privBcon || privBcon->GetCount() < 1) {
        err = "missing shipped BCON 0x7fd46cd0:0x0102 or 0x7f1b1df5:0x1001";
        return false;
    }
    const int16_t emitActiveVal = bcon0102->GetValue(0x16u);
    const int16_t privPlantArg = privBcon->GetValue(0u);

    BhavObject runner(1, &rt.ObjectTable());
    BhavObject emitter(2, &rt.ObjectTable(), false, kEmitObjectGuid);
    BhavObject other(3, &rt.ObjectTable(), false, 0x12345678u);
    rt.ObjectTable().Register(1, &runner);
    rt.ObjectTable().Register(2, &emitter);
    rt.ObjectTable().Register(3, &other);

    // 9a: TestObjectType (0x20) + Global BCON 0x0102[0x16] in 0x7fd46cd0:0x039f.
    runner.mAttributes[0x0b] = 2;
    emitter.mAttributes[0x0f] = emitActiveVal;
    bool emitMatch = false, emitOff = true, emitWrongGuid = true;
    if (!CallSync(runner, globalBeh, 0x039fu, 2, nullptr, &emitMatch, err)) return false;

    emitter.mAttributes[0x0f] = static_cast<int16_t>(emitActiveVal + 1);
    if (!CallSync(runner, globalBeh, 0x039fu, 2, nullptr, &emitOff, err)) return false;

    runner.mAttributes[0x0b] = 3;
    other.mAttributes[0x0f] = emitActiveVal;
    if (!CallSync(runner, globalBeh, 0x039fu, 3, nullptr, &emitWrongGuid, err)) return false;

    if (!emitMatch || emitOff || emitWrongGuid) {
        err = "0x039f TestObjectType/BCON checks failed";
        return false;
    }

    // 9b: Cross-scope Private (0x7f1b1df5) -> Private (0x1008 + BCON 0x1001) & Global (0x0118) via real cTSBehavior.
    cTSBehavior *const plantBeh = rt.MakeBehavior(kPrivatePlantGroup, "PlantPrivate");
    const bool scopeOk = plantBeh->GetGroupForId(0x0118) == kGroupGlobal &&
                         plantBeh->GetGroupForId(0x1001) == kPrivatePlantGroup &&
                         plantBeh->GetGroupForId(0x1008) == kPrivatePlantGroup;
    if (!scopeOk) {
        plantBeh->Release();
        err = "cTSBehavior::GetGroupForId did not route Global/Private scopes properly";
        return false;
    }

    // Start 0x7f1b1df5:0x1001 at node 2: pushes Private 0x1008 with Private BCON 0x1001[0], returns to node 1,
    // pushes Global 0x0118 (Idle) with literal 20000, decrements to 19999 and yields cleanly.
    emitter.mAttributes[0] = -1;
    emitter.mOwner0Storage[0] = -1;
    if (!PushForTickLoop(runner, plantBeh, 0x1001u, 2, nullptr)) {
        plantBeh->Release();
        err = "PushForTickLoop failed for private 0x7f1b1df5:0x1001";
        return false;
    }
    runner.mTreeSim.GetTopFrame()->SetNodeIndex(2);
    runner.mTreeSim.RunToCompletion(0u, 0u, 0u);
    const uint16_t errCode = runner.mTreeSim.GetErrorCode();
    const int32_t depthAfterTick = runner.mTreeSim.GetFrameCount();
    cTSTreeStackElem *const topFrame = runner.mTreeSim.GetTopFrame();
    const uint16_t topTreeId = topFrame ? static_cast<uint16_t>(topFrame->GetTreeId()) : 0u;
    const uint16_t idleRemaining =
        topFrame && topFrame->GetArgCount() > 0 ? static_cast<uint16_t>(topFrame->GetArg(0)) : 0u;
    runner.mTreeSim.GetStack()->Clear();
    plantBeh->Release();

    if (errCode != 0 || emitter.mAttributes[0] != privPlantArg || emitter.mOwner0Storage[0] != privPlantArg ||
        depthAfterTick != 3 || topTreeId != 0x0118u || idleRemaining != 19999u) {
        char buf[192];
        std::snprintf(buf, sizeof buf,
                      "0x7f1b1df5:0x1001 cross-scope failed: err=0x%04x attr0=%d own0=%d want=%d depth=%d top=0x%04x rem=%u",
                      unsigned(errCode), int(emitter.mAttributes[0]), int(emitter.mOwner0Storage[0]), int(privPlantArg),
                      depthAfterTick, unsigned(topTreeId), unsigned(idleRemaining));
        err = buf;
        return false;
    }

    out << "  [9] 0x7fd46cd0:0x039f \"" << TreeNameOrHex(rt, kGroupGlobal, 0x039fu)
        << "\" + 0x7f1b1df5:0x1001->0x1008->0x0118: emit=(" << emitMatch << "," << emitOff << "," << emitWrongGuid
        << ") privAttr0=" << emitter.mAttributes[0] << " privOwn0=" << emitter.mOwner0Storage[0] << " topGlobal=0x"
        << std::hex << topTreeId << std::dec << " rem=" << idleRemaining << "\n";
    return true;
}

SuiteResult RunScenarioSuite(BhavRuntime &rt)
{
    SuiteResult res;
    std::ostringstream out;
    cTSBehavior *const globalBeh = rt.MakeBehavior();

    struct Entry {
        const char *name;
        bool (*fn)(BhavRuntime &, cTSBehavior *, std::ostringstream &, std::string &);
    };
    const Entry kScenarios[] = {
        {"Scenario 1 (0x026f)", &RunScenario1},
        {"Scenario 2 (0x01d2)", &RunScenario2},
        {"Scenario 3 (0x0354)", &RunScenario3},
        {"Scenario 4 (0x0142)", &RunScenario4},
        {"Scenario 5 (0x01b0)", &RunScenario5},
        {"Scenario 6 (0x016f)", &RunScenario6},
        {"Scenario 7 (0x014b)", &RunScenario7},
        {"Scenario 8 (0x02ce)", &RunScenario8},
        {"Scenario 9 (0x039f + 0x7f1b1df5:0x1001)", &RunScenario9},
    };

    res.total = static_cast<uint32_t>(std::size(kScenarios));
    for (const Entry &e : kScenarios) {
        std::string err;
        if (e.fn(rt, globalBeh, out, err)) {
            ++res.passed;
        } else {
            res.ok = false;
            out << "  FAIL " << e.name << ": " << err << "\n";
        }
    }
    globalBeh->Release();
    res.summary = out.str();
    return res;
}

// Bulk parse check: parse every shipped BHAV record in objects.package through real cTSBehaviorTree::Read.
class BhavKeyFilter final : public cIGZPersistResourceKeyFilter {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool IsKeyIncluded(const uint32_t *words) override
    {
        const auto &key = *reinterpret_cast<const cGZPersistResourceKey *>(words);
        return key.type == kTypeBhav;
    }
};

bool RunBulkParseCheck(BhavRuntime &rt, uint32_t minExpected, uint32_t *outParsed, uint32_t *outNodes,
                       uint32_t *outFailed)
{
    BhavKeyFilter filter;
    cIGZPersistResourceKeyList keys;
    cIGZPersistDBSegment *const seg = rt.Segment();
    seg->GetResourceKeyList(&keys, &filter);

    uint32_t parsed = 0;
    uint32_t totalNodes = 0;
    uint32_t failed = 0;

    for (const cGZPersistResourceKey &key : keys) {
        cIGZPersistDBRecord *record = nullptr;
        if (!seg->OpenRecord(key, &record, 1) || !record) {
            ++failed;
            continue;
        }
        void *streamVoid = nullptr;
        bool ok = false;
        if (record->QueryInterface(kIStreamIid, &streamVoid) && streamVoid) {
            cTSBehaviorTree *const tree = cTSBehaviorTree::Create();
            tree->AddRef();
            if (tree->Read(static_cast<ifaces::cIGZIStream *>(streamVoid))) {
                ok = true;
                totalNodes += tree->GetNodeCount();
            }
            tree->Release();
            As<cIGZUnknown>(streamVoid)->Release();
        }
        seg->CloseRecord(record);
        if (ok) ++parsed;
        else ++failed;
    }

    *outParsed = parsed;
    *outNodes = totalNodes;
    *outFailed = failed;
    return parsed >= minExpected && failed == 0u;
}

std::string ResolveDefaultPackagePath()
{
    const char *const kRel = "local/game/Base/TSData/Res/Objects/objects.package";
    std::error_code ec;
    if (std::filesystem::exists(kRel, ec)) return kRel;
    // Worktree fallback: walk up to check if .git points to a main checkout holding local/.
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    const std::filesystem::path gitFile = cwd / ".git";
    if (std::filesystem::is_regular_file(gitFile, ec)) {
        std::ifstream f(gitFile);
        std::string line;
        if (std::getline(f, line)) {
            const char *prefix = "gitdir:";
            if (line.rfind(prefix, 0) == 0) {
                std::string p = line.substr(std::strlen(prefix));
                while (!p.empty() && (p.front() == ' ' || p.front() == '\t')) p.erase(p.begin());
                while (!p.empty() && (p.back() == '\r' || p.back() == '\n' || p.back() == ' ')) p.pop_back();
                std::filesystem::path dir(p);
                if (dir.is_relative()) dir = cwd / dir;
                // dir = <main>/.git/worktrees/<name> -> 3 parents up is <main>
                const std::filesystem::path candidate = dir.parent_path().parent_path().parent_path() / kRel;
                if (std::filesystem::exists(candidate, ec)) return candidate.string();
            }
        }
    }
    return kRel;
}

void PrintUsage()
{
    std::printf(
        "usage: bhav_run [--help] [objects.package] [--skip-bulk]\n"
        "  Loads shipped BHAV & BCON resources from objects.package through our standalone\n"
        "  persistence and SimAntics interpreter (0 game-image refs) and verifies 9 deterministic\n"
        "  shipped scenarios, a cold-cache deterministic repeat pass, and bulk BHAV parsing.\n");
}

} // namespace

int main(int argc, char **argv)
{
    std::string packagePath;
    bool skipBulk = false;
    bool customPath = false;

    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--help") == 0 || std::strcmp(argv[i], "-h") == 0) {
            PrintUsage();
            return 0;
        }
        if (std::strcmp(argv[i], "--skip-bulk") == 0) {
            skipBulk = true;
        } else if (argv[i][0] == '\0') {
            std::fprintf(stderr, "bhav_run: empty package path argument\n");
            PrintUsage();
            return 2;
        } else if (argv[i][0] == '-') {
            std::fprintf(stderr, "bhav_run: unknown option '%s'\n", argv[i]);
            PrintUsage();
            return 2;
        } else if (packagePath.empty()) {
            packagePath = argv[i];
            customPath = true;
        } else {
            std::fprintf(stderr, "bhav_run: unexpected extra positional argument '%s'\n", argv[i]);
            PrintUsage();
            return 2;
        }
    }
    if (packagePath.empty()) packagePath = ResolveDefaultPackagePath();

    BhavRuntime runtime;
    if (!runtime.Start(packagePath)) {
        std::fprintf(stderr, "bhav_run: %s\n", runtime.Error());
        ResetCachedServiceGlobals();
        return 1;
    }

    const SuiteResult pass1 = RunScenarioSuite(runtime);
    // Flush resource caches before pass 2 so the repeat pass exercises cold BHAV/BCON loading + execution end-to-end.
    runtime.ServiceC().ClearCache();
    const SuiteResult pass2 = RunScenarioSuite(runtime);
    const bool repeatMatch = pass1.ok && pass2.ok && pass1.summary == pass2.summary;

    std::printf("bhav_run: package=%s\n", packagePath.c_str());
    std::fputs(pass1.summary.c_str(), stdout);
    std::printf("bhav_run scenarios: %u/%u passed, deterministic_repeat=%s\n", pass1.passed, pass1.total,
                repeatMatch ? "MATCH" : "MISMATCH");

    bool bulkOk = true;
    if (!skipBulk) {
        uint32_t parsed = 0, totalNodes = 0, failed = 0;
        const uint32_t minExpected = customPath ? 1u : kMinShippedBhavCount;
        bulkOk = RunBulkParseCheck(runtime, minExpected, &parsed, &totalNodes, &failed);
        std::printf("bhav_run bulk parse: %u BHAVs parsed (%u nodes), failed=%u -> %s\n", parsed, totalNodes, failed,
                    bulkOk ? "OK" : "FAIL");
    }

    runtime.Shutdown();
    ResetCachedServiceGlobals();
    return (pass1.ok && repeatMatch && bulkOk) ? 0 : 1;
}
