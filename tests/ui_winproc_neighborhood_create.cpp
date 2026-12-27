// Differential tests for the dialog that adds a neighbourhood (docs/subsystems/ui-game.md, "Neighbourhood chooser"):
//   - cTSWinProcNeighborhoodCreateNeighborhood (0xc0 bytes, vtables 0xe00434, +8 0xe004a4) and its factory 0x6c9bcb
//
// Each scenario runs on an object the original built and on ours, in the world of tests/ui_winproc_neighborhood_fx.h; the
// modal loop is played by the scenario, which sends the dialog what the controls would.
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x7bc7c5 asks the
//     template for its kind once more than it needs (0x7bc80d), 0x7bc4d4 and 0x7bd5d9 ask controls for their window
//     before each use (0x7bc535, 0x7bd6d9).
//   - 0x7bc082 leaves mSpecifications and mCategory unset (0x7bc0bc stores +0x18 and 0x7bc0bf
//     +0x20, 0x7bc0c5 +0x28 and nothing +0x2c),
//     ours clears them: compared once Run or the scenario set them.
//   - 0x7bd5d9 writes to an empty list when there is no description's text box (0x7bda74): only ours runs without one.
//   - 0x7bc271 constructs the import dialog at 0x7bc2b3 (0x7d14be, another class): stood in on both sides.
#include "ui_winproc_neighborhood_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace hoodfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodCreateNeighborhood+0", Create::kOriginalVTable, &Create::OwnVTable},
    {"cTSWinProcNeighborhoodCreateNeighborhood+8", Create::kOriginalFaceVTable, &Create::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kScript = 0x777;
constexpr uint32_t kTemplateOf = 4; // the fake manager's filter takes the templates' category for the kind

struct CreateWorld : HoodWorld {
    Win host{"host", 0x55}, dialog{"dialog", 0x56};
    CellButton accept{"accept", Create::kAcceptButton}, cancel{"cancel", Create::kCancelButton},
        toggle{"toggle", Create::kListToggle};
    Bitmap picture{"picture", Create::kPicture};
    Win nothingSelected{"nothingSelected", Create::kNothingSelected}, nothingLeft{"nothingLeft", Create::kNothingLeftLabel},
        nothingLeftPicture{"nothingLeftPicture", Create::kNothingLeftPicture};
    TemplateList list{"list", Create::kTemplateList};
    TextEdit description{"description", Create::kDescription};
    uint32_t kind = 2, category = 0;
    bool wantsSpecifications = true;

    explicit CreateWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        properties = {{"kListBoxScrollbarThumb", "0x101"},        {"kListBoxScrollbarArrows", "0x102"},
                      {"kListBoxScrollbarContainer", "0x103"},    {"kListBoxTextColorNormal", "(1,2,3)"},
                      {"kListBoxTextColorSelected", "(4,5,6)"},   {"kListBoxTextColorHighlited", "(7,8,9)"},
                      {"kListBoxTextColorDisabled", "(10,11,12)"}, {"kListBoxSelectedRowColor", "(13,14,15)"},
                      {"kListBoxBgColorNormal", "(16,17,18)"},    {"kListBoxBgColorHighlited", "(19,20,21)"},
                      {"kListBoxBgColorDisabled", "(22,23,24)"},  {"kListBoxFont", "0x5005"},
                      {"kListBoxRowHeight", "20"}};
        for (int itsKind = 1; itsKind <= 7; ++itsKind)
            for (int itsCategory : {0, 1, 10})
                layoutProperties["Script_" + N(itsKind) + "_" + N(itsCategory)] = "0x777";
        scripts[kScript] = &dialog;
        Add(host), Add(dialog);
        dialog.parent = &host;
        dialog.left = 11, dialog.top = 12;
        picture.window.left = 7, picture.window.top = 9;
        Place(dialog, accept), Place(dialog, cancel), Place(dialog, picture), Place(dialog, list), Place(dialog, description);
        for (Win *window : {&nothingSelected, &nothingLeft, &nothingLeftPicture}) {
            dialog.children.push_back(window);
            Add(*window);
        }
        SetCaption(description.window, "pick one for %s");
        current = &AddHood(1, 1, "N001");
        AddHood(21, kTemplateOf, "T021", 2), AddHood(22, kTemplateOf, "T022", 2), AddHood(23, kTemplateOf, "T023", 2);
        AddHood(31, kTemplateOf, "T031", 3);
        AddHood(51, kTemplateOf, "T051", 5), AddHood(61, kTemplateOf, "T061", 6), AddHood(71, kTemplateOf, "T071", 7);
        for (uint16_t entry : {0xf, 0x10, 0x12, 0x14, 0x15})
            Text_(nhood_ui::kStringGroup, 0xdd, entry, "text " + N(entry));
        modalResult = 1;
        gLog.clear();
    }
    void Use(const std::string &templatePrefix) // the current neighbourhood has one made from it
    {
        AddHood(100 + static_cast<int32_t>(hoods.size()), 2, current->prefix.mString).madeFrom.mString = templatePrefix;
    }
    void Drop(Obj &control) { std::erase(dialog.children, &control); }
};
using CreateVariants = std::vector<Variant<CreateWorld>>;

