// Differential tests for the neighbourhood chooser's cell and what its dialogs share (docs/subsystems/ui-game.md,
// "Neighbourhood chooser"):
//   - cTSWinProcNeighborhoodThumbnail (0x64 bytes, vtables 0xdf949c, +8 0xdf9504)
//   - nhood_ui::GetStringProperty (0x744d24), nhood_ui::GetChildCaption (0x935140) and
//     nhood_ui::RandomSint32RangeNearMiddle (0x1b8ceb, and 0x1b8ce6, which jumps to it)
//
// Each scenario runs on an object the original built and on ours, in the world of tests/ui_winproc_neighborhood_fx.h.
//
// Narrowings: where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x767185 asks the
//     player for its window before each use (0x7674fa to 0x767540), ours once.
//   - 0x7665c3 leaves mNewImageId and mIndex unset (0x766613 stores +0x38, the last before the
//     tooltip's constructor, and nothing +0x3c or +0x60), ours
//     clears them: compared once something set them.
//   - 0x767185 asks the folder's source for its segment without a test at 0x767677, so a null one is not run there: when
//     there is no folder, or no source class, the movie must play.
#include "ui_winproc_neighborhood_fx.h"
#include "ui/cGZWinTextEdit.h"
#include "vt_pairs.h"

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

using namespace hoodfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodThumbnail+0", Thumbnail::kOriginalVTable, &Thumbnail::OwnVTable},
    {"cTSWinProcNeighborhoodThumbnail+8", Thumbnail::kOriginalFaceVTable, &Thumbnail::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// A cell's window with its controls.
struct CellWorld : HoodWorld {
    Win parent{"grid", 0x55}, cell{"cell", 0x56};
    CellButton button{"button", Thumbnail::kButton};
    Bitmap picture{"picture", Thumbnail::kPicture}, frame{"frame", Thumbnail::kFrame};
    TextEdit nameEdit{"name", Thumbnail::kName};
    Obj *otherEdit = nullptr;

    explicit CellWorld(difftest::Context &ctx) : HoodWorld(ctx)
    {
        Add(parent), Add(cell);
        cell.parent = &parent;
        Place(cell, button), Place(cell, picture), Place(cell, frame), Place(cell, nameEdit);
        picture.window.width = 120, picture.window.height = 90, picture.window.left = 7, picture.window.top = 8;
        nameEdit.text = "edited";
        AddHood(3, 1, "N003");
        AddHood(Thumbnail::kNewNeighborhood, 1, "zzzz");
        Text_(nhood_ui::kStringGroup, 0x86, 0x3f, "go there");
        gLog.clear();
    }
    cITSNeighborhoodInfo *Info(size_t index) { return hoods[index]->As<cITSNeighborhoodInfo>(); }
};
using CellVariants = std::vector<Variant<CellWorld>>;

void CompareCell(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(CellWorld &)> &tweak,
                 const std::function<void(Subject<Thumbnail> &, CellWorld &)> &scenario)
{
    CompareSides<Thumbnail, CellWorld>(ctx, what, expected, tweak, scenario);
}
void AsItIs(CellWorld &) {}

void LogCell(Thumbnail *cell)
{
    Log(Names({cell->mWindow.Get(), cell->mName.Get(), cell->mButton.Get(), cell->mPicture.Get(), cell->mFrame.Get(),
               cell->mDefaultPicture.Get(), cell->mPlayer.Get()}) +
        ", " + HoodName(U(cell->mInfo.Get())) + ", movie " + X(cell->mMovieKey.type) + "/" + X(cell->mMovieKey.group) + "/" +
        X(cell->mMovieKey.instance) + "/" + X(cell->mMovieKey.resource));
}
bool Attach(Subject<Thumbnail> &cell, CellWorld &world)
{
    const bool attached = cell.Call<bool>(6, &world.cell, nullptr);
    Log("attached " + N(attached));
    return attached;
}
void Detach(Subject<Thumbnail> &cell, CellWorld &world)
{
    Log("detached " + N(cell.Call<bool>(7, &world.cell, nullptr)));
    LogCell(cell.get());
}
void Remove(CellWorld &world, Obj &control) { std::erase(world.cell.children, &control); }

} // namespace

