// Differential tests for cTSWinCheatConsole in standalone shape (part 1: lifecycle, all 6 faces, stream,
// Init/Shutdown/cheats, OnTick). Part 2 is in tests/ts_win_cheat_console_ops.cpp.
#include "ts_win_cheat_console_fakes.h"

namespace {

using namespace appdebugger;
using namespace cc_test;

const void *OurConsoleFace0() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[0]; }
const void *OurConsoleFace1() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[1]; }
const void *OurConsoleFace2() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[2]; }
const void *OurConsoleFace3() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[3]; }
const void *OurConsoleFace4() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[4]; }
const void *OurConsoleFace5() { return shape::Ours<cTSWinCheatConsole>(kFaceOffsets).face[5]; }

const vtpair::Entry kCheatConsoleVtPairs[] = {
    {"cTSWinCheatConsole+0", 0xeb5b44, &OurConsoleFace0},
    {"cTSWinCheatConsole+4", 0xeb5b7c, &OurConsoleFace1},
    {"cTSWinCheatConsole+8", 0xeb5b94, &OurConsoleFace2},
    {"cTSWinCheatConsole+12", 0xeb5ba8, &OurConsoleFace3},
    {"cTSWinCheatConsole+28", 0xeb5c0c, &OurConsoleFace4},
    {"cTSWinCheatConsole+32", 0xeb5c44, &OurConsoleFace5},
};
REGISTER_VT_PAIRS(kCheatConsoleVtPairs);

uint32_t gTrapHits = 0;
uint32_t CountTrap(void *, unsigned) { return ++gTrapHits; }

} // namespace

