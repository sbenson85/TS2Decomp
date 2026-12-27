// Differential tests for cTSWinProcEditCustomPlaylistDialog (docs/subsystems/ui-game; 0x118 bytes, vtables 0xdf2cac, +8
// 0xdf2d1c, +0xc 0xdf2d2c) and its tracks (cTSTrackEntry, 0x18 bytes, 0xdf2c9c): the dialog in which the player puts a
// radio station together.
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it (tests/ui_vacation_dialogs_fx.h, tests/ui_playlist_dialogs_fx.h). The song list in it is the
// side's own cTSWinProcSongTrack; the station buttons are fakes copied by the side's own CloneControl.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes). Getters without
// an effect are not compared, neither how often nor in which order they are asked: their answers show in what the code
// does.
//   - 0x717b81 and 0x717a35 (the constructors) leave the row height, the selected row and the stations' numbers unset
//     (0x717cba and 0x717b52 are the last fields written): the constructors' test skips them, and the others start
//     with them cleared.
//   - 0x7179f0 (cTSTrackEntry) leaves the reference count unset (0x717a2e is the last field written): both sides start
//     with it cleared.
//   - 0x71850b (SetUpListBox) divides by the row height (0x71858d): row height 0 is not run.
//   - 0x719d30 (OnGenMessage5) reads through null without the list, the station template, the buttons that remove,
//     move and add tracks (0x719d58, 0x719db7) or the song list's window, and 0x718a80 (MakeStationButtons) without
//     the button class (0x718b71): not run.
//   - 0x719036 (MoveTrackDown) on the last track inserts past the end (0x7190ac), and 0x7190fa (MoveTrackUp) on the
//     first one before the start; their buttons are off then: not run.
//   - 0x71861d (OnRowSelected) switches the two buttons that move a track in one order with a row (0x71866b) and in
//     the other without: their state is compared, not the order.
//   - 0x7191be (Save) takes the number of tracks from the list's rows (0x719317, 0x719375), ours from the tracks, of
//     which there is one a row: not run with another number. Nor without a music manager.
//   - 0x719efe (OnCommand) and 0x719882 (PlaySelectedTrack) ask for the sound manager again for the music group
//     (0x719fb4, 0x71990a), ours once: not run with one that comes or goes on the way.
#include "ui_playlist_dialogs_fx.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace playdlg;

