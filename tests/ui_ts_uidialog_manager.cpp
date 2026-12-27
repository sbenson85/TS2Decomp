// Differential tests for cTSUIDialogManager (0x80 bytes, vtable 0xdece58, +8 0xdece78, +0xc 0xdecee4), the UI service that
// has the dialogs.
//
// Each scenario runs on a manager of the game's factory (0x6c99f6) and on one of ours, each in a world of its own
// (tests/ui_inventory_fx.h), and the logs must be the same. The dialogs are classes with tests of their own: the
// constructors of both sides are stood in for by StandConstructor, which makes a dialog that logs what is asked of it. Only the
// dialog with the kissing points' codes is real, since the game has its constructor inline in the manager, and those of the
// slots 19 to 21, whose bodies are other classes' (and verified there).
//
// Narrowings:
//   - Getters are not logged, so neither their number nor their order is compared: 0x6c996c and 0x6c9977 ask the lot info
//     dialog for its window twice, ours once.
//   - 0x6ca849, 0x6ca55d: not run with a script or a dialog that has no window: 0x6ca8cb and 0x6ca5b0 read
//     through it unchecked.
//   - 0x6c97d7: of the value given to the progress dialog's SetChildProperty only the low byte is compared: 0x6c986a sets the
//     bool's one byte and 0x6c986e pushes the word round it, whose other bytes are leftovers of the frame.
#include "ui_ts_uidialog_manager_fx.h"
#include "vt_pairs.h"

#include "gz/cIGZMessage2Standard.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSKissingPointsCodesDialog.h"
#include "ui/cTSScriptedProgressDialog.h"
#include "ui/cTSUIDialogManager.h"
#include "ui/cTSWinPictureDialog.h"
#include "ui/cTSWinProcBulldozeDialog.h"
#include "ui/cTSWinProcCollectionDialog.h"
#include "ui/cTSWinProcCollectionsSortDialog.h"
#include "ui/cTSWinProcGraphicsOptionsDialog.h"
#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcNameLotDialog.h"
#include "ui/cTSWinProcObjectDesignDialog.h"
#include "ui/cTSWinProcPlaceLotDialog.h"
#include "ui/cTSWinProcProductSortDialog.h"
#include "ui/cTSWinProcSelectCollectionDialog.h"
#include "ui/cTSWinProcSendSimsToCollege.h"

#include <cstdint>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

// The one constructor without a C name of its own.
#pragma comment(linker, "/alternatename:_ScriptedProgress_Constructor=??0cTSScriptedProgressDialog@@QAE@XZ")
extern "C" const uint8_t ScriptedProgress_Constructor;

