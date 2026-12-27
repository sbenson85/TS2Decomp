// Differential tests for cTSWinProcGiveGift (src/ui/cTSWinProcGiveGift.h), in the world of
// tests/ui_winproc_give_gift_fx.h, with its real grids and cells (tests/ui_winproc_give_gift_catalog.cpp tests those).
//
// Where a test asks less than "the same calls in the same order" (each also in the status row's notes):
//   - Getters without an effect are not compared, neither how often nor in which order they are asked: all functions. Their
//     answers show in what the code does.
//   - 0x700286 (a click) without the grids: the window that sends it has them, and 0x7002ae follows their null on every click.
//   - 0x6ff0e4 (the gifts are given) with a null entry in the giver's inventory: nothing adds one, and 0x6ff24e follows it.
// testselect: src/ui/StandaloneDialogParts.size.cpp, src/ui/StandaloneDialogParts.h, src/ui/InventoryItemParts.size.cpp
#include "ui_winproc_give_gift_fx.h"

using namespace alonefx;
using namespace giftfx;
using vacdlg::Fill;
using vacdlg::Variant;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGiveGift+0", GiveGift::kOriginalVTable, &GiveGift::OwnVTable},
    {"cTSWinProcGiveGift+8", GiveGift::kOriginalFaceVTable, &GiveGift::OwnFaceVTable},
    {"cTSWinProcGiveGift+12", GiveGift::kOriginalObjectDialogVTable, &GiveGift::OwnObjectDialogVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

struct DialogOfGifts : GiftWorld {
    Win host{"host", 2}, dialog{"dialog", 1}, inner{"inner", 5}, inventoryGrid{"inventoryGrid", GiveGift::kInventoryGrid},
        giftsGrid{"giftsGrid", GiveGift::kGiftsGrid};
    Button accept{"accept", GiveGift::kAcceptButton}, cancel{"cancel", GiveGift::kCancelButton},
        add{"add", GiveGift::kAddButton}, remove{"remove", GiveGift::kRemoveButton};
    PortraitFrame portrait;
    bool havePortrait = true;

    explicit DialogOfGifts(difftest::Context &ctx) : GiftWorld(ctx)
    {
        difftest::NotCounted quiet;
        scripts[GiveGift::kScript] = &dialog;
        items.list.erase(std::remove_if(items.list.begin(), items.list.end(), [](const auto &token) { return !token; }),
                         items.list.end());
        dialog.parent = &host;
        dialog.children = {&inner, &inventoryGrid, &giftsGrid, &portrait.frame};
        inner.children = {&accept, &cancel, &add, &remove}; // the buttons are found at any depth
        for (Win *window : {&host, &dialog, &inner, &inventoryGrid, &giftsGrid, &portrait.frame}) {
            AddWindow(*window);
            watched.push_back(&window->gen);
        }
        for (Button *button : {&accept, &cancel, &add, &remove}) AddControl(*button);
        AddControl(portrait.mask);
        AddControl(portrait.picture);
        watched.push_back(&portrait.maskImage);
        thumbnails.On<16, 7>([this](const uint32_t *a) {
            const std::string whose = "portrait of " + N(static_cast<int32_t>(a[0]));
            Log(whose + "(" + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff) + ")");
            return Picture(havePortrait, whose, a[1], a[2], a[3], a[4]);
        });
        KeepQuiet(thumbnails, 16);
        services[{0x0bd09b0b, 0xebd09b07}] = &uiServices; // the portrait is asked of the service, not of the cached one
    }
};

