// Differential tests for the buy mode's panel (docs/subsystems/ui-game/inventory-and-catalogs.md, "The buy mode's panel"):
//   - cTSWinProcBuyPanel (0xa0 bytes, vtables 0xde4e5c, +8 0xde4ec4, +0x14 0xde4f08, +0x18 0xde4f18): what it is told, and the
//     tools. Its tabs and pages are in tests/ui_winproc_buy_panel_sorts.cpp.
//
// A scenario runs on an object the original's constructor made, on ours, and on ours with the image's tables and the hook
// rows in them (tests/ui_vacation_dialogs_fx.h); functions that are no slots are the original's code or what their hook row
// installs. tests/ui_winproc_buy_panel_fx.h says what is compared.
//
// Slots: 0 0x639a34, 5 0x638479, 6 0x63cbbe, 7 0x63d7fc, 13 0x63d782; at +8 slots 3 0x63849b, 4 0x639a89; at +0x18 slot 3
// 0x63852f.
//
// Narrowings:
//   - 0x6381cd: the head of the message set (+0x20, made at 0x63821b) is a node of its own on each side; the ids in it are
//     compared instead. The original leaves +0x9c unset (0x638313 is the last store).
//   - 0x63852f: with a window, which 0x6385ec asks unchecked.
//   - 0x639845: with a toolbar, which 0x639869 asks unchecked. Its result isn't compared: 0x63d7f7 returns true whatever it is.
#include "ui_winproc_buy_panel_fx.h"

using namespace buyfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcBuyPanel+0", BuyPanel::kOriginalVTable, &BuyPanel::OwnVTable},
    {"cTSWinProcBuyPanel+8", BuyPanel::kOriginalFaceVTable, &BuyPanel::OwnFaceVTable},
    {"cTSWinProcBuyPanel+20", BuyPanel::kOriginalBuyPanelVTable, &BuyPanel::OwnBuyPanelVTable},
    {"cTSWinProcBuyPanel+24", BuyPanel::kOriginalTargetVTable, &BuyPanel::OwnTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Variant = std::pair<const char *, Tweak>;

constexpr uint32_t kMessageServer2Cell = 0x10f519c;

const Tweak kNoToolbar = [](BuyWorld &w) { w.cells.Set(0x10cc28c, nullptr); };

WindowMessage Command(uint32_t command, uint32_t param2, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.param1 = static_cast<int32_t>(command);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return message;
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_Construct, 0x6381cd) // and 0x638329, 0x638479
{
    BuyStands stands;
    CheckConstructor<BuyPanel>(ctx, 0x6381cd, 0x638329, {0x20, 0x9c});
    CheckDeleting<BuyPanel>(ctx, 5, [](BuyPanel &) {});
    CompareBuy(ctx, "message ids", "id 0xccede8da", kAsItIs, [](Calls &call) {
        for (uint32_t id : call.subject->mMessageIds) Log("id " + X(id));
        call.subject->mIsToolIdle = false;
        LogState(call);
    });
    CompareBuy(ctx, "the destructor lets go", "collections released", kAsItIs, [](Calls &call) {
        call.Attach(&call.world.window);
        gLogReleases = true;
    });
}

DIFF_TEST(TSBuyPanel_Create, 0x6397ff)
{
    BuyStands stands;
    BuyWorld world(ctx);
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        shape::DeleteRecorder deletes;
        auto *const face = static_cast<uint8_t *>(CallFree<void *>(ctx, route, 0x6397ff));
        ++ctx.cases;
        const vtpair::Side side = route == Route::kOriginal ? vtpair::Side::Original : vtpair::Side::Ours;
        if (!face || !vtpair::IsTableOf(vtpair::WordAt(face, 0), side, 0xde4f08) ||
            !vtpair::IsTableOf(vtpair::WordAt(face - 0x14, 0), side, 0xde4e5c)) {
            ctx.Fail("Create (%s): not a panel's face", RouteName(route));
            continue;
        }
        const uint32_t added = CallSlot<uint32_t>(face, 1);
        deletes.Begin();
        const uint32_t left = CallSlot<uint32_t>(face, 2);
        deletes.End();
        ++ctx.cases;
        if (added != 1 || left != 0 || deletes.Count() == 0 || !deletes.Is(deletes.Count() - 1, face - 0x14, 0xa0))
            ctx.Fail("Create (%s): %u references, then %u, %zu blocks deleted", RouteName(route), added, left,
                     static_cast<size_t>(deletes.Count()));
        deletes.Release();
    }
}

