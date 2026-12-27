#pragma once
// The world of Create-a-Sim's panels of hair, clothes, accessories and pets' ears and tails
// (tests/ui_ts_uicas_component_{hair,clothing,accessories,body_options}.cpp): the Sim the editor dresses, what the CAS
// system finds for it, and the panels' windows. On top of the panels' world (tests/ui_ts_uicas_component_fx.h).
//
// fakes: cITSSkinEntry, cITSPartBodyOptionEntry, cITSTextureOverlayEntry, cITSMeshOverlayEntry, cITSSimFragment, cIGZWinGrid,
// cITSUIThumbnailFactoryCASContext, cITSStringSet, cITSHairToneEntry
#include "ui_ts_uicas_component_panel_fx.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartBodyOptionEntry.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZPersistBufferResource.h"
#include "ts/cTSStringSet.h"
#include "ui/CASClothesPanelParts.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cTSWinProcVanityDialog.h"

#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace panelsc6afx {

using namespace uipanelfx;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSUICAS::clothespanel::ItemMap;
using Vanity = cTSWinProcVanityDialog;

inline std::string KeyOrNull(uint32_t key) { return key ? KeyText(key) : "null"; }
inline Key KeyAt(uint32_t address)
{
    Key key;
    std::memcpy(&key, reinterpret_cast<const void *>(address), sizeof key);
    return key;
}
inline bool Same(const Key &a, const Key &b) { return std::memcmp(&a, &b, sizeof a) == 0; }
template <class Fn> void Quietly(Fn change)
{
    difftest::NotCounted quiet;
    change();
}

// ---- windows ---------------------------------------------------------------------------------------------------------

inline uint32_t gPanelWindow = 0; // the panel under test, as the windows' user data

// What the panels ask of a window besides: a caption, whether it can be used, and a tree to walk.
inline void Grow(Win &w, cRZString &caption)
{
    w.On<37, 3>([&w](const uint32_t *a) {
        using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
        for (Obj *child : w.children) reinterpret_cast<Visitor>(a[1])(&w, child->win->id, child->win, a[2]);
        return true;
    });
    w.On<88, 0>([&w](const uint32_t *) { return (w.flags & 2) != 0; });
    w.On<89, 0>([&caption](const uint32_t *) { return U(&caption); });
    w.On<99, 1>([&w](const uint32_t *a) {
        return Log(w.name + ".SetUserData(" + (a[0] == gPanelWindow ? "the panel" : X(a[0])) + ")"), 0u;
    });
}

struct Plain : Win {
    cRZString caption;
    Plain(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        Extend(*this);
        Grow(*this, caption);
    }
};
struct CaptionButton : TabButton {
    cRZString caption;
    CaptionButton(const std::string &label, uint32_t id) : TabButton(label, id) { Grow(window, caption); }
};

struct Grid : Control {
    wingrid::CellStyle style;
    explicit Grid(uint32_t id) : Control("grid", id, kIidGrid)
    {
        Extend(window);
        On<5, 0>([this](const uint32_t *) { return U(&window); });
        On<71, 3>([this](const uint32_t *a) { return Note("SetColumnWidth", a, 3); });
        On<73, 3>([this](const uint32_t *a) { return Note("SetRowHeight", a, 3); });
        On<90, 3>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[2]), &style, sizeof style);
            return true;
        });
        On<91, 3>([this](const uint32_t *a) { return Note("SetCellStyle", a, 2); });
        On<104, 0>([this](const uint32_t *) {
            window.children.clear();
            return Log(name + ".ClearAllCells"), true;
        });
        On<122, 6>([this](const uint32_t *a) {
            Log(name + ".SetCellWindow(" + N(a[0]) + "," + N(a[1]) + "," + NameOf(a[2]) + "," + B(a[3]) + "," + B(a[4]) + "," +
                N(a[5]) + ")");
            Quietly([this, a] { window.children.push_back(reinterpret_cast<Obj *>(a[2])); });
            return true;
        });
    }
    bool Note(const char *what, const uint32_t *a, int count)
    {
        std::string line = name + "." + what + "(";
        for (int i = 0; i < count; ++i) line += (i ? "," : "") + N(static_cast<int32_t>(a[i]));
        return Log(line + ")"), true;
    }
};

