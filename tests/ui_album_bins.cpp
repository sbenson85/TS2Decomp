// Differential tests for the storytelling album's bins (lane 261223zp; src/ui/): cTSWinProcSnapshotBin,
// cTSWinProcAlbumShotsBin and cTSWinProcAlbumBlogBin, with the thumbnails they make. The world: tests/ui_album_widgets_fx.h;
// how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run
// through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - The holiday badges are compared by which are shown in the end (tests/ui_album_thumbnails.cpp, 0x762321 and 0x763f50).
//  - The grid's cell size is set before the runs: cTSWinProcGrid's constructor never writes it (0x7464a0, 0x74664c).
//  - SelectByName leaks a string for each picture in the original (0x763ca7); ours makes none. The leak is measured and left
//    out of the comparison.
//  - GetSelectedName with a selection past the end of the list, which Fill can leave behind, reads past the end in the
//    original (0x7633d7 checks for no selection only); ours answers false. Checked on ours alone (SnapshotBin_Selection).
//  - A bin without cells: the snapshots' ShowIndex (0x763d18) and the shots' Move (0x761f6e) divide by their number in the
//    original; ours stay on their page. Checked on ours alone (the same test).
//  - The place and the entry's number of a shots' or blog's thumbnail that shows no entry yet, which the original's
//    constructors leave as they were (0x761a56, 0x764d19) and Highlight reads from its hidden cells: the runs set them to 0.
// Preconditions (the original reads through these unchecked): the UI's album manager and a current album (0x763441) and the
// game state (0x7634de) when Fill reads the directory, the message servers (0x764bd2, 0x762755) and the window manager (0x76249b).
//
// The helpers these classes share, which nothing names by an RVA:
// testselect: src/ui/AlbumPictures.cpp

#include "ui_album_widgets_fx.h"

#include "ui/cTSWinProcAlbumBlogBin.h"
#include "ui/cTSWinProcAlbumBlogBinThumbnail.h"
#include "ui/cTSWinProcAlbumShotsBin.h"
#include "ui/cTSWinProcAlbumShotsThumbnail.h"
#include "ui/cTSWinProcSnapshotBin.h"
#include "ui/cTSWinProcSnapshotThumbnail.h"

