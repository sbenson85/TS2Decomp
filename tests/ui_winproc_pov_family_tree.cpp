// Differential tests for cTSWinProcPOVFamilyTree (0xdc bytes, vtables 0xddac20 and +8 0xddac8c;
// docs/subsystems/ui-game.md, "The family tree as one Sim sees it"): its life, messages, buttons and portraits. Who is in
// the tree, the layout and the lines are in ui_winproc_pov_family_tree_layout.cpp.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h). Functions that are no slots are called at their RVA on the
// original's object and through the hook row's replacement on ours.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. Their answers show
//     in what the code does. All functions here.
//   - 0x5d3566 (the constructor) leaves +0x0c to +0x1b (mTreeArea) and +0xa4 to +0xb7 (the sizes) unset. The sizes are
//     compared by the tree they give, mTreeArea once SetView (0x5d502b) set it.
//   - 0x5d390b (AddPerson) leaves mArea of a new Person unset (0x5d3972 to 0x5d398a set the rest); compared once the Sim
//     has a window.
#include "ui_winproc_pov_family_tree_fx.h"
#include "vt_pairs.h"

#include "gz/cIGZWinProc.h"
#include "ui/cGZWinGen.h"

#include <functional>
#include <new>

using namespace povtree;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPOVFamilyTree+0", Pov::kOriginalVTable, &Pov::OwnVTable},
    {"cTSWinProcPOVFamilyTree+8", Pov::kOriginalFaceVTable, &Pov::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

struct NamedTweak {
    const char *name;
    std::function<void(PovWorld &)> tweak;
};

constexpr char kLongText[] = "a text too long for the string's own buffer";
constexpr uint32_t kAda = PersonDataId(13); // of SmallNeighborhood: with parents, siblings, a spouse and children

} // namespace

// ---- life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcPOVFamilyTree_Create, 0x5d4ab3) // and 0x5d583f (QueryInterface)
{
    PovStands stands;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        PovWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        cITSWinProcPOVFamilyTree *const face =
            Body<cITSWinProcPOVFamilyTree *(__cdecl *)()>(ctx, side == 0 ? Route::kOriginal : Route::kOurs, 0x5d4ab3)();
        auto *const object = reinterpret_cast<uint8_t *>(face) - kFace;
        Log("references " + N(static_cast<int32_t>(face->AddRef())));
        Log("the procedure at " + N(static_cast<int32_t>(U(face->AsWinProc()) - U(object))));
        for (uint32_t iid : {cITSWinProcPOVFamilyTree::kIid, cIGZWinProc::kIid, 1u, 0x999u}) {
            for (void *from : {static_cast<void *>(object), static_cast<void *>(face)}) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = CallSlot<bool>(from, 0, iid, &out);
                Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(object))) : "no, " + X(U(out))));
                Log("without out: " + N(CallSlot<bool>(from, 0, iid, static_cast<void **>(nullptr))));
                if (known) Log("references " + N(static_cast<int32_t>(face->Release())));
            }
        }
        face->Release(); // the last reference: gone
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("Create side %d: blocks left", side);
        logs[side] = gLog;
    }
    SameLogs(ctx, "Create", logs[0], logs[1]);
    Compare<Pov, PovWorld>(ctx, "QueryInterface", "interface 1", [](PovWorld &) {}, [](Subject<Pov> &tree, PovWorld &) {
        for (uint32_t iid : {cITSWinProcPOVFamilyTree::kIid, cIGZWinProc::kIid, 1u, 0x999u}) {
            for (uint32_t face : {0u, kFace}) {
                void *out = nullptr;
                const bool known = tree.CallFace<bool>(face, 0, iid, &out);
                Log("interface " + N(known) + (out ? " at " + N(static_cast<int32_t>(U(out) - U(tree.get()))) : ""));
                Log("without out " + N(tree.CallFace<bool>(face, 0, iid, static_cast<void **>(nullptr))));
            }
        }
        Log("references " + N(static_cast<int32_t>(tree.Call<uint32_t>(1))));
        Log("references " + N(static_cast<int32_t>(tree.CallFace<uint32_t>(kFace, 1))));
        Log("references " + N(static_cast<int32_t>(tree.CallFace<uint32_t>(kFace, 2))));
        Log("as a procedure at " + N(static_cast<int32_t>(tree.CallFace<uint32_t>(kFace, 3) - U(tree.get()))));
    });
}

