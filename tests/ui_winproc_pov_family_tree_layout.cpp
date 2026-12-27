// Differential tests for who is in the tree of cTSWinProcPOVFamilyTree, its layout and its lines
// (docs/subsystems/ui-game.md, "The family tree as one Sim sees it"): drawn neighbourhoods are shown, one Sim after the
// other, and each helper is called on them. See ui_winproc_pov_family_tree.cpp for how a scenario runs.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5d390b (AddPerson) leaves mArea of a new Person unset (0x5d3972 to 0x5d398a set the rest); compared once the Sim
//     has a window.
//   - 0x5d3e20 (ConnectPeople) without a portrait, the canvas or a corner's picture answers what is on the original's
//     stack (0x5d4490). The windows it makes are compared, the answer is not, and no whole tree is laid out without those
//     pictures. Layout (0x5d5059) without the pictures over a half sibling reads through null (0x5d5412); ours leaves
//     them out.
//   - 0x5d4cac (CollectChildren) reads the ties of its second Sim without asking whether there are any (0x5d4e0c). No
//     drawn spouse is without a record.
//   - 0x5d3cd0 (ConnectVertically) with two areas beside each other, so that neither is above, calls itself with the two
//     swapped (0x5d3d2f) until the stack ends. The tree's areas are one under the other; the test's are too, or they overlap.
#include "ui_winproc_pov_family_tree_fx.h"

#include <functional>

using namespace povtree;

namespace {

constexpr uint32_t kCollectPeople = 0x5d37e0, kAddSiblings = 0x5d3854, kAddPerson = 0x5d390b, kAddSpouse = 0x5d3a14,
                   kAreSpouses = 0x5d3a94, kConnectHorizontally = 0x5d3b74, kConnectVertically = 0x5d3cd0,
                   kConnectPeople = 0x5d3e20, kCreateCornerImage = 0x5d45f3, kCreatePersonWindow = 0x5d46f8,
                   kCreateLineImage = 0x5d4802, kPlaceCouple = 0x5d4af9, kCollectChildren = 0x5d4cac,
                   kGetParents = 0x5d4ee4, kFindPerson = 0x5d4f80, kLayout = 0x5d5059, kPlaceDescendants = 0x5d5884,
                   kPlaceAncestors = 0x5d5b4a, kShowPerson = 0x5d5d65, kBuild = 0x5d5e8a;

// What came up in the drawn trees.
struct Seen {
    int spouses = 0, siblings = 0, marks = 0, halfSiblings = 0, scrolling = 0;
    void Count(const Pov &tree)
    {
        if (!tree.mSpouses.empty()) ++spouses;
        if (!tree.mSiblings.empty()) ++siblings;
        for (const std::string &line : gLog) {
            if (line.find(".mark.SetFlag(0x1,1)") != std::string::npos) ++marks;
            if (line.find("0xab202070") != std::string::npos) ++halfSiblings;
            if (line == "horizontal.win.SetFlag(0x2,1)") ++scrolling;
        }
    }
    void Require(difftest::Context &ctx) const
    {
        fuzz::RequireOccurred(ctx, "a tree with a spouse", spouses, 10);
        fuzz::RequireOccurred(ctx, "a tree with siblings", siblings, 10);
        fuzz::RequireOccurred(ctx, "a Sim with more relatives", marks, 10);
        fuzz::RequireOccurred(ctx, "a half sibling", halfSiblings, 10);
        fuzz::RequireOccurred(ctx, "a tree too wide for its window", scrolling, 10);
    }
};

// An empty canvas and nobody placed, for the steps of the layout.
void Empty(Subject<Pov> &tree)
{
    CallSlot<bool>(tree->mCanvas.Get(), 23);
    for (auto &[id, person] : tree->mPeople) person.mWindow = nullptr;
}

} // namespace

