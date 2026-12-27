// Differential tests for cTSWinProcSetMajorDialog (lane 261224zm; src/ui/cTSWinProcSetMajorDialog.h): every slot of its own
// on every face, the constructor, the destructors and the factory. tests/ui_sim_dialog_fx.h says how a case runs.
//
// Stand-ins (both sides): functions of other classes that are ours and tested elsewhere (MajorStands).
//
// How the logs compare: getters are not logged (the original asks for the globals, the object table and the major's skill
// count more often than ours; they are pure), and AddRef and Release count net (in order only in the lifetime test).
//
// Narrowings:
//  - 0x6de055: the members it leaves as the block had them, which ours sets to 0: mLastTick (+0x30), mMinimumWidth (+0x34),
//    mMajorId (+0x38) and mMajorGuid (+0x3c); it goes from +0x2c (0x6de0a9) to +0x40 (0x6de0ac). The fixture
//    clears them on the original's side. The game writes each before it reads it: the first two in ShowMajor (0x6de8fa)
//    and OnGenMessage5 (0x6df04d), the others in FillWindow (0x6de446), which Show (0x6def01) runs before the player can
//    click.
// Preconditions:
//  - 0x6de446: the neighbour has person data; 0x6de7b2 reads through it unchecked.
//  - 0x6de8fa: there is a window (0x6de95d passes it on unchecked) and the panel has a parent (0x6dee2c).
//  - 0x6df207: the panel has a parent; 0x6df28e reads through it unchecked.

#include "ui_sim_dialog_fx.h"

#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZTimerService.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cITSPerson.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ui/HoverProxies.h"
#include "ui/UINameText.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcSetMajorDialog.h"
#include "ui/cTSWinProcThumbnail.h"

#include <random>

namespace major_test {

using namespace simdlg;
using Dialog = cTSWinProcSetMajorDialog;
using A = cTSWinProcSetMajorDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSetMajorDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSetMajorDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcSetMajorDialog+c", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x6de896, 0, 0, Code(&A::QueryInterface)};
const Entry kDeletingDestructor{0x6de166, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x6df04d, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6df1cd, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnTick{0x6df207, 0, 24, Code(&A::OnTick)};
const Entry kOnButtonClick{0x6df183, 0, 25, Code(&A::OnButtonClick)};
const Entry kAcceptMajor{0x6de340, 0, 26, Code(&A::AcceptMajor)};
const Entry kCancelChoice{0x6de31c, 0, 27, Code(&A::CancelChoice)};
const Entry kFillWindow{0x6de446, 0, 28, Code(&A::FillWindow)};
const Entry kTeardownWindow{0x6de437, 0, 29, Code(&A::TeardownWindow)};
const Entry kLoadWindow{0x6de250, 0, 30, Code(&A::LoadWindow)};
const Entry kShowMajor{0x6de8fa, 0, 31, Code(&A::ShowMajor)};
const Entry kSetTarget{0x6deea2, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6deeb0, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x6def01, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x6de185, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6de8f2, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6de1f6, 0xc, 11, Code(&A::GetName)};

constexpr uint32_t kCellUIServices = 0x10cc2a0;
constexpr uint32_t kPanel = 0xb000, kTitle = 0xb001, kDescription = 0xb002, kFirstPicture = 0xb003, kFirstSkill = 0xba06,
                   kPrompt = 0xe000, kPortrait = 0xf000;
constexpr uint32_t kGender = 0x41, kMajorLow = 0xaa, kMajorHigh = 0xab;
constexpr uint32_t kButtons = Dialog::kMajorButtons;

// fakes: cIGZWinText, cIGZWinBitmap: a control and its window
struct LabelThing : Thing {
    WindowThing window;
    LabelThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetCaption", "s");
    }
};
struct PictureThing : Thing {
    WindowThing window;
    PictureThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(4, "SetImage", "p");
    }
};

