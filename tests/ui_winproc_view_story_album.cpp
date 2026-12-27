// Differential tests for nTSUI::cTSWinProcViewStoryAlbum (lane 261223zp; src/ui/), the storytelling album's viewer. The
// world: tests/ui_album_widgets_fx.h; how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. Most cases
// give the viewer recording bins; those that make its window (ViewStoryAlbum_Window, _CreateViewWindow, _WholeRun) let each
// side make its own real ones, thumbnails included.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - Getters are not logged, so neither their number nor their order is compared (0x610055 asks the
//    album for its count a second time).
//  - The window tells an edit it was left with the game running: without the globals (0x60f556) or a game state (0x60f565) the
//    original answers false to the message, ours true; nothing else differs, and the runs compare everything but that answer.
//  - The holiday badges are compared by which are shown in the end (tests/ui_album_thumbnails.cpp, 0x762321 and 0x763f50).
//  - Pressing a button that is already as it is put is not compared: ShowSnapshots does the two owners' buttons twice
//    (0x610fc9, 0x610fd7).
// Preconditions (the original reads through these unchecked): the window with the focus when Escape is pressed (0x60f8b8;
// ViewStoryAlbum_EscapeWithoutFocus has ours alone), the shots' bin when the preview is updated (0x610ca6), the game
// state when the owner's name is looked up (0x611094, 0x6110f6), the window manager (0x610bc9), the message server
// (0x610170) and an album when an emptied title is left (0x60f654).
//
// The helpers these classes share, which nothing names by an RVA:
// testselect: src/ui/AlbumPictures.cpp

#include "ui_album_widgets_fx.h"

#include "ui/cTSWinProcViewStoryAlbum.h"

