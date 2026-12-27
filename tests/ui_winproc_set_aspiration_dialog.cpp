// Differential tests for cTSWinProcSetAspirationDialog and its attraction boxes, cTSWinProcTurnOnOffThumbnail (lane
// 261222zzj; src/ui/cTSWinProcSetAspirationDialog.h): every slot of their own on every face, the constructors, the
// destructors, the factory and the free function 0x549eb0. tests/ui_sim_dialog_fx.h says how a case runs.
//
// Stand-ins (both sides): functions of other classes that are ours and tested elsewhere (AspirationStands), and the
// constructors of cTSWinProcWantsCatalog (0x7c0358; tests/ui_winproc_wants_catalog.cpp) and
// cTSWinProcSelectTurnOnOffDialog (0x75d3c7; tests/ui_winproc_select_turn_on_off_dialog.cpp): each gives a fake.
//
// Narrowings (what the original does that is not compared):
//  - Getters are not logged. The original asks GetMainWindow three times in Show (0x6dd194, at 0x6dd1eb, 0x6dd1f8 and
//    0x6dd205; ours once), GetRight of the panel in ShowAspiration (0x6dca54, at 0x6dceef) and uses it for nothing
//    (ours does not ask), and the neighbour's person data three times in OnGenMessage5 (0x6dd364, at 0x6dd6e1,
//    0x6dd6fa and 0x6dd80f). They are pure.
//  - AddRef and Release are compared as net counts (in order only by the lifetime tests): the original brackets what
//    it borrows in a pair that cancels out, as the message in AcceptChoices (0x6dc90b, 0x6dc998).
//  - The portrait gets SetUseSmallIcon(false) twice in 0x6dd364 (0x6dd7fa, 0x6dd803), ours once: a plain store of the
//    same value.
//  - The members a constructor leaves as the block had them, which ours sets to 0: mLastTick (+0x40) and
//    mSecondaryAspiration (+0x54) of the dialog (0x6dbf24), mIconId (+0x08) and mButtonId (+0x0c) of a box (0x6dc015).
//    The fixture clears them on the original's side. Only mSecondaryAspiration is read before it is written: 0x6dd364
//    does, with a neighbour whose person is not on the lot (ORIGINAL-BUG in the source). mLastTick is read by the first
//    OnTick (0x6ddda9), whose step is then as long as the block's old word says; mPanelLeft is at its target by then
//    unless an aspiration was chosen, so only how fast the panel first slides depends on it. SetAspiration_Lifetime
//    checks that ours are 0.
// Preconditions (the original reads through these unchecked, at the second address): the neighbour's person data for
// the name and the portrait (0x6dd364, 0x6dd6ed); the picture the script gives the icon (0x6dda14, 0x6ddb21); mWants
// when there is a panel in 0x6dd364 (0x6dd938; it was just made); all three boxes, and a neighbour, in PickAttraction
// (0x6dc5d4, 0x6dc6aa); a neighbour when the unattended time is over in OnTick (0x6ddda9, 0x6de018); an object table
// with an attraction manager and a neighbour in LoadAttractions (0x6dc311, 0x6dc361) and PickAttraction (0x6dc5d4,
// 0x6dc628), and with a neighbour in 0x6dd364 (checked at 0x6dd51a, but the game always has one, and LoadAttractions
// has just read through it); the parent of the panel in 0x6dca54 (0x6dcf00) and 0x6ddda9 (0x6dde0f); the dialog's
// window in 0x6ddda9 (0x6ddf15); a UI bridge in 0x6dc735 (0x6dc932); the parameters in Bind (0x6dcf7e, 0x6dcff8). Bool
// arguments are 0 or 1.
// DEVIATION: in 0x6dd364 without an object table the original keeps the aspiration it has, ours asks the neighbour; the
// members of the constructors above start at 0.

#include "ui_sim_dialog_fx.h"

#include "gz/cGZTimerService.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesE.h"
#include "rz/GameAllocator.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cTSAttractionManager.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinProcSelectTurnOnOffDialog.h"
#include "ui/cTSWinProcSetAspirationDialog.h"
#include "ui/cTSWinProcThumbnail.h"
#include "ui/cTSWinProcWantsCatalog.h"

#include <list>

namespace aspiration_test {

using namespace simdlg;
using Dialog = cTSWinProcSetAspirationDialog;
using Box = cTSWinProcTurnOnOffThumbnail;
using A = cTSWinProcSetAspirationDialogAdapters;
using BoxA = cTSWinProcTurnOnOffThumbnailAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSetAspirationDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSetAspirationDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcSetAspirationDialog+c", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
    {"cTSWinProcTurnOnOffThumbnail+0", Box::kOriginalVTable, &Box::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x6dc9ca, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x6dc219, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x6dd364, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6ddd14, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x6ddc90, 0, 13, Code(&A::OnCommand)};
const Entry kOnTick{0x6ddda9, 0, 24, Code(&A::OnTick)};
const Entry kOnButtonClick{0x6ddbc4, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindow{0x6dc4e2, 0, 26, Code(&A::LoadWindow)};
const Entry kAcceptChoices{0x6dc735, 0, 27, Code(&A::AcceptChoices)};
const Entry kCancelChoices{0x6dc5ad, 0, 28, Code(&A::CancelChoices)};
const Entry kPickAttraction{0x6dc5d4, 0, 29, Code(&A::PickAttraction)};
const Entry kUpdateAcceptButton{0x6dd2e6, 0, 30, Code(&A::UpdateAcceptButton)};
const Entry kShowAspiration{0x6dca54, 0, 31, Code(&A::ShowAspiration)};
const Entry kLoadAttractions{0x6dc311, 0, 32, Code(&A::LoadAttractions)};
const Entry kSetTarget{0x6dcf6a, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6dcf7e, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x6dd194, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x6dc25a, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6dcf5f, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6dc2b7, 0xc, 11, Code(&A::GetName)};

const Entry kBoxDeletingDestructor{0x6dc23b, 0, 5, Code(&BoxA::DeletingDestructor)};
const Entry kBoxOnGenMessage5{0x6dda14, 0, 6, Code(&BoxA::OnGenMessage5)};
const Entry kBoxOnGenMessage6{0x6ddd78, 0, 7, Code(&BoxA::OnGenMessage6)};
const Entry kBoxOnCommand{0x6ddcc9, 0, 13, Code(&BoxA::OnCommand)};
const Entry kBoxSetAttraction{0x6dd042, 0, 25, Code(&BoxA::SetAttraction)};
const Entry kBoxSetButtonOn{0x6dd027, 0, 26, Code(&BoxA::SetButtonOn)};

constexpr uint32_t kPanel = 0x0da39a45, kNameLabel = 0x2d9b8e78, kPortraitWindow = 0x2d9c8c9e, kWantsWindow = 0xcda395bb,
                   kTitle = 0x4d9b8e8f, kDescription = 0xcda394ca, kBackground = 1;
constexpr uint32_t kAspirationData = 0x2e;

// The attractions the fake manager knows; the index is the place.
const cTSAttraction *Attractions()
{
    static const std::vector<cTSAttraction> all = [] {
        std::vector<cTSAttraction> made(6);
        for (uint32_t i = 0; i < made.size(); ++i) {
            made[i].mIndex = i;
            made[i].mFlag = static_cast<uint16_t>(i + 1);
            made[i].mNameTable = static_cast<uint16_t>(0x100 + i);
            made[i].mNameString = static_cast<uint16_t>(0x10 + i);
            made[i].mNameGroup = 0x7000 + i;
            made[i].mIcon = 0x1c00 + i;
        }
        return made;
    }();
    return all.data();
}

// fakes: cIGZBuffer
struct BufferThing : Thing {
    WindowThing::Rect bounds{0, 0, 40, 30};
    explicit BufferThing(const std::string &name) : Thing(name)
    {
        Say(3, "Init", "dddd");
        Say(6, "Lock", "x");
        Say(7, "Unlock", "x");
        Do(11, 1, [this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &bounds, 16);
            return a[0];
        });
        Do(15, 1, [](const uint32_t *a) {
            const uint32_t color[] = {5, 16};
            std::memcpy(reinterpret_cast<void *>(a[0]), color, 8);
            return a[0];
        });
        Do(29, 4, [this](const uint32_t *a) {
            std::string line = obj.label + ".Blt(" + Tag(a[0]);
            for (const uint32_t rect : {a[1], a[2]}) {
                WindowThing::Rect r;
                std::memcpy(&r, reinterpret_cast<void *>(rect), 16);
                line += "," + N(r.left) + "/" + N(r.top) + "/" + N(r.right) + "/" + N(r.bottom);
            }
            Log(line + "," + Hex(a[3]) + ")");
            return 1u;
        });
    }
};

// fakes: cIGZWinBitmap
struct IconThing : Thing {
    WindowThing window;
    BufferThing image;
    IconThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id), image(name + ".image")
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetImage", "p");
        Do(5, 2, [this](const uint32_t *a) {
            Log(obj.label + ".GetImage(" + Hex(a[0]) + ")");
            image.HandOut(a[1]);
            return Al(true);
        });
    }
};