// fakes: cITSUICollegeMajorInfo
struct MajorThing : Thing {
    uint32_t id, guid;
    cRZString majorName, about;
    uint32_t courses = 0;
    std::vector<uint32_t> skills;
    MajorThing(const std::string &name, uint32_t majorId, uint32_t majorGuid) : Thing(name), id(majorId), guid(majorGuid)
    {
        majorName.FromChar(("name of " + name).c_str());
        about.FromChar(("about " + name).c_str());
        Answer(5, [this] { return id; });
        Answer(6, [this] { return guid; });
        Answer(7, [this] { return U(static_cast<cIGZString *>(&majorName)); });
        Answer(8, [this] { return U(static_cast<cIGZString *>(&about)); });
        Answer(9, [this] { return courses; });
        Do(10, 3, [this](const uint32_t *a) {
            Log(obj.label + ".GetCourse(" + Hex(a[0]) + ")");
            if (a[0] >= courses) return Al(false);
            reinterpret_cast<cIGZString *>(a[1])->FromChar(("course " + N(int32_t(a[0]))).c_str());
            const uint32_t key[] = {0x100 + a[0], 0x200 + a[0], 0x300 + a[0], 0x400 + a[0]};
            static_assert(sizeof(cGZPersistResourceKey) == sizeof key);
            std::memcpy(reinterpret_cast<void *>(a[2]), key, sizeof key);
            return Al(true);
        });
        Answer(11, [this] { return static_cast<uint32_t>(skills.size()); });
        Do(12, 2, [this](const uint32_t *a) {
            Log(obj.label + ".GetSkill(" + Hex(a[0]) + ")");
            if (a[0] >= skills.size()) return Al(false);
            *reinterpret_cast<uint32_t *>(a[1]) = skills[a[0]];
            return Al(true);
        });
    }
};

