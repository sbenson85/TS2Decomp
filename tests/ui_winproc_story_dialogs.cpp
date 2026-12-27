// Differential tests for the two dialogs in which the player says what a Sim made: cTSWinProcNameSongDialog (0x2c bytes,
// vtables 0xdf2a84, +0xc 0xdf2b04, +0x20 0xdf2b3c) and cTSWinProcWriteNovelDialog (0x50 bytes, 0xdf2b8c, +0xc 0xdf2c0c,
// +0x20 0xdf2c44, +0x24 0xdf2c54). The world is tests/ui_winproc_dialogs_d4d_fx.h's.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x716749 (the constructor of the novel's dialog) leaves the pages and the choice as the memory has them; ours starts
//     them as 0x717911 does. Nothing reads them before that one ran, and the lifetime test logs only the window.
// Preconditions (the original reads through these unchecked):
//   - 0x7165f9 (OnGenMessage5): the edit of the song's name (0x7166c8).
//   - 0x716259 (OnCommandA): a target (0x71628e), and an object when there is room for a song (0x7163d7).
//   - 0x717911 (OnGenMessage5) and the members it leads to: the dialog's children (0x717976, 0x7179e1); only the sliders may
//     be missing.
//   - 0x7175c9 and 0x717415 (MakeIcons, MakeGenres): the scripts of the places, which their pages then show (0x716c29).
#include "ui_winproc_dialogs_d4d_fx.h"

#include "gz/cIGZWinScrollbar2.h"
#include "ts/DataTableValue.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSWinProcNameSongDialog.h"
#include "ui/cTSWinProcWriteNovelDialog.h"

using namespace vacdlg;
using Song = cTSWinProcNameSongDialog;
using Novel = cTSWinProcWriteNovelDialog;

namespace vacdlg {
inline const ClassFacts kSong{Song::kSize, 0x716077, 0x7160bf, {}};
inline const ClassFacts kNovel{Novel::kSize, 0x716749, 0x71679b, {}};
template <> inline const ClassFacts &FactsOf<Song>() { return kSong; }
template <> inline const ClassFacts &FactsOf<Novel>() { return kNovel; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNameSongDialog+0", Song::kOriginalVTable, &Song::OwnVTable},
    {"cTSWinProcNameSongDialog+0xc", Song::kOriginalObjectVTable, &Song::OwnObjectVTable},
    {"cTSWinProcNameSongDialog+0x20", Song::kOriginalFaceVTable, &Song::OwnFaceVTable},
    {"cTSWinProcWriteNovelDialog+0", Novel::kOriginalVTable, &Novel::OwnVTable},
    {"cTSWinProcWriteNovelDialog+0xc", Novel::kOriginalObjectVTable, &Novel::OwnObjectVTable},
    {"cTSWinProcWriteNovelDialog+0x20", Novel::kOriginalFaceVTable, &Novel::OwnFaceVTable},
    {"cTSWinProcWriteNovelDialog+0x24", Novel::kOriginalFilterVTable, &Novel::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kDialogAccept = 0x11111111, kDialogCancel = 0x22222222; // cTSWinProcBaseDialog's own ids

template <class T> std::string BaseState(Subject<T> &dialog)
{
    return "state " + N(static_cast<int32_t>(dialog->mState)) + ", window " + NameOf(U(dialog->mWindow.mObject));
}

// ---- cTSWinProcNameSongDialog ----------------------------------------------------------------------------------------

// fakes: cIGZWinTextEdit
struct NameEdit : Obj {
    CaptionWin window{"edit.win", Song::kNameEdit, "  La la  "};
    std::string typed = "La la";
    NameEdit() : Obj("edit")
    {
        win = &window;
        faces[cIGZWinTextEdit::kIID] = this;
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<48, 0>([this](const uint32_t *) { return U(typed.c_str()); });
        On<82, 1>([this](const uint32_t *a) { return Log(name + ".SetFlagBits(" + X(a[0]) + ")"), 0u; });
    }
};

std::string Show(const DataTableValue &value)
{
    if (value.GetKind() == DataTableValue::kString) return std::string("'") + value.GetString() + "'";
    return N(static_cast<int32_t>(value.GetKind())) + ":" + N(value.AsInt());
}

// fakes: cITSDataTables, cITSStringPool, cITSCommonSystem
struct SongTables : Obj {
    Obj pool{"stringPool"}, common{"common"};
    std::set<std::string> texts;
    int32_t held = 0;
    bool hasTable = true;
    int32_t songs = 2;
    int32_t failingKey = -1; // the entry that cannot be written
    SongTables() : Obj("tables")
    {
        On<18, 2>([](const uint32_t *a) { return Log("tables.AddTable(" + N(a[0]) + "," + Text(a[1]) + ")"), true; });
        On<21, 1>([this](const uint32_t *a) { return a[0] == 6 && hasTable; });
        On<26, 3>([this](const uint32_t *a) {
            Log("tables.GetValue(" + N(a[0]) + "," + Show(*reinterpret_cast<const DataTableValue *>(a[1])) + ")");
            *reinterpret_cast<DataTableValue *>(a[2]) = DataTableValue(songs);
            return true;
        });
        On<27, 3>([this](const uint32_t *a) {
            const auto &key = *reinterpret_cast<const DataTableValue *>(a[1]);
            Log("tables.SetValue(" + N(a[0]) + "," + Show(key) + "," + Show(*reinterpret_cast<const DataTableValue *>(a[2])) + ")");
            return key.AsInt() != failingKey;
        });
        pool.On<6, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            ++held;
            return U(texts.insert(reinterpret_cast<const char *>(a[0])).first->c_str());
        });
        pool.On<7, 1>([this](const uint32_t *) { return static_cast<uint32_t>(--held); });
        common.On<20, 0>([this](const uint32_t *) { return U(&pool); });
    }
};

struct SongWorld : DialogWorld {
    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    DialogWin panel{"panel", Song::kNamePanel};
    NameEdit edit;
    Button accept{"accept", kDialogAccept}, cancel{"cancel", kDialogCancel};
    SongTables tables;
    Obj *tablesObj = &tables;
    SimObject instrument{"instrument"};
    Sim *al;

