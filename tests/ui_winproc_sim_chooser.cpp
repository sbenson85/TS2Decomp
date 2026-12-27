// Differential tests for the live mode's column of Sims, cTSWinProcSimChooser, with its class factory (0x62f9bc) and the
// reader of a window's number (0x744a9d). The world it runs in: tests/ui_sim_chooser_fx.h; how the sides are run and what
// is compared: tests/ui_clothing_dialogs_fx.h. The Sims' thumbnails are fakes from the class factory. The bodies folded with
// other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x63181b: more Sims than cells, when a cell could not be made: the original goes by the Sims alone and reads the list's
//    end as a cell (0x631832); ours stops at the last cell. Checked on ours alone.
//  - 0x62fd11: the same, as it shows the Sims with 0x63181b (0x631832).
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcSimChooser.size.cpp
#include "fuzz_helpers.h"
#include "ui_sim_chooser_fx.h"

#include "rz/cRZUnknownList.h"
#include "ui/cITSUIActionQueue.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcSimChooser.h"
#include "ui/cTSWinProcSimChooserThumbnail.h"

#include <random>

namespace clothing_test {
namespace {

using Chooser = cTSWinProcSimChooser;
using CA = cTSWinProcSimChooserAdapters;
using ThumbFace = cITSWinProcSimChooserThumbnail;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSimChooser+0", Chooser::kOriginalVTable, &Chooser::OwnVTable},
    {"cTSWinProcSimChooser+8", Chooser::kOriginalFaceVTable, &Chooser::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kConstructor{0x62f450, 0, -1, &cTSWinProcSimChooser_Constructor};
const Entry kDeleting{0x62f7b4, 0, 5, Code(&CA::DeletingDestructor)};
const Entry kQueryInterface{0x62fc70, 0, 0, Code(&CA::QueryInterface)};
const Entry kDoWinProcMessage{0x62f94e, 0, 3, Code(&CA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x6318e0, 0, 6, Code(&CA::OnGenMessage5)};
const Entry kOnGenMessage6{0x631d9e, 0, 7, Code(&CA::OnGenMessage6)};
const Entry kHasOthers{0x62fc50, 8, 3, Code(&CA::HasOthers)};
const Entry kShow{0x6300de, 8, 4, Code(&CA::Show)};
const Entry kHide{0x62fc60, 8, 5, Code(&CA::Hide)};
const Entry kLayout{0x62fdeb, 8, 6, Code(&CA::Layout)};
const Entry kUpdate{0x62fd11, 8, 7, Code(&CA::Update)};
const Entry kAttachTo{0x62f7f5, 8, 9, Code(&CA::AttachTo)};
const Entry kDetach{0x62f823, 8, 10, Code(&CA::Detach)};
const Entry kListSims{0x62fb0f, 0, -1, Code(&CA::ListSims)};
const Entry kCountCells{0x62fafb, 0, -1, Code(&CA::CountCells)};
const Entry kSetCellCount{0x62fe17, 0, -1, Code(&CA::SetCellCount)};
const Entry kGetCellScript{0x62fc3b, 0, -1, Code(&CA::GetCellScript)};
const Entry kShowSims{0x63181b, 0, -1, Code(&CA::ShowSims)};
const Entry kArrange{0x631389, 0, -1, Code(&CA::Arrange)};
const Entry kArrangePanels{0x6301d5, 0, -1, Code(&CA::ArrangePanels)};
const Entry kGetSkewerHeight{0x62fa45, 0, -1, Code(&CA::GetSkewerHeight)};
const Entry kShowPanel{0x6300f0, 0, -1, Code(&CA::ShowPanel)};
const Entry kPlaceCells{0x6316fe, 0, -1, Code(&CA::PlaceCells)};
const Entry kNextOverflowPlace{0x6315a0, 0, -1, Code(&CA::NextOverflowPlace)};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

// Reads the window for real: the shared fixture's stand-in leaves the table empty.
bool __fastcall StandLoadMeasures(cTSUIPropertyTable *table, void *, void *window, uint32_t id)
{
    Log("LoadFromChild(" + Tag(window) + "," + Hex(id) + ")");
    WindowThing *const parent = WindowAt(window);
    const auto it = parent->children.find(id);
    return it != parent->children.end() && table->LoadFromWindow(it->second->As<::cIGZWin>());
}
std::function<bool(cIGZScriptableControlSet **)> gLoadCell; // what the script of a cell does
bool __cdecl StandLoadCell(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure, cIGZScriptableControlSet **out,
                           bool screenSized)
{
    const InFake inFake;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + Tag(procedure) + "," + N(screenSized) + ")");
    return gLoadCell(out);
}

struct ChooserStands : TextStands {
    shape::StandIn loadMeasures{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadMeasures};
    shape::StandIn loadCell{0xb41b50, &LoadUIScript, &StandLoadCell};
};

// ---- The scene ------------------------------------------------------------------------------------------------------

struct SimThing : Thing {
    bool human = true, flag9E = false, forced = false;
    SimThing(const std::string &name, bool isPerson) : Thing(name)
    {
        faces[1] = this;
        if (isPerson) faces[cITSPerson::kIid] = this;
        Get(&cITSPerson::IsHuman, [this] { return human; });
        Get(&cITSPerson::GetPersonFlags9EBit3, [this] { return flag9E; });
        Get(&cITSPerson::IsAutonomyForced, [this] { return forced; });
    }
};

// A Sim's thumbnail. fakes: cITSWinProcSimChooserThumbnail, cIGZWinProc
struct ThumbThing : Thing {
    Thing procedure;
    WindowThing window;
    bool hasWindow = true;
    explicit ThumbThing(int number)
        : Thing("thumb" + N(number)), procedure("procedure" + N(number)), window("thumbWindow" + N(number), 0x7000)
    {
        faces[ThumbFace::kIid] = this;
        faces[cIGZWinProc::kIid] = &procedure;
        window.width = 40 + number;
        window.height = 31 + number;
        Get(&ThumbFace::GetWindow, [this] { return hasWindow ? U(window.get()) : 0u; });
        Spy(&ThumbFace::SetSim, "SetSim");
    }
};

struct ChooserScene : Scene<Chooser> {
    ControlServices services{*this};
    WindowServices heard{*this, services};
    // fakes: cITSUIActionQueue
    Thing queue{"queue"};
    WindowThing anchor{"anchor", 0x77};
    WindowThing *panels[Chooser::kPanelCount] = {};
    std::vector<SimThing *> sims; // on the lot
    bool listed = true, hasQueue = true, hasBridge = true, aligned = false, takesChild = true;
    int thumbs = 0, scripts = 0, failingScript = -1;

    ChooserScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeleting)
    {
        const InFake inFake;
        Know(queue);
        Know(anchor);
        anchor.top = 500;
        window.parent = &oldParent;
        oldParent.top = 3;
        for (WindowThing *w : {&window, &oldParent}) services.Extend(*this, *w);
        window.Spy(&Win::PlaceRelativeTo, "PlaceRelativeTo");
        window.Spy(&Win::FitToChildren, "FitToChildren");
        window.Spy(&Win::IsAlignedWith, "IsAlignedWith", [this](const uint32_t *) { return aligned; });
        oldParent.Spy(&Win::InsertChild, "InsertChild", [this](const uint32_t *) { return takesChild; });
        oldParent.Spy(&Win::RemoveChild, "RemoveChild", [this](const uint32_t *) { return takesChild; });
        for (int i = 0; i < Chooser::kPanelCount; ++i) {
            panels[i] = &NewWindow("panel" + N(i), 0xa001u + uint32_t(i), window);
            panels[i]->left = 10 + 3 * i;
            panels[i]->top = 20 + 7 * i;
            panels[i]->height = 30 + 11 * i;
            panels[i]->Spy(&Win::PlaceRelativeTo, "PlaceRelativeTo");
        }
        panels[Chooser::kOthersSkewer]->left = 60;
        heard.uiServices.Get(&cITSUIServiceManager::GetService9, [this] { return hasQueue ? U(queue.get()) : 0u; });
        queue.Spy(&cITSUIActionQueue::KeepRightOf, "KeepRightOf");
        globals.Get(&cITSGlobals::GetUIBridge, [this] { return hasBridge ? U(bridge.get()) : 0u; });
        // Not a fake's body: the list belongs to the class, and so do the nodes.
        bridge.On(SlotOf(&cITSUIBridge::ListPersonsOnLot), 1, [this](void *, const uint32_t *a) {
            auto *const list = reinterpret_cast<cIGZUnknownList *>(a[0]);
            for (SimThing *sim : sims) list->PushBack(sim->As<cIGZUnknown>());
            return Answered<bool>(listed);
        });
        gLoadCell = [this](cIGZScriptableControlSet **out) {
            const int number = scripts++;
            New<Thing>("controls" + N(number)).HandOut(U(out));
            return number != failingScript;
        };
    }
    ~ChooserScene() override { gLoadCell = nullptr; }

    // The window with the measures: a child for each, with its name and value as the caption.
    WindowThing &GiveMeasures(const std::map<std::string, std::string> &measures)
    {
        const InFake inFake;
        WindowThing &host = NewWindow("measures", 0x515d96dc, window);
        for (const auto &[key, value] : measures)
            NewWindow(key, 1, host).caption.FromChar((key + "=" + value).c_str());
        // Not a fake's body: what the table allocates for a child is counted.
        host.On(SlotOf(&Win::VisitChildren), 3, [&host](void *, const uint32_t *a) {
            const auto visit = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(uintptr_t(a[1]));
            for (WindowThing *child : host.inside) visit(host.get(), child->id, child->get(), reinterpret_cast<void *>(a[2]));
            return Answered<bool>(1);
        });
        return host;
    }
    // A Sim for each letter: a human (h), one with the flag (n) or who acts on their own (a), a pet (p), a pet with both (b),
    // or something that is not a person (?).
    void Move(const std::string &letters)
    {
        const InFake inFake;
        for (const char letter : letters) {
            SimThing &sim = New<SimThing>("sim" + N(sims.size()) + letter, letter != '?');
            sim.human = letter != 'p' && letter != 'b';
            sim.flag9E = letter == 'n' || letter == 'b';
            sim.forced = letter == 'a' || letter == 'b';
            sims.push_back(&sim);
        }
    }
    ThumbThing &NewThumb()
    {
        ThumbThing &thumb = New<ThumbThing>(thumbs++);
        Know(thumb.procedure);
        Know(thumb.window);
        return thumb;
    }
    void Stock(int count) // thumbnails for the class factory to hand out
    {
        const InFake inFake;
        for (int i = 0; i < count; ++i) products[cTSWinProcSimChooserThumbnail::kClassId].push_back(&NewThumb());
    }
    // As after OnGenMessage5, with an anchor.
    void Come()
    {
        d->mWindow = window.As<Win>();
        d->mAnchor = anchor.As<Win>();
        for (int i = 0; i < Chooser::kPanelCount; ++i) d->mPanels[i] = panels[i]->As<Win>();
    }
    // Cells as SetCellCount makes them; the one at `empty` has no thumbnail.
    void Fill(int row, int count, int empty = -1)
    {
        for (int i = 0; i < count; ++i) {
            ThumbThing &thumb = NewThumb();
            Thing &cellControls = New<Thing>("cellControls" + N(row) + "." + N(i));
            Counted([&] {
                Chooser::Cell &cell = d->mCells[row].emplace_back();
                cell.mControls = cellControls.As<cIGZScriptableControlSet>();
                if (i != empty) cell.mThumbnail = thumb.As<ThumbFace>();
            });
        }
    }
    std::string Fields() override
    {
        std::string text = "ids " + N(d->mWindowMessages.mIds.size());
        for (const Chooser::CellList &cells : d->mCells) {
            text += " cells " + N(cells.size()) + ":";
            for (const Chooser::Cell &cell : cells) text += " " + RefText(cell.mControls) + "/" + RefText(cell.mThumbnail);
        }
        text += " measures";
        for (const int32_t value : {d->mBottomMargin[0], d->mBottomMargin[1], d->mTopMargin[0], d->mTopMargin[1], d->mCeiling[0],
                                    d->mCeiling[1], d->mOverflowCeiling, d->mCellLeft, d->mCellSpacing, d->mCellWidth,
                                    d->mCellHeight, d->mActionQueueGutter})
            text += " " + N(value);
        text += " window " + RefText(d->mWindow) + " anchor " + RefText(d->mAnchor) + " panels";
        for (const auto &panel : d->mPanels) text += " " + RefText(panel);
        return text;
    }
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(ChooserScene &)> &body)
{
    Both<ChooserScene>(ctx, what, body);
}

// ---- The tests ------------------------------------------------------------------------------------------------------

// With the destructor 0x62f60a and the deleting one 0x62f7b4.
DIFF_TEST(SimChooser_Lifetime, 0x62f450)
{
    ChooserStands stands;
    Run(ctx, "constructed", [](ChooserScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Chooser::kOriginalVTable}, {8, Chooser::kOriginalFaceVTable}});
    });
    DestroyedByEither<ChooserScene, Chooser>(ctx, 0x62f60a, &cTSWinProcSimChooser_Destructor, kDeleting,
                                             [](ChooserScene &s) {
                                                 s.Come();
                                                 s.Fill(0, 3, 1);
                                                 s.Fill(1, 2);
                                             });
}

