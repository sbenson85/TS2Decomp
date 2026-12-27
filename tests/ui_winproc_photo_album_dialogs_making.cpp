// Differential tests for the dialog that makes a photo album or a painting of the player's snapshots
// (cTSWinProcCreatePhotoAlbum, src/ui/cTSWinProcPhotoAlbumDialogs.h; lane 261226za): its bins, its buttons and the painting.
// What it does as the viewer does is in tests/ui_winproc_photo_album_dialogs.cpp; the scene and the stand-ins:
// tests/ui_winproc_photo_album_dialogs_fx.h. Its private functions run through the slots:
// AddToAlbum 0x709460, RemoveShot 0x70a116, MakeAlbum 0x709d0a, MakePainting 0x709d61, SavePainting 0x7098f9, ChooseNames
// 0x709d9e, SaveTexture 0x70999e, SaveMaterial 0x709943, ShowOnObject 0x709851, CreatePainting 0x709f11, ShowSnapshots 0x70aabc,
// UpdateButtons 0x70a785 and UpdateMakeButtons 0x70a9d8.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x70a9d8: getters are not logged, here (0x70a9fa asks the album for its count) and everywhere else, so neither their
//    number nor their order is compared.
//  - 0x70999e: 0x7099c9 hands LoadPictureFile the painting's buffer before it is asked whether there is one. Without a buffer
//    that draws nothing, and ours does not call it; PhotoAlbumMaking_NoCanvas compares everything but that call.
//  - 0x70a9d8: 0x70aa3b and 0x70aa7b read the definition of what is sold unchecked; ours lets nothing be bought that has none
//    (PhotoAlbumMaking_NothingForSale, ours alone).
//  - 0x70a116: 0x70a432 asks the snapshots' bin for a picture by its name, which leaks a string for each picture (0x763ca7;
//    the bin's own tests have it); PhotoAlbumMaking_WholeRun leaves those blocks out.
// Preconditions (the original uses these unchecked): the album when what can be made is updated (0x70a9f3), the shots' bin
// when the buttons are (0x70a7cd), and the target when something is made (0x709d6b, 0x709d2f).

#include "ui_winproc_photo_album_dialogs_fx.h"

