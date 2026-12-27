// Differential tests for the dialog that dresses an employee of a business, cTSWinProcDressEmployeeDialog (0x9c bytes,
// vtables 0xdef338, +0xc 0xdef3b8, +0x20 0xdef3f0), and its helpers. The world is tests/ui_business_fx.h's.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all of the class's
//     functions. Their answers show in what the code does. 0x6ef89a (SaveOutfit) also asks the outfit for its category and
//     drops the answer (0x6ef92e); ours does not.
//   - 0x6efd83 (Bind) throws without a target (its base, 0x7b2b57); the harness cannot catch the game's exceptions, so that is
//     not run.
#include "ui_business_fx.h"
#include "vt_pairs.h"

#include "cas/cTSMeshOverlayEntry.h"
#include "ts/cTSPerson.h"
#include "ui/cITSUICASComponentBin.h"
#include "ui/cTSUICASComponent.h"
#include "ui/cTSWinProcDressEmployeeDialog.h"

using namespace vacdlg;
using Dialog = cTSWinProcDressEmployeeDialog;
using Key = cGZPersistResourceKey;

namespace vacdlg {
inline const ClassFacts kDress{0x9c, 0x6eef34, 0x6eeff4, {}};
template <> inline const ClassFacts &FactsOf<Dialog>() { return kDress; }
} // namespace vacdlg

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcDressEmployeeDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcDressEmployeeDialog+12", Dialog::kOriginalObjectDialogVTable, &Dialog::OwnObjectDialogVTable},
    {"cTSWinProcDressEmployeeDialog+32", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kOutfitType = 0xac598eac, kOutfitIid = 0xac598ea8, kWorkOutfit = 0xb0858c5f, kBinType = 0x6c4f359d,
                   kBinIid = 0x6c4f3599, kFragmentType = 0x0c560f39, kFragmentIid = 0x0c560f33, kEditorClass = 0xaceca13c,
                   kEditorIid = 0x4bb92320, kPanelIid = 0x4bb92321, kSegmentIid = 0x656b8f0c;
constexpr uint32_t kPersonGroup = 0x44440001;
constexpr uint32_t kCommandPanelOpened = 0x30873211;

std::string KeyText(const Key &key)
{
    return X(key.type) + "/" + X(key.group) + "/" + X(key.instance) + "/" + X(key.resource);
}
std::string KeyText(uint32_t key) { return KeyText(*reinterpret_cast<const Key *>(key)); }

// A resource with a key: slot 3 hands it out and slot 4 sets it.
struct Resource : Obj {
    Key key{0x1, 0x2, 0x3, 0x4};
    Resource(const std::string &label, uint32_t iid) : Obj(label)
    {
        faces[iid] = this;
        On<3, 1>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &key, sizeof key);
            return a[0];
        });
        On<4, 1>([this](const uint32_t *a) {
            std::memcpy(&key, reinterpret_cast<const void *>(a[0]), sizeof key);
            return Log(name + ".SetKey(" + KeyText(key) + ")"), true;
        });
    }
    template <int Slot> void Note(const char *what)
    {
        On<Slot, 1>([this, what](const uint32_t *a) { return Log(name + "." + what + "(" + X(a[0]) + ")"), 0u; });
    }
};

struct Outfit : Resource {
    uint32_t ages = 0x10, genders = 2, species = 1, category = 0x20;
    explicit Outfit(const std::string &label) : Resource(label, kOutfitIid)
    {
        On<15, 1>([this](const uint32_t *a) { return Log(name + ".SetWearOverrides(" + N(a[0] & 0xff) + ")"), 0u; });
        Get<22>(ages);
        Get<23>(genders);
        Get<24>(species);
        Get<41>(category);
        Note<68>("SetValidParts");
        Note<69>("SetActiveCategory");
        On<76, 4>([this](const uint32_t *a) {
            return Log(name + ".CopyCategory(" + X(a[0]) + "," + X(a[1]) + "," + N(a[2] & 0xff) + "," + X(a[3]) + ")"), 0u;
        });
        On<78, 4>([this](const uint32_t *a) {
            return Log(name + ".CopyCategoriesFrom(" + NameOf(a[0]) + "," + X(a[1]) + "," + X(a[2]) + "," + N(a[3] & 0xff) +
                       ")"),
                   0u;
        });
        Note<81>("ClearCategory");
        On<95, 1>([this](const uint32_t *a) { return Log(name + ".MergeFrom(" + NameOf(a[0]) + ")"), true; });
    }
};

