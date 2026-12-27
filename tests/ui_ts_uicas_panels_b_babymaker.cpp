// Differential tests for Create-a-Sim's panel that makes a child of two Sims (src/ui/cTSUICASComponentBabyMaker.h).
//
// Every scenario runs on an object the original built, on ours through our tables, and on ours through the image's tables
// with the hook rows in them (tests/ui_ts_uicas_component_fx.h). The three views, the grids of parents, the family, its
// character files, the genetics and the body part system are fakes; the two tab groups and the random generator are the real
// ones, the generator seeded by a fake clock (or, without the game's timer, by a stand-in for its constructor, 0x1b8bc8). The search for the skeleton (0xae7820) and the undoing of skins (0xaea4b0) are
// stood in for.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked (all rows here).
#include "ui_ts_uicas_panels_b_petbin_fx.h"
#include "vt_pairs.h"

#include "cas/cTSBodyPartData.h"
#include "gz/cGZTimerService.h"
#include "rz/cRZRandom.h"
#include "sg/SGUtilities.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSPerson.h"
#include "ui/cTSUICASComponentBabyMaker.h"
#include "ui/cTSUISimEditor.h"
#include "ui/cTSWinPersonHead.h"
#include "ui/cTSWinSceneDBShape.h"

#include <algorithm>

using namespace panelsbfx;
using petbinfx::PetGrid;
using petbinfx::PetThumbnail;
using petbinfx::PictureContext;
using BabyMaker = nTSUICAS::cTSUICASComponentBabyMaker;
using BabyMakerSubject = TestSubject<BabyMaker>;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUICASComponentBabyMaker+0", BabyMaker::kOriginalVTable, &BabyMaker::OwnVTable},
    {"cTSUICASComponentBabyMaker+248", BabyMaker::kOriginalHandlerVTable, &BabyMaker::OwnHandlerVTable},
    {"cTSUICASComponentBabyMaker+360", BabyMaker::kOriginalComponentVTable, &BabyMaker::OwnComponentVTable},
    {"cTSUICASComponentBabyMaker+364", BabyMaker::kOriginalFilterVTable, &BabyMaker::OwnFilterVTable},
    {"cTSUICASComponentBabyMaker+656", BabyMaker::kOriginalMakerVTable, &BabyMaker::OwnMakerVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__fastcall Make(void *memory, void *) { return ::new (memory) BabyMaker; }
void __fastcall End(BabyMaker *panel, void *) { panel->BabyMaker::~BabyMaker(); }

constexpr uint32_t kMakerFace = 0x290;
constexpr uint32_t kOutfitType = 0xac598eac, kOutfitIid = 0xac598ea8, kFaceType = 0xcccef852, kFaceIid = 0xaccef84c;
constexpr uint32_t kViews[] = {BabyMaker::kChildView, BabyMaker::kFirstParentView, BabyMaker::kSecondParentView};

// ---- the family ------------------------------------------------------------------------------------------------------

// A Sim of the family, with what its character file holds.
struct FamilySim : Obj {
    Obj object, definition, file, face;
    Teller outfit;
    uint32_t id, group, row;
    uint32_t age = 30, gender = 0;
    bool human = true, isPerson = true, hasName = true, hasOutfit = true, hasFace = true;

    explicit FamilySim(uint32_t index)
        : Obj("sim" + X(index)), object(name + ".object"), definition(name + ".definition"), file(name + ".file"),
          face(name + ".face"), outfit(name + ".outfit"), id(0x5100 + index), group(0x7f00 + index), row(0x40 + index)
    {
        faces[cITSPerson::kIid] = this;
        On<8, 0>([this](const uint32_t *) { return U(&object); });
        On<10, 2>([this](const uint32_t *a) { // only ax is the answer
            return 0x5a5a0000u | (a[0] == 0x3a && a[1] == 1 ? age : a[0] == 0x41 && a[1] == 1 ? gender : 0x7777u);
        });
        Get<38>(human);
        On<57, 0>([this](const uint32_t *) { return 0x5a5a0000u | row; });
        object.On<61, 0>([this](const uint32_t *) { return U(&definition); });
        definition.Get<28>(id);
        definition.On<49, 1>([this](const uint32_t *a) {
            if (hasName) reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString("First" + N(static_cast<int32_t>(row))));
            return hasName;
        });
        definition.On<51, 1>([this](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->Copy(cRZString(row % 2 ? "Last" : ""));
            return true;
        });
        definition.On<67, 0>([this](const uint32_t *) { return U(&file); });
        file.Get<11>(group);
        face.faces[kFaceIid] = &face;
        outfit.faces[kOutfitIid] = &outfit;
        outfit.Tell<97, 6>("AttachSkin", [](const uint32_t *a) {
            return NameOf(a[0]) + "," + NameOf(a[1]) + "," + NameOf(a[2]) + "," + N(static_cast<int32_t>(a[3])) + "," + Chars(a[4]) + "," + B(a[5]);
        });
    }
};

