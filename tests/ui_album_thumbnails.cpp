// Differential tests for the storytelling album's entry (nTSUI::cAlbumEntry), the snapshots' thumbnail
// (cTSWinProcSnapshotThumbnail) and what the two older thumbnails show and say when they are clicked (ShowEntry and
// OnButtonClick of cTSWinProcAlbumShotsThumbnail and cTSWinProcAlbumBlogBinThumbnail) (lane 261223zp; src/ui/). The world:
// tests/ui_album_widgets_fx.h; how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies folded
// with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - The three holiday badges are compared by which are shown in the end, not by the order they are shown and hidden in:
//    0x762321 and 0x763f50 look for the far east first, ours goes through the kinds in one order everywhere.
//  - Members the original's constructors leave as they were are compared once something has set them: cAlbumEntry +0x68
//    (0x608828 goes from +0x48 to +0x6c), cTSWinProcSnapshotThumbnail +0x14 and +0x5c (0x762f6a, 0x762fa0).
//  - The clock is read by each side's constructor (0x60883a), so an entry's time is compared as "now".
//  - SetPicture without the picture's bitmap window faults in the original (0x763d74 reads the null window's vtable); ours
//    answers false. Checked on ours alone (SnapshotThumbnail_NoPictureWindow).
// Preconditions (the original reads through these unchecked): the script's picture window when the thumbnail gets its window
// (0x764676), the window of a thumbnail under the mouse (0x764962, 0x7649a1), a current
// neighbourhood (0x7641b0) that is in a list with a main one (0x76425f) and the families' manager (0x7641c7) when a snapshot is named after its owner.
//
// The helpers these classes share, which nothing names by an RVA:
// testselect: src/ui/AlbumPictures.cpp

#include "ui_album_widgets_fx.h"

#include "ui/cAlbumEntry.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"
#include "ui/cTSWinProcSnapshotThumbnail.h"

