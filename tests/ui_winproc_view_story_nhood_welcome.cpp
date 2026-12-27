// Differential tests for nTSUI::cTSWinProcViewStoryNeighborhoodWelcome (lane 261226d; src/ui/), the window that welcomes
// the player to a neighbourhood with its story. The world: tests/ui_album_widgets_fx.h; how the sides are run and what is
// compared: tests/ui_clothing_dialogs_fx.h.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Where the window is and what a control shows are compared as they are in the end, not by the calls that lead there:
//    Init centres with SetAreaRect (0x6120f3), ours with MoveTo; Refresh gives the title its error text before the real one
//    (0x6124b4); the picture's notify flag is set before the picture is shown (0x6128cb), ours after.
//  - The text of an edit that is not shown: an album without entries leaves the title there (0x612668), ours nothing.
//  - Getters are not logged, so neither their number nor their order is compared (SelectEntry, 0x61298e, asks for the current
//    album and does nothing with it).
// Preconditions (the original reads through these unchecked): the album manager, the current album, the two labels and the
// script's controls and picture in Refresh and Init; the game state and the window manager in Show; the UI services in Init;
// a window no wider or taller than the main one (Init halves the difference as an unsigned number).
//
// The helpers these classes share, which nothing names by an RVA:
// testselect: src/ui/AlbumPictures.cpp

#include "ui_album_widgets_fx.h"

#include "ui/cTSWinProcLotInfoDialog.h"
#include "ui/cTSWinProcViewStoryNeighborhoodWelcome.h"