namespace clothing_test {
namespace {

using Snapshots = cTSWinProcSnapshotBin;
using SA = cTSWinProcSnapshotBinAdapters;
using Shots = cTSWinProcAlbumShotsBin;
using HA = cTSWinProcAlbumShotsBinAdapters;
using Blog = cTSWinProcAlbumBlogBin;
using BA = cTSWinProcAlbumBlogBinAdapters;
using GridCell = cTSWinProcGrid::GridCell;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSnapshotBin+0", Snapshots::kOriginalVTable, &Snapshots::OwnVTable},
    {"cTSWinProcSnapshotBin+8", Snapshots::kOriginalGridVTable, &Snapshots::OwnGridVTable},
    {"cTSWinProcSnapshotBin+c", Snapshots::kOriginalMsgTargetVTable, &Snapshots::OwnMsgTargetVTable},
    {"cTSWinProcSnapshotBin+160", Snapshots::kOriginalFaceVTable, &Snapshots::OwnFaceVTable},
    {"cTSWinProcSnapshotBin+164", Snapshots::kOriginalMsgTarget2VTable, &Snapshots::OwnMsgTarget2VTable},
    {"cTSWinProcAlbumShotsBin+0", Shots::kOriginalVTable, &Shots::OwnVTable},
    {"cTSWinProcAlbumShotsBin+8", Shots::kOriginalGridVTable, &Shots::OwnGridVTable},
    {"cTSWinProcAlbumShotsBin+c", Shots::kOriginalMsgTargetVTable, &Shots::OwnMsgTargetVTable},
    {"cTSWinProcAlbumShotsBin+160", Shots::kOriginalFaceVTable, &Shots::OwnFaceVTable},
    {"cTSWinProcAlbumShotsBin+164", Shots::kOriginalMsgTarget2VTable, &Shots::OwnMsgTarget2VTable},
    {"cTSWinProcAlbumBlogBin+0", Blog::kOriginalVTable, &Blog::OwnVTable},
    {"cTSWinProcAlbumBlogBin+8", Blog::kOriginalGridVTable, &Blog::OwnGridVTable},
    {"cTSWinProcAlbumBlogBin+c", Blog::kOriginalMsgTargetVTable, &Blog::OwnMsgTargetVTable},
    {"cTSWinProcAlbumBlogBin+160", Blog::kOriginalFaceVTable, &Blog::OwnFaceVTable},
    {"cTSWinProcAlbumBlogBin+164", Blog::kOriginalMsgTarget2VTable, &Blog::OwnMsgTarget2VTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr int kFace = 0x160, kHears = 0x164;
constexpr uint32_t kClick = 0x287259f6;
constexpr uint32_t kUnknownIids[] = {1u, 0x22e85d8eu, 0xdeadbeefu};

// What the three scenes have in common. The entries of `T`'s adapters are the scene's business.
template <class T> struct BinScene : AlbumScene<T> {
    using Base = AlbumScene<T>;
    using Base::d;

    BinScene(difftest::Context &context, int whichSide, bool directRoute, const Entry &constructor, const Entry &destructor)
        : Base(context, whichSide, directRoute, constructor, destructor)
    {
        const InFake inFake;
        for (const auto &[offset, name] : {std::pair{0xc, "self+c"}, {kFace, "self+160"}, {kHears, "self+164"}})
            this->names[this->Face(offset)] = name;
        d->mCellWidth = 40;
        d->mCellHeight = 31;
        WindowThing &area = this->NewWindow("thumbArea", 0x1006, this->window);
        area.width = 130;
        area.height = 100;
        this->a.Extend(area);
    }
    void ComeUp(const Entry &entry)
    {
        WindowMessage message = Message(0);
        this->CallBool("OnGenMessage5", entry, this->window.get(), &message);
    }
    void GoAway(const Entry &entry)
    {
        WindowMessage message = Message(0);
        this->CallBool("OnGenMessage6", entry, this->window.get(), &message);
    }
    // The face's Show, Hide, IsVisible and GetWindow, `first` the first of the four slots (0x5db0a4, 0x5da161, 0x661f79 and
    // 0x5da154 for the snapshots and the shots).
    void AskWindow(int first)
    {
        void *const face = this->Face(kFace);
        cc_test::CallSlot<void>(face, first);
        cc_test::CallSlot<void>(face, first + 1);
        std::string text = "visible";
        for (const bool visible : {true, false}) {
            this->a.visible[&this->window] = visible;
            text += " " + N(cc_test::CallSlot<bool>(face, first + 2));
        }
        Log(text + " window " + Tag(cc_test::CallSlot<void *>(face, first + 3)));
    }
    // The grid's own count of items (0x65ef9e, the blog's 0x5da144) and the face's, `slot` (0x761da2, the blog's 0x76524f).
    void AskCounts(int slot)
    {
        Log("items " + N(cc_test::CallSlot<uint32_t>(this->object, 25)) + " " +
            N(cc_test::CallSlot<uint32_t>(this->Face(kFace), slot)));
    }
    void SendCommand(const Entry &entry, uint32_t command, uint32_t second, uint32_t third)
    {
        WindowMessage message = Message(3, command, second, third);
        this->CallBool(("OnCommand " + Hex(command) + " " + Hex(second) + " " + Hex(third)).c_str(), entry, this->window.get(),
                       &message);
        if (command == kClick) Log("active " + N(d->mActiveCommands.size()));
        this->Dump("commanded");
    }
};

// A message as the album's windows post them.
cRZAutoRefCount<cRZMessage2Standard> MakeMessage(uint32_t type)
{
    const InFake inFake;
    return nTSUI::album::NewMessage(type);
}

// The cell functions: a cell of the bin's own, and one with another window procedure in it.
template <class S>
void TryCells(difftest::Context &ctx, const Entry &create, const Entry &populate, const Entry &setIndex,
              const std::function<void(S &)> &prepare, const std::function<std::string(cIGZWinProc *)> &numbers)
{
    for (const int variant : {0, 1, 2}) {
        RunAlbum<S>(ctx, "a new cell, variant " + N(variant), [&](S &s) {
            s.cellLoads = variant != 1;
            prepare(s);
            GridCell cell;
            s.CallBool("CreateCell", create, variant == 2 ? nullptr : s.window.get(), &cell);
            Log("cell " + RefText(cell.mWindow) + " " + N(cell.mWinProc.Get() != nullptr));
            Expect(s, (cell.mWinProc.Get() != nullptr) == (variant != 1), "there is a thumbnail");
            if (cell.mWinProc) Log("refs " + N(int32_t(vtpair::WordAt(cell.mWinProc.Get(), 4))));
            for (const uint32_t index : {0u, 1u, 2u, 3u, 0x80000000u}) {
                s.CallVoid("SetCellIndex", setIndex, &cell, index);
                if (cell.mWinProc) Log("numbers " + numbers(cell.mWinProc.Get()));
                s.CallBool("PopulateCell", populate, &cell, index);
            }
            Log(s.a.StateText());
            s.Counted([&] {
                cell = GridCell{};
                s.a.DropHooks();
            });
        });
    }
    RunAlbum<S>(ctx, "a cell of another kind", [&](S &s) {
        prepare(s);
        GridCell cell;
        cell.mWinProc = s.host.template As<cIGZWinProc>();
        s.CallVoid("SetCellIndex, no window", setIndex, &cell, 1u);
        cell.mWindow = s.window.template As<Win>();
        s.CallVoid("SetCellIndex", setIndex, &cell, 1u);
        s.CallBool("PopulateCell", populate, &cell, 0u);
        cell.mWinProc = nullptr;
        s.CallVoid("SetCellIndex, no procedure", setIndex, &cell, 2u);
        s.CallBool("PopulateCell, no procedure", populate, &cell, 0u);
    });
}

template <class S> void AskInterfaces(difftest::Context &ctx, const Entry &entry, uint32_t own)
{
    for (const uint32_t iid : kUnknownIids)
        RunAlbum<S>(ctx, "iid " + Hex(iid), [&](S &s) { AskInterface(s, entry, iid, {8, 0xc, kFace, kHears}); });
    for (const uint32_t iid : {own, uint32_t(cIGZMessageTarget2::kMessageTarget2Iid), uint32_t(cITSWinProcGrid::kIID)})
        RunAlbum<S>(ctx, "iid " + Hex(iid), [&](S &s) { AskInterface(s, entry, iid, {8, 0xc, kFace, kHears}, false); });
}

// ---- cTSWinProcSnapshotBin ------------------------------------------------------------------------------------------

const Entry kSnapshotsConstructor{0x762e8a, 0, -1, &cTSWinProcSnapshotBin_Constructor};
const Entry kSnapshotsDeletingDestructor{0x7630e6, 0, 5, Code(&SA::DeletingDestructor)};
const Entry kSnapshotsQueryInterface{0x763a89, 0, 0, Code(&SA::QueryInterface)};
const Entry kSnapshotsOnGenMessage5{0x76455b, 0, 6, Code(&SA::OnGenMessage5)};
const Entry kSnapshotsOnGenMessage6{0x764ba4, 0, 7, Code(&SA::OnGenMessage6)};
const Entry kSnapshotsOnCommand{0x764af7, 0, 13, Code(&SA::OnCommand)};
const Entry kSnapshotsPopulateCell{0x76447d, 0, 27, Code(&SA::PopulateCell)};
const Entry kSnapshotsCreateCell{0x76313e, 0, 28, Code(&SA::CreateCell)};
const Entry kSnapshotsSetCellIndex{0x764406, 0, 30, Code(&SA::SetCellIndex)};
const Entry kSnapshotsOnGridCommand{0x764793, 0, 39, Code(&SA::OnGridCommand)};
const Entry kSnapshotsOnSizeChanged{0x764c18, 0, 41, Code(&SA::OnSizeChanged)};
const Entry kSnapshotsSetAlbum{0x763b25, kFace, 4, Code(&SA::SetAlbum)};
const Entry kSnapshotsFill{0x7633fd, kFace, 6, Code(&SA::Fill)};
const Entry kSnapshotsGetPictureName{0x764539, kFace, 12, Code(&SA::GetPictureName)};
const Entry kSnapshotsGetCount{0x763a6c, kFace, 13, Code(&SA::GetCount)};
const Entry kSnapshotsClear{0x763127, kFace, 14, Code(&SA::Clear)};
const Entry kSnapshotsSelectByName{0x763c7c, kFace, 15, Code(&SA::SelectByName)};
const Entry kSnapshotsShowIndex{0x763d12, kFace, 16, Code(&SA::ShowIndex)};
const Entry kSnapshotsGetSelectedName{0x7633d3, kFace, 17, Code(&SA::GetSelectedName)};
const Entry kSnapshotsDoMessage{0x76324c, kHears, 3, Code(&SA::DoMessage)};
const Entry kSnapshotsReset{0x763a76, 0, -1, Code(&SA::Reset)};
const Entry kSnapshotsPick{0x7649de, 0, -1, Code(&SA::Pick)};
const Entry kSnapshotsIsWanted{0x763292, 0, -1, Code(&SA::IsWanted)};

struct SnapshotsScene : BinScene<Snapshots> {
    SnapshotsScene(difftest::Context &context, int whichSide, bool directRoute)
        : BinScene(context, whichSide, directRoute, kSnapshotsConstructor, kSnapshotsDeletingDestructor)
    {
        const InFake inFake;
        window.width = 200;
        // The album's own, without a letter and of each kind; others'; one of them a copy of the album's own.
        a.AddFiles("", kFamilyAlbum, 1, 100);
        a.AddFiles("t", kFamilyAlbum, 2, 90);
        a.AddFiles("f", kFamilyAlbum, 3, 110);
        a.AddFiles("m", kFamilyAlbum, 4, 80);
        a.AddFiles("n", kFamilyAlbum, 5, 110);
        a.AddFiles("", kHoodAlbum, 6, 70);
        a.AddFiles("t", kHoodAlbum, 7, 120);
        a.AddFiles("t", kHoodAlbum, 2, 60);
        a.AddFiles("", kOwnAlbum, 8, 130);
        a.files[kAlbumDirectory + std::string("something else.txt")] = 500;
    }
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        a.FillSnapshotCell(cell);
        return cell;
    }
    std::string Fields() override
    {
        std::string text = GridText(d) + " selected=" + N(int32_t(d->mSelected)) + " album=" + Hex(d->mAlbumId) + "," +
                           RefText(d->mAlbum) + " gridRows=" + N(d->mGridRows) + " names=";
        for (const auto &name : d->mNames) text += TextOf(name.Get()) + " ";
        return text + a.StateText();
    }
    void Fill(uint32_t kinds) { CallVoid("Fill", kSnapshotsFill, kinds); }
};

void RunSnapshots(difftest::Context &ctx, const std::string &what, const std::function<void(SnapshotsScene &)> &body)
{
    RunAlbum<SnapshotsScene>(ctx, what, body);
}

DIFF_TEST(SnapshotBin_Lifetime, 0x762e8a)
{
    AlbumStands stands;
    RunSnapshots(ctx, "constructed", [](SnapshotsScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Snapshots::kOriginalVTable},
                      {8, Snapshots::kOriginalGridVTable},
                      {0xc, Snapshots::kOriginalMsgTargetVTable},
                      {kFace, Snapshots::kOriginalFaceVTable},
                      {kHears, Snapshots::kOriginalMsgTarget2VTable}});
    });
    DestroyedByEither<SnapshotsScene, Snapshots>(ctx, 0x762fa1, &cTSWinProcSnapshotBin_Destructor,
                                                 kSnapshotsDeletingDestructor, [](SnapshotsScene &s) {
                                                     s.ComeUp(kSnapshotsOnGenMessage5);
                                                     s.d->mAlbum = s.a.album.As<cIAlbum>();
                                                     s.Fill(0);
                                                     s.a.DropHooks();
                                                 });
}