namespace clothing_test {
namespace {

using AlbumEntry = nTSUI::cAlbumEntry;
using EA = cAlbumEntryAdapters;
using Snapshot = cTSWinProcSnapshotThumbnail;
using SA = cTSWinProcSnapshotThumbnailAdapters;
using Shot = cTSWinProcAlbumShotsThumbnail;
using HA = cTSWinProcAlbumShotsThumbnailAdapters;
using Blog = cTSWinProcAlbumBlogBinThumbnail;
using BA = cTSWinProcAlbumBlogBinThumbnailAdapters;

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cAlbumEntry", AlbumEntry::kOriginalVTable, &AlbumEntry::OwnVTable},
    {"cTSWinProcSnapshotThumbnail+0", Snapshot::kOriginalVTable, &Snapshot::OwnVTable},
    {"cTSWinProcSnapshotThumbnail+8", Snapshot::kOriginalFaceVTable, &Snapshot::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- nTSUI::cAlbumEntry ---------------------------------------------------------------------------------------------

const Entry kEntryConstructor{0x6087f1, 0, -1, &nTSUI_cAlbumEntry_Constructor};
const Entry kEntryDeletingDestructor{0x608e2b, 0, 19, Code(&EA::DeletingDestructor)};
const Entry kEntryQueryInterface{0x60b18c, 0, 0, Code(&EA::QueryInterface)};

struct EntryScene : Scene<AlbumEntry> {
    EntryScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kEntryConstructor, kEntryDeletingDestructor)
    {
    }
    // Through the getters, which are folded bodies (the family 0x225280, the date 0x609960, the text's resource 0x255130).
    std::string Fields() override
    {
        auto *const entry = static_cast<cIAlbumEntry *>(object);
        const uint32_t *const time = entry->GetTime();
        const int64_t age = int64_t(appbase::cRZTime().seconds) - *time;
        std::string text = "title=" + TextOf(entry->GetTitle()) + " family=" + TextOf(entry->GetFamilyName()) + " time=" +
                           (age >= 0 && age < 100 ? "now" : N(*time)) + " thumbnail=" + TextOf(entry->GetThumbnailFilename()) +
                           " snapshot=" + TextOf(entry->GetSnapshot()) + " text=" + TextOf(entry->GetText()) + " resource=" +
                           Hex(entry->GetTextResourceId());
        text += " date=" + Hex(vtpair::WordAt(entry->GetDate(), 4)) + " at";
        for (const void *member : {static_cast<const void *>(entry->GetTitle()), static_cast<const void *>(entry->GetFamilyName()),
                                   static_cast<const void *>(time), static_cast<const void *>(entry->GetDate()),
                                   static_cast<const void *>(entry->GetText())})
            text += " " + Hex(U(member) - U(object));
        return text;
    }
};

DIFF_TEST(AlbumEntry_Lifetime, 0x6087f1)
{
    AlbumStands stands;
    Both<EntryScene>(ctx, "constructed", [](EntryScene &s) {
        s.Dump("new");
        LogTables(s, {{0, AlbumEntry::kOriginalVTable}});
        Expect(s, Logged("time=now"), "an entry is made now");
        std::string counts;
        for (const int slot : {1, 1, 1, 2, 2}) counts += N(cc_test::CallSlot<uint32_t>(s.object, slot)) + " ";
        Log("counts " + counts);
    });
    DestroyedByEither<EntryScene, AlbumEntry>(ctx, 0x608bb5, &nTSUI_cAlbumEntry_Destructor, kEntryDeletingDestructor,
                                              [](EntryScene &s) {
                                                  s.d->mTitle.mString = "a title that does not fit in the string itself";
                                                  s.d->mText.mString = "a text that does not fit in the string itself";
                                              });
}

DIFF_TEST(AlbumEntry_LastReleaseDeletes, 0x608e2b)
{
    AlbumStands stands;
    for (const int side : {0, 1}) {
        gLog.clear();
        EntryScene s(ctx, side, true);
        s.Counted([&s] {
            cc_test::CallSlot<uint32_t>(s.object, 1);
            Log("last " + N(cc_test::CallSlot<uint32_t>(s.object, 2)));
        });
        if (s.blocks != -1 || !Logged("last 0")) ctx.Fail("side %d: the last release leaves %ld blocks", side, s.blocks + 1);
        ++ctx.cases;
        gLog.clear();
    }
}

DIFF_TEST(AlbumEntry_QueryInterface, 0x60b18c)
{
    AlbumStands stands;
    for (const uint32_t iid : {1u, uint32_t(cIAlbumEntry::kIid), uint32_t(cIAlbum::kIid), 0u})
        Both<EntryScene>(ctx, "iid " + Hex(iid),
                         [&](EntryScene &s) { AskInterface(s, kEntryQueryInterface, iid, {}, false); });
}

DIFF_TEST(AlbumEntry_Setters, 0x60cc4d)
{
    AlbumStands stands;
    const struct {
        const char *what;
        Entry entry;
    } texts[] = {{"SetTitle", {0x60cc4d, 0, 3, Code(&EA::SetTitle)}},
                 {"SetFamilyName", {0x60cbbe, 0, 5, Code(&EA::SetFamilyName)}},
                 {"SetThumbnailFilename", {0x60cc28, 0, 11, Code(&EA::SetThumbnailFilename)}},
                 {"SetSnapshot", {0x60cbee, 0, 13, Code(&EA::SetSnapshot)}},
                 {"SetText", {0x60cc05, 0, 15, Code(&EA::SetText)}}};
    for (const auto &setter : texts) {
        Both<EntryScene>(ctx, setter.what, [&](EntryScene &s) {
            for (const char *text : {"a longer text than a string has room for", "short", ""}) {
                s.CallVoid(setter.what, setter.entry, text);
                s.Dump("set");
            }
        });
    }
    Both<EntryScene>(ctx, "numbers", [](EntryScene &s) {
        const uint32_t seconds = 12345;
        const appbase::cRZDate date(2, 29, 2004);
        s.CallVoid("SetTime", Entry{0x60cc33, 0, 7, Code(&EA::SetTime)}, &seconds);
        s.CallVoid("SetDate", Entry{0x60cba6, 0, 9, Code(&EA::SetDate)}, &date);
        s.CallVoid("SetTextResourceId", Entry{0x60cc10, 0, 17, Code(&EA::SetTextResourceId)}, 0x1234567u);
        s.Dump("set");
        Expect(s, Logged("time=12345") && Logged("resource=0x1234567"), "the numbers are kept");
        s.d->mDate = appbase::cRZDate(); // Fields has the day, which the tests may outlive
    });
}

// ---- cTSWinProcSnapshotThumbnail -------------------------------------------------------------------------------------

constexpr int kSnapshotFace = 8;
const Entry kSnapshotConstructor{0x762f3a, 0, -1, &cTSWinProcSnapshotThumbnail_Constructor};
const Entry kSnapshotDeletingDestructor{0x763108, 0, 5, Code(&SA::DeletingDestructor)};
const Entry kSnapshotQueryInterface{0x763af2, 0, 0, Code(&SA::QueryInterface)};
const Entry kSnapshotOnGenMessage5{0x764594, 0, 6, Code(&SA::OnGenMessage5)};
const Entry kSnapshotOnCommand{0x764b58, 0, 13, Code(&SA::OnCommand)};
const Entry kSnapshotOnButtonClick{0x7648fc, 0, -1, Code(&SA::OnButtonClick)};
const Entry kSnapshotOnMouseEnter{0x76494d, 0, -1, Code(&SA::OnMouseEnter)};
const Entry kSnapshotOnMouseLeave{0x764996, 0, -1, Code(&SA::OnMouseLeave)};
const Entry kSnapshotShowFrame{0x763b4c, 0, -1, Code(&SA::ShowFrame)};
const Entry kSnapshotSetSelected{0x763c3f, kSnapshotFace, 5, Code(&SA::SetSelected)};
const Entry kSnapshotSetHighlighted{0x763c21, kSnapshotFace, 6, Code(&SA::SetHighlighted)};
const Entry kSnapshotSetAvailable{0x763be9, kSnapshotFace, 7, Code(&SA::SetAvailable)};
const Entry kSnapshotSetPicture{0x763d32, kSnapshotFace, 8, Code(&SA::SetPicture)};

struct SnapshotScene : AlbumScene<Snapshot> {
    BitmapThing *frame, *picture;
    ButtonThing *button;

    SnapshotScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kSnapshotConstructor, kSnapshotDeletingDestructor)
    {
        const InFake inFake;
        frame = &NewBitmap("frame", 1, window);
        picture = &NewBitmap("picture", 2, window);
        window.parts[{2, cIGZWinBitmap::kIID}] = picture;
        button = &a.Extend(NewButton("button", 3, window));
        a.Extend(frame->window);
        a.Extend(picture->window);
        frame->image = &a.frames;
        picture->image = &a.mask;
        LogImageRects(*frame);
        picture->window.width = 17;
        picture->window.height = 18;
        a.NewBadge("tropical", 4, window);
        a.NewBadge("mountain", 5, window);
        a.NewBadge("farEast", 6, window);
    }
    std::string Fields() override
    {
        return "window=" + Tag(d->mWindow) + " simulator=" + Tag(d->mSimulator) + " frame=" + RefText(d->mFrame) +
               " picture=" + RefText(d->mPicture) + " button=" + RefText(d->mButton) + " mask=" + RefText(d->mMask) +
               " badges=" + RefText(d->mTropicalBadge) + "," + RefText(d->mMountainBadge) + "," + RefText(d->mFarEastBadge) +
               " name=" + TextOf(&d->mName) + " available=" + N(d->mAvailable) + " selected=" + N(d->mSelected) + " index=" +
               Hex(d->mIndex) + a.StateText();
    }
    void TakeAll()
    {
        d->mWindow = window.As<Win>();
        d->mFrame = frame->As<cIGZWinBitmap>();
        d->mPicture = picture->As<cIGZWinBitmap>();
        d->mButton = button->As<cIGZWinBtn>();
        d->mMask = a.mask.As<cIGZBuffer>();
        d->mTropicalBadge = a.badges[0]->As<cIGZWinBitmap>();
        d->mMountainBadge = a.badges[1]->As<cIGZWinBitmap>();
        d->mFarEastBadge = a.badges[2]->As<cIGZWinBitmap>();
        d->mAvailable = true;
        d->mIndex = 9;
        d->mCell = 2;
    }
};

void RunSnapshot(difftest::Context &ctx, const std::string &what, const std::function<void(SnapshotScene &)> &body)
{
    RunAlbum<SnapshotScene>(ctx, what, body);
}

DIFF_TEST(SnapshotThumbnail_Lifetime, 0x762f3a)
{
    AlbumStands stands;
    RunSnapshot(ctx, "constructed", [](SnapshotScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Snapshot::kOriginalVTable}, {8, Snapshot::kOriginalFaceVTable}});
    });
    DestroyedByEither<SnapshotScene, Snapshot>(ctx, 0x763022, &cTSWinProcSnapshotThumbnail_Destructor,
                                               kSnapshotDeletingDestructor, [](SnapshotScene &s) { s.TakeAll(); });
}