// A window that shows a Sim: it has the person's face and the scene's.
struct View : Plain {
    Teller head, scene;
    Obj *shape = nullptr;
    View(const std::string &label, uint32_t windowId) : Plain(label, windowId), head(label + ".head"), scene(label + ".scene")
    {
        faces[cITSWinPersonHead::kIID] = &head;
        faces[cITSWinSceneDBShape::kIid] = &scene;
        head.On<6, 2>([this](const uint32_t *a) { return Log(head.name + ".SetPersonOutfit(" + NameOf(a[0]) + "," + X(a[1]) + ")"), true; });
        head.On<10, 1>([this](const uint32_t *a) { return Log(head.name + ".SetCameraAngle(" + F(Float(a[0])) + ")"), true; });
        scene.On<6, 2>([this](const uint32_t *a) {
            if (shape && a[0] == nGZSceneGraph::cIShapeRefNode::kIid) return shape->Query(a[0], a[1]);
            return Put(a[1], nullptr), false;
        });
        scene.On<8, 1>([this](const uint32_t *a) {
            const auto *const q = reinterpret_cast<const float *>(a[0]);
            return Log(scene.name + ".SetViewerRotation(" + F(q[0]) + "," + F(q[1]) + "," + F(q[2]) + "," + F(q[3]) + ")"), true;
        });
        scene.On<14, 1>([this](const uint32_t *a) { return Log(scene.name + ".LoadLighting(" + Chars(a[0]) + ")"), true; });
        scene.On<15, 1>([this](const uint32_t *a) { return Log(scene.name + ".InitAnimation(" + NameOf(a[0]) + ")"), true; });
        scene.Tell<21, 1>("ScaleLightIntensities", [](const uint32_t *a) { return F(Float(a[0])); });
        scene.Tell<25, 4>("SetRotationControl", [](const uint32_t *a) {
            return B(a[0]) + "," + B(a[1]) + "," + F(Float(a[2])) + "," + F(Float(a[3]));
        });
        scene.Tell<28, 0>("ResetRotation", [](const uint32_t *) { return ""; });
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct BabyMakerWorld;
BabyMakerWorld *gBaby = nullptr;

struct BabyMakerWorld {
    PetWorld pets;
    PanelWorld &world;
    std::vector<std::unique_ptr<View>> views;
    PetGrid men{"men", BabyMaker::kFirstParentGrid}, women{"women", BabyMaker::kSecondParentGrid};
    std::vector<std::unique_ptr<TabButton>> buttons;
    std::vector<std::unique_ptr<FamilySim>> family;
    Obj genetics{"genetics"}, clock{"clock"}, picture{"picture"};
    Obj *geneticsObj = &genetics;
    const BabyMaker *panel = nullptr; // once Session::Init has run
    // The model in the view and the shapes of the body part system.
    Obj shape{"shape"}, skeleton{"skeleton"}, model{"model"}, face{"face"}, ownFace{"ownFace"}, brows{"brows"}, teeth{"teeth"};
    Obj *modelObj = &model;
    uint32_t linkedCount = 2, now = 1;
    bool haveSkeleton = true, haveClock = true, haveThumbnails = true, frameIsButton = true, lotIsEmpty = false;

    explicit BabyMakerWorld(PanelWorld &itsWorld) : pets(itsWorld), world(itsWorld)
    {
        gBaby = this;
        auto &children = world.root.children;
        children.clear();
        for (uint32_t id : kViews) {
            views.push_back(std::make_unique<View>("view " + X(id), id));
            children.push_back(views.back().get());
            Watch({views.back().get(), &views.back()->head, &views.back()->scene});
            views.back()->shape = &shape;
        }
        children.push_back(&men);
        children.push_back(&women);
        for (uint32_t id : {BabyMaker::kMaleTab, BabyMaker::kFemaleTab, BabyMaker::kMakeButton, BabyMaker::kCancelButton, BabyMaker::kAcceptButton})
            AddButton(id);
        for (uint32_t age = 0; age < BabyMaker::kAgeTabCount; ++age) AddButton(BabyMaker::kFirstAgeTab + age);
        Watch({&men, &men.window, &women, &women.window, &genetics, &clock, &picture, &shape, &skeleton, &model, &face, &ownFace, &brows, &teeth});
        SetUpEditor();
        SetUpFamily();
        SetUpModel();
        world.Text_(0x7f549c7f, 0x83, 2, "title");
        world.Text_(0x7f549c7f, 0x83, 0xe, "give the child up?");
        world.script = [this]() -> Obj * {
            difftest::NotCounted quiet;
            PetThumbnail &made = world.Make<PetThumbnail>("thumbnail", uint32_t{PetThumbnail::kNoEdit});
            // The window with the button's id is the frame, so it is what a search by the id finds first.
            if (frameIsButton) made.frame.window.faces[kIidButton] = &made.button;
            const auto change = [this, &made](bool isOn) { // who the parents are by then
                Log(made.button.name + (isOn ? ".SetOn" : ".SetOff") + (panel ? ", parents " + X(panel->mFirstParent) + " " + X(panel->mSecondParent) : ""));
                return made.button.isOn = isOn, 1u;
            };
            made.button.On<6, 0>([change](const uint32_t *) { return change(true); });
            made.button.On<7, 0>([change](const uint32_t *) { return change(false); });
            Watch({&made.frame, &made.frame.window, &made.button, &made.button.window});
            return &made;
        };
    }
    ~BabyMakerWorld() { gBaby = nullptr; }
    void Watch(std::initializer_list<const Obj *> objects) { world.watched.insert(world.watched.end(), objects); }
    void AddButton(uint32_t id)
    {
        buttons.push_back(std::make_unique<TabButton>("button " + X(id), id));
        world.root.children.push_back(buttons.back().get());
        Watch({buttons.back().get(), &buttons.back()->window});
    }
    FamilySim &AddSim()
    {
        difftest::NotCounted quiet;
        family.push_back(std::make_unique<FamilySim>(static_cast<uint32_t>(family.size())));
        FamilySim &sim = *family.back();
        Watch({&sim, &sim.object, &sim.definition, &sim.file, &sim.face, &sim.outfit});
        return sim;
    }

    void SetUpEditor()
    {
        world.editor.On<7, 1>([](const uint32_t *a) { return Log("editor.SetChildDNA(" + X(a[0]) + ")"), 0u; });
        world.editor.On<8, 2>([](const uint32_t *a) { return Log("editor.UnidentifiedSlot8(" + Numbers(a, 2) + ")"), 0u; });
        world.editor.On<23, 1>([this](const uint32_t *a) { return world.partKind = a[0], Log("editor.SetAgeCode(" + X(a[0]) + ")"), 0u; });
        world.editor.On<25, 1>([this](const uint32_t *a) { return world.partSubKind = a[0], Log("editor.SetGenderCode(" + X(a[0]) + ")"), 0u; });
    }
    void SetUpFamily()
    {
        world.bridge.On<15, 1>([this](const uint32_t *a) {
            if (lotIsEmpty) return 0u;
            for (const auto &sim : family) CallSlot<bool>(reinterpret_cast<void *>(a[0]), 9, sim.get());
            return static_cast<uint32_t>(family.size());
        });
        world.objects.On<43, 1>([this](const uint32_t *a) {
            for (const auto &sim : family)
                if (sim->id == a[0]) return U(sim.get());
            return 0u;
        });
        world.globals.GetObj<27>(geneticsObj);
        genetics.On<10, 6>([](const uint32_t *a) {
            Log("genetics.Breed(" + N(static_cast<int32_t>(a[0])) + "," + X(a[1] & 0xffff) + "," + X(a[2] & 0xffff) + "," + X(a[3] & 0xffff) + "," +
                Chars(a[4]) + "," + B(a[5]) + ")");
            return true;
        });
        clock.Get<3>(now);
        const Handler findService = world.framework.on[5];
        world.framework.On<5, 3>([this, findService](const uint32_t *a) {
            if (a[0] != cGZTimerService::kServiceId || a[1] != cIGZTimerService::kIid) return findService(a);
            Put(a[2], haveClock ? &clock : nullptr);
            clock.refs += haveClock;
            return Al(haveClock);
        });
        world.uiServices.On<4, 0>([this](const uint32_t *) { return haveThumbnails ? U(&world.thumbnails) : 0u; });
        picture.faces[kIidBuffer] = &picture;
        world.thumbnails.On<15, 3>([this](const uint32_t *a) {
            Log("thumbnails.GetSimThumbnail(" + X(a[0]) + ")");
            return picture.Query(a[1], a[2]);
        });
        world.findResource = [this](const Key &key) -> Obj * {
            for (const auto &sim : family) {
                if (sim->group != key.group || key.instance != 1 || key.resource != 0) continue;
                if (key.type == kOutfitType) return sim->hasOutfit ? &sim->outfit : nullptr;
                if (key.type == kFaceType) return sim->hasFace ? &sim->face : nullptr;
            }
            return nullptr;
        };
    }
    void SetUpModel()
    {
        shape.faces[nGZSceneGraph::cIShapeRefNode::kIid] = &shape;
        skeleton.GetObj<34>(modelObj);
        face.On<15, 4>([this](const uint32_t *a) {
            Log("face.Clone(" + N(static_cast<int32_t>(a[0])) + "," + X(a[1]) + "," + NameOf(a[3]) + ")");
            ++ownFace.refs;
            Put(a[2], &ownFace);
            return 0u;
        });
        pets.body.On<52, 3>([this](const uint32_t *a) {
            Log("body.GetPart(" + Numbers(a, 3) + ")");
            return U(&face);
        });
        pets.body.On<53, 6>([this](const uint32_t *a) {
            Log("body.CollectLinkedParts(" + Numbers(a, 3) + "," + NameOf(a[4]) + "," + NameOf(a[5]) + ")");
            Obj *const linked[] = {&brows, &teeth};
            for (uint32_t i = 0; i < linkedCount; ++i) reinterpret_cast<ServiceRefVector *>(a[3])->PushBack(linked[i]);
            return 0u;
        });
    }
};

// ---- stand-ins -------------------------------------------------------------------------------------------------------

cIGZCOM *__cdecl StandCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("make " + X(a[0]));
        if (a[0] == petbinfx::kContextClass) return gBaby->world.Make<PictureContext>().Query(a[1], a[2]);
        return Put(a[2], nullptr), false;
    });
    return com.As<cIGZCOM>();
}
bool __cdecl StandFindNode(const char *name, nGZSceneGraph::cICompositionTreeNode *node, int32_t skipFlag, uint32_t iid, void **out)
{
    Log(std::string("find node '") + name + "' of " + NameOf(U(node)) + "," + N(skipFlag) + "," + X(iid));
    *out = gBaby->haveSkeleton ? &gBaby->skeleton : nullptr;
    gBaby->skeleton.refs += gBaby->haveSkeleton;
    return gBaby->haveSkeleton;
}
void __cdecl StandUndoSkins(nGZSceneGraph::cIObjectGraphNode *node, uint32_t word)
{
    Log("undo skins of " + NameOf(U(node)) + "," + N(static_cast<int32_t>(word)));
}