// fakes: cTSWinProcTurnOnOffThumbnail, as the dialog calls it
struct BoxThing : Thing {
    int32_t attraction = -1;
    explicit BoxThing(const std::string &name) : Thing(name)
    {
        Do(25, 1, [this](const uint32_t *a) {
            const auto *given = reinterpret_cast<const cTSAttraction *>(a[0]);
            attraction = given == nullptr ? -1 : static_cast<int32_t>(given->mIndex);
            Log(obj.label + ".SetAttraction(" + N(attraction) + ")");
            return 1u;
        });
        Answer(29, [this] { return static_cast<uint32_t>(attraction); });
    }
};

// The services both classes ask, and what the constructors of the classes that are not ours give.
struct AspirationScene : Scene {
    // fakes: cTSWinProcWantsCatalog's own face and its cIGZWinProc, cTSWinProcSelectTurnOnOffDialog
    Thing wants{"wants"}, wantsProc{"wantsProc"}, picker{"picker"};
    WindowThing wantsWindow{"wantsWindow", 0};
    int32_t picked = 4;
    BufferThing copy{"copy"}, loaded{"loaded"};
    bool imageLoads = true;

    AspirationScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&wants, &wantsProc, &picker, static_cast<Thing *>(&wantsWindow), static_cast<Thing *>(&copy),
                         static_cast<Thing *>(&loaded)})
            Know(*t);
        com.Do(3, 3, [this](const uint32_t *a) {
            Log("com.GetClassObject(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            copy.HandOut(a[2]);
            return 1u;
        });
        wants.faces[cIGZWinProc::kIid] = &wantsProc;
        wantsWindow.area = {31, 5, 200, 105};
        wants.Answer(3, [this] { return U(wantsWindow.get()); });
        wants.Do(4, 1, [this](const uint32_t *a) {
            Log("wants.ShowAspiration(" + Hex(a[0]) + ")");
            wantsWindow.Size(wantsWindow.Width(), 60 + int32_t(a[0])); // as many wants as it has
            return 1u;
        });
        picker.Do(46, 2, [](const uint32_t *a) {
            std::string line = "picker.Run(" + N(int32_t(a[0])) + ", taken";
            for (const int32_t taken : *reinterpret_cast<const std::list<int32_t, GZServiceAllocator<int32_t>> *>(a[1]))
                line += " " + N(taken);
            Log(line + ")");
            return 1u;
        });
        picker.Answer(47, [this] { return static_cast<uint32_t>(picked); });
    }
};