DIFF_TEST(TSWinProcPOVFamilyTree_DeletingDestructor, 0x5d37be)
{
    PovStands stands;
    CheckDeleting<Pov>(ctx, [](Pov &tree) { tree.mTitleFormat.mString = kLongText; });
}

// Either side's constructor with either side's destructor, on a tree with something in each container.
DIFF_TEST(TSWinProcPOVFamilyTree_Lifetime, 0x5d3566) // and 0x5d36cc
{
    PovStands stands;
    CheckLifetime<Pov>(
        ctx,
        [](const Pov &tree) {
            Log("windows " + X(U(tree.mWindow)) + X(U(tree.mTreeWindow)) + X(U(tree.mCanvas.Get())) + " person " +
                X(tree.mPersonDataId) + " title '" + tree.mTitleFormat.mString + "' sizes " +
                N(static_cast<int32_t>(tree.mButtonHandlers.size())) + N(static_cast<int32_t>(tree.mPeople.size())) +
                N(static_cast<int32_t>(tree.mSiblings.size())) + N(static_cast<int32_t>(tree.mSpouses.size())) +
                N(static_cast<int32_t>(tree.mProperties.mProperties.size())));
        },
        [](Pov &tree, FamilyWorld &world) {
            tree.mTitleFormat.mString = kLongText;
            tree.mButtonHandlers.emplace(3u, nullptr);
            tree.mButtonHandlers.emplace(4u, nullptr);
            tree.mSiblings = {1, 2, 3};
            tree.mSpouses = {4};
            tree.mCanvas = world.Make<Obj>("canvas").As<ifaces::cIGZWin>();
            tree.mProperties.SetProperty(kLongText, kLongText);
            for (uint32_t id : {5u, 6u}) {
                Pov::Person &person = tree.mPeople[id];
                person.mNeighbor = world.Make<Obj>("neighbor" + X(id)).As<cITSNeighbor>();
                person.mTies = world.Make<Obj>("ties" + X(id)).As<cITSFamilyRelationship>();
                person.mWindow = world.Make<Obj>("window" + X(id)).As<ifaces::cIGZWin>();
            }
        });
}

DIFF_TEST(TSWinProcPOVFamilyTree_Person, 0x5d3770) // and 0x5d366a (the destructor)
{
    PovStands stands;
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        const auto route = [way](int bit) { return (way & bit) ? Route::kOurs : Route::kOriginal; };
        PovWorld world(ctx);
        const auto fill = [&world](Pov::Person &person, const std::string &label, int32_t value) {
            person.mNeighbor = world.Make<Obj>(label + ".neighbor").As<cITSNeighbor>();
            person.mTies = world.Make<Obj>(label + ".ties").As<cITSFamilyRelationship>();
            person.mWindow = world.Make<Obj>(label + ".window").As<ifaces::cIGZWin>();
            person.mId = static_cast<uint32_t>(value);
            person.mArea = {value + 1, value + 2, value + 3, value + 4};
        };
        gLog.clear();
        alignas(8) uint8_t memory[2][sizeof(Pov::Person)];
        Pov::Person *const people[] = {new (memory[0]) Pov::Person, new (memory[1]) Pov::Person};
        fill(*people[0], "old", 10);
        fill(*people[1], "new", 20);
        const auto assign = Body<Pov::Person *(__thiscall *)(void *, const Pov::Person *)>(ctx, route(1), 0x5d3770);
        gLogReleases = true;
        for (int again = 0; again < 2; ++again) {
            ++ctx.cases;
            if (assign(people[0], people[1]) != people[0]) ctx.Fail("the assignment answers another address");
            for (const Pov::Person *p : people) {
                Log(NameOf(U(p->mNeighbor.Get())) + " " + NameOf(U(p->mTies.Get())) + " " + NameOf(U(p->mWindow.Get())) + " " +
                    N(static_cast<int32_t>(p->mId)) + RectText(p->mArea));
            }
        }
        for (Pov::Person *person : people) Body<void(__thiscall *)(void *)>(ctx, route(2), 0x5d366a)(person);
        // Of nothing at all.
        Pov::Person *const empty = new (memory[0]) Pov::Person;
        Body<void(__thiscall *)(void *)>(ctx, route(2), 0x5d366a)(empty);
        gLogReleases = false;
        world.LogReferences();
        if (way == 0) expected = gLog;
        else SameLogs(ctx, "person, way " + N(way), expected, gLog);
    }
}

