#pragma once
// The world of the witch's spellbook (tests/ui_winproc_witch_spellbook.cpp) and of its grid of reagents
// (tests/ui_winproc_reagent_grid.cpp): on top of the standalone dialogs' world the spells and reagents with their scripts
// and constants, the token with what the Sim knows, the dialog's windows and the windows of the grid's cells.
#include "ui_inventory_fx.h"
#include "ui_winproc_standalone_dialogs_fx.h"

#include "ifaces/cITSPerson.h"
#include "ui/cTSWinProcReagentGrid.h"
#include "ui/cTSWinProcStepFillBar.h"
#include "ui/cTSWinProcWitchSpellbook.h"
#include "ui/cTSWitchReagentThumbnail.h"

namespace vacdlg {

inline const ClassFacts kSpellbookFacts{0x168, 0x71b735, 0x71ba23, {}};
inline const ClassFacts kReagentGridFacts{0x184, 0x71b6a7, 0x71b9a7, {}};
inline const ClassFacts kReagentThumbnailFacts{0x34, 0x71b8c8, 0x71bcdf, {}};
template <> inline const ClassFacts &FactsOf<cTSWinProcWitchSpellbook>() { return kSpellbookFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcReagentGrid>() { return kReagentGridFacts; }
template <> inline const ClassFacts &FactsOf<cTSWitchReagentThumbnail>() { return kReagentThumbnailFacts; }

} // namespace vacdlg

namespace spellfx {

using namespace alonefx;
using Book = cTSWinProcWitchSpellbook;
using Grid = cTSWinProcReagentGrid;
using Thumbnail = cTSWitchReagentThumbnail;

constexpr uint32_t kGridFace = 0x160;

inline std::string Count(size_t value) { return N(static_cast<int32_t>(value)); }
inline uint32_t Low16(int32_t value) { return 0x5a5a0000u | static_cast<uint16_t>(value); } // only ax is the answer

// ---- objects of the catalog ------------------------------------------------------------------------------------------

// A part of a spell: it does not say when it is let go of.
struct Part : Obj {
    explicit Part(const std::string &label) : Obj(label)
    {
        On<2, 0>([this](const uint32_t *) { return static_cast<uint32_t>(--refs); });
    }
};

// The name or the description of an object.
struct Title : Part {
    std::string text;
    Title(const std::string &label, std::string itsText) : Part(label), text(std::move(itsText))
    {
        On<5, 0>([this](const uint32_t *) { return U(text.c_str()); });
    }
};

// A table of constants. As many as the highest number needs, unless `count` says otherwise.
struct Constants : Part {
    std::map<int32_t, int16_t> values;
    int32_t count = -1;
    explicit Constants(const std::string &label) : Part(label)
    {
        faces[cITSBehaviorConstants::kIid] = this;
        On<9, 0>([this](const uint32_t *) { return static_cast<uint32_t>(Count()); });
        On<11, 1>([this](const uint32_t *a) { // 0x5b beyond the end
            return static_cast<int32_t>(a[0]) < Count() ? Low16(vacdlg::Find(values, a[0])) : Low16(0x5b);
        });
    }
    int32_t Count() const { return count >= 0 ? count : values.empty() ? 0 : values.rbegin()->first + 1; }
};

// What owns trees and tables of constants.
struct Behavior : Obj {
    std::map<uint32_t, Constants *> tables;
    explicit Behavior(const std::string &label) : Obj(label)
    {
        On<29, 3>([this](const uint32_t *a) {
            Constants *const table = vacdlg::Find(tables, a[0]);
            if (table) return table->Query(a[1], a[2]);
            Put(a[2], nullptr);
            return false;
        });
    }
};

struct Definition : Obj {
    Behavior behavior;
    Title title, text;
    explicit Definition(const std::string &label)
        : Obj(label), behavior(label + ".behavior"), title(label + ".title", "The " + label),
          text(label + ".text", "What " + label + " does")
    {
        On<18, 0>([this](const uint32_t *) { return U(&behavior); });
        On<48, 1>([this](const uint32_t *a) { return Give(title, a[0]); });
        On<49, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(title.text));
            return true;
        });
        On<52, 1>([this](const uint32_t *a) { return Give(text, a[0]); });
    }
    static bool Give(Title &from, uint32_t out)
    {
        ++from.refs;
        Put(out, &from);
        return true;
    }
};

