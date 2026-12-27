// Differential tests for cTSWinProcNameObjectDialog (lane 261225o; src/ui/cTSWinProcNameObjectDialog.h): every slot of its
// own on the three faces, the constructor, the destructors, the factory and its four helpers. tests/ui_sim_dialog_fx.h
// says how a case runs.
//
// Stand-ins (both sides): functions that are ours and tested elsewhere, each answering from the scene: IsServo (0x54b290),
// IsFamiliar (0x54b3e0), IsServoNeighbor (0x54b250), IsFamiliarNeighbor (0x54b330), NeighborOfPersonData (0x549f80),
// IsValidNonEmptyName (0x7448c5); and NhoodStands.
//
// Narrowings (what the original does that is not compared):
//  - 0x6dad11 asks about all four names (0x6dad47 to 0x6dadb7), ours no further than the first that is not valid. Whether
//    a name is valid changes nothing.
//  - 0x6dad11: only the low byte of what it gives SetAcceptEnabled (0x6dad78 stores only that).
// Preconditions (the original reads through these unchecked, at the second address): the first Sim's person data, and an
// object table for one grown Sim (0x6db797, 0x6db9a8 and 0x6db8db); a UI bridge, and the object of the person it knows
// (0x6dafd5, 0x6db079 and 0x6db08e); the person data's definition (0x6db162, 0x6db21d); the person data of a neighbour
// (0x6db392, 0x6db482).

#include "ui_nhood_dialogs_fx.h"

#include "gz/cGZTimerService.h"
#include "gz/cIGZWinBtn.h"
#include "hook/hooks.h" // MemberAddress
#include "rz/cRZMessage2Standard.h"
#include "ui/MotiveSimKinds.h"
#include "ui/NeighborLookup.h"
#include "ui/cTSWinProcNameObjectDialog.h"
#include "ui/cTSWinProcPlaceLotDialog.h" // IsValidNonEmptyName

#include <random>

