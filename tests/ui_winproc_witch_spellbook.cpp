// Differential tests for cTSWinProcWitchSpellbook (src/ui/cTSWinProcWitchSpellbook.h), in the world of
// tests/ui_winproc_witch_spellbook_fx.h. Its grid of reagents has tests of its own (tests/ui_winproc_reagent_grid.cpp).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x71d043 (a click on a tab), 0x71d68e (the marks by the bars, and whether a bar counts as changed) and 0x71d4b6 (the
//     side's picture): how the tabs, marks, pictures and bars are after a step is compared, not the way there. The original
//     goes it in an order that differs from case to case: 0x71d0ec and 0x71d0bc, 0x71d968 and 0x71d9c0, 0x71d5ae and 0x71d634.
//   - 0x71d68e without the neutral mark for a Sim in the neutral range, whose null 0x71d9b5 follows. The script has it.
//   - 0x71cb9e (attached) without the script's own controls (0x71ccbc follows the null of the tabs), and 0x71d35f without the
//     Sim's token (0x71d598 follows its null right after): the game's scripts and witches have them.
//   - 0x71df81: without a font for the list the original sets none (0x71e156), ours the lists' default one. The script names
//     one.
//   - 0x71cb9e: a dialog is attached once. The original keeps the spells' places when it is detached (0x71d319 is the last
//     that it clears) and would have every spell twice, and delete it twice, the next time.
//   - 0x71c48d: two spells with one place in the list. The original has the second one twice (0x71c4d3) and deletes it twice;
//     ours has it once (tested on ours alone). Each spell of the game has a place of its own.
//   - 0x71d1d9 (detached): the original keeps the address of the selected spell (0x71d319 is the last that it clears), which it
//     does not use again before the next selection.
//   - 0x71b90a: in which order the parts of a spell are let go of is not compared (0x71b92d: the name first).
//   - 0x71e282 leaks a spell that is not for the list (0x71e58a): what still counts such a spell's parts is not compared.
// testselect: src/ui/StandaloneDialogParts.size.cpp, src/ui/StandaloneDialogParts.h
#include "ui_winproc_witch_spellbook_fx.h"

using namespace spellfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcWitchSpellbook+0", Book::kOriginalVTable, &Book::OwnVTable},
    {"cTSWinProcWitchSpellbook+8", Book::kOriginalFaceVTable, &Book::OwnFaceVTable},
    {"cTSWinProcWitchSpellbook+12", Book::kOriginalObjectDialogVTable, &Book::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void LogState(Subject<Book> &book, SpellWorld &world)
{
    Log(StateOf(book) + ", page " + N(static_cast<int32_t>(book->mPage)) + ", person " + NameOf(U(book->mPerson.Get())) +
        ", target " + NameOf(U(book->mTarget)) + ", token " + NameOf(U(book->mToken.Get())) + ", selected " +
        (!book->mWindow ? "" : book->mSelected ? N(book->mSelected->mNumber) : "nothing"));
    const auto logSpells = [](const char *what, const Book::SpellList &spells) {
        std::string line = std::string(what) + ":";
        for (const auto &spell : spells)
            line += " " + N(spell->mNumber) + "=" + X(spell->mGuid) + (spell->mKnown ? " known" : "") + (spell->mIsNew ? " new" : "") +
                    " " + NameOf(U(spell->mName.Get())) + " " + NameOf(U(spell->mDescription.Get())) + " " +
                    NameOf(U(spell->mInfo.Get())) + " " + NameOf(U(spell->mReagentCounts.Get())) + ";";
        Log(line);
    };
    logSpells("good", book->mGoodSpells);
    logSpells("neutral", book->mNeutralSpells);
    logSpells("evil", book->mEvilSpells);
    logSpells("reagents", book->mReagentPage);
    std::string line = "takes:";
    for (const WitchReagentCount *reagent : book->mReagentCounts) line += " " + N(reagent->mCount) + " of " + X(reagent->mGuid);
    Log(line);
    line = "bits:";
    for (uint16_t bits : book->mKnownSpells) line += " " + X(bits);
    for (uint16_t bits : book->mKnownReagents) line += " " + X(bits);
    for (uint16_t bits : book->mSeenSpells) line += " " + X(bits);
    for (uint16_t bits : book->mSeenReagents) line += " " + X(bits);
    Log(line);
    world.LogShown();
}

void Bind(Subject<Book> &book, Obj *target, Obj *frame)
{
    book.CallFace<void>(kObjectFace, 5, target);
    book->mState = 0x33;
    book.CallFace<void>(kObjectFace, 6, frame, nullptr);
    Log(StateOf(book) + ", person " + NameOf(U(book->mPerson.Get())) + ", target " + NameOf(U(book->mTarget)));
}

// A selection in the list is a message to the dialog.
void Listen(Subject<Book> &book, SpellWorld &world)
{
    difftest::NotCounted quiet;
    world.list.selectionChanged = [&book, &world] { Command(book, &world.dialog, kCommandListSelection, Book::kSpellList); };
}

// The dialog's children go first, as with a real window.
void Leave(Subject<Book> &book, SpellWorld &world)
{
    if (world.reagentArea.proc) CallSlot<bool>(&world.reagentArea, 5);
    if (world.progressHost.proc) CallSlot<bool>(&world.progressHost, 5);
    Detach(book, world.dialog);
    LogState(book, world);
}

void Open(Subject<Book> &book, SpellWorld &world)
{
    Bind(book, &world.target, &world.frame);
    Attach(book, &world.dialog);
    LogState(book, world);
}
void OpenAndLeave(Subject<Book> &book, SpellWorld &world)
{
    Open(book, world);
    Leave(book, world);
}

using Tweak = std::function<void(SpellWorld &)>;
template <class Scenario>
void CompareBook(difftest::Context &ctx, const std::string &what, const std::string &expected, const Tweak &tweak,
                 Scenario scenario)
{
    CompareBoth<Book, SpellWorld>(ctx, what, expected, tweak, [&scenario](Subject<Book> &book, SpellWorld &world) {
        book.Call<uint32_t>(1); // the scenario's own reference: the grid counts the dialog and lets go of it
        scenario(book, world);
    });
}

} // namespace