struct Bin : Resource {
    explicit Bin(const std::string &label) : Resource(label, kBinIid)
    {
        key = {kBinType, 0x55, 0x66, 0x77};
        Note<13>("SetTypeMask");
        Note<26>("SetFlags");
    }
};

struct Fragment : Resource {
    explicit Fragment(const std::string &label) : Resource(label, kFragmentIid)
    {
        On<18, 1>([this](const uint32_t *a) { return Log(name + ".SetBinKey(" + KeyText(a[0]) + ")"), 0u; });
        On<20, 1>([this](const uint32_t *a) { return Log(name + ".SetObjectKey(" + KeyText(a[0]) + ")"), 0u; });
    }
};

struct Editor : Obj {
    int32_t changes = 0;
    explicit Editor(const std::string &label) : Obj(label)
    {
        faces[kEditorIid] = this;
        On<6, 1>([this](const uint32_t *a) { return Log(name + ".SetValidParts(" + X(a[0]) + ")"), 0u; });
        Get<9>(changes);
        On<11, 0>([this](const uint32_t *) { return changes = 0, Log(name + ".ClearChanged"), 0u; });
        On<21, 1>([this](const uint32_t *a) { return Log(name + ".HoldOutfit(" + NameOf(a[0]) + ")"), 0u; });
    }
};

// One of the panels: a control the script makes.
struct Panel : Control {
    Obj bin;
    bool active = false, hasSelection = false;
    Key selected{kOutfitType, 0x7f000007, 5, kWorkOutfit};
    Panel(const std::string &label, uint32_t id) : Control(label, id, kPanelIid), bin(label + ".bin")
    {
        faces[nTSUICAS::cITSUICASComponentBin::kIid] = &bin;
        bin.On<4, 1>([this](const uint32_t *a) { return Log(name + ".SetBin(" + NameOf(a[0]) + ")"), 0u; });
        On<3, 1>([this](const uint32_t *a) { return Log(name + ".Init(" + NameOf(a[0]) + ")"), true; });
        On<5, 1>([this](const uint32_t *a) { return Log(name + ".Update(" + N(a[0]) + ")"), true; });
        On<6, 0>([this](const uint32_t *) { return active = true, Log(name + ".Open"), true; });
        On<7, 0>([this](const uint32_t *) { return active = false, Log(name + ".Close"), true; });
        On<8, 1>([this](const uint32_t *a) { return Log(name + ".NotifyPanels(" + X(a[0]) + ")"), 0u; });
        Get<9>(active);
        On<10, 0>([this](const uint32_t *) { return U(&window); });
        On<11, 2>([this](const uint32_t *a) {
            return Log(name + ".SetFlags(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 0u;
        });
        On<13, 1>([this](const uint32_t *a) {
            if (hasSelection) std::memcpy(reinterpret_cast<void *>(a[0]), &selected, sizeof selected);
            return bool(hasSelection);
        });
        On<14, 1>([this](const uint32_t *a) { return Log(name + ".SelectKey(" + KeyText(a[0]) + ")"), false; });
        On<16, 2>([this](const uint32_t *a) { return Log(name + ".SetText(" + X(a[0]) + "," + Text(a[1]) + ")"), 0u; });
        On<19, 1>([this](const uint32_t *a) { return Log(name + ".SetListedPartFlags(" + X(a[0]) + ")"), 0u; });
    }
};

struct DressWorld : BusinessWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, outfitsControls{"outfitsControls", Dialog::kOutfitsControls},
        designControls{"designControls", Dialog::kDesignControls}, clothesControls{"clothesControls", Dialog::kClothesControls},
        hairControls{"hairControls", Dialog::kHairControls}, cameraButtons{"cameraButtons", 0x9097f4d4};
    Button accept{"accept", Dialog::kAcceptButton}, save{"save", Dialog::kSaveButton}, design{"design", Dialog::kDesignButton},
        outfitsButton{"outfitsButton", Dialog::kOutfitsButton}, clothesButton{"clothesButton", Dialog::kClothesButton};
    Panel outfits{"outfits", Dialog::kOutfitsPanelWindow}, clothes{"clothes", Dialog::kClothesPanelWindow},
        hair{"hair", Dialog::kHairPanelWindow};
    SimView view{"view", 0x2cc7315a};
    Obj cursors{"cursors"}, casSystem{"casSystem"}, catalog{"catalog"}, manager{"manager"}, segment{"segment"},
        ownFile{"ownFile"};
    Obj *cursorsObj = &cursors, *managerObj = &manager, *definitionObj = nullptr;
    std::map<uint32_t, Obj *> shapes;
    std::map<std::string, Obj *> resourcesByKey;
    std::vector<Key> lotKeys;
    bool hasOutfits = true, saves = true, binInSegment = false, files = true, segmentThere = true;
    int outfitCount = 0;
    Editor *editor = nullptr;
    Sim *al;