DIFF_TEST(TSBuyPanel_QueryInterface, 0x639a34)
{
    BuyStands stands;
    CompareBuy(ctx, "interfaces", "0x37d98e44 1 +0x14", kAsItIs, [](Calls &call) {
        call.Interfaces({0u, 8u, 0x14u, 0x18u}, {0x37d98e44u, 0xcbb39432u, 1u, 0x22e85d8eu, 0x37e17d16u, 0u});
    });
}

DIFF_TEST(TSBuyPanel_Attach, 0x63cbbe) // and 0x63d7fc
{
    BuyStands stands;
    const Variant variants[] = {
        {"as it is", kAsItIs},
        {"remembered",
         [](BuyWorld &w) {
             for (uint32_t i = 0; i < 16; ++i) w.remembered[0xcdb065b0 + i] = 0x100 + i;
         }},
        {"no state", [](BuyWorld &w) { w.stateObj = nullptr; }},
        {"no places", [](BuyWorld &w) { w.window.children.clear(); }},
    };
    for (const auto &[what, tweak] : variants) {
        CompareBuy(ctx, what, "attached 1", tweak, [](Calls &call) {
            Log("attached " + N(call.Attach(&call.world.window)));
            const BuyPanel &panel = *call.subject.get();
            for (const BuyPanel::Background *background : {&panel.mHome, &panel.mBusiness})
                for (const auto *part : {&background->mCap, &background->mStrip, &background->mFunctionStart,
                                         &background->mCollectionStart, &background->mRoomStart, &background->mCommunityStart})
                    Log("background " + NameOf(U(part->Get())));
            Log("undo " + NameOf(U(panel.mUndoManager)));
            call.subject->mIsToolIdle = false;
            LogState(call);
            gLogReleases = true;
            call.subject->mRoomSort = 0x55;
            Log("detached " + N(call.Detach(&call.world.window)));
            Log("grids " + N(panel.mCatalog.Get() != nullptr) + N(panel.mCollections.Get() != nullptr));
        });
    }
    CompareBuy(ctx, "no window", "attached 0", kAsItIs, [](Calls &call) { Log("attached " + N(call.Attach(nullptr))); });
}

// ---- the lot, and being shown ----------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_Slot3, 0x63849b)
{
    BuyStands stands;
    uint32_t communityLots = 0;
    for (uint32_t seed : fuzz::Seeds(40)) {
        CompareBuy(
            ctx, "seed " + N(seed), "community lot ",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                w.isCommunityLot = w.OneIn(3), w.isHotelLot = w.OneIn(3);
                if (w.OneIn(8)) w.statesObj = nullptr;
                if (w.OneIn(8)) w.cells.Set(0x10cc288, nullptr);
            },
            [&](Calls &call) {
                Start(call);
                if (call.world.OneIn(8)) Forget(call);
                call.Face<void>(8, 3);
                LogState(call);
                communityLots += call.subject->mIsCommunityLot;
            });
    }
    fuzz::RequireOccurred(ctx, "a community lot", communityLots, 9);
}

DIFF_TEST(TSBuyPanel_Slot4, 0x639a89) // and 0x639b0d
{
    BuyStands stands;
    for (uint32_t seed : fuzz::Seeds(40)) {
        CompareBuy(
            ctx, "seed " + N(seed), "tab ",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                w.isBuildMode = w.OneIn(2), w.isCeilingMode = w.OneIn(2);
                w.canUndo = w.OneIn(2), w.canRedo = w.OneIn(2);
                if (w.OneIn(6)) w.undoObj = nullptr;
            },
            [](Calls &call) {
                Start(call);
                call.Face<void>(8, 4);
                LogState(call);
                call.world.canUndo = !call.world.canUndo;
                call.world.canRedo = !call.world.canRedo;
                call.Rva<void>(0x639b0d);
                LogState(call);
            });
    }
    CompareBuy(ctx, "undo without a window", "tab ", kAsItIs, [](Calls &call) {
        call.subject->mUndoManager = call.world.undo.As<cITSUserToolUndoManager>();
        call.Rva<void>(0x639b0d);
        call.subject->mIsToolIdle = false;
        LogState(call);
    });
}