DIFF_TEST(TSWinProcWitchSpellbook_Lifetime, 0x71be3e) // and 0x71b735, 0x71ba23, 0x71bdb4, 0x71c0ae
{
    SpellStands stands;
    CheckNew(ctx, "WitchSpellbook", 0x71be3e, &Book::Create, 8, false,
             {cITSObjectDialog::kIID, cITSWinProcWitchSpellbook::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Book>(ctx, "WitchSpellbook");
    CheckLifetime<Book>(
        ctx, "WitchSpellbook",
        [](Book &book, BusinessWorld &world) {
            Fill(world, book.mScrollbarArrows, "arrows");
            Fill(world, book.mScrollbarThumb, "thumb");
            Fill(world, book.mScrollbarContainer, "container");
            Fill(world, book.mReagentWindow, "reagentWindow");
            Fill(world, book.mNewIcon, "icon");
            Fill(world, book.mReagentGrid, "grid");
            Fill(world, book.mWindow, "window");
            Fill(world, book.mAcceptBtn, "accept");
            Fill(world, book.mNameText, "name");
            Fill(world, book.mUnidentifiedB4, "b4");
            Fill(world, book.mPortrait, "portrait");
            Fill(world, book.mUnidentifiedBc, "bc");
            Fill(world, book.mGoodBar, "goodBar");
            Fill(world, book.mEvilBar, "evilBar");
            Fill(world, book.mSpellPage, "page");
            Fill(world, book.mDescriptionText, "description");
            Fill(world, book.mSpellNameText, "spellName");
            Fill(world, book.mReagentsTitle, "title");
            Fill(world, book.mToken, "token");
            Fill(world, book.mGoodTab, "goodTab");
            Fill(world, book.mEvilTab, "evilTab");
            Fill(world, book.mNeutralTab, "neutralTab");
            Fill(world, book.mReagentTab, "reagentTab");
            Fill(world, book.mSpellListBox, "list");
            Fill(world, book.mPerson, "person");
        },
        [](const Book &book) {
            Log("script " + X(book.mScriptInstance) + ", showing " + N(book.mShowing) + ", selected " +
                N(book.mSelected != nullptr) + ", spells " +
                Count(book.mGoodSpells.size() + book.mEvilSpells.size() + book.mNeutralSpells.size() + book.mReagentPage.size() +
                      book.mReagentCounts.size() + book.mGoodOrder.size() + book.mEvilOrder.size() + book.mNeutralOrder.size() +
                      book.mSpellsByPlace.size()));
        });
}

DIFF_TEST(TSWinProcWitchSpellbook_Bind, 0x71c5ac)
{
    SpellStands stands;
    const Variant<SpellWorld> variants[] = {
        {"on the lot", kAsItIs<SpellWorld>},
        {"away", [](SpellWorld &w) { w.witch->onLot = false; }},
        {"unknown", [](SpellWorld &w) { w.arguments[0] = 0xfff0; }},
        {"without neighbors", [](SpellWorld &w) { w.neighborsObj = nullptr; }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        CompareBook(ctx, std::string("bound: ") + variant.name, "target.SetArgument(0,0x0)", variant.tweak,
                    [](Subject<Book> &book, SpellWorld &world) {
                        Bind(book, &world.target, &world.frame);
                        if (!book->mPerson) book.Call<void>(29); // the name of nobody
                    });
}

DIFF_TEST(TSWinProcWitchSpellbook_BindNothing, 0x71c5ac)
{
    SpellStands stands;
    CompareBook(ctx, "bound to nothing", "state 51, window null, person null, target target", kAsItIs<SpellWorld>,
                [](Subject<Book> &book, SpellWorld &world) {
                    Bind(book, nullptr, &world.frame);
                    Bind(book, &world.target, nullptr);
                });
    CompareBook(ctx, "bound without objects", "person null", [](SpellWorld &w) { w.objectsObj = nullptr; },
                [](Subject<Book> &book, SpellWorld &world) { Bind(book, &world.target, &world.frame); });
    CompareBook(ctx, "bound without a world", "person null", [](SpellWorld &w) { w.cells.Set(0x10cc288, nullptr); },
                [](Subject<Book> &book, SpellWorld &world) { Bind(book, &world.target, &world.frame); });
}

// 0x71cb9e and 0x71d1d9, 0x71ca50, 0x71c6df, 0x71db29, 0x71df81, 0x71e6fc, 0x71de67
DIFF_TEST(TSWinProcWitchSpellbook_Window, 0x71cb9e)
{
    SpellStands stands;
    const Variant<SpellWorld> variants[] = {
        {"as it is", kAsItIs<SpellWorld>},
        {"with tabs that were on", [](SpellWorld &w) { w.goodTab.isOn = w.reagentTab.isOn = true; }},
        {"without a portrait", [](SpellWorld &w) { DialogWorld::Remove(w.dialog, w.portrait.frame); }},
        {"without the portrait's mask", [](SpellWorld &w) { DialogWorld::Remove(w.portrait.frame, w.portrait.mask); }},
        {"without the mask's image", [](SpellWorld &w) { w.portrait.mask.image = nullptr; }},
        {"without the portrait's picture", [](SpellWorld &w) { DialogWorld::Remove(w.portrait.frame, w.portrait.picture); }},
        {"without a picture of the Sim", [](SpellWorld &w) { w.portraitWidth = 0; }},
        {"without pictures", [](SpellWorld &w) { w.cells.Set(0x10cc2a0, nullptr); }},
        {"without the picture service", [](SpellWorld &w) { w.uiServices.On<4, 0>([](const uint32_t *) { return 0u; }); }},
        {"without a place for the progress", [](SpellWorld &w) { DialogWorld::Remove(w.dialog, w.progressHost); }},
        {"without progress", [](SpellWorld &w) { w.token.properties[Book::kProgress] = 0; }},
        {"with less than no progress", [](SpellWorld &w) { w.token.properties[Book::kProgress] = 0xfff0; }},
        {"with the reagents shown", [](SpellWorld &w) { w.reagentArea.flags = 1; }},
        {"with one cell", [](SpellWorld &w) { w.cellCount = 1; }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        CompareBook(ctx, std::string("attached ") + variant.name, "nameText.SetCaption(", variant.tweak, OpenAndLeave);
    // Nothing sets these two; detaching lets go of them all the same.
    CompareBook(ctx, "detached with the two unidentified ones", "unidentified null null", kAsItIs<SpellWorld>,
                [](Subject<Book> &book, SpellWorld &world) {
                    Open(book, world);
                    Fill(world, book->mUnidentifiedB4, "b4");
                    Fill(world, book->mUnidentifiedBc, "bc");
                    Leave(book, world);
                    Log("unidentified " + NameOf(U(book->mUnidentifiedB4.Get())) + " " + NameOf(U(book->mUnidentifiedBc.Get())));
                });
    CompareBook(ctx, "attached to nothing", "attached 0", kAsItIs<SpellWorld>, [](Subject<Book> &book, SpellWorld &world) {
        Attach(book, nullptr);
        LogState(book, world);
    });
}

DIFF_TEST(TSWinProcWitchSpellbook_Knowledge, 0x71e282) // and 0x71b5a2, 0x71b90a, 0x71d35f, 0x71c48d, 0x71dc3f, 0x71c88f
{
    SpellStands stands;
    const auto failing = [](const char *tree) {
        return [tree](SpellWorld &w) {
            difftest::NotCounted quiet;
            w.failingTrees.insert(tree);
        };
    };
    const Variant<SpellWorld> variants[] = {
        {"nothing", [](SpellWorld &w) { w.SetKnown({}, {}, {}, {}); }},
        {"everything",
         [](SpellWorld &w) {
             std::set<int32_t> spells, reagents;
             for (int32_t i = 1; i <= 48; ++i) spells.insert(i);
             for (int32_t i = 0; i < 32; ++i) reagents.insert(i);
             w.SetKnown(spells, {}, reagents, {});
         }},
        {"everything anew",
         [](SpellWorld &w) {
             std::set<int32_t> spells, reagents;
             for (int32_t i = 1; i <= 48; ++i) spells.insert(i);
             for (int32_t i = 0; i < 32; ++i) reagents.insert(i);
             w.SetKnown(spells, spells, reagents, reagents);
         }},
        {"without the count of spells", failing("CT - Code - Get No Spells")},
        {"without the spells' guids", failing("CT - Code - Get GUID By Spell Num")},
        {"without the reagents' guids", failing("CT - Code - Get in Temp 0,1 Guid of Reagent")},
        {"without spells", [](SpellWorld &w) { w.lastSpell = -1; }},
        {"with spell 0 only", [](SpellWorld &w) { w.lastSpell = 0; }},
        {"with the first spell", [](SpellWorld &w) { w.lastSpell = 1; }},
        {"with a spell 0", [](SpellWorld &w) { w.AddSpell(0, 1000, 20, {}); }},
        {"with a reagent beyond the last", [](SpellWorld &w) { w.AddReagent(23); }},
        {"with places beyond 0x7fff", [](SpellWorld &w) { w.AddSpell(3, 1000, -5, {{2, 1}}); }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        CompareBook(ctx, std::string("knows ") + variant.name, "nameText.SetCaption(", variant.tweak,
                    [](Subject<Book> &book, SpellWorld &world) {
                        Open(book, world);
                        for (uint32_t tab : {Book::kEvilTab, Book::kReagentTab, Book::kNeutralTab, Book::kGoodTab})
                            Click(book, world.dialog, tab);
                        LogState(book, world);
                        Leave(book, world);
                    });
    // Each bit alone, so that each has its spell and its reagent.
    for (int32_t bit = 0; bit < 48; ++bit) {
        CompareBook(ctx, "knows " + N(bit), "nameText.SetCaption(",
                    [bit](SpellWorld &w) {
                        if (!w.spellGuids.count(bit + 1)) w.AddSpell(bit + 1, 1000, static_cast<int16_t>(50 + bit), {{2, 1}});
                        if (!w.reagentGuids.count(bit)) w.AddReagent(bit);
                        w.lastSpell = 48;
                        w.SetKnown({bit + 1}, {}, {bit < 31 ? bit : 31}, {});
                    },
                    OpenAndLeave);
    }
    // No inventory, or none with the token, is no witch's: the token is as it was.
    CompareBook(ctx, "a spell that is not for the list", "good: 2=",
                [](SpellWorld &w) {
                    w.AddSpell(5, 1000, 1, {{2, 1}}, 1, false);
                    w.AddSpell(6, 1000, 3, {{2, 1}}, 3, false);
                },
                OpenAndLeave);
}

// Ours alone: see the head of this file.
DIFF_TEST(TSWinProcWitchSpellbook_SharedPlace, 0x71c48d)
{
    SpellStands stands;
    SpellWorld world(ctx);
    world.AddSpell(3, 1000, 2, {{2, 1}}); // where spell 2 is
    gLog.clear();
    difftest::AllocationCounter counter;
    {
        Subject<Book> book(ctx, Route::kOurs);
        book.Call<uint32_t>(1);
        Open(book, world);
        std::vector<int32_t> numbers;
        for (const auto &spell : book->mGoodSpells) numbers.push_back(spell->mNumber);
        ++ctx.cases;
        if (numbers != std::vector<int32_t>{3, 1, 16, 4}) ctx.Fail("a shared place: %zu spells", numbers.size());
        Leave(book, world);
        ++ctx.cases;
        if (book->mSelected) ctx.Fail("detached with a selected spell");
    }
    ++ctx.cases;
    if (counter.Blocks() != 0) ctx.Fail("a shared place: blocks left");
}

DIFF_TEST(TSWinProcWitchSpellbook_Alignment, 0x71d68e) // and 0x71d4b6
{
    SpellStands stands;
    const int16_t alignments[] = {-1000, -999, -1001, -201, -200, -199, -101, -100, -99, -1, 0,
                                  1,     99,   100,   101,  199,  200,  201,  999,  1000, 1001};
    for (int16_t alignment : alignments)
        CompareBook(ctx, "alignment " + N(alignment), "goodHost.SetWinProc", [alignment](SpellWorld &w) { w.SetAlignment(alignment); },
                    OpenAndLeave);
    const Variant<SpellWorld> variants[] = {
        {"without the good bar's place", [](SpellWorld &w) { DialogWorld::Remove(w.dialog, w.goodHost); }},
        {"without the evil bar's place", [](SpellWorld &w) { DialogWorld::Remove(w.dialog, w.evilHost); }},
        {"without the bars' class", [](SpellWorld &w) { w.hasBarClass = false; }},
        {"without the marks of the ends",
         [](SpellWorld &w) {
             for (const Mark *mark : {&w.goodMark, &w.evilMark}) DialogWorld::Remove(w.dialog, *mark);
         }},
        {"with hidden marks",
         [](SpellWorld &w) {
             for (Mark *mark : {&w.goodMark, &w.evilMark, &w.neutralMark, &w.goodPicture, &w.evilPicture, &w.neutralPicture})
                 mark->shown = false;
         }},
        {"without the limits", [](SpellWorld &w) { w.limits->behavior.tables.clear(); }},
        {"without the target's limits", [](SpellWorld &w) { w.targetBehavior.tables.clear(); }},
        {"with limits the other way round",
         [](SpellWorld &w) { std::swap(w.targetBehavior.tables[kTargetTable]->values[0x11], w.targetBehavior.tables[kTargetTable]->values[0x12]); }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        for (int16_t alignment : {-1000, -50, 0, 50, 1000})
            CompareBook(ctx, std::string("alignment ") + N(alignment) + " " + variant.name, "shown:",
                        [&variant, alignment](SpellWorld &w) {
                            w.SetAlignment(static_cast<int16_t>(alignment));
                            variant.tweak(w);
                        },
                        OpenAndLeave);
    for (int16_t alignment : {-1000, 1000})
        CompareBook(ctx, "alignment " + N(alignment) + " without the neutral mark", "shown:",
                    [alignment](SpellWorld &w) {
                        w.SetAlignment(static_cast<int16_t>(alignment));
                        DialogWorld::Remove(w.dialog, w.neutralMark);
                    },
                    OpenAndLeave);
}

DIFF_TEST(TSWinProcWitchSpellbook_Pages, 0x71d043) // and 0x71d181, 0x71ca90, 0x71e889, 0x71ca20, 0x71c88f
{
    SpellStands stands;
    const auto browse = [](Subject<Book> &book, SpellWorld &world) {
        Open(book, world);
        Listen(book, world);
        for (uint32_t tab : {Book::kNeutralTab, Book::kReagentTab, Book::kEvilTab, Book::kGoodTab, Book::kReagentTab, Book::kGoodTab}) {
            Click(book, world.dialog, tab);
            LogState(book, world);
            for (uint32_t row = 0; row < world.list.rows.size(); ++row) {
                world.list.selected = static_cast<int32_t>(row);
                Command(book, &world.dialog, kCommandListSelection, Book::kSpellList);
                LogState(book, world);
            }
        }
        // Nothing selected, another list, another message, and no tab on at all.
        world.list.selected = -1;
        Command(book, &world.dialog, kCommandListSelection, Book::kSpellList);
        world.list.selected = 0;
        Command(book, &world.dialog, kCommandListSelection, Book::kSpellList + 1);
        Command(book, &world.dialog, 0x5555, Book::kSpellList);
        Command(book, &world.dialog, kCommandButtonClick, 5);
        Command(book, &world.dialog, kCommandButtonClick, 0);
        Command(book, nullptr, kCommandButtonClick, Book::kEvilTab);
        LogState(book, world);
        WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, Book::kAcceptButton);
        Log("slot 26: " + N(book.Call<bool>(26, &world.dialog, &message)));
        Leave(book, world);
    };
    const Variant<SpellWorld> variants[] = {
        {"as it is", kAsItIs<SpellWorld>},
        {"with a count for more reagents than there are", [](SpellWorld &w) { w.AddSpell(3, 1000, 21, {{30, 2}}); w.SetKnown({3}, {}, {}, {}); }},
        {"knowing only evil", [](SpellWorld &w) { w.SetKnown({17, 18, 20}, {20}, {}, {}); }},
        {"knowing only reagents", [](SpellWorld &w) { w.SetKnown({}, {}, {0, 16}, {16}); }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        CompareBook(ctx, std::string("browsed ") + variant.name, "description.SetCaption(What ", variant.tweak, browse);
}

DIFF_TEST(TSWinProcWitchSpellbook_Close, 0x71bfb7) // and 0x71bdf5, 0x71c58d, 0x71be84, 0x71c598
{
    SpellStands stands;
    CompareBook(ctx, "answered", "winMgr.SendInputEvent(0xf,dialog,1)", kAsItIs<SpellWorld>,
                [](Subject<Book> &book, SpellWorld &world) {
                    Click(book, world.dialog, Book::kAcceptButton); // without a window
                    Log("slot 27: " + N(book.Call<bool>(27)));
                    Log(StateOf(book));
                    PressKeys(book, world.dialog);
                    book->mWindow = world.dialog.As<ifaces::cIGZWin>();
                    Log("slot 27 without a token: " + N(book.Call<bool>(27)));
                    Log(StateOf(book));
                    Open(book, world);
                    PressKeys(book, world.dialog);
                    Click(book, world.dialog, Book::kAcceptButton);
                    Leave(book, world);
                });
    CompareBook(ctx, "object dialog", "accepted: state", kAsItIs<SpellWorld>, [](Subject<Book> &book, SpellWorld &world) {
        Bind(book, &world.target, &world.frame);
        UseObjectFace(book, world, world.dialog);
        Leave(book, world);
    });
}

DIFF_TEST(TSWinProcWitchSpellbook_Show, 0x71c745) // and 0x71bee4
{
    SpellStands stands;
    const auto leave = [](SpellWorld &world) {
        if (world.progressHost.proc) CallSlot<bool>(&world.progressHost, 5);
    };
    const auto show = [leave](Subject<Book> &book, SpellWorld &world) {
        Bind(book, &world.target, &world.frame);
        Show(book, world, [&] {
            Log("shown once more " + N(book.CallFace<bool>(kObjectFace, 8)));
            Click(book, world.dialog, Book::kAcceptButton);
            leave(world);
        });
        Log(StateOf(book));
    };
    const Variant<SpellWorld> variants[] = {
        {"as it is", kAsItIs<SpellWorld>},
        {"without a toolbar", [](SpellWorld &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a main window", [](SpellWorld &w) { w.mainWindow = nullptr; }},
        {"without a host", [](SpellWorld &w) { w.dialog.parent = nullptr; }},
    };
    for (const Variant<SpellWorld> &variant : variants)
        CompareBook(ctx, std::string("shown ") + variant.name, "winMgr.DoModal(dialog)", variant.tweak, show);
    CompareBook(ctx, "shown without a window manager", "shown 0", [](SpellWorld &w) { w.winMgrService = nullptr; },
                [](Subject<Book> &book, SpellWorld &world) {
                    Bind(book, &world.target, &world.frame);
                    Show(book, world);
                    Leave(book, world);
                });
    CompareBook(ctx, "shown without a script", "shown 0", [](SpellWorld &w) { w.scriptsLoad = false; }, show);
    CompareBook(ctx, "closed while it is modal", "winMgr.DoModal(dialog)", kAsItIs<SpellWorld>,
                [leave](Subject<Book> &book, SpellWorld &world) {
                    Bind(book, &world.target, &world.frame);
                    Show(book, world, [&] {
                        leave(world);
                        CallSlot<bool>(&world.dialog, 5);
                    });
                    Log(StateOf(book));
                });
}