namespace clothing_test {
namespace {

using Welcome = nTSUI::cTSWinProcViewStoryNeighborhoodWelcome;
using WA = nTSUI::cTSWinProcViewStoryNeighborhoodWelcomeAdapters;

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cTSWinProcViewStoryNeighborhoodWelcome+0", Welcome::kOriginalVTable, &Welcome::OwnVTable},
    {"nTSUI::cTSWinProcViewStoryNeighborhoodWelcome+8", Welcome::kOriginalFaceVTable, &Welcome::OwnFaceVTable},
    {"nTSUI::cTSWinProcViewStoryNeighborhoodWelcome+c", Welcome::kOriginalMsgTarget2VTable, &Welcome::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr int kFace = 8, kHears = 0xc;
const Entry kConstructor{0x611be4, 0, -1, &nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Constructor};
const Entry kDeletingDestructor{0x611e19, 0, 5, Code(&WA::DeletingDestructor)};
const Entry kQueryInterface{0x61220f, 0, 0, Code(&WA::QueryInterface)};
const Entry kDoWinProcMessage{0x611f55, 0, 3, Code(&WA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x612b77, 0, 6, Code(&WA::OnGenMessage5)};
const Entry kOnGenMessage6{0x612c80, 0, 7, Code(&WA::OnGenMessage6)};
const Entry kOnCommand{0x612c62, 0, 13, Code(&WA::OnCommand)};
const Entry kInit{0x611fd6, kFace, 3, Code(&WA::Init)};
const Entry kShutdown{0x612b61, kFace, 4, Code(&WA::Shutdown)};
const Entry kHide{0x611fc4, kFace, 5, Code(&WA::Hide)};
const Entry kShow{0x6129a2, kFace, 6, Code(&WA::Show)};
const Entry kRefresh{0x61225c, kFace, 7, Code(&WA::Refresh)};
const Entry kSelectEntry{0x61298e, kFace, 8, Code(&WA::SelectEntry)};
const Entry kDoMessage{0x611e54, kHears, 3, Code(&WA::DoMessage)};
const Entry kClose{0x611e3b, 0, -1, Code(&WA::Close)};
const Entry kOnButton{0x612b83, 0, -1, Code(&WA::OnButton)};

constexpr uint32_t kClick = 0x287259f6;
constexpr uint32_t kPageLabelId = 0x2d0e41dc, kTitleLabelId = 0x2d0a8e57, kPictureId = 0x4d0a8d83, kEntryEditId = 0xcd0a8ef7;
constexpr uint32_t kPreviousId = 0x2d0a8f5a, kNextId = 0x2d0a8f55, kShowAlbumId = 0x0cb23b3c, kDoneId = 0x2d0a8c5f,
                   kCloseId = 0xcc800571;
constexpr uint32_t kQuit = 0x4beb45bb, kModeChange = 0xcdafda21, kResized = 0x8dde6e6f, kViewerClosed = 0x4cd707dd;
const char kHoodDirectory[] = "C:/a hood's own/Storytelling/";
const char kUserDirectory[] = "C:/a player's own/Storytelling/";

// fakes: cIGZWinText
struct LabelThing : Thing {
    WindowThing window;
    explicit LabelThing(const std::string &name) : Thing(name), window(name + ".win", 1)
    {
        faces[cIGZWinText::kIID] = this;
        Get(&cIGZWinText::GetWindow, [this] { return U(window.get()); });
        Get(&cIGZWinText::GetFontID, [](const uint32_t *a) {
            *reinterpret_cast<uint32_t *>(a[0]) = 0xf047;
            return 1u;
        });
    }
};

struct WelcomeScene : AlbumScene<Welcome> {
    LabelThing page{"page"}, title{"title"};
    Thing dialogs{"dialogs"}, lotInfo{"lotInfo"};
    EditThing *text;
    BitmapThing *picture;
    ButtonThing *previous, *next;
    cRZString hoodDirectory, userDirectory;
    bool hasWindowManager = true, hasDialogs = true, hasLotInfo = true;
    std::map<const WindowThing *, std::map<uint32_t, uint32_t>> flags;
    std::string pictureFlags;

    WelcomeScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        names[Face(kFace)] = "self+8";
        names[Face(kHears)] = "self+c";
        for (Thing *t : {static_cast<Thing *>(&page), static_cast<Thing *>(&title), static_cast<Thing *>(&page.window),
                         static_cast<Thing *>(&title.window), &dialogs, &lotInfo})
            Know(*t);
        hoodDirectory.FromChar(kHoodDirectory);
        userDirectory.FromChar(kUserDirectory);
        for (int i = 0; i < 3; ++i) a.NewEntry(a.album, "t|00000011_0000000" + N(i) + ".jpg");
        a.album.title.FromChar("a title");
        a.scaled.bounds = {};

        page.window.caption.FromChar("%d of %d");
        title.window.caption.FromChar("All about %s");
        window.parts[{kPageLabelId, cIGZWinText::kIID}] = &page;
        window.parts[{kTitleLabelId, cIGZWinText::kIID}] = &title;
        text = &a.NewEdit("text", kEntryEditId, window);
        text->Do(SlotOf(&cIGZWinTextEdit::SetText), 2, [this](const uint32_t *w) {
            text->text.FromChar((reinterpret_cast<const cIGZString *>(w[0])->ToChar() + ("|" + N(w[1] & 0xff))).c_str());
            return Answered<bool>(1);
        });
        picture = &NewBitmap("picture", kPictureId, window);
        picture->image = &a.mask;
        picture->window.width = 120;
        picture->window.height = 90;
        window.parts[{kPictureId, cIGZWinBitmap::kIID}] = picture;
        picture->Do(SlotOf(&cIGZWinBitmap::SetFlag), 2, [this](const uint32_t *w) {
            pictureFlags += Hex(w[0]) + "=" + N(w[1] & 0xff) + " ";
            return 0u;
        });
        previous = &NewButton("previous", kPreviousId, window);
        next = &NewButton("next", kNextId, window);
        window.parts[{kPreviousId, cIGZWinBtn::kIID}] = previous;
        window.parts[{kNextId, cIGZWinBtn::kIID}] = next;
        for (WindowThing *each : {&page.window, &title.window, &text->window, &picture->window, &previous->window, &next->window})
            KeepState(*each);
        // The position is compared as it is in the end.
        window.Do(SlotOf(&Win::SetAreaRect), 1, [this](const uint32_t *w) {
            int32_t area[4];
            std::memcpy(area, reinterpret_cast<const void *>(w[0]), sizeof area);
            window.left = area[0];
            window.top = area[1];
            window.width = area[2] - area[0];
            window.height = area[3] - area[1];
            return Answered<bool>(1);
        });
        window.Do(SlotOf(&Win::GetAreaPtr), 0, [this](const uint32_t *) { // its area in its parent
            const int32_t area[] = {window.left, window.top, window.left + window.width, window.top + window.height};
            std::memcpy(window.screen, area, sizeof area);
            return U(window.screen);
        });
        window.Do(SlotOf(&Win::MoveTo), 2, [this](const uint32_t *w) {
            window.left = int32_t(w[0]);
            window.top = int32_t(w[1]);
            return Answered<bool>(1);
        });

        a.manager.Spy(&cIAlbumManager::SelectContextAlbum, "SelectContextAlbum");
        a.manager.Get(&cIAlbumManager::GetNeighborhoodDirectory, [this] { return U(&hoodDirectory); });
        a.manager.Get(&cIAlbumManager::GetUserDirectory, [this] { return U(&userDirectory); });
        a.services.Get(&cITSUIServiceManager::GetService2, [this] { return hasDialogs ? U(dialogs.get()) : 0u; });
        dialogs.Get(&cITSUIDialogManager::GetLotInfoDialog, [this] { return hasLotInfo ? U(lotInfo.get()) : 0u; });
        lotInfo.Spy(&cITSWinProcLotInfoDialog::Close, "Close");
        framework.Do(5, 3, [this](const uint32_t *w) { // GetSystemService
            Thing *found = nullptr;
            if (w[0] == 0xa417445e && w[1] == 0x5a4 && hasWindowManager) found = &winMgr;
            if (w[0] == 0x0bd09b0b && w[1] == 0xebd09b07 && a.hasServices) found = &a.services;
            if (w[0] == cGZMessageServer2::kServiceId && w[1] == cIGZMessageServer2::kIid) found = &messages;
            if (found == nullptr) return Answered<bool>(0);
            found->HandOut(w[2]);
            return Answered<bool>(1);
        });
    }

    // A control's window: its caption, whether it is shown and its flags are state, printed by Fields.
    void KeepState(WindowThing &control)
    {
        WindowThing *const w = &control;
        a.Extend(control);
        a.visible[w] = false;
        control.Do(SlotOf(&Win::SetCaption), 1, [w](const uint32_t *words) {
            w->caption.FromChar(reinterpret_cast<const cIGZString *>(words[0])->ToChar());
            return Answered<bool>(1);
        });
        control.Do(SlotOf(&Win::SetFlag), 2, [this, w](const uint32_t *words) {
            flags[w][words[0]] = words[1] & 0xff;
            return 1u;
        });
        control.Get(&Win::SetVisible, [this, w](const uint32_t *words) { return a.visible[w] = (words[0] & 0xff) != 0, 1u; });
        control.Get(&Win::Hide, [this, w] { return a.visible[w] = false, 1u; });
    }
    std::string StateOf(const char *name, const WindowThing &control)
    {
        std::string line = std::string(" ") + name + "=\"" + control.caption.ToChar() + "\"" + (a.visible[&control] ? "shown" : "");
        for (const auto &[mask, on] : flags[&control]) line += " " + Hex(mask) + ":" + N(on);
        return line;
    }

    std::string AtModal() override { return "showing=" + N(d->mIsShowing); }
    std::string Fields() override
    {
        std::string line = "window=" + Tag(d->mWindow) + " script=" + RefText(d->mScriptWindow) + " controls=" +
                           RefText(d->mControls) + " manager=" + RefText(d->mManager) + " album=" + Tag(d->mAlbum) + " entry=" +
                           N(d->mEntryIndex) + " showing=" + N(d->mIsShowing) + " 15=" + N(d->mUnidentified15) + " 20=" +
                           TextOf(&d->mUnidentified20) + " 44=" + RefText(d->mUnidentified44) + " 48=" + RefText(d->mUnidentified48) +
                           " 54=" + RefText(d->mUnidentified54) + " mask=" + RefText(d->mPictureMask) + " labels=" +
                           RefText(d->mPageLabel) + "," + RefText(d->mTitleLabel) + " formats=" + TextOf(&d->mPageFormat) + "|" +
                           TextOf(&d->mTitleFormat) + " heard=";
        for (const uint32_t type : d->mHeardMessages) line += Hex(type) + " ";
        line += "at " + N(window.left) + "," + N(window.top) + "," + N(window.width) + "," + N(window.height);
        line += StateOf("page", page.window) + StateOf("title", title.window) + StateOf("text", text->window) +
                StateOf("picture", picture->window) + StateOf("previous", previous->window) + StateOf("next", next->window);
        if (flags[&text->window][1] != 0) line += std::string(" typed=") + text->text.ToChar(); // a narrowing
        return line + " flags " + pictureFlags;
    }

    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mScriptWindow = window.As<Win>();
        d->mControls = controls.As<cIGZScriptableControlSet>();
        d->mManager = a.manager.As<cIAlbumManager>();
        d->mPictureMask = a.mask.As<cIGZBuffer>();
        d->mPageLabel = page.As<cIGZWinText>();
        d->mTitleLabel = title.As<cIGZWinText>();
        d->mPageFormat.mString = "%d of %d";
        d->mTitleFormat.mString = "On %s";
    }
    std::string PicturePath(const char *directory, int entry) const
    {
        return std::string(directory) + "tsnapshot_00000011_0000000" + N(entry) + ".jpg";
    }
};

// The script makes the window and tells its procedure; both are the test's (tests/ui_clothing_dialogs_fx.cpp has the one for
// scripts that come without a procedure or with a thumbnail's).
bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure, cIGZScriptableControlSet **out,
                             bool screenSized)
{
    const InFake inFake;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + Tag(procedure) + "," + N(screenSized) + ")");
    gWorld->controls.HandOut(U(out));
    return true;
}