DIFF_TEST(SnapshotBin_RowsConstructor, 0x762dd9)
{
    AlbumStands stands;
    RunSnapshots(ctx, "three rows", [](SnapshotsScene &s) {
        using Fn = void *(__thiscall *)(void *, uint32_t);
        // The scene's object made again, with the other constructor.
        s.Counted([&s] {
            cc_test::CallSlot<void *>(s.object, 5, 0u);
            const auto construct = s.side == 0 ? s.ctx.Original<Fn>(0x762dd9)
                                               : reinterpret_cast<Fn>(const_cast<uint8_t *>(&cTSWinProcSnapshotBin_RowsConstructor));
            construct(s.object, 3);
            s.d->mCellWidth = 40;
            s.d->mCellHeight = 31;
        });
        s.Dump("new");
        LogTables(s, {{0, Snapshots::kOriginalVTable},
                      {8, Snapshots::kOriginalGridVTable},
                      {0xc, Snapshots::kOriginalMsgTargetVTable},
                      {kFace, Snapshots::kOriginalFaceVTable},
                      {kHears, Snapshots::kOriginalMsgTarget2VTable}});
        s.ComeUp(kSnapshotsOnGenMessage5);
        s.Dump("came");
        Expect(s, s.d->mRows[0] == 3 && s.d->mRows[1] == 3, "it has three rows");
    });
}

DIFF_TEST(SnapshotBin_QueryInterface, 0x763a89)
{
    AlbumStands stands;
    AskInterfaces<SnapshotsScene>(ctx, kSnapshotsQueryInterface, cITSWinProcSnapshotBin::kIid);
}

DIFF_TEST(SnapshotBin_WindowComesAndGoes, 0x76455b)
{
    AlbumStands stands;
    RunSnapshots(ctx, "window", [](SnapshotsScene &s) {
        s.AskWindow(7); // without a window yet
        s.CallVoid("SetAlbum", kSnapshotsSetAlbum, s.a.album.get());
        s.ComeUp(kSnapshotsOnGenMessage5);
        s.Dump("came");
        s.AskWindow(7);
        s.Fill(0);
        s.Dump("filled");
        s.GoAway(kSnapshotsOnGenMessage6);
        Expect(s, Logged("oldMessages.RemoveNotification(self+c,0x5ab4fe71)"), "the old message server is told");
        Expect(s, s.d->mNames.empty() && !s.d->mAlbum, "it lets go of the pictures and the album");
    });
    RunSnapshots(ctx, "album id", [](SnapshotsScene &s) {
        void *const face = s.Face(kFace);
        cc_test::CallSlot<void>(face, 3, 0x12345678u);
        Log(Hex(cc_test::CallSlot<uint32_t>(face, 5)));
        s.CallVoid("SetAlbum", kSnapshotsSetAlbum, s.a.otherAlbum.get());
        Log(Hex(cc_test::CallSlot<uint32_t>(face, 5)));
        s.CallVoid("SetAlbum", kSnapshotsSetAlbum, s.a.album.get());
    });
}

DIFF_TEST(SnapshotBin_Fill, 0x7633fd)
{
    AlbumStands stands;
    for (int variant = 0; variant < 9; ++variant) {
        for (const uint32_t kinds : {0x00u, 0x06u, 0x02u, 0x0au, 0x12u, 0x22u, 0x42u, 0x7eu, 0x80u, 0x84u, 0xf8u, 0xfau, 0x82u, 0x8au}) {
            if (variant != 0 && kinds != 0 && kinds != 0x7a && kinds != 0x7e && kinds != 0xfa) continue;
            RunSnapshots(ctx, "variant " + N(variant) + " kinds " + Hex(kinds), [&](SnapshotsScene &s) {
                AlbumThing &album = variant == 2 ? s.a.otherAlbum : s.a.album;
                s.a.NewEntry(album, "|00000033_00000001.jpg"); // it shows this one already
                s.a.NewEntry(album, "f|00000033_00000003.jpg");
                if (variant == 1) s.d->mAlbumId = 0x22;
                if (variant == 2) s.d->mAlbum = album.As<cIAlbum>();
                if (variant == 3) s.a.currentFamily = nullptr;         // the album's id is the owner's
                if (variant == 4) s.a.currentFamily = nullptr, s.d->mAlbumId = kFamilyAlbum;
                if (variant == 5) s.a.files.clear();
                if (variant == 6) s.a.currentFamily = &s.a.joneses;
                if (variant == 7) s.ComeUp(kSnapshotsOnGenMessage5);
                if (variant == 8) s.d->mSelected = 1, s.ComeUp(kSnapshotsOnGenMessage5);
                s.Fill(kinds);
                s.Dump("filled");
                Log("count " + N(cc_test::CallSlot<uint32_t>(s.object, 25)) + " " +
                    N(cc_test::CallSlot<uint32_t>(s.Face(kFace), 11)));
                if (variant == 0 && kinds == 0)
                    Expect(s, Logged("names=thumbnail_00000011_00000008.jpg tthumbnail_00000022_00000007.jpg"), "newest first");
                if (variant == 7 && kinds == 0) Expect(s, Logged("LoadPicture("), "the thumbnails are shown");
                s.Fill(kinds); // again: the list starts anew
                s.Dump("filled again");
            });
        }
    }
}