DIFF_TEST(TSWinProcPOVFamilyTree_Build, 0x5d5e8a) // and 0x5d5d65, 0x5d5059, 0x5d5b4a, 0x5d5884, 0x5d4af9
{
    PovStands stands;
    Seen seen;
    for (uint32_t seed : fuzz::Seeds(220)) {
        Draw draw(seed);
        const DrawnFamily family(draw, 1 + static_cast<int32_t>(seed % 18));
        const uint32_t looks = draw.engine();
        const bool noLines = seed % 13 == 5;
        const std::vector<uint32_t> known = family.PersonDataIds();
        CompareTree(
            ctx, "family " + N(static_cast<int32_t>(seed)), "InsertChild",
            [&](PovWorld &world) {
                family.AddTo(world);
                Draw own(looks);
                Vary(own, world);
                if (noLines) world.missingImages = {Pov::kVerticalLine, Pov::kLineAbove, Pov::kLineBelow};
            },
            [&](Subject<Pov> &tree, PovWorld &world) {
                Draw own(looks + 1);
                OpenTree(tree, world, known.front());
                LogTree(tree.get(), world);
                for (int round = 0; round < 3; ++round) {
                    Log("shown " + N(Member<bool>(ctx, tree.route, kShowPerson, tree.get(), own.Of(known))));
                    LogTree(tree.get(), world);
                }
                if (tree.route == Route::kOriginal) seen.Count(*tree.get());
                Member<void>(ctx, tree.route, kBuild, tree.get()); // the same people again
                LogTree(tree.get(), world);
                Log("nobody shown " + N(Member<bool>(ctx, tree.route, kShowPerson, tree.get(), 0x7777u)));
                LogTree(tree.get(), world);
            });
    }
    seen.Require(ctx);
}

DIFF_TEST(TSWinProcPOVFamilyTree_People, 0x5d390b) // and 0x5d37e0, 0x5d3a14, 0x5d3854, 0x5d4f80, 0x5d3a94, 0x5d4ee4, 0x5d4cac
{
    PovStands stands;
    int spouses = 0, parents = 0, shared = 0, unshared = 0;
    for (uint32_t seed : fuzz::Seeds(120, 1000)) {
        Draw draw(seed);
        const DrawnFamily family(draw, 2 + static_cast<int32_t>(seed % 12));
        const uint32_t choices = draw.engine();
        const int missing = seed % 20 == 3 ? 1 : seed % 20 == 7 ? 2 : 0;
        std::vector<uint32_t> ids = family.PersonDataIds();
        for (uint16_t id : family.gone) ids.push_back(PersonDataId(id));
        ids.push_back(0x7777);
        ids.push_back(0);
        const auto hasRecord = [&family](uint32_t id) {
            return std::find(family.withoutTies.begin(), family.withoutTies.end(), id - PersonDataId(0)) ==
                   family.withoutTies.end();
        };
        CompareTree(ctx, "people " + N(static_cast<int32_t>(seed)), "people", [&](PovWorld &world) { family.AddTo(world); },
                    [&](Subject<Pov> &tree, PovWorld &world) {
                        Pov *const object = tree.get();
                        Draw own(choices);
                        object->mPersonDataId = own.Of(ids);
                        object->mSiblings = {1, 2};
                        object->mSpouses = {3};
                        Member<void>(ctx, tree.route, kCollectPeople, object);
                        Log("people");
                        LogPeople(object);
                        for (int round = 0; round < 40; ++round) {
                            const uint32_t id = own.Of(ids), other = own.Of(ids);
                            Pov::IdVector list = {5};
                            Pov::IdVector *const out = own.OneIn(4) ? nullptr : &list;
                            const bool flag = own.OneIn(2);
                            if (round == 30) {
                                if (missing == 1) world.neighborsObj = nullptr;
                                if (missing == 2) world.haveTies = false;
                            }
                            switch (own.In(0, 6)) {
                            case 0:
                                Log("person " + N(Member<bool>(ctx, tree.route, kAddPerson, object, id, out)) + IdsText(list));
                                break;
                            case 1:
                                Log("spouse " + N(Member<bool>(ctx, tree.route, kAddSpouse, object, id, out)) + IdsText(list));
                                break;
                            case 2:
                                Log("siblings " + N(Member<bool>(ctx, tree.route, kAddSiblings, object, id, out)) +
                                    IdsText(list));
                                break;
                            case 3: {
                                const auto *const person = Member<Pov::Person *>(ctx, tree.route, kFindPerson, object, id);
                                Log("found " + (person ? X(person->mId) : std::string("nobody")));
                                break;
                            }
                            case 4: {
                                const bool married = Member<bool>(ctx, tree.route, kAreSpouses, object, id, other);
                                Log("married " + N(married));
                                for (uint32_t partner : ids) {
                                    if (!Member<bool>(ctx, tree.route, kAreSpouses, object, id, partner)) continue;
                                    Log("married to " + X(partner));
                                    ++spouses;
                                }
                                break;
                            }
                            case 5: {
                                uint32_t mother = 0x111, father = 0x222;
                                const bool any = Member<bool>(ctx, tree.route, kGetParents, object, id, &mother, &father);
                                Log("parents " + N(any) + " " + X(mother) + " " + X(father));
                                if (any) ++parents;
                                break;
                            }
                            default: {
                                if (!hasRecord(other)) break;
                                const bool any =
                                    Member<bool>(ctx, tree.route, kCollectChildren, object, id, other, &list, Junk(flag));
                                Log("children " + N(any) + IdsText(list));
                                if (any && other) ++(flag ? unshared : shared);
                            }
                            }
                            LogPeople(object);
                        }
                        world.cells.Set(0x10cc288, nullptr); // no globals: everyone stays
                        Member<void>(ctx, tree.route, kCollectPeople, object);
                        LogPeople(object);
                        world.cells.Set(0x10cc288, &world.globals);
                    });
    }
    fuzz::RequireOccurred(ctx, "a couple", spouses, 10);
    fuzz::RequireOccurred(ctx, "a Sim with parents", parents, 10);
    fuzz::RequireOccurred(ctx, "shared children", shared, 10);
    fuzz::RequireOccurred(ctx, "children who are not shared", unshared, 10);
}

