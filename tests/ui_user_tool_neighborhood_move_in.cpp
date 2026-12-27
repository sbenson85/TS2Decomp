// Differential tests for cTSUserToolNeighborhoodMoveIn (lanes 261225o and 261226d; src/ui/cTSUserToolNeighborhoodMoveIn.h),
// the neighbourhood's default tool: its life, its messages, which lots will do and why not, and moving a family in. What
// the mouse does and what it shows is in tests/ui_user_tool_neighborhood_move_in_mouse.cpp; the world, the fakes and the
// stand-ins (each ours and tested elsewhere) are in tests/ui_user_tool_neighborhood_move_in_fx.h and .cpp.
//
// Where ours does more or something else on purpose, and what is compared instead:
// - The constructor clears what the game leaves as the block had it (DEVIATION(init)): the fixture clears it on both
//   sides, and Lifetime looks at ours alone.
// - A member of the family who is nobody's neighbour keeps the game in its loop for ever (0x6871a7, DEVIATION(ub-fix)):
//   ours alone.
// - Getters are not compared, neither how many nor in which order; of windows and of the view's cursor what they are in the
//   end (the game sets the cursor twice in a move and the picture's rectangle where ours sets its size).
//
// Preconditions (the game reads through these unchecked):
// - Init (0x6875a8): a game state (0x687684);
// - ConfirmMoveIn (0x686a59): a family manager (0x686a84) and a neighbourhood (0x686aa0) while there is a family, and a
//   toolbar (0x686d51);
// - CanMoveInto (0x687e65): the family in hand is among the families when it is named, for refusals 5, 7 (0x688037) and
//   8 (0x687fff);
// - CanLodgeAt (0x6883af): a family being played (0x6884a9);
// - ExplainEmptyLot (0x687aad) and ExplainEmptyVacationLot (0x689c21): a lot (0x687ac8, 0x689c3c);
// - Shutdown (0x6898af): a view while there is a window to destroy (0x689930, 0x68996c).
//
// The deleting destructor (0x6869cc, slot 16) ends every case and is what Destroyed is about.

#include "ui_user_tool_neighborhood_move_in_fx.h"

#include "gz/cIGZMessage2Standard.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSGameStateController.h"

#include <optional>
#include <random>

namespace move_in_test {

namespace {

const Entry kDoMessage{0x686f18, 0, 3, Code(&ToolAdapters::DoMessage)};
const Entry kInit{0x6875a8, 0, 4, Code(&ToolAdapters::Init)};
const Entry kShutdown{0x6898af, 0, 5, Code(&ToolAdapters::Shutdown)};
const Entry kSetActive{0x6869ee, 0, 7, Code(&ToolAdapters::SetActive)};
const Entry kCancel{0x687941, 0, 10, Code(&ToolAdapters::UnidentifiedSlot10)};
const Entry kClassId{0x68751b, 0, 15, Code(&ToolAdapters::UnidentifiedSlot15)};
const Entry kHideTooltip{0x687a17, 0, 27, Code(&ToolAdapters::HideTooltip)};
const Entry kChooseApartmentMoveIn{0x689812, 0, -1, MemberAddress(&Tool::ChooseApartmentMoveIn)};
const Entry kConfirmMoveIn{0x686a59, 0, -1, MemberAddress(&Tool::ConfirmMoveIn)};
const Entry kSetMode{0x6895ce, 0, -1, MemberAddress(&Tool::SetMode)};
const Entry kCanChooseLot{0x68833d, 0, -1, MemberAddress(&Tool::CanChooseLot)};
const Entry kCanMoveInto{0x687e65, 0, -1, MemberAddress(&Tool::CanMoveInto)};
const Entry kCanVisit{0x6881f1, 0, -1, MemberAddress(&Tool::CanVisit)};
const Entry kCanLodgeAt{0x6883af, 0, -1, MemberAddress(&Tool::CanLodgeAt)};
const Entry kExplainEmptyLot{0x687aad, 0, -1, MemberAddress(&Tool::ExplainEmptyLot)};
const Entry kExplainEmptyVacationLot{0x689c21, 0, -1, MemberAddress(&Tool::ExplainEmptyVacationLot)};
const Entry kExplainNoLot{0x689710, 0, -1, MemberAddress(&Tool::ExplainNoLot)};

const void *OwnTable() { return &ts2_cTSUserToolNeighborhoodMoveIn_vftable; }
const vtpair::Entry kVtPairs[] = {{"cTSUserToolNeighborhoodMoveIn", Tool::kVTable, &OwnTable}};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kUniversityHood = 2;
constexpr uint32_t kLotTypes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11};
constexpr uint32_t kLotPlayedMode = cTSGameStateController::kModeNeighborhoodInLotTransition;

// A message on the stack, kept alive by the reference it starts with.
struct Mail {
    cRZMessage2Standard message;
    explicit Mail(uint32_t type, uint32_t data1 = 0, uint32_t data2 = 0, uint32_t data3 = 0)
    {
        message.AddRef();
        message.SetType(type);
        message.SetData1(data1);
        message.SetData2(data2);
        message.SetData3(data3);
    }
    uint32_t Word() { return U(static_cast<cIGZMessage2 *>(&message)); }
};

} // namespace