// What the panel's AddThumbnail makes: a frame round a button, both with the item's id.
struct MadeThumbnail : Obj {
    Frame frame;
    cRZString caption;
    CaptionButton button;
    MadeThumbnail(const std::string &label, uint32_t id, int32_t size)
        : Obj(label), frame(label + ".frame", id), button(label + ".button", id)
    {
        Grow(frame.window, caption);
        frame.window.width = 30 + size;
        frame.window.height = 20 + 3 * size;
        frame.window.children = {&button};
        for (const Obj *object : {static_cast<const Obj *>(&frame), static_cast<const Obj *>(&frame.window),
                                  static_cast<const Obj *>(&button), static_cast<const Obj *>(&button.window)})
            gWorld->watched.push_back(object);
    }
};

// ---- what the CAS system finds ---------------------------------------------------------------------------------------

struct ItemFragment : Obj {
    Key key, strings = MakeKey(0x53545223, 0xe2, 0xe3, 0xe4), bin, object = MakeKey(0xac598eac, 0xa2, 0xa3, 0xa4), icon;
    uint32_t product = 0;
    ItemFragment(const std::string &label, uint32_t index)
        : Obj(label), key(MakeKey(0x0c560f39, 0xf2, index, 0xf4)), bin(MakeKey(0xac4f8687, 0xb2, index, 0xb4)),
          icon(MakeKey(0x856ddbac, 0x499db772, index, 0))
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        On<13, 0>([this](const uint32_t *) { return U(&icon); });
        On<15, 0>([this](const uint32_t *) { return U(&strings); });
        On<17, 0>([index](const uint32_t *) { return 0x5a5a0000u | index; });
        On<19, 0>([this](const uint32_t *) { return U(&bin); });
        On<21, 0>([this](const uint32_t *) { return U(&object); });
        On<25, 0>([index](const uint32_t *) { return 100 + index; });
        On<27, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; }); // only ax is the answer
    }
};

// What every entry has of cITSSkinEntryBase.
struct SkinBase : Obj {
    Key key, family;
    std::string label;
    uint32_t type = 1, product = 0, ages = 8, genders = 2, species = 1, parts = 1;
    SkinBase(const std::string &itsLabel, const Key &itsKey, const Key &itsFamily)
        : Obj(itsLabel), key(itsKey), family(itsFamily), label(itsLabel + "'s name")
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        On<6, 0>([this](const uint32_t *) { return key.group; });
        On<7, 0>([this](const uint32_t *) { return key.instance; });
        Get<12>(type);
        On<13, 0>([this](const uint32_t *) { return U(label.c_str()); });
        On<15, 0>([this](const uint32_t *) { return 0x5a5a0000u | product; }); // only ax is the answer
        On<17, 0>([this](const uint32_t *) { return U(&family); });
        Get<19>(ages);
        Get<20>(genders);
        Get<21>(species);
        Get<22>(parts);
    }
};

struct Entry : Obj { // of any of the three kinds
    SkinBase base;
    ItemFragment fragment;
    int refSlot;
    bool isMissing = false;    // the item comes without it
    bool isUnreadable = false; // no resource has its key
    Entry(const std::string &label, uint32_t index, const Key &key, const Key &family, int itsRefSlot)
        : Obj(label), base(label + ".base", key, family), fragment(label + ".fragment", index), refSlot(itsRefSlot)
    {
        On<3, 0>([this](const uint32_t *) { return U(&base); });
    }
    CASItem Item()
    {
        CASItem item;
        Obj *const referred = refSlot == CASItem::kRefOverlay ? static_cast<Obj *>(&base) : this;
        item.refs[CASItem::kRefFragment].Assign(fragment.As<cIGZUnknown>());
        if (!isMissing) item.refs[refSlot].Assign(referred->As<cIGZUnknown>());
        item.flag = false;
        return item;
    }
};

struct Skin : Entry { // clothes or hair
    Key skinTone = MakeKey(0x51, 0x52, 0x53, 0x54), hairTone{};
    uint32_t category = 1;
    Skin(const std::string &label, uint32_t index, const Key &key, const Key &family)
        : Entry(label, index, key, family, CASItem::kRefBinSkin)
    {
        faces[nTSCASCore::cITSSkinEntry::kInterfaceId] = this;
        On<4, 0>([this](const uint32_t *) { return U(&base.family); });
        On<5, 0>([this](const uint32_t *) { return U(&skinTone); });
        On<6, 0>([this](const uint32_t *) { return U(&hairTone); });
        On<7, 0>([this](const uint32_t *) { return 0x5a5a0000u | category; }); // only ax is the answer
    }
};