    explicit DressWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        dialog.parent = &host;
        propertyHost = Dialog::kPropertyHost;
        properties = {{"kSomething", "1"}};
        cameraProperties = {
            {"kUpAxisRotationSpeed", "0.25"}, {"kZoomSpeed", "0.5"}, {"kZoomMax", "3"}, {"kVerticalOffset", "0.75"}};
        scripts[Dialog::kScriptInstance] = &dialog;
        for (Obj *child : std::initializer_list<Obj *>{&outfitsControls, &designControls, &clothesControls, &hairControls,
                                                       &cameraButtons, &accept, &save, &design, &outfitsButton, &clothesButton,
                                                       &outfits, &clothes, &hair, &view})
            dialog.children.push_back(child);
        for (Win *window :
             {&host, &dialog, &outfitsControls, &designControls, &clothesControls, &hairControls, &cameraButtons}) {
            WatchWindow(*window);
            NoteUserData(*window);
        }
        for (Control *control : std::initializer_list<Control *>{&accept, &save, &design, &outfitsButton, &clothesButton,
                                                                 &outfits, &clothes, &hair, &view}) {
            WatchControl(*control);
            NoteUserData(control->window);
        }
        for (const Obj *object : {&cursors, &casSystem, &catalog, &manager, &segment, &outfits.bin}) watched.push_back(object);
        segment.faces[kSegmentIid] = &segment;

        winMgr.GetObj<33>(cursorsObj);
        cursors.On<9, 1>([this](const uint32_t *a) {
            difftest::NotCounted quiet;
            Obj *&shape = shapes[a[0]];
            if (!shape) {
                Obj *const made = shape = &Make<Obj>("cursor" + N(a[0]));
                made->On<5, 1>([made](const uint32_t *set) {
                    return Log(made->name + ".SetCursor(" + N(set[0] & 0xff) + ")"), 0u;
                });
            }
            return U(shape);
        });
        classes[kOutfitType] = [this] { return &Make<Outfit>("outfit" + N(outfitCount++)); };
        classes[kBinType] = [this] { return &Make<Bin>("newBin"); };
        classes[kFragmentType] = [this] { return &Make<Fragment>("fragment"); };
        classes[kEditorClass] = [this] { return editor = &Make<Editor>("editor"); };

