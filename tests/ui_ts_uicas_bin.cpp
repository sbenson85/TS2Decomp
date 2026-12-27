// Differential tests for the panels of ready-made Sims (src/ui/cTSUICASComponentBin.h, cTSUICASComponentSimBin.h) and the
// functions they brought in:
//   - cTSUICASComponentBin (0x2c8 bytes) and cTSUICASComponentSimBin (0x3b8 bytes), with their factories
//   - the free helpers of the panels: a head's outfit, its picture's description, the tooltips and the testers' texts
//   - cTSUICASComponent::SetUpGrid, SetUpCatalog and GetEditedSkinTone, and the handlers of cTSUIWinHandler and cTSUITabGroup
//   - CASItem's copy constructor and assignment
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The Sim bin has no rows of its own but the factory's and
// QueryInterface's: its third route runs the original's slots over ours, which no object in the game does; it holds the
// layout together.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
//   - 0x5fc01a leaves mHasPicked (+0x2c1) as the memory had it; ours clears it. Nothing reads it before Open (0x5fc1dc)
//     clears it; the subjects are built in cleared memory.
//   - 0x5fc1af (Open), 0x5fce2d (UpdateToggles) and 0x5fc917 (GetSelectedKey) read through the null outfit of an item
//     without one (0x5fc396, 0x5fcea2, 0x5fc981); the CAS system hands out none. Not run.
//   - 0x5fc1af reads through a null grid (0x5fc202) and a null editor (0x5fc4ef); not run without them.
//   - 0x5fc1af reads through a null window when AddThumbnail makes none (0x5fc75f); not run.
//   - 0x74ddd5 reads through a null description when the director makes none (0x74df1a); not run.
//   - 0x758817 (SetUpGrid) reads through the grid's null window (0x758870), 0x75855e (SetUpCatalog) through the catalog's
//     (0x75868f); not run.
//   - 0x9ccc5b (AppendKey, at 0x9ccce4), 0xb60ed0 (DescribeFragment, at 0xb60f00) and 0x74e83d (GetFragmentTooltip, at
//     0x74e8f8) read through a null `out`; not run.
//   - 0x5fcabb (OnItemButton) calls SelectOutfit with null for an item without an outfit (0x5fcb1f), which does nothing; ours
//     does not call it, and the call is not compared.
//   - 0x5fcd6b (SelectItem) and 0x5fc880 (FindOutfit) compare with a null key (0x5fc8ae); not run.
#include "ui_ts_uicas_component_panel_fx.h"
#include "vt_pairs.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimFragment.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSUICASComponentBin.h"
#include "ui/cTSUICASComponentSimBin.h"
#include "ui/cTSWinProcCollectionsCatalog.h"

#include <cstring>
#include <iterator>
#include <random>

using namespace uipanelfx;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSUICAS::cITSUICASComponentBin;
using nTSUICAS::cTSUICASComponentBin;
using nTSUICAS::cTSUICASComponentSimBin;
using Bin = cTSUICASComponentBin;
using SimBin = cTSUICASComponentSimBin;
using BinSubject = TestSubject<Bin>;
using SimBinSubject = TestSubject<SimBin>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentBin+0", Bin::kOriginalVTable, &Bin::OwnVTable},
    {"cTSUICASComponentBin+248", Bin::kOriginalHandlerVTable, &Bin::OwnHandlerVTable},
    {"cTSUICASComponentBin+360", Bin::kOriginalComponentVTable, &Bin::OwnComponentVTable},
    {"cTSUICASComponentBin+364", Bin::kOriginalFilterVTable, &Bin::OwnFilterVTable},
    {"cTSUICASComponentBin+656", Bin::kOriginalBinVTable, &Bin::OwnBinVTable},
    {"cTSUICASComponentSimBin+0", SimBin::kOriginalVTable, &SimBin::OwnVTable},
    {"cTSUICASComponentSimBin+248", SimBin::kOriginalHandlerVTable, &SimBin::OwnHandlerVTable},
    {"cTSUICASComponentSimBin+360", SimBin::kOriginalComponentVTable, &SimBin::OwnComponentVTable},
    {"cTSUICASComponentSimBin+364", SimBin::kOriginalFilterVTable, &SimBin::OwnFilterVTable},
    {"cTSUICASComponentSimBin+656", SimBin::kOriginalBinVTable, &SimBin::OwnBinVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kBinFace = 0x290;
constexpr uint32_t kOutfitType = 0xac598eac, kOutfitIid = 0xac598ea8, kContextClass = 0x4c7eada6, kContextIid = 0x4c7eadaa;

// ---- what the panels show --------------------------------------------------------------------------------------------

// An outfit that logs what is done to it.
struct BinOutfit : Outfit {
    uint32_t product = 0;

    BinOutfit(const std::string &label, const Key &itsKey)
    {
        name = label;
        key = itsKey;
        category = 1;
        faces[kOutfitIid] = this;
        On<4, 1>([this](const uint32_t *a) { return Note("SetKey(" + KeyText(a[0]) + ")"), true; });
        On<5, 0>([this](const uint32_t *) { return key.type; });
        On<6, 0>([this](const uint32_t *) { return key.group; });
        On<7, 0>([this](const uint32_t *) { return key.instance; });
        On<16, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; }); // only ax is the answer
        On<68, 1>([this](const uint32_t *a) { return Note("SetValidParts(" + X(a[0]) + ")"); });
        On<69, 1>([this](const uint32_t *a) {
            Note("SetActiveCategory(" + X(a[0]) + ")");
            return category = a[0], 0u;
        });
        On<70, 3>([this](const uint32_t *a) {
            return Note("AddPartKey(" + X(a[0]) + "," + X(a[1]) + "," + KeyText(a[2]) + ")");
        });
        On<72, 3>([this](const uint32_t *a) {
            std::string list = a[2] ? "" : " null";
            if (a[2])
                for (const Key &key : *reinterpret_cast<const nTSCASCore::ResourceKeyVector *>(a[2])) list += " " + KeyText(key);
            return Note("AddPartKeys(" + X(a[0]) + "," + X(a[1]) + "," + list + ")");
        });
        On<81, 1>([this](const uint32_t *a) { return Note("ClearCategory(" + X(a[0]) + ")"); });
        On<82, 2>([this](const uint32_t *a) { return Note("ClearPartKeys(" + X(a[0]) + "," + X(a[1]) + ")"); });
        On<95, 1>([this](const uint32_t *a) {
            Note("MergeFrom(" + NameOf(a[0]) + ")");
            const auto &source = *reinterpret_cast<const BinOutfit *>(a[0]);
            difftest::NotCounted quiet;
            category = source.category;
            partKeys = source.partKeys;
            return true;
        });
        On<96, 0>([this](const uint32_t *) { return Note("SelectSkinToneParts"); });
        On<109, 1>([this](const uint32_t *a) { return Note("SetContentGroup(" + X(a[0]) + ")"); });
        On<111, 2>([this](const uint32_t *a) { return Note("SetPartFlags(" + X(a[0]) + "," + B(a[1]) + ")"); });
    }
    uint32_t Note(const std::string &what)
    {
        Log(name + "." + what);
        return 0;
    }
    nTSCASCore::cITSSimOutfitData *get() { return As<nTSCASCore::cITSSimOutfitData>(); }
};

// The description of a picture, with what it is told.
struct LoggedContext : Obj {
    explicit LoggedContext(const std::string &label) : Obj(label)
    {
        faces[kContextIid] = this;
        On<4, 1>([this](const uint32_t *a) { return Note("SetFraming(" + N(a[0]) + ")"); });
        On<6, 1>([this](const uint32_t *a) { return Note("SetSubject(" + N(a[0]) + ")"); });
        On<18, 1>([this](const uint32_t *a) { return Note("SetOutfit(" + NameOf(a[0]) + ")"); });
        On<20, 1>([this](const uint32_t *a) { return Note("SetFragment(" + NameOf(a[0]) + ")"); });
        On<34, 2>([this](const uint32_t *a) { return Note("SetThumbnailId(" + X(a[0]) + "," + X(a[1]) + ")"); });
        On<36, 1>([this](const uint32_t *a) { return Note("SetCacheKey(" + KeyText(a[0]) + ")"); });
        On<38, 2>([this](const uint32_t *a) { return Note("SetDefaultParts(" + N(a[0]) + "," + N(a[1]) + ")"); });
        On<39, 1>([this](const uint32_t *a) { return Note("SetKeepBody(" + B(a[0]) + ")"); });
    }
    uint32_t Note(const std::string &what)
    {
        Log(name + "." + what);
        return 0;
    }
};

struct StringSet : Obj {
    bool has = true;
    explicit StringSet(const std::string &label) : Obj(label)
    {
        faces[cITSStringSet::kIid] = this;
        On<7, 3>([this](const uint32_t *a) {
            Log(name + ".GetStringInto(" + X(a[1]) + "," + N(static_cast<int32_t>(a[2])) + ")");
            if (has) reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("text " + N(static_cast<int32_t>(a[1]))));
            return has;
        });
    }
};

struct BinInfo : Obj {
    Key key = MakeKey(0x1c0532fa, 0xb2, 0xb3, 0xb4), strings = MakeKey(0x53545223, 0xd2, 0xd3, 0xd4);
    uint32_t typeMask = 0x1, product = 7, index = 3;
    int32_t sortIndex = -5;
    explicit BinInfo(const std::string &label) : Obj(label)
    {
        faces[nTSCASCore::cITSBinInfo::kInterfaceId] = this;
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        Get<12>(typeMask);
        On<16, 0>([this](const uint32_t *) { return U(&strings); });
        On<20, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; });
        Get<22>(sortIndex);
        On<29, 0>([this](const uint32_t *) { return 0x5a5a0000u | index; });
    }
    nTSCASCore::cITSBinInfo *get() { return As<nTSCASCore::cITSBinInfo>(); }
};

