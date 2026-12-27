// Differential tests for the sound options' song list (docs/subsystems/ui-game):
//   - cTSWinProcSongTrack (0x78 bytes, vtables 0xdfc174, +8 0xdfc218, +0xc 0xdfc248)
//   - cTSTrackInfo, a song as the list keeps it (0x40 bytes), and CloneControl (0x742402)
//
// Each list scenario runs on an object the original built, on ours through our table, and on ours through the image's
// table with the hook rows in it (tests/ui_vacation_dialogs_fx.h, tests/ui_playlist_dialogs_fx.h). The rows are stand-ins
// on both sides: cTSWinProcTrackItem has tests of its own (tests/ui_win_proc_u10b.cpp, and its buttons here).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes). Getters without
// an effect are not compared, neither how often nor in which order they are asked: their answers show in what the code
// does.
//   - 0x77a8a9 (PopulateCell) takes the sound manager (0x77a90f) and lets it go without using it; ours does not.
//   - 0x77a22a (SetStation) asks for the sound manager again for every song (0x77a320), ours once: not run with one
//     that comes or goes. It leaves a song's +0x39 unset (0x77a31d is the last field written), and nothing reads it:
//     not compared.
//   - 0x779a94 (the constructor) leaves +0x34 to +0x47 unset (0x779ae6 to 0x779aed), and nothing reads them: not
//     compared.
//   - 0x77a12e (GetActiveTrack) without an active song copies one of which only the name is set (0x77a157); its caller
//     checks the name first. Only that is compared. An active song that is not in the list is read past it (0x77a169):
//     not run.
//   - 0x77a4eb (SetPage) and 0x77a444 (Refresh) read a page of rows unchecked (0x77a532, 0x77a4b7): not run with fewer
//     (no list window yet, or rows that failed to load).
//   - 0x77b16e (OnCommand) indexes the songs unchecked (0x77b1a4): not run with one that is not in the list.
//   - 0x742402 (CloneControl) sets the first sound twice (0x742628, 0x74267c), asks for the font twice
//     (0x7424a0, 0x742584) and for the control manager without using it (0x742587): the clone's looks are compared, not the
//     calls. A source without a font hands on an uninitialised id (0x7424ab): the clone's font is not compared then,
//     only that ours is 0.
//   - 0x77af37 (cTSWinProcTrackItem::OnButtonClick) takes the music and the sound manager for every button (0x77af4b,
//     0x77af57); ours takes the music manager for the one that uses it. A row without a window does not get clicks on its
//     name: 0x77a6b4 reads the window unchecked (0x77a6e0).
#include "ui_playlist_dialogs_fx.h"
#include "vt_pairs.h"

