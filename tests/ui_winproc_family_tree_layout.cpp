// Differential tests for the ties, the layout and the lines of cTSWinProcFamilyTree (docs/subsystems/ui-game.md):
// drawn families are shown, laid out, changed and laid out again, and each helper is called on them. See
// ui_winproc_family_tree.cpp for how a scenario runs.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - The families keep the caller's side of the bargain, as the neighbourhood's own data does: whoever a Sim is tied to
//     is in the tree and has the Sim in their ties, and nobody is their own ancestor, a child's spouse counted. The
//     original follows ties without asking. For a Sim who is not there it reads through null: the ties of a spouse at
//     0x5ce1fc (CollectDescendants 0x5ce1a2, which CompactFamilyLeft 0x5ce410 calls at 0x5ce441), of the Sim itself at
//     0x5ce46c (0x5ce410), of a descendant at 0x5ce759 and the window of a spouse at 0x5ce6f5 (CompactLeft 0x5ce6cf),
//     the window of a sibling at 0x5d09f7 (ConnectSiblings 0x5d08f2) and of a spouse at 0x5d084a (ConnectCouples
//     0x5d074d), the area of a child at 0x5d05dd (ConnectParents 0x5d04d7). For a Sim who is their own ancestor
//     GetSubtreeArea (0x5cfae0) calls itself at 0x5cfb88, and CollectDescendants at 0x5ce302, without end. Rebuild
//     (0x5d2023) runs all of these functions. PlacePerson (0x5d1357) and PlaceSpouse (0x5cdf81) ask whether the Sim is
//     there (0x5d138b, 0x5cdfca), but their tests lay the family out with Rebuild first.
//   - 0x5ce9f0 (ConnectAreas) with a line over two areas that crosses an earlier line never ends in the original: the
//     loop at 0x5cef77 moves the areas' bottoms, which such a line does not depend on. Families whose sibling lines
//     cross are found by ours and left out; ours ends for them (TSWinProcFamilyTree_CrossingLines).
//   - 0x5ce9f0 between two heights without a corner's picture answers what is on the original's stack (0x5ceccb). The
//     windows it makes are compared, the answer is not, and no whole tree is laid out without those pictures.
//   - 0x5ce6cf (CompactLeft) reads through null for a descendant without a window (0x5ce7c9). Rebuild (0x5d2023) comes to
//     that when a Sim placed as a spouse has a child who is not the other's, and comes up among someone's descendants or
//     siblings: families where that can be are laid out by ours alone, which has to find everyone a place. Families with
//     stepchildren whose parents have no parents or siblings there are compared.
//   - 0x5cf2b0 (ConnectVertically) with two areas beside each other, so that neither is above, calls itself with the two
//     swapped until the stack ends (the test at 0x5cf2fd that swaps them asks for the bottom of the first only). Its
//     callers have one area under the other; the test's areas have too, or they overlap.
//   - 0x5ce0d5 (GetTieBetween) writes the tie when it answers false as well (0x5ce136); compared when it answers true,
//     which is when its one caller (0x5d15f2) reads it.
//   - 0x5d0d4a (PickNext) without a known Sim on the list reads its answer through null (0x5d0ef6); not run.
#include "ui_winproc_family_tree_fx.h"

#include <functional>
#include <optional>

using namespace famtree;

namespace {

constexpr uint32_t kFindPerson = 0x5d0fb3, kFindTied = 0x5d0f72, kGetSpouseId = 0x5d0fe0, kCountChildren = 0x5d1086,
                   kRemoveAllTies = 0x5d1ec8, kGetTieBetween = 0x5ce0d5, kCreatePersonWindow = 0x5cf62b,
                   kPickNext = 0x5d0d4a, kHasPlacedRelative = 0x5d0be7, kPlacePerson = 0x5d1357, kPlaceSpouse = 0x5cdf81,
                   kPlaceRow = 0x5d1492, kCollectDescendants = 0x5ce1a2, kGetSubtreeArea = 0x5cfae0,
                   kCompactLeft = 0x5ce6cf, kCompactFamilyLeft = 0x5ce410, kConnectSiblings = 0x5d08f2,
                   kConnectCouples = 0x5d074d, kConnectParents = 0x5d04d7, kConnectAreas = 0x5ce9f0,
                   kConnectHorizontally = 0x5cf135, kConnectVertically = 0x5cf2b0;

struct Draw {
    std::mt19937 engine;
    explicit Draw(uint32_t seed) : engine(seed) {}
    int32_t In(int32_t low, int32_t high)
    {
        return low + static_cast<int32_t>(engine() % static_cast<uint32_t>(high - low + 1));
    }
    bool OneIn(int32_t n) { return In(1, n) == 1; }
    template <class T> const T &Of(const std::vector<T> &list) { return list[engine() % list.size()]; }
};

// A drawn family: who is there, and the ties, each both ways.
struct DrawnFamily {
    struct Member {
        uint16_t id;
        int16_t age;
        uint32_t species;
        uint16_t mother = 0, father = 0, spouse = 0;
    };
    struct Tie {
        uint16_t a;
        FamilyTieType aHasB;
        uint16_t b;
        FamilyTieType bHasA;
    };
    std::vector<Member> members;
    std::vector<Tie> ties;
    std::vector<uint32_t> ids;