struct Fragment : Obj {
    Key key = MakeKey(0x0c560f39, 0xf2, 0xf3, 0xf4), strings = MakeKey(0x53545223, 0xe2, 0xe3, 0xe4),
        bin = MakeKey(0xac4f8687, 0xb2, 0xb3, 0xb4), object = MakeKey(0xac598eac, 0xa2, 0xa3, 0xa4);
    uint32_t product = 4, index = 9;
    int32_t sortIndex = 12;
    explicit Fragment(const std::string &label) : Obj(label)
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        On<15, 0>([this](const uint32_t *) { return U(&strings); });
        On<17, 0>([this](const uint32_t *) { return 0x5a5a0000u | index; });
        On<19, 0>([this](const uint32_t *) { return U(&bin); });
        On<21, 0>([this](const uint32_t *) { return U(&object); });
        Get<25>(sortIndex);
        On<27, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; });
    }
    nTSCASCore::cITSSimFragment *get() { return As<nTSCASCore::cITSSimFragment>(); }
};

struct Grid : Control {
    wingrid::CellStyle style;
    Grid() : Control("grid", Bin::kGridWindow, kIidGrid)
    {
        Extend(window);
        style.mTextColor = 0x11223344;
        style.mBackColor = 0x55667788;
        style.mSelectedBackColor = 0x99aabbcc;
        style.mSelectedTextColor = 0x12345678;
        style.mWrap = 1;
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<71, 3>([this](const uint32_t *a) { return Note("SetColumnWidth", a, 3); });
        On<73, 3>([this](const uint32_t *a) { return Note("SetRowHeight", a, 3); });
        On<90, 3>([this](const uint32_t *a) {
            Note("GetCellStyle", a, 2);
            std::memcpy(reinterpret_cast<void *>(a[2]), &style, sizeof style);
            return true;
        });
        On<91, 3>([this](const uint32_t *a) {
            Note("SetCellStyle", a, 2);
            uint32_t words[sizeof(wingrid::CellStyle) / 4];
            std::memcpy(words, reinterpret_cast<const void *>(a[2]), sizeof words);
            std::string text = "  style";
            for (uint32_t word : words) text += " " + X(word);
            Log(text);
            return true;
        });
        On<104, 0>([this](const uint32_t *) { return Log(name + ".ClearAllCells"), true; });
        On<122, 6>([this](const uint32_t *a) {
            Log(name + ".SetCellWindow(" + N(a[0]) + "," + N(a[1]) + "," + NameOf(a[2]) + "," + B(a[3]) + "," + B(a[4]) + "," +
                N(a[5]) + ")");
            return true;
        });
    }
    bool Note(const char *what, const uint32_t *a, int count)
    {
        std::string line = name + "." + what + "(";
        for (int i = 0; i < count; ++i) line += (i ? "," : "") + N(static_cast<int32_t>(a[i]));
        return Log(line + ")"), true;
    }
    cIGZWinGrid *get() { return As<cIGZWinGrid>(); }
};

// A window of a new thumbnail: SetUserDataOfTree goes through it and its children.
struct ThumbnailWindow : Win {
    ThumbnailWindow(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        On<37, 3>([this](const uint32_t *a) {
            using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
            Log(name + ".VisitChildren(" + X(a[0]) + ")");
            for (Obj *child : children) reinterpret_cast<Visitor>(a[1])(this, child->win->id, child->win, a[2]);
            return true;
        });
        On<99, 1>([this](const uint32_t *a) { return Log(name + ".SetUserData(" + (a[0] == panel ? "the panel" : X(a[0])) + ")"), 0u; });
    }
    static inline uint32_t panel = 0;
};

// The COM director: outfits and descriptions of pictures, or nothing.
bool gMakesObjects = true;
int gFailedMakes = 0; // that many of the next ones are not made
cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]));
        Obj *made = nullptr;
        if (gFailedMakes > 0) return --gFailedMakes, Put(a[2], nullptr), false;
        if (gMakesObjects && a[0] == kOutfitType)
            made = &gWorld->Make<BinOutfit>("head", MakeKey(kOutfitType, 0x71, 0x72, 0x73));
        if (gMakesObjects && a[0] == kContextClass) made = &gWorld->Make<LoggedContext>("context");
        if (!made) return Put(a[2], nullptr), false;
        return made->Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}

// ---- the panel in its world ------------------------------------------------------------------------------------------

// The world of a bin: its grid, Sims and director. Made on every route, before the subject does anything.
struct BinWorld {
    PanelWorld &world;
    Grid grid;
    ThumbnailWindow thumbnailChild{"thumbnailChild", 0x31}, acceptButton{"accept", Bin::kAcceptButton};
    std::vector<std::unique_ptr<BinOutfit>> outfits;
    std::vector<std::unique_ptr<Fragment>> fragments;
    std::vector<std::unique_ptr<TabButton>> buttons; // the thumbnails in the grid: a button in a frame, both with the item's id
    std::vector<std::unique_ptr<Frame>> frames;
    std::vector<std::unique_ptr<TabButton>> tabs; // held by the panel's tab groups until it is shut down
    BinInfo ownBin{"ownBin"}, collectionBin{"collectionBin"};
    StringSet strings{"strings"};
    Key skinTone = MakeKey(0x51, 0x52, 0x53, 0x54);
    int32_t thumbnailCount = 0;

    explicit BinWorld(PanelWorld &itsWorld) : world(itsWorld)
    {
        world.root.children = {&grid};
        world.editor.On<5, 1>([](const uint32_t *a) { return Log("editor.MergeOutfit(" + NameOf(a[0]) + ")"), 0u; });
        world.editor.On<8, 2>([](const uint32_t *a) { return Log("editor.Slot8(" + N(a[0]) + "," + N(a[1]) + ")"), 0u; });
        world.editor.On<14, 2>([](const uint32_t *a) { return Log("editor.QueueEvent(" + X(a[0]) + "," + N(a[1]) + ")"), true; });
        world.editor.On<15, 1>([](const uint32_t *a) { return Log("editor.RecordUndoStep(" + X(a[0]) + ")"), true; });
        world.editor.On<16, 3>([](const uint32_t *a) {
            return Log("editor.Undo(" + N(a[0]) + "," + N(a[1]) + "," + X(a[2]) + ")"), true;
        });
        world.editor.On<23, 1>([](const uint32_t *a) { return Log("editor.SetAgeCode(" + N(static_cast<int32_t>(a[0])) + ")"), 0u; });
        world.editor.On<25, 1>([](const uint32_t *a) { return Log("editor.SetGenderCode(" + N(a[0]) + ")"), 0u; });
        world.editor.On<36, 0>([this](const uint32_t *) { return U(&skinTone); });
        world.casSystem.On<25, 8>([this](const uint32_t *a) {
            Log("FilterFragments(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + "," +
                (a[5] ? KeyText(a[5]) : "null") + "," + (a[6] ? KeyText(a[6]) : "null") + "," + X(a[7]) + ")");
            for (size_t i = 0; i < outfits.size(); ++i) {
                CASItem item;
                item.refs[CASItem::kRefFragment].Assign(fragments[i]->As<cIGZUnknown>());
                item.refs[CASItem::kRefOutfit].Assign(outfits[i]->As<cIGZUnknown>());
                item.flag = i % 2 != 0;
                reinterpret_cast<CASItemVector *>(a[1])->push_back(item);
            }
            return true;
        });
        world.casSystem.On<24, 3>([](const uint32_t *a) { return Log("LoadResource(" + KeyText(a[0]) + ")"), Put(a[2], nullptr), false; });
        world.findResource = [this](const Key &key) -> Obj * { return key.type == 0x53545223 ? &strings : nullptr; };
    }
    void AddSim(const Key &key, uint32_t product = 0)
    {
        difftest::NotCounted quiet;
        const std::string label = "sim" + N(static_cast<int32_t>(outfits.size()));
        outfits.push_back(std::make_unique<BinOutfit>(label, key));
        outfits.back()->product = product;
        fragments.push_back(std::make_unique<Fragment>(label + ".fragment"));
    }
    CASItem Item(size_t i)
    {
        CASItem item;
        item.refs[CASItem::kRefFragment].Assign(fragments[i]->As<cIGZUnknown>());
        item.refs[CASItem::kRefOutfit].Assign(outfits[i]->As<cIGZUnknown>());
        item.flag = false;
        return item;
    }
    TabButton &AddTab(const std::string &label, uint32_t id)
    {
        difftest::NotCounted quiet;
        tabs.push_back(std::make_unique<TabButton>(label, id));
        world.root.children.push_back(tabs.back().get());
        return *tabs.back();
    }
    // A button in the grid for the item `id`.
    void AddButton(uint32_t id, bool isOn)
    {
        difftest::NotCounted quiet;
        buttons.push_back(std::make_unique<TabButton>("button " + X(id), id));
        buttons.back()->isOn = isOn;
        frames.push_back(std::make_unique<Frame>("frame " + X(id), id));
        frames.back()->window.children = {buttons.back().get()};
        grid.window.children.push_back(frames.back().get());
    }
    void CheckReferences()
    {
        const auto check = [](const Obj &object) {
            if (object.refs != 0) Log(object.name + " still has " + N(object.refs));
        };
        for (const auto &outfit : outfits) check(*outfit);
        for (const auto &fragment : fragments) check(*fragment);
        for (const auto *list : {&buttons, &tabs})
            for (const auto &button : *list) check(*button), check(button->window);
        for (const auto &frame : frames) check(*frame), check(frame->window);
        for (const Obj *object : {static_cast<const Obj *>(&grid), static_cast<const Obj *>(&grid.window),
                                  static_cast<const Obj *>(&ownBin), static_cast<const Obj *>(&collectionBin),
                                  static_cast<const Obj *>(&strings)})
            check(*object);
    }
};

template <class T> void SetProperty(T &panel, const char *name, const std::string &value)
{
    CallSlot<void>(&panel->mProperties, 1, name, value.c_str());
}