using namespace dlgmgrfx;
using Manager = cTSUIDialogManager;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSUIDialogManager+0", Manager::kOriginalVTable, &Manager::OwnVTable},
    {"cTSUIDialogManager+8", Manager::kOriginalManagerVTable, &Manager::OwnManagerVTable},
    {"cTSUIDialogManager+12", Manager::kOriginalMessageTargetVTable, &Manager::OwnMessageTargetVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kManagerFace = 8, kTargetFace = 0xc;
constexpr uint32_t kMakeABabyClass = 0xed90f2ec, kUIToolClass = 0xebaffbbd, kUIToolScript = 0x8baff56f;
constexpr uint32_t kTextEditId = 0xad35fa62;

// ---- the world -------------------------------------------------------------------------------------------------------

struct Message2 : Obj { // a cIGZMessage2Standard
    uint32_t type = 0, data1 = 0, data2 = 0;
    bool hasData1 = true;
    Message2() : Obj("message")
    {
        faces[cIGZMessage2Standard::kIid] = this;
        Get<4>(type);
        Get<8>(hasData1);
        Get<9>(data1);
        Get<14>(data2);
    }
};

struct Parts {
    static inline Parts *sHere = nullptr;

    InventoryWorld &world;
    Settings settings;
    Obj server{"server"}, tutorials{"tutorials"}, com{"com"};
    Obj *tutorialsObj = &tutorials;
    Message2 message;

    std::map<uint32_t, Obj *> classes; // what the COM makes; `another` for the rest
    Obj another{"another"}, baby{"baby"}, toolProc{"toolProc"}, picture{"picture"};
    Win toolWindow{"toolWindow", 0x920}, askWindow{"askWindow", 0x921}, lotWindow{"lotWindow", 0x922};
    Control edit{"edit", kTextEditId, cIGZWinTextEdit::kIID};
    Win *lotInfoWindow = &lotWindow;
    bool makesClasses = true;

    std::map<const void *, std::string> dialogs; // the stand-ins that live, by address
    std::map<std::string, int> made;
    std::deque<uint32_t> introAnswers, tutorialResults;
    uint32_t progressStatus = 0, progressScript = 0;
    bool progressLoads = true;

    explicit Parts(InventoryWorld &itsWorld) : world(itsWorld), settings(itsWorld)
    {
        sHere = this;
        world.services[{0x4fa845b, 0x652294c7}] = &server;
        world.cells.Set(0x10f519c, &server);
        server.On<5, 2>([](const uint32_t *a) { return Log("notify " + Face(a[0]) + " of " + X(a[1])), true; });
        server.On<6, 2>([](const uint32_t *a) { return Log("forget " + Face(a[0]) + " of " + X(a[1])), true; });
        world.uiServices.GetObj<12>(tutorialsObj);
        tutorials.On<7, 2>([this](const uint32_t *a) {
            Log("tutorials.ChooseTutorial(" + N(static_cast<int32_t>(a[0])) + ")");
            if (!tutorialResults.empty()) {
                std::memcpy(reinterpret_cast<void *>(a[1]), &tutorialResults.front(), 4);
                tutorialResults.pop_front();
            }
            return true;
        });
        world.winMgr.On<38, 1>([](const uint32_t *a) { return Log("winMgr.SetFocus(" + NameOf(a[0]) + ")"), 1u; });
        com.On<3, 3>([this](const uint32_t *a) {
            Log("com makes " + X(a[0]) + " as " + X(a[1]));
            Obj *const object = !makesClasses ? nullptr : classes.count(a[0]) ? classes[a[0]] : &another;
            if (object) ++object->refs;
            Put(a[2], object);
            return object != nullptr;
        });
        for (Obj *object : {&server, &tutorials, &com, static_cast<Obj *>(&message), &another, &baby, &toolProc, &picture})
            world.watched.push_back(object);

        classes = {{kMakeABabyClass, &baby}, {kUIToolClass, &toolProc}, {cITSWinPictureDialog::kIID, &picture}};
        baby.On<3, 2>([](const uint32_t *a) { return Log("baby.LoadWindow(" + X(a[0]) + "," + X(a[1]) + ")"), true; });
        baby.On<4, 0>([](const uint32_t *) { return Log("baby.ShowModal"), 0u; });
        toolProc.On<6, 2>([](const uint32_t *a) { return Log("toolProc attached to " + NameOf(a[0])), true; });

        world.scripts[kUIToolScript] = &toolWindow;
        for (Win *window : {&toolWindow, &askWindow, &lotWindow}) {
            world.AddWindow(*window);
            world.watched.push_back(&window->gen);
        }
        world.AddControl(edit);
        lotWindow.gen.On<7, 1>([](const uint32_t *a) { return Log("lotWindow.SetWinProc(" + NameOf(a[0]) + ")"), true; });
        SetUpPicture();
    }
    ~Parts() { sHere = nullptr; }

    // The dialog that asks for a text (cTSWinPictureDialog).
    void SetUpPicture()
    {
        askWindow.children = {&edit};
        edit.On<33, 1>([](const uint32_t *a) { return Log("edit.SetMaxText(" + N(a[0]) + ")"), 0u; });
        edit.On<35, 1>([](const uint32_t *a) { return Log("edit.SetMaxGlyphs(" + N(a[0]) + ")"), 0u; });
        picture.On<3, 0>([this](const uint32_t *) { return U(&askWindow); });
        picture.On<4, 2>([](const uint32_t *a) {
            Log("picture.GetEditText(" + X(a[0]) + ") over " + Text(a[1]));
            reinterpret_cast<cIGZString *>(a[1])->Copy(cRZString("typed"));
            return true;
        });
        picture.On<5, 2>([](const uint32_t *a) {
            return Log("picture.AddButton(" + std::string(Text(a[0])) + "," + X(a[1]) + ")"), 0u;
        });
        picture.On<8, 2>([](const uint32_t *a) {
            return Log("picture.AddTextEdit(" + std::string(Text(a[0])) + "," + X(a[1]) + ")"), 0u;
        });
        picture.On<9, 2>([](const uint32_t *a) {
            // Each side's own function: what it says of a few texts.
            const auto validator = reinterpret_cast<Manager::TextValidator>(a[0]);
            std::string line = "picture.SetTextValidator for " + X(a[1]) + ":";
            for (const char *text : {"", " ", "a", "ok"}) {
                const cRZString sample(text);
                line += " " + N(validator(sample.AsInterface()));
            }
            return Log(line), 0u;
        });
        picture.On<17, 1>([](const uint32_t *a) { return Log("picture.SetTitle(" + std::string(Text(a[0])) + ")"), 0u; });
        world.Text_(0x7fa7dc7c, 0x8e, 1, "Accept");
    }

    static std::string Face(uint32_t target);
    std::string NameOfDialog(const void *memory) const
    {
        const auto found = dialogs.find(memory);
        return found != dialogs.end() ? found->second : "a real one";
    }
};
Parts &Place() { return *Parts::sHere; }

cIGZCOM *__cdecl StandManagerCOM()
{
    return Parts::sHere ? Place().com.As<cIGZCOM>() : StandCOM(); // the world's own things are made before
}

// ---- the dialogs that stand in -----------------------------------------------------------------------------------------

struct DialogMemory { // the head of a dialog: cRZWinProc4's or cGZWin's
    void **primary;
    int32_t refs;
};

// A stand-in for a dialog `D::Class`, which the manager holds by `D::Face`. D says how many arguments each of the face's
// slots takes from 3 on (kArity) and answers them (Answer).
template <class D> struct StandIn {
    static uint32_t FaceOffset()
    {
        auto *const at = reinterpret_cast<typename D::Class *>(0x10000);
        return U(static_cast<typename D::Face *>(at)) - 0x10000;
    }
    static DialogMemory *Memory(void *at, bool isFace)
    {
        return reinterpret_cast<DialogMemory *>(static_cast<uint8_t *>(at) - (isFace ? FaceOffset() : 0));
    }
    template <bool kIsFace> static uint32_t __fastcall AddRef(void *at, void *)
    {
        return static_cast<uint32_t>(++Memory(at, kIsFace)->refs);
    }
    template <bool kIsFace> static uint32_t __fastcall Release(void *at, void *)
    {
        DialogMemory *const memory = Memory(at, kIsFace);
        const int32_t left = --memory->refs;
        if (left != 0) return static_cast<uint32_t>(left);
        Log(Place().NameOfDialog(memory) + " goes");
        {
            difftest::NotCounted quiet;
            Place().dialogs.erase(memory);
        }
        ::operator delete(memory);
        return 0;
    }
    template <int kSlot, class I> struct Entry;
    template <int kSlot, size_t... I> struct Entry<kSlot, std::index_sequence<I...>> {
        template <size_t> using Word = uint32_t;
        static uint32_t __fastcall F(void *at, void *, Word<I>... a)
        {
            const uint32_t args[] = {a..., 0};
            return D::Answer(Place().NameOfDialog(Memory(at, true)), kSlot, args);
        }
    };
    template <size_t... S> static void Fill(void **face, std::index_sequence<S...>)
    {
        ((face[S + 3] =
              reinterpret_cast<void *>(&Entry<static_cast<int>(S) + 3, std::make_index_sequence<D::kArity[S]>>::F)),
         ...);
    }
    static void *__fastcall StandConstructor(void *memory, void *)
    {
        static void *primary[3], *face[16];
        primary[1] = reinterpret_cast<void *>(&AddRef<false>), primary[2] = reinterpret_cast<void *>(&Release<false>);
        face[1] = reinterpret_cast<void *>(&AddRef<true>), face[2] = reinterpret_cast<void *>(&Release<true>);
        Fill(face, std::make_index_sequence<std::size(D::kArity)>());
        *static_cast<DialogMemory *>(memory) = {primary, 0};
        void **const faceTable = face;
        std::memcpy(static_cast<uint8_t *>(memory) + FaceOffset(), &faceTable, sizeof faceTable);
        difftest::NotCounted quiet;
        Parts &parts = Place();
        const int number = ++parts.made[D::kName];
        parts.dialogs[memory] = D::kName + N(number);
        Log(parts.dialogs[memory] + " is made");
        return memory;
    }

    shape::StandIn constructor{D::kConstructor, D::kOurConstructor, &StandConstructor};
};

// A dialog whose window comes from a script: slot 3 loads it, and hands out the script's controls.
uint32_t LoadControls(const std::string &name, uint32_t out)
{
    difftest::NotCounted quiet;
    uint32_t before;
    std::memcpy(&before, reinterpret_cast<const void *>(out), sizeof before);
    if (before != 0) Log("into controls that are there");
    Obj &controls = gWorld->Make<Obj>(name + "'s controls");
    ++controls.refs;
    Put(out, &controls);
    Log(name + ".Load");
    return 1;
}
struct Loaded {
    static constexpr int kArity[] = {1};
    static uint32_t Answer(const std::string &name, int, const uint32_t *a) { return LoadControls(name, a[0]); }
};
struct GraphicsOptions {
    using Class = cTSWinProcGraphicsOptionsDialog;
    using Face = cITSWinProcGraphicsOptionsDialog;
    static constexpr const char *kName = "graphicsOptions";
    static constexpr uint32_t kConstructor = 0x7ae819;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcGraphicsOptionsDialog_Constructor;
    static constexpr int kArity[] = {1, 0};
    static uint32_t Answer(const std::string &name, int slot, const uint32_t *a)
    {
        return slot == 3 ? LoadControls(name, a[0]) : (Log(name + ".ShowModal"), 0u);
    }
};
struct Bulldoze {
    using Class = cTSWinProcBulldozeDialog;
    using Face = cITSWinProcBulldozeDialog;
    static constexpr const char *kName = "bulldoze";
    static constexpr uint32_t kConstructor = 0x7affb5;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcBulldozeDialog_Constructor;
    static constexpr int kArity[] = {1, 1};
    static uint32_t Answer(const std::string &name, int slot, const uint32_t *a)
    {
        return slot == 3 ? LoadControls(name, a[0]) : (Log(name + ".Show(" + Text(a[0]) + ")"), 0x1234567u);
    }
};
struct PlaceLot : Loaded {
    using Class = cTSWinProcPlaceLotDialog;
    using Face = cITSWinProcPlaceLotDialog;
    static constexpr const char *kName = "placeLot";
    static constexpr uint32_t kConstructor = 0x7b0796;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcPlaceLotDialog_Constructor;
};
struct NameLot : Loaded {
    using Class = cTSWinProcNameLotDialog;
    using Face = cITSWinProcNameLotDialog;
    static constexpr const char *kName = "nameLot";
    static constexpr uint32_t kConstructor = 0x7b1833;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcNameLotDialog_Constructor;
};
struct LotInfo {
    using Class = cTSWinProcLotInfoDialog;
    using Face = cITSWinProcLotInfoDialog;
    static constexpr const char *kName = "lotInfo";
    static constexpr uint32_t kConstructor = 0x7b288a;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcLotInfoDialog_Constructor;
    static constexpr int kArity[] = {1, 3, 0, 0, 0};
    static uint32_t Answer(const std::string &name, int slot, const uint32_t *a)
    {
        if (slot == 3) return LoadControls(name, a[0]);
        if (slot != 7) Log("slot " + N(slot) + " of " + name);
        return U(Place().lotInfoWindow);
    }
};
struct ObjectDesign : Loaded {
    using Class = cTSWinProcObjectDesignDialog;
    using Face = cITSWinProcObjectDesignDialog;
    static constexpr const char *kName = "objectDesign";
    static constexpr uint32_t kConstructor = 0x7b8d27;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcObjectDesignDialog_Constructor;
};
struct Collection {
    using Class = cTSWinProcCollectionDialog;
    using Face = cITSWinProcCollectionDialog;
    static constexpr const char *kName = "collection";
    static constexpr uint32_t kConstructor = 0x7b9b20;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcCollectionDialog_Constructor;
    static constexpr int kArity[] = {2};
    static uint32_t Answer(const std::string &name, int, const uint32_t *a)
    {
        return LoadControls(name + (a[1] & 0xff ? " (lots)" : " (objects)"), a[0]);
    }
};
struct SelectCollection : Loaded {
    using Class = cTSWinProcSelectCollectionDialog;
    using Face = cITSWinProcSelectCollectionDialog;
    static constexpr const char *kName = "selectCollection";
    static constexpr uint32_t kConstructor = 0x7bb687;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcSelectCollectionDialog_Constructor;
};
struct Silent { // none of the face's slots is asked
    static constexpr int kArity[] = {0};
    static uint32_t Answer(const std::string &name, int slot, const uint32_t *)
    {
        return Log("slot " + N(slot) + " of " + name), 0u;
    }
};
struct ProductSort : Silent {
    using Class = cTSWinProcProductSortDialog;
    using Face = cITSWinProcProductSortDialog;
    static constexpr const char *kName = "productSort";
    static constexpr uint32_t kConstructor = 0x7bac31;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcProductSortDialog_Constructor;
};
struct CollectionsSort : Silent {
    using Class = cTSWinProcCollectionsSortDialog;
    using Face = cITSWinProcCollectionsSortDialog;
    static constexpr const char *kName = "collectionsSort";
    static constexpr uint32_t kConstructor = 0x7bb274;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcCollectionsSortDialog_Constructor;
};
struct SendSims : Silent {
    using Class = cTSWinProcSendSimsToCollege;
    using Face = cITSWinProcSendSimsToCollege;
    static constexpr const char *kName = "sendSims";
    static constexpr uint32_t kConstructor = 0x7bdd34;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcSendSimsToCollege_Constructor;
};
struct Welcome {
    using Class = cTSWinProcSims2IntroDialog;
    using Face = cITSWinProcSims2IntroDialog;
    static constexpr const char *kName = "intro";
    static constexpr uint32_t kConstructor = 0x7bbb20;
    static inline const uint8_t *const kOurConstructor = &cTSWinProcSims2IntroDialog_Constructor;
    static constexpr int kArity[] = {0};
    static uint32_t Answer(const std::string &name, int, const uint32_t *)
    {
        Log(name + ".ShowModal");
        std::deque<uint32_t> &answers = Place().introAnswers;
        if (answers.empty()) return 0;
        const uint32_t answer = answers.front();
        answers.pop_front();
        return answer;
    }
};
struct Progress {
    using Class = cTSScriptedProgressDialog;
    using Face = cITSScriptedProgressDialog;
    static constexpr const char *kName = "progress";
    static constexpr uint32_t kConstructor = 0x7c00bc;
    static inline const uint8_t *const kOurConstructor = &ScriptedProgress_Constructor;
    static constexpr int kArity[] = {0, 0, 1, 0, 2};
    static uint32_t Answer(const std::string &name, int slot, const uint32_t *a)
    {
        switch (slot) {
        case 3: return Place().progressStatus;
        case 4: return Place().progressScript;
        case 5: return Log(name + ".Show(" + N(a[0] & 0xff) + ")"), 1u;
        case 6: return Log(name + ".HideDialog"), 1u;
        default: return Log(name + ".SetChildProperty(" + X(a[0]) + "," + N(a[1] & 0xff) + ")"), 1u;
        }
    }
};

bool __fastcall StandLoadProgress(void *dialog, void *, uint32_t script)
{
    Log(Place().NameOfDialog(dialog) + ".Load(" + X(script) + ")");
    Place().progressScript = script;
    return Place().progressLoads;
}
bool __fastcall StandLoadWindow(void *dialog, void *)
{
    return Log(Place().NameOfDialog(dialog) + ".LoadWindow"), true;
}

struct ManagerStands : InventoryStands {
    shape::StandIn managerCOM{0x1ae18d, &GZCOM, &StandManagerCOM};
    StandIn<GraphicsOptions> graphicsOptions;
    StandIn<Bulldoze> bulldoze;
    StandIn<PlaceLot> placeLot;
    StandIn<NameLot> nameLot;
    StandIn<LotInfo> lotInfo;
    StandIn<ObjectDesign> objectDesign;
    StandIn<Collection> collection;
    StandIn<SelectCollection> selectCollection;
    StandIn<ProductSort> productSort;
    StandIn<CollectionsSort> collectionsSort;
    StandIn<SendSims> sendSims;
    StandIn<Welcome> welcome;
    StandIn<Progress> progress;
    shape::StandIn loadProgress{0x7c01fc, &cTSScriptedProgressDialog::Load, &StandLoadProgress};
    shape::StandIn loadWindow{0x7baac4, &cTSWinProcBaseUIDialog::LoadWindow, &StandLoadWindow};
};

// ---- a manager of one side ---------------------------------------------------------------------------------------------

struct OneManager {
    difftest::Context &ctx;
    const bool isOriginal;
    uint8_t *base; // the manager; its factory gives the +8 face

    OneManager(difftest::Context &itsContext, bool original) : ctx(itsContext), isOriginal(original)
    {
        void *const face = isOriginal ? ctx.Original<void *(__cdecl *)()>(0x6c99f6)() : Manager::Create();
        base = static_cast<uint8_t *>(face) - kManagerFace;
        CallSlot<uint32_t>(base, 1);
    }
    OneManager(const OneManager &) = delete;
    OneManager &operator=(const OneManager &) = delete;
    ~OneManager()
    {
        gLogReleases = true;
        Log("left " + N(static_cast<int32_t>(CallSlot<uint32_t>(base, 2))));
        gLogReleases = false;
    }
    template <class R = uint32_t, class... A> R Call(unsigned slot, A... a)
    {
        return CallSlot<R>(base + kManagerFace, slot, a...);
    }
    // One of the slots that give a dialog.
    template <class... A> void *Dialog(unsigned slot, A... a) { return Call<void *>(slot, a...); }
    bool Send(uint32_t type, uint32_t data1 = 0, uint32_t data2 = 0)
    {
        Message2 &message = Place().message;
        message.type = type, message.data1 = data1, message.data2 = data2;
        Log("-- message " + X(type) + " " + X(data1) + " " + X(data2));
        const bool taken = CallSlot<bool>(base + kTargetFace, 3, &message);
        Log("taken " + N(taken));
        return taken;
    }
    uint32_t Word(uint32_t offset) const { return vtpair::WordAt(base, offset); }
    // Which of the members after the message ids hold something.
    void LogMembers() const
    {
        std::string line = "holds";
        for (uint32_t at = 0x18; at < 0x7c; at += 4)
            if (Word(at)) line += " " + X(at);
        Log(line + ", intro shown " + N(static_cast<int32_t>(Word(0x7c) & 0xff)));
    }
    bool HasTable(const void *object, uint32_t offset, uint32_t rva, const void *ours) const
    {
        return vtpair::WordAt(object, offset) == U(isOriginal ? ctx.image.At<void>(rva) : ours);
    }
};
std::string Parts::Face(uint32_t target)
{
    return target ? "the target" : "nothing";
}

using ManagerBuild = std::function<void(Parts &)>;
const ManagerBuild kNothing = [](Parts &) {};

template <class Scenario>
void CompareManagers(difftest::Context &ctx, const std::string &what, const std::string &expected, const ManagerBuild &build,
             Scenario scenario)
{
    std::vector<std::string> original;
    int64_t originalBlocks = 0;
    for (const bool isOriginal : {true, false}) {
        InventoryWorld world(ctx);
        Parts parts(world);
        build(parts);
        gLog.clear();
        gLog.reserve(kLogLines);
        difftest::AllocationCounter counter;
        {
            OneManager manager(ctx, isOriginal);
            scenario(manager, parts);
        }
        const int64_t blocks = counter.Blocks();
        for (const auto &dialog : parts.dialogs) Log(dialog.second + " is left");
        world.LogReferences();
        if (isOriginal) {
            original = gLog;
            originalBlocks = blocks;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            std::string log;
            for (const std::string &line : original) log += "\n  " + line;
            if (!found) ctx.Fail("%s: the original's log has no '%s'%s", what.c_str(), expected.c_str(), log.c_str());
        } else {
            Expect(ctx, static_cast<uint32_t>(originalBlocks), static_cast<uint32_t>(blocks), what + ": blocks left");
            SameLogs(ctx, what, original, gLog);
        }
    }
}

// Every dialog that is kept, and the intro.
void FillAll(OneManager &manager, Parts &parts)
{
    const cRZString name("lot");
    manager.Call<void>(4);
    manager.Call(5, name.AsInterface());
    manager.Call<void>(6);
    for (const unsigned slot : {11u, 12u, 13u, 14u, 16u, 17u, 18u, 23u}) manager.Dialog(slot);
    for (const uint32_t forLots : {0u, 1u}) manager.Dialog(15, forLots);
    manager.Dialog(24, 0x77u);
    // Nothing of the class sets the first member, which is let go with the others.
    Obj *const first = &parts.world.Make<Obj>("the first member");
    ++first->refs;
    std::memcpy(manager.base + 0x18, &first, sizeof first);
    manager.LogMembers();
}

// ---- the service -----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUIDialogManager_Create, 0x6c99f6)
{
    ManagerStands stands;
    CompareManagers(ctx, "new", "table 1", kNothing, [](OneManager &manager, Parts &) {
        Log("table " + N(manager.HasTable(manager.base, 0, Manager::kOriginalVTable, Manager::OwnVTable())));
        Log("table " + N(manager.HasTable(manager.base, kManagerFace, Manager::kOriginalManagerVTable,
                                          Manager::OwnManagerVTable())));
        Log("table " + N(manager.HasTable(manager.base, kTargetFace, Manager::kOriginalMessageTargetVTable,
                                          Manager::OwnMessageTargetVTable())));
        Log("references " + N(static_cast<int32_t>(manager.Word(4))) + ", messages " +
            N(static_cast<int32_t>(manager.Word(0x14))));
        manager.LogMembers();
        Log("progress " + N(manager.Dialog(25) != nullptr));
        manager.Call<void>(3);
        for (const uint32_t face : {0u, kManagerFace, kTargetFace}) {
            Log("counted " + N(static_cast<int32_t>(CallSlot<uint32_t>(manager.base + face, 1))));
            Log("counted " + N(static_cast<int32_t>(CallSlot<uint32_t>(manager.base + face, 2))));
        }
    });
}

DIFF_TEST(cTSUIDialogManager_Destructor, 0x6c9465)
{
    ManagerStands stands;
    CompareManagers(ctx, "let go with everything", "the first member released", kNothing, &FillAll);
    CompareManagers(ctx, "deleted", "kept 1", kNothing, [](OneManager &manager, Parts &) {
        // The deleting destructor (slot 6, 0x6c9700) without its flag leaves the block; its owner is made anew in it.
        for (const uint32_t flags : {0u, 2u}) {
            auto *const memory = static_cast<uint8_t *>(::operator new(Manager::kSize));
            void *const other = manager.isOriginal ? manager.ctx.Original<PlainFn>(0x6c930f)(memory) : ::new (memory) Manager;
            difftest::FreeRecorder frees;
            const bool same = CallSlot<void *>(other, 6, flags) == memory;
            frees.Stop();
            Log("itself " + N(same) + ", kept " + N(!frees.Freed(memory)));
            ::operator delete(memory);
        }
    });
}

DIFF_TEST(cTSUIDialogManager_QueryInterface, 0x6ca3cd)
{
    ManagerStands stands;
    const uint32_t iids[] = {cITSUIDialogManager::kIid, cIGZMessageTarget2::kMessageTarget2Iid, 1, 0x4c1a7279, 0x999};
    CompareManagers(ctx, "interfaces", "known 1", kNothing, [&](OneManager &manager, Parts &) {
        for (const uint32_t face : {0u, kManagerFace, kTargetFace}) {
            for (const uint32_t iid : iids) {
                void *out = reinterpret_cast<void *>(0x5a5a5a5a);
                const bool known = CallSlot<bool>(manager.base + face, 0, iid, &out);
                Log(X(iid) + " known " + N(known) + " " + (known ? X(U(out) - U(manager.base)) : X(U(out))));
                Log("without out " + N(CallSlot<bool>(manager.base + face, 0, iid, static_cast<void **>(nullptr))));
                if (known) CallSlot<uint32_t>(manager.base, 2);
            }
        }
        Log("references " + N(static_cast<int32_t>(manager.Word(4))));
    });
}

DIFF_TEST(cTSUIDialogManager_Init, 0x6ca3ac)
{
    ManagerStands stands;
    CompareManagers(ctx, "started", "notify the target of 0xc5", kNothing, [](OneManager &manager, Parts &parts) {
        parts.server.On<5, 2>([&manager](const uint32_t *a) {
            return Log("notify the target of " + X(a[1]) + " at " + X(a[0] - U(manager.base))), true;
        });
        Log("started " + N(CallSlot<bool>(manager.base, 3)));
    });
}
DIFF_TEST(cTSUIDialogManager_Shutdown, 0x6ca976)
{
    ManagerStands stands;
    CompareManagers(ctx, "shut down", "forget the target of 0xc5", kNothing, [](OneManager &manager, Parts &parts) {
        parts.server.On<6, 2>([&manager](const uint32_t *a) {
            return Log("forget the target of " + X(a[1]) + " at " + X(a[0] - U(manager.base))), true;
        });
        FillAll(manager, parts);
        gLogReleases = true;
        for (int time = 0; time < 2; ++time) {
            Log("shut down " + N(CallSlot<bool>(manager.base, 4)));
            manager.LogMembers();
        }
        gLogReleases = false;
    });
}

// ---- the messages ----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUIDialogManager_DoMessage, 0x6c97d7)
{
    ManagerStands stands;
    constexpr uint32_t kScript = 0x4321;
    CompareManagers(ctx, "no message", "taken 0", kNothing, [](OneManager &manager, Parts &parts) {
        Log("taken " + N(CallSlot<bool>(manager.base + kTargetFace, 3, static_cast<void *>(nullptr))));
        manager.Send(0x1234);
        parts.message.faces.clear();
        manager.Send(Manager::kMsgMakeABaby);
    });
    // The scripted progress dialog, from its start to its end; the messages without one do nothing.
    const auto progress = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        CompareManagers(ctx, "progress messages: " + what, expected, build, [](OneManager &manager, Parts &) {
            for (int time = 0; time < 2; ++time) {
                manager.Send(Manager::kMsgSetScriptedProgress, 0x11, 1);
                manager.Send(Manager::kMsgShowScriptedProgress, kScript, time * 0x100);
                manager.LogMembers();
                for (const uint32_t shown : {0u, 1u, 0x100u}) manager.Send(Manager::kMsgSetScriptedProgress, 0x12, shown);
                manager.Send(Manager::kMsgShowScriptedProgress, kScript + time, 1);
                manager.Send(Manager::kMsgHideScriptedProgress);
                manager.LogMembers();
            }
            manager.Send(Manager::kMsgHideScriptedProgress);
        });
    };
    progress("hidden", "progress1.SetChildProperty(0x12,1)", kNothing);
    progress("shown", "progress1.Show(1)", [](Parts &parts) { parts.progressStatus = cTSScriptedProgressDialog::kStatusShown; });
    progress("no script", "progress1.Load", [](Parts &parts) { parts.progressLoads = false; });

    const auto baby = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        CompareManagers(ctx, "make a baby: " + what, expected, build,
                [](OneManager &manager, Parts &) { manager.Send(Manager::kMsgMakeABaby, 0x55); });
    };
    baby("with a value", "baby.LoadWindow(0xed90bf19,0x55)", kNothing);
    baby("without", "baby.LoadWindow(0xed90bf19,0x1)", [](Parts &parts) { parts.message.hasData1 = false; });
    baby("no toolbar", "baby.ShowModal", [](Parts &parts) { parts.world.cells.Set(0x10cc28c, nullptr); });
    baby("no dialog", "com makes", [](Parts &parts) { parts.makesClasses = false; });

    const auto release = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        CompareManagers(ctx, "let go of the lot's: " + what, expected, build, [](OneManager &manager, Parts &) {
            manager.Send(Manager::kMsgReleaseLotInfo);
            manager.Dialog(13);
            manager.LogMembers();
            gLogReleases = true;
            manager.Send(Manager::kMsgReleaseLotInfo);
            gLogReleases = false;
            manager.LogMembers();
        });
    };
    release("whole", "lotWindow.SetWinProc(null)", kNothing);
    release("no window", "lotInfo1 goes", [](Parts &parts) { parts.lotInfoWindow = nullptr; });
    release("a window that takes no procedure", "lotInfo1 goes", [](Parts &parts) { parts.lotWindow.faces.erase(kIidWinGen); });
}