struct DialogScene : AspirationScene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSNeighborManager, cITSNeighbor, cITSObjectSelector, GscObjectTable, cITSPerson, cTSObject,
    // cITSInventory, cITSInventoryToken, cITSAttractionManager, the UI bridge, cIGZTimerService, cIGZCmdLine,
    // cITSObjectHandle
    Thing neighbors{"neighbors"}, neighbor{"neighbor"}, info{"info"}, objects{"objects"}, person{"person"},
        inventory{"inventory"}, token{"token"}, attractions{"attractions"}, bridge{"bridge"}, selected{"selected"},
        selectedObject{"selectedObject"}, timer{"timer"}, commandLine{"commandLine"}, handle{"handle"},
        definition{"definition"};
    bool hasNeighbors = true, hasNeighbor = true, hasObjects = true, onLot = true, hasAttractions = true, hasToken = false,
         hasSelected = true, hasDefinition = true, cheats = false, timeoutSwitch = false;
    std::map<uint32_t, uint32_t> personData, neighborData;
    InventoryTokenList tokens;
    uint32_t now = 5000, secondary = 0;
    std::map<std::pair<uint32_t, uint32_t>, std::vector<int>> flagged; // (data word, flags): what the manager finds
    // fakes: cIGZWinText, cIGZWinProcHost (of the wants, and cIGZWinGen of the portrait)
    Thing description{"description"}, wantsHost{"wantsHost"}, portraitHost{"portraitHost"};
    WindowThing descriptionWindow{"descriptionWindow", 0};
    WindowThing *panel = nullptr, *title = nullptr, *nameLabel = nullptr;
    ButtonThing *accept = nullptr;
    BoxThing *boxes[3] = {};

    DialogScene(difftest::Context &context, int whichSide, bool directRoute)
        : AspirationScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&neighbors, &neighbor, &info, &objects, &person, &inventory, &token, &attractions, &bridge,
                         &selected, &selectedObject, &timer, &commandLine, &handle, &definition, &description, &wantsHost,
                         &portraitHost, static_cast<Thing *>(&descriptionWindow)})
            Know(*t);
        SetServices();
        SetSim();
        Build(Dialog::kSize, 0x6dbf24, cTSWinProcSetAspirationDialog_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
        if (side == 0) { // what the original's constructor leaves unset
            d->mLastTick = 0;
            d->mSecondaryAspiration = 0;
        }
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
        globals.Answer(19, [this] { return hasAttractions ? U(attractions.get()) : 0u; });
        globals.Answer(26, [this] { return hasObjects ? U(objects.get()) : 0u; });
        globals.Answer(31, [this] { return Al(cheats); });
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            Log("neighbors.GetNeighbor(" + N(int32_t(a[0])) + "," + Hex(a[1] & 0xff) + ")");
            return hasNeighbor ? U(neighbor.get()) : 0u;
        });
        objects.Do(43, 1, [this](const uint32_t *a) {
            if (a[0] != 0x4a4d1e) Log("objects.FindObjectByHandle(" + Hex(a[0]) + ")");
            return onLot ? U(person.get()) : 0u;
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
        attractions.Do(7, 3, [this](const uint32_t *a) {
            Log("attractions.GetFlaggedAttractions(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            for (const int index : flagged[{a[0], a[1] & 0xffff}])
                reinterpret_cast<cTSAttractionPtrVector *>(a[2])->push_back(Attractions() + index);
            return 1u;
        });
        attractions.Do(9, 1, [](const uint32_t *a) {
            Log("attractions.GetAttraction(" + N(int32_t(a[0])) + ")");
            return a[0] < 6 ? U(Attractions() + a[0]) : 0u;
        });
        attractions.Do(10, 5, [](const uint32_t *a) {
            const auto index = static_cast<uint32_t>(reinterpret_cast<const cTSAttraction *>(a[0]) - Attractions());
            Log("attractions.SetFlag(" + N(int32_t(index)) + "," + Hex(a[1] & 0xff) + ")");
            *reinterpret_cast<uint16_t *>(a[2 + index % 3]) |= static_cast<uint16_t>(0x100 << index);
            return 1u;
        });
    }

    void SetSim()
    {
        neighborData = {{kAspirationData, 0x10}, {0x41, 0}, {0x46, 2}};
        personData = {{kAspirationData, 0x30}};
        neighbor.Answer(10, [this] { return U(info.get()); });
        neighbor.Answer(15, [] { return 0x4a4d1eu; });
        neighbor.Do(16, 1, [this](const uint32_t *a) {
            if (neighborData.count(a[0]) == 0) Log("neighbor.GetAttribute(" + Hex(a[0]) + ")");
            return 0x33330000u | neighborData[a[0]];
        });
        neighbor.Say(17, "SetAttribute", "xh");
        info.Do(49, 1, [](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("First");
            return 1u;
        });
        info.Do(51, 1, [](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar("Last");
            return 1u;
        });
        info.Answer(54, [this] { return hasDefinition ? U(definition.get()) : 0u; });
        person.Do(10, 2, [this](const uint32_t *a) {
            if (a[1] != 1) Log("person.GetPersonData flag " + Hex(a[1]));
            return 0x33330000u | personData[a[0]];
        });
        person.Do(11, 3, [this](const uint32_t *a) {
            Log("person.SetPersonData(" + Hex(a[0]) + "," + Hex(a[1] & 0xffff) + "," + Hex(a[2]) + ")");
            personData[a[0]] = a[1] & 0xffff;
            return 1u;
        });
        person.PutPastTheEnd(146, reinterpret_cast<void *>(&GetSimInventory));
        tokens.push_back(cRZAutoRefCount<cITSInventoryToken>(token.As<cITSInventoryToken>()));
        token.net = 0;
        inventory.DoWide<25, 7>([this](const uint32_t *a) {
            Log("inventory.FindToken(" + Hex(a[1]) + "," + Hex(a[2] & 0xffff) + "," + Hex(a[3] & 0xffff) + "," +
                Hex(a[4] & 0xffff) + "," + Hex(a[5] & 0xff) + "," + Hex(a[6] & 0xffff) + ")");
            new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(hasToken ? tokens.begin() : tokens.end());
            return a[0];
        });
        inventory.Do(29, 1, [this](const uint32_t *a) {
            new (reinterpret_cast<void *>(a[0])) cITSInventory::Iterator(tokens.end());
            return a[0];
        });
        token.Do(21, 1, [this](const uint32_t *a) { return 0x33330000u | (a[0] == 0 ? secondary : 0xdead); });
        token.Say(22, "SetProperty", "hh");
        handle.Answer(12, [] { return 0x5555fffeu; }); // -2
    }

    static void *__fastcall GetSimInventory(void *) { return static_cast<DialogScene *>(gScene)->inventory.get(); }

    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        std::string text = "boxes";
        for (const auto &box : d->mAttractions) {
            if (box && names.count(box.Get()) == 0) { // a real one
                text += " {" + Hex(box->mIconId) + "," + Hex(box->mButtonId) + "," + N(int32_t(box->mIndex)) + "," +
                        N(box->mAttraction) + "," + Tag(box->mWindow.Get()) + "," + Tag(box->mButton.Get()) + "," +
                        Tag(box->mIcon.Get()) + "," + Tag(box->mIconImage.Get()) + "}";
            } else {
                text += " " + Tag(box.Get());
            }
        }
        Log(at + text);
        Log(at + "window=" + Tag(d->mWindow.Get()) + " accept=" + Tag(d->mAcceptButton.Get()) + " panel=" +
            Tag(d->mPanel.Get()) + " timer=" + Tag(d->mTimer.Get()) + " neighbor=" + Tag(d->mNeighbor.Get()) + " portrait=" +
            Tag(d->mPortrait.Get()) + " wants=" + Tag(d->mWants.Get()) + " data=" + Tag(d->mPersonData));
        const cTSCameraSmoothFloat &left = d->mPanelLeft;
        Log(at + "left " + N(left.mSteps) + " " + Hex(FloatWord(left.mMinChangeSq)) + " " + Hex(FloatWord(left.mMinChange)) +
            " " + Hex(FloatWord(left.mCurrent)) + " " + Hex(FloatWord(left.mTarget)) + " " + N(left.mStarted) + " tick=" +
            Hex(d->mLastTick) + " move=" + Hex(d->mPanelMove) + " margin=" + N(d->mPanelMargin));
        Log(at + "aspiration=" + Hex(d->mAspiration) + "/" + Hex(d->mSecondaryAspiration) + " asks=" +
            N(d->mAsksAspiration) + " timeout=" + N(int32_t(d->mAutoAcceptAfter)) + " shown=" + N(int32_t(d->mShownAt)) +
            " script=" + Hex(d->mScriptInstance) + " busy=" + N(d->mBusy) + " state=" + Hex(d->mState) + " target=" +
            Hex(U(d->mTarget)) + " word=" + Hex(d->mUnidentified9C));
        std::string counted;
        for (const auto &other : d->mUnidentified6C) counted += Tag(other.Get()) + " ";
        Log(at + "counted " + counted);
    }

    // ---- common set-ups

    void TakeWindow() { d->mWindow = window.As<ifaces::cIGZWin>(); }
    void TakeNeighbor()
    {
        d->mNeighbor = neighbor.As<cITSNeighbor>();
        d->mPersonData = info.As<cITSObjectSelector>();
    }
    void TakeBoxes(int first = 0, int second = 1, int third = 2)
    {
        const int attraction[] = {first, second, third};
        for (int i = 0; i < 3; ++i) {
            boxes[i] = &New<BoxThing>("box" + N(i));
            boxes[i]->attraction = attraction[i];
            d->mAttractions[i] = static_cast<Box *>(boxes[i]->get());
        }
    }
    void TakeAcceptButton()
    {
        accept = &NewButton("accept", Dialog::kButtonAccept);
        d->mAcceptButton = accept->As<cIGZWinBtn>();
    }
    // The windows of the script.
    void AddPanel()
    {
        panel = &NewWindow("panel", kPanel, window);
        panel->area = {0, 0, 210, 180};
        title = &NewWindow("title", kTitle, *panel);
        title->area = {3, 4, 100, 37};
        NewWindow("background", kBackground, *panel);
        descriptionWindow.area = {17, 9, 90, 21};
        description.Answer(3, [this] { return U(descriptionWindow.get()); });
        description.Say(4, "SetCaption", "s");
        description.Do(5, 2, [this](const uint32_t *a) {
            Log("description.SizeToText(" + Hex(a[0] & 0xff) + "," + Hex(a[1] & 0xff) + ")");
            descriptionWindow.Size(80, 55);
            return 1u;
        });
        panel->parts[{kDescription, cIGZWinText::kIID}] = &description;
    }
    void TakePanel()
    {
        AddPanel();
        d->mPanel = panel->As<ifaces::cIGZWin>();
        d->mPanelMargin = 13;
    }
    void TakeWants() { d->mWants = wants.As<cITSWinProcWantsCatalog>(); }
    void TakeAll()
    {
        TakeWindow();
        TakeNeighbor();
        TakeBoxes();
        TakeAcceptButton();
        TakePanel();
        TakeWants();
        d->mTimer = timer.As<cIGZTimerService>();
    }
    void AddWindows()
    {
        AddPanel();
        nameLabel = &NewWindow("nameLabel", kNameLabel, window);
        accept = &NewButton("accept", Dialog::kButtonAccept);
        window.parts[{Dialog::kButtonAccept, cIGZWinBtn::kIID}] = accept;
        wantsHost.Do(7, 1, [](const uint32_t *a) {
            Log("wantsHost.SetWinProc(" + Tag(a[0]) + ")");
            return Al(true);
        });
        window.parts[{kWantsWindow, cIGZWinProcHost::kIID}] = &wantsHost;
        portraitHost.Do(7, 1, [](const uint32_t *a) {
            Log(std::string("portraitHost.SetWinProc(") + (a[0] == 0 ? "null" : "the portrait") + ")");
            return Al(true);
        });
        window.parts[{kPortraitWindow, cIGZWinProcHost::kIID}] = &portraitHost;
        for (int i = 0; i < 3; ++i) AddBoxWindow(i);
        for (uint32_t i = 0; i < Dialog::kAspirationButtonCount; ++i) {
            const uint32_t id = Dialog::kFirstAspirationButton + i;
            window.parts[{id, cIGZWinBtn::kIID}] = &NewButton("aspiration" + N(int32_t(i)), id);
        }
    }
    void AddBoxWindow(int index)
    {
        static constexpr uint32_t kIds[] = {0x8001, 0x9001, 0xa001};
        const uint32_t id = kIds[index];
        WindowThing &boxWindow = NewWindow("boxWindow" + N(index), id, window);
        boxWindow.parts[{id + 1, cIGZWinBtn::kIID}] = &NewButton("boxButton" + N(index), id + 1);
        IconThing &icon = New<IconThing>("boxIcon" + N(index), id + 2);
        Know(icon.window);
        Know(icon.image);
        boxWindow.parts[{id + 2, cIGZWinBitmap::kIID}] = &icon;
    }
};