namespace clothing_test {
namespace {

const Entry kOnGenMessage5 = ProcSlot<Making>(0x70ac65, 6);
const Entry kOnGenMessage6 = ProcSlot<Making>(0x70b0d4, 7);
const Entry kOnCommand = ProcSlot<Making>(0x70b0b6, 13);
const Entry kDoMessage = HearsSlot<Making>(0x709a23, 3);
const Entry kSetTarget = DialogSlot<Making>(0x70a576, 5);
const Entry kBind = DialogSlot<Making>(0x70a584, 6);
const Entry kShow = DialogSlot<Making>(0x70a5cd, 8);

constexpr uint32_t kSnapshotPicked = 0x0977cae0;

void RunMaking(difftest::Context &ctx, const std::string &what, const std::function<void(MakingScene &)> &body)
{
    RunDialog<MakingScene>(ctx, what, body);
}
bool Enabled(uint32_t button) { return Logged("SetWindowEnabled(window," + Hex(button) + ",0x1)"); }
bool Disabled(uint32_t button) { return Logged("SetWindowEnabled(window," + Hex(button) + ",0x0)"); }

// ---- What it shows --------------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbumMaking_Prices, 0x70ac65)
{
    MakingStands stands;
    for (int variant = 0; variant < 5; ++variant) {
        RunMaking(ctx, "variant " + N(variant), [&](MakingScene &s) {
            if (variant == 1) s.window.parts.erase({kPaintingButton, cIGZWinBtn::kIID});
            if (variant == 2) s.window.parts.erase({kAlbumButton, cIGZWinBtn::kIID});
            if (variant == 3) s.hasProducts = false;
            if (variant == 4) s.window.parts.erase({kFrameBitmap, cIGZWinBitmap::kIID});
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, s.window.get(), &message);
            s.Dump("came");
            Log("rows " + N(static_cast<cTSWinProcSnapshotBin *>(s.d->mBin.Get())->mGridRows));
            Expect(s, Logged(variant == 3 ? "paintingButton.SetTooltip(\"Paint it\")" : "paintingButton.SetTooltip(\"Paint it $500\")") ==
                          (variant != 1), "the painting's price is behind its button");
            Expect(s, Logged(variant == 3 ? "albumButton.SetTooltip(\"Bind it\")" : "albumButton.SetTooltip(\"Bind it $200\")") ==
                          (variant != 2), "and the album's");
            Expect(s, Logged("scaled.Init(0x12d,0xc8,0x9,") == (variant != 4), "the painting has the frame's size");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(PhotoAlbumMaking_WhatCanBeDone, 0x70a785)
{
    MakingStands stands;
    for (const int32_t funds : {1000, 500, 499, 200, 199, -3}) {
        for (const uint32_t entries : {0u, 1u}) {
            for (const uint32_t shots : {14u, 15u}) {
                RunMaking(ctx, N(funds) + " with " + N(entries) + " of " + N(shots), [&](MakingScene &s) {
                    s.TakeAll();
                    s.funds = funds;
                    s.a.album.entries.resize(entries);
                    s.shots.count = shots;
                    s.shots.selected = shots == 14 ? 0 : -1;
                    s.Hear(kDoMessage, kSnapshotPicked, "tthumbnail_00000011_00000001.jpg");
                    Expect(s, Enabled(kPaintingButton) == (entries == 0 && funds >= 500), "a painting, while there is no album");
                    Expect(s, Enabled(kAlbumButton) == (entries != 0 && funds >= 200), "an album, once it has a shot");
                    Expect(s, Enabled(kAddButton) == (shots == 14) && Disabled(kAddButton) == (shots == 15), "fifteen shots at most");
                    Expect(s, Enabled(kRemoveButton) == (shots == 14), "the selected shot can go");
                });
            }
        }
    }
    // Without a picture.
    for (const uint32_t entries : {0u, 1u}) {
        RunMaking(ctx, "nothing picked with " + N(entries), [&](MakingScene &s) {
            s.TakeAll();
            s.a.album.entries.resize(entries);
            s.d->mIsShowing = false;
            s.CallBool("Show", kShow);
            s.Dump("shown");
            Expect(s, !Enabled(kPaintingButton) && !Enabled(kAddButton), "nothing can be made of nothing");
        });
    }
}

DIFF_TEST(PhotoAlbumMaking_NothingForSale, 0x70a785)
{
    MakingStands stands;
    for (const uint32_t entries : {0u, 1u}) {
        gLog.clear();
        MakingScene s(ctx, 1, true);
        s.TakeAll();
        s.hasProducts = false;
        s.a.album.entries.resize(entries);
        s.Hear(kDoMessage, kSnapshotPicked, "tthumbnail_00000011_00000001.jpg");
        if (Enabled(kPaintingButton) || Enabled(kAlbumButton)) ctx.Fail("what is not sold can be bought");
        s.Counted([&s] { s.a.DropHooks(); });
        s.Finish();
        gLog.clear();
    }
}

DIFF_TEST(PhotoAlbumMaking_Snapshots, 0x70a5cd)
{
    MakingStands stands;
    for (const uint32_t count : {0u, 1u, 3u}) {
        for (int variant = 0; variant < 5; ++variant) {
            RunMaking(ctx, N(count) + " variant " + N(variant), [&](MakingScene &s) {
                s.TakeAll();
                s.bin.count = count;
                if (variant == 1) s.window.parts.erase({kNoSnapshotsId, cIGZWinText::kIID});
                if (variant == 2) s.d->mBin = nullptr;
                if (variant == 3) s.d->mManager = nullptr;
                if (variant == 4) s.Pick("tsnapshot_00000011_00000001.jpg");
                s.d->mIsShowing = false;
                s.CallBool("Show", kShow);
                s.Dump("shown");
                const bool lists = variant != 2 && variant != 3;
                Expect(s, Logged("bin.Fill(0x7a)") == lists && Logged("cursors.PushAutoCursor(0xf") == lists, "the bin is filled");
                Expect(s, Logged("label.SetCaption(\"T183,116") == (lists && count == 0 && variant != 1), "or it says why it is empty");
                Expect(s, Enabled(0xec80057a) == (lists && count != 0 && variant == 4), "the picked one can be deleted");
            });
        }
    }
}

// ---- The album ------------------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbumMaking_AddToAlbum, 0x70b0b6)
{
    MakingStands stands;
    for (const char *const picked : {"tsnapshot_00000011_00000007.jpg", "msnapshot_00000022_00000007.jpg", "snapshot_00000022_0000000a.jpg",
                                     "nsnapshot_00000000_00000003.jpg", "a picture.jpg", ""}) {
        for (int variant = 0; variant < 7; ++variant) {
            RunMaking(ctx, std::string("'") + picked + "' variant " + N(variant), [&](MakingScene &s) {
                s.TakeAll();
                if (*picked != '\0') s.Pick(picked);
                const std::string own = std::string(kAlbumDirectory) + "msnapshot_00000011_00000007.jpg";
                if (variant == 1) s.a.files[own] = 77;
                if (variant == 2) s.a.uncopyable.insert(own);
                if (variant == 3) s.a.uncopyable.insert(std::string(kAlbumDirectory) + "mthumbnail_00000011_00000007.jpg");
                if (variant == 4) s.d->mAlbum = nullptr;
                if (variant == 5) s.d->mBin = nullptr;
                if (variant == 6) s.shots.selected = -1;
                s.Click(kOnCommand, kAddButton);
                const bool fails = *picked == '\0' || variant == 4 || (variant == 2 && picked[0] == 'm');
                Expect(s, Logged("album.AddEntry(") == !fails && Logged("shots.Refill") == !fails, "the picture is in the album");
                if (picked[0] == 'm' && !fails) {
                    Expect(s, Logged("album.AddEntry(mthumbnail_00000011_00000007.jpg|msnapshot_00000011_00000007.jpg|"),
                           "as the album's own");
                    Expect(s, Logged("CopyPath(C:/a player's/Storytelling/msnapshot_") == (variant != 1), "copied, unless it was");
                }
                if (picked[0] == 't' && !fails) Expect(s, !Logged("CopyPath("), "its own is not copied");
                if (!fails) Expect(s, s.d->mPicture.IsEmpty() && Logged("bin.ShowIndex(0x4)") == (variant != 5), "nothing is picked");
            });
        }
    }
}

DIFF_TEST(PhotoAlbumMaking_RemoveShot, 0x70b0b6)
{
    MakingStands stands;
    for (const char *const shot : {"t|00000011_00000007.jpg", "|00000011_00000007.jpg", ""}) {
        for (int variant = 0; variant < 10; ++variant) {
            RunMaking(ctx, std::string("'") + shot + "' variant " + N(variant), [&](MakingScene &s) {
                s.TakeAll();
                s.a.album.entries.clear();
                s.a.NewEntry(s.a.album, "m|00000011_00000001.jpg");
                s.a.NewEntry(s.a.album, shot);
                s.a.NewEntry(s.a.album, "f|00000011_00000002.jpg");
                // Its files, and the older snapshot of the album it was copied from.
                s.a.AddFiles("", kOwnAlbum, 7, 500);
                s.a.AddFiles("t", kOwnAlbum, 7, 500);
                if (variant != 1) s.a.AddFiles("", 0x22, variant == 2 ? 8 : 7, variant == 3 ? 500 : variant == 4 ? 501 : 499);
                if (variant == 5) s.a.album.entries.pop_back();
                if (variant == 6) s.d->mShots = nullptr;
                if (variant == 7) s.d->mBin = nullptr;
                if (variant == 8) s.shots.selected = -1;
                if (variant == 9) s.a.album.entries.erase(s.a.album.entries.begin()), s.a.album.entries.pop_back(), s.shots.selected = 0;
                if (variant == 6) return; // a precondition (0x70a7cd)
                s.Click(kOnCommand, kRemoveButton);
                Expect(s, Logged("album.RemoveEntry(") && Logged("messages.Send(0xcded0e1a"), "the entry goes, and it is told");
                const bool hasShot = variant != 8;
                const bool isCopy = hasShot && shot[0] != '\0' && (variant == 0 || variant == 5 || variant == 7 || variant == 9);
                if (hasShot) Expect(s, Logged("PathDelete(") == isCopy, "the copy goes with it");
                if (variant == 1 && shot[0] == 't')
                    Expect(s, Logged("bin.SelectByName(tsnapshot_00000011_00000007.jpg)"), "it is picked in the bin");
                Expect(s, Logged("shots.Select(0x0)") == (variant == 5), "the one before the last is selected");
            });
        }
    }
    // Without an entry there are no paths (0x70a187), and the album's directory, newer than a snapshot in it, is left alone.
    for (const int32_t selected : {-1, 9}) {
        RunMaking(ctx, "without an entry at " + N(selected), [&](MakingScene &s) {
            s.TakeAll();
            {
                difftest::NotCounted notCounted;
                s.a.files[kAlbumDirectory] = 600;
            }
            s.a.AddFiles("", 0x22, 7, 499);
            s.shots.selected = selected;
            s.Click(kOnCommand, kRemoveButton);
            Expect(s, Logged("album.RemoveEntry(") && Logged("messages.Send(0xcded0e1a"), "the album is asked, and it is told");
            Expect(s, !Logged("PathSetAttributes(") && !Logged("PathDelete("), "no file is touched");
            Expect(s, !Logged("bin.SelectByName("), "nor a picture selected");
        });
    }
}

DIFF_TEST(PhotoAlbumMaking_MakeAlbum, 0x70b0b6)
{
    MakingStands stands;
    for (const uint32_t id : {0x9abcdef0u, 0x12u}) {
        RunMaking(ctx, "album " + Hex(id), [&](MakingScene &s) {
            s.TakeAll();
            s.a.album.id = id;
            s.Click(kOnCommand, kAlbumButton);
            Expect(s, Logged("manager.SaveAlbum") && Logged("target.SetArgument(0x2," + Hex(id >> 16) + ")") && s.d->mState == 2,
                   "the script gets the album");
        });
    }
}

// ---- The painting ---------------------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbumMaking_MakePainting, 0x70b0b6)
{
    MakingStands stands;
    for (int variant = 0; variant < 12; ++variant) {
        RunMaking(ctx, "variant " + N(variant), [&](MakingScene &s) {
            s.TakeAll();
            if (variant != 1) s.Pick("tsnapshot_00000011_00000007.jpg");
            if (variant == 2) s.d->mObject = nullptr;
            if (variant == 3) s.hasInfo = false;
            if (variant == 4) s.hasModel = false;
            if (variant == 5) s.savesTexture = false;
            if (variant == 6) s.savesMaterial = false;
            if (variant == 7) s.d->mPictureId = 0x77; // its names are chosen
            if (variant == 8) s.objectArguments[1] = 1;
            if (variant == 9) s.objectArguments[1] = 2;
            if (variant == 10) s.objectArguments[1] = 3;
            if (variant == 11) s.objectArguments[0] = -1;
            s.Click(kOnCommand, kPaintingButton);
            Expect(s, Logged("target.SetArgument(0x0,0x1)") && s.d->mState == 2 && Logged("EndModal("), "the script gets the painting");
            const bool saves = variant != 1 && variant != 5;
            Expect(s, Logged("SaveMaterial(") == saves, "the texture first");
            Expect(s, Logged("model.ForEachSkinExtension(") == (saves && variant != 2 && variant != 4 && variant != 6) &&
                          Logged("boundObject.SetPhaseState(0x1)") == (saves && variant != 2 && variant != 4 && variant != 6),
                   "the object shows it");
            if (variant == 0) {
                Expect(s, Logged("SaveTexture(canvas,painting_1a2b3c4d,lotSegment)"), "saved in the lot");
                Expect(s, Logged("LoadPictureFile(C:/a player's/Storytelling/tsnapshot_00000011_00000007.jpg,canvas,0x16,0xff102030)"),
                       "it is the picture");
                Expect(s, Logged("target.SetArgument(0x5,0x1a2b)") && Logged("target.SetArgument(0x4,0x3c4d)"), "its id is told");
                Expect(s, Logged("object text 0x87,0x5,0x44440001"), "the object's own subset");
            }
            if (variant == 8) Expect(s, Logged("object text 0x87,0x5,0x44440002"), "its semi-globals' subset");
            if (variant == 9) Expect(s, Logged("object text 0x87,0x5,0x7fd46cd0"), "a global subset");
            if (variant == 7) Expect(s, !Logged("CreateGuid"), "the names are chosen once");
        });
    }
}

DIFF_TEST(PhotoAlbumMaking_NoCanvas, 0x70b0b6)
{
    MakingStands stands;
    RunMaking(ctx, "no canvas", [](MakingScene &s) {
        s.TakeAll();
        s.d->mPainting = nullptr;
        s.Pick("tsnapshot_00000011_00000007.jpg");
        s.Click(kOnCommand, kPaintingButton);
        Expect(s, !Logged("SaveTexture("), "there is nothing to save");
        std::erase_if(gLog, [](const std::string &line) { return line.find("LoadPictureFile(") == 0; }); // a narrowing
    });
}

// ---- All of it, with the real bins ------------------------------------------------------------------------------------

DIFF_TEST(PhotoAlbumMaking_WholeRun, 0x70a5cd)
{
    MakingStands stands;
    for (const bool paints : {false, true}) {
        RunMaking(ctx, paints ? "a painting" : "an album", [&](MakingScene &s) {
            s.a.album.entries.clear();
            for (uint32_t i = 0; i < 4; ++i) s.a.AddFiles(std::string(1, "tmfn"[i]), kFamilyAlbum, i, 100 + i);
            s.a.AddFiles("", kFamilyAlbum, 5, 90);
            s.a.AddFiles("t", 0x99, 6, 95);
            for (const auto &[path, time] : s.a.files) s.a.NewPicture(path, 640, 480);
            s.CallVoid("SetTarget", kSetTarget, s.target.get());
            s.CallVoid("Bind", kBind, s.handle.get(), static_cast<const void *>(nullptr));
            s.CallBool("Show", kShow);
            s.Dump("shown");
            auto *const bin = static_cast<cTSWinProcSnapshotBin *>(s.d->mBin.Get());
            Expect(s, bin->mNames.size() == 4, "the family's snapshots with a kind letter are offered");
            const uint32_t place = 1;
            s.Hear(kDoMessage, kSnapshotPicked, "mthumbnail_00000033_00000001.jpg", &place);
            Expect(s, Logged("frame.SetImage(scaled)"), "it is shown");
            if (!paints) {
                s.Click(kOnCommand, kAddButton);
                Expect(s, Logged("album.AddEntry(mthumbnail_00000011_00000001.jpg|"), "it is added");
                auto *const shots = static_cast<cTSWinProcAlbumShotsBin *>(s.d->mShots.Get());
                s.Counted([&] { static_cast<cITSWinProcAlbumShotsBin *>(shots)->Select(0); });
                const long offered = long(bin->mNames.size());
                s.Click(kOnCommand, kRemoveButton);
                if (s.side == 0) s.blocks -= 2 * offered; // the original's leak: a long text for each picture
                s.Click(kOnCommand, kAlbumButton);
            } else {
                s.Click(kOnCommand, kPaintingButton);
                Expect(s, Logged("model.ForEachSkinExtension("), "it is on the object");
            }
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
            s.Dump("gone");
        });
    }
}

} // namespace
} // namespace clothing_test
