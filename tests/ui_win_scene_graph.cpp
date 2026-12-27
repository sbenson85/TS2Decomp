// Differential tests for cTSWinSceneGraph (lane 261129h; src/ui/cTSWinSceneGraph.*):
// Lane TS-WIN-1 (lifecycle, faces/QI/AddRef/Release, activation/teardown, input/edge margin,
// cursor stack/accelerator table, 3D tooltips, DoMessage, CostIndicator Detach), plus slots check
// across all three faces (+0, +0xf8, +0x100) including all 25 Lane 2/3 forwarded slots, and
// adapters check with arity-matched trap vtables.
//
// Narrowings (docs/verification.md):
// - cGZWin base methods (0x92ff2a, 0x930094, 0x930c91, 0x9317d9, 0x9330c1, 0x932914, 0x932c88,
//   0x93061a, 0x93061f, 0x9325d8, 0x932be5), external resource/stopwatch/registry helpers
//   (0x743877, 0x74376f, MessageIdSet, MessageIdSet, cRZStopwatch::{Start,Stop,Elapsed},
//   RZMemory, AllocatorService, static service getters), and unimplemented Lane 2/3 helper callees
//   (0x5b7ecf, 0x5ba780, 0x5b7f14, 0x5ba8f4, 0x5bc98d, 0x5ba6ed, 0x5bd298, 0x5bd3c4, 0x5bbcdd,
//   0x5bbd93) are stood in identically on both sides via shape::StandIn / CodePatch so both sides
//   run one deterministic environment without unrelated subsystems.
// - Destructor eax and freed-block contents are not compared (notes/decisions.md 2026-11-22).
// - Vtable words are normalized via shape::VtCode; container node addresses are compared by
//   semantic contents (mMessageIds, mCursorStack, mTooltips, mFloatingCosts).
// - Unwritten member bytes (+0x134 before Activate, +0x188/+0x18c before Activate, tooltip +0x00
//   and +0x04..+0x0f before Init) start from identical random fill on both sides.
#include "ui_win_scene_graph_fx.h"

#include <cmath>
#include <limits>

using namespace winsg_test;

namespace {

uint32_t gTrapHits = 0;
uint32_t TrapHit(void *, unsigned)
{
    ++gTrapHits;
    return 0;
}

// Unused forwarded-slot helpers removed now that all 25 Lane 2/3 slots are real C++ methods.

} // namespace

// ============================================================================
// 1. Create (0x5b9972), Ctor (0x5b7fff), Dtor (0x5b8320), Deleting Dtors (0x5b84c6, 0x5b845e),
//    and behavior base lifecycle (0x5b7e58, 0x5b8210, 0x5b8469)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_CreateAndCtorDtor, 0x5b9972)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    if (oursVT.face[0] == shape::GameVTable(kGameVT0) || oursVT.face[1] == shape::GameVTable(kGameVT248) ||
        oursVT.face[2] == shape::GameVTable(kGameVT256)) {
        ctx.Fail("our vtables match game vtables");
    }

    // 1. Factory Create() (0x5b9972) + deleting dtor via +248[50] (0x5b845e).
    {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        ObjSnapshot snaps[2];
        size_t freedSize[2] = {0, 0};
        uint32_t freedCnt[2] = {0, 0};
        for (int side = 0; side < 2; ++side) {
            world.Reset(10);
            gW = &world;
            gLog = &logs[side];
            void *face248 = side == 0 ? ctx.Original<void *(__cdecl *)()>(kRvaCreate)()
                                      : static_cast<void *>(cTSWinSceneGraph::Create());
            if (!face248) {
                ctx.Fail("Create side %d returned null", side);
                continue;
            }
            auto *const base = static_cast<uint8_t *>(face248) - 0xf8;
            gSelf = base;
            // Zero unwritten fields so heap contents match across both calls.
            base[0x134] = 0;
            std::memset(base + 0x188, 0, 8);
            // cRZStopwatch's word at +4 (mUnused) is never written by its constructor: +0x194 here.
            std::memset(base + 0x194, 0, 4);
            // Zero padding bytes that ctor leaves unwritten.
            base[0x111] = base[0x112] = base[0x113] = 0;
            base[0x139] = base[0x13a] = base[0x13b] = 0;
            base[0x185] = base[0x186] = base[0x187] = 0;
            base[0x1a9] = base[0x1aa] = base[0x1ab] = 0;
            base[0x1b4] = base[0x1b5] = base[0x1b6] = base[0x1b7] = 0;
            snaps[side] = CaptureState(base, oursVT);

            difftest::FreeRecorder fr;
            CallSlot<void *>(face248, 50, 1u);
            for (size_t i = 0; i < fr.Count(); ++i) {
                if (fr.Pointer(i) == base) {
                    freedSize[side] = fr.Size(i);
                    ++freedCnt[side];
                }
            }
            gSelf = nullptr;
            gLog = nullptr;
        }
        DiffLogs(ctx, "Create", 10, logs[0], logs[1]);
        CompareState(ctx, "Create", 10, snaps[0], snaps[1]);
        if (freedCnt[0] != 1 || freedCnt[1] != 1 || freedSize[0] != cTSWinSceneGraph::kSize ||
            freedSize[1] != cTSWinSceneGraph::kSize) {
            ctx.Fail("Create del248 free orig=(%u,%u) ours=(%u,%u)", freedCnt[0], static_cast<unsigned>(freedSize[0]),
                     freedCnt[1], static_cast<unsigned>(freedSize[1]));
        }
    }

    // 2. Ctor with sgSys null/non-null, camMgr null/non-null, and Dtor with ALL 4 STL containers + 8 smart ptrs full.
    for (uint32_t variant = 0; variant < 6; ++variant) {
        CompareSides(ctx, "CtorDtor", 100 + variant, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         if (variant == 1) {
                             obj->mSGSystem.Assign(w.sgSys.AsSGSystem());
                             obj->mRootSceneNode.Assign(w.rootNode.AsTree());
                             obj->mDebugAxesNode.Assign(w.lightRefNode.AsLightRef());
                             obj->mTooltipBgA.Assign(&w.bgA);
                             obj->mTooltipBgB.Assign(&w.bgB);
                             obj->mCostIndicator.Assign(reinterpret_cast<cTSSceneCostIndicator *>(&w.costRes));
                             obj->mDimensionsIndicator.Assign(
                                 reinterpret_cast<cTSSceneDimensionsIndicator *>(&w.dimRes));
                             obj->mAcceleratorTable.Assign(&w.accelRes);
                         } else if (variant == 2) {
                             obj->mMessageIds.insert(0x11111111u);
                             obj->mMessageIds.insert(0x22222222u);
                             obj->mCursorStack[-5] = 7u;
                             obj->mCursorStack[10] = 3u;
                             obj->mFloatingCosts.emplace_back(reinterpret_cast<cTSSceneCostIndicator *>(&w.floatCost1));
                             obj->mFloatingCosts.emplace_back(reinterpret_cast<cTSSceneCostIndicator *>(&w.floatCost2));
                             float pos[3] = {1.0f, 2.0f, 3.0f};
                             cRZString txt;
                             txt.Construct("hi");
                             CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 36, pos,
                                            reinterpret_cast<const cIGZString *>(&txt), 500u, 0, nullptr, 0u);
                             txt.Destruct();
                         }
                         return "ok";
                     });
    }

    // Test ctor when sgSystemAnswer is null or camMgr is null.
    for (int mode = 0; mode < 2; ++mode) {
        ++ctx.cases;
        alignas(8) uint8_t fill[cTSWinSceneGraph::kSize];
        std::memset(fill, static_cast<uint8_t>(0x33 + mode * 0x11), sizeof(fill));
        std::vector<std::string> logs[2];
        ObjSnapshot snaps[2];
        for (int side = 0; side < 2; ++side) {
            world.Reset(150 + mode);
            if (mode == 0) world.sgSystemAnswer = nullptr;
            else world.sgSys.camMgr = nullptr;
            world.initArea[0] = 10;
            world.initArea[1] = 20;
            world.initArea[2] = 650;
            world.initArea[3] = 500;
            world.initF4 = 0x00aabbccu;
            gW = &world;
            gLog = &logs[side];
            void *obj = side == 0 ? MakeOrig(ctx, fill) : static_cast<void *>(MakeOurs(fill));
            snaps[side] = CaptureState(obj, oursVT);
            if (side == 0) DestroyOrig(ctx, obj);
            else DestroyOurs(static_cast<cTSWinSceneGraph *>(obj));
            gSelf = nullptr;
            gLog = nullptr;
        }
        DiffLogs(ctx, "CtorNullSys", 150 + mode, logs[0], logs[1]);
        CompareState(ctx, "CtorNullSys", 150 + mode, snaps[0], snaps[1]);
    }

    // 3. Deleting destructors (+0[170] 0x5b84c6 and +248[50] 0x5b845e) with flags = 0 and flags = 1.
    for (uint32_t face = 0; face < 2; ++face) {
        for (uint32_t flags = 0; flags <= 1; ++flags) {
            ++ctx.cases;
            std::vector<std::string> logs[2];
            size_t delSizes[2] = {0, 0};
            uint32_t delCnt[2] = {0, 0};
            for (int side = 0; side < 2; ++side) {
                world.Reset(200 + face * 10 + flags);
                gW = &world;
                gLog = &logs[side];
                alignas(8) uint8_t fill[cTSWinSceneGraph::kSize];
                std::memset(fill, 0x55, sizeof(fill));
                void *obj = side == 0 ? MakeOrig(ctx, fill) : static_cast<void *>(MakeOurs(fill));
                auto *typed = static_cast<cTSWinSceneGraph *>(obj);
                typed->mTooltipBgA.Assign(&world.bgA);
                typed->mAcceleratorTable.Assign(&world.accelRes);

                difftest::FreeRecorder fr;
                void *ret = face == 0 ? CallSlot<void *>(obj, 170, flags)
                                      : CallSlot<void *>(static_cast<uint8_t *>(obj) + 0xf8, 50, flags);
                if (ret != obj) ctx.Fail("DelDtor f=%u fl=%u s=%d ret wrong", face, flags, side);
                for (size_t i = 0; i < fr.Count(); ++i) {
                    if (fr.Pointer(i) == obj) {
                        delSizes[side] = fr.Size(i);
                        ++delCnt[side];
                    }
                }
                if ((flags & 1u) == 0) ::operator delete(obj, cTSWinSceneGraph::kSize);
                gSelf = nullptr;
                gLog = nullptr;
            }
            DiffLogs(ctx, "DelDtor", 200 + face * 10 + flags, logs[0], logs[1]);
            if (delCnt[0] != delCnt[1] || delSizes[0] != delSizes[1] ||
                (flags == 1 && (delCnt[0] != 1 || delSizes[0] != cTSWinSceneGraph::kSize))) {
                ctx.Fail("DelDtor f=%u fl=%u delete orig=(%u,%u) ours=(%u,%u)", face, flags, delCnt[0],
                         static_cast<unsigned>(delSizes[0]), delCnt[1], static_cast<unsigned>(delSizes[1]));
            }
        }
    }
}

