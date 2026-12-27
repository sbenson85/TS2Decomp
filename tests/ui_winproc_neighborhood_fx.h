#pragma once
// The world of the neighbourhood chooser and its dialogs (tests/ui_winproc_neighborhood_*.cpp): what
// tests/ui_vacation_dialogs_fx.h has, and the neighbourhoods, their manager, the game's state, the files that hold a
// neighbourhood's movie and the three dialogs that are not reimplemented.
//
// A scenario runs on an object the original built and on ours, each time in a world of its own; the logs must be the same.
// Only calls with an effect are logged.
#include "ui_vacation_dialogs_fx.h"

#include "app/AppInit.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "misc/UtilitiesE.h"
#include "rz/MiscHelpersA.h"
#include "rz/cRZFile.h"
#include "rz/cRZRandom.h"
#include "rz/cRZStopwatch.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cTSWinProcNeighborhoodCreateNeighborhood.h"
#include "ui/cTSWinProcNeighborhoodImport.h"
#include "ui/cTSWinProcNeighborhoodLearn.h"
#include "ui/cTSWinProcNeighborhoodMainMenu.h"
#include "ui/cTSWinProcNeighborhoodPreview.h"
#include "ui/cTSWinProcNeighborhoodThumbnail.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace vacdlg {

inline const ClassFacts kHoodThumbnail{0x64, 0x7665c3, 0x7667c9, {{0, 0xdf949c, 25}, {8, 0xdf9504, 11}}};
inline const ClassFacts kHoodCreate{0xc0, 0x7bc082, 0x7bc140, {{0, 0xe00434, 27}, {8, 0xe004a4, 4}}};
inline const ClassFacts kHoodMenu{
    0x268,
    0x766450,
    0x76662a,
    {{0, 0xdf9358, 46}, {8, 0xdf9414, 4}, {0xc, 0xdf9428, 4}, {0x160, 0xdf943c, 6}, {0x164, 0xdf9458, 4}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcNeighborhoodThumbnail>() { return kHoodThumbnail; }
template <> inline const ClassFacts &FactsOf<cTSWinProcNeighborhoodCreateNeighborhood>() { return kHoodCreate; }
template <> inline const ClassFacts &FactsOf<cTSWinProcNeighborhoodMainMenu>() { return kHoodMenu; }

} // namespace vacdlg

namespace hoodfx {

using namespace vacdlg;
using Thumbnail = cTSWinProcNeighborhoodThumbnail;
using Create = cTSWinProcNeighborhoodCreateNeighborhood;
using Menu = cTSWinProcNeighborhoodMainMenu;

constexpr uint32_t kIidEdit = 0x231a1c57;

inline uint32_t Bool(bool value) { return 0xabcdef00u | (value ? 1u : 0u); } // only al is the answer
inline std::string Quoted(uint32_t string) { return string ? "'" + std::string(Text(string)) + "'" : "null"; }

struct HoodWorld;
inline HoodWorld *gHoods = nullptr;

// ---- neighbourhoods --------------------------------------------------------------------------------------------------

struct Hood : Obj {
    cRZString title, description, prefix, madeFrom;
    int32_t number;
    uint32_t kind;
    int32_t category = 0;
    Obj resource;

    Hood(int32_t itsNumber, uint32_t itsKind, const std::string &itsPrefix)
        : Obj("hood" + N(itsNumber)), title("title of " + N(itsNumber)), description("about " + N(itsNumber)),
          prefix(itsPrefix), number(itsNumber), kind(itsKind), resource(name + ".resource")
    {
        faces[cTSNeighborhoodInfo::kInterfaceId] = this;
        On<3, 1>([this](const uint32_t *a) {
            Log(name + ".SetName(" + reinterpret_cast<const char *>(a[0]) + ")");
            difftest::NotCounted quiet;
            title.mString = reinterpret_cast<const char *>(a[0]);
            return 0u;
        });
        On<4, 0>([this](const uint32_t *) { return U(&title); });
        On<6, 0>([this](const uint32_t *) { return U(&description); });
        On<8, 0>([this](const uint32_t *) { return U(&prefix); });
        On<10, 0>([this](const uint32_t *) { return U(&madeFrom); });
        Get<12>(number);
        Get<18>(kind);
        Get<22>(category);
        On<24, 0>([this](const uint32_t *) { return U(&resource); });
        On<31, 0>([this](const uint32_t *) { return Bool(kind >= 5 && kind <= 7); });
        resource.On<3, 1>([this](const uint32_t *a) {
            const uint32_t key[4] = {1, 2, static_cast<uint32_t>(number), 4};
            std::memcpy(reinterpret_cast<void *>(a[0]), key, sizeof key);
            return a[0];
        });
    }
};
std::string HoodName(uint32_t info);

// ---- controls --------------------------------------------------------------------------------------------------------

struct TextEdit : Control {
    std::string text;
    TextEdit(const std::string &label, uint32_t id) : Control(label, id, kIidEdit)
    {
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<28, 0>([this](const uint32_t *) { return Log(name + ".ScrollToTop"), 1u; });
        On<47, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(text));
            return 0u;
        });
        On<50, 2>([this](const uint32_t *a) {
            Log(name + ".SetText(" + Quoted(a[0]) + "," + N(a[1] & 0xff) + ")");
            difftest::NotCounted quiet;
            text = Text(a[0]);
            return 1u;
        });
        On<81, 2>([this](const uint32_t *a) { return Log(name + ".SetSelection(" + N(a[0]) + "," + N(a[1]) + ")"), 1u; });
        On<82, 1>([this](const uint32_t *a) { return Log(name + ".SetFlagBits(" + X(a[0]) + ")"), 1u; });
    }
};