// The panel in the editor, with its grid; what AddThumbnail makes is a window with a child.
template <class Subject> void PlaceBin(Subject &panel, BinWorld &bin, Setup setup = {})
{
    PanelWorld &world = bin.world;
    if (setup.editor) panel->mSimEditor = world.editor.As<cITSUISimEditor>();
    panel->mCASSystem = world.casSystem.As<nTSCASCore::cITSCASSystem>();
    if (setup.catalog) panel->mCatalog.Assign(world.catalog.As<cITSWinProcCollectionsCatalog>());
    panel->mIsActive = setup.active;
    panel->mFlags = setup.visible ? panel->mFlags | 1 : panel->mFlags & ~1u;
    panel->mID = 0x4242;
    panel->mGrid.Assign(bin.grid.get());
    ThumbnailWindow::panel = U(panel.get());
    panel.template On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
    panel.template On<0, 182, 11>([&bin](const uint32_t *a) {
        Log(std::string("AddThumbnail(") + Text(a[0]) + "," + X(a[1]) + "," + B(a[2]) + "," + B(a[3]) + "," + X(a[4]) + "," +
            NameOf(a[6]) + ",'" + Text(a[7]) + "'," + X(a[8] & 0xffff) + "," + (a[9] ? "image" : "null") + "," + B(a[10]) + ")");
        auto &window = bin.world.Make<ThumbnailWindow>("thumbnail" + N(bin.thumbnailCount), a[1]);
        window.width = 40 + bin.thumbnailCount;
        window.height = 60 + bin.thumbnailCount++;
        difftest::NotCounted quiet;
        window.children = {&bin.thumbnailChild};
        ++window.refs;
        Put(a[5], &window);
        return 0u;
    });
}

void LogBin(Bin &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    std::map<uint32_t, std::string> items;
    for (const auto &item : panel.mItems) {
        std::string refs;
        for (const auto &ref : item.second.refs) refs += " " + NameOf(U(ref.Get()));
        items[item.first] = refs + (item.second.flag ? " flag" : "");
    }
    for (const auto &item : items) Log("  item " + X(item.first) + item.second);
    Log("  grid " + NameOf(U(panel.mGrid.Get())) + ", selected " + NameOf(U(panel.mSelectedOutfit.Get())) + ", bin " +
        NameOf(U(panel.mBin.Get())) + ", whole " + N(panel.mShowsWholeSims) + ", picked " + N(panel.mHasPicked) + ", prefers " +
        N(panel.mPrefersCollection) + ", type " + X(panel.mBinType));
}

struct BinStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    BinStands() { StandCOM(); } // made here, so that no run counts it
};

// Compare for a bin: `scenario(panel, bin)` in a BinWorld, whose references are counted once the panel is gone.
template <class T, class Scenario>
void CompareBin(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const BinStands stands;
    gMakesObjects = true;
    std::unique_ptr<BinWorld> bin;
    Compare<T>(ctx, what, expected, [&](TestSubject<T> &panel, PanelWorld &world) {
        {
            difftest::NotCounted notCounted;
            bin = std::make_unique<BinWorld>(world);
        }
        scenario(panel, *bin);
        // The panel lets go of everything here, while the bin's objects are there.
        if constexpr (std::is_base_of_v<Bin, T>) {
            panel.template Run<bool>(0x5fcdd3, reinterpret_cast<uint8_t *>(panel.get()) + kFace);
            panel->mBin.Assign(nullptr);
        } else {
            panel.template Run<bool>(0x75935c, reinterpret_cast<uint8_t *>(panel.get()) + kFace);
        }
        // The tab groups hold the panel's window and their buttons until they are shut down.
        panel.template Run<void>(0x745f39, &panel->mTabs);
        if constexpr (std::is_same_v<T, SimBin>)
            for (cTSUITabGroup *group : {&panel->mGenderTabs, &panel->mAgeTabs}) panel.template Run<void>(0x745f39, group);
        panel->mSimEditor = nullptr;
        bin->CheckReferences();
        difftest::NotCounted notCounted;
        world.root.children.clear();
        world.findResource = nullptr;
        bin.reset();
    });
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<Bin>()
{
    static const PanelClass facts{0x5fc01a,
                                  0x5fc0c6,
                                  {{0, Bin::kOriginalVTable, &Bin::OwnVTable, 187},
                                   {0xf8, Bin::kOriginalHandlerVTable, &Bin::OwnHandlerVTable, 5},
                                   {0x168, Bin::kOriginalComponentVTable, &Bin::OwnComponentVTable, 22},
                                   {0x16c, Bin::kOriginalFilterVTable, &Bin::OwnFilterVTable, 4},
                                   {0x290, Bin::kOriginalBinVTable, &Bin::OwnBinVTable, 6}}};
    return facts;
}
} // namespace uipanelfx

// ---- the bin: lifetime -----------------------------------------------------------------------------------------------

// The factories: the object is on its component face, of the game's size, and ends through its deleting destructor.
template <class T> void CheckFactory(difftest::Context &ctx, uint32_t factory)
{
    const PanelStands stands;
    const PanelClass &facts = PanelFacts<T>();
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        PanelWorld world(ctx);
        gLog.clear();
        difftest::AllocationCounter counter;
        using Fn = uint8_t *(__cdecl *)();
        const Fn create = route == Route::kOriginal ? ctx.Original<Fn>(factory)
                                                    : reinterpret_cast<Fn>(hookedtable::HookAt(factory)->replacement);
        uint8_t *const face = create();
        auto *const panel = reinterpret_cast<T *>(face - kFace);
        panel->mHasPicked = false; // 0x5fc01a leaves it
        LogBin(*panel);
        Log("references " + N(static_cast<int32_t>(panel->mRefCount)));
        for (const PanelFace &part : facts.faces) {
            uint32_t table;
            std::memcpy(&table, face - kFace + part.offset, sizeof table);
            const void *const expected = route == Route::kOriginal ? GameAddress<void>(part.rva) : part.ours();
            if (table != U(expected)) Log("another table at " + X(part.offset));
        }
        CallSlot<uint32_t>(face, 1);
        CallSlot<uint32_t>(face, 2); // the last reference: Teardown and the deleting destructor
        world.LogReferences();
        ++ctx.cases;
        if (counter.Blocks() != 0) ctx.Fail("%s: %d blocks left", RouteName(route), static_cast<int>(counter.Blocks()));
        if (route == Route::kOriginal) original = gLog;
        else SameLogs(ctx, "factory", original, gLog);
    }
}
DIFF_TEST(cTSUICASComponentBin_Create, 0x5fc8ce) { CheckFactory<Bin>(ctx, 0x5fc8ce); }

DIFF_TEST(cTSUICASComponentBin_Constructor, 0x5fc01a)
{
    Compare<Bin>(ctx, "constructor", "whole 1, picked 0", [](BinSubject &panel, PanelWorld &) {
        LogBin(*panel.get());
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        Log("component +" + X(static_cast<uint32_t>(panel.CallFace<uint8_t *>(kBinFace, 5) - start)));
        for (uint32_t riid : {cITSUICASComponentBin::kIid, nTSUICAS::cITSUICASComponent::kIid, cITSUIWinHandler::kIid, 0x1234u})
            for (uint32_t face : {0u, 0xf8u, kFace, 0x16cu, kBinFace}) {
                uint8_t *out = nullptr;
                const bool found = panel.CallFace<bool>(face, 0, riid, &out);
                Log(X(riid) + " from +" + X(face) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0));
                if (found) panel.CallFace<uint32_t>(face, 2);
                Log("counted " + N(static_cast<int32_t>(panel.CallFace<uint32_t>(face, 1))) + "," +
                    N(static_cast<int32_t>(panel.CallFace<uint32_t>(face, 2))));
            }
        Log("chooses " + N(panel.Call<bool>(186)));
    });
}
DIFF_TEST(cTSUICASComponentBin_Destructor, 0x5fc0c6)
{
    CompareBin<Bin>(ctx, "destructor", "sim0 released", [](BinSubject &panel, BinWorld &bin) {
        bin.AddSim(MakeKey(1, 2, 3, 4));
        bin.AddSim(MakeKey(1, 2, 4, 4));
        PlaceBin(panel, bin);
        panel->mItems[Bin::kFirstItemId] = bin.Item(0);
        panel->mSelectedOutfit.Assign(bin.outfits[1]->get());
        panel->mBin.Assign(bin.ownBin.get());
        gLogReleases = true;
        panel.Fn<void>(0x5fc0c6);
        gLogReleases = false;
        panel.Rebuild(); // for the subject's own end
    });
}
DIFF_TEST(cTSUICASComponentBin_DeletingDestructor, 0x5fc18d)
{
    for (uint32_t flags : {0u, 1u, 2u, 3u})
        Compare<Bin>(ctx, "deleting destructor " + N(flags), flags & 1 ? "freed 1" : "freed 0",
                     [&](BinSubject &panel, PanelWorld &) {
                         bool freed = false;
                         // The heads of an empty object's lists and maps go with the copy; the subject gets new ones.
                         Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(Bin), 170, flags, freed)));
                         Log("freed " + N(freed));
                         panel.Rebuild();
                     });
}

DIFF_TEST(cTSUICASComponentBin_Init, 0x5fcb47)
{
    for (int i = 0; i < 4; ++i)
        CompareBin<Bin>(ctx, "init " + N(i), i & 1 ? "grid.SetCellStyle(-1,-1)" : "init 1", [&](BinSubject &panel, BinWorld &bin) {
            PanelWorld &world = bin.world;
            auto window = Quiet<ThumbnailWindow>("catalogWindow", Component::kCatalogWindow);
            Win *const raw = window.get();
            {
                difftest::NotCounted quiet;
                window->gen.On<7, 1>([](const uint32_t *) { return Log("catalogWindow.SetWinProc"), true; });
                window->gen.On<3, 0>([raw](const uint32_t *) { return U(raw); });
                window->On<99, 1>([](const uint32_t *a) { return Log("catalogWindow.SetHandler " + N(a[0] != 0)), 0u; });
                world.root.children.clear();
                if (i & 1) world.root.children.push_back(&bin.grid);
                if (i & 2) world.root.children.push_back(raw);
            }
            panel.On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
            panel->mID = 0x4242;
            Log("init " + N(panel.CallFace<bool>(kFace, 3, &world.editor)));
            LogBin(*panel.get());
            if (panel->mCatalog) {
                Log("catalog lists " + X(panel->mCatalog->GetTypeMask()));
                panel->mCatalog.Assign(nullptr);
            }
            // Each button runs its handler.
            panel.On<0, 184, 1>([](const uint32_t *a) { return Log("Accept(" + X(a[0]) + ")"), 0u; });
            panel.On<0, 185, 1>([](const uint32_t *a) { return Log("Cancel(" + X(a[0]) + ")"), 0u; });
            panel.On<0, 175, 0>([](const uint32_t *) { return Log("RefreshItems"), 0u; });
            SetProperty(panel, "kCASBinGridNumPerPage", "2");
            panel->mItemCount = 9;
            for (uint32_t button : {Bin::kNextPageButton, Bin::kPreviousPageButton, Bin::kAcceptButton, Bin::kCancelButton}) {
                Log("button " + X(button) + ": " + N(panel.Fn<bool>(0x755c58, button)));
                LogPanel(*panel.get());
            }
            QuietReset(window);
        });
}