// A generator with no seed takes one from the clock: here always the same.
uint32_t FixedSeed(int, uint32_t) { return 0x5eed; }
cRZRandom *__fastcall StandRandom(cRZRandom *random, void *, uint32_t)
{
    random->Seed(FixedSeed(0, 0));
    return random;
}

struct BabyMakerStands {
    shape::StandIn com{0x1ae18d, &GZCOM, &StandCOM};
    shape::StandIn find{0xae7820, &nGZSceneGraph::FindNodeOfKindByName, &StandFindNode};
    shape::StandIn undo{0xaea4b0, &nGZSceneGraph::UndoSkinsWithWord, &StandUndoSkins};
    shape::StandIn random{0x1b8bc8, &cRZRandom::Construct, &StandRandom};
    BabyMakerStands()
    {
        difftest::NotCounted quiet;
        StandCOM(); // made here, so that no run counts it
        gRZRandomClockSeedOverride = &FixedSeed;
    }
    ~BabyMakerStands() { gRZRandomClockSeedOverride = nullptr; }
};

std::string TabText(const cTSUITabGroup &tabs)
{
    return X(tabs.mSelected) + " of " + N(static_cast<int32_t>(tabs.mTabs.size())) + ", " +
           N(static_cast<int32_t>(tabs.mEnterHandlers.size())) + "/" + N(static_cast<int32_t>(tabs.mLeaveHandlers.size())) + " handlers";
}
// The buttons of the parents' grids that are down.
void LogMarks(const BabyMakerWorld &baby)
{
    difftest::NotCounted quiet;
    for (const PetGrid *grid : {&baby.men, &baby.women})
        for (const Obj *frame : grid->window.children)
            for (Obj *button : frame->win->children)
                Log("  " + grid->name + " " + X(button->win->id) + " marked " + N(static_cast<const TabButton *>(button)->isOn));
}
void LogBabyMaker(BabyMaker &panel)
{
    difftest::NotCounted quiet;
    LogPanel(panel);
    Log("  child " + X(panel.mChild) + " " + X(U(panel.mChildDNA)) + ", parents " + X(panel.mFirstParent) + " " + X(panel.mSecondParent) +
        ", grids " + NameOf(U(panel.mFirstParentGrid.Get())) + " " + NameOf(U(panel.mSecondParentGrid.Get())) + ", face '" +
        panel.mFaceName.ToChar() + "', draws " + N(panel.mDrawsGender) + ", visible " + N(panel.IsVisible()));
    Log("  gender tab " + TabText(panel.mGenderTabs) + ", age tab " + TabText(panel.mAgeTabs));
    const std::map<uint32_t, uint32_t> sims(panel.mSimOfButton.begin(), panel.mSimOfButton.end()); // sorted here
    for (const auto &sim : sims) Log("  sim of " + X(sim.first) + ": " + X(sim.second));
    for (const auto &face : panel.mParentFaces) Log("  face " + KeyText(face.first) + ": " + NameOf(U(face.second.Get())));
}

} // namespace