#include "ui/CloneControl.h"
#include "ui/ElideText.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace playdlg;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSongTrack+0", SongTrack::kOriginalVTable, &SongTrack::OwnVTable},
    {"cTSWinProcSongTrack+8", SongTrack::kOriginalFaceVTable, &SongTrack::OwnFaceVTable},
    {"cTSWinProcSongTrack+12", SongTrack::kOriginalMsgTargetVTable, &SongTrack::OwnMsgTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

using Adapters = cTSWinProcSongTrackAdapters;

std::string Describe(const cTSTrackInfo &track)
{
    return "'" + std::string(track.mName.ToChar()) + "' " + H(track.mTrackGuid) + " " + X(track.mCategoryId) + " " +
           X(track.mUnidentified2c) + " " + H(track.mStationGuid) + " " + N(track.mEnabled);
}
std::string DescribeAll(const cTSTrackInfo &track) { return Describe(track) + " " + N(track.mUnidentified39); }

cTSTrackInfo RandomTrack(std::mt19937 &rng)
{
    cTSTrackInfo track;
    track.mName.mString = std::string(rng() % 3 * 12, 'n') + N(static_cast<int32_t>(rng() % 1000));
    track.mTrackGuid = uint64_t(rng()) << 32 | rng();
    track.mCategoryId = rng();
    track.mUnidentified2c = rng();
    track.mStationGuid = uint64_t(rng()) << 32 | rng();
    track.mEnabled = rng() % 2 != 0;
    track.mUnidentified39 = rng() % 2 != 0;
    return track;
}

// ---- the song list's windows -----------------------------------------------------------------------------------------

struct ListWorld : SoundWorld {
    Win window{"list", 0x0cc3ba9b}, rowContainer{"rowContainer", 0x297}, frame{"frame", 5};
    Scrollbar scrollbar{"scrollbar", 0x299};
    Buffer container{"containerImage", 8, 8}, thumb{"thumbImage", 8, 8};

    explicit ListWorld(difftest::Context &ctx) : SoundWorld(ctx)
    {
        window.parent = &host;
        window.left = 9;
        window.top = 33;
        window.children = {&frame};
        frame.children = {&rowContainer, &scrollbar}; // not the window's own children
        rowContainer.left = 4;
        rowContainer.top = 40;
        rowContainer.height = 90; // three rows of 22 and 5 between them
        for (const Win *each : {&window, &rowContainer, &frame}) Watch(*each);
        Watch(scrollbar);
        watched.push_back(&container);
        watched.push_back(&thumb);
        const int songs[] = {4, 0, 9, 1, 3, 7};
        for (int i = 0; i < 6; ++i) AddStation(MakeStation(i, songs[i]));
        playing = {static_cast<uint32_t>(stations[2].tracks[4].id), static_cast<uint32_t>(stations[5].tracks[6].id)};
    }
};

void LogState(Subject<SongTrack> &subject)
{
    SongTrack &list = *subject.get();
    Log("window " + NameOf(U(list.mWindow)) + ", page " + N(list.mPage) + " of " + N(list.mVisibleCells) + " rows (" +
        N(static_cast<int32_t>(list.mCells.size())) + "), active " + N(list.mActiveTrack) + ", station " + H(list.mStation) +
        ", spacing " + N(list.mTrackSpacingY) + ", hide play " + N(list.mHidePlay) + ", " +
        N(static_cast<int32_t>(list.mTracks.size())) + " songs, scrollbar " + NameOf(U(list.mScrollbar.Get())) + ", rows in " +
        NameOf(U(list.mRowContainer.Get())));
}
void LogTracks(Subject<SongTrack> &subject)
{
    for (const cTSTrackInfo &track : subject->mTracks) Log(Describe(track));
}

bool Attach(Subject<SongTrack> &subject, ListWorld &world)
{
    WindowMessage message = Message(5);
    return subject.Call<bool>(6, &world.window, &message);
}

// The song slot 26 or the face's slot 9 hands out: made in the caller's block.
template <class... A> std::string TrackFrom(Subject<SongTrack> &subject, uint32_t face, unsigned slot, A... a)
{
    alignas(8) uint8_t block[sizeof(cTSTrackInfo)];
    std::memset(block, 0xcd, sizeof block);
    auto *const track = reinterpret_cast<cTSTrackInfo *>(block);
    const bool same = subject.CallFace<void *>(face, slot, track, a...) == track;
    // An empty one has a name only (the header).
    const std::string text = (track->mName.IsEmpty() ? "none" : Describe(*track)) + (same ? "" : " elsewhere");
    track->~cTSTrackInfo();
    return text;
}

struct Variant {
    const char *name;
    std::function<void(ListWorld &)> tweak;
};

} // namespace

// ---- a song ----------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_song_track_info, 0x779b99) // and 0x779d9f
{
    svcfx::AllocatorScope allocator;
    const auto copy = ctx.Original<void *(__thiscall *)(void *, const cTSTrackInfo *)>(0x779b99);
    const auto assign = ctx.Original<void *(__thiscall *)(void *, const cTSTrackInfo *)>(0x779d9f);
    for (uint32_t seed : fuzz::Seeds(200)) {
        std::mt19937 rng(seed);
        const cTSTrackInfo from = RandomTrack(rng);
        const cTSTrackInfo before = RandomTrack(rng);
        for (int way = 0; way < 3; ++way) { // the original, ours, and the hook rows' adapters
            alignas(8) uint8_t block[sizeof(cTSTrackInfo)];
            std::memset(block, 0xcd, sizeof block);
            auto *const track = reinterpret_cast<cTSTrackInfo *>(block);
            void *result = track;
            if (way == 0) result = copy(block, &from);
            else if (way == 1) ::new (static_cast<void *>(block)) cTSTrackInfo(from);
            else result = cTSTrackInfoAdapters::CopyConstruct(track, nullptr, from);
            ++ctx.cases;
            if (DescribeAll(*track) != DescribeAll(from) || result != track) {
                ctx.Fail("copy (way %d): %s for %s", way, DescribeAll(*track).c_str(), DescribeAll(from).c_str());
            }
            track->~cTSTrackInfo();

            cTSTrackInfo to = before;
            if (way == 0) result = assign(&to, &from);
            else if (way == 1) result = &(to = from);
            else result = cTSTrackInfoAdapters::Assign(&to, nullptr, from);
            ++ctx.cases;
            if (DescribeAll(to) != DescribeAll(from) || result != &to) {
                ctx.Fail("assignment (way %d): %s for %s", way, DescribeAll(to).c_str(), DescribeAll(from).c_str());
            }
        }
    }
}

