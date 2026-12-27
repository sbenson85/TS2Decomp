#pragma once
// The world of the sound options' song list and the two custom playlist dialogs (tests/ui_winproc_song_track.cpp,
// ui_winproc_custom_playlist.cpp, ui_winproc_edit_custom_playlist.cpp): the radio stations, the player's playlists, the
// sound and settings services and the controls the dialogs reach. Built on the fakes and the three routes of
// tests/ui_vacation_dialogs_fx.h: only calls with an effect are logged, and the logs of the original, of ours through our
// table and of ours through the hooked adapters must be the same.
#include "ui_vacation_dialogs_fx.h"

#include "audio/cTSAudioCustomPlaylistManager.h"
#include "audio/cTSAudioMusicCommon.h"
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "gz/cIGZWinProc.h"
#include "rz/cRZWinProc4.h"
#include "ui/cTSWinProcCustomPlaylistDialog.h"
#include "ui/cTSWinProcEditCustomPlaylistDialog.h"
#include "ui/cTSWinProcSongTrack.h"
#include "ui/cTSWinProcTrackItem.h"

#include <list>
#include <random>

namespace vacdlg {

inline const ClassFacts kSongTrackFacts{
    0x78, 0x779a94, 0x779c14, {{0, 0xdfc174, 40}, {8, 0xdfc218, 11}, {0xc, 0xdfc248, 4}}};
inline const ClassFacts kPlaylistFacts{
    0x7c, 0x77b254, 0x77b2e2, {{0, 0xdfc364, 27}, {8, 0xdfc3d4, 3}, {0xc, 0xdfc3e4, 4}}};
inline const ClassFacts kEditFacts{
    0x118, 0x717b81, 0x717d0e, {{0, 0xdf2cac, 27}, {8, 0xdf2d1c, 3}, {0xc, 0xdf2d2c, 4}}};
inline const ClassFacts kTrackItemFacts{0x98, 0x779b21, 0x779ccd, {{0, 0xdfc298, 25}, {8, 0xdfc300, 14}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcTrackItem>() { return kTrackItemFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcSongTrack>() { return kSongTrackFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcCustomPlaylistDialog>() { return kPlaylistFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcEditCustomPlaylistDialog>() { return kEditFacts; }

} // namespace vacdlg

namespace playdlg {

using namespace vacdlg;
using SongTrack = cTSWinProcSongTrack;
using Playlists = cTSWinProcCustomPlaylistDialog;
using Edit = cTSWinProcEditCustomPlaylistDialog;

constexpr uint32_t kButtonClick = 0x287259f6, kRowSelected = 0x1949781a, kTrackToggled = 0x2cc4761f;

inline std::string H(uint64_t v)
{
    char text[24];
    std::snprintf(text, sizeof text, "0x%llx", static_cast<unsigned long long>(v));
    return text;
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = param3;
    return message;
}

// A narrow argument as the game may push it: only the low byte counts.
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

// A method that is no slot: the original's body at `rva`, or the adapter its hook row jumps to.
template <class R, class T, class Adapter, class... A>
R Run(difftest::Context &ctx, Subject<T> &subject, uint32_t rva, Adapter adapter, A... a)
{
    using Fn = R(__thiscall *)(void *, A...);
    if (subject.route == Route::kOriginal) return ctx.Original<Fn>(rva)(subject.get(), a...);
    return reinterpret_cast<Fn>(adapter)(subject.get(), a...);
}

// ---- controls --------------------------------------------------------------------------------------------------------

// A button with everything CloneControl copies. What is set only shows in Looks().
struct FullButton : Button {
    uint32_t type = 1, alignment = 0, font = 0x5005, tooltipFlags = 0;
    uint32_t colors[6] = {}, sounds[3] = {}, margins[2] = {};
    bool colorSet[6] = {};
    uint8_t tooltipColors[3][3] = {};
    int32_t tooltipOffset[2] = {};
    cRZString caption, tooltip;
    Obj *image = nullptr;

    FullButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        faces[1] = this;
        Get<11>(type);
        On<13, 1>([this](const uint32_t *a) { return type = a[0], true; });
        On<17, 1>([this](const uint32_t *a) { return image = reinterpret_cast<Obj *>(a[0]), true; });
        On<18, 1>([this](const uint32_t *a) { return Put(a[0], image), image != nullptr; });
        On<20, 1>([this](const uint32_t *a) { return font = a[0], true; });
        On<21, 1>([this](const uint32_t *a) { return Out(font != 0, a[0], font); });
        On<22, 2>([this](const uint32_t *a) {
            colors[Index(a[0], 6)] = a[1];
            colorSet[a[0]] = true;
            return true;
        });
        On<24, 2>([this](const uint32_t *a) { return Out(colorSet[Index(a[0], 6)], a[1], colors[a[0]]); });
        On<27, 1>([this](const uint32_t *a) { return alignment = a[0], true; });
        On<28, 1>([this](const uint32_t *a) { return Out(true, a[0], alignment); });
        On<30, 2>([this](const uint32_t *a) { return margins[0] = a[0], margins[1] = a[1], true; });
        On<32, 2>([this](const uint32_t *a) { return Out(true, a[0], margins[0]), Out(true, a[1], margins[1]); });
        On<35, 1>([this](const uint32_t *a) { return Copy(tooltip, a[0]); });
        On<36, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(tooltip);
            return !tooltip.IsEmpty();
        });
        On<38, 1>([this](const uint32_t *a) { return tooltipFlags = a[0], true; });
        On<39, 1>([this](const uint32_t *a) { return Out(true, a[0], tooltipFlags); });
        // The offset is kept in 16 bits, handed out in 32.
        On<40, 2>([this](const uint32_t *a) {
            tooltipOffset[0] = static_cast<int16_t>(a[0]);
            tooltipOffset[1] = static_cast<int16_t>(a[1]);
            return true;
        });
        On<41, 2>(
            [this](const uint32_t *a) { return Out(true, a[0], tooltipOffset[0]), Out(true, a[1], tooltipOffset[1]); });
        On<42, 4>([this](const uint32_t *a) {
            for (int i = 0; i < 3; ++i) tooltipColors[Index(a[0], 3)][i] = static_cast<uint8_t>(a[i + 1]);
            return true;
        });
        On<43, 4>([this](const uint32_t *a) {
            for (int i = 0; i < 3; ++i) *reinterpret_cast<uint8_t *>(a[i + 1]) = tooltipColors[Index(a[0], 3)][i];
            return true;
        });
        On<45, 2>([this](const uint32_t *a) { return sounds[Index(a[0], 3)] = a[1], true; });
        On<46, 1>([this](const uint32_t *a) { return sounds[Index(a[0], 3)]; });
        On<47, 1>([this](const uint32_t *a) {
            Log(name + ".SetButtonID(" + X(a[0]) + ")");
            return window.id = a[0];
        });
        On<49, 1>([this](const uint32_t *a) { return Copy(caption, a[0]); });
        On<50, 0>([this](const uint32_t *) { return U(&caption); });
    }
    template <class T> static bool Out(bool answer, uint32_t out, const T &value)
    {
        if (answer) std::memcpy(reinterpret_cast<void *>(out), &value, 4);
        return answer;
    }
    static uint32_t Index(uint32_t index, uint32_t count)
    {
        if (index >= count) std::abort(); // no such colour or sound
        return index;
    }
    static bool Copy(cRZString &to, uint32_t from)
    {
        difftest::NotCounted quiet;
        to.mString = Text(from);
        return true;
    }
    void Randomize(std::mt19937 &rng, Obj *itsImage)
    {
        difftest::NotCounted quiet;
        type = rng();
        alignment = rng();
        font = rng() | 1;
        tooltipFlags = rng();
        for (int i = 0; i < 6; ++i) {
            colors[i] = rng();
            colorSet[i] = rng() % 3 != 0;
        }
        for (uint32_t &sound : sounds) sound = rng();
        for (uint32_t &margin : margins) margin = rng();
        for (auto &color : tooltipColors)
            for (uint8_t &part : color) part = static_cast<uint8_t>(rng());
        for (int32_t &offset : tooltipOffset) offset = static_cast<int16_t>(rng());
        caption.mString = "caption " + N(static_cast<int32_t>(rng() % 100));
        tooltip.mString = rng() % 3 ? "tooltip " + N(static_cast<int32_t>(rng() % 100)) : "";
        image = rng() % 3 ? itsImage : nullptr;
    }
    std::string Looks() const
    {
        std::string text = "type " + X(type) + " align " + X(alignment) + " font " + X(font) + " flags " + X(tooltipFlags);
        for (int i = 0; i < 6; ++i) text += (colorSet[i] ? " c" : " (unset)") + X(colors[i]);
        for (uint32_t sound : sounds) text += " s" + X(sound);
        for (uint32_t margin : margins) text += " m" + X(margin);
        for (const auto &color : tooltipColors) text += " t" + N(color[0]) + "," + N(color[1]) + "," + N(color[2]);
        for (int32_t offset : tooltipOffset) text += " o" + N(offset);
        return text + " '" + caption.ToChar() + "' '" + tooltip.ToChar() + "' " + NameOf(U(image));
    }
};

struct TextEdit : Control {
    std::string text;
    cRZString caption; // the window's: what is typed
    TextEdit(const std::string &label, uint32_t id) : Control(label, id, 0x231a1c57)
    {
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<48, 0>([this](const uint32_t *) { return U(text.c_str()); });
        On<49, 0>([this](const uint32_t *) { return static_cast<uint32_t>(text.size()); });
        On<50, 2>([this](const uint32_t *a) {
            Log(name + ".SetText(" + Text(a[0]) + "," + N(a[1] & 0xff) + ")");
            Type(Text(a[0]));
            return true;
        });
        On<81, 2>([this](const uint32_t *a) {
            Log(name + ".SetSelection(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")");
            return true;
        });
        window.On<89, 0>([this](const uint32_t *) { return U(&caption); });
    }
    void Type(const std::string &typed)
    {
        difftest::NotCounted quiet;
        text = typed;
        caption.mString = typed;
    }
};

struct Scrollbar : Control {
    int32_t value = 0;
    Obj *container = nullptr, *thumb = nullptr;
    Scrollbar(const std::string &label, uint32_t id) : Control(label, id, 0x4b42da53)
    {
        On<6, 2>([this](const uint32_t *a) { return value = static_cast<int32_t>(a[0]), Note("SetValue", a); });
        Get<8>(value);
        On<9, 2>([this](const uint32_t *a) { return Note("SetMinValue", a); });
        On<11, 2>([this](const uint32_t *a) { return Note("SetMaxValue", a); });
        On<13, 2>([this](const uint32_t *a) { return Note("SetVisibleRange", a); });
        On<21, 1>([this](const uint32_t *a) { return NoteImage("SetContainerImage", container, a[0]); });
        GetObj<22>(container);
        On<23, 1>([this](const uint32_t *a) { return NoteImage("SetThumbImage", thumb, a[0]); });
        GetObj<24>(thumb);
    }
    bool Note(const char *what, const uint32_t *a)
    {
        Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + ")");
        return true;
    }
    bool NoteImage(const char *what, Obj *&held, uint32_t image)
    {
        Log(name + "." + what + "(" + NameOf(image) + ")");
        held = reinterpret_cast<Obj *>(image);
        return true;
    }
};

// ---- a row of the song list ------------------------------------------------------------------------------------------

// Stands in for cTSWinProcTrackItem on both sides: a row that logs what the list tells it.
struct StandItem : cRZWinProc4, cITSWinProcTrackItem {
    ifaces::cIGZWin *window = nullptr;
    uint32_t padding[(0x98 - 0x10) / 4];

    std::string Name() const { return window ? NameOf(U(window)) : "row"; }
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid != cITSWinProcTrackItem::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
        *ppv = static_cast<cITSWinProcTrackItem *>(this);
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }
    bool OnGenMessage5(ifaces::cIGZWin *itsWindow, WindowMessage *) override
    {
        window = itsWindow;
        return true;
    }
    void Hide() override { Log(Name() + " item.Hide"); }
    void Show() override { Log(Name() + " item.Show"); }
    void SetSelected(bool selected, bool preview) override
    {
        Log(Name() + " item.SetSelected(" + N(selected) + "," + N(preview) + ")");
    }
    void SetHighlighted(bool) override { Log(Name() + " item.SetHighlighted"); }
    bool SetTrackInfo(const cTSTrackInfo *info, uint32_t index, bool hidePlay) override
    {
        Log(Name() + " item.SetTrackInfo(" + info->mName.ToChar() + "," + H(info->mTrackGuid) + "," + N(info->mEnabled) +
            "," + N(static_cast<int32_t>(index)) + "," + N(hidePlay) + ")");
        return true;
    }
    void *GetWindow() override { return window; }
    void SetIndex(uint32_t index) override { Log(Name() + " item.SetIndex(" + X(index) + ")"); }
    uint32_t GetIndex() override { return 0; }
    void HideControls() override { Log(Name() + " item.HideControls"); }
    uint32_t GetSlotId() override { return 0; }
    bool IsSelected() override { return false; }
};
static_assert(sizeof(StandItem) == 0x98, "the block the list allocates for a row");

inline void *__fastcall StandConstructItem(void *memory) { return ::new (memory) StandItem; }

// ---- the world -------------------------------------------------------------------------------------------------------

struct Track {
    std::string name;
    uint64_t id;
    bool enabled = true;
};
struct Station {
    std::string title;
    uint64_t id;
    std::vector<Track> tracks;
};

struct SoundWorld;
inline SoundWorld *gSound = nullptr;

struct SoundWorld : World {
    Obj music{"music"}, sounds{"sounds"}, settings{"settings"}, manager{"manager"};
    Obj *musicService = &music, *soundService = &sounds, *settingsService = &settings, *managerObj = &manager;
    std::vector<Station> stations;
    std::vector<uint32_t> playing; // sounds that can be heard
    bool musicOn = true;           // the setting; `musicSetting` false: there is none
    bool musicSetting = true;
    bool haveButtonClass = true;
    int clones = 0, rows = 0;
    std::vector<FullButton *> cloned;

