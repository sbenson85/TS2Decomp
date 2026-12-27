// Differential tests for what the family catalog shows families with (docs/subsystems/ui-game.md, "The family catalog"):
//   - cTSWinProcFamilyThumbnail (0x30 bytes, vtables 0xddafd8, +8 0xddb040)
//   - cTSWinProcFamilyDescription (0xb0 bytes, vtables 0xddb07c, +8 0xddb0fc, +0x90 0xddb154)
//
// Each scenario runs on an object the original built, on ours through our table, and on ours through the image's table
// with the hook rows in it, in the world of tests/ui_winproc_family_catalog_fx.h.
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: 0x5d7802 asks the
//     picture's control for its window twice. All functions here.
//   - 0x5d6e70 leaves +0xc and +0x10 (the family and whether it is selected) unset (its stores start at +0x14, 0x5d6e9c),
//     ours clears them: compared from zeroed memory, and once SetFamily and SetSelected set them.
//   - 0x5d6e1c leaves +0x9c to +0xab (mSavedAvoidRect) unset (it stores up to +0x98, 0x5d6e5a), ours clears it: compared
//     once the story got the focus.
//   - 0x5d7622 asks the story for its window without a test when a key comes (kKeyDown, 0x5d7712): not run
//     without a story.
#include "ui_winproc_family_catalog_fx.h"
#include "vt_pairs.h"

#include "ui/cGZWinTextEdit.h"

using namespace catfx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcFamilyThumbnail+0", FamilyCell::kOriginalVTable, &FamilyCell::OwnVTable},
    {"cTSWinProcFamilyThumbnail+8", FamilyCell::kOriginalFaceVTable, &FamilyCell::OwnFaceVTable},
    {"cTSWinProcFamilyDescription+0", Description::kOriginalVTable, &Description::OwnVTable},
    {"cTSWinProcFamilyDescription+8", Description::kOriginalPopupVTable, &Description::OwnPopupVTable},
    {"cTSWinProcFamilyDescription+144", Description::kOriginalFaceVTable, &Description::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

// ---- the thumbnail ---------------------------------------------------------------------------------------------------

struct CellWorld : CatWorld {
    Win grid{"grid", 0x55}, cell{"cell", 7};
    Bitmap frame{"frame", FamilyCell::kFrame}, picture{"picture", FamilyCell::kPicture};
    Button button{"button", FamilyCell::kButton};
    Buffer shape{"shape", 5, 6};

    explicit CellWorld(difftest::Context &ctx) : CatWorld(ctx)
    {
        AddWindow(grid), AddWindow(cell);
        cell.parent = &grid;
        Place(cell, frame), Place(cell, picture), Place(cell, button);
        frame.image = &shape;
        picture.window.width = 61, picture.window.height = 47;
        watched.push_back(&shape);
        userData[&cell] = U(&grid);
        AddFamily(5, 1), AddFamily(-3, 1);
        gLog.clear();
    }
    void Drop(Obj &control) { std::erase(cell.children, &control); }
};
using CellVariants = std::vector<Variant<CellWorld>>;

void LogCell(FamilyCell *cell)
{
    Log(Names({cell->mWindow.Get(), cell->mThumbnails.Get(), cell->mPicture.Get(), cell->mFrame.Get(), cell->mMask.Get(),
               cell->mButton.Get(), cell->mFamilies.Get()}) +
        ", family " + N(static_cast<int32_t>(cell->mFamilyId)) + ", selected " + N(cell->mSelected));
}

const std::function<void(FamilyCell &, World &)> kFillCell = [](FamilyCell &cell, World &world) {
    Fill(world, cell.mWindow, "window"), Fill(world, cell.mThumbnails, "service"), Fill(world, cell.mPicture, "picture");
    Fill(world, cell.mFrame, "frame"), Fill(world, cell.mMask, "mask"), Fill(world, cell.mButton, "button");
    Fill(world, cell.mFamilies, "manager");
};

} // namespace