// ---- messages -------------------------------------------------------------------------------------------------------

// and 0x5d6ce7 (detached), 0x5d502b, 0x5d5d65, 0x5d5e8a, 0x5d46f8, 0x5d632f, 0x5d44cb, 0x5d4fe0, 0x5d57ed, 0x5d37e0
DIFF_TEST(TSWinProcPOVFamilyTree_Attach, 0x5d69bf)
{
    PovStands stands;
    const NamedTweak tweaks[] = {
        {"as it is", [](PovWorld &) {}},
        {"the Sim is gone", [](PovWorld &w) { w.neighborById.erase(13); }},
        {"the Sim without ties", [](PovWorld &w) { w.sims.erase(13); }},
        {"no neighbours at all", [](PovWorld &w) { w.neighborById.clear(); }},
        {"no neighbour manager", [](PovWorld &w) { w.neighborsObj = nullptr; }},
        {"no ties at all", [](PovWorld &w) { w.haveTies = false; }},
        {"no thumbnails", [](PovWorld &w) { w.haveThumbnails = false; }},
        {"no portraits", [](PovWorld &w) { w.portraitWidth = 0; }},
        {"portraits as wide as the window", [](PovWorld &w) { w.portraitWidth = 41; }},
        {"portraits that do not fit", [](PovWorld &w) { w.fits = false; }},
        {"no shadows", [](PovWorld &w) { w.haveShadowPicture = false; }},
        {"no frame", [](PovWorld &w) { w.haveFrame = false; }},
        {"an empty frame", [](PovWorld &w) { w.haveFrameImage = false; }},
        {"no portrait window", [](PovWorld &w) { w.havePortrait = false; }},
        {"no shadow window", [](PovWorld &w) { w.haveShadow = false; }},
        {"no button", [](PovWorld &w) { w.haveButton = false; }},
        {"a button that is none", [](PovWorld &w) { w.buttonHasFace = false; }},
        {"no mark", [](PovWorld &w) { w.haveMark = false; }},
        {"the mark is there already", [](PovWorld &w) { w.markShows = true; }},
        {"ghosts", [](PovWorld &w) { w.ghosts = {11, 13, 14, 17}; }},
        {"no highlight", [](PovWorld &w) { w.PutHighlightIn(nullptr); }},
        {"a highlight without a button", [](PovWorld &w) { w.highlight.children.pop_back(); }},
        {"the highlight in the dialog", [](PovWorld &w) { w.PutHighlightIn(&w.dialog); }},
        {"no title", [](PovWorld &w) { w.title.id = 0x801; }},
        {"no scroll bars", [](PovWorld &w) { w.vertical.window.id = w.horizontal.window.id = 0x801; }},
        {"no vertical scroll bar", [](PovWorld &w) { w.vertical.window.id = 0x801; }},
        {"a big window", [](PovWorld &w) { w.treeWindow.width = w.treeWindow.height = 900; }},
        {"a wide window", [](PovWorld &w) { w.treeWindow.width = 900, w.treeWindow.height = 9; }},
        {"margins", [](PovWorld &w) { w.Property("kXMargin=31"), w.Property("kYMargin=44"); }},
        {"shadow offsets", [](PovWorld &w) { w.Property("kShadowXOffset=3"), w.Property("kShadowYOffset=-2"); }},
        {"spacing and levels", [](PovWorld &w) {
             w.Property("kVerticalSpacing=61");
             w.Property("kNumLevelsRecurseAncestors=1");
             w.Property("kNumLevelsRecurseDescendants=3");
         }},
        {"in the middle already", [](PovWorld &w) {
             w.dialog.left = (1024 - 420) / 2;
             w.dialog.top = (767 - 380) / 2;
         }},
        {"in the middle but for the top", [](PovWorld &w) { w.dialog.left = (1024 - 420) / 2; }},
    };
    for (const NamedTweak &tweak : tweaks) {
        CompareTree(ctx, std::string("attach: ") + tweak.name, "attached 1",
                    [&](PovWorld &w) { SmallNeighborhood(w), tweak.tweak(w); },
                    [&](Subject<Pov> &tree, PovWorld &world) {
                        OpenTree(tree, world, kAda);
                        Log("area " + RectText(tree->mTreeArea) + " gap " + N(tree->mGenerationGap) + " levels " +
                            X(tree->mAncestorLevels) + "," + X(tree->mDescendantLevels));
                        LogTree(tree.get(), world);
                        Log("shown " + N(tree.CallFace<bool>(kFace, 4, PersonDataId(11)))); // someone else's
                        LogTree(tree.get(), world);
                        gLogReleases = true;
                        Log("detached " + N(DetachTree(tree, world)));
                        gLogReleases = false;
                        LogTree(tree.get(), world);
                    });
    }
    CompareTree(ctx, "attach: null window", "attached 1", SmallNeighborhood, [](Subject<Pov> &tree, PovWorld &) {
        WindowMessage message{};
        Log("attached " + N(tree.Call<bool>(6, static_cast<void *>(nullptr), &message)));
    });
    // In the dialog's own window, where the highlight and the title are destroyed with the rest.
    CompareTree(ctx, "attach: no tree window", "attached 1", SmallNeighborhood, [](Subject<Pov> &tree, PovWorld &world) {
        world.PutHighlightIn(nullptr);
        {
            difftest::NotCounted quiet;
            world.dialog.children.clear();
        }
        tree.CallFace<void>(kFace, 5, static_cast<void *>(nullptr), kAda);
        Log("person " + X(tree->mPersonDataId));
        Log("attached " + N(AttachTree(tree, world)));
        LogTree(tree.get(), world);
        world.dialog.Clear();
    });
}