void LogGrid(const char *name, cITSWinProcGiveGiftCatalog *grid)
{
    if (!grid) return Log(std::string(name) + ": none");
    auto *const own = static_cast<Catalog *>(grid);
    std::string line = std::string(name) + ": open " + N(own->mOpen) + " for " + N(own->mPersonId) + ", selected " +
                       N(own->mSelected) + ", items";
    for (const auto &object : own->mObjects) line += " " + NameOf(U(object.Get()));
    Log(line);
}
void LogState(Subject<GiveGift> &gift)
{
    Log(StateOf(gift) + ", target " + NameOf(U(gift->mTarget)) + ", stack object " + NameOf(U(gift->mStackObject)) +
        ", giver " + NameOf(U(gift->mGiver)) + ", receiver " + NameOf(U(gift->mReceiver)));
    LogGrid("inventory", gift->mInventory.Get());
    LogGrid("gifts", gift->mGifts.Get());
}
void Bind(Subject<GiveGift> &gift, World &world)
{
    gift.CallFace<void>(kObjectFace, 5, &world.target);
    gift->mState = 0x33;
    gift.CallFace<void>(kObjectFace, 6, &world.frame, nullptr);
    LogState(gift);
}
// Bound to the two Sims, in its window and with its grids filled.
void Open(Subject<GiveGift> &gift, DialogOfGifts &world)
{
    Bind(gift, world);
    Attach(gift, &world.dialog);
    Log("before " + N(gift.Call<bool>(28)));
    LogState(gift);
}
void Give(Subject<GiveGift> &gift, DialogOfGifts &world, int32_t item)
{
    gift->mInventory->SelectItem(item);
    Click(gift, world.dialog, GiveGift::kAddButton);
    LogState(gift);
}

template <class Scenario>
void CompareGift(difftest::Context &ctx, const std::string &what, const std::string &expected,
                 const std::function<void(DialogOfGifts &)> &tweak, Scenario scenario)
{
    CompareBoth<GiveGift, DialogOfGifts>(ctx, what, expected, tweak, scenario);
}

} // namespace

DIFF_TEST(TSWinProcGiveGift_Lifetime, 0x6fe89a) // and 0x6fdd62, 0x6fded3, 0x6fe06b, 0x6ff408
{
    BusinessStands stands;
    CheckNew(ctx, "GiveGift", 0x6fe89a, &GiveGift::Create, 8, true,
             {cITSObjectDialog::kIID, cITSWinProcGiveGift::kIID, cIGZWinProc::kIid, 1u, 0x999u});
    CheckDeleting<GiveGift>(ctx, "GiveGift");
    CheckLifetime<GiveGift>(
        ctx, "GiveGift",
        [](GiveGift &gift, BusinessWorld &world) {
            Fill(world, gift.mWindow, "window");
            Fill(world, gift.mAcceptBtn, "accept");
            Fill(world, gift.mCancelBtn, "cancel");
            Fill(world, gift.mAddBtn, "add");
            Fill(world, gift.mRemoveBtn, "remove");
            Fill(world, gift.mInventory, "inventory");
            Fill(world, gift.mGifts, "gifts");
        },
        [](const GiveGift &gift) {
            Log("script " + X(gift.mScriptInstance) + ", showing " + N(gift.mShowing) + ", state " +
                N(static_cast<int32_t>(gift.mState)) + ", target " + X(U(gift.mTarget)) + ", stack object " +
                X(U(gift.mStackObject)));
        });
}

DIFF_TEST(TSWinProcGiveGift_Bind, 0x6ff986) // and 0x6ff584
{
    GiftStands stands;
    const auto bind = [](Subject<GiveGift> &gift, DialogOfGifts &world) { Bind(gift, world); };
    const Variant<DialogOfGifts> variants[] = {
        {"as it is", kAsItIs<DialogOfGifts>},
        {"for nobody", [](DialogOfGifts &w) { w.ownWords[0] = -9, w.ownWords[1] = 99; }},
        {"without a stack object", [](DialogOfGifts &w) { w.byId.erase(-5); }},
        {"without objects", [](DialogOfGifts &w) { w.objectsObj = nullptr; }},
        {"without a world", [](DialogOfGifts &w) { w.cells.Set(0x10cc288, nullptr); }},
    };
    for (const Variant<DialogOfGifts> &variant : variants)
        CompareGift(ctx, std::string("bound ") + variant.name, "target target", variant.tweak, bind);
    CompareGift(ctx, "bound to nothing", "stack object null", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    gift.CallFace<void>(kObjectFace, 6, &world.frame, nullptr);
                    LogState(gift);
                    gift.CallFace<void>(kObjectFace, 5, &world.target);
                    gift.CallFace<void>(kObjectFace, 6, nullptr, nullptr);
                    LogState(gift);
                    Log("object dialog +" + N(static_cast<int32_t>(gift.CallFace<uint32_t>(8, 3) - U(gift.get()))));
                });
}