struct CellButton : Button {
    CellButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return 1u;
        });
    }
};

// The list of templates: it also takes the background colours of the other row states.
struct TemplateList : ListBox {
    TemplateList(const std::string &label, uint32_t id) : ListBox(label, id)
    {
        const auto colour = [this](const char *what) {
            return [this, what](const uint32_t *a) {
                Log(name + "." + what + "(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
                return 0u;
            };
        };
        On<49, 2>(colour("SetHoverBgColor"));
        On<50, 2>(colour("SetNormalBgColor"));
        On<51, 2>(colour("SetDisabledBgColor"));
    }
};

struct Animation : Control {
    Animation(const std::string &label, uint32_t id) : Control(label, id, 0x4d9ccdad)
    {
        On<16, 0>([this](const uint32_t *) { return Log(name + ".Rewind"), 0u; });
    }
};

// ---- what new neighbourhoods are made from ---------------------------------------------------------------------------

struct Specification : Obj {
    explicit Specification(const std::string &label) : Obj(label)
    {
        faces[cITSNewNeighborhoodSpecification::kIID] = this;
        const auto text = [this](const char *what) {
            return [this, what](const uint32_t *a) { return Log(name + "." + what + "(" + Quoted(a[0]) + ")"), 0u; };
        };
        const auto number = [this](const char *what) {
            return [this, what](const uint32_t *a) {
                return Log(name + "." + what + "(" + N(static_cast<int32_t>(a[0])) + ")"), 0u;
            };
        };
        On<3, 1>(text("SetName"));
        On<4, 1>(text("SetTerrainFile"));
        On<5, 1>(text("SetDescription"));
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".SetThumbnail(" + NameOf(a[0]) + ")"), 0u; });
        On<7, 1>(text("SetTerrainType"));
        On<8, 1>(number("SetKind"));
        On<9, 1>(number("SetCategory"));
        On<10, 1>([this](const uint32_t *a) { return Log(name + ".SetTemplate(" + HoodName(a[0]) + ")"), 0u; });
    }
};

// ---- the dialogs that stay the game's --------------------------------------------------------------------------------

// Their constructors (0x7cf1ac, 0x7d0560, 0x7d14be) are stood in on both sides. The object a constructor gets is only a
// block with a table at +8, whose slots go on to the dialog's Obj here.
enum DialogKind { kPreviewDialog, kLearnDialog, kImportDialog };

struct GameDialog : Obj {
    void *block = nullptr;
    size_t size;
    Obj script;
    Win window;
    uint32_t choice = 0;
    std::function<void()> during = [] {};

    GameDialog(const std::string &label, size_t bytes)
        : Obj(label), size(bytes), script(label + ".script"), window(label + ".win", 0x77)
    {
        On<2, 0>([this](const uint32_t *) {
            if (gLogReleases) Log(name + " released");
            if (--refs == 0) {
                Log(name + " gone");
                ::operator delete(std::exchange(block, nullptr));
            }
            return static_cast<uint32_t>(refs);
        });
        On<4, 0>([this](const uint32_t *) {
            Log(name + ".Run");
            during();
            return choice;
        });
    }
    uint32_t GiveScript(uint32_t out, const std::string &how)
    {
        Log(name + ".Init(" + how + ")");
        ++script.refs;
        Put(out, &script);
        return 1;
    }
};
GameDialog &DialogOf(DialogKind kind);