namespace clothing_test {
namespace {

using Viewer = nTSUI::cTSWinProcViewStoryAlbum;
using VA = nTSUI::cTSWinProcViewStoryAlbumAdapters;

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cTSWinProcViewStoryAlbum+0", Viewer::kOriginalVTable, &Viewer::OwnVTable},
    {"nTSUI::cTSWinProcViewStoryAlbum+8", Viewer::kOriginalFaceVTable, &Viewer::OwnFaceVTable},
    {"nTSUI::cTSWinProcViewStoryAlbum+c", Viewer::kOriginalMsgTarget2VTable, &Viewer::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr int kFace = 8, kHears = 0xc;
const Entry kConstructor{0x60e7b8, 0, -1, &nTSUI_cTSWinProcViewStoryAlbum_Constructor};
const Entry kDeletingDestructor{0x60e9df, 0, 5, Code(&VA::DeletingDestructor)};
const Entry kQueryInterface{0x60fb29, 0, 0, Code(&VA::QueryInterface)};
const Entry kDoWinProcMessage{0x60f44d, 0, 3, Code(&VA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x61141f, 0, 6, Code(&VA::OnGenMessage5)};
const Entry kOnGenMessage6{0x611af7, 0, 7, Code(&VA::OnGenMessage6)};
const Entry kOnCommand{0x611ad9, 0, 13, Code(&VA::OnCommand)};
const Entry kCreateViewWindow{0x60fa67, kFace, 5, Code(&VA::CreateViewWindow)};
const Entry kHide{0x60fa4d, kFace, 6, Code(&VA::Hide)};
const Entry kShow{0x6101cc, kFace, 7, Code(&VA::Show)};
const Entry kDoMessage{0x60f2c0, kHears, 3, Code(&VA::DoMessage)};
const Entry kClose{0x60edae, 0, -1, Code(&VA::Close)};
const Entry kOnButton{0x611812, 0, -1, Code(&VA::OnButton)};
const Entry kRefresh{0x610bb4, 0, -1, Code(&VA::Refresh)};
const Entry kShowAlbumPage{0x610465, 0, -1, Code(&VA::ShowAlbumPage)};
const Entry kShowBlogPage{0x6103cd, 0, -1, Code(&VA::ShowBlogPage)};
const Entry kShowTitle{0x61051c, 0, -1, Code(&VA::ShowTitle)};
const Entry kShowBlog{0x610337, 0, -1, Code(&VA::ShowBlog)};
const Entry kShowShot{0x610692, 0, -1, Code(&VA::ShowShot)};
const Entry kShowShotPicture{0x61098b, 0, -1, Code(&VA::ShowShotPicture)};
const Entry kShowPreview{0x610d1a, 0, -1, Code(&VA::ShowPreview)};
const Entry kUpdatePreview{0x610c77, 0, -1, Code(&VA::UpdatePreview)};
const Entry kRefillShots{0x61050f, 0, -1, Code(&VA::RefillShots)};
const Entry kShowSnapshots{0x610eff, 0, -1, Code(&VA::ShowSnapshots)};
const Entry kCurrentPage{0x60f947, 0, -1, Code(&VA::CurrentPage)};
const Entry kPictureKinds{0x60f9a5, 0, -1, Code(&VA::PictureKinds)};
const Entry kAddToAlbum{0x60e9fe, 0, -1, Code(&VA::AddToAlbum)};
const Entry kRemoveShot{0x60fb76, 0, -1, Code(&VA::RemoveShot)};
const Entry kDeleteSnapshot{0x60f023, 0, -1, Code(&VA::DeleteSnapshot)};
const Entry kThumbnailToSnapshot{0x60ee43, 0, -1, Code(&VA::ThumbnailToSnapshot)};
const Entry kSnapshotToThumbnail{0x60ef33, 0, -1, Code(&VA::SnapshotToThumbnail)};

constexpr uint32_t kClick = 0x287259f6;
constexpr uint32_t kEditChanged = 0x9b1552d8, kEditLeft = 0x9b1552d9, kEditEntered = 0x9b1552da;
constexpr uint32_t kSnapshotBinId = 0x6c855807, kOthersBinId = 0x6c855808, kShotsBinId = 0x4debc7e1, kBlogBinId = 0x0ded8b21;
constexpr uint32_t kTitleEditId = 0x2c8006c4, kTextEditId = 0x2c8006ca, kNoSnapshotsId = 0xcd869748;
constexpr uint32_t kYes = 0x5301814c;

// The bins the viewer talks to. fakes: cITSWinProcSnapshotBin
struct SnapshotBinThing : Thing {
    WindowThing window;
    uint32_t count = 2;
    std::string selected; // the thumbnail's name; none when empty
    explicit SnapshotBinThing(const std::string &name) : Thing(name), window(name + ".win", 1)
    {
        using Bin = cITSWinProcSnapshotBin;
        Spy(&Bin::SetAlbumId, "SetAlbumId");
        Spy(&Bin::Clear, "Clear");
        Spy(&Bin::Fill, "Fill");
        Get(&Bin::GetCount, [this] { return count; });
        Get(&Bin::GetWindow, [this] { return U(window.get()); });
        Spy(&Bin::ShowIndex, "ShowIndex");
        Spy(&Bin::SelectByName, "SelectByName");
        // Not a fake's body: what the caller's string allocates counts.
        On(SlotOf(&Bin::GetSelectedName), 1, [this](void *, const uint32_t *a) {
            if (!selected.empty()) reinterpret_cast<cIGZString *>(a[0])->FromChar(selected.c_str());
            return Answered<bool>(!selected.empty());
        });
    }
};
// fakes: cITSWinProcAlbumShotsBin
struct ShotsBinThing : Thing {
    WindowThing window{"shots.win", 1};
    int32_t selected = 1;
    AlbumThing &album;
    explicit ShotsBinThing(AlbumThing &listed) : Thing("shots"), album(listed)
    {
        using Bin = cITSWinProcAlbumShotsBin;
        Spy(&Bin::Refill, "Refill");
        Get(&Bin::GetWindow, [this] { return U(window.get()); });
        Get(&Bin::GetCount, [this] { return uint32_t(album.entries.size()); });
        Get(&Bin::GetSelected, [this] { return selected; });
        Spy(&Bin::Select, "Select", [this](const uint32_t *a) { return uint32_t(selected = int32_t(a[0])); });
    }
};
// fakes: cITSWinProcAlbumBlogBin
struct BlogBinThing : Thing {
    WindowThing window{"blog.win", 1};
    int32_t selected = 2;
    BlogBinThing() : Thing("blog")
    {
        using Bin = cITSWinProcAlbumBlogBin;
        Spy(&Bin::Refill, "Refill");
        Get(&Bin::GetWindow, [this] { return U(window.get()); });
        Get(&Bin::GetSelected, [this] { return selected; });
        Spy(&Bin::Select, "Select", [this](const uint32_t *a) { return uint32_t(selected = int32_t(a[0])); });
    }
};
// fakes: cIGZWinText
struct LabelThing : Thing {
    WindowThing window{"label.win", 1};
    LabelThing() : Thing("label")
    {
        Get(&cIGZWinText::GetWindow, [this] { return U(window.get()); });
        Spy(&cIGZWinText::SetCaption, "SetCaption");
    }
};
// A control that takes a bin as its window procedure. fakes: cIGZWinProcHost
struct BinControl {
    Thing host;
    WindowThing window;
    cIGZWinProc *procedure = nullptr;
    explicit BinControl(const std::string &name, uint32_t id) : host(name + "Host"), window(name + "Window", id) {}
};

struct ViewerScene : AlbumScene<Viewer> {
    SnapshotBinThing bin{"bin"}, othersBin{"othersBin"};
    ShotsBinThing shots{a.album};
    BlogBinThing blog;
    LabelThing label;
    EditThing *title, *text;
    ButtonThing *familyButton, *hoodButton;
    std::vector<std::unique_ptr<BinControl>> controlsOfBins;

    ViewerScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        names[Face(kFace)] = "self+8";
        names[Face(kHears)] = "self+c";
        for (Thing *t : {static_cast<Thing *>(&bin), static_cast<Thing *>(&othersBin), static_cast<Thing *>(&shots),
                         static_cast<Thing *>(&blog), static_cast<Thing *>(&label), static_cast<Thing *>(&bin.window),
                         static_cast<Thing *>(&othersBin.window), static_cast<Thing *>(&shots.window),
                         static_cast<Thing *>(&blog.window), static_cast<Thing *>(&label.window)})
            Know(*t);
        for (int i = 0; i < 4; ++i)
            a.NewEntry(a.album, std::string(1, "tmfn"[i]) + "|00000011_0000000" + N(i) + ".jpg");
        title = &a.NewEdit("title", kTitleEditId, window);
        text = &a.NewEdit("text", kTextEditId, window);
        window.parts[{kNoSnapshotsId, cIGZWinText::kIID}] = &label;
        familyButton = &NewButton("familyButton", Viewer::kFamilyPage, window);
        hoodButton = &NewButton("hoodButton", Viewer::kNeighborhoodPage, window);
        window.parts[{Viewer::kFamilyPage, cIGZWinBtn::kIID}] = familyButton;
        window.parts[{Viewer::kNeighborhoodPage, cIGZWinBtn::kIID}] = hoodButton;
        for (const uint32_t id : {0x8ded4cdbu, 0x6ded4cb5u, 0x2ded4c85u, 0x8dec0a98u, 0x6dec0a62u, 0x8ded2c0du}) {
            BitmapThing &bitmap = NewBitmap("bitmap" + Hex(id), id, window);
            bitmap.image = &a.mask;
            window.parts[{id, cIGZWinBitmap::kIID}] = &bitmap;
        }
        for (const auto &[name, id] : {std::pair{"bin", kSnapshotBinId}, {"others", kOthersBinId}, {"shots", kShotsBinId},
                                       {"blog", kBlogBinId}})
            NewBinControl(name, id);
        window.On(SlotOf(&Win::DestroyWindow), 1, [this](void *, const uint32_t *w) { return DestroyControl(w[0]); });
    }
    ~ViewerScene() override
    {
        const InFake inFake;
        controlsOfBins.clear();
    }

    void NewBinControl(const std::string &name, uint32_t id)
    {
        controlsOfBins.push_back(std::make_unique<BinControl>(name, id));
        BinControl &control = *controlsOfBins.back();
        Know(control.host);
        Know(control.window);
        a.Extend(control.window);
        control.window.parent = &window;
        control.window.width = 200;
        WindowThing &area = NewWindow(name + "Area", 0x1006, control.window);
        area.width = 130;
        area.height = 100;
        a.Extend(area);
        window.parts[{id, cIGZWinProcHost::kIID}] = &control.host;
        // Not a fake's body: what the bin allocates counts.
        control.host.On(SlotOf(&cIGZWinProcHost::SetWinProc), 1, [&control](void *, const uint32_t *args) {
            control.procedure = reinterpret_cast<cIGZWinProc *>(args[0]);
            Log(control.host.obj.label + ".SetWinProc");
            control.procedure->AddRef();
            WindowMessage message{};
            cc_test::CallSlot<bool>(control.procedure, 6, control.window.get(), &message);
            return Answered<bool>(1);
        });
    }
    // A window that goes tells its procedure and lets go of it.
    uint32_t DestroyControl(uint32_t which)
    {
        Log("window.DestroyWindow(" + Tag(reinterpret_cast<void *>(which)) + ")");
        for (const auto &control : controlsOfBins) {
            if (control->window.get() == reinterpret_cast<void *>(which)) LetGo(*control);
        }
        return Answered<bool>(1);
    }
    static void LetGo(BinControl &control)
    {
        cIGZWinProc *const procedure = std::exchange(control.procedure, nullptr);
        if (procedure == nullptr) return;
        WindowMessage message{};
        cc_test::CallSlot<bool>(procedure, 7, control.window.get(), &message);
        procedure->Release();
    }

    // A thumbnail's window, by the bin it is in.
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        uint32_t id = 0;
        for (WindowThing *at = parent; at != nullptr && at != &window; at = at->parent) id = at->id;
        if (id == kShotsBinId) {
            a.FillShotCell(cell);
        } else if (id == kBlogBinId) {
            a.FillBlogCell(cell);
        } else {
            a.FillSnapshotCell(cell);
        }
        return cell;
    }

    std::string AtModal() override { return "showing=" + N(d->mIsShowing) + " mode=" + N(d->mMode); }
    // A bin of the viewer's own has no name.
    std::string Fields() override
    {
        std::string line = "window=" + RefText(d->mWindow) + " manager=" + RefText(d->mManager) + " album=" + RefText(d->mAlbum) +
                           " showing=" + N(d->mIsShowing) + " mode=" + N(d->mMode) + " owner=" + N(d->mOwnerKind) + " picture=" +
                           TextOf(&d->mPicture) + "," + N(d->mPickedSnapshot) + " bins=" + RefText(d->mBin) + "," +
                           RefText(d->mOthersBin) + "," + (d->mShownBin.Get() == d->mBin.Get() ? "own" : "others") + "," +
                           RefText(d->mShownBin) + "," + RefText(d->mShots) + "," + RefText(d->mBlog) + " edits=" +
                           RefText(d->mTitleEdit) + "," + RefText(d->mTextEdit) + " 64=" + Hex(d->mUnidentified64) + " heard=";
        for (const uint32_t type : d->mHeardMessages) line += Hex(type) + " ";
        return line + a.StateText();
    }
    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mManager = a.manager.As<cIAlbumManager>();
        d->mAlbum = a.album.As<cIAlbum>();
        d->mBin = bin.As<cITSWinProcSnapshotBin>();
        d->mOthersBin = othersBin.As<cITSWinProcSnapshotBin>();
        d->mShownBin = d->mBin;
        d->mShots = shots.As<cITSWinProcAlbumShotsBin>();
        d->mBlog = blog.As<cITSWinProcAlbumBlogBin>();
        d->mTitleEdit = title->As<cIGZWinTextEdit>();
        d->mTextEdit = text->As<cIGZWinTextEdit>();
        d->mOwnerKind = Viewer::kFamilyAlbum;
        d->mMode = 3;
        d->mPickedSnapshot = 4;
    }
    void Pick(const std::string &fileName)
    {
        Counted([&] { d->mPicture.mString = kAlbumDirectory + fileName; });
    }
    void ComeUp()
    {
        WindowMessage message = Message(0);
        CallBool("OnGenMessage5", kOnGenMessage5, window.get(), &message);
    }
    void GoAway()
    {
        WindowMessage message = Message(0);
        CallBool("OnGenMessage6", kOnGenMessage6, window.get(), &message);
    }
    void Click(uint32_t button)
    {
        WindowMessage message = Message(3, kClick, button);
        CallBool(("OnCommand " + Hex(button)).c_str(), kOnCommand, window.get(), &message);
        Dump("clicked");
    }
};

void RunViewer(difftest::Context &ctx, const std::string &what, const std::function<void(ViewerScene &)> &body)
{
    RunAlbum<ViewerScene>(ctx, what, [&body](ViewerScene &s) {
        body(s);
        s.Counted([&s] {
            for (const auto &control : s.controlsOfBins) ViewerScene::LetGo(*control);
        });
    });
}

// ---- The object -----------------------------------------------------------------------------------------------------

DIFF_TEST(ViewStoryAlbum_Lifetime, 0x60e7b8)
{
    AlbumStands stands;
    RunViewer(ctx, "constructed", [](ViewerScene &s) {
        s.Dump("new");
        Expect(s, s.d->mHeardMessages.size() == 7, "it hears of seven messages");
        LogTables(s, {{0, Viewer::kOriginalVTable}, {kFace, Viewer::kOriginalFaceVTable}, {kHears, Viewer::kOriginalMsgTarget2VTable}});
    });
    DestroyedByEither<ViewerScene, Viewer>(ctx, 0x60e8a7, &nTSUI_cTSWinProcViewStoryAlbum_Destructor, kDeletingDestructor,
                                           [](ViewerScene &s) {
                                               s.TakeAll();
                                               s.d->mPicture.mString = "a path that does not fit in the string itself";
                                           });
}

DIFF_TEST(ViewStoryAlbum_Create, 0x60f904)
{
    AlbumStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        ViewerScene s(ctx, side, true);
        using Fn = nTSUI::cITSWinProcViewStoryAlbum *(__cdecl *)();
        nTSUI::cITSWinProcViewStoryAlbum *made = nullptr;
        s.Counted([&] { made = (side == 0 ? ctx.Original<Fn>(0x60f904) : &Viewer::Create)(); });
        void *const object = reinterpret_cast<uint8_t *>(made) - kFace;
        const auto tables = side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("table " + N(vtpair::IsTableOf(vtpair::WordAt(object, 0), tables, Viewer::kOriginalVTable)) + " refs " +
            N(int32_t(vtpair::WordAt(object, 4))) + " mode " + N(made->GetMode()));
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

DIFF_TEST(ViewStoryAlbum_QueryInterface, 0x60fb29)
{
    AlbumStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, uint32_t(nTSUI::cITSWinProcViewStoryAlbum::kIid),
                               uint32_t(cIGZMessageTarget2::kMessageTarget2Iid), 0xdeadbeefu})
        RunViewer(ctx, "iid " + Hex(iid), [&](ViewerScene &s) { AskInterface(s, kQueryInterface, iid, {kFace, kHears}); });
}