DIFF_TEST(TSWinProcFamilyThumbnail_Lifetime, 0x5d6e70) // and 0x5d7016, 0x5d71b2, 0x5d7ba4 (folded)
{
    CatStands stands;
    CheckInterfaces<FamilyCell>(ctx, "thumbnail", {cITSWinProcFamilyThumbnail::kIid});
    CheckDeleting<FamilyCell>(ctx, "thumbnail", kFillCell);
    CheckDeletingBody<FamilyCell>(ctx, 0x5d71b2, kFillCell);
    CheckLifetime<FamilyCell>(ctx, "thumbnail", kFillCell,
                              [](const FamilyCell &cell) {
                                  Log(Names({cell.mWindow.Get(), cell.mThumbnails.Get(), cell.mPicture.Get(),
                                             cell.mFrame.Get(), cell.mMask.Get(), cell.mButton.Get(), cell.mFamilies.Get()}));
                              });
}

DIFF_TEST(TSWinProcFamilyThumbnail_Show, 0x5d8665) // and 0x5d8ed0, 0x5d8015, 0x5d8145, 0x5d8d15
{
    CatStands stands;
    const CellVariants variants = {
        {"as it is", [](CellWorld &) {}},
        {"no button", [](CellWorld &w) { w.Drop(w.button); }},
        {"no frame", [](CellWorld &w) { w.Drop(w.frame); }},
        {"an empty frame", [](CellWorld &w) { w.frame.image = nullptr; }},
        {"no picture", [](CellWorld &w) { w.Drop(w.picture); }},
        {"no picture of the family", [](CellWorld &w) { w.fitted = false; }},
        {"no thumbnails", [](CellWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no UI services", [](CellWorld &w) { w.haveServices = false; }},
        {"no families", [](CellWorld &w) { w.familiesObj = nullptr; }},
        {"no globals", [](CellWorld &w) { w.cells.Set(0x10cc288, nullptr); }},
        {"nobody to tell", [](CellWorld &w) { w.userData.clear(); }},
    };
    for (const auto &variant : variants) {
        Compare<FamilyCell, CellWorld>(
            ctx, "thumbnail: " + variant.name, "attached 1", variant.tweak, [&](Subject<FamilyCell> &cell, CellWorld &world) {
                cell.CallFace<void>(8, 3, 5u); // no window yet
                cell.CallFace<void>(8, 4, Junk(true));
                LogCell(cell.get());
                Log("attached " + N(cell.Call<bool>(6, &world.cell, nullptr)));
                LogCell(cell.get());
                for (uint32_t id : {5u, 6u, 0xfffffffdu, 0u}) {
                    cell.CallFace<void>(8, 3, id);
                    for (bool selected : {true, false}) {
                        cell.CallFace<void>(8, 4, Junk(selected));
                        Log("family " + X(cell.CallFace<uint32_t>(8, 5)) + ", selected " + N(cell.CallFace<bool>(8, 6)) +
                            ", in " + NameOf(cell.CallFace<uint32_t>(8, 7)));
                    }
                    for (WindowMessage click : {Clicked(FamilyCell::kButtonClicked, FamilyCell::kButton, 9),
                                                Clicked(FamilyCell::kButtonClicked, FamilyCell::kPicture),
                                                Clicked(0x287259f7, FamilyCell::kButton)}) {
                        Log("clicked " + N(cell.Call<bool>(13, &world.cell, &click)));
                    }
                }
                gLogReleases = true;
                Log("detached " + N(cell.Call<bool>(7, &world.cell, nullptr)));
                gLogReleases = false;
                LogCell(cell.get());
                WindowMessage click = Clicked(FamilyCell::kButtonClicked, FamilyCell::kButton);
                Log("clicked " + N(cell.Call<bool>(13, &world.cell, &click)));
            });
    }
    Compare<FamilyCell, CellWorld>(ctx, "thumbnail: no window", "attached 0", [](CellWorld &) {},
                                   [](Subject<FamilyCell> &cell, CellWorld &) {
                                       Log("attached " + N(cell.Call<bool>(6, static_cast<void *>(nullptr), nullptr)));
                                       LogCell(cell.get());
                                   });
}

// ---- the description -------------------------------------------------------------------------------------------------

namespace {

constexpr uint32_t kPopupFace = 8, kFace = 0x90;

struct PopupWorld : CatWorld {
    Win popup{"popup", 0x66};
    TextControl name{"name", Description::kName}, funds{"funds", Description::kFunds},
        related{"related", Description::kRelatedCount};
    Bitmap picture{"picture", Description::kPicture};
    TextEdit story{"story", Description::kStory};
    CatFamily *family;

    explicit PopupWorld(difftest::Context &ctx) : CatWorld(ctx)
    {
        AddWindow(popup);
        Place(popup, name), Place(popup, funds), Place(popup, related), Place(popup, picture), Place(popup, story);
        picture.window.width = 81, picture.window.height = 57;
        const int32_t area[] = {200, 300, 410, 520};
        std::memcpy(story.window.screen, area, sizeof area);
        family = &AddFamily(5, 1);
        watched.push_back(&main);
        gLog.clear();
    }
    void Drop(Obj &control) { std::erase(popup.children, &control); }
};

bool __fastcall StandPopupAttached(cTSWinProcPopup *, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    Log("popup attached to " + NameOf(U(window)) + " by " + X(message->id));
    return message->id == 1;
}

const std::function<void(Description &, World &)> kFillDescription = [](Description &description, World &world) {
    Fill(world, description.mFamily, "family"), Fill(world, description.mStory, "story");
};

std::string AreaText(const cTSWinProcPopup::Rect &r) { return N(r.left) + "," + N(r.top) + "," + N(r.right) + "," + N(r.bottom); }
void LogDescription(Description *description)
{
    Log(Names({description->mFamily.Get(), description->mStory.Get()}) + ", avoids " + AreaText(description->mAvoidRect) +
        ", kept " + AreaText(description->mSavedAvoidRect) + ", " + N(description->mUseAvoidRect));
}

} // namespace

DIFF_TEST(TSWinProcFamilyDescription_Lifetime, 0x5d6e1c) // and 0x5d6fb0, 0x5d7190, 0x5d7b51, 0x5d77b6
{
    CatStands stands;
    CheckInterfaces<Description>(ctx, "description", {cITSWinProcFamilyDescription::kIid, 0x4c4bb9a2u});
    CheckDeleting<Description>(ctx, "description", kFillDescription);
    CheckDeletingBody<Description>(ctx, 0x5d7190, kFillDescription);
    CheckLifetime<Description>(ctx, "description", kFillDescription, [](const Description &description) {
        Log(Names({description.mFamily.Get(), description.mStory.Get()}));
    });
    Compare<Description, PopupWorld>(
        ctx, "description: getters", "script 0x49001010", [](PopupWorld &) {},
        [](Subject<Description> &description, PopupWorld &world) {
            void *out = nullptr;
            for (uint32_t iid : {cITSWinProcFamilyDescription::kIid, 0x999u}) {
                const bool known = description.Call<bool>(0, iid, &out);
                Log("interface " + N(known) + (known ? " at " + N(static_cast<int32_t>(U(out) - U(description.get()))) : ""));
            }
            Log("script " + X(description.Call<uint32_t>(25)));
            Log("popup at " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kFace, 3) - U(description.get()))));
            for (uint32_t family : {U(world.family), 0u, U(world.family)}) {
                description.CallFace<void>(kFace, 4, family);
                LogDescription(description.get());
            }
            for (int i = 0; i < 2; ++i)
                Log("references " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kFace, 1))));
            Log("references " + N(static_cast<int32_t>(description.CallFace<uint32_t>(kPopupFace, 2))));
        });
}