DIFF_TEST(cTSUICASComponentBin_Shutdown, 0x5fcdd3)
{
    CompareBin<Bin>(ctx, "shutdown", "sim0.fragment released", [](BinSubject &panel, BinWorld &bin) {
        bin.AddSim(MakeKey(1, 2, 3, 4));
        bin.AddSim(MakeKey(1, 2, 4, 4));
        PlaceBin(panel, bin);
        panel->mItems[Bin::kFirstItemId] = bin.Item(0);
        panel->mSelectedOutfit.Assign(bin.outfits[1]->get());
        panel->mBin.Assign(bin.ownBin.get());
        gLogReleases = true;
        Log("shut down " + N(panel.CallFace<bool>(kFace, 4)));
        gLogReleases = false;
        LogBin(*panel.get());
    });
}

// ---- the bin: open and close -----------------------------------------------------------------------------------------

// What a run of Open is given, from a seed: every combination of what it asks is likely in some run.
struct OpenCase {
    std::mt19937 rng;
    bool wasActive, itemsChanged, whole, hasBin, hasCatalog, prefers, hasCollection, showsHidden, visible, choosesBin;
    uint32_t collectionCount, tab, flags, binType, keepsBody, script, simCount, selected, columns;
    explicit OpenCase(uint32_t seed) : rng(seed * 7919u + 17u)
    {
        const auto coin = [this] { return rng() % 2 != 0; };
        wasActive = coin(), itemsChanged = coin(), whole = coin(), hasBin = coin(), hasCatalog = rng() % 3 != 0;
        prefers = coin(), hasCollection = coin(), showsHidden = coin(), visible = coin(), choosesBin = coin();
        collectionCount = rng() % 3, tab = coin() ? Component::kAllItemsTab : Component::kCollectionTab, flags = rng() % 4;
        constexpr uint32_t kTypes[] = {1, 0x200, 0x2000, 0x4000};
        binType = kTypes[rng() % 4], keepsBody = rng() % 3, script = rng() % 3 ? 0 : 0xabc123;
        simCount = rng() % 7, selected = rng() % 4, columns = 1 + rng() % 3;
    }
    Key NextKey(uint32_t lotGroup)
    {
        constexpr uint32_t kLotOutfitResource = 0xb0858c5f;
        Key key = MakeKey(kOutfitType, 0x100 + rng() % 9, rng(), rng() % 5);
        if (rng() % 3 == 0) key.group = 0xd1eb1ec7;
        if (rng() % 3 == 0) key.group = lotGroup, key.resource = kLotOutfitResource;
        return key;
    }
};
template <class T> void SetUpOpen(TestSubject<T> &panel, BinWorld &bin, OpenCase &given)
{
    PanelWorld &world = bin.world;
    {
        difftest::NotCounted quiet;
        for (uint32_t i = 0; i < given.simCount; ++i) {
            bin.AddSim(given.NextKey(world.lotGroup), given.rng() % 2 ? 0 : given.rng() & 0xffff);
            bin.outfits.back()->validParts = given.rng() & 0x3f;
            bin.outfits.back()->species = given.rng() % 3 ? 1 : 1u << given.rng() % 4;
        }
        for (uint32_t i = 0; i < 4; ++i)
            if (given.rng() % 4) bin.AddButton(Bin::kFirstItemId + i, given.rng() % 2 != 0);
        if (given.rng() % 2) world.root.children.push_back(&bin.acceptButton);
        world.partKind = given.rng() % 6, world.partSubKind = given.rng() % 2, world.ageIndex = given.rng() % 7;
    }
    PlaceBin(panel, bin, {true, given.hasCatalog, given.wasActive, given.visible});
    SetProperty(panel, "kCASBinGridNumPerPage", "3");
    SetProperty(panel, "kCASBinGridNumColumns", N(static_cast<int32_t>(given.columns)));
    if (given.script) SetProperty(panel, "kCASBinThumbnailScriptId", X(given.script));
    if (given.keepsBody) SetProperty(panel, "kCASThumbnailSaveAndRestoreBPS", given.keepsBody == 1 ? "true" : "false");
    panel->mItemsChanged = given.itemsChanged;
    panel->mShowsWholeSims = given.whole;
    panel->mPrefersCollection = given.prefers;
    panel->mPanelFlags = given.flags;
    panel->mBinType = given.binType;
    panel->mHasPicked = true;
    panel->mTabs.mSelected = given.tab;
    if (given.hasBin) panel->mBin.Assign(bin.ownBin.get());
    world.collectionCount = given.collectionCount;
    world.selectedCollection = given.hasCollection ? &bin.collectionBin : nullptr;
    world.showsHidden = given.showsHidden;
    bin.collectionBin.typeMask = 0x100;
    if (given.selected < given.simCount) panel->mSelectedOutfit.Assign(bin.outfits[given.selected]->get());
    // What a page shown before holds: fewer items than names, as when a head could not be made.
    for (uint32_t i = 0; i < given.simCount && i < 3; ++i) {
        panel->mPageNames.push_back(cRZString("old" + N(static_cast<int32_t>(i))));
        if (i != 1) panel->mItems[Bin::kFirstItemId + i] = bin.Item(i);
    }
    panel.template On<0, 186, 0>([&panel, &bin, &given](const uint32_t *) {
        Log("ChooseBin");
        if (given.choosesBin) panel->mBin.Assign(bin.ownBin.get());
        return Al(given.choosesBin);
    });
}

DIFF_TEST(cTSUICASComponentBin_Open, 0x5fc1af)
{
    // What some of the runs must have come to.
    static constexpr const char *kEvents[] = {"ChooseBin", "FilterFragments(null", "FilterFragments(ownBin", "FilterFragments(collectionBin",
        "head.MergeFrom", "context.SetCacheKey", "context.SetThumbnailId", "context.SetDefaultParts", "context.SetKeepBody",
        "strings.GetStringInto", ".SetOn", ".SetOff", "editor.QueueEvent"};
    uint64_t counts[std::size(kEvents)] = {};
    for (uint32_t seed : fuzz::Seeds(220)) {
        CompareBin<Bin>(ctx, "open " + N(static_cast<int32_t>(seed)), "grid.ClearAllCells", [&](BinSubject &panel, BinWorld &bin) {
            OpenCase given(seed);
            SetUpOpen(panel, bin, given);
            Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
            LogBin(*panel.get());
        });
        for (size_t i = 0; i < std::size(kEvents); ++i)
            for (const std::string &line : gLog) counts[i] += line.find(kEvents[i]) != std::string::npos;
    }
    for (size_t i = 0; i < std::size(kEvents); ++i) fuzz::RequireOccurred(ctx, kEvents[i], counts[i], 5);
}
// Heads that cannot be made keep their places: the next item's id is not theirs.
DIFF_TEST(cTSUICASComponentBin_OpenWithoutHeads, 0x5fc1af)
{
    CompareBin<Bin>(ctx, "without heads", "AddThumbnail(1-3-3,0x20000001", [&](BinSubject &panel, BinWorld &bin) {
        for (uint32_t i = 0; i < 3; ++i) bin.AddSim(MakeKey(1, 2 + i, 3, 4));
        PlaceBin(panel, bin, {true, false, false});
        SetProperty(panel, "kCASBinGridNumPerPage", "3");
        SetProperty(panel, "kCASBinGridNumColumns", "2");
        panel->mShowsWholeSims = false;
        gFailedMakes = 1;
        panel.CallFace<bool>(kFace, 6);
        LogBin(*panel.get());
    });
}
DIFF_TEST(cTSUICASComponentBin_Close, 0x5fc857)
{
    for (int i = 0; i < 4; ++i)
        CompareBin<Bin>(ctx, "close " + N(i), i == 1 ? "editor.QueueEvent(0x9,0)" : "closed 1", [&](BinSubject &panel, BinWorld &bin) {
            PlaceBin(panel, bin, {true, true, (i & 1) != 0});
            panel->mShowsWholeSims = (i & 2) != 0;
            Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
            LogBin(*panel.get());
        });
}
DIFF_TEST(cTSUICASComponentBin_RefreshItems, 0x5ec867)
{
    // Folded over the panels of nTSUICAS only: it opens the panel again.
    CompareBin<Bin>(ctx, "refresh items", "Open", [](BinSubject &panel, BinWorld &) {
        panel.On<0x168, 6, 0>([](const uint32_t *) { return Log("Open"), Al(true); });
        panel.CallFace<void>(0, 175);
    });
}
DIFF_TEST(cTSUICASComponentBin_NotifyPanels, 0x5fcf79)
{
    for (bool whole : {false, true})
        for (uint32_t event : {0u, 1u, 2u, 4u, 6u, 8u, 0x10u, 0x16u, 0x20u, 0xffffffe9u, 0xffffffffu})
            CompareBin<Bin>(ctx, "notify " + X(event) + N(whole), "Open: changed", [&](BinSubject &panel, BinWorld &bin) {
                PlaceBin(panel, bin);
                panel->mShowsWholeSims = whole;
                panel.On<0x168, 6, 0>([&panel](const uint32_t *) { return Log("Open: changed " + N(panel->mItemsChanged)), Al(true); });
                panel.CallFace<void>(kFace, 8, event);
                LogBin(*panel.get());
            });
}
DIFF_TEST(cTSUICASComponentBin_SetShowsWholeSims, 0x5fcd54)
{
    for (bool whole : {false, true})
        CompareBin<Bin>(ctx, "whole", "whole " + N(whole), [&](BinSubject &panel, BinWorld &bin) {
            PlaceBin(panel, bin);
            panel->mFirstItem = 4;
            panel->mShowsWholeSims = !whole;
            panel.CallFace<void>(kBinFace, 3, Junk(whole));
            panel.CallFace<void>(kBinFace, 4, &bin.ownBin);
            LogBin(*panel.get());
        });
}