struct WelcomeStands {
    AlbumStands stands;
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadScript};
};

void Run(difftest::Context &ctx, const std::string &what, const std::function<void(WelcomeScene &)> &body)
{
    RunAlbum<WelcomeScene>(ctx, what, body);
}

// ---- The object -----------------------------------------------------------------------------------------------------

DIFF_TEST(StoryNeighborhoodWelcome_Lifetime, 0x611be4)
{
    WelcomeStands stands;
    Run(ctx, "constructed", [](WelcomeScene &s) {
        s.Dump("new");
        Expect(s, s.d->mHeardMessages.size() == 4, "it hears of four messages");
        LogTables(s, {{0, Welcome::kOriginalVTable}, {kFace, Welcome::kOriginalFaceVTable}, {kHears, Welcome::kOriginalMsgTarget2VTable}});
    });
    DestroyedByEither<WelcomeScene, Welcome>(
        ctx, 0x611cc1, &nTSUI_cTSWinProcViewStoryNeighborhoodWelcome_Destructor, kDeletingDestructor, [](WelcomeScene &s) {
            s.TakeAll();
            s.d->mUnidentified44 = s.a.font.As<cIGZUnknown>();
            s.d->mUnidentified48 = s.a.hoods.As<cIGZUnknown>();
            s.d->mUnidentified54 = s.a.defaults.As<cIGZUnknown>();
            for (cRZString *text : {&s.d->mUnidentified20, &s.d->mPageFormat, &s.d->mTitleFormat})
                text->mString = "a text that does not fit in the string itself";
        });
}

