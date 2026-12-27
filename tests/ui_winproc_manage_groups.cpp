// Differential tests for cTSWinProcManageGroups (lane 261223zb; src/ui/cTSWinProcManageGroups.h) and the two info classes
// it keeps (src/ui/cTSUIGroupInfo.h): every slot of their own on every face, the constructors, the destructors, the factory
// and the helpers. The world is tests/ui_manage_groups_fx.h; tests/ui_sim_dialog_fx.h says how a case runs. The stand-ins
// are functions of other classes that are ours and tested elsewhere; the name dialog is the side's own.
// Getters without an effect are not logged, and AddRef and Release are compared as net counts (in order only by the lifetime
// test). Bool arguments are 0 or 1.
//
// Narrowings:
//  - Show (0x6e9886): the original asks for the main window three times (0x6e98fb, 0x6e9907, 0x6e9917), ours once.
//  - OnCommand (0x6ea56b): the original asks a list for its selected row again before each use (0x6ea5be, 0x6ea5d8 for the
//    neighbours, 0x6ea611, 0x6ea62b for the members, 0x6ea67b, 0x6ea693, 0x6ea6a9 for the groups), ours once.
//  - LoadGroups (0x6e7ff0): the original reads a token's first property and ignores it (0x6e807a), ours doesn't.
//  - SelectNeighbor (0x6e9ae9): the original asks for the thumbnail service twice (0x6e9bec, 0x6e9c06), ours once, and ours
//    asks the window for the portrait's frame again.
//  - RemoveMember (0x6e8c42): the original asks the group for its name before each use (0x6e8ea3, 0x6e8ede, 0x6e8f3d), ours
//    once.
//  - OnGroupNamed (0x6e87b3): the original asks the new group for its name (0x6e888e), ours uses the name given.
//  - The constructor (0x6e6742): it leaves mRowHeight (+0x6c) as the block had it (it goes from +0x68, 0x6e67b7, to +0x70,
//    0x6e67ba), ours clears it. The fixture clears it on the original's side.
//  - UpdateButtons (0x6e9a0c): the original hands over junk above a flag's low byte (0x6e9aa4, 0x6e9ad5); compared by the
//    low byte.
// Preconditions (the original reads through these unchecked, at the address given):
//  - OnGenMessage5 (0x6e9ef2): a target (0x6e9f5b).
//  - UpdateButtons (0x6e9a0c): a group list (0x6e9a17).
//  - PickCallersGroup (0x6e948a): no empty place among the groups (0x6e94b4).
//  - LoadNeighbors (0x6e7414): the game's globals (0x6e7439), its neighbour manager (0x6e745e), the caller's neighbour
//    (0x6e7472) and no empty place in the manager's list (0x6e7624).
//  - AddNeighbor (0x6e6eaa): a family manager when there are ids of families (0x6e6fe6).
//  - LoadGroups (0x6e7ff0): the game's globals (0x6e8013) and its neighbourhood (0x6e801a).
//  - SaveGroups (0x6e9100): the game's globals (0x6e911b) and its neighbourhood (0x6e9122), and a token from the director
//    (0x6e9230).

#include "ui_manage_groups_fx.h"

namespace manage_groups_test {

using I = cTSUIGroupInfoAdapters;
using P = cTSUIGroupNeighborInfoAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcManageGroups+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcManageGroups+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcManageGroups+0xc", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
    {"cTSUIGroupInfo", cTSUIGroupInfo::kOriginalVTable, &cTSUIGroupInfo::OwnVTable},
    {"cTSUIGroupNeighborInfo", cTSUIGroupNeighborInfo::kOriginalVTable, &cTSUIGroupNeighborInfo::OwnVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x6e9079, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x6e7960, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kOnGenMessage5{0x6e9ef2, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6ea765, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x6ea56b, 0, 13, Code(&A::OnCommand)};
const Entry kOnTick{0x6ea855, 0, 24, Code(&A::OnTick)};
const Entry kOnButtonClick{0x6ea507, 0, 26, Code(&A::OnButtonClick)};
const Entry kAcceptGroups{0x6e8aa3, 0, 29, Code(&A::AcceptGroups)};
const Entry kCancelGroups{0x6e84cb, 0, 30, Code(&A::CancelGroups)};
const Entry kSaveGroups{0x6e9100, 0, 31, Code(&A::SaveGroups)};
const Entry kSetUpMemberList{0x6e7cec, 0, 32, Code(&A::SetUpMemberList)};
const Entry kAddMemberRow{0x6e6db7, 0, 33, Code(&A::AddMemberRow)};
const Entry kUpdateCapacityText{0x6e9cce, 0, 34, Code(&A::UpdateCapacityText)};
const Entry kShow{0x6e9886, 8, 3, Code(&A::Show)};
const Entry kSetTarget{0x6e9568, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6e9607, 0xc, 6, Code(&A::Bind)};
const Entry kAccept{0x6e6cc6, 0xc, 9, Code(&A::Accept)};
const Entry kGetName{0x6e7ae5, 0xc, 11, Code(&A::GetName)};

const Entry kOnGroupNamed{0x6e87b3, 0, -1, Code(&A::OnGroupNamed)};
const Entry kOnNamingCancelled{0x6e879a, 0, -1, Code(&A::OnNamingCancelled)};
const Entry kLoadWindow{0x6e7d84, 0, -1, Code(&A::LoadWindow)};
const Entry kCloseWindow{0x6e900c, 0, -1, Code(&A::CloseWindow)};
const Entry kSetUpListBox{0x6e79d6, 0, -1, Code(&A::SetUpListBox)};
const Entry kRefill{0x6e901e, 0, -1, Code(&A::Refill)};
const Entry kUpdateTitle{0x6e85af, 0, -1, Code(&A::UpdateTitle)};
const Entry kUpdateLists{0x6e9d6f, 0, -1, Code(&A::UpdateLists)};
const Entry kUpdateButtons{0x6e9a0c, 0, -1, Code(&A::UpdateButtons)};
const Entry kFillNeighborList{0x6e71f2, 0, -1, Code(&A::FillNeighborList)};
const Entry kFillMemberList{0x6e73be, 0, -1, Code(&A::FillMemberList)};
const Entry kFillGroupList{0x6e7249, 0, -1, Code(&A::FillGroupList)};
const Entry kAddNeighborRow{0x6e6cdd, 0, -1, Code(&A::AddNeighborRow)};
const Entry kSelectNeighbor{0x6e9ae9, 0, -1, Code(&A::SelectNeighbor)};
const Entry kSelectFirstMember{0x6e951e, 0, -1, Code(&A::SelectFirstMember)};
const Entry kSelectFirstNeighbor{0x6e94db, 0, -1, Code(&A::SelectFirstNeighbor)};
const Entry kGetGroupRowCount{0x6e82ec, 0, -1, Code(&A::GetGroupRowCount)};
const Entry kAddMember{0x6e82fb, 0, -1, Code(&A::AddMember)};
const Entry kRemoveMember{0x6e8c42, 0, -1, Code(&A::RemoveMember)};
const Entry kAskGroupName{0x6e84fb, 0, -1, Code(&A::AskGroupName)};
const Entry kAskDeleteGroup{0x6e8ae7, 0, -1, Code(&A::AskDeleteGroup)};
const Entry kDeleteGroup{0x6e786b, 0, -1, Code(&A::DeleteGroup)};
const Entry kPickCallersGroup{0x6e948a, 0, -1, Code(&A::PickCallersGroup)};
const Entry kFindGroupById{0x6e7c08, 0, -1, Code(&A::FindGroupById)};
const Entry kFindGroupByName{0x6e7c37, 0, -1, Code(&A::FindGroupByName)};
const Entry kCountPlayable{0x6e7c97, 0, -1, Code(&A::CountPlayable)};
const Entry kHasSavedGroup{0x6e70f7, 0, -1, Code(&A::HasSavedGroup)};
const Entry kClearGroups{0x6e7141, 0, -1, Code(&A::ClearGroups)};
const Entry kReserveIds{0x6e7d37, 0, -1, Code(&A::ReserveIds)};
const Entry kCommitIds{0x6e9460, 0, -1, Code(&A::CommitIds)};
const Entry kFindFreeString{0x6e7b6d, 0, -1, Code(&A::FindFreeString)};
const Entry kLoadGroups{0x6e7ff0, 0, -1, Code(&A::LoadGroups)};
const Entry kLoadNeighbors{0x6e7414, 0, -1, Code(&A::LoadNeighbors)};
const Entry kAddNeighbor{0x6e6eaa, 0, -1, Code(&A::AddNeighbor)};
const Entry kCanBeListed{0x6e7e6d, 0, -1, Code(&Dialog::CanBeListed)};

using Prepare = std::function<void(GroupsScene &)>;
const Prepare kAsIs = [](GroupsScene &) {};

// ---- The dialog itself ----------------------------------------------------------------------------------------------

// The constructor, the destructor (0x6e6a53) and the deleting one (0x6e6ca4), with everything the dialog can hold.
DIFF_TEST(ManageGroups_Lifetime, 0x6e6742)
{
    GroupsStands stands;
    Both<GroupsScene>(ctx, "constructed", [&](GroupsScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
        if (s.d->mRowHeight != 0) ctx.Fail("ours leaves the row height unset");
        s.AddProperties(s.d->mProperties);
    });
    DestroyedEitherWay<GroupsScene>(ctx, 0x6e6a53, cTSWinProcManageGroups_Destructor, kDeletingDestructor,
                                    [](GroupsScene &s) {
                                        s.LoadCommon();
                                        s.TakeStyle();
                                        s.MarkChanged("Walkers", &s.NewToken("changed", 0, {}));
                                        s.AddProperties(s.d->mProperties);
                                        s.scriptHasSet = false;
                                        s.Call<bool>(kAskGroupName);
                                        s.GiveNameWindow();
                                        s.Counted([&] { s.d->mUnidentified9C.resize(2); });
                                        s.d->mCapacityFormat.FromChar("a text that does not fit in the string itself");
                                    });
}

DIFF_TEST(ManageGroups_Create, 0x6e7990)
{
    GroupsStands stands;
    for (const int side : {0, 1}) {
        gLog.clear();
        GroupsScene s(ctx, side, false); // for the cells
        ++ctx.cases;
        const auto whose = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        const long before = s.blocks;
        s.Counted([&] {
            cITSWinProcManageGroups *const face =
                side == 0 ? ctx.Original<cITSWinProcManageGroups *(__cdecl *)()>(0x6e7990)() : Dialog::Create();
            void *const object = reinterpret_cast<uint8_t *>(face) - 8;
            if (!vtpair::IsTableOf(vtpair::WordAt(object, 0), whose, Dialog::kOriginalVTable) ||
                !vtpair::IsTableOf(vtpair::WordAt(face, 0), whose, Dialog::kOriginalFaceVTable) || vtpair::WordAt(object, 4) != 0)
                ctx.Fail("side %d: another table, or counted", side);
            cc_test::CallSlot<uint32_t>(face, 1);
            cc_test::CallSlot<uint32_t>(face, 2); // the last release deletes it
        });
        if (s.blocks != before) ctx.Fail("side %d: %ld blocks left after the last release", side, s.blocks - before);
        s.Finish(kDeletingDestructor);
    }
    gLog.clear();
}

DIFF_TEST(ManageGroups_Faces, 0x6e9079)
{
    GroupsStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcManageGroups::kIID, cITSObjectDialog::kIID, 0xdeadbeefu}) {
        Both<GroupsScene>(ctx, "iid " + Hex(iid), [&](GroupsScene &s) {
            void *asked = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &asked);
            Log(asked == &s ? "untouched" : Tag(asked));
            for (const int face : {0, 8, 0xc}) {
                void *out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? "untouched" : Tag(out)));
                Log("no out " + N(cc_test::CallSlot<bool>(s.Face(face), 0, iid, static_cast<void **>(nullptr))));
                for (const unsigned slot : {1u, 1u, 2u}) Log("refs " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
            const uint32_t one = 1;
            std::memcpy(static_cast<uint8_t *>(s.object) + 4, &one, 4); // back, for the destructor
        });
    }
}