DIFF_TEST(SnapshotThumbnail_QueryInterface, 0x763af2)
{
    AlbumStands stands;
    for (const uint32_t iid : {1u, 0x22e85d8eu, cITSWinProcSnapshotThumbnail::kIid, 0xdeadbeefu}) {
        RunSnapshot(ctx, "iid " + Hex(iid), [&](SnapshotScene &s) {
            AskInterface(s, kSnapshotQueryInterface, iid, {kSnapshotFace}, false);
        });
    }
}

DIFF_TEST(SnapshotThumbnail_WindowComesAndGoes, 0x764594)
{
    AlbumStands stands;
    for (const int variant : {0, 1, 2, 3, 4, 5}) {
        RunSnapshot(ctx, "variant " + N(variant), [&](SnapshotScene &s) {
            if (variant == 1) s.window.directParts.erase({3, cIGZWinBtn::kIID});
            if (variant == 2) s.window.directParts.erase({2, cIGZWinBitmap::kIID});
            if (variant == 3) s.hasSimulator = false;
            if (variant == 4) s.TakeAll();
            if (variant == 5) s.picture->image = nullptr;
            WindowMessage message = Message(0);
            s.CallBool("comes", kSnapshotOnGenMessage5, s.window.get(), &message);
            s.Dump("came");
            if (variant == 0) {
                Expect(s, s.d->mFrame && s.d->mPicture && s.d->mButton && s.d->mMask && s.d->mFarEastBadge, "all is found");
                Expect(s, Logged("button.win.AddMessageHook"), "the mouse is routed");
            }
            Log("window " + Tag(cc_test::CallSlot<void *>(s.Face(kSnapshotFace), 9)));
            for (const int slot : {3, 4}) cc_test::CallSlot<void>(s.Face(kSnapshotFace), slot); // Hide, Show
            Log("goes " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message)));
            for (const int slot : {3, 4}) cc_test::CallSlot<void>(s.Face(kSnapshotFace), slot); // without a window
        });
    }
    RunSnapshot(ctx, "no window", [](SnapshotScene &s) {
        s.TakeAll();
        WindowMessage message = Message(0);
        s.CallBool("comes", kSnapshotOnGenMessage5, static_cast<void *>(nullptr), &message);
    });
    RunSnapshot(ctx, "numbers", [](SnapshotScene &s) {
        cc_test::CallSlot<void>(s.Face(kSnapshotFace), 10, 0x7000001u); // SetIndex
        cc_test::CallSlot<void>(s.Face(kSnapshotFace), 12, 0x6000001u); // SetCell
        Log(Hex(cc_test::CallSlot<uint32_t>(s.Face(kSnapshotFace), 11)) + " " +
            Hex(cc_test::CallSlot<uint32_t>(s.Face(kSnapshotFace), 13)) + " " + Hex(s.d->mCell));
    });
}