    struct Playlist : Obj { // a custom playlist's sounds
        std::list<uint64_t> ids;
        explicit Playlist(const std::string &label) : Obj(label)
        {
            On<13, 0>([this](const uint32_t *) { return U(&ids); });
        }
    };
    std::vector<CustomPlaylist *> playlists;            // the manager's list
    std::vector<std::unique_ptr<CustomPlaylist>> owned; // its entries: the game never frees them
    std::map<std::string, Obj *> taken;                 // the names FindPlaylist finds

    Win host{"host", 2}, dialog{"dialog", 1}, panel{"panel", 3};

    explicit SoundWorld(difftest::Context &ctx) : World(ctx)
    {
        gSound = this;
        const Handler others = framework.on[5];
        framework.On<5, 3>([this, others](const uint32_t *a) {
            Obj *service = nullptr;
            if (a[0] == 0x4bb90be0 && a[1] == 0xabb90bdb) service = musicService;
            else if (a[0] == 0xcba95d2d && a[1] == 0x4ba8123a) service = soundService;
            else if (a[0] == 0x0ac1887e && a[1] == 0x4bb0d269) service = settingsService;
            else return (others(a) & 0xff) != 0;
            if (service) ++service->refs;
            Put(a[2], service);
            return service != nullptr;
        });
        winMgr.On<38, 1>([](const uint32_t *a) {
            Log("winMgr.SetFocus(" + NameOf(a[0]) + ")");
            return 0u;
        });
        FillMusic();
        FillSounds();
        FillManager();
        dialog.parent = &host;
        dialog.width = 401;
        dialog.height = 300;
        panel.parent = &dialog;
        properties = {{"kListBoxScrollbarThumb", "0x101"},         {"kListBoxScrollbarArrows", "0x102"},
                      {"kListBoxScrollbarContainer", "0x103"},     {"kListBoxTextColorNormal", "(1,2,3)"},
                      {"kListBoxTextColorSelected", "(4,5,6)"},    {"kListBoxTextColorHighlited", "(7,8,9)"},
                      {"kListBoxTextColorDisabled", "(10,11,12)"}, {"kListBoxSelectedRowColor", "(13,14,15)"},
                      {"kListBoxFont", "0x5005"},                  {"kListBoxRowHeight", "20"}};
        makePanel = [this] {
            Win &row = Make<Win>("row" + N(rows++), 0u);
            row.height = 22;
            return &row;
        };
        for (const Obj *object : {&music, &sounds, &settings, &manager}) watched.push_back(object);
        for (const Win *window : {&host, &dialog, &panel}) Watch(*window);
    }
    ~SoundWorld() { gSound = nullptr; }