// ---- messages and commands -------------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_Shortcuts, 0x63852f)
{
    BuyStands stands;
    const uint32_t types[] = {0x2cede590, 0x0cede592, 0xccede8da, 0x109a8d0e, 0x2cee011e, 0x2cee0269,
                              0x2cee0270, 0x91a3ecc5, 0x98,       0x1234,     0};
    for (uint32_t seed : fuzz::Seeds(40)) {
        CompareBuy(
            ctx, "seed " + N(seed), "message 0x98: 1",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                w.canUndo = w.OneIn(2), w.canRedo = w.OneIn(2);
            },
            [&](Calls &call) {
                Start(call);
                for (uint32_t type : types) {
                    call.world.isBuildMode = call.world.OneIn(2), call.world.isCeilingMode = call.world.OneIn(2);
                    FakeMessage &message = call.world.Make<FakeMessage>(type, 1u, 2u);
                    Log("message " + X(type) + ": " + N(call.Face<bool>(0x18, 3, static_cast<void *>(&message))));
                    LogState(call);
                }
            });
    }
    CompareBuy(ctx, "no message", "null 0", kAsItIs, [](Calls &call) {
        Start(call);
        Log("null " + N(call.Face<bool>(0x18, 3, static_cast<void *>(nullptr))));
        FakeMessage &other = call.world.Make<FakeMessage>(0x98u, 1u, 1u);
        {
            difftest::NotCounted quiet;
            other.faces.clear();
        }
        Log("no standard message " + N(call.Face<bool>(0x18, 3, static_cast<void *>(&other))));
    });
    CompareBuy(ctx, "no toolbar", "message 0x2cee0269: 0", kAsItIs, [](Calls &call) {
        Start(call);
        call.world.cells.Set(0x10cc28c, nullptr);
        for (uint32_t type : {0x2cee011eu, 0x2cee0269u, 0x2cee0270u, 0x2cede590u}) {
            FakeMessage &message = call.world.Make<FakeMessage>(type, 0u, 0u);
            Log("message " + X(type) + ": " + N(call.Face<bool>(0x18, 3, static_cast<void *>(&message))));
            LogState(call);
        }
    });
}

// A tool chosen elsewhere, with an object to show in the catalogue.
DIFF_TEST(TSBuyPanel_ToolChosen, 0x63852f)
{
    BuyStands stands;
    uint32_t selected = 0, told = 0;
    for (uint32_t seed : fuzz::Seeds(300)) {
        CompareBuy(
            ctx, "seed " + N(seed), "chosen 1",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                for (uint32_t guid : {0x11u, 0x22u}) {
                    w.AddProduct(guid);
                    Definition &definition = w.AddDefinition(guid);
                    difftest::NotCounted quiet;
                    if (!w.OneIn(6)) definition.values[0x28] = w.OneIn(6) ? 0 : kFunctionSorts[w.Chance(9)];
                    if (!w.OneIn(4)) definition.values[0x5e] = w.OneIn(6) ? -1 : 1 << w.Chance(8);
                    if (!w.OneIn(6)) definition.values[0x64] = w.OneIn(8) ? 0 : static_cast<int32_t>(w.Chance(0x100));
                }
            },
            [&](Calls &call) {
                Start(call);
                BuyWorld &world = call.world;
                world.panelMode = world.OneIn(2) ? 3 : 4;
                const uint32_t tool = world.OneIn(3) ? kTools[world.Chance(9)] : kPlace;
                const uint32_t guids[] = {0x11, 0x22, 0, 0x33};
                FakeMessage &message = world.Make<FakeMessage>(0xac4dffc4u, tool, guids[world.Chance(4)]);
                PickedObject &object = world.Make<PickedObject>();
                object.count = world.Chance(3);
                if (world.OneIn(3)) object.materials[0] = nullptr;
                if (world.OneIn(3)) object.materials[1] = nullptr;
                {
                    difftest::NotCounted quiet;
                    if (world.OneIn(8)) object.faces.clear();
                }
                if (!world.OneIn(4)) message.object = &object;
                const bool isDeaf = world.OneIn(8);
                if (isDeaf) world.cells.Set(kMessageServer2Cell, nullptr), world.hasMessageServer2 = false;
                Log("chosen " + N(call.Face<bool>(0x18, 3, static_cast<void *>(&message))));
                world.hasMessageServer2 = true;
                LogState(call);
                for (const std::string &line : gLog) {
                    selected += line.find("catalog selects") == 0;
                    told += line.find("post newMessage") == 0;
                }
            });
    }
    fuzz::RequireOccurred(ctx, "an object selected in the catalogue", selected, 60);
    fuzz::RequireOccurred(ctx, "materials told", told, 60);
}