// The layout's steps one at a time, on an empty canvas.
DIFF_TEST(TSWinProcPOVFamilyTree_LayoutSteps, 0x5d4af9) // and 0x5d5b4a, 0x5d5884, 0x5d5059, 0x5d46f8
{
    PovStands stands;
    for (uint32_t seed : fuzz::Seeds(120, 2000)) {
        Draw draw(seed);
        const DrawnFamily family(draw, 3 + static_cast<int32_t>(seed % 14));
        const uint32_t choices = draw.engine();
        const std::vector<uint32_t> known = family.PersonDataIds();
        CompareTree(
            ctx, "steps " + N(static_cast<int32_t>(seed)), "placed",
            [&](PovWorld &world) {
                family.AddTo(world);
                Draw own(choices);
                Vary(own, world);
            },
            [&](Subject<Pov> &tree, PovWorld &world) {
                OpenTree(tree, world, known.front());
                Pov *const object = tree.get();
                Draw own(choices + 1);
                for (int round = 0; round < 8; ++round) {
                    Empty(tree);
                    const uint32_t id = own.Of(known);
                    const int32_t x = own.In(-90, 90), y = own.In(-90, 90);
                    switch (own.In(0, 3)) {
                    case 0: {
                        const uint32_t second = own.OneIn(3) ? 0 : own.Of(known);
                        const uint32_t first = own.OneIn(4) ? 0 : id;
                        for (int again = 0; again < 2; ++again) {
                            const bool centerFirst = own.OneIn(2), centerSecond = own.OneIn(2);
                            Log("couple placed " + RectText(Area(ctx, tree.route, kPlaceCouple, object, x, y, first, second,
                                                                 Junk(centerFirst), Junk(centerSecond))));
                        }
                        break;
                    }
                    case 1:
                        Log("ancestors placed " + RectText(Area(ctx, tree.route, kPlaceAncestors, object, x, y, id,
                                                                static_cast<uint32_t>(own.In(1, 3)))));
                        break;
                    case 2: {
                        // The parents have their places first.
                        uint32_t other = 0;
                        for (uint32_t partner : known) {
                            if (Member<bool>(ctx, tree.route, kAreSpouses, object, id, partner)) other = partner;
                        }
                        const cGZRect couple =
                            Area(ctx, tree.route, kPlaceCouple, object, x, y, id, other, Junk(true), Junk(true));
                        const bool toRight = own.OneIn(2), notShared = own.OneIn(2);
                        const auto generations = static_cast<uint32_t>(own.In(0, 3));
                        Log("descendants placed " +
                            RectText(Area(ctx, tree.route, kPlaceDescendants, object, couple.left, couple.bottom, id, other,
                                          generations, Junk(toRight), Junk(notShared))));
                        break;
                    }
                    default:
                        object->mPersonDataId = id;
                        Member<void>(ctx, tree.route, kCollectPeople, object);
                        Member<void>(ctx, tree.route, kLayout, object, x, y);
                    }
                    LogPeople(object);
                    Log(world.dialog.State());
                }
            });
    }
}