namespace name_object_test {

using namespace nhoodfx;
using Dialog = cTSWinProcNameObjectDialog;
using A = cTSWinProcNameObjectDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNameObjectDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNameObjectDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcNameObjectDialog+c", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x6db266, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x6dad11, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x6dacd8, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x6db797, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6dbde1, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnTick{0x6dbe24, 0, 24, Code(&A::OnTick)};
const Entry kOnButtonClick{0x6dbdb4, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindow{0x6daee4, 0, 26, Code(&A::LoadWindow)};
const Entry kAcceptNames{0x6dafd5, 0, 27, Code(&A::AcceptNames)};
const Entry kCancelNames{0x6dafae, 0, 28, Code(&A::CancelNames)};
const Entry kSetTarget{0x6db2cd, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6db392, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x6db594, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x6dacfa, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6db2c2, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6dae8a, 0xc, 11, Code(&A::GetName)};
const Entry kSuggestName{0x6db108, 0, -1, Code(&A::SuggestName)};
// Folded with other classes' bodies: through the vtable only.
const Entry kOnCommand{0x62d007, 0, 13, nullptr};
const Entry kSetAcceptEnabled{0x6dae25, 0, 29, nullptr};

constexpr uint32_t kSaveName = 0x6db162, kShowCurrentName = 0x6db2e1, kIsNameValid = 0x6db72e;
constexpr uint32_t kFirstPanel = 0xcdc2caa4, kLastPanel = 0xcdc2cab2, kMessageText = 0x8dc2d562;
constexpr uint32_t kAge = 0x3a, kFamily = 0x3d, kGender = 0x41;
constexpr uint32_t kPeople = Dialog::kMaxNames;

// fakes: cITSCatalogResource
struct TextsThing : Thing {
    std::string name, family = "a family name of more than sixteen";
    explicit TextsThing(const std::string &label) : Thing(label), name("Name of " + label)
    {
        Say(4, "Save", "px");
        On(5, 1, [this](void *, const uint32_t *a) { return Give(a[0], name); });
        On(7, 1, [this](void *, const uint32_t *a) { return Give(a[0], family); });
        Say(11, "SetName", "s");
    }
    static uint32_t Give(uint32_t to, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(to)->FromChar(text.c_str());
        return Al(true);
    }
};

// A Sim as the neighbour manager and the lot know it.
// fakes: cITSNeighbor, cITSObjectSelector, ifaces::cITSPerson, the object definition
struct SimThing : Thing {
    Thing data, onLot, definition, file;
    TextsThing texts;
    std::string shownName;
    bool hasTexts = true, isOnLot = false, isPet = false, isServo = false, isFamiliar = false, isKnown = true;
    uint32_t species = 1, guid;
    std::map<uint32_t, uint16_t> attributes;
    SimThing(const std::string &label, uint32_t id)
        : Thing(label), data(label + ".data"), onLot(label + ".onLot"), definition(label + ".definition"),
          file(label + ".file"), texts(label + ".texts"), shownName("Shown " + label), guid(id)
    {
        Answer(10, [this] { return U(data.get()); });
        Do(16, 1, [this](const uint32_t *a) { return 0xabcd0000u | attributes[a[0]]; });
        Answer(19, [this] { return species; });
        Answer(23, [this] { return Al(isPet); });
        data.Say(3, "Save");
        data.Answer(4, [this] { return U(definition.get()); });
        data.Say(9, "SetNameText", "z");
        data.On(24, 1, [this](void *, const uint32_t *a) { return TextsThing::Give(a[0], shownName); });
        data.Answer(28, [this] { return guid; });
        data.Answer(54, [this] { return hasTexts ? U(texts.get()) : 0u; });
        data.Answer(67, [this] { return U(file.get()); });
        definition.Do(3, 1, [](const uint32_t *a) { return 0x5500 + a[0]; });
        onLot.Do(10, 2, [this](const uint32_t *a) {
            if (a[1] != 1) Log("GetPersonData flag " + Hex(a[1]));
            return 0xabcd0000u | attributes[a[0]];
        });
        onLot.Answer(46, [this] { return Al(isPet); });
    }
};

// fakes: cIGZWinTextEdit
struct EditThing : Thing {
    WindowThing window;
    EditThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(5, [this] { return U(window.get()); });
        Say(81, "SetSelection", "dd");
        Say(82, "SetFlagBits", "x");
    }
};

struct DialogScene : NhoodScene {
    Dialog *d = nullptr;
    // fakes: ifaces::cITSNeighborManager, GscObjectTable, the UI bridge, ifaces::cITSPerson, ifaces::cTSObject,
    // cIGZTimerService, cIGZCmdLine, cITSObjectHandle, cTSObject
    Thing neighbors{"neighbors"}, objects{"objects"}, bridge{"bridge"}, selected{"selected"}, selectedObject{"selectedObject"},
        timer{"timer"}, commandLine{"commandLine"}, handle{"handle"}, target{"target"};
    bool hasNeighbors = true, hasSelected = true, cheats = false, timeoutSwitch = false;
    uint32_t now = 5000;
    SimThing *sims[kPeople] = {};
    int16_t arguments[kPeople] = {};
    EditThing *edits[kPeople] = {};

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : NhoodScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&neighbors, &objects, &bridge, &selected, &selectedObject, &timer, &commandLine, &handle, &target})
            Know(*t);
        for (uint32_t i = 0; i < kPeople; ++i) AddSim(i);
        SetServices();
        Build(Dialog::kSize, 0x6dab42, cTSWinProcNameObjectDialog_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
    }
    void AddSim(uint32_t i)
    {
        SimThing &sim = *(sims[i] = &New<SimThing>("sim" + N(int32_t(i)), 0x700 + i));
        for (Thing *t : {&sim.data, &sim.onLot, &sim.definition, &sim.file, static_cast<Thing *>(&sim.texts)}) Know(*t);
        sim.attributes = {{kAge, uint16_t(0x13)}, {kFamily, uint16_t(5)}, {kGender, uint16_t(i & 1)}};
        arguments[i] = static_cast<int16_t>(i == 3 ? -7 : 11 + i);
    }
    void SetServices()
    {
        services[{cGZTimerService::kServiceId, cIGZTimerService::kIid}] = &timer;
        timer.Answer(3, [this] { return now; });
        framework.Answer(21, [this] { return U(commandLine.get()); });
        commandLine.Do(9, 1, [this](const uint32_t *a) {
            Log(std::string("commandLine.IsSwitchPresent(") + Text(a[0]) + ")");
            return Al(timeoutSwitch);
        });
        globals.Answer(10, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        globals.Answer(15, [this] { return U(bridge.get()); });
        globals.Answer(26, [this] { return U(objects.get()); });
        globals.Answer(31, [this] { return Al(cheats); });
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            Log("neighbors.GetNeighbor(" + N(int32_t(a[0])) + "," + Hex(a[1] & 0xff) + ")");
            for (uint32_t i = 0; i < kPeople; ++i)
                if (int32_t(a[0]) == arguments[i]) return sims[i]->isKnown ? U(sims[i]->get()) : 0u;
            return 0u;
        });
        objects.Do(43, 1, [this](const uint32_t *a) {
            for (SimThing *sim : sims)
                if (sim->guid == a[0]) return sim->isOnLot ? U(sim->onLot.get()) : 0u;
            Log("objects.FindObjectByHandle(" + Hex(a[0]) + ")");
            return 0u;
        });
        bridge.Answer(9, [this] { return hasSelected ? U(selected.get()) : 0u; });
        selected.Answer(8, [this] { return U(selectedObject.get()); });
        selected.Answer(57, [] { return 0x5555fffdu; }); // -3
        selectedObject.Answer(47, [] { return 0x55558001u; });
        messages.Do(3, 1, [](const uint32_t *a) {
            const auto *message = reinterpret_cast<const cRZMessage2Standard *>(a[0]);
            Log("messages.MessageSend(" + Hex(message->mType) + "," + Hex(message->mData[0]) + "," + Hex(message->mData[1]) +
                "," + Hex(message->mData[2]) + "," + Hex(message->mData[3]) + ")");
            return 1u;
        });
        handle.Answer(12, [] { return 0x5555fffeu; }); // -2
        target.Do(19, 1, [this](const uint32_t *a) { return 0x77770000u | uint16_t(arguments[a[0]]); });
        target.PutPastTheEnd(262, reinterpret_cast<void *>(&ExpandStringTokens));
    }
    static void __fastcall ExpandStringTokens(void *self, void *, cIGZString *text, uint32_t objectId, void *frame,
                                              void *pair, void *person)
    {
        Log(Tag(self) + ".ExpandStringTokens('" + text->ToChar() + "'," + Hex(objectId & 0xffff) + "," + Tag(frame) + "," +
            Tag(pair) + "," + Tag(person) + ")");
        text->FromChar("the suggested name, expanded");
    }

    // ---- common set-ups

    void TakeWindow() { d->mWindow = window.As<ifaces::cIGZWin>(); }
    void TakePersons(uint32_t count)
    {
        for (uint32_t i = 0; i < count; ++i) d->mPersons[i] = sims[i]->data.As<cITSObjectSelector>();
    }
    void TakeTexts()
    {
        difftest::AllocationCounter counter;
        d->mFamilyName.FromChar("Family name");
        d->mSuggestedName.FromChar("a suggested name of some length");
        blocks += long(counter.Blocks());
    }
    EditThing &NewEdit(uint32_t i, const char *text)
    {
        EditThing &edit = *(edits[i] = &New<EditThing>("edit" + N(int32_t(i)), i + 1));
        Know(edit.window);
        edit.window.caption.FromChar(text);
        return edit;
    }
    void TakeEdits(uint32_t count)
    {
        const char *const texts[] = {" \t First ", "Second", "\n", "a fourth name that is long  "};
        for (uint32_t i = 0; i < count; ++i) d->mEdits[i] = NewEdit(i, texts[i]).As<cIGZWinTextEdit>();
    }
    void TakeButtons()
    {
        d->mAcceptButton = NewButton("accept", Dialog::kButtonAccept).As<cIGZWinBtn>();
        d->mCancelButton = NewButton("cancel", Dialog::kButtonCancel).As<cIGZWinBtn>();
    }
    void TakeAll(uint32_t count = kPeople)
    {
        TakeWindow();
        TakePersons(count);
        TakeTexts();
        TakeEdits(count);
        TakeButtons();
    }
    // The script's window: every panel there may be with everything in it, so the dialog's choice shows in what it finds.
    void AddPanels()
    {
        ButtonThing &accept = NewButton("accept", Dialog::kButtonAccept);
        ButtonThing &cancel = NewButton("cancel", Dialog::kButtonCancel);
        for (uint32_t i = 0; i < kPeople; ++i) NewEdit(i, "script text");
        WindowThing &text = New<WindowThing>("message", kMessageText);
        text.caption.FromChar("What is the name of the new %s?");
        for (uint32_t id = kFirstPanel; id <= kLastPanel; ++id) {
            WindowThing &made = NewWindow("panel" + Hex(id), id, window);
            window.directParts.erase({id, ::cIGZWin::kIid}); // the dialog looks further down
            made.area = {5, 6, int32_t(105 + (id & 0xff)), 77};
            made.parts[{Dialog::kButtonAccept, cIGZWinBtn::kIID}] = &accept;
            made.parts[{Dialog::kButtonCancel, cIGZWinBtn::kIID}] = &cancel;
            for (uint32_t i = 0; i < kPeople; ++i) made.parts[{i + 1, cIGZWinTextEdit::kIID}] = edits[i];
            made.parts[{kMessageText, ::cIGZWin::kIid}] = &text;
        }
    }
    void ForEachPanel(const std::function<void(WindowThing &)> &change)
    {
        for (const auto &child : window.children) change(*child.second);
    }

    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        std::string line = at + "window " + Tag(d->mWindow.Get()) + " panel " + Tag(d->mPanel.Get()) + " buttons " +
                           Tag(d->mAcceptButton.Get()) + " " + Tag(d->mCancelButton.Get()) + " Sims";
        for (uint32_t i = 0; i < kPeople; ++i)
            line += " " + Tag(d->mPersons[i]) + "/" + Tag(d->mEdits[i].Get()) + "/" + N(d->mIsFemale[i]);
        Log(line);
        Log(at + "busy " + N(d->mBusy) + " grown " + N(d->mIsOneGrownSim) + " family '" + d->mFamilyName.ToChar() +
            "' suggested '" + d->mSuggestedName.ToChar() + "' after " + N(int32_t(d->mAutoAcceptAfter)) + " shown " +
            N(int32_t(d->mShownAt)) + " state " + N(int32_t(d->mState)) + " target " + Tag(d->mTarget) + " word " +
            Hex(d->mUnidentified98));
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