// ---- the bin: the selected Sim ---------------------------------------------------------------------------------------

// Four Sims on a page from the second item on, the third without an item, and buttons for some.
void PlaceSims(BinSubject &panel, BinWorld &bin)
{
    PlaceBin(panel, bin);
    {
        difftest::NotCounted quiet;
        for (uint32_t i = 0; i < 6; ++i) bin.AddSim(MakeKey(kOutfitType, 2, 0x10 + i, 4));
        for (uint32_t i = 0; i < 6; ++i)
            if (i != 4) bin.AddButton(Bin::kFirstItemId + i, i % 2 != 0);
    }
    for (uint32_t i = 0; i < 6; ++i)
        if (i != 3) panel->mItems[Bin::kFirstItemId + i] = bin.Item(i);
    AddNames(panel->mPageNames, 4);
    panel->mFirstItem = 1;
}
DIFF_TEST(cTSUICASComponentBin_UpdateToggles, 0x5fce2d)
{
    for (int selected = -1; selected < 6; ++selected)
        CompareBin<Bin>(ctx, "toggles " + N(selected), "button 0x20000001.Set", [&](BinSubject &panel, BinWorld &bin) {
            PlaceSims(panel, bin);
            if (selected >= 0) panel->mSelectedOutfit.Assign(bin.outfits[selected]->get());
            if (selected == 2) bin.frames[2]->window.children.clear(); // no button after all
            if (selected == 1) bin.buttons[1]->isOn = false;
            if (selected == 5) {
                bin.buttons[1]->isOn = true;
                panel->mFirstItem = 0;
            }
            panel.Fn<void>(0x5fce2d);
        });
}
DIFF_TEST(cTSUICASComponentBin_GetSelectedKey, 0x5fc917)
{
    for (int selected = -1; selected < 6; ++selected)
        CompareBin<Bin>(ctx, "selected key " + N(selected), selected == 1 || selected == 2 || selected == 4 ? "found 1" : "found 0",
                        [&](BinSubject &panel, BinWorld &bin) {
                            PlaceSims(panel, bin);
                            if (selected >= 0) panel->mSelectedOutfit.Assign(bin.outfits[selected]->get());
                            Key key = MakeKey(9, 9, 9, 9);
                            const bool found = panel.CallFace<bool>(kFace, 13, &key);
                            Log("found " + N(found) + ": " + KeyText(key));
                        });
}
DIFF_TEST(cTSUICASComponentBin_FindOutfit, 0x5fc880)
{
    for (uint32_t i = 0; i < 7; ++i)
        CompareBin<Bin>(ctx, "find " + N(i), i == 3 || i == 6 ? "found null" : "found sim" + N(i), [&](BinSubject &panel, BinWorld &bin) {
            PlaceSims(panel, bin);
            const Key key = MakeKey(kOutfitType, 2, 0x10 + i, 4);
            Log("found " + NameOf(U(panel.Fn<void *>(0x5fc880, &key))));
            // Each word of the key counts.
            for (uint32_t Key::*word : {&Key::type, &Key::group, &Key::instance, &Key::resource}) {
                Key other = key;
                other.*word += 0x100;
                Log("another " + NameOf(U(panel.Fn<void *>(0x5fc880, &other))));
            }
        });
}
DIFF_TEST(cTSUICASComponentBin_SelectItem, 0x5fcd6b)
{
    for (uint32_t i : {2u, 3u})
        CompareBin<Bin>(ctx, "select item " + N(i), i == 2 ? "SelectOutfit(sim2), 2 references" : "selected 0",
                        [&](BinSubject &panel, BinWorld &bin) {
                            PlaceSims(panel, bin);
                            panel.On<0, 183, 1>([](const uint32_t *a) {
                                Log("SelectOutfit(" + NameOf(a[0]) + "), " + N(reinterpret_cast<Obj *>(a[0])->refs) + " references");
                                return 0u;
                            });
                            const Key key = MakeKey(kOutfitType, 2, 0x10 + i, 4);
                            Log("selected " + N(panel.CallFace<bool>(kFace, 14, &key)));
                        });
}
DIFF_TEST(cTSUICASComponentBin_OnItemButton, 0x5fcabb)
{
    for (int i = 0; i < 3; ++i)
        CompareBin<Bin>(ctx, "item button " + N(i), i == 0 ? "SelectOutfit(sim2), 2 references" : "end", [&](BinSubject &panel, BinWorld &bin) {
            PlaceSims(panel, bin);
            if (i == 2) panel->mGrid.Assign(nullptr);
            panel.On<0, 183, 1>([](const uint32_t *a) {
                // The original asks for null (0x5fcb1f) when the item has no outfit; SelectOutfit does nothing then.
                if (a[0]) Log("SelectOutfit(" + NameOf(a[0]) + "), " + N(reinterpret_cast<Obj *>(a[0])->refs) + " references");
                return 0u;
            });
            panel.Fn<void>(0x5fcabb, Bin::kFirstItemId + (i == 1 ? 3 : 2));
            Log("end");
        });
}
DIFF_TEST(cTSUICASComponentBin_SelectOutfit, 0x5fccde)
{
    for (int i = 0; i < 8; ++i)
        CompareBin<Bin>(ctx, "select " + N(i), i < 4 ? "editor.MergeOutfit(sim2)" : "end", [&](BinSubject &panel, BinWorld &bin) {
            PlaceSims(panel, bin);
            auto accept = Quiet<ThumbnailWindow>("accept", Bin::kAcceptButton);
            if (i & 1) {
                difftest::NotCounted quiet;
                bin.world.root.children.push_back(accept.get());
            }
            panel->mShowsWholeSims = (i & 2) != 0;
            panel->mSelectedOutfit.Assign(bin.outfits[1]->get());
            panel.On<0, 39, 1>([&panel, &bin](const uint32_t *a) {
                Log("child " + X(a[0]) + ": selected " + NameOf(U(panel->mSelectedOutfit.Get())));
                return U(Win::WindowOf(bin.world.root.Find(a[0], true)));
            });
            panel.Call<void>(183, i < 4 ? bin.outfits[2].get() : nullptr);
            Log("end");
            LogBin(*panel.get());
            QuietReset(accept);
        });
}
DIFF_TEST(cTSUICASComponentBin_UpdateAcceptButton, 0x5fce03)
{
    for (int i = 0; i < 3; ++i)
        CompareBin<Bin>(ctx, "accept button", i == 2 ? "end" : "accept.SetFlag(0x2," + N(i) + ")", [&](BinSubject &panel, BinWorld &bin) {
            PlaceBin(panel, bin);
            if (i != 2) {
                difftest::NotCounted quiet;
                bin.world.root.children.push_back(&bin.acceptButton);
            }
            panel->mHasPicked = i == 1;
            panel.Fn<void>(0x5fce03);
            Log("end");
        });
}
// Cancel is 0x5fc9e4.
DIFF_TEST(cTSUICASComponentBin_AcceptAndCancel, 0x5fca39)
{
    for (int i = 0; i < 8; ++i)
        CompareBin<Bin>(ctx, "accept or cancel " + N(i), i & 1 ? "editor.Slot8(0,0)" : "editor.Slot8(1,0)", [&](BinSubject &panel, BinWorld &bin) {
            PlaceBin(panel, bin);
            panel->mHasPicked = (i & 2) != 0;
            panel->mShowsWholeSims = (i & 4) != 0;
            panel.On<0x168, 7, 0>([](const uint32_t *) { return Log("Close"), Al(true); });
            // The editor tells its panels of an undo step.
            bin.world.editor.On<15, 1>([&panel](const uint32_t *a) {
                return Log("editor.RecordUndoStep(" + X(a[0]) + "): picked " + N(panel->mHasPicked)), true;
            });
            panel.Call<void>(i & 1 ? 185 : 184, i & 1 ? Bin::kCancelButton : Bin::kAcceptButton);
            LogBin(*panel.get());
        });
}
DIFF_TEST(cTSUICASComponentBin_OnPageButton, 0x5fca85)
{
    for (uint32_t button : {Bin::kNextPageButton, Bin::kPreviousPageButton, 0x1234u})
        CompareBin<Bin>(ctx, "page button", button == Bin::kNextPageButton ? "from 4," : "from 0,", [&](BinSubject &panel, BinWorld &bin) {
            PlaceBin(panel, bin);
            panel.On<0, 175, 0>([](const uint32_t *) { return Log("RefreshItems"), 0u; });
            SetProperty(panel, "kCASBinGridNumPerPage", "2");
            AddNames(panel->mItemNames, 9);
            panel->mItemCount = 9;
            panel->mFirstItem = 2;
            panel->mItemsPerStep = 2;
            panel.Fn<void>(0x5fca85, button);
            LogPanel(*panel.get());
        });
}

// ---- the Sim bin -----------------------------------------------------------------------------------------------------

namespace {
void *__fastcall MakeSimBin(void *memory, void *) { return ::new (memory) SimBin; }
void __fastcall EndSimBin(SimBin *panel, void *) { panel->SimBin::~SimBin(); }
} // namespace
namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<SimBin>()
{
    static const PanelClass facts{0x5f1b74,
                                  0x5f1be5,
                                  {{0, SimBin::kOriginalVTable, &SimBin::OwnVTable, 187},
                                   {0xf8, SimBin::kOriginalHandlerVTable, &SimBin::OwnHandlerVTable, 5},
                                   {0x168, SimBin::kOriginalComponentVTable, &SimBin::OwnComponentVTable, 22},
                                   {0x16c, SimBin::kOriginalFilterVTable, &SimBin::OwnFilterVTable, 4},
                                   {0x290, SimBin::kOriginalBinVTable, &SimBin::OwnBinVTable, 6}}};
    gOwnBodies = {{0x5f1b74, &MakeSimBin}, {0x5f1be5, &EndSimBin}};
    return facts;
}
} // namespace uipanelfx