// The slots whose bodies the game shares with other classes: ours through our table, theirs through the image's.
DIFF_TEST(ManageGroups_SharedSlots, 0x6e9079)
{
    GroupsStands stands;
    Both<GroupsScene>(ctx, "shared slots", [&](GroupsScene &s) {
        s.TakeControls();
        s.d->mState = 4;
        Log("25 " + N(cc_test::CallSlot<bool>(s.object, 25, 7u)));
        Log("27 " + Tag(cc_test::CallSlot<void *>(s.object, 27)));
        Log("28 " + Hex(cc_test::CallSlot<uint32_t>(s.object, 28)));
        cc_test::CallSlot<void>(s.Face(0xc), 3, 5u);
        cc_test::CallSlot<void>(s.Face(0xc), 4, 5u);
        Log("state " + N(cc_test::CallSlot<int32_t>(s.Face(0xc), 7)));
        Log("target " + Tag(cc_test::CallSlot<void *>(s.Face(0xc), 12)));
        cc_test::CallSlot<void>(s.Face(0xc), 10);
        Log("closed " + N(cc_test::CallSlot<int32_t>(s.Face(0xc), 7)));
    });
    SameName<GroupsScene>(ctx, kGetName, 0x10dd9d4, 0x10dd9f4);
}

// ---- The window's messages ------------------------------------------------------------------------------------------

DIFF_TEST(ManageGroups_FillWindow, 0x6e9ef2)
{
    GroupsStands stands;
    const auto fill = [&](const std::string &what, Prepare prepare, bool withWindow = true) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.AddControls();
            s.d->mTarget = reinterpret_cast<cTSObject *>(s.target.get());
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.window.get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", kAsIs);
    fill("again", [](GroupsScene &s) {
        s.LoadCommon();
        s.TakeStyle();
        s.d->mSelectedIsCandidate = true;
        s.neighborList.SetKeys({6, 7});
        s.memberList.SetKeys({kCaller});
    });
    fill("with a name dialog", [](GroupsScene &s) {
        s.LoadCommon();
        s.scriptHasSet = false;
        s.Call<bool>(kAskGroupName);
        s.GiveNameWindow();
    });
    fill("not for a Sim", [](GroupsScene &s) {
        s.d->mTarget = reinterpret_cast<cTSObject *>(s.targetWithoutPerson.get());
    });
    fill("no properties", [](GroupsScene &s) { s.hasStyle = false; });
    fill("only the font property", [](GroupsScene &s) { s.style = {{"kListBoxFont", "f1"}}; });
    fill("no such font", [](GroupsScene &s) { s.fontFound = false; });
    fill("no font service", [](GroupsScene &s) { s.services.erase({kFontServiceId, kFontServiceIid}); });
    fill("no images", [](GroupsScene &s) { s.imagesLoad = false; });
    fill("no strings", [](GroupsScene &s) { s.hasStrings = false; });
    fill("no lists", [](GroupsScene &s) { s.window.parts.clear(); });
    for (const uint32_t list : {Dialog::kNeighborList, Dialog::kMemberList, Dialog::kGroupList})
        fill("no list " + Hex(list), [list](GroupsScene &s) { s.window.parts.erase({list, cITSWinListBox::kIid}); });
    fill("no controls", [](GroupsScene &s) { s.window.directParts.clear(); });
    fill("no window", [](GroupsScene &s) { s.LoadCommon(); }, false);
}

DIFF_TEST(ManageGroups_SetUpListBox, 0x6e79d6)
{
    GroupsStands stands;
    const auto setUp = [&](const std::string &what, Prepare prepare, uint32_t id = Dialog::kMemberList,
                           uint32_t iid = cITSWinListBox::kIid) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.TakeControls();
            s.TakeStyle();
            prepare(s);
            void *out = nullptr;
            s.CallBool("SetUpListBox", kSetUpListBox, id, iid, &out);
            Log("out " + Tag(out));
        });
    };
    setUp("a list", kAsIs);
    setUp("no images", [](GroupsScene &s) {
        s.d->mScrollbarArrows = nullptr;
        s.d->mScrollbarContainer = nullptr;
        s.d->mScrollbarThumb = nullptr;
    });
    setUp("not that high", [](GroupsScene &s) {
        s.memberList.rowHeight = 53;
        s.memberList.window.area.bottom = 6;
    });
    setUp("another id", kAsIs, 0x6001);
    setUp("another interface", kAsIs, Dialog::kMemberList, 0x1111);
    setUp("no window", [](GroupsScene &s) { s.d->mWindow = nullptr; });
    for (const bool there : {true, false}) {
        Both<GroupsScene>(ctx, "member list " + N(there), [&](GroupsScene &s) {
            if (there) s.TakeControls();
            s.CallVoid("SetUpMemberList", kSetUpMemberList);
        });
    }
}

DIFF_TEST(ManageGroups_Keys, 0x6e7960)
{
    GroupsStands stands;
    const auto send = [&](const std::string &what, WindowMessage message, bool withWindow = true) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            if (!withWindow) s.d->mWindow = nullptr;
            WindowMessage copy = message;
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &copy);
        });
    };
    for (const uint32_t key : {0x1bu, 0xdu, 0x1cu}) {
        for (const uint32_t modifiers : {0u, 0xdu, 0x1bu}) {
            send("key " + Hex(key) + " with " + Hex(modifiers), Message(WindowMessage::kKeyDown, key, modifiers));
            send("character " + Hex(key) + " with " + Hex(modifiers), Message(WindowMessage::kKeyChar, key, modifiers));
        }
    }
    send("Escape without a window", Message(WindowMessage::kKeyDown, 0x1b), false);
    send("Enter without a window", Message(WindowMessage::kKeyDown, 0, 0xd), false);
    send("a command", Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kCancelButton));
}