SimThing *SimOf(const void *thing)
{
    for (SimThing *sim : static_cast<DialogScene &>(*gScene).sims)
        if (thing == sim->get() || thing == sim->onLot.get()) return sim;
    return nullptr;
}
bool __cdecl StandIsServo(cITSPerson *person) { return SimOf(person)->isServo; }
bool __cdecl StandIsFamiliar(cITSPerson *person) { return SimOf(person)->isFamiliar; }
bool __cdecl StandIsServoNeighbor(cITSNeighbor *neighbor) { return neighbor != nullptr && SimOf(neighbor)->isServo; }
bool __cdecl StandIsFamiliarNeighbor(cITSNeighbor *neighbor) { return neighbor != nullptr && SimOf(neighbor)->isFamiliar; }
cITSNeighbor *__cdecl StandNeighborOfPersonData(uint32_t id)
{
    for (SimThing *sim : static_cast<DialogScene &>(*gScene).sims)
        if (sim->guid == id) return sim->isKnown ? sim->As<cITSNeighbor>() : nullptr;
    return nullptr;
}
bool __cdecl StandIsValidName(const cIGZString *name)
{
    difftest::NotCounted notCounted;
    const std::string text = name->ToChar();
    return !text.empty() && text.front() != ' ' && text.back() != ' ' && text.find('!') == std::string::npos;
}