template <DialogKind Kind> struct DialogTable {
    template <int S, class I> struct Entry;
    template <int S, size_t... I> struct Entry<S, std::index_sequence<I...>> {
        template <size_t> using Word = uint32_t;
        static uint32_t __fastcall F(void *, void *, Word<I>... a)
        {
            const uint32_t args[] = {a..., 0};
            return DialogOf(Kind).on[S](args);
        }
    };
    void *slots[12] = {};
    template <int S, int Arity> void Forward()
    {
        slots[S] = reinterpret_cast<void *>(&Entry<S, std::make_index_sequence<Arity>>::F);
    }
    DialogTable()
    {
        Forward<1, 0>();
        Forward<2, 0>();
        Forward<4, 0>();
        if constexpr (Kind == kPreviewDialog) {
            Forward<3, 1>(), Forward<5, 1>(), Forward<6, 0>(), Forward<7, 0>(), Forward<8, 0>();
        } else if constexpr (Kind == kLearnDialog) {
            Forward<3, 1>(), Forward<5, 0>(), Forward<6, 0>(), Forward<7, 0>();
        } else {
            Forward<3, 3>(), Forward<5, 1>(), Forward<6, 1>(), Forward<7, 1>(), Forward<8, 0>(), Forward<9, 1>();
            Forward<10, 0>(), Forward<11, 0>();
        }
    }
};
template <DialogKind Kind> void *__fastcall StandDialogConstructor(uint8_t *memory, void *)
{
    static DialogTable<Kind> table;
    GameDialog &dialog = DialogOf(Kind);
    Log(dialog.name + " made, " + N(static_cast<int32_t>(_msize(memory))) + " bytes");
    dialog.block = memory;
    void *const slots = table.slots;
    std::memcpy(memory + 8, &slots, sizeof slots);
    return memory;
}

// ---- the world -------------------------------------------------------------------------------------------------------

struct HoodWorld : World {
    // The game's state and its neighbourhoods.
    Obj controller_{"controller_"}, manager{"manager"}, dialogs{"dialogs"}, tutorials{"tutorials"}, cursors{"cursors"},
        cursor{"cursor"}, messages{"messages"}, com{"com"}, resourceManager{"resourceManager"}, episode{"episode"};
    Obj *controllerObj = &controller_, *managerObj = &manager, *dialogsObj = &dialogs, *tutorialsObj = &tutorials,
        *thumbnailsObj = &thumbnails, *episodeObj = &episode;
    uint32_t mode = 0xabea28c7;
    Hood *current = nullptr;
    std::vector<Hood *> hoods;
    size_t next = 0;
    bool listsKnown = true; // GetNamedList's answer when it found some

    // A neighbourhood's movie.
    Obj package{"package"}, folderSegment{"folderSegment"}, folderFiles{"folderFiles"}, extensions{"extensions"},
        player{"player"};
    Win playerWindow{"player.win", 0x78};
    Obj *extensionsObj = &extensions;
    bool havePackage = true, haveFolder = true, haveFilesClass = true, filesInit = true, filesPath = true,
         segmentAdded = true, haveMovie = false, havePlayer = true, moviePlays = true;
    bool playing = true;
    uint32_t pictureMode = 1; // the thumbnail service: 0 none, 1 one

    GameDialog preview{"preview", 0x54}, learn{"learn", 0xa4}, import{"import", 0x150};
    Hood *previewed = nullptr, *previewAnswers = nullptr;
    bool previewKeeps = true;
    std::string terrainFile = "terrain.sc4";
    Obj importThumbnail{"importThumbnail"};
    bool haveSpecificationClass = true;

    std::map<std::string, std::string> layoutProperties; // of the layout script
    bool layoutLoads = true;
    bool haveServices = true; // the UI's services, where they are asked for anew
    bool attachWorks = true; // SetWinProc's answer, and whether it tells the procedure
    uint32_t options = 0;
    uint32_t modalResult = 0;
    int random = 0x2000;
    int specifications = 0;
    uint64_t counter = 1;
    std::vector<std::unique_ptr<Win>> cellWindows;

