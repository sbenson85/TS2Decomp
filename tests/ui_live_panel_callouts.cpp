// Differential tests for the callouts over the live panel's bars (docs/subsystems/ui-game.md, "The callouts over the live
// panel's bars"):
//   - cTSWinProcAspirationScorePopup (0xc0 bytes, vtable 0xdf80a4, +8 0xdf8120, +0x90 0xdf8178)
//   - cTSWinProcInfluenceScorePopup (0xb8 bytes, vtable 0xdf81a0, +8 0xdf821c, +0x90 0xdf8274)
//   - cTSWinProcLTAScorePopup (0xc0 bytes, vtable 0xdf8398, +8 0xdf8418, +0x90 0xdf8470)
//   - cTSWinProcMoodPopup (0xa8 bytes, vtable 0xdf829c, +8 0xdf8318, +0x90 0xdf8370)
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with a selected Sim, the Sim's lifetime want and the
// callout's window. Every text the four may load is there and names itself, so the log shows which one was taken. The
// layout of the base class (0x74904d) has tests of its own; a line of the log stands for it.
//
// Narrowings:
//   - 0x759871, 0x7598b1, 0x7598f1, 0x759962: a new callout's measures are not compared: the originals leave them unset
//     (their only stores of numbers are the script's, at 0x75988d, 0x7598cd, 0x75994e and 0x7599b3). Where the attach
//     functions skip one for want of a window (0x75cde5, 0x75d25c, 0x75d335), both sides start from zeroed memory.
//   - 0x75a5be: a script with the panel of the lifetime want (0xa00a) has its heading (0xa009) too: 0x75ae13 asks the
//     heading for its window unchecked.
//   - 0x75c40b, 0x75c6d9: a script has the five texts the callout keeps: 0x75c623 and 0x75ca90 set the captions
//     unchecked.
//   - 0x75c40b: the original also loads the text 0xbb41/0x1b and does not use it (0x75c455); no text is missing here, so
//     the log would not show it.
// testselect: src/ui/CalloutParts.size.cpp
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ts/cTSWantInstance.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSWinProcAspirationScorePopup.h"
#include "ui/cTSWinProcInfluenceScorePopup.h"
#include "ui/cTSWinProcLTAScorePopup.h"
#include "ui/cTSWinProcMoodPopup.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace invfx {

using Aspiration = cTSWinProcAspirationScorePopup;
using Influence = cTSWinProcInfluenceScorePopup;
using Lifetime = cTSWinProcLTAScorePopup;
using Mood = cTSWinProcMoodPopup;

template <class T> Facts CalloutFacts(uint32_t constructor, uint32_t destructor, const uint8_t *ourMake, size_t slots)
{
    return {T::kSize, constructor, destructor, true, ourMake,
            {{0, T::kOriginalVTable, slots}, {8, T::kOriginalPopupVTable, 21}, {0x90, T::kOriginalFaceVTable, 4}}};
}
template <> const Facts &FactsFor<Aspiration>()
{
    static const Facts facts =
        CalloutFacts<Aspiration>(0x759871, 0x759a17, &cTSWinProcAspirationScorePopup_Constructor, 30);
    return facts;
}
template <> const Facts &FactsFor<Influence>()
{
    static const Facts facts = CalloutFacts<Influence>(0x7598b1, 0x759a33, &cTSWinProcInfluenceScorePopup_Constructor, 30);
    return facts;
}
template <> const Facts &FactsFor<Lifetime>()
{
    static const Facts facts = CalloutFacts<Lifetime>(0x7598f1, 0x759a4f, &cTSWinProcLTAScorePopup_Constructor, 31);
    return facts;
}
template <> const Facts &FactsFor<Mood>()
{
    static const Facts facts = CalloutFacts<Mood>(0x759962, 0x759af7, &cTSWinProcMoodPopup_Constructor, 30);
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcAspirationScorePopup+0", Aspiration::kOriginalVTable, &Aspiration::OwnVTable},
    {"cTSWinProcAspirationScorePopup+8", Aspiration::kOriginalPopupVTable, &Aspiration::OwnPopupVTable},
    {"cTSWinProcAspirationScorePopup+144", Aspiration::kOriginalFaceVTable, &Aspiration::OwnFaceVTable},
    {"cTSWinProcInfluenceScorePopup+0", Influence::kOriginalVTable, &Influence::OwnVTable},
    {"cTSWinProcInfluenceScorePopup+8", Influence::kOriginalPopupVTable, &Influence::OwnPopupVTable},
    {"cTSWinProcInfluenceScorePopup+144", Influence::kOriginalFaceVTable, &Influence::OwnFaceVTable},
    {"cTSWinProcLTAScorePopup+0", Lifetime::kOriginalVTable, &Lifetime::OwnVTable},
    {"cTSWinProcLTAScorePopup+8", Lifetime::kOriginalPopupVTable, &Lifetime::OwnPopupVTable},
    {"cTSWinProcLTAScorePopup+144", Lifetime::kOriginalFaceVTable, &Lifetime::OwnFaceVTable},
    {"cTSWinProcMoodPopup+0", Mood::kOriginalVTable, &Mood::OwnVTable},
    {"cTSWinProcMoodPopup+8", Mood::kOriginalPopupVTable, &Mood::OwnPopupVTable},
    {"cTSWinProcMoodPopup+144", Mood::kOriginalFaceVTable, &Mood::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kOwnFace = 0x90;
constexpr uint32_t kScript = 0x49064907;
constexpr uint32_t kTextGroup = 0x7f96c284, kLifetimeTextGroup = 0x7fa7dc7c;
constexpr uint32_t kOptionMaskCell = 0x10faf94, kFreeTime = 0x2000, kOtherOptions = 0x1040;

int16_t gSecondAspiration = 0;
int16_t __cdecl StandSecondAspiration(ifaces::cITSPerson *) { return gSecondAspiration; }

struct CalloutStands : InventoryStands {
    shape::StandIn second{0x54add0, &WantGetSecondaryAspiration, &StandSecondAspiration};
};

// A text of the callout, as high as its caption is long.
struct Line : TextControl {
    int32_t length;
    Line(const std::string &label, uint32_t id, int32_t top, int32_t height) : TextControl(label, id), length(height + 3)
    {
        window.top = top;
        window.height = height;
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            length = static_cast<int32_t>(std::strlen(Text(a[0])));
            return 1u;
        });
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.height = length;
            return 1u;
        });
    }
};

