// Differential tests for the photo album dialogs (src/ui/cTSWinProcPhotoAlbumDialogs.h; lane 261226za): what the two do
// alike, the one that shows an album (cTSWinProcViewPhotoAlbum), and the constructor of the shots' bin that has a layout.
// The other one's own buttons are in tests/ui_winproc_photo_album_dialogs_making.cpp. The scenes:
// tests/ui_winproc_photo_album_dialogs_fx.h; how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h.
// The functions that are no slots run through the slots that call them: Close 0x70992d, Hide 0x709d84, LoadWindow 0x709fde and
// 0x70b470, RefillShots 0x70a768 and 0x70b772, ShowPicture 0x70a802, OnButton 0x70b038 and 0x70bae4.
// The bodies folded with other classes' (0x709921 AsObjectDialog, 0x1dff70 and 0x230120 GetState, 0x229b60 and 0x22fca0
// GetTarget, 0x6cb580 SetTarget, 0x6cb578 Accept and MarkClosed, the nop of slots 3 and 4) run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x7091f5: the constructor skips +0x24 (0x70924e) and the state, the target and the object (0x709270 goes from +0x60 to
//    +0x78); ours start at 0. The scenes put both sides at 0, and check ours.
//  - 0x70b168: as the other: +0x24 (0x70b1c1) and the last three words (0x70b1e9 sets +0x68, the last one it does).
//  - 0x70b5e9: getters are not logged, here (0x70b653 and 0x70b663 ask the target for its arguments, the high one first) and
//    everywhere else, so neither their number nor their order is compared.
//  - 0x709b82: 0x709bea asks the window with the focus unchecked, also when there is none; PhotoAlbums_EscapeWithoutFocus
//    has ours alone, which closes the dialog.
// Preconditions (the original uses these unchecked): the album manager and the album when the dialog is cancelled (0x709d2f
// and on), the target when the viewer is shown (0x70b62c), the window when it runs.

#include "ui_winproc_photo_album_dialogs_fx.h"