namespace {

using Entry = Edit::cTSTrackEntry;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcEditCustomPlaylistDialog+0", Edit::kOriginalVTable, &Edit::OwnVTable},
    {"cTSWinProcEditCustomPlaylistDialog+8", Edit::kOriginalFaceVTable, &Edit::OwnFaceVTable},
    {"cTSWinProcEditCustomPlaylistDialog+12", Edit::kOriginalMsgTargetVTable, &Edit::OwnMsgTargetVTable},
    {"cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry", Entry::kOriginalVTable, &Entry::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Adapters = cTSWinProcEditCustomPlaylistDialogAdapters;
using Dialog = Subject<Edit>;

constexpr uint32_t kDelete = 0xec80057a, kCancel = 0xa6003, kFirst = Edit::kFirstStationButton;

// ---- what a dialog has -----------------------------------------------------------------------------------------------

template <class I> std::string Of(const cRZAutoRefCount<I> &member) { return NameOf(U(member.Get())); }

void LogControls(Dialog &dialog)
{
    Edit &d = *dialog.get();
    Log("window " + Of(d.mWindow) + ", list " + Of(d.mList) + ", font " + Of(d.mFont) + ", scroll bar " +
        Of(d.mScrollbarContainer) + " " + Of(d.mScrollbarArrows) + " " + Of(d.mScrollbarThumb) + ", controls " +
        Of(d.mAcceptButton) + " " + Of(d.mAddButton) + " " + Of(d.mRemoveButton) + " " + Of(d.mMoveUpButton) + " " +
        Of(d.mMoveDownButton) + " " + Of(d.mPlayButton) + " " + Of(d.mStopButton) + " " + Of(d.mStationsDownButton) + " " +
        Of(d.mStationsUpButton) + " " + Of(d.mNameEdit) + " " + Of(d.mStationTemplate) + " " + Of(d.mStationHeader) +
        (d.mSongTrack ? ", song list" : ", no song list") + (d.mPlaylist ? ", " + Of(d.mPlaylist) : std::string()));
    LogStyle(d.mColors, d.mRowHeight);
}
void LogState(Dialog &dialog)
{
    Edit &d = *dialog.get();
    std::string line = "tracks";
    for (const auto &track : d.mTracks) line += " " + std::string(track->mName->ToChar()) + "=" + H(track->mTrack);
    Log(line);
    line = "stations";
    const std::map<uint32_t, uint64_t> sorted(d.mStations.begin(), d.mStations.end());
    for (const auto &station : sorted) line += " " + N(static_cast<int32_t>(station.first)) + "=" + H(station.second);
    Log(line + ", first " + H(d.mFirstStation));
    const auto enabled = [](const cRZAutoRefCount<cIGZWinBtn> &button) {
        return button ? N(reinterpret_cast<FullButton *>(button.Get())->window.flags) : std::string("none");
    };
    Log("move up " + enabled(d.mMoveUpButton) + ", down " + enabled(d.mMoveDownButton));
    Log("row " + N(d.mSelectedRow) + ", " + N(d.mStationTitleCount) + " titles, " + N(d.mStationCount) + " shown, " +
        N(static_cast<int32_t>(d.mVisibleStations)) + " fit, selected " + N(d.mSelectedStation) + ", button " +
        X(d.mFirstVisibleButton) + ", scrolled " + N(d.mScrollOffset) + ", spacing " + N(d.mTrackSpacingY) + ", playing " +
        X(d.mPlayingSound) + ", preview " + N(d.mPreviewActive) + ", editing " + N(d.mEditing) + ", showing " + N(d.mShowing) +
        ", name " + (d.mName ? "'" + std::string(d.mName->ToChar()) + "'" : "none"));
}

// Gives the dialog a playlist and its name, as 0x717a35 does.
void EditPlaylist(Dialog &dialog, CustomPlaylist &playlist)
{
    dialog->mPlaylist = playlist.playlist;
    dialog->mName = playlist.name;
    dialog->mEditing = true;
}
bool Attach(Dialog &dialog, EditWorld &world)
{
    WindowMessage message = Message(5);
    return dialog.Call<bool>(6, &world.dialog, &message);
}
bool Command(Dialog &dialog, EditWorld &world, uint32_t id, uint32_t param2, uint32_t param3 = 0)
{
    WindowMessage message = Message(WindowMessage::kCommand, id, param2, param3);
    return dialog.Call<bool>(13, &world.dialog, &message);
}
void Click(Dialog &dialog, EditWorld &world, uint32_t button)
{
    Log("click " + X(button) + ": " + N(Command(dialog, world, kButtonClick, button)));
}
// Marks song `index` of the station shown as the picked one, as its row's play button does.
void PickSong(EditWorld &world, uint32_t index)
{
    WindowMessage message = Message(WindowMessage::kCommand, kTrackToggled, 1, index);
    CallSlot<bool>(world.songHost.proc, 13, &world.songHost, &message);
}
uint32_t SongCount(EditWorld &world) { return CallSlot<uint32_t>(world.songHost.proc, 28); }
void LogButtons(EditWorld &world)
{
    std::string line = "stations on:";
    if (world.station.isOn) line += " template";
    for (const FullButton *button : world.cloned)
        if (button->isOn) line += " " + button->name;
    Log(line);
}

CustomPlaylist &AddMine(EditWorld &world)
{
    difftest::NotCounted quiet;
    std::list<uint64_t> ids = {0x1234}; // no such song
    for (const Station &station : world.stations) {
        if (station.tracks.empty()) continue;
        ids.push_front(station.tracks.back().id);
        ids.push_back(station.tracks.front().id);
    }
    return world.AddPlaylist("mine", ids);
}

CustomPlaylist &AddLong(EditWorld &world, int count)
{
    difftest::NotCounted quiet;
    return world.AddPlaylist("long", std::list<uint64_t>(static_cast<size_t>(count), world.stations[2].tracks[3].id));
}

struct Variant {
    const char *name;
    std::function<void(EditWorld &)> tweak;
};
void Nothing(EditWorld &) {}

} // namespace

// ---- a track ---------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_edit_custom_playlist_track, 0x7195a7) // and 0x7179f0, 0x717ccf
{
    SoundStands stands;
    for (int way = 0; way < 6; ++way) { // the constructor's side, and who lets go: the original, ours, the adapter
        EditWorld world(ctx);
        std::vector<std::string> log;
        cIGZString *const name = world.Name("the name");
        difftest::AllocationCounter counter;
        void *const block = ClearedNew(sizeof(Entry));
        if (way & 1) ::new (block) Entry;
        else ctx.Original<void *(__thiscall *)(void *)>(0x7179f0)(block);
        auto *const entry = static_cast<Entry *>(block);
        const bool empty = entry->mName && entry->mName->IsEmpty();
        void *out = reinterpret_cast<void *>(0x5a5a5a5a);
        const bool unknown = CallSlot<bool>(entry, 0, 0x12345678u, &out);
        const bool untouched = out == reinterpret_cast<void *>(0x5a5a5a5a);
        const bool nowhere = CallSlot<bool>(entry, 0, 1u, nullptr);
        const bool known = CallSlot<bool>(entry, 0, 1u, &out);
        const uint32_t counted = CallSlot<uint32_t>(entry, 1);
        entry->mName = name;
        ++ctx.cases;
        if (!empty || unknown || !untouched || nowhere || !known || out != entry || counted != 2) {
            ctx.Fail("way %d: empty %d, unknown %d %d, nowhere %d, known %d, counted %u", way, empty, unknown, untouched,
                     nowhere, known, counted);
        }
        const auto release = [&] {
            if (way < 2) return ctx.Original<uint32_t(__thiscall *)(void *)>(0x7195a7)(entry);
            if (way < 4) return CallSlot<uint32_t>(entry, 2);
            return Adapters::ReleaseEntry(entry);
        };
        const uint32_t one = release();
        const uint32_t held = static_cast<cRZString *>(name)->mRefCount;
        const uint32_t none = release();
        ++ctx.cases;
        if (one != 1 || held != 2 || none != 0 || counter.Blocks() != 0) {
            ctx.Fail("way %d: released to %u, the name held %u, then %u with %d blocks left", way, one, held, none,
                     static_cast<int>(counter.Blocks()));
        }
        // The destructor by itself lets go of the name and keeps the block.
        alignas(Entry) uint8_t memory[sizeof(Entry)] = {};
        auto *const local = ::new (static_cast<void *>(memory)) Entry;
        local->mName = name;
        if (way & 1) local->~cTSTrackEntry();
        else ctx.Original<void(__thiscall *)(void *)>(0x717ccf)(memory);
        ++ctx.cases;
        if (static_cast<cRZString *>(name)->mRefCount != 1 || counter.Blocks() != 0) {
            ctx.Fail("way %d: the destructor keeps the name", way);
        }
    }
}

// ---- lifetime --------------------------------------------------------------------------------------------------------

namespace {

// What a constructor sets; the header names what it leaves.
void LogNew(Edit &d)
{
    d.mRowHeight = 0;
    const void *const held[] = {d.mWindow.Get(),          d.mAcceptButton.Get(),       d.mUnidentified18.Get(),
                                d.mAddButton.Get(),       d.mRemoveButton.Get(),       d.mMoveUpButton.Get(),
                                d.mMoveDownButton.Get(),  d.mPlayButton.Get(),         d.mStopButton.Get(),
                                d.mStationsDownButton.Get(), d.mStationsUpButton.Get(), d.mFont.Get(),
                                d.mScrollbarContainer.Get(), d.mScrollbarArrows.Get(), d.mScrollbarThumb.Get(),
                                d.mList.Get(),            d.mUnidentified50.Get(),     d.mUnidentified54.Get(),
                                d.mUnidentified58.Get(),  d.mNameEdit.Get(),           d.mStationTemplate.Get(),
                                d.mStationHeader.Get(),   d.mSongTrack.Get()};
    int count = 0;
    for (const void *each : held) count += each != nullptr;
    Log("references " + N(static_cast<int32_t>(d.mRefCount)) + ", holds " + N(count) + ", showing " + N(d.mShowing) + ", " +
        N(static_cast<int32_t>(d.mTracks.size() + d.mStations.size())) + " entries, first station " + H(d.mFirstStation) +
        ", spacing " + N(d.mTrackSpacingY) + ", playing " + X(d.mPlayingSound) + ", preview " + N(d.mPreviewActive) +
        ", editing " + N(d.mEditing) + ", name '" + d.mName->ToChar() + "', playlist " + Of(d.mPlaylist));
    LogStyle(d.mColors, d.mRowHeight);
}

} // namespace

DIFF_TEST(ui_winproc_edit_custom_playlist_lifetime, 0x717b81) // and 0x717a35, 0x717d0e, 0x717f64, 0x7184c5, 0x719466
{
    SoundStands stands;
    CheckLifetime<Edit>(
        ctx, "edit dialog",
        [](Edit &d, SoundWorld &world) {
            Hold(world, d.mWindow, "window");
            Hold(world, d.mAcceptButton, "accept");
            Hold(world, d.mUnidentified18, "18");
            Hold(world, d.mAddButton, "add");
            Hold(world, d.mRemoveButton, "remove");
            Hold(world, d.mMoveUpButton, "up");
            Hold(world, d.mMoveDownButton, "down");
            Hold(world, d.mPlayButton, "play");
            Hold(world, d.mStopButton, "stop");
            Hold(world, d.mStationsDownButton, "stationsDown");
            Hold(world, d.mStationsUpButton, "stationsUp");
            Hold(world, d.mFont, "font");
            Hold(world, d.mScrollbarContainer, "container");
            Hold(world, d.mScrollbarArrows, "arrows");
            Hold(world, d.mScrollbarThumb, "thumb");
            Hold(world, d.mList, "list");
            Hold(world, d.mUnidentified50, "50");
            Hold(world, d.mUnidentified54, "54");
            Hold(world, d.mUnidentified58, "58");
            Hold(world, d.mNameEdit, "nameEdit");
            Hold(world, d.mPlaylist, "playlist");
            Hold(world, d.mStationTemplate, "template");
            Hold(world, d.mStationHeader, "header");
            Hold(world, d.mSongTrack, "songTrack");
            for (int i = 0; i < 3; ++i) {
                const cRZAutoRefCount<Entry> entry(new Entry);
                entry->mName = world.Name("track " + N(i));
                d.mTracks.push_back(entry);
                d.mStations[static_cast<uint32_t>(i)] = 7;
            }
            CallSlot<void>(&d.mProperties, 1, "a property", "a value that needs memory of its own");
        },
        LogNew);
    CheckDeleting<Edit>(ctx, "edit dialog");

    // The constructor for a playlist there is, with either destructor.
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        EditWorld world(ctx);
        CustomPlaylist &mine = AddMine(world);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(Edit)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        cITSAudioSoundPlaylist *const playlist = way < 2 ? mine.playlist.Get() : nullptr;
        if (way & 1) ::new (static_cast<void *>(memory)) Edit(playlist, mine.name.Get());
        else ctx.Original<void *(__thiscall *)(void *, void *, void *)>(0x717a35)(memory, playlist, mine.name.Get());
        auto &d = *reinterpret_cast<Edit *>(memory);
        LogNew(d);
        if (way & 1) d.~Edit();
        else ctx.Original<void(__thiscall *)(void *)>(0x717d0e)(memory);
        if (counter.Blocks() != 0) ctx.Fail("the playlist's constructor: blocks left (way %d)", way);
        world.LogReferences();
        if (way % 2 == 0) expected = gLog;
        else SameLogs(ctx, "the playlist's constructor, way " + N(way), expected, gLog);
    }