enum class Age { kBaby, kToddler, kChild, kTeen, kAdult, kElder };

struct Person : Obj {
    Obj object{"personObject"}, info{"personInfo"};
    std::map<uint32_t, uint16_t> data;
    std::string simName = "Ann";
    Age age = Age::kAdult;
    bool isMale = false;
    uint16_t row = 0xfff9, wantedForLevel = 5;

    Person() : Obj("person")
    {
        On<8, 0>([this](const uint32_t *) { return U(&object); });
        object.On<61, 0>([this](const uint32_t *) { return U(&info); });
        info.On<49, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(simName));
            return 1u;
        });
        On<10, 2>([this](const uint32_t *a) {
            if (a[1] != 1 || !data.count(a[0])) Log("person data " + X(a[0]) + "," + N(a[1]));
            return Low16(Find(data, a[0]));
        });
        On<36, 0>([this](const uint32_t *) { return Low8(isMale); });
        On<40, 0>([this](const uint32_t *) { return Low8(age == Age::kToddler); });
        On<41, 0>([this](const uint32_t *) { return Low8(age == Age::kChild); });
        On<42, 0>([this](const uint32_t *) { return Low8(age == Age::kTeen); });
        On<44, 0>([this](const uint32_t *) { return Low8(age == Age::kAdult); });
        On<45, 0>([this](const uint32_t *) { return Low8(age == Age::kElder); });
        On<57, 0>([this](const uint32_t *) { return Low16(row); });
        On<64, 0>([this](const uint32_t *) { return Low16(wantedForLevel); });
    }
};

struct Want : Obj {
    std::string description = "a want of the Sim", tip = "a tip that is longer";
    bool hasId = true;
    uint32_t icon[4] = {0x856ddbac, 0x11, 0x12, 0x13};
    Want() : Obj("want")
    {
        On<6, 4>([this](const uint32_t *a) {
            Log("FormatDescription(" + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," + N(a[3] & 0xff) + ")");
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(description));
            return 0u;
        });
        On<7, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(tip));
            return 0u;
        });
        On<8, 1>([this](const uint32_t *a) { // a key is returned in the caller's memory
            std::memcpy(reinterpret_cast<void *>(a[0]), icon, sizeof icon);
            return a[0];
        });
        On<23, 0>([this](const uint32_t *) { return Low8(hasId); });
    }
};

// The selected Sim, what the services know about it, and the callout's window as a script makes it.
struct Parts {
    InventoryWorld &world;
    Person person;
    Want want;
    Obj *personObj = &person, *wantObj = &want;
    int32_t score = 40, influenceLevel = 2, acquaintances = 2;
    uint32_t aspirationLevel = 1;
    Buffer shape{"shape", 5, 5};
    std::map<uint32_t, Obj *> controls; // by id
    std::map<const Win *, std::array<int32_t, 4>> areas;
    Win *pointer = nullptr;
    std::function<void()> afterLoading = [] {};