DIFF_TEST(ManageGroups_RowSelected, 0x6ea56b)
{
    GroupsStands stands;
    const auto select = [&](const std::string &what, uint32_t control, int32_t row, Prepare prepare) {
        Both<GroupsScene>(ctx, what + " in " + Hex(control), [&](GroupsScene &s) {
            s.LoadCommon();
            s.neighborList.SetKeys({7, 6});
            s.memberList.SetKeys({kCaller, 6, 8});
            s.groupList.SetKeys({11, 13, 99});
            for (ListThing *list : {&s.neighborList, &s.memberList, &s.groupList}) list->selected = row;
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandRowSelected, control);
            s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
        });
    };
    for (const uint32_t control : {Dialog::kNeighborList, Dialog::kMemberList, Dialog::kGroupList, 0x8000u}) {
        for (const int32_t row : {-1, 0, 1, 2}) select("row " + N(row), control, row, kAsIs);
        select("a group shown", control, 1, [](GroupsScene &s) { s.d->mGroup = nullptr; });
        select("without the others", control, 1, [&](GroupsScene &s) {
            if (control != Dialog::kNeighborList) s.d->mNeighborList = nullptr;
            if (control != Dialog::kMemberList) s.d->mMemberList = nullptr;
        });
        select("without it", control, 1, [&](GroupsScene &s) {
            if (control == Dialog::kNeighborList) s.d->mNeighborList = nullptr;
            if (control == Dialog::kMemberList) s.d->mMemberList = nullptr;
            if (control == Dialog::kGroupList) s.d->mGroupList = nullptr;
        });
        select("not selectable", control, 1, [](GroupsScene &s) { s.d->mCanSelect = false; });
        select("sending on", control, 1, [](GroupsScene &s) { s.ConnectLists(); });
    }
    Both<GroupsScene>(ctx, "another command", [&](GroupsScene &s) {
        s.LoadCommon();
        s.neighborList.SetKeys({7});
        s.neighborList.selected = 0;
        WindowMessage message = Message(WindowMessage::kCommand, 0x1949781b, Dialog::kNeighborList);
        s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
    });
}

DIFF_TEST(ManageGroups_Buttons, 0x6ea507)
{
    GroupsStands stands;
    for (const uint32_t button : {Dialog::kRemoveButton, Dialog::kAddButton, Dialog::kAcceptButton, Dialog::kCancelButton,
                                  Dialog::kNewGroupButton, Dialog::kDeleteGroupButton, 0x1001u}) {
        for (const bool withWindow : {true, false}) {
            Both<GroupsScene>(ctx, "button " + Hex(button) + (withWindow ? "" : " no window"), [&](GroupsScene &s) {
                s.LoadCommon();
                s.scriptHasSet = false;
                s.d->mSelected = button == Dialog::kAddButton ? 7 : 6;
                WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, button);
                void *const window = withWindow ? s.window.get() : nullptr;
                s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
                s.Dump("clicked");
                s.CallBool("OnCommand", kOnCommand, window, &message);
            });
        }
    }
}

DIFF_TEST(ManageGroups_Tick, 0x6ea855)
{
    GroupsStands stands;
    for (const int state : {0, 1, 2, 3}) {
        Both<GroupsScene>(ctx, "tick " + N(state), [&](GroupsScene &s) {
            if (state & 1) s.TakeControls();
            s.d->mAskForName = (state & 2) != 0;
            s.scriptHasSet = false;
            s.CallBool("OnTick", kOnTick, s.window.get());
            s.Dump("ticked");
            s.CallBool("OnTick", kOnTick, s.window.get());
        });
    }
}

// ---- Opening and closing --------------------------------------------------------------------------------------------

DIFF_TEST(ManageGroups_LoadWindow, 0x6e7d84)
{
    GroupsStands stands;
    const auto load = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.AddControls();
            s.d->mTarget = reinterpret_cast<cTSObject *>(s.target.get());
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
            s.Dump("loaded");
            s.CallBool("CloseWindow", kCloseWindow);
        });
    };
    load("a script", kAsIs);
    load("another script", [](GroupsScene &s) { s.d->mScriptInstance = 0x1234; });
    load("in another window", [](GroupsScene &s) { s.window.parent = &s.oldParent; });
    load("no script", [](GroupsScene &s) { s.scriptLoads = false; });
    load("no control set", [](GroupsScene &s) { s.scriptHasSet = false; });
    load("no window in it", [](GroupsScene &s) { s.scriptHasWindow = false; });
    load("no host", [](GroupsScene &s) { s.window.faces.clear(); });
    load("already there", [](GroupsScene &s) { s.TakeWindow(); });
}

DIFF_TEST(ManageGroups_Show, 0x6e9886)
{
    GroupsStands stands;
    // Again through the object dialog's face, whose entry is an adjustor thunk.
    const auto show = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.AddControls();
            s.FillNeighborhood();
            s.ConnectLists();
            s.Call<void>(kSetTarget, s.target.get());
            prepare(s);
            s.CallBool("Show", kShow);
            s.Dump("shown");
            Log("again " + N(s.Counted([&] { return cc_test::CallSlot<bool>(s.Face(0xc), 8); })));
        });
    };
    show("everything", kAsIs);
    show("accepted", [](GroupsScene &s) {
        s.modal = [&s] {
            WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kAcceptButton);
            cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message);
        };
    });
    show("cancelled", [](GroupsScene &s) {
        s.modal = [&s] { cc_test::CallSlot<bool>(s.object, 30); };
    });
    show("no groups", [](GroupsScene &s) { s.tokens.clear(); });
    show("already showing", [](GroupsScene &s) { s.d->mShowing = true; });
    show("the window there", [](GroupsScene &s) { s.TakeControls(); });
    show("no script", [](GroupsScene &s) { s.scriptLoads = false; });
    show("no window manager", [](GroupsScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    show("no main window", [](GroupsScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](GroupsScene &s) { s.cells.Set(kCellToolbar, 0u); });
}

DIFF_TEST(ManageGroups_AcceptAndCancel, 0x6e8aa3)
{
    GroupsStands stands;
    for (const Entry *entry : {&kAcceptGroups, &kCancelGroups}) {
        for (const bool withWindow : {true, false}) {
            Both<GroupsScene>(ctx, Hex(entry->rva) + " window " + N(withWindow), [&](GroupsScene &s) {
                s.LoadCommon();
                s.MarkChanged("Gone", &s.NewToken("gone", 0, {14, 9, 8}));
                if (!withWindow) s.d->mWindow = nullptr;
                s.CallBool("answer", *entry);
            });
        }
    }
    for (const bool withWindow : {true, false}) {
        Both<GroupsScene>(ctx, "Accept, window " + N(withWindow), [&](GroupsScene &s) {
            s.LoadCommon();
            if (!withWindow) s.d->mWindow = nullptr;
            s.CallVoid("Accept", kAccept);
        });
    }
}

DIFF_TEST(ManageGroups_SetTarget, 0x6e9568)
{
    GroupsStands stands;
    for (const int which : {0, 1, 2}) {
        Both<GroupsScene>(ctx, "target " + N(which), [&](GroupsScene &s) {
            s.d->mState = 4;
            s.d->mCaller = 77;
            s.CallVoid("SetTarget", kSetTarget,
                       which == 0   ? nullptr
                       : which == 1 ? s.target.get()
                                    : s.targetWithoutPerson.get());
        });
    }
}

DIFF_TEST(ManageGroups_Bind, 0x6e9607)
{
    GroupsStands stands;
    const auto bind = [&](const std::string &what, uint8_t flags, Prepare prepare, bool withObject = true) {
        Both<GroupsScene>(ctx, what + " flags " + Hex(flags), [&](GroupsScene &s) {
            s.d->mTarget = reinterpret_cast<cTSObject *>(s.target.get());
            s.d->mState = 4;
            s.d->mCapacityFormat.FromChar("before");
            prepare(s);
            uint8_t parameters[16];
            for (uint8_t i = 0; i < 16; ++i) parameters[i] = uint8_t(0x81 + i);
            parameters[12] = flags;
            s.CallVoid("Bind", kBind, withObject ? s.stackFrame.get() : nullptr, static_cast<const void *>(parameters));
        });
    };
    for (const uint8_t flags : {uint8_t(0), uint8_t(1), uint8_t(0x40), uint8_t(0x41), uint8_t(0xbe)}) bind("text", flags, kAsIs);
    bind("no file", 0, [](GroupsScene &s) { s.treeOwner.source = nullptr; });
    bind("no object file", 1, [](GroupsScene &s) { s.treeOwner.objectFile = nullptr; });
    bind("no globals file", 0x40, [](GroupsScene &s) { s.definitions.Answer(6, [] { return 0u; }); });
    bind("no such definition", 0, [](GroupsScene &s) { s.treeOwner.guid = 0x4001; });
    bind("no definitions", 0, [](GroupsScene &s) { s.hasDefinitions = false; });
    bind("no globals", 0, [](GroupsScene &s) { s.cells.Set(kCellGlobals, 0u); });
    bind("no target", 0, [](GroupsScene &s) { s.d->mTarget = nullptr; });
    bind("no object", 0, kAsIs, false);
}

// ---- What the window shows ------------------------------------------------------------------------------------------

DIFF_TEST(ManageGroups_Refill, 0x6e901e)
{
    GroupsStands stands;
    const auto refill = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.FillNeighborhood();
            s.TakeControls();
            prepare(s);
            s.CallBool("Refill", kRefill);
        });
    };
    refill("everything", kAsIs);
    refill("sending on", [](GroupsScene &s) { s.ConnectLists(); });
    refill("again", [](GroupsScene &s) { s.LoadCommon(); });
    refill("no groups", [](GroupsScene &s) { s.tokens.clear(); });
    refill("no target", [](GroupsScene &s) { s.d->mTarget = nullptr; });
    refill("a negative count", [](GroupsScene &s) { s.argument = -1; });
}