// ============================================================================
// 2. QueryInterface (0x5bbc7a, +0xf8 0x5bbcd2, +0x100 0x5bbcc7),
//    AddRef (0x5b84e8, +0xf8 0x5b84fe, +0x100 0x5b84f3),
//    Release (0x5bbe91, +0xf8 0x5bbea7, +0x100 0x5bbe9c) & all 3 faces
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_UnknownAndFaces, 0x5bbc7a)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    static constexpr uint32_t kIids[] = {
        cITSWinSceneGraph::kIid, // 0x854450ee
        1u,                      // cIGZUnknown via cAbstractBehaviorTypeMT
        0x3b253dc7u,             // cIAbstractBehavior
        0xfb859324u,             // behavior base
        0xdeadbeefu,             // fallback to cGZWin::QI
    };

    for (uint32_t face = 0; face < 3; ++face) {
        for (int gzAns = 0; gzAns < 2; ++gzAns) {
            CompareSides(ctx, "QI", 300 + face * 10 + gzAns, world, oursVT,
                         [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                             w.gzWinQIAnswer = gzAns != 0;
                             void *fp = reinterpret_cast<uint8_t *>(obj) + kFaceOff[face];
                             std::string out;
                             for (uint32_t iid : kIids) {
                                 void *ppv = reinterpret_cast<void *>(0x12345678u);
                                 const bool ok = CallSlot<bool>(fp, 0, iid, &ppv);
                                 char b[64];
                                 std::snprintf(b, sizeof(b), "%u:%s|", ok ? 1u : 0u, DescribePtr(ppv).c_str());
                                 out += b;
                             }
                             // Null ppv check on behavior IID (0x1aa007 checks null) and unknown IID.
                             const bool n1 = CallSlot<bool>(fp, 0, 1u, static_cast<void **>(nullptr));
                             const bool n2 = CallSlot<bool>(fp, 0, 0xdeadbeefu, static_cast<void **>(nullptr));
                             char b[32];
                             std::snprintf(b, sizeof(b), "null=%u,%u", n1 ? 1u : 0u, n2 ? 1u : 0u);
                             out += b;
                             return out;
                         });
        }
    }

    // AddRef / Release across all 3 faces with active bit (bit 31) = 0 and 1, releasing to 0 with FreeRecorder.
    for (uint32_t activeBit = 0; activeBit <= 1; ++activeBit) {
        for (uint32_t relFace = 0; relFace < 3; ++relFace) {
            ++ctx.cases;
            std::string results[2];
            size_t freedSize[2] = {0, 0};
            uint32_t freedCnt[2] = {0, 0};
            for (int side = 0; side < 2; ++side) {
                world.Reset(400 + activeBit * 10 + relFace);
                gW = &world;
                gLog = nullptr;
                alignas(8) uint8_t fill[cTSWinSceneGraph::kSize];
                std::memset(fill, 0x44, sizeof(fill));
                void *obj = side == 0 ? MakeOrig(ctx, fill) : static_cast<void *>(MakeOurs(fill));
                auto *typed = static_cast<cTSWinSceneGraph *>(obj);
                if (activeBit) typed->cGZWin::mRefCount |= 0x80000000u;

                uint32_t r1 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[0], 1);
                uint32_t r2 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[1], 1);
                uint32_t r3 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[2], 1);
                uint32_t d1 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[2], 2);
                uint32_t d2 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[1], 2);

                difftest::FreeRecorder fr;
                uint32_t d3 = CallSlot<uint32_t>(static_cast<uint8_t *>(obj) + kFaceOff[relFace], 2);
                for (size_t i = 0; i < fr.Count(); ++i) {
                    if (fr.Pointer(i) == obj) {
                        freedSize[side] = fr.Size(i);
                        ++freedCnt[side];
                    }
                }
                char buf[128];
                std::snprintf(buf, sizeof(buf), "%x,%x,%x|%x,%x,%x", r1, r2, r3, d1, d2, d3);
                results[side] = buf;
                gSelf = nullptr;
            }
            if (results[0] != results[1]) {
                ctx.Fail("AddRefRelease act=%u f=%u orig=%s ours=%s", activeBit, relFace, results[0].c_str(),
                         results[1].c_str());
            }
            if (freedCnt[0] != 1u || freedCnt[1] != 1u || freedSize[0] != cTSWinSceneGraph::kSize ||
                freedSize[1] != cTSWinSceneGraph::kSize) {
                ctx.Fail("AddRefRelease act=%u f=%u free orig=(%u,%u) ours=(%u,%u)", activeBit, relFace, freedCnt[0],
                         static_cast<unsigned>(freedSize[0]), freedCnt[1], static_cast<unsigned>(freedSize[1]));
            }
        }
    }
}