// ---- the dialogs shown at once ---------------------------------------------------------------------------------------

DIFF_TEST(cTSUIDialogManager_ShowGraphicsOptions, 0x6ca4c0)
{
    ManagerStands stands;
    CompareManagers(ctx, "graphics options", "graphicsOptions1.ShowModal", kNothing, [](OneManager &manager, Parts &) {
        for (int time = 0; time < 2; ++time) manager.Call<void>(4);
        manager.LogMembers();
    });
}
DIFF_TEST(cTSUIDialogManager_ShowBulldozeDialog, 0x6ca431)
{
    ManagerStands stands;
    CompareManagers(ctx, "bulldoze", "bulldoze1.Show(first)", kNothing, [](OneManager &manager, Parts &) {
        for (const char *name : {"first", "second"}) {
            const cRZString text(name);
            Log("closed with " + X(manager.Call(5, text.AsInterface())));
        }
        manager.LogMembers();
    });
}

DIFF_TEST(cTSUIDialogManager_ShowUITool, 0x6ca849)
{
    ManagerStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        CompareManagers(ctx, "UI tool: " + what, expected, build, [](OneManager &manager, Parts &) {
            for (int time = 0; time < 2; ++time) manager.Call<void>(6);
            manager.LogMembers();
        });
    };
    run("whole", "main.InsertChild(toolWindow)", kNothing);
    run("in a window already", "winMgr.SetFocus(toolWindow)", [](Parts &parts) { parts.toolWindow.parent = &parts.lotWindow; });
    run("no main window", "winMgr.SetFocus(toolWindow)", [](Parts &parts) { parts.world.mainWindow = nullptr; });
    run("no window manager", "toolWindow.BringToFront", [](Parts &parts) {
        parts.world.cells.Set(0x10cc2e4, nullptr);
        parts.world.services.erase({0xa417445e, 0x5a4});
    });
    run("no procedure", "com makes", [](Parts &parts) { parts.makesClasses = false; });
    run("no script", "LoadUIScript", [](Parts &parts) { parts.world.scriptsLoad = false; });
    run("a script that says it failed", "LoadUIScript", [](Parts &parts) { parts.world.scriptsReport = false; });
}