namespace uipanelfx {
template <> inline const PanelClass &PanelFacts<BabyMaker>()
{
    static const PanelClass facts{0x5f22b2,
                                  0x5f23d5,
                                  {{0, BabyMaker::kOriginalVTable, &BabyMaker::OwnVTable, 183},
                                   {0xf8, BabyMaker::kOriginalHandlerVTable, &BabyMaker::OwnHandlerVTable, 5},
                                   {0x168, BabyMaker::kOriginalComponentVTable, &BabyMaker::OwnComponentVTable, 22},
                                   {0x16c, BabyMaker::kOriginalFilterVTable, &BabyMaker::OwnFilterVTable, 4},
                                   {0x290, BabyMaker::kOriginalMakerVTable, &BabyMaker::OwnMakerVTable, 9}}};
    gOwnBodies.insert({{0x5f22b2, &Make}, {0x5f23d5, &End}});
    return facts;
}
} // namespace uipanelfx

// ---- lifetime --------------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUICASComponentBabyMaker_Create, 0x5f2c59)
{
    CheckFactory<BabyMaker>(ctx, 0x5f2c59, &LogBabyMaker, [](BabyMaker &) {});
}
DIFF_TEST(cTSUICASComponentBabyMaker_Lifetime, 0x5f22b2)
{
    // The deleting destructor is 0x5f2526.
    CheckLifetime<BabyMaker>(ctx, cITSUICASBabyMaker::kIid, {0u, 0xf8u, kFace, 0x16cu, kMakerFace});
}

