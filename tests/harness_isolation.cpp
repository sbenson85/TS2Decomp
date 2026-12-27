// Regression tests for Review #4 P0 harness isolation (CP#72, CP#81, CP#85):
// - uiworld::CountRefs / RefTracker / World refcount tracking: real mutable counters, ordered logs,
//   configurable initial refcount, ResetRefs across repeated orig/ours runs, balance checking, and
//   Release-at-zero underflow detection (simulating the CP#85 borrowed-pointer extra Release bug).
// - uiworld::Cells RAII save/restore for all 5 newly watched global cells across normal and early exit.
#include "difftest.h"
#include "ui_world_fx.h"

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

uint32_t CallAddRef(uiworld::Fake &f)
{
    return cc_test::CallSlot<uint32_t>(f.get(), uiworld::slot::kAddRef);
}

uint32_t CallRelease(uiworld::Fake &f)
{
    return cc_test::CallSlot<uint32_t>(f.get(), uiworld::slot::kRelease);
}

constexpr uint32_t kNewlyWatchedCells[] = {
    0x10f51b0u, // UI defaults service cache (cIGZUIDefaults)
    0x10cc288u, // TSGlobals cache (cTSGlobals)
    0x10cc2e4u, // cached window manager (cIGZWinMgr, GetCachedWinMgr 0x20e087)
    0x10f519cu, // cached message server 2 (cIGZMessageServer2, GetCachedMessageServer 0x9c5a89)
    0x10cc2a8u, // game state controller cache (cITSGameStateController)
    0x10faf6cu, // persist system service cache (cITSPersistSystem)
    0x1015d5cu, // cRZFastAllocator<cTSWantInstance>::mCurrent
};

} // namespace

DIFF_TEST(HarnessIsolation_CountRefsMutableAndOrdered, 0x0)
{
    uiworld::Fake font{"font"};
    auto state = uiworld::CountRefs(font); // default initial = 1
    uiworld::gLog.clear();

    const uint32_t r1 = CallAddRef(font); // 1 -> 2
    const uint32_t r2 = CallAddRef(font); // 2 -> 3
    const uint32_t r3 = CallRelease(font); // 3 -> 2
    const uint32_t r4 = CallRelease(font); // 2 -> 1
    ++ctx.cases;

    if (r1 != 2u || r2 != 3u || r3 != 2u || r4 != 1u) {
        ctx.Fail("unexpected refcount sequence: got %u,%u,%u,%u (expected 2,3,2,1)", r1, r2, r3, r4);
        return;
    }
    if (state->count != 1u || state->addRefs != 2u || state->releases != 2u || state->underflows != 0u || !state->Balanced()) {
        ctx.Fail("unexpected refstate: count=%u add=%u rel=%u under=%u",
                 state->count, state->addRefs, state->releases, state->underflows);
        return;
    }
    const std::vector<std::string> expected{"font.AddRef", "font.AddRef", "font.Release", "font.Release"};
    if (uiworld::gLog != expected) {
        ctx.Fail("unexpected AddRef/Release log order (len=%zu)", uiworld::gLog.size());
        return;
    }

    // Configurable initial count.
    auto stateInit = uiworld::CountRefs(font, 3u);
    const uint32_t r5 = CallAddRef(font);  // 3 -> 4
    const uint32_t r6 = CallRelease(font); // 4 -> 3
    ++ctx.cases;
    if (r5 != 4u || r6 != 3u || !stateInit->Balanced()) {
        ctx.Fail("configurable initial=3 failed: r5=%u r6=%u count=%u", r5, r6, stateInit->count);
    }
}