        cells.Set(0x10cc8ec, &casSystem);
        cells.Set(0x10faf78, &catalog);
        casSystem.On<25, 8>([this](const uint32_t *a) {
            Log("FilterFragments(" + NameOf(a[0]) + "," + X(a[2]) + "," + X(a[3]) + "," + X(a[4]) + "," + X(a[5]) + "," +
                X(a[6]) + "," + N(a[7]) + ")");
            return bool(hasOutfits);
        });
        persist.GetObj<3>(managerObj);
        persist.On<5, 5>([this](const uint32_t *a) {
            const std::string key = KeyText(a[0]);
            Log("persist.GetResource(" + key + "," + N(a[3]) + "," + N(a[4]) + ")");
            Obj *const found = vacdlg::Find(resourcesByKey, key);
            if (found) return found->Query(a[1], a[2]);
            return Put(a[2], nullptr), false;
        });
        persist.On<16, 2>([this](const uint32_t *a) {
            return Log("persist.SaveResource(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")"), bool(saves);
        });
        persist.On<34, 3>([this](const uint32_t *a) {
            Log("persist.FindSegment(" + KeyText(a[0]) + ")");
            if (segmentThere) return segment.Query(a[1], a[2]);
            return Put(a[2], nullptr), false;
        });
        persist.On<36, 3>([this](const uint32_t *a) {
            Log("persist.ListKeys(" + X(a[1]) + "," + X(a[2]) + ")");
            auto &keys = *reinterpret_cast<nTSCASCore::ResourceKeyVector *>(a[0]);
            keys.assign(lotKeys.begin(), lotKeys.end());
            return static_cast<uint32_t>(lotKeys.size());
        });
        manager.On<10, 1>([](const uint32_t *a) { return Log("manager.ForgetResource(" + KeyText(a[0]) + ")"), true; });
        manager.On<34, 2>([this](const uint32_t *a) {
            Log("manager.FindSegmentWithKey(" + KeyText(a[0]) + ")");
            Put(a[1], binInSegment ? &segment : nullptr);
            if (binInSegment) ++segment.refs;
            return bool(binInSegment);
        });
        catalog.On<8, 2>([this](const uint32_t *a) {
            return Log("catalog.AddBin(" + NameOf(a[0]) + "," + NameOf(a[1]) + ")"), bool(files);
        });
        catalog.On<20, 3>([](const uint32_t *a) {
            return Log("catalog.AddFragment(" + NameOf(a[0]) + "," + NameOf(a[1]) + "," + N(a[2] & 0xff) + ")"), true;
        });

        Text_(vacdlg::kTextGroup, 0xd8, 0x30, "Delete?");
        Text_(vacdlg::kTextGroup, 0xd8, 0x31, "Delete the outfit?");

        al = &AddSim(11, "Al", "Dee");
        al->onLot = true;
        al->Set(8, 6); // at work
        al->Set(0x69, 2);
        definitionObj = &al->definition;
        al->object.GetObj<61>(definitionObj);
        al->definition.On<67, 0>([this](const uint32_t *) { return U(&ownFile); });
        ownFile.On<11, 0>([](const uint32_t *) { return kPersonGroup; });
        al->person.On<11, 3>([](const uint32_t *a) {
            return Log("Al.SetPersonData(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + ")"), 0u;
        });
        stackObject.faces[SimObject::kIidPerson] = &al->person;
        AddResource({kOutfitType, kPersonGroup, 1, 0}, Make<Outfit>("ownOutfit"));
        AddResource({kOutfitType, lotGroup, 2, kWorkOutfit}, Make<Outfit>("workOutfit"));
        lotKeys = {{kOutfitType, lotGroup, 2, kWorkOutfit},
                   {kOutfitType, lotGroup, 1, kWorkOutfit},
                   {kOutfitType, lotGroup, 3, 0},
                   {kOutfitType, lotGroup, 5, kWorkOutfit},
                   {0x1234, lotGroup, 4, kWorkOutfit}};
    }
    void AddResource(const Key &key, Obj &object)
    {
        difftest::NotCounted quiet;
        resourcesByKey[KeyText(key)] = &object;
    }
    void AddLotBin()
    {
        binInSegment = true;
        AddResource({kBinType, lotGroup, 0xb08ef162, kWorkOutfit}, Make<Bin>("lotBin"));
    }
    static void NoteUserData(Win &window)
    {
        window.On<99, 1>([&window](const uint32_t *a) {
            return Log(window.name + ".SetUserData(" + NameOf(a[0]) + ")"), 0u;
        });
    }
};