// ---- lifetime and windows --------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_song_track_lifetime, 0x779a94) // and 0x779c14, 0x779dea, 0x77a3c1
{
    SoundStands stands;
    CheckLifetime<SongTrack>(
        ctx, "song list",
        [](SongTrack &list, SoundWorld &world) {
            Hold(world, list.mScrollbar, "scrollbar");
            Hold(world, list.mUnidentified4c, "4c");
            Hold(world, list.mRowContainer, "rowContainer");
            Hold(world, list.mUnidentified54, "54");
            Hold(world, list.mUnidentified58, "58");
            Hold(world, list.mUnidentified5c, "5c");
            for (int i = 0; i < 3; ++i) {
                SongTrack::Cell cell;
                Hold(world, cell.mWindow, "window");
                Hold(world, cell.mWinProc, "procedure");
                list.mCells.push_back(cell);
            }
            std::mt19937 rng(1);
            for (int i = 0; i < 4; ++i) list.mTracks.push_back(RandomTrack(rng));
        },
        [](SongTrack &list) {
            Log("references " + N(static_cast<int32_t>(list.mRefCount)) + ", rows " + N(list.mVisibleCells) + ", page " +
                N(list.mPage) + ", spacing " + N(list.mTrackSpacingY) + ", active " + N(list.mActiveTrack) + ", station " +
                H(list.mStation) + ", hide play " + N(list.mHidePlay) + ", window " + (list.mWindow ? "set" : "null") +
                ", " + N(static_cast<int32_t>(list.mTracks.size() + list.mCells.size())) + " entries, " +
                (list.mScrollbar || list.mUnidentified4c || list.mRowContainer || list.mUnidentified54 ||
                         list.mUnidentified58 || list.mUnidentified5c
                     ? "holds something"
                     : "holds nothing"));
        });
    CheckDeleting<SongTrack>(ctx, "song list");
    Compare<SongTrack, ListWorld>(
        ctx, "interfaces", "0x6cc39f29: at +0", [](ListWorld &) {},
        [](Subject<SongTrack> &subject, ListWorld &) {
            LogInterfaces(subject, {cITSWinProcSongTrack::kIID, cIGZWinProc::kIid, 1u, 0x12345678u});
            for (uint32_t face : {0u, 8u, 0xcu}) {
                Log("without a place: " + N(subject.CallFace<bool>(face, 0, cITSWinProcSongTrack::kIID, nullptr)));
                Log("counted: " + N(subject.CallFace<uint32_t>(face, 1)));
                Log("counted: " + N(subject.CallFace<uint32_t>(face, 2)));
            }
        });
}