    explicit Parts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        gSecondAspiration = 0;
        person.data = {{0x2e, 1}, {0xb0, 2}, {0xb2, 1234}, {0xd8, 150}, {0xd9, 7}, {0xda, 3}};
        world.bridge.On<9, 0>([this](const uint32_t *) { return U(personObj); });
        world.bridge.On<14, 1>([this](const uint32_t *a) {
            Log("CountAcquaintances(" + NameOf(a[0]) + ")");
            return static_cast<uint32_t>(acquaintances);
        });
        world.wants.On<10, 1>([this](const uint32_t *a) { return Log("level of " + NameOf(a[0])), aspirationLevel; });
        world.wants.On<12, 2>([this](const uint32_t *a) {
            return Log("score of " + NameOf(a[0]) + "," + N(a[1] & 0xff)), static_cast<uint32_t>(score);
        });
        world.wants.On<14, 1>([this](const uint32_t *a) {
            return Log("influence level of " + NameOf(a[0])), static_cast<uint32_t>(influenceLevel);
        });
        world.wants.On<20, 1>([this](const uint32_t *a) {
            return Log("lifetime want of " + N(static_cast<int16_t>(a[0]))), U(wantObj);
        });
        // A number in the player's language.
        world.language.On<18, 3>([](const uint32_t *a) {
            const int64_t value = static_cast<int64_t>(uint64_t{a[1]} << 32 | a[0]);
            reinterpret_cast<cIGZString *>(a[2])->Copy(cRZString("#" + std::to_string(value)));
            return Low8(true);
        });
        world.cells.Set(kOptionMaskCell, kFreeTime | kOtherOptions);
        AddTexts();
        AddArea(world.popup);
        world.popup.left = 3;
        world.popup.height = 210;
        world.scripts[kScript] = &world.popup;
        pointer = &AddWindow("pointer", 2, 200, 10);
        for (const Obj *object : {static_cast<const Obj *>(&person), static_cast<const Obj *>(&person.object),
                                  static_cast<const Obj *>(&person.info), static_cast<const Obj *>(&want),
                                  static_cast<const Obj *>(&shape), static_cast<const Obj *>(&world.bridge)})
            world.watched.push_back(object);
    }
    void AddTexts()
    {
        const auto add = [this](uint32_t group, uint16_t table, uint16_t first, uint16_t last) {
            for (uint16_t entry = first; entry <= last; ++entry)
                world.Text_(group, table, entry, X(table) + ":" + X(entry));
        };
        add(kTextGroup, 0, 0, 0x10);
        add(kTextGroup, 0x91, 1, 0x2b);
        for (uint16_t table = 0x9a; table <= 0x9e; ++table) add(kTextGroup, table, 0, 0x60);
        add(kLifetimeTextGroup, 0xbb41, 0x16, 0x2f);
        add(kLifetimeTextGroup, 0x2c1, 1, 0x20);
        world.Text_(kTextGroup, 0x91, 0x18, "what %s is after");
        world.Text_(kTextGroup, 0x9f, 4, "the influence of %s");
        world.Text_(kTextGroup, 0x9f, 6, "%s needs %d more");
        world.Text_(kTextGroup, 0x9f, 7, "%s needs %d");
        world.Text_(kTextGroup, 0x9f, 8, "%s's lifetime want");
        world.Text_(kTextGroup, 0x9f, 0xa, "none is above %s");
        world.Text_(kTextGroup, 0x9f, 0xb, "%d points");
        world.Text_(kLifetimeTextGroup, 0xbb41, 0x16, "%d benefits");
        world.Text_(kLifetimeTextGroup, 0xbb41, 0x18, "second: %s.");
        world.Text_(kLifetimeTextGroup, 0xbb41, 0x19, "level: %s");
        world.Text_(kLifetimeTextGroup, 0x2c1, 1, "0,100,0x12c,1000");
    }

    // ---- the windows ----
    void AddArea(Win &window)
    {
        std::array<int32_t, 4> &area = areas[&window];
        window.On<56, 0>([&window, &area](const uint32_t *) {
            area = {window.left, window.top, window.left + window.width, window.top + window.height};
            return U(area.data());
        });
        const auto set = [&window](const char *how, const int32_t *to) {
            window.left = to[0], window.top = to[1], window.width = to[2] - to[0], window.height = to[3] - to[1];
            Log(window.name + how + N(to[0]) + "," + N(to[1]) + "," + N(to[2]) + "," + N(to[3]) + ")");
            return 0u;
        };
        window.On<63, 1>([set](const uint32_t *a) { return set(".SetAreaRect(", reinterpret_cast<const int32_t *>(a[0])); });
        window.On<64, 4>([set](const uint32_t *a) { return set(".SetArea(", reinterpret_cast<const int32_t *>(a)); });
    }
    void Place(Obj &child, uint32_t id, int32_t top, int32_t height, Win *parent)
    {
        child.win->top = top;
        child.win->height = height;
        child.win->left = static_cast<int32_t>(id % 16) + 1; // each its own
        child.win->width = 100 + static_cast<int32_t>(id % 16);
        AddArea(*child.win);
        controls[id] = &child;
        (parent ? parent : &world.popup)->children.push_back(&child);
    }
    Win &AddWindow(const std::string &label, uint32_t id, int32_t top, int32_t height, Win *parent = nullptr)
    {
        Win &window = world.Make<Win>(label, id);
        world.AddWindow(window);
        Place(window, id, top, height, parent);
        return window;
    }
    Line &AddLine(const std::string &label, uint32_t id, int32_t top, int32_t height, Win *parent = nullptr)
    {
        Line &line = world.Make<Line>(label, id, top, height);
        world.AddControl(line);
        Place(line, id, top, height, parent);
        return line;
    }
    Bitmap &AddBitmap(const std::string &label, uint32_t id, int32_t top, int32_t height, Win *parent)
    {
        Bitmap &bitmap = world.Make<Bitmap>(label, id);
        world.AddControl(bitmap);
        Place(bitmap, id, top, height, parent);
        return bitmap;
    }
    void Remove(uint32_t id)
    {
        const Obj *const child = controls.at(id);
        const auto from = [child](std::vector<Obj *> &children) {
            children.erase(std::remove(children.begin(), children.end(), child), children.end());
        };
        from(world.popup.children);
        for (const auto &control : controls) from(control.second->win->children);
    }
    void MakeHeader()
    {
        AddWindow("headerFrame", 0xa000, 5, 40);
        AddLine("header", 0xa001, 8, 10);
        AddWindow("introIcon", 0xa002, 23, 6);
        AddLine("intro", 0xa003, 21, 20);
        AddLine("name", 0xa004, 52, 9);
    }
    void MakeFooter(int32_t top, uint32_t id = 0xa008)
    {
        if (!controls.count(0xa007)) AddWindow("footerFrame", 0xa007, top, 22);
        AddLine("footer" + X(id), id, top + 2, 10);
    }
};