struct BoxScene : AspirationScene {
    Box *b = nullptr;
    static const Entry &DeletingEntry() { return kBoxDeletingDestructor; }
    ButtonThing *button = nullptr;
    IconThing *icon = nullptr;

    BoxScene(difftest::Context &context, int whichSide, bool directRoute) : AspirationScene(context, whichSide, directRoute)
    {
        Build(Box::kSize, 0x6dc015, cTSWinProcTurnOnOffThumbnail_Constructor, "box", {});
        b = static_cast<Box *>(object);
        if (side == 0) b->mIconId = b->mButtonId = 0; // what the original's constructor leaves unset
        window.parent = &oldParent;
        button = &NewButton("button", 0x9a);
        icon = &New<IconThing>("icon", 0x9b);
        Know(icon->window);
        Know(icon->image);
    }
    void AddParts()
    {
        window.parts[{0x9a, cIGZWinBtn::kIID}] = button;
        window.parts[{0x9b, cIGZWinBitmap::kIID}] = icon;
    }
    void Take()
    {
        b->mWindow = window.As<ifaces::cIGZWin>();
        b->mButton = button->As<cIGZWinBtn>();
        b->mIcon = icon->As<cIGZWinBitmap>();
        b->mIconImage = copy.As<cIGZBuffer>();
    }
    void DumpFields(const std::string &at) override
    {
        Log(at + "ids " + Hex(b->mIconId) + " " + Hex(b->mButtonId) + " index " + N(int32_t(b->mIndex)) + " attraction " +
            N(b->mAttraction) + " window " + Tag(b->mWindow.Get()) + " button " + Tag(b->mButton.Get()) + " icon " +
            Tag(b->mIcon.Get()) + " image " + Tag(b->mIconImage.Get()));
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

AspirationScene &TheScene() { return static_cast<AspirationScene &>(*gScene); }

// The two constructors, on both sides: the block goes back, a fake takes its place.
void *__fastcall StandWantsCatalog(void *block)
{
    {
        difftest::NotCounted notCounted;
        Log("cTSWinProcWantsCatalog(" + N(int32_t(_msize(block))) + " bytes)");
    }
    ::operator delete(block);
    return static_cast<uint8_t *>(TheScene().wants.get()) - 0x160;
}
void *__fastcall StandSelectDialog(void *block)
{
    {
        difftest::NotCounted notCounted;
        Log("cTSWinProcSelectTurnOnOffDialog(" + N(int32_t(_msize(block))) + " bytes)");
    }
    ::operator delete(block);
    return TheScene().picker.get();
}
bool __cdecl StandLoadImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    difftest::NotCounted notCounted;
    Log("LoadUIImageResource(" + Hex(instance) + "," + Hex(iid) + "," + Hex(group) + ")");
    if (TheScene().imageLoads) TheScene().loaded.HandOut(U(out));
    return TheScene().imageLoads;
}
bool __cdecl StandResample(cIGZBuffer *to, cIGZBuffer *from, uint8_t zero)
{
    difftest::NotCounted notCounted;
    Log("ResampleBuffer(" + Tag(to) + "," + Tag(from) + "," + N(zero) + ")");
    return true;
}
// The table's text names the entry and has a place for the Sim's name.
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    self->ConstructEmpty();
    const std::string key = Hex(table & 0xffff) + "/" + Hex(entry & 0xffff) + "/" + Hex(group) + "/" + Hex(type);
    self->mString.FromChar(("%s from table text " + key).c_str());
    return self;
}
const cRZString *__cdecl StandJoinFullName(const cRZString *first, const cRZString *last)
{
    difftest::NotCounted notCounted;
    static const cRZString joined("Joined");
    Log(std::string("JoinFullName(") + first->ToChar() + "," + last->ToChar() + ")");
    return &joined;
}
int16_t __cdecl StandSecondary(ifaces::cITSPerson *person)
{
    difftest::NotCounted notCounted;
    Log("WantGetSecondaryAspiration(" + Tag(person) + ")");
    return static_cast<int16_t>(static_cast<DialogScene *>(gScene)->secondary);
}
bool __cdecl StandPostMessage(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    difftest::NotCounted notCounted;
    Log("PostWindowMessage(" + Tag(window) + "," + Hex(id) + "," + Hex(a) + "," + Hex(b) + "," + Hex(c) + ")");
    return true;
}
bool __fastcall StandRefreshThumbnail(cTSWinProcThumbnail *, void *)
{
    difftest::NotCounted notCounted;
    Log("the portrait's RefreshThumbnail");
    return true;
}