DIFF_TEST(cTSUIDialogManager_ShowIntroDialog, 0x6ca6f8)
{
    ManagerStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        for (const uint32_t force : {0u, 1u}) {
            CompareManagers(ctx, "intro: " + what + (force ? ", forced" : ""), force ? expected : "",
                    build, [force](OneManager &manager, Parts &) {
                        Log("answers " + N(static_cast<int32_t>(manager.Call(7, force))));
                        manager.LogMembers();
                    });
        }
    };
    run("closed", "answers 2", kNothing);
    for (uint32_t button = 0xa0; button <= 0xa4; ++button)
        run("button " + X(button), "intro1.ShowModal", [button](Parts &parts) {
            parts.introAnswers = {button};
            parts.tutorialResults = {5};
        });
    run("back and forth", "intro3.ShowModal", [](Parts &parts) {
        parts.introAnswers = {0xa1, 0xa3, 0xa2};
        parts.tutorialResults = {1, 1, 0};
    });
    // The answer stays as it is when a round changes nothing: once more, until the last one says otherwise.
    run("back, then closed", "intro3.ShowModal", [](Parts &parts) {
        parts.introAnswers = {0xa1, 0, 0xa2};
        parts.tutorialResults = {1, 2};
    });
    run("not wanted", "intro1.ShowModal", [](Parts &parts) { parts.settings.value = false; });
    run("no setting", "intro1.ShowModal", [](Parts &parts) { parts.settings.isSet = parts.settings.value = false; });
    run("no tutorials", "answers 2", [](Parts &parts) { parts.tutorialsObj = nullptr; });
    run("no UI services", "answers 2", [](Parts &parts) { parts.world.cells.Set(0x10cc2a0, nullptr); });
}