    // Create hands out the +8 face of a new one, which nobody has counted.
    for (bool ours : {false, true}) {
        EditWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        void *const face = ours ? Edit::Create() : ctx.Original<void *(__cdecl *)()>(0x7184c5)();
        LogNew(*reinterpret_cast<Edit *>(static_cast<uint8_t *>(face) - 8));
        for (unsigned slot : {1u, 1u, 2u, 2u}) Log("counted " + N(CallSlot<uint32_t>(face, slot)));
        if (counter.Blocks() != 0) ctx.Fail("Create: blocks left (%s)", ours ? "ours" : "original");
        if (!ours) expected = gLog;
        else SameLogs(ctx, "Create", expected, gLog);
    }

    Compare<Edit, EditWorld>(ctx, "interfaces", "0xb3c6a7d7: at +8", Nothing, [](Dialog &dialog, EditWorld &) {
        LogInterfaces(dialog, {cITSWinProcEditCustomPlaylistDialog::kIID, cIGZWinProc::kIid, 1u, 0x12345678u});
        for (uint32_t face : {0u, 8u, 0xcu}) {
            Log("without a place: " + N(dialog.CallFace<bool>(face, 0, cITSWinProcEditCustomPlaylistDialog::kIID, nullptr)));
            Log("counted: " + N(dialog.CallFace<uint32_t>(face, 1)));
            Log("counted: " + N(dialog.CallFace<uint32_t>(face, 2)));
        }
    });
}