    void Watch(const Win &window)
    {
        watched.push_back(&window);
        watched.push_back(&window.gen);
    }
    void Watch(const Control &control)
    {
        watched.push_back(&control);
        Watch(control.window);
    }

    void AddStation(const Station &station)
    {
        stations.push_back(station);
        titles.emplace_back(Name(station.title));
        music::NameList &list = trackNames.emplace_back();
        for (const Track &track : station.tracks) list.emplace_back(Name(track.name));
    }
    void ClearStations()
    {
        stations.clear();
        titles.clear();
        trackNames.clear();
    }
    // A station with `count` songs. The ids need both halves; every other song is turned off.
    static Station MakeStation(int number, int count)
    {
        Station station{"station " + N(number), 0x5000000100000000ull * (number % 3 + 1) + 0x1000u * number + 7, {}};
        for (int i = 0; i < count; ++i) {
            const std::string name = (i % 3 == 1 ? "a song whose name needs memory of its own " : "song ") + N(number);
            station.tracks.push_back({name + "." + N(i), 0x1200000000ull + 0x100u * number + i + 1, i % 2 == 0});
        }
        return station;
    }
    CustomPlaylist &AddPlaylist(const std::string &name, std::list<uint64_t> ids)
    {
        difftest::NotCounted quiet;
        Playlist &itsSounds = Make<Playlist>("playlist " + name);
        itsSounds.ids = std::move(ids);
        auto &entry = *owned.emplace_back(new CustomPlaylist);
        entry.playlist = itsSounds.As<cITSAudioSoundPlaylist>();
        entry.name = Name(name);
        playlists.push_back(&entry);
        return entry;
    }
    // A string the world keeps, whose holders show at the end.
    cIGZString *Name(const std::string &text)
    {
        difftest::NotCounted quiet;
        cRZString &kept = names.emplace_back(text.c_str());
        kept.mString.reserve(64); // room for another name: the block stays the world's
        kept.mRefCount = 1;
        return &kept;
    }
    const Station *StationOf(uint64_t id) const
    {
        for (const Station &station : stations)
            if (station.id == id) return &station;
        return nullptr;
    }
    // World's, and the strings of Name the code under test still holds. The world's own lists let go first.
    void LogReferences()
    {
        titles.clear();
        trackNames.clear();
        owned.clear();
        for (const cRZString &name : names)
            if (name.mRefCount != 1) Log("'" + std::string(name.ToChar()) + "' has " + N(name.mRefCount));
        World::LogReferences();
    }

private:
    static uint64_t IdArg(const uint32_t *a) { return a[0] | static_cast<uint64_t>(a[1]) << 32; }
    static uint64_t __fastcall FindStationId(Obj *, void *, const cIGZString *title)
    {
        for (const Station &station : gSound->stations)
            if (station.title == title->ToChar()) return station.id;
        return 0;
    }
    static uint64_t __fastcall FindTrackId(Obj *, void *, uint64_t station, const cIGZString *name)
    {
        if (const Station *const found = gSound->StationOf(station)) {
            for (const Track &track : found->tracks)
                if (track.name == name->ToChar()) return track.id;
        }
        return 0;
    }
    void FillMusic()
    {
        music.On<12, 0>([this](const uint32_t *) { return U(&titles); });
        music.table[13] = reinterpret_cast<void *>(&FindStationId);
        music.On<14, 2>([this](const uint32_t *a) {
            size_t i = 0;
            for (music::NameList &list : trackNames)
                if (stations[i++].id == IdArg(a)) return U(&list);
            return U(&noNames);
        });
        music.table[15] = reinterpret_cast<void *>(&FindTrackId);
        music.On<16, 3>([this](const uint32_t *a) {
            for (const Station &station : stations)
                for (const Track &track : station.tracks)
                    if (track.id == IdArg(a + 1)) {
                        reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(track.name));
                        return true;
                    }
            return false;
        });
        music.On<17, 5>([](const uint32_t *a) {
            return Log("music.SetTrackEnabled(" + H(IdArg(a)) + "," + H(IdArg(a + 2)) + "," + N(a[4] & 0xff) + ")"), 0u;
        });
        music.On<18, 4>([this](const uint32_t *a) {
            if (const Station *const station = StationOf(IdArg(a)))
                for (const Track &track : station->tracks)
                    if (track.id == IdArg(a + 2)) return track.enabled;
            return true;
        });
        music.On<19, 1>([](const uint32_t *a) { return Log("music.Pause(" + X(a[0]) + ")"), 0u; });
        music.On<20, 1>([](const uint32_t *a) { return Log("music.Resume(" + X(a[0]) + ")"), 0u; });
        music.GetObj<21>(managerObj);
    }
    void FillSounds()
    {
        sounds.On<25, 6>([](const uint32_t *a) {
            std::string line = "sounds.Start(";
            for (int i = 0; i < 6; ++i) line += X(a[i]) + (i < 5 ? "," : ")");
            return Log(line), 0u;
        });
        sounds.On<27, 2>([](const uint32_t *a) { return Log("sounds.Stop(" + X(a[0]) + "," + N(a[1]) + ")"), 0u; });
        sounds.On<41, 1>([this](const uint32_t *a) {
            for (uint32_t sound : playing)
                if (sound == a[0]) return true;
            return false;
        });
        sounds.On<51, 2>([](const uint32_t *a) { return Log("sounds.SetGroup(" + N(a[0]) + "," + N(a[1]) + ")"), 0u; });
        settings.On<3, 2>([this](const uint32_t *a) {
            const auto &value = *reinterpret_cast<const gz::AnyBoolean *>(a[1]);
            Log("settings.Set(" + Key(a[0]) + "," + N(value.mValue) + "," + value.GetTypeName() + ")");
            musicOn = value.mValue != 0;
            return true;
        });
        settings.On<9, 2>([this](const uint32_t *a) {
            if (!musicSetting || Key(a[0]) != "SoundMasterGroupMusicEnabled") return false;
            reinterpret_cast<gz::AnyBoolean *>(a[1])->mValue = musicOn ? 1 : 0;
            return true;
        });
    }
    static std::string Key(uint32_t key) { return reinterpret_cast<const GZServiceString *>(key)->c_str(); }
    void FillManager()
    {
        manager.On<3, 1>([this](const uint32_t *a) {
            const auto found = taken.find(Text(a[0]));
            return found == taken.end() ? 0u : U(found->second);
        });
        manager.On<5, 0>([this](const uint32_t *) { return U(&playlists); });
        manager.On<6, 3>([](const uint32_t *a) {
            std::string line = std::string("manager.AddSounds(") + Text(a[0]) + ",[";
            for (uint64_t id : *reinterpret_cast<const std::vector<uint64_t> *>(a[1])) line += " " + H(id);
            Log(line + " ]," + N(a[2] & 0xff) + ")");
            return true;
        });
        manager.On<8, 1>([](const uint32_t *a) {
            Log(std::string("manager.RemovePlaylist(") + Text(a[0]) + ")");
            return true;
        });
        manager.On<9, 0>([](const uint32_t *) { return Log("manager.Save"), true; });
    }