void AsItIs(CreateWorld &) {}
void CompareCreate(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(CreateWorld &)> &tweak,
                   const std::function<void(Subject<Create> &, CreateWorld &)> &scenario)
{
    CompareSides<Create, CreateWorld>(ctx, what, expected, tweak, scenario);
}

void LogDialog(Create *dialog)
{
    Log(Names({dialog->mWindow.Get(), dialog->mList.Get(), dialog->mFont.Get(), dialog->mScrollbarContainer.Get(),
               dialog->mScrollbarArrows.Get(), dialog->mScrollbarThumb.Get(), dialog->mDefaultPicture.Get(),
               dialog->mUnidentified68.Get(), dialog->mPicture.Get()}));
    std::string line = "colours";
    for (uint32_t colour : dialog->mColors.mText) line += " " + X(colour);
    for (uint32_t colour : {dialog->mColors.mSelectedRow, dialog->mHighlightedRowColor, dialog->mNormalRowColor,
                            dialog->mDisabledRowColor})
        line += " " + X(colour);
    Log(line + ", rows " + N(static_cast<int32_t>(dialog->mRowHeight)) + ", toggle " + N(dialog->mHasListToggle) +
        ", count " + N(static_cast<int32_t>(dialog->mCount)) + ", '" + dialog->mNoDescription.mString + "', " +
        N(static_cast<int32_t>(dialog->mDescriptions.size())) + " descriptions, " +
        N(static_cast<int32_t>(dialog->mKinds.size())) + " kinds");
}
void LogSpecifications(const nhood_ui::SpecificationList &list)
{
    for (const auto &specification : list) {
        Log("made " + NameOf(U(specification.Get())) + ", " + N(specification ? reinterpret_cast<Obj *>(specification.Get())->refs : 0) +
            " references");
    }
}
bool Command(Subject<Create> &dialog, CreateWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dialog.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(id) + " " + N(handled));
    return handled;
}
void Click(Subject<Create> &dialog, CreateWorld &world, uint32_t id)
{
    Command(dialog, world, Create::kCommandButtonClick, id);
}
void Select(Subject<Create> &dialog, CreateWorld &world, int32_t row)
{
    world.list.selected = row;
    Command(dialog, world, Create::kCommandSelectionChanged, Create::kTemplateList);
}

// Runs the dialog, with `player` for the modal loop.
void Run(Subject<Create> &dialog, CreateWorld &world, const std::function<void()> &player = [] {})
{
    CallSlot<uint32_t>(dialog.get(), 1);
    {
        difftest::NotCounted quiet;
        world.modal = player;
    }
    nhood_ui::SpecificationList specifications(2);
    uint32_t count = 77;
    const bool accepted = dialog.CallFace<bool>(8, 3, world.kind, world.category,
                                                world.wantsSpecifications ? &specifications : nullptr, &count);
    Log("accepted " + N(accepted) + ", " + N(static_cast<int32_t>(count)) + " of " +
        N(static_cast<int32_t>(specifications.size())));
    LogSpecifications(specifications);
    LogDialog(dialog.get());
}

} // namespace