// ---- the window ------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_edit_custom_playlist_attach, 0x719d30) // and 0x71a074, 0x718891, 0x71872a, 0x718154, 0x71850b,
                                                            // 0x7187a6, 0x718a80, 0x718d83, 0x719c5b
{
    SoundStands stands;
    const std::vector<Variant> variants = {
        {"all there", Nothing},
        {"no properties", [](EditWorld &world) { world.haveProperties = false; }},
        {"a row height only",
         [](EditWorld &world) {
             world.properties = {{"kListBoxRowHeight", "31"}};
         }},
        {"no font by that number", [](EditWorld &world) { world.missingFonts[0x5005] = true; }},
        {"no control manager", [](EditWorld &world) { world.controlsService = nullptr; }},
        {"no thumb", [](EditWorld &world) { world.missingImages = {0x101}; }},
        {"no arrows", [](EditWorld &world) { world.missingImages = {0x102}; }},
        {"no container", [](EditWorld &world) { world.missingImages = {0x103}; }},
        {"no accept button", [](EditWorld &world) { std::erase(world.panel.children, &world.accept); }},
        {"no edit", [](EditWorld &world) { std::erase(world.panel.children, &world.nameEdit); }},
        {"a name typed", [](EditWorld &world) { world.nameEdit.Type("typed"); }},
        {"room for one station", [](EditWorld &world) { world.area.height = 59; }},
        {"room for all stations", [](EditWorld &world) { world.area.height = 5 * 30; }},
        {"room for none", [](EditWorld &world) { world.area.height = 29; }},
        {"no stations", [](EditWorld &world) { world.ClearStations(); }},
        {"no station with songs",
         [](EditWorld &world) {
             world.ClearStations();
             for (int i = 0; i < 3; ++i) world.AddStation(SoundWorld::MakeStation(i, 0));
         }},
        {"the first ones without songs",
         [](EditWorld &world) {
             world.ClearStations();
             for (int i = 0; i < 6; ++i) world.AddStation(SoundWorld::MakeStation(i, i / 2));
         }},
        {"no music manager", [](EditWorld &world) { world.musicService = nullptr; }},
    };
    for (const Variant &variant : variants) {
        for (bool editing : {false, true}) {
            Compare<Edit, EditWorld>(
                ctx, std::string(variant.name) + (editing ? ", editing" : ", new"), "window dialog", variant.tweak,
                [&](Dialog &dialog, EditWorld &world) {
                    dialog->mRowHeight = 17; // unset in the original; without properties it stays
                    CustomPlaylist &mine = AddMine(world);
                    if (editing) EditPlaylist(dialog, mine);
                    Log("attached " + N(Attach(dialog, world)));
                    LogControls(dialog);
                    LogState(dialog);
                    LogButtons(world);
                    for (const FullButton *button : world.cloned) Log(button->name + ": " + button->Looks());
                    Log("detached " + N(dialog.Call<bool>(7, &world.dialog, nullptr)));
                    LogControls(dialog);
                    LogState(dialog);
                });
        }
    }
    // A list with 100 tracks takes one more, with 101 none.
    for (int count : {99, 100, 101}) {
        Compare<Edit, EditWorld>(
            ctx, N(count) + " tracks", "add.win.SetFlag(0x2,", Nothing, [&](Dialog &dialog, EditWorld &world) {
                EditPlaylist(dialog, AddLong(world, count));
                Attach(dialog, world);
                Run<void>(ctx, dialog, 0x717f86, &Adapters::AddActiveTrack);
                PickSong(world, 0);
                Click(dialog, world, Edit::kAddButton);
                world.list.selected = 0;
                Click(dialog, world, kDelete);
            });
    }
    Compare<Edit, EditWorld>(ctx, "the parts by hand", "set up 1", Nothing, [&](Dialog &dialog, EditWorld &world) {
        dialog->mWindow = As<ifaces::cIGZWin>(&world.dialog);
        Run<void>(ctx, dialog, 0x718891, &Adapters::LoadListStyle);
        Run<void>(ctx, dialog, 0x71872a, &Adapters::LoadListFont);
        LogControls(dialog);
        for (uint32_t id : {0x6000u, 0x2002u, 0x999999u}) {
            for (uint32_t iid : {kIidList, kIidWin, 0x12345678u}) {
                void *out = nullptr;
                Log("set up " + N(Run<bool>(ctx, dialog, 0x71850b, &Adapters::SetUpListBox, id, iid, &out)) + " " +
                    NameOf(U(out)));
                if (out) --static_cast<Obj *>(out)->refs;
            }
        }
        Run<void>(ctx, dialog, 0x718154, &Adapters::FindControls);
        LogControls(dialog);
        Run<void>(ctx, dialog, 0x719c5b, &Adapters::UpdateAcceptButton); // no list yet
        dialog->mTrackSpacingY = 9; // as the song list has 5 of its own
        Run<void>(ctx, dialog, 0x7187a6, &Adapters::MakeSongTrack);
        Run<void>(ctx, dialog, 0x718a80, &Adapters::MakeStationButtons);
        LogControls(dialog);
        LogState(dialog);
    });
}