struct PetOption : Entry { // ears or a tail
    uint32_t subtype = 0;
    PetOption(const std::string &label, uint32_t index, const Key &key, const Key &family)
        : Entry(label, index, key, family, CASItem::kRefBodyOptions)
    {
        faces[nTSCASCore::cITSPartBodyOptionEntry::kInterfaceId] = this;
        Get<4>(subtype);
        On<6, 0>([this](const uint32_t *) { return U(&base.family); });
    }
};

// An overlay is painted (a texture) or worn (a mesh). kNeither is of another type; kNoFace says it is one of the two and
// has not the interface.
struct Overlay : Entry {
    enum Kind { kTexture, kMesh, kNeither, kNoFace };
    uint32_t subtype = 1, bin = 0;
    Overlay(const std::string &label, uint32_t index, const Key &key, const Key &family, Kind kind)
        : Entry(label, index, key, family, CASItem::kRefOverlay)
    {
        constexpr uint32_t kPainted = nTSCASCore::cTSTextureOverlayEntry::kSkinTypeTextureOverlay;
        constexpr uint32_t kWorn = nTSCASCore::cTSMeshOverlayEntry::kSkinTypeMeshOverlay;
        const bool isMesh = kind == kMesh || (kind == kNoFace && index % 2);
        base.type = kind == kNeither ? 1 : isMesh ? kWorn : kPainted;
        Get<4>(subtype);
        if (kind == kTexture) {
            base.faces[nTSCASCore::cITSTextureOverlayEntry::kInterfaceId] = this;
            Get<7>(bin);
        } else if (kind == kMesh) {
            base.faces[nTSCASCore::cITSMeshOverlayEntry::kInterfaceId] = this;
            Get<6>(bin);
        }
    }
};

struct StringSet : Obj {
    StringSet() : Obj("strings")
    {
        faces[cITSStringSet::kIid] = this;
        On<7, 3>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("text " + N(static_cast<int32_t>(a[1]))));
            return true;
        });
    }
};