DIFF_TEST(ManageGroups_Title, 0x6e85af)
{
    GroupsStands stands;
    const auto update = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            prepare(s);
            s.CallBool("UpdateTitle", kUpdateTitle);
        });
    };
    update("a group", kAsIs);
    update("no group", [](GroupsScene &s) { s.d->mGroup = nullptr; });
    update("no group nor target", [](GroupsScene &s) {
        s.d->mGroup = nullptr;
        s.d->mTarget = nullptr;
    });
    update("no title", [](GroupsScene &s) { s.window.directParts.clear(); });
    update("no window", [](GroupsScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(ManageGroups_Capacity, 0x6e9cce)
{
    GroupsStands stands;
    for (const char *format : {"", "up to %d"}) {
        for (const bool there : {true, false}) {
            Both<GroupsScene>(ctx, std::string("capacity '") + format + "' " + N(there), [&](GroupsScene &s) {
                if (there) s.TakeControls();
                s.d->mCapacityFormat.FromChar(format);
                s.d->mMaxMembers = -3;
                s.CallVoid("UpdateCapacityText", kUpdateCapacityText);
            });
        }
    }
}

DIFF_TEST(ManageGroups_Lists, 0x6e9d6f)
{
    GroupsStands stands;
    const auto update = [&](const std::string &what, Prepare prepare) {
        for (const bool groupsToo : {false, true}) {
            Both<GroupsScene>(ctx, what + (groupsToo ? " with groups" : ""), [&](GroupsScene &s) {
                s.LoadCommon();
                s.neighborList.orders = {{1, s.side == 0 ? ctx.Original<cITSWinListBox::SortCompareFn>(0x6e7f85)
                                                         : &Dialog::CompareNeighbors}};
                s.memberList.orders = s.neighborList.orders;
                s.groupList.orders = {
                    {0, s.side == 0 ? ctx.Original<cITSWinListBox::SortCompareFn>(0x6e7f46) : &Dialog::CompareGroups}};
                s.d->mSelected = 7;
                s.d->mSelectedIsCandidate = true;
                prepare(s);
                s.CallVoid("UpdateLists", kUpdateLists, uint32_t(groupsToo));
            });
        }
    };
    update("everything", kAsIs);
    update("another group", [](GroupsScene &s) { s.d->mGroup = s.d->mGroups[2]; });
    update("no group", [](GroupsScene &s) { s.d->mGroup = nullptr; });
    update("a full group", [](GroupsScene &s) { s.d->mMaxMembers = 3; });
    update("no limit", [](GroupsScene &s) { s.d->mMaxMembers = -1; });
    update("a member selected", [](GroupsScene &s) { s.d->mSelectedIsCandidate = false; });
    update("nobody selected", [](GroupsScene &s) { s.d->mSelected = 0; });
    update("no caller", [](GroupsScene &s) { s.d->mCaller = 0; });
    update("no groups", [](GroupsScene &s) {
        s.d->mGroup = nullptr;
        s.Counted([&] { s.d->mGroups.clear(); });
    });
    update("no icon", [](GroupsScene &s) { s.d->mPlayableIcon = nullptr; });
    update("sending on", [](GroupsScene &s) { s.ConnectLists(); });
    update("a group with an empty place", [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups.insert(s.d->mGroups.begin(), Dialog::GroupRef()); });
        s.d->mCapacityFormat.FromChar("%d");
        s.groupList.orders.clear();
    });
    update("no buttons", [](GroupsScene &s) {
        s.d->mAddButton = nullptr;
        s.d->mRemoveButton = nullptr;
        s.d->mNewGroupButton = nullptr;
        s.d->mDeleteGroupButton = nullptr;
    });
    update("no lists of Sims", [](GroupsScene &s) {
        s.d->mNeighborList = nullptr;
        s.d->mMemberList = nullptr;
    });
    Both<GroupsScene>(ctx, "no group list", [&](GroupsScene &s) { s.CallVoid("FillGroupList", kFillGroupList); });
    for (const Entry *entry : {&kFillNeighborList, &kFillMemberList, &kFillGroupList, &kUpdateButtons}) {
        Both<GroupsScene>(ctx, "by itself " + Hex(entry->rva), [&](GroupsScene &s) {
            s.LoadCommon();
            s.groupList.SetKeys({1});
            s.d->mSelected = 6;
            s.CallVoid("it", *entry);
        });
    }
}

DIFF_TEST(ManageGroups_Rows, 0x6e6db7)
{
    GroupsStands stands;
    for (const Entry *entry : {&kAddMemberRow, &kAddNeighborRow}) {
        for (const uint32_t id : {kCaller, 8u, 99u}) {
            for (const int missing : {0, 1, 2}) {
                Both<GroupsScene>(ctx, Hex(entry->rva) + " of " + Hex(id) + " without " + N(missing), [&](GroupsScene &s) {
                    s.LoadCommon();
                    s.memberList.SetKeys({1, 2});
                    if (missing == 1) s.d->mPlayableIcon = nullptr;
                    if (missing == 2) (entry == &kAddMemberRow ? s.d->mMemberList : s.d->mNeighborList) = nullptr;
                    s.CallBool("add", *entry, id);
                });
            }
        }
    }
    for (const bool there : {true, false}) {
        Both<GroupsScene>(ctx, "row count " + N(there), [&](GroupsScene &s) {
            if (there) s.TakeControls();
            s.groupList.SetKeys({1, 2, 3});
            Log("rows " + N(s.Call<int32_t>(kGetGroupRowCount)));
        });
    }
}

DIFF_TEST(ManageGroups_Orders, 0x6e7f85)
{
    GroupsStands stands;
    using Compare = int8_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, bool);
    for (const bool ofGroups : {true, false}) {
        Both<GroupsScene>(ctx, ofGroups ? "groups" : "neighbours", [&](GroupsScene &s) {
            s.LoadCommon();
            s.AddNeighborInfo(0x30, "Cally", "caller");
            const Compare compare = s.side == 0 ? ctx.Original<Compare>(ofGroups ? 0x6e7f46 : 0x6e7f85)
                                    : ofGroups  ? &Dialog::CompareGroups
                                                : &Dialog::CompareNeighbors;
            const uint32_t self = U(s.object);
            const std::vector<uint32_t> ids = ofGroups ? std::vector<uint32_t>{11, 12, 13, 99}
                                                       : std::vector<uint32_t>{kCaller, 6, 7, 8, 0x20009, 0x30, 99};
            for (const uint32_t a : ids)
                for (const uint32_t b : ids)
                    Log(Hex(a) + " to " + Hex(b) + ": " + N(compare(self, self, a, b, true)) + N(compare(self, 1, a, b, false)));
            Log("without a dialog " + N(compare(0, self, ids[0], ids[1], true)) + N(compare(self, 0, ids[0], ids[1], true)));
        });
    }
}

DIFF_TEST(ManageGroups_SelectNeighbor, 0x6e9ae9)
{
    GroupsStands stands;
    const auto select = [&](const std::string &what, Prepare prepare, uint32_t id = 6, bool candidate = true) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.TakeWindow();
            s.d->mSelected = 9;
            prepare(s);
            s.CallVoid("SelectNeighbor", kSelectNeighbor, id, uint32_t(candidate));
        });
    };
    select("a candidate", kAsIs);
    select("a member", [](GroupsScene &s) { s.d->mSelectedIsCandidate = true; }, 7, false);
    select("nobody", kAsIs, 0);
    select("not selectable", [](GroupsScene &s) { s.d->mCanSelect = false; });
    select("no frame", [](GroupsScene &s) { s.window.directParts.clear(); });
    select("no mask", [](GroupsScene &s) { s.frame.directParts.erase({0x9001, cIGZWinBitmap::kIID}); });
    select("no image in the mask", [](GroupsScene &s) { s.mask.hasImage = false; });
    select("no picture", [](GroupsScene &s) { s.frame.directParts.erase({0x9002, cIGZWinBitmap::kIID}); });
    select("no portrait", [](GroupsScene &s) { s.ui.found = false; });
    select("no thumbnails", [](GroupsScene &s) { s.ui.hasThumbnails = false; });
    select("no interface services", [](GroupsScene &s) {
        s.cells.Set(kCellUIServices, 0u);
        s.services.erase({0x0bd09b0b, cITSUIServiceManager::kIid});
    });
}