DIFF_TEST(SimChooser_Create, 0x62f9bc)
{
    ChooserStands stands;
    CheckFactory(ctx, 0x62f9bc, &Chooser::Create, 8, {{0, Chooser::kOriginalVTable}, {8, Chooser::kOriginalFaceVTable}});
}

DIFF_TEST(SimChooser_QueryInterface, 0x62fc70)
{
    ChooserStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcSimChooser::kIid, ThumbFace::kIid, 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [iid](ChooserScene &s) { AskInterface(s, kQueryInterface, iid, {8}); });
}

// The window comes with its measures and goes, with SetAnchor (0x142080) and GetWindow (0x1e0950) in between.
DIFF_TEST(SimChooser_Window, 0x6318e0)
{
    ChooserStands stands;
    constexpr const char *kKeys[] = {"kThumbnailOffsetX",      "kThumbnailBottomMargin1", "kThumbnailBottomMargin2",
                                     "kThumbnailTopMargin1",   "kThumbnailTopMargin2",    "kSkewerCeiling1",
                                     "kSkewerCeiling2",        "kOverflowCeiling",        "kThumbnailSpacer",
                                     "kActionQGutterX"};
    enum { kWhole, kNoWindow, kNoMeasures, kNoMeasureWindow, kSomeMeasures, kNoPanels, kNoParent, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [&](ChooserScene &s) {
            std::map<std::string, std::string> measures;
            for (size_t i = 0; i < std::size(kKeys); ++i)
                if (variant != kNoMeasures && (variant != kSomeMeasures || i % 3 == 0)) measures[kKeys[i]] = N(int64_t(i) * 11 - 20);
            if (variant != kNoMeasureWindow) s.GiveMeasures(measures);
            if (variant == kNoPanels) s.window.directParts.clear();
            if (variant == kNoParent) s.window.parent = nullptr;
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, variant == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            cc_test::CallSlot<void>(s.Face(8), 8, s.anchor.get());
            Log(Tag(cc_test::CallSlot<void *>(s.Face(8), 11)));
            s.Fill(0, 2);
            s.Fill(1, 1);
            s.Dump("anchored");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(SimChooser_ReadProperty, 0x744a9d)
{
    ChooserStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        ChooserScene s(ctx, side, true);
        cTSUIPropertyTable properties;
        properties.LoadFromWindow(
            s.GiveMeasures({{"n", "12"}, {"minus", "-7"}, {"word", "x"}, {"empty", ""}, {"mixed", " 5px"}}).As<::cIGZWin>());
        for (const char *key : {"n", "minus", "word", "empty", "mixed", "missing"}) {
            int32_t value = 99;
            using Fn = bool(__thiscall *)(const cTSUIPropertyTable *, const char *, int32_t *);
            const bool found = side == 0 ? ctx.Original<Fn>(0x744a9d)(&properties, key, &value)
                                         : CA::ReadProperty(&properties, nullptr, key, &value);
            Log(std::string(key) + " " + N(found) + " " + N(value));
        }
        Expect(s, Logged("minus 1 -7") && Logged("missing 0 99"), "the numbers are read");
        s.Finish();
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "properties", logs[0], logs[1]);
}

DIFF_TEST(SimChooser_DoWinProcMessage, 0x62f94e)
{
    ChooserStands stands;
    for (const uint32_t id : {Chooser::kUpdateMessage, 0x95u, uint32_t(WindowMessage::kCommand)}) {
        for (const bool visible : {false, true}) {
            Run(ctx, "message " + Hex(id) + " visible " + N(visible), [=](ChooserScene &s) {
                s.Come();
                s.Move("hp");
                s.Stock(4);
                s.services.visible[&s.window] = visible;
                WindowMessage message = Message(id);
                s.CallBool("message", kDoWinProcMessage, s.window.get(), &message);
            });
        }
    }
}

DIFF_TEST(SimChooser_ShowHide, 0x6300de)
{
    ChooserStands stands;
    for (const bool window : {false, true}) {
        Run(ctx, "window " + N(window), [window](ChooserScene &s) {
            if (window) s.Come();
            s.CallVoid("Show", kShow);
            s.CallVoid("Hide", kHide);
        });
    }
}

DIFF_TEST(SimChooser_Attach, 0x62f7f5)
{
    ChooserStands stands;
    enum { kWhole, kNoWindow, kNoParent, kRefused, kNoAnchor, kAligned, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ChooserScene &s) {
            if (variant != kNoWindow) s.Come();
            if (variant == kNoAnchor) s.d->mAnchor = nullptr;
            if (variant == kNoParent) s.window.parent = nullptr;
            s.takesChild = variant != kRefused;
            s.aligned = variant == kAligned;
            s.CallBool("AttachTo", kAttachTo, variant == kNoParent ? nullptr : s.oldParent.get());
            s.CallVoid("Layout", kLayout);
            s.CallBool("Detach", kDetach);
        });
    }
}