DIFF_TEST(ui_winproc_edit_custom_playlist_show, 0x71977e) // and 0x7189c0, 0x718710, 0x718385, 0x7183a8
{
    SoundStands stands;
    const std::vector<Variant> loads = {
        {"loads", Nothing},
        {"no parent", [](EditWorld &world) { world.dialog.parent = nullptr; }},
        {"scripts missing", [](EditWorld &world) { world.scriptsLoad = false; }},
        {"scripts report a failure", [](EditWorld &world) { world.scriptsReport = false; }},
        {"no window in the script",
         [](EditWorld &world) {
             world.scripts.clear();
             world.makePanel = [] { return nullptr; };
         }},
        {"a window that takes no procedure", [](EditWorld &world) { world.dialog.faces.erase(kIidWinGen); }},
    };
    for (const Variant &variant : loads) {
        Compare<Edit, EditWorld>(ctx, variant.name, "LoadUIScript(0xbb40024,null,null,out,1)", variant.tweak,
                                 [](Dialog &dialog, EditWorld &) {
                                     Log("without a place: " + N(dialog.Call<bool>(26, nullptr)));
                                     Obj *controls = nullptr;
                                     Log("loaded " + N(dialog.Call<bool>(26, &controls)) + " " + NameOf(U(controls)));
                                     if (controls) --controls->refs;
                                     LogControls(dialog);
                                 });
    }
    Compare<Edit, EditWorld>(ctx, "shown", "winMgr.DoModal(dialog)", Nothing, [&](Dialog &dialog, EditWorld &world) {
        const auto show = [&] { return Run<bool>(ctx, dialog, 0x71977e, &Adapters::Show); };
        const auto hide = [&] { return Run<bool>(ctx, dialog, 0x718710, &Adapters::HideWindow); };
        Log("hidden without a window: " + N(hide()));
        Log("shown without a window: " + N(show()));
        Attach(dialog, world);
        world.modal = [&] {
            Log("showing " + N(dialog->mShowing));
            Log("shown again: " + N(show())); // while it shows: no second one
            Log("showing " + N(dialog->mShowing));
            dialog->mShowing = true;
            Log("hidden " + N(hide()));
            Log("showing " + N(dialog->mShowing));
            dialog->mPlayingSound = 0x77;
            Run<void>(ctx, dialog, 0x718385, &Adapters::Close);
        };
        Log("shown " + N(show()));
        LogState(dialog);
        world.winMgrService = nullptr;
        Log("shown without a window manager: " + N(show()));
        LogState(dialog);
        world.winMgrService = &world.winMgr;
    });
    Compare<Edit, EditWorld>(ctx, "messages", "closed 1", Nothing, [](Dialog &dialog, EditWorld &world) {
        Attach(dialog, world);
        for (uint32_t type : {0u, 0x8ca297e2u, 0x8ca297e3u}) {
            world.messageType = type;
            Log("closed " + N(dialog.CallFace<bool>(0xc, 3, &world.message)));
        }
        Log("another: closed " + N(dialog.CallFace<bool>(0xc, 3, &world.otherMessage)));
    });
}

