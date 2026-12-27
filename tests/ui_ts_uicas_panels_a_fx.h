#pragma once
// The world of the panels that change faces and bodies (tests/ui_ts_uicas_panels_a_*.cpp): the body part system, the
// editor's part in a change, the entries the CAS system finds, the windows of the thumbnails' scripts. On top of the panels'
// world (tests/ui_ts_uicas_component_fx.h).
//
// fakes: cITSCASBodyPartSystem, cITSBodyPartData, cITSPartArchetypeEntry, cITSPartModifierEntry, cITSTextureOverlayEntry,
// cITSMeshOverlayEntry, cIGZWinSlider, cIGZWinGrid, cITSUIThumbnailFactoryCASContext, cITSTradeableRewardsService
#include "ui_ts_uicas_component_panel_fx.h"

#include "cas/cTSBinInfo.h"
#include "cas/cTSBodyPartData.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSPartArchetypeEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZPersistBufferResource.h"
#include "sg/cShape.h"
#include "ts/cTSStringSet.h"
#include "ui/CASPanelParts.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cIGZWinGrid.h"
#include "ui/cIGZWinSlider.h"

#include <bit>
#include <map>
#include <memory>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace panelsafx {

using namespace uipanelfx;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::PartPoint;
using nTSCASCore::PartPointVector;

inline std::string F(float value)
{
    char text[40];
    std::snprintf(text, sizeof text, "%.9g", static_cast<double>(value));
    return text;
}
inline float Float(uint32_t word) { return std::bit_cast<float>(word); }
inline std::string Chars(uint32_t text) { return text ? reinterpret_cast<const char *>(text) : "(null)"; }
inline std::string KeyOrNull(uint32_t key) { return key ? KeyText(key) : "null"; }

// A slot that answers a float, in st0.
template <int S, class I> struct FloatEntry;
template <int S, size_t... I> struct FloatEntry<S, std::index_sequence<I...>> {
    template <size_t> using Word = uint32_t;
    static float __fastcall F(Obj *self, void *, Word<I>... a)
    {
        const uint32_t args[] = {a..., 0};
        return Float(self->on[S](args));
    }
};
template <int S, int Arity, class Fn> void OnFloat(Obj &object, Fn handler)
{
    object.table[S] = reinterpret_cast<void *>(&FloatEntry<S, std::make_index_sequence<Arity>>::F);
    object.on[S] = [handler](const uint32_t *a) { return std::bit_cast<uint32_t>(static_cast<float>(handler(a))); };
}

// An object that says what is done to it.
struct Teller : Obj {
    using Obj::Obj;
    template <int S, int Arity, class Fn> void Tell(const char *what, Fn describe)
    {
        On<S, Arity>([this, what, describe](const uint32_t *a) {
            Log(name + "." + what + "(" + describe(a) + ")");
            return 0u;
        });
    }
};

// ---- windows ---------------------------------------------------------------------------------------------------------

inline uint32_t gPanelWindow = 0; // the panel under test, as the windows' user data

// What the panels ask of a window of a thumbnail besides: a caption that is kept, and a tree to walk.
struct Caption {
    cRZString text;
};
inline void Grow(Win &w, Caption &caption)
{
    w.On<37, 3>([&w](const uint32_t *a) {
        using Visitor = bool(__cdecl *)(void *, uint32_t, void *, uint32_t);
        for (Obj *child : w.children) reinterpret_cast<Visitor>(a[1])(&w, child->win->id, child->win, a[2]);
        return true;
    });
    w.On<89, 0>([&caption](const uint32_t *) { return U(&caption.text); });
    w.On<90, 1>([&w, &caption](const uint32_t *a) {
        Log(w.name + ".SetCaption(" + Text(a[0]) + ")");
        difftest::NotCounted quiet;
        caption.text.Copy(cRZString(Text(a[0])));
        return true;
    });
    w.On<99, 1>([&w](const uint32_t *a) {
        return Log(w.name + ".SetUserData(" + (a[0] == gPanelWindow ? "the panel" : X(a[0])) + ")"), 0u;
    });
}

struct Slider : Control {
    int32_t value = 0, minimum = 0, maximum = 100;
    Caption caption;
    Slider(const std::string &label, uint32_t id) : Control(label, id, cIGZWinSlider::kIID)
    {
        Extend(window);
        Grow(window, caption);
        Get<4>(value);
        On<5, 1>([this](const uint32_t *a) { return Put("SetValue", value, a[0]), true; });
        On<6, 1>([this](const uint32_t *a) { return Put("SetMin", minimum, a[0]), 0u; });
        Get<7>(minimum);
        On<8, 1>([this](const uint32_t *a) { return Put("SetMax", maximum, a[0]), 0u; });
        Get<9>(maximum);
    }
    void Put(const char *what, int32_t &member, uint32_t word)
    {
        member = static_cast<int32_t>(word);
        Log(name + "." + what + "(" + N(member) + ")");
    }
};

// A script's button, whose picture can come from a resource.
struct ItemButton : TabButton {
    Caption caption;
    ItemButton(const std::string &label, uint32_t id) : TabButton(label, id)
    {
        Grow(window, caption);
        On<17, 1>([this](const uint32_t *a) { return Log(name + ".SetImageResource(" + NameOf(a[0]) + ")"), true; });
    }
};
struct Plain : Win {
    Caption caption;
    Plain(const std::string &label, uint32_t windowId) : Win(label, windowId)
    {
        Extend(*this);
        Grow(*this, caption);
    }
};