DIFF_TEST(ui_winproc_song_track_attach, 0x77ab97) // and 0x779e92, 0x779fbd, 0x77a18d, 0x77a193, 0x77b247
{
    SoundStands stands;
    const std::vector<Variant> variants = {
        {"all there", [](ListWorld &) {}},
        {"in the options panel", [](ListWorld &world) { world.host.id = 0x800600; }},
        {"images of the script's own",
         [](ListWorld &world) {
             world.scrollbar.container = &world.container;
             world.scrollbar.thumb = &world.thumb;
         }},
        {"its own thumb", [](ListWorld &world) { world.scrollbar.thumb = &world.thumb; }},
        {"no track image", [](ListWorld &world) { world.missingImages = {0xe9f50525}; }},
        {"no thumb image", [](ListWorld &world) { world.missingImages = {0xe9f50520}; }},
        {"no scroll bar", [](ListWorld &world) { world.frame.children = {&world.rowContainer}; }},
        {"no row container", [](ListWorld &world) { world.frame.children = {&world.scrollbar}; }},
        {"room for one", [](ListWorld &world) { world.rowContainer.height = 32; }},
        {"room for less than one", [](ListWorld &world) { world.rowContainer.height = 31; }},
        {"room for ten", [](ListWorld &world) { world.rowContainer.height = 5 + 27 * 10 + 26; }},
        {"no scripts", [](ListWorld &world) { world.scriptsLoad = false; }},
        {"scripts that report a failure", [](ListWorld &world) { world.scriptsReport = false; }},
        {"scripts without a window", [](ListWorld &world) { world.makePanel = [] { return nullptr; }; }},
    };
    for (const Variant &variant : variants) {
        Compare<SongTrack, ListWorld>(
            ctx, variant.name, "LoadUIScript(0x49060f0", variant.tweak, [](Subject<SongTrack> &subject, ListWorld &world) {
                Log("attached " + N(Attach(subject, world)));
                LogState(subject);
                for (const SongTrack::Cell &cell : subject->mCells) {
                    Log("row " + NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? " with" : " without") + " a procedure");
                }
                Log("detached " + N(subject.Call<bool>(7, &world.window, nullptr)));
                LogState(subject);
            });
    }
    Compare<SongTrack, ListWorld>(
        ctx, "spacing 10 set first", "3 rows", [](ListWorld &world) { world.rowContainer.height = 110; },
        [](Subject<SongTrack> &subject, ListWorld &world) {
            subject.CallFace<void>(8, 8, 10u);
            Attach(subject, world);
            LogState(subject);
        });
    Compare<SongTrack, ListWorld>(
        ctx, "no window", "attached 0", [](ListWorld &) {}, [](Subject<SongTrack> &subject, ListWorld &) {
            Log("attached " + N(subject.Call<bool>(6, nullptr, nullptr)));
            LogState(subject);
            subject.Call<void>(35);
            subject.Call<void>(36);
            Log("visible " + N(subject.Call<bool>(37)));
            subject.Call<void>(38, 0u);
            LogState(subject);
        });
    // Attached again, it lets go of the scroll bar and the container it had.
    Compare<SongTrack, ListWorld>(
        ctx, "attached twice", "of 3 rows (6)", [](ListWorld &) {}, [](Subject<SongTrack> &subject, ListWorld &world) {
            Attach(subject, world);
            Attach(subject, world);
            LogState(subject);
        });
}

DIFF_TEST(ui_winproc_song_track_scrollbar, 0x779e92)
{
    SoundStands stands;
    for (uint32_t iid : {0x4b42da53u, kIidWin, 0x12345678u}) {
        for (uint32_t id : {0x299u, 0x297u, 0x29au}) {
            Compare<SongTrack, ListWorld>(
                ctx, "scroll bar " + X(id) + " as " + X(iid), "bound", [](ListWorld &) {},
                [&](Subject<SongTrack> &subject, ListWorld &world) {
                    void *out = nullptr;
                    const bool bound = Run<bool>(ctx, subject, 0x779e92, &Adapters::BindScrollbar, As<ifaces::cIGZWin>(&world.window),
                                                 id, iid, &out);
                    Log("bound " + N(bound) + " " + NameOf(U(out)));
                    if (out) --static_cast<Obj *>(out)->refs;
                });
        }
    }
}

// ---- the rows --------------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_song_track_cells, 0x779fbd) // and 0x77a8a9; slots 29 and 30 (0x7486ac, 0x74704a)
{
    SoundStands stands;
    for (bool hidePlay : {false, true}) {
        Compare<SongTrack, ListWorld>(
            ctx, "one row", "item.SetTrackInfo(song 2.8,", [](ListWorld &) {},
            [hidePlay](Subject<SongTrack> &subject, ListWorld &world) {
                Attach(subject, world);
                subject.CallFace<void>(8, 10, Junk(hidePlay));
                subject.CallFace<void>(8, 4, world.stations[2].id);
                SongTrack::Cell cell;
                Log("made " + N(subject.Call<bool>(27, &world.panel, &cell)));
                Log(NameOf(U(cell.mWindow.Get())) + (cell.mWinProc ? " with" : " without") + " a procedure");
                for (uint32_t index : {0u, 4u, 8u, 9u, 0xffffffffu}) {
                    Log("filled with " + N(static_cast<int32_t>(index)) + ": " + N(subject.Call<bool>(31, &cell, index)));
                }
                subject.Call<void>(29, &cell);
                subject.Call<void>(30, &cell);
                SongTrack::Cell empty;
                Log("without a procedure: " + N(subject.Call<bool>(31, &empty, 0u)));
                subject.Call<void>(29, &empty);
                subject.Call<void>(30, &empty);
                SongTrack::Cell other;
                Hold(world, other.mWinProc, "another procedure");
                Log("with another: " + N(subject.Call<bool>(31, &other, 0u)));
            });
    }
}