// ============================================================================
// 3. DoWinMessage (0x5b8c9b)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_DoWinMessage, 0x5b8c9b)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    struct Case {
        bool activated;
        bool edgeActive;
        bool hasToolbar;
        bool hasTool;
        bool toolHandled;
        bool hasCam;
        bool camHandled;
        uint32_t gzDoMsg;
        bool hasParent;
        uint32_t parentRes;
        uint32_t msgKind;
    };
    static constexpr Case kCases[] = {
        {false, false, true, true, true, true, true, 1, true, 1, 0xd},   // not activated
        {true, true, true, true, true, true, false, 0, true, 0, 0xd},    // edgeScrollingActive skips tool
        {true, false, false, false, false, true, false, 0, true, 0, 0xd},// toolbar null
        {true, false, true, false, false, true, false, 0, true, 0, 0xd}, // tool null
        {true, false, true, true, true, true, false, 0, true, 0, 0xd},   // tool consumes
        {true, false, true, true, false, false, false, 0, true, 0, 7},   // cam null
        {true, false, true, true, false, true, true, 0, true, 0, 7},     // cam consumes
        {true, false, true, true, false, true, false, 1, true, 0, 5},    // key 5 consumed by cGZWin
        {true, false, true, true, false, true, false, 0, true, 1, 5},    // key 5 bubbles to parent (2 GetParent)
        {true, false, true, true, false, true, false, 0, false, 0, 6},   // key 6 parent null
        {true, false, true, true, false, true, false, 0, true, 0, 6},    // key 6 bubbles to parent -> 0
        {true, false, true, true, false, true, false, 0, true, 0, 0x13}, // gain keyboard focus
        {true, false, true, true, false, true, false, 0, true, 0, 0x14}, // lose keyboard focus
        {true, false, true, true, false, true, false, 1, true, 0, 0x15}, // other msg -> cGZWin
    };

    for (size_t i = 0; i < sizeof(kCases) / sizeof(kCases[0]); ++i) {
        const Case &c = kCases[i];
        CompareSides(ctx, "DoWinMessage", 500 + static_cast<uint32_t>(i), world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mActivated = c.activated;
                         obj->mEdgeScrollingActive = c.edgeActive;
                         obj->mHasKeyboardFocus = (c.msgKind == 0x14);
                         w.toolbarAnswer = c.hasToolbar ? &w.toolbar : nullptr;
                         w.toolbar.tool = c.hasTool ? &w.userTool : nullptr;
                         w.userTool.handleResult = c.toolHandled;
                         obj->mSGSystem.Assign(w.sgSys.AsSGSystem());
                         w.sgSys.camMgr = c.hasCam ? &w.camMgr : nullptr;
                         w.camMgr.translateResult = c.camHandled;
                         w.gzWinDoMsgAnswer = c.gzDoMsg;
                         *reinterpret_cast<void **>(reinterpret_cast<uint8_t *>(obj) + 0x58) =
                             c.hasParent ? &w.parentWin : nullptr;
                         w.parentWin.doMsgResult = c.parentRes;

                         uint32_t msg[4] = {c.msgKind, 0x101u + static_cast<uint32_t>(i), 0x202u, 0x303u};
                         const bool r = CallSlot<bool>(obj, 3, msg);
                         return r ? "1" : "0";
                     });
    }
}

// ============================================================================
// 4. Activate (0x5bac11) and Teardown (0x5bcf5f)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_ActivateAndTeardown, 0x5bac11)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // Activate variants: already active, sgSys null, gzWinActivate false, full activate (-showStatus 0/1, pre-existing bgA/bgB).
    for (uint32_t mode = 0; mode < 6; ++mode) {
        CompareSides(ctx, "Activate", 600 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         if (mode == 0) obj->mActivated = true;
                         if (mode == 1) w.sgSystemAnswer = nullptr;
                         if (mode == 2) w.gzWinActivateAnswer = false;
                         if (mode == 3) {
                             w.cmdLine.showStatus = false;
                             obj->mRequestedArea[0] = 99; // differs from mArea to prove Activate reads mArea
                         }
                         if (mode == 4) w.cmdLine.showStatus = true;
                         if (mode == 5) {
                             obj->mTooltipBgA.Assign(&w.bgA);
                             obj->mTooltipBgB.Assign(&w.bgB);
                         }
                         const bool r = CallSlot<bool>(obj, 4);
                         return r ? "1" : "0";
                     });
    }

    // Teardown variants: !mActivated (gzWinTeardown 0/1), mActivated with all subobjects populated, debugAxes null/non-null, uiSvc/tutMgr null/non-null.
    for (uint32_t mode = 0; mode < 6; ++mode) {
        CompareSides(ctx, "Teardown", 700 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         if (mode == 0 || mode == 1) {
                             obj->mActivated = false;
                             w.gzWinTeardownAnswer = (mode == 1);
                             const bool r = CallSlot<bool>(obj, 5);
                             return r ? "1" : "0";
                         }
                         // Activate first, then populate extra runtime state.
                         CallSlot<bool>(obj, 4);
                         obj->mCursorStack[1] = 2u;
                         obj->mCursorStack[5] = 9u;
                         if (obj->mCostIndicator) {
                             auto *ci = reinterpret_cast<TestCostIndicatorLayout *>(obj->mCostIndicator.Get());
                             ci->mOwner = &w.parentWin;
                             ci->mWin.Assign(&w.callouts[2]);
                             ci->mBuffer.Assign(&w.costBuf);
                         }
                         TestCostIndicatorLayout fc1{}, fc2{};
                         static void *fcVt[4] = {};
                         if (!fcVt[1]) {
                             fcVt[1] = reinterpret_cast<void *>(&StandCostIndAddRef);
                             fcVt[2] = reinterpret_cast<void *>(&StandCostIndRelease);
                         }
                         fc1.mVTable = fcVt;
                         fc1.mRefCount = 10;
                         fc1.mOwner = &w.parentWin;
                         fc1.mWin.Assign(&w.callouts[1]);
                         fc1.mBuffer.Assign(&w.costBuf);
                         fc2.mVTable = fcVt;
                         fc2.mRefCount = 10;
                         fc2.mOwner = nullptr;
                         obj->mFloatingCosts.emplace_back(reinterpret_cast<cTSSceneCostIndicator *>(&fc1));
                         obj->mFloatingCosts.emplace_back(reinterpret_cast<cTSSceneCostIndicator *>(&fc2));
                         obj->mAcceleratorTable.Assign(&w.accelOld);
                         obj->mAcceleratorTableId = 0x1234u;
                         float pos[3] = {5.0f, 6.0f, 7.0f};
                         cRZString txt;
                         txt.Construct("bye");
                         CallSlot<bool>(static_cast<cITSWinSceneGraph *>(obj), 36, pos,
                                        reinterpret_cast<const cIGZString *>(&txt), 500u, 0, nullptr, 0u);
                         txt.Destruct();

                         if (mode == 3) obj->mDebugAxesNode.Assign(w.lightRefNode.AsLightRef());
                         if (mode == 4) w.fw.uiSvcMgr = nullptr;
                         if (mode == 5) w.uiSvcMgr.tutMgr = nullptr;
                         const bool r = CallSlot<bool>(obj, 5);
                         return r ? "1" : "0";
                     });
    }
}