    std::list<cRZString> names;
    music::NameList titles, noNames;
    std::list<music::NameList> trackNames;
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

// The button class, for CloneControl.
inline cIGZCOM *__cdecl StandButtonCOM()
{
    difftest::NotCounted quiet; // the static's own blocks
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != 0x22ecfc47 || a[1] != 0x8810) std::abort();
        if (!gSound->haveButtonClass) return Put(a[2], nullptr), false;
        FullButton &button = gSound->Make<FullButton>("clone" + N(gSound->clones++), 0u);
        {
            difftest::NotCounted quiet;
            gSound->cloned.push_back(&button);
        }
        ++button.refs;
        Put(a[2], &button);
        return true;
    });
    return com.As<cIGZCOM>();
}

// The game's operator new, cleared: 0x7179f0 leaves a track's reference count as the block had it.
inline void *__cdecl ClearedNew(size_t bytes)
{
    void *const block = ::operator new(bytes);
    std::memset(block, 0, bytes);
    return block;
}
inline void *__cdecl NoCtrlMgr() { return nullptr; }

struct WorldStands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&ClearedNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::CodePatch ctrlMgr{0x20e05c, shape::CodeOf(&NoCtrlMgr)}; // 0x742402 asks for it and never uses it
    shape::StandIn com{0x1ae18d, &GZCOM, &StandButtonCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn properties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadProperties};
    svcfx::AllocatorScope allocator;
};