DIFF_TEST(ui_winproc_song_track_station, 0x77a22a) // and 0x77a444, 0x77a4eb
{
    SoundStands stands;
    const std::vector<Variant> variants = {
        {"all there", [](ListWorld &) {}},
        {"nothing plays", [](ListWorld &world) { world.playing.clear(); }},
        {"two play", // the later one is the active one
         [](ListWorld &world) {
             for (int song : {1, 7}) world.playing.push_back(static_cast<uint32_t>(world.stations[2].tracks[song].id));
         }},
        {"no music manager", [](ListWorld &world) { world.musicService = nullptr; }},
        {"no sound manager", [](ListWorld &world) { world.soundService = nullptr; }},
        {"no scroll bar", [](ListWorld &world) { world.frame.children = {&world.rowContainer}; }},
        {"room for one", [](ListWorld &world) { world.rowContainer.height = 40; }},
        {"room for nine", [](ListWorld &world) { world.rowContainer.height = 5 + 27 * 9; }},
    };
    for (const Variant &variant : variants) {
        Compare<SongTrack, ListWorld>(
            ctx, variant.name, "station 0x", variant.tweak, [](Subject<SongTrack> &subject, ListWorld &world) {
                Attach(subject, world);
                for (int station : {2, 2, 0, 1, 5, 3, 4}) {
                    Log("station " + N(station));
                    subject.CallFace<void>(8, 4, world.stations[static_cast<size_t>(station)].id);
                    LogState(subject);
                    LogTracks(subject);
                }
                subject.CallFace<void>(8, 4, uint64_t(0x5000000100000008)); // no such station
                LogState(subject);
            });
    }
    // Two ids that share a half are two stations.
    Compare<SongTrack, ListWorld>(
        ctx, "halves of an id", "station 0x700000001", [](ListWorld &) {}, [](Subject<SongTrack> &subject, ListWorld &world) {
            Attach(subject, world);
            for (uint64_t id : {0x700000001ull, 0x800000001ull, 0x800000002ull, 0x1ull, 0x0ull}) {
                subject.CallFace<void>(8, 4, id);
                LogState(subject);
            }
        });
    // Without a container the rows go to the window's own corner, 25 apart.
    Compare<SongTrack, ListWorld>(
        ctx, "no row container", "row5.MoveTo(0,130)", [](ListWorld &world) { world.frame.children = {&world.scrollbar}; },
        [](Subject<SongTrack> &subject, ListWorld &world) {
            Attach(subject, world);
            subject.CallFace<void>(8, 4, world.stations[2].id);
            LogState(subject);
        });
}