// ============================================================================
// 5. SetArea (0x5bc6e7) and SetF4Bytes (0x5bc888)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_SetAreaAndSetF4Bytes, 0x5bc6e7)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    struct RectCase {
        int32_t l, t, r, b;
        bool hasSG;
    };
    static constexpr RectCase kRects[] = {
        {0, 0, 800, 600, true},     // exact match (calls GetHeight, RectEquals true)
        {1, 0, 801, 600, true},     // same width, l differs
        {0, 1, 800, 600, true},     // same width, t differs
        {0, 0, 805, 600, true},     // width differs, r differs
        {0, 0, 800, 605, true},     // same width, b differs
        {10, 20, 650, 500, false},  // mSGSystem null
        {-5, -10, 320, 240, true},  // negative coords
    };

    for (size_t i = 0; i < sizeof(kRects) / sizeof(kRects[0]); ++i) {
        const auto &rc = kRects[i];
        CompareSides(ctx, "SetArea", 800 + static_cast<uint32_t>(i), world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mSGSystem.Assign(rc.hasSG ? w.sgSys.AsSGSystem() : nullptr);
                         // 0x5bc6e7 is void (eax untouched); compare state and logs only.
                         CallSlot<void>(obj, 64, rc.l, rc.t, rc.r, rc.b);
                         return "ok";
                     });
    }

    // Exercise RectEquals(mainWin.area, GetAreaPtr()) with distinct coords (left != top) and each coord mismatching.
    for (int mcase = 0; mcase < 5; ++mcase) {
        CompareSides(ctx, "SetAreaMainSync", 820 + mcase, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         auto *area = reinterpret_cast<int32_t *>(reinterpret_cast<uint8_t *>(obj) + 0xc8);
                         area[0] = 11;
                         area[1] = 29;
                         area[2] = 811;
                         area[3] = 629;
                         w.mainWin.area[0] = 11 + (mcase == 1 ? 5 : 0);
                         w.mainWin.area[1] = 29 + (mcase == 2 ? 7 : 0);
                         w.mainWin.area[2] = 811 + (mcase == 3 ? 13 : 0);
                         w.mainWin.area[3] = 629 + (mcase == 4 ? 19 : 0);
                         obj->mSGSystem.Assign(w.sgSys.AsSGSystem());
                         CallSlot<void>(obj, 64, 11, 29, 811, 629);
                         return "ok";
                     });
    }

    // SetF4Bytes with dirty upper bytes in stack words, sgSys null/non-null.
    for (int mode = 0; mode < 2; ++mode) {
        CompareSides(ctx, "SetF4Bytes", 850 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mSGSystem.Assign(mode == 0 ? nullptr : w.sgSys.AsSGSystem());
                         CallSlot<void>(obj, 120, 0x123456abu, 0x789abcdeu, 0xdeadbe0fu);
                         return "ok";
                     });
    }
}

// ============================================================================
// 6. OnKeyDown (0x5b99bb), OnMouseEnter/Exit (0x5b99f6, 0x5b9a98), Slot171 (0x5bd7ab)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_InputAndEdgeMargin, 0x5b99bb)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // OnKeyDown: key in {0x1a, 0x1b, 0x1c, 0x1d} x flag 0x1000 in {0, 1}.
    static constexpr uint32_t kKeys[] = {0x1au, 0x1bu, 0x1cu, 0x1du};
    for (uint32_t ki = 0; ki < 4; ++ki) {
        for (uint32_t fl = 0; fl < 2; ++fl) {
            CompareSides(ctx, "OnKeyDown", 900 + ki * 2 + fl, world, oursVT,
                         [&](cTSWinSceneGraph *obj, bool, World &) -> std::string {
                             *reinterpret_cast<uint32_t *>(reinterpret_cast<uint8_t *>(obj) + 0xe8) =
                                 fl ? 0x1000u : 0u;
                             const bool r = CallSlot<bool>(obj, 151, kKeys[ki], 0x55u);
                             return r ? "1" : "0";
                         });
        }
    }

    // OnMouseEnter (slot 162) & OnMouseExit (slot 163): costIndicator null / state 0 / 1 / 2 x msgSrv null/non-null.
    for (int exitCase = 0; exitCase < 2; ++exitCase) {
        for (int state = -1; state <= 2; ++state) {
            for (int hasMsg = 0; hasMsg < 2; ++hasMsg) {
                CompareSides(ctx, exitCase ? "MouseExit" : "MouseEnter",
                             950 + exitCase * 20 + (state + 1) * 2 + hasMsg, world, oursVT,
                             [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                                 w.msgSrvAnswer = hasMsg ? &w.msgSrv : nullptr;
                                 TestCostIndicatorLayout ind{};
                                 static void *indVt[4] = {};
                                 if (!indVt[1]) {
                                     indVt[1] = reinterpret_cast<void *>(&StandCostIndAddRef);
                                     indVt[2] = reinterpret_cast<void *>(&StandCostIndRelease);
                                 }
                                 ind.mVTable = indVt;
                                 ind.mRefCount = 10; // keep alive on stack during dtor
                                 ind.mState = state;
                                 if (state >= 0) {
                                     Name(&ind, "stackCostInd");
                                     obj->mCostIndicator.Assign(reinterpret_cast<cTSSceneCostIndicator *>(&ind));
                                 }
                                 const bool r = CallSlot<bool>(obj, exitCase ? 163 : 162, 0x11u);
                                 obj->mCostIndicator.Assign(nullptr);
                                 return r ? "1" : "0";
                             });
            }
        }
    }

    // Slot171 (0x5bd7ab): boundary points around mRequestedArea = {10, 20, 810, 620} with 4px vs 16px margin + NaN/-0.
    const float nanVal = std::numeric_limits<float>::quiet_NaN();
    const struct {
        float vx, vy;
    } kVels[] = {
        {0.0f, 0.0f},   {-0.0f, 0.0f},  {0.0f, -0.0f}, {1.5f, 0.0f}, {-0.25f, 0.0f},
        {0.0f, 2.5f},   {0.0f, -0.5f},  {nanVal, 0.0f}, {0.0f, nanVal},
    };
    const struct {
        uint32_t x, y;
    } kPts[] = {
        {13, 300}, {14, 300}, {25, 300}, {26, 300}, // left 4px / 16px boundaries
        {806, 300}, {805, 300}, {794, 300}, {793, 300}, // right 4px / 16px boundaries
        {400, 23}, {400, 24}, {400, 35}, {400, 36}, // top 4px / 16px boundaries
        {400, 616}, {400, 615}, {400, 604}, {400, 603}, // bottom 4px / 16px boundaries
        {400, 300}, {0, 0}, {900, 700},
    };
    for (size_t vi = 0; vi < sizeof(kVels) / sizeof(kVels[0]); ++vi) {
        CompareSides(ctx, "Slot171", 1000 + static_cast<uint32_t>(vi), world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         // Parent rect is {10, 20, 810, 620}; mRequestedArea is smaller ({100, 100, 700, 500})
                         // so edge points outside mRequestedArea hit the 4px / 16px parent-inset test.
                         w.parentWin.rectA[0] = 10;
                         w.parentWin.rectA[1] = 20;
                         w.parentWin.rectA[2] = 810;
                         w.parentWin.rectA[3] = 620;
                         obj->mRequestedArea[0] = 100;
                         obj->mRequestedArea[1] = 100;
                         obj->mRequestedArea[2] = 700;
                         obj->mRequestedArea[3] = 500;
                         obj->mEdgeScrollVelX = kVels[vi].vx;
                         obj->mEdgeScrollVelY = kVels[vi].vy;
                         std::string out;
                         for (const auto &pt : kPts) {
                             const bool r = CallSlot<bool>(obj, 171, pt.x, pt.y);
                             out += r ? '1' : '0';
                         }
                         return out;
                     });
    }
}