DIFF_TEST(TSBuyPanel_Commands, 0x63d782) // and 0x63bf29, 0x639b6a
{
    BuyStands stands;
    const uint32_t commands[] = {0x287259f6, 0x287259f7, 0x2cb0dc32, 0x8c73179e, 0xed634ed1, 0x0977cae0, 0x1234};
    for (uint32_t seed : fuzz::Seeds(60)) {
        CompareBuy(
            ctx, "seed " + N(seed), "command ", [seed](BuyWorld &w) { w.Randomize(seed); },
            [&](Calls &call) {
                Start(call);
                for (uint32_t command : commands) {
                    const uint32_t param2 = command == 0x0977cae0 ? U(&call.world.AddProduct(0x99).own) : 0xcc607036u;
                    WindowMessage message = Command(command, param2, call.world.Chance(3));
                    Log("command " + X(command) + ": " +
                        N(call.Slot<bool>(13, static_cast<void *>(&call.world.window), &message)));
                    LogState(call);
                }
            });
    }
}

DIFF_TEST(TSBuyPanel_Buttons, 0x63d07d)
{
    BuyStands stands;
    std::vector<uint32_t> ids(std::begin(kButtonIds), std::end(kButtonIds));
    for (uint32_t id : {0u, 0xb7b0u, 0xb930u, 0xf600u, 0xaa00u, 0xb6000u, 0xaa000u, 0xda10u, 0xcc607037u}) ids.push_back(id);
    uint32_t undone = 0;
    for (uint32_t seed : fuzz::Seeds(8)) {
        for (uint32_t id : ids) {
            CompareBuy(
                ctx, "button " + X(id) + ", seed " + N(seed), "button 1",
                [&](BuyWorld &w) {
                    w.Randomize(seed ^ id * 0x101);
                    w.canUndo = w.OneIn(2), w.canRedo = w.OneIn(2);
                    if (w.OneIn(8)) w.undoObj = nullptr;
                },
                [&](Calls &call) {
                    Start(call);
                    WindowMessage message = Command(0x287259f6, id);
                    Log("button " + N(call.Rva<bool>(0x63d07d, static_cast<void *>(&call.world.window), &message)));
                    LogState(call);
                    for (const std::string &line : gLog) undone += line == "undo.Undo" || line == "undo.Redo";
                });
        }
    }
    CompareBuy(ctx, "day without a toolbar", "button 1", kAsItIs, [](Calls &call) {
        Start(call);
        call.world.cells.Set(0x10cc28c, nullptr);
        WindowMessage message = Command(0x287259f6, 0xcc607035);
        Log("button " + N(call.Rva<bool>(0x63d07d, static_cast<void *>(&call.world.window), &message)));
    });
    fuzz::RequireOccurred(ctx, "an undo or redo", undone, 6);
}