// What each class's script has.
template <class T> void MakeScript(Parts &parts);
template <> void MakeScript<Aspiration>(Parts &parts)
{
    parts.MakeHeader();
    parts.AddWindow("levelIcon", 0xa005, 66, 7);
    parts.AddLine("level", 0xa006, 64, 30);
    parts.AddLine("wantHeading", 0xa009, 101, 8);
    Win &panel = parts.AddWindow("wantPanel", 0xa00a, 115, 25);
    parts.AddBitmap("picture", 0xa00b, 1, 48, &panel).image = &parts.shape;
    parts.AddLine("description", 0xa00c, 4, 12, &panel);
    parts.AddBitmap("mark", 0xa00d, 2, 9, &panel);
    parts.AddLine("tip", 0xa00e, 21, 11, &panel);
    parts.MakeFooter(147);
}
template <> void MakeScript<Influence>(Parts &parts)
{
    parts.MakeHeader();
    parts.AddWindow("levelIcon", 0xa005, 66, 7);
    parts.AddLine("level", 0xa006, 64, 30);
    parts.AddLine("points", 0xa00a, 99, 8);
    parts.AddLine("nextLevel", 0xa009, 110, 12);
    parts.MakeFooter(129);
}
template <> void MakeScript<Lifetime>(Parts &parts)
{
    parts.MakeHeader();
    parts.AddWindow("aspirationFrame", 0xa005, 65, 33);
    parts.AddLine("aspiration", 0xa009, 66, 30);
    parts.AddLine("plainAspiration", 0xb009, 66, 28);
    parts.AddLine("benefits", 0xa00a, 105, 8);
    parts.MakeFooter(118);
    parts.MakeFooter(118, 0xb008);
}
template <> void MakeScript<Mood>(Parts &parts)
{
    parts.AddLine("header", 0xa2, 8, 10);
    parts.AddWindow("frame", 0xa3, 20, 30);
    parts.AddLine("description", 0xa4, 22, 25);
}

