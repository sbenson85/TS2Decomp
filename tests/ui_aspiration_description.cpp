// Differential tests for the callout about an aspiration in Create-a-Sim's panel of the personality:
//   - cTSWinProcAspirationDescription (src/ui/cTSWinProcAspirationDescription.h, 0xb0 bytes; vtable 0xdf7fa0, +8 0xdf801c,
//     +0x90 0xdf8074)
//
// The world is the inventory panel's (tests/ui_inventory_fx.h) with a selected Sim and the callout's window. Every text the
// callout may load is there and names itself, so the log shows which one was taken. The layout of the base class (0x74904d)
// and the catalog of the wants (0x7c0b53, 0x7c0c22, 0x7c0676) have tests of their own; lines of the log stand for them.
//
// Narrowings:
//   - 0x759806: a new callout's mMinHeight (+0x98) is not compared: the original leaves it unset (the stores from 0x759842 to
//     0x75985c are all of the others) until 0x75cad8 has the window. Shown before that, both sides start from zeroed memory.
//   - 0x75cad8: a script has the window of the wants (0xa3): it asks the catalog for its window's bottom unchecked
//     (0x75cb68).
#include "ui_inventory_routes.h"
#include "vt_pairs.h"

#include "ts/cTSWantSimulator.h"
#include "ui/cTSWinProcAspirationDescription.h"
#include "ui/cTSWinProcSetAspirationDialog.h" // aspiration::Bits

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace invfx {

using Description = cTSWinProcAspirationDescription;

// Only the panel of the personality makes one, so the constructor has no symbol of its own.
void *__fastcall MakeDescription(void *memory, void *, uint32_t script) { return ::new (memory) Description(script); }

template <> const Facts &FactsFor<Description>()
{
    static const Facts facts{Description::kSize, 0x759806, 0x7599c7, true, reinterpret_cast<const uint8_t *>(&MakeDescription),
                             {{0, Description::kOriginalVTable, 30},
                              {8, Description::kOriginalPopupVTable, 21},
                              {0x90, Description::kOriginalFaceVTable, 6}}};
    return facts;
}

} // namespace invfx

using namespace invfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcAspirationDescription+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcAspirationDescription+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcAspirationDescription+144", Description::kOriginalFaceVTable, &Description::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kPopupFace = 8, kOwnFace = 0x90;
constexpr uint32_t kScript = 0x49064907;
constexpr uint32_t kTextGroup = 0x7f96c284;

int16_t gSecondAspiration = 0;
Win *gWantsWindow = nullptr;
int16_t __cdecl StandSecondAspiration(ifaces::cITSPerson *) { return gSecondAspiration; }

bool __fastcall StandAttached(cTSWinProcWantsCatalog *wants, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("wants attached to " + NameOf(U(window)));
    wants->mWindow.Assign(window);
    gWantsWindow = reinterpret_cast<Win *>(window);
    return true;
}
bool __fastcall StandDetached(cTSWinProcWantsCatalog *wants, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("wants detached from " + NameOf(U(window)));
    wants->mWindow.Assign(nullptr);
    return true;
}
void __fastcall StandShowAspiration(cITSWinProcWantsCatalog *, void *, uint32_t aspiration)
{
    Log("wants of the aspiration " + X(aspiration));
    gWantsWindow->height = 40 + static_cast<int32_t>(aspiration % 7); // as many as it has
}
template <class M> const void *CatalogBody(M member, const void *table)
{
    return shape::VirtualMemberCode(member, static_cast<void *const *>(const_cast<void *>(table)));
}

struct DescriptionStands : InventoryStands {
    shape::StandIn second{0x54add0, &WantGetSecondaryAspiration, &StandSecondAspiration};
    shape::StandIn wantsAttached{0x7c0b53, CatalogBody(&cTSWinProcWantsCatalog::OnGenMessage5, cTSWinProcWantsCatalog::OwnVTable()),
                                 &StandAttached};
    shape::StandIn wantsDetached{0x7c0c22, CatalogBody(&cTSWinProcWantsCatalog::OnGenMessage6, cTSWinProcWantsCatalog::OwnVTable()),
                                 &StandDetached};
    shape::StandIn showAspiration{0x7c0676,
                                  CatalogBody(&cITSWinProcWantsCatalog::ShowAspiration, cTSWinProcWantsCatalog::OwnFaceVTable()),
                                  &StandShowAspiration};
};

// A text of the callout, as high as its caption is long.
struct Line : TextControl {
    int32_t length = 0;
    Line(const std::string &label, uint32_t id, int32_t top, int32_t height) : TextControl(label, id)
    {
        window.top = top;
        window.height = height;
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            length = static_cast<int32_t>(std::strlen(Text(a[0])));
            window.height += length % 5;
            return true;
        });
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.height = length;
            return true;
        });
    }
};