DIFF_TEST(ManageGroups_SelectFirst, 0x6e951e)
{
    GroupsStands stands;
    for (const Entry *entry : {&kSelectFirstMember, &kSelectFirstNeighbor}) {
        for (int state = 0; state < 32; ++state) {
            Both<GroupsScene>(ctx, Hex(entry->rva) + " state " + N(state), [&](GroupsScene &s) {
                s.LoadCommon();
                if (state & 1) s.neighborList.SetKeys({7});
                if (state & 2) s.memberList.SetKeys({6});
                if (state & 4) s.d->mGroup = nullptr;
                if (state & 8) s.d->mCanSelect = false;
                if (state & 16) (entry == &kSelectFirstMember ? s.d->mMemberList : s.d->mNeighborList) = nullptr;
                s.CallVoid("select", *entry);
            });
        }
        Both<GroupsScene>(ctx, Hex(entry->rva) + " no lists", [&](GroupsScene &s) { s.CallVoid("select", *entry); });
    }
}

// ---- The groups -----------------------------------------------------------------------------------------------------

DIFF_TEST(ManageGroups_AddMember, 0x6e82fb)
{
    GroupsStands stands;
    const auto addMember = [&](const std::string &what, uint32_t selected, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            s.neighborList.SetKeys({7, 0x20009});
            s.neighborList.selected = 0;
            s.d->mSelected = selected;
            s.d->mSelectedIsCandidate = true;
            prepare(s);
            s.CallBool("AddMember", kAddMember);
            s.Dump("added");
            s.CallBool("AddMember again", kAddMember);
        });
    };
    addMember("a neighbour", 7, kAsIs);
    addMember("the last one", 7, [](GroupsScene &s) { s.neighborList.selected = 1; });
    addMember("the only one", 7, [](GroupsScene &s) { s.d->mCandidates.assign(1, 7); });
    addMember("the only one, no member list", 7, [](GroupsScene &s) {
        s.d->mCandidates.assign(1, 7);
        s.d->mMemberList = nullptr;
    });
    addMember("none selected in the list", 7, [](GroupsScene &s) { s.neighborList.selected = -1; });
    addMember("no neighbour list", 7, [](GroupsScene &s) { s.d->mNeighborList = nullptr; });
    addMember("a member", 6, kAsIs);
    addMember("nobody", 0, kAsIs);
    addMember("no group", 7, [](GroupsScene &s) { s.d->mGroup = nullptr; });
    addMember("a changed group", 7, [](GroupsScene &s) { s.MarkChanged("Walkers", nullptr); });
    addMember("a group not saved", 7, [](GroupsScene &s) { s.Counted([&] { s.d->mSaved.clear(); }); });
    addMember("sending on", 7, [](GroupsScene &s) { s.ConnectLists(); });
}

DIFF_TEST(ManageGroups_RemoveMember, 0x6e8c42)
{
    GroupsStands stands;
    const auto removeMember = [&](const std::string &what, uint32_t selected, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            s.memberList.SetKeys({6, 8, kCaller});
            s.memberList.selected = 1;
            s.d->mSelected = selected;
            prepare(s);
            s.CallBool("RemoveMember", kRemoveMember);
        });
    };
    const auto alone = [](GroupsScene &s) { s.d->mGroup = s.d->mGroups[2]; }; // with one the dialog calls unplayable below
    const auto lastPlayable = [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups[0]->mMembers.erase(6); });
    };
    removeMember("a member", 6, kAsIs);
    removeMember("sending on", 6, [](GroupsScene &s) { s.ConnectLists(); });
    removeMember("none selected in the list", 6, [](GroupsScene &s) { s.memberList.selected = -1; });
    removeMember("no member list", 6, [](GroupsScene &s) { s.d->mMemberList = nullptr; });
    removeMember("no caller", 6, [](GroupsScene &s) { s.d->mCaller = 0; });
    removeMember("the only one", 6, [](GroupsScene &s) {
        s.Counted([&] {
            s.d->mGroup->mMembers.erase(8);
            s.d->mGroup->mMembers.erase(int32_t(kCaller));
        });
    });
    removeMember("the only one, no neighbour list", 6, [](GroupsScene &s) {
        s.Counted([&] {
            s.d->mGroup->mMembers.erase(8);
            s.d->mGroup->mMembers.erase(int32_t(kCaller));
        });
        s.d->mNeighborList = nullptr;
    });
    removeMember("not a member", 7, kAsIs);
    removeMember("no group", 6, [](GroupsScene &s) { s.d->mGroup = nullptr; });
    removeMember("a changed group", 6, [](GroupsScene &s) { s.MarkChanged("Walkers", nullptr); });
    removeMember("a group not saved", 6, [](GroupsScene &s) { s.Counted([&] { s.d->mSaved.clear(); }); });
    for (const uint32_t answer : {kYes, 0x5301814du}) {
        const std::string yes = " answer " + Hex(answer);
        removeMember("the caller" + yes, kCaller, [&](GroupsScene &s) { s.dialogAnswer = answer; });
        removeMember("the caller, another group" + yes, kCaller, [&](GroupsScene &s) {
            alone(s);
            s.dialogAnswer = answer;
        });
        removeMember("the last playable" + yes, kCaller, [&](GroupsScene &s) {
            lastPlayable(s);
            s.dialogAnswer = answer;
        });
    }
    removeMember("the caller, unknown", kCaller, [](GroupsScene &s) {
        s.Counted([&] { s.d->mNeighbors.erase(kCaller); });
    });
    removeMember("the caller, no toolbar", kCaller, [](GroupsScene &s) { s.cells.Set(kCellToolbar, 0u); });
    removeMember("the last playable, no toolbar", kCaller, [&](GroupsScene &s) {
        lastPlayable(s);
        s.cells.Set(kCellToolbar, 0u);
    });
    removeMember("the last playable, not among the groups", kCaller, [&](GroupsScene &s) {
        lastPlayable(s);
        s.Counted([&] { s.d->mGroups.erase(s.d->mGroups.begin()); });
    });
}

DIFF_TEST(ManageGroups_Naming, 0x6e84fb)
{
    GroupsStands stands;
    for (const bool withButton : {true, false}) {
        Both<GroupsScene>(ctx, "asked, button " + N(withButton), [&](GroupsScene &s) {
            s.TakeControls();
            if (!withButton) s.d->mNewGroupButton = nullptr;
            s.scriptHasSet = false;
            s.CallBool("AskGroupName", kAskGroupName);
            s.Dump("asked");
            s.GiveNameWindow();
            s.CallBool("AskGroupName again", kAskGroupName);
            // The name dialog tells its panel what was answered.
            s.nameEdit.text = "New name";
            Log("accepted " + N(s.Counted([&] { return cc_test::CallSlot<bool>(s.d->mNameDialog.Get(), 30); })));
            s.Dump("named");
            Log("cancelled " + N(cc_test::CallSlot<bool>(s.d->mNameDialog.Get(), 31)));
            s.Dump("cancelled");
            s.d->mNaming = 1;
            s.CallVoid("OnNamingCancelled", kOnNamingCancelled);
        });
    }
}

DIFF_TEST(ManageGroups_Named, 0x6e87b3)
{
    GroupsStands stands;
    const auto name = [&](const std::string &what, const char *text, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            prepare(s);
            cRZString given(text);
            s.CallVoid("OnGroupNamed", kOnGroupNamed, static_cast<const cIGZString *>(&given));
        });
    };
    name("a new name", "Runners", kAsIs);
    name("sending on", "Runners", [](GroupsScene &s) { s.ConnectLists(); });
    name("the first group", "Runners", [](GroupsScene &s) {
        s.d->mGroup = nullptr;
        s.Counted([&] {
            s.d->mGroups.clear();
            s.d->mSaved.clear();
        });
    });
    name("in another case", "walkers", kAsIs);
    name("taken", "Walkers", kAsIs);
    name("taken, no toolbar", "Walkers", [](GroupsScene &s) { s.cells.Set(kCellToolbar, 0u); });
    name("the name of a deleted group", "Gone",
         [](GroupsScene &s) { s.MarkChanged("Gone", &s.NewToken("gone", 0, {})); });
    name("no name", "", kAsIs);
    name("no caller", "Runners", [](GroupsScene &s) { s.d->mCaller = 0; });
    name("no button", "Runners", [](GroupsScene &s) { s.d->mNewGroupButton = nullptr; });
}