    DrawnFamily(Draw &draw, int32_t count)
    {
        static const std::vector<int16_t> kAges = {0, 1, 2, 3, 15, 16, 18, 19, 40, 50, 51, 80};
        std::set<uint16_t> used;
        for (int32_t i = 0; i < count; ++i) {
            uint16_t id;
            do id = static_cast<uint16_t>(draw.OneIn(9) ? draw.In(0x8000, 0xfffe) : draw.In(1, 400));
            while (!used.insert(id).second);
            members.push_back({id, draw.Of(kAges), draw.OneIn(6) ? 2u << draw.In(0, 2) : 1u});
            ids.push_back(id);
        }
        // Couples first, then children to those before them, so that nobody is their own ancestor.
        for (size_t i = 1; i < members.size(); ++i) {
            Member &m = members[i];
            if (draw.OneIn(3)) {
                Member &other = members[static_cast<size_t>(draw.In(0, static_cast<int32_t>(i) - 1))];
                if (!other.spouse && !m.spouse) {
                    other.spouse = m.id, m.spouse = other.id;
                    ties.push_back({m.id, kFamilyTieSpouse, other.id, kFamilyTieSpouse});
                }
            }
        }
        for (size_t i = 1; i < members.size(); ++i) {
            Member &m = members[i];
            if (draw.OneIn(3)) continue;
            const Member &parent = members[static_cast<size_t>(draw.In(0, static_cast<int32_t>(i) - 1))];
            if (parent.id == m.spouse) continue;
            const bool isMother = draw.OneIn(2);
            const uint16_t other = draw.OneIn(12) || parent.spouse == m.id ? 0 : parent.spouse;
            (isMother ? m.mother : m.father) = parent.id;
            (isMother ? m.father : m.mother) = other;
            if (IsOwnAncestor(m.id, m.id, 0) || (m.spouse && IsOwnAncestor(m.spouse, m.spouse, 0))) m.mother = m.father = 0;
        }
        for (const Member &m : members) {
            if (m.mother) ties.push_back({m.id, kFamilyTieMother, m.mother, kFamilyTieChild});
            if (m.father) ties.push_back({m.id, kFamilyTieFather, m.father, kFamilyTieChild});
        }
        for (size_t i = 0; i < members.size(); ++i) {
            for (size_t k = 0; k < i; ++k) {
                const Member &a = members[i], &b = members[k];
                const bool sameParents = a.mother == b.mother && a.father == b.father && (a.mother || a.father);
                const bool bothWithout = !a.mother && !a.father && !b.mother && !b.father && a.spouse != b.id;
                if (sameParents || (bothWithout && draw.OneIn(8))) {
                    ties.push_back({a.id, kFamilyTieSibling, b.id, kFamilyTieSibling});
                }
            }
        }
        std::shuffle(ties.begin(), ties.end(), draw.engine);
        std::shuffle(ids.begin(), ids.end(), draw.engine);
    }
    // Whether `id` is among the descendants of `from`, their spouses counted.
    bool IsOwnAncestor(uint16_t id, uint16_t from, int depth) const
    {
        if (depth > static_cast<int>(members.size())) return true;
        for (const Member &m : members) {
            if (m.mother != from && m.father != from) continue;
            for (uint16_t next : {m.id, m.spouse}) {
                if (next && (next == id || IsOwnAncestor(id, next, depth + 1))) return true;
            }
        }
        return false;
    }
    void AddTo(FamilyWorld &world) const
    {
        for (const Member &m : members) world.AddSim(m.id, m.age).species = m.species;
        for (const Tie &tie : ties) world.Relate(tie.a, tie.aHasB, tie.b, tie.bHasA);
    }
};

// Whether a line over siblings crosses another line: what the original does not get over (the header).
bool LinesCross(const Tree &tree)
{
    for (auto a = tree.mBands.begin(); a != tree.mBands.end(); ++a) {
        for (auto b = std::next(a); b != tree.mBands.end(); ++b) {
            if (family_tree::Overlap(*a, *b)) return true;
        }
    }
    return false;
}

// Whether a Sim has a child who is not the spouse's; with `joined`, one who may come up in the family of someone else,
// which takes parents or siblings, or a spouse with parents. Placed as a spouse, such a Sim's child has no place yet when
// the original looks for it (the header).
bool HasStepchildren(const Tree &tree, bool joined)
{
    const auto hasParent = [](const Tree::Person &person) {
        uint16_t parent = 0;
        return person.mTies->GetTie(kFamilyTieMother, &parent) || person.mTies->GetTie(kFamilyTieFather, &parent);
    };
    for (const auto &[id, person] : tree.mPeople) {
        uint16_t spouse = 0;
        if (!person.mTies->GetTie(kFamilyTieSpouse, &spouse)) continue;
        const auto found = tree.mPeople.find(spouse);
        if (found == tree.mPeople.end()) continue;
        uint16_t back = 0;
        if (!found->second.mTies->GetTie(kFamilyTieSpouse, &back) || back != id) return true;
        SimIdVector siblings;
        if (joined && !hasParent(person) && !person.mTies->GetSiblings(&siblings) && !hasParent(found->second)) continue;
        SimIdVector children;
        person.mTies->GetChildren(&children);
        for (uint16_t child : children) {
            int32_t type = 0;
            if (!found->second.mTies->GetTieType(child, &type) || type != kFamilyTieChild) return true;
        }
    }
    return false;
}

using Scenario = std::function<void(Subject<Tree> &, FamilyWorld &)>;

// Runs the scenario on ours, and compares it unless it came to a tree the original does not get over.
bool gLeaveOut;
bool gStepchildren;
bool gEveryonePlaced;
bool EveryoneIsPlaced(const Tree &tree)
{
    return std::all_of(tree.mPeople.begin(), tree.mPeople.end(), [](const auto &entry) { return bool(entry.second.mWindow); });
}
void Rebuild(Subject<Tree> &tree, FamilyWorld &world)
{
    if (HasStepchildren(*tree.get(), true)) gLeaveOut = true;
    if (HasStepchildren(*tree.get(), false)) gStepchildren = true;
    tree.CallFace<void>(kFace, 6);
    if (LinesCross(*tree.get())) gLeaveOut = true;
    gEveryonePlaced = gEveryonePlaced && EveryoneIsPlaced(*tree.get());
    LogPeople(tree.get());
    Log(world.dialog.State());
}
struct Totals {
    int run = 0, left = 0, withStepchildren = 0;
};
void CompareUsual(difftest::Context &ctx, const std::string &what, const std::string &expected,
                      const std::function<void(FamilyWorld &)> &tweak, const Scenario &scenario, Totals &totals)
{
    gLeaveOut = false;
    gStepchildren = false;
    gEveryonePlaced = true;
    {
        FamilyWorld world(ctx);
        tweak(world);
        Subject<Tree> tree(ctx, Route::kOurs);
        scenario(tree, world);
        world.treeWindow.Clear();
    }
    ++ctx.cases;
    if (!gEveryonePlaced) ctx.Fail("%s: ours leaves someone out", what.c_str());
    if (gLeaveOut) {
        ++totals.left;
        gLeaveOut = false;
        return;
    }
    ++totals.run;
    if (gStepchildren) ++totals.withStepchildren;
    CompareTree(ctx, what, expected, tweak, scenario);
}
void CheckTotals(difftest::Context &ctx, const Totals &totals)
{
    ++ctx.cases;
    if (totals.left > totals.run) ctx.Fail("%d of the families left out, %d run", totals.left, totals.run);
}

// Shows the family in the tree window, without the dialog.
void Show(Subject<Tree> &tree, FamilyWorld &world, const DrawnFamily &family, bool draggable = false)
{
    InitTree(tree, world, family.ids, false, draggable);
}

void Vary(Draw &draw, FamilyWorld &world)
{
    world.cornerWidth = draw.In(3, 30);
    world.cornerHeight = draw.In(3, 18); // two of them fit between two rows
    world.lineThickness = draw.In(1, 12);
    world.personWidth = draw.In(20, 90);
    world.personHeight = draw.In(20, 90);
}

std::string IdsText(const Tree::IdList &ids)
{
    std::string text = "ids";
    for (uint32_t id : ids) text += " " + X(id);
    return text;
}

} // namespace