    explicit SongWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        dialog.width = 401;
        scripts[Song::kScriptInstance] = &dialog;
        panel.flags = kFlagEnabled;
        panel.children = {&edit};
        dialog.children = {&panel, &accept, &cancel};
        for (const Win *window : std::initializer_list<const Win *>{&host, &dialog, &panel, &edit.window}) WatchWindow(*window);
        for (const Control *control : {&accept, &cancel}) WatchControl(*control);
        for (const Obj *object : std::initializer_list<const Obj *>{&edit, &tables, &tables.pool, &tables.common, &instrument})
            watched.push_back(object);
        al = &AddSim(11, "Al", "Dee");
        al->row = 0xfeed000bu; // the neighbour's id, with what a word leaves above it
        al->neighbor.On<14, 1>([this](const uint32_t *a) { return (a[0] & 0xff) == 1 ? U(tablesObj) : 0u; });
        target.faces[SimObject::kIidPerson] = &al->person;
        instrument.On<15, 1>([](const uint32_t *a) { return 0x7e570000u | static_cast<uint16_t>(a[0] == 2 ? -7 : 100 + a[0]); });
        cells.Set(0x10faf64, &tables.common);
        cells.Set(0x10fc59c, &tables.pool); // the original's cached pool, with its guard
        cells.Set(0x10fc5a0, 0x80000000u);
    }
};
using SongSubject = Subject<Song>;

void LogState(SongSubject &song, SongWorld &world)
{
    Log(BaseState(song) + ", panel " + NameOf(U(song->mNamePanel.Get())) + ", edit " + NameOf(U(song->mNameEdit.Get())) +
        ", strings " + N(world.tables.held));
}
void Open(SongSubject &song, SongWorld &world)
{
    song->mTarget = world.target.As<cTSObject>();
    song->mObject = &world.instrument;
    Log("attached " + N(song.Call<bool>(6, &world.dialog, nullptr)));
    LogState(song, world);
}
void Tell(SongSubject &song, SongWorld &world, uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0)
{
    WindowMessage message = Message(id, param1, param2);
    Log("message " + X(id) + ": " + N(song.Call<bool>(3, &world.dialog, &message)));
    LogState(song, world);
}