DIFF_TEST(cTSUICASComponentSimBin_Create, 0x5f1d5b) { CheckFactory<SimBin>(ctx, 0x5f1d5b); }
// The deleting destructor (0x5f1c34) and the destructor (0x5f1be5) too.
DIFF_TEST(cTSUICASComponentSimBin_Lifetime, 0x5f1b74)
{
    CompareBin<SimBin>(ctx, "lifetime", "0x4c6c9c85 from +0x0: 1, +0x2c8", [](SimBinSubject &panel, BinWorld &) {
        LogBin(*panel.get());
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        for (uint32_t riid : {nTSUICAS::cITSUICASComponentSimBin::kIid, cITSUICASComponentBin::kIid, 0x1234u})
            for (uint32_t face : {0u, 0xf8u, kFace, 0x16cu, kBinFace}) {
                uint8_t *out = nullptr;
                const bool found = panel.CallFace<bool>(face, 0, riid, &out);
                Log(X(riid) + " from +" + X(face) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0));
                if (found) panel.CallFace<uint32_t>(face, 2);
            }
        for (cTSUITabGroup *group : {&panel->mGenderTabs, &panel->mAgeTabs})
            Log("tabs " + X(group->mSelected) + ", " + N(static_cast<int32_t>(group->mTabs.size())));
        bool freed = false;
        Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(SimBin), 170, 1, freed)) + ", freed " + N(freed));
        panel.Rebuild();
        Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(SimBin), 170, 2, freed)) + ", freed " + N(freed));
        panel.Rebuild();
    });
}

// Setting up looks for the grid and the tabs' buttons in the window: the groups of tabs known by then.
template <class Subject> void LogGroupsAtLookups(Subject &panel, PanelWorld &world)
{
    panel.template On<0, 39, 1>([&panel, &world](const uint32_t *a) {
        Log("child " + X(a[0]) + ": groups " + N(static_cast<int32_t>(panel->mTabGroups.size())));
        return U(Win::WindowOf(world.root.Find(a[0], true)));
    });
}

// A Sim bin with its tabs, by Init, and the buttons of the tabs in the window.
void InitSimBin(SimBinSubject &panel, BinWorld &bin)
{
    PlaceBin(panel, bin, {true, false, false});
    for (uint32_t i = 0; i < SimBin::kGenderTabCount; ++i) bin.AddTab("gender" + N(i), SimBin::kFirstGenderTab + i);
    for (uint32_t i = 0; i < SimBin::kAgeTabCount; ++i) bin.AddTab("age" + N(i), SimBin::kFirstAgeTab + i);
    SetProperty(panel, "kCASBinGridNumPerPage", "3");
    SetProperty(panel, "kCASBinGridNumColumns", "2");
    // The editor tells its panels of a change: they look at what is noted by then.
    bin.world.editor.On<3, 2>([&panel](const uint32_t *a) {
        return Log("editor.Refresh(" + B(a[0]) + "," + B(a[1]) + "): changed " + N(panel->mItemsChanged)), 0u;
    });
    LogGroupsAtLookups(panel, bin.world);
    Log("init " + N(panel.CallFace<bool>(kFace, 3, &bin.world.editor)));
}
void LogTabs(SimBin &panel)
{
    LogBin(panel);
    Log("  tabs " + X(panel.mGenderTabs.mSelected) + " " + X(panel.mAgeTabs.mSelected) + ", visible " + N(panel.IsVisible()));
    std::string handlers = "  handlers";
    for (const cTSUITabGroup *group : {&panel.mGenderTabs, &panel.mAgeTabs})
        for (const auto *map : {&group->mEnterHandlers, &group->mLeaveHandlers}) handlers += " " + N(static_cast<int32_t>(map->size()));
    Log(handlers);
}

DIFF_TEST(cTSUICASComponentSimBin_Init, 0x5f1e7f)
{
    CompareBin<SimBin>(ctx, "sim bin init", "tabs 0x4c6c0000 0xcc6c0203", [](SimBinSubject &panel, BinWorld &bin) {
        InitSimBin(panel, bin);
        LogTabs(*panel.get());
        std::string groups = "groups";
        for (const cTSUITabGroup *group : panel->mTabGroups)
            groups += group == &panel->mTabs ? " tabs" : group == &panel->mGenderTabs ? " genders" : group == &panel->mAgeTabs ? " ages" : " ?";
        Log(groups);
        // Every tab, twice: what is entered and left runs the handler.
        panel.On<0x168, 6, 0>([](const uint32_t *) { return Log("Open"), Al(true); });
        for (int round = 0; round < 2; ++round)
            for (const auto &button : bin.tabs) {
                const uint32_t id = button->window.id;
                cTSUITabGroup *const group = id < SimBin::kFirstAgeTab ? &panel->mGenderTabs : &panel->mAgeTabs;
                Log("select " + button->name + ": " + N(panel.Run<bool>(0x745a28, group, id, true, true)));
                LogTabs(*panel.get());
            }
    });
}
// Close is 0x5f1d42.
DIFF_TEST(cTSUICASComponentSimBin_OpenAndClose, 0x5f1c56)
{
    for (uint32_t age = 0; age < 7; ++age)
        for (int i = 0; i < 4; ++i)
            CompareBin<SimBin>(ctx, "sim bin open " + N(static_cast<int32_t>(age)) + "," + N(i), "closed 1",
                               [&](SimBinSubject &panel, BinWorld &bin) {
                                   bin.world.partKind = age;
                                   bin.world.partSubKind = i & 1;
                                   InitSimBin(panel, bin);
                                   panel->mIsActive = (i & 2) != 0;
                                   panel->mFlags &= ~1u;
                                   panel->mItemsChanged = false;
                                   // What the panel is like while it opens: seen before the tabs are chosen, and as the list is made.
                                   bin.world.editor.On<24, 0>([&panel, age](const uint32_t *) {
                                       return Log("editor.GetAgeCode: visible " + N(panel->IsVisible())), age;
                                   });
                                   bin.grid.On<104, 0>([&panel](const uint32_t *) {
                                       return Log("grid.ClearAllCells: changed " + N(panel->mItemsChanged)), true;
                                   });
                                   Log("opened " + N(panel.CallFace<bool>(kFace, 6)));
                                   LogTabs(*panel.get());
                                   Log("closed " + N(panel.CallFace<bool>(kFace, 7)));
                                   LogTabs(*panel.get());
                               });
}
DIFF_TEST(cTSUICASComponentSimBin_TabHandlers, 0x5f1e29)
{
    // The handlers (0x5f1e29 for gender tabs, 0x5f1da4 for age tabs, each registered for both enter and leave) as Init gave them to the groups, for the tab selected and for others.
    for (uint32_t tab : {SimBin::kFirstGenderTab, SimBin::kFirstGenderTab + 1, SimBin::kFirstAgeTab, SimBin::kFirstAgeTab + 4})
        for (bool selected : {false, true})
            CompareBin<SimBin>(ctx, "tab handler " + X(tab), selected ? "Open: changed 1" : "end", [&](SimBinSubject &panel, BinWorld &bin) {
                InitSimBin(panel, bin);
                panel.On<0x168, 6, 0>([&panel](const uint32_t *) { return Log("Open: changed " + N(panel->mItemsChanged)), Al(true); });
                cTSUITabGroup &group = tab < SimBin::kFirstAgeTab ? panel->mGenderTabs : panel->mAgeTabs;
                group.mSelected = selected ? tab : 0;
                panel->mItemsChanged = false;
                for (const auto *handlers : {&group.mEnterHandlers, &group.mLeaveHandlers}) {
                    void *code;
                    std::memcpy(&code, &handlers->at(tab), sizeof code);
                    reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(code)(panel.get(), tab);
                }
                Log("end");
                LogTabs(*panel.get());
            });
}

// ---- the panels' free helpers ----------------------------------------------------------------------------------------

// A cdecl function on both sides, in a world of its own each time.
template <class Fn, class Scenario>
void CompareFree(difftest::Context &ctx, uint32_t rva, const std::string &what, const std::string &expected, Scenario scenario)
{
    const PanelStands stands;
    const BinStands director;
    std::vector<std::string> original;
    for (Route route : {Route::kOriginal, Route::kOurs}) {
        PanelWorld world(ctx);
        gMakesObjects = true;
        auto bin = Quiet<BinWorld>(world);
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            scenario(route == Route::kOriginal ? ctx.Original<Fn>(rva)
                                               : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement),
                     *bin);
            blocks = counter.Blocks();
        }
        world.LogReferences();
        bin->CheckReferences();
        ++ctx.cases;
        if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
        if (route == Route::kOriginal) {
            original = gLog;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
        } else {
            SameLogs(ctx, what, original, gLog);
        }
        world.findResource = nullptr;
        world.root.children.clear();
        difftest::NotCounted quiet;
        bin.reset();
    }
}