struct NameStands : NhoodStands {
    shape::StandIn servo{0x54b290, &IsServo, &StandIsServo};
    shape::StandIn familiar{0x54b3e0, &IsFamiliar, &StandIsFamiliar};
    shape::StandIn servoNeighbor{0x54b250, &IsServoNeighbor, &StandIsServoNeighbor};
    shape::StandIn familiarNeighbor{0x54b330, &IsFamiliarNeighbor, &StandIsFamiliarNeighbor};
    shape::StandIn neighborOf{0x549f80, &NeighborOfPersonData, &StandNeighborOfPersonData};
    shape::StandIn validName{0x7448c5, &IsValidNonEmptyName, &StandIsValidName};
};

// ---- Lifetime and the object dialog face ----------------------------------------------------------------------------

DIFF_TEST(NameObject_Lifetime, 0x6dab42)
{
    NameStands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x6dabec, cTSWinProcNameObjectDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) {
                                        s.TakeAll();
                                        s.d->mPanel = s.oldParent.As<ifaces::cIGZWin>();
                                    });
}

DIFF_TEST(NameObject_Create, 0x6dae44)
{
    NameStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        DialogScene s(ctx, side, false);
        cITSWinProcNameObjectDialog *face =
            side == 0 ? ctx.Original<cITSWinProcNameObjectDialog *(__cdecl *)()>(0x6dae44)() : Dialog::Create();
        void *made = reinterpret_cast<uint8_t *>(face) - 8;
        Log(N(int32_t(_msize(made))) + " bytes, refs " + N(int32_t(vtpair::WordAt(made, 4))) + " table " +
            N(vtpair::IsTableOf(vtpair::WordAt(made, 8), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                Dialog::kOriginalFaceVTable)));
        cITSObjectDialog *objectFace = face->AsObjectDialog();
        Log("object face +" + N(int32_t(U(objectFace) - U(made))));
        Log("face count " + N(int32_t(face->AddRef())));
        Log("object face count " + N(int32_t(objectFace->AddRef())));
        Log("face count " + N(int32_t(face->Release())));
        objectFace->Release(); // the last: the object goes
        s.Finish(kDeletingDestructor);
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "create", logs[0], logs[1]);
}