struct Grid : Control {
    wingrid::CellStyle style{};
    Grid() : Control("grid", nTSUICAS::kItemGrid, kIidGrid)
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
            difftest::NotCounted quiet;
            window.children.push_back(reinterpret_cast<Obj *>(a[2]));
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

// The control set of an item's thumbnail: a frame round a slider (3), buttons (1, 2 and 4) and a picture (6) with outlines
// for the parts of a face. `missing`: the ids of the controls the script does not have, 0 for the frame. In front of them is
// a window with controls of the same ids in it, which only a search below the frame's own children finds.
struct ItemScript : Teller {
    Frame frame;
    Caption caption;
    Slider slider;
    ItemButton button1, button2, button4;
    Picture picture;
    Caption pictureCaption;
    std::vector<std::unique_ptr<Plain>> outlines;
    std::map<uint32_t, Obj *> byId;
    Plain nest;
    Slider nestedSlider;
    ItemButton nestedButton1, nestedButton2, nestedButton4;

    ItemScript(const std::string &label, const std::set<uint32_t> &missing, int32_t size)
        : Teller(label), frame(label + ".frame", 5), slider(label + ".slider", 3), button1(label + ".button1", 1),
          button2(label + ".button2", 2), button4(label + ".button4", 4), picture(label + ".picture", 6),
          nest(label + ".nest", 0x7e57), nestedSlider(label + ".nestedSlider", 3), nestedButton1(label + ".nestedButton1", 1),
          nestedButton2(label + ".nestedButton2", 2), nestedButton4(label + ".nestedButton4", 4)
    {
        Grow(frame.window, caption);
        Grow(picture.window, pictureCaption);
        frame.window.width = 40 + size;
        frame.window.height = 60 + 2 * size;
        for (uint32_t id : {7u, 8u, 9u, 0x10u, 0x11u}) outlines.push_back(std::make_unique<Plain>(label + ".outline" + X(id), id));
        std::vector<Obj *> all = {&slider, &button1, &button2, &button4, &picture};
        for (const auto &outline : outlines) all.push_back(outline.get());
        nest.children = {&nestedSlider, &nestedButton1, &nestedButton2, &nestedButton4};
        frame.window.children.push_back(&nest);
        for (Obj *control : all) {
            if (missing.count(control->win->id)) continue;
            frame.window.children.push_back(control);
            byId[control->win->id] = control->win;
        }
        if (!missing.count(0)) byId[0] = &frame.window;
        faces[cIGZScriptableControlSet::kIID] = this;
        On<7, 1>([this](const uint32_t *a) { return U(Find(byId, a[0])); });
        Tell<9, 1>("SetOwnsWindows", [](const uint32_t *a) { return B(a[0]); });
        for (const Obj *object : {static_cast<const Obj *>(&frame), static_cast<const Obj *>(&frame.window),
                                  static_cast<const Obj *>(&slider), static_cast<const Obj *>(&slider.window),
                                  static_cast<const Obj *>(&button1), static_cast<const Obj *>(&button1.window),
                                  static_cast<const Obj *>(&button2), static_cast<const Obj *>(&button2.window),
                                  static_cast<const Obj *>(&button4), static_cast<const Obj *>(&button4.window),
                                  static_cast<const Obj *>(&picture), static_cast<const Obj *>(&picture.window)})
            gWorld->watched.push_back(object);
        for (const auto &outline : outlines) gWorld->watched.push_back(outline.get());
        for (const Obj *object : {static_cast<const Obj *>(&nest), static_cast<const Obj *>(&nestedSlider),
                                  static_cast<const Obj *>(&nestedSlider.window), static_cast<const Obj *>(&nestedButton1),
                                  static_cast<const Obj *>(&nestedButton1.window), static_cast<const Obj *>(&nestedButton2),
                                  static_cast<const Obj *>(&nestedButton2.window), static_cast<const Obj *>(&nestedButton4),
                                  static_cast<const Obj *>(&nestedButton4.window)})
            gWorld->watched.push_back(object);
    }
};

// What the panel's AddThumbnail makes: a frame round a button, both with the item's id, and the signs on it.
struct MadeThumbnail : Obj {
    Frame frame;
    Caption caption;
    ItemButton button;
    Plain removeSign, disabledSign;
    MadeThumbnail(const std::string &label, uint32_t id, const char *text, int32_t size)
        : Obj(label), frame(label + ".frame", id), button(label + ".button", id), removeSign(label + ".removeSign", 3),
          disabledSign(label + ".disabledSign", 0xaa)
    {
        Grow(frame.window, caption);
        caption.text.Copy(cRZString(text));
        frame.window.width = 30 + size;
        frame.window.height = 20 + size;
        frame.window.children = {&button, &removeSign, &disabledSign};
        for (const Obj *object : {static_cast<const Obj *>(&frame), static_cast<const Obj *>(&frame.window),
                                  static_cast<const Obj *>(&button), static_cast<const Obj *>(&button.window),
                                  static_cast<const Obj *>(&removeSign), static_cast<const Obj *>(&disabledSign)})
            gWorld->watched.push_back(object);
    }
};

// ---- the shapes and the body part system -----------------------------------------------------------------------------

struct PartData : Obj {
    std::map<uint32_t, PartPointVector> points;
    explicit PartData(const std::string &label) : Obj(label)
    {
        faces[nTSCASCore::cITSBodyPartData::kInterfaceId] = this;
        On<12, 2>([this](const uint32_t *a) {
            const auto &given = *reinterpret_cast<const PartPointVector *>(a[1]);
            std::string line = name + ".SetPoints(" + X(a[0]) + ":";
            for (const PartPoint &point : given) line += " " + F(point.mXyz[0]) + "," + F(point.mXyz[1]) + "," + F(point.mXyz[2]);
            Log(line + ")");
            difftest::NotCounted quiet;
            points[a[0]] = given;
            return 0u;
        });
        On<13, 1>([this](const uint32_t *a) {
            const auto found = points.find(a[0]);
            return found != points.end() ? U(&found->second) : 0u;
        });
        On<15, 5>([](const uint32_t *a) { return MakeId(a[0], a[1] & 0xff, a[2] & 0xff, a[3], (a[4] & 0xff) != 0); });
        On<18, 0>([this](const uint32_t *) {
            Log(name + ".Clear");
            difftest::NotCounted quiet;
            points.clear();
            return 0u;
        });
    }
    // As cTSBodyPartData::MakeId (0xcfa220), whose last argument is a bool.
    static uint32_t MakeId(uint32_t kind, uint32_t gender, uint32_t level, uint32_t part, bool youngAdultAsAdult)
    {
        if (youngAdultAsAdult && kind == 7) kind = 3;
        return part << 24 | level << 16 | gender << 8 | (kind & 0xff);
    }
};

struct BodyParts : Obj {
    bool hasText = true;
    std::string text;                     // the regions the last changes were for
    std::map<std::string, float> weights; // of the morphs and the named weights
    std::map<std::string, float> saved;
    std::set<std::string> applied; // overlays
    Key skinTone = MakeKey(0x51, 0x52, 0x53, 0x54), hairTone = MakeKey(0x61, 0x62, 0x63, 0x64);
    nTSCASCore::IdVector parts;
    std::vector<int32_t> levels{0, 1};
    bool hasAllLevels = true;
    uint32_t irregular = 0; // a seed for shapes that lack a part or have another number of points; 0 for none
    uint32_t kind = 0, gender = 0;
    uint32_t fills = 0;
    Obj part{"part"};
    std::function<void()> duringMorph; // while a weight changes