// ============================================================================
// 7. Cursors (0x5ba203, 0x5bc7e9, 0x5b8b60), Flags (0x5bc8bb), GetCursorPos (0x5ba251),
//    SetWaitCursor (0x5bc8d7), SetAcceleratorTable (0x5bc8e5)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_CursorsAndFlags, 0x5bc7e9)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // Cursor stack + SetCursor + GetCursorAtPriority + SetWaitCursor + SetFlag137 + SetUseFrozenCursor + GetCursorPos.
    CompareSides(ctx, "CursorStack", 1100, world, oursVT, [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
        auto *f248 = static_cast<cITSWinSceneGraph *>(obj);
        std::string out;
        auto rec = [&](const char *tag, uint32_t v) {
            char b[48];
            std::snprintf(b, sizeof(b), "%s=%u|", tag, v);
            out += b;
        };
        rec("empty", CallSlot<uint32_t>(f248, 20, 0));
        CallSlot<void>(f248, 17, 11u); // SetCursor(11) -> priority 0
        rec("p0", CallSlot<uint32_t>(f248, 20, 0));
        rec("pmiss", CallSlot<uint32_t>(f248, 20, 5));
        CallSlot<void>(f248, 18, 22u, -10);
        CallSlot<void>(f248, 18, 33u, 50);
        CallSlot<void>(f248, 18, 44u, 50); // overwrite existing
        rec("p50", CallSlot<uint32_t>(f248, 20, 50));
        CallSlot<void>(f248, 18, 0u, 50); // zero highest -> falls back to p0 (11)
        CallSlot<void>(f248, 18, 0u, 0);  // zero p0 -> falls back to -10 (22)
        CallSlot<void>(f248, 18, 0u, -10);// all zero -> 0
        CallSlot<void>(f248, 49);         // SetWaitCursor -> (4, 10000), mWaitCursorPending = true
        rec("p10k", CallSlot<uint32_t>(f248, 20, 10000));

        // Dirty upper bytes on SetFlag137 (slot 19) and SetUseFrozenCursor (slot 47).
        CallSlot<void>(f248, 19, 0x12345601u);
        CallSlot<void>(f248, 47, 0xabcdef00u);
        int32_t x = -1, y = -1;
        w.winMgr.cursorX = 321;
        w.winMgr.cursorY = 654;
        CallSlot<void>(f248, 48, &x, &y);
        rec("x0", static_cast<uint32_t>(x));
        rec("y0", static_cast<uint32_t>(y));

        obj->mCursorX = 77;
        obj->mCursorY = 88;
        CallSlot<void>(f248, 47, 0x12345601u);
        CallSlot<void>(f248, 48, &x, &y);
        rec("x1", static_cast<uint32_t>(x));
        rec("y1", static_cast<uint32_t>(y));
        return out;
    });

    // SetAcceleratorTable (0x5bc8e5, +248[46]): all branches.
    for (int mode = 0; mode < 7; ++mode) {
        CompareSides(ctx, "SetAccel", 1150 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         auto *f248 = static_cast<cITSWinSceneGraph *>(obj);
                         if (mode == 0) {
                             obj->mAcceleratorTableId = 0x555u;
                             CallSlot<void>(f248, 46, 0x555u); // same id -> early return
                         } else if (mode == 1) {
                             w.fw.uiSvcMgr = nullptr;
                             CallSlot<void>(f248, 46, 0x111u);
                         } else if (mode == 2) {
                             w.uiSvcMgr.accelMgr = nullptr;
                             CallSlot<void>(f248, 46, 0x111u);
                         } else if (mode == 3) {
                             CallSlot<void>(f248, 46, 0x111u); // 0 -> id1 (succeeds)
                         } else if (mode == 4) {
                             w.loadAccelSucceed = false;
                             CallSlot<void>(f248, 46, 0x222u); // 0 -> id (load fails)
                         } else if (mode == 5) {
                             obj->mAcceleratorTable.Assign(&w.accelOld);
                             obj->mAcceleratorTableId = 0x111u;
                             CallSlot<void>(f248, 46, 0x222u); // id1 -> id2
                         } else if (mode == 6) {
                             obj->mAcceleratorTable.Assign(&w.accelOld);
                             obj->mAcceleratorTableId = 0x111u;
                             CallSlot<void>(f248, 46, 0u); // id1 -> 0
                         }
                         return "ok";
                     });
    }
}