// Which row a Sim goes to; the last one comes first.
DIFF_TEST(SimChooser_ListSims, 0x62fb0f)
{
    ChooserStands stands;
    enum { kWhole, kNoGlobals, kNoBridge, kNotListed, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const char *letters : {"", "h", "hhnapb?h", "??", "pph"}) {
            Run(ctx, "variant " + N(variant) + " Sims " + letters, [=](ChooserScene &s) {
                s.Move(letters);
                if (variant == kNoGlobals) s.cells.Set(kCellGlobals, nullptr);
                if (variant == kNoBridge) s.hasBridge = false;
                s.listed = variant != kNotListed;
                Chooser::PersonList *lists = nullptr;
                s.Counted([&] { lists = new Chooser::PersonList[2]; });
                s.CallBool("ListSims", kListSims, &lists[0], &lists[1]);
                for (int row = 0; row < 2; ++row) {
                    std::string text = "row " + N(row) + ":";
                    for (const auto &person : lists[row]) text += " " + RefText(person);
                    Log(text);
                }
                Log("counts " + s.CountsText());
                s.Counted([&] { delete[] lists; });
            });
        }
    }
}

// CountCells, HasOthers and GetCellScript for the rows and for numbers that are none.
DIFF_TEST(SimChooser_Rows, 0x62fafb)
{
    ChooserStands stands;
    for (const int others : {0, 1, 3}) {
        Run(ctx, "others " + N(others), [others](ChooserScene &s) {
            s.Fill(0, 2);
            s.Fill(1, others);
            for (const int row : {0, 1, 2, -1, 0x7fffffff}) {
                Log("row " + N(row) + " cells " + N(s.Call<int32_t>(kCountCells, row)));
                Log("script " + Hex(s.Call<uint32_t>(kGetCellScript, row)));
            }
            s.CallBool("slot 3", kHasOthers);
        });
    }
}

