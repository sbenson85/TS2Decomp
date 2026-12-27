// Differential tests for what cTSUserToolNeighborhoodMoveIn does with the mouse and what it shows (lane 261226d;
// src/ui/cTSUserToolNeighborhoodMoveIn.h), and for cTSNHoodUserToolBase::HandleLotDragFlag, which it calls. The rest of the
// class, and where ours differs on purpose, is in tests/ui_user_tool_neighborhood_move_in.cpp; the world is in
// tests/ui_user_tool_neighborhood_move_in_fx.h and .cpp.
//
// More that is compared by its end: the callout's title and texts (the game sets some of them twice or in another order)
// and the view's cursor.
//
// Preconditions (the game reads through these unchecked):
// - OnMouseEventInternal (0x687a3b): the window manager (0x687a4a) and its cursors (0x687a54);
// - OnMouseMove (0x688bd1): the view (0x688bfd), and while there is a lot to describe the callout (0x688e0b) and the
//   neighbourhood's info (0x688d90);
// - OnClick (0x68858d): the lot under the mouse when nobody lives on it and there is a control panel (0x688654);
// - PlaceCallout (0x689a39): a terrain (0x689b04), a scene (0x689b43) and its viewer (0x689b4e);
// - HidePopups (0x688aba): a callout; ours checks for one, as SetActive's copy of it does in the game (0x6869ee).

#include "ui_user_tool_neighborhood_move_in_fx.h"

#include <random>

namespace move_in_test {

namespace {

const Entry kTick{0x68956e, 0, 13, Code(&ToolAdapters::UnidentifiedSlot13)};
const Entry kMouseEvent{0x687a3b, 0, 17, Code(&ToolAdapters::OnMouseEventInternal)};
const Entry kOnMouseMove{0x688bd1, 0, -1, MemberAddress(&Tool::OnMouseMove)};
const Entry kOnClick{0x68858d, 0, -1, MemberAddress(&Tool::OnClick)};
const Entry kSetHoveredLot{0x68968b, 0, -1, MemberAddress(&Tool::SetHoveredLot)};
const Entry kGetHighlightStyle{0x687521, 0, -1, MemberAddress(&Tool::GetHighlightStyle)};
const Entry kPlaceCallout{0x689a39, 0, -1, MemberAddress(&Tool::PlaceCallout)};
const Entry kMoveFamilyPicture{0x688b0d, 0, -1, MemberAddress(&Tool::MoveFamilyPicture)};
const Entry kHidePopups{0x688aba, 0, -1, MemberAddress(&Tool::HidePopups)};
const Entry kHandleLotDragFlag{0x79ab67, 0, -1, MemberAddress(&cTSNHoodUserToolBase::HandleLotDragFlag)};

constexpr uint32_t kUniversityHood = 2;
constexpr uint32_t kLotTypes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
constexpr int32_t kPoint[2] = {301, 207};
constexpr int32_t kFlat1 = 41, kFlat2 = 42;

// An apartment building with a rented apartment or two.
void SetBuilding(ToolScene &s, int rented, int apartments)
{
    s.lot.type = 8;
    s.lot.apartments = int8_t(apartments);
    if (rented > 0) s.lot.rented.push_back(kFlat1);
    if (rented > 1) s.lot.rented.push_back(kFlat2);
    s.lotsById[kFlat1] = &s.home;
    s.home.season = 1;
    s.residents[kFlat1] = &s.resident;
    s.residents[kFlat2] = &s.played;
}

} // namespace

// ---- The mouse ------------------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_MouseEvents, 0x687a3b)
{
    ToolStands stands(ctx);
    for (uint32_t event = 0; event < 12; ++event) {
        for (int bits = 0; bits < 4; ++bits) {
            Both<ToolScene>(ctx, "event " + N(int32_t(event)) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp((bits & 2) != 0 ? kFamilyInHand : 0);
                s.cursorVisible = (bits & 1) == 0;
                s.lotUnderMouse = kOtherLot;
                s.calloutWindow.shown.isShown = s.pictureWindow.shown.isShown = event % 2 == 0;
                s.CallWord("event", kMouseEvent, 3u, event, U(kPoint));
            });
        }
    }
}