struct AspirationStands : Stands {
    shape::CodePatch wantsCatalog{0x7c0358u, Code(&StandWantsCatalog)}, selectDialog{0x75d3c7u, Code(&StandSelectDialog)};
    shape::CodePatch ourWantsCatalog{const_cast<uint8_t *>(&cTSWinProcWantsCatalog_Constructor), Code(&StandWantsCatalog)};
    shape::CodePatch ourSelectDialog{const_cast<uint8_t *>(&cTSWinProcSelectTurnOnOffDialog_Constructor),
                                     Code(&StandSelectDialog)};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadImage};
    shape::StandIn resample{0x74437e, &ui_image::ResampleBuffer, &StandResample};
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                 &cTSString::Construct),
                             &StandTableText};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandJoinFullName};
    shape::StandIn secondary{0x54add0, &WantGetSecondaryAspiration, &StandSecondary};
    shape::StandIn postMessage{0xb6dfe0, &PostWindowMessageWords, &StandPostMessage};
    shape::StandIn refreshThumbnail{0x75eb0f, &cTSWinProcThumbnail::RefreshThumbnail, &StandRefreshThumbnail};
};

// ---- Lifetime and the object dialog face ----------------------------------------------------------------------------

DIFF_TEST(SetAspiration_Lifetime, 0x6dbf24)
{
    AspirationStands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
        if (s.d->mLastTick != 0 || s.d->mSecondaryAspiration != 0) ctx.Fail("ours leaves a member unset");
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x6dc055, cTSWinProcSetAspirationDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) {
                                        s.TakeAll();
                                        s.d->mPortrait = s.selected.As<cITSWinProcThumbnail>();
                                        Thing *const others[] = {&s.globals, &s.objects, &s.person,
                                                                 &s.token,   &s.bridge,  &s.handle};
                                        for (int i = 0; i < 6; ++i) s.d->mUnidentified6C[i] = others[i]->As<cIGZUnknown>();
                                    });
}

DIFF_TEST(SetAspiration_Create, 0x6dc271)
{
    AspirationStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        DialogScene s(ctx, side, false);
        cITSWinProcSetAspirationDialog *face =
            side == 0 ? ctx.Original<cITSWinProcSetAspirationDialog *(__cdecl *)()>(0x6dc271)() : Dialog::Create();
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

DIFF_TEST(SetAspiration_QueryInterface, 0x6dc9ca)
{
    AspirationStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSWinProcSetAspirationDialog::kIid, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            // The other faces' own slots 0 to 2.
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

DIFF_TEST(SetAspiration_ObjectDialogFace, 0x6dcf6a)
{
    AspirationStands stands;
    const auto face = [](DialogScene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 12)));
    };
    for (const bool open : {false, true}) {
        Both<DialogScene>(ctx, open ? "with a window" : "without one", [&](DialogScene &s) {
            if (open) s.TakeWindow();
            cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
            cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
            Log("object face " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)));
            s.d->mState = 3;
            s.CallVoid("SetTarget", kSetTarget, 0x1234u);
            face(s);
            s.CallVoid("Accept", kAccept);
            face(s);
            s.d->mState = 1;
            s.CallVoid("MarkClosed", kMarkClosed);
            face(s);
            s.CallBool("cancel", kCancelChoices);
            face(s);
        });
    }
}

DIFF_TEST(SetAspiration_GetName, 0x6dc2b7)
{
    AspirationStands stands;
    SameName<DialogScene>(ctx, kGetName, 0x10dd8f8, 0x10dd918);
}

DIFF_TEST(SetAspiration_Bind, 0x6dcf7e)
{
    AspirationStands stands;
    for (const uint8_t kind : {uint8_t(0x22), uint8_t(0x21), uint8_t(0)}) {
        for (int missing = 0; missing < 7; ++missing) {
            Both<DialogScene>(ctx, "kind " + N(kind) + " without " + N(missing), [&](DialogScene &s) {
                uint8_t parameters[16];
                std::memset(parameters, 0x22, sizeof parameters);
                parameters[9] = kind;
                if (kind == 0x22) std::memset(parameters, 0, 9);
                s.d->mState = 3;
                s.d->mTarget = missing == 1 ? nullptr : reinterpret_cast<cTSObject *>(uintptr_t(0x55));
                s.d->mAsksAspiration = missing == 6;
                s.d->mPersonData = s.info.As<cITSObjectSelector>();
                if (missing == 6) s.d->mNeighbor = s.token.As<cITSNeighbor>();
                s.hasNeighbors = missing != 3;
                s.hasNeighbor = missing != 4;
                if (missing == 5) s.cells.Set(kCellGlobals, 0u);
                s.CallVoid("Bind", kBind, missing == 2 ? nullptr : s.handle.get(), &parameters);
            });
        }
    }
}

// ---- Showing the dialog ---------------------------------------------------------------------------------------------

DIFF_TEST(SetAspiration_LoadWindow, 0x6dc4e2)
{
    AspirationStands stands;
    const auto load = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
        });
    };
    load("loaded", [](DialogScene &) {});
    load("another script", [](DialogScene &s) { s.d->mScriptInstance = 0xcafe0045; });
    load("in another window", [](DialogScene &s) { s.window.parent = &s.oldParent; });
    load("already there", [](DialogScene &s) { s.TakeWindow(); });
    load("no script", [](DialogScene &s) { s.scriptLoads = false; });
    load("no set", [](DialogScene &s) { s.scriptHasSet = false; });
    load("no window", [](DialogScene &s) { s.scriptHasWindow = false; });
    load("no host", [](DialogScene &s) { s.window.faces.clear(); });
    load("refused", [](DialogScene &s) { s.hostAnswer = false; });
}