DIFF_TEST(TSWinProcFamilyTree_Rebuild, 0x5d2023)
{
    FamilyStands stands;
    Totals totals;
    for (uint32_t seed = 0; seed < 160; ++seed) {
        Draw draw(seed);
        const DrawnFamily family(draw, 1 + static_cast<int32_t>(seed % 16));
        const uint32_t looks = draw.engine();
        const bool noLines = seed % 13 == 5;
        CompareUsual(
            ctx, "family " + N(static_cast<int32_t>(seed)), "InsertChild",
            [&](FamilyWorld &world) {
                family.AddTo(world);
                Draw own(looks);
                Vary(own, world);
                if (noLines) world.missingImages = {family_tree::kVerticalLine, family_tree::kLineAbove, family_tree::kLineBelow};
            },
            [&](Subject<Tree> &tree, FamilyWorld &world) {
                Show(tree, world, family);
                Rebuild(tree, world);
                Rebuild(tree, world); // from nothing again
            },
            totals);
    }
    CheckTotals(ctx, totals);
    ++ctx.cases;
    if (totals.withStepchildren < 5) ctx.Fail("only %d families with stepchildren run", totals.withStepchildren);
}

// The questions about ties, for everyone there and for one who is not.
DIFF_TEST(TSWinProcFamilyTree_Ties, 0x5d0fb3) // and 0x5d0f72, 0x5d0fe0, 0x5d1086, 0x5d1ec8, 0x5ce0d5, 0x5d0be7, 0x5d0d4a, 0x5ce1a2
{
    FamilyStands stands;
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Draw draw(1000 + seed);
        const DrawnFamily family(draw, 2 + static_cast<int32_t>(seed % 9));
        const uint32_t choices = draw.engine();
        CompareTree(ctx, "ties " + N(static_cast<int32_t>(seed)), "tied", [&](FamilyWorld &world) { family.AddTo(world); },
                    [&](Subject<Tree> &tree, FamilyWorld &world) {
                        Show(tree, world, family);
                        Draw own(choices);
                        Tree *const object = tree.get();
                        const auto nameOf = [&](Tree::Person *person) {
                            return person ? N(static_cast<int32_t>(person->mId)) : std::string("nobody");
                        };
                        // Some have a place already.
                        Pane places[] = {{"placeA", 1}, {"placeB", 2}};
                        for (auto &[id, person] : object->mPeople) {
                            if (own.OneIn(3)) person.mWindow = places[own.In(0, 1)].As<ifaces::cIGZWin>();
                        }
                        std::vector<uint32_t> ids(family.ids);
                        ids.push_back(0x7777);
                        for (uint32_t id : ids) {
                            std::string line = nameOf(Member<Tree::Person *>(ctx, tree.route, kFindPerson, object, id)) + " tied";
                            for (int32_t type = 0; type < 5; ++type) {
                                line += " " + nameOf(Member<Tree::Person *>(ctx, tree.route, kFindTied, object, id, type));
                            }
                            line += " spouse " + X(Member<uint32_t>(ctx, tree.route, kGetSpouseId, object, id));
                            line += " children " + N(Member<int32_t>(ctx, tree.route, kCountChildren, object, id));
                            line += " placed relative " + N(Member<bool>(ctx, tree.route, kHasPlacedRelative, object, id));
                            Log(line);
                            for (bool withSpouse : {false, true}) {
                                Tree::IdList descendants{5};
                                Member<void>(ctx, tree.route, kCollectDescendants, object, id, &descendants, Junk(withSpouse));
                                Log(IdsText(descendants));
                            }
                            for (uint32_t other : ids) {
                                uint16_t type = 0;
                                const bool tied = Member<bool>(ctx, tree.route, kGetTieBetween, object, id, other, &type);
                                Log("between " + N(tied) + (tied ? " " + N(type) : ""));
                            }
                        }
                        for (int round = 0; round < 12; ++round) {
                            Tree::IdList some{own.Of(family.ids)};
                            for (int32_t n = own.In(0, 5); n > 0; --n) some.push_back(own.Of(ids));
                            for (bool rootsFirst : {false, true}) {
                                Log(IdsText(some) + ": " + X(Member<uint32_t>(ctx, tree.route, kPickNext, object, &some, Junk(rootsFirst))));
                            }
                        }
                        // Only one side of a tie, or no ties at all.
                        const uint32_t first = own.Of(family.ids), second = own.Of(family.ids);
                        object->mPeople.at(first).mTies->RemoveSim(static_cast<uint16_t>(second));
                        uint16_t type = 0;
                        Log("half tied " + N(Member<bool>(ctx, tree.route, kGetTieBetween, object, first, second, &type)));
                        Log("half tied " + N(Member<bool>(ctx, tree.route, kGetTieBetween, object, second, first, &type)));
                        for (uint32_t id : {0x7777u, own.Of(family.ids)}) {
                            Member<void>(ctx, tree.route, kRemoveAllTies, object, id);
                            LogPeople(object);
                        }
                        object->mPeople.at(second).mTies = nullptr;
                        Log("no ties " + N(Member<bool>(ctx, tree.route, kGetTieBetween, object, first, second, &type)));
                        Log("no ties " + N(Member<bool>(ctx, tree.route, kGetTieBetween, object, second, first, &type)));
                        for (auto &[id, person] : object->mPeople) person.mWindow = nullptr;
                    });
    }
}