DIFF_TEST(ui_winproc_edit_custom_playlist_name, 0x719c9e) // and 0x718411
{
    SoundStands stands;
    const auto original = ctx.Original<bool(__stdcall *)(cIGZWinTextEdit *)>(0x719c9e);
    uint64_t valid = 0, invalid = 0;
    {
        EditWorld world(ctx);
        const auto check = [&](cIGZWinTextEdit *edit, const std::string &name) {
            const bool expected = original(edit), got = Edit::IsNameValid(edit);
            ++ctx.cases;
            ++(expected ? valid : invalid);
            if (expected != got) ctx.Fail("'%s' is valid: %d, ours %d", name.c_str(), expected, got);
        };
        check(nullptr, "no edit");
        std::vector<std::string> names = {"", " ", "   ", "a", " a ", "_", "a_b", " _", "\t", "a\tb", "New Station"};
        for (int c = 1; c < 256; ++c) names.push_back(std::string("a") + static_cast<char>(c) + "b");
        for (uint32_t seed : fuzz::Seeds(300)) {
            std::mt19937 rng(seed);
            std::string name;
            for (uint32_t i = rng() % 24; i > 0; --i) name += "  _abcXYZ019.,:/\\*?\"<>|\t'&"[rng() % 28];
            names.push_back(name);
        }
        for (const std::string &name : names) {
            world.nameEdit.Type(name);
            check(world.nameEdit.As<cIGZWinTextEdit>(), name);
        }
        world.LogReferences();
        if (!gLog.empty()) ctx.Fail("IsNameValid does something: %s", gLog[0].c_str());
    }
    fuzz::RequireOccurred(ctx, "a valid name", valid, 50);
    fuzz::RequireOccurred(ctx, "an invalid name", invalid, 50);

    const std::vector<Variant> variants = {
        {"all there", Nothing},
        {"no accept button", [](EditWorld &world) { std::erase(world.panel.children, &world.accept); }},
        {"no edit", [](EditWorld &world) { std::erase(world.panel.children, &world.nameEdit); }},
    };
    for (const Variant &variant : variants) {
        Compare<Edit, EditWorld>(ctx, variant.name, "message", variant.tweak, [](Dialog &dialog, EditWorld &world) {
            const auto send = [&](uint32_t id) {
                WindowMessage message = Message(id, kButtonClick, Edit::kStopButton + 1);
                Log("message " + X(id) + ": " + N(dialog.Call<bool>(3, &world.dialog, &message)));
            };
            const auto sendAll = [&] {
                for (const char *name : {"", "typed", "ty_ped", " "}) {
                    world.nameEdit.Type(name);
                    for (uint32_t id : {0x9b1552d8u, static_cast<uint32_t>(WindowMessage::kFocusGained), 0x1234u}) send(id);
                }
            };
            for (uint32_t id : {0x9b1552d8u, static_cast<uint32_t>(WindowMessage::kFocusGained)}) send(id);
            Attach(dialog, world);
            sendAll();
            send(WindowMessage::kCommand);
        });
    }
}

// ---- stations --------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_edit_custom_playlist_stations, 0x718347) // and 0x719aa1, 0x719b2e, 0x719640, 0x7196df, 0x718fd1
{
    SoundStands stands;
    Compare<Edit, EditWorld>(ctx, "without a window", "stations", Nothing, [&](Dialog &dialog, EditWorld &) {
        dialog->mStationTitleCount = 3;
        Run<void>(ctx, dialog, 0x719aa1, &Adapters::SelectStationButton, kFirst);
        Run<void>(ctx, dialog, 0x719b2e, &Adapters::LayOutStationButtons);
        Run<void>(ctx, dialog, 0x718fd1, &Adapters::ShowStation);
        LogState(dialog);
    });
    Compare<Edit, EditWorld>(ctx, "clicks", "songHost.MoveTo(145,33)", Nothing, [&](Dialog &dialog, EditWorld &world) {
        Attach(dialog, world);
        for (uint32_t button : {kFirst + 1, kFirst - 1, kFirst, kFirst + 6, kFirst + 7, kFirst + 5, kFirst + 4}) {
            Click(dialog, world, button);
            LogButtons(world);
            LogState(dialog);
        }
        WindowMessage message = Message(WindowMessage::kCommand, 0, kFirst + 2);
        Run<void>(ctx, dialog, 0x718347, &Adapters::OnStationClick, &message);
        Log("by slot " + N(dialog.Call<bool>(25, &world.dialog, &message)));
        dialog->mFirstVisibleButton = 0x9999; // no such button: every one goes to the corner
        Run<void>(ctx, dialog, 0x719b2e, &Adapters::LayOutStationButtons);
        dialog->mStationTitleCount = 0;
        Run<void>(ctx, dialog, 0x719b2e, &Adapters::LayOutStationButtons);
        dialog->mSongTrack = nullptr;
        Run<void>(ctx, dialog, 0x718fd1, &Adapters::ShowStation);
    });
    uint64_t downs = 0, ups = 0;
    for (uint32_t seed : fuzz::Seeds(40)) {
        Compare<Edit, EditWorld>(
            ctx, "seed " + N(static_cast<int32_t>(seed)), "stations", [seed](EditWorld &world) {
                std::mt19937 rng(seed ^ 0x5eed);
                for (int i = 6; i < 6 + static_cast<int>(rng() % 5); ++i) {
                    world.AddStation(SoundWorld::MakeStation(i, static_cast<int>(rng() % 4)));
                }
                world.area.height = 30 + static_cast<int32_t>(rng() % 120);
            },
            [&, seed](Dialog &dialog, EditWorld &world) {
                std::mt19937 rng(seed);
                Attach(dialog, world);
                for (int step = 0; step < 25; ++step) {
                    const bool canGoDown = dialog->mScrollOffset + dialog->mVisibleStations < dialog->mStationCount;
                    switch (rng() % 3) {
                    case 0:
                        Click(dialog, world, kFirst + rng() % (dialog->mStationCount + 1));
                        break;
                    case 1:
                        if (!canGoDown) break;
                        world.stationsUp.isOn = world.stationsDown.isOn = true;
                        ++downs;
                        if (rng() % 2) Click(dialog, world, Edit::kStationsDownButton);
                        else Run<void>(ctx, dialog, 0x719640, &Adapters::ScrollStationsDown);
                        break;
                    default:
                        if (dialog->mScrollOffset == 0) break;
                        ++ups;
                        if (rng() % 2) Click(dialog, world, Edit::kStationsUpButton);
                        else Run<void>(ctx, dialog, 0x7196df, &Adapters::ScrollStationsUp);
                        break;
                    }
                    LogButtons(world);
                    LogState(dialog);
                }
            });
    }
    fuzz::RequireOccurred(ctx, "the stations were scrolled down", downs, 60);
    fuzz::RequireOccurred(ctx, "the stations were scrolled up", ups, 60);
}