// ============================================================================
// 8. Tooltips (AddTooltip 0x5bcb37, RemoveAllTooltips 0x5ba6ff,
//    TooltipEntry 0x5b7fc2/0x5b7f5f/0x5b82d6/0x5b9651/0x5baa68/0x5bcf2a/0x5bd3d2) & OnTick (0x5b9b3a)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_TooltipsAndTick, 0x5bcb37)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // AddTooltip styles (0, 1, 2, -1), titleStr null/non-null, iconResId 0/nonzero, push_front order, RemoveAllTooltips.
    for (int mode = 0; mode < 5; ++mode) {
        CompareSides(ctx, "Tooltips", 1200 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mTooltipBgA.Assign(&w.bgA);
                         obj->mTooltipBgB.Assign(&w.bgB);
                         auto *f248 = static_cast<cITSWinSceneGraph *>(obj);
                         cRZString t1, t2;
                         t1.Construct("first tooltip");
                         t2.Construct("second tooltip");
                         float p1[3] = {10.5f, 20.25f, 30.0f};
                         float p2[3] = {-40.75f, 12.1f, -5.0f};
                         std::string out;
                         if (mode == 0) {
                             bool r = CallSlot<bool>(f248, 36, p1, reinterpret_cast<const cIGZString *>(&t1), 1000u, 0,
                                                     nullptr, 0u);
                             out = r ? "1" : "0";
                         } else if (mode == 1) {
                             bool r = CallSlot<bool>(f248, 36, p1, reinterpret_cast<const cIGZString *>(&t1), 2000u, 1,
                                                     "MyTitle", 0x99887766u);
                             out = r ? "1" : "0";
                         } else if (mode == 2) {
                             bool r = CallSlot<bool>(f248, 36, p1, reinterpret_cast<const cIGZString *>(&t1), 500u, 2,
                                                     "AltTitle", 0u);
                             out = r ? "1" : "0";
                         } else if (mode == 3) {
                             bool r = CallSlot<bool>(f248, 36, p2, reinterpret_cast<const cIGZString *>(&t2), 500u, -1,
                                                     nullptr, 0x1234u);
                             out = r ? "1" : "0";
                         } else {
                             // 2 entries + RemoveAllTooltips + RemoveAllTooltips on empty.
                             CallSlot<bool>(f248, 36, p1, reinterpret_cast<const cIGZString *>(&t1), 500u, 0, nullptr, 0u);
                             CallSlot<bool>(f248, 36, p2, reinterpret_cast<const cIGZString *>(&t2), 700u, 1, "T2", 0u);
                             CallSlot<void>(f248, 37);
                             CallSlot<void>(f248, 37);
                             out = "cleared";
                         }
                         t2.Destruct();
                         t1.Destruct();
                         return out;
                     });
    }

    // Direct TooltipEntry diff: Ctor (0x5b7fc2), CopyCtor (0x5b7f5f), IsExpired (0x5b9651), UpdatePosition (0x5bd3d2),
    // Shutdown (0x5bcf2a), Dtor (0x5b82d6).
    for (uint32_t elapsed : {99u, 100u, 101u}) {
        for (int hasBubble = 0; hasBubble < 2; ++hasBubble) {
            ++ctx.cases;
            std::vector<std::string> logs[2];
            std::string res[2];
            for (int side = 0; side < 2; ++side) {
                world.Reset(1250 + elapsed + hasBubble * 10);
                world.tooltipElapsed[0] = elapsed;
                world.viewer.screenOut[0] = -15.7f;
                world.viewer.screenOut[1] = 88.9f;
                gW = &world;
                gLog = &logs[side];
                alignas(8) uint8_t ownerFill[cTSWinSceneGraph::kSize];
                std::memset(ownerFill, 0x22, sizeof(ownerFill));
                void *owner = side == 0 ? MakeOrig(ctx, ownerFill) : static_cast<void *>(MakeOurs(ownerFill));

                alignas(8) uint8_t e1buf[sizeof(cTSWinSceneGraphTooltipEntry)];
                alignas(8) uint8_t e2buf[sizeof(cTSWinSceneGraphTooltipEntry)];
                std::memset(e1buf, 0xaa, sizeof(e1buf));
                std::memset(e2buf, 0xbb, sizeof(e2buf));

                bool exp1 = false, sh1 = false;
                if (side == 0) {
                    ctx.Original<void *(__thiscall *)(void *, void *, uint32_t)>(kRvaTooltipCtor)(e1buf, owner, 100u);
                    auto *e1 = reinterpret_cast<cTSWinSceneGraphTooltipEntry *>(e1buf);
                    e1->mWorldPos[0] = 1.5f;
                    e1->mWorldPos[1] = -2.5f;
                    e1->mWorldPos[2] = 3.0f;
                    if (hasBubble) e1->mBubbleWin.Assign(&world.callouts[0]);
                    ctx.Original<void *(__thiscall *)(void *, const void *)>(kRvaTooltipCopyCtor)(e2buf, e1buf);
                    exp1 = ctx.Original<bool(__thiscall *)(void *)>(kRvaTooltipIsExpired)(e2buf);
                    ctx.Original<void(__thiscall *)(void *)>(kRvaTooltipUpdatePos)(e2buf);
                    sh1 = ctx.Original<bool(__thiscall *)(void *)>(kRvaTooltipShutdown)(e2buf);
                    ctx.Original<void(__thiscall *)(void *)>(kRvaTooltipDtor)(e2buf);
                    ctx.Original<void(__thiscall *)(void *)>(kRvaTooltipDtor)(e1buf);
                    DestroyOrig(ctx, owner);
                } else {
                    auto *e1 = ::new (e1buf) cTSWinSceneGraphTooltipEntry(static_cast<cTSWinSceneGraph *>(owner), 100u);
                    e1->mWorldPos[0] = 1.5f;
                    e1->mWorldPos[1] = -2.5f;
                    e1->mWorldPos[2] = 3.0f;
                    if (hasBubble) e1->mBubbleWin.Assign(&world.callouts[0]);
                    auto *e2 = ::new (e2buf) cTSWinSceneGraphTooltipEntry(*e1);
                    exp1 = e2->IsExpired();
                    e2->UpdatePosition();
                    sh1 = e2->Shutdown();
                    e2->~cTSWinSceneGraphTooltipEntry();
                    e1->~cTSWinSceneGraphTooltipEntry();
                    DestroyOurs(static_cast<cTSWinSceneGraph *>(owner));
                }
                char b[32];
                std::snprintf(b, sizeof(b), "exp=%u,sh=%u", exp1 ? 1u : 0u, sh1 ? 1u : 0u);
                res[side] = b;
                gSelf = nullptr;
                gLog = nullptr;
            }
            if (res[0] != res[1]) ctx.Fail("TooltipDirect el=%u b=%d orig=%s ours=%s", elapsed, hasBubble, res[0].c_str(), res[1].c_str());
            DiffLogs(ctx, "TooltipDirect", 1250 + elapsed + hasBubble * 10, logs[0], logs[1]);
        }
    }

    // OnTick (0x5b9b3a, slot 164): dt boundaries (0, 99, 100, 101, 250, wrap) + live/expired tooltip mix.
    static constexpr uint32_t kDiffs[] = {0u, 99u, 100u, 101u, 250u, 0x80000010u};
    for (size_t di = 0; di < sizeof(kDiffs) / sizeof(kDiffs[0]); ++di) {
        CompareSides(ctx, "OnTick", 1300 + static_cast<uint32_t>(di), world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mTooltipBgA.Assign(&w.bgA);
                         auto *f248 = static_cast<cITSWinSceneGraph *>(obj);
                         cRZString txt;
                         txt.Construct("tt");
                         float p[3] = {1.0f, 2.0f, 3.0f};
                         // 3 tooltips: middle live (elapsed 50 < 200), first & last expired (elapsed 200, 250 >= 200).
                         CallSlot<bool>(f248, 36, p, reinterpret_cast<const cIGZString *>(&txt), 200u, 0, nullptr, 0u);
                         CallSlot<bool>(f248, 36, p, reinterpret_cast<const cIGZString *>(&txt), 200u, 0, nullptr, 0u);
                         CallSlot<bool>(f248, 36, p, reinterpret_cast<const cIGZString *>(&txt), 200u, 0, nullptr, 0u);
                         txt.Destruct();

                         w.tooltipElapsedIdx = 0;
                         w.tooltipElapsed[0] = 200u; // expired (==)
                         w.tooltipElapsed[1] = 199u; // live (<)
                         w.tooltipElapsed[2] = 250u; // expired (>)
                         obj->mLastTickMs = 1000u;
                         w.elapsedAnswer = 1000u + kDiffs[di];
                         const bool r = CallSlot<bool>(obj, 164, 0u);
                         return r ? "1" : "0";
                     });
    }
}