void LogFields(const Aspiration &popup)
{
    Log("gaps " + N(popup.mIntroGap) + " " + N(popup.mIntroIconOffset) + " " + N(popup.mNameGap) + " " + N(popup.mFooterGap) +
        " " + N(popup.mWantHeadingGap) + " " + N(popup.mWantTipGap) + " " + N(popup.mWantPanelGap) + ", panel " +
        N(popup.mMinWantPanelHeight) + ", margin " + N(popup.mBottomMargin));
}
void LogFields(const Influence &popup)
{
    Log("gaps " + N(popup.mIntroGap) + " " + N(popup.mIntroIconOffset) + " " + N(popup.mNameGap) + " " + N(popup.mPointsGap) +
        " " + N(popup.mNextLevelGap) + " " + N(popup.mFooterGap) + ", margin " + N(popup.mBottomMargin));
}
void LogTexts(const Lifetime &popup)
{
    Log(Names({popup.mLevelName.Get(), popup.mLevelDescription.Get(), popup.mAspirationName.Get(),
               popup.mAspirationDescription.Get(), popup.mBenefits.Get()}));
}
void LogFields(const Lifetime &popup)
{
    LogTexts(popup);
    Log("gaps " + N(popup.mNameGap) + " " + N(popup.mAspirationGap) + " " + N(popup.mBenefitsGap) + " " + N(popup.mFooterGap) +
        ", margin " + N(popup.mBottomMargin));
}
void LogTexts(const Mood &popup)
{
    Log(Names({popup.mHeader.Get(), popup.mDescription.Get(), popup.mDescriptionFrame.Get()}));
}
void LogFields(const Mood &popup)
{
    LogTexts(popup);
    Log("margin " + N(popup.mBottomMargin));
}

using PartsTweak = std::function<void(Parts &)>;
struct State {
    std::string name;
    PartsTweak tweak;
};
const PartsTweak kUnchanged = [](Parts &) {};

// Loads the callout, shows it in each of `states` one after another, and lets it go.
template <class T> void ShowStates(Tested<T> &popup, Parts &parts, const std::vector<State> &states)
{
    popup.template Call<void>(26); // no window
    Log("loaded " + N(popup.template CallFace<bool>(kPopupFace, 3)) + " from " + X(popup.template Call<uint32_t>(25)));
    LogFields(*popup.get());
    parts.afterLoading();
    parts.pointer->height += 6; // the pointer grows, and the callout with it
    for (const State &state : states) {
        Log("-- " + state.name);
        state.tweak(parts);
        popup.template Call<void>(26);
    }
    popup.template CallFace<void>(kPopupFace, 6); // shown, which fills it again
    popup.template CallFace<void>(kPopupFace, 5);
    Log("attached again " + N(popup.template Call<bool>(6, parts.world.scripts.count(kScript) ? &parts.world.popup : nullptr,
                                                       static_cast<void *>(nullptr))));
    LogFields(*popup.get());
    Log("gone " + N(popup.template CallFace<bool>(kPopupFace, 4)));
    LogFields(*popup.get());
    Log("attached to nothing " + N(popup.template Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
    popup.template Call<void>(26);
}

// `build` changes the script or the world before the callout is loaded.
template <class T>
void CompareCallout(difftest::Context &ctx, const std::string &what, const PartsTweak &build,
                    const std::vector<State> &states = {{"as it is", kUnchanged}},
                    const std::string &expected = "popup.UpdateLayout")
{
    std::unique_ptr<Parts> parts;
    CompareRoutes<T>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            parts = std::make_unique<Parts>(world);
            MakeScript<T>(*parts);
            build(*parts);
        },
        [&](Tested<T> &popup, InventoryWorld &) { ShowStates(popup, *parts, states); }, kScript);
}

// The callout without each of `ids`, gone before the callout is loaded or, with `isAfter`, only after that.
template <class T>
void CompareRemoved(difftest::Context &ctx, const std::string &name, std::initializer_list<uint32_t> ids, bool isAfter,
                    const PartsTweak &build = kUnchanged)
{
    for (uint32_t id : ids) {
        CompareCallout<T>(ctx, name + " without " + X(id) + (isAfter ? " once loaded" : ""), [&](Parts &parts) {
            build(parts);
            if (isAfter) {
                parts.afterLoading = [&parts, id] { parts.Remove(id); };
            } else {
                parts.Remove(id);
            }
        });
    }
}

// What none of the score callouts can do without.
template <class T> void CompareMissing(difftest::Context &ctx, const std::string &name)
{
    const State missing[] = {
        {"window", [](Parts &p) { p.world.scripts.clear(), p.world.makePanel = nullptr; }},
        {"globals", [](Parts &p) { p.world.cells.Set(0x10cc288, nullptr); }},
        {"bridge", [](Parts &p) { p.world.bridgeObj = nullptr; }},
        {"selected Sim", [](Parts &p) { p.personObj = nullptr; }},
    };
    for (const State &one : missing) CompareCallout<T>(ctx, name + " without a " + one.name, one.tweak, {{"", kUnchanged}}, "loaded");
}