DIFF_TEST(TSWinProcPOVFamilyTree_WindowMessages, 0x5d4949)
{
    PovStands stands;
    const auto send = [](Subject<Pov> &tree, PovWorld &world, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0,
                         int32_t param3 = 0) {
        WindowMessage message{};
        message.id = id;
        message.param1 = static_cast<int32_t>(param1);
        message.param2 = static_cast<int32_t>(param2);
        message.param3 = param3;
        Log("message " + X(id) + " " + X(param1) + " " + X(param2) + ": " +
            N(tree.Call<bool>(3, &world.dialog, &message)));
    };
    CompareTree(ctx, "messages", "message", SmallNeighborhood, [&](Subject<Pov> &tree, PovWorld &world) {
        OpenTree(tree, world, kAda);
        send(tree, world, WindowMessage::kKeyDown, 0x1b);
        send(tree, world, WindowMessage::kKeyDown, 0x1c);
        send(tree, world, WindowMessage::kFocusGained);
        send(tree, world, WindowMessage::kCommand, 0x1b);
        send(tree, world, 0x777);
        for (int32_t place : {0, 35, -20}) {
            send(tree, world, Pov::kScrollBarMoved, 0x1b, Pov::kVerticalScrollBar, place);
            send(tree, world, Pov::kScrollBarMoved, 0x1b, Pov::kHorizontalScrollBar, place + 3);
            send(tree, world, Pov::kScrollBarMoved, Pov::kVerticalScrollBar, 0x0d29fea9, place);
        }
        Log(world.dialog.State());
    });
    const struct {
        int32_t dx, dy;
    } places[] = {{0, 0}, {3, 0}, {0, 4}, {5, 6}};
    for (const auto &place : places) {
        CompareTree(ctx, "paint " + N(place.dx) + "," + N(place.dy), "message", SmallNeighborhood,
                    [&](Subject<Pov> &tree, PovWorld &world) {
                        OpenTree(tree, world, kAda);
                        world.dialog.left += place.dx, world.dialog.top += place.dy;
                        for (int again = 0; again < 2; ++again) {
                            send(tree, world, cGZWinGen::kPaintMessage);
                            Log(N(world.dialog.left) + "," + N(world.dialog.top));
                        }
                    });
    }
}