// ============================================================================
// 9. DoMessage (0x5b8de0, +0x100[3]) & ScopedServiceRef helper (0x5b7e8d)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_DoMessage, 0x5b8de0)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // Null message & QI fail & unknown message.
    for (int mode = 0; mode < 3; ++mode) {
        CompareSides(ctx, "DoMsgBasic", 1400 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &) -> std::string {
                         FakeMessage2 msg;
                         msg.acceptQI = (mode != 1);
                         msg.type = 0x11223344u;
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r = CallSlot<bool>(f256, 3, mode == 0 ? nullptr : static_cast<void *>(&msg));
                         return r ? "1" : "0";
                     });
    }

    // Debug draw state toggles A (0x2cb3b586 -> SetFirstFlag(0)) & B (0x0cb3b285 -> SetSecondFlag(0)): toggle on then off.
    for (uint32_t msgType : {cTSWinSceneGraph::kMsgDebugDrawStateA, cTSWinSceneGraph::kMsgDebugDrawStateB}) {
        CompareSides(ctx, "DoMsgDebugLight", 1410 + (msgType & 0xffu), world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mSGSystem.Assign(w.sgSys.AsSGSystem());
                         obj->mRootSceneNode.Assign(w.rootNode.AsTree());
                         FakeMessage2 msg;
                         msg.type = msgType;
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r1 = CallSlot<bool>(f256, 3, &msg); // creates & adds
                         const bool r2 = CallSlot<bool>(f256, 3, &msg); // removes & clears
                         char b[16];
                         std::snprintf(b, sizeof(b), "%u,%u", r1 ? 1u : 0u, r2 ? 1u : 0u);
                         return b;
                     });
    }

    // Floating cost (0xd6): void2 null vs non-null.
    for (int hasPos = 0; hasPos < 2; ++hasPos) {
        CompareSides(ctx, "DoMsgFloatCost", 1420 + hasPos, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &) -> std::string {
                         FakeMessage2 msg;
                         msg.type = cTSWinSceneGraph::kMsgFloatingCost;
                         int32_t amount = -450;
                         msg.void1 = &amount;
                         float pos[3] = {1.0f, 2.0f, 3.0f};
                         Name(pos, "costPos");
                         msg.void2 = hasPos ? pos : nullptr;
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r = CallSlot<bool>(f256, 3, &msg);
                         return r ? "1" : "0";
                     });
    }

    // Property notifications: edgeScrolling (0x0bd68837 -> true, raw byte 0x42), horz/vert rate (0x0d796a1e/22 -> false!).
    static constexpr uint32_t kPropMsgs[] = {
        cTSWinSceneGraph::kMsgEdgeScrollingProp,
        cTSWinSceneGraph::kMsgHorzScrollRateProp,
        cTSWinSceneGraph::kMsgVertScrollRateProp,
    };
    for (size_t pi = 0; pi < 3; ++pi) {
        for (int hasD2 = 0; hasD2 < 2; ++hasD2) {
            CompareSides(ctx, "DoMsgProp", 1430 + static_cast<uint32_t>(pi * 2 + hasD2), world, oursVT,
                         [&](cTSWinSceneGraph *obj, bool, World &) -> std::string {
                             alignas(4) uint8_t anyBuf[8] = {0, 0, 0, 0, 0x42, 0, 0, 0};
                             if (pi > 0) {
                                 float rate = pi == 1 ? 3.5f : 0.75f;
                                 std::memcpy(anyBuf + 4, &rate, 4);
                             }
                             FakeMessage2 msg;
                             msg.type = kPropMsgs[pi];
                             msg.hasData2 = hasD2 != 0;
                             msg.void2 = anyBuf;
                             void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                             const bool r = CallSlot<bool>(f256, 3, &msg);
                             return r ? "1" : "0";
                         });
        }
    }

    // Demo effect (0x4cb3b26b): fxMgr null, stateCtrl null, nhood/lot/other x createResult 0/1.
    for (int mode = 0; mode < 7; ++mode) {
        CompareSides(ctx, "DoMsgDemoFx", 1450 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         if (mode == 0) w.commonSys.fxMgr = nullptr;
                         else if (mode == 1) w.globals.stateCtrl = nullptr;
                         else if (mode == 2) {
                             w.stateCtrl.modeId = 0xabea28c7u;
                             w.fxMgr.createResult = true;
                         } else if (mode == 3) {
                             w.stateCtrl.modeId = 0xabea28c7u;
                             w.fxMgr.createResult = false;
                         } else if (mode == 4) {
                             w.stateCtrl.modeId = 0x0bea28c2u;
                             w.fxMgr.createResult = true;
                         } else if (mode == 5) {
                             w.stateCtrl.modeId = 0x0bea28c2u;
                             w.fxMgr.createResult = false;
                         } else {
                             w.stateCtrl.modeId = 0x99999999u;
                         }
                         FakeMessage2 msg;
                         msg.type = cTSWinSceneGraph::kMsgDemoEffect;
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r = CallSlot<bool>(f256, 3, &msg);
                         return r ? "1" : "0";
                     });
    }

    // Focus tick (0xad07f2ce): combinations of mHasKeyboardFocus, mEdgeScrollingActive, toolbar, tool.
    for (uint32_t mask = 0; mask < 16; ++mask) {
        CompareSides(ctx, "DoMsgFocusTick", 1470 + mask, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         obj->mHasKeyboardFocus = (mask & 1u) != 0;
                         obj->mEdgeScrollingActive = (mask & 2u) != 0;
                         w.toolbarAnswer = (mask & 4u) ? &w.toolbar : nullptr;
                         w.toolbar.tool = (mask & 8u) ? &w.userTool : nullptr;
                         FakeMessage2 msg;
                         msg.type = cTSWinSceneGraph::kMsgFocusTick;
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r = CallSlot<bool>(f256, 3, &msg);
                         return r ? "1" : "0";
                     });
    }

    // Relay action (0xccb3b274) and unknown service toggle (0xecb3b320).
    for (int mode = 0; mode < 5; ++mode) {
        CompareSides(ctx, "DoMsgRelayAndUnk", 1490 + mode, world, oursVT,
                     [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                         FakeMessage2 msg;
                         if (mode < 2) {
                             msg.type = cTSWinSceneGraph::kMsgRelayAction;
                             w.msgSrvAnswer = mode == 1 ? &w.msgSrv : nullptr;
                         } else {
                             msg.type = cTSWinSceneGraph::kMsgServiceToggle;
                             w.fw.unkSvc = mode == 2 ? nullptr : &w.unkSvc;
                             msg.data1 = mode == 3 ? 0u : 7u;
                         }
                         void *f256 = static_cast<cIGZMessageTarget2 *>(obj);
                         const bool r = CallSlot<bool>(f256, 3, &msg);
                         return r ? "1" : "0";
                     });
    }
}