using Dress = Subject<Dialog>;

void LogState(Dress &dress)
{
    std::string line = "state " + N(static_cast<int32_t>(dress->mState)) + ", person " + NameOf(U(dress->mPerson.Get())) +
                       ", outfit " + NameOf(U(dress->mOutfit.Get())) + ", bin " + NameOf(U(dress->mBin.Get())) +
                       (dress->mIsBinFiled ? " filed" : "") + (dress->mIsPanelChosen ? ", opened" : "") +
                       (dress->mChanged ? ", changed" : "") + ", aspects " + X(dress->mChosenAspects) + ", key " +
                       KeyText(dress->mOutfitKey) + ", numbers";
    for (uint32_t number : dress->mOutfitNumbers) line += " " + N(static_cast<int32_t>(number));
    Log(line + ", panels " + N(dress->mPanels.GetCount()) + ", properties " +
        N(static_cast<int32_t>(dress->mProperties.mProperties.size())));
}

bool Command(Dress &dress, DressWorld &world, uint32_t command, uint32_t id)
{
    WindowMessage message = Message(WindowMessage::kCommand, command, id);
    const bool handled = dress.Call<bool>(13, &world.dialog, &message);
    Log("command " + X(command) + " " + X(id) + ": " + N(handled));
    LogState(dress);
    return handled;
}
void Click(Dress &dress, DressWorld &world, uint32_t id) { Command(dress, world, kCommandButtonClick, id); }
void Tick(Dress &dress, DressWorld &world, int32_t changes = 0)
{
    if (world.editor) world.editor->changes = changes;
    WindowMessage message = Message(WindowMessage::kTick);
    Log("tick: " + N(dress.Call<bool>(3, &world.dialog, &message)));
    LogState(dress);
}

void Bind(Dress &dress, DressWorld &world, Obj *frame)
{
    dress.CallFace<void>(0xc, 5, &world.target);
    dress.CallFace<void>(0xc, 6, frame, nullptr);
    LogState(dress);
}
bool Attach(Dress &dress, DressWorld &world)
{
    const bool attached = dress.Call<bool>(6, &world.dialog, nullptr);
    Log("attached " + N(attached));
    LogState(dress);
    return attached;
}
void Open(Dress &dress, DressWorld &world)
{
    Bind(dress, world, &world.frame);
    Attach(dress, world);
}
void Close(Dress &dress, DressWorld &world)
{
    gLogReleases = true; // what goes first
    const bool taken = dress.Call<bool>(7, &world.dialog, nullptr);
    gLogReleases = false;
    Log("detached " + N(taken));
    LogState(dress);
}

template <class Scenario>
void CompareDress(difftest::Context &ctx, const std::string &what, const std::string &expected,
                  const std::function<void(DressWorld &)> &tweak, Scenario scenario)
{
    CompareBoth<Dialog, DressWorld>(ctx, "Dress: " + what, expected, tweak, scenario);
}
const std::function<void(DressWorld &)> kAsItIs = [](DressWorld &) {};
void Drop(DressWorld &world, std::initializer_list<Obj *> children)
{
    for (Obj *child : children) std::erase(world.dialog.children, child);
}

} // namespace