DIFF_TEST(SimChooser_SetCellCount, 0x62fe17)
{
    ChooserStands stands;
    for (const int row : {0, 1}) {
        for (const int before : {0, 1, 3}) {
            for (const int count : {0, 1, 2, 3, 5}) {
                for (const int height : {-1, 0, 31}) {
                    Run(ctx, "row " + N(row) + " " + N(before) + " to " + N(count) + " height " + N(height), [=](ChooserScene &s) {
                        s.Come();
                        s.Fill(row, before);
                        s.Stock(5);
                        s.d->mCellHeight = height;
                        s.CallVoid("SetCellCount", kSetCellCount, row, uint32_t(count));
                        Expect(s, int(s.d->mCells[row].size()) == count, "a cell for each");
                    });
                }
            }
        }
    }
    enum { kNoWindow, kNoClass, kNoProcedure, kScriptFails, kThumbWithoutWindow, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ChooserScene &s) {
            if (variant != kNoWindow) s.Come();
            if (variant != kNoClass) s.Stock(3);
            const auto thumb = [&s](int i) {
                return static_cast<ThumbThing *>(s.products[cTSWinProcSimChooserThumbnail::kClassId][size_t(i)]);
            };
            if (variant == kNoProcedure) thumb(0)->faces.erase(cIGZWinProc::kIid);
            if (variant == kScriptFails) s.failingScript = 1;
            if (variant == kThumbWithoutWindow) thumb(0)->hasWindow = false;
            s.CallVoid("SetCellCount", kSetCellCount, 0, 3u);
        });
    }
}

