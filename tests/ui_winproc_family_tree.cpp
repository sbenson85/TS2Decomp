// Differential tests for cTSWinProcFamilyTree (0xa4 bytes, vtables 0xddaad8 and +8 0xddab48; docs/subsystems/ui-game.md):
// its life, messages, buttons, drag and drop, and its free functions (src/ui/FamilyTreeParts.h). The ties and the layout
// are in ui_winproc_family_tree_layout.cpp, the relationship dialog in ui_winproc_family_tree_rel_dialog.cpp.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h). Functions that are no slots are called at their RVA on the
// original's object and through the hook row's replacement on ours.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked. Their answers show
//     in what the code does. All functions here.
//   - 0x5cdba9 (the constructor) leaves +0x0c to +0x1b (mTreeArea) and +0x98 to +0x9f (the portrait's size) unset: no
//     store to them before its `ret`. Compared once Init (0x5d10f9) and a portrait (0x5cf62b) set them.
#include "ui_winproc_family_tree_fx.h"
#include "vt_pairs.h"

#include "gz/cIGZWinProc.h"
#include "rz/cRZVariant.h"
#include "ui/cGZWinGen.h"

#include <functional>
#include <new>

using namespace famtree;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFamilyTree+0", Tree::kOriginalVTable, &Tree::OwnVTable},
    {"cTSWinProcFamilyTree+8", Tree::kOriginalFaceVTable, &Tree::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

struct NamedTweak {
    const char *name;
    std::function<void(FamilyWorld &)> tweak;
};

constexpr char kLongText[] = "a text too long for the string's own buffer";

} // namespace