// ---- the panel at work -----------------------------------------------------------------------------------------------

namespace {

template <class Scenario>
void CompareBabyMaker(difftest::Context &ctx, const std::string &what, Scenario scenario)
{
    const BabyMakerStands stands;
    ComparePanel<BabyMaker, BabyMakerWorld>(ctx, what, "init 1", [&](BabyMakerSubject &panel, BabyMakerWorld &baby) {
        // The groups hold the window and the buttons until they are shut down.
        baby.pets.end = [&panel] {
            for (cTSUITabGroup *tabs : {&panel->mGenderTabs, &panel->mAgeTabs}) panel.Run<void>(0x745f39, tabs);
            LogBabyMaker(*panel.get());
        };
        scenario(panel, baby);
    });
}

struct Session : Random {
    using Random::Random;

    void SetUp(BabyMakerWorld &baby)
    {
        const uint32_t count = 3 + Below(7);
        for (uint32_t i = 0; i < count; ++i) {
            FamilySim &sim = baby.AddSim();
            sim.gender = i < 2 ? i : Below(12) ? Below(2) : 2;
            sim.age = Below(3) ? 20 + Below(30) : OneOf({18u, 19u, 50u, 51u, 3u});
            sim.human = Below(8) != 0;
            sim.isPerson = Below(12) != 0;
            sim.hasName = Below(6) != 0;
            sim.hasOutfit = Below(8) != 0;
            sim.hasFace = Below(8) != 0;
            if (Below(8) == 0) sim.group = 0x7f00;
            difftest::NotCounted quiet;
            if (!sim.isPerson) sim.faces.erase(cITSPerson::kIid);
        }
        difftest::NotCounted quiet;
        PanelWorld &world = baby.world;
        world.partKind = Below(7), world.partSubKind = Below(2);
        baby.now = rng();
        baby.haveClock = Below(8) != 0;
        baby.lotIsEmpty = Below(12) == 0;
        baby.frameIsButton = Below(5) != 0;
        baby.linkedCount = Below(3);
        baby.haveSkeleton = Below(8) != 0;
        if (Below(10) == 0) baby.modelObj = nullptr;
        if (Below(20) == 0) baby.geneticsObj = nullptr;
        if (Below(20) == 0) baby.haveThumbnails = false;
        for (const auto &view : baby.views) {
            if (Below(10) == 0) view->shape = nullptr;
            if (Below(16) == 0) view->faces.erase(cITSWinPersonHead::kIID);
            if (Below(16) == 0) view->faces.erase(cITSWinSceneDBShape::kIid);
        }
        auto &children = world.root.children;
        if (Below(5) == 0) children.erase(children.begin() + Below(static_cast<uint32_t>(children.size())));
    }
    void Init(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        PlacePanel(panel, baby.world);
        baby.panel = panel.get();
        baby.world.editor.On<3, 2>([&baby](const uint32_t *a) {
            return Log("editor.Refresh(" + B(a[0]) + "," + B(a[1]) + "), items changed " + N(baby.panel->mItemsChanged)), 0u;
        });
        const auto set = [&](const char *name, const char *value) { CallSlot<void>(&panel->mProperties, 1, name, value); };
        set("kParentThumbnailScriptId", "0xabc124");
        set("kParentGridNumColumns", OneOf({"1", "2", "3"}));
        set("kParentGridNumPerPage", OneOf({"2", "6", "9"}));
        set("kUpAxisRotationSpeed", "0.75");
        if (Below(4)) set("kZAxisRotation", OneOf({"0", "1.25", "-0.4", "3.14159"}));
        if (Below(3)) set("kCASThumbnailSaveAndRestoreBPS", OneOf({"true", "false"}));
        Log("init " + N(panel.CallFace<bool>(kFace, 3, &baby.world.editor)));
        LogBabyMaker(*panel.get());
    }
    uint32_t AnySim(BabyMakerWorld &baby)
    {
        return Below(12) ? baby.family[Below(static_cast<uint32_t>(baby.family.size()))]->id : OneOf({0u, 0x9999u});
    }
    void SetSims(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        panel.CallFace<void>(kMakerFace, 3, AnySim(baby));
        panel.CallFace<void>(kMakerFace, 4, AnySim(baby));
        panel.CallFace<void>(kMakerFace, 5, AnySim(baby), 0xd0a0u + Below(3));
    }
    void ClickTab(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        const uint32_t id = Coin() ? BabyMaker::kMaleTab + Below(2) : BabyMaker::kFirstAgeTab + Below(5);
        for (const auto &button : baby.buttons)
            if (button->window.id == id) button->isOn = true; // as the button does by itself
        Send(panel, WindowMessage::kCommand, static_cast<uint32_t>(cTSUIWinHandler::kButtonClicked), id);
    }
    void Open(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        if (Coin()) baby.world.partKind = Below(7);
        Log("open " + N(panel.CallFace<bool>(kFace, 6)));
    }
    // A picture kept from a thumbnail, which Close throws away.
    void KeepPicture(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        panel->mImages[MakeKey(0x21, 0x22, 0x23, Below(3))].Assign(baby.picture.As<cIGZBuffer>());
    }
    void Step(BabyMakerSubject &panel, BabyMakerWorld &baby)
    {
        const uint32_t action = Below(20);
        if (Coin()) panel->mItemsChanged = false;
        if (Coin()) KeepPicture(panel, baby);
        if (action < 5) {
            Press(panel, (Coin() ? BabyMaker::kFirstParentButtons : BabyMaker::kSecondParentButtons) + Below(5));
        } else if (action < 9) {
            ClickTab(panel, baby);
        } else if (action < 11) {
            baby.now = rng();
            Press(panel, BabyMaker::kMakeButton);
        } else if (action == 11) {
            baby.world.dialogAnswer = Coin() ? 0x53018149u : 0x1234u; // the first: no
            Press(panel, BabyMaker::kCancelButton);
        } else if (action == 12) {
            if (Coin()) Press(panel, BabyMaker::kAcceptButton);
            else Log("close " + N(panel.CallFace<bool>(kFace, 7)));
        } else if (action < 15) {
            Open(panel, baby);
        } else if (action == 15) {
            SetSims(panel, baby);
        } else if (action == 16) {
            panel.CallFace<void>(kMakerFace, Coin() ? 6 : 7, AnySim(baby));
        } else if (action == 17 && Coin()) {
            Obj *const objects = std::exchange(baby.world.objectsObj, nullptr); // between neighbourhoods
            Press(panel, BabyMaker::kMakeButton);
            panel.CallFace<void>(kMakerFace, 6, AnySim(baby));
            baby.world.objectsObj = objects;
        } else if (action == 17) {
            Log("itself +" + X(U(panel.CallFace<void *>(kMakerFace, 8)) - U(panel.get())));
        } else {
            Log("update " + N(panel.CallFace<bool>(kFace, 5, 77u)));
        }
        LogBabyMaker(*panel.get());
        LogMarks(baby);
    }
};

} // namespace