DIFF_TEST(SetAspiration_Show, 0x6dd194)
{
    AspirationStands stands;
    const auto show = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", [](DialogScene &) {});
    show("no main window", [](DialogScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](DialogScene &s) { s.cells.Set(kCellToolbar, 0u); });
    show("no timer", [](DialogScene &s) { s.services.erase({cGZTimerService::kServiceId, cIGZTimerService::kIid}); });
    show("no window manager", [](DialogScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    show("no script", [](DialogScene &s) { s.scriptHasSet = false; });
    show("busy", [](DialogScene &s) { s.d->mBusy = true; });
    show("odd sizes", [](DialogScene &s) {
        s.mainWindow.area = {0, 0, 100, 151};
        s.window.area = {0, 0, 301, 200};
    });
}

DIFF_TEST(SetAspiration_FillWindow, 0x6dd364)
{
    AspirationStands stands;
    const auto fill = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
            s.TakeNeighbor();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("fill", kOnGenMessage5, s.window.get(), &message);
            s.Dump("filled");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", [](DialogScene &) {});
    fill("nobody", [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    fill("nobody, with an aspiration", [](DialogScene &s) {
        s.d->mNeighbor = nullptr;
        s.d->mAspiration = aspiration::kFamily;
    });
    // The primary and the secondary aspiration, from the person and from the neighbour.
    for (const uint32_t word : {0x0u, 0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x30u, 0x8000u, 0x3u}) {
        for (const uint32_t second : {0u, 0xffffu, 0x20u, 0x8000u}) {
            fill("aspiration " + Hex(word) + " beside " + Hex(second), [=](DialogScene &s) {
                s.personData[kAspirationData] = word;
                s.secondary = second;
            });
        }
        fill("off the lot " + Hex(word), [=](DialogScene &s) {
            s.onLot = false;
            s.neighborData[kAspirationData] = word;
        });
    }
    fill("off the lot with a second", [](DialogScene &s) {
        s.onLot = false;
        s.d->mSecondaryAspiration = 0x10;
    });
    fill("off the lot with no second", [](DialogScene &s) {
        s.onLot = false;
        s.d->mSecondaryAspiration = 0xffffffff;
    });
    // The caption by gender and by whether the Sim is growing up.
    for (const uint32_t gender : {0u, 1u, 2u}) {
        for (const uint32_t word : {0x40u, 0x41u}) {
            fill("gender " + N(int32_t(gender)) + " aspiration " + Hex(word), [=](DialogScene &s) {
                s.neighborData[0x41] = gender;
                s.neighborData[kAspirationData] = word;
            });
        }
    }
    // Without a part of the window.
    fill("no name label", [](DialogScene &s) { s.window.children.erase(kNameLabel); });
    fill("no accept button", [](DialogScene &s) { s.window.parts.erase({Dialog::kButtonAccept, cIGZWinBtn::kIID}); });
    fill("no panel", [](DialogScene &s) { s.window.parts.erase({kPanel, ::cIGZWin::kIid}); });
    fill("no portrait window", [](DialogScene &s) { s.window.parts.erase({kPortraitWindow, cIGZWinProcHost::kIID}); });
    fill("no wants window", [](DialogScene &s) { s.window.parts.erase({kWantsWindow, cIGZWinProcHost::kIID}); });
    fill("no wants procedure", [](DialogScene &s) { s.wants.faces.clear(); });
    fill("no second box", [](DialogScene &s) { s.window.parts.erase({0x9001, ::cIGZWin::kIid}); });
    fill("no aspiration buttons", [](DialogScene &s) {
        for (uint32_t i = 0; i < 9; ++i) s.window.parts.erase({Dialog::kFirstAspirationButton + i, cIGZWinBtn::kIID});
    });
    fill("no timer", [](DialogScene &s) { s.services.erase({cGZTimerService::kServiceId, cIGZTimerService::kIid}); });
    fill("filled before", [](DialogScene &s) {
        s.TakeBoxes();
        s.d->mPanel = s.oldParent.As<ifaces::cIGZWin>();
        s.d->mPanelLeft.mStarted = true;
        s.d->mPanelLeft.mCurrent = 5.0f;
        s.d->mPortrait = s.selected.As<cITSWinProcThumbnail>();
    });
    fill("the aspiration is asked for", [](DialogScene &s) { s.d->mAsksAspiration = true; });
    Both<DialogScene>(ctx, "no window", [&](DialogScene &s) {
        s.TakeWindow();
        WindowMessage message = Message(5);
        s.CallBool("fill", kOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
}

DIFF_TEST(SetAspiration_LetGo, 0x6ddd14)
{
    AspirationStands stands;
    Both<DialogScene>(ctx, "all", [&](DialogScene &s) {
        s.TakeAll();
        s.d->mPortrait = s.selected.As<cITSWinProcThumbnail>();
        WindowMessage message = Message(6);
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        s.CallBool("again", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(SetAspiration_LoadAttractions, 0x6dc311)
{
    AspirationStands stands;
    const auto load = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeNeighbor();
            s.TakeBoxes(3, 3, 3);
            const uint32_t words[] = {kTurnOns1, kTurnOns2, kTurnOns3, kTurnOffs1, kTurnOffs2, kTurnOffs3};
            for (uint32_t i = 0; i < 6; ++i) s.personData[words[i]] = 0x8100 + i;
            prepare(s);
            s.CallVoid("LoadAttractions", kLoadAttractions);
        });
    };
    const auto put = [](DialogScene &s, uint32_t word, std::vector<int> indices) {
        s.flagged[{word, s.personData[word]}] = std::move(indices);
    };
    load("none", [](DialogScene &) {});
    load("one of each", [&](DialogScene &s) {
        put(s, kTurnOns1, {1});
        put(s, kTurnOffs2, {2});
    });
    load("from two words", [&](DialogScene &s) {
        put(s, kTurnOns2, {4});
        put(s, kTurnOns3, {5});
        put(s, kTurnOffs3, {0});
    });
    load("too many", [&](DialogScene &s) {
        put(s, kTurnOns1, {1, 2, 3});
        put(s, kTurnOns2, {4});
        put(s, kTurnOffs1, {5, 0});
    });
    load("boxes missing", [&](DialogScene &s) {
        put(s, kTurnOns1, {1, 2});
        put(s, kTurnOffs1, {5});
        s.d->mAttractions[1] = nullptr;
    });
    load("no boxes", [&](DialogScene &s) {
        for (auto &box : s.d->mAttractions) box = nullptr;
    });
    load("nobody", [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    load("off the lot", [](DialogScene &s) { s.onLot = false; });
    load("no manager", [](DialogScene &s) { s.hasAttractions = false; });
    load("no globals", [](DialogScene &s) { s.cells.Set(kCellGlobals, 0u); });
}

DIFF_TEST(SetAspiration_ShowAspiration, 0x6dca54)
{
    AspirationStands stands;
    const auto show = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakePanel();
            s.TakeWants();
            s.d->mAspiration = aspiration::kFortune;
            prepare(s);
            s.CallVoid("ShowAspiration", kShowAspiration);
        });
    };
    for (const uint32_t word : {0x0u, 0x1u, 0x2u, 0x4u, 0x8u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x30u})
        show("aspiration " + Hex(word), [=](DialogScene &s) { s.d->mAspiration = word; });
    show("no panel", [](DialogScene &s) { s.d->mPanel = nullptr; });
    show("no title", [](DialogScene &s) { s.panel->children.erase(kTitle); });
    show("no description", [](DialogScene &s) { s.panel->parts.clear(); });
    show("no background", [](DialogScene &s) { s.panel->children.erase(kBackground); });
    show("no wants", [](DialogScene &s) { s.d->mWants = nullptr; });
    show("nothing at all", [](DialogScene &s) {
        s.panel->children.clear();
        s.panel->parts.clear();
        s.d->mWants = nullptr;
    });
    for (const int32_t top : {0, 50, 300}) {
        show("panel at " + N(top), [=](DialogScene &s) {
            s.panel->area.top += top;
            s.panel->area.bottom += top;
        });
    }
}

// ---- The player's choices -------------------------------------------------------------------------------------------

DIFF_TEST(SetAspiration_Buttons, 0x6ddbc4)
{
    AspirationStands stands;
    const auto click = [&](const std::string &what, const Entry &entry, WindowMessage message, bool hasWindow,
                           std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            prepare(s);
            WindowMessage copy = message;
            s.CallBool("click", entry, hasWindow ? s.window.get() : nullptr, &copy);
        });
    };
    const auto nothing = [](DialogScene &) {};
    for (const uint32_t id : {0x8002u, 0x9002u, 0xa002u, 0xa000u, 0xa001u, 0u, 0x8001u, 0x0cdc0000u, 0x0cdc0001u, 0x0cdc0002u,
                              0x0cdc0003u, 0x0cdc0005u, 0x0cdc0006u, 0x0cdc0008u, 0x0cdc0009u, 0x0cd80001u, 0x0ddc0021u}) {
        const WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, id);
        click("button " + Hex(id), kOnButtonClick, message, true, nothing);
        click("command " + Hex(id), kOnCommand, message, true, nothing);
        click("button, asked, " + Hex(id), kOnButtonClick, message, true, [](DialogScene &s) {
            s.d->mAsksAspiration = true;
            s.d->mAspiration = aspiration::kGrowUp;
        });
    }
    // The chosen aspiration again, in and out; and with nobody.
    const WindowMessage family = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, 0x0cdc0002);
    for (const uint32_t move : {0u, 1u, 2u, 3u}) {
        click("again, move " + N(int32_t(move)), kOnButtonClick, family, true, [=](DialogScene &s) {
            s.d->mAspiration = aspiration::kFamily;
            s.d->mPanelMove = move;
        });
    }
    click("nobody", kOnButtonClick, family, true, [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    click("no window", kOnButtonClick, family, false, nothing);
    for (const uint32_t index : {0u, 1u, 2u})
        click("a box asks " + N(int32_t(index)), kOnCommand,
              Message(WindowMessage::kCommand, Box::kCommandPickAttraction, index, 0x9001), true, nothing);
    click("another command", kOnCommand, Message(WindowMessage::kCommand, 0x1234, 0x8002), true, nothing);
}

DIFF_TEST(SetAspiration_PickAttraction, 0x6dc5d4)
{
    AspirationStands stands;
    const auto pick = [&](const std::string &what, int32_t index, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeNeighbor();
            s.TakeBoxes(1, -1, 3);
            s.TakeAcceptButton();
            prepare(s);
            s.CallBool("pick", kPickAttraction, index);
        });
    };
    for (const int32_t index : {0, 1, 2}) {
        for (const int32_t picked : {4, 0, 6, -1})
            pick("box " + N(index) + " gets " + N(picked), index, [=](DialogScene &s) { s.picked = picked; });
    }
    pick("nobody", 0, [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    pick("off the lot", 0, [](DialogScene &s) { s.onLot = false; });
    pick("no manager", 0, [](DialogScene &s) { s.hasAttractions = false; });
    pick("no globals", 0, [](DialogScene &s) { s.cells.Set(kCellGlobals, 0u); });
}

DIFF_TEST(SetAspiration_UpdateAcceptButton, 0x6dd2e6)
{
    AspirationStands stands;
    const auto update = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeBoxes();
            s.TakeAcceptButton();
            prepare(s);
            s.CallBool("update", kUpdateAcceptButton);
        });
    };
    for (int empty = 0; empty < 8; ++empty) {
        for (const bool absent : {false, true}) {
            update("boxes " + N(empty) + (absent ? " absent" : " empty"), [=](DialogScene &s) {
                for (int i = 0; i < 3; ++i) {
                    if ((empty >> i & 1) == 0) continue;
                    if (absent) s.d->mAttractions[i] = nullptr;
                    else s.boxes[i]->attraction = -1 - i;
                }
            });
        }
    }
    for (const bool asks : {false, true}) {
        for (const uint32_t word : {0x0u, 0x1u, 0x2u, 0x4u, 0x10u, 0x20u, 0x40u, 0x80u, 0x100u, 0x140u}) {
            update("aspiration " + Hex(word) + N(asks), [=](DialogScene &s) {
                s.d->mAsksAspiration = asks;
                s.d->mAspiration = word;
            });
        }
    }
    update("no button", [](DialogScene &s) { s.d->mAcceptButton = nullptr; });
}

DIFF_TEST(SetAspiration_AcceptChoices, 0x6dc735)
{
    AspirationStands stands;
    const auto accept = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeWindow();
            s.TakeNeighbor();
            s.TakeBoxes(0, 4, 5);
            s.d->mAspiration = aspiration::kKnowledge;
            prepare(s);
            s.CallBool("accept", kAcceptChoices);
        });
    };
    accept("all chosen", [](DialogScene &) {});
    accept("with a secondary one", [](DialogScene &s) { s.d->mSecondaryAspiration = 0x4; });
    for (const bool hasToken : {false, true}) {
        accept("the secondary one chosen " + N(hasToken), [=](DialogScene &s) {
            s.hasToken = hasToken;
            s.secondary = 0x20;
            s.d->mSecondaryAspiration = 0x20;
        });
    }
    for (int box = 0; box < 3; ++box) {
        for (const int32_t attraction : {-1, 6, 2}) {
            accept("box " + N(box) + " has " + N(attraction), [=](DialogScene &s) { s.boxes[box]->attraction = attraction; });
        }
        accept("no box " + N(box), [=](DialogScene &s) { s.d->mAttractions[box] = nullptr; });
    }
    accept("no window", [](DialogScene &s) { s.d->mWindow = nullptr; });
    accept("no person data", [](DialogScene &s) { s.d->mPersonData = nullptr; });
    accept("no definition", [](DialogScene &s) { s.hasDefinition = false; });
    accept("nobody", [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    accept("off the lot", [](DialogScene &s) { s.onLot = false; });
    accept("no object table", [](DialogScene &s) { s.hasObjects = false; });
    accept("nobody selected", [](DialogScene &s) { s.hasSelected = false; });
}

DIFF_TEST(SetAspiration_RemoveSecondary, 0x549eb0)
{
    AspirationStands stands;
    for (const bool hasToken : {false, true}) {
        for (const uint32_t secondary : {0u, 0x20u, 0x8000u, 0xffffu}) {
            for (const uint32_t aspirations : {0u, 0x30u, 0x8020u}) {
                std::vector<std::string> logs[2];
                for (const int side : {0, 1}) {
                    gLog.clear();
                    DialogScene s(ctx, side, false);
                    s.hasToken = hasToken;
                    s.secondary = secondary;
                    s.personData[kAspirationData] = aspirations;
                    auto *person = s.person.As<ifaces::cITSPerson>();
                    if (side == 0) ctx.Original<void(__cdecl *)(ifaces::cITSPerson *)>(0x549eb0)(person);
                    else RemoveSecondaryAspiration(person);
                    s.Finish(kDeletingDestructor);
                    logs[side] = gLog;
                }
                gLog.clear();
                SameLogs(ctx, "token " + N(hasToken) + " " + Hex(secondary) + " of " + Hex(aspirations), logs[0], logs[1]);
            }
        }
    }
}

// ---- The sliding panel ----------------------------------------------------------------------------------------------

DIFF_TEST(SetAspiration_Tick, 0x6ddda9)
{
    AspirationStands stands;
    const auto tick = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            s.d->mAspiration = aspiration::kFortune;
            s.d->mLastTick = 4980;
            s.d->mPanelLeft.mSteps = 4;
            s.d->mPanelLeft.mMinChange = s.d->mPanelLeft.mMinChangeSq = 1.0f;
            s.d->mPanelLeft.Snap(0.0f);
            prepare(s);
            for (int i = 0; i < 4; ++i) {
                s.CallBool("tick", kOnTick, s.window.get());
                s.now += 40;
            }
        });
    };
    for (const uint32_t move : {0u, 1u, 2u, 3u}) {
        for (const uint32_t word : {0u, 0x4u}) {
            for (const float left : {0.0f, 37.5f, 91.0f}) {
                tick("move " + N(int32_t(move)) + " aspiration " + Hex(word) + " from " + Hex(FloatWord(left)),
                     [=](DialogScene &s) {
                         s.d->mPanelMove = move;
                         s.d->mAspiration = word;
                         s.d->mPanelLeft.mCurrent = left;
                     });
            }
            tick("not started, move " + N(int32_t(move)) + " aspiration " + Hex(word), [=](DialogScene &s) {
                s.d->mPanelMove = move;
                s.d->mAspiration = word;
                s.d->mPanelLeft.mStarted = false;
                s.d->mPanelLeft.mCurrent = 12.0f;
            });
        }
    }
    tick("already in place", [](DialogScene &s) {
        s.d->mPanelMove = Dialog::kPanelIn;
        s.panel->area = {0, 0, 210, 180};
    });
    for (const int32_t width : {150, 216, 217, 218, 400}) {
        tick("window " + N(width) + " wide", [=](DialogScene &s) {
            s.window.area = {0, 0, width, 300};
            s.d->mPanelMove = Dialog::kPanelIn;
            s.d->mPanelLeft.mCurrent = 6.0f;
        });
    }
    tick("no timer", [](DialogScene &s) { s.d->mTimer = nullptr; });
    tick("no panel", [](DialogScene &s) { s.d->mPanel = nullptr; });
    // The unattended end.
    for (const bool cheats : {false, true}) {
        for (const bool on : {false, true}) {
            for (const uint32_t shownAt : {0u, 1u, 4000u, 5000u}) {
                for (const uint32_t after : {999u, 1000u, 1001u, 30000u}) {
                    for (const uint32_t sign : {1u, 2u, 12u}) {
                        if (sign != 2 && (!cheats || !on)) continue;
                        tick("cheats " + N(cheats) + " switch " + N(on) + " shown at " + N(int32_t(shownAt)) + " for " +
                                 N(int32_t(after)) + " sign " + N(int32_t(sign)),
                             [=](DialogScene &s) {
                                 s.cheats = cheats;
                                 s.timeoutSwitch = on;
                                 s.d->mShownAt = shownAt;
                                 s.d->mAutoAcceptAfter = after;
                                 s.neighborData[0x46] = sign;
                             });
                    }
                }
            }
        }
    }
}