// ---- the playlist ----------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_edit_custom_playlist_tracks, 0x719e25) // and 0x717f86, 0x7195c8, 0x719036, 0x7190fa, 0x71861d,
                                                            // 0x7194b3, 0x718d83, 0x719efe
{
    SoundStands stands;
    Compare<Edit, EditWorld>(ctx, "without a list", "selected 0", Nothing, [&](Dialog &dialog, EditWorld &world) {
        Log("selected " + N(Command(dialog, world, kRowSelected, Edit::kTrackList)));
        Run<void>(ctx, dialog, 0x7195c8, &Adapters::RemoveTrack);
        Run<void>(ctx, dialog, 0x717f86, &Adapters::AddActiveTrack);
        Run<void>(ctx, dialog, 0x719882, &Adapters::PlaySelectedTrack);
        LogState(dialog);
    });
    Compare<Edit, EditWorld>(ctx, "rows", "selected 1", Nothing, [&](Dialog &dialog, EditWorld &world) {
        EditPlaylist(dialog, AddMine(world));
        Attach(dialog, world);
        for (int32_t row : {-1, 0, 1, 3}) {
            world.list.selected = row;
            for (uint32_t list : {Edit::kTrackList, Edit::kTrackList + 1}) {
                Log("selected " + N(Command(dialog, world, kRowSelected, list)));
            }
            LogState(dialog);
        }
        WindowMessage message = Message(WindowMessage::kCommand, 0, Edit::kTrackList);
        Log("by hand " + N(Run<bool>(ctx, dialog, 0x71861d, &Adapters::OnRowSelected, As<ifaces::cIGZWin>(&world.dialog),
                                     &message)));
        dialog->mRemoveButton = nullptr;
        Log("without a remove button " + N(Command(dialog, world, kRowSelected, Edit::kTrackList)));
        Log("another command " + N(Command(dialog, world, 0x1234, Edit::kAddButton)));
        Run<void>(ctx, dialog, 0x7194b3, &Adapters::RefillList);
        dialog->mSelectedRow = -1; // moving nothing
        Run<void>(ctx, dialog, 0x719036, &Adapters::MoveTrackDown);
        LogState(dialog);
        dialog->mSelectedRow = 4;
        Run<void>(ctx, dialog, 0x7190fa, &Adapters::MoveTrackUp);
        LogState(dialog);
        Run<void>(ctx, dialog, 0x718d83, &Adapters::FillFromPlaylist);
        LogState(dialog);
    });

    uint64_t adds = 0, removes = 0, moves = 0;
    for (uint32_t seed : fuzz::Seeds(60)) {
        Compare<Edit, EditWorld>(
            ctx, "seed " + N(static_cast<int32_t>(seed)), "tracks", Nothing, [&, seed](Dialog &dialog, EditWorld &world) {
                std::mt19937 rng(seed);
                if (seed % 3) EditPlaylist(dialog, AddMine(world));
                Attach(dialog, world);
                for (int step = 0; step < 30; ++step) {
                    const auto count = static_cast<int32_t>(dialog->mTracks.size());
                    const bool there = dialog->mSelectedRow >= 0 && dialog->mSelectedRow < count;
                    switch (rng() % 8) {
                    case 0:
                        Click(dialog, world, kFirst + rng() % 5);
                        break;
                    case 1:
                        if (const uint32_t songs = SongCount(world)) PickSong(world, rng() % songs);
                        break;
                    case 2:
                    case 3:
                        Click(dialog, world, Edit::kAddButton);
                        ++adds;
                        break;
                    case 4:
                        world.list.selected = static_cast<int32_t>(rng() % (count + 1)) - 1;
                        Log("selected " + N(Command(dialog, world, kRowSelected, Edit::kTrackList)));
                        break;
                    case 5:
                        if (rng() % 2) world.nameEdit.Type(rng() % 2 ? "name" : "");
                        Click(dialog, world, kDelete);
                        ++removes;
                        break;
                    case 6:
                        if (!there || dialog->mSelectedRow == count - 1) break;
                        world.down.isOn = true;
                        Click(dialog, world, Edit::kMoveDownButton);
                        ++moves;
                        break;
                    default:
                        if (!there || dialog->mSelectedRow == 0) break;
                        world.up.isOn = true;
                        Click(dialog, world, Edit::kMoveUpButton);
                        ++moves;
                        break;
                    }
                    LogState(dialog);
                }
            });
    }
    fuzz::RequireOccurred(ctx, "a track was added", adds, 100);
    fuzz::RequireOccurred(ctx, "a track was removed", removes, 100);
    fuzz::RequireOccurred(ctx, "a track was moved", moves, 60);
}