// With the song list's rows stood in as well.
struct SoundStands : WorldStands {
    shape::CodePatch item{0x779b21, shape::CodeOf(&StandConstructItem)};
    shape::CodePatch ourItem{const_cast<uint8_t *>(&cTSWinProcTrackItem_Constructor), shape::CodeOf(&StandConstructItem)};
};

// ---- the windows of the edit dialog ----------------------------------------------------------------------------------

struct EditWorld : SoundWorld {
    FullButton add{"add", 0x2000}, remove{"remove", 0xec80057a}, stationsUp{"stationsUp", 0x2aa},
        stationsDown{"stationsDown", 0x2bb}, station{"template", 0x201}, header{"header", 0x999}, up{"up", 0x2ff},
        down{"down", 0x2ee}, play{"play", 0x2cc}, stop{"stop", 0x2dd}, accept{"accept", 0xa6002};
    TextEdit nameEdit{"nameEdit", 0x2002};
    ListBox list{"list", 0x6000};
    Win area{"area", 4}, songHost{"songHost", 0x0cc3ba9b}, rowContainer{"rowContainer", 0x297};
    Scrollbar scrollbar{"scrollbar", 0x299};
    Obj message{"message"}, otherMessage{"another message"}; // a cIGZMessage2Standard of `messageType`, and none
    uint32_t messageType = 0;