DIFF_TEST(ManageGroups_Delete, 0x6e8ae7)
{
    GroupsStands stands;
    const auto erase = [&](const std::string &what, Prepare prepare) {
        for (const Entry *entry : {&kAskDeleteGroup, &kDeleteGroup}) {
            Both<GroupsScene>(ctx, what + " " + Hex(entry->rva), [&](GroupsScene &s) {
                s.LoadCommon();
                prepare(s);
                s.CallBool("delete", *entry);
            });
        }
    };
    erase("a group", kAsIs);
    erase("the last group", [](GroupsScene &s) { s.d->mGroup = s.d->mGroups[2]; });
    erase("refused", [](GroupsScene &s) { s.dialogAnswer = 0; });
    erase("no toolbar", [](GroupsScene &s) { s.cells.Set(kCellToolbar, 0u); });
    erase("one playable", [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups[0]->mMembers.erase(6); });
    });
    erase("not saved", [](GroupsScene &s) { s.Counted([&] { s.d->mSaved.clear(); }); });
    erase("changed", [](GroupsScene &s) { s.MarkChanged("Walkers", nullptr); });
    erase("no group", [](GroupsScene &s) { s.d->mGroup = nullptr; });
    erase("not among the groups", [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups.erase(s.d->mGroups.begin()); });
    });
    erase("no button", [](GroupsScene &s) { s.d->mDeleteGroupButton = nullptr; });
    erase("sending on", [](GroupsScene &s) { s.ConnectLists(); });
}

DIFF_TEST(ManageGroups_Find, 0x6e7c08)
{
    GroupsStands stands;
    const auto groupTag = [](GroupsScene &s, cTSUIGroupInfo *found) {
        for (size_t i = 0; i < s.d->mGroups.size(); ++i)
            if (s.d->mGroups[i].Get() == found) return "group " + N(int32_t(i));
        return found == nullptr ? std::string("none") : std::string("?");
    };
    Both<GroupsScene>(ctx, "found", [&](GroupsScene &s) {
        s.LoadCommon();
        s.AddGroup("walkers", 11, {kCaller});
        for (const int32_t id : {11, 12, 13, 14, 0}) Log("id " + N(id) + " " + groupTag(s, s.Call<cTSUIGroupInfo *>(kFindGroupById, id)));
        for (const char *text : {"Walkers", "walkers", "WALKERS", "Others", "Other", "bakers", "", "Zz"}) {
            const cRZString name(text);
            const auto *const given = static_cast<const cIGZString *>(&name);
            Log("'" + std::string(text) + "' " + groupTag(s, s.Call<cTSUIGroupInfo *>(kFindGroupByName, given)) + " saved " +
                N(s.Call<bool>(kHasSavedGroup, given)));
        }
        for (const auto &group : s.d->mGroups) Log("playable " + N(int32_t(s.Call<uint32_t>(kCountPlayable, group.Get()))));
        Log("none playable " + N(int32_t(s.Call<uint32_t>(kCountPlayable, static_cast<cTSUIGroupInfo *>(nullptr)))));
    });
    const auto pick = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, "picked, " + what, [&](GroupsScene &s) {
            s.LoadCommon();
            prepare(s);
            s.CallVoid("PickCallersGroup", kPickCallersGroup);
            s.Dump("picked");
            s.CallVoid("ClearGroups", kClearGroups);
        });
    };
    pick("the first", [](GroupsScene &s) { s.d->mGroup = nullptr; });
    pick("a later one", [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups.erase(s.d->mGroups.begin()); });
    });
    pick("none", [](GroupsScene &s) { s.d->mCaller = 0x99; });
    pick("no caller", [](GroupsScene &s) { s.d->mCaller = 0; });
}

// ---- The neighbourhood's data ---------------------------------------------------------------------------------------

DIFF_TEST(ManageGroups_Ids, 0x6e7d37)
{
    GroupsStands stands;
    Both<GroupsScene>(ctx, "ids", [&](GroupsScene &s) {
        s.CallVoid("ReserveIds", kReserveIds);
        s.Dump("reserved");
        s.d->mNextId += 5;
        s.CallVoid("CommitIds", kCommitIds);
    });
    const auto find = [&](const std::string &what, int16_t from, int16_t end, Prepare prepare) {
        Both<GroupsScene>(ctx, what + " " + N(from) + " to " + N(end), [&](GroupsScene &s) {
            s.TakeControls();
            s.stringAt = {{1, "one"}, {2, "a text that does not fit in the string itself"}, {3, ""}, {4, "four"}, {5, "five"}};
            prepare(s);
            Log("free " + N(s.Call<int16_t>(kFindFreeString, Ax(uint16_t(from)), Ax(uint16_t(end)))));
        });
    };
    for (const auto &[from, end] : {std::pair<int16_t, int16_t>{1, 100}, {1, 3}, {1, 4}, {4, 100}, {4, 6}, {4, 7}, {-2, 5}, {5, 5}}) {
        find("a string from", from, end, kAsIs);
    }
    find("not writable", 1, 100, [](GroupsScene &s) { s.writable = false; });
    find("no strings", 1, 100, [](GroupsScene &s) { s.d->mStrings = nullptr; });
}

DIFF_TEST(ManageGroups_LoadGroups, 0x6e7ff0)
{
    GroupsStands stands;
    const auto load = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.TakeControls();
            s.FillNeighborhood();
            s.d->mNextId = 0x1ffff;
            prepare(s);
            s.CallVoid("LoadGroups", kLoadGroups);
        });
    };
    load("everything", kAsIs);
    load("again", [](GroupsScene &s) { s.LoadCommon(); });
    load("two of one name", [](GroupsScene &s) { s.AddToken("walkers2", {14, 0, 3, 1, 7, 0}); });
    load("nobody left", [](GroupsScene &s) { s.AddToken("empty", {14, 0, 4, 2, 77, 0, 6, 1}); });
    load("no members", [](GroupsScene &s) { s.AddToken("empty", {14, 9, 5, 0}); });
    load("a negative count", [](GroupsScene &s) { s.AddToken("empty", {14, 9, 5, 0xffff, 5, 1}); });
    load("more members than it says", [](GroupsScene &s) { s.AddToken("extra", {14, 9, 5, 1, 6, 0, 7, 0}); });
    load("no text", [](GroupsScene &s) { s.AddToken("untitled", {14, 0, 9, 1, 5, 1}); });
    load("an unlisted member", [](GroupsScene &s) { s.neighborByPerson[6]->unlisted = 3; });
    load("no caller", [](GroupsScene &s) { s.d->mCaller = 0; });
    load("no strings", [](GroupsScene &s) { s.d->mStrings = nullptr; });
    load("no inventory", [](GroupsScene &s) { s.hasInventory = false; });
}

DIFF_TEST(ManageGroups_SaveGroups, 0x6e9100)
{
    GroupsStands stands;
    const auto save = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.LoadCommon();
            s.stringAt = {{1, "x"}, {2, "y"}, {3, "Walkers"}, {4, "Others"}, {5, "bakers"}, {6, "z"}, {8, "w"}};
            prepare(s);
            s.CallVoid("SaveGroups", kSaveGroups);
            for (const TokenThing *token : s.allTokens) {
                std::string all;
                for (const uint16_t value : token->properties) all += " " + Hex(value);
                Log(token->obj.label + all);
            }
        });
    };
    const auto tokenOf = [](GroupsScene &s, const char *name) {
        for (TokenThing *token : s.allTokens)
            if (token->obj.label == std::string("token ") + name) return token;
        return static_cast<TokenThing *>(nullptr);
    };
    const auto addNew = [](GroupsScene &s, const char *name, int32_t id) {
        s.Counted([&] { s.d->mGroups.push_back(s.NewGroup(name, id, {kCaller, 0xfffe0007u})); });
        s.MarkChanged(name, nullptr);
    };
    const auto addGone = [](GroupsScene &s, const char *name, uint16_t index) {
        s.MarkChanged(name, &s.NewToken("gone", 0, {14, 9, index, 1, 5, 1}));
    };
    save("nothing changed", kAsIs);
    save("a group with its token", [&](GroupsScene &s) { s.MarkChanged("Walkers", tokenOf(s, "Walkers")); });
    save("a group that grew", [&](GroupsScene &s) {
        tokenOf(s, "Walkers")->properties = {14, 11, 3};
        s.MarkChanged("Walkers", tokenOf(s, "Walkers"));
    });
    save("exactly as many", [&](GroupsScene &s) {
        tokenOf(s, "Others")->properties = {14, 11, 3, 4, 5, 6, 7, 8};
        s.MarkChanged("Others", tokenOf(s, "Others"));
    });
    save("a new group", [&](GroupsScene &s) {
        addNew(s, "Alphas", 0x12345);
        s.d->mNextId = 44;
    });
    save("two new groups", [&](GroupsScene &s) {
        addNew(s, "Alphas", 41);
        addNew(s, "Betas", 42);
    });
    save("a new group after a saved one", [&](GroupsScene &s) {
        s.MarkChanged("Walkers", tokenOf(s, "Walkers"));
        addNew(s, "Xenons", 42);
    });
    save("a new group after a deleted one", [&](GroupsScene &s) {
        addGone(s, "Gone", 6);
        addNew(s, "Xenons", 42);
    });
    save("no free string", [&](GroupsScene &s) {
        for (uint32_t i = 1; i < 10000; ++i) s.stringAt[i] = "t";
        addNew(s, "Alphas", 41);
        addNew(s, "Betas", 42);
    });
    save("the last free string", [&](GroupsScene &s) {
        for (uint32_t i = 1; i < 9999; ++i) s.stringAt[i] = "t";
        addNew(s, "Alphas", 41);
    });
    save("a deleted group", [&](GroupsScene &s) { addGone(s, "Gone", 6); });
    save("neither a group nor a token", [&](GroupsScene &s) { s.MarkChanged("Gone", nullptr); });
    save("in another case", [&](GroupsScene &s) { s.MarkChanged("WALKERS", tokenOf(s, "Walkers")); });
    for (const int without : {0, 1, 2}) {
        save("everything, without " + N(without), [&](GroupsScene &s) {
            addNew(s, "Alphas", 41);
            addGone(s, "Gone", 6);
            s.MarkChanged("Walkers", tokenOf(s, "Walkers"));
            s.d->mNextId = 42;
            if (without == 0) s.writable = false;
            if (without == 1) s.d->mStrings = nullptr;
            if (without == 2) s.hasInventory = false;
        });
    }
    save("fewer ids", [&](GroupsScene &s) { s.d->mNextId = 40; });
}