// Which lots are of interest, and what the cursor and the highlights then are.
DIFF_TEST(NeighborhoodMoveIn_OnMouseMove, 0x688bd1)
{
    ToolStands stands(ctx);
    uint32_t over = 0, off = 0;
    for (const uint32_t mode : {1u, 2u, 3u}) {
        for (const uint32_t panelMode : {0u, 1u, 2u, 3u, 9u}) { // 9: no panel
            for (int bits = 0; bits < 64; ++bits) {
                Both<ToolScene>(ctx, "mode " + N(int32_t(mode)) + " panel " + N(int32_t(panelMode)) + " " + N(bits), [&](ToolScene &s) {
                    s.TakeUp(0);
                    s.t->mMode = mode;
                    s.panelMode = panelMode;
                    s.hasPanel = panelMode != 9;
                    s.watchRuns = true;
                    if ((bits & 1) != 0) s.residents[kOtherLot] = &s.resident;
                    s.resident.home = kHome;
                    s.resident.business = (bits & 2) != 0 ? kHome : 0;
                    s.otherLot.isClosed = (bits & 4) != 0;
                    s.pictureWindow.shown.isShown = (bits & 8) != 0;
                    if ((bits & 16) != 0) s.t->mFamilyPicture = nullptr;
                    if ((bits & 32) != 0) s.t->mLotId = 0;
                    s.lotUnderMouse = kOtherLot;
                    s.CallVoid("move", kOnMouseMove, kPoint);
                    if (s.side == 0) ++(s.cursor == 0x2d ? over : off);
                    s.Dump("moved");
                    s.watchRuns = true;
                    s.CallVoid("the same lot", kOnMouseMove, kPoint);
                    s.lotUnderMouse = 0;
                    s.CallVoid("off the lots", kOnMouseMove, kPoint);
                });
            }
        }
    }
    fuzz::RequireOccurred(ctx, "the cursor over a lot", over);
    fuzz::RequireOccurred(ctx, "the other cursor", off);
    Both<ToolScene>(ctx, "no such lot", [](ToolScene &s) {
        s.TakeUp(0);
        s.hasPanel = true;
        s.lotUnderMouse = 1000;
        s.CallVoid("move", kOnMouseMove, kPoint);
    });
}