DIFF_TEST(TSWinProcGiveGift_Window, 0x6fff7a) // and 0x700538, 0x6ff394, 0x6ffd88
{
    GiftStands stands;
    const auto open = [](Subject<GiveGift> &gift, DialogOfGifts &world) {
        Open(gift, world);
        const bool isDetached = gift.Call<bool>(7, &world.dialog, nullptr);
        Log("detached " + N(isDetached) + ", add " + NameOf(U(gift->mAddBtn.Get())) +
            ", accept " + NameOf(U(gift->mAcceptBtn.Get())) + ", cancel " + NameOf(U(gift->mCancelBtn.Get())));
        LogState(gift);
    };
    const Variant<DialogOfGifts> variants[] = {
        {"as it is", kAsItIs<DialogOfGifts>},
        {"without the pictures", [](DialogOfGifts &w) { w.services.erase({0x0bd09b0b, 0xebd09b07}); }},
        {"without a portrait", [](DialogOfGifts &w) { w.havePortrait = false; }},
        {"without the picture service", [](DialogOfGifts &w) { w.havePictureService = false; }},
        {"without the portrait's frame", [](DialogOfGifts &w) { w.dialog.children.pop_back(); }},
        {"without the portrait's mask", [](DialogOfGifts &w) { w.portrait.frame.children = {&w.portrait.picture}; }},
        {"without the mask's image", [](DialogOfGifts &w) { w.portrait.mask.image = nullptr; }},
        {"without the portrait's picture", [](DialogOfGifts &w) { w.portrait.frame.children = {&w.portrait.mask}; }},
    };
    for (const Variant<DialogOfGifts> &variant : variants)
        CompareGift(ctx, std::string("attached ") + variant.name, "gifts: open 1 for 40", variant.tweak, open);
    CompareGift(ctx, "attached with a portrait", "portrait.SetImage(portrait of", kAsItIs<DialogOfGifts>, open);
    CompareGift(ctx, "attached to nothing", "attached 0", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &) {
                    Attach(gift, nullptr);
                    LogState(gift);
                });
    CompareGift(ctx, "filled without a window", "before 1", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Open(gift, world);
                    gift->mWindow = nullptr;
                    Log("before " + N(gift.Call<bool>(28)));
                    LogState(gift);
                });
    CompareGift(ctx, "attached without places for its grids", "attached 1",
                [](DialogOfGifts &w) { w.dialog.children = {&w.inner}; },
                [](Subject<GiveGift> &gift, DialogOfGifts &world) { Attach(gift, &world.dialog); });
}