    explicit EditWorld(difftest::Context &ctx) : SoundWorld(ctx)
    {
        dialog.children = {&add, &remove, &panel};
        panel.children = {&stationsUp, &stationsDown, &area, &header, &nameEdit, &up,      &down,
                          &play,       &stop,         &accept, &list, &songHost};
        area.children = {&station};
        station.window.parent = &area;
        area.height = 95;
        station.window.left = 7;
        station.window.top = 11;
        station.window.height = 30;
        station.font = 0x77;
        header.window.left = 100;
        header.window.width = 45;
        songHost.parent = &dialog;
        songHost.children = {&rowContainer, &scrollbar};
        songHost.top = 33;
        rowContainer.left = 4;
        rowContainer.top = 40;
        rowContainer.height = 90;
        scripts[0x0bb40024] = &dialog;
        // Which of the two is switched first does not matter: only their state is compared.
        for (Win *window : {&up.window, &down.window}) {
            window->flags = 3;
            window->On<83, 2>([window](const uint32_t *a) {
                window->flags = (a[1] & 0xff) != 0 ? window->flags | a[0] : window->flags & ~a[0];
                return 1u;
            });
        }
        message.faces[0x65297976] = &message;
        message.Get<4>(messageType);
        watched.push_back(&message);
        for (const Control *control :
             std::initializer_list<const Control *>{&add, &remove, &stationsUp, &stationsDown, &station, &header, &up, &down,
                                                    &play, &stop, &accept, &nameEdit, &list, &scrollbar})
            Watch(*control);
        for (const Win *window : {&area, &songHost, &rowContainer}) Watch(*window);
        AddStation(MakeStation(0, 4));
        AddStation(MakeStation(1, 0)); // no songs: no button
        AddStation(MakeStation(2, 9));
        AddStation(MakeStation(3, 1));
        AddStation(MakeStation(4, 2));
        AddStation(MakeStation(5, 3));
    }
    // The windows as the script makes them each time the dialog is opened.
    void Reopen()
    {
        difftest::NotCounted quiet;
        list.rows.clear();
        list.selected = -1;
        area.children = {&station};
        nameEdit.Type("");
        rowContainer.children.clear();
    }
};

