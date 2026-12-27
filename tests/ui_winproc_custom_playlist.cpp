// Differential tests for cTSWinProcCustomPlaylistDialog (docs/subsystems/ui-game; 0x7c bytes, vtables 0xdfc364, +8
// 0xdfc3d4, +0xc 0xdfc3e4): the list of the player's own radio stations.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h, tests/ui_playlist_dialogs_fx.h). The dialog it opens to edit a
// playlist is the side's own cTSWinProcEditCustomPlaylistDialog, not a stand-in.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes). Getters without
// an effect are not compared, neither how often nor in which order they are asked: their answers show in what the code
// does.
//   - 0x77b254 (the constructor) leaves the row height (+0x70) and the playlists' address (+0x78) unset (0x77b2d3 is
//     the last field written): not compared until something sets them.
//   - 0x77b739 (SetUpListBox) divides by the row height (0x77b7b8): row height 0 is not run.
//   - 0x77bc1a (OnGenMessage5), 0x77b886 (OnRowSelected) and 0x77bba2 (UpdateButtons) read through null without one of
//     the script's buttons (0x77be8c, 0x77b8ad, 0x77bbbb): not run.
//   - 0x77b845 (FetchPlaylists) reads through null without a music manager (0x77b862) or a playlist manager
//     (0x77b869): not run.
//   - 0x77b677 (EditPlaylist) and 0x77b4bf (DeletePlaylist) index the manager's list unchecked (0x77b6a5, 0x77b54e):
//     not run with a selected row that has no playlist.
#include "ui_playlist_dialogs_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace playdlg;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCustomPlaylistDialog+0", Playlists::kOriginalVTable, &Playlists::OwnVTable},
    {"cTSWinProcCustomPlaylistDialog+8", Playlists::kOriginalFaceVTable, &Playlists::OwnFaceVTable},
    {"cTSWinProcCustomPlaylistDialog+12", Playlists::kOriginalMsgTargetVTable, &Playlists::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Adapters = cTSWinProcCustomPlaylistDialogAdapters;

constexpr uint32_t kStrings = 0x7fa7dc7c, kDelete = 0xec80057a, kCancel = 0xa6003, kAccept = 0xa6002, kNo = 0x53018147;

struct PlaylistWorld : EditWorld {
    Win window{"playlists", 9};
    ListBox names{"names", 0x200};
    FullButton edit{"edit", 0x211}, make{"new", 0x212}, erase{"delete", kDelete};

    explicit PlaylistWorld(difftest::Context &ctx) : EditWorld(ctx)
    {
        window.parent = &host;
        window.children = {&names, &edit, &make, &erase};
        window.width = 333;
        window.height = 222;
        scripts[0x0bb40025] = &window;
        Watch(window);
        for (const Control *control : std::initializer_list<const Control *>{&names, &edit, &make, &erase}) Watch(*control);
        Text_(kStrings, 0xbb41, 0x45, "delete it?");
        Text_(kStrings, 0xbb41, 0x44, "a playlist");
        AddPlaylist("mine", {stations[0].tracks[1].id, stations[2].tracks[3].id});
        AddPlaylist("a playlist whose name needs memory of its own", {});
        AddPlaylist("other", {stations[2].tracks[8].id, 0x1234, stations[4].tracks[0].id});
    }
};

bool Command(Subject<Playlists> &subject, PlaylistWorld &world, uint32_t id, uint32_t param2)
{
    WindowMessage message = Message(WindowMessage::kCommand, id, param2);
    return subject.Call<bool>(13, &world.window, &message);
}
// A command for the dialog that is open above the list.
void EditCommand(PlaylistWorld &world, uint32_t id, uint32_t param2)
{
    WindowMessage message = Message(WindowMessage::kCommand, id, param2);
    Log("in the edit dialog: " + N(CallSlot<bool>(world.dialog.proc, 13, &world.dialog, &message)));
}

void LogMembers(Subject<Playlists> &subject)
{
    Playlists &dialog = *subject.get();
    Log("window " + NameOf(U(dialog.mWindow.Get())) + ", list " + NameOf(U(dialog.mList.Get())) + ", font " +
        NameOf(U(dialog.mFont.Get())) + ", scroll bar " + NameOf(U(dialog.mScrollbarContainer.Get())) + " " +
        NameOf(U(dialog.mScrollbarArrows.Get())) + " " + NameOf(U(dialog.mScrollbarThumb.Get())) + ", buttons " +
        NameOf(U(dialog.mEditButton.Get())) + " " + NameOf(U(dialog.mNewButton.Get())) + " " +
        NameOf(U(dialog.mDeleteButton.Get())) + ", showing " + N(dialog.mShowing));
    LogStyle(dialog.mColors, dialog.mRowHeight);
}

bool Attach(Subject<Playlists> &subject, PlaylistWorld &world)
{
    WindowMessage message = Message(5);
    return subject.Call<bool>(6, &world.window, &message);
}
void FillList(difftest::Context &ctx, Subject<Playlists> &subject)
{
    Run<void>(ctx, subject, 0x77b9b6, &Adapters::FillList);
}

struct Variant {
    const char *name;
    std::function<void(PlaylistWorld &)> tweak;
};

} // namespace