DIFF_TEST(TSWinProcPOVFamilyTree_ConnectPeople, 0x5d3e20) // and 0x5d3b74, 0x5d3cd0
{
    PovStands stands;
    int lines = 0;
    for (uint32_t seed : fuzz::Seeds(150, 3000)) {
        CompareTree(
            ctx, "connect " + N(static_cast<int32_t>(seed)), "connected",
            [&](PovWorld &world) {
                SmallNeighborhood(world);
                Draw own(seed);
                Vary(own, world);
            },
            [&](Subject<Pov> &tree, PovWorld &world) {
                OpenTree(tree, world, PersonDataId(13));
                Pov *const object = tree.get();
                Draw own(seed + 1);
                Pov::Person &a = object->mPeople.at(PersonDataId(13));
                Pov::Person &b = object->mPeople.at(PersonDataId(14));
                for (int round = 0; round < 10; ++round) {
                    Empty(tree);
                    const int32_t x = own.In(-90, 90), y = own.In(-90, 90);
                    const int32_t row = own.In(-1, 1) * (world.personHeight + own.In(0, 60));
                    const int32_t column = own.OneIn(4) ? 0 : own.In(-300, 300);
                    a.mWindow = Member<ifaces::cIGZWin *>(ctx, tree.route, kCreatePersonWindow, object, &a, x, y);
                    b.mWindow =
                        Member<ifaces::cIGZWin *>(ctx, tree.route, kCreatePersonWindow, object, &b, x + column, y + row);
                    if (own.OneIn(10)) {
                        world.missingImages = {own.Of(std::vector<uint32_t>{Pov::kVerticalLine, Pov::kLineAbove,
                                                                            Pov::kLineBelow})};
                    }
                    // The answer shows only that the corners were made; whether they are depends on the pictures alone.
                    const bool noCorner = own.OneIn(10);
                    if (noCorner) {
                        world.missingImages = {own.Of(std::vector<uint32_t>{Pov::kUpperToLeft, Pov::kUpperToRight,
                                                                            Pov::kLowerToLeft, Pov::kLowerToRight})};
                    }
                    const bool above = own.OneIn(2), centerA = own.OneIn(2), centerB = own.OneIn(2);
                    const cGZRect area = Area(ctx, tree.route, kConnectPeople, object, &a, &b, Junk(above), Junk(centerA),
                                              Junk(centerB));
                    if (!noCorner) {
                        Log("connected " + RectText(area));
                        if (area.right != area.left) ++lines;
                    }
                    Log(world.dialog.State());
                    world.missingImages.clear();
                }
                // Without a portrait, or without the canvas: nothing is drawn.
                a.mWindow = nullptr;
                Area(ctx, tree.route, kConnectPeople, object, &a, &b, Junk(true), Junk(true), Junk(true));
                Area(ctx, tree.route, kConnectPeople, object, &b, &a, Junk(true), Junk(true), Junk(true));
                a.mWindow = world.Make<Pane>("noCanvas", 1u).As<ifaces::cIGZWin>();
                object->mCanvas = nullptr;
                Area(ctx, tree.route, kConnectPeople, object, &a, &b, Junk(true), Junk(true), Junk(true));
                const cGZRect left{0, 0, 10, 10}, right{30, 0, 40, 10}, below{0, 30, 10, 40};
                Log("connected " + RectText(Area(ctx, tree.route, kConnectHorizontally, object, &left, &right, Junk(true))));
                Log("connected " + RectText(Area(ctx, tree.route, kConnectVertically, object, &left, &below)));
                a.mWindow = nullptr;
            });
    }
    fuzz::RequireOccurred(ctx, "a line", lines, 100);
}