// The layout's steps one at a time, on Sims without a place and on a tree that is laid out.
// 0x5d1357 and 0x5cdf81, 0x5d1492, 0x5cf62b, 0x5cfae0, 0x5ce6cf, 0x5ce410, 0x5d08f2, 0x5d074d, 0x5d04d7
DIFF_TEST(TSWinProcFamilyTree_LayoutSteps, 0x5d1357)
{
    FamilyStands stands;
    Totals totals;
    for (uint32_t seed = 0; seed < 90; ++seed) {
        Draw draw(2000 + seed);
        const DrawnFamily family(draw, 2 + static_cast<int32_t>(seed % 11));
        const uint32_t choices = draw.engine();
        CompareUsual(
            ctx, "steps " + N(static_cast<int32_t>(seed)), "placed",
            [&](FamilyWorld &world) {
                family.AddTo(world);
                Draw own(choices);
                Vary(own, world);
            },
            [&](Subject<Tree> &tree, FamilyWorld &world) {
                Show(tree, world, family);
                Rebuild(tree, world);
                Tree *const object = tree.get();
                Draw own(choices + 1);
                for (int round = 0; round < 6; ++round) {
                    world.treeWindow.Clear();
                    for (auto &[id, person] : object->mPeople) person.mWindow = nullptr;
                    for (int step = 0; step < 3; ++step) {
                        const uint32_t id = own.OneIn(9) ? 0x7777u : own.Of(family.ids);
                        const int32_t x = own.In(-50, 500), y = own.In(-50, 500);
                        switch (own.In(0, 2)) {
                        case 0:
                            Log("placed " + RectText(Area(ctx, tree.route, kPlacePerson, object, id, x, y)));
                            break;
                        case 1:
                            Log("spouse placed " + RectText(Area(ctx, tree.route, kPlaceSpouse, object, id, x, y)));
                            break;
                        default: {
                            SimIdVector row;
                            for (int32_t n = own.In(0, 3); n > 0; --n) row.push_back(static_cast<uint16_t>(own.Of(family.ids)));
                            Log("row placed " + RectText(Area(ctx, tree.route, kPlaceRow, object, x, y, &row)));
                        }
                        }
                        LogPeople(object);
                    }
                }
                // Everyone gets a place of the test's, on a grid with some shared places and gaps.
                world.treeWindow.Clear();
                for (auto &[id, person] : object->mPeople) {
                    const int32_t x = own.OneIn(8) ? -1 : own.In(0, 9) * object->mPersonWidth / (own.OneIn(4) ? 2 : 1);
                    const int32_t y = own.In(0, 2) * (object->mPersonHeight + 0x25);
                    person.mWindow = Member<ifaces::cIGZWin *>(ctx, tree.route, kCreatePersonWindow, object, &person, x, y);
                }
                for (int round = 0; round < 12; ++round) {
                    const uint32_t id = own.Of(family.ids);
                    for (uint32_t of : {id, 0x7777u}) {
                        for (bool withSpouse : {false, true}) {
                            Log("subtree " + RectText(Area(ctx, tree.route, kGetSubtreeArea, object, of, Junk(withSpouse))));
                        }
                    }
                    // Someone without a place among the others.
                    cRZAutoRefCount<ifaces::cIGZWin> kept;
                    Tree::Person &absent = object->mPeople.at(own.Of(family.ids));
                    const bool hide = own.OneIn(2) && absent.mId != id && TiesText(absent.mTies.Get()) == "ties - - - s c";
                    if (hide) {
                        kept = absent.mWindow;
                        absent.mWindow = nullptr;
                    }
                    const bool with = own.OneIn(2);
                    const int32_t minX = own.In(-1, 4) * object->mPersonWidth + own.In(-1, 1);
                    Log("moved " + N(Member<bool>(ctx, tree.route, kCompactLeft, object, minX, id, Junk(with))));
                    LogPeople(object);
                    Log("family moved " + N(Member<bool>(ctx, tree.route, kCompactFamilyLeft, object, hide ? id : own.Of(family.ids))));
                    LogPeople(object);
                    if (hide) absent.mWindow = kept;
                }
                // Families with someone who has no place: anyone but the Sim and those with siblings.
                for (int round = 0; round < 12; ++round) {
                    const uint32_t id = own.Of(family.ids);
                    Tree::Person &absent = object->mPeople.at(own.Of(family.ids));
                    SimIdVector siblings;
                    if (absent.mId == id || absent.mTies->GetSiblings(&siblings)) continue;
                    const cRZAutoRefCount<ifaces::cIGZWin> kept = absent.mWindow;
                    absent.mWindow = nullptr;
                    Log("family without one moved " + N(Member<bool>(ctx, tree.route, kCompactFamilyLeft, object, id)));
                    LogPeople(object);
                    absent.mWindow = kept;
                    // To the right again, for the next.
                    for (auto &[otherId, person] : object->mPeople) {
                        const auto window = person.mWindow.Get();
                        window->MoveTo(window->GetLeft() + own.In(0, 2) * object->mPersonWidth, window->GetTop());
                    }
                }
            },
            totals);
    }
    CheckTotals(ctx, totals);
}