DIFF_TEST(TSWinProcNeighborhoodThumbnail_Lifetime, 0x7665c3) // and 0x7667c9, 0x766956, 0x768280
{
    HoodStands stands;
    const std::function<void(Thumbnail &, World &)> fill = [](Thumbnail &cell, World &world) {
        Fill(world, cell.mWindow, "window"), Fill(world, cell.mInfo, "info"), Fill(world, cell.mName, "name");
        Fill(world, cell.mButton, "button"), Fill(world, cell.mPicture, "picture"), Fill(world, cell.mFrame, "frame");
        Fill(world, cell.mDefaultPicture, "default"), Fill(world, cell.mPlayer, "player");
        cell.mNewTooltip.mString = "a tooltip that is longer than the string's own room for text";
    };
    CheckInterfaces<Thumbnail>(ctx, "Thumbnail", {cITSWinProcNeighborhoodThumbnail::kIID});
    CheckDeleting<Thumbnail>(ctx, "Thumbnail", fill);
    CheckLifetime<Thumbnail>(ctx, "Thumbnail", fill, [](const Thumbnail &cell) {
        LogCell(const_cast<Thumbnail *>(&cell));
        Log("tooltip '" + cell.mNewTooltip.mString + "'");
    });
}

DIFF_TEST(TSWinProcNeighborhoodThumbnail_AttachAndDetach, 0x76966c) // and 0x769c6c
{
    HoodStands stands;
    const CellVariants variants = {
        {"as it is", AsItIs},
        {"no button", [](CellWorld &w) { Remove(w, w.button); }},
        {"no picture", [](CellWorld &w) { Remove(w, w.picture); }},
        {"no frame", [](CellWorld &w) { Remove(w, w.frame); }},
        {"no name", [](CellWorld &w) { Remove(w, w.nameEdit); }},
        {"no default picture", [](CellWorld &w) { w.missingImages = {nhood_ui::kDefaultPicture}; }},
    };
    for (const auto &variant : variants) {
        for (bool hasDefault : {false, true}) {
            if (hasDefault && variant.name == "no picture") continue; // its window is asked unchecked
            CompareCell(ctx, "attach: " + variant.name + N(hasDefault), "cell.SetFlag", variant.tweak,
                        [&](Subject<Thumbnail> &cell, CellWorld &world) {
                            if (hasDefault) Fill(world, cell->mDefaultPicture, "old default");
                            Attach(cell, world);
                            LogCell(cell.get());
                            Detach(cell, world);
                        });
        }
    }
    CompareCell(ctx, "attach: no window", "attached 0", AsItIs, [&](Subject<Thumbnail> &cell, CellWorld &) {
        Log("attached " + N(cell.Call<bool>(6, nullptr, nullptr)));
        LogCell(cell.get());
    });
    CompareCell(ctx, "detach: with a movie", "DestroyWindow(player.win)", AsItIs,
                [&](Subject<Thumbnail> &cell, CellWorld &world) {
                    Attach(cell, world);
                    cell->mPlayer = world.player.As<cITSWinReiaPlayer>();
                    cell->mInfo = world.Info(0);
                    Detach(cell, world);
                });
}