DIFF_TEST(TSWinProcPOVFamilyTree_Lines, 0x5d3b74) // and 0x5d3cd0
{
    PovStands stands;
    int lines = 0;
    for (uint32_t seed : fuzz::Seeds(150, 4000)) {
        CompareTree(
            ctx, "lines " + N(static_cast<int32_t>(seed)), "line",
            [&](PovWorld &world) {
                SmallNeighborhood(world);
                world.lineThickness = 1 + static_cast<int32_t>(seed % 9);
            },
            [&](Subject<Pov> &tree, PovWorld &world) {
                OpenTree(tree, world, PersonDataId(17));
                Empty(tree);
                Draw own(seed);
                for (int round = 0; round < 12; ++round) {
                    const auto area = [&own](int32_t reach) {
                        const int32_t x = own.In(-reach, reach), y = own.In(-reach, reach);
                        return cGZRect{x, y, x + own.In(0, 40), y + own.In(0, 40)};
                    };
                    const cGZRect a = area(60), b = own.OneIn(6) ? a : area(60);
                    const bool above = own.OneIn(2);
                    if (own.OneIn(12)) world.missingImages = {Pov::kVerticalLine, Pov::kLineAbove, Pov::kLineBelow};
                    const cGZRect across = Area(ctx, tree.route, kConnectHorizontally, tree.get(), &a, &b, Junk(above));
                    Log("line " + RectText(across));
                    if (across.right != across.left) ++lines;
                    // Neither above the other, and no overlap: not run (the header).
                    const bool isBeside = a.top < b.bottom && b.top < a.bottom && !family_tree::Overlap(a, b);
                    if (!isBeside) {
                        const cGZRect down = Area(ctx, tree.route, kConnectVertically, tree.get(), &a, &b);
                        Log("line " + RectText(down));
                        if (down.bottom != down.top) ++lines;
                    }
                    world.missingImages.clear();
                }
                Log(world.dialog.State());
            });
    }
    fuzz::RequireOccurred(ctx, "a line", lines, 100);
}

// Without the picture for a half sibling's line the original crashes (see above). Ours leaves the line out, and everyone
// has the same place.
DIFF_TEST(TSWinProcPOVFamilyTree_NoHalfSiblingPicture, 0x5d5059)
{
    PovStands stands;
    int linesLeftOut = 0;
    for (uint32_t seed : fuzz::Seeds(40, 5000)) {
        std::vector<std::string> people[2];
        std::string windows[2];
        for (const bool havePicture : {false, true}) {
            Draw draw(seed);
            const DrawnFamily family(draw, 4 + static_cast<int32_t>(seed % 12));
            PovWorld world(ctx);
            family.AddTo(world);
            if (!havePicture) world.missingImages = {Pov::kHalfSiblingEnd};
            Subject<Pov> tree(ctx, Route::kOurs);
            OpenTree(tree, world, family.PersonDataIds().front());
            for (uint32_t id : family.PersonDataIds()) {
                Empty(tree);
                tree->mPersonDataId = id;
                Member<void>(ctx, tree.route, kCollectPeople, tree.get());
                Member<void>(ctx, tree.route, kLayout, tree.get(), 0, 0);
                gLog.clear();
                LogPeople(tree.get());
                people[havePicture].insert(people[havePicture].end(), gLog.begin(), gLog.end());
                windows[havePicture] += world.dialog.State();
            }
            world.treeWindow.Clear();
        }
        ++ctx.cases;
        SameLogs(ctx, "without the picture " + N(static_cast<int32_t>(seed)), people[true], people[false]);
        if (windows[true] != windows[false]) ++linesLeftOut;
    }
    fuzz::RequireOccurred(ctx, "a half sibling's line left out", linesLeftOut, 10);
}

DIFF_TEST(TSWinProcPOVFamilyTree_Images, 0x5d45f3) // and 0x5d4802
{
    PovStands stands;
    for (int way = 0; way < 4; ++way) {
        CompareTree(
            ctx, "images " + N(way), "image", [&](PovWorld &world) {
                world.haveBitmapClass = way != 1;
                if (way == 2) world.missingImages = {Pov::kLineAbove, Pov::kLowerToLeft};
            },
            [&](Subject<Pov> &tree, PovWorld &) {
                for (uint32_t image : {Pov::kLineAbove, Pov::kLowerToLeft, Pov::kHalfSiblingEnd}) {
                    for (uint32_t rva : {kCreateCornerImage, kCreateLineImage}) {
                        for (uint32_t iid : {cIGZWinBitmap::kIID, 0x999u}) {
                            void *out = nullptr;
                            const bool made = Member<bool>(ctx, tree.route, rva, tree.get(), iid, &out, image);
                            Log("image " + N(made) + " " + NameOf(U(out)));
                            if (!out) continue;
                            Log(static_cast<PaneBitmap *>(out)->window.State());
                            CallSlot<uint32_t>(out, 2);
                        }
                    }
                }
            });
    }
}