// ---- comparing -------------------------------------------------------------------------------------------------------

// The deleting destructor (slot 5) on every route: what it returns, and that it frees the block for an odd flag only.
template <class T> void CheckDeleting(difftest::Context &ctx, const char *name)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : kRoutes) {
            SoundWorld world(ctx);
            gLog.clear();
            std::vector<std::unique_ptr<hookedtable::HookedTable>> tables;
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            if (route == Route::kHooked) {
                difftest::NotCounted quiet;
                for (const FaceTable &face : facts.faces) {
                    tables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
                    const uint32_t word = tables.back()->Word();
                    std::memcpy(memory + face.offset, &word, sizeof word);
                }
            }
            bool freed;
            void *result;
            {
                difftest::FreeRecorder frees;
                result = CallSlot<void *>(memory, 5, flags);
                frees.Stop();
                freed = frees.Freed(memory);
            }
            Log(std::string(result == memory ? "itself" : "another") + (freed ? ", freed" : ", kept"));
            if (!freed) ::operator delete(memory);
            ++ctx.cases;
            if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (%s, flags %u)", name, RouteName(route), flags);
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, std::string(name) + " deleting (" + RouteName(route) + ")", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object, made in a block of 0xcd.
template <class T, class Fill, class State>
void CheckLifetime(difftest::Context &ctx, const char *name, Fill fill, State state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        SoundWorld world(ctx);
        gLog.clear();
        alignas(8) uint8_t memory[sizeof(T)];
        std::memset(memory, 0xcd, sizeof memory);
        difftest::AllocationCounter counter;
        if (way & 1) {
            ::new (static_cast<void *>(memory)) T;
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
        }
        T &object = *reinterpret_cast<T *>(memory);
        state(object);
        fill(object, world);
        gLogReleases = true;
        if (way & 2) {
            object.~T();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(facts.destructor)(memory);
        }
        gLogReleases = false;
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: blocks left (way %d)", name, way);
        if (way == 0) expected = gLog;
        else SameLogs(ctx, std::string(name) + " lifetime, way " + N(way), expected, gLog);
    }
}

// Gives a reference member an object of its own, named after it.
template <class I> void Hold(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = reinterpret_cast<I *>(&world.Make<Obj>(name));
}

// The interfaces an object answers for, through each of its faces.
template <class T> void LogInterfaces(Subject<T> &subject, std::initializer_list<uint32_t> iids)
{
    for (uint32_t iid : iids) {
        for (uint32_t face : {0u, 8u, 0xcu}) {
            void *out = reinterpret_cast<void *>(0x5a5a5a5a);
            const bool known = subject.template CallFace<bool>(face, 0, iid, &out);
            Log(X(iid) + ": " + (known ? "at +" + N(static_cast<int32_t>(U(out) - U(subject.get()))) : "no, " + X(U(out))));
        }
    }
    Log("references " + N(static_cast<int32_t>(subject->mRefCount)));
}

inline void LogStyle(const vacation_ui::ListColors &colors, uint32_t rowHeight)
{
    std::string line = "row height " + N(static_cast<int32_t>(rowHeight)) + ", colours";
    for (uint32_t color : colors.mText) line += " " + X(color);
    Log(line + " " + X(colors.mSelectedRow));
}

} // namespace playdlg