DIFF_TEST(ui_winproc_custom_playlist_lifetime, 0x77b254) // and 0x77b2e2, 0x77b3ed, 0x77ba56
{
    SoundStands stands;
    CheckLifetime<Playlists>(
        ctx, "playlist dialog",
        [](Playlists &dialog, SoundWorld &world) {
            Hold(world, dialog.mWindow, "window");
            Hold(world, dialog.mList, "list");
            Hold(world, dialog.mFont, "font");
            Hold(world, dialog.mScrollbarContainer, "container");
            Hold(world, dialog.mScrollbarArrows, "arrows");
            Hold(world, dialog.mScrollbarThumb, "thumb");
            Hold(world, dialog.mUnidentified28, "28");
            Hold(world, dialog.mEditButton, "edit");
            Hold(world, dialog.mNewButton, "new");
            Hold(world, dialog.mDeleteButton, "delete");
            CallSlot<void>(&dialog.mProperties, 1, "a property", "a value that needs memory of its own");
        },
        [](Playlists &dialog) {
            const bool holds = dialog.mWindow || dialog.mList || dialog.mFont || dialog.mScrollbarContainer ||
                               dialog.mScrollbarArrows || dialog.mScrollbarThumb || dialog.mUnidentified28 ||
                               dialog.mEditButton || dialog.mNewButton || dialog.mDeleteButton;
            Log("references " + N(static_cast<int32_t>(dialog.mRefCount)) + (holds ? ", holds something" : ", holds nothing") +
                ", showing " + N(dialog.mShowing));
            dialog.mRowHeight = 0; // unset in the original
            LogStyle(dialog.mColors, dialog.mRowHeight);
        });
    CheckDeleting<Playlists>(ctx, "playlist dialog");
    Compare<Playlists, PlaylistWorld>(
        ctx, "interfaces", "0x340cc6fd: at +8", [](PlaylistWorld &) {}, [](Subject<Playlists> &subject, PlaylistWorld &) {
            LogInterfaces(subject, {cITSWinProcCustomPlaylistDialog::kIID, cIGZWinProc::kIid, 1u, 0x12345678u});
            for (uint32_t face : {0u, 8u, 0xcu}) {
                Log("without a place: " + N(subject.CallFace<bool>(face, 0, cITSWinProcCustomPlaylistDialog::kIID, nullptr)));
                Log("counted: " + N(subject.CallFace<uint32_t>(face, 1)));
                Log("counted: " + N(subject.CallFace<uint32_t>(face, 2)));
            }
        });
}