DIFF_TEST(StoryNeighborhoodWelcome_Create, 0x611f7e)
{
    WelcomeStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        WelcomeScene s(ctx, side, true);
        using Fn = nTSUI::cITSWinProcViewStoryNeighborhoodWelcome *(__cdecl *)();
        nTSUI::cITSWinProcViewStoryNeighborhoodWelcome *made = nullptr;
        s.Counted([&] { made = (side == 0 ? ctx.Original<Fn>(0x611f7e) : &Welcome::Create)(); });
        void *const object = reinterpret_cast<uint8_t *>(made) - kFace;
        const auto tables = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(object, 0), tables, Welcome::kOriginalVTable)) + " refs " +
            N(int32_t(vtpair::WordAt(object, 4))));
        s.Counted([&] {
            made->AddRef();
            made->Release();
        });
        s.Finish();
        logs[side] = gLog;
        gLog.clear();
    }
    SameLogs(ctx, "Create", logs[0], logs[1]);
}

DIFF_TEST(StoryNeighborhoodWelcome_QueryInterface, 0x61220f)
{
    WelcomeStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, uint32_t(nTSUI::cITSWinProcViewStoryNeighborhoodWelcome::kIid),
                               uint32_t(cIGZMessageTarget2::kMessageTarget2Iid), 0xdeadbeefu})
        Run(ctx, "iid " + Hex(iid), [&](WelcomeScene &s) { AskInterface(s, kQueryInterface, iid, {kFace, kHears}); });
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(StoryNeighborhoodWelcome_Init, 0x611fd6)
{
    WelcomeStands stands;
    for (int variant = 0; variant < 8; ++variant) {
        Run(ctx, "variant " + N(variant), [&](WelcomeScene &s) {
            if (variant == 1) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == 2) s.window.parts.erase({kPageLabelId, cIGZWinText::kIID});
            if (variant == 3) s.window.parts.erase({kTitleLabelId, cIGZWinText::kIID});
            if (variant == 4) s.a.hasManager = false;
            if (variant == 5) s.d->mControls = s.controls.As<cIGZScriptableControlSet>();
            if (variant == 6) {
                s.mainWindow.width = 1023;
                s.mainWindow.height = 768;
            }
            if (variant == 7) { // the controls go meanwhile: Init says whether they are there at its end (0x6121f0)
                s.picture->Do(SlotOf(&cIGZWinBitmap::GetImage), 2, [&s](const uint32_t *) {
                    s.d->mControls = nullptr;
                    return Answered<bool>(0);
                });
            }
            s.CallBool("Init", kInit);
            s.Dump("made");
            if (variant == 0) {
                Expect(s, Logged("LoadUIScript(0x49001030,null,self,1)") && Logged("host.SetWinProc(self)"), "the script makes it");
                Expect(s, Logged("messages.AddNotification(self+c,0x4cd707dd)"), "it hears of the viewer");
                Expect(s, s.window.left == 249 && s.window.top == 200, "it is in the middle");
                Expect(s, s.d->mPictureMask.Get() == s.a.mask.get() && TextOf(&s.d->mTitleFormat) == "All about %s", "parts are found");
            }
            if (variant == 5) Expect(s, !Logged("LoadUIScript"), "one window is enough");
            s.CallBool("again", kInit);
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
            s.Dump("gone");
        });
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_ComesAndGoes, 0x612c80)
{
    WelcomeStands stands;
    Run(ctx, "with everything", [](WelcomeScene &s) {
        s.TakeAll();
        s.d->mUnidentified44 = s.a.font.As<cIGZUnknown>();
        s.d->mUnidentified48 = s.a.hoods.As<cIGZUnknown>();
        s.d->mUnidentified54 = s.a.defaults.As<cIGZUnknown>();
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        s.Dump("gone");
        Expect(s, Logged("messages.RemoveNotification(self+c,0x4cd707dd)"), "it stops listening");
        s.CallBool("OnGenMessage5", kOnGenMessage5, s.oldParent.get(), &message);
        s.Dump("come");
    });
    Run(ctx, "with nothing", [](WelcomeScene &s) {
        WindowMessage message = Message(0);
        s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        s.Dump("gone");
        s.CallBool("OnGenMessage5", kOnGenMessage5, nullptr, &message);
    });
}