DIFF_TEST(cTSUICASComponentBabyMaker_Init, 0x5f32ae)
{
    // Init sets up the views with 0x5f3477. Every button with a handler is pressed, on a panel whose window lacks: nothing; a
    // view, a grid, a button or a tab; a face of a view; everything.
    for (int32_t missing = 0; missing < 20; ++missing)
        CompareBabyMaker(ctx, "init " + N(missing), [&](BabyMakerSubject &panel, BabyMakerWorld &baby) {
            Session session(static_cast<uint32_t>(missing));
            for (uint32_t i = 0; i < 3; ++i) baby.AddSim().gender = i % 2;
            {
                difftest::NotCounted quiet;
                auto &children = baby.world.root.children;
                if (missing < static_cast<int32_t>(children.size())) children.erase(children.begin() + missing);
                if (missing == 16) baby.views[0]->faces.erase(cITSWinPersonHead::kIID);
                if (missing == 17) baby.views[1]->faces.erase(cITSWinSceneDBShape::kIid);
                if (missing == 18) children.clear();
            }
            session.Init(panel, baby);
            Log("open " + N(panel.CallFace<bool>(kFace, 6)));
            LogBabyMaker(*panel.get());
            panel.CallFace<void>(kMakerFace, 3, baby.family[0]->id);
            panel.CallFace<void>(kMakerFace, 4, baby.family[1]->id);
            panel.CallFace<void>(kMakerFace, 5, baby.family[2]->id, 0xd0a0u);
            for (uint32_t button : {BabyMaker::kMakeButton, BabyMaker::kCancelButton, BabyMaker::kAcceptButton, 0x1234u}) Press(panel, button);
            LogBabyMaker(*panel.get());
        });
}