DIFF_TEST(SnapshotBin_IsWanted, 0x763292)
{
    AlbumStands stands;
    for (const char *pattern : {"thumbnail_", "thumbnail_00000033_"}) {
        RunSnapshots(ctx, pattern, [&](SnapshotsScene &s) {
            std::string answers;
            for (const char *name : {"thumbnail_00000033_1.jpg", "tthumbnail_00000033_1.jpg", "fthumbnail_00000033_1.jpg",
                                     "mthumbnail_00000033_1.jpg", "nthumbnail_00000033_1.jpg", "xthumbnail_00000033_1.jpg",
                                     "tthumbnail_00000022_1.jpg", "tsnapshot_00000033_1.jpg", ""}) {
                for (uint32_t kinds = 0; kinds < 0x100; kinds += 2) {
                    difftest::NotCounted notCounted;
                    const bool wanted = s.Call<bool>(kSnapshotsIsWanted, cRZString(name), cRZString(pattern), kinds);
                    answers += wanted ? '1' : '0';
                }
                answers += ' ';
            }
            Log(answers);
        });
    }
}

DIFF_TEST(SnapshotBin_Cells, 0x76447d)
{
    AlbumStands stands;
    TryCells<SnapshotsScene>(ctx, kSnapshotsCreateCell, kSnapshotsPopulateCell, kSnapshotsSetCellIndex, [](SnapshotsScene &s) {
        s.a.NewPicture(std::string(kAlbumDirectory) + "thumbnail_00000011_00000008.jpg", 128, 96);
        s.d->mAlbumId = kFamilyAlbum;
        s.d->mSelected = 1;
        s.Fill(0x7e);
        s.Fill(0);
        s.Dump("three pictures");
    }, [](cIGZWinProc *procedure) {
        auto *const thumbnail = static_cast<cTSWinProcSnapshotThumbnail *>(procedure);
        return N(thumbnail->GetIndex()) + " " + N(thumbnail->GetCell());
    });
}

DIFF_TEST(SnapshotBin_Commands, 0x764af7)
{
    AlbumStands stands;
    for (const uint32_t button : {0x4c86a430u, 0x4c86a436u, 0x4c86a43cu, 0xec80057au, 0x1002u, 0u}) {
        RunSnapshots(ctx, "button " + Hex(button), [&](SnapshotsScene &s) {
            s.ComeUp(kSnapshotsOnGenMessage5);
            s.d->mSelected = 2;
            s.SendCommand(kSnapshotsOnCommand, kClick, button, 0);
            WindowMessage message = Message(3, kClick, button);
            s.CallBool("OnGridCommand", kSnapshotsOnGridCommand, s.window.get(), &message);
            if (button == 0xec80057au) Expect(s, Logged("messages.Post(0xad6c1a20,data1 0x2)"), "the viewer deletes it");
            if (button == 0x4c86a430u) Expect(s, Logged("messages.Post(0x6c802ae8,data1 0x1)"), "somebody is told");
            if (button == 0x4c86a43cu) Expect(s, s.d->mNames.size() == 1, "the album's own from home");
        });
    }
    for (const auto &[index, cell] : {std::pair{0u, 0u}, {1u, 1u}, {2u, 8u}, {3u, 1u}, {0u, 9u}, {40u, 0u}, {0u, 40u}}) {
        for (const int variant : {0, 1}) {
            RunSnapshots(ctx, "picked " + N(index) + " in " + N(cell) + " variant " + N(variant), [&](SnapshotsScene &s) {
                s.ComeUp(kSnapshotsOnGenMessage5);
                s.Fill(0);
                if (variant == 1) s.d->mWindow = nullptr;
                s.SendCommand(kSnapshotsOnCommand, 0x8c854934, index, cell);
                if (variant == 0 && index == 1)
                    Expect(s, Logged("messages.Post(0x977cae0,data1 0x1,\"tthumbnail_00000022_00000007.jpg\")"), "it is said");
            });
        }
    }
    RunSnapshots(ctx, "picked directly", [](SnapshotsScene &s) {
        s.ComeUp(kSnapshotsOnGenMessage5);
        s.Fill(0);
        s.CallVoid("Pick", kSnapshotsPick, 2u, 5u); // of three
        s.Dump("picked");
    });
    RunSnapshots(ctx, "another command", [](SnapshotsScene &s) { s.SendCommand(kSnapshotsOnCommand, 0x12345, 1, 1); });
}