namespace clothing_test {
namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcCreatePhotoAlbum+0", Making::kOriginalVTable, &Making::OwnVTable},
    {"cTSWinProcCreatePhotoAlbum+8", Making::kOriginalMsgTarget2VTable, &Making::OwnMsgTarget2VTable},
    {"cTSWinProcCreatePhotoAlbum+c", Making::kOriginalObjectDialogVTable, &Making::OwnObjectDialogVTable},
    {"cTSWinProcCreatePhotoAlbum+10", Making::kOriginalFaceVTable, &Making::OwnFaceVTable},
    {"cTSWinProcViewPhotoAlbum+0", Viewing::kOriginalVTable, &Viewing::OwnVTable},
    {"cTSWinProcViewPhotoAlbum+8", Viewing::kOriginalMsgTarget2VTable, &Viewing::OwnMsgTarget2VTable},
    {"cTSWinProcViewPhotoAlbum+c", Viewing::kOriginalObjectDialogVTable, &Viewing::OwnObjectDialogVTable},
    {"cTSWinProcViewPhotoAlbum+10", Viewing::kOriginalFaceVTable, &Viewing::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// The two dialogs' slots, for the tests that run on both.
struct Slots {
    Entry queryInterface, doWinProcMessage, onGenMessage5, onGenMessage6, onCommand, doMessage, setTarget, bind, getState, show,
        accept, markClosed, getName, getTarget;
    uint32_t nameRva; // of the empty name that GetName makes; its guard follows it
};
template <class T> const Slots &SlotsOf();
template <> const Slots &SlotsOf<Making>()
{
    static const Slots slots{ProcSlot<Making>(0x70a0aa, 0),    ProcSlot<Making>(0x709b82, 3),  ProcSlot<Making>(0x70ac65, 6),
                             ProcSlot<Making>(0x70b0d4, 7),    ProcSlot<Making>(0x70b0b6, 13), HearsSlot<Making>(0x709a23, 3),
                             DialogSlot<Making>(0x70a576, 5),  DialogSlot<Making>(0x70a584, 6), DialogSlot<Making>(0x1dff70, 7),
                             DialogSlot<Making>(0x70a5cd, 8),  DialogSlot<Making>(0x709458, 9), DialogSlot<Making>(0x709458, 10),
                             DialogSlot<Making>(0x709cb0, 11), DialogSlot<Making>(0x229b60, 12), 0x10dde54};
    return slots;
}
template <> const Slots &SlotsOf<Viewing>()
{
    static const Slots slots{ProcSlot<Viewing>(0x70b53c, 0),    ProcSlot<Viewing>(0x70b393, 3),   ProcSlot<Viewing>(0x70b9ce, 6),
                             ProcSlot<Viewing>(0x70bb34, 7),    ProcSlot<Viewing>(0x70bb16, 13),  HearsSlot<Viewing>(0x70b30c, 3),
                             DialogSlot<Viewing>(0x6cb580, 5),  DialogSlot<Viewing>(0x70b5a0, 6), DialogSlot<Viewing>(0x230120, 7),
                             DialogSlot<Viewing>(0x70b5e9, 8),  DialogSlot<Viewing>(0x6cb578, 9), DialogSlot<Viewing>(0x6cb578, 10),
                             DialogSlot<Viewing>(0x70b416, 11), DialogSlot<Viewing>(0x22fca0, 12), 0x10dde88};
    return slots;
}

// Runs `body` with a scene of either dialog and its slots.
template <class Body> void RunBoth(difftest::Context &ctx, const std::string &what, Body body)
{
    RunDialog<MakingScene>(ctx, "making, " + what, [&](MakingScene &s) { body(s, SlotsOf<Making>()); });
    RunDialog<ViewingScene>(ctx, "viewing, " + what, [&](ViewingScene &s) { body(s, SlotsOf<Viewing>()); });
}
void RunViewing(difftest::Context &ctx, const std::string &what, const std::function<void(ViewingScene &)> &body)
{
    RunDialog<ViewingScene>(ctx, what, body);
}

template <class S> void LogDialogTables(S &s)
{
    using T = std::remove_pointer_t<decltype(s.d)>;
    LogTables(s, {{0, T::kOriginalVTable},
                  {kHears, T::kOriginalMsgTarget2VTable},
                  {kObjectDialog, T::kOriginalObjectDialogVTable},
                  {kOwnFace, T::kOriginalFaceVTable}});
}

// ---- The objects ----------------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbums_CreateFactory, 0x709c6a)
{
    MadeByFactory(ctx, 0x709c6a, &Making::Create, kOwnFace,
                  {{0, Making::kOriginalVTable}, {kOwnFace, Making::kOriginalFaceVTable}});
}
DIFF_TEST(PhotoAlbums_ViewFactory, 0x70b3d3)
{
    MadeByFactory(ctx, 0x70b3d3, &Viewing::Create, kOwnFace,
                  {{0, Viewing::kOriginalVTable}, {kOwnFace, Viewing::kOriginalFaceVTable}});
}

DIFF_TEST(PhotoAlbums_Lifetime, 0x7091f5)
{
    MakingStands stands;
    RunBoth(ctx, "constructed", [](auto &s, const Slots &) {
        s.Dump("new");
        LogDialogTables(s);
        Expect(s, !s.d->mHeardMessages.empty(), "it hears of messages");
    });
    const char kLong[] = "a text that does not fit in the string itself";
    DestroyedByEither<MakingScene, Making>(ctx, 0x7092ff, &cTSWinProcCreatePhotoAlbum_Destructor, ProcSlot<Making>(0x709436, 5),
                                           [&](MakingScene &s) {
                                               s.TakeAll();
                                               for (cRZString *text : {&s.d->mPicture, &s.d->mPictureName, &s.d->mMaterialName,
                                                                       &s.d->mTemplateMaterial, &s.d->mSubset})
                                                   text->mString = kLong;
                                           });
    DestroyedByEither<ViewingScene, Viewing>(ctx, 0x70b219, &cTSWinProcViewPhotoAlbum_Destructor, ProcSlot<Viewing>(0x70b2ed, 5),
                                             [&](ViewingScene &s) {
                                                 s.TakeAll();
                                                 s.d->mPicture.mString = kLong;
                                                 s.d->mUnidentified5c = s.host.As<cIGZUnknown>();
                                                 s.d->mUnidentified60.emplace_back(s.cursors.As<cIGZUnknown>());
                                                 s.d->mUnidentified60.emplace_back();
                                             });
}

DIFF_TEST(PhotoAlbums_QueryInterface, 0x70a0aa)
{
    MakingStands stands;
    for (const uint32_t iid : {1u, uint32_t(cIGZWinProc::kIid), uint32_t(cITSObjectDialog::kIID), uint32_t(cITSWinProcCreatePhotoAlbum::kIid),
                               uint32_t(cITSWinProcViewPhotoAlbum::kIid), uint32_t(cIGZMessageTarget2::kMessageTarget2Iid), 0xdeadbeefu}) {
        RunBoth(ctx, "iid " + Hex(iid), [&](auto &s, const Slots &slots) {
            AskInterface(s, slots.queryInterface, iid, {kHears, kObjectDialog, kOwnFace});
        });
    }
}

DIFF_TEST(PhotoAlbums_ObjectDialog, 0x70a584)
{
    MakingStands stands;
    for (int variant = 0; variant < 6; ++variant) {
        RunBoth(ctx, "variant " + N(variant), [&](auto &s, const Slots &slots) {
            s.d->mState = 7;
            if (variant != 1) s.CallVoid("SetTarget", slots.setTarget, s.target.get());
            Log("target " + Tag(s.template Call<void *>(slots.getTarget)) + " state " +
                N(s.template Call<uint32_t>(slots.getState)));
            s.d->mState = 7;
            if (variant == 3) s.hasObjects = false;
            if (variant == 4) s.objectFound = false;
            if (variant == 5) s.cells.Set(kCellGlobals, nullptr);
            s.CallVoid("Bind", slots.bind, variant == 2 ? nullptr : s.handle.get(), static_cast<const void *>(nullptr));
            s.Dump("bound");
            Expect(s, Logged("objects.FindObject(0xfffffffe)") == (variant == 0 || variant == 4), "the object is looked up");
            Expect(s, (Tag(s.d->mObject) == "boundObject") == (variant == 0), "and kept");
            s.CallVoid("Accept", slots.accept);
            Log("state " + N(s.template Call<uint32_t>(slots.getState)));
            s.d->mState = 7;
            s.CallVoid("MarkClosed", slots.markClosed);
            Log("state " + N(s.template Call<uint32_t>(slots.getState)));
            s.d->mState = 7;
            for (const int slot : {3, 4}) cc_test::CallSlot<void>(s.Face(kObjectDialog), slot, 0x1234u);
            Log("its dialog face at " + Hex(U(cc_test::CallSlot<void *>(s.Face(kOwnFace), 3)) - U(s.object)));
        });
    }
}

DIFF_TEST(PhotoAlbums_GetName, 0x709cb0)
{
    MakingStands stands;
    // The functions' statics and their guards, put back afterwards (never destroyed: their text is the empty one inside).
    uint8_t saved[2][0x24];
    const uint32_t names[] = {SlotsOf<Making>().nameRva, SlotsOf<Viewing>().nameRva};
    for (int i = 0; i < 2; ++i) std::memcpy(saved[i], ctx.image.At<uint8_t>(names[i]), sizeof saved[i]);
    RunBoth(ctx, "name", [](auto &s, const Slots &slots) {
        cRZString *const first = s.template Call<cRZString *>(slots.getName);
        cRZString *const second = s.template Call<cRZString *>(slots.getName);
        Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
    });
    for (int i = 0; i < 2; ++i) std::memcpy(ctx.image.At<uint8_t>(names[i]), saved[i], sizeof saved[i]);
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbums_Window, 0x70ac65)
{
    MakingStands stands;
    for (int variant = 0; variant < 4; ++variant) {
        RunBoth(ctx, "variant " + N(variant), [&](auto &s, const Slots &slots) {
            if (variant == 1) s.a.hasManager = false;
            if (variant == 2) s.window.parts.erase({kSnapshotsId, cIGZWinProcHost::kIID});
            if (variant == 3) s.window.parts.erase({kShotsId, cIGZWinProcHost::kIID});
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", slots.onGenMessage5, s.window.get(), &message);
            s.Dump("came");
            Expect(s, Logged("messages.AddNotification(self+8,0x8ca297e2)"), "it hears of the cancel tool");
            Expect(s, bool(s.d->mShots), "it has its shots");
            Log("layout " + N(static_cast<cTSWinProcAlbumShotsBin *>(s.d->mShots.Get())->mLayout));
            s.d->mAlbum = s.a.album.template As<cIAlbum>();
            s.Pick("tsnapshot_00000022_00000007.jpg");
            s.CallBool("OnGenMessage6", slots.onGenMessage6, s.window.get(), &message);
            s.Dump("went");
            Expect(s, Logged("window.DestroyWindow(shotsWindow)") == (variant != (s.ShotsControl() == kShotsId ? 3 : 2)),
                   "the shots go");
            Expect(s, s.d->mPicture.IsEmpty() && !s.d->mShots && !s.d->mWindow, "all of it goes");
        });
    }
    RunBoth(ctx, "goes without having come", [](auto &s, const Slots &slots) {
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage6", slots.onGenMessage6, s.window.get(), &message);
        s.Dump("went");
    });
}

DIFF_TEST(PhotoAlbums_Show, 0x70a5cd)
{
    MakingStands stands;
    for (int variant = 0; variant < 11; ++variant) {
        RunBoth(ctx, "variant " + N(variant), [&](auto &s, const Slots &slots) {
            const bool hasWindow = variant < 6;
            if (hasWindow) s.TakeAll();
            s.CallVoid("SetTarget", slots.setTarget, s.target.get());
            s.d->mIsShowing = variant == 1;
            if (variant == 2) s.cells.Set(kCellToolbar, nullptr);
            if (variant == 3) s.hasMainWindow = false;
            if (variant == 4) { // no window manager
                s.cells.Set(kCellWinMgr, nullptr);
                s.cells.Set(kCellSecondWinMgr, nullptr);
                s.framework.Do(5, 3, [](const uint32_t *) { return Answered<bool>(0); });
            }
            if (variant == 5) s.shots.thumbnail.clear();
            if (variant == 7) s.scriptLoads = false;
            if (variant == 8) s.scriptHasSet = false;
            if (variant == 9) s.scriptHasWindow = false;
            if (variant == 10) s.window.faces.erase(cIGZWinProcHost::kIID);
            s.CallBool("Show", slots.show);
            s.Dump("shown");
            const bool runs = variant < 7 && variant != 1 && variant != 4;
            Expect(s, Logged("winMgr.DoModal(window) showing=1 state=1") == runs, "the window runs");
            Expect(s, Logged("toolbar.PushPause") == (runs && variant != 2), "with the game paused");
            Expect(s, Logged("LoadUIScript") == !hasWindow, "a window is made once");
            if (runs) {
                Expect(s, Logged(s.ShotsControl() == kShotsId ? "manager.SelectAlbum(0x1a2b3c4d)" : "manager.SelectAlbum(0x90228011)"),
                       "the album is selected");
                Expect(s, Logged("window.MoveTo") == (variant != 3), "in the middle of the main window");
            }
            WindowMessage message = Message(0);
            if (variant == 6) s.CallBool("OnGenMessage6", slots.onGenMessage6, s.window.get(), &message);
            s.Dump("gone");
        });
    }
    // Without an album manager; the one that makes an album cannot do without its album.
    RunViewing(ctx, "without a manager", [](ViewingScene &s) {
        s.TakeAll();
        s.d->mManager = nullptr;
        s.d->mIsShowing = false;
        s.CallBool("Show", SlotsOf<Viewing>().show);
        s.Dump("shown");
        Expect(s, !Logged("SelectAlbum") && Logged("winMgr.DoModal(window)"), "it shows what it had");
    });
    RunViewing(ctx, "without shots", [](ViewingScene &s) {
        s.TakeAll();
        s.d->mShots = nullptr;
        s.d->mIsShowing = false;
        s.CallBool("Show", SlotsOf<Viewing>().show);
        s.Dump("shown");
        Expect(s, Logged("winMgr.DoModal(window)"), "it shows none");
    });
    RunDialog<MakingScene>(ctx, "without a manager, making", [](MakingScene &s) {
        s.TakeAll();
        s.d->mManager = nullptr;
        s.d->mIsShowing = false;
        s.CallBool("Show", SlotsOf<Making>().show);
        s.Dump("shown");
        Expect(s, !Logged("CreateGuid") && Logged("winMgr.DoModal(window)"), "it keeps the album it had");
    });
}

// ---- Keys, buttons and messages -------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbums_Keys, 0x709b82)
{
    MakingStands stands;
    for (const uint32_t id : {uint32_t(WindowMessage::kKeyDown), 3u, 0x1234u}) {
        for (const uint32_t key : {0x1bu, 0x41u}) {
            for (const bool inEdit : {false, true}) {
                RunBoth(ctx, "message " + Hex(id) + " key " + Hex(key) + " edit " + N(inEdit), [&](auto &s, const Slots &slots) {
                    s.TakeAll();
                    EditThing &edit = s.a.NewEdit("edit", 0x55, s.window);
                    edit.window.faces[cIGZWinTextEdit::kIID] = &edit;
                    s.a.focus = inEdit ? static_cast<Thing *>(&edit.window) : &s.window;
                    WindowMessage message = Message(id, key);
                    s.CallBool("DoWinProcMessage", slots.doWinProcMessage, s.window.get(), &message);
                    s.Dump("told");
                    const bool escapes = id == WindowMessage::kKeyDown && key == 0x1b;
                    const bool leaves = escapes && inEdit && s.ShotsControl() == kShotsId;
                    Expect(s, Logged("EndModal(window,0x1)") == (escapes && !leaves) && Logged("winMgr.SetFocus(window)") == leaves,
                           "Escape leaves the edit, or closes the dialog");
                });
            }
        }
    }
}

// The original reads through a null focus; ours closes the dialog.
DIFF_TEST(PhotoAlbums_EscapeWithoutFocus, 0x709b82)
{
    MakingStands stands;
    gLog.clear();
    MakingScene s(ctx, 1, true);
    s.TakeAll();
    s.a.focus = nullptr;
    WindowMessage message = Message(WindowMessage::kKeyDown, 0x1b);
    s.CallBool("DoWinProcMessage", SlotsOf<Making>().doWinProcMessage, s.window.get(), &message);
    if (!Logged("EndModal(window,0x1)")) ctx.Fail("the dialog does not close");
    s.Finish();
    gLog.clear();
}

DIFF_TEST(PhotoAlbums_Close, 0x70b0b6)
{
    MakingStands stands;
    RunBoth(ctx, "the close button", [](auto &s, const Slots &slots) {
        s.TakeAll();
        s.Click(slots.onCommand, kCloseButton);
        Expect(s, Logged("manager.SelectAlbum(0x0)") && Logged("EndModal(window,0x1)") && s.d->mState == 3 && !s.d->mIsShowing,
               "it closes, cancelled");
        Expect(s, Logged("manager.DeleteAlbum(0x11)") == (s.ShotsControl() == kShotsId), "a new album is thrown away");
    });
    RunBoth(ctx, "the close button, without a window", [](auto &s, const Slots &slots) {
        s.TakeAll();
        s.d->mWindow = nullptr;
        s.Click(slots.onCommand, kCloseButton);
        Expect(s, !Logged("window.Hide") && s.d->mIsShowing, "nothing is hidden");
    });
    RunBoth(ctx, "another button, and another command", [](auto &s, const Slots &slots) {
        s.TakeAll();
        s.Click(slots.onCommand, 0x1234);
        WindowMessage message = Message(3, 0x1000, kCloseButton);
        s.CallBool("OnCommand", slots.onCommand, s.window.get(), &message);
        Expect(s, !Logged("EndModal"), "it stays");
    });
}

DIFF_TEST(PhotoAlbums_Messages, 0x709a23)
{
    MakingStands stands;
    const uint32_t kPlace = 3;
    for (const uint32_t type : {0x8ca297e2u, 0x0977cae0u, 0xad6c1a20u, 0xcdecfa41u, 0x6d067282u, 0x8dde6e6fu, 0u}) {
        for (int variant = 0; variant < 4; ++variant) {
            RunBoth(ctx, "message " + Hex(type) + " variant " + N(variant), [&](auto &s, const Slots &slots) {
                s.TakeAll();
                s.a.NewPicture(std::string(kAlbumDirectory) + "msnapshot_00000022_00000005.jpg", 640, 480);
                s.a.NewPicture(std::string(kAlbumDirectory) + "tsnapshot_00000011_00000001.jpg", 640, 480);
                if (variant == 3 && s.ShotsControl() == kSnapshotsId) s.d->mShots = nullptr;
                s.Hear(slots.doMessage, type, variant == 2 ? nullptr : "mthumbnail_00000022_00000005.jpg",
                       variant == 1 ? nullptr : &kPlace);
                if (type == 0x8ca297e2u) Expect(s, Logged("EndModal(window,0x1)") && !Logged("SelectAlbum"), "it closes");
                if (type == 0xcdecfa41u && s.ShotsControl() == kSnapshotsId)
                    Expect(s, Logged("frame.SetImage(scaled)") == (variant != 3), "the viewer shows the picked shot");
                if (type == 0x0977cae0u && variant == 0 && s.ShotsControl() == kShotsId)
                    Expect(s, Logged("frame.SetImage(scaled)") && !Logged("bin.Clear"), "the picked snapshot is shown");
            });
        }
    }
    RunBoth(ctx, "another kind of message", [](auto &s, const Slots &slots) {
        s.TakeAll();
        s.CallBool("DoMessage", slots.doMessage, s.template New<Thing>("another message").get());
    });
}

// ---- The viewer's picture -------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbums_ShownShot, 0x70b78f)
{
    MakingStands stands;
    for (int variant = 0; variant < 6; ++variant) {
        RunViewing(ctx, "variant " + N(variant), [&](ViewingScene &s) {
            s.TakeAll();
            const std::string path = std::string(kAlbumDirectory) + "tsnapshot_00000011_00000001.jpg";
            if (variant != 1) s.a.NewPicture(path, 640, 480);
            if (variant == 2) s.window.parts.erase({kFrameBitmap, cIGZWinBitmap::kIID});
            if (variant == 3) static_cast<BitmapThing *>(s.window.parts[{kFrameBitmap, cIGZWinBitmap::kIID}])->image = nullptr;
            if (variant == 4) s.shots.thumbnail.clear();
            if (variant == 5) s.d->mAlbum = nullptr;
            s.Pick("another.jpg");
            s.Hear(SlotsOf<Viewing>().doMessage, 0xcdecfa41u);
            Expect(s, Logged("frame.SetImage(scaled)") == (variant == 0 || variant == 5), "the shot is shown");
            Expect(s, Logged("SetChildFlagNotify(window,0x4ded4ca8,0x1,0x0)") == (variant != 1 && variant != 4), "in its frame");
            if (variant == 0) Expect(s, TextOf(&s.d->mPicture) == path, "it is the picture");
        });
    }
}

DIFF_TEST(PhotoAlbums_ViewerWholeRun, 0x70b5e9)
{
    MakingStands stands;
    RunViewing(ctx, "whole run", [](ViewingScene &s) {
        const Slots &slots = SlotsOf<Viewing>();
        for (const char *const kind : {"thumbnail", "snapshot"})
            for (int i = 0; i < 4; ++i)
                s.a.NewPicture(kAlbumDirectory + std::string(1, "tmfn"[i]) + kind + "_00000011_0000000" + N(i) + ".jpg", 640, 480);
        s.CallVoid("SetTarget", slots.setTarget, s.target.get());
        s.CallVoid("Bind", slots.bind, s.handle.get(), static_cast<const void *>(nullptr));
        s.CallBool("Show", slots.show);
        s.Dump("shown");
        auto *const shots = static_cast<cTSWinProcAlbumShotsBin *>(s.d->mShots.Get());
        Expect(s, shots->mEntries.size() == 4 && !shots->mCells.empty(), "the album's shots are there");
        s.Counted([&] { static_cast<cITSWinProcAlbumShotsBin *>(shots)->Select(2); });
        s.Hear(slots.doMessage, 0xcdecfa41u);
        Expect(s, TextOf(&s.d->mPicture) == kAlbumDirectory + std::string("fsnapshot_00000011_00000002.jpg"), "one is looked at");
        s.Click(slots.onCommand, kCloseButton);
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage6", slots.onGenMessage6, s.window.get(), &message);
        s.Dump("gone");
    });
}

// ---- The shots' bin with a layout -----------------------------------------------------------------------------------

using Shots = cTSWinProcAlbumShotsBin;
struct ShotsScene : AlbumScene<Shots> {
    ShotsScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, {0x76194a, 0, -1, &cTSWinProcAlbumShotsBin_Constructor},
                     SlotEntry(0x761bbc, 0, 5, Shots::OwnVTable()))
    {
    }
    std::string Fields() override
    {
        return GridText(d) + " selected=" + N(d->mSelected) + " album=" + Hex(d->mAlbumId) + "," + RefText(d->mAlbum) +
               " layout=" + N(d->mLayout) + " entries=" + N(int64_t(d->mEntries.size())) + " 184=" +
               TextOf(&d->mUnidentified184);
    }
};

DIFF_TEST(ShotsBin_LayoutConstructor, 0x76187a)
{
    AlbumStands stands;
    for (const uint32_t layout : {uint32_t(Shots::kEditLayout), uint32_t(Shots::kViewLayout)}) {
        RunAlbum<ShotsScene>(ctx, "layout " + N(layout), [&](ShotsScene &s) {
            using Fn = void *(__thiscall *)(void *, uint32_t);
            // The scene's object made again, with the other constructor.
            s.Counted([&] {
                cc_test::CallSlot<void *>(s.object, 5, 0u);
                std::memset(s.object, 0xa7, Shots::kSize);
                const auto construct = s.side == 0
                                           ? s.ctx.Original<Fn>(0x76187a)
                                           : reinterpret_cast<Fn>(const_cast<uint8_t *>(&cTSWinProcAlbumShotsBin_LayoutConstructor));
                Log(construct(s.object, layout) == s.object ? "returns this" : "returns something else");
            });
            s.Dump("new");
            Expect(s, s.d->mLayout == layout && s.d->mSelected == Shots::kNoSelection, "it has the layout");
            LogTables(s, {{0, Shots::kOriginalVTable},
                          {8, Shots::kOriginalGridVTable},
                          {0xc, Shots::kOriginalMsgTargetVTable},
                          {0x160, Shots::kOriginalFaceVTable},
                          {0x164, Shots::kOriginalMsgTarget2VTable}});
        });
    }
}

} // namespace
} // namespace clothing_test