DIFF_TEST(TSWinProcDressEmployee_Lifetime, 0x6ef5e2) // and 0x6eef34, 0x6eeff4, 0x6ef0ab, 0x6ef836
{
    BusinessStands stands;
    CheckCreate(ctx, 0x6ef5e2, &Dialog::Create, 0x20,
                {cITSObjectDialog::kIID, cITSWinProcDressEmployeeDialog::kIid, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<Dialog>(ctx, "DressEmployee");
    CheckLifetime<Dialog>(
        ctx, "DressEmployee",
        [](Dialog &dialog, BusinessWorld &world) {
            Fill(world, dialog.mEditor, "editor");
            for (const char *name : {"panelA", "panelB"}) {
                cRZAutoRefCount<nTSUICAS::cITSUICASComponent> panel;
                Fill(world, panel, name);
                dialog.mPanels.mComponents.push_back(panel);
            }
            Fill(world, dialog.mClothesButton, "clothesButton");
            Fill(world, dialog.mSimView.mSimView, "simView");
            Fill(world, dialog.mSimView.mCameraCtrl, "camera");
            Fill(world, dialog.mPerson, "person");
            Fill(world, dialog.mOutfit, "outfit");
            Fill(world, dialog.mBin, "bin");
            dialog.mOutfitNumbers = {1, 2, 3};
            CallSlot<void>(&dialog.mProperties, 1, "key", kLongText);
        },
        [](const Dialog &dialog) {
            Log("state " + N(static_cast<int32_t>(dialog.mState)) + " aspects " + X(dialog.mChosenAspects) +
                N(dialog.mIsBinFiled) + N(dialog.mIsPanelChosen) + N(dialog.mChanged) + " key " + KeyText(dialog.mOutfitKey) +
                " numbers " + N(static_cast<int32_t>(dialog.mOutfitNumbers.size())) + " refs " + X(U(dialog.mEditor.Get())) +
                X(U(dialog.mClothesButton.Get())) + X(U(dialog.mPerson.Get())) + X(U(dialog.mOutfit.Get())) +
                X(U(dialog.mBin.Get())) + X(U(dialog.mSimView.mSimView.Get())) + X(U(dialog.mSimView.mCameraCtrl.Get())));
        });
}

DIFF_TEST(TSWinProcDressEmployee_Bind, 0x6efd83) // and 0x6efb5b, 0x6ef41f, 0x6ef513, 0x6ef664, 0x6efacf, 0x6efdf2,
                                                    // 0x6ef688, 0x6ef146
{
    BusinessStands stands;
    const auto bind = [](Dress &dress, DressWorld &world) {
        Bind(dress, world, &world.frame);
        Bind(dress, world, &world.frame); // again: the outfit and the bin are there
        Log("face " + N(static_cast<int32_t>(dress.CallFace<uint32_t>(0x20, 3) - U(dress.get()))) + ", script " +
            X(dress.Call<uint32_t>(25)));
    };
    const Variant<DressWorld> variants[] = {
        {"at work", [](DressWorld &) {}},
        {"at work in an outfit that is gone", [](DressWorld &w) { w.al->Set(0x69, 9); }},
        {"in pyjamas", [](DressWorld &w) { w.al->Set(8, 5); }},
        {"in everyday clothes", [](DressWorld &w) { w.al->Set(8, 0xffff); }},
        {"without an outfit of their own", [](DressWorld &w) { w.resourcesByKey.clear(); }},
        {"for one who is no person", [](DressWorld &w) { w.stackObject.faces.clear(); }},
        {"for a person without a definition", [](DressWorld &w) { w.definitionObj = nullptr; }},
        {"on a lot without outfits", [](DressWorld &w) { w.lotKeys.clear(); }},
        {"on a lot with a bin", [](DressWorld &w) { w.AddLotBin(); }},
        {"on a lot whose bin does not load", [](DressWorld &w) { w.binInSegment = true; }},
        {"with a catalog that is full", [](DressWorld &w) { w.files = false; }},
        {"without a segment", [](DressWorld &w) { w.segmentThere = false; }},
    };
    for (const Variant<DressWorld> &variant : variants)
        CompareDress(ctx, std::string("bound ") + variant.name, "state", variant.tweak, bind);
    CompareDress(ctx, "bound again after a change", "outfits.NotifyPanels(0xffffffff)", kAsItIs, [](Dress &dress, DressWorld &world) {
        Open(dress, world);
        Tick(dress, world, -1);
        Click(dress, world, Dialog::kClothesButton);
        for (int32_t changes : {0x20, 0x200}) Tick(dress, world, changes);
        {
            difftest::NotCounted quiet;
            world.lotKeys = {{kOutfitType, world.lotGroup, 7, kWorkOutfit}}; // the others are gone
        }
        Bind(dress, world, &world.frame);
    });
    CompareDress(ctx, "bound to nothing", "person null", kAsItIs,
                 [](Dress &dress, DressWorld &world) { Bind(dress, world, nullptr); });
}

DIFF_TEST(TSWinProcDressEmployee_Attach, 0x6eff84) // and 0x6f00b5, 0x6ef3e3, 0x6ef34a, 0x6ef396, 0x6ef152, 0x6ef68e, 0x6ef0cd
{
    BusinessStands stands;
    const auto open = [](Dress &dress, DressWorld &world) {
        Open(dress, world);
        Attach(dress, world); // again: the editor and the choice of a panel stay
        Close(dress, world);
    };
    CompareDress(ctx, "attached", "outfits.Open", kAsItIs, open);
    const Variant<DressWorld> variants[] = {
        {"without outfits", [](DressWorld &w) { w.hasOutfits = false; }},
        {"on a lot without outfits", [](DressWorld &w) { w.lotKeys.clear(); }},
        {"without properties", [](DressWorld &w) { w.haveProperties = false; }},
        {"without a view", [](DressWorld &w) { Drop(w, {&w.view}); }},
        {"without camera buttons", [](DressWorld &w) { Drop(w, {&w.cameraButtons}); }},
        {"without the outfits panel", [](DressWorld &w) { Drop(w, {&w.outfits}); }},
        {"without the clothes panel", [](DressWorld &w) { Drop(w, {&w.clothes}); }},
        {"without the hair panel", [](DressWorld &w) { Drop(w, {&w.hair}); }},
        {"without the panels' controls",
         [](DressWorld &w) { Drop(w, {&w.outfitsControls, &w.designControls, &w.clothesControls, &w.hairControls}); }},
        {"for one who is no person", [](DressWorld &w) { w.stackObject.faces.clear(); }},
        {"without texts", [](DressWorld &w) { w.strings.clear(); }},
    };
    for (const Variant<DressWorld> &variant : variants)
        CompareDress(ctx, std::string("attached ") + variant.name, "attached 1", variant.tweak, open);
    CompareDress(ctx, "attached to nothing, then unbound", "clothes.Open", kAsItIs, [](Dress &dress, DressWorld &world) {
        Log("attached " + N(dress.Call<bool>(6, nullptr, nullptr)));
        Attach(dress, world);
        Close(dress, world);
    });
    CompareDress(ctx, "shown", "winMgr.DoModal(dialog)", kAsItIs, [](Dress &dress, DressWorld &world) {
        world.modal = [&dress, &world] { Click(dress, world, Dialog::kCancelButton); };
        Bind(dress, world, &world.frame);
        Log("shown " + N(dress.CallFace<bool>(0xc, 8)));
        LogState(dress);
    });
}

DIFF_TEST(TSWinProcDressEmployee_Commands, 0x6f004d) // and 0x6effea, 0x6ef7ba, 0x6ef82c, 0x6ef7c4, 0x6ef78b, 0x6ef89a, 0x6ef628, 0x6ef784
{
    BusinessStands stands;
    CompareDress(ctx, "the panels", "hair.Open", kAsItIs, [](Dress &dress, DressWorld &world) {
        Open(dress, world);
        Click(dress, world, Dialog::kClothesButton);
        Click(dress, world, Dialog::kOutfitsButton);
        Click(dress, world, Dialog::kDesignButton);
        Command(dress, world, kCommandPanelOpened, Dialog::kHairPanelWindow);
        Command(dress, world, kCommandPanelOpened, Dialog::kOutfitsPanelWindow);
        Command(dress, world, kCommandPanelOpened, Dialog::kClothesPanelWindow);
        Command(dress, world, 0x5555, Dialog::kClothesButton);
        Click(dress, world, 0x1234);
        WindowMessage message = Message(WindowMessage::kCommand, kCommandButtonClick, Dialog::kClothesButton);
        Log("without a window: " + N(dress.Call<bool>(13, nullptr, &message)));
        Close(dress, world);
    });
    CompareDress(ctx, "accepted with a selected outfit", "Al.SetPersonData(0x69,5,1)", kAsItIs,
                 [](Dress &dress, DressWorld &world) {
                     Open(dress, world);
                     Click(dress, world, Dialog::kAcceptButton); // none selected
                     world.outfits.hasSelection = true;
                     Click(dress, world, Dialog::kAcceptButton);
                     world.outfits.selected.instance = 0;
                     Click(dress, world, Dialog::kAcceptButton);
                     Click(dress, world, Dialog::kCancelButton);
                 });
    const auto edit = [](uint32_t button) {
        return [button](Dress &dress, DressWorld &world) {
            Open(dress, world);
            Click(dress, world, Dialog::kDesignButton);
            Click(dress, world, button); // nothing changed yet
            Tick(dress, world, 0x200);
            Click(dress, world, button);
            Tick(dress, world, 0x20);
            Click(dress, world, button);
        };
    };
    const Variant<DressWorld> variants[] = {
        {"saved", [](DressWorld &) {}},
        {"saved on a lot without outfits", [](DressWorld &w) { w.lotKeys.clear(); }},
        {"saved after four",
         [](DressWorld &w) {
             w.lotKeys.clear();
             for (uint32_t number = 1; number <= 4; ++number)
                 w.lotKeys.push_back({kOutfitType, w.lotGroup, number, kWorkOutfit});
         }},
        {"not saved", [](DressWorld &w) { w.saves = false; }},
        {"saved in the lot's bin", [](DressWorld &w) { w.AddLotBin(); }},
        {"saved without a filed bin", [](DressWorld &w) { w.files = false; }},
        {"saved without a segment", [](DressWorld &w) { w.segmentThere = false; }},
    };
    for (const Variant<DressWorld> &variant : variants)
        for (uint32_t button : {Dialog::kSaveButton, Dialog::kAcceptButton})
            CompareDress(ctx, std::string(variant.name) + " by " + X(button), "persist.SaveResource", variant.tweak,
                         edit(button));
}

DIFF_TEST(TSWinProcDressEmployee_Tick, 0x6ef49c) // and 0x6efeec, 0x7c4085
{
    BusinessStands stands;
    CompareDress(ctx, "ticks", "outfits.NotifyPanels(0xffffffff)", kAsItIs, [](Dress &dress, DressWorld &world) {
        Tick(dress, world); // before there is a window
        Open(dress, world);
        for (int32_t changes : {0, 1, 0x20, 0x200, 0x220, -1}) Tick(dress, world, changes);
        Click(dress, world, Dialog::kClothesButton);
        for (int32_t changes : {-1, 0x20, 0x200, 0, 0x80}) Tick(dress, world, changes);
        dress->mEditor = nullptr;
        world.editor = nullptr;
        Tick(dress, world);
        WindowMessage other = Message(WindowMessage::kCommand, 0x5555, 1);
        Log("another message: " + N(dress.Call<bool>(3, &world.dialog, &other)));
    });
    CompareDress(ctx, "the camera's buttons", "view.RotateYaw(0x3e800000)", kAsItIs, [](Dress &dress, DressWorld &world) {
        Open(dress, world);
        void *const camera = world.cameraButtons.proc;
        const auto hold = [&](uint32_t button, bool down) {
            WindowMessage message = Message(WindowMessage::kCommand, 0x287259f8, button);
            message.param3 = down ? 7 : 0;
            Log("held " + N(CallSlot<bool>(camera, 13, &world.cameraButtons, &message)));
            Tick(dress, world);
        };
        hold(cTSWinProcCameraCtrl::kTurnLeft, true);
        hold(cTSWinProcCameraCtrl::kTurnLeft, false);
        hold(cTSWinProcCameraCtrl::kTurnRight, true);
        hold(cTSWinProcCameraCtrl::kTurnRight, false);
        hold(cTSWinProcCameraCtrl::kZoomOut, true);
        for (int i = 0; i < 3; ++i) Tick(dress, world);
        hold(cTSWinProcCameraCtrl::kZoomOut, false);
        hold(cTSWinProcCameraCtrl::kZoomIn, true);
        for (int i = 0; i < 7; ++i) Tick(dress, world);
        hold(cTSWinProcCameraCtrl::kZoomIn, false);
    });
}
