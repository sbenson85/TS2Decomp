// Differential tests for the column of a family's Sims in Create-a-Sim, cTSWinProcCASSimChooser, with its class factory
// (0x606c95) and the destructor of a head's pair of references (0x6069a8). The scene: tests/ui_cas_sim_chooser_fx.h; how the
// sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run through
// the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - The frame height, which the constructor 0x606888 leaves as the memory was; ours starts at 0. OnGenMessage5 writes it
//    before anything reads it; the scene sets it to 0.
//  - Layout without a middle piece: 0x6074c6 hides it unchecked; ours leaves it at the other two. Checked on ours alone.
// Precondition (the original reads through it unchecked): each cell has its head in Hide (0x606d1b).
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcCASSimChooser.size.cpp
#include "ui_cas_sim_chooser_fx.h"

#include <cstring>

namespace clothing_test {
namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCASSimChooser+0", Chooser::kOriginalVTable, &Chooser::OwnVTable},
    {"cTSWinProcCASSimChooser+8", Chooser::kOriginalFaceVTable, &Chooser::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x606d8f, 0, 0, Code(&CA::QueryInterface)};
const Entry kOnGenMessage5{0x607abf, 0, 6, Code(&CA::OnGenMessage5)};
const Entry kOnGenMessage6{0x608201, 0, 7, Code(&CA::OnGenMessage6)};
const Entry kOnCommand{0x60817f, 0, 13, Code(&CA::OnCommand)};
const Entry kSelectSim{0x6074d5, 0, 25, Code(&CA::SelectSim)};
const Entry kShow{0x6079da, 8, 4, Code(&CA::Show)};
const Entry kHide{0x606d1b, 8, 5, Code(&CA::Hide)};
const Entry kLayout{0x607376, 8, 6, Code(&CA::Layout)};
const Entry kUpdate{0x606e44, 0, -1, Code(&CA::Update)};

void RunChooser(difftest::Context &ctx, const std::string &what, const std::function<void(ChooserScene &)> &body)
{
    Both<ChooserScene>(ctx, what, body);
}

// With the destructor 0x6069f7 and the deleting one 0x606b27.
DIFF_TEST(CasSimChooser_Lifetime, 0x606888)
{
    RowStands stands;
    RunChooser(ctx, "constructed", [](ChooserScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Chooser::kOriginalVTable}, {8, Chooser::kOriginalFaceVTable}});
    });
    DestroyedByEither<ChooserScene, Chooser>(ctx, 0x6069f7, &cTSWinProcCASSimChooser_Destructor, kChooserDeleting,
                                             [](ChooserScene &s) {
                                                 s.Come();
                                                 s.Fill(3, 1);
                                             });
}

DIFF_TEST(CasSimChooser_Create, 0x606c95)
{
    RowStands stands;
    CheckFactory(ctx, 0x606c95, &Chooser::Create, 8,
                 {{0, Chooser::kOriginalVTable}, {8, Chooser::kOriginalFaceVTable}});
}

DIFF_TEST(CasSimChooser_QueryInterface, 0x606d8f)
{
    RowStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcSimChooser::kIid, cITSWinProcCASSimChooser::kIid,
                               HeadFace::kIid, 0xdeadbeefu})
        RunChooser(ctx, "iid " + Hex(iid), [iid](ChooserScene &s) { AskInterface(s, kQueryInterface, iid, {8}); });
}