// and 0x77a0f4, 0x77a12e, 0x77a18d, 0x77a193, 0x77a199, 0x77a1b6, 0x77a1c0, 0x77a980, 0x779e53, 0x779e8a, and the folded
// 0x62bb67, 0x62b2ea and 0x77a218
DIFF_TEST(ui_winproc_song_track_commands, 0x77b16e)
{
    SoundStands stands;
    Compare<SongTrack, ListWorld>(
        ctx, "messages", "handled 1", [](ListWorld &) {}, [](Subject<SongTrack> &subject, ListWorld &world) {
            WindowMessage scrolled = Message(SongTrack::kMsgScrollbarValueChanged);
            Log("scrolled without a scroll bar: " + N(subject.Call<bool>(3, &world.window, &scrolled)));
            Attach(subject, world);
            subject.CallFace<void>(8, 4, world.stations[2].id);
            for (int32_t value : {1, 2, 3, 0, 7}) {
                world.scrollbar.value = value;
                Log("scrolled " + N(subject.Call<bool>(3, &world.window, &scrolled)));
                LogState(subject);
            }
            WindowMessage other = Message(0x1234);
            Log("another " + N(subject.Call<bool>(3, &world.window, &other)));
            WindowMessage command = Message(WindowMessage::kCommand, kTrackToggled, 1, 5);
            Log("handled " + N(subject.Call<bool>(3, &world.window, &command)));
            LogTracks(subject);
            for (uint32_t id : {kButtonClick, kRowSelected, 0u}) {
                WindowMessage unknown = Message(WindowMessage::kCommand, id, 1, 2);
                Log("command " + X(id) + ": " + N(subject.Call<bool>(13, &world.window, &unknown)));
            }
            WindowMessage click = Message(WindowMessage::kCommand, kButtonClick);
            Log("button " + N(subject.Call<bool>(39, &world.window, &click)));
            Log("message " + N(subject.CallFace<bool>(0xc, 3, nullptr)));
            Log("images " + X(subject.Call<uint32_t>(32)) + " " + X(subject.Call<uint32_t>(33)));
        });

    uint64_t toggled = 0, scrolls = 0, handedOut = 0, added = 0;
    for (uint32_t seed : fuzz::Seeds(60)) {
        Compare<SongTrack, ListWorld>(
            ctx, "seed " + N(static_cast<int32_t>(seed)), "window list", [seed](ListWorld &world) {
                std::mt19937 rng(seed ^ 0x5eed);
                world.rowContainer.height = 32 + static_cast<int32_t>(rng() % 150);
                if (rng() % 5 == 0) world.frame.children = {&world.rowContainer};
            },
            [&, seed](Subject<SongTrack> &subject, ListWorld &world) {
                std::mt19937 rng(seed);
                Attach(subject, world);
                for (int step = 0; step < 40; ++step) {
                    const auto count = static_cast<uint32_t>(subject->mTracks.size());
                    const uint32_t value = rng();
                    switch (rng() % 16) {
                    case 0:
                    case 1:
                        subject.CallFace<void>(8, 4, world.stations[value % 6].id);
                        break;
                    case 2:
                    case 3: {
                        world.scrollbar.value = static_cast<int32_t>(value % 6);
                        WindowMessage message = Message(SongTrack::kMsgScrollbarValueChanged);
                        Log("scrolled " + N(subject.Call<bool>(3, &world.window, &message)));
                        ++scrolls;
                        break;
                    }
                    case 4:
                        subject.Call<void>(38, value % 5);
                        break;
                    case 5:
                        subject.CallFace<void>(8, 6);
                        break;
                    case 6:
                        subject.CallFace<void>(8, 5, static_cast<int32_t>(value % 400) - 200);
                        break;
                    case 7:
                        subject.CallFace<void>(8, 7, static_cast<int32_t>(value % (count + 1)) - 1);
                        break;
                    case 8:
                    case 9: {
                        if (count == 0) break;
                        WindowMessage message = Message(WindowMessage::kCommand, kTrackToggled, value % 3, rng() % count);
                        Log("toggled " + N(subject.Call<bool>(13, &world.window, &message)));
                        ++toggled;
                        break;
                    }
                    case 10:
                        subject.CallFace<void>(8, 8, value % 12);
                        break;
                    case 11:
                        subject.CallFace<void>(8, 10, Junk(value % 2 != 0));
                        break;
                    case 12: {
                        const cTSTrackInfo track = RandomTrack(rng);
                        subject.Call<void, cTSTrackInfo>(25, track);
                        ++added;
                        break;
                    }
                    case 13:
                        if (value % 4 == 0) subject.CallFace<void>(8, 3);
                        else if (value % 4 == 1) subject.Call<bool>(7, &world.window, nullptr);
                        break;
                    case 14:
                        if (value % 3 == 0) subject.Call<void>(35);
                        else if (value % 3 == 1) subject.Call<void>(36);
                        else world.window.flags ^= 1;
                        Log("visible " + N(subject.Call<bool>(37)) + " " + NameOf(U(subject.Call<void *>(34))));
                        break;
                    default:
                        world.playing = {static_cast<uint32_t>(world.stations[value % 6].id)};
                        if (!world.stations[value % 6].tracks.empty()) {
                            world.playing = {static_cast<uint32_t>(world.stations[value % 6].tracks.back().id)};
                        }
                        break;
                    }
                    const auto now = static_cast<uint32_t>(subject->mTracks.size());
                    const int32_t active = subject->mActiveTrack;
                    if (active < 0 || static_cast<uint32_t>(active) < now) {
                        Log("active " + TrackFrom(subject, 8, 9));
                        ++handedOut;
                    }
                    if (now != 0) Log("one " + TrackFrom(subject, 0, 26, value % now));
                    Log("count " + N(subject.Call<uint32_t>(28)));
                    LogState(subject);
                }
                LogTracks(subject);
            });
    }
    fuzz::RequireOccurred(ctx, "a song was turned on or off", toggled, 60);
    fuzz::RequireOccurred(ctx, "the list was scrolled", scrolls, 60);
    fuzz::RequireOccurred(ctx, "the active song was handed out", handedOut, 60);
    fuzz::RequireOccurred(ctx, "a song was added", added, 30);
}

