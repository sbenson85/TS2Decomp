// Differential tests for a head of Create-a-Sim's row, cTSWinProcCASSimChooserHead (a Sim's picture and its menu), with its
// class factory (0x606cd2). The scene: tests/ui_cas_sim_chooser_fx.h; how the sides are run and what is compared:
// tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - The head's GUID, which the constructor 0x6068f5 leaves as the memory was; ours starts at 0. SetSim writes it before
//    anything reads it; the scene sets it to 0.
// Preconditions (the original reads through these unchecked, from 0x607c84): the parent of the window that sends a click, the
// UI bridge when the plus is opened, the game state and its neighborhood when the plus is clicked.
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcCASSimChooserHead.size.cpp
#include "ui_cas_sim_chooser_fx.h"

#include "rz/cRZMessage2Standard.h"

namespace clothing_test {
namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCASSimChooserHead+0", Head::kOriginalVTable, &Head::OwnVTable},
    {"cTSWinProcCASSimChooserHead+8", Head::kOriginalFaceVTable, &Head::OwnFaceVTable},
    {"cTSWinProcCASSimChooserHead+c", Head::kOriginalMessageVTable, &Head::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x606dde, 0, 0, Code(&HA::QueryInterface)};
const Entry kOnGenMessage5{0x607b89, 0, 6, Code(&HA::OnGenMessage5)};
const Entry kOnGenMessage6{0x60822e, 0, 7, Code(&HA::OnGenMessage6)};
const Entry kOnButtonClick{0x607c84, 0, 25, Code(&HA::OnButtonClick)};
const Entry kSetSim{0x60754b, 8, 3, Code(&HA::SetSim)};
const Entry kSetSelected{0x60796c, 8, 6, Code(&HA::SetSelected)};
const Entry kShowMenu{0x6079ec, 8, 7, Code(&HA::ShowMenu)};
const Entry kDoMessage{0x606b65, 12, 3, Code(&HA::DoMessage)};

void RunHead(difftest::Context &ctx, const std::string &what, const std::function<void(HeadScene &)> &body)
{
    Both<HeadScene>(ctx, what, body);
}

// With the destructor 0x606a8f and the deleting one 0x606b46.
DIFF_TEST(CasSimHead_Lifetime, 0x6068f5)
{
    RowStands stands;
    RunHead(ctx, "constructed", [](HeadScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Head::kOriginalVTable}, {8, Head::kOriginalFaceVTable}, {12, Head::kOriginalMessageVTable}});
    });
    DestroyedByEither<HeadScene, Head>(ctx, 0x606a8f, &cTSWinProcCASSimChooserHead_Destructor, kHeadDeleting,
                                       [](HeadScene &s) {
                                           s.Come();
                                           s.Seat();
                                       });
}

DIFF_TEST(CasSimHead_Create, 0x606cd2)
{
    RowStands stands;
    CheckFactory(ctx, 0x606cd2, &Head::Create, 8,
                 {{0, Head::kOriginalVTable}, {8, Head::kOriginalFaceVTable}, {12, Head::kOriginalMessageVTable}});
}

DIFF_TEST(CasSimHead_QueryInterface, 0x606dde)
{
    RowStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, HeadFace::kIid, cITSWinProcSimChooserThumbnail::kIid, 0x452294aau,
                               cITSWinProcCASSimChooser::kIid, 0xdeadbeefu})
        RunHead(ctx, "iid " + Hex(iid), [iid](HeadScene &s) { AskInterface(s, kQueryInterface, iid, {8, 12}); });
}