DIFF_TEST(CopyHeadOfOutfit, 0x74c6ed)
{
    using Fn = bool(__cdecl *)(void *, uint32_t, void **);
    enum { kNoOutfit, kNoDirector, kEveryday, kNoHair, kEmptyHair, kNotLoaded, kNothingSuits, kAll, kOtherIid, kCases };
    for (int i = 0; i < kCases; ++i)
        for (uint32_t worn : {2u, 0x20u, 0x1000u})
            CompareFree<Fn>(ctx, 0x74c6ed, "head " + N(i), i == kAll ? "head.AddPartKey(0x1,0x1,0x81/0x82/0x83/0x84)" : "copied",
                            [&](Fn copy, BinWorld &bin) {
                                PanelWorld &world = bin.world;
                                auto suitable = Quiet<SkinEntry>();
                                auto hair = Quiet<SkinEntry>();
                                auto keys = Quiet<nTSCASCore::ResourceKeyVector>();
                                auto face = Quiet<nTSCASCore::ResourceKeyVector>();
                                auto empty = Quiet<nTSCASCore::ResourceKeyVector>();
                                {
                                    difftest::NotCounted quiet;
                                    hair->name = "hair";
                                    suitable->base.On<3, 1>([](const uint32_t *a) {
                                        const Key key = MakeKey(0x81, 0x82, 0x83, 0x84);
                                        std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
                                        return a[0];
                                    });
                                    keys->push_back(MakeKey(0x41, 0x42, 0x43, 0x44));
                                    keys->push_back(MakeKey(0x45, 0x46, 0x47, 0x48));
                                    face->push_back(MakeKey(0xa1, 0xa2, 0xa3, 0xa4));
                                    bin.AddSim(MakeKey(1, 2, 3, 4));
                                    world.casSystem.On<24, 3>([&hair, i](const uint32_t *a) {
                                        Log("LoadResource(" + KeyText(a[0]) + "," + X(a[1]) + ")");
                                        if (i == kNotLoaded) return Put(a[2], nullptr), false;
                                        return hair->Query(a[1], a[2]);
                                    });
                                    world.casSystem.On<32, 7>([&suitable, i](const uint32_t *a) {
                                        Log("FindSkinPart(" + X(a[0]) + "," + NameOf(a[1]) + "," + X(a[2]) + "," + X(a[3]) + "," +
                                            KeyText(a[4]) + "," + KeyText(a[5]) + "," + N(a[6]) + ")");
                                        return i == kNothingSuits ? 0u : U(suitable.get());
                                    });
                                    BinOutfit &sim = *bin.outfits[0];
                                    sim.category = i == kEveryday ? 1 : worn;
                                    if (i != kNoHair) sim.partKeys[worn << 16 | 1] = i == kEmptyHair ? empty.get() : keys.get();
                                    sim.partKeys[worn << 16 | 2] = face.get();
                                }
                                gMakesObjects = i != kNoDirector;
                                void *out = nullptr;
                                const bool copied =
                                    copy(i == kNoOutfit ? nullptr : bin.outfits[0].get(), i == kOtherIid ? 0x999 : kOutfitIid,
                                         &out);
                                Log("copied " + N(copied) + " " + NameOf(U(out)));
                                if (out) --static_cast<Obj *>(out)->refs;
                                QuietReset(suitable);
                                QuietReset(hair);
                                difftest::NotCounted quiet;
                                keys.reset(), face.reset(), empty.reset();
                            });
}

DIFF_TEST(CreateOutfitThumbnailContext, 0x74ddd5)
{
    using Fn = bool(__cdecl *)(void *, uint32_t, void **, uint32_t, void *);
    for (uint32_t parts : {0u, 0x20u, 0x1fu, 0x3fu})
        for (uint32_t species : {0u, 1u, 2u, 4u, 8u})
            for (int i = 0; i < 4; ++i)
                CompareFree<Fn>(ctx, 0x74ddd5, "context", i == 3 ? "made 0" : i == 0 ? "context.SetThumbnailId" : "context.SetCacheKey",
                                [&](Fn create, BinWorld &bin) {
                                    {
                                        difftest::NotCounted quiet;
                                        bin.AddSim(MakeKey(kOutfitType, 0xabcd2 + parts, 0xffffffff, 4));
                                        bin.outfits[0]->validParts = parts;
                                        bin.outfits[0]->species = species;
                                    }
                                    void *out = nullptr;
                                    const bool made = create(i == 3 ? nullptr : bin.outfits[0].get(), i == 2 ? 0x999 : kContextIid,
                                                             &out, Junk(i != 0),
                                                             species == 2 ? nullptr : bin.fragments[0].get());
                                    Log("made " + N(made) + " " + NameOf(U(out)));
                                    if (out) --static_cast<Obj *>(out)->refs;
                                });
}

DIFF_TEST(BinTypeName, 0xb60c40)
{
    using Fn = cRZString *(__cdecl *)(cRZString *, uint32_t);
    const auto original = ctx.Original<Fn>(0xb60c40);
    const auto ours = reinterpret_cast<Fn>(hookedtable::HookAt(0xb60c40)->replacement);
    const PanelStands stands;
    std::vector<uint32_t> types = {0, 3, 5, 6, 0x101, 0x300, 0x500, 0x501, 0x600, 0x3000, 0xc0000, 0xffffffff};
    for (int bit = 0; bit < 32; ++bit) types.push_back(1u << bit);
    std::mt19937 rng(77 + fuzz::SeedOffset());
    for (int i = 0; i < 50; ++i) types.push_back(rng());
    for (uint32_t type : types) {
        alignas(cRZString) uint8_t a[sizeof(cRZString)], b[sizeof(cRZString)];
        const bool same = original(reinterpret_cast<cRZString *>(a), type) == reinterpret_cast<cRZString *>(a) &&
                          ours(reinterpret_cast<cRZString *>(b), type) == reinterpret_cast<cRZString *>(b);
        auto &nameA = *reinterpret_cast<cRZString *>(a), &nameB = *reinterpret_cast<cRZString *>(b);
        ++ctx.cases;
        if (!same) ctx.Fail("type %x: another address", type);
        if (std::strcmp(nameA.ToChar(), nameB.ToChar()) != 0)
            ctx.Fail("type %x: original '%s', ours '%s'", type, nameA.ToChar(), nameB.ToChar());
        nameA.~cRZString();
        nameB.~cRZString();
    }
}

DIFF_TEST(AppendKey, 0x9ccc5b)
{
    using Fn = void(__cdecl *)(const Key *, cIGZString *, uint32_t, const char *);
    const Key keys[] = {MakeKey(0, 0, 0, 0), MakeKey(0xac598eac, 0x7f, 0xffffffff, 0xb0858c5f), MakeKey(0xa, 0xbc, 0xdef, 1)};
    for (const Key &key : keys)
        for (uint32_t format = 0; format < 32; ++format)
            for (const char *separator : {" - ", ""})
                CompareFree<Fn>(ctx, 0x9ccc5b, "key format " + N(static_cast<int32_t>(format)), "text 'before",
                                [&](Fn append, BinWorld &) {
                                    cRZString text("before ");
                                    append(&key, text.AsInterface(), format, separator);
                                    Log(std::string("text '") + text.ToChar() + "'");
                                });
}

DIFF_TEST(DescribeFragment, 0xb60ed0)
{
    using Fn = void(__cdecl *)(void *, cIGZString *);
    enum { kAll, kNoFragment, kNoBin, kNoStrings, kNoName, kCases };
    for (int i = 0; i < kCases; ++i)
        for (const char *before : {"", "Name"})
            CompareFree<Fn>(ctx, 0xb60ed0, "describe " + N(i), i == kNoFragment ? "text '" : "Frag Key: 0x0c560f39 - ",
                            [&](Fn describe, BinWorld &bin) {
                                {
                                    difftest::NotCounted quiet;
                                    bin.AddSim(MakeKey(1, 2, 3, 4));
                                    bin.fragments[0]->product = 0xfffe;
                                    bin.ownBin.product = 0x8001;
                                }
                                bin.strings.has = i != kNoName;
                                bin.world.findResource = [&bin, i](const Key &key) -> Obj * {
                                    if (key.type == bin.fragments[0]->bin.type) return i == kNoBin ? nullptr : &bin.ownBin;
                                    return i == kNoStrings ? nullptr : &bin.strings;
                                };
                                cRZString text(before);
                                describe(i == kNoFragment ? nullptr : bin.fragments[0].get(), text.AsInterface());
                                Log(std::string("text '") + text.ToChar() + "'");
                            });
}

DIFF_TEST(GetFragmentTooltip, 0x74e83d)
{
    using Fn = void(__cdecl *)(void *, cIGZString *, uint32_t);
    enum { kAll, kNoFragment, kNoKey, kNoStrings, kNoName, kCases };
    for (int i = 0; i < kCases; ++i)
        for (bool details : {false, true})
            CompareFree<Fn>(ctx, 0x74e83d, "tooltip " + N(i), i == kNoFragment ? "text 'before'" : i == kAll ? "text 'text 9" : "text '",
                            [&](Fn tooltip, BinWorld &bin) {
                                {
                                    difftest::NotCounted quiet;
                                    bin.AddSim(MakeKey(1, 2, 3, 4));
                                }
                                bin.strings.has = i != kNoName;
                                if (i == kNoKey) bin.fragments[0]->strings = Key{};
                                if (i == kNoStrings) bin.world.findResource = nullptr;
                                cRZString text("before");
                                tooltip(i == kNoFragment ? nullptr : bin.fragments[0].get(), text.AsInterface(), Junk(details));
                                Log(std::string("text '") + text.ToChar() + "'");
                            });
}
DIFF_TEST(CustomContentGroup, 0xb5d160)
{
    using Fn = uint32_t(__cdecl *)();
    ++ctx.cases;
    const uint32_t original = ctx.Original<Fn>(0xb5d160)();
    const uint32_t ours = reinterpret_cast<Fn>(hookedtable::HookAt(0xb5d160)->replacement)();
    if (original != ours) ctx.Fail("group: original %x, ours %x", original, ours);
}