struct DialogScene : Scene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSNeighborManager, cITSNeighbor, cITSObjectSelector, GscObjectTable, cITSPerson, the UI bridge,
    // cIGZTimerService, cITSObjectHandle, cITSUIServiceManager, cITSUICollegeSupport, cITSUIThumbnailService,
    // cITSWinProcThumbnail
    Thing neighbors{"neighbors"}, neighbor{"neighbor"}, info{"info"}, objects{"objects"}, person{"person"},
        bridge{"bridge"}, timer{"timer"}, handle{"handle"}, uiServices{"uiServices"}, college{"college"},
        thumbnails{"thumbnails"}, image{"image"}, portrait{"portrait"}, portraitHost{"portraitHost"};
    bool hasNeighbors = true, hasNeighbor = true, hasObjects = true, onLot = true, hasBridge = true, hasCollege = true,
         hasThumbnails = true, imageLoads = true, acceptEnabled = true;
    uint32_t now = 5000;
    std::map<uint32_t, uint32_t> personData, neighborData;
    std::vector<MajorThing *> majors;
    // fakes: cIGZWinTextEdit
    Thing description{"description"};
    WindowThing *panel = nullptr;

    DialogScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&neighbors, &neighbor, &info, &objects, &person, &bridge, &timer, &handle, &uiServices, &college,
                         &thumbnails, &image, &portrait, &portraitHost, &description})
            Know(*t);
        SetServices();
        SetSim();
        SetCollege();
        window.Do(60, 1, [this](const uint32_t *a) {
            window.Size(int32_t(a[0]), window.Height());
            return window.Said("SetWidth", N(int32_t(a[0])));
        });
        Build(Dialog::kSize, 0x6de055, cTSWinProcSetMajorDialog_Constructor, "dialog", {8, 0xc});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mLastTick = d->mMinimumWidth = d->mMajorId = d->mMajorGuid = 0; // left unset by the original's
    }

    void SetServices()
    {
        cells.Set(kCellUIServices, uiServices.get());
        services[{cGZTimerService::kServiceId, cIGZTimerService::kIid}] = &timer;
        timer.Answer(3, [this] { return now; });
        globals.Answer(10, [this] { return hasNeighbors ? U(neighbors.get()) : 0u; });
        globals.Answer(15, [this] { return hasBridge ? U(bridge.get()) : 0u; });
        globals.Answer(26, [this] { return hasObjects ? U(objects.get()) : 0u; });
        neighbors.Do(16, 2, [this](const uint32_t *a) {
            Log("neighbors.GetNeighbor(" + N(int32_t(a[0])) + "," + Hex(a[1] & 0xff) + ")");
            return hasNeighbor ? U(neighbor.get()) : 0u;
        });
        objects.Do(43, 1, [this](const uint32_t *a) {
            if (a[0] != 0x4a4d1e) Log("objects.FindObjectByHandle(" + Hex(a[0]) + ")");
            return onLot ? U(person.get()) : 0u;
        });
        bridge.Say(5, "SendCommand", "xxxb");
        handle.Answer(12, [] { return 0x5555fffeu; });
        uiServices.Answer(4, [this] { return hasThumbnails ? U(thumbnails.get()) : 0u; });
        uiServices.Answer(10, [this] { return hasCollege ? U(college.get()) : 0u; });
        thumbnails.Do(60, 3, [this](const uint32_t *a) {
            std::string line = "thumbnails.GetKeyThumbnail(";
            for (int i = 0; i < 4; ++i) line += Hex(reinterpret_cast<const uint32_t *>(a[0])[i]) + ",";
            Log(line + Hex(a[1]) + ")");
            if (imageLoads) image.HandOut(a[2]);
            return Al(imageLoads);
        });
        portrait.Say(7, "SetObjectInfo", "p");
        portrait.Say(10, "SetUseSmallIcon", "b");
    }

    void SetSim()
    {
        neighborData = {{kGender, 0}, {kMajorLow, 0x0502}, {kMajorHigh, 0xc0de}};
        personData = {{kMajorLow, 0x0503}, {kMajorHigh, 0xc0de}};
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
        person.Do(10, 2, [this](const uint32_t *a) {
            if (a[1] != 1 || personData.count(a[0]) == 0) Log("person.GetPersonData(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            return 0x33330000u | personData[a[0]];
        });
        person.Say(11, "SetPersonData", "xhx");
    }

    // Majors 1 to 11 but the seventh, which the game has lost.
    void SetCollege()
    {
        for (uint32_t id = 1; id <= 11; ++id) {
            if (id == 7) continue;
            MajorThing &major = New<MajorThing>("major" + N(int32_t(id)), id, 0xc0de0500 + id);
            major.courses = id % 7;
            for (uint32_t i = 0; i < id % 5; ++i) major.skills.push_back(1u << (id + i) % 8);
            majors.push_back(&major);
        }
        college.Do(3, 1, [this](const uint32_t *a) {
            for (MajorThing *major : majors)
                if (major->id == a[0]) return U(major->get());
            Log("no major " + Hex(a[0]));
            return 0u;
        });
        college.Do(4, 1, [this](const uint32_t *a) {
            Log("college.GetMajorByGuid(" + Hex(a[0]) + ")");
            for (MajorThing *major : majors)
                if (major->guid == a[0]) return U(major->get());
            return 0u;
        });
    }

    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        const std::string shown =
            d->mPortrait && names.count(d->mPortrait.Get()) == 0 ? "a real one" : Tag(d->mPortrait.Get());
        Log(at + "window=" + Tag(d->mWindow.Get()) + " panel=" + Tag(d->mPanel.Get()) + " neighbor=" +
            Tag(d->mNeighbor.Get()) + " portrait=" + shown + " timer=" + Tag(d->mTimer.Get()));
        const cTSCameraSmoothFloat &left = d->mPanelLeft;
        Log(at + "left " + N(left.mSteps) + " " + Hex(FloatWord(left.mMinChangeSq)) + " " + Hex(FloatWord(left.mMinChange)) +
            " " + Hex(FloatWord(left.mCurrent)) + " " + Hex(FloatWord(left.mTarget)) + " " + N(left.mStarted));
        Log(at + "busy=" + N(d->mBusy) + " out=" + N(d->mPanelOut) + " moving=" + N(d->mPanelMoving) + " tick=" +
            Hex(d->mLastTick) + " width=" + N(int32_t(d->mMinimumWidth)) + " major=" + Hex(d->mMajorId) + "/" +
            Hex(d->mMajorGuid) + " state=" + Hex(d->mState) + " target=" + Hex(U(d->mTarget)));
    }

    // ---- common set-ups

    void TakeWindow() { d->mWindow = window.As<ifaces::cIGZWin>(); }
    void TakeNeighbor() { d->mNeighbor = neighbor.As<cITSNeighbor>(); }
    void AddPanel()
    {
        panel = &NewWindow("panel", kPanel, window);
        panel->area = {20, 35, 170, 235};
        panel->directParts[{kTitle, cIGZWinText::kIID}] = &New<LabelThing>("title", kTitle);
        description.Say(28, "ScrollToTop");
        description.Say(50, "SetText", "sb");
        panel->directParts[{kDescription, cIGZWinTextEdit::kIID}] = &description;
        for (uint32_t i = 0; i < 6; ++i) {
            PictureThing &picture = New<PictureThing>("picture" + N(int32_t(i)), kFirstPicture + i);
            Know(picture.window);
            panel->directParts[{kFirstPicture + i, cIGZWinBitmap::kIID}] = &picture;
        }
        for (uint32_t i = 0; i < 4; ++i) {
            LabelThing &skill = New<LabelThing>("skill" + N(int32_t(i)), kFirstSkill + i);
            Know(skill.window);
            panel->directParts[{kFirstSkill + i, cIGZWinText::kIID}] = &skill;
        }
    }
    void AddWindows()
    {
        AddPanel();
        NewWindow("prompt", kPrompt, window);
        for (uint32_t id = 1; id <= 11; ++id)
            window.parts[{kButtons + id, cIGZWinBtn::kIID}] = &NewButton("major button " + N(int32_t(id)), kButtons + id);
        WindowThing &accept = NewWindow("accept", Dialog::kButtonAccept, window);
        accept.Do(82, 1, [this](const uint32_t *a) {
            Log("accept.IsFlagSet(" + Hex(a[0]) + ")");
            return Al(acceptEnabled);
        });
        portraitHost.Do(7, 1, [](const uint32_t *a) {
            Log(std::string("portraitHost.SetWinProc(") + (a[0] == 0 ? "null" : "the portrait") + ")");
            return Al(true);
        });
        window.parts[{kPortrait, cIGZWinProcHost::kIID}] = &portraitHost;
    }
    void TakeAll()
    {
        AddWindows();
        TakeWindow();
        TakeNeighbor();
        d->mPanel = panel->As<ifaces::cIGZWin>();
        d->mTimer = timer.As<cIGZTimerService>();
        d->mPortrait = portrait.As<cITSWinProcThumbnail>();
        d->mMinimumWidth = 250;
        d->mPanelLeft.mSteps = 5;
        d->mPanelLeft.mMinChange = d->mPanelLeft.mMinChangeSq = 1.0f;
        d->mPanelLeft.Snap(0.0f);
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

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
// One string for every call, as the game's.
const cRZString *__cdecl StandMajorName(const cIGZString *name)
{
    difftest::NotCounted notCounted;
    static cRZString formatted;
    formatted.FromChar((std::string("formatted ") + name->ToChar()).c_str());
    return &formatted;
}
bool __cdecl StandHoverProxies(::cIGZWin *window)
{
    difftest::NotCounted notCounted;
    Log("hover_proxies::Install(" + Tag(window) + ")");
    return true;
}
bool __fastcall StandRefreshThumbnail(cTSWinProcThumbnail *, void *)
{
    difftest::NotCounted notCounted;
    Log("the portrait's RefreshThumbnail");
    return true;
}

struct MajorStands : Stands {
    shape::StandIn tableText{0x1d0e90,
                             static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                                 &cTSString::Construct),
                             &StandTableText};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandJoinFullName};
    shape::StandIn majorName{0x722428, &ui_text::FormatMajorName, &StandMajorName};
    shape::StandIn proxies{0x744829, &hover_proxies::Install, &StandHoverProxies};
    shape::StandIn refreshThumbnail{0x75eb0f, &cTSWinProcThumbnail::RefreshThumbnail, &StandRefreshThumbnail};
};