// ---------------------------------------------------------------------------------------------------------------------
// 1. Factory (0xcaaaf0), destructor (0xca9e00), deleting destructor (0xcaa060), thunks (0xca9fe9, 0xca9fe1), adapters.
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_Create_Destruct_Adapters, 0xcaaaf0)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();

    auto origCreate = ctx.Original<void *(__cdecl *)()>(0xcaaaf0);
    auto origDtor = ctx.Original<void(__thiscall *)(void *)>(0xca9e00);
    auto origDelDtor = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xcaa060);

    // 1a. Factory 0xcaaaf0: creates console, returns +0x1c face, all 6 vtables match registered pairs.
    for (int side = 0; side < 2; ++side) {
        void *svc = side == 0 ? origCreate() : static_cast<void *>(cTSWinCheatConsole::Create());
        ++ctx.cases;
        if (!svc) {
            ctx.Fail("side %d: Create returned null", side);
            continue;
        }
        auto *base = reinterpret_cast<uint8_t *>(svc) - 0x1c;
        auto *c = reinterpret_cast<cTSWinCheatConsole *>(base);
        const vtpair::Side vtSide = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        for (unsigned f = 0; f < 6; ++f) {
            if (!vtpair::IsTableOf(vtpair::WordAt(base, kFaceOffsets[f]), vtSide, kGameVTables[f])) {
                ctx.Fail("side %d face %u: unexpected vtable word", side, f);
            }
        }
        if (c->mServiceId != cTSWinCheatConsole::kServiceId || c->mPriority != 0 || c->mFontLineHeight != 10 ||
            !c->mExpanded || c->mHistoryLimit != 100 || c->mOwnerThread != gTestThreadId || c->mIds.size() != 1 ||
            *c->mIds.begin() != cTSWinCheatConsole::kInitialId) {
            ctx.Fail("side %d: initial fields wrong", side);
        }
        // Delete via +32 slot 3 (0xca9fe1 -> 0xcaa060) with flags=1, checking free via FreeRecorder.
        difftest::FreeRecorder frees;
        void *delRet = CallSlot<void *>(Face5(c), 3, 1u);
        frees.Stop();
        if (delRet != base) ctx.Fail("side %d: +32 deleting dtor returned %p != %p", side, delRet, base);
        if (!frees.Freed(base)) ctx.Fail("side %d: +32 deleting dtor did not free object", side);
    }

    // 1b. Non-deleting dtor (0xca9e00) and +12 slot 21 deleting dtor (0xca9fe9 -> 0xcaa060, flags=0 & flags=1)
    //     with populated members (mWindow, mInputWindow, mOutputWindow, mPreviousFocus, mCommands, mCompletions,
    //     mHistory inline+heap, mOutputText heap, mHistoryPath saving to sandbox file).
    for (int variant = 0; variant < 3; ++variant) {
        std::wstring files[2];
        std::vector<std::string> logs[2];
        std::string savedContent[2];
        bool freed[2] = {};
        void *rets[2] = {};
        for (int side = 0; side < 2; ++side) {
            files[side] = difftest::SandboxPath(L"cheat_dtor_" + std::to_wstring(variant) + L"_" +
                                                std::to_wstring(side) + L".txt");
            DeleteFileW(files[side].c_str());

            cfx::gLog.clear();
            cfx::Fake win("win"), inWin("in"), outWin("out"), prev("prev"), cmd0("cmd0"), cmd1("cmd1");
            AddRefCountedFake(win);
            AddRefCountedFake(inWin);
            AddRefCountedFake(outWin);
            AddRefCountedFake(prev);
            AddRefCountedFake(cmd0);
            AddRefCountedFake(cmd1);

            auto *raw = static_cast<uint8_t *>(::operator new(sizeof(cTSWinCheatConsole)));
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            c->mWindow = static_cast<cIGZWinGen *>(win.get());
            c->mInputWindow = static_cast<cIGZWinTextEdit *>(inWin.get());
            c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outWin.get());
            c->mPreviousFocus = static_cast<cIGZWin *>(prev.get());
            c->mCommands.emplace_back(static_cast<nGZCommandParser::cICommand *>(cmd0.get()));
            c->mCommands.emplace_back(static_cast<nGZCommandParser::cICommand *>(cmd1.get()));
            c->mCompletions.push_back("alpha");
            c->mCompletions.push_back("a_long_completion_string_beyond_sso_limit");
            cRZString h0("short");
            cRZString h1("a_long_history_entry_exceeding_fifteen_chars");
            c->mHistory.PushBackAny(h0);
            c->mHistory.PushBackAny(h1);
            c->mOutputText.mString = "a_long_buffered_output_string_exceeding_sso";
            if (variant != 2) c->mHistoryPath.mString = Utf8(files[side]);
            cfx::gLog.clear(); // only log destructor activity

            difftest::FreeRecorder fr;
            if (variant == 0) {
                // Non-deleting dtor body directly
                if (side == 0) origDtor(c);
                else cTSWinCheatConsoleAdapters::Destruct(c, nullptr);
                rets[side] = c;
            } else if (variant == 1) {
                // +12 slot 21 deleting dtor with flags=0 (no free)
                rets[side] = CallSlot<void *>(Face3(c), 21, 0u);
            } else {
                // +12 slot 21 deleting dtor with flags=1 (frees)
                rets[side] = CallSlot<void *>(Face3(c), 21, 1u);
            }
            fr.Stop();
            freed[side] = fr.Freed(raw);
            if (!freed[side]) ::operator delete(raw);
            logs[side] = cfx::gLog;
            savedContent[side] = ReadSandboxFile(files[side]);
            DeleteFileW(files[side].c_str());
        }
        ++ctx.cases;
        if (logs[0] != logs[1]) {
            ctx.Fail("dtor variant %d: calls differ: %s", variant, adt::FirstDifference(logs[0], logs[1]).c_str());
        }
        if (savedContent[0] != savedContent[1]) {
            ctx.Fail("dtor variant %d: saved history differs: '%s' vs '%s'", variant, savedContent[0].c_str(),
                     savedContent[1].c_str());
        }
        if (freed[0] != freed[1] || freed[1] != (variant == 2)) {
            ctx.Fail("dtor variant %d: freed=%d/%d expected %d", variant, freed[0], freed[1], variant == 2);
        }
    }

    // 1c. Adapter test with trap vtables: Construct / Destruct / DeletingDestructor never dispatch virtually.
    {
        auto *raw = static_cast<uint8_t *>(::operator new(sizeof(cTSWinCheatConsole)));
        cTSWinCheatConsole *c = cTSWinCheatConsoleAdapters::Construct(raw, nullptr);
        void *traps[24];
        for (void *&t : traps) t = shape::TrapFor<CountTrap>(0);
        for (unsigned f = 0; f < 6; ++f) shape::VTableAt(raw, kFaceOffsets[f]) = traps;
        gTrapHits = 0;
        difftest::FreeRecorder fr;
        cTSWinCheatConsole *ret = cTSWinCheatConsoleAdapters::DeletingDestructor(c, nullptr, 1u);
        fr.Stop();
        ++ctx.cases;
        if (ret != c || !fr.Freed(raw) || gTrapHits != 0) {
            ctx.Fail("adapter deleting dtor: ret=%p freed=%d trapHits=%u", ret, fr.Freed(raw), gTrapHits);
        }
    }
    // Also test original 0xcaa060 flags=0 directly against adapter flags=0.
    {
        alignas(8) uint8_t a[sizeof(cTSWinCheatConsole)], b[sizeof(cTSWinCheatConsole)];
        auto *ca = BuildConsoleInPlace(ctx, 0, a);
        auto *cb = cTSWinCheatConsoleAdapters::Construct(b, nullptr);
        void *ra = origDelDtor(ca, 0u);
        void *rb = cTSWinCheatConsoleAdapters::DeletingDestructor(cb, nullptr, 0u);
        ++ctx.cases;
        if (ra != a || rb != b) ctx.Fail("deleting dtor flags=0 return mismatch");
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 2. Table-driven all-slots test & QueryInterface/AddRef/Release across all 6 faces (0xcabbf0, 0xcaa090, 0xcabc70,
//    0xcabf10, 0xcac140, 0xcab560, 0xcaab60, 0xcaa0c0, 0x140fe0, 0x239740, 0xcabf00, 0xcabe30, 0x18a5a0, +12/+28/+32).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_AllSlots_And_QueryInterface, 0xcabbf0)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();

    // 2a. QueryInterface / AddRef / Release through all 6 faces, for all IIDs.
    const uint32_t kIids[] = {cITSWinCheatConsole::kIid, cTSWinCheatConsole::kQueryIdA, cTSWinCheatConsole::kQueryIdB,
                              1u, 0xdeadbeefu};
    for (unsigned face = 0; face < 6; ++face) {
        for (uint32_t iid : kIids) {
            bool ok[2] = {};
            ptrdiff_t outOff[2] = {};
            uint32_t refsAfter[2] = {};
            uint32_t addRefRet[2] = {};
            uint32_t relRet[2] = {};
            for (int side = 0; side < 2; ++side) {
                auto *raw = static_cast<uint8_t *>(::operator new(sizeof(cTSWinCheatConsole)));
                cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
                void *fPtr = FacePtr(c, face);

                // Bump refcount to 2 first via face slot 1 (AddRef) so Release never deletes yet.
                CallSlot<uint32_t>(fPtr, 1);
                addRefRet[side] = CallSlot<uint32_t>(fPtr, 1);

                void *out = reinterpret_cast<void *>(0x12345678u);
                ok[side] = CallSlot<bool>(fPtr, 0, iid, &out);
                outOff[side] = (out == reinterpret_cast<void *>(0x12345678u))
                                   ? -999
                                   : static_cast<ptrdiff_t>(static_cast<uint8_t *>(out) - raw);
                refsAfter[side] = CallSlot<uint32_t>(Face5(c), 5); // cRZUnknownMT::GetRefCount
                if (ok[side]) CallSlot<uint32_t>(out, 2);             // Release returned face
                relRet[side] = CallSlot<uint32_t>(fPtr, 2);           // 2 -> 1
                // Final release through this face deletes the console!
                difftest::FreeRecorder fr;
                uint32_t finalRel = CallSlot<uint32_t>(fPtr, 2); // 1 -> 0 -> delete
                fr.Stop();
                if (finalRel != 0 || !fr.Freed(raw)) {
                    ctx.Fail("side %d face %u iid %x: final Release=%u freed=%d", side, face, iid, finalRel,
                             fr.Freed(raw));
                }
            }
            ++ctx.cases;
            if (ok[0] != ok[1] || outOff[0] != outOff[1] || refsAfter[0] != refsAfter[1] ||
                addRefRet[0] != addRefRet[1] || relRet[0] != relRet[1]) {
                ctx.Fail("face %u iid %x: ok=%d/%d off=%td/%td refs=%u/%u add=%u/%u rel=%u/%u", face, iid, ok[0], ok[1],
                         outOff[0], outOff[1], refsAfter[0], refsAfter[1], addRefRet[0], addRefRet[1], relRet[0],
                         relRet[1]);
            }
        }
    }

    // 2b. Verify face +12 slot 1 (AddRef) increments cRZUnknownMT::mRefCount (+0x24), NOT cRZOStream::mRefCount (+0x10).
    struct StreamProbe : cRZOStream {
        static uint32_t RefCountOf(const cRZOStream *s) { return static_cast<const StreamProbe *>(s)->mRefCount; }
    };
    for (int side = 0; side < 2; ++side) {
        alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
        cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
        uint32_t r1 = CallSlot<uint32_t>(Face3(c), 1);
        uint32_t r2 = CallSlot<uint32_t>(Face3(c), 1);
        uint32_t mtCount = CallSlot<uint32_t>(Face5(c), 5);
        uint32_t streamRef = StreamProbe::RefCountOf(static_cast<const cRZOStream *>(c));
        ++ctx.cases;
        if (r1 != 1 || r2 != 2 || mtCount != 2 || streamRef != 0) {
            ctx.Fail("side %d: +12 AddRef r1=%u r2=%u mt=%u streamRef=%u", side, r1, r2, mtCount, streamRef);
        }
        DestroyConsoleInPlace(ctx, side, c);
    }

    // 2c. All face +0 slots 3..11, face +4 slot 4, face +12 slots 3/8/15/18/20/22, face +28 slots 3..7/11..12, +32 slot 4..5.
    for (int cfg = 0; cfg < 4; ++cfg) {
        const bool withWin = (cfg & 1) != 0;
        const bool visibleAns = (cfg & 2) != 0;
        std::vector<std::string> logs[2];
        std::string snaps[2];
        std::vector<uint32_t> rets[2];

        for (int side = 0; side < 2; ++side) {
            cfx::gLog.clear();
            cfx::Fake winGen("winGen"), mainWin("consoleWin"), outEdit("outEdit"), inEdit("inEdit"), inWin("inWin"),
                outWin("outWin");
            AddRefCountedFake(winGen);
            AddRefCountedFake(outEdit);
            AddRefCountedFake(inEdit);
            winGen.On(3, 0, [&](void *, const uint32_t *) {
                cfx::Log("winGen.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mainWin.get()));
            });
            winGen.On(10, 1, [&](void *, const uint32_t *a) {
                auto *r = reinterpret_cast<cGZRect *>(a[0]);
                *r = {10, 20, 310, 220};
                cfx::Log("winGen.GetClientArea()");
                return 1u;
            });
            mainWin.On(50, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.GetHeight()");
                return 200u;
            });
            mainWin.On(61, 1, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.SetHeight(" + std::to_string(static_cast<int32_t>(a[0])) + ")");
                return 0u;
            });
            mainWin.On(86, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.IsVisible()");
                return static_cast<uint32_t>(visibleAns);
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
                         std::to_string(static_cast<int32_t>(a[1])) + "," + std::to_string(static_cast<int32_t>(a[2])) +
                         "," + std::to_string(static_cast<int32_t>(a[3])) + ")");
                return 0u;
            });
            outEdit.On(5, 0, [&](void *, const uint32_t *) {
                cfx::Log("outEdit.GetWindow()");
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

            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            if (withWin) {
                c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
                c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
                c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
            }
            cfx::gLog.clear();

            // Slot 3: SetVisible (with junk upper bytes!)
            rets[side].push_back(CallSlot<bool>(raw, 3, static_cast<uint32_t>(visibleAns ? 0x123401u : 0x123400u)));
            // Slot 4: ToggleExpanded
            rets[side].push_back(CallSlot<bool>(raw, 4));
            // Slot 5: IsVisible (only when mWindow != null; original dereferences mWindow)
            if (withWin) rets[side].push_back(CallSlot<bool>(raw, 5));
            // Slot 6: GetWindow
            void *gw = CallSlot<void *>(raw, 6);
            rets[side].push_back(gw == mainWin.get() ? 1u : (gw == nullptr ? 0u : 2u));
            // Slot 7: Clear
            rets[side].push_back(CallSlot<bool>(raw, 7));
            // Slot 8: PrintHistory (no-op)
            CallSlot<void>(raw, 8);
            // Slot 9: SetMaxHistory
            CallSlot<void>(raw, 9, 42u + static_cast<uint32_t>(cfg));
            // Slot 10: SetUnixHistoryStyle (with junk upper bytes)
            CallSlot<void>(raw, 10, static_cast<uint32_t>(visibleAns ? 0xab01u : 0xab00u));
            // Slot 11: SetHistoryFile (empty path: no disk I/O)
            CallSlot<void>(raw, 11, "");
            // Face +4 slot 4: HandlesMessage
            rets[side].push_back(CallSlot<bool>(Face1(c), 4, nullptr, 1u, 2u, 3u, 4u));
            // Face +12 slot 3: Flush (no-op; eax untouched in original, only check it doesn't crash)
            CallSlot<void>(Face3(c), 3);
            // Face +12 slot 18: GetError (1)
            rets[side].push_back(CallSlot<bool>(Face3(c), 18));
            // Face +12 slot 22: SetByteOrder
            rets[side].push_back(CallSlot<bool>(Face3(c), 22, 1u));
            // Face +12 slot 8 (inherited cRZTextOStream::SetSint32 -> calls slot 14 SetRZCharStr!)
            c->mInitialized = true;
            rets[side].push_back(CallSlot<uint32_t>(Face3(c), 8, -12345));
            // Face +28 inherited slots: GetServiceID (3), GetServicePriority (5), IsServiceRunning (6), OnIdle (11), GetTickPriority (12)
            rets[side].push_back(CallSlot<uint32_t>(Face4(c), 3));
            rets[side].push_back(CallSlot<uint32_t>(Face4(c), 5));
            rets[side].push_back(CallSlot<bool>(Face4(c), 6));
            rets[side].push_back(CallSlot<bool>(Face4(c), 11, 7u));
            rets[side].push_back(CallSlot<uint32_t>(Face4(c), 12));
            // Face +32 slot 4: RemoveRef
            CallSlot<uint32_t>(Face5(c), 1);
            rets[side].push_back(CallSlot<uint32_t>(Face5(c), 4));

            std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                      {inEdit.get(), "inEdit"},
                                                      {outEdit.get(), "outEdit"}};
            snaps[side] = SnapshotConsole(c, known);
            logs[side] = cfx::gLog;
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (rets[0] != rets[1]) ctx.Fail("cfg %d: slot returns differ", cfg);
        if (snaps[0] != snaps[1]) ctx.Fail("cfg %d: snaps differ:\n  orig: %s\n  ours: %s", cfg, snaps[0].c_str(), snaps[1].c_str());
        if (logs[0] != logs[1]) ctx.Fail("cfg %d: logs differ: %s", cfg, adt::FirstDifference(logs[0], logs[1]).c_str());
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 3. Stream SetRZCharStr (0xcabe70) and FlushOutput (0xcab8e0).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_Stream_And_FlushOutput, 0xcabe70)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    gTestThreadId = GetCurrentThreadId();

    const uint32_t kLineCounts[] = {0, 4999, 5000, 5001, 6000};
    for (int init = 0; init < 2; ++init) {
        for (int hasOut = 0; hasOut < 2; ++hasOut) {
            for (uint32_t lineCount : kLineCounts) {
                std::vector<std::string> logs[2];
                std::string snaps[2];
                uint8_t writeRets[2][2] = {};
                for (int side = 0; side < 2; ++side) {
                    cfx::gLog.clear();
                    cfx::Fake outEdit("outEdit");
                    AddRefCountedFake(outEdit);
                    outEdit.On(37, 0, [&](void *, const uint32_t *) {
                        cfx::Log("outEdit.GetLineCount()");
                        return lineCount;
                    });
                    outEdit.On(53, 3, [&](void *, const uint32_t *a) {
                        std::string txt(reinterpret_cast<const char *>(a[0]), a[1]);
                        cfx::Log("outEdit.InsertText(\"" + txt + "\"," + std::to_string(a[1]) + "," +
                                 cfx::Hex(a[2]) + ")");
                        return 1u;
                    });
                    outEdit.On(55, 5, [&](void *, const uint32_t *a) {
                        cfx::Log("outEdit.DeleteRangePos(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                                 std::to_string(a[2]) + "," + std::to_string(a[3]) + "," + std::to_string(a[4]) + ")");
                        return 1u;
                    });

                    alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
                    cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
                    c->mInitialized = init != 0;
                    if (hasOut) c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
                    cfx::gLog.clear();

                    // Install a recording lock vtable copy on mLock to verify Lock/Unlock order!
                    void *savedLockVt = shape::VTableAt(&c->mLock, 0);
                    static void *kLockVt[7] = {};
                    kLockVt[1] = reinterpret_cast<void *>(&FakeCritLock);
                    kLockVt[2] = reinterpret_cast<void *>(&FakeCritUnlock);
                    shape::VTableAt(&c->mLock, 0) = kLockVt;

                    // Flush empty first (should lock, skip insert, unlock).
                    CallSlot<void>(Face0(c), 12);
                    // Append short then long text through +12 slot 14 (0xcabe70).
                    writeRets[side][0] = CallSlot<uint8_t>(Face3(c), 14, "hello ");
                    writeRets[side][1] = CallSlot<uint8_t>(Face3(c), 14, "world_beyond_small_string_buffer!");
                    // Flush non-empty through +0 slot 12 (0xcab8e0).
                    CallSlot<void>(Face0(c), 12);

                    shape::VTableAt(&c->mLock, 0) = static_cast<void **>(savedLockVt);
                    std::map<const void *, std::string> known{{outEdit.get(), "outEdit"}};
                    snaps[side] = SnapshotConsole(c, known);
                    logs[side] = cfx::gLog;
                    DestroyConsoleInPlace(ctx, side, c);
                }
                ++ctx.cases;
                if (writeRets[0][0] != writeRets[1][0] || writeRets[0][1] != writeRets[1][1] ||
                    writeRets[1][0] != 1 || writeRets[1][1] != 1) {
                    ctx.Fail("init=%d hasOut=%d lc=%u: writeRets differ", init, hasOut, lineCount);
                }
                if (snaps[0] != snaps[1]) {
                    ctx.Fail("init=%d hasOut=%d lc=%u: snaps differ:\n  orig: %s\n  ours: %s", init, hasOut, lineCount,
                             snaps[0].c_str(), snaps[1].c_str());
                }
                if (logs[0] != logs[1]) {
                    ctx.Fail("init=%d hasOut=%d lc=%u: logs differ: %s", init, hasOut, lineCount,
                             adt::FirstDifference(logs[0], logs[1]).c_str());
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 4. Init (0xcaab70), Shutdown (0xcabf30 / 0xcac130), and the 4 console cheat commands (clear/hide/expand/history).
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_Init_Shutdown_CheatCommands, 0xcaab70)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    const testhelp::ScopedWideFileFunctions wideFiles;
    gTestThreadId = GetCurrentThreadId();

    for (int cfg = 0; cfg < 8; ++cfg) {
        const bool withCheatSys = (cfg & 1) != 0;
        const bool withMainWin = (cfg & 2) != 0;
        const bool shutdownViaStream = (cfg & 4) != 0; // tests BOTH +12 slot 23 AND +28 slot 9!

        std::vector<std::string> logs[2];
        std::string snaps[2];
        std::string cheatInfo[2];

        for (int side = 0; side < 2; ++side) {
            cfx::gLog.clear();
            cfx::Fake fw("fw"), com("com"), msgSrv("msgSrv"), cheatSys("cheatSys"), winMgr("winMgr"),
                mainWin("mainWin"), winGen("winGen"), consoleWin("consoleWin"), inEdit("inEdit"), inWin("inWin"),
                outEdit("outEdit"), outWin("outWin"), prevFocus("prevFocus"), oldIn("oldIn"), oldOut("oldOut");
            AddRefCountedFake(msgSrv);
            AddRefCountedFake(cheatSys);
            AddRefCountedFake(winMgr);
            AddRefCountedFake(winGen);
            AddRefCountedFake(inEdit);
            AddRefCountedFake(outEdit);
            AddRefCountedFake(prevFocus);
            AddRefCountedFake(oldIn);
            AddRefCountedFake(oldOut);

            std::vector<void *> registeredCmds;
            fw.On(5, 3, [&](void *, const uint32_t *a) {
                void *ans = nullptr;
                if (a[0] == cGZMessageServer2::kServiceId && a[1] == cIGZMessageServer2::kIid) ans = msgSrv.get();
                else if (a[0] == cITSCheatSystem::kClsid && a[1] == cITSCheatSystem::kIid && withCheatSys)
                    ans = cheatSys.get();
                else if (a[0] == kWinMgrServiceId && a[1] == kWinMgrIid) ans = winMgr.get();
                StoreOutPtr(a[2], ans);
                cfx::Log("fw.GetSystemService(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")->" +
                         (ans ? "ok" : "null"));
                return static_cast<uint32_t>(ans != nullptr);
            });
            fw.On(9, 1, [&](void *, const uint32_t *a) {
                cfx::Log("fw.AddToTick(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + ")");
                return 1u;
            });
            fw.On(10, 1, [&](void *, const uint32_t *a) {
                cfx::Log("fw.RemoveFromTick(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + ")");
                return 1u;
            });
            msgSrv.On(5, 2, [&](void *, const uint32_t *a) {
                cfx::Log("msgSrv.AddNotification(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + "," +
                         cfx::Hex(a[1]) + ")");
                return 1u;
            });
            msgSrv.On(6, 2, [&](void *, const uint32_t *a) {
                cfx::Log("msgSrv.RemoveNotification(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + "," +
                         cfx::Hex(a[1]) + ")");
                return 1u;
            });
            cheatSys.On(4, 1, [&](void *, const uint32_t *a) {
                auto *cmd = reinterpret_cast<nGZCommandParser::cICommand *>(a[0]);
                registeredCmds.push_back(cmd);
                cfx::Log(std::string("cheatSys.RegisterCheat(") + cmd->GetName() + ")");
                return 1u;
            });
            cheatSys.On(6, 1, [&](void *, const uint32_t *a) {
                auto *cmd = reinterpret_cast<nGZCommandParser::cICommand *>(a[0]);
                cfx::Log(std::string("cheatSys.RemoveCommand(") + cmd->GetName() + ")");
                return 1u;
            });
            int comCalls = 0;
            com.On(3, 3, [&](void *, const uint32_t *a) {
                void *ans = (++comCalls == 1) ? inEdit.get() : outEdit.get();
                StoreOutPtr(a[2], ans);
                cfx::Log("com.GetClassObject(" + cfx::Hex(a[0]) + "," + cfx::Hex(a[1]) + ")->" +
                         (comCalls == 1 ? "inEdit" : "outEdit"));
                return 1u;
            });
            winMgr.On(3, 0, [&](void *, const uint32_t *) {
                cfx::Log("winMgr.GetMainWindow()");
                return withMainWin ? static_cast<uint32_t>(reinterpret_cast<uintptr_t>(mainWin.get())) : 0u;
            });
            mainWin.On(21, 1, [&](void *, const uint32_t *a) {
                cfx::Log(std::string("mainWin.DestroyWindow(") + (reinterpret_cast<void *>(a[0]) == consoleWin.get() ? "consoleWin" : "other") + ")");
                return 1u;
            });
            winGen.On(3, 0, [&](void *, const uint32_t *) {
                cfx::Log("winGen.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
            });
            winGen.On(7, 1, [&](void *, const uint32_t *a) {
                cfx::Log("winGen.SetWinProc(" + cfx::PtrTag(reinterpret_cast<void *>(a[0])) + ")");
                return 1u;
            });
            inEdit.On(5, 0, [&](void *, const uint32_t *) {
                cfx::Log("inEdit.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
            });
            inWin.On(99, 1, [&](void *, const uint32_t *a) {
                cfx::Log("inWin.SetUserData(" + std::to_string(a[0]) + ")");
                return 0u;
            });
            outEdit.On(5, 0, [&](void *, const uint32_t *) {
                cfx::Log("outEdit.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(outWin.get()));
            });
            outEdit.On(51, 3, [&](void *, const uint32_t *a) {
                cfx::Log("outEdit.SetTextRaw(" + std::to_string(a[0]) + "," + std::to_string(a[1]) + "," +
                         std::to_string(a[2] & 0xff) + ")");
                return 1u;
            });
            outWin.On(99, 1, [&](void *, const uint32_t *a) {
                cfx::Log("outWin.SetUserData(" + std::to_string(a[0]) + ")");
                return 0u;
            });

            adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
            COMDirectorOverride comGlob(ctx, com.get());

            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            cfx::gConsoleBase = raw;
            if (withMainWin) {
                c->mInputWindow = static_cast<cIGZWinTextEdit *>(oldIn.get());
                c->mOutputWindow = static_cast<cIGZWinTextEdit *>(oldOut.get());
            }
            cfx::gLog.clear();

            // Init once, then a second time (must be a no-op).
            bool r1 = CallSlot<bool>(Face4(c), 8);
            bool r2 = CallSlot<bool>(Face4(c), 8);
            if (!r1 || !r2) ctx.Fail("side %d cfg %d: Init returned false", side, cfg);

            // Inspect & exercise all 4 registered cheat commands (clear, hide, expand, history)!
            if (c->mCommands.size() != 4) {
                ctx.Fail("side %d cfg %d: expected 4 commands, got %zu", side, cfg, c->mCommands.size());
            } else {
                for (size_t i = 0; i < 4; ++i) {
                    auto *cmd = c->mCommands[i].Get();
                    // The help is a sentence of our own (DEVIATION(prose)): the hidden-command '*' and that there is one.
                    const std::string help = cmd->GetHelp(0);
                    cheatInfo[side] += std::string(cmd->GetName()) + "|" + help.substr(0, help.compare(0, 1, "*") == 0 ? 1 : 0) +
                                       (help.size() > 1 ? "help|" : "none|");
                    void *qiOut = nullptr;
                    bool qiOk = cmd->QueryInterface(cCheatCommand::kIid, &qiOut);
                    if (!qiOk || qiOut != cmd) ctx.Fail("side %d cmd %zu: QI failed", side, i);
                    cmd->Release();
                }

                // Exercise clear, hide, expand on our console.
                cfx::Fake dummyArgs("args"), parser("parser");
                c->mCommands[0]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get())); // clear
                c->mCommands[1]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get())); // hide
                c->mCommands[2]->Execute(static_cast<nGZCommandParser::cIArguments *>(dummyArgs.get())); // expand (mWindow null -> no-op)

                // Exercise history command across ALL branches (0 switches; -max + -unix + -file; -dos; no matches).
                auto *histCmd = c->mCommands[3].Get();
                parser.On(33, 1, [&](void *, const uint32_t *a) {
                    cfx::Log(std::string("parser.EvalUint(") + reinterpret_cast<const char *>(a[0]) + ")");
                    return 77u;
                });
                histCmd->SetContext(static_cast<nGZCommandParser::cIBaseParser *>(parser.get()), nullptr);

                struct HistCase {
                    int switches;
                    const char *maxVal;
                    bool hasUnix;
                    bool hasDos;
                    const char *fileVal;
                };
                const std::wstring cmdHistFile = difftest::SandboxPath(L"cheat_cmd_hist_load.txt");
                WriteSandboxFile(cmdHistFile, "from_history_cmd_1\r\nfrom_history_cmd_2\r\n");
                const std::string cmdHistPath = Utf8(cmdHistFile);
                const HistCase kHistCases[] = {
                    {0, nullptr, false, false, nullptr},
                    {3, "77", true, false, cmdHistPath.c_str()},
                    {1, nullptr, false, true, nullptr},
                    {1, nullptr, false, false, nullptr},
                };
                for (const HistCase &hc : kHistCases) {
                    const char *maxPtr = hc.maxVal;
                    const char *filePtr = hc.fileVal;
                    cfx::Fake args("histArgs");
                    args.On(11, 1, [&](void *, const uint32_t *a) {
                        cfx::Log("args.PositionalExactly(" + std::to_string(a[0]) + ")");
                        return 0u;
                    });
                    args.On(9, 0, [&](void *, const uint32_t *) {
                        cfx::Log("args.SwitchCount()");
                        return static_cast<uint32_t>(hc.switches);
                    });
                    args.On(3, 2, [&](void *, const uint32_t *a) {
                        std::string sw = reinterpret_cast<const char *>(a[0]);
                        cfx::Log("args.TakeSwitchArgs(" + sw + "," + std::to_string(a[1]) + ")");
                        if (sw == "max" && maxPtr) return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&maxPtr));
                        if (sw == "file" && filePtr)
                            return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(&filePtr));
                        return 0u;
                    });
                    args.On(1, 1, [&](void *, const uint32_t *a) {
                        std::string sw = reinterpret_cast<const char *>(a[0]);
                        cfx::Log("args.TakeSwitch(" + sw + ")");
                        if (sw == "unix") return static_cast<uint32_t>(hc.hasUnix);
                        if (sw == "dos") return static_cast<uint32_t>(hc.hasDos);
                        return 0u;
                    });
                    args.On(15, 0, [&](void *, const uint32_t *) {
                        cfx::Log("args.CheckSwitchesUsed()");
                        return 0u;
                    });
                    histCmd->Execute(static_cast<nGZCommandParser::cIArguments *>(args.get()));
                }
            }

            // Populate window/completions/previousFocus before Shutdown.
            if (withMainWin) {
                c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
                c->mPreviousFocus = static_cast<cIGZWin *>(prevFocus.get());
            } else {
                // Also exercise Shutdown with null mWindow, null mInputWindow, null mOutputWindow, null framework!
                c->mInputWindow = nullptr;
                c->mOutputWindow = nullptr;
                if (!withCheatSys) fwGlob.Set(nullptr);
            }
            c->mCompletions.push_back("comp1");
            c->mHistoryPath.mString.clear(); // don't rewrite cmdHistFile in dtor

            // Shutdown via +12 slot 23 (Reset) or +28 slot 9 (Shutdown), then a second time (no-op).
            bool s1 = shutdownViaStream ? CallSlot<bool>(Face3(c), 23) : CallSlot<bool>(Face4(c), 9);
            bool s2 = shutdownViaStream ? CallSlot<bool>(Face3(c), 23) : CallSlot<bool>(Face4(c), 9);
            if (!s1 || !s2) ctx.Fail("side %d cfg %d: Shutdown returned false", side, cfg);

            std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                      {inEdit.get(), "inEdit"},
                                                      {outEdit.get(), "outEdit"},
                                                      {prevFocus.get(), "prevFocus"}};
            snaps[side] = SnapshotConsole(c, known);
            logs[side] = cfx::gLog;
            cfx::gConsoleBase = nullptr;
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (cheatInfo[0] != cheatInfo[1]) ctx.Fail("cfg %d: cheatInfo differs", cfg);
        if (snaps[0] != snaps[1]) {
            ctx.Fail("cfg %d: snaps differ:\n  orig: %s\n  ours: %s", cfg, snaps[0].c_str(), snaps[1].c_str());
        }
        if (logs[0] != logs[1]) {
            ctx.Fail("cfg %d: logs differ: %s", cfg, adt::FirstDifference(logs[0], logs[1]).c_str());
        }
    }
}