// ---- Life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_Lifetime, 0x686849)
{
    ToolStands stands(ctx);
    Both<ToolScene>(ctx, "made", [](ToolScene &s) {
        s.Dump("made");
        s.CallWord("class id's low byte", kClassId);
        Log("class id " + Hex(s.Call<uint32_t>(kClassId)));
    });
    // Ours leaves nothing as the block had it.
    alignas(8) uint8_t block[Tool::kSize];
    std::memset(block, 0xa7, sizeof block);
    auto *const tool = new (block) Tool;
    Check(ctx, "nothing set", tool->mLotId == 0 && tool->mCursor == 0 && tool->mCursorOverLot == 0 && tool->mClickPoint[0] == 0 &&
                                 tool->mClickPoint[1] == 0 && tool->mPlayedFamily == nullptr);
    tool->~Tool();
}

DIFF_TEST(NeighborhoodMoveIn_Destroyed, 0x686909)
{
    ToolStands stands(ctx);
    DestroyedEitherWay<ToolScene>(ctx, 0x686909, cTSUserToolNeighborhoodMoveIn_Destructor, ToolScene::DeletingEntry(),
                                  [](ToolScene &s) {
                                      s.TakeUp();
                                      s.t->mChoiceDialog = s.choice.As<Choice>();
                                  });
    DestroyedEitherWay<ToolScene>(ctx, 0x686909, cTSUserToolNeighborhoodMoveIn_Destructor, ToolScene::DeletingEntry(),
                                  [](ToolScene &) {});
}

DIFF_TEST(NeighborhoodMoveIn_Create, 0x6874e6)
{
    ToolStands stands(ctx);
    for (const int side : {0, 1}) {
        ToolScene scene(ctx, side, true); // the services behind the constructor and the destructor
        const auto create = side == 0 ? ctx.Original<Tool *(__cdecl *)()>(0x6874e6) : &Tool::Create;
        std::optional<difftest::AllocationCounter> counter(std::in_place);
        Tool *const tool = create();
        const void *const table = side == 0 ? ctx.image.At<void>(Tool::kVTable) : OwnTable();
        Check(ctx, "its size", _msize(tool) == Tool::kSize);
        Check(ctx, "its vtable", VTableOf(tool) == table);
        Check(ctx, "no reference", tool->mRefCount == 0);
        Check(ctx, "no family", tool->mFamilyId == 0 && tool->mMode == 0 && !tool->mIsInitialized);
        Check(ctx, "three messages", tool->mMessageIds.size() == 3);
        cc_test::CallSlot<void *>(tool, 16, 1u);
        Check(ctx, "no block left", counter->Blocks() == 0);
        counter.reset(); // one at a time
        scene.Finish(ToolScene::DeletingEntry());
    }
    gLog.clear();
}