DIFF_TEST(cTSUICASComponentBabyMaker_Close, 0x5f2c25)
{
    // With pictures kept, faces of parents loaded and descriptions of thumbnails, on an open panel and on one never opened, twice.
    Occurrences seen{{" 0 images", " 2 images", "  image 0x21/", "  face 0xcccef852/", "close 1", " 0 contexts"}};
    for (uint32_t seed = 0; seed < 16; ++seed) {
        CompareBabyMaker(ctx, "close " + N(static_cast<int32_t>(seed)), [&](BabyMakerSubject &panel, BabyMakerWorld &baby) {
            Session session(seed);
            for (uint32_t i = 0; i < 3; ++i) baby.AddSim().gender = i % 2;
            session.Init(panel, baby);
            if (seed % 4 != 0) session.Open(panel, baby);
            if (seed % 2 != 0) {
                session.SetSims(panel, baby);
                Press(panel, BabyMaker::kMakeButton);
            }
            for (uint32_t i = 0; i < 2; ++i) panel->mImages[MakeKey(0x21, 0x22, 0x23, i)].Assign(baby.picture.As<cIGZBuffer>());
            LogBabyMaker(*panel.get());
            for (int i = 0; i < 2; ++i) {
                Log("close " + N(panel.CallFace<bool>(kFace, 7)));
                LogBabyMaker(*panel.get());
            }
        });
        seen.Read();
    }
    seen.Require(ctx);
}