// ---------------------------------------------------------------------------------------------------------------------
// 5. OnTick (0xcaba10) across all show/hide/visibility/focus combinations.
// ---------------------------------------------------------------------------------------------------------------------
DIFF_TEST(TSWinCheatConsole_OnTick, 0xcaba10)
{
    IatGuard iat(ctx, kIatGetCurrentThreadId, reinterpret_cast<void *>(&FakeGetCurrentThreadId));
    gTestThreadId = GetCurrentThreadId();

    for (int cfg = 0; cfg < 32; ++cfg) {
        const bool hasWindow = (cfg & 1) != 0;
        const bool showPending = (cfg & 2) != 0;
        const bool hidePending = (cfg & 4) != 0;
        const bool winVisible = (cfg & 8) != 0;
        const bool prevVisible = (cfg & 16) != 0;

        std::vector<std::string> logs[2];
        std::string snaps[2];
        bool rets[2] = {};

        for (int side = 0; side < 2; ++side) {
            cfx::gLog.clear();
            cfx::Fake fw("fw"), winMgr("winMgr"), winGen("winGen"), consoleWin("consoleWin"), inEdit("inEdit"),
                inWin("inWin"), outEdit("outEdit"), focusA("focusA"), focusB("focusB");
            AddRefCountedFake(winMgr);
            AddRefCountedFake(winGen);
            AddRefCountedFake(inEdit);
            AddRefCountedFake(outEdit);
            AddRefCountedFake(focusA);
            AddRefCountedFake(focusB);

            fw.On(5, 3, [&](void *, const uint32_t *a) {
                void *ans = (a[0] == kWinMgrServiceId && a[1] == kWinMgrIid) ? winMgr.get() : nullptr;
                StoreOutPtr(a[2], ans);
                return static_cast<uint32_t>(ans != nullptr);
            });
            winGen.On(3, 0, [&](void *, const uint32_t *) {
                cfx::Log("winGen.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(consoleWin.get()));
            });
            inEdit.On(5, 0, [&](void *, const uint32_t *) {
                cfx::Log("inEdit.GetWindow()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(inWin.get()));
            });
            outEdit.On(37, 0, [&](void *, const uint32_t *) { return 10u; });
            outEdit.On(53, 3, [&](void *, const uint32_t *a) {
                cfx::Log("outEdit.InsertText(" + std::string(reinterpret_cast<const char *>(a[0]), a[1]) + ")");
                return 1u;
            });
            winMgr.On(37, 0, [&](void *, const uint32_t *) {
                cfx::Log("winMgr.GetFocus()");
                return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(prevVisible ? focusB.get() : focusA.get()));
            });
            winMgr.On(38, 1, [&](void *, const uint32_t *a) {
                void *p = reinterpret_cast<void *>(a[0]);
                std::string name = p == inWin.get() ? "inWin" : (p == focusA.get() ? "focusA" : (p == focusB.get() ? "focusB" : "null"));
                cfx::Log("winMgr.SetFocus(" + name + ")");
                return 0u;
            });
            consoleWin.On(28, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.BringToFront()");
                return 1u;
            });
            consoleWin.On(29, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.MoveToEnd()");
                return 1u;
            });
            consoleWin.On(83, 2, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.SetFlag(" + cfx::Hex(a[0]) + "," + std::to_string(a[1]) + ")");
                return 1u;
            });
            consoleWin.On(84, 1, [&](void *, const uint32_t *a) {
                cfx::Log("consoleWin.SetVisible(" + std::to_string(a[0]) + ")");
                return 0u;
            });
            consoleWin.On(85, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.Hide()");
                return 0u;
            });
            consoleWin.On(86, 0, [&](void *, const uint32_t *) {
                cfx::Log("consoleWin.IsVisible()");
                return static_cast<uint32_t>(winVisible);
            });
            focusA.On(86, 0, [&](void *, const uint32_t *) {
                cfx::Log("focusA.IsVisible()");
                return static_cast<uint32_t>(prevVisible);
            });
            focusB.On(86, 0, [&](void *, const uint32_t *) {
                cfx::Log("focusB.IsVisible()");
                return static_cast<uint32_t>(prevVisible);
            });

            adt::GlobalOverride<void *> fwGlob(ctx, kFrameworkGlobal, fw.get());
            alignas(8) uint8_t raw[sizeof(cTSWinCheatConsole)];
            cTSWinCheatConsole *c = BuildConsoleInPlace(ctx, side, raw);
            if (hasWindow) {
                c->mWindow = static_cast<cIGZWinGen *>(winGen.get());
                c->mInputWindow = static_cast<cIGZWinTextEdit *>(inEdit.get());
                c->mOutputWindow = static_cast<cIGZWinTextEdit *>(outEdit.get());
            }
            c->mShowPending = showPending;
            c->mHidePending = hidePending;
            if (showPending || prevVisible) c->mPreviousFocus = static_cast<cIGZWin *>(focusA.get());
            c->mOutputText.mString = "tick!";
            cfx::gLog.clear();

            rets[side] = CallSlot<bool>(Face4(c), 10, 99u);
            std::map<const void *, std::string> known{{winGen.get(), "winGen"},
                                                      {inEdit.get(), "inEdit"},
                                                      {outEdit.get(), "outEdit"},
                                                      {focusA.get(), "focusA"},
                                                      {focusB.get(), "focusB"}};
            snaps[side] = SnapshotConsole(c, known);
            logs[side] = cfx::gLog;
            DestroyConsoleInPlace(ctx, side, c);
        }
        ++ctx.cases;
        if (rets[0] != rets[1] || !rets[1]) ctx.Fail("cfg %d: OnTick return %d/%d", cfg, rets[0], rets[1]);
        if (snaps[0] != snaps[1]) ctx.Fail("cfg %d: snaps differ:\n  orig: %s\n  ours: %s", cfg, snaps[0].c_str(), snaps[1].c_str());
        if (logs[0] != logs[1]) ctx.Fail("cfg %d: logs differ: %s", cfg, adt::FirstDifference(logs[0], logs[1]).c_str());
    }
}