enum class Age { kBaby, kToddler, kChild, kTeen, kAdult, kElder };

struct Person : Obj {
    Obj object{"personObject"}, info{"personInfo"};
    std::string simName = "Ann";
    uint32_t aspirations = aspiration::kRomance;
    Age age = Age::kAdult;
    bool isMale = false;

    Person() : Obj("person")
    {
        On<8, 0>([this](const uint32_t *) { return U(&object); });
        object.On<61, 0>([this](const uint32_t *) { return U(&info); });
        info.On<49, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(simName));
            return 1u;
        });
        On<10, 2>([this](const uint32_t *a) {
            if (a[0] != 0x2e || a[1] != 1) Log("person data " + X(a[0]) + "," + N(a[1]));
            return Low16(aspirations);
        });
        Is<36>([this] { return isMale; });
        Is<40>([this] { return age == Age::kToddler; });
        Is<41>([this] { return age == Age::kChild; });
        Is<42>([this] { return age == Age::kTeen; });
        Is<44>([this] { return age == Age::kAdult; });
        Is<45>([this] { return age == Age::kElder; });
    }
    template <int S, class Fn> void Is(Fn answer)
    {
        On<S, 0>([answer](const uint32_t *) { return bool(answer()); });
    }
};

// The selected Sim, how it does, and the callout's window as a script makes it.
struct Parts {
    InventoryWorld &world;
    Person person;
    Obj *personObj = &person;
    uint32_t level = 1;
    std::map<uint32_t, Obj *> controls; // by id
    std::map<const Win *, std::vector<int32_t>> areas;
    Win *pointer;

    explicit Parts(InventoryWorld &itsWorld) : world(itsWorld)
    {
        gSecondAspiration = 0;
        world.bridge.On<9, 0>([this](const uint32_t *) { return U(personObj); });
        world.wants.On<10, 1>([this](const uint32_t *a) { return Log("level of " + NameOf(a[0])), level; });
        const auto add = [this](uint16_t table, uint16_t first, uint16_t last) {
            for (uint16_t entry = first; entry <= last; ++entry) world.Text_(kTextGroup, table, entry, X(table) + ":" + X(entry));
        };
        add(0, 0, 0x10);
        add(0x91, 0, 0x2b);
        for (uint16_t table = 0x9a; table <= 0x9d; ++table) add(table, 0, 0x60);
        world.Text_(kTextGroup, 0x91, 0x13, "%s is after %s");
        // Texts of their own lengths, so that the heights differ.
        world.Text_(kTextGroup, 0x91, 6, "a longer text about the romance aspiration");
        world.Text_(kTextGroup, 0x91, 3, std::string(150, 'f'));

        AddArea(world.popup);
        world.popup.On<59, 0>([this](const uint32_t *) { return Log("popup.GetScreenAreaPtr"), U(world.popup.screen); });
        world.popup.left = 3;
        world.popup.height = 130;
        world.scripts[kScript] = &world.popup;
        pointer = &AddWindow("pointer", 2, 120, 10);
        AddLine("levelText", Description::kLevelText, 8, 21);
        AddLine("nameText", Description::kNameText, 33, 12);
        AddLine("aspirationName", Description::kAspirationName, 9, 17);
        AddLine("aspirationText", Description::kAspirationText, 30, 14);
        AddWindow("wants", Description::kWants, 60, 48);
        for (const Obj *object : {static_cast<const Obj *>(&person), static_cast<const Obj *>(&person.object),
                                  static_cast<const Obj *>(&person.info), static_cast<const Obj *>(&world.bridge)})
            world.watched.push_back(object);
    }