template <class Scenario>
void CompareSong(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(SongWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Song, SongWorld>(ctx, "NameSong: " + what, expected, tweak, scenario);
}
const std::function<void(SongWorld &)> kSongAsItIs = [](SongWorld &) {};

// ---- cTSWinProcWriteNovelDialog --------------------------------------------------------------------------------------

constexpr uint32_t kPictures = 0xb462e927;

// fakes: cIGZWinScrollbar2
struct PageSlider : Control {
    int32_t value = 0;
    PageSlider(const std::string &label, uint32_t id) : Control(label, id, cIGZWinScrollbar2::kIID)
    {
        On<6, 2>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            return Note("SetValue", value, a[1]);
        });
        Get<8>(value);
        On<9, 2>([this](const uint32_t *a) { return Note("SetMinValue", static_cast<int32_t>(a[0]), a[1]); });
        On<11, 2>([this](const uint32_t *a) { return Note("SetMaxValue", static_cast<int32_t>(a[0]), a[1]); });
        On<13, 2>([this](const uint32_t *a) { return Note("SetVisibleRange", static_cast<int32_t>(a[0]), a[1]); });
        On<17, 1>([this](const uint32_t *a) { return Note("SetIncrement", static_cast<int32_t>(a[0]), 0); });
    }
    bool Note(const char *what, int32_t v, uint32_t notify)
    {
        return Log(name + "." + what + "(" + N(v) + "," + N(notify & 0xff) + ")"), true;
    }
};

struct NovelWorld : DialogWorld {
    // One of the windows that a script shows a picture in.
    struct Place {
        Win window;
        Button button;
        Bitmap picture;
        Place(const std::string &label, int32_t width, int32_t height)
            : window(label, 0x50), button(label + ".button", 5), picture(label + ".picture", 6)
        {
            window.width = width;
            window.height = height;
            window.children = {&button, &picture};
        }
    };
    static constexpr int kMaxPlaces = Novel::kIconsPerPage + Novel::kGenresPerPage + Novel::kChosenIcons;

    Win host{"host", 2};
    DialogWin dialog{"dialog", 1};
    Win icons{"icons", Novel::kIconHost}, genres{"genres", Novel::kGenreHost}, chosen{"chosen", Novel::kChosenHost};
    Button previousIcons{"previousIcons", Novel::kPreviousIcons}, nextIcons{"nextIcons", Novel::kNextIcons},
        previousGenres{"previousGenres", Novel::kPreviousGenres}, nextGenres{"nextGenres", Novel::kNextGenres},
        accept{"accept", Novel::kAcceptButton}, cancel{"cancel", Novel::kCancelButton};
    Win iconSliderFrame{"iconSliderFrame", 0x3001}, genreSliderFrame{"genreSliderFrame", 0x3002};
    PageSlider iconSlider{"iconSlider", Novel::kIconSlider}, genreSlider{"genreSlider", Novel::kGenreSlider};
    std::optional<Place> places[kMaxPlaces];
    int placeCount = 0;
    int placeWithout = -1; // the one whose window has no children
    std::map<uint32_t, bool> missingPictures;

    explicit NovelWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        dialog.parent = &host;
        scripts[Novel::kScriptInstance] = &dialog;
        iconSliderFrame.children = {&iconSlider};
        genreSliderFrame.children = {&genreSlider};
        iconSlider.window.parent = &iconSliderFrame;
        genreSlider.window.parent = &genreSliderFrame;
        dialog.children = {&icons,          &genres,     &chosen, &previousIcons, &nextIcons,       &previousGenres,
                           &nextGenres,     &accept,     &cancel, &iconSliderFrame, &genreSliderFrame};
        for (const Win *window :
             std::initializer_list<const Win *>{&host, &dialog, &icons, &genres, &chosen, &iconSliderFrame, &genreSliderFrame})
            WatchWindow(*window);
        for (const Control *control : std::initializer_list<const Control *>{
                 &previousIcons, &nextIcons, &previousGenres, &nextGenres, &accept, &cancel, &iconSlider, &genreSlider})
            WatchControl(*control);
        AddRecord(kPictures, "pictures", kSourceGroup);
        makePanel = [this]() -> Win * {
            difftest::NotCounted quiet;
            if (placeCount == kMaxPlaces) return nullptr;
            const int index = placeCount++;
            Place &place = places[index].emplace("place" + N(index), 40 + index, 60 + 2 * index);
            if (index == placeWithout) place.window.children.clear();
            return &place.window;
        };
        // As large as its place, larger one way or the other, narrower, or only lower.
        picture = [this](uint32_t index) -> Obj * {
            if (missingPictures.count(index)) return nullptr;
            constexpr uint32_t kSizes[][2] = {{100, 50}, {101, 50}, {100, 51}, {99, 50}, {100, 49}, {99, 51}};
            const auto &size = kSizes[index % 6];
            return &Make<Buffer>("picture" + X(index), size[0], size[1]);
        };
    }
};
using NovelSubject = Subject<Novel>;