DIFF_TEST(cTSUICASComponentBabyMaker_InUse, 0x5f2548)
{
    // Every method but the constructor: Open, Close (0x5f2c25), Shutdown (0x5f3cd1), the maker's slots (0x5f3603, 0x5f374d,
    // 0x5f35df, 0x5f3734, 0x5f387e), the handlers of the buttons and tabs (0x5f2d89, 0x5f2ca2, 0x5f2d59, 0x5f30c3, 0x5f324f,
    // 0x5f31c2), and what they run: 0x5f270a (the grids) and 0x5f3897 (the views).
    Occurrences seen{{"men.SetCellWindow(", "men.SetCellWindow(0,1", "women.SetCellWindow(", "context.SetKeepBody(true)", "context.SetKeepBody(false)",
                      "context.SetThumbnailId(0x51", "'puskel'", "'cuskel'", "'auskel'", ".AttachSkin(model,skeleton,ownFace,9,",
                      ".AttachSkin(model,skeleton,teeth,9,", ".AttachSkin(null,skeleton,", "undo skins of model,9", "genetics.Breed(1,",
                      "editor.SetGenderCode(0x0)", "editor.SetGenderCode(0x1)", "editor.SetAgeCode(0x0)", "editor.SetAgeCode(0x4)",
                      "editor.Refresh(true,true), items changed 1", "SetViewerRotation(", "draws 0", "draws 1", "give the child up?", "editor.UnidentifiedSlot8(0,1)",
                      "editor.UnidentifiedSlot8(1,0)", "itself +0x168", "ResetRotation", "  face 0xcccef852/", "body.AddMorph(", "First", "marked 1", "marked 0"}};
    for (uint32_t seed : fuzz::Seeds(400)) {
        CompareBabyMaker(ctx, "in use " + N(static_cast<int32_t>(seed)), [&](BabyMakerSubject &panel, BabyMakerWorld &baby) {
            Session session(seed);
            session.SetUp(baby);
            session.Init(panel, baby);
            if (session.Coin()) session.SetSims(panel, baby);
            session.Open(panel, baby);
            LogBabyMaker(*panel.get());
            for (int i = 0; i < 25; ++i) session.Step(panel, baby);
        });
        seen.Read();
        if (ctx.failures.size() >= 5) return; // enough to go by
    }
    seen.Require(ctx);
}