DIFF_TEST(TSWinProcNeighborhoodCreate_Lifetime, 0x7bc082) // and 0x7bc140, 0x7bc24f, 0x7bccf3
{
    HoodStands stands;
    const std::function<void(Create &, World &)> fill = [](Create &dialog, World &world) {
        Fill(world, dialog.mWindow, "window"), Fill(world, dialog.mList, "list"), Fill(world, dialog.mFont, "font");
        Fill(world, dialog.mScrollbarContainer, "container"), Fill(world, dialog.mScrollbarArrows, "arrows");
        Fill(world, dialog.mScrollbarThumb, "thumb"), Fill(world, dialog.mDefaultPicture, "default");
        Fill(world, dialog.mUnidentified68, "68"), Fill(world, dialog.mPicture, "picture");
        dialog.mDescriptions.resize(2);
        Fill(world, dialog.mDescriptions[0], "description0"), Fill(world, dialog.mDescriptions[1], "description1");
        dialog.mKinds.assign(3, 4);
        dialog.mNoDescription.mString = "a text that is longer than the string's own room for text";
        CallSlot<void>(&dialog.mProperties, 1, "key", "value");
    };
    CheckInterfaces<Create>(ctx, "Create", {cITSWinProcNeighborhoodCreateNeighborhood::kIID});
    CheckDeleting<Create>(ctx, "Create", fill);
    CheckLifetime<Create>(ctx, "Create", fill, [](const Create &dialog) { LogDialog(const_cast<Create *>(&dialog)); });
}

DIFF_TEST(TSWinProcNeighborhoodCreate_Create, 0x6c9bcb)
{
    HoodStands stands;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        HoodWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        int manager = 0; // the dialog manager, which it does not use
        auto *const face = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(0x6c9bcb)(&manager)
                                     : static_cast<void *>(Create::Create(&manager));
        auto *const dialog = reinterpret_cast<Create *>(U(face) - 8);
        Expect(ctx, Create::kSize, static_cast<uint32_t>(_msize(dialog)), "the size Create makes");
        Log("references " + N(static_cast<int32_t>(CallSlot<uint32_t>(face, 1))));
        LogDialog(dialog);
        CallSlot<uint32_t>(face, 2); // the last reference: gone
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), "blocks left by what Create made");
        logs[side] = gLog;
    }
    SameLogs(ctx, "Create", logs[0], logs[1]);
}

DIFF_TEST(TSWinProcNeighborhoodCreate_AttachAndDetach, 0x7bd078) // and 0x7bdb4b, 0x7bc4d4
{
    HoodStands stands;
    CreateVariants variants = {
        {"as it is", AsItIs},
        {"for downtowns", [](CreateWorld &w) { w.kind = 3; }},
        {"for templates", [](CreateWorld &w) { w.kind = 4; }},
        {"for downtowns, no current", [](CreateWorld &w) { w.kind = 3, w.current = nullptr; }},
        {"for downtowns, no main one", [](CreateWorld &w) { w.kind = 3, w.current = w.hoods[2]; }},
        {"no picture", [](CreateWorld &w) { w.Drop(w.picture); }},
        {"no description", [](CreateWorld &w) { w.Drop(w.description); }},
        {"no list", [](CreateWorld &w) { w.Drop(w.list); }},
        {"a toggle", [](CreateWorld &w) { w.Place(w.dialog, w.toggle); }},
        {"no properties", [](CreateWorld &w) { w.haveProperties = false; }},
        {"no images", [](CreateWorld &w) { w.missingImages = {0x101, 0x102, 0x103, nhood_ui::kDefaultPicture}; }},
        {"no font", [](CreateWorld &w) { w.missingFonts[0x5005] = true; }},
        {"no thumb's image", [](CreateWorld &w) { w.missingImages = {0x101}; }},
        {"no arrows' image", [](CreateWorld &w) { w.missingImages = {0x102}; }},
        {"no container's image", [](CreateWorld &w) { w.missingImages = {0x103}; }},
    };
    for (const auto &property : {"kListBoxScrollbarThumb", "kListBoxScrollbarArrows", "kListBoxScrollbarContainer",
                                 "kListBoxTextColorNormal", "kListBoxSelectedRowColor", "kListBoxBgColorNormal",
                                 "kListBoxBgColorHighlited", "kListBoxBgColorDisabled", "kListBoxFont"})
        variants.push_back({std::string("no ") + property, [property](CreateWorld &w) { w.properties.erase(property); }});
    for (const auto &variant : variants) {
        CompareCreate(ctx, "attach: " + variant.name, "attached 1", variant.tweak,
                      [](Subject<Create> &dialog, CreateWorld &world) {
                          dialog->mKinds.push_back(world.kind);
                          Log("attached " + N(dialog.Call<bool>(6, &world.dialog, nullptr)));
                          LogDialog(dialog.get());
                          for (uint32_t id : {0x4000u, 0x4001u}) {
                              void *out = nullptr;
                              const bool found =
                                  dialog->mRowHeight != 0 && dialog.Call<bool>(26, id, cITSWinListBox::kIid, &out);
                              Log("list " + N(found) + " " + NameOf(U(out)));
                              if (out) CallSlot<uint32_t>(out, 2);
                          }
                          Fill(world, dialog->mUnidentified68, "68");
                          Log("detached " + N(dialog.Call<bool>(7, &world.dialog, nullptr)));
                          LogDialog(dialog.get());
                          void *out = nullptr;
                          Log("list " + N(dialog.Call<bool>(26, 0x4000u, cITSWinListBox::kIid, &out)));
                      });
    }
}