// The token of a Sim's inventory with what a witch knows.
struct Token : Obj {
    uint32_t guid;
    std::map<int32_t, uint16_t> properties;
    Token(const std::string &label, uint32_t itsGuid) : Obj(label), guid(itsGuid)
    {
        Get<6>(guid);
        On<21, 1>([this](const uint32_t *a) { return Low16(vacdlg::Find(properties, static_cast<int16_t>(a[0]))); });
        On<22, 2>([this](const uint32_t *a) {
            Log(name + ".SetProperty(" + N(static_cast<int16_t>(a[0])) + "," + X(static_cast<uint16_t>(a[1])) + ")");
            return true;
        });
    }
};

// The Sim's inventory, which the spellbook only walks through.
struct WitchInventory : Obj {
    InventoryTokenList list;
    WitchInventory() : Obj("inventory")
    {
        On<28, 1>([this](const uint32_t *a) { return Give(list.begin(), a[0]); });
        On<29, 1>([this](const uint32_t *a) { return Give(list.end(), a[0]); });
    }
    static uint32_t Give(cITSInventory::Iterator place, uint32_t out)
    {
        ::new (reinterpret_cast<void *>(out)) cITSInventory::Iterator(place);
        return out;
    }
};

// ---- windows ---------------------------------------------------------------------------------------------------------

// A control that is shown or not, and a tab that is on or not: how they are after a step counts, not the way there.
struct Mark : Bitmap {
    bool shown = true;
    Mark(const std::string &label, uint32_t id) : Bitmap(label, id)
    {
        window.On<84, 1>([this](const uint32_t *a) { return shown = (a[0] & 0xff) != 0, 0u; });
        window.On<85, 0>([this](const uint32_t *) { return shown = false, 0u; });
    }
};
struct TabButton : Button {
    TabButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        On<6, 0>([this](const uint32_t *) { return isOn = true; });
        On<7, 0>([this](const uint32_t *) { return isOn = false, true; });
    }
};

// The window of a cell of the reagent grid.
struct ReagentCell {
    Win window;
    Bitmap frame, picture;
    Button button;
    TextControl count;
    Buffer mask;
    explicit ReagentCell(const std::string &label)
        : window(label, 0x500), frame(label + ".frame", Thumbnail::kFrame), picture(label + ".picture", Thumbnail::kPictureWindow),
          button(label + ".button", Thumbnail::kButtonWindow), count(label + ".count", Thumbnail::kCountText),
          mask(label + ".mask", 40, 30)
    {
        window.children = {&frame, &picture, &button, &count};
        frame.image = &mask;
        picture.window.width = 40;
        picture.window.height = 30;
        button.On<49, 1>([this](const uint32_t *a) { return Log(button.name + ".SetCaption(" + Text(a[0]) + ")"), true; });
    }
};

// ---- the bar of the progress -----------------------------------------------------------------------------------------

// cTSWinProcStepFillBar has tests of its own (tests/ui_winproc_step_fill_bar.cpp); here is only what the dialog asks of it.
// The window it is put into keeps it, so it is gone when the window lets go of it.
struct FakeStepBar {
    void **procedure;
    int refs;
    void **bar;
    uint8_t rest[cTSWinProcStepFillBar::kSize - 0xc];