// ---- Lifetime and the object dialog face ----------------------------------------------------------------------------

DIFF_TEST(SetMajor_Lifetime, 0x6de055)
{
    MajorStands stands;
    Both<DialogScene>(ctx, "constructed", [&](DialogScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
        if (s.d->mLastTick != 0 || s.d->mMinimumWidth != 0 || s.d->mMajorId != 0 || s.d->mMajorGuid != 0)
            ctx.Fail("ours leaves a member unset");
    });
    DestroyedEitherWay<DialogScene>(ctx, 0x6de0d0, cTSWinProcSetMajorDialog_Destructor, kDeletingDestructor,
                                    [](DialogScene &s) { s.TakeAll(); });
}

DIFF_TEST(SetMajor_Create, 0x6de1b3)
{
    MajorStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        DialogScene s(ctx, side, false);
        cITSWinProcSetMajorDialog *face =
            side == 0 ? ctx.Original<cITSWinProcSetMajorDialog *(__cdecl *)()>(0x6de1b3)() : Dialog::Create();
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

DIFF_TEST(SetMajor_QueryInterface, 0x6de896)
{
    MajorStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSWinProcSetMajorDialog::kIid, 0xdeadbeefu}) {
        Both<DialogScene>(ctx, "iid " + Hex(iid), [&](DialogScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            for (const int face : {8, 0xc}) { // the other faces' own slots 0 to 2
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("face count " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
        });
    }
}

DIFF_TEST(SetMajor_ObjectDialogFace, 0x6deea2)
{
    MajorStands stands;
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
            s.CallBool("cancel", kCancelChoice);
            face(s);
            s.CallBool("tear down", kTeardownWindow);
        });
    }
}

