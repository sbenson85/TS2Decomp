// Differential tests for the free functions of the family tree window (src/ui/FamilyTreeParts.h;
// docs/subsystems/ui-game.md): the image's code against what the hook rows install, on the fakes of
// ui_winproc_family_tree_fx.h. Getters without an effect are not compared, neither how often nor in which order they are
// asked (also in the status rows' notes); their answers show in what the code does.
#include "ui_winproc_family_tree_fx.h"

#include "rz/cRZVariant.h"

using namespace famtree;

namespace {

template <class Step> void CompareParts(difftest::Context &ctx, const std::string &what, const std::string &expected, Step step)
{
    CompareTree(ctx, what, expected, SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) { step(tree.route, world); });
}

} // namespace

DIFF_TEST(FamilyTreeParts_GetAgeBand, 0x5cfbe1)
{
    const auto original = ctx.Original<int32_t(__cdecl *)(int32_t)>(0x5cfbe1);
    for (int32_t age = -300; age < 300; ++age) {
        ++ctx.cases;
        if (original(age) != family_tree::GetAgeBand(age)) {
            ctx.Fail("age %d: %d, ours %d", age, original(age), family_tree::GetAgeBand(age));
        }
    }
    for (int32_t age : {INT32_MIN, INT32_MAX}) {
        ++ctx.cases;
        if (original(age) != family_tree::GetAgeBand(age)) ctx.Fail("age %d", age);
    }
}

DIFF_TEST(TSWinProcFamilyTree_ConnectorImages, 0x5cf513) // and 0x5cf986, 0x5ce149
{
    using namespace family_tree;
    FamilyStands stands;
    for (int missing = 0; missing < 4; ++missing) {
        CompareTree(ctx, "images " + N(missing), "made", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
            for (uint32_t image : {uint32_t{kUpperToLeft}, uint32_t{kVerticalLine}, uint32_t{kLineAbove}, uint32_t{kLowerToRight},
                                   uint32_t{kUpperToRight}, uint32_t{kLowerToLeft}, uint32_t{kLineBelow}, 0x999u}) {
                world.haveBitmapClass = missing != 1;
                if (missing == 2) {
                    difftest::NotCounted quiet;
                    world.missingImages.insert(image);
                }
                for (uint32_t rva : {0x5cf513u, 0x5cf986u}) {
                    void *out = nullptr;
                    const uint32_t iid = missing == 3 ? 0x123u : cIGZWinBitmap::kIID;
                    const bool made = Member<bool>(ctx, tree.route, rva, tree.get(), iid, &out, image);
                    Log("made " + N(made) + " " + NameOf(U(out)));
                    if (!out) continue;
                    Log(static_cast<PaneBitmap *>(static_cast<Obj *>(out))->window.State());
                    static_cast<cIGZUnknown *>(out)->Release();
                }
                const auto setId = Body<void(__cdecl *)(void *, uint32_t)>(ctx, tree.route, 0x5ce149);
                setId(&world.owner, image);
                setId(nullptr, image);
            }
        });
    }
}

DIFF_TEST(FamilyTreeParts_CopyTies, 0x5cf3fb)
{
    FamilyStands stands;
    std::mt19937 random(20261223);
    for (int round = 0; round < 60; ++round) {
        std::vector<std::pair<int32_t, uint16_t>> ties;
        for (int32_t type : {kFamilyTieMother, kFamilyTieFather, kFamilyTieSpouse, kFamilyTieSibling, kFamilyTieChild}) {
            const uint32_t most = type < kFamilyTieSibling ? 2 : 5;
            for (uint32_t n = random() % most; n > 0; --n) ties.emplace_back(type, static_cast<uint16_t>(random() % 0x10000));
        }
        CompareParts(ctx, "ties " + N(round), "copied", [&](Route route, FamilyWorld &) {
            const auto copy = Body<bool(__cdecl *)(cITSFamilyRelationship *, cITSFamilyRelationship *)>(ctx, route, 0x5cf3fb);
            const cRZAutoRefCount<cITSFamilyRelationship> source(new cTSFamilyRelationship), target(new cTSFamilyRelationship);
            for (const auto &[type, sim] : ties) source->SetTie(type, sim);
            if (round % 3 == 0) target->SetTie(kFamilyTieChild, 77), target->SetTie(kFamilyTieSpouse, 78);
            Log("copied " + N(copy(source.Get(), target.Get())) + " " + TiesText(source.Get()) + " " + TiesText(target.Get()));
            Log("copied " + N(copy(nullptr, target.Get())) + N(copy(source.Get(), nullptr)));
        });
    }
}