DIFF_TEST(TSWinProcNeighborhoodCreate_ListTemplates, 0x7bc638)
{
    HoodStands stands;
    const CreateVariants variants = {
        {"all", AsItIs},
        {"one in use", [](CreateWorld &w) { w.Use("T022"); }},
        {"another case", [](CreateWorld &w) { w.Use("t022"); }},
        {"most in use", [](CreateWorld &w) { w.Use("T023"), w.Use(""), w.Use("T021"), w.Use("T021"); }},
        {"every one in use", [](CreateWorld &w) { w.Use("T021"), w.Use("T022"), w.Use("T023"); }},
        {"three kinds", [](CreateWorld &w) { w.kind = 5, w.Use("T061"); }},
    };
    for (const auto &variant : variants) {
        CompareCreate(ctx, "templates: " + variant.name, "listed", variant.tweak,
                      [&](Subject<Create> &dialog, CreateWorld &world) {
                          dialog->mKinds.push_back(world.kind);
                          if (world.kind == 5) dialog->mKinds.push_back(6), dialog->mKinds.push_back(7);
                          nhood_ui::NeighborhoodList templates(1);
                          Member(ctx, dialog, 0x7bc638, &Create::ListTemplates, &templates);
                          std::string line = "listed";
                          for (const auto &info : templates) line += " " + HoodName(U(info.Get()));
                          Log(line);
                      });
    }
}