void LogState(NovelSubject &novel, NovelWorld &world)
{
    std::string line = BaseState(novel) + ", dialog " + NameOf(U(novel->mDialog.Get())) + ", pages " + N(novel->mIconPage) +
                       " " + N(novel->mGenrePage) + ", genre " + N(novel->mGenre) + ", chosen " + N(novel->mChosenCount) + ":";
    for (const int32_t icon : novel->mChosen) line += " " + N(icon);
    Log(line + ", accept " + X(world.accept.window.flags));
}
bool Attach(NovelSubject &novel, NovelWorld &world)
{
    novel->mTarget = world.target.As<cTSObject>();
    novel->mIconPage = novel->mGenrePage = novel->mChosenCount = novel->mGenre = 9; // the start takes these back
    for (int32_t &icon : novel->mChosen) icon = 9;
    const bool attached = novel.Call<bool>(6, &world.dialog, nullptr);
    Log("attached " + N(attached));
    LogState(novel, world);
    return attached;
}
void Open(NovelSubject &novel, NovelWorld &world)
{
    Attach(novel, world);
    novel.Call<void>(30);
    LogState(novel, world);
}
void Click(NovelSubject &novel, NovelWorld &world, uint32_t id)
{
    Log("click " + X(id) + ": " + N(novel.Call<bool>(26, id)));
    LogState(novel, world);
}
void Hear(NovelSubject &novel, NovelWorld &world, Win &from, uint32_t id)
{
    WindowMessage message = Message(id);
    Log("heard " + X(id) + " from " + from.name + ": " + N(novel.CallFace<bool>(0x24, 3, &from, &message)));
    LogState(novel, world);
}

template <class Scenario>
void CompareNovel(difftest::Context &ctx, const std::string &what, const std::string &expected,
                  const std::function<void(NovelWorld &)> &tweak, Scenario scenario)
{
    CompareDialog<Novel, NovelWorld>(ctx, "WriteNovel: " + what, expected, tweak, scenario);
}
const std::function<void(NovelWorld &)> kNovelAsItIs = [](NovelWorld &) {};
const auto kOpenNovel = [](NovelSubject &novel, NovelWorld &world) { Open(novel, world); };

} // namespace