// The description of a picture, with what it is told.
struct LoggedContext : Obj {
    using Context = cITSUIThumbnailFactoryCASContext;
    explicit LoggedContext(const std::string &label) : Obj(label)
    {
        faces[Context::kIid] = this;
        const auto number = [](const uint32_t *a) { return N(a[0]); };
        const auto key = [](const uint32_t *a) { return KeyText(a[0]); };
        const auto low = [](const uint32_t *a) { return X(a[0] & 0xffff); };
        Tell<4, 1>("SetFraming", number);
        Tell<6, 1>("SetSubject", number);
        Tell<8, 1>("SetAge", number);
        Tell<10, 1>("SetGender", number);
        Tell<12, 1>("SetSpecies", number);
        Tell<14, 1>("SetSkinTone", key);
        Tell<16, 1>("SetHairTone", key);
        Tell<24, 1>("SetPetBodyOption", key);
        Tell<28, 1>("SetSkin", key);
        Tell<30, 1>("SetCategory", low);
        Tell<32, 1>("SetParts", low);
        Tell<34, 2>("SetThumbnailId", [](const uint32_t *a) { return X(a[0]) + "," + X(a[1]); });
        Tell<39, 1>("SetKeepBody", [](const uint32_t *a) { return B(a[0]); });
    }
    template <int S, int Arity, class Fn> void Tell(const char *what, Fn describe)
    {
        On<S, Arity>([this, what, describe](const uint32_t *a) {
            Log(name + "." + what + "(" + describe(a) + ")");
            return 0u;
        });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct DressWorld;
inline DressWorld *gDressWorld = nullptr;

struct DressWorld {
    PanelWorld &world;
    Grid grid;
    Scrollbar pager;
    std::vector<std::unique_ptr<Obj>> controls; // the panel's others
    std::vector<std::unique_ptr<Entry>> entries;
    std::set<uint32_t> imaged; // the entries' indices with an icon
    StringSet strings;
    Obj images{"images"}, body{"body"};
    // The Sim: its look, and what it wears by category and part.
    Key hairTone = MakeKey(1, 0, 0, 0), shownHairTone = MakeKey(1, 0, 0, 0), skinTone = MakeKey(0x51, 0x52, 0x53, 0x54);
    std::map<uint32_t, Key> hair, petOptions;
    std::map<std::pair<uint32_t, uint32_t>, Key> worn;
    bool thumbnailsLoad = true, thumbnailsAreButtons = false; // their windows answer as the button
    int32_t made = 0;
    std::function<void(uint32_t)> tell; // the editor tells its panels of a change
    // The colours the game's hair tones stand for; a tone without one is a player's.
    std::vector<std::unique_ptr<Tone>> tones;
    std::map<const Obj *, Key> colorOfTone;

    DressWorld(PanelWorld &itsWorld, uint32_t gridId, uint32_t pagerId) : world(itsWorld), grid(gridId), pager("pager", pagerId)
    {
        gDressWorld = this;
        world.root.children = {&grid, &pager};
        world.cells.Set(0x10faf70, &body);
        world.cells.Set(0x10cc2d8, &images);
        SetOptions(0);
        // The keys the image's static initialisation makes of their texts (src/app/StaticInitContainers.cpp).
        SetGameKey(0x10dc2f4, MakeKey(6, 0, 0, 0));
        SetGameKey(0x10dc304, MakeKey(5, 0, 0, 0));
        SetUpEditor();
        SetUpCASSystem();
        images.On<3, 5>([this](const uint32_t *a) {
            const Key key = KeyAt(a[0]);
            Log("image of " + KeyText(key) + "," + X(a[1]) + "," + N(a[3]) + "," + N(a[4]));
            if (a[1] != cIGZPersistBufferResource::kIid || !imaged.count(key.instance)) return Put(a[2], nullptr), false;
            difftest::NotCounted quiet;
            const std::string number = N(static_cast<int32_t>(key.instance));
            auto &image = world.Make<Obj>("image " + number);
            auto &buffer = world.Make<Buffer>("picture " + number, 8, 8);
            image.On<4, 2>([&buffer](const uint32_t *b) { return buffer.Query(b[0], b[1]); });
            ++image.refs;
            Put(a[2], &image);
            return true;
        });
        world.findResource = [this](const Key &key) -> Obj * {
            if (key.type == 0x53545223) return &strings;
            for (const auto &entry : entries)
                if (!entry->isUnreadable && Same(entry->base.key, key)) return entry.get();
            return nullptr;
        };
        Watch(grid);
        Watch(pager);
        world.watched.push_back(&strings);
        world.watched.push_back(&images);
    }
    ~DressWorld() { gDressWorld = nullptr; }

    void SetUpEditor()
    {
        Obj &editor = world.editor;
        const auto log = [](const std::string &what) { Log("editor." + what); };
        editor.On<12, 3>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            const auto found = worn.find({a[2], a[1] & 0xff});
            return found != worn.end() && Same(found->second, KeyAt(a[0]));
        });
        editor.On<14, 2>([log](const uint32_t *a) { return log("QueueEvent(" + N(a[0]) + "," + N(a[1]) + ")"), true; });
        editor.On<15, 1>([log](const uint32_t *a) { return log("RecordUndoStep(" + X(a[0]) + ")"), true; });
        editor.On<18, 1>([this, log](const uint32_t *a) {
            log("NotifyComponentChange(" + X(a[0]) + ")");
            if (tell) tell(a[0]);
            return 0u;
        });
        editor.On<32, 1>([this, log](const uint32_t *a) {
            log("SetHairTone(" + KeyText(a[0]) + ")");
            hairTone = shownHairTone = KeyAt(a[0]);
            if (tell) tell(kChangedHairTone);
            return 0u;
        });
        editor.On<33, 0>([this](const uint32_t *) { return U(&hairTone); });
        editor.On<34, 0>([this](const uint32_t *) { return U(&shownHairTone); });
        editor.On<36, 0>([this](const uint32_t *) { return U(&skinTone); });
        editor.On<51, 3>([this, log](const uint32_t *a) {
            log("SetPetBodyOption(" + N(a[0]) + "," + KeyText(a[1]) + "," + B(a[2]) + ")");
            Quietly([this, a] { petOptions[a[0]] = KeyAt(a[1]); });
            return 0u;
        });
        editor.On<52, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            return U(&petOptions[a[0]]);
        });
        editor.On<55, 2>([this, log](const uint32_t *a) {
            log("SetHairKey(" + KeyText(a[0]) + "," + N(a[1]) + ")");
            Quietly([this, a] {
                const Key key = KeyAt(a[0]);
                for (uint32_t i = 0; i < kEveryCategoryIndex; ++i)
                    if (a[1] == i || a[1] == kEveryCategoryIndex) hair[i] = key;
            });
            return 0u;
        });
        editor.On<56, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            return U(&hair[a[0]]);
        });
        editor.On<63, 1>([log](const uint32_t *a) { return log("SetCategory(" + N(a[0]) + ")"), 0u; });
        editor.On<65, 1>([log](const uint32_t *a) { return log("SetAllCategories(" + B(a[0]) + ")"), 0u; });
        editor.On<66, 3>([this, log](const uint32_t *a) {
            log("WearPart(" + KeyText(a[0]) + "," + X(a[1]) + "," + X(a[2] & 0xff) + ")");
            Quietly([this, a] { worn[{a[1], a[2] & 0xff}] = KeyAt(a[0]); });
            return 0u;
        });
        editor.On<67, 1>([log](const uint32_t *a) { return log("SetActiveCategory(" + X(a[0]) + ")"), 0u; });
    }

    void SetUpCASSystem()
    {
        Obj &cas = world.casSystem;
        const auto join = [](const uint32_t *a, std::initializer_list<int> numbers) {
            std::string line;
            for (int i : numbers) line += "," + X(a[i]);
            return line;
        };
        cas.On<22, 7>([this, join](const uint32_t *a) {
            Log("HasFragments(" + KeyOrNull(a[4]) + "," + KeyOrNull(a[5]) + join(a, {0, 1, 2, 3, 6}) + ")");
            for (const auto &entry : entries)
                if (Fits(*entry, a[2], a[3], nullptr)) return true;
            return false;
        });
        cas.On<23, 11>([this, join](const uint32_t *a) {
            Log("QueryFragments(" + NameOf(a[0]) + "," + KeyOrNull(a[4]) + "," + KeyOrNull(a[5]) +
                join(a, {2, 3, 6, 7, 8, 9, 10}) + ")");
            return Give(a[1], [&](const Entry &entry) { return Fits(entry, a[7], a[8], reinterpret_cast<const Key *>(a[5])); });
        });
        cas.On<26, 10>([this, join](const uint32_t *a) {
            Log("GetCosmetics(" + NameOf(a[0]) + "," + KeyOrNull(a[5]) + "," + KeyOrNull(a[6]) + "," + KeyOrNull(a[7]) +
                join(a, {2, 3, 4, 8, 9}) + ")");
            return Give(a[1], [](const Entry &) { return true; }) != 0;
        });
        cas.On<30, 6>([this, join](const uint32_t *a) {
            Log("GetBodyOptions(" + NameOf(a[0]) + join(a, {2, 3, 4, 5}) + ")");
            return Give(a[1], [](const Entry &) { return true; }) != 0;
        });
        world.skins.On<18, 4>([this](const uint32_t *a) {
            // The colour filter keeps the family it looks for after its table.
            const Key family = KeyAt(a[1] + 4);
            for (const auto &tone : tones) {
                if (!Same(tone->family, family)) continue;
                reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->push_back(tone.get());
                break;
            }
            return 0u;
        });
    }
    static bool Fits(const Entry &entry, uint32_t parts, uint32_t categories, const Key *tone)
    {
        const auto &skin = static_cast<const Skin &>(entry);
        return (skin.base.parts & parts) && (skin.category & categories) &&
               (!tone || Same(skin.hairTone, *tone) || Same(skin.hairTone, Key{}));
    }
    template <class Test> uint32_t Give(uint32_t out, Test test)
    {
        uint32_t count = 0;
        for (const auto &entry : entries) {
            if (!test(*entry)) continue;
            reinterpret_cast<CASItemVector *>(out)->push_back(entry->Item());
            ++count;
        }
        return count;
    }

    void SetOptions(uint32_t bits) { world.cells.Set(0x10faf94, bits | 0x1000u); }
    void SetGameKey(uint32_t rva, const Key &key)
    {
        uint32_t words[4];
        std::memcpy(words, &key, sizeof words);
        for (uint32_t i = 0; i < 4; ++i) world.cells.Set(rva + 4 * i, words[i]);
    }
    void AddTone(const Key &tone, const Key &color)
    {
        difftest::NotCounted quiet;
        tones.push_back(std::make_unique<Tone>(N(static_cast<int32_t>(tones.size())), tone));
        Tone *const kept = tones.back().get();
        colorOfTone[kept] = color;
        kept->On<5, 0>([this, kept](const uint32_t *) { return U(&colorOfTone.at(kept)); });
    }

    void Watch(Control &control)
    {
        world.watched.push_back(&control);
        world.watched.push_back(&control.window);
    }
    // More of the panel's script.
    template <class T> T &Keep(std::unique_ptr<T> control)
    {
        T &kept = *control;
        world.watched.push_back(&kept);
        if (static_cast<Obj *>(kept.win) != static_cast<Obj *>(&kept)) world.watched.push_back(kept.win);
        controls.push_back(std::move(control));
        return kept;
    }
    CaptionButton &AddButton(const std::string &label, uint32_t id, Win *in = nullptr)
    {
        difftest::NotCounted quiet;
        CaptionButton &button = Keep(std::make_unique<CaptionButton>(label, id));
        button.window.flags = 3;
        button.window.parent = in;
        (in ? *in : world.root).children.push_back(&button);
        return button;
    }
    Plain &AddWindow(const std::string &label, uint32_t id)
    {
        difftest::NotCounted quiet;
        Plain &window = Keep(std::make_unique<Plain>(label, id));
        window.flags = 3;
        world.root.children.push_back(&window);
        return window;
    }
    void AddCategoryButtons(const std::set<uint32_t> &missing = {})
    {
        const std::pair<const char *, uint32_t> buttons[] = {
            {"everyday", Vanity::kButtonEveryday},   {"formal", Vanity::kButtonFormal},
            {"underwear", Vanity::kButtonUnderwear}, {"sleepwear", Vanity::kButtonSleepwear},
            {"swimwear", Vanity::kButtonSwimwear},   {"athletic", Vanity::kButtonAthletic},
            {"outerwear", Vanity::kButtonOuterwear}, {"allCategories", Vanity::kButtonAllCategories},
            {"oneCategory", Vanity::kButtonOneCategory}};
        for (const auto &[label, id] : buttons)
            if (!missing.count(id)) AddButton(label, id);
    }
    template <class T, class... A> T &Add(uint32_t resource, const Key &family, A... a)
    {
        difftest::NotCounted quiet;
        const auto index = static_cast<uint32_t>(entries.size());
        auto entry = std::make_unique<T>("entry" + N(static_cast<int32_t>(index)), index,
                                         MakeKey(0x0c93e3de, 0x10, index, resource), family, a...);
        T &kept = *entry;
        entries.push_back(std::move(entry));
        for (const Obj *object :
             {static_cast<const Obj *>(&kept), static_cast<const Obj *>(&kept.base), static_cast<const Obj *>(&kept.fragment)})
            world.watched.push_back(object);
        return kept;
    }
};
inline Key FamilyKey(uint32_t index) { return MakeKey(0x1000 + index, 0x2222, 0x3333, 0x44440000 + index); }