DIFF_TEST(NameObject_QueryInterface, 0x6db266)
{
    NameStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSWinProcNameObjectDialog::kIID, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            for (const int face : {8, 0xc}) {
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("face count " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
        });
    }
}

DIFF_TEST(NameObject_ObjectDialogFace, 0x6db2cd)
{
    NameStands stands;
    const auto face = [](DialogScene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
            Tag(cc_test::CallSlot<void *>(s.Face(0xc), 12)));
    };
    for (const bool open : {false, true}) {
        Both<DialogScene>(ctx, open ? "with a window" : "without one", [&](DialogScene &s) {
            if (open) s.TakeWindow();
            cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
            cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
            Log("object face " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)));
            s.d->mState = 3;
            s.CallVoid("SetTarget", kSetTarget, s.target.get());
            face(s);
            s.CallVoid("Accept", kAccept);
            face(s);
            s.d->mState = 1;
            s.CallVoid("MarkClosed", kMarkClosed);
            face(s);
            s.CallBool("cancel", kCancelNames);
            face(s);
        });
    }
}

DIFF_TEST(NameObject_GetName, 0x6dae8a)
{
    NameStands stands;
    SameName<DialogScene>(ctx, kGetName, 0x10dd8c4, 0x10dd8e4);
}

DIFF_TEST(NameObject_Bind, 0x6db392)
{
    NameStands stands;
    const auto bind = [&](const std::string &what, std::function<void(DialogScene &)> prepare, bool hasObject = true) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.d->mTarget = s.target.As<cTSObject>();
            s.d->mState = 3;
            prepare(s);
            s.CallVoid("Bind", kBind, hasObject ? s.handle.get() : nullptr, static_cast<void *>(nullptr));
        });
    };
    bind("no target", [](DialogScene &s) { s.d->mTarget = nullptr; });
    bind("no object", [](DialogScene &) {}, false);
    bind("no globals", [](DialogScene &s) { s.cells.Set(kCellGlobals, nullptr); });
    bind("no neighbours", [](DialogScene &s) { s.hasNeighbors = false; });
    uint32_t grown = 0, litters = 0, gaps = 0;
    for (const uint32_t seed : fuzz::Seeds(120)) {
        std::mt19937 rng(seed);
        const uint32_t given = seed % 16, known = rng() | rng(), genders = rng(), bits = rng();
        const uint16_t ages[] = {0, 1, 2, 0x13, 0x7fff, 0xffff};
        const uint16_t age = ages[rng() % 6];
        grown += given == 1 && (known & 1) != 0 && age >= 2 && age != 0xffff;
        litters += (given & known & 3) == 3;
        gaps += (given & 3) == 2;
        bind("seed " + N(int32_t(seed)), [&](DialogScene &s) {
            for (uint32_t i = 0; i < kPeople; ++i) {
                if ((given >> i & 1) == 0) s.arguments[i] = 0;
                s.sims[i]->isKnown = (known >> i & 1) != 0;
                s.sims[i]->attributes[kGender] = uint16_t(genders >> (i * 2) & 3);
                s.sims[i]->attributes[kAge] = age;
            }
            s.sims[0]->hasTexts = (bits & 7) != 0;
            s.d->mIsOneGrownSim = (bits & 8) != 0;
        });
    }
    fuzz::RequireOccurred(ctx, "one grown Sim", grown);
    fuzz::RequireOccurred(ctx, "more than one", litters);
    fuzz::RequireOccurred(ctx, "no first Sim but a second", gaps);
}

// ---- Showing the dialog ---------------------------------------------------------------------------------------------