// The lines over, under and between laid out Sims. 0x5d08f2 and 0x5d074d, 0x5d04d7
DIFF_TEST(TSWinProcFamilyTree_Connect, 0x5d08f2)
{
    FamilyStands stands;
    Totals totals;
    for (uint32_t seed = 0; seed < 90; ++seed) {
        Draw draw(3000 + seed);
        const DrawnFamily family(draw, 2 + static_cast<int32_t>(seed % 12));
        const uint32_t looks = draw.engine();
        CompareUsual(
            ctx, "lines " + N(static_cast<int32_t>(seed)), "sibling lines",
            [&](FamilyWorld &world) {
                family.AddTo(world);
                Draw own(looks);
                Vary(own, world);
            },
            [&](Subject<Tree> &tree, FamilyWorld &world) {
                Show(tree, world, family);
                Rebuild(tree, world);
                Tree *const object = tree.get();
                object->mBands.clear();
                Log("sibling lines " + RectText(Area(ctx, tree.route, kConnectSiblings, object)));
                LogPeople(object);
                Log("couple lines " + RectText(Area(ctx, tree.route, kConnectCouples, object)));
                LogPeople(object);
                Log("parent lines " + RectText(Area(ctx, tree.route, kConnectParents, object)));
                LogPeople(object);
                if (LinesCross(*object)) gLeaveOut = true;
                Log(world.treeWindow.State());
                // Siblings moved about, some onto each other, some straight over or under each other.
                object->mBands.clear();
                Draw own(looks + 1);
                for (auto &[id, person] : object->mPeople) {
                    const int32_t down = own.OneIn(3) ? object->mPersonHeight + 0x25 : 0;
                    person.mWindow->MoveTo(own.In(0, 3) * object->mPersonWidth, person.mWindow->GetTop() + down);
                }
                Log("sibling lines " + RectText(Area(ctx, tree.route, kConnectSiblings, object)));
                if (LinesCross(*object)) gLeaveOut = true;
                LogPeople(object);
                Log(world.treeWindow.State());
            },
            totals);
    }
    CheckTotals(ctx, totals);
}