// The COM director: descriptions of pictures.
inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]) + "," + X(a[1]));
        if (a[0] != LoggedContext::Context::kClassId) return Put(a[2], nullptr), false;
        return gWorld->Make<LoggedContext>("context" + N(gDressWorld ? gDressWorld->made++ : 0)).Query(a[1], a[2]);
    });
    return com.As<cIGZCOM>();
}
struct ComStand {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    ComStand() { StandCOM(); } // made here, so that no run counts it
};

// ---- the subject in the world ----------------------------------------------------------------------------------------

template <class T> void SetProperty(T &panel, const char *name, const std::string &value)
{
    CallSlot<void>(&panel->mProperties, 1, name, value.c_str());
}
// AddThumbnail is the panels' (tests/ui_ts_uicas_component_items.cpp): here what it is asked for, and a window.
template <class T> void StandInThumbnails(TestSubject<T> &panel, DressWorld &dress)
{
    panel.template On<0, 182, 11>([&dress](const uint32_t *a) {
        Log(std::string("AddThumbnail(") + Text(a[0]) + "," + X(a[1]) + "," + B(a[2]) + "," + B(a[3]) + "," + X(a[4]) + "," +
            NameOf(a[6]) + ",'" + Text(a[7]) + "'," + X(a[8] & 0xffff) + "," + NameOf(a[9]) + "," + B(a[10]) + ")");
        if (!dress.thumbnailsLoad) return Put(a[5], nullptr), 0u;
        const int32_t index = dress.made++;
        auto &made = dress.world.Make<MadeThumbnail>("thumbnail" + N(index), a[1], index % 7);
        made.button.isOn = (a[3] & 0xff) != 0;
        if (dress.thumbnailsAreButtons) Quietly([&] { made.frame.window.faces[kIidButton] = &made.button; });
        ++made.frame.window.refs;
        Put(a[5], &made.frame.window);
        return 0u;
    });
}
// What the panel asks its own window of its children.
template <class T> void PlacePanel(TestSubject<T> &panel, DressWorld &dress)
{
    PanelWorld &world = dress.world;
    panel->mID = 0x4242;
    panel->mFlags |= 1;
    gPanelWindow = U(panel.get());
    panel.template On<0, 38, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], false))); });
    panel.template On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
    panel.template On<0, 45, 3>([&world](const uint32_t *a) {
        return static_cast<uint32_t>(Win::ChildFace(world.root.Find(a[0], true), a[1], a[2]));
    });
    StandInThumbnails(panel, dress);
}
// Placed, with what Init finds, and set up by it.
template <class T> void InitPanel(TestSubject<T> &panel, DressWorld &dress)
{
    PlacePanel(panel, dress);
    Log("init " + N(panel.template CallFace<bool>(kFace, 3, &dress.world.editor)));
}
template <class T> void Send(TestSubject<T> &panel, WindowMessage message)
{
    Log("message " + X(message.id) + "," + X(static_cast<uint32_t>(message.param1)) + ": " +
        N(panel.template Call<bool>(3, &message)));
}
// A press of a button: its handler is asked for by the button's id.
template <class T> void Press(TestSubject<T> &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.template Run<bool>(0x755c58, panel.get(), button)));
}
// A click on a tab of a group: it is chosen and the handlers run.
template <class T> void ClickTab(TestSubject<T> &panel, cTSUITabGroup &tabs, uint32_t id)
{
    Log("tab " + X(id) + ": " + N(panel.template Run<bool>(0x745a28, &tabs, id, 1u, 1u)));
}
template <class T> void OpenPanel(TestSubject<T> &panel) { Log("open " + N(panel.template CallFace<bool>(kFace, 6))); }
template <class T> void ClosePanel(TestSubject<T> &panel) { Log("close " + N(panel.template CallFace<bool>(kFace, 7))); }
// `call` with a panel inside this one, which hears of it too.
template <class T, class Call> void WithInnerPanel(TestSubject<T> &panel, DressWorld &dress, bool ok, Call call)
{
    Quietly([&] {
        auto &inner = dress.world.template Make<InnerPanel>("inner panel");
        inner.ok = ok;
        panel->mPanels.emplace_back(inner.get());
    });
    call();
    Quietly([&] { panel->mPanels.pop_back(); });
}
template <class T> void Notify(TestSubject<T> &panel, uint32_t event)
{
    Log("notify " + X(event));
    WithInnerPanel(panel, *gDressWorld, true, [&] { panel.template CallFace<void>(kFace, 8, event); });
}
template <class T> void AskSelected(TestSubject<T> &panel)
{
    Key key = MakeKey(9, 9, 9, 9);
    const bool found = panel.template CallFace<bool>(kFace, 13, &key);
    Log("selected " + N(found) + ": " + KeyText(key));
}
// Update (slot 5) goes to a panel inside this one too.
template <class T> void UpdatePanel(TestSubject<T> &panel, DressWorld &dress)
{
    WithInnerPanel(panel, dress, false, [&] { Log("update " + N(panel.template CallFace<bool>(kFace, 5, 123u))); });
}