DIFF_TEST(ui_winproc_custom_playlist_attach, 0x77bc1a) // and 0x6eef25, 0x77b739, 0x77b9b6, 0x77bba2, 0x77b845
{
    SoundStands stands;
    const std::vector<Variant> variants = {
        {"all there", [](PlaylistWorld &) {}},
        {"no properties", [](PlaylistWorld &world) { world.haveProperties = false; }},
        {"a row height only",
         [](PlaylistWorld &world) {
             world.properties = {{"kListBoxRowHeight", "31"}};
         }},
        {"no font by that number", [](PlaylistWorld &world) { world.missingFonts[0x5005] = true; }},
        {"no control manager", [](PlaylistWorld &world) { world.controlsService = nullptr; }},
        {"no thumb", [](PlaylistWorld &world) { world.missingImages = {0x101}; }},
        {"no arrows", [](PlaylistWorld &world) { world.missingImages = {0x102}; }},
        {"no container", [](PlaylistWorld &world) { world.missingImages = {0x103}; }},
        {"no list", [](PlaylistWorld &world) { world.window.children.erase(world.window.children.begin()); }},
        {"rows of 15",
         [](PlaylistWorld &world) {
             world.properties["kListBoxRowHeight"] = "15";
             world.names.window.width = 99;
         }},
        {"no playlists", [](PlaylistWorld &world) { world.playlists.clear(); }},
    };
    for (const Variant &variant : variants) {
        Compare<Playlists, PlaylistWorld>(
            ctx, variant.name, "window playlists", variant.tweak, [&](Subject<Playlists> &subject, PlaylistWorld &world) {
                subject->mRowHeight = 17; // unset in the original; without properties it stays
                Log("attached " + N(Attach(subject, world)));
                LogMembers(subject);
                FillList(ctx, subject);
                Log("detached " + N(subject.Call<bool>(7, &world.window, nullptr)));
                LogMembers(subject);
            });
    }
    Compare<Playlists, PlaylistWorld>(
        ctx, "the list box by hand", "set up 1", [](PlaylistWorld &) {},
        [&](Subject<Playlists> &subject, PlaylistWorld &world) {
            Attach(subject, world);
            for (uint32_t id : {0x200u, 0x211u, 0x999u}) {
                for (uint32_t iid : {kIidList, kIidWin, 0x12345678u}) {
                    void *out = nullptr;
                    Log("set up " + N(Run<bool>(ctx, subject, 0x77b739, &Adapters::SetUpListBox, id, iid, &out)) + " " +
                        NameOf(U(out)));
                    if (out) --static_cast<Obj *>(out)->refs;
                }
            }
            Run<void>(ctx, subject, 0x77b845, &Adapters::FetchPlaylists);
            Log("the manager's own list: " + N(subject->mPlaylists == reinterpret_cast<void *>(&world.playlists)));
        });
}

DIFF_TEST(ui_winproc_custom_playlist_show, 0x77ba97) // and 0x77b8f6, 0x77b8dc, 0x77b40c, 0x77b60e
{
    SoundStands stands;
    const std::vector<Variant> loads = {
        {"loads", [](PlaylistWorld &) {}},
        {"no parent", [](PlaylistWorld &world) { world.window.parent = nullptr; }},
        {"scripts missing", [](PlaylistWorld &world) { world.scriptsLoad = false; }},
        {"scripts report a failure", [](PlaylistWorld &world) { world.scriptsReport = false; }},
        {"no window in the script",
         [](PlaylistWorld &world) {
             world.scripts.clear();
             world.makePanel = [] { return nullptr; };
         }},
        {"a window that takes no procedure", [](PlaylistWorld &world) { world.window.faces.erase(kIidWinGen); }},
    };
    for (const Variant &variant : loads) {
        Compare<Playlists, PlaylistWorld>(
            ctx, variant.name, "LoadUIScript(0xbb40025,null,null,out,1)", variant.tweak,
            [](Subject<Playlists> &subject, PlaylistWorld &) {
                Log("without a place: " + N(subject.Call<bool>(26, nullptr)));
                Obj *controls = nullptr;
                Log("loaded " + N(subject.Call<bool>(26, &controls)) + " " + NameOf(U(controls)));
                if (controls) --controls->refs;
                LogMembers(subject);
            });
    }

    Compare<Playlists, PlaylistWorld>(
        ctx, "shown", "winMgr.DoModal(playlists)", [](PlaylistWorld &) {},
        [&](Subject<Playlists> &subject, PlaylistWorld &world) {
            const auto show = [&] { return Run<bool>(ctx, subject, 0x77ba97, &Adapters::Show); };
            const auto hide = [&] { return Run<bool>(ctx, subject, 0x77b8dc, &Adapters::HideWindow); };
            Log("hidden without a window: " + N(hide()));
            Log("shown without a window: " + N(show()));
            Attach(subject, world);
            world.modal = [&] {
                Log("showing " + N(subject->mShowing));
                Log("shown again: " + N(show())); // while it shows: no second one
                Log("showing " + N(subject->mShowing));
                subject->mShowing = true;
                Log("hidden " + N(hide()));
                Log("showing " + N(subject->mShowing));
                Run<void>(ctx, subject, 0x77b40c, &Adapters::Close);
            };
            Log("shown " + N(show()));
            LogMembers(subject);
            world.winMgrService = nullptr;
            Log("shown without a window manager: " + N(show()));
            LogMembers(subject);
            world.winMgrService = &world.winMgr;
        });

    Compare<Playlists, PlaylistWorld>(
        ctx, "messages", "closed 1", [](PlaylistWorld &) {}, [](Subject<Playlists> &subject, PlaylistWorld &world) {
            Attach(subject, world);
            for (uint32_t each : {0u, 0x8ca297e2u, 0x8ca297e3u}) {
                world.messageType = each;
                Log("closed " + N(subject.CallFace<bool>(0xc, 3, &world.message)));
            }
            Log("another: closed " + N(subject.CallFace<bool>(0xc, 3, &world.otherMessage)));
        });
}

