// Differential tests for cTSWinProcFamilyTreeRelDialog (0xd8 bytes, vtable 0xddab78; docs/subsystems/ui-game.md), the
// dialog in which the player says what one Sim is to another. See ui_winproc_family_tree.cpp for how a scenario runs.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. All functions here.
//   - 0x5cdc50 (the constructor) leaves +0x08 (mWindow) and +0xc4 to +0xd3 (ages and species) unset: no store to them
//     before its `ret`; the tab group at +0x0c leaves its base id and count (0x745730). Compared
//     once OnGenMessage5 (0x5d2d04) and Init (0x5d1f97) set them.
#include "ui_winproc_family_tree_fx.h"
#include "vt_pairs.h"

using namespace famtree;
using namespace family_tree;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFamilyTreeRelDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr char kLongName[] = "a name too long for the string's own buffer";

void CompareDialog(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(Subject<Dialog> &, FamilyWorld &)> &scenario)
{
    Compare<Dialog, FamilyWorld>(ctx, what, expected, [](FamilyWorld &w) { w.relation = &w.MakeRelationWindow(); }, scenario);
}

void LogDialog(Dialog *dialog)
{
    Log("window " + NameOf(U(dialog->mWindow)) + " '" + dialog->mFirstName.mString + "' " + N(dialog->mFirstAge) + " " +
        X(dialog->mFirstSpecies) + " '" + dialog->mSecondName.mString + "' " + N(dialog->mSecondAge) + " " +
        X(dialog->mSecondSpecies) + " relation " + X(dialog->mRelation) + " selected " + X(dialog->mRelations.GetSelected()) +
        " base " + X(dialog->mRelations.GetBaseId()));
}

void InitDialog(Subject<Dialog> &dialog, int32_t firstAge, int32_t secondAge, uint32_t relation, uint32_t species)
{
    const cRZString first(kLongName), second("Second");
    dialog.Call<void>(26, &first, firstAge, &second, secondAge, relation, species, species + 1);
}

bool Attach(Subject<Dialog> &dialog, FamilyWorld &world)
{
    WindowMessage message{};
    return dialog.Call<bool>(6, world.relation, &message);
}

void RemoveChild(FamilyWorld &world, uint32_t id)
{
    difftest::NotCounted quiet;
    auto &children = world.relation->children;
    children.erase(std::remove_if(children.begin(), children.end(), [id](Obj *child) { return child->win->id == id; }),
                   children.end());
}

} // namespace

DIFF_TEST(TSWinProcFamilyTreeRelDialog_Lifetime, 0x5cdc50) // and 0x5cde0c, 0x5cdf5f
{
    FamilyStands stands;
    CheckLifetime<Dialog>(
        ctx,
        [](const Dialog &dialog) {
            Log("relation " + X(dialog.mRelation) + " '" + dialog.mFirstName.mString + dialog.mSecondName.mString + "' " +
                X(dialog.mRelations.mSelected) + " tabs " +
                N(static_cast<int32_t>(dialog.mRelations.mTabs.size())));
        },
        [](Dialog &dialog, FamilyWorld &world) {
            dialog.mFirstName.mString = kLongName;
            dialog.mSecondName.mString = kLongName;
            dialog.mRelations.mWindow = world.Make<Obj>("tabs' window").As<ifaces::cIGZWin>();
            cTSUITabGroup::Tab tab;
            tab.mButton = world.Make<Obj>("tab").As<cIGZWinBtn>();
            dialog.mRelations.mTabs.emplace(1u, tab);
        });
    CheckDeleting<Dialog>(ctx, [](Dialog &dialog) { dialog.mFirstName.mString = kLongName; });
}

DIFF_TEST(TSWinProcFamilyTreeRelDialog_Init, 0x5d1f97)
{
    FamilyStands stands;
    for (uint32_t relation : {0u, uint32_t{kUnrelated}, uint32_t{kSpouseOf}, 7u}) {
        CompareDialog(ctx, "init " + X(relation), "window", [&](Subject<Dialog> &dialog, FamilyWorld &) {
            for (int32_t age : {-5, 40}) {
                InitDialog(dialog, age, age + 1, relation, 2);
                dialog->mWindow = nullptr;
                LogDialog(dialog.get());
            }
        });
    }
}