// ---- cTSWinProcNameSongDialog ----------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcNameSongDialog_Lifetime, 0x716210) // and 0x716077, 0x7160bf, 0x71612a, 0x71653e
{
    DialogStands stands;
    CheckCreate(ctx, 0x716210, &Song::Create, 0x20,
                {cITSObjectDialog::kIID, cITSWinProcNameSongDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Song>(ctx, "NameSong");
    CheckLifetime<Song>(
        ctx, "NameSong",
        [](Song &song, BusinessWorld &world) {
            Fill(world, song.mNamePanel, "panel");
            Fill(world, song.mNameEdit, "edit");
            song.mWindow.Assign(&world.Make<Obj>("window"));
        },
        [](const Song &song) {
            Log("state " + N(static_cast<int32_t>(song.mState)) + N(song.mBusy) + " objects " + X(U(song.mTarget)) + " " +
                X(U(song.mObject)) + " parts " + N(song.mNamePanel || song.mNameEdit || song.mWindow.mObject));
        });
}

DIFF_TEST(TSWinProcNameSongDialog_Show, 0x7165f9) // and 0x716253, 0x716514, 0x716590, 0x716729
{
    DialogStands stands;
    const auto show = [](SongSubject &song, SongWorld &world) {
        song->mTarget = world.target.As<cTSObject>();
        world.modal = [&] { LogState(song, world); };
        Log("script " + X(song.Call<uint32_t>(25)));
        Log("shown " + N(song.CallFace<bool>(0xc, 8)));
        LogState(song, world);
    };
    CompareSong(ctx, "shown", "accept.win.SetFlag(0x2,1)", kSongAsItIs, show);
    CompareSong(ctx, "shown without a name", "accept.win.SetFlag(0x2,0)", [](SongWorld &w) {
        w.edit.window.caption.mString = "  ";
        w.accept.window.flags = kFlagEnabled;
    }, show);
    CompareSong(ctx, "shown without its script", "shown 0", [](SongWorld &w) { w.scriptsLoad = false; }, show);
    CompareSong(ctx, "attached to nothing", "attached 0", kSongAsItIs, [](SongSubject &song, SongWorld &world) {
        Log("attached " + N(song.Call<bool>(6, nullptr, nullptr)));
        LogState(song, world);
        song.Call<void>(30); // there is no edit yet
    });
    CompareSong(ctx, "attached again", "edit.SetFlagBits(0x800)", kSongAsItIs, [](SongSubject &song, SongWorld &world) {
        Fill(world, song->mNamePanel, "older panel");
        Fill(world, song->mNameEdit, "older edit");
        gLogReleases = true;
        Open(song, world);
        Log("detached " + N(song.Call<bool>(7, &world.dialog, nullptr)));
        gLogReleases = false;
        LogState(song, world);
    });
    CompareSong(ctx, "attached without the panel", "panel null, edit edit",
                [](SongWorld &w) { w.dialog.children = {&w.accept, &w.cancel}; },
                [](SongSubject &song, SongWorld &world) {
                    song->mNameEdit = world.edit.As<cIGZWinTextEdit>();
                    Open(song, world);
                });
}

DIFF_TEST(TSWinProcNameSongDialog_Messages, 0x716149)
{
    DialogStands stands;
    const auto messages = [](SongSubject &song, SongWorld &world) {
        Tell(song, world, WindowMessage::kFocusGained); // there is no edit yet
        Tell(song, world, cGZWinTextEdit::kNotifyTextChanged);
        Tell(song, world, cGZWinTextEdit::kNotifyKey, 0, 0xd);
        Open(song, world);
        Tell(song, world, WindowMessage::kFocusGained);
        Tell(song, world, cGZWinTextEdit::kNotifyTextChanged);
        Tell(song, world, cGZWinTextEdit::kNotifyKey, 0xd, 0xc);
        Tell(song, world, 0x12345);
        Tell(song, world, cGZWinTextEdit::kNotifyKey, 0, 0xd);
        Tell(song, world, WindowMessage::kCommand, cTSWinProcBaseDialog::kCommandPickWindow, kDialogCancel);
    };
    CompareSong(ctx, "messages", "winMgr.SetFocus(edit.win)", kSongAsItIs, messages);
    for (const char *name : {"", "   ", "\t\n", "x", " y"}) {
        CompareSong(ctx, std::string("messages with the name '") + name + "'", "winMgr.SetFocus(edit.win)",
                    [name](SongWorld &w) { w.edit.window.caption.mString = name; }, messages);
    }
    CompareSong(ctx, "typing", "accept.win.SetFlag(0x2,0)", kSongAsItIs, [](SongSubject &song, SongWorld &world) {
        Open(song, world);
        for (const char *name : {" ", "a", "ab", ""}) {
            world.edit.window.caption.mString = name;
            Tell(song, world, cGZWinTextEdit::kNotifyTextChanged);
            Log("accept " + X(world.accept.window.flags));
        }
    });
}

DIFF_TEST(TSWinProcNameSongDialog_Accept, 0x716259)
{
    DialogStands stands;
    const auto accept = [](SongSubject &song, SongWorld &world) {
        Open(song, world);
        Log("accepted " + N(song.Call<bool>(27)));
        LogState(song, world);
        Log("closed with " + X(world.closedWith));
    };
    CompareSong(ctx, "another song", "tables.SetValue(6,1:11,'La la')", kSongAsItIs, accept);
    CompareSong(ctx, "the first song", "tables.AddTable(6,ModularSynthSong)", [](SongWorld &w) { w.tables.hasTable = false; },
                accept);
    for (const int32_t songs : {-1, 0, 1, 20, 21, 22, 23}) {
        CompareSong(ctx, "with " + N(songs) + " songs", "closed with 0x1", [songs](SongWorld &w) { w.tables.songs = songs; },
                    accept);
    }
    for (int32_t key = 11; key <= 16; ++key) {
        CompareSong(ctx, "without entry " + N(key), "closed with 0x1", [key](SongWorld &w) { w.tables.failingKey = key; }, accept);
    }
    CompareSong(ctx, "for no person", "accepted 1", [](SongWorld &w) { w.target.faces.erase(SimObject::kIidPerson); }, accept);
    CompareSong(ctx, "for an unknown neighbour", "accepted 0", [](SongWorld &w) { w.al->row = 0xfeed0063u; }, accept);
}

// ---- cTSWinProcWriteNovelDialog --------------------------------------------------------------------------------------

DIFF_TEST(TSWinProcWriteNovelDialog_Lifetime, 0x716faf) // and 0x716749, 0x71679b, 0x7167fa, 0x717135
{
    DialogStands stands;
    CheckCreate(ctx, 0x716faf, &Novel::Create, 0x20,
                {cITSObjectDialog::kIID, cITSWinProcWriteNovelDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Novel>(ctx, "WriteNovel");
    CheckLifetime<Novel>(
        ctx, "WriteNovel",
        [](Novel &novel, BusinessWorld &world) {
            Fill(world, novel.mDialog, "dialog");
            novel.mWindow.Assign(&world.Make<Obj>("window"));
        },
        [](const Novel &novel) {
            Log("state " + N(static_cast<int32_t>(novel.mState)) + N(novel.mBusy) + " objects " + X(U(novel.mTarget)) + " " +
                X(U(novel.mObject)) + " parts " + N(novel.mDialog || novel.mWindow.mObject));
        });
}

DIFF_TEST(TSWinProcWriteNovelDialog_Show, 0x717911) // and 0x716ff2, 0x71711e, 0x7175c9, 0x717415, 0x717794, 0x716bfd
{
    DialogStands stands;
    const auto show = [](NovelSubject &novel, NovelWorld &world) {
        novel->mTarget = world.target.As<cTSObject>();
        world.modal = [&] { LogState(novel, world); };
        Log("script " + X(novel.Call<uint32_t>(25)));
        Log("shown " + N(novel.CallFace<bool>(0xc, 8)) + ", " + BaseState(novel));
    };
    CompareNovel(ctx, "shown", "genres.InsertChild(place15)", kNovelAsItIs, show);
    CompareNovel(ctx, "shown without its script", "shown 0", [](NovelWorld &w) { w.scriptsLoad = false; }, show);
    CompareNovel(ctx, "attached to nothing", "attached 0", kNovelAsItIs, [](NovelSubject &novel, NovelWorld &) {
        Log("attached " + N(novel.Call<bool>(6, nullptr, nullptr)));
    });
    CompareNovel(ctx, "without some pictures", "place2.SetFlag(0x1,0)",
                 [](NovelWorld &w) {
                     for (const uint32_t picture : {3u, 14u, 0x101u}) w.missingPictures[picture] = true;
                 },
                 kOpenNovel);
    CompareNovel(ctx, "without the script of the places", "LoadUIScript(0xbb40022", kNovelAsItIs,
                 [&ctx](NovelSubject &novel, NovelWorld &world) {
                     Attach(novel, world);
                     world.scriptsLoad = false;
                     if (novel.route == Route::kOriginal) ctx.Original<void(__thiscall *)(void *)>(0x717794)(novel.get());
                     else novel->MakeChosenIcons();
                 });
    CompareNovel(ctx, "with scripts that say no", "place22.SetID", [](NovelWorld &w) { w.scriptsReport = false; }, kOpenNovel);
    CompareNovel(ctx, "without sliders", "place22.SetID", [](NovelWorld &w) {
        w.iconSliderFrame.children.clear();
        w.genreSliderFrame.children.clear();
    }, kOpenNovel);
    CompareNovel(ctx, "with an empty place", "place4.SetID", [](NovelWorld &w) { w.placeWithout = 4; }, kOpenNovel);
    CompareNovel(ctx, "with an empty place for a genre", "place17.SetID", [](NovelWorld &w) { w.placeWithout = 16; },
                 [](NovelSubject &novel, NovelWorld &world) {
                     Open(novel, world);
                     Click(novel, world, Novel::kNextGenres);
                     Click(novel, world, Novel::kGenreButton | 2);
                 });
}

DIFF_TEST(TSWinProcWriteNovelDialog_Pages, 0x716a3b) // and 0x71686c, 0x716e64, 0x716bb3, 0x716ff8
{
    DialogStands stands;
    const auto turn = [](uint32_t previous, uint32_t next) {
        return [=](NovelSubject &novel, NovelWorld &world) {
            Open(novel, world);
            Click(novel, world, previous); // there is none before the first
            for (int i = 0; i < 5; ++i) Click(novel, world, next);
            Click(novel, world, previous);
        };
    };
    CompareNovel(ctx, "the icons' pages", "pages 4 0", kNovelAsItIs, turn(Novel::kPreviousIcons, Novel::kNextIcons));
    CompareNovel(ctx, "the genres' pages", "pages 0 4", kNovelAsItIs, turn(Novel::kPreviousGenres, Novel::kNextGenres));
    CompareNovel(ctx, "pages with a chosen genre", "place16.button.SetOn", kNovelAsItIs, [](NovelSubject &novel, NovelWorld &world) {
        Open(novel, world);
        Click(novel, world, Novel::kNextGenres);
        Click(novel, world, Novel::kGenreButton | 1);
        Click(novel, world, Novel::kPreviousGenres);
        Click(novel, world, Novel::kNextGenres);
    });
}

DIFF_TEST(TSWinProcWriteNovelDialog_Sliders, 0x7172a8) // and 0x7171ef, 0x716ef3
{
    DialogStands stands;
    for (const int32_t start : {0, 1, 2}) {
        CompareNovel(ctx, "sliders from page " + N(start), "pages 2 0", kNovelAsItIs, [=](NovelSubject &novel, NovelWorld &world) {
            Open(novel, world);
            novel->mIconPage = start;
            for (int32_t value = -60; value <= 160; value += 7) {
                world.iconSlider.value = value;
                Hear(novel, world, world.iconSliderFrame, cGZWinScrollbar2::kNotifyValue);
            }
            novel->mIconPage = 0;
        });
        CompareNovel(ctx, "the genres' slider from page " + N(start), "pages 0 1", kNovelAsItIs,
                     [=](NovelSubject &novel, NovelWorld &world) {
                         Open(novel, world);
                         novel->mGenrePage = start;
                         for (int32_t value = -50; value <= 100; value += 5) {
                             world.genreSlider.value = value;
                             Hear(novel, world, world.genreSliderFrame, cGZWinScrollbar2::kNotifyValue);
                         }
                     });
    }
    // The values where a page starts.
    CompareNovel(ctx, "the edges of the pages", "pages 1 0", kNovelAsItIs, [](NovelSubject &novel, NovelWorld &world) {
        Open(novel, world);
        for (const int32_t value : {39, 40, 41, 79, 80, 81, 119, 120}) {
            world.iconSlider.value = value;
            Hear(novel, world, world.iconSliderFrame, cGZWinScrollbar2::kNotifyValue);
        }
        for (const int32_t value : {19, 20, 21, 39, 40, 41}) {
            world.genreSlider.value = value;
            Hear(novel, world, world.genreSliderFrame, cGZWinScrollbar2::kNotifyValue);
        }
    });
}

DIFF_TEST(TSWinProcWriteNovelDialog_Hears, 0x716ef3)
{
    DialogStands stands;
    CompareNovel(ctx, "clicks", "heard 0xa from place3.button.win", kNovelAsItIs, [](NovelSubject &novel, NovelWorld &world) {
        Open(novel, world);
        Hear(novel, world, world.places[3]->button.window, WindowMessage::kMouseUp);
        Hear(novel, world, world.nextIcons.window, WindowMessage::kMouseUp);
        Hear(novel, world, world.places[3]->button.window, WindowMessage::kMouseUp);
        Hear(novel, world, world.places[16]->button.window, WindowMessage::kMouseUp);
        Hear(novel, world, world.places[3]->button.window, WindowMessage::kMouseUp - 1);
        world.iconSlider.value = 100;
        Hear(novel, world, world.dialog, cGZWinScrollbar2::kNotifyValue); // from neither slider
    });
    CompareNovel(ctx, "without sliders to ask", "pages 0 0", kNovelAsItIs, [](NovelSubject &novel, NovelWorld &world) {
        Open(novel, world);
        // Their windows are there, but they are no sliders.
        {
            difftest::NotCounted quiet;
            world.iconSlider.faces.erase(cIGZWinScrollbar2::kIID);
            world.genreSlider.faces.erase(cIGZWinScrollbar2::kIID);
        }
        world.iconSlider.value = world.genreSlider.value = 100;
        Hear(novel, world, world.iconSliderFrame, cGZWinScrollbar2::kNotifyValue);
        Hear(novel, world, world.genreSliderFrame, cGZWinScrollbar2::kNotifyValue);
    });
}

DIFF_TEST(TSWinProcWriteNovelDialog_Choose, 0x716ff8) // and 0x716819, 0x717192, 0x717361, 0x716eaa
{
    DialogStands stands;
    const auto click = [](std::initializer_list<uint32_t> ids) {
        return [clicks = std::vector<uint32_t>(ids)](NovelSubject &novel, NovelWorld &world) {
            Open(novel, world);
            for (const uint32_t id : clicks) Click(novel, world, id);
        };
    };
    constexpr uint32_t kIcon = Novel::kIconButton, kGenre = Novel::kGenreButton, kChosen = Novel::kChosenIconButton;
    CompareNovel(ctx, "the genre first", "accept.win.SetFlag(0x2,1)", kNovelAsItIs,
                 click({kGenre | 2, kIcon | 1, kIcon | 15, kIcon | 3, kIcon | 3, kIcon | 4, kIcon | 5}));
    CompareNovel(ctx, "the genre last", "accept.win.SetFlag(0x2,1)", kNovelAsItIs,
                 click({kIcon | 1, kIcon | 2, Novel::kNextIcons, kIcon | 3, kIcon | 4, kIcon | 5, kGenre, kGenre | 1}));
    CompareNovel(ctx, "taken back", "chosen 4: 1 2 4 5 0", kNovelAsItIs,
                 click({kGenre, kIcon | 1, kIcon | 2, kIcon | 3, kIcon | 4, kIcon | 5, kChosen | 2, kChosen | 4, kChosen,
                        kChosen | 3, kIcon | 7, kChosen | 1, kChosen, kChosen, kChosen | 4}));
    CompareNovel(ctx, "genres that are not on a page", "genre 6", kNovelAsItIs,
                 click({kGenre | 3, kGenre | 6, kGenre | 7, kGenre | 8}));
    CompareNovel(ctx, "other ids", "click 0x12345: 0", kNovelAsItIs,
                 click({0x12345, kIcon, kIcon | 16, kChosen | 5, kDialogAccept, kDialogCancel}));
}

DIFF_TEST(TSWinProcWriteNovelDialog_Accept, 0x7170d6)
{
    DialogStands stands;
    const auto finish = [](uint32_t button) {
        return [button](NovelSubject &novel, NovelWorld &world) {
            Open(novel, world);
            for (const uint32_t icon : {4u, 3u, 9u, 9u, 11u}) Click(novel, world, Novel::kIconButton | icon);
            Click(novel, world, Novel::kGenreButton | 2);
            Click(novel, world, button);
            Log("closed with " + X(world.closedWith));
        };
    };
    CompareNovel(ctx, "accepted", "target.SetArgument(5,2)", kNovelAsItIs, finish(Novel::kAcceptButton));
    CompareNovel(ctx, "cancelled", "closed with 0x0", kNovelAsItIs, finish(Novel::kCancelButton));
    CompareNovel(ctx, "accepted unfinished", "target.SetArgument(5,65535)", kNovelAsItIs,
                 [](NovelSubject &novel, NovelWorld &world) {
                     Open(novel, world);
                     Log("accepted " + N(novel.Call<bool>(27)));
                     novel->mTarget = nullptr;
                     Log("accepted " + N(novel.Call<bool>(27)));
                     LogState(novel, world);
                 });
}