DIFF_TEST(ViewStoryAlbum_Face, 0x60fa4d)
{
    AlbumStands stands;
    for (const int variant : {0, 1, 2}) {
        RunViewer(ctx, "variant " + N(variant), [&](ViewerScene &s) {
            if (variant != 1) s.TakeAll();
            if (variant == 2) s.window.parent = nullptr;
            void *const face = s.Face(kFace);
            cc_test::CallSlot<void>(face, 3, 2u); // SetMode
            Log("mode " + N(cc_test::CallSlot<uint32_t>(face, 4)) + " 64 " + N(cc_test::CallSlot<bool>(face, 8, 0x1234u)) +
                " window " + Tag(cc_test::CallSlot<void *>(face, 9)));
            Log("removed " + N(cc_test::CallSlot<bool>(face, 10))); // RemoveWindow (0x60f295, a folded body)
            s.d->mIsShowing = true;
            s.CallBool("Hide", kHide);
            s.Dump("hidden");
            if (variant == 0) Expect(s, Logged("mainWindow.RemoveChild(window)") && !s.d->mIsShowing, "it is taken out");
        });
    }
}

// ---- The window -----------------------------------------------------------------------------------------------------

DIFF_TEST(ViewStoryAlbum_Window, 0x61141f)
{
    AlbumStands stands;
    for (int variant = 0; variant < 6; ++variant) {
        RunViewer(ctx, "variant " + N(variant), [&](ViewerScene &s) {
            if (variant == 1) s.a.hasManager = false;
            if (variant == 2) s.window.parts.erase({kTitleEditId, cIGZWinTextEdit::kIID});
            if (variant == 3) s.window.parts.erase({kTextEditId, cIGZWinTextEdit::kIID});
            if (variant == 4)
                for (const uint32_t id : {kSnapshotBinId, kShotsBinId}) s.window.parts.erase({id, cIGZWinProcHost::kIID});
            if (variant == 5)
                for (const uint32_t id : {kOthersBinId, kBlogBinId}) s.window.parts.erase({id, cIGZWinProcHost::kIID});
            s.ComeUp();
            s.Dump("came");
            if (variant == 0) {
                Expect(s, s.d->mBin && s.d->mOthersBin && s.d->mShots && s.d->mBlog && s.d->mShownBin.Get() == s.d->mBin.Get(), "it has its bins");
                Expect(s, Logged("messages.AddNotification(self+c,0x977cae0)"), "it hears of picked snapshots");
                Expect(s, Logged("title.SetFlagBits(0x800)"), "the edits are prepared");
            }
            Log("rows " + N(static_cast<cTSWinProcSnapshotBin *>(s.d->mBin.Get())->mGridRows) + " " +
                N(static_cast<cTSWinProcSnapshotBin *>(s.d->mOthersBin.Get())->mGridRows));
            s.Pick("tsnapshot_00000022_00000007.jpg");
            s.GoAway();
            s.Dump("went");
            if (variant == 0)
                Expect(s, Logged("window.DestroyWindow(blogWindow)") && Logged("messages.RemoveNotification(self+c,0x977cae0)"),
                       "all of it goes");
        });
    }
    RunViewer(ctx, "goes without having come", [](ViewerScene &s) { s.GoAway(); });
}