// Its window comes and goes. A real thumbnail is made, whose own test is tests/ui_win_proc_thumbnail.cpp.
DIFF_TEST(CasSimHead_Window, 0x607b89)
{
    RowStands stands;
    enum { kWhole, kNoWindow, kNoButton, kNoPicture, kPictureRefuses, kNoGlobals, kWithSim, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        RunHead(ctx, "window, variant " + N(variant), [variant](HeadScene &s) {
            s.GiveMenus();
            {
                const InFake inFake;
                if (variant != kNoButton) s.window.directParts[{4, cIGZWinBtn::kIID}] = &s.simButton;
                if (variant != kNoPicture) s.window.parts[{0x1000, cIGZWinGen::kIID}] = &s.pictureHost;
            }
            s.hostAnswers = variant != kPictureRefuses;
            if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
            if (variant == kWithSim) s.Seat();
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, variant == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            if (s.d->mThumbnail) {
                auto *const made = static_cast<cTSWinProcThumbnail *>(s.d->mThumbnail.Get());
                Log("small icon " + N(made->mUseSmallIcon) + " flag " + N(made->mUsesCache) + " shows " +
                    RefText(made->mObjectInfo));
            }
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(CasSimHead_SetSim, 0x60754b)
{
    RowStands stands;
    enum { kWhole, kNoWindow, kNoButton, kNoThumbnail, kNoName, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const uint32_t body : {0u, 1u, 2u, 3u, 4u, 8u, 16u}) {
            if (variant != kWhole && body != 1) continue;
            RunHead(ctx, "variant " + N(variant) + ", body " + N(body), [=](HeadScene &s) {
                s.bodyKind = body;
                if (variant != kNoWindow) s.Come();
                if (variant == kNoButton) s.d->mButton = nullptr;
                if (variant == kNoThumbnail) s.d->mThumbnail = nullptr;
                s.named = variant != kNoName;
                s.d->mSelected = true;
                s.CallVoid("SetSim", kSetSim, s.person.get());
                s.Dump("a Sim");
                // GetSim (0x147d00) and GetWindow (0x15e550).
                Log("faces " + Tag(cc_test::CallSlot<void *>(s.Face(8), 4)) + " " +
                    Tag(cc_test::CallSlot<void *>(s.Face(8), 5)));
                s.d->mSelected = true;
                s.CallVoid("SetSim", kSetSim, static_cast<void *>(nullptr));
            });
        }
    }
    RunHead(ctx, "a menu without some of its buttons", [](HeadScene &s) {
        s.Come();
        s.window.parts.erase({0xede6b943u, cIGZWinBtn::kIID});
        s.window.parts.erase({0x0de6b957u, cIGZWinBtn::kIID});
        s.CallVoid("SetSim", kSetSim, s.person.get());
        Expect(s, Logged("80/10 Bella+Goth") && !Logged("83/10"), "the name is in the tooltips that there are");
    });
}

DIFF_TEST(CasSimHead_SetSelected, 0x60796c)
{
    RowStands stands;
    enum { kWhole, kNoWindow, kNoSim, kNoButton, kNoPlus, kVariants };
    const auto prepare = [](HeadScene &s, int variant) {
        if (variant != kNoWindow) s.Come();
        if (variant != kNoSim) s.Seat();
        if (variant == kNoButton) s.d->mButton = nullptr;
        if (variant == kNoPlus) s.window.parts.erase({5, cIGZWinBtn::kIID});
    };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const uint32_t on : {0u, 1u}) {
            const std::string what = "variant " + N(variant) + " " + N(on);
            RunHead(ctx, what, [&](HeadScene &s) {
                prepare(s, variant);
                s.d->mSelected = on == 0;
                s.CallVoid("SetSelected", kSetSelected, 0x7e57ab00u | on);
            });
            RunHead(ctx, "menu, " + what, [&](HeadScene &s) {
                prepare(s, variant);
                s.d->mSelected = true;
                s.CallVoid("ShowMenu", kShowMenu, 0x7e57ab00u | on);
            });
        }
    }
}

DIFF_TEST(CasSimHead_OnButtonClick, 0x607c84)
{
    RowStands stands;
    const auto click = [](HeadScene &s, uint32_t command, uint32_t button, uint32_t on) {
        WindowMessage message = Message(3, command, button, on);
        if (s.direct && command == kClick) {
            s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
        } else { // through OnCommand, slot 13 (0x5d6cc9)
            bool answer = false;
            s.Counted([&] { answer = cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message); });
            Log("OnCommand = " + N(answer));
        }
    };
    for (const uint32_t button : {4u, 5u, 6u, 0xede6b942u, 0xede6b943u, 0xede6b944u, 0x0de6b957u, 0xcde6b91fu, 0xb101b6e6u,
                                  0xf101b722u, 0xede6b92fu, 0xdeadbeefu}) {
        for (const uint32_t on : {0u, 1u, 0x100u}) {
            for (const uint32_t kind : {1u, 2u}) { // 2: at university
                if (button != 5 && kind == 2) continue;
                for (const bool seated : {false, true}) {
                    RunHead(ctx, "button " + Hex(button) + " " + Hex(on) + " kind " + N(kind) + " sim " + N(seated),
                            [&](HeadScene &s) {
                                s.kin.Move("mw");
                                s.Come();
                                if (seated) s.Seat();
                                s.hoodKind = kind;
                                click(s, kClick, button, on);
                            });
                }
            }
        }
    }
    RunHead(ctx, "another command", [&](HeadScene &s) {
        s.Come();
        click(s, 0x12345, 4, 1);
    });
}