    void AddArea(Win &window)
    {
        std::vector<int32_t> &area = areas[&window];
        area.resize(4);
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
    void Place(Obj &child, uint32_t id, int32_t top, int32_t height)
    {
        child.win->top = top;
        child.win->height = height;
        child.win->left = static_cast<int32_t>(id % 16) + 1; // each its own
        AddArea(*child.win);
        controls[id] = &child;
        world.popup.children.push_back(&child);
    }
    Win &AddWindow(const std::string &label, uint32_t id, int32_t top, int32_t height)
    {
        Win &window = world.Make<Win>(label, id);
        world.AddWindow(window);
        Place(window, id, top, height);
        return window;
    }
    void AddLine(const std::string &label, uint32_t id, int32_t top, int32_t height)
    {
        Line &line = world.Make<Line>(label, id, top, height);
        world.AddControl(line);
        Place(line, id, top, height);
    }
    void Remove(uint32_t id) { std::erase(world.popup.children, controls.at(id)); }
};

void LogFields(const Description &popup)
{
    Log("height " + N(popup.mMinHeight) + ", margin " + N(popup.mBottomMargin) + ", aspiration " + X(popup.mAspiration) + " " +
        N(popup.mDescribesAspiration) + ", wants " + (popup.mWants ? "set" : "null"));
}
void LogAvoided(const Description &popup)
{
    const auto &rect = popup.mAvoidRect;
    int32_t words[4];
    std::memcpy(words, &rect, sizeof words);
    Log("avoids " + N(words[0]) + "," + N(words[1]) + "," + N(words[2]) + "," + N(words[3]));
}

using PartsTweak = std::function<void(Parts &)>;
const PartsTweak kUnchanged = [](Parts &) {};
struct State {
    std::string name;
    uint32_t aspiration = 0; // set from outside
    bool describes = false;
    PartsTweak tweak = kUnchanged;
};

// Loads the callout, shows it in each of `states` one after another, and lets it go. `build` changes the script or the
// world before the callout is loaded.
void CompareDescription(difftest::Context &ctx, const std::string &what, const PartsTweak &build, const std::vector<State> &states,
                        const std::string &expected = "popup.UpdateLayout", bool hasWants = true)
{
    std::unique_ptr<Parts> parts;
    CompareRoutes<Description>(
        ctx, what, expected,
        [&](InventoryWorld &world) {
            parts = std::make_unique<Parts>(world);
            build(*parts);
        },
        [&](Tested<Description> &popup, InventoryWorld &world) {
            popup.Call<void>(26); // no window
            Log("loaded " + N(popup.CallFace<bool>(kPopupFace, 3)) + " from " + X(popup.Call<uint32_t>(25)));
            LogFields(*popup.get());
            if (!hasWants) popup->mWants = nullptr;
            for (const State &state : states) {
                Log("-- " + state.name);
                state.tweak(*parts);
                popup.CallFace<void>(kOwnFace, 4, state.aspiration);
                popup.CallFace<void>(kOwnFace, 5, Low8(state.describes));
                popup.Call<void>(26);
                LogFields(*popup.get());
                LogAvoided(*popup.get());
            }
            popup.CallFace<void>(kPopupFace, 6); // shown, which fills it again
            popup.CallFace<void>(kPopupFace, 5);
            Win *const window = world.scripts.count(kScript) ? &world.popup : nullptr;
            Log("attached again " + N(popup.Call<bool>(6, window, static_cast<void *>(nullptr))));
            LogFields(*popup.get());
            Log("gone " + N(popup.CallFace<bool>(kPopupFace, 4)));
            LogFields(*popup.get());
            Log("attached to nothing " + N(popup.Call<bool>(6, static_cast<void *>(nullptr), static_cast<void *>(nullptr))));
            popup.Call<void>(26);
        },
        kScript);
}

constexpr uint32_t kAspirations[] = {aspiration::kRomance,   aspiration::kFamily, aspiration::kFortune,  aspiration::kPopularity,
                                     aspiration::kKnowledge, aspiration::kGrowUp, aspiration::kPleasure, aspiration::kGrilledCheese};

} // namespace

// The constructor, the destructor (0x7599c7), the deleting one (0x759b73), QueryInterface (0x75c26c), the script's id
// (0x759c1d) and the callout's own face.
DIFF_TEST(TSWinProcAspirationDescription_Lifetime, 0x759806)
{
    DescriptionStands stands;
    const auto fill = [](Description &popup, World &world) { invfx::Fill(world, popup.mWants, "wants"); };
    CheckInterfaces<Description>(ctx, "Description", {cITSWinProcAspirationDescription::kIid, cITSWinProcPopup::kIID}, kScript);
    CheckDeleting<Description>(ctx, "Description", fill);
    CheckLifetime<Description>(ctx, "Description", fill, [](const Description &popup) {
        Log("script " + X(popup.mScriptInstance) + ", margin " + N(popup.mBottomMargin) + ", aspiration " + X(popup.mAspiration) + " " + N(popup.mDescribesAspiration));
    }, 0x2468);
    CompareRoutes<Description>(ctx, "Description's own face", "the popup", kAsItIs, [](Tested<Description> &popup, InventoryWorld &) {
        Log(popup.CallFace<uint8_t *>(kOwnFace, 3) == reinterpret_cast<uint8_t *>(popup.get()) + kPopupFace ? "the popup" : "another");
        for (uint32_t script : {kScript, 0u, 1u}) {
            popup->mScriptInstance = script;
            Log("script " + X(popup.Call<uint32_t>(25)));
        }
        for (uint32_t aspiration : {0x80u, 0xffff0004u, 0u}) {
            popup.CallFace<void>(kOwnFace, 4, aspiration);
            popup.CallFace<void>(kOwnFace, 5, Low8(aspiration != 0));
            LogFields(*popup.get());
        }
    }, kScript);
}