DIFF_TEST(TSWinProcNeighborhoodCreate_Run, 0x7bcd38) // and 0x7bcac8, 0x7bc9ce, 0x7bc7c5
{
    HoodStands stands;
    CreateVariants variants = {
        {"universities", AsItIs},
        {"downtowns", [](CreateWorld &w) { w.kind = 3; }},
        {"vacation places", [](CreateWorld &w) { w.kind = 5; }},
        {"last vacation place", [](CreateWorld &w) { w.kind = 7; }},
        {"one in use", [](CreateWorld &w) { w.Use("T021"); }},
        {"no list of specifications", [](CreateWorld &w) { w.wantsSpecifications = false; }},
        {"no layout", [](CreateWorld &w) { w.layoutLoads = false; }},
        {"no scripts", [](CreateWorld &w) { w.scriptsReport = false; }},
        {"no window", [](CreateWorld &w) { w.scripts.clear(); }},
        {"no parent", [](CreateWorld &w) { w.dialog.parent = nullptr; }},
        {"not attached", [](CreateWorld &w) { w.attachWorks = false; }},
        {"no window manager", [](CreateWorld &w) { w.winMgrService = nullptr; }},
        {"cancelled", [](CreateWorld &w) { w.modalResult = 0; }},
        {"a toggle", [](CreateWorld &w) { w.Place(w.dialog, w.toggle); }},
        {"no thumbnails", [](CreateWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no pictures", [](CreateWorld &w) { w.pictureMode = 0; }},
        {"no specification class", [](CreateWorld &w) { w.haveSpecificationClass = false; }},
        {"option", [](CreateWorld &w) { w.options = Create::kOptionAllTemplates; }},
        {"option, category 1", [](CreateWorld &w) { w.options = Create::kOptionAllTemplates, w.category = 1; }},
        {"option, category 10", [](CreateWorld &w) { w.options = 0xffff, w.category = 10; }},
        {"option, two", [](CreateWorld &w) { w.options = 0xffff, w.category = 10, w.Use("T021"); }},
        {"option, one", [](CreateWorld &w) { w.options = 0xffff, w.category = 10, w.Use("T021"), w.Use("T022"); }},
        {"no option, category 10", [](CreateWorld &w) { w.options = 0x3ff, w.category = 10; }},
    };
    for (const auto &variant : variants) {
        for (int row = -1; row < 4; ++row) {
            CompareCreate(ctx, "run: " + variant.name + ", row " + N(row), "accepted", variant.tweak,
                          [&](Subject<Create> &dialog, CreateWorld &world) {
                              Run(dialog, world, [&] {
                                  Select(dialog, world, row);
                                  world.description.text = "typed text";
                                  Click(dialog, world, Create::kAcceptButton);
                              });
                          });
        }
    }
    // Without templates it is the import dialog's turn.
    for (uint32_t choice : {0u, 1u, 2u}) {
        for (bool haveList : {true, false}) {
            for (uint32_t kind : {2u, 5u}) {
                CompareCreate(
                    ctx, "run: nothing left, choice " + N(static_cast<int32_t>(choice)) + N(haveList) + X(kind), "accepted",
                    [&](CreateWorld &w) {
                        w.kind = kind;
                        w.import.choice = choice;
                        w.hoods.resize(1);
                        if (!haveList) w.Drop(w.list);
                    },
                    [](Subject<Create> &dialog, CreateWorld &world) { Run(dialog, world); });
            }
        }
    }
    CompareCreate(ctx, "accept without a list", "end modal", [](CreateWorld &w) { w.Drop(w.list), w.kind = 5; },
                  [](Subject<Create> &dialog, CreateWorld &world) {
                      Run(dialog, world, [&] { Click(dialog, world, Create::kAcceptButton); });
                  });
}

DIFF_TEST(TSWinProcNeighborhoodCreate_Select, 0x7bd5d9)
{
    HoodStands stands;
    const CreateVariants variants = {
        {"as it is", AsItIs},
        {"no current picture", [](CreateWorld &w) { w.pictureMode = 0; }},
        {"no thumbnails", [](CreateWorld &w) { w.thumbnailsObj = nullptr; }},
        {"option", [](CreateWorld &w) { w.options = 0xffff, w.category = 1, w.nothingSelected.flags = 1; }},
        {"option, four", [](CreateWorld &w) { w.options = 0xffff, w.category = 1, w.AddHood(24, kTemplateOf, "T024", 2); }},
        {"option, none", [](CreateWorld &w) { w.options = 0xffff, w.category = 1, w.kind = 7, w.hoods.pop_back(); }},
    };
    for (const auto &variant : variants) {
        CompareCreate(ctx, "select: " + variant.name, "dialog.Invalidate", variant.tweak,
                      [](Subject<Create> &dialog, CreateWorld &world) {
                          dialog->mCategory = world.category;
                          dialog->mKinds.push_back(world.kind);
                          dialog.Call<bool>(6, &world.dialog, nullptr);
                          for (int row : {-1, 2, 0, 1, 3, 4, 5, -1, 3, -1, 4}) Select(dialog, world, row);
                          Command(dialog, world, Create::kCommandSelectionChanged, 0x4001);
                          Command(dialog, world, 0x1234, Create::kTemplateList);
                          LogDialog(dialog.get());
                      });
    }
    CompareCreate(ctx, "select: no list", "command 0x4000 1", [](CreateWorld &w) { w.Drop(w.list); },
                  [](Subject<Create> &dialog, CreateWorld &world) {
                      dialog->mKinds.push_back(world.kind);
                      dialog.Call<bool>(6, &world.dialog, nullptr);
                      Select(dialog, world, 0);
                  });
    CompareCreate(ctx, "select: no picture control", "dialog.Invalidate", [](CreateWorld &w) { w.Drop(w.picture); },
                  [](Subject<Create> &dialog, CreateWorld &world) { // 0x7bd96e asks for its window unchecked otherwise
                      dialog->mKinds.push_back(world.kind);
                      dialog.Call<bool>(6, &world.dialog, nullptr);
                      Select(dialog, world, -1);
                  });

    // Without a description's text box, which 0x7bda74 does not survive, ours does the rest.
    CreateWorld world(ctx);
    world.Drop(world.description);
    Subject<Create> dialog(ctx, Route::kOurs);
    dialog->mKinds.push_back(world.kind);
    dialog.Call<bool>(6, &world.dialog, nullptr);
    world.nothingSelected.flags = 0;
    Select(dialog, world, -1);
    ++ctx.cases;
    if ((world.nothingSelected.flags & 1) == 0) ctx.Fail("no description: the note that nothing is selected is not shown");
}

DIFF_TEST(TSWinProcNeighborhoodCreate_Buttons, 0x7bd510) // and 0x7bc271, 0x7bdbb1
{
    HoodStands stands;
    const CreateVariants variants = {
        {"imported", AsItIs},
        {"not imported", [](CreateWorld &w) { w.import.choice = 0; }},
        {"another choice", [](CreateWorld &w) { w.import.choice = 2; }},
        {"no terrain", [](CreateWorld &w) { w.terrainFile.clear(); }},
        {"no specification class", [](CreateWorld &w) { w.haveSpecificationClass = false; }},
        {"no list of specifications", [](CreateWorld &w) { w.wantsSpecifications = false; }},
        {"a toggle", [](CreateWorld &w) { w.Place(w.dialog, w.toggle); }},
        {"a toggle that is on", [](CreateWorld &w) { w.Place(w.dialog, w.toggle), w.toggle.isOn = true; }},
        {"no list", [](CreateWorld &w) { w.Drop(w.list); }},
    };
    for (const auto &variant : variants) {
        CompareCreate(
            ctx, "buttons: " + variant.name, "import.Run",
            [&](CreateWorld &w) {
                w.import.choice = 1;
                variant.tweak(w);
            },
            [](Subject<Create> &dialog, CreateWorld &world) {
                nhood_ui::SpecificationList specifications;
                if (world.wantsSpecifications) dialog->mSpecifications = &specifications;
                dialog->mCategory = 9;
                dialog->mKinds.push_back(world.kind);
                dialog.Call<bool>(6, &world.dialog, nullptr);
                for (uint32_t id : {uint32_t{Create::kAcceptButton}, uint32_t{Create::kCancelButton},
                                    uint32_t{Create::kImportButton}, uint32_t{Create::kImportFirstVacationButton},
                                    uint32_t{Create::kImportSecondVacationButton},
                                    uint32_t{Create::kImportThirdVacationButton}, 0xacdc1003u, 0x1u}) {
                    Click(dialog, world, id);
                    Log("count " + N(static_cast<int32_t>(dialog->mCount)));
                }
                if (world.toggle.window.id == Create::kListToggle && world.dialog.Find(Create::kListToggle, true))
                    Click(dialog, world, Create::kListToggle);
                WindowMessage message = Message(WindowMessage::kCommand, Create::kCommandButtonClick, Create::kCancelButton);
                Log("without a window " + N(dialog.Call<bool>(25, nullptr, &message)));
                LogSpecifications(specifications);
            });
    }
    CompareCreate(ctx, "keys", "end modal", AsItIs, [](Subject<Create> &dialog, CreateWorld &world) {
        for (uint32_t key : {0x1bu, 0xdu}) {
            WindowMessage message = Message(WindowMessage::kKeyDown, 0x77, 0x66, key);
            Log("key " + N(dialog.Call<bool>(15, &world.dialog, &message)));
        }
    });
}