    static bool __fastcall Attached(void *, void *, Win *window, void *) { return Log("step bar attached to " + window->name), true; }
    static bool __fastcall Detached(void *self, void *, Win *window, void *)
    {
        Log("step bar detached from " + window->name);
        ::operator delete(self);
        return true;
    }
    static void *__fastcall AsWinProc(void *bar) { return static_cast<uint8_t *>(bar) - 8; }
    template <int Slot> static void __fastcall Set(void *, void *, int32_t value)
    {
        Log("step bar slot " + N(Slot) + ": " + N(value));
    }
    template <int Slot> static void __fastcall SetFlag(void *, void *, uint32_t value)
    {
        Log("step bar slot " + N(Slot) + ": " + N(value & 0xff));
    }
    static void __fastcall SetValue(void *, void *, int32_t value, uint32_t notify, uint32_t animate)
    {
        Log("step bar value " + N(value) + "," + N(notify & 0xff) + "," + N(animate & 0xff));
    }
    static void *__fastcall Construct(void *memory)
    {
        static void *procedures[25] = {};
        procedures[6] = reinterpret_cast<void *>(&Attached);
        procedures[7] = reinterpret_cast<void *>(&Detached);
        static void *bars[31] = {};
        bars[3] = reinterpret_cast<void *>(&AsWinProc);
        bars[4] = reinterpret_cast<void *>(&Set<4>);
        bars[5] = reinterpret_cast<void *>(&Set<5>);
        bars[6] = reinterpret_cast<void *>(&Set<6>);
        bars[7] = reinterpret_cast<void *>(&Set<7>);
        bars[8] = reinterpret_cast<void *>(&SetValue);
        bars[11] = reinterpret_cast<void *>(&SetFlag<11>);
        bars[12] = reinterpret_cast<void *>(&SetFlag<12>);
        bars[25] = reinterpret_cast<void *>(&Set<25>);
        auto *const self = static_cast<FakeStepBar *>(memory);
        self->procedure = procedures;
        self->refs = 0;
        self->bar = bars;
        return memory;
    }
};
static_assert(sizeof(FakeStepBar) == cTSWinProcStepFillBar::kSize, "size");
static_assert(offsetof(FakeStepBar, bar) == 8, "layout");

// ---- the world -------------------------------------------------------------------------------------------------------

constexpr uint32_t kScriptsGuid = 0xb4b33ab5, kLimitsGuid = 0xf4b346e3;
constexpr uint32_t kReagentGuidTable = 0x1004, kLimitsTable = 0x1003, kTargetTable = 0x140;
constexpr uint32_t kSpellGuids = 0x9001a000, kReagentGuids = 0x7002c000; // by number
constexpr uint32_t kInfoTable = 0x9100, kCountsTable = 0x9200;           // of a spell, by number

struct SpellWorld;
inline SpellWorld *gSpells = nullptr;

struct SpellWorld : DialogWorld {
    enum : uint32_t { kInventoryId = 0x21, kSimId = 11 };

    Win tabs{"tabs", Book::kTabs}, spellPage{"spellPage", Book::kSpellPage}, reagentArea{"reagentArea", Book::kReagents},
        goodHost{"goodHost", Book::kGoodBar}, evilHost{"evilHost", Book::kEvilBar},
        progressHost{"progressHost", Book::kProgressBar};
    TabButton neutralTab{"neutralTab", Book::kNeutralTab}, goodTab{"goodTab", Book::kGoodTab}, evilTab{"evilTab", Book::kEvilTab},
        reagentTab{"reagentTab", Book::kReagentTab};
    Button accept{"accept", Book::kAcceptButton};
    TextControl nameText{"nameText", Book::kNameText}, spellName{"spellName", Book::kSpellName},
        description{"description", Book::kSpellDescription}, reagentsTitle{"reagentsTitle", Book::kReagentsTitle};
    KeyedListBox list{"list", Book::kSpellList};
    PortraitFrame portrait;
    Mark neutralMark{"neutralMark", Book::kNeutralMark}, evilMark{"evilMark", Book::kEvilMark}, goodMark{"goodMark", Book::kGoodMark},
        goodPicture{"goodPicture", Book::kGoodPicture}, evilPicture{"evilPicture", Book::kEvilPicture},
        neutralPicture{"neutralPicture", Book::kNeutralPicture};

    Behavior targetBehavior{"targetBehavior"};
    Definition *spellScripts, *limits;
    Token token{"token", Book::kTokenGuid}, otherToken{"otherToken", 0x1234};
    WitchInventory witchInventory;
    Sim *witch;