bool __cdecl TakesOk(const cIGZString *text) { return std::strcmp(text->ToChar(), "ok") == 0; }

DIFF_TEST(cTSUIDialogManager_AskForText, 0x6ca55d)
{
    ManagerStands stands;
    const auto run = [&](const std::string &what, const std::string &expected, const ManagerBuild &build) {
        for (const Manager::TextValidator validator : {Manager::TextValidator{&TakesOk}, Manager::TextValidator{}}) {
            CompareManagers(ctx, "ask for a text: " + what, expected, build, [validator](OneManager &manager, Parts &) {
                const cRZString title("title");
                cRZString text("before");
                manager.Call<void>(9, title.AsInterface(), text.AsInterface(), 0x21u, validator);
                Log("text " + std::string(text.ToChar()));
            });
        }
    };
    run("asked", "text typed", kNothing);
    run("no line of text", "text typed", [](Parts &parts) { parts.askWindow.children.clear(); });
    run("no dialog", "text before", [](Parts &parts) { parts.makesClasses = false; });
}
DIFF_TEST(cTSUIDialogManager_AskForName, 0x6ca546)
{
    ManagerStands stands;
    CompareManagers(ctx, "ask for a name", "edit.SetMaxText(18)", kNothing, [](OneManager &manager, Parts &) {
        const cRZString title("name it");
        cRZString text("before");
        manager.Call<void>(8, title.AsInterface(), text.AsInterface());
        Log("text " + std::string(text.ToChar()));
    });
}