DIFF_TEST(TSWinProcFamilyDescription_Show, 0x5d7802) // and 0x5d77de
{
    CatStands stands;
    const std::vector<Variant<PopupWorld>> variants = {
        {"as it is", [](PopupWorld &) {}},
        {"no name", [](PopupWorld &w) { w.Drop(w.name); }},
        {"no funds", [](PopupWorld &w) { w.Drop(w.funds); }},
        {"no related", [](PopupWorld &w) { w.Drop(w.related); }},
        {"no picture", [](PopupWorld &w) { w.Drop(w.picture); }},
        {"no story", [](PopupWorld &w) { w.Drop(w.story); }},
        {"no picture of the family", [](PopupWorld &w) { w.fitted = false; }},
        {"no thumbnails", [](PopupWorld &w) { w.thumbnailsObj = nullptr; }},
        {"no UI services", [](PopupWorld &w) { w.haveServices = false; }},
    };
    for (const auto &variant : variants) {
        Compare<Description, PopupWorld>(ctx, "show: " + variant.name, "winMgr.SetFocus(popup)", variant.tweak,
                                         [](Subject<Description> &description, PopupWorld &world) {
                                             description->mAvoidRect = {210, 290, 390, 600};
                                             description.Call<void>(26); // neither window nor family
                                             description->mWindow.mObject = &world.popup;
                                             ++world.popup.refs;
                                             description.Call<void>(26);
                                             description.CallFace<void>(kFace, 4, U(world.family));
                                             for (int again = 0; again < 2; ++again) {
                                                 description.Call<void>(26);
                                                 LogDescription(description.get());
                                             }
                                             description.Call<void>(27);
                                             LogDescription(description.get());
                                         });
    }
}