DIFF_TEST(SimChooser_ShowSims, 0x63181b)
{
    ChooserStands stands;
    const auto show = [](ChooserScene &s, int sims, int cells, int empty, int hidden) {
        s.Move(std::string(size_t(sims), 'h'));
        s.Fill(1, cells, empty);
        if (hidden >= 0) {
            const auto it = std::next(s.d->mCells[1].begin(), hidden);
            static_cast<ThumbThing *>(s.all[size_t(std::find_if(s.all.begin(), s.all.end(),
                                                                [&](Thing *t) { return t->get() == it->mThumbnail.Get(); }) -
                                                   s.all.begin())])
                ->hasWindow = false;
        }
        Chooser::PersonList persons;
        for (SimThing *sim : s.sims) persons.emplace_back(sim->As<cITSPerson>());
        s.CallVoid("ShowSims", kShowSims, &persons, &s.d->mCells[1]);
    };
    for (const int sims : {0, 1, 3})
        for (const int more : {0, 2})
            Run(ctx, N(sims) + " Sims, " + N(more) + " more cells", [=](ChooserScene &s) { show(s, sims, sims + more, -1, -1); });
    Run(ctx, "a cell without its thumbnail", [=](ChooserScene &s) { show(s, 3, 3, 1, -1); });
    Run(ctx, "a thumbnail without its window", [=](ChooserScene &s) { show(s, 3, 3, -1, 1); });

    // Ours alone: too few cells (see the narrowings).
    gLog.clear();
    {
        ChooserScene s(ctx, 1, true);
        show(s, 3, 2, -1, -1);
        Expect(s, Logged("thumb1.SetSim(sim1h)") && !Logged("sim2h)"), "the cells there are");
        s.Finish();
    }
    gLog.clear();
}