    explicit HoodWorld(difftest::Context &ctx) : World(ctx)
    {
        gHoods = this;
        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] == 0x0bd09b0b && !haveServices) return Put(a[2], nullptr), 0u;
            return others(a);
        });
        globals.GetObj<8>(managerObj);
        globals.GetObj<23>(controllerObj);
        controller_.Get<5>(mode);
        controller_.On<6, 0>([this](const uint32_t *) { return U(current); });
        controller_.On<31, 1>([](const uint32_t *a) { // the reference is this one's
            Log("controller.AddItem(" + NameOf(a[0]) + ")");
            CallSlot<uint32_t>(reinterpret_cast<void *>(a[0]), 2);
            return 0u;
        });
        manager.On<7, 0>([this](const uint32_t *) { return Hand(next = 0); });
        manager.On<8, 0>([this](const uint32_t *) { return Hand(++next); });
        manager.On<9, 1>([this](const uint32_t *a) {
            for (Hood *hood : hoods)
                if (static_cast<uint32_t>(hood->number) == a[0]) return U(hood);
            return 0u;
        });
        manager.On<10, 1>([this](const uint32_t *a) {
            for (Hood *hood : hoods)
                if (hood->kind == 1 && hood->prefix.mString == reinterpret_cast<const char *>(a[0])) return U(hood);
            return 0u;
        });
        manager.On<12, 2>([this](const uint32_t *a) { // the ones that belong to a main neighbourhood, if there is that one
            const std::string wanted = reinterpret_cast<const char *>(a[0]);
            bool found = false;
            for (Hood *hood : hoods) found = found || (hood->kind == 1 && hood->prefix.mString == wanted);
            if (!found) return Bool(false);
            for (Hood *hood : hoods)
                if (hood->kind != 1 && hood->prefix.mString == wanted) Give(a[1], hood);
            return Bool(listsKnown);
        });
        manager.On<14, 3>([this](const uint32_t *a) {
            for (Hood *hood : hoods)
                if (hood->kind == 4 && static_cast<uint32_t>(hood->category) == a[1]) Give(a[0], hood);
            if (a[2] != 0xffffffffu) Log("filter " + X(a[2]));
            return Bool(true);
        });
        manager.On<19, 1>([this](const uint32_t *a) {
            Log("manager.Remove(" + HoodName(a[0]) + ")");
            difftest::NotCounted quiet;
            std::erase(hoods, reinterpret_cast<Hood *>(a[0]));
            return Bool(true);
        });

        winMgr.On<33, 0>([this](const uint32_t *) { return U(&cursors); });
        winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + NameOf(a[0]) + ")"), 0u; });
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modal();
            return modalResult;
        });
        cursors.On<9, 1>([this](const uint32_t *a) { return Log("cursor " + N(a[0])), U(&cursor); });
        cursor.On<5, 1>([](const uint32_t *a) { return Log("cursor set " + N(a[0] & 0xff)), 0u; });

        messages.On<4, 2>([](const uint32_t *a) {
            auto *const message = reinterpret_cast<cIGZMessage2Standard *>(a[0]);
            Log("post " + X(message->GetType()) + (message->HasData1() ? " data " + X(message->GetData1()) : "") +
                (message->HasIGZUnknown() ? " object " + NameOf(U(message->GetIGZUnknown())) : "") + ", urgent " +
                N(a[1] & 0xff));
            return 1u;
        });
        messages.On<5, 2>([](const uint32_t *a) { return Log("listen for " + X(a[1]) + Listener(a[0])), 1u; });
        messages.On<6, 2>([](const uint32_t *a) { return Log("no longer " + X(a[1]) + Listener(a[0])), 1u; });
        uiServices.GetObj<4>(thumbnailsObj);
        uiServices.GetObj<5>(dialogsObj);
        uiServices.GetObj<12>(tutorialsObj);
        tutorials.On<6, 1>([](const uint32_t *a) { return Log("tutorials.Start(" + NameOf(a[0]) + ")"), 0u; });
        thumbnails.On<51, 5>([this](const uint32_t *a) {
            Log("scaled picture(" + HoodName(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            if (!pictureMode) return Put(a[4], nullptr), Bool(false);
            return Bool(Make<Buffer>("picture of " + HoodName(a[0]), a[1], a[2]).Query(a[3], a[4]) != 0);
        });
        thumbnails.On<52, 3>([this](const uint32_t *a) {
            Log("picture(" + HoodName(a[0]) + ")");
            if (!pictureMode) return Put(a[2], nullptr), Bool(false);
            return Bool(Make<Buffer>("stored picture of " + HoodName(a[0]), 9, 9).Query(a[1], a[2]) != 0);
        });

        SetUpFiles();
        SetUpDialogs();
        cells.Set(0x10cc2a8, controllerObj);
        cells.Set(0x10f519c, &messages);
        cells.Set(0x10cb648, 0u), cells.Set(0x10cb64c, 0u); // the stopwatch's overhead, and its milliseconds' scale
        cells.Set(0x10cb658, 0x3f800000u);
        gRZRandomClockSeedOverride = [](int, uint32_t site) { return site == 0x766af1 ? 0x1234567u : 0u; };
        framework.On<5, 3>([this, others = framework.on[5]](const uint32_t *a) {
            if (a[0] != 0x056b906e || a[1] != 0x9af5e924) return others(a);
            ++persist.refs;
            Put(a[2], &persist);
            return 1u;
        });
        for (Obj *object : {&controller_, &manager, &dialogs, &tutorials, &messages, &com, &resourceManager, &episode,
                            &package, &folderSegment, &folderFiles, &player, &importThumbnail, &preview.script, &learn.script,
                            &import.script})
            watched.push_back(object);
        for (Obj *object : std::initializer_list<Obj *>{&preview, &learn, &import, &main, &playerWindow})
            watched.push_back(object);
        gLog.clear();
    }
    ~HoodWorld()
    {
        gRZRandomClockSeedOverride = nullptr;
        gHoods = nullptr;
    }

    static std::string Listener(uint32_t target) { return target == listener ? "" : " for another object"; }
    static inline uint32_t listener = 0; // the object the messages must go to
    uint32_t Hand(size_t index) const { return index < hoods.size() ? U(hoods[index]) : 0u; }
    static void Give(uint32_t list, Hood *hood)
    {
        reinterpret_cast<nhood_ui::NeighborhoodList *>(list)->push_back(
            cRZAutoRefCount<cITSNeighborhoodInfo>(hood->As<cITSNeighborhoodInfo>()));
    }
    Hood &AddHood(int32_t number, uint32_t kind, const std::string &prefix, int32_t category = 0)
    {
        Hood &hood = Make<Hood>(number, kind, prefix);
        hood.category = category;
        hoods.push_back(&hood);
        return hood;
    }
    template <class T> T &Place(Win &parent, T &child)
    {
        difftest::NotCounted quiet;
        parent.children.push_back(&child);
        watched.push_back(&child);
        Add(*child.win);
        return child;
    }
    // The slots the vacation dialogs have no use for.
    void Add(Win &window)
    {
        difftest::NotCounted quiet;
        watched.push_back(&window);
        watched.push_back(&window.gen);
        window.gen.On<7, 1>([this, &window](const uint32_t *a) { // the procedure is told of its window
            Log(window.name + ".SetWinProc(" + (a[0] ? "procedure" : "null") + ")");
            window.proc = reinterpret_cast<void *>(a[0]);
            return Bool(attachWorks && (!window.proc || CallSlot<bool>(window.proc, 6, &window, nullptr)));
        });
        window.On<21, 1>([&window](const uint32_t *a) {
            return Log(window.name + ".DestroyWindow(" + NameOf(a[0]) + ")"), 1u;
        });
        window.On<56, 0>([&window](const uint32_t *) { // its area: left, top, right, bottom
            static int32_t area[4];
            area[0] = window.left, area[1] = window.top;
            area[2] = window.left + window.width, area[3] = window.top + window.height;
            return U(area);
        });
        window.On<60, 1>([&window](const uint32_t *a) {
            window.width = static_cast<int32_t>(a[0]);
            return Log(window.name + ".SetWidth(" + N(window.width) + ")"), 0u;
        });
        window.On<62, 2>([&window](const uint32_t *a) {
            return Log(window.name + ".SetSize(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")"),
                   0u;
        });
        window.On<74, 2>([&window](const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) -= window.left;
            *reinterpret_cast<int32_t *>(a[1]) -= window.top;
            return 0u;
        });
        window.On<88, 0>([&window](const uint32_t *) { return Bool((window.flags & 2) != 0); });
        window.On<89, 0>([this, &window](const uint32_t *) {
            difftest::NotCounted quiet;
            return U(&captions.try_emplace(&window, cRZString("caption of " + window.name)).first->second);
        });
    }
    void SetCaption(Win &window, const std::string &text)
    {
        difftest::NotCounted quiet;
        captions[&window].mString = text;
    }
    std::map<const Win *, cRZString> captions;

