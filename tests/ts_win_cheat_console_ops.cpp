// Differential tests for cTSWinCheatConsole in standalone shape (part 2: UpdateLayout,
// DoMessage/CreateConsoleWindow, DoWinProcMessage/TabComplete, History & helpers).
#include "ts_win_cheat_console_fakes.h"

using namespace appdebugger;
using namespace cc_test;

// ---------------------------------------------------------------------------------------------------------------------
// 6. UpdateLayout (0xcab580) across toggle/expanded/clamping boundaries.
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_UpdateLayout, 0xcab580)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    gTestThreadId = GetCurrentThreadId();
    auto origUpdate = ctx.Original<bool(__thiscall *)(void *, bool)>(0xcab580);

    const cGZRect kRects[] = {
        {10, 20, 310, 220}, // normal: outRight > left, outBottom > top
        {10, 20, 13, 35},   // clamps BOTH outRight -> left and outBottom -> top
        {10, 20, 15, 41},   // exact boundary: right-5 == left (10), bottom-16-5 == top (20)
        {10, 20, 16, 42},   // 1 past boundary: right-5 == 11, bottom-16-5 == 21
    };
    for (const cGZRect &rect : kRects) {
        for (int cfg = 0; cfg < 8; ++cfg) {
            const bool hasWin = (cfg & 1) != 0;
            const bool toggle = (cfg & 2) != 0;
            const bool initExpanded = (cfg & 4) != 0;
            std::vector<std::string> logs[2];
            std::string snaps[2];
            bool rets[2] = {};

            for (int side = 0; side < 2; ++side) {
                cfx::gLog.clear();
                cfx::Fake winGen("winGen"), consoleWin("consoleWin"), inEdit("inEdit"), inWin("inWin"),
                    outEdit("outEdit"), outWin("outWin");
                AddRefCountedFake(winGen);
                AddRefCountedFake(inEdit);
                AddRefCountedFake(outEdit);
                winGen.On(3, 0, [&](void *, const uint32_t *) {
                    cfx::Log("winGen.GetWindow()");
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
                });
                winGen.On(10, 1, [&](void *, const uint32_t *a) {
                    *reinterpret_cast<cGZRect *>(a[0]) = rect;
                    cfx::Log("winGen.GetClientArea()");
                    return 1u;
                });
                consoleWin.On(50, 0, [&](void *, const uint32_t *) {
                    cfx::Log("consoleWin.GetHeight()");
                    return 240u;
                });
                consoleWin.On(61, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.SetHeight(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                    return 0u;
                });
                inEdit.On(5, 0, [&](void *, const uint32_t *) {
                    cfx::Log("inEdit.GetWindow()");
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
                });
                inWin.On(50, 0, [&](void *, const uint32_t *) {
                    cfx::Log("inWin.GetHeight()");
                    return 16u;
                });
                inWin.On(63, 1, [&](void *, const uint32_t *a) {
                    auto *r = reinterpret_cast<const int32_t *>(a[0]);
                    cfx::Log("inWin.SetAreaRect(" + std::to_string(r[0]) + "," + std::to_string(r[1]) + "," +
                             std::to_string(r[2]) + "," + std::to_string(r[3]) + ")");
                    return 0u;
                });
                inWin.On(64, 4, [&](void *, const uint32_t *a) {
                    cfx::Log("inWin.SetArea(" + std::to_string(static_cast<int32_t>(a[0])) + "," +
                             std::to_string(static_cast<int32_t>(a[1])) + "," +
                             std::to_string(static_cast<int32_t>(a[2])) + "," +
                             std::to_string(static_cast<int32_t>(a[3])) + ")");
                    return 0u;
                });
                outEdit.On(5, 0, [&](void *, const uint32_t *) {
                    cfx::Log("outEdit.GetWindow()");
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
                });
                outWin.On(64, 4, [&](void *, const uint32_t *a) {
                    cfx::Log("outWin.SetArea(" + std::to_string(static_cast<int32_t>(a[0])) + "," +
                             std::to_string(static_cast<int32_t>(a[1])) + "," +
                             std::to_string(static_cast<int32_t>(a[2])) + "," +
                             std::to_string(static_cast<int32_t>(a[3])) + ")");
                    return 0u;
                });
                outWin.On(84, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("outWin.SetVisible(" + std::to_string(a[0]) + ")");
                    return 0u;
                });
                outWin.On(85, 0, [&](void *, const uint32_t *) {
                    cfx::Log("outWin.Hide()");
                    return 0u;
                });

                alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
                cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
                c->mExpanded = initExpanded;
                if (hasWin) {
                    c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
                    c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
                    c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
                }
                cfx::gLog.clear();

                rets[side] = side == 0 ? origUpdate(c, toggle) : c->UpdateLayout(toggle);
                std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                          {inEdit.get(), "inEdit"},
                                                          {outEdit.get(), "outEdit"}};
                snaps[side] = SnapshotConsole(c, known);
                logs[side] = cfx::gLog;
                DestroyConsoleInPlace(ctx, side, c);
            }
            ++ctx.cases;
            if (rets[0] != rets[1] || !rets[1]) ctx.Fail("cfg %d: ret %d/%d", cfg, rets[0], rets[1]);
            if (snaps[0] != snaps[1]) ctx.Fail("cfg %d: snaps differ:\n  orig: %s\n  ours: %s", cfg, snaps[0].c_str(), snaps[1].c_str());
            if (logs[0] != logs[1]) ctx.Fail("cfg %d: logs differ: %s", cfg, adt::FirstDifference(logs[0], logs[1]).c_str());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 7. DoMessage (0xcaa170) and CreateConsoleWindow (0xcaaed0).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_DoMessage_And_CreateConsoleWindow, 0xcaa170)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    gTestThreadId = GetCurrentThreadId();
    auto origCreateWin = ctx.Original<bool(__thiscall *)(void *)>(0xcaaed0);

    // 7a. DoMessage: null message, QI false, QI true + wrong type, QI true + kInitialId (with mWindow already set).
    for (int mode = 0; mode < 4; ++mode) {
        bool rets[2] = {};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            cfx::gLog.clear();
            cfx::Fake msg("msg"), stdMsg("stdMsg"), winGen("winGen");
            AddRefCountedFake(stdMsg);
            AddRefCountedFake(winGen);
            msg.On(0, 2, [&](void *, const uint32_t *a) {
                cfx::Log("msg.QI(" + cfx::Hex(a[0]) + ")");
                if (mode >= 2 && a[0] == cIGZMessage2Standard::kIid) {
                    StoreOutPtr(a[1], stdMsg.get());
                    return 1u;
                }
                return 0u;
            });
            msg.On(4, 0, [&](void *, const uint32_t *) {
                cfx::Log("msg.GetType()");
                return mode == 3 ? cTSWinCheatConsole::kInitialId : 0x11111111u;
            });
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            c->mWindow = static_cast<cIGZWinGen *>(winGen.get()); // CreateConsoleWindow returns true immediately
            cfx::gLog.clear();

            rets[side] = CallSlot<bool>(Face2(c), 3, mode == 0 ? nullptr : msg.get());
            logs[side] = cfx::gLog;
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (rets[0] != rets[1]) ctx.Fail("DoMessage mode %d: ret %d/%d", mode, rets[0], rets[1]);
        if (logs[0] != logs[1]) ctx.Fail("DoMessage mode %d: logs differ: %s", mode, adt::FirstDifference(logs[0], logs[1]).c_str());
    }

    // 7b. CreateConsoleWindow (0xcaaed0): all font modes (null, monospace, fallback-ok, fallback-null),
    //     winCtrlMgr null/present, mHidePending false/true!
    for (int fontMode = 0; fontMode < 4; ++fontMode) {
        for (int flags = 0; flags < 4; ++flags) {
            const bool withCtrlMgr = (flags & 1) != 0;
            const bool hidePending = (flags & 2) != 0;
            std::vector<std::string> logs[2];
            std::string snaps[2];
            bool rets[2] = {};

            for (int side = 0; side < 2; ++side) {
                cfx::gLog.clear();
                cfx::Fake fw("fw"), com("com"), winMgr("winMgr"), winCtrl("winCtrl"), fontSys("fontSys"),
                    font1("font1"), font2("font2"), mainWin("mainWin"), prevFocus("prevFocus"), winGen("winGen"),
                    consoleWin("consoleWin"), inEdit("inEdit"), inWin("inWin"), outEdit("outEdit"), outWin("outWin");
                AddRefCountedFake(winMgr);
                AddRefCountedFake(winCtrl);
                AddRefCountedFake(fontSys);
                AddRefCountedFake(font1);
                AddRefCountedFake(font2);
                AddRefCountedFake(winGen);
                AddRefCountedFake(inEdit);
                AddRefCountedFake(outEdit);

                fw.On(5, 3, [&](void *, const uint32_t *a) {
                    void *ans = nullptr;
                    if (a[0] == kWinMgrServiceId && a[1] == kWinMgrIid) ans = winMgr.get();
                    else if (a[0] == cGZWinCtrlMgr::kServiceId && a[1] == cIGZWinCtrlMgr::kIid && withCtrlMgr)
                        ans = winCtrl.get();
                    else if (a[0] == cIGZFontSys::kServiceId && a[1] == cIGZFontSys::kIid) ans = fontSys.get();
                    StoreOutPtr(a[2], ans);
                    cfx::Log("fw.GetSystemService(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")->" +
                             (ans ? "ok" : "null"));
                    return static_cast<uint32_t>(ans != nullptr);
                });
                com.On(3, 3, [&](void *, const uint32_t *a) {
                    StoreOutPtr(a[2], winGen.get());
                    cfx::Log("com.GetClassObject(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")");
                    return 1u;
                });
                winMgr.On(3, 0, [&](void *, const uint32_t *) {
                    cfx::Log("winMgr.GetMainWindow()");
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mainWin.get()));
                });
                winMgr.On(37, 0, [&](void *, const uint32_t *) {
                    cfx::Log("winMgr.GetFocus()");
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(prevFocus.get()));
                });
                winMgr.On(38, 1, [&](void *, const uint32_t *a) {
                    cfx::Log(std::string("winMgr.SetFocus(") +
                             (reinterpret_cast<void *>(a[0]) == prevFocus.get() ? "prevFocus" : "other") + ")");
                    return 0u;
                });
                winCtrl.On(32, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("winCtrl.GetColor(" + cfx::Hex(a[0]) + ")");
                    return 0x11223344u;
                });
                fontSys.On(11, 5, [&](void *, const uint32_t *a) {
                    auto *name = reinterpret_cast<const cIGZString *>(a[0]);
                    std::string s = name->ToChar();
                    cfx::Log("fontSys.FindFont(\"" + s + "\"," + std::to_string(a[1]) + "," + std::to_string(a[2]) +
                             "," + std::to_string(a[3]) + "," + std::to_string(a[4] & 0xff) + ")");
                    if (s == "Letter Gothic Std") {
                        return fontMode == 0 ? 0u : static_cast<uint32_t>(reinterpret_cast<uintptr_t>(font1.get()));
                    }
                    return fontMode == 2 ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(font2.get())) : 0u;
                });
                font1.On(40, 2, [&](void *, const uint32_t *a) {
                    std::string ch(reinterpret_cast<const char *>(a[0]), a[1]);
                    cfx::Log("font1.GetCharAdvance(\"" + ch + "\")");
                    if (fontMode == 1) return 8u; // monospace: b == space
                    return ch == "b" ? 9u : 4u;   // proportional -> triggers fallback
                });
                font1.On(16, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("font1.SetQuality(" + std::to_string(a[0]) + ")");
                    return 0u;
                });
                font1.On(37, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("font1.GetLineHeight(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
                    return 18u;
                });
                font2.On(40, 2, [&](void *, const uint32_t *a) {
                    std::string ch(reinterpret_cast<const char *>(a[0]), a[1]);
                    cfx::Log("font2.GetCharAdvance(\"" + ch + "\")");
                    return 7u;
                });
                font2.On(16, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("font2.SetQuality(" + std::to_string(a[0]) + ")");
                    return 0u;
                });
                font2.On(37, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("font2.GetLineHeight(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
                    return 22u;
                });

                mainWin.On(49, 0, [&](void *, const uint32_t *) {
                    cfx::Log("mainWin.GetWidth()");
                    return 800u;
                });
                mainWin.On(19, 1, [&](void *, const uint32_t *a) {
                    cfx::Log(std::string("mainWin.InsertChild(") +
                             (reinterpret_cast<void *>(a[0]) == consoleWin.get() ? "consoleWin" : "other") + ")");
                    return 1u;
                });
                winGen.On(3, 0, [&](void *, const uint32_t *) {
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
                });
                winGen.On(6, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("winGen.SetGenFlag(" + cfx::Hex(a[0]) + "," + std::to_string(a[1] & 0xff) + ")");
                    return 1u;
                });
                winGen.On(7, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("winGen.SetWinProc(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + ")");
                    return 1u;
                });
                winGen.On(10, 1, [&](void *, const uint32_t *a) {
                    *reinterpret_cast<cGZRect *>(a[0]) = {2, 2, 798, 198};
                    return 1u;
                });
                consoleWin.On(19, 1, [&](void *, const uint32_t *a) {
                    void *p = reinterpret_cast<void *>(a[0]);
                    cfx::Log(std::string("consoleWin.InsertChild(") +
                             (p == inWin.get() ? "inWin" : (p == outWin.get() ? "outWin" : "other")) + ")");
                    return 1u;
                });
                consoleWin.On(50, 0, [&](void *, const uint32_t *) { return 200u; });
                consoleWin.On(61, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.SetHeight(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                    return 0u;
                });
                consoleWin.On(62, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.SetSize(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
                    return 0u;
                });
                consoleWin.On(66, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.MoveTo(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + ")");
                    return 0u;
                });
                consoleWin.On(85, 0, [&](void *, const uint32_t *) {
                    cfx::Log("consoleWin.Hide()");
                    return 0u;
                });
                consoleWin.On(90, 1, [&](void *, const uint32_t *a) {
                    cfx::Log(std::string("consoleWin.SetCaption(\"") +
                             reinterpret_cast<const cIGZString *>(a[0])->ToChar() + "\")");
                    return 1u;
                });
                consoleWin.On(113, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.SetActiveChain(" + std::to_string(a[0] & 0xff) + ")");
                    return 1u;
                });
                consoleWin.On(120, 3, [&](void *, const uint32_t *a) {
                    cfx::Log("consoleWin.SetBg(" + std::to_string(a[0] & 0xff) + "," + std::to_string(a[1] & 0xff) +
                             "," + std::to_string(a[2] & 0xff) + ")");
                    return 0u;
                });
                inEdit.On(5, 0, [&](void *, const uint32_t *) {
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
                });
                inEdit.On(9, 1, [&](void *, const uint32_t *a) {
                    void *p = reinterpret_cast<void *>(a[0]);
                    cfx::Log(std::string("inEdit.SetFont(") + (p == font1.get() ? "font1" : "font2") + ")");
                    return 0u;
                });
                inEdit.On(12, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("inEdit.SetColor(" + std::to_string(a[0]) + "," + cfx::Hex(a[1]) + ")");
                    return 1u;
                });
                inEdit.On(33, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("inEdit.SetMaxText(" + std::to_string(a[0]) + ")");
                    return 0u;
                });
                inEdit.On(82, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("inEdit.SetFlagBits(" + cfx::Hex(a[0]) + ")");
                    return 0u;
                });
                inWin.On(50, 0, [&](void *, const uint32_t *) { return 16u; });
                inWin.On(61, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("inWin.SetHeight(" + std::to_string(a[0]) + ")");
                    return 0u;
                });
                inWin.On(63, 1, [&](void *, const uint32_t *) { return 0u; });
                inWin.On(64, 4, [&](void *, const uint32_t *) { return 0u; });
                inWin.On(113, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("inWin.SetActiveChain(" + std::to_string(a[0] & 0xff) + ")");
                    return 1u;
                });
                void *installedFilter = nullptr;
                inWin.On(129, 1, [&](void *, const uint32_t *a) {
                    installedFilter = reinterpret_cast<void *>(a[0]);
                    bool isFilter = installedFilter && vtpair::IsTable(vtpair::WordAt(installedFilter), cInputEditFilter::kVTable);
                    cfx::Log(std::string("inWin.AddMessageHook(filter=") + (isFilter ? "ok" : "bad") + ")");
                    return 1u;
                });
                outEdit.On(5, 0, [&](void *, const uint32_t *) {
                    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
                });
                outEdit.On(9, 1, [&](void *, const uint32_t *a) {
                    void *p = reinterpret_cast<void *>(a[0]);
                    cfx::Log(std::string("outEdit.SetFont(") + (p == font1.get() ? "font1" : "font2") + ")");
                    return 0u;
                });
                outEdit.On(12, 2, [&](void *, const uint32_t *a) {
                    cfx::Log("outEdit.SetColor(" + std::to_string(a[0]) + "," + cfx::Hex(a[1]) + ")");
                    return 1u;
                });
                outEdit.On(82, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("outEdit.SetFlagBits(" + cfx::Hex(a[0]) + ")");
                    return 0u;
                });
                outEdit.On(84, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("outEdit.ClearFlagBits(" + cfx::Hex(a[0]) + ")");
                    return 0u;
                });
                outWin.On(64, 4, [&](void *, const uint32_t *) { return 0u; });
                outWin.On(84, 1, [&](void *, const uint32_t *) { return 0u; });
                outWin.On(85, 0, [&](void *, const uint32_t *) { return 0u; });
                outWin.On(113, 1, [&](void *, const uint32_t *a) {
                    cfx::Log("outWin.SetActiveChain(" + std::to_string(a[0] & 0xff) + ")");
                    return 1u;
                });

                adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
                COMDirectorOverride comGlob(ctx, com.get());

                alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
                cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
                cfx::gConsoleBase = raw;
                c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
                c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
                c->mHidePending = hidePending;
                cfx::gLog.clear();

                rets[side] = side == 0 ? origCreateWin(c) : c->CreateConsoleWindow();
                if (installedFilter) CallSlot<void *>(static_cast<uint8_t *>(installedFilter) + 4, 0, 1u);

                std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                          {inEdit.get(), "inEdit"},
                                                          {outEdit.get(), "outEdit"}};
                snaps[side] = SnapshotConsole(c, known);
                logs[side] = cfx::gLog;
                cfx::gConsoleBase = nullptr;
                DestroyConsoleInPlace(ctx, side, c);
            }
            ++ctx.cases;
            if (rets[0] != rets[1] || !rets[1]) ctx.Fail("font=%d flags=%d: ret %d/%d", fontMode, flags, rets[0], rets[1]);
            if (snaps[0] != snaps[1]) ctx.Fail("font=%d flags=%d: snaps differ:\n  orig: %s\n  ours: %s", fontMode, flags, snaps[0].c_str(), snaps[1].c_str());
            if (logs[0] != logs[1]) ctx.Fail("font=%d flags=%d: logs differ: %s", fontMode, flags, adt::FirstDifference(logs[0], logs[1]).c_str());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 8. DoWinProcMessage (0xcaa540) and TabComplete (0xcaa220): all switch arms, Enter/history/help/expand, Up/Down, Tab.
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_DoWinProcMessage_And_TabComplete, 0xcaa540)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();
    adt::AllocatorFake allocFake(ctx);

    struct EnterCase {
        const char *text;
        bool expanded;
        bool cmdOk;
        bool unixStyle;
        uint32_t limit;
    };
    const EnterCase kEnterCases[] = {
        {"", false, true, false, 3},
        {"motherlode", false, true, false, 3},          // collapsed + ok + not help -> hides
        {"motherlode", false, false, false, 3},         // collapsed + failed -> expands!
        {"HELP me", false, true, false, 3},             // collapsed + ok + "help" -> expands!
        {"help", true, true, false, 3},                 // already expanded
        {"prevCmd", true, true, false, 3},              // duplicate skipped in DOS style
        {"prevCmd", true, true, true, 3},               // duplicate kept in UNIX style
        {"PREVCmd", true, true, false, 3},              // case-sensitive != duplicate
        {"brand_new_command_long_text", true, true, false, 2}, // hits mHistoryLimit=2 -> erases oldest!
    };

    // 8a. Enter cases (0x9b1552d5 param2=0x0d) + wrong-object guard + disk SaveHistory on Enter.
    for (size_t ci = 0; ci < sizeof(kEnterCases) / sizeof(kEnterCases[0]) + 1; ++ci) {
        const bool wrongObj = (ci == sizeof(kEnterCases) / sizeof(kEnterCases[0]));
        const EnterCase ec = wrongObj ? kEnterCases[1] : kEnterCases[ci];

        std::vector<std::string> logs[2];
        std::string snaps[2];
        std::string savedOnEnter[2];
        bool rets[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::wstring enterFile = difftest::SandboxPath(L"cheat_enter_save_" + std::to_wstring(ci) + L"_" +
                                                           std::to_wstring(side) + L".txt");
            DeleteFileW(enterFile.c_str());
            cfx::gLog.clear();
            cfx::Fake fw("fw"), winMgr("winMgr"), cheatSys("cheatSys"), winGen("winGen"), consoleWin("consoleWin"),
                inEdit("inEdit"), inWin("inWin"), outEdit("outEdit"), outWin("outWin");
            AddRefCountedFake(winMgr);
            AddRefCountedFake(cheatSys);
            AddRefCountedFake(winGen);
            AddRefCountedFake(inEdit);
            AddRefCountedFake(outEdit);

            fw.On(5, 3, [&](void *, const uint32_t *a) {
                void *ans = nullptr;
                if (a[0] == kWinMgrServiceId && a[1] == kWinMgrIid) ans = winMgr.get();
                else if (a[0] == cITSCheatSystem::kClsid && a[1] == cITSCheatSystem::kIid) ans = cheatSys.get();
                StoreOutPtr(a[2], ans);
                return static_cast<uint32_t>(ans != nullptr);
            });
            cheatSys.On(7, 1, [&](void *, const uint32_t *a) {
                cfx::Log(std::string("cheatSys.Execute(\"") + reinterpret_cast<const char *>(a[0]) + "\")");
                return static_cast<uint32_t>(ec.cmdOk);
            });
            winMgr.On(38, 1, [&](void *, const uint32_t *a) {
                cfx::Log(std::string("winMgr.SetFocus(") + (reinterpret_cast<void *>(a[0]) == inWin.get() ? "inWin" : "other") + ")");
                return 0u;
            });
            winGen.On(3, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
            });
            winGen.On(10, 1, [&](void *, const uint32_t *a) {
                *reinterpret_cast<cGZRect *>(a[0]) = {0, 0, 400, 200};
                return 1u;
            });
            consoleWin.On(50, 0, [&](void *, const uint32_t *) { return 200u; });
            consoleWin.On(61, 1, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.SetHeight(" + std::to_string(a[0]) + ")");
                return 0u;
            });
            inEdit.On(5, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
            });
            inEdit.On(47, 1, [&](void *, const uint32_t *a) {
                reinterpret_cast<cIGZString *>(a[0])->FromChar(ec.text);
                cfx::Log("inEdit.GetText()");
                return 0u;
            });
            inEdit.On(51, 3, [&](void *, const uint32_t *a) {
                cfx::Log("inEdit.SetTextRaw(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                         std::to_string(a[2] & 0xff) + ")");
                return 1u;
            });
            inEdit.On(72, 1, [&](void *, const uint32_t *a) {
                cfx::Log("inEdit.SetInsertIndex(" + std::to_string(a[0]) + ")");
                return 1u;
            });
            inWin.On(50, 0, [&](void *, const uint32_t *) { return 16u; });
            inWin.On(63, 1, [&](void *, const uint32_t *) { return 0u; });
            inWin.On(64, 4, [&](void *, const uint32_t *) { return 0u; });
            outEdit.On(5, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
            });
            outWin.On(64, 4, [&](void *, const uint32_t *) { return 0u; });
            outWin.On(84, 1, [&](void *, const uint32_t *) { return 0u; });
            outWin.On(85, 0, [&](void *, const uint32_t *) { return 0u; });

            adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            c->mInitialized = true;
            c->mExpanded = ec.expanded;
            c->mUnixHistoryStyle = ec.unixStyle;
            c->mHistoryLimit = ec.limit;
            c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
            c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
            c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
            cRZString h0("firstCmd"), h1("prevCmd");
            c->mHistory.PushBackAny(h0);
            c->mHistory.PushBackAny(h1);
            c->mHistoryCursor = 2;
            if (ci == 1) c->mHistoryPath.mString = Utf8(enterFile);
            cfx::gLog.clear();

            WindowMessage msg{};
            msg.id = 0x9b1552d5u;
            msg.object = wrongObj ? outEdit.get() : inEdit.get();
            msg.param2 = 0x0d;
            rets[side] = CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(nullptr), &msg);
            if (ci == 1) {
                savedOnEnter[side] = ReadSandboxFile(enterFile);
                c->mHistoryPath.mString.clear();
            }
            DeleteFileW(enterFile.c_str());

            std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                      {inEdit.get(), "inEdit"},
                                                      {outEdit.get(), "outEdit"}};
            snaps[side] = SnapshotConsole(c, known);
            logs[side] = cfx::gLog;
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (rets[0] != rets[1] || rets[1]) ctx.Fail("enter %zu: ret %d/%d", ci, rets[0], rets[1]);
        if (savedOnEnter[0] != savedOnEnter[1]) {
            ctx.Fail("enter %zu: savedOnEnter differs: '%s' vs '%s'", ci, savedOnEnter[0].c_str(),
                     savedOnEnter[1].c_str());
        }
        if (snaps[0] != snaps[1]) ctx.Fail("enter %zu: snaps differ:\n  orig: %s\n  ours: %s", ci, snaps[0].c_str(), snaps[1].c_str());
        if (logs[0] != logs[1]) ctx.Fail("enter %zu: logs differ: %s", ci, adt::FirstDifference(logs[0], logs[1]).c_str());
    }

    // 8b. All other WinProc switch arms + Up/Down history stepping + Tab completion (forward/backward wrap-around).
    const char *kMatches[] = {"alpha", "beta_long_command_name", "gamma"};
    for (int arm = 0; arm < 22; ++arm) {
        std::vector<std::string> logs[2];
        std::string snaps[2];
        bool rets[2] = {};
        size_t freedCounts[2] = {};
        for (int side = 0; side < 2; ++side) {
            allocFake.Release();
            cfx::gLog.clear();
            cfx::Fake fw("fw"), winMgr("winMgr"), cheatSys("cheatSys"), winGen("winGen"), consoleWin("consoleWin"),
                inEdit("inEdit"), inWin("inWin"), outEdit("outEdit"), outWin("outWin");
            AddRefCountedFake(winMgr);
            AddRefCountedFake(cheatSys);
            AddRefCountedFake(winGen);
            AddRefCountedFake(inEdit);
            AddRefCountedFake(outEdit);

            fw.On(5, 3, [&](void *, const uint32_t *a) {
                void *ans = nullptr;
                if (a[0] == kWinMgrServiceId && a[1] == kWinMgrIid) ans = winMgr.get();
                else if (a[0] == cITSCheatSystem::kClsid && a[1] == cITSCheatSystem::kIid) ans = cheatSys.get();
                StoreOutPtr(a[2], ans);
                return static_cast<uint32_t>(ans != nullptr);
            });
            cheatSys.On(8, 2, [&](void *, const uint32_t *a) {
                cfx::Log(std::string("cheatSys.GetMatching(\"") + reinterpret_cast<const char *>(a[0]) + "\")");
                if (arm == 18) return 0u; // false
                auto *vec = reinterpret_cast<ServiceBlockVector *>(a[1]);
                const size_t n = (arm == 19) ? 0u : 3u;
                if (n > 0) {
                    auto **buf = static_cast<const char **>(::operator new(n * sizeof(const char *)));
                    allocFake.Track(buf);
                    for (size_t i = 0; i < n; ++i) buf[i] = kMatches[i];
                    vec->mFirst = buf;
                    vec->mLast = buf + n;
                    vec->mEnd = buf + n;
                }
                return 1u;
            });
            winMgr.On(38, 1, [&](void *, const uint32_t *a) {
                cfx::Log(std::string("winMgr.SetFocus(") + (reinterpret_cast<void *>(a[0]) == inWin.get() ? "inWin" : "other") + ")");
                return 0u;
            });
            winGen.On(3, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
            });
            winGen.On(10, 1, [&](void *, const uint32_t *a) {
                *reinterpret_cast<cGZRect *>(a[0]) = {0, 0, 400, 200};
                return 1u;
            });
            consoleWin.On(38, 1, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.GetChild(" + cfx::Hex(a[0]) + ")");
                return 0u;
            });
            consoleWin.On(50, 0, [&](void *, const uint32_t *) { return 200u; });
            consoleWin.On(61, 1, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.SetHeight(" + std::to_string(a[0]) + ")");
                return 0u;
            });
            inEdit.On(5, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
            });
            inEdit.On(47, 1, [&](void *, const uint32_t *a) {
                reinterpret_cast<cIGZString *>(a[0])->FromChar("a");
                return 0u;
            });
            inEdit.On(51, 3, [&](void *, const uint32_t *a) {
                std::string s = a[0] ? std::string(reinterpret_cast<const char *>(a[0]), a[1]) : "<null>";
                cfx::Log("inEdit.SetTextRaw(" + s + "," + std::to_string(a[1]) + "," + std::to_string(a[2] & 0xff) + ")");
                return 1u;
            });
            inEdit.On(72, 1, [&](void *, const uint32_t *a) {
                cfx::Log("inEdit.SetInsertIndex(" + cfx::Hex(a[0]) + ")");
                return 1u;
            });
            inEdit.On(81, 2, [&](void *, const uint32_t *a) {
                cfx::Log("inEdit.SetSelection(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")");
                return 1u;
            });
            inWin.On(50, 0, [&](void *, const uint32_t *) { return 16u; });
            inWin.On(63, 1, [&](void *, const uint32_t *) {
                cfx::Log("inWin.SetAreaRect()");
                return 0u;
            });
            inWin.On(64, 4, [&](void *, const uint32_t *) {
                cfx::Log("inWin.SetArea()");
                return 0u;
            });
            outEdit.On(5, 0, [&](void *, const uint32_t *) {
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
            });
            outWin.On(64, 4, [&](void *, const uint32_t *) { return 0u; });
            outWin.On(84, 1, [&](void *, const uint32_t *) { return 0u; });
            outWin.On(85, 0, [&](void *, const uint32_t *) { return 0u; });

            adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
            c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
            c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
            cRZString h0("cmd_zero"), h1("cmd_one_long_entry_123456");
            c->mHistory.PushBackAny(h0);
            c->mHistory.PushBackAny(h1);
            c->mHistoryCursor = 2;
            c->mBrowsingHistory = true;
            cfx::gLog.clear();

            WindowMessage msg{};
            void *winArg = consoleWin.get();
            switch (arm) {
            case 0: msg.id = 3; msg.param1 = static_cast<int32_t>(0x887113a3u); msg.param2 = 55; break;
            case 1: msg.id = 3; msg.param1 = static_cast<int32_t>(0x887113a4u); msg.param2 = 66; break;
            case 2: msg.id = 3; msg.param1 = 123; msg.param2 = 77; break;
            case 3: msg.id = 4; msg.param1 = 0x1b; break; // Escape -> SetVisible(false)
            case 4: msg.id = 4; msg.param1 = 0x60; break; // ` -> UpdateLayout(true)
            case 5: msg.id = 4; msg.param1 = 'x'; break;
            case 6: msg.id = 6; msg.param1 = 'x'; c->mCompletions.push_back("stale"); break; // clears completions
            case 7: msg.id = 10; break;
            case 8: msg.id = 11; break;
            case 9: msg.id = 0x9b1552d8u; break;
            case 10: msg.id = 0xa2bf8ad0u; break;
            case 11: msg.id = 0xa2bf8ad1u; break;
            case 12: msg.id = 0xa2bf8ad3u; winArg = consoleWin.get(); break; // resize matches consoleWin
            case 13: msg.id = 0xa2bf8ad3u; winArg = inWin.get(); break;      // resize mismatch -> focus
            case 14: msg.id = 0xa2bf8ad3u; c->mWindow = nullptr; break;      // resize null mWindow -> focus
            case 15: msg.id = 0x99999999u; break;                            // unknown id
            case 16: // Up arrow twice (2 -> 1 -> 0 -> 0) then Down arrow thrice (0 -> 1 -> 2 -> 2)
                msg.id = 0x9b1552d5u;
                msg.object = inEdit.get();
                msg.param2 = 0x26;
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                msg.param2 = 0x28;
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                break;
            case 17: // Tab forward 4 times (wrap-around 0->1->2->0->1) then shift-Tab backward 4 times (wrap-around!)
                msg.id = 6;
                msg.param1 = 9;
                msg.param2 = 0; // forward
                for (int k = 0; k < 4; ++k) CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                msg.param2 = 1; // backward (shift held)
                for (int k = 0; k < 3; ++k) CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
                break;
            case 18: // Tab with GetMatchingCommands returning false
                msg.id = 6; msg.param1 = 9; msg.param2 = 1; break;
            case 19: // Tab backward with 0 matches, then forward
                msg.id = 6; msg.param1 = 9; msg.param2 = 1; break;
            case 20: // Up arrow with wrong object -> ignored
                msg.id = 0x9b1552d5u; msg.object = outEdit.get(); msg.param2 = 0x26; break;
            case 21: // Down arrow with wrong object -> ignored
                msg.id = 0x9b1552d5u; msg.object = outEdit.get(); msg.param2 = 0x28; break;
            }
            rets[side] = CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);

            // Also test Tab backward from empty mCompletions with 3 matches (sets index to size-1 = 2).
            if (arm == 17) {
                c->mCompletions.clear();
                msg.id = 6; msg.param1 = 9; msg.param2 = 1;
                CallSlot<bool>(Face1(c), 3, static_cast<ifaces::cIGZWin *>(winArg), &msg);
            }

            freedCounts[side] = allocFake.mFreed.size();
            std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                      {inEdit.get(), "inEdit"},
                                                      {outEdit.get(), "outEdit"}};
            snaps[side] = SnapshotConsole(c, known);
            logs[side] = cfx::gLog;
            DestroyConsoleInPlace(ctx, side, c);
            allocFake.Release();
        }
        ++ctx.cases;
        if (rets[0] != rets[1]) ctx.Fail("arm %d: ret %d/%d", arm, rets[0], rets[1]);
        if (freedCounts[0] != freedCounts[1]) {
            ctx.Fail("arm %d: allocator frees differ %zu/%zu", arm, freedCounts[0], freedCounts[1]);
        }
        if (snaps[0] != snaps[1]) ctx.Fail("arm %d: snaps differ:\n  orig: %s\n  ours: %s", arm, snaps[0].c_str(), snaps[1].c_str());
        if (logs[0] != logs[1]) ctx.Fail("arm %d: logs differ: %s", arm, adt::FirstDifference(logs[0], logs[1]).c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 9. History LoadHistory (0xcab700), SaveHistory (0xcabca0), AcquireCheatSystem (0x1d0979), WriteTextFileLine (0x1c4323).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_History_And_Helpers, 0xcab700)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();

    auto origLoad = ctx.Original<void(__thiscall *)(void *)>(0xcab700);
    auto origSave = ctx.Original<void(__thiscall *)(void *)>(0xcabca0);
    auto origAcquire = ctx.Original<ScopedRef *(__thiscall *)(ScopedRef *)>(0x1d0979);
    auto origWriteLine = ctx.Original<bool(__thiscall *)(cRZTextFile *, const cIGZString *)>(0x1c4323);

    // 9a. LoadHistory via SetHistoryFile (0xcabe30) and direct LoadHistory (0xcab700):
    //     empty path, missing file, empty file, file with 5 lines and mHistoryLimit = 3 (eviction!).
    const std::wstring loadFile = difftest::SandboxPath(L"cheat_hist_load.txt");
    const std::wstring emptyFile = difftest::SandboxPath(L"cheat_hist_empty.txt");
    const std::wstring missingFile = difftest::SandboxPath(L"cheat_hist_missing.txt");
    WriteSandboxFile(loadFile, "line1\r\nline2_exceeds_small_string_buf\r\nline3\r\nline4\r\nline5_final_long_line\r\n");
    WriteSandboxFile(emptyFile, "");
    DeleteFileW(missingFile.c_str());

    const std::string paths[] = {"", Utf8(missingFile), Utf8(emptyFile), Utf8(loadFile), Utf8(loadFile)};
    for (int pi = 0; pi < 5; ++pi) {
        std::string snaps[2];
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            c->mHistoryLimit = 3;
            if (pi == 0 || pi == 4) {
                c->mHistoryPath.mString = paths[pi];
                if (side == 0) origLoad(c);
                else c->LoadHistory();
            } else {
                CallSlot<void>(Face0(c), 11, paths[pi].c_str()); // SetHistoryFile -> LoadHistory
            }
            snaps[side] = SnapshotConsole(c, {});
            c->mHistoryPath.mString.clear(); // don't overwrite test file in dtor
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (snaps[0] != snaps[1]) {
            ctx.Fail("load %d: snaps differ:\n  orig: %s\n  ours: %s", pi, snaps[0].c_str(), snaps[1].c_str());
        }
    }

    // 9b. SaveHistory (0xcabca0): empty path, empty history, multi-line history, unopenable directory path.
    for (int sc = 0; sc < 4; ++sc) {
        std::string content[2];
        bool exists[2] = {};
        for (int side = 0; side < 2; ++side) {
            std::wstring f = (sc == 3)
                                 ? difftest::SandboxPath(L"no_such_subdir\\cheat_hist_save_" + std::to_wstring(side) +
                                                         L".txt")
                                 : difftest::SandboxPath(L"cheat_hist_save_" + std::to_wstring(sc) + L"_" +
                                                         std::to_wstring(side) + L".txt");
            DeleteFileW(f.c_str());
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            if (sc != 0) c->mHistoryPath.mString = Utf8(f);
            if (sc == 2 || sc == 3) {
                cRZString s0("boolProp testingCheatsEnabled true"), s1("kaching");
                c->mHistory.PushBackAny(s0);
                c->mHistory.PushBackAny(s1);
            }
            if (side == 0) origSave(c);
            else c->SaveHistory();
            c->mHistoryPath.mString.clear();
            DestroyConsoleInPlace(ctx, side, c);
            content[side] = ReadSandboxFile(f, &exists[side]);
            DeleteFileW(f.c_str());
        }
        ++ctx.cases;
        if (exists[0] != exists[1] || content[0] != content[1]) {
            ctx.Fail("save %d: exists=%d/%d content='%s'/'%s'", sc, exists[0], exists[1], content[0].c_str(),
                     content[1].c_str());
        }
    }

    // 9c. AcquireCheatSystem (0x1d0979): framework null vs present x answer null vs object.
    {
        cfx::Fake fw("fw"), cheatObj("cheatObj");
        void *answer = nullptr;
        fw.On(5, 3, [&](void *, const uint32_t *a) {
            cfx::Log("fw.GetSystemService(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")");
            StoreOutPtr(a[2], answer);
            return static_cast<uint32_t>(answer != nullptr);
        });
        adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, nullptr);
        for (int mode = 0; mode < 3; ++mode) {
            fwGlob.Set(mode == 0 ? nullptr : fw.get());
            answer = (mode == 2) ? cheatObj.get() : nullptr;
            void *objs[2] = {};
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                cfx::gLog.clear();
                ScopedRef ref{reinterpret_cast<void *>(0xdeadbeefu)};
                ScopedRef *ret = side == 0 ? origAcquire(&ref)
                                           : cTSWinCheatConsoleAdapters::AcquireCheatSystemAdapter(&ref, nullptr);
                if (ret != &ref) ctx.Fail("AcquireCheatSystem side %d mode %d: wrong return", side, mode);
                objs[side] = ref.mObject;
                logs[side] = cfx::gLog;
            }
            ++ctx.cases;
            if (objs[0] != objs[1] || logs[0] != logs[1]) {
                ctx.Fail("AcquireCheatSystem mode %d: objs=%p/%p", mode, objs[0], objs[1]);
            }
        }
    }

    // 9d. WriteTextFileLine (0x1c4323): empty, short, and long strings.
    {
        const char *kLines[] = {"", "short", "a_much_longer_line_exceeding_small_string_optimization"};
        std::string content[2];
        for (int side = 0; side < 2; ++side) {
            std::wstring f = difftest::SandboxPath(L"cheat_writeline_" + std::to_wstring(side) + L".txt");
            DeleteFileW(f.c_str());
            cRZTextFile tf(Utf8(f).c_str());
            if (!tf.Open(2, 1, 0)) ctx.Fail("side %d: failed to open writeline file", side);
            for (size_t li = 0; li < sizeof(kLines) / sizeof(kLines[0]); ++li) {
                cRZString gs(kLines[li]);
                bool ok = side == 0 ? origWriteLine(&tf, gs.AsInterface())
                                    : (li == 0 ? WriteTextFileLine(&tf, *gs.AsInterface())
                                               : cTSWinCheatConsoleAdapters::WriteTextFileLineAdapter(
                                                     &tf, nullptr, gs.AsInterface()));
                if (!ok) ctx.Fail("side %d: WriteTextFileLine returned false", side);
            }
            tf.Close();
            content[side] = ReadSandboxFile(f);
            DeleteFileW(f.c_str());
        }
        ++ctx.cases;
        if (content[0] != content[1]) {
            ctx.Fail("WriteTextFileLine content differs: '%s' vs '%s'", content[0].c_str(), content[1].c_str());
        }
    }

    DeleteFileW(loadFile.c_str());
    DeleteFileW(emptyFile.c_str());
}