// ---- a row's buttons --------------------------------------------------------------------------------------------------

struct RowWorld : SoundWorld {
    Win row{"row", 0x0cc3ba9c}, background{"background", 7}, preview{"preview", 8};
    Bitmap highlight{"highlight", 5}, selected{"selected", 6};
    FullButton enabled{"enabled", 1}, play{"play", 2}, stop{"stop", 3}, nameButton{"name", 4};
    Win *previewWindow = &preview; // the user data of the row's parent

    explicit RowWorld(difftest::Context &ctx) : SoundWorld(ctx)
    {
        row.parent = &panel;
        row.children = {&background};
        background.width = 77;
        background.height = 21;
        panel.On<6, 0>([this](const uint32_t *) { return U(&winMgr); });
        panel.On<100, 0>([this](const uint32_t *) { return U(previewWindow); });
        winMgr.On<13, 2>([](const uint32_t *a) { return Log("posted to " + NameOf(a[0]) + Words(a[1])), 0u; });
        preview.On<3, 1>([](const uint32_t *a) { return Log("sent to the preview window" + Words(a[0])), true; });
        for (const Win *window : {&row, &background, &preview}) Watch(*window);
        for (const Control *control : std::initializer_list<const Control *>{&highlight, &selected, &enabled, &play, &stop,
                                                                             &nameButton})
            Watch(*control);
    }
    static std::string Words(uint32_t message)
    {
        std::string line = ":";
        for (int i = 0; i < 4; ++i) line += " " + X(reinterpret_cast<const uint32_t *>(message)[i]);
        return line;
    }
};

void __cdecl StandElideText(cRZString *text, uint32_t font, int32_t width, int32_t height, bool wrap)
{
    difftest::NotCounted quiet;
    Log("elided " + X(font) + " " + N(width) + " " + N(height) + " " + N(wrap));
    text->FromChar("elided");
}

DIFF_TEST(ui_winproc_song_track_item_button, 0x77af37)
{
    WorldStands stands;
    shape::StandIn elide{0x74190e, &ui_text::ElideText, &StandElideText};
    uint64_t pressed[7] = {}, sent = 0, toggled = 0;
    for (uint32_t seed : fuzz::Seeds(400)) {
        std::mt19937 rng(seed);
        const uint32_t control = rng() % 7;
        const cTSTrackInfo track = RandomTrack(rng);
        const bool isOn = rng() % 2 != 0, isPlaying = rng() % 2 != 0, direct = rng() % 4 == 0;
        const bool hasWindow = control == 4 || rng() % 5 != 0, hasPreview = rng() % 4 != 0, hasMusic = rng() % 5 != 0;
        const uint32_t slot = rng();
        const char *const expected[] = {"answer 1", "posted to panel", "play.win.Hide", "stop.win.Hide", "posted to panel",
                                        "answer 1", "answer 1"};
        Compare<cTSWinProcTrackItem, RowWorld>(
            ctx, "row button, seed " + N(static_cast<int32_t>(seed)), control == 1 && !hasWindow ? "answer 1" : expected[control],
            [&](RowWorld &world) {
                world.enabled.isOn = isOn;
                if (isPlaying) world.playing = {track.mCategoryId};
                if (!hasPreview) world.previewWindow = nullptr;
                if (!hasMusic) world.musicService = nullptr;
            },
            [&](Subject<cTSWinProcTrackItem> &subject, RowWorld &world) {
                cTSWinProcTrackItem &row = *subject.get();
                if (hasWindow) row.mWindow = world.row.As<ifaces::cIGZWin>();
                row.mSelectedImage = world.selected.As<cIGZWinBitmap>();
                row.mHighlightImage = world.highlight.As<cIGZWinBitmap>();
                row.mEnabledBox = world.enabled.As<cIGZWinBtn>();
                row.mPlayButton = world.play.As<cIGZWinBtn>();
                row.mStopButton = world.stop.As<cIGZWinBtn>();
                row.mNameButton = world.nameButton.As<cIGZWinBtn>();
                row.mTrackInfo = track;
                row.mSlotId = slot;
                row.mIndex = ~slot;
                WindowMessage message = Message(WindowMessage::kCommand, kButtonClick, control, rng());
                const bool answer = direct ? Run<bool>(ctx, subject, 0x77af37, &cTSWinProcTrackItemAdapters::OnButtonClick,
                                                       &world.row, &message)
                                           : subject.Call<bool>(13, &world.row, &message);
                Log("answer " + N(answer) + ", " + DescribeAll(row.mTrackInfo) + ", selected " + N(row.mSelected));
            });
        ++pressed[control];
        if ((control == 2 || control == 3) && hasWindow && hasPreview) ++sent;
        if (control == 1 && hasMusic) ++toggled;
    }
    for (uint32_t control = 1; control <= 4; ++control) {
        fuzz::RequireOccurred(ctx, "each button was pressed", pressed[control], 30);
    }
    fuzz::RequireOccurred(ctx, "a preview was asked for", sent, 40);
    fuzz::RequireOccurred(ctx, "a song was turned on or off", toggled, 25);
}