DIFF_TEST(ViewStoryAlbum_CreateViewWindow, 0x60fa67)
{
    AlbumStands stands;
    for (int variant = 0; variant < 8; ++variant) {
        RunViewer(ctx, "variant " + N(variant), [&](ViewerScene &s) {
            if (variant == 1) s.scriptLoads = false;
            if (variant == 2) s.scriptHasSet = false;
            if (variant == 3) s.scriptHasWindow = false;
            if (variant == 4) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == 5) s.hostAnswer = false;
            if (variant == 6) s.window.parent = nullptr;
            void *made = nullptr;
            s.CallBool("CreateViewWindow", kCreateViewWindow, variant == 7 ? nullptr : &made);
            auto *const controls = static_cast<cIGZScriptableControlSet *>(made);
            Log("controls " + Tag(controls));
            s.Dump("made");
            if (controls != nullptr) controls->Release();
            if (variant == 0) {
                Expect(s, Logged("LoadUIScript(0xc7fe4bf,null,null,1)") && s.d->mWindow, "the script makes the window");
                Expect(s, Logged("mainWindow.RemoveChild(window)"), "which is taken out of its parent");
            }
        });
    }
}

DIFF_TEST(ViewStoryAlbum_ShowAndClose, 0x6101cc)
{
    AlbumStands stands;
    for (const uint32_t mode : {0x0bea28c2u, 0xabea28c7u, 0xabea28c4u, 0xabea28c5u, 0xabea28c6u, 0xabea28c1u, 0xabea28c8u, 0u}) {
        RunViewer(ctx, "in mode " + Hex(mode), [&](ViewerScene &s) {
            s.TakeAll();
            s.a.mode = mode;
            s.d->mOwnerKind = Viewer::kNoOwner;
            s.CallBool("Show", kShow);
            s.Dump("shown");
            Expect(s, Logged("winMgr.DoModal(window) showing=1 mode=3"), "the window runs");
            if (mode == 0xabea28c7u) Expect(s, s.d->mOwnerKind == Viewer::kNeighborhoodAlbum, "a neighbourhood's album");
        });
    }
    for (int variant = 0; variant < 4; ++variant) {
        RunViewer(ctx, "variant " + N(variant), [&](ViewerScene &s) {
            s.TakeAll();
            if (variant == 0) s.d->mWindow = nullptr;
            if (variant == 1) s.d->mIsShowing = true;
            if (variant == 2) s.d->mManager = nullptr;
            if (variant == 3) s.a.hasCurrentAlbum = false;
            s.CallBool("Show", kShow);
            s.Dump("shown");
            s.CallVoid("Close", kClose);
            s.Dump("closed");
            Expect(s, Logged("messages.Post(0x4cd707dd)"), "the manager is told");
        });
    }
}