DIFF_TEST(TSWinProcPOVFamilyTree_Commands, 0x5d6ba9) // and 0x5d6cc9 (folded), 0x5d5d44, 0x5d100e
{
    PovStands stands;
    const auto command = [](Subject<Pov> &tree, PovWorld &world, uint32_t id, uint32_t param2) {
        WindowMessage message = Command(id, param2);
        Log("command " + X(id) + " " + X(param2) + ": " + N(tree.Call<bool>(13, &world.dialog, &message)));
    };
    const NamedTweak tweaks[] = {
        {"as it is", [](PovWorld &) {}},
        {"no highlight", [](PovWorld &w) { w.PutHighlightIn(nullptr); }},
        {"a highlight without a button", [](PovWorld &w) { w.highlight.children.pop_back(); }},
    };
    for (const NamedTweak &tweak : tweaks) {
        CompareTree(ctx, std::string("commands: ") + tweak.name, "command",
                    [&](PovWorld &w) { SmallNeighborhood(w), tweak.tweak(w); },
                    [&](Subject<Pov> &tree, PovWorld &world) {
                        command(tree, world, Pov::kButtonClicked, PersonDataId(11)); // not attached yet
                        OpenTree(tree, world, kAda);
                        for (uint32_t button : {uint32_t{Pov::kPersonButton}, uint32_t{Pov::kCancelButton}, PersonDataId(11),
                                                PersonDataId(17), uint32_t{Pov::kPersonButton}, 0x99u, 0u, kAda}) {
                            command(tree, world, Pov::kButtonClicked, button);
                            LogTree(tree.get(), world);
                        }
                        command(tree, world, 0x287259f7, PersonDataId(11));
                        WindowMessage direct = Command(0, PersonDataId(12));
                        Log("direct " + N(tree.Call<bool>(25, &world.dialog, &direct)));
                        // A button of the test's, with the cancel button's handler.
                        for (uint32_t id : {0x77u, 0x78u, 0x77u}) {
                            Member<void>(ctx, tree.route, 0x5d5d44, tree.get(), id,
                                         tree->mButtonHandlers.at(Pov::kCancelButton));
                            Log("handlers " + N(static_cast<int32_t>(tree->mButtonHandlers.size())));
                            command(tree, world, Pov::kButtonClicked, id);
                        }
                    });
    }
}

// ---- the portraits --------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcPOVFamilyTree_FillPersonWindow, 0x5d632f) // and 0x5d46f8
{
    PovStands stands;
    for (uint32_t seed : fuzz::Seeds(40)) {
        CompareTree(ctx, "fill " + N(static_cast<int32_t>(seed)), "filled",
                    [&](PovWorld &w) {
                        SmallNeighborhood(w);
                        Draw draw(seed);
                        Vary(draw, w);
                        for (bool *have : {&w.haveFrame, &w.haveFrameImage, &w.havePortrait, &w.haveShadow, &w.haveButton,
                                           &w.buttonHasFace, &w.haveMark, &w.haveShadowPicture, &w.fits}) {
                            *have = !draw.OneIn(8);
                        }
                    },
                    [&](Subject<Pov> &tree, PovWorld &world) {
                        OpenTree(tree, world, kAda);
                        Draw draw(seed + 5000);
                        for (int round = 0; round < 6; ++round) {
                            const uint32_t id = PersonDataId(static_cast<uint32_t>(draw.In(11, 19)));
                            Pov::Person &person = tree->mPeople.at(id);
                            const int32_t x = draw.OneIn(4) ? -1 : draw.In(-60, 60);
                            const int32_t y = draw.OneIn(4) ? -1 : draw.In(-60, 60);
                            auto *const window = Member<Pane *>(ctx, tree.route, 0x5d46f8, tree.get(), &person, x, y);
                            Log("filled " + window->State() + " sizes " + N(tree->mPersonWidth) + "x" +
                                N(tree->mPersonHeight));
                            Pane &own = world.Make<Pane>("own", 0x902u);
                            world.FillPerson(own, "own");
                            Member<void>(ctx, tree.route, 0x5d632f, tree.get(), &person, &own);
                            Log("filled " + own.State());
                        }
                        Member<void>(ctx, tree.route, 0x5d632f, tree.get(), static_cast<void *>(nullptr), &world.owner);
                        Member<void>(ctx, tree.route, 0x5d632f, tree.get(), &tree->mPeople.at(kAda),
                                     static_cast<void *>(nullptr));
                    });
    }
}