// The interfaces, the lifetime, the script's id and the callout's own face.
template <class T>
void CheckCallout(difftest::Context &ctx, const std::string &name, uint32_t ownIid,
                  const std::function<void(T &, World &)> &fill, const std::function<void(const T &)> &state)
{
    CheckInterfaces<T>(ctx, name, {ownIid, cITSWinProcPopup::kIID}, kScript);
    CheckDeleting<T>(ctx, name, fill);
    CheckLifetime<T>(ctx, name, fill, [&](const T &popup) {
        Log("script " + X(popup.mScriptInstance));
        state(popup);
    }, 0x2468);
    CompareRoutes<T>(ctx, name + "'s own face", "the popup", kAsItIs, [](Tested<T> &popup, InventoryWorld &) {
        auto *const face = popup.template CallFace<uint8_t *>(kOwnFace, 3);
        Log(face == reinterpret_cast<uint8_t *>(popup.get()) + kPopupFace ? "the popup" : "another");
        for (uint32_t script : {kScript, 0u, 1u}) {
            popup->mScriptInstance = script;
            Log("script " + X(popup.template Call<uint32_t>(25)));
        }
    }, kScript);
}

State WithData(uint32_t index, int32_t value)
{
    return {"data " + X(index) + " = " + N(value), [=](Parts &p) { p.person.data[index] = static_cast<uint16_t>(value); }};
}

} // namespace

DIFF_TEST(TSWinProcAspirationScorePopup_Lifetime, 0x759871) // and 0x759a17, 0x759b95, 0x75c2bf, 0x759c2e
{
    CalloutStands stands;
    CheckCallout<Aspiration>(ctx, "Aspiration", cITSWinProcAspirationScorePopup::kIid, [](Aspiration &, World &) {},
                             [](const Aspiration &) {});
}

DIFF_TEST(TSWinProcInfluenceScorePopup_Lifetime, 0x7598b1) // and 0x759a33, 0x759bb7, 0x75c312, 0x759c3f
{
    CalloutStands stands;
    CheckCallout<Influence>(ctx, "Influence", cITSWinProcInfluenceScorePopup::kIid, [](Influence &, World &) {},
                            [](const Influence &) {});
}

DIFF_TEST(TSWinProcLTAScorePopup_Lifetime, 0x7598f1) // and 0x759a4f, 0x759bd9, 0x75c365, 0x759c50
{
    CalloutStands stands;
    const auto fill = [](Lifetime &popup, World &world) {
        Fill(world, popup.mLevelName, "levelName");
        Fill(world, popup.mLevelDescription, "levelDescription");
        Fill(world, popup.mAspirationName, "aspirationName");
        Fill(world, popup.mAspirationDescription, "aspirationDescription");
        Fill(world, popup.mBenefits, "benefits");
    };
    CheckCallout<Lifetime>(ctx, "Lifetime", cITSWinProcLTAScorePopup::kIid, fill,
                           [](const Lifetime &popup) { LogTexts(popup); });
}

DIFF_TEST(TSWinProcMoodPopup_Lifetime, 0x759962) // and 0x759af7, 0x759bfb, 0x75c3b8, 0x759c61
{
    CalloutStands stands;
    const auto fill = [](Mood &popup, World &world) {
        Fill(world, popup.mHeader, "header");
        Fill(world, popup.mDescription, "description");
        Fill(world, popup.mDescriptionFrame, "frame");
    };
    CheckCallout<Mood>(ctx, "Mood", cITSWinProcMoodPopup::kIid, fill, [](const Mood &popup) { LogTexts(popup); });
}

DIFF_TEST(TSWinProcMoodPopup_Windows, 0x75d28a) // and 0x75c173
{
    CalloutStands stands;
    CompareCallout<Mood>(ctx, "Mood", kUnchanged);
    for (bool isAfter : {false, true}) CompareRemoved<Mood>(ctx, "Mood", {0xa2, 0xa3, 0xa4}, isAfter);
    CompareCallout<Mood>(ctx, "Mood without texts", [](Parts &p) {
        p.Remove(0xa2);
        p.Remove(0xa4);
    });
    CompareCallout<Mood>(ctx, "Mood without a window",
                         [](Parts &p) { p.world.scripts.clear(), p.world.makePanel = nullptr; }, {{"", kUnchanged}}, "loaded");
}