DIFF_TEST(TSWinProcFamilyTree_ConnectAreas, 0x5ce9f0) // and 0x5cf135, 0x5cf2b0
{
    using namespace family_tree;
    FamilyStands stands;
    for (uint32_t seed = 0; seed < 700; ++seed) {
        Draw draw(4000 + seed);
        const uint32_t choices = draw.engine();
        const std::vector<uint32_t> images = {kUpperToLeft,  kVerticalLine, kLineAbove, kLowerToRight,
                                              kUpperToRight, kLowerToLeft,  kLineBelow};
        const uint32_t missing = seed % 9 == 4 ? draw.Of(images) : 0;
        CompareTree(
            ctx, "areas " + N(static_cast<int32_t>(seed)), "connected",
            [&](FamilyWorld &world) {
                Draw own(choices);
                Vary(own, world);
                if (missing) world.missingImages.insert(missing);
                if (missing && own.OneIn(5)) world.haveBitmapClass = false;
            },
            [&](Subject<Tree> &tree, FamilyWorld &world) {
                Tree *const object = tree.get();
                Draw own(choices + 1);
                const auto area = [&] {
                    const int32_t left = own.In(0, 12) * 20, top = own.In(0, 2) * 90; // room for two corners between two rows
                    return cGZRect{left, top, left + own.In(1, 5) * 12, top + own.In(1, 3) * 15};
                };
                object->mTreeWindow = own.OneIn(20) ? nullptr : world.treeWindow.As<ifaces::cIGZWin>();
                for (int step = 0; step < 5; ++step) {
                    const cGZRect a = area(), b = own.OneIn(10) ? a : area();
                    const bool above = own.OneIn(2);
                    switch (own.In(0, 3)) {
                    case 0:
                        Log("connected across " +
                            RectText(Area(ctx, tree.route, kConnectHorizontally, object, &a, &b, Junk(above), Junk(own.OneIn(2)))));
                        break;
                    case 1:
                        if (a.top == b.top && !Overlap(a, b)) break; // side by side (the header)
                        Log("connected down " + RectText(Area(ctx, tree.route, kConnectVertically, object, &a, &b)));
                        break;
                    default: {
                        // Lines to stay clear of; none for a line over the areas (the header).
                        object->mBands.clear();
                        for (int32_t n = above ? 0 : own.In(0, 3); n > 0; --n) {
                            const int32_t left = own.In(0, 200), top = own.In(0, 40) * 5;
                            object->mBands.push_back({left, top, left + own.In(1, 200), top + own.In(1, 12)});
                        }
                        const bool centerA = own.OneIn(2), centerB = own.OneIn(2);
                        const cGZRect line =
                            Area(ctx, tree.route, kConnectAreas, object, &a, &b, Junk(above), Junk(centerA), Junk(centerB));
                        const bool unset = missing && a.top != b.top;
                        Log("connected " + (unset ? std::string("without a picture") : RectText(line)));
                    }
                    }
                    for (const cGZRect &band : object->mBands) Log("band " + RectText(band));
                }
                Log(world.treeWindow.State());
                object->mTreeWindow = nullptr;
            });
    }
}