DIFF_TEST(ViewStoryAlbum_DoWinProcMessage, 0x60f44d)
{
    AlbumStands stands;
    for (const uint32_t key : {0x1bu, 0x41u}) {
        for (const int focused : {0, 1, 2}) {
            if (key == 0x1b && focused == 0) continue; // a precondition (0x60f8b8)
            RunViewer(ctx, "key " + Hex(key) + " focus " + N(focused), [&](ViewerScene &s) {
                s.TakeAll();
                s.text->window.faces[cIGZWinTextEdit::kIID] = s.text;
                s.a.focus = focused == 0 ? nullptr : focused == 1 ? static_cast<Thing *>(&s.text->window) : &s.window;
                WindowMessage message = Message(WindowMessage::kKeyDown, key);
                s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
                s.Dump("told");
                if (key == 0x1b)
                    Expect(s, Logged("EndModal(window,0x1)") == (focused != 1) && Logged("winMgr.SetFocus(window)") == (focused == 1),
                           "Escape leaves the edit first");
            });
        }
    }
    for (const uint32_t id : {kEditChanged, kEditLeft, kEditEntered, 3u}) {
        for (const int edit : {0, 1, 2}) {
            for (int variant = 0; variant < 9; ++variant) {
                RunViewer(ctx, "message " + Hex(id) + " of " + N(edit) + " variant " + N(variant), [&](ViewerScene &s) {
                    s.TakeAll();
                    EditThing &from = edit == 0 ? *s.title : *s.text;
                    from.text.FromChar(variant == 0 ? "what is typed" : variant == 1 ? "T169,34 %s" : "");
                    if (variant == 3) s.d->mAlbum = nullptr;
                    if (variant == 4) s.d->mShots = nullptr;
                    if (variant == 5) s.d->mOwnerKind = Viewer::kNeighborhoodAlbum;
                    if (variant == 6) s.a.smiths.kind = 2;
                    if (variant == 7) s.a.activeFamily = nullptr;
                    if (variant == 8) s.hasGameState = false;
                    if (variant == 3 && id == kEditLeft && edit == 0) return; // a precondition (0x60f654)
                    WindowMessage message = Message(id, edit == 2 ? 0x1234u : U(from.get()));
                    Log("begins");
                    const bool answer = s.Call<bool>(kDoWinProcMessage, static_cast<void *>(s.window.get()), &message);
                    if (variant != 8) Log("answers " + N(answer)); // a narrowing
                    s.Dump("told");
                    if (id == kEditChanged && edit == 0 && variant == 0)
                        Expect(s, Logged("album.SetTitle(what is typed)"), "the album gets the title");
                    if (id == kEditChanged && edit == 1 && variant == 2)
                        Expect(s, Logged("entry1.SetText(T169,34 %s)"), "an empty text is the placeholder");
                    if (id == kEditEntered && edit == 1 && variant == 1)
                        Expect(s, Logged("text.SetText(\"\""), "the placeholder goes when the player types");
                    if (id == kEditLeft && edit == 0 && variant == 2)
                        Expect(s, Logged("album.SetTitle(T22,8 the Smiths)"), "the title is made of the family's name");
                });
            }
        }
    }
}

// The original reads through a null focus; ours closes the viewer.
DIFF_TEST(ViewStoryAlbum_EscapeWithoutFocus, 0x60f44d)
{
    AlbumStands stands;
    gLog.clear();
    ViewerScene s(ctx, 1, true);
    s.TakeAll();
    s.a.focus = nullptr;
    WindowMessage message = Message(WindowMessage::kKeyDown, 0x1b);
    s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
    if (!Logged("EndModal(window,0x1)")) ctx.Fail("the viewer does not close");
    s.Finish();
    gLog.clear();
}

// ---- Its buttons and messages ---------------------------------------------------------------------------------------

DIFF_TEST(ViewStoryAlbum_OnButton, 0x611812)
{
    AlbumStands stands;
    for (const uint32_t button :
         {0x0c8006a7u, 0x0cb23b3cu, 0x2c8006b9u, 0x2c8006bcu, 0x6d4898ddu, 0x2d6be6d1u, 0x4c86a43cu, 0x4c86a436u, 0x2d6be6d2u,
          0xacdc2000u, 0xacdc2001u, 0xacdc2002u, 0xacdc2003u, 0x6cb795ecu, 0xacb79625u, 0x2c8006bfu, 0x6cd88190u, 0x4ded8b79u,
          0xecbce67fu, 0xcc800571u, 0x1234u}) {
        for (int variant = 0; variant < 7; ++variant) {
            RunViewer(ctx, "button " + Hex(button) + " variant " + N(variant), [&](ViewerScene &s) {
                s.TakeAll();
                s.dialogAnswer = kYes;
                s.a.pressed = {button};
                if (variant == 1) s.d->mMode = 2, s.a.album.style = 1;
                if (variant == 2) s.shots.selected = 3;
                if (variant == 3) s.shots.selected = -1;
                const bool usesAlbum = button == 0x0cb23b3c && s.d->mMode == 2;
                if (variant == 4 && !usesAlbum) s.d->mAlbum = nullptr;
                if (variant == 5) s.d->mManager = nullptr;
                if (variant == 6 && (button == 0x6cb795ec || button == 0xacb79625)) s.d->mShots = nullptr;
                s.Pick("tsnapshot_00000011_00000007.jpg");
                s.Click(button);
                WindowMessage message = Message(3, 0, button);
                s.CallBool("OnButton", kOnButton, s.window.get(), &message);
                s.Dump("pressed");
                if (variant != 0) return;
                if (button == 0x2d6be6d2u) Expect(s, s.d->mShownBin.Get() == s.d->mOthersBin.Get() && Logged("bin.Clear()"), "the other bin");
                if (button == 0x6cb795ecu) Expect(s, Logged("shots.Select(0x2)"), "the next shot");
                if (button == 0xacb79625u) Expect(s, Logged("shots.Select(0x0)"), "the previous shot");
                if (button == 0x2c8006bcu) Expect(s, s.a.album.style == 1 && s.d->mMode == 2, "it is a blog now");
            });
        }
    }
    RunViewer(ctx, "another command", [](ViewerScene &s) {
        s.TakeAll();
        WindowMessage message = Message(3, 0x1000, 0xcc800571);
        s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
    });
}