DIFF_TEST(TSWinProcFamilyTreeRelDialog_Attach, 0x5d2d04) // and 0x5d3346
{
    FamilyStands stands;
    const int32_t ages[] = {0, 1, 2, 3, 15, 16, 18, 19, 50, 51, 70};
    for (int32_t first : ages) {
        for (int32_t second : ages) {
            for (uint32_t species : {1u, 2u}) {
                CompareDialog(ctx, "ages " + N(first) + "," + N(second), "attached 1", [&](Subject<Dialog> &dialog, FamilyWorld &world) {
                    InitDialog(dialog, first, second, kUnrelated + static_cast<uint32_t>(first % 5), species);
                    Log("attached " + N(Attach(dialog, world)));
                    LogDialog(dialog.get());
                    Log(world.relation->State());
                    WindowMessage message{};
                    Log("detached " + N(dialog.Call<bool>(7, world.relation, &message)));
                    LogDialog(dialog.get());
                });
            }
        }
    }
    for (uint32_t missing : {uint32_t{kUnrelated}, uint32_t{kSiblingOf}, uint32_t{kSpouseOf}, uint32_t{kChildOf}, uint32_t{kParentOf},
                             uint32_t{Dialog::kAcceptButton}, uint32_t{Dialog::kCancelButton}, uint32_t{Dialog::kQuestionText}}) {
        for (const auto &[first, second] : {std::pair{40, 40}, std::pair{40, 10}, std::pair{10, 40}, std::pair{10, 3}}) {
            CompareDialog(ctx, "without " + X(missing), "attached 1", [&, first = first, second = second](Subject<Dialog> &dialog, FamilyWorld &world) {
                RemoveChild(world, missing);
                InitDialog(dialog, first, second, kUnrelated, 1);
                Log("attached " + N(Attach(dialog, world)));
                Log(world.relation->State());
            });
        }
    }
    CompareDialog(ctx, "with a button of no relation", "attached 1", [&](Subject<Dialog> &dialog, FamilyWorld &world) {
        world.relation->Find(kParentOf, false)->win->id = kUnrelated + Dialog::kRelationCount;
        InitDialog(dialog, 40, 40, kUnrelated, 1);
        Log("attached " + N(Attach(dialog, world)));
        Log(world.relation->State());
    });
    CompareDialog(ctx, "without any relation's button", "attached 1", [&](Subject<Dialog> &dialog, FamilyWorld &world) {
        for (uint32_t id = kUnrelated; id <= kParentOf; ++id) RemoveChild(world, id);
        InitDialog(dialog, 40, 40, kUnrelated, 1);
        Log("attached " + N(Attach(dialog, world)));
        Log(world.relation->State());
    });
}

DIFF_TEST(TSWinProcFamilyTreeRelDialog_Messages, 0x5cff04) // and 0x5d32ae, 0x5d3244
{
    FamilyStands stands;
    CompareDialog(ctx, "messages", "command", [&](Subject<Dialog> &dialog, FamilyWorld &world) {
        InitDialog(dialog, 40, 40, kSpouseOf, 1);
        Attach(dialog, world);
        const auto send = [&](uint32_t id, int32_t param1) {
            WindowMessage message{};
            message.id = id;
            message.param1 = param1;
            Log("message " + X(id) + " " + N(param1) + ": " + N(dialog.Call<bool>(3, world.relation, &message)));
        };
        send(WindowMessage::kKeyDown, 0x1b);
        send(WindowMessage::kKeyDown, 0x1c);
        send(WindowMessage::kFocusGained, 0x1b);
        send(WindowMessage::kCommand, 0x1b);
        send(0x777, 0x1b);
        for (uint32_t command : {Dialog::kButtonToggled, Dialog::kButtonClicked, 0x1234u}) {
            for (uint32_t button : {uint32_t{kSiblingOf}, uint32_t{kParentOf}, 0x2007u, uint32_t{Dialog::kAcceptButton},
                                    uint32_t{Dialog::kCancelButton}, 0x6002u, uint32_t{kSpouseOf}}) {
                for (uint32_t state : {1u, 0u, 0x100u}) {
                    WindowMessage message = Command(command, button, state);
                    Log("command " + X(command) + " " + X(button) + " " + X(state) + ": " +
                        N(dialog.Call<bool>(13, world.relation, &message)));
                    Log("click: " + N(dialog.Call<bool>(25, world.relation, &message)));
                    LogDialog(dialog.get());
                }
            }
        }
    });
}