private:
    void SetUpFiles();
    void SetUpDialogs();
};

inline std::string HoodName(uint32_t info)
{
    if (!info) return "null";
    for (const auto &object : gHoods->made)
        if (U(object.get()) == info) return object->name;
    auto *const other = reinterpret_cast<cITSNeighborhoodInfo *>(info);
    return "new(" + X(static_cast<uint32_t>(other->GetNumber())) + "," + N(static_cast<int32_t>(other->GetKind())) + "," +
           other->GetFilePrefix()->ToChar() + ")";
}
inline GameDialog &DialogOf(DialogKind kind)
{
    return kind == kPreviewDialog ? gHoods->preview : kind == kLearnDialog ? gHoods->learn : gHoods->import;
}

inline void HoodWorld::SetUpFiles()
{
    persist.On<3, 0>([this](const uint32_t *) { return U(&resourceManager); });
    resourceManager.On<27, 1>([this](const uint32_t *a) {
        return Log("resources.AddSegment(" + NameOf(a[0]) + ")"), Bool(segmentAdded);
    });
    resourceManager.On<30, 1>([](const uint32_t *a) {
        return Log("resources.RemoveSegment(" + NameOf(a[0]) + ")"), Bool(true);
    });
    resourceManager.On<34, 2>([this](const uint32_t *a) {
        const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
        Log("resources.FindSegment(" + N(key[0]) + "," + N(key[1]) + "," + N(static_cast<int32_t>(key[2])) + "," + N(key[3]) +
            ")");
        Put(a[1], havePackage ? &package : nullptr);
        if (havePackage) ++package.refs;
        return Bool(havePackage);
    });
    package.On<11, 1>([](const uint32_t *a) {
        reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("C:\\hoods\\N001\\N001_Neighborhood.package"));
        return 0u;
    });
    com.On<3, 3>([this](const uint32_t *a) {
        Obj *made = nullptr;
        if (a[0] == cITSNewNeighborhoodSpecification::kClassId && haveSpecificationClass) {
            made = &Make<Specification>("specification" + N(++specifications));
        }
        if (a[0] == 0xa079ce1b && haveFilesClass) made = &folderFiles;
        if (a[0] == cITSWinReiaPlayer::kClassId && havePlayer) made = &player;
        Log("make " + X(a[0]) + (made ? "" : " failed"));
        if (!made) return Put(a[2], nullptr), false;
        return made->Query(a[1], a[2]);
    });
    folderFiles.faces[cIGZPersistDBSegmentDirectoryFiles::kIid] = &folderFiles;
    folderFiles.On<3, 0>([this](const uint32_t *) { return U(&folderSegment); });
    folderFiles.On<4, 0>([this](const uint32_t *) { return Log("files.Init"), Bool(filesInit); });
    folderFiles.On<5, 0>([](const uint32_t *) { return Log("files.Shutdown"), Bool(true); });
    folderFiles.On<9, 1>([this](const uint32_t *a) { return Log("files.SetPath(" + Quoted(a[0]) + ")"), Bool(filesPath); });
    folderFiles.GetObj<12>(extensionsObj);
    folderFiles.On<16, 1>([](const uint32_t *a) { return Log("files.SetHashNameInstances(" + N(a[0] & 0xff) + ")"), 0u; });
    folderFiles.On<19, 3>([](const uint32_t *a) {
        Log("files.Key(" + Quoted(a[0]) + "," + Quoted(a[1]) + ")");
        const uint32_t key[4] = {0xbc614e, 0x51, 0x52, 0x53};
        std::memcpy(reinterpret_cast<void *>(a[2]), key, sizeof key);
        return 1u;
    });
    extensions.On<3, 2>([](const uint32_t *a) { return Log("extension " + X(a[0]) + " " + Quoted(a[1])), 1u; });
    player.faces[cITSWinReiaPlayer::kIID] = &player;
    Add(playerWindow);
    player.On<3, 0>([this](const uint32_t *) { return U(&playerWindow); });
    player.On<4, 1>([this](const uint32_t *a) {
        const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
        Log("player.Play(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + ")");
        return Bool(moviePlays);
    });
    player.On<11, 0>([this](const uint32_t *) { return Bool(playing); });
}

