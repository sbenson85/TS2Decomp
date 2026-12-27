// Differential tests for the Sims of cTSUISimEditor (src/ui/cTSUISimEditorHelpers.size.cpp and
// cTSUISimEditorWindow.size.cpp, lane 261226zb): which one is edited, making and removing one, the undo steps through the
// editor's interface, the lot's events and the tabs that show what the Sim is. Each function is entered past the test's own
// overrides, with the original's at its face. The world: tests/ui_sim_editor_full_fixture.h.
//
// Narrowings:
//  - 0x5decd4 and 0x5dee9c run with the game's managers there: 0x5decf4 on and 0x5defcd read them unchecked, and an editor
//    exists only in a running game. The CAS system makes the neighbour with its character file (0x5ded3a).
//  - 0x752d44, which makes the new Sim's data in 0x5decd4, leaves its category, its flag for all of them and its person data
//    as the stack had them; ours starts as 0x752e8a does. They are not compared: only the vanity dialog's editor, another
//    class, is asked for the category, and an undo step takes the person data from the neighbour (0x5e4c5c).
//  - 0x5e68a9 is given values of 16 bits, which is all that a queued event has: 0x5e6950 stores a word and leaves the rest
//    of its double word as the stack had it.
#include "ui_sim_editor_full_fixture.h"

#include "cas/OutfitHelpers.h"
#include "cas/cTSSkinToneEntry.h"

namespace simedit {
namespace {

constexpr uint32_t kSim = 0x31, kOther = 0x42;
constexpr uint32_t kMade = 0x222; // the scene's neighbour `created`, as a Sim

struct ToneThing : Thing {
    Thing base;
    Key creator{};
    uint32_t flags = 0;
    explicit ToneThing(const std::string &name) : Thing(name), base(name + ".base")
    {
        Answer(&nTSCASCore::cITSSkinToneEntry::GetSkinEntryBase, [this] { return U(base.get()); });
        base.Answer(&nTSCASCore::cITSSkinEntryBase::GetCreator, [this] { return U(&creator); });
        base.Answer(&nTSCASCore::cITSSkinEntryBase::GetFlags, [this] { return flags; });
    }
};

struct SimsScene : FullScene {
    Thing lotPerson{"lotPerson"}, lotObject{"lotObject"};
    ToneThing tones[2] = {ToneThing("tone0"), ToneThing("tone1")};
    int toneCount = 0;
    bool comesToLot = true, emptyFirstTone = false;