DIFF_TEST(TSWinProcGiveGift_Gifts, 0x6ff0e4) // and 0x700286, 0x6ff0b1, 0x6fe0cb, 0x6ff57c, 0x6fe936
{
    GiftStands stands;
    CompareGift(ctx, "moved", "accept.win.SetFlag(0x2,1)", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Open(gift, world);
                    Click(gift, world.dialog, GiveGift::kAddButton); // nothing selected
                    Give(gift, world, 1);
                    Give(gift, world, 0);
                    Click(gift, world.dialog, GiveGift::kRemoveButton);
                    for (int32_t item : {1, 0}) {
                        gift->mGifts->SelectItem(item);
                        Click(gift, world.dialog, GiveGift::kRemoveButton);
                        LogState(gift);
                    }
                    Click(gift, world.dialog, 0x1234);
                    Command(gift, &world.dialog, 0x5555, GiveGift::kAcceptButton);
                    Command(gift, nullptr, kCommandButtonClick, GiveGift::kAcceptButton);
                });
    // An item stays without an object when none can be made of its kind.
    CompareGift(ctx, "without an object to move", "selected 0", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Open(gift, world);
                    static_cast<Catalog *>(gift->mInventory.Get())->mObjects[0] = nullptr;
                    Give(gift, world, 0);
                });
    const auto give = [](Subject<GiveGift> &gift, DialogOfGifts &world) {
        Open(gift, world);
        Click(gift, world.dialog, GiveGift::kAcceptButton); // without a gift: cancelled
        for (int32_t item : {4, 0, 1}) Give(gift, world, item);
        Click(gift, world.dialog, GiveGift::kAcceptButton);
        for (const auto &token : world.items.list)
            if (token) Log("has " + X(token->GetGuid()) + "/" + X(token->GetObjectId()) + " " + X(token->GetFlags()));
    };
    CompareGift(ctx, "taken", "receive", kAsItIs<DialogOfGifts>, give);
    CompareGift(ctx, "not taken", "winMgr.SendInputEvent(0xf,dialog,1)", [](DialogOfGifts &w) { w.areTaken = false; }, give);
    CompareGift(ctx, "worth more than a word", "book.CallTree(", [](DialogOfGifts &w) { w.SetPrice(101, 0x1ffff); }, give);
    for (bool taken : {true, false})
        CompareGift(ctx, std::string("given without a window, ") + (taken ? "taken" : "not taken"), "receive",
                    [taken](DialogOfGifts &w) { w.areTaken = taken; },
                    [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                        Open(gift, world);
                        Give(gift, world, 0);
                        gift->mWindow = nullptr;
                        Log("given " + N(gift.Call<bool>(26)));
                        Log(StateOf(gift));
                    });
    // Two tokens of the same record: the first in the inventory goes, twice.
    CompareGift(ctx, "given with twins", "receive", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Open(gift, world);
                    Give(gift, world, gift->mInventory->GetCount() - 1);
                    Give(gift, world, 0);
                    Click(gift, world.dialog, GiveGift::kAcceptButton);
                });
    CompareGift(ctx, "answered", "winMgr.SendInputEvent(0xf,dialog,0)", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Log("cancelled without a window " + N(gift.Call<bool>(27)));
                    Log(StateOf(gift));
                    PressKeys(gift, world.dialog);
                    Attach(gift, &world.dialog);
                    PressKeys(gift, world.dialog);
                    Click(gift, world.dialog, GiveGift::kCancelButton);
                });
    CompareGift(ctx, "object dialog", "accepted: state", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) { UseObjectFace(gift, world, world.dialog); });
}

DIFF_TEST(TSWinProcGiveGift_Show, 0x6ffc3c) // and 0x6fee34
{
    GiftStands stands;
    const auto show = [](Subject<GiveGift> &gift, DialogOfGifts &world) {
        Bind(gift, world);
        Show(gift, world, [&] {
            Log("again " + N(gift.CallFace<bool>(kObjectFace, 8)));
            Log(StateOf(gift));
            Give(gift, world, 0);
            Click(gift, world.dialog, GiveGift::kAcceptButton);
        });
        LogState(gift);
    };
    const Variant<DialogOfGifts> variants[] = {
        {"as it is", kAsItIs<DialogOfGifts>},
        {"without a toolbar", [](DialogOfGifts &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a main window", [](DialogOfGifts &w) { w.mainWindow = nullptr; }},
    };
    for (const Variant<DialogOfGifts> &variant : variants)
        CompareGift(ctx, std::string("shown ") + variant.name, "winMgr.DoModal(dialog)", variant.tweak, show);
    CompareGift(ctx, "shown without a window manager", "shown 0", [](DialogOfGifts &w) { w.services.erase({0xa417445e, 0x5a4}); }, [](Subject<GiveGift> &gift, DialogOfGifts &world) { Bind(gift, world), Show(gift, world); });
    CompareGift(ctx, "shown without a script", "shown 0", [](DialogOfGifts &w) { w.scriptsLoad = false; },
                [](Subject<GiveGift> &gift, DialogOfGifts &world) { Show(gift, world); });
    CompareGift(ctx, "closed while it is modal", "winMgr.DoModal(dialog)", kAsItIs<DialogOfGifts>,
                [](Subject<GiveGift> &gift, DialogOfGifts &world) {
                    Bind(gift, world);
                    Show(gift, world, [&] { CallSlot<bool>(&world.dialog, 5); });
                });
}