DIFF_TEST(ManageGroups_LoadNeighbors, 0x6e7414)
{
    GroupsStands stands;
    const auto load = [&](const std::string &what, Prepare prepare) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.FillNeighborhood();
            s.LoadCommon();
            prepare(s);
            s.CallVoid("LoadNeighbors", kLoadNeighbors);
        });
    };
    const auto perk = [](GroupsScene &s, bool has, bool on) {
        s.neighborByPerson[kCaller]->tables.has = has;
        s.neighborByPerson[kCaller]->tables.on = on;
    };
    load("known Sims", kAsIs);
    load("everyone", [&](GroupsScene &s) { perk(s, true, true); });
    load("the perk not on", [&](GroupsScene &s) { perk(s, true, false); });
    load("the perk not there", [&](GroupsScene &s) { perk(s, false, true); });
    load("an unlisted neighbour", [&](GroupsScene &s) {
        perk(s, true, true);
        s.neighborByPerson[6]->unlisted = 1;
    });
    load("knows nobody", [](GroupsScene &s) { s.known.clear(); });
    load("known by something else", [](GroupsScene &s) { s.known[4]->faces.clear(); });
    load("no bridge", [](GroupsScene &s) { s.hasBridge = false; });
    load("no target", [](GroupsScene &s) { s.d->mTarget = nullptr; });
    load("not for a Sim", [](GroupsScene &s) {
        s.d->mTarget = reinterpret_cast<cTSObject *>(s.targetWithoutPerson.get());
    });
    load("no groups", [](GroupsScene &s) {
        s.d->mGroup = nullptr;
        s.Counted([&] { s.d->mGroups.clear(); });
    });
    load("an empty place", [](GroupsScene &s) {
        s.Counted([&] { s.d->mGroups.insert(s.d->mGroups.begin(), Dialog::GroupRef()); });
    });
    load("no families", [](GroupsScene &s) { s.hasFamilies = false; });
    load("a caller who can't be listed", [](GroupsScene &s) { s.neighborByPerson[kCaller]->kind11 = true; });
    load("no caller", [](GroupsScene &s) {
        s.AddNeighbor(0, 1, "Nobody", "");
        s.d->mCaller = 0;
    });
}

DIFF_TEST(ManageGroups_AddNeighbor, 0x6e6eaa)
{
    GroupsStands stands;
    const auto addNeighbor = [&](const std::string &what, uint32_t id, Prepare prepare, bool withNeighborhood = true,
                                 bool candidate = true) {
        Both<GroupsScene>(ctx, what, [&](GroupsScene &s) {
            s.FillNeighborhood();
            prepare(s);
            {
                // The families' ids, as LoadNeighbors has them.
                Dialog::FamilyIds ids;
                for (const auto &family : s.familyById) ids.push_back(family.first);
                s.CallBool("AddNeighbor", kAddNeighbor, id, s.neighbors.get(), s.objects.get(),
                           withNeighborhood ? s.neighborhood.get() : nullptr, s.families.get(), &ids, uint32_t(candidate));
            }
        });
    };
    addNeighbor("at home", kCaller, kAsIs);
    addNeighbor("at home, not a candidate", kCaller, kAsIs, true, false);
    addNeighbor("no such lot", kCaller, [](GroupsScene &s) { s.hasLot = false; });
    addNeighbor("no home, and a lot 0", kCaller, [](GroupsScene &s) {
        s.lotId = 0;
        for (const auto &family : s.familyById)
            if (family.second != nullptr) family.second->homeLot = 0;
    });
    addNeighbor("no neighbourhood", kCaller, kAsIs, false);
    addNeighbor("no home", 7, kAsIs);
    addNeighbor("of a family with a negative id", 8, kAsIs);
    addNeighbor("of no family", 0x20009, kAsIs);
    addNeighbor("nobody", 99, kAsIs);
    addNeighbor("taken in before", 6, [](GroupsScene &s) { s.AddNeighborInfo(6, "Old", "Name"); });
    for (const uint16_t family : {uint16_t(0), uint16_t(1), uint16_t(0x7cfe), uint16_t(0x7cff), uint16_t(0x7d00), uint16_t(0xffff)})
        addNeighbor("of family " + Hex(family), 6, [family](GroupsScene &s) { s.neighborByPerson[6]->family = family; });
    for (const uint32_t unlisted : {0u, 1u, 2u, 0xfffeu, 0xffffu}) {
        for (const Age age : {kBaby, kChild, kTeen, kYoungAdult, kAdult, kElder}) {
            const std::string how = " age " + N(age) + " unlisted " + Hex(unlisted);
            addNeighbor("a neighbour" + how, 6, [&](GroupsScene &s) {
                s.neighborByPerson[6]->unlisted = uint16_t(unlisted);
                s.neighborByPerson[6]->age = age;
            });
            addNeighbor("a person" + how, 6, [&](GroupsScene &s) {
                PersonThing &person = s.New<PersonThing>("person6");
                person.unlisted = unlisted;
                person.age = age;
                s.personById[6] = &person;
                s.neighborByPerson[6]->age = kBaby;
                s.neighborByPerson[6]->unlisted = 1;
            });
        }
    }
    addNeighbor("of kind 0x11", 6, [](GroupsScene &s) { s.neighborByPerson[6]->kind11 = true; });
}

DIFF_TEST(ManageGroups_CanBeListed, 0x6e7e6d)
{
    GroupsStands stands;
    Both<GroupsScene>(ctx, "ages", [&](GroupsScene &s) {
        s.FillNeighborhood();
        NeighborThing &neighbor = *s.neighborByPerson[6];
        PersonThing &person = s.New<PersonThing>("person6");
        const auto ask = [&](const std::string &what, void *of, void *asPerson) {
            s.CallBool(what.c_str(), kCanBeListed, of, asPerson);
        };
        ask("nobody", nullptr, nullptr);
        ask("a person without a neighbour", nullptr, person.get());
        for (const Age age : {kBaby, kChild, kTeen, kYoungAdult, kAdult, kElder}) {
            for (const uint16_t unlisted : {uint16_t(0), uint16_t(1), uint16_t(0xfffe)}) {
                neighbor.age = age;
                neighbor.unlisted = unlisted;
                person.age = kBaby;
                ask("neighbour, age " + N(age) + " unlisted " + Hex(unlisted), neighbor.get(), nullptr);
                std::swap(neighbor.age, person.age);
                neighbor.unlisted = 1;
                person.unlisted = unlisted;
                ask("person, age " + N(age) + " unlisted " + Hex(unlisted), neighbor.get(), person.get());
            }
        }
        neighbor.kind11 = true;
        ask("of kind 0x11", neighbor.get(), nullptr);
        ask("a person of kind 0x11", neighbor.get(), person.get());
    });
}

// ---- The info classes -----------------------------------------------------------------------------------------------

const Entry kGroupDeleting{0x6e6c44, 0, 3, Code(&I::DeletingDestructor)};
const Entry kNeighborDeleting{0x6e6c63, 0, 3, Code(&P::DeletingDestructor)};