// ---- The attraction boxes -------------------------------------------------------------------------------------------

DIFF_TEST(SetAspiration_BoxLifetime, 0x6dc015)
{
    AspirationStands stands;
    Both<BoxScene>(ctx, "constructed", [&](BoxScene &s) {
        s.Dump("new");
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0),
                                           s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours, Box::kOriginalVTable)));
        if (s.b->mIconId != 0 || s.b->mButtonId != 0) ctx.Fail("ours leaves a member unset");
    });
    DestroyedEitherWay<BoxScene>(ctx, 0x6dc19c, cTSWinProcTurnOnOffThumbnail_Destructor, kBoxDeletingDestructor,
                                 [](BoxScene &s) { s.Take(); });
}

// Slot 0 (0x6dca26, a body shared with cTSWinProcChemistryThumbnail) and the folded getters, through the vtable.
DIFF_TEST(SetAspiration_BoxFoldedSlots, 0x6dca26)
{
    AspirationStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, Box::kIid, 0xdeadbeefu}) {
        Both<BoxScene>(ctx, "iid " + Hex(iid), [&](BoxScene &s) {
            void *out = &s;
            Log("found " + N(cc_test::CallSlot<bool>(s.object, 0, iid, &out)) + (out == &s ? " untouched" : Tag(out)));
            Log("no out " + N(cc_test::CallSlot<bool>(s.object, 0, iid, static_cast<void **>(nullptr))));
        });
    }
    Both<BoxScene>(ctx, "getters", [&](BoxScene &s) {
        s.Take();
        cc_test::CallSlot<void>(s.object, 27, 0x1234u);
        s.b->mAttraction = 77;
        Log("index " + Hex(cc_test::CallSlot<uint32_t>(s.object, 28)) + " attraction " +
            Hex(cc_test::CallSlot<uint32_t>(s.object, 29)) + " window " + Tag(cc_test::CallSlot<void *>(s.object, 30)));
    });
}