DIFF_TEST(SnapshotBin_Selection, 0x764539)
{
    AlbumStands stands;
    RunSnapshots(ctx, "names", [](SnapshotsScene &s) {
        s.ComeUp(kSnapshotsOnGenMessage5);
        s.Fill(0);
        for (const uint32_t index : {0u, 3u, 8u, 9u, 0xffffffffu}) {
            const char *const name = s.Call<const char *>(kSnapshotsGetPictureName, index);
            Log("picture " + N(index) + " " + (name ? name : "null"));
        }
        Log("count " + N(s.Call<uint32_t>(kSnapshotsGetCount)));
        s.AskCounts(11);
        std::unique_ptr<cRZString> out;
        s.Counted([&] { out = std::make_unique<cRZString>("as it was"); });
        for (const uint32_t selected : {0xffffffffu, 0u, 2u}) {
            s.d->mSelected = selected;
            s.CallBool("GetSelectedName", kSnapshotsGetSelectedName, static_cast<cIGZString *>(out.get()));
            Log(out->ToChar());
        }
        s.d->mSelected = 3; // the original reads past the three names; ours has no selection
        if (s.side == 1) Expect(s, !s.d->GetSelectedName(out.get()), "a selection the names no longer reach is none");
        s.Counted([&] { out = nullptr; });
        for (const uint32_t index : {0u, 5u, 8u, 100u}) {
            s.CallVoid("ShowIndex", kSnapshotsShowIndex, index);
            s.Dump("shown");
        }
        s.d->mSelected = 1;
        s.CallVoid("Reset", kSnapshotsReset);
        s.Dump("reset");
        s.d->mSelected = 3;
        s.d->mCurrentPage = 1;
        s.CallVoid("Clear", kSnapshotsClear);
        s.Dump("cleared");
        Expect(s, s.d->mNames.empty() && s.d->mSelected == Snapshots::kNoSelection && s.d->mCurrentPage == 0, "it is empty");
    });
    RunSnapshots(ctx, "more than a page", [](SnapshotsScene &s) {
        for (uint32_t i = 0; i < 20; ++i) s.a.AddFiles("", kHoodAlbum, 0x20 + i, 200 + i);
        s.ComeUp(kSnapshotsOnGenMessage5);
        s.Fill(0);
        for (const uint32_t index : {0u, 8u, 9u, 17u, 18u, 22u}) {
            s.CallVoid("ShowIndex", kSnapshotsShowIndex, index);
            s.Dump("shown");
        }
        Expect(s, s.d->mCurrentPage != 0, "a later page");
    });
    for (const char *name : {"tthumbnail_00000022_00000007.jpg", "nothing", "without cells"}) {
        RunSnapshots(ctx, std::string("by name ") + name, [&](SnapshotsScene &s) {
            if (std::string(name) != "without cells") s.ComeUp(kSnapshotsOnGenMessage5);
            s.Fill(0);
            s.d->mSelected = 1;
            const long before = s.blocks;
            s.CallVoid("SelectByName", kSnapshotsSelectByName, name);
            if (s.side == 0) { // the original's leak
                Expect(s, s.blocks > before, "the original leaks a string for each picture");
                s.blocks = before;
            }
            s.Dump("selected");
        });
    }
}

DIFF_TEST(SnapshotBin_OnSizeChanged, 0x764c18)
{
    AlbumStands stands;
    for (const int variant : {0, 1, 2}) {
        RunSnapshots(ctx, "variant " + N(variant), [&](SnapshotsScene &s) {
            if (variant != 2) s.d->mWindow = s.window.As<Win>();
            if (variant != 1) s.a.userData[&s.window] = U(s.mainWindow.get());
            s.CallVoid("OnSizeChanged", kSnapshotsOnSizeChanged);
            Expect(s, Logged("mainWindow.DoMessage(0x3/0x8c73179e/") == (variant == 0), "the owner is told");
        });
    }
}

DIFF_TEST(SnapshotBin_DoMessage, 0x76324c)
{
    AlbumStands stands;
    RunSnapshots(ctx, "a message", [](SnapshotsScene &s) {
        const auto message = MakeMessage(0x2dee4658);
        s.CallBool("DoMessage", kSnapshotsDoMessage, static_cast<void *>(static_cast<cIGZMessage2 *>(message.Get())));
        Log("refs " + N(int32_t(vtpair::WordAt(message.Get(), 4))));
    });
}

// ---- cTSWinProcAlbumShotsBin ----------------------------------------------------------------------------------------

const Entry kShotsConstructor{0x76194a, 0, -1, &cTSWinProcAlbumShotsBin_Constructor};
const Entry kShotsDeletingDestructor{0x761bbc, 0, 5, Code(&HA::DeletingDestructor)};
const Entry kShotsQueryInterface{0x761fb5, 0, 0, Code(&HA::QueryInterface)};
const Entry kShotsOnGenMessage5{0x7626ee, 0, 6, Code(&HA::OnGenMessage5)};
const Entry kShotsOnGenMessage6{0x762b0c, 0, 7, Code(&HA::OnGenMessage6)};
const Entry kShotsOnCommand{0x762a02, 0, 13, Code(&HA::OnCommand)};
const Entry kShotsSetPage{0x762481, 0, 26, Code(&HA::SetPage)};
const Entry kShotsPopulateCell{0x7625af, 0, 27, Code(&HA::PopulateCell)};
const Entry kShotsCreateCell{0x761bfd, 0, 28, Code(&HA::CreateCell)};
const Entry kShotsSetCellIndex{0x762543, 0, 30, Code(&HA::SetCellIndex)};
const Entry kShotsOnGridCommand{0x762900, 0, 39, Code(&HA::OnGridCommand)};
const Entry kShotsSetAlbum{0x7624b4, kFace, 4, Code(&HA::SetAlbum)};
const Entry kShotsRefill{0x76265e, kFace, 6, Code(&HA::Refill)};
const Entry kShotsSelect{0x762513, kFace, 13, Code(&HA::Select)};
const Entry kShotsGetSelectedThumbnail{0x761dad, kFace, 14, Code(&HA::GetSelectedThumbnail)};
const Entry kShotsDoMessage{0x761d0b, kHears, 3, Code(&HA::DoMessage)};
const Entry kShotsReadEntries{0x761de3, 0, -1, Code(&HA::ReadEntries)};
const Entry kShotsHighlight{0x76297a, 0, -1, Code(&HA::Highlight)};
const Entry kShotsUpdateMoveButtons{0x762699, 0, -1, Code(&HA::UpdateMoveButtons)};
const Entry kShotsMove{0x761ed7, 0, -1, Code(&HA::Move)};

// Entries for both of the bins that list the album's.
template <class S> void AddEntries(S &s, AlbumThing &album, int count)
{
    for (int i = 0; i < count; ++i) s.a.NewEntry(album, std::string(1, "tmfn"[i % 4]) + "|00000011_0000000" + N(i) + ".jpg");
}

struct ShotsScene : BinScene<Shots> {
    ShotsScene(difftest::Context &context, int whichSide, bool directRoute)
        : BinScene(context, whichSide, directRoute, kShotsConstructor, kShotsDeletingDestructor)
    {
        AddEntries(*this, a.album, 6);
        AddEntries(*this, a.otherAlbum, 1);
        a.NewPicture(std::string(kAlbumDirectory) + "tthumbnail_00000011_00000000.jpg", 128, 96);
    }
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        a.FillShotCell(cell);
        return cell;
    }
    std::string Fields() override
    {
        std::string text = GridText(d) + " selected=" + N(d->mSelected) + " album=" + Hex(d->mAlbumId) + "," +
                           RefText(d->mAlbum) + " layout=" + N(d->mLayout) + " entries=";
        for (const auto &entry : d->mEntries) text += RefText(entry) + " ";
        return text + a.StateText();
    }
    void Prepare()
    {
        ComeUp(kShotsOnGenMessage5);
        CallVoid("Refill", kShotsRefill);
    }
};

void RunShots(difftest::Context &ctx, const std::string &what, const std::function<void(ShotsScene &)> &body)
{
    RunAlbum<ShotsScene>(ctx, what, body);
}