// What the callout says.
DIFF_TEST(NeighborhoodMoveIn_DescribeLot, 0x688bd1)
{
    ToolStands stands(ctx);
    uint32_t paths = 0;
    const auto describe = [](ToolScene &s) {
        s.TakeUp(0);
        s.t->mLotId = kOtherLot;
        s.panelMode = 1;
        s.t->mHasSeasons = true;
    };
    for (const uint32_t type : kLotTypes) {
        for (int bits = 0; bits < 128; ++bits) {
            Both<ToolScene>(ctx, "type " + N(int32_t(type)) + " " + N(bits), [&](ToolScene &s) {
                describe(s);
                s.lot.type = type;
                s.lot.apartments = 3;
                if ((bits & 1) != 0) s.residents[kLot] = &s.resident;
                s.lot.owner = (bits & 2) != 0 ? 61 : 0;
                s.isVacationSpot = (bits & 4) != 0;
                s.hoodKind = (bits & 8) != 0 ? kUniversityHood : 1;
                s.t->mHasSeasons = (bits & 16) != 0;
                s.lot.hasWeather = (bits & 32) != 0;
                s.valueCounts = (bits & 64) != 0;
                s.CallVoid("move", kOnMouseMove, kPoint);
            });
        }
    }
    for (int rented = 0; rented < 3; ++rented) {
        for (const int apartments : {0, 1, 2, 3, -1}) {
            for (int bits = 0; bits < 32; ++bits) {
                Both<ToolScene>(ctx, "rented " + N(rented) + " of " + N(apartments) + " " + N(bits), [&](ToolScene &s) {
                    describe(s);
                    SetBuilding(s, rented, apartments);
                    if ((bits & 1) != 0) s.residents.erase(kFlat1); // the first is empty
                    if ((bits & 2) != 0) s.residents.erase(kFlat2);
                    if ((bits & 4) != 0) s.lotsById[kFlat2] = &s.otherLot;
                    s.t->mHasSeasons = (bits & 8) != 0;
                    s.showsPath = (bits & 16) != 0;
                    s.CallVoid("move", kOnMouseMove, kPoint);
                    if (s.side == 0) paths += Logged("LongestWordWidth");
                });
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a lot's file", paths);
    for (int without = 0; without < 6; ++without) {
        Both<ToolScene>(ctx, "without " + N(without), [&](ToolScene &s) {
            describe(s);
            s.lot.hasWeather = false;
            s.showsPath = 1;
            if (without == 0) s.hasValue = false;
            if (without == 1) s.hoodSeason = -1;
            if (without == 2) s.hasPicture = false;
            if (without == 3) s.hasSettings = false;
            if (without == 4) s.lot.type = 1; // with a file and no text before it
            s.CallVoid("move", kOnMouseMove, kPoint);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_OnClick, 0x68858d)
{
    ToolStands stands(ctx);
    uint32_t entered = 0, waiting = 0, shown = 0;
    const auto click = [&](ToolScene &s) {
        s.CallVoid("click", kOnClick, kPoint);
        if (s.side != 0) return;
        entered += Logged("post 0x2bea2063");
        waiting += s.watchRuns;
        shown += Logged("lotInfo.Show");
    };
    // Without a family in hand: the first click waits for a second.
    for (const uint32_t mode : {1u, 2u, 3u}) {
        for (const uint32_t type : {0u, 1u, 5u, 8u}) {
            for (int time = 0; time < 4; ++time) {
                for (int bits = 0; bits < 64; ++bits) {
                    Both<ToolScene>(ctx,
                                    "mode " + N(int32_t(mode)) + " type " + N(int32_t(type)) + " time " + N(time) + " " + N(bits),
                                    [&](ToolScene &s) {
                                        s.TakeUp(0);
                                        s.t->mMode = mode;
                                        s.t->mLotId = kOtherLot;
                                        s.panelMode = (bits & 1) != 0 ? 1 : 0;
                                        if ((bits & 2) != 0) s.residents[kLot] = &s.resident;
                                        s.resident.home = kHome;
                                        s.resident.business = (bits & 4) != 0 ? 0 : kHome;
                                        s.lot.type = type;
                                        s.lot.owner = (bits & 8) != 0 ? 61 : 0;
                                        s.owner = &s.played;
                                        if ((bits & 16) != 0) s.lot.rented.push_back(kFlat1);
                                        s.lot.isClosed = (bits & 32) != 0;
                                        s.watchRuns = time != 0;
                                        s.watchTime = time == 1 ? 0 : time == 2 ? 250 : 251;
                                        click(s);
                                    });
                }
            }
        }
    }
    // Somebody's lot clicked twice: they are at home or not, or the neighbourhood has no such lot (0x688740).
    for (const int32_t business : {0, kHome - 1, kHome, kHome + 1}) {
        for (const bool isKnown : {true, false}) {
            Both<ToolScene>(ctx, "business at " + N(business) + " known " + N(isKnown), [&](ToolScene &s) {
                s.TakeUp(0);
                s.residents[kLot] = &s.resident;
                s.resident.home = kHome;
                s.resident.business = business;
                if (!isKnown) s.lotsById.erase(kLot);
                s.watchRuns = true;
                s.watchTime = 10;
                click(s);
                Expect(s, Logged("post 0x2bea2063") == (!isKnown || business == kHome), "whether it is entered");
            });
        }
    }
    // Nobody's lot clicked twice, with the control panel and without: without it nobody looks for tenants (0x6885f4).
    for (const uint32_t mode : {1u, 2u, 3u}) {
        for (const uint32_t type : {0u, 1u, 5u, 8u}) {
            for (int bits = 0; bits < 16; ++bits) {
                const bool hasPanel = (bits & 1) != 0, isRented = (bits & 2) != 0, isOwned = (bits & 4) != 0;
                Both<ToolScene>(ctx, "nobody's, mode " + N(int32_t(mode)) + " type " + N(int32_t(type)) + " " + N(bits),
                                [&](ToolScene &s) {
                                    s.TakeUp(0);
                                    s.t->mMode = mode;
                                    s.hasPanel = hasPanel;
                                    s.panelMode = 1;
                                    s.lot.type = type;
                                    if (isRented) s.lot.rented.push_back(kFlat1);
                                    s.lot.owner = isOwned ? 61 : 0;
                                    s.owner = &s.played;
                                    s.lot.isClosed = (bits & 8) != 0;
                                    s.watchRuns = true;
                                    s.watchTime = 10;
                                    click(s);
                                    if (mode != Tool::kMoveIn) return;
                                    const bool hasTenants = type == 8 && isRented;
                                    Expect(s, Logged("post 0x2bea2063") == (!isOwned && !(hasPanel && hasTenants)),
                                           "whether it is entered");
                                });
            }
        }
    }
    fuzz::RequireOccurred(ctx, "a lot entered", entered);
    fuzz::RequireOccurred(ctx, "a first click", waiting);
    fuzz::RequireOccurred(ctx, "a lot's dialog", shown);

    // The explanations of an empty lot.
    for (const bool isVacationSpot : {false, true}) {
        for (const uint32_t type : kLotTypes) {
            Both<ToolScene>(ctx, "empty, type " + N(int32_t(type)) + " vacation " + N(isVacationSpot), [&](ToolScene &s) {
                s.TakeUp(0);
                s.lot.type = type;
                s.isVacationSpot = isVacationSpot;
                click(s);
                Expect(s, Logged("ShowDialog"), "something is said");
            });
        }
    }

    // With one: it moves in, or the player is told why not.
    SetTexts(1);
    for (const int32_t answer : {0, 1, 9, 11, 12}) {
        for (int bits = 0; bits < 64; ++bits) {
            Both<ToolScene>(ctx, "building answers " + N(answer) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp();
                s.panelMode = 1;
                s.lot.type = (bits & 1) != 0 ? 8 : 0;
                s.membersAnswer = answer;
                s.refusal = (bits & 2) != 0 ? 3 : 0;
                s.watchRuns = (bits & 4) != 0;
                s.choiceAnswer = (bits & 8) != 0 ? Choice::kMerge : Choice::kMoveIn;
                if ((bits & 16) != 0) s.t->mLotInfo = nullptr;
                s.movesMeanwhile = (bits & 32) != 0;
                click(s);
            });
        }
    }
    SetTexts(2);
    for (int time = 0; time < 3; ++time) {
        Both<ToolScene>(ctx, "joins, time " + N(time), [&](ToolScene &s) {
            s.TakeUp();
            s.residents[kLot] = &s.resident;
            s.watchRuns = time != 0;
            s.watchTime = time == 1 ? 10 : 1000;
            click(s);
        });
    }
    SetTexts(0);
    // Beside the lots.
    for (const uint32_t family : {0u, kFamilyInHand}) {
        for (const bool hasLotInfo : {true, false}) {
            Both<ToolScene>(ctx, "no lot, family " + N(int32_t(family)) + " " + N(hasLotInfo), [&](ToolScene &s) {
                s.TakeUp(family);
                s.lotUnderMouse = 0;
                if (!hasLotInfo) s.t->mLotInfo = nullptr;
                click(s);
            });
        }
    }
    for (const bool hasLotInfo : {true, false}) {
        Both<ToolScene>(ctx, "a slow second click " + N(hasLotInfo), [&](ToolScene &s) {
            s.TakeUp(0);
            s.panelMode = 1;
            s.watchRuns = true;
            s.watchTime = 5000;
            if (!hasLotInfo) s.t->mLotInfo = nullptr;
            click(s);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_Tick, 0x68956e)
{
    ToolStands stands(ctx);
    uint32_t shown = 0;
    for (const uint32_t time : {0u, 249u, 250u, 251u, 0x80000000u}) {
        for (int bits = 0; bits < 32; ++bits) {
            Both<ToolScene>(ctx, "time " + N(int32_t(time)) + " " + N(bits), [&](ToolScene &s) {
                s.TakeUp((bits & 16) != 0 ? kFamilyInHand : 0);
                s.watchRuns = (bits & 1) == 0;
                s.watchTime = time;
                if ((bits & 2) != 0) s.t->mLotId = 0;
                if ((bits & 4) != 0) s.t->mLotInfo = nullptr;
                if ((bits & 8) != 0) s.lotInfoAnswer = 0;
                s.CallVoid("tick", kTick);
                if (s.side == 0) shown += Logged("RemoveLotHighlight");
            });
        }
    }
    fuzz::RequireOccurred(ctx, "a lot's dialog", shown);
}

// ---- What the player sees -------------------------------------------------------------------------------------------

DIFF_TEST(NeighborhoodMoveIn_SetHoveredLot, 0x68968b)
{
    ToolStands stands(ctx);
    for (const int32_t from : {0, kLot, kOtherLot}) {
        for (const int32_t to : {0, kLot, kOtherLot, 1000}) {
            for (const int32_t refusal : {0, 3}) {
                Both<ToolScene>(ctx, N(from) + " to " + N(to) + " refusal " + N(refusal), [&](ToolScene &s) {
                    s.TakeUp();
                    s.t->mLotId = from;
                    s.refusal = refusal;
                    s.CallVoid("hover", kSetHoveredLot, to);
                });
            }
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_GetHighlightStyle, 0x687521)
{
    ToolStands stands(ctx);
    for (const uint32_t type : kLotTypes) {
        for (const int32_t lot : {kLot, 0, 1000}) {
            for (const int32_t refusal : {0, 3}) {
                Both<ToolScene>(ctx, "type " + N(int32_t(type)) + " lot " + N(lot) + " refusal " + N(refusal), [&](ToolScene &s) {
                    s.TakeUp();
                    s.lot.type = type;
                    s.refusal = refusal;
                    cRZString style("the style before, a longer text");
                    s.CallBool("style", kGetHighlightStyle, lot, &style);
                    Log(std::string("'") + style.ToChar() + "'");
                });
            }
        }
    }
}

DIFF_TEST(NeighborhoodMoveIn_PlaceCallout, 0x689a39)
{
    ToolStands stands(ctx);
    for (int bits = 0; bits < 16; ++bits) {
        Both<ToolScene>(ctx, "place " + N(bits), [&](ToolScene &s) {
            s.TakeUp();
            if ((bits & 1) != 0) s.t->mLotId = 0;
            s.calloutWindow.shown.isShown = (bits & 2) != 0;
            if ((bits & 4) != 0) s.t->mCallout = nullptr;
            if ((bits & 8) != 0) s.LoseWindowManager();
            s.CallVoid("place", kPlaceCallout);
        });
    }
    for (const uint32_t seed : fuzz::Seeds(40)) {
        std::mt19937 rng(seed);
        const auto tile = [&] { return int32_t(rng() % 256) - 20; };
        const int32_t bounds[4] = {tile(), tile(), tile(), tile()};
        Both<ToolScene>(ctx, "seed " + N(int32_t(seed)), [&](ToolScene &s) {
            s.TakeUp();
            std::memcpy(s.lot.bounds, bounds, sizeof bounds);
            s.CallVoid("place", kPlaceCallout);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_MoveFamilyPicture, 0x688b0d)
{
    ToolStands stands(ctx);
    for (int bits = 0; bits < 8; ++bits) {
        Both<ToolScene>(ctx, "picture " + N(bits), [&](ToolScene &s) {
            s.TakeUp();
            s.pictureWindow.area = {5, 6, 69, 54};
            s.pictureWindow.shown.isShown = (bits & 1) != 0;
            if ((bits & 2) != 0) s.t->mFamilyPicture = nullptr;
            if ((bits & 4) != 0) s.LoseWindowManager();
            s.CallVoid("move", kMoveFamilyPicture, kPoint);
        });
    }
}

DIFF_TEST(NeighborhoodMoveIn_HidePopups, 0x688aba)
{
    ToolStands stands(ctx);
    for (int bits = 0; bits < 4; ++bits) {
        Both<ToolScene>(ctx, "hide " + N(bits), [&](ToolScene &s) {
            s.TakeUp();
            s.calloutWindow.shown.isShown = (bits & 1) != 0;
            s.pictureWindow.shown.isShown = true;
            if ((bits & 2) != 0) s.t->mFamilyPicture = nullptr;
            s.CallVoid("hide", kHidePopups);
        });
    }
}

// Of the base (src/ts/cTSNHoodUserToolBase.h; its other tests: tests/ts_nhood_user_tool_base.cpp).
DIFF_TEST(NHoodUserToolBase_HandleLotDragFlag, 0x79ab67)
{
    NhoodStands stands; // without the stand-in for the function itself
    for (const uint32_t dragging : {0u, 1u, 0x100u, 0xffu}) {
        for (const bool wasStarted : {false, true}) {
            Both<ToolScene>(ctx, "dragging " + Hex(dragging) + " " + N(wasStarted), [&](ToolScene &s) {
                s.t->mLotDragStarted = wasStarted;
                s.CallVoid("drag", kHandleLotDragFlag, dragging);
            });
        }
    }
}

} // namespace move_in_test