// ---- CloneControl ----------------------------------------------------------------------------------------------------

DIFF_TEST(ui_winproc_song_track_clone_control, 0x742402)
{
    SoundStands stands;
    const auto original = ctx.Original<bool(__cdecl *)(cIGZWinBtn *, uint32_t, void **)>(0x742402);
    uint64_t copies = 0, withoutFont = 0;
    // What the clone looks like, and what the caller gets.
    const auto clone = [&](bool ours, uint32_t seed, uint32_t iid, bool haveSource, bool haveClass) {
        SoundWorld world(ctx);
        world.haveButtonClass = haveClass;
        std::mt19937 rng(seed);
        FullButton source("source", 0x201);
        Obj image("image");
        source.Randomize(rng, &image);
        source.isOn = rng() % 2 != 0;
        if (rng() % 4 == 0) source.font = 0;
        gLog.clear();
        void *out = reinterpret_cast<void *>(0x5a5a5a5a);
        difftest::AllocationCounter counter;
        auto *const button = haveSource ? source.As<cIGZWinBtn>() : nullptr;
        const bool made = ours ? CloneControl(button, iid, &out) : original(button, iid, &out);
        Log("made " + N(made));
        if (!haveSource || !haveClass) {
            Log("out " + X(U(out)));
        } else {
            FullButton &copy = *world.cloned.at(0);
            if (source.font == 0) {
                if (ours && copy.font != 0) ctx.Fail("seed %u: font 0x%x for a source without one", seed, copy.font);
                copy.font = 0;
                ++withoutFont;
            }
            Log(NameOf(U(out)) + ": " + copy.Looks() + " id " + X(copy.window.id));
            Log("source: " + source.Looks());
            if (out) --static_cast<Obj *>(out)->refs;
            ++copies;
        }
        if (counter.Blocks() != 0) ctx.Fail("seed %u: %s leaves blocks", seed, ours ? "ours" : "the original");
        if (source.refs != 0 || image.refs != 0) Log("references " + N(source.refs) + " " + N(image.refs));
        world.LogReferences();
        return gLog;
    };
    for (uint32_t seed : fuzz::Seeds(300)) {
        const uint32_t iids[] = {kIidButton, kIidButton, kIidWin, 0x12345678};
        const uint32_t iid = iids[seed % 4];
        const std::vector<std::string> expected = clone(false, seed, iid, true, true);
        SameLogs(ctx, "clone, seed " + N(static_cast<int32_t>(seed)), expected, clone(true, seed, iid, true, true));
    }
    SameLogs(ctx, "no source", clone(false, 1, kIidButton, false, true), clone(true, 1, kIidButton, false, true));
    SameLogs(ctx, "no class", clone(false, 1, kIidButton, true, false), clone(true, 1, kIidButton, true, false));
    fuzz::RequireOccurred(ctx, "a button was copied", copies, 600);
    fuzz::RequireOccurred(ctx, "a button without a font was copied", withoutFont, 20);
}