DIFF_TEST(TSBuyPanel_Toggled, 0x63d6fb)
{
    BuyStands stands;
    for (const Variant &variant : {Variant{"toggled", kAsItIs}, Variant{"no toolbar", kNoToolbar}}) {
        for (uint32_t seed : fuzz::Seeds(6)) {
            CompareBuy(
                ctx, std::string(variant.first) + ", seed " + N(seed), "toggled 1",
                [&](BuyWorld &w) {
                    w.Randomize(seed);
                    variant.second(w);
                },
                [](Calls &call) {
                    call.subject->SetSecond(&call.world.window);
                    call.world.DumpWindows();
                    for (uint32_t button : {0xcc607036u, 0xcc6070afu, 0xcc607035u}) {
                        for (uint32_t on : {1u, 0u, 0x100u}) {
                            for (const auto &each : call.world.buttons) each->isOn = true;
                            call.world.DumpWindows();
                            WindowMessage message = Command(0x287259f7, button, on);
                            Log("toggled " +
                                N(call.Rva<bool>(0x63d6fb, static_cast<void *>(&call.world.window), &message)));
                            call.world.DumpWindows();
                        }
                    }
                });
        }
    }
}

DIFF_TEST(TSBuyPanel_ProductSelected, 0x639845)
{
    BuyStands stands;
    uint32_t placed = 0, refused = 0;
    for (uint32_t seed : fuzz::Seeds(160)) {
        CompareBuy(
            ctx, "seed " + N(seed), "selected ",
            [seed](BuyWorld &w) {
                w.Randomize(seed);
                w.canAfford = !w.OneIn(5);
                w.isForHomes = !w.OneIn(4);
                w.isForCommunityLots = !w.OneIn(2);
                if (w.OneIn(8)) w.cells.Set(0x10f51b4, nullptr);
            },
            [&](Calls &call) {
                Start(call);
                BuyWorld &world = call.world;
                world.panelMode = 3;
                void *product = nullptr;
                switch (world.Chance(6)) {
                case 0: product = &world.AddProduct(0x4711).own; break;
                case 1: product = &world.AddPattern(1, "a floor").own; break;
                case 2: product = &world.AddPattern(2, "a wall").own; break;
                case 3: product = &world.AddPattern(0, "nothing").own; break;
                case 4: product = &world.AddProduct(1, 0x1234).own; break; // of some other kind
                default: break;
                }
                WindowMessage message = Command(0x0977cae0, U(product));
                call.Rva<uint32_t>(0x639845, static_cast<void *>(&world.window), &message);
                Log("selected ");
                LogState(call);
                for (const std::string &line : gLog) {
                    placed += line.find("tool ") == 0;
                    refused += line.find("sound") == 0;
                }
            });
    }
    fuzz::RequireOccurred(ctx, "a product taken up", placed, 30);
    fuzz::RequireOccurred(ctx, "a product refused", refused, 30);
}

// ---- the tools -------------------------------------------------------------------------------------------------------

DIFF_TEST(TSBuyPanel_SelectTool, 0x63a306)
{
    BuyStands stands;
    for (uint32_t seed : fuzz::Seeds(4)) {
        for (uint32_t tool : kTools) {
            CompareBuy(
                ctx, "tool " + X(tool) + ", seed " + N(seed), "tool " + X(tool),
                [seed](BuyWorld &w) {
                    w.Randomize(seed);
                    w.panelMode = 3;
                },
                [&](Calls &call) {
                    Start(call);
                    for (uint32_t guid : {0u, 0x4711u}) {
                        for (void *argument : {static_cast<void *>(nullptr), static_cast<void *>(&call.world.argument)}) {
                            for (int32_t mode : {3, 4}) {
                                call.world.panelMode = mode;
                                Log("mode " + N(mode));
                                call.Rva<void>(0x63a306, tool, guid, argument);
                                LogState(call);
                            }
                        }
                    }
                });
        }
    }
    CompareBuy(ctx, "no window", "tool 0x492def1c", kAsItIs, [](Calls &call) {
        call.Rva<void>(0x63a306, kPlace, 0u, static_cast<void *>(nullptr));
        Log("idle " + N(call.subject->mIsToolIdle));
        call.world.cells.Set(0x10cc28c, nullptr);
        call.Rva<void>(0x63a306, kDesign, 0u, static_cast<void *>(nullptr));
        Log("idle " + N(call.subject->mIsToolIdle));
    });
}