// ---- the dialogs -----------------------------------------------------------------------------------------------------

DIFF_TEST(cTSUIDialogManager_CreateObjectDialog, 0x6c9e36)
{
    ManagerStands stands;
    for (const bool makes : {true, false}) {
        CompareManagers(ctx, "objects' dialogs", "com makes 0xcc16c63a as 0x4711", [makes](Parts &parts) { parts.makesClasses = makes; },
                [](OneManager &manager, Parts &) {
                    const auto ask = [&manager](uint32_t type) {
                        Obj *made = nullptr;
                        const bool found = manager.Call<bool>(10, type, 0x4711u, &made);
                        Log(X(type) + ": " + N(found) + " " + NameOf(U(made)));
                        if (made) CallSlot<uint32_t>(made, 2);
                    };
                    for (uint32_t type = 0; type < 0x60; ++type) ask(type);
                    for (const uint32_t type : {0x105u, 0x80000005u, 0xffffffffu}) ask(type);
                });
    }
}

// A dialog that is made once: the same at the second call, with its controls next to it.
void CheckKept(difftest::Context &ctx, unsigned slot, const std::string &expected)
{
    ManagerStands stands;
    CompareManagers(ctx, "slot " + N(static_cast<int32_t>(slot)), expected, kNothing, [slot](OneManager &manager, Parts &) {
        void *const first = manager.Dialog(slot);
        Log("there " + N(first != nullptr));
        manager.LogMembers();
        Log("the same " + N(manager.Dialog(slot) == first));
        manager.LogMembers();
    });
}
DIFF_TEST(cTSUIDialogManager_GetPlaceLotDialog, 0x6ca18e) { CheckKept(ctx, 11, "placeLot1.Load"); }
DIFF_TEST(cTSUIDialogManager_GetNameLotDialog, 0x6c9d3c) { CheckKept(ctx, 12, "nameLot1.Load"); }
DIFF_TEST(cTSUIDialogManager_GetLotInfoDialog, 0x6c9cbc) { CheckKept(ctx, 13, "lotInfo1.Load"); }
DIFF_TEST(cTSUIDialogManager_GetObjectDesignDialog, 0x6c9db9) { CheckKept(ctx, 14, "objectDesign1.Load"); }
DIFF_TEST(cTSUIDialogManager_GetProductSortDialog, 0x6ca20b) { CheckKept(ctx, 16, "productSort1.LoadWindow"); }
DIFF_TEST(cTSUIDialogManager_GetCollectionsSortDialog, 0x6c9b45) { CheckKept(ctx, 17, "collectionsSort1.LoadWindow"); }
DIFF_TEST(cTSUIDialogManager_GetSelectCollectionDialog, 0x6ca2e9) { CheckKept(ctx, 18, "selectCollection1.Load"); }