DIFF_TEST(ui_winproc_edit_custom_playlist_save, 0x7191be) // and 0x719e25, 0x718385
{
    SoundStands stands;
    const char *const names[] = {"mine", "  spaces around  ", "fresh", "taken", "", "   ",
                                 "a name that needs memory of its own"};
    const std::vector<Variant> variants = {
        {"all there", Nothing},
        {"no playlist manager", [](EditWorld &world) { world.managerObj = nullptr; }},
    };
    for (const Variant &variant : variants) {
        for (const char *name : names) {
            for (bool editing : {false, true}) {
                Compare<Edit, EditWorld>(
                    ctx, std::string(variant.name) + ", '" + name + "'" + (editing ? ", editing" : ", new"),
                    "winMgr.SendInputEvent(0xf,dialog,1)",
                    [&](EditWorld &world) {
                        variant.tweak(world);
                        for (const char *taken : {"taken", "taken1", "taken2", "New Station"}) {
                            world.taken[taken] = &world.Make<Obj>("found");
                        }
                    },
                    [&](Dialog &dialog, EditWorld &world) {
                        CustomPlaylist &mine = AddMine(world);
                        if (editing) EditPlaylist(dialog, mine);
                        Attach(dialog, world);
                        PickSong(world, 2);
                        Click(dialog, world, Edit::kAddButton);
                        world.nameEdit.Type(name);
                        Run<void>(ctx, dialog, 0x7191be, &Adapters::Save);
                        LogState(dialog);
                        dialog->mPlayingSound = 0x99;
                        Click(dialog, world, Edit::kAcceptButton);
                        LogState(dialog);
                        Click(dialog, world, kCancel);
                    });
            }
        }
    }
}

// ---- listening -------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_edit_custom_playlist_preview, 0x719882) // and 0x7193eb, 0x7199ea, 0x719a4e, 0x719efe
{
    SoundStands stands;
    const std::vector<Variant> variants = {
        {"all there", Nothing},
        {"music off", [](EditWorld &world) { world.musicOn = false; }},
        {"no music setting", [](EditWorld &world) { world.musicSetting = false; }},
        {"no sound manager", [](EditWorld &world) { world.soundService = nullptr; }},
        {"no music manager",
         [](EditWorld &world) {
             world.musicService = nullptr;
         }},
    };
    for (const Variant &variant : variants) {
        Compare<Edit, EditWorld>(ctx, variant.name, "tracks", variant.tweak, [&](Dialog &dialog, EditWorld &world) {
            EditPlaylist(dialog, AddMine(world));
            Attach(dialog, world);
            const auto start = [&](uint32_t sound) {
                Run<void>(ctx, dialog, 0x7199ea, &Adapters::StartTrack, sound, 0x12u, sound + 1);
            };
            const auto stop = [&](uint32_t sound) { Run<void>(ctx, dialog, 0x719a4e, &Adapters::StopTrack, sound); };
            const auto preview = [&](bool on) {
                Run<void>(ctx, dialog, 0x7193eb, &Adapters::SetPreviewActive, Junk(on));
                LogState(dialog);
            };
            Click(dialog, world, Edit::kPlayButton); // no row
            const auto count = static_cast<int32_t>(dialog->mTracks.size());
            for (int32_t row : {0, count - 1, count, count + 1}) {
                world.list.selected = row;
                world.play.isOn = world.stop.isOn = true;
                Click(dialog, world, Edit::kPlayButton);
                LogState(dialog);
            }
            Click(dialog, world, Edit::kStopButton);
            Run<void>(ctx, dialog, 0x719882, &Adapters::PlaySelectedTrack);
            LogState(dialog);
            start(0x20);
            stop(0x22);
            stop(0x21);
            stop(0);
            LogState(dialog);
            start(0x30);
            preview(true);
            preview(false);
            preview(false);
            preview(true);
            world.musicOn = false;
            Log("play " + N(Command(dialog, world, Edit::kCommandPlayTrack, 0x1111, 0x2222)));
            Log("play " + N(Command(dialog, world, Edit::kCommandPlayTrack, 0x3333, 0x4444)));
            LogState(dialog);
            Log("stop " + N(Command(dialog, world, Edit::kCommandStopTrack, 0x1111)));
            Log("stop " + N(Command(dialog, world, Edit::kCommandStopTrack, 0x3333)));
            LogState(dialog);
        });
    }
    Compare<Edit, EditWorld>(ctx, "a row's play button first", "music.Pause", Nothing, [](Dialog &dialog, EditWorld &world) {
        Attach(dialog, world);
        Log("play " + N(Command(dialog, world, Edit::kCommandPlayTrack, 0x1111, 0x2222)));
        LogState(dialog);
    });
}