DIFF_TEST(ViewStoryAlbum_DoMessage, 0x60f2c0)
{
    AlbumStands stands;
    for (const uint32_t type : {0x0977cae0u, 0xad6c1a20u, 0xcdecfa41u, 0x8ca297e2u, 0xcdafda21u, 0x6d067282u, 0x8dde6e6fu, 0u}) {
        for (int variant = 0; variant < 4; ++variant) {
            RunViewer(ctx, "message " + Hex(type) + " variant " + N(variant), [&](ViewerScene &s) {
                s.TakeAll();
                s.a.pressed = {Viewer::kAllPage};
                cRZAutoRefCount<cRZMessage2Standard> message;
                {
                    const InFake inFake;
                    message = nTSUI::album::NewMessage(type);
                    const cRZAutoRefCount<cRZString> name(new cRZString("mthumbnail_00000022_00000005.jpg"));
                    if (variant != 1) message->SetData1(3);
                    if (variant != 2) message->SetString(name.Get());
                }
                void *heard = static_cast<cIGZMessage2 *>(message.Get());
                if (variant == 3) heard = s.New<Thing>("another message").get();
                s.CallBool("DoMessage", kDoMessage, heard);
                s.Dump("heard");
                if (type == 0x0977cae0u && variant == 0)
                    Expect(s, TextOf(&s.d->mPicture) == kAlbumDirectory + std::string("msnapshot_00000022_00000005.jpg") &&
                                  s.d->mPickedSnapshot == 3,
                           "the snapshot of the picked thumbnail is the picture");
                const InFake inFake;
                message = nullptr;
            });
        }
    }
}

// ---- What it shows --------------------------------------------------------------------------------------------------

DIFF_TEST(ViewStoryAlbum_Pages, 0x610bb4)
{
    AlbumStands stands;
    const std::pair<const char *, const Entry *> pages[] = {
        {"Refresh", &kRefresh}, {"ShowAlbumPage", &kShowAlbumPage}, {"ShowBlogPage", &kShowBlogPage}, {"ShowBlog", &kShowBlog},
        {"ShowShot", &kShowShot}, {"RefillShots", &kRefillShots}};
    for (const auto &[name, entry] : pages) {
        for (int variant = 0; variant < 11; ++variant) {
            RunViewer(ctx, std::string(name) + " variant " + N(variant), [&, name = name, entry = entry](ViewerScene &s) {
                s.TakeAll();
                s.a.pressed = {Viewer::kFamilyPage};
                if (variant == 1) s.a.album.entries.clear(), s.shots.selected = -1;
                if (variant == 2) s.d->mAlbum = nullptr;
                if (variant == 3) s.d->mManager = nullptr;
                if (variant == 4 && entry != &kRefresh) s.d->mShots = nullptr;
                if (variant == 5) s.shots.selected = -1;
                if (variant == 6) s.shots.selected = 3;
                if (variant == 7) s.a.album.entries[1]->text.FromChar("");
                if (variant == 8) s.a.album.entries[1]->snapshot.FromChar("");
                if (variant == 9) s.d->mTextEdit = nullptr, s.d->mBlog = nullptr;
                if (variant == 10) s.shots.selected = 9;
                s.a.NewPicture(std::string(kAlbumDirectory) + "msnapshot_00000011_00000001.jpg", 640, 480);
                s.CallVoid(name, *entry);
                s.Dump("shown");
                if (variant == 0 && entry == &kShowShot)
                    Expect(s, Logged("bitmap0x8ded4cdb.SetImage(scaled)") && Logged("text.SetText(\"text of entry1\""), "the shot");
                if (variant == 7 && entry == &kShowShot)
                    Expect(s, Logged("text.SetText(\"T169,34 %s\""), "an entry without a text has a placeholder");
            });
        }
    }
}

DIFF_TEST(ViewStoryAlbum_ShowTitle, 0x61051c)
{
    AlbumStands stands;
    for (int variant = 0; variant < 12; ++variant) {
        for (const bool hasTitle : {true, false}) {
            RunViewer(ctx, "variant " + N(variant) + " title " + N(hasTitle), [&](ViewerScene &s) {
                s.TakeAll();
                if (hasTitle) s.a.album.title.FromChar("a title");
                if (variant == 1) s.d->mTitleEdit = nullptr;
                if (variant == 2) s.d->mManager = nullptr;
                if (variant == 3) s.d->mAlbum = nullptr;
                if (variant == 4) s.cells.Set(kCellGlobals, nullptr);
                if (variant == 5) s.hasGameState = false;
                if (variant >= 6 && variant <= 7) s.d->mOwnerKind = Viewer::kNeighborhoodAlbum;
                if (variant == 7) s.a.hasHood = false;
                if (variant == 8) s.a.activeFamily = nullptr;
                if (variant == 9) s.a.smiths.kind = 2;
                if (variant == 10) s.d->mOwnerKind = Viewer::kNoOwner;
                if (variant == 11) s.a.activeFamily = &s.a.joneses;
                s.CallVoid("ShowTitle", kShowTitle);
                if (variant == 6 && !hasTitle) Expect(s, Logged("title.SetText(\"T132,15 the hood\""), "the neighbourhood's");
                if (variant == 9 && !hasTitle) Expect(s, Logged("title.SetText(\"T200,1 the Smiths\""), "a special family's");
            });
        }
    }
}

DIFF_TEST(ViewStoryAlbum_Pictures, 0x610d1a)
{
    AlbumStands stands;
    for (const int32_t width : {128, 399, 400, 599, 600, 800}) {
        for (int variant = 0; variant < 5; ++variant) {
            RunViewer(ctx, "width " + N(width) + " variant " + N(variant), [&](ViewerScene &s) {
                s.TakeAll();
                if (variant != 1) s.a.NewPicture(std::string(kAlbumDirectory) + "a.jpg", width, 300);
                if (variant == 2) s.window.parts.clear();
                if (variant == 3)
                    for (auto &[key, part] : s.window.parts)
                        if (key.second == cIGZWinBitmap::kIID) static_cast<BitmapThing *>(part)->image = nullptr;
                if (variant != 4) s.Pick("a.jpg");
                const cRZString path(variant == 4 ? std::string() : kAlbumDirectory + std::string("a.jpg"));
                s.CallVoid("ShowShotPicture", kShowShotPicture, &path);
                s.CallVoid("ShowPreview", kShowPreview);
                s.shots.selected = variant == 0 ? 0 : -1;
                s.CallVoid("UpdatePreview", kUpdatePreview);
                if (variant != 0) return;
                Expect(s, Logged(width >= 600 ? "bitmap0x8ded4cdb.SetImage(" : width >= 400 ? "bitmap0x6ded4cb5.SetImage("
                                                                                            : "bitmap0x2ded4c85.SetImage("),
                       "the shot is shown in the frame of its size");
                Expect(s, Logged("SetWindowEnabled(window,0x2c8006bf,0x1)"), "the picture can be added");
            });
        }
    }
}