    BodyParts() : Obj("body")
    {
        parts = {1, 5};
        part.On<56, 1>([this](const uint32_t *a) {
            auto &out = *reinterpret_cast<nGZSceneGraph::ShapeLodVector *>(a[0]);
            out.assign(levels.begin(), levels.end());
            return static_cast<uint32_t>(levels.size());
        });
        On<5, 2>([](const uint32_t *a) { return Say("ImportPartData(" + NameOf(a[0]) + "," + Chars(a[1]) + ")"); });
        On<11, 0>([this](const uint32_t *) { return hasText ? U(text.c_str()) : 0u; });
        On<12, 1>([this](const uint32_t *a) {
            Quietly([this] { saved = weights; });
            return Say("SaveSnapshot(" + N(static_cast<int32_t>(a[0])) + ")");
        });
        On<13, 1>([this](const uint32_t *a) {
            Quietly([this] { weights = saved; });
            return Say("RestoreSnapshot(" + N(static_cast<int32_t>(a[0])) + ")"), true;
        });
        On<14, 1>([](const uint32_t *a) { return Say("PopEntry(" + N(a[0]) + ")"); });
        On<21, 2>([](const uint32_t *a) { return Say("VisitIds(" + N(a[0]) + "," + N(a[1]) + ")"); });
        On<22, 6>([](const uint32_t *a) {
            return Say("ApplyAll(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," + N(a[4]) + "," + N(a[5]) + ")");
        });
        On<23, 4>([this](const uint32_t *a) {
            kind = a[0], gender = a[1];
            return Say("ApplyAllPasses(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[3]) + ")");
        });
        On<30, 1>([this](const uint32_t *a) {
            Say("ApplyToAllParts(" + NameOf(a[0]) + ")");
            Quietly([this, a] { Fill(*reinterpret_cast<PartData *>(a[0])); });
            return 1u;
        });
        On<37, 3>([](const uint32_t *a) { return Say("ApplyPartGuid(" + KeyText(a[0]) + "," + B(a[1]) + "," + B(a[2]) + ")"); });
        On<38, 3>([this](const uint32_t *a) {
            Quietly([this, a] {
                if (a[1]) applied.insert(Chars(a[0]));
                else applied.erase(Chars(a[0]));
            });
            return Say("ApplyGuidText(" + Chars(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
        });
        On<40, 3>([this](const uint32_t *a) {
            kind = a[0], gender = a[1];
            difftest::NotCounted quiet;
            return applied.count(Chars(a[2])) != 0 ? 0x100u : 0u;
        });
        On<47, 1>([this](const uint32_t *a) {
            Quietly([this, a] { text = Chars(a[0]); });
            hasText = true;
            return Say("PushKind0(" + Chars(a[0]) + ")");
        });
        On<48, 3>([this](const uint32_t *a) {
            Quietly([this, a] { weights[Chars(a[0])] += Float(a[1]); });
            Say("AddMorph(" + Chars(a[0]) + "," + F(Float(a[1])) + "," + N(a[2] & 0xff) + ")");
            if (duringMorph) duringMorph();
            return 0u;
        });
        On<49, 2>([this](const uint32_t *a) {
            Quietly([this, a] { weights[Chars(a[0])] += Float(a[1]); });
            return Say("AddNamedWeight(" + Chars(a[0]) + "," + F(Float(a[1])) + ")");
        });
        OnFloat<50, 2>(*this, [this](const uint32_t *a) { return Weight(Chars(a[0])); });
        OnFloat<51, 1>(*this, [this](const uint32_t *a) { return Weight(Chars(a[0])); });
        On<52, 3>([this](const uint32_t *a) {
            Say("GetPart(" + N(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")");
            return U(&part);
        });
        On<55, 0>([this](const uint32_t *) { return U(&skinTone); });
        Get<69>(hasAllLevels);
        On<73, 0>([this](const uint32_t *) { return U(&parts); });
        On<75, 0>([this](const uint32_t *) { return U(&hairTone); });
        On<85, 2>([](const uint32_t *a) { return Report("vertices of " + Chars(a[0]), a[1]); });
        On<86, 3>([](const uint32_t *a) { return Report("vertices of " + Chars(a[0]) + " side " + N(a[1]), a[2]); });
        On<87, 2>([](const uint32_t *a) { return Report("masks of " + Chars(a[0]), a[1]); });
    }
    static uint32_t Say(const std::string &what) { return Log("body." + what), 0u; }
    static uint32_t Report(const std::string &what, uint32_t out)
    {
        reinterpret_cast<cIGZString *>(out)->Copy(cRZString("<" + what + ">"));
        return 0;
    }
    template <class Fn> static void Quietly(Fn change)
    {
        difftest::NotCounted quiet;
        change();
    }
    float Weight(const std::string &family) const
    {
        difftest::NotCounted quiet;
        const auto found = weights.find(family);
        return found != weights.end() ? found->second : 0.0f;
    }
    // The body's points: each has moved with the weights.
    void Fill(PartData &target)
    {
        float moved = 0.0f;
        for (const auto &weight : weights) moved += weight.second;
        ++fills;
        for (uint32_t itsPart : parts)
            for (int32_t level : levels)
                for (uint32_t itsKind = 0; itsKind < 8; ++itsKind)
                    for (uint32_t itsGender = 0; itsGender < 2; ++itsGender) {
                        const uint32_t chance = irregular * 2654435761u * (fills * 31 + itsPart * 7 + static_cast<uint32_t>(level) + 1) >> 24;
                        if (irregular && chance % 6 == 0) continue;
                        PartPointVector &points = target.points[PartData::MakeId(itsKind, itsGender, static_cast<uint32_t>(level), itsPart, false)];
                        points.clear();
                        const uint32_t count = irregular && chance % 6 == 1 ? 3 : 2;
                        for (uint32_t i = 0; i < count; ++i) {
                            const float at = static_cast<float>(itsPart * 10 + static_cast<uint32_t>(level) * 3 + i) * 0.37f;
                            points.push_back({{at + moved * 0.31f, at * 0.5f - moved * 0.17f, static_cast<float>(itsKind) + moved}});
                        }
                    }
    }
};

// ---- what the CAS system finds ---------------------------------------------------------------------------------------

struct ItemFragment : Obj {
    Key key, strings = MakeKey(0x53545223, 0xe2, 0xe3, 0xe4), bin, object = MakeKey(0xac598eac, 0xa2, 0xa3, 0xa4), icon;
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
        On<27, 0>([](const uint32_t *) { return 0x5a5a0004u; });
    }
};

// What every entry has of cITSSkinEntryBase.
struct SkinBase : Obj {
    Key key, family;
    std::string label;
    uint32_t type = 0, product = 0, ages = 0xff, genders = 3, species = 1, parts = 1;
    SkinBase(const std::string &itsLabel, const Key &itsKey, const Key &itsFamily)
        : Obj(itsLabel), key(itsKey), family(itsFamily), label(itsLabel + "'s name")
    {
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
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
    std::unique_ptr<ItemFragment> fragment;
    int refSlot;
    bool isMissing = false, hasFragment = true; // the item comes without it, or without its fragment
    bool isUnreadable = false;                  // no resource has its key
    Entry(const std::string &label, uint32_t index, const Key &key, const Key &family, int itsRefSlot)
        : Obj(label), base(label + ".base", key, family), fragment(std::make_unique<ItemFragment>(label + ".fragment", index)),
          refSlot(itsRefSlot)
    {
        On<3, 0>([this](const uint32_t *) { return U(&base); });
    }
    Obj *Referred() { return refSlot == CASItem::kRefOverlay ? &base : static_cast<Obj *>(this); }
    CASItem Item()
    {
        CASItem item;
        if (hasFragment) item.refs[CASItem::kRefFragment].Assign(fragment->As<cIGZUnknown>());
        if (!isMissing) item.refs[refSlot].Assign(Referred()->As<cIGZUnknown>());
        item.flag = false;
        return item;
    }
};

struct Archetype : Entry {
    Archetype(const std::string &label, uint32_t index, const Key &key, const Key &family)
        : Entry(label, index, key, family, CASItem::kRefArchetype)
    {
        faces[nTSCASCore::cITSPartArchetypeEntry::kInterfaceId] = this;
        On<6, 0>([this](const uint32_t *) { return U(&base.family); });
    }
};

struct Modifier : Entry {
    uint32_t group = 0, range = 3, images[2] = {0, 0};
    float positiveLimit = 1.0f, negativeLimit = -1.0f;
    Modifier(const std::string &label, uint32_t index, const Key &key, const Key &family)
        : Entry(label, index, key, family, CASItem::kRefModifier)
    {
        faces[nTSCASCore::cITSPartModifierEntry::kInterfaceId] = this;
        Get<6>(group);
        On<9, 0>([this](const uint32_t *) { return 0x5a5a0000u | range; });
        On<10, 0>([this](const uint32_t *) { return U(&base.family); });
        On<12, 1>([this](const uint32_t *a) { return images[a[0] & 1]; });
        OnFloat<15, 0>(*this, [this](const uint32_t *) { return positiveLimit; });
        OnFloat<16, 0>(*this, [this](const uint32_t *) { return negativeLimit; });
    }
};

// An overlay is painted (a texture) or worn (a mesh); `kind` 2 is neither.
struct Overlay : Entry {
    enum Kind { kTexture, kMesh, kNeither };
    uint32_t subtype = 1, layer = 0, category = 0;
    Key hairTone = MakeKey(0x71, 0x72, 0x73, 0x74);
    Overlay(const std::string &label, uint32_t index, const Key &key, const Key &family, Kind kind)
        : Entry(label, index, key, family, CASItem::kRefOverlay)
    {
        Get<4>(subtype);
        On<5, 0>([this](const uint32_t *) { return U(&base.family); });
        if (kind == kTexture) {
            base.faces[nTSCASCore::cITSTextureOverlayEntry::kInterfaceId] = this;
            base.type = nTSCASCore::cTSTextureOverlayEntry::kSkinTypeTextureOverlay;
            Get<7>(layer);
            On<9, 0>([this](const uint32_t *) { return U(&hairTone); });
            On<13, 0>([this](const uint32_t *) { return 0x5a5a0000u | category; });
        } else if (kind == kMesh) {
            base.faces[nTSCASCore::cITSMeshOverlayEntry::kInterfaceId] = this;
            base.type = nTSCASCore::cTSMeshOverlayEntry::kSkinTypeMeshOverlay;
            Get<6>(layer);
            On<8, 0>([this](const uint32_t *) { return U(&hairTone); });
            On<10, 0>([this](const uint32_t *) { return 0x5a5a0000u | category; });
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
struct LoggedContext : Teller {
    static constexpr uint32_t kClass = 0x4c7eada6, kIid = 0x4c7eadaa;
    Key cacheKey{};
    explicit LoggedContext(const std::string &label) : Teller(label)
    {
        faces[kIid] = this;
        const auto number = [](const uint32_t *a) { return N(a[0]); };
        const auto key = [](const uint32_t *a) { return KeyText(a[0]); };
        Tell<4, 1>("SetFraming", number);
        Tell<6, 1>("SetSubject", number);
        Tell<8, 1>("SetAge", number);
        Tell<10, 1>("SetGender", number);
        Tell<12, 1>("SetSpecies", number);
        Tell<14, 1>("SetSkinTone", key);
        Tell<16, 1>("SetHairTone", key);
        Tell<22, 1>("SetMorphName", [](const uint32_t *a) { return Chars(a[0]); });
        Tell<26, 1>("SetOverlayFamily", key);
        Tell<28, 1>("SetSkin", key);
        Tell<30, 1>("SetCategory", [](const uint32_t *a) { return X(a[0] & 0xffff); });
        Tell<32, 1>("SetParts", [](const uint32_t *a) { return X(a[0] & 0xffff); });
        Tell<34, 2>("SetThumbnailId", [](const uint32_t *a) { return X(a[0]) + "," + X(a[1]); });
        On<35, 0>([this](const uint32_t *) { return U(&cacheKey); });
        Tell<36, 1>("SetCacheKey", key);
        Tell<38, 2>("SetDefaultParts", [](const uint32_t *a) { return X(a[0]) + "," + X(a[1]); });
        Tell<39, 1>("SetKeepBody", [](const uint32_t *a) { return B(a[0]); });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct CasWorld;
inline CasWorld *gCasWorld = nullptr;

struct CasWorld {
    PanelWorld &world;
    BodyParts body;
    Grid grid;
    Scrollbar pager{"pager", nTSUICAS::kItemScrollbar};
    Win editorWindow{"editorWindow", 0x9001};
    Obj *shownEditorWindow = &editorWindow;
    Obj clock{"clock"}, images{"images"}, rewards{"rewards"};
    Obj *rewardsObj = &rewards;
    StringSet strings;
    std::vector<std::unique_ptr<Entry>> entries;
    std::map<std::string, std::unique_ptr<Obj>> bins;
    std::map<std::string, std::vector<size_t>> inBin; // which entries a bin has; all without
    std::set<uint32_t> missingControls;               // of the thumbnails' scripts
    std::set<uint32_t> rewarded, imaged;              // the fragments' indices with a reward and with a picture of their own
    Key skinTone = MakeKey(0x91, 0x92, 0x93, 0x94);
    uint32_t allowedParts = 1, now = 1000;
    bool scriptsLoad = true, everyCategory = false, makesContexts = true;
    int32_t made = 0;
    std::map<uint32_t, SimOverlayKeys> worn;
    std::function<void(uint32_t)> tell; // the editor tells its panels of a change

    explicit CasWorld(PanelWorld &itsWorld) : world(itsWorld)
    {
        gCasWorld = this;
        world.root.children = {&grid, &pager};
        Extend(editorWindow);
        SetServiceCells();
        clock.faces[cIGZTimerService::kIid] = &clock;
        clock.Get<3>(now);
        const Handler findService = world.framework.on[5];
        world.framework.On<5, 3>([this, findService](const uint32_t *a) {
            return a[0] == cGZTimerService::kServiceId ? static_cast<uint32_t>(clock.Query(a[1], a[2])) : findService(a);
        });
        world.winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + NameOf(a[0]) + ")"), 0u; });

        Obj &editor = world.editor;
        editor.faces[kIidWin] = nullptr;
        editor.On<4, 0>([](const uint32_t *) { return Log("editor.DressModel"), 0u; });
        editor.On<15, 1>([](const uint32_t *a) { return Log("editor.RecordUndoStep(" + X(a[0]) + ")"), true; });
        editor.On<18, 1>([this](const uint32_t *a) {
            Log("editor.NotifyComponentChange(" + X(a[0]) + ")");
            if (tell) tell(a[0]);
            return 0u;
        });
        editor.On<19, 0>([](const uint32_t *) { return Log("editor.ApplyBodyToModel"), 0u; });
        editor.Get<29>(allowedParts);
        editor.On<36, 0>([this](const uint32_t *) { return U(&skinTone); });
        editor.On<37, 1>([](const uint32_t *a) { return Log("editor.SetEyeColor(" + KeyText(a[0]) + ")"), 0u; });
        editor.On<58, 6>([this](const uint32_t *a) {
            Log("editor.SetOverlayKey(" + KeyText(U(a)) + "," + X(a[4]) + "," + X(a[5]) + ")");
            difftest::NotCounted quiet;
            worn[a[5]][a[4]] = *reinterpret_cast<const Key *>(a);
            return 0u;
        });
        editor.On<59, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            SimOverlayKeys &keys = worn[a[0]];
            // 0x5fbb53 compares what the head node has for a key (+0x14) when a layer is missing: nothing, here.
            uint8_t *head;
            std::memcpy(&head, &keys, sizeof head);
            std::memset(head + 0x10, 0, 4 + sizeof(Key));
            return U(&keys);
        });
        editor.Get<64>(everyCategory);
        editor.On<78, 0>([this](const uint32_t *) { return U(shownEditorWindow); });

        Obj &cas = world.casSystem;
        cas.On<19, 3>([this](const uint32_t *a) {
            Log("FindBin(" + Chars(a[0]) + "," + X(a[1]) + ")");
            const auto found = bins.find(Chars(a[0]));
            if (found == bins.end()) return vacdlg::Put(a[2], nullptr), false;
            ++found->second->refs;
            vacdlg::Put(a[2], found->second.get());
            return true;
        });
        cas.On<26, 10>([this](const uint32_t *a) {
            std::string line = "GetCosmetics(" + NameOf(a[0]);
            for (int i = 2; i < 5; ++i) line += "," + X(a[i]);
            for (int i = 5; i < 8; ++i) line += "," + KeyOrNull(a[i]);
            return Give(line + "," + X(a[8]) + "," + X(a[9]) + ")", a);
        });
        cas.On<27, 5>([this](const uint32_t *a) {
            return Give("GetArchetypes(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")", a);
        });
        cas.On<28, 5>([this](const uint32_t *a) {
            return Give("GetModifiers(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + ")", a);
        });

        world.skins.On<21, 4>([this](const uint32_t *a) {
            // The overlay filter from behind its +0x54 face: the criteria, the family, and the two tones after the face.
            const auto *const filter = reinterpret_cast<const uint8_t *>(a[1]) - 0x54;
            const auto word = [filter](size_t at) {
                uint32_t value;
                std::memcpy(&value, filter + at, sizeof value);
                return value;
            };
            std::string line = "find overlays:";
            for (size_t at = 0x08; at < 0x24; at += 4) line += " " + X(word(at));
            for (size_t at : {0x24, 0x58, 0x68}) line += " " + KeyText(U(filter + at));
            Log(line + ", name '" + Text(U(filter + 0x34)) + "', " + B(a[2]) + "," + N(static_cast<int32_t>(a[3])));
            const Key family = *reinterpret_cast<const Key *>(filter + 0x24);
            for (const auto &entry : entries)
                if (std::memcmp(&entry->base.family, &family, sizeof family) == 0)
                    reinterpret_cast<nTSCASCore::SkinPtrVector *>(a[0])->push_back(&entry->base);
            return 0u;
        });

        images.On<3, 5>([this](const uint32_t *a) {
            const Key &key = *reinterpret_cast<const Key *>(a[0]);
            Log("image of " + KeyText(key) + "," + X(a[1]) + "," + N(a[3]) + "," + N(a[4]));
            if (a[1] != cIGZPersistBufferResource::kIid || !imaged.count(key.instance)) return vacdlg::Put(a[2], nullptr), false;
            difftest::NotCounted quiet;
            auto &image = world.Make<Obj>("image " + N(static_cast<int32_t>(key.instance)));
            auto &buffer = world.Make<Buffer>("picture " + N(static_cast<int32_t>(key.instance)), 8, 8);
            image.On<4, 2>([&buffer](const uint32_t *b) { return buffer.Query(b[0], b[1]); });
            ++image.refs;
            vacdlg::Put(a[2], &image);
            return true;
        });
        rewards.On<8, 1>([this](const uint32_t *a) { return rewarded.count(reinterpret_cast<const Key *>(a[0])->instance) != 0; });

        world.script = [this]() -> Obj * {
            if (!scriptsLoad) return nullptr;
            const int32_t index = made++;
            return &world.Make<ItemScript>("script" + N(index), missingControls, index);
        };
        world.findResource = [this](const Key &key) -> Obj * {
            if (key.type == 0x53545223) return &strings;
            for (const auto &entry : entries)
                if (!entry->isUnreadable && std::memcmp(&entry->base.key, &key, sizeof key) == 0)
                    return entry->refSlot == CASItem::kRefOverlay ? &entry->base : static_cast<Obj *>(entry.get());
            return nullptr;
        };
        world.Text_(0x7f549c7f, 0x87, 0x19, "take them off");
        for (const char *name : {"bin", "pack", "jewels"}) bins[name] = std::make_unique<Obj>(std::string("bin '") + name + "'");
        for (const Obj *object :
             {static_cast<const Obj *>(&body), static_cast<const Obj *>(&grid), static_cast<const Obj *>(&grid.window),
              static_cast<const Obj *>(&pager), static_cast<const Obj *>(&pager.window), static_cast<const Obj *>(&editorWindow),
              static_cast<const Obj *>(&clock), static_cast<const Obj *>(&images), static_cast<const Obj *>(&rewards),
              static_cast<const Obj *>(&strings), static_cast<const Obj *>(bins["bin"].get()),
              static_cast<const Obj *>(bins["pack"].get()), static_cast<const Obj *>(bins["jewels"].get())})
            world.watched.push_back(object);
    }
    ~CasWorld() { gCasWorld = nullptr; }
    void SetServiceCells()
    {
        world.cells.Set(0x10faf70, &body);
        world.cells.Set(0x10cc2d8, &images);
        world.cells.Set(0x10faf90, rewardsObj);
        world.cells.Set(0x10faf94, 0x1000u);
    }
    void SetOptions(uint32_t bits) { world.cells.Set(0x10faf94, bits | 0x1000u); }

    // The entries of the bin asked for.
    bool Give(const std::string &what, const uint32_t *a)
    {
        Log(what);
        const auto bin = a[0] ? inBin.find(BinName(a[0])) : inBin.end();
        for (size_t i = 0; i < entries.size(); ++i) {
            if (bin != inBin.end() && std::find(bin->second.begin(), bin->second.end(), i) == bin->second.end()) continue;
            reinterpret_cast<CASItemVector *>(a[1])->push_back(entries[i]->Item());
        }
        return true;
    }
    std::string BinName(uint32_t bin) const
    {
        for (const auto &known : bins)
            if (U(known.second.get()) == bin) return known.first;
        return "";
    }
    template <class T, class... A> T &Add(const Key &family, A... a)
    {
        difftest::NotCounted quiet;
        const auto index = static_cast<uint32_t>(entries.size());
        auto entry = std::make_unique<T>("entry" + N(static_cast<int32_t>(index)), index, MakeKey(0x8c93e35c, 0x10, index, 0x30), family, a...);
        T &kept = *entry;
        entries.push_back(std::move(entry));
        for (const Obj *object : {static_cast<const Obj *>(&kept), static_cast<const Obj *>(&kept.base),
                                  static_cast<const Obj *>(kept.fragment.get())})
            world.watched.push_back(object);
        return kept;
    }
};
inline Key FamilyKey(uint32_t index) { return MakeKey(0x1000 + index, 0x2222, 0x3333, 0x44440000 + index); }
inline std::string FamilyName(uint32_t index) { return nTSUICAS::KeyText(FamilyKey(index)).ToChar(); }

// The COM director: descriptions of pictures and shapes.
inline cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]) + "," + X(a[1]));
        Obj *made = nullptr;
        const std::string number = N(gCasWorld ? gCasWorld->made++ : 0);
        if (a[0] == LoggedContext::kClass) made = &gWorld->Make<LoggedContext>("context" + number);
        if (a[0] == nTSCASCore::cTSBodyPartData::kResourceType) made = &gWorld->Make<PartData>("shape" + number);
        if (!made) return Put(a[2], nullptr), false;
        return made->Query(a[1], a[2]);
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
// What the panel asks its own window of its children.
template <class T> void PlacePanel(TestSubject<T> &panel, CasWorld &cas)
{
    PanelWorld &world = cas.world;
    panel->mID = 0x4242;
    panel->mFlags |= 1;
    gPanelWindow = U(panel.get());
    panel.template On<0, 38, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], false))); });
    panel.template On<0, 39, 1>([&world](const uint32_t *a) { return U(Win::WindowOf(world.root.Find(a[0], true))); });
    panel.template On<0, 45, 3>([&world](const uint32_t *a) {
        return static_cast<uint32_t>(Win::ChildFace(world.root.Find(a[0], true), a[1], a[2]));
    });
}
// Placed, with what Init finds, and set up by it.
template <class T> void InitPanel(TestSubject<T> &panel, CasWorld &cas)
{
    PlacePanel(panel, cas);
    Log("init " + N(panel.template CallFace<bool>(kFace, 3, &cas.world.editor)));
}
template <class T> void Send(TestSubject<T> &panel, uint32_t id, uint32_t param1, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message = Message(id, param1, param2, param3);
    Log("message " + X(param1) + "," + X(param2) + ": " + N(panel.template Call<bool>(3, &message)));
}
// A press of a button: its handler is asked for by the button's id.
template <class T> void Press(TestSubject<T> &panel, uint32_t button)
{
    Log("button " + X(button) + ": " + N(panel.template Run<bool>(0x755c58, panel.get(), button)));
}
inline void LogWindows(const nTSUICAS::ItemWindows &windows)
{
    difftest::NotCounted quiet;
    std::map<uint32_t, std::string> lines;
    for (const auto &[id, item] : windows)
        lines[id] = NameOf(U(item.mWindow)) + " " + F(item.mMinimum) + " " + F(item.mMaximum) + " " + F(item.mWeight) + " " +
                    N(item.mIsTwoSided);
    for (const auto &line : lines) Log("  window " + X(line.first) + " " + line.second);
}
inline std::string Position(const nTSUICAS::SliderPosition &position)
{
    return N(position.mValue) + " in " + N(position.mMinimum) + ".." + N(position.mMaximum);
}