DIFF_TEST(ShotsBin_Lifetime, 0x76194a)
{
    AlbumStands stands;
    RunShots(ctx, "constructed", [](ShotsScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Shots::kOriginalVTable},
                      {8, Shots::kOriginalGridVTable},
                      {0xc, Shots::kOriginalMsgTargetVTable},
                      {kFace, Shots::kOriginalFaceVTable},
                      {kHears, Shots::kOriginalMsgTarget2VTable}});
    });
    DestroyedByEither<ShotsScene, Shots>(ctx, 0x761a64, &cTSWinProcAlbumShotsBin_Destructor, kShotsDeletingDestructor,
                                         [](ShotsScene &s) {
                                             s.Prepare();
                                             s.d->mAlbum = s.a.album.As<cIAlbum>();
                                             s.a.DropHooks();
                                         });
}

DIFF_TEST(ShotsBin_QueryInterface, 0x761fb5)
{
    AlbumStands stands;
    AskInterfaces<ShotsScene>(ctx, kShotsQueryInterface, cITSWinProcAlbumShotsBin::kIid);
}

DIFF_TEST(ShotsBin_WindowComesAndGoes, 0x7626ee)
{
    AlbumStands stands;
    for (const int variant : {0, 1, 2}) {
        RunShots(ctx, "variant " + N(variant), [&](ShotsScene &s) {
            if (variant == 1) s.d->mLayout = 1;
            if (variant == 2) s.window.children.erase(0x1006);
            s.AskWindow(7); // without a window yet
            s.ComeUp(kShotsOnGenMessage5);
            s.Dump("came");
            s.AskWindow(7);
            s.CallVoid("Refill", kShotsRefill);
            s.Dump("filled");
            if (variant == 0) {
                Expect(s, Logged("messages.AddNotification(self+164,0xcded0e1a)"), "it hears of removed entries");
                Expect(s, Logged("cell1.image.SetImage(scaled)"), "the first entry is shown");
            }
            s.GoAway(kShotsOnGenMessage6);
            s.Dump("went");
        });
    }
}

DIFF_TEST(ShotsBin_Refill, 0x76265e)
{
    AlbumStands stands;
    for (int variant = 0; variant < 8; ++variant) {
        RunShots(ctx, "variant " + N(variant), [&](ShotsScene &s) {
            s.ComeUp(kShotsOnGenMessage5);
            if (variant == 1) s.CallVoid("SetAlbum", kShotsSetAlbum, s.a.otherAlbum.get());
            if (variant == 2) s.a.hasManager = false;
            if (variant == 3) s.a.hasCurrentAlbum = false;
            if (variant == 4) s.a.album.entries.clear();
            if (variant == 5) s.d->mSelected = 3;
            if (variant == 6) s.d->mLayout = 1;
            if (variant == 7) s.CallVoid("ReadEntries", kShotsReadEntries), s.Dump("read");
            s.CallVoid("Refill", kShotsRefill);
            s.Dump("filled");
            Log("count " + N(cc_test::CallSlot<uint32_t>(s.object, 25)) + " " +
                N(cc_test::CallSlot<uint32_t>(s.Face(kFace), 11)) + " selected " +
                N(cc_test::CallSlot<int32_t>(s.Face(kFace), 12)));
            s.CallVoid("UpdateMoveButtons", kShotsUpdateMoveButtons);
            s.a.album.entries.clear();
            s.CallVoid("Refill", kShotsRefill);
            s.Dump("emptied");
            if (variant == 0) {
                Expect(s, Logged("entries=entry0 entry1 entry2 entry3 entry4 entry5"), "it lists the album's");
                Expect(s, Logged("SetWindowEnabled(window,0x4c8006d8,0x1)"), "the first can move on");
            }
        });
    }
}

DIFF_TEST(ShotsBin_Cells, 0x7625af)
{
    AlbumStands stands;
    TryCells<ShotsScene>(ctx, kShotsCreateCell, kShotsPopulateCell, kShotsSetCellIndex, [](ShotsScene &s) {
        s.a.album.entries.resize(2);
        s.CallVoid("ReadEntries", kShotsReadEntries);
    }, [](cIGZWinProc *procedure) { return N(static_cast<cTSWinProcAlbumShotsThumbnail *>(procedure)->GetShotIndex()); });
}

DIFF_TEST(ShotsBin_Commands, 0x762a02)
{
    AlbumStands stands;
    for (const auto &[command, second, third] :
         {std::tuple{0x2debcbacu, 0u, 2u}, {0x2debcbacu, 1u, 5u}, {0x2debcbacu, 0u, 6u}, {0x12345u, 0u, 0u}, {kClick, 0x4c8006d8u, 0u},
          {kClick, 0x4c8006dbu, 0u}, {kClick, 0x1002u, 0u}, {kClick, 0u, 0u}}) {
        RunShots(ctx, "command " + Hex(command) + " " + Hex(second) + " " + Hex(third), [&](ShotsScene &s) {
            s.Prepare();
            s.d->mSelected = 1;
            s.SendCommand(kShotsOnCommand, command, second, third);
            WindowMessage message = Message(3, command, second);
            s.CallBool("OnGridCommand", kShotsOnGridCommand, s.window.get(), &message);
            s.Dump("commanded");
            if (command == 0x2debcbacu) Expect(s, Logged("messages.Post(0xcdecfa41)"), "it is said that one was picked");
        });
    }
}

DIFF_TEST(ShotsBin_Move, 0x761ed7)
{
    AlbumStands stands;
    for (int variant = 0; variant < 7; ++variant) {
        RunShots(ctx, "variant " + N(variant), [&](ShotsScene &s) {
            s.Prepare();
            s.d->mSelected = variant == 1 ? -1 : variant == 2 ? 4 : 1;
            if (variant == 3) s.a.hasManager = false;
            if (variant == 4) s.a.hasCurrentAlbum = false;
            if (variant == 5) s.d->mAlbum = s.a.otherAlbum.As<cIAlbum>();
            for (const int32_t by : {1, -1, -1}) {
                s.CallVoid("Move", kShotsMove, by);
                s.Dump("moved");
            }
            if (variant == 0) Expect(s, Logged("entries=entry1 entry0 entry2"), "the second entry is the first now");
        });
    }
}