DIFF_TEST(TSWinProcFamilyDescription_Messages, 0x5d7622) // and 0x5d8650, 0x5d8cf7 (folded)
{
    CatStands stands;
    shape::StandIn attached{0x7496dc,
                            shape::VirtualMemberCode(&cTSWinProcPopup::OnGenMessage5,
                                                     static_cast<void *const *>(const_cast<void *>(cTSWinProcPopup::OwnVTable()))),
                            &StandPopupAttached};
    const auto send = [](Subject<Description> &description, PopupWorld &world, uint32_t id, uint32_t param1 = 0) {
        WindowMessage message = Message(id, param1);
        Log("message " + X(id) + ": " + N(description.Call<bool>(3, &world.popup, &message)));
        LogDescription(description.get());
    };
    for (int kind = 0; kind < 4; ++kind) { // with and without a story and a family
        Compare<Description, PopupWorld>(
            ctx, "messages " + N(kind), "message", [](PopupWorld &) {},
            [&](Subject<Description> &description, PopupWorld &world) {
                description->mWindow.mObject = &world.popup;
                ++world.popup.refs;
                description->mAvoidRect = {1, 2, 3, 4};
                if (kind & 1) description->mStory = world.story.As<cIGZWinTextEdit>();
                if (kind & 2) description->mFamily = world.family->As<cITSFamily>();
                for (const char *text : {"a new story", ""}) {
                    {
                        difftest::NotCounted quiet;
                        world.story.text = text;
                    }
                    send(description, world, cGZWinTextEdit::kNotifyTextChanged);
                }
                send(description, world, cGZWinTextEdit::kNotifyFocusGained);
                send(description, world, cGZWinTextEdit::kNotifyFocusLost);
                if (kind & 1) {
                    for (Obj *focus : {static_cast<Obj *>(&world.story.window), static_cast<Obj *>(&world.popup),
                                       static_cast<Obj *>(nullptr)}) {
                        world.focus = focus;
                        send(description, world, WindowMessage::kKeyDown, 0x41);
                    }
                }
                send(description, world, cTSWinProcPopup::kMsgHidePopup);
                send(description, world, 0x777);
                send(description, world, cGZWinTextEdit::kNotifyKey);
                for (uint32_t command : {uint32_t{Description::kButtonClicked}, 0x287259f7u, 0x1bu})
                    send(description, world, WindowMessage::kCommand, command);
                for (uint32_t id : {1u, 2u}) {
                    WindowMessage message = Message(id);
                    Log("attached " + N(description.Call<bool>(6, &world.popup, &message)));
                }
                Log("clicked " + N(description.Call<bool>(30, &world.popup, static_cast<void *>(nullptr))));
            });
    }
}