// The column follows who is on the lot.
DIFF_TEST(SimChooser_Update, 0x62fd11)
{
    ChooserStands stands;
    for (const char *letters : {"", "h", "p", "hh", "hhp", "aahhn?", "hhhhhhhh"}) {
        for (const int family : {0, 1, 2}) {
            for (const int others : {0, 1}) {
                Run(ctx, std::string("Sims ") + letters + " before " + N(family) + "," + N(others), [=](ChooserScene &s) {
                    s.Come();
                    s.Move(letters);
                    s.Fill(0, family);
                    s.Fill(1, others);
                    s.Stock(10);
                    s.CallVoid("Update", kUpdate);
                    s.CallVoid("Update again", kUpdate);
                });
            }
        }
    }
    Run(ctx, "nothing listed", [](ChooserScene &s) {
        s.Come();
        s.Move("hhp");
        s.Fill(0, 2);
        s.listed = false;
        s.CallVoid("Update", kUpdate);
    });
}

DIFF_TEST(SimChooser_ShowPanel, 0x6300f0)
{
    ChooserStands stands;
    for (const uint32_t panel : {0u, 3u, 6u, 7u, 0xffffffffu}) {
        for (const bool shown : {false, true}) {
            Run(ctx, "panel " + Hex(panel) + " shown " + N(shown), [=](ChooserScene &s) {
                s.CallVoid("none", kShowPanel, panel, shown);
                s.Come();
                s.CallVoid("ShowPanel", kShowPanel, panel, shown);
            });
        }
    }
}