// ---- life -----------------------------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcFamilyTree_Create, 0x5d0f28) // and 0x5d1312 (QueryInterface)
{
    FamilyStands stands;
    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        FamilyWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        cITSWinProcFamilyTree *const face =
            Body<cITSWinProcFamilyTree *(__cdecl *)()>(ctx, side == 0 ? Route::kOriginal : Route::kOurs, 0x5d0f28)();
        auto *const object = reinterpret_cast<uint8_t *>(face) - kFace;
        Log("references " + N(static_cast<int32_t>(face->AddRef())));
        Log("the procedure at " + N(static_cast<int32_t>(U(face->AsWinProc()) - U(object))));
        for (uint32_t iid : {cITSWinProcFamilyTree::kIID, cIGZWinProc::kIid, 1u, 0x999u}) {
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
    Compare<Tree, FamilyWorld>(ctx, "QueryInterface", "interface 1", [](FamilyWorld &) {}, [](Subject<Tree> &tree, FamilyWorld &) {
        for (uint32_t iid : {cITSWinProcFamilyTree::kIID, cIGZWinProc::kIid, 1u, 0x999u}) {
            void *out = nullptr;
            const bool known = tree.Call<bool>(0, iid, &out);
            Log("interface " + N(known) + (out ? " at " + N(static_cast<int32_t>(U(out) - U(tree.get()))) : ""));
            Log("without out " + N(tree.Call<bool>(0, iid, static_cast<void **>(nullptr))));
        }
        Log("references " + N(static_cast<int32_t>(tree.Call<uint32_t>(1))));
    });
}

DIFF_TEST(TSWinProcFamilyTree_DeletingDestructor, 0x5cdf3d)
{
    FamilyStands stands;
    CheckDeleting<Tree>(ctx, [](Tree &tree) { tree.mUnidentifiedText.mString = kLongText; });
}

// Either side's constructor with either side's destructor, on a tree with something in each container.
DIFF_TEST(TSWinProcFamilyTree_Lifetime, 0x5cdba9) // and 0x5cdd7e
{
    FamilyStands stands;
    CheckLifetime<Tree>(
        ctx,
        [](const Tree &tree) {
            Log("windows " + X(U(tree.mWindow)) + X(U(tree.mTreeWindow)) + X(U(tree.mOwner)) + " flags " + N(tree.mCenter) +
                N(tree.mDraggable) + N(tree.mFitWindow) + N(tree.mEditing) + " selected " + X(tree.mSelected) + " sizes " +
                N(static_cast<int32_t>(tree.mButtonHandlers.size() + tree.mPeople.size() + tree.mBands.size())) +
                " filter " + X(U(tree.mDragFilter.Get())) + " text '" + tree.mUnidentifiedText.mString + "'");
        },
        [](Tree &tree, FamilyWorld &world) {
            tree.mUnidentifiedText.mString = kLongText;
            tree.mButtonHandlers.emplace(3u, nullptr);
            tree.mButtonHandlers.emplace(4u, nullptr);
            tree.mBands.push_back({1, 2, 3, 4});
            for (uint32_t id : {5u, 6u}) {
                Tree::Person &person = tree.mPeople[id];
                person.mName.mString = kLongText;
                person.mPortrait = world.Make<Obj>("portrait" + X(id)).As<cIGZBuffer>();
                person.mWindow = world.Make<Obj>("window" + X(id)).As<ifaces::cIGZWin>();
                person.mTies = new cTSFamilyRelationship;
            }
            tree.mDragFilter = new cTSWinDragAndDropMessageFilter;
        });
}

DIFF_TEST(TSWinProcFamilyTree_Person, 0x5cdca7) // and 0x5cde4e, 0x5cdec0
{
    FamilyStands stands;
    std::vector<std::string> expected;
    for (int way = 0; way < 8; ++way) {
        const auto route = [way](int bit) { return (way & bit) ? Route::kOurs : Route::kOriginal; };
        FamilyWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[2][sizeof(Tree::Person)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        Tree::Person *people[2];
        for (int i = 0; i < 2; ++i) {
            people[i] = Body<Tree::Person *(__thiscall *)(void *)>(ctx, route(1), 0x5cdca7)(memory[i]);
            ++ctx.cases;
            if (U(people[i]) != U(memory[i])) ctx.Fail("the constructor answers another address");
        }
        const auto log = [](const Tree::Person &p) {
            Log(X(p.mId) + " " + N(p.mAge) + " " + N(p.mGender) + " " + N(static_cast<int32_t>(p.mSpecies)) + " '" +
                p.mName.mString + "' " + NameOf(U(p.mPortrait.Get())) + " " + NameOf(U(p.mWindow.Get())) + " " +
                TiesText(p.mTies.Get()) + RectText(p.mSiblingsArea) + RectText(p.mCoupleArea));
        };
        log(*people[0]);
        Tree::Person &source = *people[1];
        source.mId = 7, source.mAge = -8, source.mGender = 9, source.mSpecies = 10;
        source.mName.mString = kLongText;
        source.mPortrait = world.Make<Obj>("portrait").As<cIGZBuffer>();
        source.mWindow = world.Make<Obj>("window").As<ifaces::cIGZWin>();
        source.mTies = new cTSFamilyRelationship;
        source.mTies->SetTie(kFamilyTieSpouse, 21);
        source.mSiblingsArea = {11, 12, 13, 14};
        source.mCoupleArea = {15, 16, 17, 18};
        people[0]->mPortrait = world.Make<Obj>("oldPortrait").As<cIGZBuffer>();
        people[0]->mWindow = world.Make<Obj>("oldWindow").As<ifaces::cIGZWin>();
        const auto assign = Body<Tree::Person *(__thiscall *)(void *, const Tree::Person *)>(ctx, route(2), 0x5cdec0);
        gLogReleases = true;
        for (int again = 0; again < 2; ++again) {
            ++ctx.cases;
            if (assign(people[0], &source) != people[0]) ctx.Fail("the assignment answers another address");
            log(*people[0]);
        }
        for (Tree::Person *person : people) Body<void(__thiscall *)(void *)>(ctx, route(4), 0x5cde4e)(person);
        gLogReleases = false;
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("person: blocks left (way %d)", way);
        if (way == 0) expected = gLog;
        else SameLogs(ctx, "person, way " + N(way), expected, gLog);
    }
}

// ---- messages -------------------------------------------------------------------------------------------------------

// and 0x5d2a76, 0x5d330d, 0x5d2023, 0x5d1f0e, 0x5cf62b, 0x5cdb65
DIFF_TEST(TSWinProcFamilyTree_InitAndAttach, 0x5d10f9)
{
    FamilyStands stands;
    const NamedTweak tweaks[] = {
        {"as it is", [](FamilyWorld &) {}},
        {"an unknown Sim", [](FamilyWorld &w) {
             w.sims.erase(15);
             w.neighborById.erase(15);
         }},
        {"a Sim without ties", [](FamilyWorld &w) { w.sims.erase(15); }},
        {"no portraits", [](FamilyWorld &w) { w.portraitWidth = 0; }},
        {"portraits that do not fit", [](FamilyWorld &w) { w.fits = false; }},
        {"no portrait mask", [](FamilyWorld &w) { w.havePersonMask = false; }},
        {"no portrait window", [](FamilyWorld &w) { w.havePersonPortrait = false; }},
        {"no drag manager", [](FamilyWorld &w) { w.haveDragManager = false; }},
        {"no buttons and no background", [](FamilyWorld &w) { w.dialog.children = {&w.treeWindow}; }},
        {"a big window", [](FamilyWorld &w) { w.treeWindow.width = w.treeWindow.height = 900; }},
        {"a small window", [](FamilyWorld &w) { w.treeWindow.width = w.treeWindow.height = 9; }},
        {"in the middle already", [](FamilyWorld &w) {
             w.dialog.left = (1024 - 420) / 2;
             w.dialog.top = (767 - 380) / 2;
         }},
        {"in the middle but for the top", [](FamilyWorld &w) { w.dialog.left = (1024 - 420) / 2; }},
        {"negative attributes", [](FamilyWorld &w) { w.sims[15]->age = -2, w.sims[15]->gender = -3; }},
    };
    for (const NamedTweak &tweak : tweaks) {
        for (int flags = 0; flags < 4; ++flags) {
            CompareTree(ctx, std::string("attach: ") + tweak.name + N(flags), "attached 1",
                        [&](FamilyWorld &w) { SmallFamily(w), tweak.tweak(w); },
                        [&](Subject<Tree> &tree, FamilyWorld &world) {
                            InitTree(tree, world, kSmallFamily, flags & 1, flags & 2);
                            LogTree(tree.get(), world);
                            Log("attached " + N(AttachTree(tree, world)));
                            LogTree(tree.get(), world);
                            tree.CallFace<void>(kFace, 6); // once more
                            LogTree(tree.get(), world);
                            gLogReleases = true;
                            Log("detached " + N(DetachTree(tree, world)));
                            gLogReleases = false;
                            LogTree(tree.get(), world);
                        });
        }
    }
    CompareTree(ctx, "attach: null window", "attached 1", SmallFamily, [](Subject<Tree> &tree, FamilyWorld &) {
        WindowMessage message{};
        Log("attached " + N(tree.Call<bool>(6, static_cast<void *>(nullptr), &message)));
    });
    // In the dialog's own window, and other people afterwards.
    CompareTree(ctx, "init: no tree window", "second", SmallFamily, [](Subject<Tree> &tree, FamilyWorld &world) {
        {
            difftest::NotCounted quiet;
            world.dialog.children.clear();
        }
        Log("attached " + N(AttachTree(tree, world)));
        LogTree(tree.get(), world);
        InitTree(tree, world, kSmallFamily, true, true, false);
        tree.CallFace<void>(kFace, 6);
        LogTree(tree.get(), world);
        InitTree(tree, world, {12, 12, 11}, true, true, false);
        LogTree(tree.get(), world);
        InitTree(tree, world, {}, false, false, false);
        Log("second");
        tree.CallFace<void>(kFace, 6);
        LogTree(tree.get(), world);
        world.dialog.Clear();
    });
    CompareTree(ctx, "clear", "cleared", SmallFamily, [](Subject<Tree> &tree, FamilyWorld &world) {
        OpenTree(tree, world);
        tree->mSelected = 11;
        tree.CallFace<void>(kFace, 7);
        Log("cleared");
        LogTree(tree.get(), world);
    });
}

DIFF_TEST(TSWinProcFamilyTree_WindowMessages, 0x5cfc0d)
{
    FamilyStands stands;
    const auto send = [](Subject<Tree> &tree, FamilyWorld &world, uint32_t id, int32_t param1) {
        WindowMessage message{};
        message.id = id;
        message.param1 = param1;
        Log("message " + X(id) + " " + N(param1) + ": " + N(tree.Call<bool>(3, &world.dialog, &message)));
    };
    CompareTree(ctx, "messages", "message", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
        OpenTree(tree, world);
        send(tree, world, WindowMessage::kKeyDown, 0x1b);
        send(tree, world, WindowMessage::kKeyDown, 0x1c);
        send(tree, world, WindowMessage::kFocusGained, 0);
        send(tree, world, WindowMessage::kCommand, 0x1b);
        send(tree, world, 0x777, 0);
    });
    const struct {
        int32_t dx, dy, x, y;
        bool fit;
    } growths[] = {{0, 0, 0, 0, true}, {31, 0, 0, 0, true}, {0, 17, 0, 0, true},   {-31, -17, 0, 0, true},
                   {0, 0, 5, 0, true}, {0, 0, 0, 6, true},  {31, 17, 3, 4, false}, {30, 20, 2, 1, true}};
    for (const auto &growth : growths) {
        for (int have = 0; have < 3; ++have) {
            CompareTree(ctx, "paint " + N(growth.dx) + "," + N(growth.dy), "message", SmallFamily,
                        [&](Subject<Tree> &tree, FamilyWorld &world) {
                            OpenTree(tree, world);
                            {
                                difftest::NotCounted quiet;
                                if (have == 1) world.dialog.children = {&world.treeWindow, &world.cancel, &world.background};
                                if (have == 2) world.dialog.children = {&world.treeWindow};
                            }
                            tree->mFitWindow = growth.fit;
                            send(tree, world, cGZWinGen::kPaintMessage, 0);
                            world.treeWindow.width += growth.dx, world.treeWindow.height += growth.dy;
                            world.treeWindow.left += growth.x, world.treeWindow.top += growth.y;
                            for (int again = 0; again < 2; ++again) {
                                send(tree, world, cGZWinGen::kPaintMessage, 0);
                                LogTree(tree.get(), world);
                            }
                        });
        }
    }
}

DIFF_TEST(TSWinProcFamilyTree_Commands, 0x5d327b) // and 0x5d3157, 0x5d1f1a, 0x5d1ea7, 0x5d101d, 0x5d100e
{
    FamilyStands stands;
    const auto command = [](Subject<Tree> &tree, FamilyWorld &world, uint32_t id, uint32_t param2) {
        WindowMessage message = Command(id, param2);
        Log("command " + X(id) + " " + X(param2) + ": " + N(tree.Call<bool>(13, &world.dialog, &message)));
    };
    for (int owned = 0; owned < 2; ++owned) {
        CompareTree(ctx, "commands, owner " + N(owned), "command", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
            command(tree, world, Tree::kButtonClicked, 11); // not attached yet
            OpenTree(tree, world);
            if (!owned) tree->mOwner = nullptr;
            for (uint32_t button : {uint32_t{Tree::kAcceptButton}, uint32_t{Tree::kCancelButton}, 11u, 99u, 14u, 0u}) {
                command(tree, world, Tree::kButtonClicked, button);
                Log("selected " + X(tree->mSelected));
            }
            command(tree, world, Tree::kRebuildTree, 5);
            command(tree, world, 0x287259f7, 11);
            WindowMessage direct = Command(0, 12);
            Log("direct " + N(tree.Call<bool>(25, &world.dialog, &direct)));
            Log("editing " + N(tree.Call<bool>(26)));
            for (uint32_t id : {13u, 99u}) {
                Log("select " + N(tree.CallFace<bool>(kFace, 4, id)) + X(tree->mSelected));
                Log("select " + N(Member<bool>(ctx, tree.route, 0x5d1f1a, tree.get(), id + 1)) + X(tree->mSelected));
            }
            // A button of the test's: the accept handler under another id, then the cancel handler in its place.
            Member<void>(ctx, tree.route, 0x5d1ea7, tree.get(), 0x77u, tree->mButtonHandlers.at(Tree::kAcceptButton));
            command(tree, world, Tree::kButtonClicked, 0x77);
            Member<void>(ctx, tree.route, 0x5d1ea7, tree.get(), 0x77u, tree->mButtonHandlers.at(Tree::kCancelButton));
            Log("handlers " + N(static_cast<int32_t>(tree->mButtonHandlers.size())));
            command(tree, world, Tree::kButtonClicked, 0x77);
            Member<void>(ctx, tree.route, 0x5d101d, tree.get(), &world.dialog, 1u);
        });
    }
}