    std::map<int32_t, uint32_t> spellGuids, reagentGuids; // what the scripts answer, by number
    int16_t lastSpell = 40;
    std::set<std::string> failingTrees;
    std::map<std::string, std::string> gridProperties = {{"kExpandedRows", "2"}, {"kExpandedColumns", "0x3"}};
    std::map<uint32_t, bool> barsChanged;

    std::vector<std::unique_ptr<ReagentCell>> cells_;
    size_t cellCount = 3;
    bool pictures = true;
    std::function<void(ReagentCell &)> tweakCell = [](ReagentCell &) {};

    explicit SpellWorld(difftest::Context &ctx) : DialogWorld(ctx)
    {
        difftest::NotCounted quiet;
        gSpells = this;
        propertyHost = Book::kListProperties;
        properties = kListProperties;
        properties["kListBoxIconNewSpell"] = "0x104";
        properties["kListBoxIconGutter"] = "7";
        portraitWidth = 48;
        scripts[Book::kScript] = &dialog;
        makePanel = [this] { return MakeCell(); };

        for (Win *window : {&tabs, &spellPage, &reagentArea, &goodHost, &evilHost, &progressHost, &portrait.frame})
            Place(*window, dialog);
        for (Control *control : std::initializer_list<Control *>{&accept, &nameText, &list, &neutralMark, &evilMark, &goodMark,
                                                                 &goodPicture, &evilPicture, &neutralPicture})
            Place(*control, dialog);
        for (Control *tab : std::initializer_list<Control *>{&neutralTab, &goodTab, &evilTab, &reagentTab}) Place(*tab, tabs);
        for (Control *text : std::initializer_list<Control *>{&spellName, &description, &reagentsTitle}) Place(*text, spellPage);
        WatchControl(portrait.mask);
        WatchControl(portrait.picture);
        reagentArea.gen.On<3, 0>([this](const uint32_t *) { return U(&reagentArea); });

        const auto makeBar = classes[cITSWinProcFillBar::kClassId];
        classes[cITSWinProcFillBar::kClassId] = [this, makeBar] {
            difftest::NotCounted quiet;
            Obj *const bar = makeBar();
            if (hasBarClass) bar->faces[cITSWinProcFillBar::kIid] = bar;
            // Whether it counts as changed at the end is compared, not how often that is set.
            bar->On<11, 1>([this, bar](const uint32_t *a) {
                difftest::NotCounted quiet;
                barsChanged[U(bar)] = (a[0] & 0xff) != 0;
                return 0u;
            });
            return bar;
        };
        thumbnails.On<9, 7>([this](const uint32_t *a) {
            Log("portrait of " + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff));
            if (!portraitWidth) return Put(a[4], nullptr), false;
            return Make<Buffer>("portrait of " + NameOf(a[0]), portraitWidth, portraitWidth).Query(a[3], a[4]);
        });
        thumbnails.On<30, 7>([this](const uint32_t *a) {
            Log("picture of " + NameOf(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6]));
            if (!pictures) return Put(a[4], nullptr), false;
            return Make<Buffer>("picture of " + NameOf(a[0]), a[1], a[2]).Query(a[3], a[4]);
        });

        witch = &AddSim(kSimId, "Wanda", "Hex");
        witch->onLot = true;
        witch->personData[0x1f] = kInventoryId;
        neighborById[kSimId + 0x300] = &witch->neighbor; // by the row of the person on the lot
        inventory = witchInventory.As<cITSInventory>();
        for (Token *each : {&otherToken, &token}) {
            witchInventory.list.emplace_back(each->As<cITSInventoryToken>());
            watched.push_back(each);
        }

        // Spell 1 to 40, some of them there; the reagents 0 to 22, some of them too.
        spellScripts = &AddDefinition(kScriptsGuid, "scripts");
        limits = &AddDefinition(kLimitsGuid, "limits");
        AddTable(limits->behavior, kLimitsTable, {{4, 100}, {5, -100}});
        WatchDefinition(*spellScripts), WatchDefinition(*limits);
        watched.push_back(&targetBehavior);
        AddTable(targetBehavior, kTargetTable, {{0x11, 200}, {0x12, -200}});
        for (int32_t number : {0, 2, 15, 16, 22}) AddReagent(number);
        AddSpell(1, 1000, 5, {{0, 2}, {2, 1}});
        AddSpell(2, 1000, 2, {{15, 0}, {16, 300}});
        AddSpell(4, 1000, 9, {{2, 1}});
        AddSpell(16, 500, 7, {{0, -1}, {2, 4}}); // a side of its own is the good one
        AddSpell(17, -1000, 12, {{2, 3}});
        AddSpell(18, -1000, 1, {{22, 1}});
        AddSpell(20, -1000, 3, {});
        AddSpell(33, 0, 11, {{0, 1}, {2, 2}, {15, 3}, {16, 4}, {22, 5}});
        AddSpell(35, 0, 4, {{16, 6}});
        AddSpell(40, 0, 6, {{16, 7}});
        spellGuids[21] = 0x5555; // the script knows it, the catalog doesn't
        SetKnown({1, 2, 16, 17, 18, 33, 40}, {2, 17, 40}, {0, 2, 16, 22}, {2, 22});
        SetAlignment(350);
        token.properties[Book::kProgress] = 420;

        arguments = {{0, kSimId}, {1, 99}};
        target.GetObj<89>(ownTrees);
        target.On<20, 2>([this](const uint32_t *a) { return SetArgument(a[0], static_cast<uint16_t>(a[1]), true), 0u; });
        target.On<241, 7>([this](const uint32_t *a) { return RunTree(a); });
    }
    ~SpellWorld()
    {
        difftest::NotCounted quiet;
        InventoryTokenList().swap(witchInventory.list);
        gSpells = nullptr;
    }

    void SetArgument(uint32_t index, uint16_t value, bool log)
    {
        if (log) Log("target.SetArgument(" + N(index) + "," + X(value) + ")");
        difftest::NotCounted quiet;
        arguments[index] = value;
    }
    bool RunTree(const uint32_t *a)
    {
        const std::string tree = reinterpret_cast<const char *>(a[2]);
        const bool runs = failingTrees.count(tree) == 0;
        const auto answer = [this](uint32_t words) {
            SetArgument(0, static_cast<uint16_t>(words), false);
            SetArgument(1, static_cast<uint16_t>(words >> 16), false);
        };
        const auto answerGuid = [&](const std::map<int32_t, uint32_t> &guids) {
            const auto found = guids.find(static_cast<int16_t>(vacdlg::Find(arguments, 0u)));
            if (found == guids.end()) return false;
            answer(found->second);
            return true;
        };
        bool result = runs;
        if (runs && tree == "CT - Code - Get No Spells") SetArgument(0, static_cast<uint16_t>(lastSpell), false);
        if (runs && tree == "CT - Code - Get GUID By Spell Num") result = answerGuid(spellGuids);
        if (runs && tree == "CT - Code - Get in Temp 0,1 Guid of Reagent") result = answerGuid(reagentGuids);
        if (runs && tree == "CT - Code - Return Tuning And Type") {
            for (const auto &[number, guid] : spellGuids) {
                auto *const spell = reinterpret_cast<Definition *>(vacdlg::Find(records, guid));
                if (spell && U(&spell->behavior) == a[0])
                    answer((kInfoTable + static_cast<uint32_t>(number)) | (kCountsTable + static_cast<uint32_t>(number)) << 16);
            }
        }
        Log("target.Run(" + NameOf(a[0]) + "," + N(a[1]) + "," + tree + "," + X(a[3]) + "," + N(a[4]) + "," + N(a[5]) + "," +
            N(a[6] & 0xff) + ")->" + N(result));
        return result;
    }

    Definition &AddDefinition(uint32_t guid, const std::string &label)
    {
        difftest::NotCounted quiet;
        definitions_.push_back(std::make_unique<Definition>(label));
        records[guid] = definitions_.back().get();
        return *definitions_.back();
    }
    void WatchDefinition(const Definition &definition)
    {
        for (const Obj *part : std::initializer_list<const Obj *>{&definition, &definition.behavior, &definition.title,
                                                                  &definition.text})
            watched.push_back(part);
        for (const auto &table : definition.behavior.tables) watched.push_back(table.second);
    }
    Constants &AddTable(Behavior &behavior, uint32_t id, const std::map<int32_t, int16_t> &values)
    {
        difftest::NotCounted quiet;
        tables_.push_back(std::make_unique<Constants>(behavior.name + ".table" + X(id)));
        tables_.back()->values = values;
        behavior.tables[id] = tables_.back().get();
        return *tables_.back();
    }
    // `watch`: that nothing keeps it is compared.
    Definition &AddSpell(int32_t number, int16_t alignment, int16_t place, const std::map<int32_t, int16_t> &counts,
                         int16_t kind = 2, bool watch = true)
    {
        const uint32_t guid = spellGuids[number] = kSpellGuids + static_cast<uint32_t>(number);
        Definition &spell = AddDefinition(guid, "spell" + N(number));
        const auto n = static_cast<uint32_t>(number);
        AddTable(spell.behavior, kInfoTable + n, {{0, alignment}, {15, kind}, {16, place}});
        AddTable(spell.behavior, kCountsTable + n, counts);
        if (watch) WatchDefinition(spell);
        return spell;
    }
    Definition &AddReagent(int32_t number)
    {
        const uint32_t guid = reagentGuids[number] = kReagentGuids + static_cast<uint32_t>(number);
        Definition &reagent = AddDefinition(guid, "reagent" + N(number));
        WatchDefinition(reagent);
        Behavior &scripts_ = spellScripts->behavior;
        Constants &table = scripts_.tables.count(kReagentGuidTable) ? *scripts_.tables[kReagentGuidTable]
                                                                    : AddTable(scripts_, kReagentGuidTable, {});
        table.values[2 * number] = static_cast<int16_t>(guid);
        table.values[2 * number + 1] = static_cast<int16_t>(guid >> 16);
        return reagent;
    }
    void SetAlignment(int16_t alignment) { token.properties[Book::kAlignment] = static_cast<uint16_t>(alignment); }
    // What the Sim knows, but for the new ones: they were not in the list yet.
    void SetKnown(const std::set<int32_t> &spells, const std::set<int32_t> &newSpells, const std::set<int32_t> &reagents,
                  const std::set<int32_t> &newReagents)
    {
        const auto set = [this](std::initializer_list<int32_t> words, int32_t bit) {
            token.properties[words.begin()[bit / 16]] |= static_cast<uint16_t>(1 << bit % 16);
        };
        for (int32_t property = Book::kKnownSpells; property <= Book::kSeenReagents + 1; ++property)
            token.properties[property] = 0;
        for (int32_t spell : spells) {
            set({2, 3, 6}, spell - 1);
            if (!newSpells.count(spell)) set({7, 8, 9}, spell - 1);
        }
        for (int32_t reagent : reagents) {
            set({4, 5}, reagent);
            if (!newReagents.count(reagent)) set({10, 11}, reagent);
        }
    }
    Win *MakeCell()
    {
        difftest::NotCounted quiet;
        cells_.push_back(std::make_unique<ReagentCell>("cell" + Count(cells_.size())));
        ReagentCell &cell = *cells_.back();
        WatchWindow(cell.window);
        for (Control *control : std::initializer_list<Control *>{&cell.frame, &cell.picture, &cell.button, &cell.count})
            WatchControl(*control);
        watched.push_back(&cell.mask);
        tweakCell(cell);
        return &cell.window;
    }
    void LogShown()
    {
        std::string line = "shown:";
        for (const Mark *mark : {&goodMark, &neutralMark, &evilMark, &goodPicture, &neutralPicture, &evilPicture})
            if (mark->shown) line += " " + mark->name;
        line += "; on:";
        for (const TabButton *tab : {&goodTab, &neutralTab, &evilTab, &reagentTab})
            if (tab->isOn) line += " " + tab->name;
        for (const auto &bar : barsChanged) line += bar.second ? "; a bar is changed" : "; a bar is not changed";
        Log(line);
    }

    Obj *ownTrees = &targetBehavior;
    std::vector<std::unique_ptr<Definition>> definitions_;
    std::vector<std::unique_ptr<Constants>> tables_;
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