DIFF_TEST(CasSimChooser_Window, 0x607abf)
{
    RowStands stands;
    constexpr int kNoWindow = 4; // else the number of the piece that is missing
    for (int missing = 0; missing <= kNoWindow; ++missing) {
        RunChooser(ctx, "without " + N(missing), [missing](ChooserScene &s) {
            s.window.directParts.erase({uint32_t(missing), ::cIGZWin::kIid});
            s.d->mFrameHeight = 5;
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, missing == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            s.Fill(2);
            // SetAnchor (0x607543), then the answers of the slots 3 and 10 (0x147480), 9 (0x18a7a0) and 11 (0x149d00).
            cc_test::CallSlot<void>(s.Face(8), 8, s.anchor.get());
            Log("slots " + N(cc_test::CallSlot<bool>(s.Face(8), 3)) + N(cc_test::CallSlot<bool>(s.Face(8), 10)) +
                N(cc_test::CallSlot<bool>(s.Face(8), 9, s.window.get())) + " " +
                Tag(cc_test::CallSlot<void *>(s.Face(8), 11)));
            s.Dump("anchored");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(CasSimChooser_OnCommand, 0x60817f)
{
    RowStands stands;
    enum { kWhole, kNoWindow, kNoParent, kParentRefuses, kVariants };
    for (const uint32_t command : {0x6d937a61u, 0xede6b8b7u, 0xcde6b89eu, 0xf101c909u, 0xf101c911u, 0xede6b8bcu, kClick, 0u}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            RunChooser(ctx, "command " + Hex(command) + " variant " + N(variant), [=](ChooserScene &s) {
                if (variant != kNoWindow) s.Come();
                if (variant == kNoParent) s.window.parent = nullptr;
                if (variant == kParentRefuses) s.services.Extend(s, s.oldParent, false);
                WindowMessage message = Message(3, command, 0x51d1d5, 0x99);
                s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
                Log("message " + KeyText(&message));
            });
        }
    }
}

DIFF_TEST(CasSimChooser_ShowHide, 0x606d1b)
{
    RowStands stands;
    for (const bool up : {false, true}) {
        RunChooser(ctx, "window " + N(up), [up](ChooserScene &s) {
            if (up) s.Come();
            s.Fill(3);
            s.CallVoid("Show", kShow);
            s.CallVoid("Hide", kHide);
            Expect(s, Logged("head2.ShowMenu") == up, "the menus are closed");
        });
        RunChooser(ctx, "select, window " + N(up), [up](ChooserScene &s) {
            if (up) s.Come();
            s.Fill(3, 1);
            s.CallVoid("SelectSim", kSelectSim, 0x51d1d5u);
        });
    }
}

DIFF_TEST(CasSimChooser_Layout, 0x607376)
{
    RowStands stands;
    enum { kWhole, kNoWindow, kNoAnchor, kNoParent, kNoTop, kNoBottom, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const int height : {200, 37, 36, 35, 18, 0}) {
            RunChooser(ctx, "variant " + N(variant) + " height " + N(height), [=](ChooserScene &s) {
                if (variant != kNoWindow) s.Come();
                if (variant == kNoAnchor) s.d->mAnchor = nullptr;
                if (variant == kNoParent) s.window.parent = nullptr;
                if (variant == kNoTop) s.d->mTop = nullptr;
                if (variant == kNoBottom) s.d->mBottom = nullptr;
                s.window.height = height;
                s.CallVoid("Layout", kLayout);
            });
        }
    }
    // Ours alone: no middle piece (see the narrowings).
    gLog.clear();
    {
        ChooserScene s(ctx, 1, true);
        s.Come();
        s.d->mMiddle = nullptr;
        s.CallVoid("Layout", kLayout);
        Expect(s, Logged("bottom.MoveTo") && !Logged("middle"), "the other pieces are placed");
        s.Finish();
    }
    gLog.clear();
}

void RunUpdate(ChooserScene &s)
{
    Log("Update begins");
    if (s.direct) s.Call<void>(kUpdate);
    else s.Counted([&] { cc_test::CallSlot<void>(s.Face(8), 7); }); // the thunk 0x606e3c
}

// The column follows the family: `before` heads, then the letters' Sims.
DIFF_TEST(CasSimChooser_Update, 0x606e44)
{
    RowStands stands;
    for (const char *family : {"", "m", "mwc", "m?w", "mwccccc", "mwcccccc", "mwccccccp"}) {
        const int sims = int(std::strlen(family));
        const int places = sims < 8 ? 1 : 0;
        for (const int before : {0, 1, 3, sims + places, sims + 2, 11}) {
            RunChooser(ctx, std::string("family ") + family + " before " + N(before), [=](ChooserScene &s) {
                s.kin.Move(family);
                s.Come();
                s.Fill(before);
                s.Stock(12);
                RunUpdate(s);
                Expect(s, int(s.d->mHeads.size()) == sims + places, "a head for each Sim");
            });
        }
    }
}

DIFF_TEST(CasSimChooser_UpdateWithout, 0x606e44)
{
    RowStands stands;
    enum {
        kWhole, kNoWindow, kCellWithoutHead, kNoClass, kNoProcedure, kScriptFails, kHeadWithoutWindow, kNoTop, kNoBottom,
        kHighFrame, kFrameAsHigh, kNoGlobals, kNoBridge, kNarrowHeads, kVariants
    };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const bool resized : {false, true}) {
            RunChooser(ctx, "variant " + N(variant) + " resized " + N(resized), [=](ChooserScene &s) {
                s.kin.Move("mw");
                if (variant != kNoWindow) s.Come();
                s.Fill(resized ? 1 : 3, variant == kCellWithoutHead ? 0 : -1);
                s.d->mSelectedGuid = 0x33;
                if (variant != kNoClass) s.Stock(3);
                const auto head = [&s](int index) { return static_cast<HeadThing *>(s.products[Head::kClassId][index]); };
                switch (variant) {
                case kNoProcedure: head(0)->faces.erase(cIGZWinProc::kIid); break;
                case kScriptFails: s.failingScript = 0; break;
                case kHeadWithoutWindow: head(1)->hasWindow = false; break;
                case kNoTop: s.d->mTop = nullptr; break;
                case kNoBottom: s.d->mBottom = nullptr; break;
                case kHighFrame: s.d->mFrameHeight = 500; break;
                case kFrameAsHigh: s.d->mFrameHeight = 17 + (31 + 32 + 33) + 19; break; // the three heads', when resized
                case kNoGlobals: s.cells.Set(kCellGlobals, nullptr); break;
                case kNoBridge: s.globals.Get(&cITSGlobals::GetUIBridge, [] { return 0; }); break;
                case kNarrowHeads:
                    s.window.width = 5;
                    for (int i = 0; i < 3; ++i) head(i)->window.width = i;
                    WindowAt(s.d->mHeads.front().mHead->GetWindow())->width = 1;
                    break;
                }
                RunUpdate(s);
            });
        }
    }
}

// The two references of a pair, the second first (the list's element; folded with those of other lists).
DIFF_TEST(CasSimChooser_DestroyHeadCell, 0x6069a8)
{
    RowStands stands;
    for (int set = 0; set < 4; ++set) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            World world(ctx, side, false);
            Thing first("first"), second("second");
            for (Thing *t : {&first, &second})
                t->Do(2, 0, [t](const uint32_t *) { return Log("release " + t->obj.label), 1u; });
            void *pair[] = {(set & 1) != 0 ? first.get() : nullptr, (set & 2) != 0 ? second.get() : nullptr};
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x6069a8)(pair);
            else CA::DestroyHeadCell(reinterpret_cast<Chooser::HeadCell *>(pair));
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "pair " + N(set), logs[0], logs[1]);
    }
}

} // namespace
} // namespace clothing_test