// ---- The layout -----------------------------------------------------------------------------------------------------

DIFF_TEST(SimChooser_Arrange, 0x631389)
{
    ChooserStands stands;
    enum { kWhole, kNoWindow, kNoAnchor, kNoServices, kNoQueue, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        Run(ctx, "variant " + N(variant), [=](ChooserScene &s) {
            s.Come();
            if (variant == kNoWindow) s.d->mWindow = nullptr;
            if (variant == kNoAnchor) s.d->mAnchor = nullptr;
            s.heard.hasUIServices = variant != kNoServices;
            s.hasQueue = variant != kNoQueue;
            s.Fill(0, 3);
            s.Fill(1, 1);
            s.d->mCellWidth = 40;
            s.d->mCellHeight = 31;
            s.d->mActionQueueGutter = 1000;
            s.CallVoid("Arrange", kArrange);
        });
    }
}

DIFF_TEST(SimChooser_ArrangePanels, 0x6301d5)
{
    ChooserStands stands;
    for (const int family : {0, 2}) {
        for (const int others : {0, 1}) {
            Run(ctx, "cells " + N(family) + "," + N(others), [=](ChooserScene &s) {
                s.Come();
                s.Fill(0, family);
                s.Fill(1, others);
                s.d->mCellHeight = 31;
                s.CallVoid("ArrangePanels", kArrangePanels);
            });
        }
    }
}

// Around the edges where the room runs out, and with measures of all kinds.
DIFF_TEST(SimChooser_GetSkewerHeight, 0x62fa45)
{
    ChooserStands stands;
    int least = 0, limited = 0, fitting = 0;
    for (const int row : {0, 1}) {
        for (const int height : {-1, 0, 1, 31}) {
            Run(ctx, "row " + N(row) + " height " + N(height), [=](ChooserScene &s) {
                s.Come();
                s.d->mCellHeight = height;
                Log("empty " + N(s.Call<int32_t>(kGetSkewerHeight, row)));
                s.Fill(row, 2);
                Log("two " + N(s.Call<int32_t>(kGetSkewerHeight, row)));
                s.window.parent = nullptr;
                Log("without a parent " + N(s.Call<int32_t>(kGetSkewerHeight, row)));
            });
        }
    }
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Run(ctx, "seed " + N(seed), [&, seed](ChooserScene &s) {
            std::mt19937 rng(seed);
            const auto pick = [&rng](int from, int to) { return from + int(rng() % uint32_t(to - from + 1)); };
            s.Come();
            const int row = pick(0, 1), count = pick(1, 9);
            s.Fill(row, count);
            s.anchor.top = pick(0, 700);
            s.oldParent.top = pick(-20, 60);
            for (WindowThing *panel : s.panels) panel->height = pick(0, 90);
            for (int i = 0; i < 2; ++i) {
                s.d->mBottomMargin[i] = pick(-3, 9);
                s.d->mTopMargin[i] = pick(-3, 9);
                s.d->mCeiling[i] = pick(0, 150);
            }
            s.d->mCellSpacing = pick(-2, 8);
            s.d->mCellHeight = pick(1, 60);
            const int32_t made = s.Call<int32_t>(kGetSkewerHeight, row);
            const int32_t wanted = (s.d->mCellHeight + s.d->mCellSpacing) * count - s.d->mCellSpacing + s.d->mBottomMargin[row] +
                                   s.d->mTopMargin[row];
            (made == wanted ? fitting : made == 100 ? least : limited)++;
            Log("height " + N(made));
        });
    }
    fuzz::RequireOccurred(ctx, "the least room", uint64_t(least), 10);
    fuzz::RequireOccurred(ctx, "less room than wanted", uint64_t(limited), 10);
    fuzz::RequireOccurred(ctx, "room for all", uint64_t(fitting), 10);
}