inline bool __fastcall StandSpellProperties(cTSUIPropertyTable *table, void *edx, cIGZWin *window, uint32_t id)
{
    if (!window || id != Book::kGridProperties) return StandReadProperties(table, edx, window, id);
    for (const auto &property : gSpells->gridProperties) CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

// cTSWinProcGrid has tests of its own (tests/ui_win_proc_grid_popup.cpp). These do on both sides what counts for the grid of
// reagents: keep the window, make the cells and fill a page of them.
inline void __fastcall StandReagentPage(cTSWinProcGrid *grid, void *, uint32_t page)
{
    grid->mCurrentPage = page;
    uint32_t item = page * static_cast<uint32_t>(grid->mCells.size());
    Log("page " + N(static_cast<int32_t>(page)) + " of " + N(static_cast<int32_t>(CallSlot<uint32_t>(grid, 25))));
    for (cTSWinProcGrid::GridCell &cell : grid->mCells) {
        const bool filled = CallSlot<bool>(grid, 27, &cell, item);
        Log("item " + N(static_cast<int32_t>(item++)) + ": " + N(filled));
        if (filled) grid->SyncCellSelection(&cell);
    }
}
inline void __fastcall StandReagentLayout(cITSWinProcGrid *face, void *)
{
    auto *const grid = static_cast<cTSWinProcGrid *>(face);
    Log("layout " + N(static_cast<int32_t>(grid->mRows[0])) + "/" + N(static_cast<int32_t>(grid->mMaxCells[0])) + ", script " +
        X(grid->mThumbnailScriptId) + ", page " + N(static_cast<int32_t>(grid->mCurrentPage)) + ", " + Count(grid->mCells.size()) +
        " cells");
    while (grid->mWindow && grid->mCells.size() < gSpells->cellCount) {
        cTSWinProcGrid::GridCell cell;
        const bool made = CallSlot<bool>(grid, 28, grid->mWindow.Get(), &cell);
        Log("new cell: " + N(made) + " " + NameOf(U(cell.mWindow.Get())) + N(static_cast<bool>(cell.mWinProc)));
        if (!made) break;
        grid->mCells.push_back(cell);
    }
    StandReagentPage(grid, nullptr, grid->mCurrentPage);
}
inline bool __fastcall StandReagentsAttached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    Log("grid attached to " + NameOf(U(window)) + " in " + NameOf(U(grid->mWindow.Get())) + ", flags " + X(grid->mFlags) +
        (message ? ", message" : ""));
    return window != nullptr;
}
inline bool __fastcall StandReagentsDetached(cTSWinProcGrid *grid, void *, ifaces::cIGZWin *window, WindowMessage *)
{
    Log("grid detached from " + NameOf(U(window)));
    grid->mWindow = nullptr;
    return true;
}

struct SpellStands : BusinessStands {
    shape::StandIn spellProperties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandSpellProperties};
    shape::StandIn stepBar{0x623f89, const_cast<uint8_t *>(&cTSWinProcStepFillBar_Constructor), &FakeStepBar::Construct};
    shape::StandIn layout{0x747151,
                          shape::VirtualMemberCode(&cTSWinProcGrid::UpdateLayout,
                                                   static_cast<void *const *>(const_cast<void *>(cTSWinProcGrid::OwnGridVTable()))),
                          &StandReagentLayout};
    shape::StandIn page{0x7479f0, invfx::GridBody(&cTSWinProcGrid::SetPage), &StandReagentPage};
    shape::StandIn attached{0x74892f, invfx::GridBody(&cTSWinProcGrid::OnGenMessage5), &StandReagentsAttached};
    shape::StandIn detached{0x748c31, invfx::GridBody(&cTSWinProcGrid::OnGenMessage6), &StandReagentsDetached};
};

} // namespace spellfx