DIFF_TEST(HarnessIsolation_CountRefsUnderflowAndBalance, 0x0)
{
    // Simulate CP#85: caller borrows a pointer (initial refcount 1) and calls Release() without a matching AddRef,
    // followed by a second Release() at refcount 0.
    uiworld::Fake font{"borrowedFont"};
    auto state = uiworld::CountRefs(font, 1u);
    uiworld::gLog.clear();

    const uint32_t first = CallRelease(font);  // 1 -> 0 (imbalanced!)
    ++ctx.cases;
    if (first != 0u || state->Balanced() || state->HasUnderflow()) {
        ctx.Fail("after first borrowed Release: ret=%u balanced=%d underflow=%d",
                 first, state->Balanced() ? 1 : 0, state->HasUnderflow() ? 1 : 0);
        return;
    }

    const uint32_t second = CallRelease(font); // 0 -> 0 (UNDERFLOW!)
    ++ctx.cases;
    if (second != 0u || !state->HasUnderflow() || state->underflows != 1u || state->count != 0u) {
        ctx.Fail("underflow not caught cleanly: ret=%u count=%u underflows=%u",
                 second, state->count, state->underflows);
        return;
    }
    const std::vector<std::string> expected{"borrowedFont.Release", "borrowedFont.Release.UNDERFLOW"};
    if (uiworld::gLog != expected) {
        ctx.Fail("expected unmistakable UNDERFLOW log entry (len=%zu)", uiworld::gLog.size());
        return;
    }

    // RefTracker + World integration: ResetRefs clears state cleanly between orig and ours runs.
    uiworld::World world(ctx);
    uiworld::gLog.clear();
    CallRelease(world.winMgr); // 1 -> 0
    std::string why;
    if (world.CheckRefBalance(&why) || why.find("winMgr") == std::string::npos) {
        ctx.Fail("World::CheckRefBalance failed to report winMgr imbalance: '%s'", why.c_str());
        return;
    }
    if (!world.CheckNoUnderflow(&why)) {
        ctx.Fail("World::CheckNoUnderflow falsely reported underflow: '%s'", why.c_str());
        return;
    }
    CallRelease(world.winMgr); // 0 -> UNDERFLOW
    ++ctx.cases;
    if (!world.HasUnderflow() || world.Underflows() != 1u || world.CheckNoUnderflow(&why) ||
        why.find("underflowed") == std::string::npos) {
        ctx.Fail("World underflow check failed: has=%d count=%u why='%s'",
                 world.HasUnderflow() ? 1 : 0, world.Underflows(), why.c_str());
        return;
    }
    world.ResetRefs();
    ++ctx.cases;
    if (world.HasUnderflow() || world.RefCount(world.winMgr) != 1u || !world.CheckRefBalance(&why)) {
        ctx.Fail("World::ResetRefs did not restore clean state: has=%d count=%u why='%s'",
                 world.HasUnderflow() ? 1 : 0, world.RefCount(world.winMgr), why.c_str());
        return;
    }

    // Confirm FailureNotes.errors unconditionally reports both deliberate underflows (borrowedFont and winMgr)
    // before clearing them so this regression test itself passes cleanly.
    std::vector<std::string> reportedErrors;
    uiworld::detail::ReportRefUnderflowErrors(reportedErrors);
    bool sawBorrowed = false, sawWinMgr = false;
    for (const std::string &e : reportedErrors) {
        if (e.find("borrowedFont") != std::string::npos) sawBorrowed = true;
        if (e.find("winMgr") != std::string::npos) sawWinMgr = true;
    }
    ++ctx.cases;
    if (reportedErrors.size() != 2u || !sawBorrowed || !sawWinMgr) {
        ctx.Fail("FailureNotes.errors did not report expected underflows (count=%zu, borrowed=%d, winMgr=%d)",
                 reportedErrors.size(), sawBorrowed ? 1 : 0, sawWinMgr ? 1 : 0);
        uiworld::ClearRefUnderflowErrors();
        return;
    }
    uiworld::ClearRefUnderflowErrors();
    reportedErrors.clear();
    uiworld::detail::ReportRefUnderflowErrors(reportedErrors);
    ++ctx.cases;
    if (!reportedErrors.empty()) {
        ctx.Fail("ClearRefUnderflowErrors did not clear pending errors (count=%zu)", reportedErrors.size());
    }
}

DIFF_TEST(HarnessIsolation_CellsRestoreAllWatchedGlobals, 0x0)
{
    constexpr size_t kCount = sizeof(kNewlyWatchedCells) / sizeof(kNewlyWatchedCells[0]);
    uint32_t original[kCount]{};
    for (size_t i = 0; i < kCount; ++i) original[i] = *ctx.image.At<uint32_t>(kNewlyWatchedCells[i]);

    // Normal scope exit (including double-write to verify first value seen is restored).
    {
        uiworld::Cells cells(ctx);
        for (size_t i = 0; i < kCount; ++i) {
            cells.Set(kNewlyWatchedCells[i], 0x11110000u + static_cast<uint32_t>(i));
            cells.Set(kNewlyWatchedCells[i], 0x22220000u + static_cast<uint32_t>(i));
        }
        ++ctx.cases;
    }
    for (size_t i = 0; i < kCount; ++i) {
        const uint32_t after = *ctx.image.At<uint32_t>(kNewlyWatchedCells[i]);
        if (after != original[i]) {
            ctx.Fail("normal exit: cell 0x%x not restored (got 0x%x, expected 0x%x)",
                     kNewlyWatchedCells[i], after, original[i]);
            return;
        }
    }

    // Early exit via thrown exception.
    bool caught = false;
    try {
        uiworld::Cells cells(ctx);
        for (size_t i = 0; i < kCount; ++i) cells.Set(kNewlyWatchedCells[i], 0xdead0000u + static_cast<uint32_t>(i));
        throw std::runtime_error("simulated early exit");
    } catch (const std::runtime_error &) {
        caught = true;
    }
    ++ctx.cases;
    if (!caught) {
        ctx.Fail("expected thrown exception to be caught");
        return;
    }
    for (size_t i = 0; i < kCount; ++i) {
        const uint32_t after = *ctx.image.At<uint32_t>(kNewlyWatchedCells[i]);
        if (after != original[i]) {
            ctx.Fail("early exit: cell 0x%x not restored (got 0x%x, expected 0x%x)",
                     kNewlyWatchedCells[i], after, original[i]);
            return;
        }
    }
}
