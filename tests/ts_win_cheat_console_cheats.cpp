// Differential tests for cTSWinCheatConsole's 4 console cheat commands:
//   cClearCheat   (Execute 0xcaaa00, GetName 0xcab9d0, GetDescription 0xcaa0e0)
//   cHideCheat    (Execute 0xcaaa20, GetName 0xcab9f0, GetDescription 0xcaa100)
//   cExpandCheat  (Execute 0xcaaa10, GetName 0xcab9e0, GetDescription 0xcaa0f0)
//   cHistoryCheat (Execute 0xcaaa30, GetName 0xcaba00, GetDescription 0xcaa110)
// Verifies live window layout on cExpandCheat, per-switch intermediate state on cHistoryCheat,
// and names/descriptions/effects of all 4 commands against the original binary.
#include "ts_win_cheat_console_fakes.h"

using namespace appdebugger;
using namespace cc_test;

DIFF_TEST(TSWinCheatConsole_CheatCommands_ExpandAndHistory, 0xcaaa10)
{
    // Covers 0xcaaa00, 0xcab9d0, 0xcaa0e0, 0xcaaa20, 0xcab9f0, 0xcaa100,
    //        0xcaaa10, 0xcab9e0, 0xcaa0f0, 0xcaaa30, 0xcaba00, 0xcaa110.
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();

    std::vector<std::string> logs[2];
    std::vector<std::string> stepSnaps[2];
    std::string meta[2];

    for (int side = 0; side < 2; ++side) {
        cfx::gLog.clear();
        cfx::Fake fw("fw"), com("com"), msgSrv("msgSrv"), cheatSys("cheatSys"), winGen("winGen"),
            consoleWin("consoleWin"), inEdit("inEdit"), inWin("inWin"), outEdit("outEdit"), outWin("outWin");
        AddRefCountedFake(msgSrv);
        AddRefCountedFake(cheatSys);
        AddRefCountedFake(winGen);
        AddRefCountedFake(inEdit);
        AddRefCountedFake(outEdit);

        fw.On(5, 3, [&](void *, const uint32_t *a) {
            void *ans = nullptr;
            if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) ans = msgSrv.get();
            else if (a[0] == cITSCheatSystem::kClsid && a[1] == cITSCheatSystem::kIid) ans = cheatSys.get();
            StoreOutPtr(a[2], ans);
            return static_cast<uint32_t>(ans != nullptr);
        });
        fw.On(9, 1, [&](void *, const uint32_t *) { return 1u; });
        msgSrv.On(5, 2, [&](void *, const uint32_t *) { return 1u; });
        cheatSys.On(4, 1, [&](void *, const uint32_t *) { return 1u; });
        int comCalls = 0;
        com.On(3, 3, [&](void *, const uint32_t *a) {
            StoreOutPtr(a[2], (++comCalls == 1) ? inEdit.get() : outEdit.get());
            return 1u;
        });

        winGen.On(3, 0, [&](void *, const uint32_t *) {
            cfx::Log("winGen.GetWindow()");
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
        });
        winGen.On(10, 1, [&](void *, const uint32_t *a) {
            *reinterpret_cast<cGZRect *>(a[0]) = {4, 6, 404, 206};
            cfx::Log("winGen.GetClientArea()");
            return 1u;
        });
        consoleWin.On(50, 0, [&](void *, const uint32_t *) { return 212u; });
        consoleWin.On(61, 1, [&](void *, const uint32_t *a) {
            cfx::Log("consoleWin.SetHeight(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
            return 0u;
        });
        inEdit.On(5, 0, [&](void *, const uint32_t *) {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
        });
        inWin.On(50, 0, [&](void *, const uint32_t *) { return 16u; });
        inWin.On(63, 1, [&](void *, const uint32_t *a) {
            auto *r = reinterpret_cast<const int32_t *>(a[0]);
            cfx::Log("inWin.SetAreaRect(" + std::to_string(r[0]) + "," + std::to_string(r[1]) + "," +
                     std::to_string(r[2]) + "," + std::to_string(r[3]) + ")");
            return 0u;
        });
        inWin.On(64, 4, [&](void *, const uint32_t *a) {
            cfx::Log("inWin.SetArea(" + std::to_string(static_cast<int32_t>(a[0])) + "," +
                     std::to_string(static_cast<int32_t>(a[1])) + "," + std::to_string(static_cast<int32_t>(a[2])) +
                     "," + std::to_string(static_cast<int32_t>(a[3])) + ")");
            return 0u;
        });
        outEdit.On(5, 0, [&](void *, const uint32_t *) {
            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
        });
        outEdit.On(51, 3, [&](void *, const uint32_t *a) {
            cfx::Log("outEdit.SetTextRaw(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                     std::to_string(a[2] & 0xff) + ")");
            return 1u;
        });
        outWin.On(64, 4, [&](void *, const uint32_t *a) {
            cfx::Log("outWin.SetArea(" + std::to_string(static_cast<int32_t>(a[0])) + "," +
                     std::to_string(static_cast<int32_t>(a[1])) + "," + std::to_string(static_cast<int32_t>(a[2])) +
                     "," + std::to_string(static_cast<int32_t>(a[3])) + ")");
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

        adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
        COMDirectorOverride comGlob(ctx, com.get());

        alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
        cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
        CallSlot<bool>(Face4(c), 8); // Init() creates the 4 cheat commands + mInputWindow/mOutputWindow
        c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
        cfx::gLog.clear();

        std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                  {inEdit.get(), "inEdit"},
                                                  {outEdit.get(), "outEdit"}};

        // 0. Check GetName (0xcab9d0/f0/e0/a00) & GetDescription (0xcaa0e0/100/f0/110) + clear (0xcaaa00) + hide (0xcaaa20).
        cfx::Fake dummyArgs("args");
        for (size_t i = 0; i < c->mCommands.size(); ++i) {
            // The help is a sentence of our own (DEVIATION(prose)): the hidden-command '*' and that there is one.
            const std::string help = c->mCommands[i]->GetHelp(0);
            meta[side] += std::string(c->mCommands[i]->GetName()) + "|" + help.substr(0, help.compare(0, 1, "*") == 0 ? 1 : 0) +
                          (help.size() > 1 ? "help|" : "none|");
        }
        c->mCommands[0]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get()));
        c->mCommands[1]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get()));
        stepSnaps[side].push_back("after_clear_hide:" + SnapshotConsole(c, known));

        // 1. cExpandCheat::Execute (0xcaaa10) with live mWindow: must toggle mExpanded true -> false -> true.
        c->mCommands[2]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get()));
        stepSnaps[side].push_back("after_expand_1:" + SnapshotConsole(c, known));
        c->mCommands[2]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get()));
        stepSnaps[side].push_back("after_expand_2:" + SnapshotConsole(c, known));

        // 2. cHistoryCheat::Execute (0xcaaa30): check -unix IMMEDIATELY before -dos overwrites mUnixHistoryStyle!
        auto *histCmd = c->mCommands[3].Get();
        auto runHist = [&](bool hasUnix, bool hasDos) {
            cfx::Fake args("histArgs");
            args.On(11, 1, [&](void *, const uint32_t *) { return 0u; });
            args.On(9, 0, [&](void *, const uint32_t *) { return 1u; });
            args.On(3, 2, [&](void *, const uint32_t *) { return 0u; });
            args.On(1, 1, [&](void *, const uint32_t *a) {
                std::string sw = reinterpret_cast<const char *>(a[0]);
                if (sw == "unix") return static_cast<uint32_t>(hasUnix);
                if (sw == "dos") return static_cast<uint32_t>(hasDos);
                return 0u;
            });
            args.On(15, 0, [&](void *, const uint32_t *) { return 0u; });
            histCmd->Execute(static_cast<nGZCommandParser::cIArguments *>(args.get()));
        };

        runHist(true, false);
        stepSnaps[side].push_back("after_unix:" + SnapshotConsole(c, known));
        runHist(false, true);
        stepSnaps[side].push_back("after_dos:" + SnapshotConsole(c, known));

        logs[side] = cfx::gLog;
        DestroyConsoleInPlace(ctx, side, c);
    }

    ++ctx.cases;
    if (meta[0] != meta[1]) {
        ctx.Fail("command metadata differs");
    }
    if (stepSnaps[0] != stepSnaps[1]) {
        ctx.Fail("stepSnaps differ: %s", adt::FirstDifference(stepSnaps[0], stepSnaps[1]).c_str());
    }
    if (logs[0] != logs[1]) {
        ctx.Fail("logs differ: %s", adt::FirstDifference(logs[0], logs[1]).c_str());
    }
}