DIFF_TEST(FamilyTreeParts_GetWindowUint32, 0x743492)
{
    FamilyStands stands;
    CompareParts(ctx, "property", "got 1", [&](Route route, FamilyWorld &world) {
        const auto get = Body<bool(__cdecl *)(void *, uint32_t, uint32_t *)>(ctx, route, 0x743492);
        {
            difftest::NotCounted quiet;
            const cRZAutoRefCount<cRZVariant> number(new cRZVariant(int32_t{0x12345}));
            const cRZAutoRefCount<cRZVariant> nothing(new cRZVariant);
            world.owner.properties[5] = static_cast<cIGZVariant *>(number.Get());
            world.owner.properties[6] = static_cast<cIGZVariant *>(nothing.Get());
        }
        for (uint32_t id : {5u, 6u, 7u}) {
            uint32_t out = 0x5a5a;
            Log("got " + N(get(&world.owner, id, &out)) + " " + X(out));
            Log("got " + N(get(nullptr, id, &out)) + " " + X(out));
        }
        difftest::NotCounted quiet;
        world.owner.properties.clear();
    });
}

DIFF_TEST(FamilyTreeParts_AcquireDragAndDropManager, 0x5cdb65)
{
    FamilyStands stands;
    for (int have = 0; have < 3; ++have) {
        CompareParts(ctx, "drag manager " + N(have), "manager", [&](Route route, FamilyWorld &world) {
            world.haveDragManager = have == 1;
            if (have == 2) world.cells.Set(0x10c9378, nullptr);
            void *ref = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool same = Member<void *>(ctx, route, 0x5cdb65, &ref) == &ref;
            Log("manager " + N(same) + " " + NameOf(U(ref)));
            if (ref) static_cast<cIGZUnknown *>(ref)->Release();
        });
    }
}

DIFF_TEST(FamilyTreeParts_DeliverMessage, 0x5d1f49) // and 0x5d1f61
{
    FamilyStands stands;
    CompareParts(ctx, "deliver", "sent 1", [&](Route route, FamilyWorld &world) {
        for (bool handles : {true, false}) {
            world.owner.handles = handles;
            for (void *window : {static_cast<void *>(&world.owner), static_cast<void *>(nullptr)}) {
                WindowMessage message = Command(3, 4, 5);
                Log("sent " + N(Body<bool(__stdcall *)(void *, WindowMessage *)>(ctx, route, 0x5d1f49)(window, &message)));
                Log("sent " + N(Body<bool(__stdcall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(ctx, route, 0x5d1f61)(
                                  window, 6u, 7u, 8u, 9u)));
            }
        }
    });
}

DIFF_TEST(FamilyTreeParts_ChildVisitors, 0x5d0cfd) // and 0x5d12da, 0x5ce3a3, 0x5d25f9
{
    FamilyStands stands;
    std::mt19937 random(7);
    for (int round = 0; round < 40; ++round) {
        const auto draw = [&](int32_t low, int32_t high) {
            return low + static_cast<int32_t>(random() % static_cast<uint32_t>(high - low + 1));
        };
        int32_t places[4][4];
        for (auto &place : places)
            for (int i = 0; i < 4; ++i) place[i] = i < 2 ? draw(-90, 90) : draw(0, 70);
        if (round % 5 == 0) std::memset(places[0], 0, sizeof places[0]);
        CompareParts(ctx, "visitors " + N(round), "area", [&](Route route, FamilyWorld &world) {
            Pane *panes[4];
            {
                difftest::NotCounted quiet;
                world.treeWindow.children.clear();
                for (int i = 0; i < 4; ++i) {
                    panes[i] = &world.Make<Pane>("pane" + N(i), static_cast<uint32_t>(i % 2 + 5));
                    panes[i]->left = places[i][0], panes[i]->top = places[i][1];
                    panes[i]->width = places[i][2], panes[i]->height = places[i][3];
                    panes[i]->parent = &world.treeWindow;
                    world.treeWindow.children.push_back(panes[i]);
                }
            }
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, void *);
            const auto visit = [&](uint32_t rva, void *context) {
                for (Pane *pane : panes) {
                    Log("visited " + N(Body<Visitor>(ctx, route, rva)(&world.treeWindow, pane->id, pane, context)));
                }
            };
            cGZRect area{};
            visit(0x5d0cfd, &area);
            Log("area " + RectText(area));
            visit(0x5d12da, &area);
            visit(0x5ce3a3, &area);
            for (uint32_t id : {5u, 77u}) visit(0x5d25f9, &id);
            Log(world.treeWindow.State());
            difftest::NotCounted quiet;
            world.treeWindow.children.clear();
        });
    }
}