DIFF_TEST(ShotsBin_SelectionAndPages, 0x762513)
{
    AlbumStands stands;
    RunShots(ctx, "select", [](ShotsScene &s) {
        s.CallVoid("Highlight, no window", kShotsHighlight, 1);
        s.CallVoid("Select, no cells", kShotsSelect, 2);
        s.CallVoid("SetPage, no window", kShotsSetPage, 3u);
        s.Dump("selected");
        s.d->mSelected = Shots::kNoSelection;
        cRZString out("as it was");
        s.CallVoid("GetSelectedThumbnail", kShotsGetSelectedThumbnail, static_cast<cIGZString *>(&out));
        Log(out.ToChar());
        s.Prepare();
        s.AskCounts(11);
        for (const int32_t index : {0, 3, 5}) {
            s.CallVoid("Select", kShotsSelect, index);
            s.Dump("selected");
            s.CallVoid("GetSelectedThumbnail", kShotsGetSelectedThumbnail, static_cast<cIGZString *>(&out));
            Log(out.ToChar());
            s.CallVoid("Highlight", kShotsHighlight, index - 1);
        }
        s.Counted([&out] { out.mString = std::string(); });
        const auto window = s.d->mWindow;
        s.d->mWindow = nullptr;
        s.CallVoid("Highlight, the window gone", kShotsHighlight, 3);
        s.d->mWindow = window;
        for (const uint32_t page : {1u, 0u, 9u}) {
            s.CallVoid("SetPage", kShotsSetPage, page);
            s.Dump("turned");
        }
        Expect(s, Logged("winMgr.SetFocus(window)"), "the bin takes the focus");
    });
    RunShots(ctx, "album id", [](ShotsScene &s) {
        void *const face = s.Face(kFace);
        cc_test::CallSlot<void>(face, 3, 0x12345678u);
        Log(Hex(cc_test::CallSlot<uint32_t>(face, 5)));
        s.CallVoid("SetAlbum", kShotsSetAlbum, s.a.otherAlbum.get());
        Log(Hex(cc_test::CallSlot<uint32_t>(face, 5)));
    });
}

// Messages for a bin that hears: with data, without, and one that is not a standard message.
template <class S> void Hear(difftest::Context &ctx, const Entry &doMessage, const std::function<void(S &)> &prepare)
{
    for (const uint32_t type : {0x2dee4658u, 0xcded0e1au, 0x0dee4650u, 0x2debcbacu, 0u}) {
        for (const int variant : {0, 1, 2}) {
            RunAlbum<S>(ctx, "message " + Hex(type) + " variant " + N(variant), [&](S &s) {
                prepare(s);
                s.d->mSelected = 1;
                const auto message = MakeMessage(type);
                if (variant == 0) message->SetData1(3);
                void *heard = static_cast<cIGZMessage2 *>(message.Get());
                if (variant == 2) {
                    Thing &other = s.template New<Thing>("another message");
                    other.Get(&cIGZMessage2::GetType, [type] { return type; });
                    heard = other.get();
                }
                s.CallBool("DoMessage", doMessage, heard);
                s.Dump("heard");
            });
        }
    }
}

DIFF_TEST(ShotsBin_DoMessage, 0x761d0b)
{
    AlbumStands stands;
    Hear<ShotsScene>(ctx, kShotsDoMessage, [](ShotsScene &s) { s.Prepare(); });
}

// ---- cTSWinProcAlbumBlogBin -----------------------------------------------------------------------------------------

const Entry kBlogConstructor{0x764c4f, 0, -1, &cTSWinProcAlbumBlogBin_Constructor};
const Entry kBlogDeletingDestructor{0x764e4b, 0, 5, Code(&BA::DeletingDestructor)};
const Entry kBlogQueryInterface{0x7653f1, 0, 0, Code(&BA::QueryInterface)};
const Entry kBlogOnGenMessage5{0x7659cb, 0, 6, Code(&BA::OnGenMessage5)};
const Entry kBlogOnGenMessage6{0x765ca9, 0, 7, Code(&BA::OnGenMessage6)};
const Entry kBlogOnCommand{0x765b97, 0, 13, Code(&BA::OnCommand)};
const Entry kBlogSetPage{0x765770, 0, 26, Code(&BA::SetPage)};
const Entry kBlogPopulateCell{0x7658e7, 0, 27, Code(&BA::PopulateCell)};
const Entry kBlogCreateCell{0x764e8c, 0, 28, Code(&BA::CreateCell)};
const Entry kBlogSetCellIndex{0x76587b, 0, 30, Code(&BA::SetCellIndex)};
const Entry kBlogRefill{0x765996, kFace, 3, Code(&BA::Refill)};
const Entry kBlogShow{0x765984, kFace, 4, Code(&BA::Show)};
const Entry kBlogHide{0x76525a, kFace, 5, Code(&BA::Hide)};
const Entry kBlogIsVisible{0x76526a, kFace, 6, Code(&BA::IsVisible)};
const Entry kBlogGetCount{0x76524f, kFace, 8, Code(&BA::GetCount)};
const Entry kBlogSelect{0x765840, kFace, 10, Code(&BA::Select)};
const Entry kBlogDoMessage{0x764f9a, kHears, 3, Code(&BA::DoMessage)};
const Entry kBlogReadEntries{0x76527c, 0, -1, Code(&BA::ReadEntries)};
const Entry kBlogHighlight{0x765366, 0, -1, Code(&BA::Highlight)};

struct BlogScene : BinScene<Blog> {
    BlogScene(difftest::Context &context, int whichSide, bool directRoute)
        : BinScene(context, whichSide, directRoute, kBlogConstructor, kBlogDeletingDestructor)
    {
        AddEntries(*this, a.album, 6);
        a.NewPicture(std::string(kAlbumDirectory) + "tthumbnail_00000011_00000000.jpg", 128, 96);
    }
    WindowThing &NewCell(WindowThing *parent) override
    {
        WindowThing &cell = World::NewCell(parent);
        a.FillBlogCell(cell);
        return cell;
    }
    std::string Fields() override
    {
        std::string text =
            GridText(d) + " binWindow=" + RefText(d->mBinWindow) + " selected=" + N(d->mSelected) + " entries=";
        for (const auto &entry : d->mEntries) text += RefText(entry) + " ";
        return text + a.StateText();
    }
    void Prepare()
    {
        ComeUp(kBlogOnGenMessage5);
        CallVoid("Refill", kBlogRefill);
    }
};

void RunBlog(difftest::Context &ctx, const std::string &what, const std::function<void(BlogScene &)> &body)
{
    RunAlbum<BlogScene>(ctx, what, body);
}

DIFF_TEST(BlogBin_Lifetime, 0x764c4f)
{
    AlbumStands stands;
    RunBlog(ctx, "constructed", [](BlogScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Blog::kOriginalVTable},
                      {8, Blog::kOriginalGridVTable},
                      {0xc, Blog::kOriginalMsgTargetVTable},
                      {kFace, Blog::kOriginalFaceVTable},
                      {kHears, Blog::kOriginalMsgTarget2VTable}});
    });
    DestroyedByEither<BlogScene, Blog>(ctx, 0x764d3d, &cTSWinProcAlbumBlogBin_Destructor, kBlogDeletingDestructor,
                                       [](BlogScene &s) {
                                           s.Prepare();
                                           s.a.DropHooks();
                                       });
}