inline void HoodWorld::SetUpDialogs()
{
    for (GameDialog *dialog : {&preview, &learn, &import}) Add(dialog->window);
    preview.On<3, 1>([this](const uint32_t *a) { return preview.GiveScript(a[0], ""); });
    preview.On<5, 1>([this](const uint32_t *a) {
        Log("preview.SetNeighborhood(" + HoodName(a[0]) + ")");
        previewed = reinterpret_cast<Hood *>(a[0]);
        return 0u;
    });
    preview.On<6, 0>([this](const uint32_t *) { return U(previewKeeps ? previewed : previewAnswers); });
    preview.On<7, 0>([this](const uint32_t *) { return U(&preview.window); });
    preview.On<8, 0>([](const uint32_t *) { return Log("preview.Center"), 0u; });
    learn.On<3, 1>([this](const uint32_t *a) { return learn.GiveScript(a[0], ""); });
    learn.GetObj<5>(episodeObj);
    learn.On<6, 0>([this](const uint32_t *) { return U(&learn.window); });
    learn.On<7, 0>([](const uint32_t *) { return Log("learn.Center"), 0u; });
    import.On<3, 3>([this](const uint32_t *a) { return import.GiveScript(a[0], N(a[1]) + "," + N(a[2])); });
    const auto text = [](const std::string &value) {
        return [value](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(value));
            return 0u;
        };
    };
    import.On<5, 1>([this](const uint32_t *a) {
        if (terrainFile.empty()) return Bool(false);
        reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(terrainFile));
        return Bool(true);
    });
    import.On<6, 1>(text("imported name"));
    import.On<7, 1>(text("imported description"));
    import.On<8, 0>([this](const uint32_t *) { return U(&importThumbnail); });
    import.On<9, 1>(text("imported terrain type"));
    import.On<10, 0>([this](const uint32_t *) { return U(&import.window); });
    import.On<11, 0>([](const uint32_t *) { return Log("import.Center"), 0u; });
}

// ---- stand-ins for the callees with tests of their own ---------------------------------------------------------------

inline bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *parent, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                    bool screenSized)
{
    if (instance == nhood_ui::kLayoutScript && !gHoods->layoutLoads) {
        Log("no layout script");
        return false;
    }
    if (parent) Log("script for " + NameOf(U(parent)));
    // The layout script's window is not one of the cells'.
    const auto panel = instance == nhood_ui::kLayoutScript ? std::exchange(gHoods->makePanel, nullptr) : gHoods->makePanel;
    const bool loaded = StandLoadUIScript(instance, parent, proc, out, screenSized);
    gHoods->makePanel = panel;
    if (out && *out) {
        difftest::NotCounted quiet;
        reinterpret_cast<Obj *>(*out)->On<7, 1>([](const uint32_t *a) {
            Log("layout window " + X(a[0]));
            return U(&gHoods->main);
        });
    }
    return loaded;
}
inline bool __fastcall StandLoadLayout(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    Log("LoadLayout(" + NameOf(U(window)) + ")");
    for (const auto &property : gHoods->layoutProperties)
        CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}