inline void LogItems(const ItemMap &items, int refSlot)
{
    std::map<uint32_t, std::string> lines;
    for (const auto &[id, item] : items) lines[id] = NameOf(U(item.refs[refSlot].Get()));
    for (const auto &line : lines) Log("  item " + X(line.first) + " " + line.second);
}

// Each panel's test file has these for its panel: what it has of its own, in the log, and its groups of tabs.
template <class T> void LogState(T &panel);
template <class T> std::vector<cTSUITabGroup *> TabsOf(T &panel);

// The groups of tabs as Init left them: the ids with a handler, each tab's windows, and which groups the panel asks for a
// button.
template <class T> void LogTabGroups(T &panel)
{
    difftest::NotCounted quiet;
    const auto offsetOf = [&panel](const cTSUITabGroup *tabs) { return X(U(tabs) - U(&panel)); };
    const auto ids = [](const auto &handlers) {
        std::map<uint32_t, bool> sorted;
        for (const auto &[id, handler] : handlers) sorted[id] = handler != nullptr;
        std::string text;
        for (const auto &[id, isSet] : sorted) text += " " + X(id) + (isSet ? "" : " (none)");
        return text;
    };
    const auto list = [](const std::list<uint32_t> &windows) {
        std::string text;
        for (uint32_t id : windows) text += " " + X(id);
        return text;
    };
    for (const cTSUITabGroup *tabs : panel.mTabGroups) Log("asks the tabs +" + offsetOf(tabs));
    for (const cTSUITabGroup *tabs : TabsOf(panel)) {
        Log("tabs +" + offsetOf(tabs) + ": enter" + ids(tabs->mEnterHandlers) + ", leave" + ids(tabs->mLeaveHandlers));
        std::map<uint32_t, const cTSUITabGroup::Tab *> sorted;
        for (const auto &[id, tab] : tabs->mTabs) sorted[id] = &tab;
        for (const auto &[id, tab] : sorted)
            Log("  tab " + X(id) + ": shows" + list(tab->mWindowsToShow) + ", hides" + list(tab->mWindowsToHide));
    }
}