// The windows of the aspiration callout, and the lifetime want in it.
DIFF_TEST(TSWinProcAspirationScorePopup_Windows, 0x75cb94) // and 0x75a5be
{
    CalloutStands stands;
    using Pictures = InventoryWorld::Pictures;
    const std::vector<State> want = {
        {"with a want", kUnchanged},
        {"without an id", [](Parts &p) { p.want.hasId = false; }},
        {"without pictures", [](Parts &p) { p.world.pictures = Pictures::kNone; }},
        {"without pictures, with an id", [](Parts &p) { p.want.hasId = true; }},
        {"without the picture service", [](Parts &p) { p.world.havePictureService = false; }},
        {"with pictures", [](Parts &p) { p.world.pictures = Pictures::kPackage, p.world.havePictureService = true; }},
        {"without a shape", [](Parts &p) { static_cast<Bitmap *>(p.controls[0xa00b])->image = nullptr; }},
        {"with a short tip", [](Parts &p) { p.want.tip = "tip", p.want.description = "ab"; }},
        // The description's bottom is 4 + 2, the gap 5, and the panel 25 high.
        {"with a tip that just fits", [](Parts &p) { p.want.tip = std::string(14, 'x'); }},
        {"with a tip one too long", [](Parts &p) { p.want.tip = std::string(15, 'x'); }},
        {"without texts", [](Parts &p) { p.want.tip = p.want.description = ""; }},
        {"without a want", [](Parts &p) { p.wantObj = nullptr; }},
        {"with one again", [](Parts &p) { p.wantObj = &p.want; }},
        {"of another Sim", [](Parts &p) { p.person.simName = "Bob", p.person.row = 0x7ff1; }},
        {"without the simulator", [](Parts &p) { p.world.wantsObj = nullptr; }},
    };
    CompareCallout<Aspiration>(ctx, "Aspiration", kUnchanged, want);
    CompareCallout<Aspiration>(ctx, "Aspiration with an icon it is told it has not", [](Parts &p) {
        p.world.thumbnails.On<59, 6>([&p](const uint32_t *a) {
            p.world.Picture(true, "odd icon", a[1], a[2], a[3], a[4]);
            return Low8(false);
        });
    });
    for (bool isAfter : {false, true}) {
        CompareRemoved<Aspiration>(ctx, "Aspiration",
                                   {0xa000, 0xa001, 0xa002, 0xa003, 0xa004, 0xa005, 0xa006, 0xa007, 0xa008, 0xa00a, 0xa00b,
                                    0xa00c, 0xa00d, 0xa00e},
                                   isAfter);
        CompareRemoved<Aspiration>(ctx, "Aspiration without a want and", {0xa009, 0xa00a}, isAfter,
                                   [](Parts &p) { p.wantObj = nullptr; });
        CompareRemoved<Aspiration>(ctx, "Aspiration without its panel and", {0xa009}, isAfter,
                                   [](Parts &p) { p.Remove(0xa00a); });
        CompareRemoved<Aspiration>(ctx, "Aspiration without pictures and", {0xa00d}, isAfter,
                                   [](Parts &p) { p.world.pictures = Pictures::kNone; });
    }
    CompareMissing<Aspiration>(ctx, "Aspiration");
}

// Which text tells how the Sim does.
DIFF_TEST(TSWinProcAspirationScorePopup_Level, 0x75a5be)
{
    CalloutStands stands;
    std::vector<State> states;
    for (Age age : {Age::kAdult, Age::kTeen, Age::kElder, Age::kToddler, Age::kChild, Age::kBaby}) {
        for (int aspiration : {0, 1, 2, 4, 8, 0x10, 0x20, 0x40, 0x80, 0x100, 3, -0x8000}) {
            states.push_back({"age " + N(static_cast<int32_t>(age)) + ", aspiration " + N(aspiration), [=](Parts &p) {
                p.person.age = age;
                p.person.data[0x2e] = static_cast<uint16_t>(aspiration);
                p.person.isMale = !p.person.isMale;
            }});
        }
    }
    CompareCallout<Aspiration>(ctx, "Aspiration's kinds", kUnchanged, states, "level.SetCaption(0x9d:0x52)");

    states.clear();
    for (int second : {2, 1, 0, -1, 4, 0x100}) {
        states.push_back({"secondary aspiration " + N(second), [=](Parts &p) {
            p.person.data[0x2e] = 0x102;
            gSecondAspiration = static_cast<int16_t>(second);
        }});
    }
    states.push_back({"one aspiration and no secondary one", [](Parts &p) {
        p.person.data[0x2e] = 1;
        gSecondAspiration = -1;
    }});
    for (uint32_t level : {0u, 1u, 2u, 5u}) {
        for (bool isMale : {false, true}) {
            states.push_back({"level " + N(level) + N(isMale), [=](Parts &p) {
                p.person.data[0x2e] = 1;
                gSecondAspiration = 0;
                p.aspirationLevel = level;
                p.person.isMale = isMale;
            }});
        }
    }
    for (int32_t score : {-100, -1, 0, 49, 50, 51, 74, 75, 76, 100})
        states.push_back({"score " + N(score), [=](Parts &p) { p.score = score; }});
    states.push_back({"without the simulator", [](Parts &p) { p.world.wantsObj = nullptr; }});
    CompareCallout<Aspiration>(ctx, "Aspiration's levels", kUnchanged, states, " 0x91:0x27)");
}