DIFF_TEST(ViewStoryAlbum_PagesOfSnapshots, 0x60f947)
{
    AlbumStands stands;
    const uint32_t buttons[] = {Viewer::kAllPage, Viewer::kFamilyPage, Viewer::kNeighborhoodPage, Viewer::kOthersPage,
                                0xacdc2000,       0xacdc2001,          0xacdc2002,                0xacdc2003};
    for (const uint32_t owner : {0u, 1u, 2u}) {
        RunViewer(ctx, "owner " + N(owner), [&](ViewerScene &s) {
            s.TakeAll();
            s.d->mOwnerKind = owner;
            for (uint32_t pressed = 0; pressed < 0x100; ++pressed) {
                {
                    difftest::NotCounted notCounted;
                    s.a.pressed.clear();
                    for (int i = 0; i < 8; ++i)
                        if ((pressed >> i & 1) != 0) s.a.pressed.insert(buttons[i]);
                }
                Log(N(pressed) + " page " + Hex(s.Call<uint32_t>(kCurrentPage)) + " kinds " + Hex(s.Call<uint32_t>(kPictureKinds)));
            }
        });
    }
}

DIFF_TEST(ViewStoryAlbum_ShowSnapshots, 0x610eff)
{
    AlbumStands stands;
    for (const uint32_t page : {0u, uint32_t(Viewer::kAllPage), uint32_t(Viewer::kFamilyPage), uint32_t(Viewer::kNeighborhoodPage),
                                uint32_t(Viewer::kOthersPage)}) {
        for (const bool readAgain : {true, false}) {
            for (int variant = 0; variant < 17; ++variant) {
                RunViewer(ctx, "page " + Hex(page) + " again " + N(readAgain) + " variant " + N(variant), [&](ViewerScene &s) {
                    s.TakeAll();
                    if (variant != 1) s.Pick("snapshot_4c86cda1_00000001.jpg"); // an album the player may delete from
                    if (variant == 2) s.Pick("snapshot_00000022_00000001.jpg");
                    if (variant >= 3 && variant < 8) s.bin.count = 0;
                    if (variant == 4) s.a.smiths.kind = 2;
                    if (variant == 5) s.a.activeFamily = nullptr;
                    if (variant == 6) s.d->mOwnerKind = Viewer::kNeighborhoodAlbum;
                    if (variant == 7) s.window.parts.erase({kNoSnapshotsId, cIGZWinText::kIID});
                    if (variant == 8) s.d->mShownBin = nullptr;
                    if (variant == 9) s.d->mManager = nullptr;
                    if (variant == 10) s.d->mAlbum = nullptr;
                    if (variant == 11) s.d->mOwnerKind = Viewer::kNeighborhoodAlbum, s.a.hasHood = false;
                    if (variant == 12) s.a.lotOfGame = nullptr;
                    if (variant == 13) s.a.lotFamily = nullptr;
                    if (variant == 14) s.window.parts.erase({Viewer::kFamilyPage, cIGZWinBtn::kIID});
                    if (variant == 15) s.bin.count = uint32_t(-1);
                    if (variant == 16) s.d->mPicture.mString = "short.jpg";
                    s.CallVoid("ShowSnapshots", kShowSnapshots, page, readAgain);
                    s.Dump("shown");
                    if (variant == 0 && readAgain) {
                        Expect(s, Logged("bin.Fill(") && Logged("cursors.PushAutoCursor(0xf"), "they are read");
                        Expect(s, Logged("familyButton.SetTooltip(\"the Smiths\")"), "the owner has a name");
                    }
                    if (variant == 3 && page == Viewer::kFamilyPage)
                        Expect(s, Logged("label.SetCaption(\"T169,45 %s\")"), "the page says that it is empty");
                });
            }
        }
    }
}

// ---- What the buttons do --------------------------------------------------------------------------------------------

DIFF_TEST(ViewStoryAlbum_FileNames, 0x60ee43)
{
    AlbumStands stands;
    for (const char *name : {"thumbnail_00000011_00000001.jpg", "tthumbnail_00000011_00000001.jpg", "snapshot_00000011_00000001.jpg",
                             "msnapshot_00000011_00000001.jpg", "neither", ""}) {
        for (const bool inDirectory : {true, false}) {
            RunViewer(ctx, std::string(name) + " " + N(inDirectory), [&](ViewerScene &s) {
                for (const Entry *entry : {&kThumbnailToSnapshot, &kSnapshotToThumbnail}) {
                    std::unique_ptr<cRZString> text;
                    s.Counted([&] { text = std::make_unique<cRZString>(name); });
                    s.CallVoid("renames", *entry, text.get(), inDirectory);
                    Log(text->ToChar());
                    s.Counted([&] { text = nullptr; });
                }
            });
        }
    }
}

DIFF_TEST(ViewStoryAlbum_AddToAlbum, 0x60e9fe)
{
    AlbumStands stands;
    const char *const names[] = {"snapshot_00000011_00000007.jpg",  "tsnapshot_00000011_00000007.jpg", "snapshot_00000022_00000007.jpg",
                                 "tsnapshot_00000022_00000007.jpg", "snapshot_00000000_00000007.jpg",  "something else.jpg"};
    for (const char *name : names) {
        for (int variant = 0; variant < 7; ++variant) {
            RunViewer(ctx, std::string(name) + " variant " + N(variant), [&](ViewerScene &s) {
                s.TakeAll();
                if (variant != 1) s.Pick(name);
                if (variant == 2) s.d->mAlbum = nullptr;
                if (variant == 3) s.a.AddFiles(*name == 't' ? "t" : "", kOwnAlbum, 7, 50); // it has a copy already
                if (variant == 4)
                    s.a.uncopyable = {kAlbumDirectory + std::string(*name == 't' ? "t" : "") + "snapshot_00000011_00000007.jpg"};
                if (variant == 5)
                    s.a.uncopyable = {kAlbumDirectory + std::string(*name == 't' ? "t" : "") + "thumbnail_00000011_00000007.jpg"};
                if (variant == 6) s.shots.selected = -1;
                s.CallVoid("AddToAlbum", kAddToAlbum);
                s.Dump("added");
                if (variant == 0 && std::string(name) == "tsnapshot_00000022_00000007.jpg") {
                    Expect(s, Logged("album.AddEntry(tthumbnail_00000011_00000007.jpg|tsnapshot_00000011_00000007.jpg|,1)"),
                           "the album gets a copy of another's");
                    Expect(s, Logged("CopyPath(") && Logged(",2,now)"), "as new files");
                }
            });
        }
    }
    RunViewer(ctx, "without the shots' bin's selection or a shown bin", [](ViewerScene &s) {
        s.TakeAll();
        s.d->mShownBin = nullptr;
        s.Pick("snapshot_00000011_00000007.jpg");
        s.CallVoid("AddToAlbum", kAddToAlbum);
    });
}