// Update (slot 5) goes to a panel inside this one too.
template <class T> void UpdateWithInnerPanel(TestSubject<T> &panel, CasWorld &cas)
{
    {
        difftest::NotCounted quiet;
        Obj &inner = cas.world.Make<Obj>("inner panel");
        inner.On<5, 1>([](const uint32_t *a) { return Log("inner panel updated at " + X(a[0])), Al(true); });
        panel->mPanels.emplace_back(inner.As<nTSUICAS::cITSUICASComponent>());
    }
    Log("update " + N(panel.template CallFace<bool>(kFace, 5, 123u)));
    difftest::NotCounted quiet;
    panel->mPanels.clear();
}

// What a panel has of its own, in the log; each panel's test file has its own.
template <class T> void LogState(T &panel);

// Compare for a panel of CasWorld: `scenario(panel, cas)`, then the panel is shut down. The world's objects outlive it.
template <class T, class Scenario>
void ComparePanel(difftest::Context &ctx, const std::string &what, const std::string &expected, Scenario scenario)
{
    const svcfx::AllocatorScope allocator; // what the world holds of it goes last
    const ComStand stand;
    std::unique_ptr<CasWorld> cas;
    Compare<T>(ctx, what, expected, [&](TestSubject<T> &panel, PanelWorld &world) {
        {
            difftest::NotCounted quiet;
            cas = std::make_unique<CasWorld>(world);
        }
        gCasWorld = cas.get();
        scenario(panel, *cas);
        cas->tell = nullptr;
        Log("shut down " + N(panel.template CallFace<bool>(kFace, 4)));
        LogState(*panel.get());
        // The tab group holds the panel's window and its buttons until it is shut down.
        panel.template Run<void>(0x745f39, &panel->mTabs);
    });
}