DIFF_TEST(StoryNeighborhoodWelcome_Shutdown, 0x612b61)
{
    WelcomeStands stands;
    for (int variant = 0; variant < 4; ++variant) {
        Run(ctx, "variant " + N(variant), [&](WelcomeScene &s) {
            if (variant != 1) s.TakeAll();
            if (variant == 2) s.window.parent = nullptr;
            if (variant == 3) s.window.Spy(&Win::Teardown, "Teardown", 0u);
            void *const face = s.Face(kFace);
            Log("window " + Tag(cc_test::CallSlot<void *>(face, 9)));
            Log("removed " + N(cc_test::CallSlot<bool>(face, 10))); // OnAlbumClosed (0x60f295, a folded body)
            s.CallBool("Shutdown", kShutdown);
            s.Dump("down");
            if (variant == 0) Expect(s, Logged("mainWindow.RemoveChild(window)") && Logged("window.Teardown"), "it is taken down");
        });
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_HideAndClose, 0x611fc4)
{
    WelcomeStands stands;
    for (const bool hasWindow : {true, false}) {
        Run(ctx, "window " + N(hasWindow), [&](WelcomeScene &s) {
            if (hasWindow) s.TakeAll();
            s.CallBool("Hide", kHide);
            s.CallVoid("Close", kClose);
            s.Dump("closed");
            if (hasWindow) Expect(s, Logged("window.Hide()") && Logged("EndModal(window,0x1)"), "its run ends");
        });
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_Show, 0x6129a2)
{
    WelcomeStands stands;
    for (const uint32_t mode : {0xabea28c7u, 0x0bea28c2u, 0x6d0a6f70u, 0x0c18069du, 0x0bec20c2u, 0xcc18134au, 0xcc181346u, 0u}) {
        Run(ctx, "in mode " + Hex(mode), [&](WelcomeScene &s) {
            s.TakeAll();
            s.a.mode = mode;
            s.CallBool("Show", kShow);
            s.Dump("shown");
            if (mode == 0xabea28c7u) {
                Expect(s, Logged("lotInfo.Close()") && Logged("messages.Send(0x8cdf154c)"), "the lot's dialog goes");
                Expect(s, Logged("winMgr.DoModal(window) showing=1") && !s.d->mIsShowing, "the window runs");
                Expect(s, Logged("messages.Post(0x4cd707dd)"), "the others hear that it is over");
            }
            if (mode == 0x6d0a6f70u) Expect(s, !Logged("DoModal"), "not now");
        });
    }
    for (int variant = 0; variant < 5; ++variant) {
        Run(ctx, "variant " + N(variant), [&](WelcomeScene &s) {
            s.TakeAll();
            if (variant == 0) s.d->mIsShowing = true;
            if (variant == 1) s.d->mScriptWindow = nullptr;
            if (variant == 2) s.a.hasServices = false;
            if (variant == 3) s.hasDialogs = false;
            if (variant == 4) s.hasLotInfo = false;
            s.CallBool("Show", kShow);
            s.Dump("shown");
        });
    }
}

// ---- What it is told ------------------------------------------------------------------------------------------------

DIFF_TEST(StoryNeighborhoodWelcome_DoWinProcMessage, 0x611f55)
{
    WelcomeStands stands;
    for (const uint32_t id : {uint32_t(WindowMessage::kKeyChar), uint32_t(WindowMessage::kKeyDown), 3u}) {
        for (const uint32_t param : {0x1bu, 0x41u, kClick}) {
            Run(ctx, "message " + Hex(id) + " " + Hex(param), [&](WelcomeScene &s) {
                s.TakeAll();
                WindowMessage message = Message(id, param, kShowAlbumId);
                s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
                s.Dump("told");
                Expect(s, Logged("EndModal(window,0x1)") == (id == uint32_t(WindowMessage::kKeyChar) && param == 0x1b), "Escape closes");
            });
        }
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_DoMessage, 0x611e54)
{
    WelcomeStands stands;
    for (const uint32_t type : {kQuit, kModeChange, kResized, kViewerClosed, 0x12345678u}) {
        for (int variant = 0; variant < 4; ++variant) {
            Run(ctx, "message " + Hex(type) + " variant " + N(variant), [&](WelcomeScene &s) {
                s.TakeAll();
                s.d->mIsShowing = variant != 1;
                s.window.width = variant == 3 ? 900 : 301; // wider than the main window
                if (variant == 2) (type == kResized ? s.hasMainWindow : s.a.visible[&s.window]) = false;
                Thing message("message");
                s.Know(message);
                message.Get(&cIGZMessage2::GetType, [type] { return type; });
                s.CallBool("DoMessage", kDoMessage, message.get());
                if (type == kResized && variant != 2) {
                    s.hasWindowManager = false;
                    s.window.left = 1;
                    s.CallBool("without a window manager", kDoMessage, message.get());
                }
                s.Dump("told");
                if (type == kModeChange) Expect(s, Logged("EndModal(window,0x1)"), "it closes");
                if (type == kViewerClosed) Expect(s, Logged("SetChildFlagNotify") == (variant != 2), "it shows the album anew");
                s.all.pop_back();
                s.names.erase(message.get());
            });
        }
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_OnCommand, 0x612c62)
{
    WelcomeStands stands;
    for (const uint32_t button : {kPreviousId, kNextId, kShowAlbumId, kDoneId, kCloseId, 0x1234u}) {
        Run(ctx, "button " + Hex(button), [&](WelcomeScene &s) {
            s.TakeAll();
            s.d->mAlbum = s.a.album.As<cIAlbum>();
            s.d->mEntryIndex = 1;
            WindowMessage message = Message(3, kClick, button);
            s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
            s.Dump("clicked");
            if (button == kPreviousId) Expect(s, s.d->mEntryIndex == 0, "the entry before");
            if (button == kNextId) Expect(s, s.d->mEntryIndex == 2, "the entry after");
            if (button == kShowAlbumId) Expect(s, Logged("messages.Send(0x2cbfccef)"), "the album is asked for");
            if (button == kDoneId || button == kCloseId) Expect(s, Logged("EndModal(window,0x1)"), "it closes");
            s.CallBool("OnButton", kOnButton, s.window.get(), &message);
            for (const uint32_t other : {0x1234u, kClick - 1, kClick + 1}) {
                message.param1 = other;
                s.CallBool("not a click", kOnCommand, s.window.get(), &message);
            }
            s.Dump("again");
        });
    }
}

// ---- What it shows --------------------------------------------------------------------------------------------------

DIFF_TEST(StoryNeighborhoodWelcome_SelectEntry, 0x61298e)
{
    WelcomeStands stands;
    for (const int32_t index : {0, 2, -7}) {
        Run(ctx, "entry " + N(index), [&](WelcomeScene &s) {
            s.TakeAll();
            s.d->mAlbum = s.a.album.As<cIAlbum>();
            s.CallBool("SelectEntry", kSelectEntry, index);
            s.Dump("selected");
            s.CallBool("Refresh", kRefresh);
            s.Dump("shown");
        });
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_Refresh, 0x61225c)
{
    WelcomeStands stands;
    for (size_t entries = 0; entries <= 3; ++entries) {
        for (const int32_t index : {-1, 0, 1, 2, 3}) {
            for (const bool sameAlbum : {true, false}) {
                Run(ctx, N(int64_t(entries)) + " entries at " + N(index) + " same " + N(sameAlbum), [&](WelcomeScene &s) {
                    s.TakeAll();
                    s.a.album.entries.resize(entries);
                    s.d->mAlbum = (sameAlbum ? s.a.album : s.a.otherAlbum).As<cIAlbum>();
                    s.d->mEntryIndex = index;
                    s.CallBool("Refresh", kRefresh);
                    s.Dump("shown");
                    Expect(s, s.d->mEntryIndex == std::clamp(sameAlbum ? index : 0, entries == 0 ? -1 : 0, int32_t(entries) - 1),
                           "the entry is one of the album's");
                    Expect(s, (s.flags[&s.next->window][2] != 0) == (s.d->mEntryIndex + 1 < int32_t(entries)), "there is a next one");
                });
            }
        }
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_RefreshTitle, 0x61225c)
{
    WelcomeStands stands;
    for (const char *title : {"a title", ""}) {
        for (int variant = 0; variant < 3; ++variant) {
            Run(ctx, std::string("title '") + title + "' variant " + N(variant), [&](WelcomeScene &s) {
                s.TakeAll();
                s.a.album.title.FromChar(title);
                if (variant == 1) s.a.hasHood = false;
                if (variant == 2) s.hasGameState = false;
                s.CallBool("Refresh", kRefresh);
                s.Dump("shown");
                if (title[0] != 0) Expect(s, Logged("ElideText(a title,0xf047,"), "the album's title");
                if (title[0] == 0 && variant == 0) Expect(s, Logged("ElideText(On the hood,"), "the neighbourhood's name");
                if (title[0] == 0 && variant != 0) Expect(s, TextOf(&s.title.window.caption) == "storytelling error", "no name");
            });
        }
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_RefreshPicture, 0x61225c)
{
    WelcomeStands stands;
    for (int variant = 0; variant < 8; ++variant) {
        Run(ctx, "variant " + N(variant), [&](WelcomeScene &s) {
            s.TakeAll();
            s.a.visible[&s.picture->window] = true;
            if (variant != 1 && variant != 2) s.a.NewPicture(s.PicturePath(kHoodDirectory, 0), 640, 480);
            if (variant != 0 && variant != 2) s.a.NewPicture(s.PicturePath(kUserDirectory, 0), 320, 240);
            if (variant == 4) s.d->mPictureMask = nullptr;
            if (variant == 5) s.a.album.entries[0]->snapshot.FromChar("");
            if (variant == 6) s.window.parts.erase({kPictureId, cIGZWinBitmap::kIID});
            if (variant == 7) s.a.album.entries.clear();
            s.CallBool("Refresh", kRefresh);
            s.Dump("shown");
            if (variant <= 1) Expect(s, Logged("picture.SetImage(scaled)") && s.a.visible[&s.picture->window], "the picture shows");
            if (variant == 2) Expect(s, !s.a.visible[&s.picture->window], "no picture shows");
        });
    }
}

DIFF_TEST(StoryNeighborhoodWelcome_RefreshWithout, 0x61225c)
{
    WelcomeStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        Run(ctx, "variant " + N(variant), [&](WelcomeScene &s) {
            s.TakeAll();
            if (variant == 0) s.d->mScriptWindow = nullptr;
            if (variant == 1) s.a.visible[&s.window] = false;
            if (variant == 2) s.hasWindowManager = false;
            if (variant == 3) s.hasMainWindow = false;
            if (variant == 4) s.window.parts.erase({kPreviousId, cIGZWinBtn::kIID});
            if (variant == 5) s.window.parts.erase({kNextId, cIGZWinBtn::kIID});
            if (variant == 6) s.window.parts.erase({kEntryEditId, cIGZWinTextEdit::kIID});
            s.CallBool("Refresh", kRefresh);
            s.Dump("shown");
            if (variant <= 1) Expect(s, !Logged("SetChildFlagNotify"), "nothing to show it in");
        });
    }
}

} // namespace
} // namespace clothing_test