DIFF_TEST(ViewStoryAlbum_RemoveShot, 0x60fb76)
{
    AlbumStands stands;
    for (int variant = 0; variant < 15; ++variant) {
        for (const bool isCopy : {true, false}) {
            RunViewer(ctx, "variant " + N(variant) + " copy " + N(isCopy), [&](ViewerScene &s) {
                s.TakeAll();
                s.dialogAnswer = variant == 1 ? 0u : kYes;
                s.a.AddFiles("m", kOwnAlbum, 1, 200);                       // entry1's
                s.a.AddFiles("m", kHoodAlbum, 1, isCopy ? 100 : 300);       // the same picture in another album
                s.a.AddFiles("t", kHoodAlbum, 1, 50);                       // of another kind
                s.a.AddFiles("m", kHoodAlbum, 2, 50);                       // another picture
                if (variant == 2) s.a.controlHeld = true;
                if (variant == 3) s.cells.Set(kCellToolbar, nullptr);
                if (variant == 4) s.d->mAlbum = nullptr;
                if (variant == 5) s.d->mMode = 1;
                if (variant == 6) s.shots.selected = 9;
                if (variant == 7) s.a.album.entries.resize(2);
                if (variant == 8) s.a.album.entries.erase(s.a.album.entries.begin()), s.a.album.entries.resize(1), s.shots.selected = 0;
                if (variant == 9) s.a.album.entries[1]->thumbnail.FromChar("");
                if (variant == 10) s.d->mShownBin = nullptr;
                if (variant == 11) s.a.files.clear();
                if (variant == 12) s.a.AddFiles("m", 0x55, 1, 200); // as old as the copy itself
                if (variant == 13) s.shots.selected = -1;
                if (variant == 14) s.a.album.entries[1]->snapshot.FromChar("");
                s.CallVoid("RemoveShot", kRemoveShot);
                s.Dump("removed");
                if (variant == 0) {
                    Expect(s, Logged("album.RemoveEntry(0x1)") && Logged("messages.Send(0xcded0e1a)"), "the entry goes");
                    Expect(s, Logged("PathDelete(") == isCopy && Logged("bin.SelectByName(") == !isCopy, "a copy goes with it");
                }
                if (variant == 1) Expect(s, Logged("toolbar.ShowDialog(") && !Logged("RemoveEntry"), "the player says no");
            });
        }
    }
}

DIFF_TEST(ViewStoryAlbum_DeleteSnapshot, 0x60f023)
{
    AlbumStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        RunViewer(ctx, "variant " + N(variant), [&](ViewerScene &s) {
            s.TakeAll();
            s.dialogAnswer = variant == 1 ? 0u : kYes;
            s.Pick("tsnapshot_00000011_00000007.jpg");
            s.a.AddFiles("t", kOwnAlbum, 7, 100);
            if (variant != 2) s.bin.selected = "tthumbnail_00000011_00000007.jpg";
            if (variant == 3) s.a.files.clear();
            if (variant == 4) s.d->mShownBin = nullptr;
            if (variant == 5) s.a.controlHeld = true;
            // The path with the directory in front twice, where the original looks for the snapshot (0x60f21c).
            if (variant == 6) s.a.files[std::string(kAlbumDirectory) + kAlbumDirectory + "tsnapshot_00000011_00000007.jpg"] = 1;
            s.CallVoid("DeleteSnapshot", kDeleteSnapshot);
            s.Dump("deleted");
            if (variant == 0) {
                Expect(s, Logged("PathDelete(" + std::string(kAlbumDirectory) + "tthumbnail_"), "the thumbnail goes");
                Expect(s, s.a.files.size() == 1 && s.d->mPicture.IsEmpty(), "and the snapshot stays on the disk");
            }
            if (variant == 6) Expect(s, s.a.files.size() == 1, "where it looks, it deletes");
        });
    }
}

// The viewer with its own bins, from the script to the last message.
DIFF_TEST(ViewStoryAlbum_WholeRun, 0x60e7b8)
{
    AlbumStands stands;
    for (const uint32_t mode : {0x0bea28c2u, 0xabea28c7u}) {
        RunViewer(ctx, "in mode " + Hex(mode), [&](ViewerScene &s) {
            s.a.mode = mode;
            s.dialogAnswer = kYes;
            s.a.pressed = {Viewer::kAllPage};
            for (uint32_t i = 0; i < 4; ++i) s.a.AddFiles(std::string(1, "tmfn"[i]), kOwnAlbum, i, 100 + i);
            s.a.AddFiles("t", kFamilyAlbum, 5, 90);
            s.a.AddFiles("m", kHoodAlbum, 6, 95);
            for (const auto &[path, time] : s.a.files) s.a.NewPicture(path, 640, 480);
            void *made = nullptr;
            s.CallBool("CreateViewWindow", kCreateViewWindow, &made);
            auto *const controls = static_cast<cIGZScriptableControlSet *>(made);
            s.CallBool("Show", kShow);
            s.Dump("shown");
            auto *const bin = static_cast<cTSWinProcSnapshotBin *>(s.d->mBin.Get());
            Expect(s, bin->mNames.size() == 5 && !bin->mCells.empty(), "the snapshots are offered, but not another family's");

            // A snapshot is picked and added, then the album is looked at and changed.
            WindowMessage picked = Message(3, 0x8c854934, 4, 4);
            Log("picked " + N(cc_test::CallSlot<bool>(static_cast<cRZWinProc4 *>(bin), 13, s.window.get(), &picked)));
            s.Pick("msnapshot_00000022_00000006.jpg");
            for (const uint32_t button : {0x2c8006bfu, 0x2d6be6d2u, 0x2c8006b9u, 0x6cb795ecu, 0x2c8006bcu, 0x0cb23b3cu, 0xecbce67fu,
                                          0x4c86a43cu, 0xcc800571u})
                s.Click(button);
            Expect(s, Logged("messages.Post(0x4cd707dd)"), "it closes");
            s.GoAway();
            if (controls != nullptr) controls->Release();
        });
    }
}

} // namespace
} // namespace clothing_test