DIFF_TEST(SimChooser_PlaceCells, 0x6316fe)
{
    ChooserStands stands;
    int spilled = 0, columns = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Run(ctx, "seed " + N(seed), [&, seed](ChooserScene &s) {
            std::mt19937 rng(seed);
            const auto pick = [&rng](int from, int to) { return from + int(rng() % uint32_t(to - from + 1)); };
            s.Come();
            const int row = pick(0, 1), count = pick(0, 9);
            s.Fill(row, count, pick(0, 14));
            for (Thing *thing : s.all)
                if (thing->obj.label.rfind("thumb", 0) == 0 && thing->obj.label.rfind("thumbWindow", 0) != 0 && pick(0, 9) == 0)
                    static_cast<ThumbThing *>(thing)->hasWindow = false;
            for (WindowThing *panel : s.panels) {
                panel->left = pick(0, 200);
                panel->top = pick(0, 60);
                panel->height = pick(20, 300);
            }
            for (int i = 0; i < 2; ++i) {
                s.d->mBottomMargin[i] = pick(-3, 9);
                s.d->mTopMargin[i] = pick(-3, 9);
                s.d->mCeiling[i] = pick(0, 50);
            }
            s.d->mOverflowCeiling = pick(0, 120);
            s.d->mCellLeft = pick(-2, 9);
            s.d->mCellSpacing = pick(-2, 8);
            s.d->mCellHeight = pick(20, 60);
            cGZPoint overflow = {-1, -1};
            s.CallVoid("NextOverflowPlace", kNextOverflowPlace, &overflow);
            const cGZPoint first = overflow;
            Log("first " + N(overflow.x) + "," + N(overflow.y));
            s.CallVoid("PlaceCells", kPlaceCells, row, &overflow);
            Log("then " + N(overflow.x) + "," + N(overflow.y));
            spilled += overflow.y != first.y;
            columns += overflow.x != first.x;
        });
    }
    fuzz::RequireOccurred(ctx, "a full skewer", uint64_t(spilled), 10);
    fuzz::RequireOccurred(ctx, "a full column", uint64_t(columns), 10);
}

DIFF_TEST(SimChooser_NextOverflowPlace, 0x6315a0)
{
    ChooserStands stands;
    for (const int x : {-5, -1, 0, 1, 77}) {
        // The top is panel 0's (20) with the ceilings' difference (7) and the margin (2): 29; a step is 33.
        for (const int y : {500, 63, 62, 61, 29, 0}) {
            Run(ctx, "at " + N(x) + "," + N(y), [=](ChooserScene &s) {
                s.Come();
                s.d->mOverflowCeiling = 107;
                s.d->mTopMargin[0] = 2;
                s.d->mCellHeight = 31;
                s.d->mCellSpacing = 2;
                cGZPoint place = {x, y};
                s.CallVoid("NextOverflowPlace", kNextOverflowPlace, &place);
                Log("place " + N(place.x) + "," + N(place.y));
            });
        }
    }
}

} // namespace
} // namespace clothing_test