DIFF_TEST(SnapshotThumbnail_Commands, 0x764b58)
{
    AlbumStands stands;
    for (const uint32_t command : {0x1000u, 0x2000u, 0x287259f6u, 0u}) {
        for (const uint32_t control : {3u, 4u}) {
            for (const int variant : {0, 1, 2}) {
                RunSnapshot(ctx, Hex(command) + " of " + N(control) + " variant " + N(variant), [&](SnapshotScene &s) {
                    s.TakeAll();
                    if (variant == 1) s.button->on = s.d->mSelected = true;
                    if (variant == 2) s.d->mButton = nullptr;
                    WindowMessage message = Message(3, command, control, 7);
                    s.CallBool("OnCommand", kSnapshotOnCommand, s.window.get(), &message);
                    if (command == 0x287259f6u && control == 3)
                        Expect(s, Logged("winMgr.Post(mainWindow,0x3/0x8c854934/0x9/0x2)"), "the bin is told");
                });
            }
        }
    }
    RunSnapshot(ctx, "directly", [](SnapshotScene &s) {
        s.TakeAll();
        s.CallVoid("OnMouseEnter", kSnapshotOnMouseEnter);
        s.CallVoid("OnMouseLeave", kSnapshotOnMouseLeave);
        WindowMessage message = Message(3, 0, 3);
        s.CallBool("OnButtonClick", kSnapshotOnButtonClick, s.window.get(), &message);
        s.d->mWindow = nullptr;
        s.CallBool("OnButtonClick, no window", kSnapshotOnButtonClick, s.window.get(), &message);
    });
}

DIFF_TEST(SnapshotThumbnail_Frames, 0x763b4c)
{
    AlbumStands stands;
    for (const int variant : {0, 1, 2, 3, 4}) {
        RunSnapshot(ctx, "variant " + N(variant), [&](SnapshotScene &s) {
            s.TakeAll();
            if (variant == 1) s.d->mFrame = nullptr;
            if (variant == 2) s.frame->image = nullptr;
            if (variant == 3) s.d->mButton = nullptr;
            if (variant == 4) s.d->mAvailable = false;
            for (const uint32_t frame : {0u, 1u, 2u, 3u}) s.CallVoid("ShowFrame", kSnapshotShowFrame, frame);
            for (const bool selected : {true, false, true}) {
                s.CallVoid("SetSelected", kSnapshotSetSelected, selected);
                s.CallVoid("SetHighlighted", kSnapshotSetHighlighted, true);
                s.CallVoid("SetHighlighted", kSnapshotSetHighlighted, false);
                s.CallVoid("SetAvailable", kSnapshotSetAvailable, false);
                s.CallVoid("SetHighlighted", kSnapshotSetHighlighted, true);
                s.CallVoid("SetSelected", kSnapshotSetSelected, selected);
                s.CallVoid("SetAvailable", kSnapshotSetAvailable, true);
                s.Dump("set");
            }
            if (variant == 0) Expect(s, Logged("frame.SetImageRect(0x12c/0x0/0x190/0x1e)"), "the last frame is shown");
        });
    }
}