DIFF_TEST(TSWinProcNeighborhoodThumbnail_Refresh, 0x76839d) // and 0x768738, 0x768999, 0x767185
{
    HoodStands stands;
    CellVariants variants = {
        {"as it is", AsItIs},
        {"no button", [](CellWorld &w) { Remove(w, w.button); }},
        {"no frame", [](CellWorld &w) { Remove(w, w.frame); }},
        {"no name", [](CellWorld &w) { Remove(w, w.nameEdit); }},
        {"no picture of it", [](CellWorld &w) { w.pictureMode = 0; }},
        {"no thumbnails", [](CellWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no UI services", [](CellWorld &w) { w.haveServices = false; }},
        {"no package", [](CellWorld &w) { w.havePackage = false; }},
        {"the persist system not asked for yet", [](CellWorld &w) { w.cells.Set(0x10faf6c, nullptr); }},
        {"no segment", [](CellWorld &w) { w.segmentAdded = false; }},
        {"no extensions", [](CellWorld &w) { w.extensionsObj = nullptr; }},
        {"no files", [](CellWorld &w) { w.filesInit = false; }},
        {"no path", [](CellWorld &w) { w.filesPath = false; }},
        {"no new picture", [](CellWorld &w) { w.missingImages = {0x4321}; }},
    };
    for (const auto &variant : variants) {
        for (int movie = 0; movie < 4; ++movie) { // none, one that plays, one that does not, no player
            for (bool hasDefault : {false, true}) {
                const auto tweak = [&](CellWorld &w) {
                    variant.tweak(w);
                    w.haveMovie = movie != 0;
                    w.moviePlays = movie == 1;
                    w.havePlayer = movie != 3;
                };
                CompareCell(ctx, "refresh: " + variant.name + ", movie " + N(movie) + N(hasDefault), "picture.win.Hide", tweak,
                            [&](Subject<Thumbnail> &cell, CellWorld &world) {
                                Attach(cell, world);
                                if (hasDefault) Fill(world, cell->mDefaultPicture, "the default");
                                const cRZString tooltip("make one");
                                cell.CallFace<void>(8, 3, 0x4321u, static_cast<const cIGZString *>(&tooltip));
                                Log("new: " + X(cell->mNewImageId) + " " + cell->mNewTooltip.mString);
                                for (int info : {0, 0, 1, 0, -1}) {
                                    cell.CallFace<void>(8, 4, info < 0 ? nullptr : world.Info(info));
                                    Log("info " + HoodName(U(cell.CallFace<void *>(8, 5))));
                                    LogCell(cell.get());
                                }
                                Detach(cell, world);
                            });
            }
        }
    }
    // No folder or no class for its files: the player is asked for a null key.
    for (const auto &variant : CellVariants{{"no folder", [](CellWorld &w) { w.haveFolder = false; }},
                                            {"no files class", [](CellWorld &w) { w.haveFilesClass = false; }}}) {
        CompareCell(ctx, "refresh: " + variant.name, "player.Play(0x0,0x0,0x0,0x0)", variant.tweak,
                    [&](Subject<Thumbnail> &cell, CellWorld &world) {
                        Attach(cell, world);
                        cell.CallFace<void>(8, 4, world.Info(0));
                        LogCell(cell.get());
                        cell.CallFace<void>(8, 8);
                        Detach(cell, world);
                    });
    }
    CompareCell(ctx, "refresh: no picture control", "name.SetText", [](CellWorld &w) { Remove(w, w.picture); },
                [&](Subject<Thumbnail> &cell, CellWorld &world) {
                    Attach(cell, world);
                    cell.CallFace<void>(8, 4, world.Info(0));
                    Log("movie " + N(Member(ctx, cell, 0x767185, &Thumbnail::PlayMovie)));
                    Detach(cell, world);
                });
    CompareCell(ctx, "no window", "info hood3", AsItIs, [&](Subject<Thumbnail> &cell, CellWorld &world) {
        cell.CallFace<void>(8, 8);
        Log("movie " + N(Member(ctx, cell, 0x767185, &Thumbnail::PlayMovie)));
        cell.CallFace<void>(8, 4, world.Info(0));
        Log("info " + HoodName(U(cell.CallFace<void *>(8, 5))) + " window " + NameOf(U(cell.CallFace<void *>(8, 10))));
        cell.CallFace<void>(8, 8);
        world.haveMovie = true;
        Log("movie " + N(Member(ctx, cell, 0x767185, &Thumbnail::PlayMovie))); // plays without any control
        LogCell(cell.get());
        cell->mInfo = world.Info(1);
        Log("movie " + N(Member(ctx, cell, 0x767185, &Thumbnail::PlayMovie)));
        LogCell(cell.get());
    });
}

DIFF_TEST(TSWinProcNeighborhoodThumbnail_Select, 0x768770) // and 0x769ab7, 0x769d36
{
    HoodStands stands;
    const CellVariants variants = {
        {"as it is", AsItIs},
        {"no button", [](CellWorld &w) { Remove(w, w.button); }},
        {"no name", [](CellWorld &w) { Remove(w, w.nameEdit); }},
        {"no window manager", [](CellWorld &w) { w.winMgrService = nullptr; }},
    };
    for (const auto &variant : variants) {
        CompareCell(ctx, "select: " + variant.name, "post to grid", variant.tweak,
                    [&](Subject<Thumbnail> &cell, CellWorld &world) {
                        cell.CallFace<void>(8, 7, Junk(true)); // no window, no controls
                        Attach(cell, world);
                        cell.CallFace<void>(8, 7, Junk(true));
                        cell.CallFace<void>(8, 7, Junk(false));
                        cell.CallFace<void>(8, 6, 41u);
                        Log("index " + N(static_cast<int32_t>(cell.CallFace<uint32_t>(8, 9))) + " window " +
                            NameOf(U(cell.CallFace<void *>(8, 10))));
                        for (uint32_t command : {Thumbnail::kCommandButtonClick, 0x1949781au})
                            for (uint32_t id : {uint32_t{Thumbnail::kButton}, uint32_t{Thumbnail::kPicture}}) {
                                WindowMessage message = Message(WindowMessage::kCommand, command, id);
                                Log("command " + N(cell.Call<bool>(13, &world.cell, &message)));
                            }
                    });
    }
    CompareCell(ctx, "tick", "player.Play(0x1,0x2,0x3,0x4)", AsItIs, [&](Subject<Thumbnail> &cell, CellWorld &world) {
        Log("tick " + N(cell.Call<bool>(24, &world.cell)));
        cell->mPlayer = world.player.As<cITSWinReiaPlayer>();
        const uint32_t key[4] = {1, 2, 3, 4};
        std::memcpy(&cell->mMovieKey, key, sizeof key);
        Log("tick " + N(cell.Call<bool>(24, &world.cell)));
        world.playing = false;
        Log("tick " + N(cell.Call<bool>(24, &world.cell)));
    });
}

DIFF_TEST(TSWinProcNeighborhoodThumbnail_Rename, 0x766f9e)
{
    HoodStands stands;
    const CellVariants variants = {
        {"another name", AsItIs},
        {"no name", [](CellWorld &w) { w.nameEdit.text.clear(); }},
        {"the same name", [](CellWorld &w) { w.nameEdit.text = "title of 3"; }},
        {"another case", [](CellWorld &w) { w.nameEdit.text = "Title of 3"; }},
        {"no globals", [](CellWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"no manager", [](CellWorld &w) { w.managerObj = nullptr; }},
        {"another control", [](CellWorld &w) { w.otherEdit = &w.button; }},
        {"no control", [](CellWorld &w) { Remove(w, w.nameEdit); }},
    };
    for (const auto &variant : variants) {
        CompareCell(ctx, "rename: " + variant.name, "handled", variant.tweak,
                    [&](Subject<Thumbnail> &cell, CellWorld &world) {
                        Attach(cell, world);
                        cell->mInfo = world.Info(0);
                        WindowMessage message = Message(cGZWinTextEdit::kNotifyFocusLost, 1, 2);
                        message.object = world.otherEdit ? static_cast<void *>(world.otherEdit) : &world.nameEdit;
                        Log("handled " + N(cell.Call<bool>(3, &world.cell, &message)));
                    });
    }
    CompareCell(ctx, "keys", "winMgr.SetFocus(cell)", AsItIs, [&](Subject<Thumbnail> &cell, CellWorld &world) {
        Attach(cell, world);
        for (uint32_t key : {0xdu, 0x1bu}) {
            WindowMessage message = Message(cGZWinTextEdit::kNotifyKey, 0x99, key);
            Log("handled " + N(cell.Call<bool>(3, &world.cell, &message)));
        }
        WindowMessage command = Message(WindowMessage::kCommand, Thumbnail::kCommandButtonClick, Thumbnail::kButton);
        Log("handled " + N(cell.Call<bool>(3, &world.cell, &command))); // the base class passes it on
        WindowMessage other = Message(0x9999);
        Log("handled " + N(cell.Call<bool>(3, &world.cell, &other)));
    });
}

DIFF_TEST(NeighborhoodDialogParts_RandomSint32RangeNearMiddle, 0x1b8ceb) // and 0x1b8ce6
{
    const int32_t ranges[][2] = {{0, 0}, {0, 1}, {0, 2}, {0, 12}, {0, 100}, {-5, 5}, {7, 3}, {INT32_MIN, INT32_MAX}, {-1, 0}};
    for (uint32_t entry : {0x1b8ceb, 0x1b8ce6}) {
        for (uint32_t seed : {0u, 1u, 0x1234567u, 0x80000000u, 0xfffffffeu}) {
            cRZRandom original, ours;
            original.Construct(seed), ours.Construct(seed);
            for (int times = 0; times < 50; ++times) {
                for (const auto &range : ranges) {
                    const int32_t a =
                        ctx.Original<int32_t(__thiscall *)(void *, int32_t, int32_t)>(entry)(&original, range[0], range[1]);
                    const int32_t b = nhood_ui::RandomSint32RangeNearMiddle(ours, range[0], range[1]);
                    Expect(ctx, static_cast<uint32_t>(a), static_cast<uint32_t>(b), "draw");
                    Expect(ctx, original.mIntegerSeed, ours.mIntegerSeed, "seed");
                }
            }
        }
    }
}