DIFF_TEST(NeighborhoodMoveIn_Init, 0x6875a8)
{
    ToolStands stands(ctx);
    uint32_t modes[4] = {};
    for (const int32_t family : {-1, 0, int32_t(kFamilyInHand)}) { // -1: no argument
        for (int bits = 0; bits < 64; ++bits) {
            Both<ToolScene>(ctx, "family " + N(family) + " " + N(bits), [&](ToolScene &s) {
                s.t->mSceneGraphWin = s.view.As<cITSWinSceneGraph>();
                ++s.view.net;
                s.mode = (bits & 1) != 0 ? kLotPlayedMode : 5;
                s.isVacationSpot = (bits & 2) != 0;
                s.played.vacation = (bits & 4) != 0 ? 77 : 0;
                s.hoodKind = (bits & 8) != 0 ? kUniversityHood : 1;
                s.hasSeasonsOption = (bits & 16) != 0;
                s.hasPlayed = (bits & 32) != 0;
                s.familyArgument = family;
                s.CallBool("init", kInit, family < 0 ? 0u : U(s.variant.get()));
                if (s.side == 0) ++modes[s.t->mMode & 3];
                s.Dump("ready");
                s.CallBool("init again", kInit, 0u);
                s.CallBool("shutdown", kShutdown);
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a family to move in", modes[Tool::kMoveIn]);
    fuzz::RequireOccurred(ctx, "a visit", modes[Tool::kVisit]);
    fuzz::RequireOccurred(ctx, "a search for lodging", modes[Tool::kFindLodging]);
    for (int without = 0; without < 9; ++without) {
        Both<ToolScene>(ctx, "without " + N(without), [&](ToolScene &s) {
            s.t->mSceneGraphWin = s.view.As<cITSWinSceneGraph>();
            ++s.view.net;
            s.familyArgument = 8;
            if (without == 0) s.hasHoodInfo = false;
            if (without == 1) s.makesCallout = false;
            if (without == 2) s.hasPicture = false;
            if (without == 3) s.hasThumbnails = false;
            if (without == 4) s.thumbnailLoads = false;
            if (without == 5) s.makesPicture = false;
            if (without == 6) s.hasDialogs = false;
            if (without == 7) s.cells.Set(kCellUIServiceManager, nullptr);
            if (without == 8) { // the old ones go
                s.t->mCallout = s.callout.As<cITSWinMultiIconCalloutBox>();
                s.t->mFamilyPicture = s.familyPicture.As<cIGZWinBitmap>();
                s.calloutWindow.shown.isShown = s.pictureWindow.shown.isShown = true;
                s.t->mIsUniversity = true;
            }
            s.CallBool("init", kInit, U(s.variant.get()));
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_Shutdown, 0x6898af)
{
    ToolStands stands(ctx);
    for (int bits = 0; bits < 128; ++bits) {
        const bool hasView = (bits & 32) == 0;
        // Its windows are taken off the view: without one there are none.
        if (!hasView && (bits & 6) != 6) continue;
        Both<ToolScene>(ctx, "shutdown " + N(bits), [&](ToolScene &s) {
            s.TakeUp();
            s.t->mChoiceDialog = s.choice.As<Choice>();
            s.watchRuns = true;
            if ((bits & 1) != 0) s.t->mLotInfo = nullptr;
            if ((bits & 2) != 0) s.t->mChoiceDialog = nullptr;
            if ((bits & 4) != 0) s.t->mFamilyPicture = nullptr;
            if ((bits & 8) != 0) s.t->mCallout = nullptr;
            if ((bits & 16) != 0) s.t->mIsInitialized = false;
            if (!hasView) {
                s.t->mSceneGraphWin = nullptr;
                --s.view.net;
            }
            if ((bits & 64) != 0 && (bits & 6) == 6) s.viewWindow.parent = nullptr;
            s.CallBool("shutdown", kShutdown);
            s.Dump("shut");
            s.CallBool("shutdown again", kShutdown);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_SetActive, 0x6869ee)
{
    ToolStands stands(ctx);
    for (const uint32_t active : {0u, 1u, 0x100u, 0x101u}) {
        for (int bits = 0; bits < 8; ++bits) {
            Both<ToolScene>(ctx, "active " + Hex(active) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp();
                s.calloutWindow.shown.isShown = (bits & 1) != 0;
                s.pictureWindow.shown.isShown = true;
                if ((bits & 2) != 0) s.t->mCallout = nullptr;
                if ((bits & 4) != 0) s.t->mFamilyPicture = nullptr;
                s.CallBool("active", kSetActive, active);
            });
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_HideTooltip, 0x687a17)
{
    ToolStands stands(ctx);
    for (const bool hasCallout : {true, false}) {
        Both<ToolScene>(ctx, "callout " + N(hasCallout), [&](ToolScene &s) {
            s.TakeUp();
            s.calloutWindow.shown.isShown = true;
            if (!hasCallout) s.t->mCallout = nullptr;
            s.CallVoid("hide", kHideTooltip);
        });
    }
}

// ---- Messages -------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_Cancel, 0x687941)
{
    ToolStands stands(ctx);
    for (const uint32_t type : {0x8ca297e2u, 0x8ca297e3u, 0u}) {
        for (int bits = 0; bits < 16; ++bits) {
            Both<ToolScene>(ctx, "message " + Hex(type) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp((bits & 1) != 0 ? kFamilyInHand : 0);
                if ((bits & 2) != 0) s.t->mChoiceDialog = s.choice.As<Choice>();
                if ((bits & 4) != 0) s.t->mLotInfo = nullptr;
                if ((bits & 8) != 0) s.t->mLotId = 0;
                Mail mail(type);
                s.CallWord("message", kCancel, mail.Word(), 0u);
            });
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_Messages, 0x686f18)
{
    ToolStands stands(ctx);
    for (const uint32_t type : {0xbau, 0xdfu, 0xbbu, 0u}) {
        for (const uint32_t data : {0u, 1u, 2u, 0x100u}) {
            for (int bits = 0; bits < 8; ++bits) {
                Both<ToolScene>(ctx, "message " + Hex(type) + " " + Hex(data) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp();
                    s.isVacationSpot = (bits & 1) != 0;
                    s.played.vacation = (bits & 2) != 0 ? 77 : 0;
                    if ((bits & 4) != 0) s.t->mPlayedFamily = nullptr;
                    Mail mail(type, data);
                    s.CallBool("message", kDoMessage, mail.Word());
                });
            }
        }
    }
    Both<ToolScene>(ctx, "no neighbourhood yet", [](ToolScene &s) {
        s.TakeUp();
        s.t->mLots = nullptr;
        Mail mail(0xba, 1);
        s.CallBool("message", kDoMessage, mail.Word());
        s.CallBool("none", kDoMessage, 0u);
        // Of another kind.
        Thing &other = s.New<Thing>("other");
        other.Answer(SlotOf(&cIGZMessage2::GetType), [] { return 0xdf; });
        s.CallBool("another", kDoMessage, U(other.get()));
    });
}

DIFF_TEST(NeighborhoodMoveIn_MergeSteps, 0x686f18)
{
    ToolStands stands(ctx);
    uint32_t moved = 0;
    for (const uint32_t step : {0u, 1u, 2u, 3u, 4u, 5u, 6u, ~0u}) {
        for (int without = 0; without < 9; ++without) {
            Both<ToolScene>(ctx, "step " + N(int32_t(step)) + " without " + N(without), [&](ToolScene &s) {
                s.TakeUp();
                s.residents[kHome] = &s.resident;
                s.resident.home = kHome;
                s.resident.funds = 20000;
                s.home.type = without == 7 ? 0 : 9;
                s.family.members = {31, 32, 33};
                s.family.funds = 1234;
                if (without == 1) s.residents.clear();
                if (without == 2) s.familiesById.clear();
                if (without == 3) s.hasThumbnails = false;
                if (without == 4) s.progressAnswer = false;
                if (without == 5) s.thumbnailLoads = false;
                if (without == 6) s.resident.home = 0;
                if (without == 8) s.resident.home = 1000; // no such lot
                Mail mail(Tool::kMergeMessage, step, kFamilyInHand, uint32_t(kHome));
                s.CallBool("message", kDoMessage, mail.Word());
                Log("left " + N(int32_t(s.family.members.size())) + " funds " + N(s.resident.funds));
                if (s.side == 0 && step == 2 && s.family.members.empty()) ++moved;
            });
        }
    }
    fuzz::RequireOccurred(ctx, "everybody has moved", moved);
    {
        gLog.clear();
        ToolScene s(ctx, 1, true);
        s.TakeUp();
        s.residents[kHome] = &s.resident;
        s.family.members = {31, 0xbad, 33};
        s.family.funds = 5;
        Mail mail(Tool::kMergeMessage, 2, kFamilyInHand, uint32_t(kHome));
        s.CallBool("message", kDoMessage, mail.Word());
        Check(ctx, "ours stops at a member without a neighbour", s.family.members.size() == 2 && s.resident.funds == 5);
        s.Finish(ToolScene::DeletingEntry());
        gLog.clear();
    }
}

DIFF_TEST(NeighborhoodMoveIn_SetMode, 0x6895ce)
{
    ToolStands stands(ctx);
    for (const uint32_t mode : {0u, 1u, 2u, 3u, 4u, ~0u}) {
        for (const uint32_t family : {0u, kFamilyInHand, 8u}) {
            for (int missing = 0; missing < 5; ++missing) {
                Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " family " + N(int32_t(family)) + " without " + N(missing),
                                [&](ToolScene &s) {
                                    s.TakeUp();
                                    s.t->mLotInfo = s.oldLotInfo.As<cITSWinProcLotInfoDialog>();
                                    if (missing == 1) s.hasDialogs = false;
                                    if (missing == 2) s.hasLotInfo = false;
                                    if (missing == 3) s.t->mMode = mode;
                                    if (missing == 4) s.cells.Set(kCellUIServiceManager, nullptr);
                                    s.CallVoid("mode", kSetMode, mode, family);
                                    s.Dump("set");
                                    s.CallVoid("mode again", kSetMode, mode, family);
                                });
            }
        }
    }
}

// ---- Which lots will do ---------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_CanMoveInto, 0x687e65)
{
    ToolStands stands(ctx);
    uint32_t refused = 0;
    for (int32_t refusal = -1; refusal < 16; ++refusal) {
        SetTexts(refusal == 5 || refusal == 7 ? 1 : refusal == 8 ? 2 : 0);
        for (int bits = 0; bits < 16; ++bits) {
            Both<ToolScene>(ctx, "refusal " + N(refusal) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp();
                s.refusal = refusal;
                s.t->mIsUniversity = (bits & 1) != 0;
                if ((bits & 2) != 0) s.residents[kLot] = &s.resident;
                s.hasPicture = (bits & 8) == 0;
                s.CallBool("can", kCanMoveInto, kLot, (bits & 4) != 0);
                if (s.side == 0) refused += Logged("ShowDialog");
            });
        }
    }
    // Only refusals 5, 7 and 8 name the family; for the others it need not be known.
    SetTexts(0);
    for (int32_t refusal = -1; refusal < 16; ++refusal) {
        if (refusal == 5 || refusal == 7 || refusal == 8) continue;
        for (const bool isUniversity : {false, true}) {
            Both<ToolScene>(ctx, "unknown family, refusal " + N(refusal) + " " + N(isUniversity), [&](ToolScene &s) {
                s.TakeUp();
                s.familiesById.clear();
                s.refusal = refusal;
                s.t->mIsUniversity = isUniversity;
                s.CallBool("can", kCanMoveInto, kLot, true);
                Expect(s, Logged("ShowDialog") == (refusal != 0), "the reason is told");
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a reason told", refused);
}

DIFF_TEST(NeighborhoodMoveIn_CanVisit, 0x6881f1)
{
    ToolStands stands(ctx);
    for (const uint32_t mode : {1u, 2u, 3u}) {
        for (const uint32_t type : kLotTypes) {
            for (int bits = 0; bits < 4; ++bits) {
                Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " type " + N(int32_t(type)) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp();
                    s.t->mMode = mode;
                    s.lot.type = type;
                    s.lot.isClosed = (bits & 1) != 0;
                    s.CallBool("can", kCanVisit, kLot, (bits & 2) != 0);
                });
            }
        }
        for (const int32_t lot : {0, 1000}) {
            Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " lot " + N(lot), [&](ToolScene &s) {
                s.TakeUp();
                s.t->mMode = mode;
                s.CallBool("can", kCanVisit, lot, true);
            });
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_CanLodgeAt, 0x6883af)
{
    ToolStands stands(ctx);
    uint32_t atHome = 0;
    for (const uint32_t mode : {1u, 2u, 3u}) {
        for (const uint32_t type : kLotTypes) {
            for (int owner = 0; owner < 4; ++owner) { // nobody, nobody's family, others, the family being played
                for (int bits = 0; bits < 4; ++bits) {
                    Both<ToolScene>(ctx,
                                    "mode " + N(int32_t(mode)) + " type " + N(int32_t(type)) + " owner " + N(owner) + " " + N(bits),
                                    [&](ToolScene &s) {
                                        s.TakeUp();
                                        s.t->mMode = mode;
                                        s.lot.type = type;
                                        s.lot.owner = owner == 0 ? 0 : 61;
                                        s.owner = owner == 2 ? &s.resident : owner == 3 ? &s.played : nullptr;
                                        s.lot.isClosed = (bits & 1) != 0;
                                        const bool can = s.Call<bool>(kCanLodgeAt, kLot, (bits & 2) != 0);
                                        Log("can " + N(can));
                                        if (s.side == 0 && mode == 3 && type == 0) atHome += can;
                                    });
                }
            }
        }
        for (const int32_t lot : {0, 1000}) {
            Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " lot " + N(lot), [&](ToolScene &s) {
                s.TakeUp();
                s.t->mMode = mode;
                s.CallBool("can", kCanLodgeAt, lot, true);
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a vacation home of theirs", atHome);
}

DIFF_TEST(NeighborhoodMoveIn_CanChooseLot, 0x68833d)
{
    ToolStands stands(ctx);
    for (const uint32_t mode : {0u, 1u, 2u, 3u, 4u}) {
        for (const uint32_t family : {0u, kFamilyInHand}) {
            for (int bits = 0; bits < 16; ++bits) {
                Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " family " + N(int32_t(family)) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp(family);
                    s.t->mMode = mode;
                    s.refusal = (bits & 1) != 0 ? 3 : 0;
                    s.lot.type = (bits & 1) != 0 ? 1 : 0;
                    if ((bits & 2) != 0) s.familiesById[0] = &s.resident; // there never is one
                    s.resident.home = kHome;
                    s.resident.business = (bits & 4) != 0 ? kHome : 0;
                    s.CallBool("can", kCanChooseLot, kLot, (bits & 8) != 0);
                });
            }
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_ExplainEmptyLot, 0x687aad)
{
    ToolStands stands(ctx);
    for (const uint32_t type : kLotTypes) {
        for (int bits = 0; bits < 8; ++bits) {
            const auto run = [&](const char *what, const Entry &entry) {
                Both<ToolScene>(ctx, std::string(what) + " type " + N(int32_t(type)) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp();
                    s.lot.type = type;
                    s.lot.owner = (bits & 1) != 0 ? 61 : 0;
                    s.t->mIsUniversity = (bits & 2) != 0;
                    s.hasPicture = (bits & 4) == 0;
                    s.CallVoid("explain", entry, U(s.lot.get()));
                    Expect(s, Logged("ShowDialog"), "something is said");
                });
            };
            run("empty lot", kExplainEmptyLot);
            run("empty vacation lot", kExplainEmptyVacationLot);
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_ExplainNoLot, 0x689710)
{
    ToolStands stands(ctx);
    for (const bool isUniversity : {false, true}) {
        for (const bool hasToolbar : {true, false}) {
            Both<ToolScene>(ctx, "university " + N(isUniversity) + " toolbar " + N(hasToolbar), [&](ToolScene &s) {
                s.TakeUp();
                s.t->mIsUniversity = isUniversity;
                if (!hasToolbar) s.cells.Set(kCellToolbar, nullptr);
                s.CallVoid("explain", kExplainNoLot);
                Expect(s, Logged("ShowDialog") == hasToolbar, "something is said");
            });
        }
    }
}

// ---- Moving in ------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_ConfirmMoveIn, 0x686a59)
{
    ToolStands stands(ctx);
    const uint32_t answers[] = {cGZWinMsgBox::kButtonNo, cGZWinMsgBox::kButtonYes, 0u, cGZWinMsgBox::kButtonNo + 1,
                                cGZWinMsgBox::kButtonYes + 1};
    uint32_t merged = 0, movedIn = 0, given = 0;
    for (const uint32_t type : {0u, 1u, 2u, 3u, 7u, 8u, 9u}) {
        for (const uint32_t answer : answers) {
            for (int bits = 0; bits < 8; ++bits) {
                const bool hasResident = (bits & 1) != 0, isUniversity = (bits & 2) != 0, moves = (bits & 4) != 0;
                merged += hasResident && answer == cGZWinMsgBox::kButtonYes;
                movedIn += !hasResident && answer == cGZWinMsgBox::kButtonYes;
                given += answer == 0;
                SetTexts(hasResident ? 2 : 1);
                Both<ToolScene>(ctx, "type " + N(int32_t(type)) + " answer " + Hex(answer) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp();
                    s.lot.type = type;
                    s.dialogAnswer = answer;
                    if (hasResident) s.residents[kLot] = &s.resident;
                    s.movesMeanwhile = moves;
                    s.t->mIsUniversity = isUniversity;
                    s.t->mMode = type % 4;
                    s.CallVoid("confirm", kConfirmMoveIn);
                });
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a family that joins another", merged);
    fuzz::RequireOccurred(ctx, "a family that moves in", movedIn);
    fuzz::RequireOccurred(ctx, "a family put back", given);
    SetTexts(1);
    for (int missing = 0; missing < 6; ++missing) {
        Both<ToolScene>(ctx, "without " + N(missing), [&](ToolScene &s) {
            s.TakeUp();
            if (missing == 0) s.t->mFamilyId = 0;
            if (missing == 1) s.familiesById.clear();
            if (missing == 2) s.lotsById.clear();
            if (missing == 3) s.hasValue = false;
            if (missing == 4) s.hasPicture = false;
            if (missing == 5) s.t->mLotId = 0;
            s.CallVoid("confirm", kConfirmMoveIn);
        });
    }
    for (const uint32_t seed : fuzz::Seeds(20)) {
        std::mt19937 rng(seed);
        const int32_t price = int32_t(rng()), lot = int32_t(1 + rng() % 5000);
        const uint32_t family = 1 + rng() % 0x7ffe;
        Both<ToolScene>(ctx, "seed " + N(int32_t(seed)), [&](ToolScene &s) {
            s.TakeUp();
            s.price = price;
            s.t->mLotId = lot;
            s.lotsById[lot] = &s.lot;
            s.t->mFamilyId = family;
            s.familiesById[int32_t(family)] = &s.family;
            s.CallVoid("confirm", kConfirmMoveIn);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_ChooseApartmentMoveIn, 0x689812)
{
    ToolStands stands(ctx);
    SetTexts(1);
    for (const uint32_t answer : {uint32_t(Choice::kCancelled), uint32_t(Choice::kMerge), uint32_t(Choice::kMoveIn), 3u, ~0u}) {
        for (const int32_t home : {kHome, 1, 0, -1}) {
            for (int bits = 0; bits < 4; ++bits) {
                Both<ToolScene>(ctx, "answer " + N(int32_t(answer)) + " home " + N(home) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp();
                    s.lot.type = 8;
                    s.lotsById[1] = &s.home;
                    s.choiceAnswer = answer;
                    s.lotInfoAnswer = uint32_t(home);
                    if ((bits & 1) != 0) s.t->mLotInfo = nullptr;
                    if ((bits & 2) != 0) s.t->mChoiceDialog = s.choice.As<Choice>();
                    s.CallVoid("choose", kChooseApartmentMoveIn, kOtherLot);
                    s.CallVoid("choose again", kChooseApartmentMoveIn, kLot);
                });
            }
        }
    }
}

} // namespace move_in_test