DIFF_TEST(SetMajor_GetName, 0x6de1f6)
{
    MajorStands stands;
    SameName<DialogScene>(ctx, kGetName, 0x10dd92c, 0x10dd94c);
}

DIFF_TEST(SetMajor_Bind, 0x6deeb0)
{
    MajorStands stands;
    for (int missing = 0; missing < 7; ++missing) {
        Both<DialogScene>(ctx, "without " + N(missing), [&](DialogScene &s) {
            uint8_t parameters[16];
            std::memset(parameters, 0x22, sizeof parameters);
            s.d->mState = 3;
            s.d->mTarget = missing == 1 ? nullptr : reinterpret_cast<cTSObject *>(uintptr_t(0x55));
            if (missing == 6) s.d->mNeighbor = s.person.As<cITSNeighbor>(); // one from before
            s.hasNeighbors = missing != 3;
            s.hasNeighbor = missing != 4;
            if (missing == 5) s.cells.Set(kCellGlobals, 0u);
            s.CallVoid("Bind", kBind, missing == 2 ? nullptr : s.handle.get(), &parameters);
        });
    }
}

// ---- Showing the dialog ---------------------------------------------------------------------------------------------

DIFF_TEST(SetMajor_LoadWindow, 0x6de250)
{
    MajorStands stands;
    const auto load = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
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

DIFF_TEST(SetMajor_Show, 0x6def01)
{
    MajorStands stands;
    const auto show = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
            s.TakeNeighbor();
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", [](DialogScene &) {});
    show("no main window", [](DialogScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](DialogScene &s) { s.cells.Set(kCellToolbar, 0u); });
    show("no window manager", [](DialogScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    show("no script", [](DialogScene &s) { s.scriptHasSet = false; });
    show("busy", [](DialogScene &s) { s.d->mBusy = true; });
    show("odd sizes", [](DialogScene &s) {
        s.mainWindow.area = {0, 0, 100, 151};
        s.window.area = {0, 0, 301, 200};
    });
}

DIFF_TEST(SetMajor_TakeWindow, 0x6df04d)
{
    MajorStands stands;
    const auto take = [&](const std::string &what, std::function<void(DialogScene &)> prepare, bool hasWindow = true) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.AddWindows();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("take", kOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            s.Dump("taken");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    take("everything", [](DialogScene &) {});
    take("no panel", [](DialogScene &s) { s.window.parts.erase({kPanel, ::cIGZWin::kIid}); });
    take("no portrait window", [](DialogScene &s) { s.window.parts.erase({kPortrait, cIGZWinProcHost::kIID}); });
    take("no timer", [](DialogScene &s) { s.services.erase({cGZTimerService::kServiceId, cIGZTimerService::kIid}); });
    take("taken before", [](DialogScene &s) {
        s.d->mPortrait = s.portrait.As<cITSWinProcThumbnail>();
        s.d->mPanel = s.oldParent.As<ifaces::cIGZWin>();
        s.d->mTimer = s.person.As<cIGZTimerService>();
        s.d->mPanelLeft.mStarted = true;
        s.d->mPanelLeft.mCurrent = 5.0f;
        s.d->mPanelLeft.mTarget = 9.0f;
    });
    take("no window", [](DialogScene &s) { s.TakeWindow(); }, false);
    Both<DialogScene>(ctx, "all let go", [&](DialogScene &s) {
        s.TakeAll();
        WindowMessage message = Message(6);
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        s.CallBool("again", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(SetMajor_FillWindow, 0x6de446)
{
    MajorStands stands;
    const auto fill = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            prepare(s);
            s.CallBool("fill", kFillWindow);
        });
    };
    // Every major, one that is lost and none; on the lot and off it; asked of a woman and a man.
    for (const uint32_t low : {0x501u, 0x502u, 0x507u, 0x50bu, 0x50cu, 0x0u}) {
        for (const bool onLot : {false, true}) {
            for (const uint32_t gender : {0u, 1u, 2u}) {
                fill("major " + Hex(low) + " on the lot " + N(onLot) + " gender " + N(int32_t(gender)), [=](DialogScene &s) {
                    s.onLot = onLot;
                    (onLot ? s.personData : s.neighborData)[kMajorLow] = low;
                    s.neighborData[kGender] = gender;
                    s.acceptEnabled = gender == 0;
                });
            }
        }
    }
    fill("another high word", [](DialogScene &s) { s.personData[kMajorHigh] = 0x8001; });
    fill("nobody", [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    fill("no window", [](DialogScene &s) { s.d->mWindow = nullptr; });
    fill("no UI services", [](DialogScene &s) { s.cells.Set(kCellUIServices, 0u); });
    fill("no college", [](DialogScene &s) { s.hasCollege = false; });
    fill("no college, a major chosen", [](DialogScene &s) {
        s.hasCollege = false;
        s.d->mMajorId = 4;
    });
    fill("no globals", [](DialogScene &s) { s.cells.Set(kCellGlobals, 0u); });
    fill("no object table", [](DialogScene &s) {
        s.hasObjects = false;
        s.d->mMajorId = 4;
    });
    fill("no portrait", [](DialogScene &s) { s.d->mPortrait = nullptr; });
    fill("no prompt", [](DialogScene &s) { s.window.children.erase(kPrompt); });
    fill("no accept button", [](DialogScene &s) { s.window.children.erase(Dialog::kButtonAccept); });
    fill("a button missing", [](DialogScene &s) { s.window.parts.erase({kButtons + 3, cIGZWinBtn::kIID}); });
}

// ---- The player's choices -------------------------------------------------------------------------------------------

DIFF_TEST(SetMajor_Buttons, 0x6df183)
{
    MajorStands stands;
    // `slot` 25 is the click itself, 3 the window's message (folded slots 3 and 13 on the way to it).
    const auto click = [&](const std::string &what, WindowMessage message, bool hasWindow, bool asMessage) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            WindowMessage copy = message;
            void *const from = hasWindow ? s.window.get() : nullptr;
            if (asMessage) Log("message = " + N(cc_test::CallSlot<bool>(s.object, 3, from, &copy)));
            else s.CallBool("click", kOnButtonClick, from, &copy);
        });
    };
    for (const uint32_t id : {0u, 0xbfffu, 0xc000u, 0xc001u, 0xc007u, 0xc00bu, 0xc00cu, 0xcfffu, 0xd000u, 0xd001u, 0xffffu,
                              0x10000u, 0x10001u, 0x1c001u}) {
        const WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, id);
        click("button " + Hex(id), message, true, false);
        click("message " + Hex(id), message, true, true);
    }
    click("no window", Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, 0xc001), false, false);
    click("another command", Message(WindowMessage::kCommand, 0x1234, 0xc001), true, true);
    click("focus", Message(WindowMessage::kFocusGained, Dialog::kCommandButtonClick, 0xc001), true, true);
    click("another message", Message(0x77, Dialog::kCommandButtonClick, 0xc001), true, true);
}

DIFF_TEST(SetMajor_ShowMajor, 0x6de8fa)
{
    MajorStands stands;
    const auto show = [&](const std::string &what, uint32_t id, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            s.d->mMajorGuid = 0x7777;
            prepare(s);
            s.CallVoid("ShowMajor", kShowMajor, id);
        });
    };
    for (uint32_t id = 1; id <= 11; ++id) {
        for (const uint32_t before : {0u, id, 2u}) {
            for (const bool out : {false, true}) {
                show("major " + N(int32_t(id)) + " after " + N(int32_t(before)) + " out " + N(out), id, [=](DialogScene &s) {
                    s.d->mMajorId = before;
                    s.d->mPanelOut = out;
                    s.acceptEnabled = out;
                });
            }
        }
    }
    // Every skill bit, two in one, and an unknown one.
    const std::vector<uint32_t> skillSets[] = {{1, 2, 4, 8}, {0x10, 0x20, 0x40, 0x80}, {3, 0, 0x41}, {1, 1, 1, 1, 1}, {}};
    for (const auto &skills : skillSets)
        show("skills " + N(int32_t(skills.size())), 3, [=](DialogScene &s) { s.majors[2]->skills = skills; });
    for (const uint32_t courses : {0u, 1u, 5u, 6u, 9u})
        show("courses " + N(int32_t(courses)), 3, [=](DialogScene &s) { s.majors[2]->courses = courses; });
    show("no image", 6, [](DialogScene &s) { s.imageLoads = false; });
    show("no thumbnails", 6, [](DialogScene &s) { s.hasThumbnails = false; });
    show("no UI services", 6, [](DialogScene &s) { s.cells.Set(kCellUIServices, 0u); });
    show("no college", 6, [](DialogScene &s) { s.hasCollege = false; });
    show("no panel", 6, [](DialogScene &s) { s.d->mPanel = nullptr; });
    show("no timer", 6, [](DialogScene &s) { s.d->mTimer = nullptr; });
    show("no parts", 6, [](DialogScene &s) { s.panel->directParts.clear(); });
    for (const uint32_t id : {kTitle, kDescription, kFirstPicture + 1, kFirstPicture + 5, kFirstSkill, kFirstSkill + 3}) {
        show("without part " + Hex(id), 4, [=](DialogScene &s) {
            std::erase_if(s.panel->directParts, [=](const auto &part) { return part.first.first == id; });
        });
    }
    show("a wide panel", 6, [](DialogScene &s) { s.panel->area = {-40, 3, 500, 100}; });
}