    SimsScene(difftest::Context &context, int whichSide, bool directRoute) : FullScene(context, whichSide, directRoute)
    {
        for (Thing *thing : std::initializer_list<Thing *>{&lotPerson, &lotObject, &tones[0], &tones[0].base, &tones[1], &tones[1].base})
            Know(*thing);
        neighbors.On(&ifaces::cITSNeighborManager::GetNeighbor, [this](const uint32_t *a) {
            Log("neighbors.GetNeighbor(" + Hex(a[0]) + "," + Low(a[1]) + ")");
            const auto found = byId.find(int32_t(a[0]));
            return found == byId.end() ? 0u : U(found->second->get());
        });
        families.Says(&cITSFamilyManager::AddNeighborToFamily, "AddNeighborToFamily", "ppp");
        families.Says(&cITSFamilyManager::RemoveNeighborFromFamily, "RemoveNeighborFromFamily", "pp");
        objects.Says(&ifaces::GscObjectTable::CreateObject, "CreateObject", "pxxx", Ax(0x55));
        objects.On(&ifaces::GscObjectTable::FindObjectByHandle, [this](const uint32_t *a) {
            Log(objects.Text("FindObjectByHandle", "x", a));
            return comesToLot ? U(lotPerson.get()) : 0u;
        });
        lotPerson.Says(&ifaces::cITSPerson::SetPersonData, "SetPersonData", "xhx", Al(true));
        lotPerson.Answer(&ifaces::cITSPerson::GetSimObject, [this] { return U(lotObject.get()); });
        lotObject.On(&ifaces::cTSObject::FindModelInterface, [this](const uint32_t *a) {
            Log("lotObject.FindModelInterface(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return Al(false);
        });
        lotObject.Answer(&ifaces::cTSObject::GetObjectId, [] { return Ax(0x8321); });
        relations.Says(&cITSFamilyRelationshipArray::Unrelate, "Unrelate", "hh");
        relations.Says(&cITSFamilyRelationshipArray::RemoveRelationship, "RemoveRelationship", "h", Al(true));
        genetics.Says(&nTSGenetics::cITSGeneticsManager::RemoveDNA, "RemoveDNA", "h", Al(true));
        cas.OnWide<29>(&nTSCASCore::cITSCASSystem::GetSkinTones, [this](const uint32_t *a) {
            Log(cas.Text("GetSkinTones", "p", a) + Hex(a[2]) + "," + Hex(a[3]) + "," + Hex(a[4]) + "," + Hex(a[5]));
            auto &out = *reinterpret_cast<nTSCASCore::CASItemVector *>(uintptr_t(a[1]));
            for (int i = 0; i < toneCount; ++i) {
                nTSCASCore::CASItem item{};
                if (i != 0 || !emptyFirstTone)
                    item.refs[nTSCASCore::CASItem::kRefSkinTone] = tones[i].As<std::remove_reference_t<decltype(*item.refs[0].Get())>>();
                out.push_back(item);
            }
            return 1u;
        });
    }
    // The Sim that is edited; the original's functions that look it up themselves find it, too.
    SimEditorData &Edit(uint32_t age = kEditorAdult, uint32_t gender = 0, uint32_t species = kEditorHuman)
    {
        SimEditorData &sim = AddSim(kSim, age, gender, 1u << (species ? species - 1 : 0));
        e->SpeciesIs(species);
        Access::SelectedSim(*e) = kSim;
        ClearLog();
        return sim;
    }
};

void EachSims(difftest::Context &ctx, const std::string &what, const std::function<void(SimsScene &)> &body)
{
    const auto whole = [&body](SimsScene &s) {
        s.Counted([&] {
            body(s);
            s.Dump("end");
        });
    };
    Both<SimsScene>(ctx, what, whole, true);
}

// The component that lies in a window.
Thing &Component(SimsScene &s, WinThing &window) { return *s.Face(window, nTSUICAS::cITSUICASComponent::kIid); }

} // namespace

// ---- which Sims there are ----

DIFF_TEST(SimEditorSims_Edited, 0x5e0583) // with 0x5e04b2 and 0x5e0489
{
    FullStands stands;
    EachSims(ctx, "edited", [](SimsScene &s) {
        const auto edited = [&](const char *what) {
            SimEditorData *const sim = s.Slot<SimEditorData *>(0x5e0583, [](Full &e) { return e.Full::GetEditedSim(); });
            Log(std::string(what) + ": " + (sim ? Hex(sim->mSimId) : std::string("none")));
        };
        edited("nobody");
        s.Edit();
        s.AddSim(kOther);
        edited("the first");
        for (const uint32_t id : {kOther, 0x99u, 0u}) {
            Access::SelectedSim(*s.e) = id;
            edited("another");
        }
    });
    for (const uint32_t mode : {0u, 1u, 2u})
        for (const uint32_t species : {0u, 1u, 2u, 3u})
            EachSims(ctx, "ages of mode " + Hex(mode) + " species " + Hex(species), [&](SimsScene &s) {
                s.Edit(kEditorAdult, 0, species);
                Access::Mode(*s.e) = mode;
                Log("count " + Hex(s.Slot<uint32_t>(0x5e04b2, [](Full &e) { return e.Full::GetAgeCount(); })));
                for (uint32_t i = 0; i < 7; ++i)
                    Log("age " + Hex(s.Slot<uint32_t>(0x5e0489, [](Full &e, uint32_t index) { return e.Full::GetAgeAt(index); }, i)));
            });
}

DIFF_TEST(SimEditorSims_CreateSim, 0x5decd4)
{
    FullStands stands;
    for (const uint32_t age : {uint32_t(kEditorToddler), uint32_t(kEditorAdult), uint32_t(kEditorElder)})
        for (const uint32_t gender : {0u, 1u})
            for (const uint32_t species : {uint32_t(kEditorHuman), uint32_t(kEditorCat)})
                for (int kind = 0; kind < 4; ++kind)
                    EachSims(ctx, "age " + Hex(age) + " gender " + Hex(gender) + " species " + Hex(species) + " kind " + N(kind),
                             [&](SimsScene &s) {
                                 if (kind != 1) s.Edit(kEditorTeen, 0, species);
                                 s.e->SpeciesIs(species);
                                 s.e->edited = kMade; // as soon as it is there
                                 s.comesToLot = kind != 2;
                                 if (kind == 3) s.AddSim(kMade), s.AddStep(kMade, 3, 4); // the id was there before
                                 ClearLog();
                                 Log("made " + Hex(uint32_t(s.Slot<int32_t>(
                                                   0x5decd4, [](Full &e, uint32_t a, uint32_t g) { return e.Full::CreateSim(a, g); }, age, gender))));
                                 SimEditorData &made = Access::Sims(*s.e).at(kMade);
                                 made.mCategory = 0;
                                 for (SimEditorData &step : Access::Histories(*s.e).at(kMade).mUndo) step.mCategory = 0;
                                 made.mAllCategories = false;
                                 std::fill(std::begin(made.mPersonData), std::end(made.mPersonData), uint16_t(0));
                             });
}

DIFF_TEST(SimEditorSims_RemoveSim, 0x5dee9c)
{
    FullStands stands;
    for (const uint32_t id : {kSim, kOther, 0x99u})
        for (int kind = 0; kind < 5; ++kind)
            EachSims(ctx, "id " + Hex(id) + " kind " + N(kind), [&](SimsScene &s) {
                s.Edit();
                s.AddSim(kOther);
                s.AddSim(0x17);
                for (const uint32_t sim : {kSim, kOther}) s.AddStep(sim, 1, 5);
                if (kind == 1) s.hasRelations = false;
                if (kind == 2) Access::Histories(*s.e).clear();
                if (kind == 3) s.Of(kSim).related = s.Of(kOther).related = true;
                if (kind == 4)
                    for (const uint32_t sim : {kSim, kOther, 0x17u}) Access::Sims(*s.e)[int32_t(sim)].mPerson = nullptr;
                ClearLog();
                s.Slot(0x5dee9c, [](Full &e, int32_t which) { e.Full::RemoveSim(which); }, int32_t(id));
                std::string removed = "removed ";
                for (const auto &neighbor : Access::RemovedNeighbors(*s.e)) removed += Tag(neighbor.Get()) + ":" + N(s.Of(id).neighbor.net) + " ";
                Log(removed);
            });
}

DIFF_TEST(SimEditorSims_SaveEditedSim, 0x5e652a)
{
    FullStands stands;
    for (const uint32_t before : {0u, 1u, 2u, 3u, 4u, 5u, 6u, 7u})
        for (const uint32_t age : {0u, 1u, 2u, 3u, 4u, 7u})
            EachSims(ctx, "from " + Hex(before) + " to " + Hex(age), [&](SimsScene &s) {
                s.Edit(age);
                s.Of(kSim).related = true;
                Access::EditsMadeSim(*s.e) = true;
                s.AddStep(kSim, 1, 5).mAge = age;
                s.AddStep(kSim, 1, 6).mAge = before; // the oldest
                s.Slot(0x5e652a, [](Full &e) { e.Full::SaveEditedSim(); });
            });
    for (int kind = 0; kind < 6; ++kind)
        EachSims(ctx, "kind " + N(kind), [&](SimsScene &s) {
            s.Edit(kEditorElder);
            s.Of(kSim).related = true;
            Access::EditsMadeSim(*s.e) = kind != 1;
            SimEditorData &step = s.AddStep(kSim, 1, 6);
            step.mAge = kEditorTeen;
            if (kind == 2) step.mSimId = kOther;
            if (kind == 3) Access::Histories(*s.e)[kSim].mUndo.clear();
            if (kind == 4) Access::Histories(*s.e).clear();
            if (kind == 5) s.storesOutfit = false;
            s.Slot(0x5e652a, [](Full &e) { e.Full::SaveEditedSim(); });
        });
}

// ---- undo steps ----

DIFF_TEST(SimEditorSims_UndoRedo, 0x5e91b6) // with 0x5e5499, 0x5e3599 and 0x5dec39
{
    FullStands stands;
    const auto undo = [](SimsScene &s, uint32_t keep, uint32_t apply, uint32_t changes) {
        Log("undoes " + N(s.Slot<bool>(
                            0x5e91b6, [](Full &e, uint32_t k, uint32_t a, uint32_t c) { return e.Full::Undo(k, a, c); }, keep, apply, changes)));
    };
    const auto redo = [](SimsScene &s) { Log("redoes " + N(s.Slot<bool>(0x5e5499, [](Full &e) { return e.Full::Redo(); }))); };
    const auto record = [](SimsScene &s, uint32_t changes) {
        Log("records " + N(s.Slot<bool>(0x5e3599, [](Full &e, uint32_t c) { return e.Full::RecordUndoStep(c); }, changes)));
    };
    const auto forget = [](SimsScene &s) { s.Slot(0x5dec39, [](Full &e) { e.Full::ForgetUndoSteps(); }); };

    EachSims(ctx, "nobody", [&](SimsScene &s) {
        undo(s, 1, 1, 0);
        redo(s);
        record(s, 1);
        forget(s);
    });
    EachSims(ctx, "no steps", [&](SimsScene &s) {
        s.Edit();
        undo(s, 1, 1, 0);
        redo(s);
        forget(s);
        record(s, 0x24);
        record(s, 0x1);
    });
    for (const uint32_t keep : {0u, 1u, 0x100u})
        for (const uint32_t apply : {0u, 1u, 0x100u})
            for (const uint32_t changes : {0u, uint32_t(kChangedCategory), uint32_t(kChangedLook)})
                EachSims(ctx, "keep " + Hex(keep) + " apply " + Hex(apply) + " changes " + Hex(changes), [&](SimsScene &s) {
                    s.Edit();
                    s.e->SetChangesTo(0);
                    s.AddStep(kSim, kChangedClothes, 5).mFirstName.FromChar("newest");
                    s.AddStep(kSim, kChangedCategory, 6).mAge = kEditorElder;
                    s.AddStep(kSim, kChangedHairTone, 7);
                    ClearLog();
                    for (int i = 0; i < 4; ++i) {
                        undo(s, keep, apply, changes);
                        s.Dump("undone");
                    }
                    for (int i = 0; i < 3; ++i) {
                        s.e->SetChangesTo(i == 1 ? kChangedCategory : 0);
                        redo(s);
                        s.Dump("redone");
                    }
                    undo(s, 1, 1, 0);
                    record(s, 9); // drops what could be done again
                    s.Dump("recorded");
                    forget(s);
                });
}

// ---- the lot's events ----

DIFF_TEST(SimEditorSims_QueueEvent, 0x5e68a9)
{
    FullStands stands;
    const auto queue = [](SimsScene &s, uint32_t event, uint32_t value) {
        Log("queues " + N(s.Slot<bool>(0x5e68a9, [](Full &e, uint32_t a, uint32_t b) { return e.Full::QueueEvent(a, b); }, event, value)));
    };
    for (uint32_t event = 0; event <= 0x1a; ++event)
        for (int kind = 0; kind < 3; ++kind)
            EachSims(ctx, "event " + Hex(event) + " kind " + N(kind), [&](SimsScene &s) {
                if (kind != 1) s.Edit().mPerson = kind == 0 ? s.lotPerson.As<ifaces::cITSPerson>() : nullptr;
                // Two of each, so that which of them go shows.
                for (uint32_t i = 0; i < 2 * 0x1a; ++i) Access::Events(*s.e).push_back({i % 0x1a + 1, i, uint16_t(i)});
                queue(s, event, 0x9876);
            });
}

// ---- the tabs that show what the Sim is ----

DIFF_TEST(SimEditorSims_NotifyComponentChange, 0x5e92d7)
{
    FullStands stands;
    const auto notify = [](SimsScene &s, uint32_t what) {
        for (const uint32_t id : {0xcb980e86u, 0xcb980e92u, 0xfeedca03u, 0x1234u}) {
            difftest::NotCounted notCounted;
            if (!s.missing.count(nTSUICAS::cITSUICASComponent::kIid) && !s.missing.count(id))
                Component(s, *s.Child(s.mainWindow, id)).Says(&nTSUICAS::cITSUICASComponent::NotifyPanels, "NotifyPanels", "x");
        }
        s.Slot(0x5e92d7, [](Full &e, uint32_t w) { e.Full::NotifyComponentChange(w); }, what);
    };
    EachSims(ctx, "nobody", [&](SimsScene &s) { notify(s, 3); });
    for (const uint32_t mode : {0u, 1u, 2u})
        for (const uint32_t species : {0u, 1u, 2u, 3u, 4u})
            for (uint32_t age = 0; age < 9; ++age)
                for (const uint32_t gender : {0u, 1u, 2u})
                    EachSims(ctx, "mode " + Hex(mode) + " species " + Hex(species) + " age " + Hex(age) + " gender " + Hex(gender),
                             [&](SimsScene &s) {
                                 s.Edit(age, gender, species);
                                 Access::Mode(*s.e) = mode;
                                 notify(s, 0x21);
                             });
    // The panel that is open.
    for (const uint32_t mode : {0u, 1u})
        for (const bool active : {false, true})
            for (int kind = 0; kind < 6; ++kind)
                EachSims(ctx, "panel of mode " + Hex(mode) + " active " + N(active) + " kind " + N(kind), [&](SimsScene &s) {
                    s.Edit(kEditorAdult, 0, kind == 5 ? uint32_t(kEditorCat) : uint32_t(kEditorHuman));
                    Access::Mode(*s.e) = mode;
                    s.active = active;
                    if (kind != 0) Access::Panels(*s.e)[0x8c6b0002] = s.Child(s.mainWindow, 0x1234)->As<ifaces::cIGZWin>();
                    Access::PanelTabs(*s.e).mSelected = 0x8c6b0002;
                    if (kind == 2) s.Lack(nTSUICAS::cITSUICASComponent::kIid);
                    if (kind == 3) s.Lack(nTSUICAS::cITSUICASComponent::kIid), s.Lack(0x8c6b1eb9), s.Lack(0x4e9701ed), s.Lack(0x4cd0fdd9);
                    if (kind == 4) s.Lack(0xcb980e86), s.Lack(0xcb980e92);
                    s.Of(kSim).neighbor.description = kind == 2 ? "" : "text";
                    notify(s, 0xffffffff);
                });
    // Its tone, among the buttons', and its weight.
    for (int tone = -1; tone < 6; ++tone)
        for (const uint32_t fitness : {0u, 299u, 300u, 500u, 501u, 700u, 1000u, 0xffffu})
            EachSims(ctx, "tone " + N(tone) + " fitness " + N(int32_t(fitness)), [&](SimsScene &s) {
                s.Edit();
                {
                    difftest::NotCounted notCounted;
                    s.Of(kSim).neighbor.attributes[0x52] = fitness;
                    for (int i = 0; i < 5; ++i) {
                        char text[40];
                        std::snprintf(text, sizeof text, "0000000%d-0000-0000-0000-000000000000", i + 1);
                        if (i != 3) s.Child(s.mainWindow, 0x2cb70000u | uint32_t(i))->caption.FromChar(text);
                    }
                    s.Lack(0x2cb70001);
                    OutfitThing &outfit = s.Of(kSim).outfit;
                    outfit.skinTone = K(uint32_t(tone + 1));
                }
                notify(s, 1);
            });
    // Whether there are tones of the player's.
    for (int kind = 0; kind < 6; ++kind)
        for (const uint32_t flags : {0u, nTSCASCore::kOneSimsOwn, 2u, 0xffffffffu})
            for (const bool hidden : {false, true})
                EachSims(ctx, "tones " + N(kind) + " flags " + Hex(flags) + " hidden " + N(hidden), [&](SimsScene &s) {
                    s.Edit();
                    s.e->ShowHidden(hidden);
                    s.toneCount = kind == 0 ? 0 : 2;
                    s.emptyFirstTone = kind == 2;
                    if (kind == 3) s.tones[1].creator = K(0, 0, 0, 1);
                    if (kind == 4) s.tones[0].creator = K(1);
                    if (kind == 5) s.tones[1].creator = K(0, 1, 0, 0);
                    s.tones[1].flags = flags;
                    notify(s, 1);
                });
}

} // namespace simedit