DIFF_TEST(cTSUIDialogManager_GetCollectionDialog, 0x6c9aad)
{
    ManagerStands stands;
    for (const uint32_t firstForLots : {0u, 1u}) {
        CompareManagers(ctx, "collection dialogs", "collection2 (", kNothing, [firstForLots](OneManager &manager, Parts &) {
            void *dialogs[2] = {};
            for (const uint32_t forLots : {firstForLots, 1 - firstForLots, firstForLots, 1 - firstForLots}) {
                void *const dialog = manager.Dialog(15, forLots);
                Log("new " + N(dialog != dialogs[forLots]) + ", the other's " + N(dialog == dialogs[1 - forLots]));
                dialogs[forLots] = dialog;
                manager.LogMembers();
            }
        });
    }
}

DIFF_TEST(cTSUIDialogManager_GetKissingPointsCodesDialog, 0x6c9c0b)
{
    using Codes = cTSKissingPointsCodesDialog;
    ManagerStands stands;
    CompareManagers(ctx, "codes", "a real one.LoadWindow", kNothing, [](OneManager &manager, Parts &) {
        auto *const face = static_cast<uint8_t *>(manager.Dialog(23));
        const uint8_t *const dialog = face - 0x14;
        Log("table " + N(manager.HasTable(dialog, 0, Codes::kOriginalVTable, Codes::OwnVTable())));
        Log("table " + N(manager.HasTable(dialog, 0x14, Codes::kOriginalFaceVTable, Codes::OwnFaceVTable())));
        Log("references " + N(static_cast<int32_t>(vtpair::WordAt(dialog, 4))) + ", list " + X(vtpair::WordAt(dialog, 0x18)));
        Log("the same " + N(manager.Dialog(23) == face));
        manager.LogMembers();
    });
}