inline cIGZCOM *__cdecl StandHoodCOM() { return gHoods->com.As<cIGZCOM>(); }
inline bool __cdecl StandHoodPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Log("folder of " + Quoted(U(name)) + "," + N(userData) + "," + N(mask));
    if (!gHoods->haveFolder) return false;
    out->Copy(cRZString("C:\\hoods\\N001\\"));
    return true;
}
inline bool __cdecl StandPathExists(const cIGZString &path)
{
    Log("exists " + Quoted(U(&path)));
    return gHoods->haveMovie;
}
inline uint32_t __cdecl StandHasOptions(uint32_t bits)
{
    return (gHoods->options & bits & ~0xffu) | static_cast<uint32_t>((gHoods->options & bits) == bits);
}
inline bool __cdecl StandPostWords(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    Log("post to " + NameOf(U(window)) + ": " + N(static_cast<int32_t>(id)) + "," + X(a) + "," + X(b) + "," + X(c));
    return true;
}
inline void __cdecl StandEndModal(const void *window, uint32_t result)
{
    Log("end modal " + NameOf(U(window)) + " with " + N(static_cast<int32_t>(result)));
}
inline int32_t __cdecl StandCounter(uint64_t *out)
{
    *out = gHoods->counter;
    return 1;
}
inline void __cdecl StandTsc(uint64_t *out) { *out = 0x9999999901234567u; }
inline int __cdecl StandRand() { return gHoods->random; }
inline void __cdecl StandSrand(unsigned) { Log("srand"); }
inline int64_t __cdecl StandTime(int64_t *) { return 0x5a5a5a5a; }
inline long __cdecl StandClock() { return 0x77; } // for the seed -1, which is seeded over

// CodePatches over functions vacdlg's Stands already stands in come after it, and go before.
struct HoodStands : Stands {
    shape::StandIn hoodCom{0x1ae18d, &GZCOM, &StandHoodCOM};
    shape::StandIn hoodScript{0xb41b50, &LoadUIScript, &StandLoadScript};
    shape::StandIn layout{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadLayout};
    shape::StandIn folder{0xc0b314, static_cast<bool(__cdecl *)(const cIGZString *, cIGZString *, bool, int32_t)>(
                                        &BuildNeighborhoodPath),
                          &StandHoodPath};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn options{0xb39490, &appinit::HasOptionBits, &StandHasOptions};
    shape::StandIn postWords{0xb6dfe0, &PostWindowMessageWords, &StandPostWords};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandEndModal};
    shape::StandIn counter{0x1c95c4, &cRZStopwatch::ReadPerformanceCounter, &StandCounter};
    shape::CodePatch tsc{0x1c9244, shape::CodeOf(&StandTsc)};
    shape::StandIn rand{0x83c90a, &std::rand, &StandRand};
    shape::StandIn srand{0x83c92b, &std::srand, &StandSrand};
    shape::CodePatch time{0x82fbf6, shape::CodeOf(&StandTime)};
    shape::CodePatch clock{0x83a46e, shape::CodeOf(&StandClock)};
    shape::CodePatch previewDialog{0x7cf1ac, shape::CodeOf(&StandDialogConstructor<kPreviewDialog>)};
    shape::CodePatch ourPreviewDialog{const_cast<uint8_t *>(&cTSWinProcNeighborhoodPreview_Constructor),
                                      shape::CodeOf(&StandDialogConstructor<kPreviewDialog>)};
    shape::CodePatch learnDialog{0x7d0560, shape::CodeOf(&StandDialogConstructor<kLearnDialog>)};
    shape::CodePatch ourLearnDialog{const_cast<uint8_t *>(&cTSWinProcNeighborhoodLearn_Constructor),
                                    shape::CodeOf(&StandDialogConstructor<kLearnDialog>)};
    shape::CodePatch importDialog{0x7d14be, shape::CodeOf(&StandDialogConstructor<kImportDialog>)};
    shape::CodePatch ourImportDialog{const_cast<uint8_t *>(&cTSWinProcNeighborhoodImport_Constructor),
                                     shape::CodeOf(&StandDialogConstructor<kImportDialog>)};
};

// ---- the scenarios' tools --------------------------------------------------------------------------------------------

template <class World_> struct Variant {
    std::string name;
    std::function<void(World_ &)> tweak;
};

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = static_cast<int32_t>(param1);
    message.param2 = static_cast<int32_t>(param2);
    message.param3 = static_cast<int32_t>(param3);
    return message;
}
// A narrow argument as the game may push it: only the low byte counts.
inline uint32_t Junk(bool value) { return 0xabcdef00u | (value ? 1u : 0u); }

inline void Expect(difftest::Context &ctx, uint32_t original, uint32_t ours, const std::string &what)
{
    ++ctx.cases;
    if (original != ours) ctx.Fail("%s: original %x, ours %x", what.c_str(), original, ours);
}

// A non-virtual member of the class on the subject's side: the original's at `rva`, or ours.
template <class T, class C, class R, class... A>
R Member(difftest::Context &ctx, Subject<T> &subject, uint32_t rva, R (C::*ours)(A...), std::type_identity_t<A>... args)
{
    if (subject.route == Route::kOriginal) return ctx.Original<R(__thiscall *)(void *, A...)>(rva)(subject.get(), args...);
    return (subject.get()->*ours)(args...);
}