DIFF_TEST(NameObject_LoadWindow, 0x6daee4)
{
    NameStands stands;
    const auto load = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddPanels();
            s.TakePersons(1);
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
        });
    };
    load("loaded", [](DialogScene &) {});
    load("in another window", [](DialogScene &s) { s.window.parent = &s.oldParent; });
    load("already there", [](DialogScene &s) { s.TakeWindow(); });
    load("no script", [](DialogScene &s) { s.scriptLoads = false; });
    load("no set", [](DialogScene &s) { s.scriptHasSet = false; });
    load("no window", [](DialogScene &s) { s.scriptHasWindow = false; });
    load("no host", [](DialogScene &s) { s.window.faces.clear(); });
    load("refused", [](DialogScene &s) { s.hostAnswer = false; });
}

DIFF_TEST(NameObject_Show, 0x6db594)
{
    NameStands stands;
    const auto show = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddPanels();
            s.TakePersons(1);
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", [](DialogScene &) {});
    show("no main window", [](DialogScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](DialogScene &s) { s.cells.Set(kCellToolbar, nullptr); });
    show("no timer", [](DialogScene &s) { s.services.erase({cGZTimerService::kServiceId, cIGZTimerService::kIid}); });
    show("no window manager", [](DialogScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    show("no script", [](DialogScene &s) { s.scriptHasSet = false; });
    show("no panel", [](DialogScene &s) { s.window.parts.clear(); });
    show("busy", [](DialogScene &s) { s.d->mBusy = true; });
    show("odd sizes", [](DialogScene &s) { s.mainWindow.area = {0, 0, 100, 151}; });
    // The player accepts, or cancels, while it runs.
    for (const uint32_t button : {Dialog::kButtonAccept, Dialog::kButtonCancel}) {
        show(button == Dialog::kButtonAccept ? "accepted" : "cancelled", [button](DialogScene &s) {
            s.whileModal = [&s, button] {
                WindowMessage click = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, button);
                s.CallVirtual("click", kOnCommand, s.window.get(), &click);
            };
        });
    }
}

// Which panel is shown, and what is put in it.
DIFF_TEST(NameObject_FillWindow, 0x6db797)
{
    NameStands stands;
    const auto fill = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddPanels();
            s.TakePersons(1);
            s.TakeTexts();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("fill", kOnGenMessage5, s.window.get(), &message);
            s.Dump("filled");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    uint32_t suggested = 0, onLot = 0, puppies = 0, kittens = 0;
    for (const uint32_t seed : fuzz::Seeds(300)) {
        std::mt19937 rng(seed);
        const uint32_t kind = seed % 5, count = 1 + rng() % 4, bits = rng(), genders = rng();
        const uint32_t speciesMasks[] = {1, 2, 4, 6, 8, 0xa, 0, 0x10};
        const uint32_t species = speciesMasks[rng() % 8];
        const uint16_t families[] = {0, 5, 0x7cff, 0x7d00, 0x7fff, 0x8000, 0xffff};
        const uint16_t family = families[rng() % 7];
        const bool isGrown = (bits & 3) != 0, isOnLot = (bits & 4) != 0;
        suggested += isGrown && isOnLot && kind == 1 && int16_t(family) >= 0x7d00;
        onLot += isGrown && isOnLot;
        puppies += !isGrown && kind == 2 && (species & 6) != 0 && (bits & 0x70) != 0;
        kittens += !isGrown && kind == 2 && (species & 0xe) == 8 && (bits & 0x70) != 0;
        fill("seed " + N(int32_t(seed)), [&](DialogScene &s) {
            s.TakePersons(count);
            if ((bits & 0x700) == 0 && count > 2) s.d->mPersons[1] = nullptr; // one that was not found
            s.d->mIsOneGrownSim = isGrown;
            SimThing &first = *s.sims[0];
            first.isServo = kind == 0;
            first.isFamiliar = kind == 1;
            first.isPet = kind == 2;
            first.isOnLot = isOnLot;
            first.isKnown = (bits & 0x70) != 0;
            first.species = species;
            first.attributes[kFamily] = family;
            for (uint32_t i = 0; i < kPeople; ++i) {
                s.d->mIsFemale[i] = (genders >> i & 1) != 0;
                s.sims[i]->hasTexts = (genders >> (i * 3 + 8) & 7) != 0;
            }
        });
    }
    fuzz::RequireOccurred(ctx, "a suggested name", suggested);
    fuzz::RequireOccurred(ctx, "a Sim on the lot", onLot);
    fuzz::RequireOccurred(ctx, "puppies", puppies);
    fuzz::RequireOccurred(ctx, "kittens", kittens);
    for (const bool isGrown : {true, false}) {
        const std::string kind = isGrown ? "grown " : "newborn ";
        const auto with = [&](const char *what, std::function<void(DialogScene &)> prepare) {
            fill(kind + what, [&](DialogScene &s) {
                s.d->mIsOneGrownSim = isGrown;
                prepare(s);
            });
        };
        with("without a panel", [](DialogScene &s) { s.window.parts.clear(); });
        with("with bare panels", [](DialogScene &s) { s.ForEachPanel([](WindowThing &panel) { panel.parts.clear(); }); });
        with("without a message", [](DialogScene &s) {
            s.ForEachPanel([](WindowThing &panel) { panel.parts.erase({kMessageText, ::cIGZWin::kIid}); });
        });
        with("filled before", [](DialogScene &s) {
            s.d->mPanel = s.oldParent.As<ifaces::cIGZWin>();
            s.d->mWindow = s.oldParent.As<ifaces::cIGZWin>();
            s.TakeButtons();
            s.TakeEdits(kPeople);
        });
    }
    Both<DialogScene>(ctx, "no window", [&](DialogScene &s) {
        s.TakeWindow();
        WindowMessage message = Message(5);
        s.CallBool("fill", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
}

// ---- Messages -------------------------------------------------------------------------------------------------------

DIFF_TEST(NameObject_EditMessages, 0x6dad11)
{
    NameStands stands;
    const WindowMessage messages[] = {
        Message(WindowMessage::kFocusGained),     Message(Dialog::kMessageEditKey, 0, 0xd),
        Message(Dialog::kMessageEditKey, 0, 0xa), Message(Dialog::kMessageEditChanged),
        Message(Dialog::kMessageEditChanged + 1), Message(5),
        Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kButtonCancel),
    };
    int index = 0;
    for (const WindowMessage &message : messages) {
        ++index;
        // The name that is not valid: none, one of the four, or all; and no edits at all.
        for (int invalid = -1; invalid <= 5; ++invalid) {
            Both<DialogScene>(ctx, "message " + N(index) + " invalid " + N(invalid), [&](DialogScene &s) {
                if (invalid == 5) {
                    s.TakeWindow();
                    s.TakePersons(1);
                } else {
                    s.TakeAll();
                    for (int i = 0; i < 4; ++i)
                        s.edits[i]->window.caption.FromChar(i == invalid || invalid == 4 ? " ! " : " fine ");
                }
                WindowMessage copy = message;
                s.CallBool("message", kDoWinProcMessage, s.window.get(), &copy);
            });
        }
    }
}

DIFF_TEST(NameObject_Buttons, 0x6dbdb4)
{
    NameStands stands;
    for (const uint32_t button : {Dialog::kButtonAccept, Dialog::kButtonCancel, 0x9fffu, 0xa002u, 0u}) {
        for (const bool hasWindow : {true, false}) {
            Both<DialogScene>(ctx, "button " + Hex(button) + " window " + N(hasWindow), [&](DialogScene &s) {
                s.TakeAll();
                WindowMessage click = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, button);
                void *window = hasWindow ? s.window.get() : nullptr;
                s.CallBool("click", kOnButtonClick, window, &click);
                s.CallVirtual("as a command", kOnCommand, window, &click);
                ++click.param1;
                s.CallVirtual("another command", kOnCommand, window, &click);
            });
        }
    }
    for (const bool hasButton : {true, false}) {
        for (const uint32_t enabled : {0u, 1u}) {
            Both<DialogScene>(ctx, "enabled " + N(int32_t(enabled)) + " button " + N(hasButton), [&](DialogScene &s) {
                if (hasButton) s.TakeButtons();
                cc_test::CallSlot<void>(s.object, kSetAcceptEnabled.slot, enabled);
            });
        }
    }
}

// The names are saved and the interface is told of the selected Sim; without a window nothing happens.
DIFF_TEST(NameObject_AcceptNames, 0x6dafd5)
{
    NameStands stands;
    for (uint32_t count = 0; count <= kPeople; ++count) {
        for (int missing = 0; missing < 5; ++missing) {
            Both<DialogScene>(ctx, N(int32_t(count)) + " without " + N(missing), [&](DialogScene &s) {
                s.TakeAll(count);
                if (missing == 1) s.d->mWindow = nullptr;
                if (missing == 2) s.hasSelected = false;
                if (missing == 3) s.sims[1]->hasTexts = false;
                if (missing == 4 && count > 0) s.d->mEdits[count - 1] = nullptr;
                s.CallBool("accept", kAcceptNames);
                s.CallBool("cancel", kCancelNames);
            });
        }
    }
}

DIFF_TEST(NameObject_OnTick, 0x6dbe24)
{
    NameStands stands;
    uint32_t accepted = 0;
    for (const uint32_t seed : fuzz::Seeds(120)) {
        std::mt19937 rng(seed);
        const uint32_t without = seed % 6, after = rng() % 3 == 0 ? 0 : 30000, shown = 1 + rng() % 5000;
        const uint32_t past = after + rng() % 3 - 1; // one before the end, at it, one after
        accepted += without >= 4 && past == after + 1;
        Both<DialogScene>(ctx, "seed " + N(int32_t(seed)), [&](DialogScene &s) {
            s.TakeAll(1);
            s.cheats = without != 0;
            s.timeoutSwitch = without != 1;
            s.d->mShownAt = without == 2 ? 0 : shown;
            s.d->mAutoAcceptAfter = after;
            s.now = shown + past;
            if (without == 3) s.services.erase({cGZTimerService::kServiceId, cIGZTimerService::kIid});
            if (without == 5) s.d->mWindow = nullptr;
            s.CallBool("tick", kOnTick, s.window.get());
        });
    }
    fuzz::RequireOccurred(ctx, "a dialog left alone too long", accepted);
}

// ---- The helpers ----------------------------------------------------------------------------------------------------

// Calls one of the three that do not use the dialog.
template <class R, class... Params, class... Args>
R CallHelper(DialogScene &s, uint32_t rva, R(__stdcall *ours)(Params...), Args... args)
{
    const auto fn = s.side == 0 ? s.ctx.Original<R(__stdcall *)(Params...)>(rva) : ours;
    difftest::AllocationCounter counter;
    if constexpr (std::is_void_v<R>) {
        fn(args...);
        s.blocks += long(counter.Blocks());
    } else {
        const R result = fn(args...);
        s.blocks += long(counter.Blocks());
        return result;
    }
}

DIFF_TEST(NameObject_SuggestName, 0x6db108)
{
    NameStands stands;
    for (const bool hasEdit : {true, false}) {
        Both<DialogScene>(ctx, "edit " + N(hasEdit), [&](DialogScene &s) {
            s.TakeAll(1);
            s.CallVoid("suggest", kSuggestName, hasEdit ? s.edits[0]->get() : nullptr);
        });
    }
}

DIFF_TEST(NameObject_ShowCurrentName, 0x6db2e1)
{
    NameStands stands;
    for (int missing = 0; missing < 4; ++missing) {
        Both<DialogScene>(ctx, "without " + N(missing), [&](DialogScene &s) {
            s.TakeAll(1);
            s.sims[0]->hasTexts = missing != 3;
            CallHelper(s, kShowCurrentName, &Dialog::ShowCurrentName,
                       missing == 1 ? nullptr : s.edits[0]->As<cIGZWinTextEdit>(),
                       missing == 2 ? nullptr : s.sims[0]->data.As<cITSObjectSelector>());
        });
    }
}

DIFF_TEST(NameObject_SaveName, 0x6db162)
{
    NameStands stands;
    for (int missing = 0; missing < 4; ++missing) {
        for (const char *text : {"", "  ", " Bob ", "a name that is longer than the string\t"}) {
            Both<DialogScene>(ctx, "'" + std::string(text) + "' without " + N(missing), [&](DialogScene &s) {
                s.TakeAll(1);
                s.edits[0]->window.caption.FromChar(text);
                s.sims[0]->hasTexts = missing != 3;
                CallHelper(s, kSaveName, &Dialog::SaveName, missing == 1 ? nullptr : s.edits[0]->As<cIGZWinTextEdit>(),
                           missing == 2 ? nullptr : s.sims[0]->data.As<cITSObjectSelector>());
            });
        }
    }
}

DIFF_TEST(NameObject_IsNameValid, 0x6db72e)
{
    NameStands stands;
    for (const char *text : {"", "  ", " Bob ", "no!", "a name that is longer than the string\t"}) {
        for (const bool hasEdit : {true, false}) {
            Both<DialogScene>(ctx, "'" + std::string(text) + "' edit " + N(hasEdit), [&](DialogScene &s) {
                s.TakeAll(1);
                s.edits[0]->window.caption.FromChar(text);
                Log("valid " + N(CallHelper(s, kIsNameValid, &Dialog::IsNameValid,
                                            hasEdit ? s.edits[0]->As<cIGZWinTextEdit>() : nullptr)));
            });
        }
    }
}

} // namespace name_object_test