// A scene for objects of the info classes, which need nothing of the dialog's world. Both the scene's object and `other`
// are of its side.
template <class T, uint32_t kConstructor, const uint8_t &kOurConstructor, const Entry &kDeleting>
struct InfoScene : Scene {
    T *info = nullptr;
    // Runs `body`, which changes the object's strings, with its blocks counted as the object's.
    template <class Body> void Counted(Body body)
    {
        difftest::AllocationCounter counter;
        body();
        blocks += long(counter.Blocks());
    }
    static const Entry &DeletingEntry() { return kDeleting; }
    InfoScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        Build(T::kSize, kConstructor, kOurConstructor, "info", {});
        info = static_cast<T *>(object);
        const auto whose = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(object, 0), whose, T::kOriginalVTable)));
    }
    void DumpFields(const std::string &at) override;
};
using GroupScene = InfoScene<cTSUIGroupInfo, 0x6e65b1, cTSUIGroupInfo_Constructor, kGroupDeleting>;
using NeighborScene = InfoScene<cTSUIGroupNeighborInfo, 0x6e660c, cTSUIGroupNeighborInfo_Constructor, kNeighborDeleting>;
template <> void GroupScene::DumpFields(const std::string &at) { Log(at + GroupsScene::Group(info)); }
template <> void NeighborScene::DumpFields(const std::string &at) { Log(at + GroupsScene::Neighbor(info)); }

DIFF_TEST(GroupInfo_Members, 0x6e7e54)
{
    GroupsStands stands;
    const Entry kHasMember{0x6e7e54, 0, 10, Code(&I::HasMember)}, kClear{0x6e7139, 0, 12, Code(&I::ClearMembers)},
        kAdd{0x6e6e91, 0, 16, Code(&I::AddMember)}, kRemove{0x6e90d5, 0, 17, Code(&I::RemoveMember)};
    Both<GroupScene>(ctx, "members", [&](GroupScene &s) {
        s.Dump("new");
        for (const int32_t member : {5, -7, 100000, 5, 0}) s.CallVoid("AddMember", kAdd, member);
        for (const int32_t member : {5, 6, -7, 0, 100000}) Log("has " + N(member) + ": " + N(s.Call<bool>(kHasMember, member)));
        s.Dump("added");
        for (const int32_t member : {5, 6, -7}) s.CallVoid("RemoveMember", kRemove, member);
        s.Dump("removed");
        s.CallVoid("ClearMembers", kClear);
        s.Dump("cleared");
        s.CallVoid("AddMember", kAdd, 9);
        // The accessors, whose bodies the game shares with other classes.
        const cRZString name("a name longer than the string's own room");
        s.Counted([&] { cc_test::CallSlot<void *>(s.object, 13, static_cast<const cIGZString *>(&name)); });
        cc_test::CallSlot<void>(s.object, 14, 21);
        cc_test::CallSlot<void>(s.object, 15, -22);
        s.Counted([&] { s.info->mName.FromChar("short"); });
        Log(std::string("name ") + (*cc_test::CallSlot<const cIGZString *>(s.object, 6)).ToChar() + " " +
            N(cc_test::CallSlot<int32_t>(s.object, 7)) + " " + N(cc_test::CallSlot<int32_t>(s.object, 8)) + " " +
            N(cc_test::CallSlot<void *>(s.object, 9) == &s.info->mMembers));
    });
    // Destroyed with what it holds: by the plain destructor, and by the deleting one with either flag.
    for (const int how : {0, 1, 2}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            GroupScene s(ctx, side, true);
            s.Counted([&] {
                for (const int32_t member : {5, 6, 7}) s.info->AddMember(member);
                s.info->mName.FromChar("a name longer than the string's own room");
            });
            void *const object = s.object;
            if (how == 0) {
                using Destroy = void(__thiscall *)(void *);
                s.Counted([&] {
                    (side == 0 ? ctx.Original<Destroy>(0x6e6971)
                               : reinterpret_cast<Destroy>(const_cast<uint8_t *>(&cTSUIGroupInfo_Destructor)))(object);
                });
            } else {
                Log("this " + N(s.Call<void *>(kGroupDeleting, uint32_t(how - 1)) == object));
            }
            if (how != 2) ::operator delete(object);
            Log("blocks " + N(int32_t(s.blocks)));
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "group destroyed " + N(how), logs[0], logs[1]);
    }
}

DIFF_TEST(GroupInfo_Compare, 0x6e7166)
{
    GroupsStands stands;
    const Entry kCompare{0x6e7166, 0, 11, Code(&I::Compare)};
    const std::vector<const char *> names{"", "a", "A", "b", "abc", "ABD", "abcd", "_", "z", "\xe9", "\xc9"};
    for (const char *a : names) {
        for (const char *b : names) {
            Both<GroupScene>(ctx, std::string("'") + a + "' to '" + b + "'", [&](GroupScene &s) {
                GroupScene other(ctx, s.side, s.direct);
                gScene = &s;
                s.info->mName.FromChar(a);
                other.info->mName.FromChar(b);
                Log("is " + N(s.Call<int8_t>(kCompare, other.object)));
                other.Finish(kGroupDeleting);
            });
        }
    }
    Both<GroupScene>(ctx, "to none", [&](GroupScene &s) { Log("is " + N(s.Call<int8_t>(kCompare, static_cast<void *>(nullptr)))); });
}

DIFF_TEST(GroupNeighborInfo_All, 0x6e7197)
{
    GroupsStands stands;
    const Entry kSetLast{0x6e95f7, 0, 19, Code(&P::SetLastName)}, kSetFull{0x6e95ef, 0, 20, Code(&P::SetFullName)},
        kSetLot{0x6e95ff, 0, 21, Code(&P::SetLotName)}, kCompare{0x6e7197, 0, 22, Code(&P::Compare)};
    Both<NeighborScene>(ctx, "fields", [&](NeighborScene &s) {
        s.Dump("new");
        const cRZString names[] = {cRZString("first name longer than the string"), cRZString("last"), cRZString("full"),
                                   cRZString("lot name longer than the string")};
        const auto given = [&](int i) { return static_cast<const cIGZString *>(&names[i]); };
        const auto offset = [&](void *of) { return N(int32_t(static_cast<uint8_t *>(of) - static_cast<uint8_t *>(s.object))); };
        s.Counted([&] { Log("first at " + offset(cc_test::CallSlot<void *>(s.object, 18, given(0)))); });
        Log("last at " + offset(s.Call<void *>(kSetLast, given(1))));
        Log("full at " + offset(s.Call<void *>(kSetFull, given(2))));
        Log("lot at " + offset(s.Call<void *>(kSetLot, given(3))));
        cc_test::CallSlot<void>(s.object, 14, 0x12345678u);
        cc_test::CallSlot<void>(s.object, 15, -9);
        cc_test::CallSlot<void>(s.object, 16, 1u);
        cc_test::CallSlot<void>(s.object, 17, 1u);
        s.Dump("set");
        Log(Hex(cc_test::CallSlot<uint32_t>(s.object, 6)) + " " + N(cc_test::CallSlot<int32_t>(s.object, 7)) + " " +
            N(cc_test::CallSlot<bool>(s.object, 8)) + N(cc_test::CallSlot<bool>(s.object, 9)));
        for (const unsigned slot : {10u, 11u, 12u, 13u}) Log(cc_test::CallSlot<cIGZString *>(s.object, slot)->ToChar());
    });
    for (const int how : {0, 1, 2}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            NeighborScene s(ctx, side, true);
            s.Counted([&] {
                for (cRZString *name : {&s.info->mFirstName, &s.info->mLastName, &s.info->mFullName, &s.info->mLotName})
                    name->FromChar("a name longer than the string's own room");
            });
            void *const object = s.object;
            if (how == 0) {
                using Destroy = void(__thiscall *)(void *);
                s.Counted([&] {
                    (side == 0 ? ctx.Original<Destroy>(0x6e699a)
                               : reinterpret_cast<Destroy>(const_cast<uint8_t *>(&cTSUIGroupNeighborInfo_Destructor)))(object);
                });
            } else {
                Log("this " + N(s.Call<void *>(kNeighborDeleting, uint32_t(how - 1)) == object));
            }
            if (how != 2) ::operator delete(object);
            Log("blocks " + N(int32_t(s.blocks)));
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "neighbour destroyed " + N(how), logs[0], logs[1]);
    }
    const std::vector<std::pair<const char *, const char *>> people{{"Ann", "Zed"}, {"ann", "zed"}, {"Bob", "Zed"},
                                                                    {"Ann", "Young"}, {"", ""},      {"", "Zed"},
                                                                    {"Zoe", "Abel"}};
    for (const auto &a : people) {
        for (const auto &b : people) {
            Both<NeighborScene>(ctx, std::string(a.first) + " " + a.second + " to " + b.first + " " + b.second,
                                [&](NeighborScene &s) {
                                    NeighborScene other(ctx, s.side, s.direct);
                                    gScene = &s;
                                    s.info->mFirstName.FromChar(a.first);
                                    s.info->mLastName.FromChar(a.second);
                                    other.info->mFirstName.FromChar(b.first);
                                    other.info->mLastName.FromChar(b.second);
                                    Log("is " + N(s.Call<int8_t>(kCompare, other.object)));
                                    other.Finish(kNeighborDeleting);
                                });
        }
    }
    Both<NeighborScene>(ctx, "to none",
                        [&](NeighborScene &s) { Log("is " + N(s.Call<int8_t>(kCompare, static_cast<void *>(nullptr)))); });
}

} // namespace manage_groups_test