DIFF_TEST(TSWinProcPOVFamilyTree_MakeGray, 0x5d44cb)
{
    PovStands stands;
    const auto original = Body<bool(__cdecl *)(void *)>(ctx, Route::kOriginal, 0x5d44cb);
    const auto ours = Body<bool(__cdecl *)(void *)>(ctx, Route::kOurs, 0x5d44cb);
    int transparent = 0;
    for (uint32_t seed : fuzz::Seeds(60)) {
        PovWorld world(ctx);
        Draw draw(seed);
        const auto width = static_cast<uint32_t>(draw.In(0, 12)), height = static_cast<uint32_t>(draw.In(0, 12));
        PixelPicture first("picture", width, height), second("picture", width, height);
        first.locks = second.locks = !draw.OneIn(6);
        for (uint32_t &pixel : first.pixels) {
            pixel = draw.engine();
            if (draw.OneIn(4)) pixel &= 0xffffffu;
            if (draw.OneIn(6)) pixel = pixel >> 24 << 24 | 0x010101u * (pixel & 0xff); // gray already
            if (pixel >> 24 == 0) ++transparent;
        }
        second.pixels = first.pixels;
        gLog.clear();
        Log("gray " + N(original(&first)));
        std::vector<std::string> expected;
        expected.swap(gLog);
        Log("gray " + N(ours(&second)));
        SameLogs(ctx, "gray " + N(static_cast<int32_t>(seed)), expected, gLog);
        ++ctx.cases;
        if (first.pixels != second.pixels) ctx.Fail("gray %u: other pixels", seed);
    }
    fuzz::RequireOccurred(ctx, "a transparent pixel", transparent);
    ++ctx.cases;
    if (original(nullptr) || ours(nullptr)) ctx.Fail("a missing picture is made gray");
}

DIFF_TEST(TSWinProcPOVFamilyTree_CanvasVisitors, 0x5d4fe0) // and 0x5d57ed
{
    PovStands stands;
    for (uint32_t seed : fuzz::Seeds(60)) {
        std::vector<std::string> expected;
        for (Route route : {Route::kOriginal, Route::kOurs}) {
            PovWorld world(ctx);
            Draw draw(seed);
            Pane parent("parent", 1), child("child", 2);
            gLog.clear();
            for (uint32_t rva : {0x5d4fe0u, 0x5d57edu}) {
                for (Pane *pane : {&parent, &child}) {
                    pane->left = draw.In(-90, 90), pane->top = draw.In(-90, 90);
                    pane->width = draw.In(0, 120), pane->height = draw.In(0, 120);
                }
                const auto visit = Body<bool(__cdecl *)(void *, uint32_t, void *, void *)>(ctx, route, rva);
                Log("visited " + N(visit(&parent, 2, &child, nullptr)));
                Log(parent.State() + child.State());
            }
            if (route == Route::kOriginal) expected = gLog;
            else SameLogs(ctx, "visitors " + N(static_cast<int32_t>(seed)), expected, gLog);
        }
    }
}