DIFF_TEST(BlogBin_QueryInterface, 0x7653f1)
{
    AlbumStands stands;
    AskInterfaces<BlogScene>(ctx, kBlogQueryInterface, cITSWinProcAlbumBlogBin::kIid);
}

DIFF_TEST(BlogBin_WindowComesAndGoes, 0x7659cb)
{
    AlbumStands stands;
    for (const int variant : {0, 1}) {
        RunBlog(ctx, "variant " + N(variant), [&](BlogScene &s) {
            if (variant == 1) s.window.children.erase(0x1006);
            s.AskWindow(4); // without a window yet
            s.ComeUp(kBlogOnGenMessage5);
            s.Dump("came");
            s.AskWindow(4);
            s.CallVoid("Show", kBlogShow);
            s.CallVoid("Hide", kBlogHide);
            s.CallBool("IsVisible", kBlogIsVisible);
            s.CallVoid("Refill", kBlogRefill);
            s.Dump("filled");
            if (variant == 0) {
                Expect(s, Logged("messages.AddNotification(self+164,0xdee4650)"), "it hears when to show the selected entry");
                Expect(s, Logged(".edit.SetText(\"text of entry0\""), "the first entry is shown");
            }
            s.GoAway(kBlogOnGenMessage6);
            s.Dump("went");
        });
    }
}

DIFF_TEST(BlogBin_Refill, 0x765996)
{
    AlbumStands stands;
    for (int variant = 0; variant < 6; ++variant) {
        RunBlog(ctx, "variant " + N(variant), [&](BlogScene &s) {
            s.ComeUp(kBlogOnGenMessage5);
            if (variant == 1) s.a.hasManager = false;
            if (variant == 2) s.a.hasCurrentAlbum = false;
            if (variant == 3) s.a.album.entries.clear();
            if (variant == 4) s.d->mSelected = 3;
            if (variant == 5) s.CallVoid("ReadEntries", kBlogReadEntries), s.Dump("read");
            s.CallVoid("Refill", kBlogRefill);
            s.Dump("filled");
            Log("count " + N(cc_test::CallSlot<uint32_t>(s.object, 25)) + " " + N(s.Call<uint32_t>(kBlogGetCount)) +
                " selected " + N(cc_test::CallSlot<int32_t>(s.Face(kFace), 9)));
            s.a.album.entries.clear();
            s.CallVoid("Refill", kBlogRefill);
            s.Dump("emptied");
        });
    }
}

DIFF_TEST(BlogBin_Cells, 0x7658e7)
{
    AlbumStands stands;
    TryCells<BlogScene>(ctx, kBlogCreateCell, kBlogPopulateCell, kBlogSetCellIndex, [](BlogScene &s) {
        s.a.album.entries.resize(2);
        s.CallVoid("ReadEntries", kBlogReadEntries);
    }, [](cIGZWinProc *procedure) { return N(static_cast<cTSWinProcAlbumBlogBinThumbnail *>(procedure)->GetAlbumIndex()); });
}

DIFF_TEST(BlogBin_Commands, 0x765b97)
{
    AlbumStands stands;
    for (const auto &[command, second, third] : {std::tuple{0xedee4721u, 0u, 2u}, {0xedee4721u, 1u, 5u}, {0xedee4721u, 0u, 6u},
                                                 {0x12345u, 0u, 0u}, {kClick, 0x1002u, 0u}, {kClick, 0u, 0u}}) {
        RunBlog(ctx, "command " + Hex(command) + " " + Hex(second) + " " + Hex(third), [&](BlogScene &s) {
            s.Prepare();
            s.d->mSelected = 1;
            s.SendCommand(kBlogOnCommand, command, second, third);
            WindowMessage message = Message(3, command, second);
            Log("OnGridCommand " + N(cc_test::CallSlot<bool>(s.object, 39, s.window.get(), &message)));
            if (command == 0xedee4721u && third == 2) Expect(s, Logged("messages.Post(0x2dee4658,data1 0x2)"), "it is said");
        });
    }
}

DIFF_TEST(BlogBin_SelectionAndPages, 0x765840)
{
    AlbumStands stands;
    RunBlog(ctx, "select", [](BlogScene &s) {
        s.CallVoid("Highlight, no window", kBlogHighlight, 1);
        s.CallVoid("Select, no cells", kBlogSelect, 2);
        s.CallVoid("SetPage, no window", kBlogSetPage, 3u);
        s.Dump("selected");
        s.Prepare();
        s.AskCounts(8);
        for (const int32_t index : {0, 3, 5}) {
            s.CallVoid("Select", kBlogSelect, index);
            s.Dump("selected");
            s.CallVoid("Highlight", kBlogHighlight, index - 1);
        }
        const auto window = s.d->mBinWindow;
        s.d->mBinWindow = nullptr;
        s.CallVoid("Highlight, the window gone", kBlogHighlight, 3);
        s.d->mBinWindow = window;
        for (const uint32_t page : {1u, 0u, 9u}) {
            s.CallVoid("SetPage", kBlogSetPage, page);
            s.Dump("turned");
        }
        Expect(s, Logged("winMgr.SetFocus(window)"), "the bin takes the focus");
    });
}

DIFF_TEST(BlogBin_DoMessage, 0x764f9a)
{
    AlbumStands stands;
    Hear<BlogScene>(ctx, kBlogDoMessage, [](BlogScene &s) { s.Prepare(); });
}

// Ours alone: the original divides by the number of cells, or reads past the end of the list (see the narrowings).
DIFF_TEST(AlbumBins_WithoutCells, 0x763d12)
{
    AlbumStands stands;
    const auto finish = [&ctx](World &s, const char *what) {
        Expect(s, Logged("blocks 0/0"), what);
        gLog.clear();
        ++ctx.cases;
    };
    {
        SnapshotsScene s(ctx, 1, false);
        s.CallVoid("ShowIndex", kSnapshotsShowIndex, 5u);
        s.CallVoid("SelectByName", kSnapshotsSelectByName, "a name");
        s.d->mSelected = 2;
        cRZString out("as it was");
        s.CallBool("GetSelectedName", kSnapshotsGetSelectedName, static_cast<cIGZString *>(&out));
        Expect(s, Logged("GetSelectedName = false") && out.mString == "as it was" && s.d->mCurrentPage == 0, "nothing is there");
        s.Finish();
        finish(s, "the snapshots' bin leaks");
    }
    {
        ShotsScene s(ctx, 1, false);
        s.d->mSelected = 2;
        s.CallVoid("Move", kShotsMove, 1);
        Expect(s, s.d->mSelected == 3 && s.d->mCurrentPage == 0, "the entry moves all the same");
        s.Finish();
        finish(s, "the shots' bin leaks");
    }
}

} // namespace
} // namespace clothing_test