// Every aspiration, described and as the Sim does by it (0x759c72), and an attached window (0x75cad8).
DIFF_TEST(TSWinProcAspirationDescription_Aspirations, 0x759c72)
{
    DescriptionStands stands;
    std::vector<State> states;
    const auto add = [&states](uint32_t aspiration) {
        for (bool describes : {true, false}) states.push_back({X(aspiration) + N(describes), aspiration, describes});
    };
    for (uint32_t aspiration : kAspirations) add(aspiration);
    // None of the game's, two at once, and what a word does not hold.
    for (uint32_t aspiration : {8u, 3u, 0x8000u, 0x10001u, 0xffff0000u}) add(aspiration);
    CompareDescription(ctx, "aspirations", kUnchanged, states, "aspirationText.SetCaption(a longer text");
    // The Sim's own.
    std::vector<State> own;
    for (uint32_t aspiration : kAspirations)
        for (bool describes : {true, false})
            own.push_back({X(aspiration) + "own" + N(describes), 0, describes, [aspiration](Parts &p) { p.person.aspirations = aspiration; }});
    CompareDescription(ctx, "own aspirations", kUnchanged, own, "wants of the aspiration 0x4");
}
// The secondary aspiration is taken out of either (ORIGINAL-BUG in the source).
DIFF_TEST(TSWinProcAspirationDescription_SecondAspiration, 0x759c72)
{
    DescriptionStands stands;
    std::vector<State> states;
    for (int32_t second : {1, 2, 0x20, 0x100, 0x4000, -1, -0x8000, 0})
        for (uint32_t chosen : {0u, 1u, 0x20u})
            for (bool describes : {true, false})
                states.push_back({N(second) + " " + X(chosen) + N(describes), chosen, describes, [second](Parts &p) {
                                      gSecondAspiration = static_cast<int16_t>(second);
                                      p.person.aspirations = 0x21;
                                  }});
    CompareDescription(ctx, "second aspiration", kUnchanged, states, "wants of the aspiration 0x1");
}
DIFF_TEST(TSWinProcAspirationDescription_Levels, 0x759c72)
{
    DescriptionStands stands;
    std::vector<State> states;
    for (Age age : {Age::kBaby, Age::kToddler, Age::kChild, Age::kTeen, Age::kAdult, Age::kElder})
        for (bool isMale : {false, true})
            for (uint32_t level : {0u, 1u, 5u})
                for (uint32_t aspiration : {1u, 2u, 0x40u, 0x100u, 8u})
                    states.push_back({N(static_cast<int32_t>(age)) + N(isMale) + N(level) + " " + X(aspiration), aspiration, false, [=](Parts &p) {
                                          p.person.age = age;
                                          p.person.isMale = isMale;
                                          p.level = level;
                                          p.person.simName = isMale ? "Bob" : "Ann";
                                      }});
    CompareDescription(ctx, "levels", kUnchanged, states, "levelText.SetCaption(0x9d:");
}
// Scripts without some of the windows, and with windows of other heights.
DIFF_TEST(TSWinProcAspirationDescription_Windows, 0x75cad8)
{
    DescriptionStands stands;
    const std::vector<State> both = {{"described", 1, true}, {"level", 1, false}, {"long", 4, true}, {"grown", 4, true, [](Parts &p) {
                                         p.world.popup.height = 900;
                                         p.pointer->height += 6;
                                     }}};
    for (uint32_t id : {0xa1u, 0xa2u, 0xa4u, 0xa5u})
        CompareDescription(ctx, "without " + X(id), [id](Parts &p) { p.Remove(id); }, both);
    CompareDescription(ctx, "without texts", [](Parts &p) { for (uint32_t id : {0xa1u, 0xa2u, 0xa4u, 0xa5u}) p.Remove(id); }, both);
    CompareDescription(ctx, "without the catalog", kUnchanged, both, "popup.UpdateLayout", false);
    for (int32_t height : {60, 100, 107, 108, 109, 110, 111, 200, 300, -5})
        CompareDescription(ctx, "height " + N(height), [height](Parts &p) { p.world.popup.height = height; }, both);
    const std::pair<const char *, PartsTweak> missing[] = {
        {"window", [](Parts &p) { p.world.scripts.clear(), p.world.makePanel = nullptr; }},
        {"globals", [](Parts &p) { p.world.cells.Set(0x10cc288, nullptr); }},
        {"bridge", [](Parts &p) { p.world.bridgeObj = nullptr; }},
        {"selected Sim", [](Parts &p) { p.personObj = nullptr; }},
        {"want simulator", [](Parts &p) { p.world.wantsObj = nullptr; }},
    };
    for (const auto &[name, build] : missing) CompareDescription(ctx, std::string("without a ") + name, build, both, "loaded");
}