// ============================================================================
// 10. Slots (all 3 faces + 25 forwarded Lane 2/3 slots) & Adapters (0x5b9972, 0x5bceee)
// ============================================================================
DIFF_TEST(cTSWinSceneGraph_SlotsAndAdapters, 0x5bceee)
{
    StandIns si;
    World world;
    gW = &world;
    const auto &oursVT = OursVT();

    // Part A: Verify slot indices on all 3 faces match game vtables + verify GetEventIds (0x5b8510) & AsIGZWin (0x5b8509) & GetRootSceneNode (0x169f60).
    {
        auto checkSlot = [&](const char *name, uint32_t vtRva, unsigned slots, uint32_t fnRva, unsigned expected) {
            const unsigned got = shape::SlotOf(vtRva, slots, fnRva);
            if (got != expected) {
                ctx.Fail("SlotOf(%s, rva=%06x): got=%u expected=%u", name, fnRva, got, expected);
            }
        };
        // +0 face (174 slots)
        checkSlot("+0.QI", kGameVT0, 174, kRvaQI, 0);
        checkSlot("+0.AddRef", kGameVT0, 174, kRvaAddRef, 1);
        checkSlot("+0.Release", kGameVT0, 174, kRvaRelease, 2);
        checkSlot("+0.DoWinMsg", kGameVT0, 174, kRvaDoWinMessage, 3);
        checkSlot("+0.Activate", kGameVT0, 174, kRvaActivate, 4);
        checkSlot("+0.Teardown", kGameVT0, 174, kRvaTeardown, 5);
        checkSlot("+0.SetArea", kGameVT0, 174, kRvaSetArea, 64);
        checkSlot("+0.Draw", kGameVT0, 174, kRvaDraw, 101);
        checkSlot("+0.SetF4", kGameVT0, 174, kRvaSetF4Bytes, 120);
        checkSlot("+0.OnKeyDown", kGameVT0, 174, kRvaOnKeyDown, 151);
        checkSlot("+0.MouseEnter", kGameVT0, 174, kRvaOnMouseEnter, 162);
        checkSlot("+0.MouseExit", kGameVT0, 174, kRvaOnMouseExit, 163);
        checkSlot("+0.OnTick", kGameVT0, 174, kRvaOnTick, 164);
        checkSlot("+0.DelDtor", kGameVT0, 174, kRvaDelDtor, 170);
        checkSlot("+0.Slot171", kGameVT0, 174, kRvaSlot171, 171);
        checkSlot("+0.UpdateHover", kGameVT0, 174, kRvaUpdateHoverPick, 173);
        // +248 face (51 slots)
        checkSlot("+248.QI", kGameVT248, 51, kRvaQI248, 0);
        checkSlot("+248.AddRef", kGameVT248, 51, kRvaAddRef248, 1);
        checkSlot("+248.Release", kGameVT248, 51, kRvaRelease248, 2);
        checkSlot("+248.GetEventIds", kGameVT248, 51, kRvaGetEventIds, 13);
        checkSlot("+248.AsIGZWin", kGameVT248, 51, kRvaAsIGZWin, 15);
        checkSlot("+248.SetCursor", kGameVT248, 51, kRvaSetCursor, 17);
        checkSlot("+248.SetCursorAtP", kGameVT248, 51, kRvaSetCursorAtPriority, 18);
        checkSlot("+248.SetHoverPickIncludesWalls", kGameVT248, 51, kRvaSetHoverPickIncludesWalls, 19);
        checkSlot("+248.GetCursorAtP", kGameVT248, 51, kRvaGetCursorAtPriority, 20);
        checkSlot("+248.GetRootNode", kGameVT248, 51, kRvaGetRootSceneNode, 35);
        checkSlot("+248.AddTooltip", kGameVT248, 51, kRvaAddTooltip, 36);
        checkSlot("+248.RemTooltips", kGameVT248, 51, kRvaRemoveAllTooltips, 37);
        checkSlot("+248.SetAccel", kGameVT248, 51, kRvaSetAcceleratorTable, 46);
        checkSlot("+248.SetFrozen", kGameVT248, 51, kRvaSetUseFrozenCursor, 47);
        checkSlot("+248.GetCursorPos", kGameVT248, 51, kRvaGetCursorPos, 48);
        checkSlot("+248.SetWait", kGameVT248, 51, kRvaSetWaitCursor, 49);
        checkSlot("+248.DelDtor", kGameVT248, 51, kRvaDelDtor248, 50);
        // +256 face (4 slots)
        checkSlot("+256.QI", kGameVT256, 4, kRvaQI256, 0);
        checkSlot("+256.AddRef", kGameVT256, 4, kRvaAddRef248 - 11, 1); // 0x5b84f3
        checkSlot("+256.Release", kGameVT256, 4, kRvaRelease256, 2);
        checkSlot("+256.DoMessage", kGameVT256, 4, kRvaDoMessage, 3);

        // Diff GetEventIds (+248[13]), AsIGZWin (+248[15]), GetRootSceneNode (+248[35]) on both sides.
        // Stand in the static behavior registry (0x1480d0) to avoid game CRT static initialization in the harness.
        static nGZEvent::cEventAttributeMap *gRegMap = nullptr;
        auto standReg = +[]() -> nGZEvent::cEventAttributeMap * { return gRegMap; };
        shape::StandIn regStand{0x1480d0, &nGZEvent::cAbstractBehaviorType::Registry, standReg};
        for (int regMode = 0; regMode < 2; ++regMode) {
            nGZEvent::cEventAttributeMap regMap;
            if (regMode == 1) {
                regMap[0x1111u] = {0x1111u, nullptr, 0, 0, 0, 0};
                regMap[0x2222u] = {0x2222u, nullptr, 0, 0, 0, 0};
            }
            gRegMap = &regMap;
            CompareSides(ctx, "SmallSlots", 1500 + regMode, world, oursVT,
                         [&](cTSWinSceneGraph *obj, bool, World &w) -> std::string {
                             obj->mRootSceneNode.Assign(w.rootNode.AsTree());
                             auto *f248 = static_cast<cITSWinSceneGraph *>(obj);
                             nGZEvent::cAttributeIDRange ev = f248->GetEventIds();
                             std::string ids;
                             if (ev.mCurrent && ev.mEnd) {
                                 while (!ev.mCurrent->IsEqual(ev.mEnd)) {
                                     char idb[16];
                                     std::snprintf(idb, sizeof(idb), "%x,", ev.mCurrent->Get());
                                     ids += idb;
                                     ev.mCurrent->Next();
                                 }
                             }
                             nGZEvent::ReleaseIteratorRange(reinterpret_cast<cIGZUnknown *const *>(&ev));
                             void *asWin = CallSlot<void *>(f248, 15);
                             void *root = CallSlot<void *>(f248, 35);
                             char b[128];
                             std::snprintf(b, sizeof(b), "ids=[%s]|w=%s|r=%s", ids.c_str(), DescribePtr(asWin).c_str(),
                                           DescribePtr(root).c_str());
                             return b;
                         });
            gRegMap = nullptr;
        }
    }

    // Part B: Direct differential test for cTSSceneCostIndicator::Detach (0x5bceee) with arity-matched trap vtable.
    // All 8 combinations of (mOwner null/non-null, mWin null/non-null, mBuffer null/non-null).
    void *trapVt[4] = {
        shape::TrapFor<&TrapHit>(2),
        shape::TrapFor<&TrapHit>(0),
        shape::TrapFor<&TrapHit>(0),
        shape::TrapFor<&TrapHit>(0),
    };
    for (uint32_t mask = 0; mask < 8; ++mask) {
        ++ctx.cases;
        std::vector<std::string> logs[2];
        bool rets[2] = {false, false};
        uint8_t after[2][sizeof(TestCostIndicatorLayout)];
        for (int side = 0; side < 2; ++side) {
            world.Reset(1600 + mask);
            gW = &world;
            gLog = &logs[side];
            gTrapHits = 0;

            TestCostIndicatorLayout ind{};
            std::memset(&ind, 0x33, sizeof(ind));
            ind.mVTable = trapVt;
            ind.mRefCount = 1;
            *reinterpret_cast<void **>(&ind.mBuffer) = nullptr;
            *reinterpret_cast<void **>(&ind.mWin) = nullptr;
            ind.mOwner = (mask & 1u) ? &world.parentWin : nullptr;
            if (mask & 2u) ind.mWin.Assign(&world.callouts[0]);
            if (mask & 4u) ind.mBuffer.Assign(&world.costBuf);

            rets[side] = side == 0 ? ctx.Original<bool(__thiscall *)(void *)>(kRvaDetachCostIndicator)(&ind)
                                   : reinterpret_cast<cTSSceneCostIndicator *>(&ind)->Detach();
            if (gTrapHits != 0) ctx.Fail("Detach adapter mask=%u side=%d tripped trap %u times", mask, side, gTrapHits);
            std::memcpy(after[side], &ind, sizeof(ind));
            gLog = nullptr;
        }
        if (rets[0] != rets[1] || std::memcmp(after[0], after[1], sizeof(after[0])) != 0) {
            ctx.Fail("Detach adapter mask=%u ret/state mismatch (%u vs %u)", mask, rets[0] ? 1u : 0u, rets[1] ? 1u : 0u);
        }
        DiffLogs(ctx, "DetachAdapter", 1600 + mask, logs[0], logs[1]);
    }
}