DIFF_TEST(SetAspiration_BoxFill, 0x6dda14)
{
    AspirationStands stands;
    const auto fill = [&](const std::string &what, std::function<void(BoxScene &)> prepare, bool hasWindow = true) {
        Both<BoxScene>(ctx, what, [&](BoxScene &s) {
            s.AddParts();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("fill", kBoxOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("let go", kBoxOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", [](BoxScene &) {});
    fill("a moved picture", [](BoxScene &s) { s.icon->image.bounds = {3, 5, 11, 29}; });
    fill("filled before", [](BoxScene &s) { s.Take(); });
    fill("no icon", [](BoxScene &s) { s.window.parts.erase({0x9b, cIGZWinBitmap::kIID}); });
    fill("no button", [](BoxScene &s) { s.window.parts.erase({0x9a, cIGZWinBtn::kIID}); });
    fill("no window", [](BoxScene &s) { s.Take(); }, false);
}

DIFF_TEST(SetAspiration_BoxClick, 0x6ddcc9)
{
    AspirationStands stands;
    for (const uint32_t command : {Box::kCommandButtonClick, 0x287259f7u}) {
        for (const bool hasButton : {true, false}) {
            Both<BoxScene>(ctx, "command " + Hex(command) + " button " + N(hasButton), [&](BoxScene &s) {
                s.Take();
                s.b->mIndex = 2;
                if (!hasButton) s.b->mButton = nullptr;
                WindowMessage message = Message(WindowMessage::kCommand, command, 0x9a);
                s.CallBool("command", kBoxOnCommand, s.window.get(), &message);
                s.CallVoid("on", kBoxSetButtonOn, true);
                s.CallVoid("off", kBoxSetButtonOn, false);
            });
        }
    }
}

DIFF_TEST(SetAspiration_BoxSetAttraction, 0x6dd042)
{
    AspirationStands stands;
    const auto set = [&](const std::string &what, const cTSAttraction *attraction, std::function<void(BoxScene &)> prepare) {
        Both<BoxScene>(ctx, what, [&](BoxScene &s) {
            s.Take();
            s.b->mAttraction = 9;
            prepare(s);
            s.CallVoid("set", kBoxSetAttraction, attraction);
        });
    };
    for (const int index : {-1, 0, 3}) {
        const cTSAttraction *attraction = index < 0 ? nullptr : Attractions() + index;
        const std::string what = "attraction " + N(index);
        set(what, attraction, [](BoxScene &) {});
        set(what + ", no image", attraction, [](BoxScene &s) { s.imageLoads = false; });
        set(what + ", no window", attraction, [](BoxScene &s) { s.b->mWindow = nullptr; });
        set(what + ", no button", attraction, [](BoxScene &s) { s.b->mButton = nullptr; });
        set(what + ", no icon", attraction, [](BoxScene &s) { s.b->mIcon = nullptr; });
        set(what + ", nothing to draw into", attraction, [](BoxScene &s) { s.b->mIconImage = nullptr; });
    }
}

} // namespace aspiration_test