DIFF_TEST(SnapshotThumbnail_SetPicture, 0x763d32)
{
    AlbumStands stands;
    const struct {
        const char *what;
        const char *name;
        std::function<void(SnapshotScene &)> change;
        const char *owner; // in the tooltip
    } cases[] = {
        {"of the neighbourhood", "thumbnail_00000022_00000001.jpg", [](SnapshotScene &) {}, "the hood"},
        {"of a family", "tthumbnail_00000033_00000001.jpg", [](SnapshotScene &) {}, "the Smiths"},
        {"of another family", "mthumbnail_00000077_00000001.jpg", [](SnapshotScene &) {}, "the Joneses"},
        {"of the main neighbourhood", "fthumbnail_00000044_00000001.jpg",
         [](SnapshotScene &s) { s.a.mainOfHood = &s.a.mainHood; }, "the mainHood"},
        {"of a sub neighbourhood", "nthumbnail_00000066_00000001.jpg", [](SnapshotScene &) {}, "the lastHood"},
        {"of the main one, which is another", "thumbnail_00000055_00000001.jpg",
         [](SnapshotScene &s) { s.a.mainOfHood = &s.a.mainHood; }, "the subHood"},
        {"of nobody", "thumbnail_00000099_00000001.jpg", [](SnapshotScene &) {}, ""},
        {"no neighbourhoods", "thumbnail_00000066_00000001.jpg", [](SnapshotScene &s) { s.a.hasHoods = false; }, ""},
        {"no button", "thumbnail_00000022_00000001.jpg", [](SnapshotScene &s) { s.d->mButton = nullptr; }, nullptr},
        {"no mask", "thumbnail_00000022_00000001.jpg", [](SnapshotScene &s) { s.d->mMask = nullptr; }, "the hood"},
        {"selected", "thumbnail_00000022_00000001.jpg", [](SnapshotScene &s) { s.d->mSelected = true; }, "the hood"},
    };
    for (const auto &c : cases) {
        for (const int where : {0, 1, 2}) { // in the album's directory, the neighbourhood's, neither
            RunSnapshot(ctx, std::string(c.what) + " in " + N(where), [&](SnapshotScene &s) {
                s.TakeAll();
                c.change(s);
                if (where != 2) s.a.NewPicture((where == 0 ? kAlbumDirectory : "C:/N002/") + std::string(c.name), 128, 96);
                s.CallBool("SetPicture", kSnapshotSetPicture, c.name, 0x12u);
                if (where == 2) {
                    Expect(s, Logged("picture.win.Hide()"), "a picture that is not there is not shown");
                } else {
                    Expect(s, Logged("scaled.Init(0x11,0x12,0x9,0x20)") && Logged("picture.SetImage(scaled)"), "it is shown");
                    if (c.owner != nullptr)
                        Expect(s, Logged("button.SetTooltip(\"T169,5 " + std::string(c.owner) + "\")"), "with its owner's name");
                }
            });
        }
    }
    RunSnapshot(ctx, "no neighbourhood", [](SnapshotScene &s) {
        s.TakeAll();
        s.a.hasHood = false;
        s.CallBool("SetPicture", kSnapshotSetPicture, "thumbnail_00000022_00000001.jpg", 1u);
        Expect(s, !Logged("StorytellingPath"), "there is no neighbourhood's directory to look in");
    });
}

// ORIGINAL-BUG: ours alone; the original faults (0x763d74).
DIFF_TEST(SnapshotThumbnail_NoPictureWindow, 0x763d32)
{
    AlbumStands stands;
    gLog.clear();
    SnapshotScene s(ctx, 1, false);
    s.TakeAll();
    s.d->mPicture = nullptr;
    s.a.NewPicture(std::string(kAlbumDirectory) + "thumbnail_00000022_00000001.jpg", 128, 96);
    s.CallBool("SetPicture", kSnapshotSetPicture, "thumbnail_00000022_00000001.jpg", 4u);
    Expect(s, Logged("SetPicture = false") && s.d->mIndex == 4, "there is no window to show it in");
    s.Finish();
    gLog.clear();
    ++ctx.cases;
}

// ---- cTSWinProcAlbumShotsThumbnail and cTSWinProcAlbumBlogBinThumbnail: the picture and the click --------------------

const Entry kShotConstructor{0x761a01, 0, -1, &cTSWinProcAlbumShotsThumbnail_Constructor};
const Entry kShotDeletingDestructor{0x761bde, 0, 5, Code(&HA::DeletingDestructor)};
const Entry kShotShowEntry{0x762051, 0, -1, Code(&HA::ShowEntry)};
const Entry kShotOnButtonClick{0x76292f, 0, -1, Code(&HA::OnButtonClick)};

struct ShotScene : AlbumScene<Shot> {
    BitmapThing *image;
    ButtonThing *button;

    ShotScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kShotConstructor, kShotDeletingDestructor)
    {
        const InFake inFake;
        image = &NewBitmap("image", Shot::kControlThumbImage, window);
        a.Extend(image->window);
        image->window.width = 21;
        image->window.height = 19;
        button = &a.Extend(NewButton("button", Shot::kControlSelectButton, window));
        a.NewBadge("tropical", 2, window);
        a.NewBadge("mountain", 3, window);
        a.NewBadge("farEast", 4, window);
        d->mWindow = window.As<Win>();
        d->mThumbImage = image->As<cIGZWinBitmap>();
        d->mSelectButton = button->As<cIGZWinBtn>();
        d->mMask = a.mask.As<cIGZBuffer>();
        d->mTropicalBadge = a.badges[0]->As<cIGZWinBitmap>();
        d->mMountainBadge = a.badges[1]->As<cIGZWinBitmap>();
        d->mFarEastBadge = a.badges[2]->As<cIGZWinBitmap>();
        d->mShotIndex = 5;
        d->mAlbumIndex = 9;
    }
    std::string Fields() override { return "entry=" + RefText(d->mAlbumEntry) + a.StateText(); }
};

DIFF_TEST(ShotsThumbnail_ShowEntry, 0x762051)
{
    AlbumStands stands;
    for (const char *letter : {"", "t", "m", "f", "n"}) {
        const std::string name = std::string(letter) + "|00000011_00000002.jpg";
        for (int variant = 0; variant < 9; ++variant) {
            if (*letter != 0 && variant != 0) continue;
            RunAlbum<ShotScene>(ctx, name + " variant " + N(variant), [&](ShotScene &s) {
                EntryThing &entry = s.a.NewEntry(s.a.album, variant == 1 ? "" : name);
                if (variant != 2) s.d->mAlbumEntry = entry.As<cIAlbumEntry>();
                if (variant == 3) s.d->mSelectButton = nullptr;
                if (variant == 4) s.a.textFits = false;
                if (variant == 5) s.a.hasManager = false;
                if (variant == 7) s.d->mMask = nullptr;
                if (variant == 8) s.d->mWindow = nullptr, s.d->mAlbumEntry = nullptr;
                if (variant != 6)
                    s.a.NewPicture(kAlbumDirectory + std::string(letter) + "thumbnail_00000011_00000002.jpg", 128, 96);
                s.CallVoid("ShowEntry", kShotShowEntry);
                if (variant == 0) {
                    Expect(s, Logged("image.SetImage(scaled)") && Logged("ApplyAlphaMask(mask,scaled)"), "it is shown");
                    Expect(s, Logged("button.SetTooltip(\"elided\")"), "its text is the tooltip");
                    const std::string shown = *letter == 't' ? "100" : *letter == 'm' ? "010" : *letter == 'f' ? "001" : "000";
                    Expect(s, s.a.StateText().find("badges:" + shown + " ") != std::string::npos, "with its badge");
                }
            });
        }
    }
}

template <class S> void ClickOn(difftest::Context &ctx, const Entry &entry, uint32_t button)
{
    AlbumStands stands;
    for (const uint32_t control : {button, button + 1}) {
        for (const bool hasWindow : {true, false}) {
            RunAlbum<S>(ctx, Hex(control) + " window " + N(hasWindow), [&](S &s) {
                if (!hasWindow) s.d->mWindow = nullptr;
                WindowMessage message = Message(3, 0x287259f6, control);
                s.CallBool("OnButtonClick", entry, s.window.get(), &message);
                Expect(s, Logged("winMgr.Post(mainWindow,0x3/") == (hasWindow && control == button), "the bin is told");
            });
        }
    }
}

DIFF_TEST(ShotsThumbnail_OnButtonClick, 0x76292f) { ClickOn<ShotScene>(ctx, kShotOnButtonClick, Shot::kControlSelectButton); }

const Entry kBlogConstructor{0x764ced, 0, -1, &cTSWinProcAlbumBlogBinThumbnail_Constructor};
const Entry kBlogDeletingDestructor{0x764e6d, 0, 5, Code(&BA::DeletingDestructor)};
const Entry kBlogShowEntry{0x76548d, 0, -1, Code(&BA::ShowEntry)};
const Entry kBlogOnButtonClick{0x765b4c, 0, -1, Code(&BA::OnButtonClick)};

struct BlogScene : AlbumScene<Blog> {
    EditThing *edit;
    BitmapThing *image;

    BlogScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kBlogConstructor, kBlogDeletingDestructor)
    {
        const InFake inFake;
        edit = &a.NewEdit("edit", Blog::kControlCaptionEdit, window);
        image = &NewBitmap("image", Blog::kControlThumbImage, window);
        a.Extend(image->window);
        image->window.width = 21;
        image->window.height = 19;
        d->mWindow = window.As<Win>();
        d->mThumbImage = image->As<cIGZWinBitmap>();
        d->mCaptionEdit = edit->As<cIGZWinTextEdit>();
        d->mSlotId = 5;
        d->mAlbumIndex = 9;
    }
    std::string Fields() override { return "entry=" + RefText(d->mAlbumEntry) + a.StateText(); }
};

DIFF_TEST(BlogThumbnail_ShowEntry, 0x76548d)
{
    AlbumStands stands;
    for (int variant = 0; variant < 10; ++variant) {
        RunAlbum<BlogScene>(ctx, "variant " + N(variant), [&](BlogScene &s) {
            EntryThing &entry = s.a.NewEntry(s.a.album, variant == 1 ? "" : "t|00000011_00000002.jpg");
            if (variant != 2) s.d->mAlbumEntry = entry.As<cIAlbumEntry>();
            if (variant == 3) s.d->mCaptionEdit = nullptr;
            if (variant == 4) entry.text.FromChar("");
            if (variant == 5) s.a.hasManager = false;
            if (variant == 7) s.a.focus = &s.edit->window; // the player types in it
            if (variant == 8) s.d->mWindow = nullptr, s.d->mAlbumEntry = nullptr;
            if (variant == 9) s.a.focus = &s.window;
            if (variant != 6) s.a.NewPicture(std::string(kAlbumDirectory) + "tthumbnail_00000011_00000002.jpg", 128, 96);
            s.CallVoid("ShowEntry", kBlogShowEntry);
            if (variant == 0) {
                Expect(s, Logged("image.SetImage(scaled)"), "it is shown");
                Expect(s, Logged("edit.SetText(\"text of entry0\""), "with its text");
            }
            if (variant == 4) Expect(s, Logged("edit.SetText(\"T169,34 %s\""), "an empty text has a placeholder");
            if (variant == 7) Expect(s, !Logged("edit.SetText("), "what the player types stays");
        });
    }
}

DIFF_TEST(BlogThumbnail_OnButtonClick, 0x765b4c) { ClickOn<BlogScene>(ctx, kBlogOnButtonClick, Blog::kControlSelectButton); }

// ---- The picture files' names and the mouse router --------------------------------------------------------------------

DIFF_TEST(AlbumPicturePaths, 0x75f88f)
{
    AlbumStands stands;
    struct Directory : AlbumScene<AlbumEntry> { // the entry is only there to have a scene, for the album's directory
        using AlbumScene::AlbumScene;
        std::string Fields() override { return ""; }
    };
    Directory scene(ctx, 1, true, kEntryConstructor, kEntryDeletingDestructor);
    using Fn = bool(__cdecl *)(uint32_t, uint32_t, const cIGZString *, cIGZString *);
    const struct {
        uint32_t rva;
        Fn ours;
    } functions[] = {{0x75f88f, &nTSUI::FormatSnapshotPath}, {0x75fbdd, &nTSUI::FormatThumbnailPath}};
    for (const auto &function : functions) {
        for (const char *letter : {"", "t"}) {
            for (const uint32_t id : {0u, 0x4c86cda1u}) {
                const cRZString prefix(letter);
                cRZString original, ours;
                const bool result = ctx.Original<Fn>(function.rva)(id, 0xabcu, &prefix, &original);
                if (function.ours(id, 0xabcu, &prefix, &ours) != result || original.mString != ours.mString)
                    ctx.Fail("0x%x: %s, ours %s", function.rva, original.ToChar(), ours.ToChar());
                if (original.mString.find(kAlbumDirectory) != 0) ctx.Fail("not in the album's directory");
                ++ctx.cases;
            }
        }
    }
}

} // namespace
} // namespace clothing_test