// Compare for a panel of DressWorld: `scenario(panel, dress)`, then the panel is shut down. The world's objects outlive it.
template <class T, class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, uint32_t gridId,
                  uint32_t pagerId, Scenario scenario)
{
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    const ComStand stand;
    std::unique_ptr<DressWorld> dress;
    Compare<T>(ctx, what, expected, [&](TestSubject<T> &panel, PanelWorld &world) {
        Quietly([&] {
            dress.reset();
            dress = std::make_unique<DressWorld>(world, gridId, pagerId);
        });
        scenario(panel, *dress);
        dress->tell = nullptr;
        LogTabGroups(*panel.get());
        Log("shut down " + N(panel.template CallFace<bool>(kFace, 4)));
        LogState(*panel.get());
        // The tab groups hold the panel's window and its buttons until they are shut down.
        std::vector<cTSUITabGroup *> groups;
        Quietly([&] { groups = TabsOf(*panel.get()); });
        for (cTSUITabGroup *tabs : groups) panel.template Run<void>(0x745f39, tabs);
        Quietly([&] { std::vector<cTSUITabGroup *>().swap(groups); });
    });
}

// The factory: the object is on its component face, of the game's size, and ends through its deleting destructor.
// `clear(panel)`: what the original's constructor leaves as the memory had it.
template <class T, class ClearFn> void CheckFactory(difftest::Context &ctx, uint32_t factory, ClearFn clear)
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
        clear(*panel);
        LogState(*panel);
        Log("references " + N(static_cast<int32_t>(panel->mRefCount)) + ", flags " + X(panel->mPanelFlags));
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
// QueryInterface from every face that has one, and the deleting destructor.
template <class T> void CheckLifetime(difftest::Context &ctx, uint32_t ownIid)
{
    const std::string expected = X(ownIid) + " from +0x0: 1, +0x290";
    Compare<T>(ctx, "lifetime", expected, [&](TestSubject<T> &panel, PanelWorld &) {
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        for (uint32_t riid : {ownIid, nTSUICAS::cITSUICASComponent::kIid, 0x1234u})
            for (const PanelFace &face : PanelFacts<T>().faces) {
                if (face.slots < 3) continue;
                uint8_t *out = nullptr;
                const uint32_t before = panel->mRefCount;
                const bool found = panel.template CallFace<bool>(face.offset, 0, riid, &out);
                Log(X(riid) + " from +" + X(face.offset) + ": " + N(found) + ", +" +
                    X(found ? static_cast<uint32_t>(out - start) : 0) + ", " + N(static_cast<int32_t>(panel->mRefCount - before)));
                if (found) panel.template CallFace<uint32_t>(face.offset, 2);
                Log("no place: " + N(riid == ownIid && panel.template CallFace<bool>(face.offset, 0, riid, nullptr)));
            }
        for (uint32_t flags : {0u, 1u, 2u, 3u}) {
            bool freed = false;
            // The heads of an empty object's lists and maps go with the copy; the subject gets new ones.
            Log("returns it " + N(hookedtable::DeleteHeapCopy(panel.get(), sizeof(T), 170, flags, freed)));
            Log("freed " + N(freed));
            panel.Rebuild();
        }
    });
}

// Random choices of a session with a panel.
struct Dice {
    std::mt19937 rng;
    explicit Dice(uint32_t seed) : rng(seed * 7919u + 37u) {}
    uint32_t Below(uint32_t limit) { return rng() % limit; }
    bool Coin() { return Below(2) != 0; }
    template <class T> T OneOf(std::initializer_list<T> values)
    {
        return values.begin()[Below(static_cast<uint32_t>(values.size()))];
    }
};
// How many lines of the log hold each of the texts a test wants to have seen (the original's lines are ours: they were
// compared).
class SeenLines {
public:
    explicit SeenLines(std::initializer_list<const char *> texts) : mTexts(texts) {}
    void Count()
    {
        for (const char *text : mTexts)
            for (const std::string &line : gLog) mCounts[text] += line.find(text) != std::string::npos;
    }
    void Require(difftest::Context &ctx, uint64_t atLeast)
    {
        for (const char *text : mTexts) fuzz::RequireOccurred(ctx, text, mCounts[text], atLeast);
    }

private:
    std::vector<const char *> mTexts;
    std::map<std::string, uint64_t> mCounts;
};

} // namespace panelsc6afx