DIFF_TEST(TSWinProcInfluenceScorePopup_Windows, 0x75ce13) // and 0x75b2e4
{
    CalloutStands stands;
    std::vector<State> states = {{"as it is", kUnchanged}};
    for (int32_t level : {0, 1, 4}) {
        for (bool isMale : {false, true}) {
            states.push_back({"level " + N(level) + N(isMale), [=](Parts &p) {
                p.influenceLevel = level;
                p.person.isMale = isMale;
            }});
        }
    }
    for (int32_t points : {0, 1, -5, 32767}) states.push_back(WithData(0xb2, points));
    for (int32_t level : {0, 3, 4, 5, -1}) states.push_back(WithData(0xb0, level));
    for (const auto &[wanted, counted] : {std::pair{5, 4}, {5, 3}, {5, 5}, {5, 9}, {0, 0}, {-3, 0}, {-3, -9}}) {
        states.push_back({N(wanted) + " wanted, " + N(counted) + " counted", [wanted = wanted, counted = counted](Parts &p) {
            p.person.wantedForLevel = static_cast<uint16_t>(wanted);
            p.acquaintances = counted;
        }});
    }
    states.push_back({"another Sim", [](Parts &p) { p.person.simName = "Bob"; }});
    states.push_back({"without the simulator", [](Parts &p) { p.world.wantsObj = nullptr; }});
    CompareCallout<Influence>(ctx, "Influence", kUnchanged, states, "Ann needs 2 more");
    for (bool isAfter : {false, true}) {
        CompareRemoved<Influence>(ctx, "Influence",
                                  {0xa000, 0xa001, 0xa002, 0xa003, 0xa004, 0xa005, 0xa006, 0xa007, 0xa008, 0xa009, 0xa00a},
                                  isAfter);
    }
    CompareMissing<Influence>(ctx, "Influence");
}

DIFF_TEST(TSWinProcLTAScorePopup_Windows, 0x75d02f) // and 0x75bbe0
{
    CalloutStands stands;
    const std::vector<State> states = {
        {"as it is", kUnchanged},
        {"without FreeTime", [](Parts &p) { p.world.cells.Set(kOptionMaskCell, kOtherOptions); }},
        {"without the plain texts", [](Parts &p) { p.Remove(0xb008), p.Remove(0xb009); }},
        {"without the frames", [](Parts &p) { p.Remove(0xa005), p.Remove(0xa007); }},
        {"with FreeTime", [](Parts &p) { p.world.cells.Set(kOptionMaskCell, kFreeTime); }},
    };
    CompareCallout<Lifetime>(ctx, "Lifetime", kUnchanged, states, "plainAspiration.win.MoveTo");
    for (bool hasFreeTime : {true, false}) {
        const PartsTweak build = [=](Parts &p) {
            if (!hasFreeTime) p.world.cells.Set(kOptionMaskCell, kOtherOptions);
        };
        const std::string name = hasFreeTime ? "Lifetime" : "Lifetime without FreeTime and";
        CompareRemoved<Lifetime>(ctx, name, {0xa000, 0xa002, 0xa005, 0xa007, 0xa008, 0xb008, 0xb009}, false, build);
        CompareRemoved<Lifetime>(ctx, name,
                                 {0xa000, 0xa001, 0xa003, 0xa004, 0xa005, 0xa007, 0xa008, 0xa009, 0xa00a, 0xb008, 0xb009},
                                 true, build);
    }
    CompareMissing<Lifetime>(ctx, "Lifetime");
}

// The captions of the lifetime callout.
DIFF_TEST(TSWinProcLTAScorePopup_Score, 0x75c40b) // and 0x75c6d9
{
    CalloutStands stands;
    std::vector<State> states;
    for (int32_t score : {0, 1, 99, 100, 299, 300, 301, 999, 1000, 32767, -1, -32768}) states.push_back(WithData(0xd8, score));
    for (int32_t earned : {0, 3, -2, 32767}) states.push_back(WithData(0xd9, earned));
    for (int32_t used : {0, 9, -4, -32768}) states.push_back(WithData(0xda, used));
    for (int second : {-1, 0, 1, 2, 3, 4, 8, 0x10, 0x1f, 0x20, 0x21, 0x40, 0x80, 0x100, 0x200, 0x7fff, -0x8000}) {
        states.push_back({"secondary aspiration " + N(second), [=](Parts &) {
            gSecondAspiration = static_cast<int16_t>(second);
        }});
    }
    CompareCallout<Lifetime>(ctx, "Lifetime's captions", kUnchanged, states, "second: 0x91:0xa.");
    // Scores no level begins at or below, and scores that are not numbers.
    for (const char *levels : {"", ",", "5,10", "7", "0x10, 0x20 ,48", "010,9", "a,b", "-5,3", "3,1,2"}) {
        CompareCallout<Lifetime>(ctx, "Lifetime with the levels '" + std::string(levels) + "'", [&](Parts &p) {
            p.world.Text_(kLifetimeTextGroup, 0x2c1, 1, levels);
        }, {WithData(0xd8, 0), WithData(0xd8, 4), WithData(0xd8, 9), WithData(0xd8, 48), WithData(0xd8, -3)}, "level: ");
    }
}