// What the plus offers, by the family.
DIFF_TEST(CasSimHead_OfferNewSims, 0x607c84)
{
    RowStands stands;
    for (const char *family : {"", "m", "w", "mw", "mm", "ww", "yw", "mz", "yz", "cw", "mc", "m?w", "m?", "?", "mwccccc",
                               "mwcccccc", "mwccccccc", "mwppppp", "mwpppppp", "mwppppppp", "pwp", "ccccccccpppppp"}) {
        RunHead(ctx, std::string("family ") + family, [family](HeadScene &s) {
            s.Come();
            s.kin.Move(family);
            WindowMessage message = Message(3, kClick, 5, 1);
            s.CallBool("OnButtonClick", kOnButtonClick, s.window.get(), &message);
            Expect(s, Logged("SetWindowEnabled(window,"), "the menu's buttons are set");
        });
    }
}

DIFF_TEST(CasSimHead_DoMessage, 0x606b65)
{
    RowStands stands;
    struct Case {
        uint32_t type, data1, data2;
    };
    constexpr uint32_t kChanged = 0xc7, kPicked = 0x93, kObject = 0x6c27daef, kGuid = 0x51d1d5, kId = 0xfffffff0;
    enum { kSeated, kNoSim, kNoInfo, kVariants };
    for (const Case &c : {Case{kChanged, kObject, kGuid}, Case{kChanged, kObject, 1}, Case{kChanged, 1, kGuid},
                          Case{kPicked, kId, 1}, Case{kPicked, kId, 0}, Case{kPicked, 0xfff0, 1}, Case{kPicked, 0, 1},
                          Case{kPicked, 0, 2}, Case{0x94, kId, 1}}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            RunHead(ctx, "message " + Hex(c.type) + " " + Hex(c.data1) + " " + Hex(c.data2) + " variant " + N(variant),
                    [&](HeadScene &s) {
                        s.Come();
                        if (variant != kNoSim) s.Seat();
                        s.hasInfo = variant != kNoInfo;
                        cRZAutoRefCount<cRZMessage2Standard> message;
                        {
                            const InFake inFake;
                            message = new cRZMessage2Standard;
                            message->SetType(c.type);
                            message->SetData1(c.data1);
                            message->SetData2(c.data2);
                        }
                        s.CallBool("DoMessage", kDoMessage, static_cast<void *>(static_cast<cIGZUnknown *>(message.Get())));
                        const InFake inFake;
                        message = nullptr;
                    });
        }
    }
    RunHead(ctx, "no message", [](HeadScene &s) {
        s.Come();
        s.CallBool("null", kDoMessage, static_cast<void *>(nullptr));
        s.CallBool("another object", kDoMessage, s.hood.get());
    });
}

} // namespace
} // namespace clothing_test