DIFF_TEST(SetMajor_AcceptMajor, 0x6de340)
{
    MajorStands stands;
    const auto accept = [&](const char *what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeWindow();
            s.TakeNeighbor();
            s.d->mMajorId = 5;
            s.d->mMajorGuid = 0x9abc8def;
            prepare(s);
            s.CallBool("accept", kAcceptMajor);
        });
    };
    accept("on the lot", [](DialogScene &) {});
    accept("off the lot", [](DialogScene &s) { s.onLot = false; });
    accept("nobody", [](DialogScene &s) { s.d->mNeighbor = nullptr; });
    accept("no window", [](DialogScene &s) { s.d->mWindow = nullptr; });
    accept("no object table", [](DialogScene &s) { s.hasObjects = false; });
    accept("no globals", [](DialogScene &s) { s.cells.Set(kCellGlobals, 0u); });
    accept("no bridge", [](DialogScene &s) { s.hasBridge = false; });
}

// ---- The sliding panel ----------------------------------------------------------------------------------------------

DIFF_TEST(SetMajor_Tick, 0x6df207)
{
    MajorStands stands;
    const auto tick = [&](const std::string &what, std::function<void(DialogScene &)> prepare) {
        Both<DialogScene>(ctx, what, [&](DialogScene &s) {
            s.TakeAll();
            s.d->mLastTick = 4980;
            s.d->mPanelMoving = true;
            prepare(s);
            for (int i = 0; i < 5; ++i) {
                s.CallBool("tick", kOnTick, s.window.get());
                Log("moving " + N(s.d->mPanelMoving) + " at " + Hex(FloatWord(s.d->mPanelLeft.mCurrent)));
                s.now += 40;
            }
        });
    };
    for (const float from : {0.0f, 37.5f, 150.0f}) {
        for (const float to : {0.0f, 38.0f, 151.0f}) {
            for (const bool started : {false, true}) {
                tick("from " + Hex(FloatWord(from)) + " to " + Hex(FloatWord(to)) + N(started), [=](DialogScene &s) {
                    s.d->mPanelLeft.mCurrent = from;
                    s.d->mPanelLeft.mTarget = to;
                    s.d->mPanelLeft.mStarted = started;
                });
            }
        }
    }
    // The window never gets narrower than it was, and grows with the panel's edge.
    for (const uint32_t minimum : {1u, 159u, 160u, 161u, 301u, 400u}) {
        tick("at least " + N(int32_t(minimum)), [=](DialogScene &s) { s.d->mMinimumWidth = minimum; });
        tick("at least " + N(int32_t(minimum)) + ", left of the screen", [=](DialogScene &s) {
            s.d->mMinimumWidth = minimum;
            s.window.area = {-300, 0, 1, 200};
        });
    }
    tick("no timer", [](DialogScene &s) { s.d->mTimer = nullptr; });
    tick("no window", [](DialogScene &s) { s.d->mWindow = nullptr; });
    tick("no panel", [](DialogScene &s) { s.d->mPanel = nullptr; });
    tick("still", [](DialogScene &s) { s.d->mPanelMoving = false; });
}

// The player clicks at random while the panel slides.
DIFF_TEST(SetMajor_Played, 0x6df207)
{
    MajorStands stands;
    int clicks = 0, moves = 0;
    for (const auto seed : fuzz::Seeds(12)) {
        Both<DialogScene>(ctx, "played " + std::to_string(seed), [&](DialogScene &s) {
            std::mt19937 random(static_cast<uint32_t>(seed));
            s.TakeAll();
            s.CallBool("fill", kFillWindow);
            for (int i = 0; i < 40; ++i) {
                if (random() % 3 == 0) {
                    ++clicks;
                    WindowMessage message =
                        Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, kButtons + random() % 14);
                    s.CallBool("click", kOnButtonClick, s.window.get(), &message);
                } else {
                    s.CallBool("tick", kOnTick, s.window.get());
                    moves += s.d->mPanelMoving;
                }
                s.now += random() % 60;
            }
        });
    }
    fuzz::RequireOccurred(ctx, "clicks", clicks);
    fuzz::RequireOccurred(ctx, "moves", moves);
}

} // namespace major_test