// The loop the original does not get out of, let out by the test: after enough tries there is no picture for a line, so
// that it crosses nothing.
DIFF_TEST(TSWinProcFamilyTree_CrossingLines, 0x5ce9f0)
{
    constexpr int kEnough = 1000;
    FamilyStands stands;
    for (Route route : kRoutes) {
        FamilyWorld world(ctx);
        world.linesUntilNone = kEnough;
        Subject<Tree> tree(ctx, route);
        tree->mTreeWindow = world.treeWindow.As<ifaces::cIGZWin>();
        const cGZRect a{0, 100, 60, 180}, b{200, 100, 260, 180};
        tree->mBands.push_back({0, 0, 400, 100});
        Area(ctx, route, kConnectAreas, tree.get(), &a, &b, Junk(true), Junk(true), Junk(true));
        world.treeWindow.Clear();
        tree->mTreeWindow = nullptr;
        ++ctx.cases;
        if ((world.linesUntilNone <= 0) != (route == Route::kOriginal)) {
            ctx.Fail("%s: %d tries left", RouteName(route), world.linesUntilNone);
        }
    }
}

// The player makes one Sim something else to another, and the tree is laid out anew. 0x5d15f2
DIFF_TEST(TSWinProcFamilyTree_EditRelationship, 0x5d15f2)
{
    using namespace family_tree;
    FamilyStands stands;
    Totals totals;
    int changed = 0;
    for (uint32_t seed = 0; seed < 130; ++seed) {
        Draw draw(5000 + seed);
        const DrawnFamily family(draw, 2 + static_cast<int32_t>(seed % 9));
        const uint32_t choices = draw.engine();
        CompareUsual(
            ctx, "edit " + N(static_cast<int32_t>(seed)), "edited",
            [&](FamilyWorld &world) {
                family.AddTo(world);
                Draw own(choices);
                Vary(own, world);
                world.pick = [&, picks = Draw(choices + 1)](FamilyWorld &w, void *proc) mutable {
                    const uint32_t relation = picks.OneIn(8) ? 0u : kUnrelated + static_cast<uint32_t>(picks.In(0, 4));
                    if (relation) {
                        WindowMessage toggle = Command(Dialog::kButtonToggled, relation, 1);
                        CallSlot<bool>(proc, 13, w.relation, &toggle);
                        WindowMessage accept = Command(Dialog::kButtonClicked, Dialog::kAcceptButton);
                        CallSlot<bool>(proc, 13, w.relation, &accept);
                    } else {
                        w.modalResult = picks.OneIn(2) ? 0 : 0x2005; // cancelled, or a result that is no relation
                    }
                };
            },
            [&](Subject<Tree> &tree, FamilyWorld &world) {
                InitTree(tree, world, family.ids, false, false);
                tree->mWindow = world.dialog.As<ifaces::cIGZWin>();
                Draw own(choices + 2);
                for (int step = 0; step < 5; ++step) {
                    const uint32_t first = own.Of(family.ids), second = own.Of(family.ids);
                    if (first == second) continue;
                    world.scriptsLoad = !own.OneIn(12);
                    const std::string before = TiesText(tree->mPeople.at(first).mTies.Get());
                    tree.CallFace<void>(kFace, 9, first, second);
                    if (before != TiesText(tree->mPeople.at(first).mTies.Get())) ++changed;
                    world.scriptsLoad = true;
                    Log("edited " + X(first) + " " + X(second));
                    LogPeople(tree.get());
                    if (own.OneIn(3)) Rebuild(tree, world);
                }
                tree->mWindow = nullptr;
            },
            totals);
    }
    CheckTotals(ctx, totals);
    ++ctx.cases;
    if (changed < 200) ctx.Fail("only %d changes of ties", changed);

    // One the tree does not have: of another species, so nothing is asked. And a window that is no cIGZWinGen.
    CompareTree(ctx, "edit: a stranger", "stranger", SmallFamily, [](Subject<Tree> &tree, FamilyWorld &world) {
        InitTree(tree, world, kSmallFamily, false, false);
        tree->mWindow = world.dialog.As<ifaces::cIGZWin>();
        tree.CallFace<void>(kFace, 9, 11u, 0x7777u);
        Log("stranger " + N(static_cast<int32_t>(tree->mPeople.size())));
        tree->mWindow = nullptr;
    });
    // Ties to Sims who are not there: nothing lays the tree out before the message this posts.
    for (uint32_t relation = kUnrelated; relation <= kParentOf; ++relation) {
        for (int32_t type = 0; type < 5; ++type) {
            for (const auto &[first, second] : {std::pair{11u, 12u}, std::pair{13u, 12u}, std::pair{11u, 14u}}) {
                CompareTree(
                    ctx, "edit: ties to strangers " + X(relation) + " " + N(type), "edited",
                    [&](FamilyWorld &world) {
                        SmallFamily(world);
                        world.pick = [relation](FamilyWorld &w, void *proc) {
                            WindowMessage toggle = Command(Dialog::kButtonToggled, relation, 1);
                            CallSlot<bool>(proc, 13, w.relation, &toggle);
                            WindowMessage accept = Command(Dialog::kButtonClicked, Dialog::kAcceptButton);
                            CallSlot<bool>(proc, 13, w.relation, &accept);
                        };
                    },
                    [&, first = first, second = second](Subject<Tree> &tree, FamilyWorld &world) {
                        InitTree(tree, world, kSmallFamily, false, false);
                        tree->mWindow = world.dialog.As<ifaces::cIGZWin>();
                        tree->mPeople.at(first).mTies->SetTie(type, 0x7777);
                        tree->mPeople.at(second).mTies->SetTie(type, 0x7778);
                        tree.CallFace<void>(kFace, 9, first, second);
                        Log("edited");
                        LogPeople(tree.get());
                        tree->mWindow = nullptr;
                    });
            }
        }
    }
    CompareTree(ctx, "edit: no window to be told", "winMgr.DoModal", [](FamilyWorld &w) { SmallFamily(w), w.relationIsGen = false; },
                [](Subject<Tree> &tree, FamilyWorld &world) {
                    InitTree(tree, world, kSmallFamily, false, false);
                    tree->mWindow = world.dialog.As<ifaces::cIGZWin>();
                    tree.CallFace<void>(kFace, 9, 11u, 12u);
                    tree->mWindow = nullptr;
                });
}