// ---- drag and drop --------------------------------------------------------------------------------------------------

namespace {

using HandlerFn = cTSWinDragAndDropMessageFilter::HandlerFn;
constexpr uint32_t kDragStarted = 0x5d0235, kDragDropped = 0x5cff7f, kDragCanceled = 0x5cff60, kDragEntered = 0x5d001b,
                   kDragExited = 0x5d00ed, kMouseOver = 0x5d017f;

Pane *ButtonOf(Tree *tree, uint32_t id)
{
    Pane *const window = reinterpret_cast<Pane *>(tree->mPeople.at(id).mWindow.Get());
    return static_cast<Pane *>(window->Find(Tree::kPersonButton, true)->win);
}

} // namespace

DIFF_TEST(TSWinProcFamilyTree_DragHandlers, 0x5d0235) // and 0x5cff7f, 0x5cff60, 0x5d001b, 0x5d00ed, 0x5d017f, 0x743492
{
    FamilyStands stands;
    CompareTree(ctx, "drag", "handled 1", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
        OpenTree(tree, world);
        // Two portraits and a window that is none.
        Pane *const windows[] = {ButtonOf(tree.get(), 13), ButtonOf(tree.get(), 14), &world.background};
        // Through the filter, as the window manager sends them, and straight to the functions.
        const std::pair<uint32_t, uint32_t> messages[] = {{cGZWinDragAndDropManager::kMsgDragStarted, kDragStarted},
                                                          {cGZWinDragAndDropManager::kMsgDragMove, 0},
                                                          {cGZWinDragAndDropManager::kMsgDragEnter, kDragEntered},
                                                          {cGZWinDragAndDropManager::kMsgDragExit, kDragExited},
                                                          {cGZWinDragAndDropManager::kMsgDragCanceled, kDragCanceled},
                                                          {cGZWinDragAndDropManager::kMsgDragDropped, kDragDropped},
                                                          {WindowMessage::kMouseEnter, kMouseOver},
                                                          {WindowMessage::kMouseExit, kMouseOver},
                                                          {0x1234, kMouseOver}};
        for (const auto &[id, rva] : messages) {
            const bool isMouse = rva == kMouseOver;
            for (Pane *source : {windows[0], windows[2]}) {
                for (Pane *target : windows) {
                    for (Pane *window : windows) {
                        if (isMouse && (source != windows[0] || target != windows[1])) continue;
                        cGZWinDragData drag;
                        drag.mSourceWin = source->As<ifaces::cIGZWin>();
                        drag.mTargetWin = target->As<ifaces::cIGZWin>();
                        for (int editing = 0; editing < 2; ++editing) {
                            tree->mEditing = editing != 0;
                            cTSWinDragAndDropMessageFilter::Message message{id, isMouse ? nullptr : &drag, {}};
                            Log("send " + X(id) + " to " + window->name + " from " + source->name + " over " + target->name);
                            Log("handled " + N(tree->mDragFilter->FilterMessage(window, &message)) + ", editing " +
                                N(tree->mEditing));
                            if (!rva) continue;
                            tree->mEditing = editing != 0;
                            Log("direct " + N(Body<HandlerFn>(ctx, tree.route, rva)(window, &message, tree.get())) +
                                ", editing " + N(tree->mEditing) + " buffers " + NameOf(U(drag.mDragBuffer.Get())) + " " +
                                NameOf(U(drag.mDropBuffer.Get())));
                        }
                    }
                }
            }
        }
    });
    const NamedTweak tweaks[] = {
        {"no copy", [](FamilyWorld &w) { w.copies = false; }},
        {"no drawing", [](FamilyWorld &w) { w.haveDrawContext = false; }},
        {"no portrait window", [](FamilyWorld &w) { w.havePersonPortrait = false; }},
        {"no portrait", [](FamilyWorld &w) { w.havePersonMask = false, w.fits = false; }},
        {"no context", [](FamilyWorld &) {}},
    };
    for (const NamedTweak &tweak : tweaks) {
        CompareTree(ctx, std::string("drag: ") + tweak.name, "direct 0", [&](FamilyWorld &w) { SmallFamily(w), tweak.tweak(w); },
                    [&](Subject<Tree> &tree, FamilyWorld &world) {
                        OpenTree(tree, world);
                        cGZWinDragData drag;
                        drag.mSourceWin = ButtonOf(tree.get(), 13)->As<ifaces::cIGZWin>();
                        cTSWinDragAndDropMessageFilter::Message message{cGZWinDragAndDropManager::kMsgDragStarted, &drag, {}};
                        const bool noContext = std::strcmp(tweak.name, "no context") == 0;
                        void *const context = noContext ? nullptr : tree.get();
                        Log("direct " + N(Body<HandlerFn>(ctx, tree.route, kDragStarted)(nullptr, &message, context)) +
                            " editing " + N(tree->mEditing) + " " + NameOf(U(drag.mDragBuffer.Get())));
                        Log("canceled " + N(Body<HandlerFn>(ctx, tree.route, kDragCanceled)(nullptr, &message, context)) +
                            " editing " + N(tree->mEditing));
                        if (noContext) {
                            // Dropped on another window than the one told, without a tree.
                            Log("dropped " + N(Body<HandlerFn>(ctx, tree.route, kDragDropped)(&world.owner, &message, context)));
                        }
                        cTSWinDragAndDropMessageFilter::Message over{WindowMessage::kMouseEnter, nullptr, {}};
                        const auto mouse = Body<HandlerFn>(ctx, tree.route, kMouseOver);
                        Log("over " + N(mouse(&world.background, &over, context)) + N(mouse(nullptr, &over, tree.get())));
                    });
    }
    CompareTree(ctx, "drag: no frame picture", "direct 0", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
        OpenTree(tree, world);
        Pane *const button = ButtonOf(tree.get(), 13);
        static_cast<PaneBitmap *>(button->parent->win->Find(Tree::kPersonFrame, false))->image = nullptr;
        cGZWinDragData drag;
        drag.mSourceWin = button->As<ifaces::cIGZWin>();
        cTSWinDragAndDropMessageFilter::Message message{cGZWinDragAndDropManager::kMsgDragStarted, &drag, {}};
        Log("direct " + N(Body<HandlerFn>(ctx, tree.route, kDragStarted)(nullptr, &message, tree.get())));
    });
}

DIFF_TEST(TSWinProcFamilyTree_SetEditing, 0x5d2001) // and 0x5ce328
{
    FamilyStands stands;
    CompareTree(ctx, "editing", "relate 1", SmallFamily, [&](Subject<Tree> &tree, FamilyWorld &world) {
        OpenTree(tree, world);
        for (bool editing : {true, false}) {
            for (Pane *source : {&world.owner, static_cast<Pane *>(nullptr)}) {
                tree->mEditing = !editing;
                tree.CallFace<void>(kFace, 8, Junk(editing), source);
                Log("editing " + N(tree->mEditing) + N(tree.Call<bool>(26)));
            }
        }
        for (uint32_t first : {11u, 99u}) {
            for (uint32_t second : {12u, 98u}) Log("relate " + N(tree.CallFace<bool>(kFace, 10, first, second)));
        }
    });
}