DIFF_TEST(cTSUIDialogManager_CreateSendSimsToCollege, 0x6ca366)
{
    ManagerStands stands;
    CompareManagers(ctx, "send sims to college", "sendSims2 is made", kNothing, [](OneManager &manager, Parts &parts) {
        for (int time = 0; time < 2; ++time) {
            void *const face = manager.Dialog(22);
            Log("made " + parts.NameOfDialog(StandIn<SendSims>::Memory(face, true)));
            CallSlot<uint32_t>(face, 1);
            CallSlot<uint32_t>(face, 2);
        }
        manager.LogMembers();
    });
}

// The slots whose bodies are other classes' (0x6c9a3c, 0x6ca291, 0x6c9bcb): a new dialog of theirs each time.
DIFF_TEST(cTSUIDialogManager_OthersSlots, 0x6c9bcb)
{
    ManagerStands stands;
    CompareManagers(ctx, "others' dialogs", "slot 21 new 1", [](Parts &parts) { parts.world.scriptsLoad = false; },
            [](OneManager &manager, Parts &) {
                const auto check = [&](unsigned slot, void *first, void *second) {
                    Log("slot " + N(static_cast<int32_t>(slot)) + " new " + N(first && second && first != second));
                    for (void *const face : {first, second}) {
                        CallSlot<uint32_t>(face, 1);
                        CallSlot<uint32_t>(face, 2);
                    }
                };
                for (const uint32_t flags : {0u, 8u, 0x10u, 0x18u}) check(19, manager.Dialog(19, flags), manager.Dialog(19, flags));
                check(20, manager.Dialog(20), manager.Dialog(20));
                check(21, manager.Dialog(21), manager.Dialog(21));
                manager.LogMembers();
            });
}

DIFF_TEST(cTSUIDialogManager_OpenScriptedProgressDialog, 0x6c9722)
{
    ManagerStands stands;
    for (const uint32_t status : {0u, 1u, 2u}) {
        for (const bool loads : {true, false}) {
            CompareManagers(ctx, "scripted progress, status " + N(static_cast<int32_t>(status)), "progress1.Load(0x77)",
                    [&](Parts &parts) { parts.progressStatus = status, parts.progressLoads = loads; },
                    [](OneManager &manager, Parts &) {
                        for (const uint32_t script : {0x77u, 0x77u, 0x78u}) {
                            void *const dialog = manager.Dialog(24, script);
                            Log("there " + N(dialog != nullptr) + ", kept " + N(dialog == manager.Dialog(25)));
                            manager.LogMembers();
                        }
                    });
        }
    }
}

} // namespace