// ---- what every panel has --------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponent_GetEditedSkinTone, 0x7576f7)
{
    CompareBin<Component>(ctx, "edited skin tone", "0x51/0x52/0x53/0x54", [](PanelSubject &panel, BinWorld &bin) {
        Place(panel, bin.world);
        Log(KeyText(*panel.Fn<const Key *>(0x7576f7)));
    });
}
DIFF_TEST(cTSUICASComponent_SetUpGrid, 0x758817)
{
    for (bool grid : {false, true})
        CompareBin<Component>(ctx, "set up grid", grid ? "grid.win.AddMessageHook(hook)" : "set up 0", [&](PanelSubject &panel, BinWorld &bin) {
            Place(panel, bin.world);
            uint32_t hook = 0;
            bin.grid.window.On<129, 1>([&](const uint32_t *a) {
                hook = a[0];
                return Log("grid.win.AddMessageHook(hook)"), true;
            });
            Log("set up " + N(panel.Fn<bool>(0x758817, grid ? &bin.grid : nullptr)));
            if (hook) Log("hook +" + X(hook - U(panel.get())));
        });
}
void LogCatalog(const cTSWinProcCollectionsCatalog &catalog)
{
    std::string text = "catalog: script " + X(catalog.mThumbnailScriptId) + ", flags " + X(catalog.mFlags) + ", margins";
    for (int32_t margin : catalog.mThumbMarginX) text += " " + N(margin);
    for (int32_t margin : catalog.mThumbMarginY) text += " " + N(margin);
    Log(text);
}
DIFF_TEST(cTSUICASComponent_SetUpCatalog, 0x75855e)
{
    for (int i = 0; i < 4; ++i)
        CompareBin<Component>(ctx, "set up catalog " + N(i), i == 0 ? "set up 0" : "handler +0x0", [&](PanelSubject &panel, BinWorld &bin) {
            PanelWorld &world = bin.world;
            Place(panel, world, {true, i == 3}); // one before is let go
            uint32_t handler = 0, procedure = 0;
            auto window = Quiet<ThumbnailWindow>("catalogWindow", Component::kCatalogWindow);
            auto all = Quiet<ThumbnailWindow>("allItems", Component::kAllItemsWindow);
            {
                difftest::NotCounted quiet;
                for (Win *each : {static_cast<Win *>(window.get()), static_cast<Win *>(all.get())}) Extend(*each);
                window->gen.On<7, 1>([&](const uint32_t *a) { return procedure = a[0], Log("catalogWindow.SetWinProc"), true; });
                window->gen.On<3, 0>([&window](const uint32_t *) { return U(window.get()); });
                window->On<99, 1>([&](const uint32_t *a) { return handler = a[0], 0u; });
                world.root.children = {all.get()};
                for (uint32_t tab : {Component::kAllItemsTab, Component::kCollectionTab}) bin.AddTab("tab " + X(tab), tab);
                if (i != 0) world.root.children.push_back(window.get());
            }
            SetProperty(panel, "kNumCollectionsRows", "5");
            SetProperty(panel, "kNumCollectionsColumns", "7");
            if (i == 2) SetProperty(panel, "kCollectionThumbnailScript", "0xabc");
            LogGroupsAtLookups(panel, world);
            Log("set up " + N(panel.Fn<bool>(0x75855e)));
            Log("groups " + N(static_cast<int32_t>(panel->mTabGroups.size())));
            LogPanel(*panel.get());
            if (i != 0) {
                const auto &catalog = static_cast<const cTSWinProcCollectionsCatalog &>(*panel->mCatalog.Get());
                Log("catalog " + N(static_cast<int32_t>(catalog.mGridRows)) + "x" + N(static_cast<int32_t>(catalog.mGridColumns)) +
                    ", references " + N(static_cast<int32_t>(panel->mCatalog->AddRef() - 1)));
                panel->mCatalog->Release();
                LogCatalog(catalog);
                Log("handler +" + X(handler - U(panel.get())) + ", procedure " +
                    N(static_cast<int32_t>(procedure - U(panel->mCatalog.Get()))));
                // The tabs run OnTabEntered and show the window of the one chosen; the buttons run theirs.
                panel.On<0, 177, 1>([](const uint32_t *a) { return Log("OnTabEntered(" + X(a[0]) + ")"), 0u; });
                panel.On<0, 179, 1>([](const uint32_t *a) { return Log("AddToCollection(" + X(a[0]) + ")"), 0u; });
                panel.On<0, 180, 1>([](const uint32_t *a) { return Log("RemoveFromCollection(" + X(a[0]) + ")"), 0u; });
                for (uint32_t tab : {Component::kCollectionTab, Component::kAllItemsTab, Component::kCollectionTab})
                    Log("select " + X(tab) + ": " + N(panel.Run<bool>(0x745a28, &panel->mTabs, tab, true, true)));
                for (uint32_t button : {Component::kAddToCollectionButton, Component::kRemoveFromCollectionButton}) {
                    Log("button " + X(button) + ": " + N(panel.Fn<bool>(0x755c58, button)));
                    LogPanel(*panel.get());
                }
            }
            panel->mCatalog.Assign(nullptr);
            QuietReset(window);
            QuietReset(all);
            difftest::NotCounted quiet;
            world.root.children.clear();
        });
}

// ---- handlers and tab groups -----------------------------------------------------------------------------------------

namespace {
void __fastcall FirstHandler(cGZWin *, void *, uint32_t id) { Log("first handler " + X(id)); }
void __fastcall SecondHandler(cGZWin *, void *, uint32_t id) { Log("second handler " + X(id)); }
cTSUIButtonHandler HandlerOf(void(__fastcall *code)(cGZWin *, void *, uint32_t))
{
    cTSUIButtonHandler handler;
    static_assert(sizeof handler == sizeof code);
    std::memcpy(&handler, &code, sizeof handler);
    return handler;
}
} // namespace

DIFF_TEST(cTSUIWinHandler_SetButtonHandler, 0x5ebba6)
{
    CompareBin<Component>(ctx, "button handlers", "second handler 0x7", [](PanelSubject &panel, BinWorld &bin) {
        Place(panel, bin.world);
        for (uint32_t id : {7u, 0x4001u, 0u}) panel.Fn<void>(0x5ebba6, id, HandlerOf(&FirstHandler));
        panel.Fn<void>(0x5ebba6, 7u, HandlerOf(&SecondHandler)); // in the place of the first
        for (uint32_t id : {7u, 0x4001u, 0u, 8u}) Log(X(id) + ": " + N(panel.Fn<bool>(0x755c58, id)));
        Log(N(static_cast<int32_t>(panel->mButtonHandlers.size())) + " handlers");
    });
}
DIFF_TEST(cTSUIWinHandler_AddTabGroup, 0x755da3)
{
    CompareBin<Component>(ctx, "tab groups", "groups: tabs other", [](PanelSubject &panel, BinWorld &bin) {
        Place(panel, bin.world);
        auto *const other = reinterpret_cast<cTSUITabGroup *>(0x1230);
        for (cTSUITabGroup *group : {&panel->mTabs, static_cast<cTSUITabGroup *>(nullptr), other, &panel->mTabs})
            panel.Fn<void>(0x755da3, group);
        std::string text = "groups:";
        for (const cTSUITabGroup *group : panel->mTabGroups) text += group == &panel->mTabs ? " tabs" : group == other ? " other" : " null";
        Log(text);
        panel->mTabGroups.clear(); // none of them is a group with tabs
    });
}
DIFF_TEST(cTSUITabGroup_WindowsOfTabs, 0x7459ac)
{
    CompareBin<Component>(ctx, "windows of tabs", "tab 0x6: show 0x30 0x31 0x30, hide 0x40", [](PanelSubject &panel, BinWorld &bin) {
        Place(panel, bin.world);
        cTSUITabGroup *const group = &panel->mTabs;
        for (uint32_t tab : {6u, 7u}) group->mTabs[tab];
        for (uint32_t id : {0x30u, 0x31u, 0x30u}) panel.Run<void>(0x7459ac, group, 6u, id);
        panel.Run<void>(0x7459d5, group, 6u, 0x40u);
        for (uint32_t id : {0x41u, 0x42u}) panel.Run<void>(0x7459d5, group, 7u, id);
        // A tab the group does not have.
        panel.Run<void>(0x7459ac, group, 8u, 0x50u);
        panel.Run<void>(0x7459d5, group, 9u, 0x51u);
        std::map<uint32_t, std::string> tabs;
        for (const auto &tab : group->mTabs) {
            std::string text = "show";
            for (uint32_t id : tab.second.mWindowsToShow) text += " " + X(id);
            text += ", hide";
            for (uint32_t id : tab.second.mWindowsToHide) text += " " + X(id);
            tabs[tab.first] = text;
        }
        for (const auto &tab : tabs) Log("tab " + X(tab.first) + ": " + tab.second);
        group->mTabs.clear();
    });
}

// ---- CASItem ---------------------------------------------------------------------------------------------------------

DIFF_TEST(CASItem_CopyConstructAndAssign, 0x5f421d)
{
    using Fn = CASItem *(__thiscall *)(void *, const CASItem *);
    const auto copyOf = [&](uint32_t rva, Route route) {
        return route == Route::kOriginal ? ctx.Original<Fn>(rva) : reinterpret_cast<Fn>(hookedtable::HookAt(rva)->replacement);
    };
    for (uint32_t mask : {0u, 0x1ffu, 0x155u, 0x0aau, 0x021u})
        for (uint32_t oldMask : {0u, 0x1ffu, 0x0f0u}) {
            std::vector<std::string> original;
            for (Route route : {Route::kOriginal, Route::kOurs}) {
                Obj a("a"), b("b");
                gLog.clear();
                {
                    CASItem item{}, target{};
                    for (unsigned i = 0; i < CASItem::kRefCount; ++i) {
                        if (mask >> i & 1) item.refs[i].Assign((i % 2 ? a : b).As<cIGZUnknown>());
                        if (oldMask >> i & 1) target.refs[i].Assign((i % 3 ? a : b).As<cIGZUnknown>());
                    }
                    item.flag = mask != 0x155;
                    const auto log = [&](const char *what, const CASItem &copy) {
                        std::string text = std::string(what) + ":";
                        for (const auto &ref : copy.refs) text += " " + NameOf(U(ref.Get()));
                        Log(text + (copy.flag ? " flag" : "") + ", " + N(a.refs) + " " + N(b.refs));
                    };
                    alignas(CASItem) uint8_t memory[sizeof(CASItem)];
                    std::memset(memory, 0xcd, sizeof memory);
                    auto *const copy = copyOf(0x5f421d, route)(memory, &item);
                    if (copy != reinterpret_cast<CASItem *>(memory)) Log("another address");
                    log("copy", *copy);
                    copy->~CASItem();
                    gLogReleases = true;
                    if (copyOf(0x5002a0, route)(&target, &item) != &target) Log("another address");
                    gLogReleases = false;
                    log("assigned", target);
                    if (copyOf(0x5002a0, route)(&target, &target) != &target) Log("another address");
                    log("to itself", target);
                }
                Log("left " + N(a.refs) + " " + N(b.refs));
                ++ctx.cases;
                if (route == Route::kOriginal) original = gLog;
                else SameLogs(ctx, "CASItem " + X(mask), original, gLog);
            }
        }
}