DIFF_TEST(ui_winproc_custom_playlist_commands, 0x77bf47) // and 0x77bec7, 0x77b886, 0x77b422, 0x77b677, 0x77b4bf
{
    SoundStands stands;
    Compare<Playlists, PlaylistWorld>(
        ctx, "rows and buttons", "selected 0", [](PlaylistWorld &) {},
        [&](Subject<Playlists> &subject, PlaylistWorld &world) {
            Log("selected before there is a list: " + N(Command(subject, world, kRowSelected, 0x200)));
            Attach(subject, world);
            FillList(ctx, subject);
            for (int32_t row : {-1, 0, 2}) {
                world.names.selected = row;
                for (uint32_t list : {0x200u, 0x201u}) {
                    Log("selected " + N(Command(subject, world, kRowSelected, list)));
                    Run<void>(ctx, subject, 0x77bba2, &Adapters::UpdateButtons);
                }
            }
            world.edit.isOn = world.make.isOn = world.erase.isOn = true;
            for (uint32_t button : {0u, 0x210u, 0x213u, kCancel}) Log("click " + N(Command(subject, world, kButtonClick, button)));
            Log("another command " + N(Command(subject, world, kTrackToggled, 0x211)));
            WindowMessage click = Message(WindowMessage::kCommand, 0, kCancel);
            Log("click by slot " + N(subject.Call<bool>(25, &world.window, &click)));
            WindowMessage selected = Message(WindowMessage::kCommand, 0, 0x200);
            Log("row by hand " + N(Run<bool>(ctx, subject, 0x77b886, &Adapters::OnRowSelected,
                                             As<ifaces::cIGZWin>(&world.window), &selected)));
        });

    for (int32_t row : {-1, 0, 1, 2}) {
        for (uint32_t answer : {0u, kNo, 1u}) {
            Compare<Playlists, PlaylistWorld>(
                ctx, "delete row " + N(row) + " answer " + X(answer), "toolbar.ShowDialog(delete it?,a playlist,1,0,null)",
                [](PlaylistWorld &) {}, [&](Subject<Playlists> &subject, PlaylistWorld &world) {
                    Attach(subject, world);
                    FillList(ctx, subject);
                    world.names.selected = row;
                    world.dialogAnswer = answer;
                    Log("click " + N(Command(subject, world, kButtonClick, kDelete)));
                    for (const CustomPlaylist *playlist : world.playlists) Log(playlist->name->ToChar());
                });
        }
    }
    Compare<Playlists, PlaylistWorld>(
        ctx, "delete by hand", "manager.RemovePlaylist(mine)", [](PlaylistWorld &) {},
        [&](Subject<Playlists> &subject, PlaylistWorld &world) {
            Attach(subject, world);
            FillList(ctx, subject);
            world.names.selected = 0;
            Run<void>(ctx, subject, 0x77b4bf, &Adapters::DeletePlaylist);
        });

    // The dialog above: opened for a new playlist or for the selected one, left either way.
    for (int32_t row : {-1, 0, 1, 2}) {
        for (uint32_t button : {0x211u, 0x212u}) {
            for (uint32_t leave : {kAccept, kCancel}) {
                Compare<Playlists, PlaylistWorld>(
                    ctx, "row " + N(row) + " button " + X(button) + " left by " + X(leave), "names.ClearRows(1)",
                    [](PlaylistWorld &) {}, [&](Subject<Playlists> &subject, PlaylistWorld &world) {
                        Attach(subject, world);
                        FillList(ctx, subject);
                        world.names.selected = row;
                        world.modal = [&] {
                            Log("edits '" + world.nameEdit.text + "'");
                            world.nameEdit.Type("new name");
                            EditCommand(world, kButtonClick, 0x2000); // add
                            EditCommand(world, kButtonClick, leave);
                        };
                        Log("click " + N(Command(subject, world, kButtonClick, button)));
                    });
            }
        }
    }
    Compare<Playlists, PlaylistWorld>(
        ctx, "the edit dialog does not load", "click 1", [](PlaylistWorld &) {},
        [&](Subject<Playlists> &subject, PlaylistWorld &world) {
            Attach(subject, world);
            FillList(ctx, subject);
            world.names.selected = 0;
            world.scriptsLoad = false;
            Run<void>(ctx, subject, 0x77b422, &Adapters::MakePlaylist);
            world.names.selected = 0;
            Run<void>(ctx, subject, 0x77b677, &Adapters::EditPlaylist);
            Log("click " + N(Command(subject, world, kButtonClick, 0x212)));
        });

    uint64_t edited = 0, deleted = 0;
    for (uint32_t seed : fuzz::Seeds(40)) {
        Compare<Playlists, PlaylistWorld>(
            ctx, "seed " + N(static_cast<int32_t>(seed)), "names.ClearRows(1)", [](PlaylistWorld &) {},
            [&, seed](Subject<Playlists> &subject, PlaylistWorld &world) {
                std::mt19937 rng(seed);
                Attach(subject, world);
                FillList(ctx, subject);
                world.modal = [&] {
                    for (uint32_t i = rng() % 4; i > 0; --i) EditCommand(world, kButtonClick, rng() % 2 ? 0x2000 : 0x201);
                    if (rng() % 2) world.nameEdit.Type("name " + N(static_cast<int32_t>(rng() % 5)));
                    EditCommand(world, kButtonClick, rng() % 3 ? kAccept : kCancel);
                    ++edited;
                };
                for (int step = 0; step < 20; ++step) {
                    world.Reopen();
                    const auto count = static_cast<uint32_t>(world.playlists.size());
                    world.names.selected = count ? static_cast<int32_t>(rng() % (count + 1)) - 1 : -1;
                    switch (rng() % 6) {
                    case 0:
                        Log("click " + N(Command(subject, world, kButtonClick, 0x211)));
                        break;
                    case 1:
                        Log("click " + N(Command(subject, world, kButtonClick, 0x212)));
                        break;
                    case 2:
                        world.dialogAnswer = rng() % 2 ? kNo : 0;
                        if (world.names.selected >= 0 && world.dialogAnswer != kNo) ++deleted;
                        Log("click " + N(Command(subject, world, kButtonClick, kDelete)));
                        break;
                    case 3: {
                        difftest::NotCounted quiet;
                        world.AddPlaylist("added " + N(step), {world.stations[2].tracks[rng() % 9].id});
                        break;
                    }
                    default:
                        Log("selected " + N(Command(subject, world, kRowSelected, 0x200)));
                        break;
                    }
                }
            });
    }
    fuzz::RequireOccurred(ctx, "a playlist was edited", edited, 100);
    fuzz::RequireOccurred(ctx, "a playlist was deleted", deleted, 50);
}