// The factory: the object is on its component face, of the game's size, and ends through its deleting destructor.
// `log(panel)`: its state; `clear(panel)`: what the original's constructor leaves as the memory had it.
template <class T, class LogFn, class ClearFn>
void CheckFactory(difftest::Context &ctx, uint32_t factory, LogFn log, ClearFn clear)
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
        log(*panel);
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
// QueryInterface from every face, and the deleting destructor.
template <class T> void CheckLifetime(difftest::Context &ctx, uint32_t ownIid, uint32_t componentSlot)
{
    Compare<T>(ctx, "lifetime", X(ownIid) + " from +0x0: 1, +0x290", [&](TestSubject<T> &panel, PanelWorld &) {
        const auto *const start = reinterpret_cast<const uint8_t *>(panel.get());
        Log("component +" + X(static_cast<uint32_t>(panel.template CallFace<uint8_t *>(0x290, componentSlot) - start)));
        for (uint32_t riid : {ownIid, nTSUICAS::cITSUICASComponent::kIid, 0x1234u})
            for (uint32_t face : {0u, 0xf8u, kFace, 0x16cu, 0x290u}) {
                uint8_t *out = nullptr;
                const uint32_t before = panel->mRefCount;
                const bool found = panel.template CallFace<bool>(face, 0, riid, &out);
                Log(X(riid) + " from +" + X(face) + ": " + N(found) + ", +" + X(found ? static_cast<uint32_t>(out - start) : 0) +
                    ", " + N(static_cast<int32_t>(panel->mRefCount - before)));
                if (found) panel.template CallFace<uint32_t>(face, 2);
                Log("no place: " + N(riid == ownIid && panel.template CallFace<bool>(face, 0, riid, nullptr)));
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

} // namespace panelsafx