// Runs `scenario(subject, world)` on the original's object and on ours, after `build(world)`, and compares the logs. The
// original's must hold `expected`, so a scenario that does nothing fails.
template <class T, class Place, class Build, class Scenario>
void CompareSides(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build,
                  Scenario scenario)
{
    std::vector<std::string> original;
    int64_t originalBlocks = 0;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        Place world(ctx);
        build(world);
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            {
                Subject<T> subject(ctx, route);
                scenario(subject, world);
            }
            blocks = counter.Blocks();
        }
        world.LogReferences();
        if (route == Route::kOriginal) {
            original = gLog;
            originalBlocks = blocks;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
            if (std::getenv("TS2_HOOD_LOG"))
                for (const std::string &line : original) std::printf("[%s] %s\n", what.c_str(), line.c_str());
        } else {
            ++ctx.cases;
            if (blocks != 0) ctx.Fail("%s: %d blocks left, %d of the original's", what.c_str(), static_cast<int>(blocks),
                                      static_cast<int>(originalBlocks));
            SameLogs(ctx, what, original, gLog);
        }
    }
}

// QueryInterface through every face: what is known, where it is, and that it is counted.
template <class T> void CheckInterfaces(difftest::Context &ctx, const std::string &name, std::vector<uint32_t> iids)
{
    iids.insert(iids.end(), {cIGZWinProc::kIid, 1u, 0x999u});
    CompareSides<T, HoodWorld>(ctx, name + " interfaces", "known 1", [](HoodWorld &) {}, [&](Subject<T> &subject, HoodWorld &) {
        for (const FaceTable &face : FactsOf<T>().faces) {
            for (uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = subject.template CallFace<bool>(face.offset, 0, iid, &out);
                Log("+" + N(static_cast<int32_t>(face.offset)) + " " + X(iid) + " known " + N(known) +
                    (known ? " at +" + N(static_cast<int32_t>(U(out) - U(subject.get()))) : " " + X(U(out))));
                Log("without out: " + N(subject.template CallFace<bool>(face.offset, 0, iid, static_cast<void **>(nullptr))));
            }
            Log("references " + N(static_cast<int32_t>(subject.template CallFace<uint32_t>(face.offset, 1))));
        }
    });
}

// The deleting destructor (slot 5): what it returns, that it frees the block for an odd flag only, and that it lets go of
// what `fill` gave the object.
template <class T>
void CheckDeleting(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill)
{
    const ClassFacts &facts = FactsOf<T>();
    for (uint32_t flags : {0u, 1u, 2u, 3u}) {
        std::vector<std::string> original;
        for (Route route : {Route::kOriginal, Route::kOurs}) {
            HoodWorld world(ctx);
            gLog.clear();
            difftest::AllocationCounter counter;
            auto *const memory = static_cast<uint8_t *>(::operator new(facts.size));
            std::memset(memory, 0, facts.size);
            if (route == Route::kOriginal) {
                ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(memory);
            } else {
                ::new (static_cast<void *>(memory)) T;
            }
            fill(*reinterpret_cast<T *>(memory), world);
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
            world.LogReferences();
            const int64_t blocks = counter.Blocks(); // before the message allocates
            Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left (" + RouteName(route) + ")");
            if (route == Route::kOriginal) original = gLog;
            else SameLogs(ctx, name + " deleting", original, gLog);
        }
    }
}

// Either side's constructor with either side's destructor, on an object `fill` gave references to: what is let go, and
// in which order. `state` logs the new object.
template <class T>
void CheckLifetime(difftest::Context &ctx, const std::string &name, const std::function<void(T &, World &)> &fill,
                   const std::function<void(const T &)> &state)
{
    const ClassFacts &facts = FactsOf<T>();
    std::vector<std::string> expected;
    for (int way = 0; way < 4; ++way) {
        HoodWorld world(ctx);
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
            object.T::~T();
        } else {
            ctx.Original<void(__thiscall *)(void *)>(facts.destructor)(memory);
        }
        gLogReleases = false;
        world.LogReferences();
        const int64_t blocks = counter.Blocks();
        Expect(ctx, 0, static_cast<uint32_t>(blocks), name + ": blocks left, way " + N(way));
        if (way == 0) expected = gLog;
        else SameLogs(ctx, name + " lifetime, way " + N(way), expected, gLog);
    }
}

// Gives a reference member an object of its own, named after it.
template <class I> void Fill(World &world, cRZAutoRefCount<I> &member, const char *name)
{
    member = world.Make<Obj>(name).template As<I>();
}

inline std::string Names(std::initializer_list<const void *> objects)
{
    std::string line = "has";
    for (const void *object : objects) line += " " + NameOf(U(object));
    return line;
}

} // namespace hoodfx
