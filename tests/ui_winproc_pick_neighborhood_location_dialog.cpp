// Differential tests for cTSWinProcPickNeighborhoodLocationDialog (lane 261224zm;
// src/ui/cTSWinProcPickNeighborhoodLocationDialog.h): every slot of its own on every face, the constructor, the
// destructors, the factory and its helpers, with FindPersonOnLot (0x54a160) and IsWitch (0x54b420) of
// src/ts/PersonOnLot.h. The world is tests/ui_winproc_pick_neighborhood_location_dialog_fx.h; tests/ui_sim_dialog_fx.h
// says how a case runs.
//
// Stand-ins (both sides): functions of other classes that are ours and tested elsewhere (PickStands).
//
// How the logs compare: getters are not logged. The original asks for the same thing more often than ours (the
// neighbourhood's kind, the controller, the row count), and for things it then has no use for: the neighbourhood of a lot
// (0x6e3817) that turns out to be the running one, and whether the Sim is a witch (0x6e479e) for a purpose that does not
// care. They are pure. AddRef and Release count net (in order only in the lifetime test).
//
// Narrowings:
//  - 0x6e2e52: the members it leaves as the block had them, which ours sets to 0: mRowHeight (+0x90) and mNeighborId
//    (+0x174); it goes from +0x8c to +0x94 (0x6e2ef1) and ends with +0x170 (0x6e2f87). The fixture clears
//    them on the original's side. Bind (0x6e52e6) writes the neighbour only for the purposes that have one.
//  - 0x6e3b7c: the second argument of "Vacation - Is Secret Lot Map in Sim's Inventory?". 0x6e3dcb writes only the first
//    word of the array the original passes, ours a 0 after it. The behavior has one parameter.
//  - 0x6e4d3b: a host that refuses its procedure. The original answers what SetWinProc says (0x6e4e2b), ours whether there
//    is a window; Show, the only caller, does not look at the answer (0x6e5658).
// Preconditions:
//  - 0x6e52e6: a target when one is bound; 0x6e5378 reads through it unchecked.
//  - 0x6e3b7c: a Sim for the purposes that ask for lots by their owner (0x6e3cf2); a family when it is on vacation
//    (0x6e3ea4); the hobby neighbourhood's lots when there is such a neighbourhood (0x6e3ff6); and the list of
//    neighbourhoods when hobby lots are on (0x6e3bb7): both lists are in both scripts.
//  - 0x6e4550: a game state controller (0x6e458f) with a current neighbourhood (0x6e4599).
//  - 0x6e363d: the thumbnail service (0x6e38e8), and the neighbourhood of a lot whose price is asked (0x6e381a).
//  - 0x6e392a: the thumbnail service (0x6e397a).
//  - 0x6e4f59: a toolbar to show a refusal (0x6e5013).
//  - 0x6e59f6: the list of lots (0x6e5fd4).
//  - 0x6e6056: a chosen neighbourhood when a lot is clicked (0x6e6221).

#include "ui_winproc_pick_neighborhood_location_dialog_fx.h"

#include <algorithm>
#include <random>

namespace pickdlg {

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcPickNeighborhoodLocationDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcPickNeighborhoodLocationDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
    {"cTSWinProcPickNeighborhoodLocationDialog+c", Dialog::kOriginalObjectVTable, &Dialog::OwnObjectVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDeletingDestructor{0x6e324c, 0, 5, Code(&A::DeletingDestructor)};
namespace {
const Entry kQueryInterface{0x6e526b, 0, 0, Code(&A::QueryInterface)};
const Entry kOnGenMessage5{0x6e59f6, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x6e628d, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x6e6056, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x6e6026, 0, 25, Code(&A::OnButtonClick)};
const Entry kLoadWindow{0x6e4d3b, 0, 27, Code(&A::LoadWindow)};
const Entry kAcceptLocation{0x6e4f59, 0, 28, Code(&A::AcceptLocation)};
const Entry kCancelChoice{0x6e4f32, 0, 29, Code(&A::CancelChoice)};
const Entry kSetTarget{0x6e52d2, 0xc, 5, Code(&A::SetTarget)};
const Entry kBind{0x6e52e6, 0xc, 6, Code(&A::Bind)};
const Entry kShow{0x6e563d, 0xc, 8, Code(&A::Show)};
const Entry kAccept{0x6e326e, 0xc, 9, Code(&A::Accept)};
const Entry kMarkClosed{0x6e52c7, 0xc, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6e4cbf, 0xc, 11, Code(&A::GetName)};

// The helpers, which are not virtual.
const Entry kShowPicture{0x6e33b2, 0, -1, Code(&A::ShowPicture)};
const Entry kShowLot{0x6e363d, 0, -1, Code(&A::ShowLot)};
const Entry kShowNeighborhood{0x6e392a, 0, -1, Code(&A::ShowNeighborhood)};
const Entry kFillLots{0x6e3b7c, 0, -1, Code(&A::FillLots)};
const Entry kFillNeighborhoods{0x6e4550, 0, -1, Code(&A::FillNeighborhoods)};
const Entry kSetUpListBox{0x6e4b5b, 0, -1, Code(&A::SetUpListBox)};
const Entry kHasHobbyMembership{0x6e3285, 0, -1, Code(&A::HasHobbyMembership)};
const Entry kIsWitchNeighbor{0x6e3399, 0, -1, Code(&A::IsWitchNeighbor)};
const Entry kHobbyLotFlag{0x6e4d19, 0, -1, Code(&A::HobbyLotFlag)};
const Entry kIsFamilysLot{0x6e4e94, 0, -1, Code(&A::IsFamilysLot)};

using Prepare = std::function<void(PickScene &)>;
void Nothing(PickScene &) {}
} // namespace

// ---- Lifetime and the object dialog face ------------------------------------------------------------------------------

DIFF_TEST(PickLocation_Lifetime, 0x6e2e52)
{
    PickStands stands;
    Both<PickScene>(ctx, "constructed", [&](PickScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0xc), side, Dialog::kOriginalObjectVTable)));
        if (s.d->mRowHeight != 0 || s.d->mNeighborId != 0) ctx.Fail("ours leaves a member unset");
    });
    gLog.reserve(4096);
    DestroyedEitherWay<PickScene>(ctx, 0x6e2fd8, cTSWinProcPickNeighborhoodLocationDialog_Destructor, kDeletingDestructor,
                                  [](PickScene &s) {
                                      s.TakeWindows();
                                      s.Take(Dialog::kGoToLot);
                                      s.d->mNeighborhood = s.hoods[0]->As<cITSNeighborhoodInfo>();
                                      s.d->mHobbyNeighborhood = s.Hood("hobby").As<cITSNeighborhoodInfo>();
                                      s.d->mLot = s.lots[0]->As<cITSLotInfo>();
                                      s.d->mWitchLotIcon = s.fitted.As<cIGZBuffer>();
                                  });
}

DIFF_TEST(PickLocation_Create, 0x6e4b15)
{
    PickStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        PickScene s(ctx, side, false);
        cITSWinProcPickNeighborhoodLocationDialog *face =
            side == 0 ? ctx.Original<cITSWinProcPickNeighborhoodLocationDialog *(__cdecl *)()>(0x6e4b15)() : Dialog::Create();
        void *made = reinterpret_cast<uint8_t *>(face) - 8;
        Log(N(int32_t(_msize(made))) + " bytes, refs " + N(int32_t(vtpair::WordAt(made, 4))) + " table " +
            N(vtpair::IsTableOf(vtpair::WordAt(made, 8), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                Dialog::kOriginalFaceVTable)));
        cITSObjectDialog *objectFace = face->AsObjectDialog();
        Log("object face +" + N(int32_t(U(objectFace) - U(made))));
        Log("face count " + N(int32_t(face->AddRef())));
        Log("object face count " + N(int32_t(objectFace->AddRef())));
        Log("face count " + N(int32_t(face->Release())));
        objectFace->Release(); // the last: the object goes
        s.Finish(kDeletingDestructor);
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "create", logs[0], logs[1]);
}

DIFF_TEST(PickLocation_QueryInterface, 0x6e526b)
{
    PickStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSWinProcPickNeighborhoodLocationDialog::kIid,
                               0xdeadbeefu}) {
        Both<PickScene>(ctx, "iid " + Hex(iid), [&](PickScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            for (const int face : {8, 0xc}) { // the other faces' own slots 0 to 2
                out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("face count " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
        });
    }
}

DIFF_TEST(PickLocation_ObjectDialogFace, 0x6e52d2)
{
    PickStands stands;
    const auto face = [](PickScene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(0xc), 7)) + " target " +
            Tag(cc_test::CallSlot<uint32_t>(s.Face(0xc), 12)));
    };
    for (const bool open : {false, true}) {
        Both<PickScene>(ctx, open ? "with a window" : "without one", [&](PickScene &s) {
            if (open) s.d->mWindow = s.window.As<ifaces::cIGZWin>();
            cc_test::CallSlot<void>(s.Face(0xc), 3, 7u); // two nops
            cc_test::CallSlot<void>(s.Face(0xc), 4, 7u);
            Log("object face " + Tag(cc_test::CallSlot<void *>(s.Face(8), 3)));
            Log("slot 26 " + N(cc_test::CallSlot<bool>(s.object, 26, s.window.get(), &s)));
            s.d->mState = 3;
            s.CallVoid("SetTarget", kSetTarget, s.target.get());
            face(s);
            s.CallVoid("Accept", kAccept);
            face(s);
            s.d->mState = 1;
            s.CallVoid("MarkClosed", kMarkClosed);
            face(s);
            s.CallBool("cancel", kCancelChoice);
            face(s);
        });
    }
}

DIFF_TEST(PickLocation_GetName, 0x6e4cbf)
{
    PickStands stands;
    SameName<PickScene>(ctx, kGetName, 0x10dd9a0, 0x10dd9c0);
}

DIFF_TEST(PickLocation_Bind, 0x6e52e6)
{
    PickStands stands;
    // The primitive's parameters: the texts' entries at 7, 8, 0xa and 0x11, the purpose at 9 and the flags at 0xc.
    const auto bind = [&](const std::string &what, uint32_t purpose, uint8_t flags, Prepare prepare, bool hasObject = true) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            uint8_t parameters[0x13];
            for (uint8_t i = 0; i < sizeof parameters; ++i) parameters[i] = uint8_t(0xa0 + i);
            parameters[9] = static_cast<uint8_t>(purpose);
            parameters[0xc] = flags;
            s.d->mTarget = s.target.As<ifaces::cTSObject>();
            s.d->mState = 3;
            s.d->mKindFilter = 9;
            s.d->mNeighborId = 99;
            s.d->mTexts[1].FromChar("a text before"); // short: no block of the test's
            prepare(s);
            s.CallVoid("Bind", kBind, hasObject ? s.frame.get() : nullptr, &parameters);
        });
    };
    for (const uint32_t purpose : kPurposes) bind("purpose " + Hex(purpose), purpose, 0, Nothing);
    bind("another purpose", 0xee, 0, Nothing);
    for (const uint8_t flags : {0x01, 0x40, 0x41, 0xbe, 0xff})
        bind("flags " + Hex(flags), Dialog::kGoToLot, flags, Nothing);
    bind("no target", Dialog::kGoToLot, 0, [](PickScene &s) { s.d->mTarget = nullptr; });
    bind("no object", Dialog::kGoToLot, 0, Nothing, false);
    bind("no globals", Dialog::kGoToLot, 0, [](PickScene &s) { s.cells.Set(kCellGlobals, 0u); });
    bind("no object table", Dialog::kGoToLot, 0, [](PickScene &s) { s.hasObjects = false; });
    bind("the target is no Sim", Dialog::kGoToLot, 0, [](PickScene &s) { s.target.faces.clear(); });
    bind("bound before", Dialog::kGoToLot, 0, [](PickScene &s) { s.d->mPerson = s.travellerOnLot.As<ifaces::cITSPerson>(); });
    bind("no definitions", Dialog::kGoToLot, 0, [](PickScene &s) { s.hasDefinitions = false; });
    bind("no record", Dialog::kGoToLot, 0, [](PickScene &s) { s.hasRecord = false; });
    for (const uint8_t flags : {0x00, 0x01, 0x40})
        bind("no file, flags " + Hex(flags), Dialog::kGoToLot, flags, [](PickScene &s) { s.hasFile = false; });
    bind("negative arguments", Dialog::kGoToLot, 0, [](PickScene &s) {
        s.arguments[0] = -2;
        s.arguments[1] = -3;
    });
}

// ---- Showing the dialog -----------------------------------------------------------------------------------------------

DIFF_TEST(PickLocation_LoadWindow, 0x6e4d3b)
{
    PickStands stands;
    const auto load = [&](const std::string &what, uint32_t purpose, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.AddWindows();
            s.Take(purpose);
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
        });
    };
    for (const uint32_t purpose : kPurposes) load("purpose " + Hex(purpose), purpose, Nothing);
    for (const uint32_t purpose : {1u, 0x1cu, 0x1fu, 0x24u, 0x28u, 0x42u, 0x45u, 0x46u, 0x48u})
        load("no script for " + Hex(purpose), purpose, Nothing);
    const uint32_t purpose = Dialog::kGoToLot;
    load("in another window", purpose, [](PickScene &s) { s.window.parent = &s.oldParent; });
    load("already there", purpose, [](PickScene &s) { s.d->mWindow = s.window.As<ifaces::cIGZWin>(); });
    load("no script", purpose, [](PickScene &s) { s.scriptLoads = false; });
    load("no set", purpose, [](PickScene &s) { s.scriptHasSet = false; });
    load("no window", purpose, [](PickScene &s) { s.scriptHasWindow = false; });
    load("no host", purpose, [](PickScene &s) { s.window.faces.clear(); });
}

DIFF_TEST(PickLocation_Show, 0x6e563d)
{
    PickStands stands;
    const auto show = [&](const char *what, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.AddWindows();
            s.Take(Dialog::kGoToLot);
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", Nothing);
    show("no main window", [](PickScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](PickScene &s) { s.cells.Set(kCellToolbar, 0u); });
    show("no window manager", [](PickScene &s) { s.services.erase(kWinMgrService); });
    show("no script", [](PickScene &s) { s.scriptHasSet = false; });
    show("busy", [](PickScene &s) { s.d->mBusy = true; });
    show("odd sizes", [](PickScene &s) {
        s.mainWindow.area = {0, 0, 100, 151};
        s.window.area = {0, 0, 301, 200};
    });
}

DIFF_TEST(PickLocation_TakeWindow, 0x6e59f6)
{
    PickStands stands;
    const auto take = [&](const std::string &what, uint32_t purpose, Prepare prepare, bool hasWindow = true) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.AddWindows();
            s.Take(purpose);
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("take", kOnGenMessage5, hasWindow ? s.window.get() : nullptr, &message);
            Log("compares " + N(s.lotList.compare != nullptr));
            s.Dump("taken");
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    };
    for (const uint32_t purpose : kPurposes) {
        take("purpose " + Hex(purpose), purpose, Nothing);
        take("purpose " + Hex(purpose) + " on vacation", purpose, [](PickScene &s) { s.current = &s.Hood("island"); });
    }
    const uint32_t purpose = Dialog::kGoToLot;
    take("a prompt", purpose, [](PickScene &s) { s.d->mTexts[1].FromChar("Where to?"); });
    for (const uint32_t id : {kPrompt, kPicture, kNoPicture, kProperties, kTitle, kPrice, kName,
                              kDescription, kNoLots, uint32_t(Dialog::kButtonAccept), 0x7000u}) {
        take("without part " + Hex(id), purpose, [=](PickScene &s) {
            s.d->mTexts[1].FromChar("Where to?");
            s.RemovePart(id);
        });
    }
    take("without a list of neighbourhoods", purpose, [](PickScene &s) {
        s.RemovePart(Dialog::kNeighborhoodListBox);
        s.options = kUniversities;
    });
    take("a picture without an image", purpose, [](PickScene &s) { s.picture.image = nullptr; });
    take("no properties", purpose, [](PickScene &s) {
        s.hasStyle = false;
        s.d->mRowHeight = 25; // the list box divides by it
    });
    take("no icon for one's own lot", purpose, [](PickScene &s) { s.style.erase("kListBoxIconOCL"); });
    for (const uint32_t image : {0x11u, 0x14u, 0xacdc0024u, 0xacdc0026u, 0xacdc0028u})
        take("no image " + Hex(image), purpose, [=](PickScene &s) { s.missingImages = {image}; });
    take("another widest icon", purpose, [](PickScene &s) { s.hobbyIcon.width = 404; });
    take("no colours", purpose, [](PickScene &s) {
        std::erase_if(s.style, [](const auto &property) { return property.first.find("Color") != std::string::npos; });
    });
    take("the default font", purpose, [](PickScene &s) { s.missingFonts = {0xf0}; });
    take("no font", purpose, [](PickScene &s) { s.missingFonts = {0xf0, cTSWinListBox::kDefaultFontId, 0x6c17c8f0}; });
    take("no font service", purpose, [](PickScene &s) { s.services.erase(kFontService); });
    take("taken before", purpose, [](PickScene &s) {
        s.TakeWindows();
        s.d->mNeighborhood = s.Hood("downtown").As<cITSNeighborhoodInfo>();
    });
    take("no window", purpose, [](PickScene &s) { s.d->mWindow = s.window.As<ifaces::cIGZWin>(); }, false);
    Both<PickScene>(ctx, "all let go", [&](PickScene &s) {
        s.TakeWindows();
        WindowMessage message = Message(6);
        s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        s.CallBool("again", kOnGenMessage6, s.window.get(), &message);
    });
}

DIFF_TEST(PickLocation_SetUpListBox, 0x6e4b5b)
{
    PickStands stands;
    const auto setUp = [&](const char *what, uint32_t id, uint32_t iid, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            prepare(s);
            void *out = nullptr;
            s.CallBool("SetUpListBox", kSetUpListBox, id, iid, &out);
            Log("list " + Tag(out));
            if (out != nullptr) static_cast<cIGZUnknown *>(out)->Release();
        });
    };
    setUp("the lots", Dialog::kLotListBox, cITSWinListBox::kIid, Nothing);
    setUp("the neighbourhoods", Dialog::kNeighborhoodListBox, cITSWinListBox::kIid, Nothing);
    setUp("another interface", Dialog::kLotListBox, 0x1234, Nothing);
    setUp("no such list", 0x5001, cITSWinListBox::kIid, Nothing);
    setUp("no window", Dialog::kLotListBox, cITSWinListBox::kIid, [](PickScene &s) { s.d->mWindow = nullptr; });
    setUp("high rows", Dialog::kLotListBox, cITSWinListBox::kIid, [](PickScene &s) { s.d->mRowHeight = 87; });
}

// ---- What is chosen ---------------------------------------------------------------------------------------------------

DIFF_TEST(PickLocation_ShowPicture, 0x6e33b2)
{
    PickStands stands;
    const auto show = [&](const std::string &what, bool hasImage, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            prepare(s);
            const cRZString name("a name"), description("a description");
            s.CallVoid("ShowPicture", kShowPicture, hasImage ? s.thumbnail.get() : nullptr, name.AsInterface(),
                       description.AsInterface());
        });
    };
    for (const bool hasImage : {true, false}) {
        show("image " + N(hasImage), hasImage, Nothing);
        show("no mask, image " + N(hasImage), hasImage, [](PickScene &s) { s.d->mPictureMask = nullptr; });
        show("hidden, image " + N(hasImage), hasImage, [](PickScene &s) { s.picture.window.flags = 0; });
        for (const uint32_t id : {kPicture, kNoPicture, kDescription, kName})
            show("without part " + Hex(id) + ", image " + N(hasImage), hasImage, [=](PickScene &s) { s.RemovePart(id); });
    }
}

DIFF_TEST(PickLocation_ShowLot, 0x6e363d)
{
    PickStands stands;
    const auto show = [&](const std::string &what, uint32_t purpose, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            s.Take(purpose);
            prepare(s);
            s.CallVoid("ShowLot", kShowLot, s.lots[2]->get());
        });
    };
    for (const uint32_t purpose : kPurposes) {
        show("purpose " + Hex(purpose), purpose, Nothing);
        show("the running lot, purpose " + Hex(purpose), purpose, [](PickScene &s) { s.runningLot = 3; });
    }
    show("the price shown before", Dialog::kGoOnVacationTo, [](PickScene &s) { s.price->flags = 1; });
    for (const uint32_t purpose : {Dialog::kBuyBusiness, Dialog::kGoOnVacationTo}) {
        for (const uint32_t id : {kSize, kPrice}) {
            show("without part " + Hex(id) + ", purpose " + Hex(purpose), purpose, [=](PickScene &s) { s.RemovePart(id); });
        }
        show("no price, purpose " + Hex(purpose), purpose, [](PickScene &s) { s.d->mPrice = nullptr; });
    }
    show("no picture", Dialog::kBuyBusiness, [](PickScene &s) { s.thumbnailLoads = false; });
}

DIFF_TEST(PickLocation_ShowNeighborhood, 0x6e392a)
{
    PickStands stands;
    const auto show = [&](const std::string &what, uint32_t purpose, bool hasInfo, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            s.Take(purpose);
            prepare(s);
            s.CallVoid("ShowNeighborhood", kShowNeighborhood, hasInfo ? s.hoods[1]->get() : nullptr);
        });
    };
    for (const bool hasInfo : {true, false}) {
        const std::string which = hasInfo ? ", one" : ", none";
        for (const uint32_t purpose : kPurposes) show("purpose " + Hex(purpose) + which, purpose, hasInfo, Nothing);
        show("no title" + which, Dialog::kGoToLot, hasInfo, [](PickScene &s) { s.d->mTitle = nullptr; });
        show("the title is no text" + which, Dialog::kGoToLot, hasInfo, [](PickScene &s) { s.title->faces.clear(); });
        show("no size" + which, Dialog::kBuyBusiness, hasInfo, [](PickScene &s) { s.RemovePart(kSize); });
        show("no price" + which, Dialog::kBuyBusiness, hasInfo, [](PickScene &s) { s.d->mPrice = nullptr; });
        show("no picture" + which, Dialog::kGoToLot, hasInfo, [](PickScene &s) { s.thumbnailLoads = false; });
    }
}

// ---- The neighbourhoods -----------------------------------------------------------------------------------------------

DIFF_TEST(PickLocation_FillNeighborhoods, 0x6e4550)
{
    PickStands stands;
    const auto fill = [&](const std::string &what, uint32_t purpose, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            s.Take(purpose);
            prepare(s);
            s.CallVoid("FillNeighborhoods", kFillNeighborhoods);
        });
    };
    // Where the game is, whether the Sim is a witch or a member, the options and the kind asked for.
    for (const uint32_t purpose : kPurposes) {
        for (const char *const where : {"main", "university", "island", "downtown"}) {
            for (const bool secrets : {false, true}) {
                for (const uint32_t options : {0u, uint32_t(kUniversities)}) {
                    const std::string what = "purpose " + Hex(purpose) + " from " + where + " secrets " + N(secrets) +
                                             " options " + N(int32_t(options));
                    fill(what, purpose, [=](PickScene &s) {
                        s.current = &s.Hood(where);
                        s.trees["CT - Has Secret Hobby Membership?"] = secrets;
                        s.supernatural = secrets ? 0x455 : 0x3ff;
                        s.options = options;
                    });
                }
            }
        }
        for (const uint32_t kind : {1u, 2u, 3u, 4u, 5u, 6u}) {
            fill("purpose " + Hex(purpose) + " kind " + N(int32_t(kind)), purpose, [=](PickScene &s) {
                s.d->mKindFilter = kind;
                s.supernatural = kWitchBit;
            });
        }
        fill("nobody goes, purpose " + Hex(purpose), purpose, [](PickScene &s) {
            s.d->mNeighborId = 0;
            s.supernatural = kWitchBit;
            s.trees["CT - Has Secret Hobby Membership?"] = true;
        });
        for (const char *const first : {"hobby", "witches"}) { // a secret one in front
            fill(std::string(first) + " first, purpose " + Hex(purpose), purpose, [=](PickScene &s) {
                std::swap(s.hoods[0], *std::find(s.hoods.begin(), s.hoods.end(), &s.Hood(first)));
                s.trees["CT - Has Secret Hobby Membership?"] = true;
                s.supernatural = kWitchBit;
            });
        }
    }
    const uint32_t purpose = Dialog::kGoToLot;
    for (const char *const from : {"main", "university", "downtown"}) { // a family on its way from there
        fill(std::string("on the way from ") + from, purpose, [=](PickScene &s) {
            s.lotFlagsLocked = true;
            s.transitionFrom = s.Hood(from).number;
        });
        fill(std::string("on the way from ") + from + " in the university", purpose, [=](PickScene &s) {
            s.lotFlagsLocked = true;
            s.transitionFrom = s.Hood(from).number;
            s.current = &s.Hood("university");
        });
    }
    fill("on the way from nowhere", purpose, [](PickScene &s) {
        s.lotFlagsLocked = true;
        s.transitionFrom = 99;
    });
    fill("no target", purpose, [](PickScene &s) {
        s.d->mTarget = nullptr;
        s.trees["CT - Has Secret Hobby Membership?"] = true;
    });
    fill("the witch is elsewhere", purpose, [](PickScene &s) {
        s.supernatural = kWitchBit;
        s.travellerIsHere = false;
    });
    fill("no list", purpose, [](PickScene &s) { s.d->mNeighborhoodList = nullptr; });
    fill("no accept button", purpose, [](PickScene &s) { s.RemovePart(Dialog::kButtonAccept); });
    fill("one chosen before", purpose, [](PickScene &s) { s.d->mNeighborhood = s.Hood("downtown").As<cITSNeighborhoodInfo>(); });
    fill("a secret one chosen before", purpose, [](PickScene &s) {
        s.d->mNeighborhood = s.Hood("witches").As<cITSNeighborhoodInfo>();
    });
    fill("a secret hidden one", purpose, [](PickScene &s) { s.Hood("template").flags = kSecret | kHidden; });
    fill("a secret one that is no template", purpose, [](PickScene &s) { s.Hood("downtown").flags = kSecret; });
}

// ---- The lots ---------------------------------------------------------------------------------------------------------

DIFF_TEST(PickLocation_FillLots, 0x6e3b7c)
{
    PickStands stands;
    const auto fill = [&](const std::string &what, uint32_t purpose, const std::string &where, Prepare prepare) {
        Both<PickScene>(ctx, what + " of " + where + " for " + Hex(purpose), [&](PickScene &s) {
            s.TakeWindows();
            s.Take(purpose);
            s.d->mNeighborhood = s.Hood(where).As<cITSNeighborhoodInfo>();
            s.d->mLot = s.lots[0]->As<cITSLotInfo>();
            s.hoodList.rows = {{0, 1}, {0, 2}};
            s.hoodList.selected = 0;
            prepare(s);
            s.CallVoid("FillLots", kFillLots);
        });
    };
    static constexpr const char *kMap = "Vacation - Is Secret Lot Map in Sim's Inventory?";
    for (const uint32_t purpose : kPurposes) {
        for (const char *const where : {"main", "downtown", "university", "island", "hobby", "witches", "empty"}) {
            fill("the lots", purpose, where, Nothing);
            fill("the lots with the secrets", purpose, where, [=](PickScene &s) {
                s.trees[kMap] = true;
                s.supernatural = kWitchBit;
                s.vacationLot = 13;
                s.current = &s.Hood("island");
            });
            fill("the lots, nobody goes", purpose, where, [=](PickScene &s) {
                s.d->mNeighborId = 0;
                s.trees[kMap] = true;
                s.supernatural = kWitchBit;
            });
            fill("the lots, a family on its way", purpose, where, [](PickScene &s) {
                s.lotFlagsLocked = true;
                s.transitionLot = 1;
            });
            fill("the lots, families in them", purpose, where, [](PickScene &s) {
                for (const LotThing *lot : s.lots)
                    if (lot->number % 3 != 0) s.tenants[lot->number] = lot->number % 3 == 1 ? &s.family : &s.otherFamily;
            });
            fill("the lots, no icons", purpose, where, [](PickScene &s) {
                s.d->mOwnLotIcon = nullptr;
                s.d->mOwnVacationLotIcon = nullptr;
                s.d->mOccupiedLotIcon = nullptr;
                s.d->mSecretLotIcon = nullptr;
                s.d->mHobbyLotIcon = nullptr;
                s.trees[kMap] = true;
                s.tenants[14] = &s.family;
            });
        }
        // The running lot is not listed.
        for (const int lot : {4, 5, 6, 1, 15, 17}) {
            fill("the lots but " + N(lot + 1), purpose, lot < 9 ? "main" : "island",
                 [=](PickScene &s) { s.currentLot = s.lots[static_cast<size_t>(lot)]; });
        }
        // The hobby neighbourhood's lots come after those of the last row; the original goes on from where its last walk
        // ended.
        for (const int at : {-1, 0, 2, 9}) {
            for (const char *const where : {"main", "empty", "island"}) {
                fill("the hobby lots from " + N(at), purpose, where, [=](PickScene &s) {
                    s.d->mHobbyNeighborhood = s.Hood("hobby").As<cITSNeighborhoodInfo>();
                    s.Hood("hobby").at = at;
                    s.hoodList.selected = 1;
                });
            }
        }
        fill("the lots on record", purpose, "main", [](PickScene &s) {
            difftest::AllocationCounter counter;
            Dialog::LotList &known = s.d->mLots[uint32_t(s.Hood("main").number)];
            known.emplace_back(s.lots[7]->As<cITSLotInfo>());
            known.emplace_back(s.lots[1]->As<cITSLotInfo>());
            s.blocks += long(counter.Blocks());
        });
    }
    const uint32_t purpose = Dialog::kGoToLot;
    const Prepare hobbies = [](PickScene &s) {
        s.d->mHobbyNeighborhood = s.Hood("hobby").As<cITSNeighborhoodInfo>();
        s.hoodList.selected = 1;
    };
    fill("no hobby lots without the option", purpose, "main", [=](PickScene &s) {
        hobbies(s);
        s.options = kUniversities;
    });
    fill("no hobby neighbourhood", purpose, "main", [](PickScene &s) { s.hoodList.selected = 1; });
    fill("no neighbourhood is chosen", purpose, "main", [](PickScene &s) { s.d->mNeighborhood = nullptr; });
    fill("not loaded", purpose, "main", [](PickScene &s) { std::erase(s.hoods, &s.Hood("main")); });
    fill("no list", purpose, "main", [](PickScene &s) { s.d->mLotList = nullptr; });
    fill("no target", purpose, "hobby", [](PickScene &s) { s.d->mTarget = nullptr; });
    fill("no target", purpose, "witches", [](PickScene &s) {
        s.d->mTarget = nullptr;
        s.supernatural = kWitchBit;
    });
    fill("no inventory", purpose, "hobby", [](PickScene &s) { s.Hood("hobby").inventory = nullptr; });
    fill("nowhere now", Dialog::kGoOnVacationTo, "main", [](PickScene &s) { s.current = nullptr; });
    fill("no message to hide", purpose, "main", [](PickScene &s) { s.RemovePart(kNoLots); });
    fill("a large neighbour id", purpose, "island", [](PickScene &s) {
        s.d->mNeighborId = 0x12348001;
        s.trees[kMap] = true;
    });
    fill("the Sim's row is negative", Dialog::kTransferOwnLot, "main", [](PickScene &s) {
        s.simRow = 0x5555fffe;
        s.lots[3]->owner = -2;
        s.lots[4]->owner = 0xfffe;
    });
}

DIFF_TEST(PickLocation_CompareRows, 0x6e4e61)
{
    PickStands stands;
    PickScene s(ctx, 1, true);
    const auto original = ctx.Original<int8_t(__cdecl *)(uint32_t, uint32_t, uint32_t, uint32_t, bool)>(0x6e4e61);
    const char *const names[] = {"", "a", "A", "Lot b", "lot B", "lot bc", "zz", "\xe9t\xe9"};
    for (const char *const a : names) {
        for (const char *const b : names) {
            for (const bool ascending : {false, true}) {
                s.lots[0]->title.FromChar(a);
                s.lots[1]->title.FromChar(b);
                const uint32_t cells[] = {U(s.lots[0]->get()), U(s.lots[1]->get()), 0};
                for (const uint32_t cellA : cells) {
                    for (const uint32_t cellB : cells) {
                        ++ctx.cases;
                        const int theirs = original(cellA, cellB, 3, 4, ascending);
                        const int ours = Dialog::CompareRows(cellA, cellB, 3, 4, ascending);
                        if (theirs != ours) ctx.Fail("'%s' and '%s': %d, ours %d", a, b, theirs, ours);
                    }
                }
            }
        }
    }
    s.Finish(kDeletingDestructor);
    gLog.clear();
}

DIFF_TEST(PickLocation_IsFamilysLot, 0x6e4e94)
{
    PickStands stands;
    for (const int32_t owner : {-1, 0, 1, 5, 12, 13, 14, 79}) {
        for (const bool locked : {false, true}) {
            for (const bool hasFamily : {false, true}) {
                Both<PickScene>(ctx, "owner " + N(owner) + " locked " + N(locked) + " family " + N(hasFamily), [&](PickScene &s) {
                    s.lots[0]->owner = owner;
                    s.lotFlagsLocked = locked;
                    s.transitionLot = 21;
                    s.hasFamily = s.hasHomeFamily = hasFamily;
                    s.CallBool("IsFamilysLot", kIsFamilysLot, s.lots[0]->get());
                });
            }
        }
    }
}

DIFF_TEST(PickLocation_HobbyMembership, 0x6e3285)
{
    PickStands stands;
    const auto ask = [&](const std::string &what, uint32_t lotHobbies, Prepare prepare) {
        Both<PickScene>(ctx, what + " for " + Hex(lotHobbies), [&](PickScene &s) {
            s.lots[0]->hobbies = lotHobbies;
            prepare(s);
            s.CallBool("HasHobbyMembership", kHasHobbyMembership, 5, s.lots[0]->get(), s.Hood("hobby").place.get());
        });
    };
    for (uint32_t bit = 0; bit < 11; ++bit) ask("two hobbies", 1u << bit, Nothing);
    ask("two hobbies", 0, Nothing);
    ask("two hobbies", 0xfffffffd, Nothing);
    ask("no inventory", 0x3ff, [](PickScene &s) { s.Hood("hobby").inventory = nullptr; });
    ask("nothing in it", 0x3ff, [](PickScene &s) { s.SetTokens({}); });
    ask("no membership", 0x3ff, [](PickScene &s) { s.SetTokens({&s.otherToken, nullptr}); });
    ask("a membership of nothing", 0x3ff, [](PickScene &s) { s.hobbies.clear(); });
    ask("two memberships", 0x004, [](PickScene &s) {
        s.SetTokens({&s.token, &s.otherToken});
        s.otherToken.Answer(6, [] { return kMembership; });
    });

    Both<PickScene>(ctx, "the flag of each", [&](PickScene &s) {
        for (const uint32_t high : {0u, 0x5555u}) {
            for (uint32_t membership = 0; membership < 0x200; ++membership)
                Log(Hex(s.Call<uint32_t>(kHobbyLotFlag, high << 16 | membership)));
            for (const uint32_t membership : {0x7fffu, 0x80ccu, 0xffffu, 0x1ccu})
                Log(Hex(s.Call<uint32_t>(kHobbyLotFlag, high << 16 | membership)));
        }
    });
}

DIFF_TEST(PickLocation_HobbyLotFlag, 0x6e4d19)
{
    PickStands stands;
    int flags = 0;
    Both<PickScene>(ctx, "the hobbies", [&](PickScene &s) {
        for (uint32_t membership = 0xc0; membership < 0xe0; ++membership) {
            const uint32_t flag = s.Call<uint32_t>(kHobbyLotFlag, membership);
            flags += flag != 0;
            Log(Hex(flag));
        }
    });
    if (flags != 40) ctx.Fail("%d flags in four runs, not ten in each", flags);
}

DIFF_TEST(PersonOnLot_IsWitchNeighbor, 0x6e3399)
{
    PickStands stands;
    const auto ask = [&](const std::string &what, int32_t id, Prepare prepare) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            prepare(s);
            s.CallBool("IsWitchNeighbor", kIsWitchNeighbor, id);
        });
    };
    for (const uint32_t word : {0x0u, 0x400u, 0x3ffu, 0x800u, 0xffffu, 0xfbffu})
        ask("supernatural " + Hex(word), kTraveller, [=](PickScene &s) { s.supernatural = word; });
    ask("nobody known", 1000, [](PickScene &s) { s.supernatural = kWitchBit; });
    ask("not here", kTraveller, [](PickScene &s) { s.travellerIsHere = false; });
}

DIFF_TEST(PersonOnLot_FindPersonOnLot, 0x54a160)
{
    PickStands stands;
    const auto find = [&](const std::string &what, int32_t id, Prepare prepare) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            PickScene s(ctx, side, true);
            prepare(s);
            const void *found = side == 0 ? ctx.Original<void *(__cdecl *)(int32_t)>(0x54a160)(id) : FindPersonOnLot(id);
            Log("found " + Tag(found));
            s.Finish(kDeletingDestructor);
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, what, logs[0], logs[1]);
    };
    for (const int32_t id : {0, 12, kTraveller, 1000, -1}) find("neighbour " + N(id), id, Nothing);
    find("not here", kTraveller, [](PickScene &s) { s.travellerIsHere = false; });
    find("no globals", kTraveller, [](PickScene &s) { s.cells.Set(kCellGlobals, 0u); });
    find("no neighbours", kTraveller, [](PickScene &s) { s.globals.Answer(10, [] { return 0u; }); });
    find("no object table", kTraveller, [](PickScene &s) { s.hasObjects = false; });
}

DIFF_TEST(PersonOnLot_IsWitch, 0x54b420)
{
    PickStands stands;
    PickScene s(ctx, 1, true);
    const auto original = ctx.Original<bool(__cdecl *)(void *)>(0x54b420);
    for (uint32_t bit = 0; bit < 16; ++bit) {
        for (const uint32_t word : {1u << bit, 0xffffu & ~(1u << bit)}) {
            ++ctx.cases;
            s.supernatural = word;
            const bool theirs = original(s.travellerOnLot.get());
            const bool ours = IsWitch(s.travellerOnLot.As<ifaces::cITSPerson>());
            if (theirs != ours) ctx.Fail("data %x: %d, ours %d", word, theirs, ours);
        }
    }
    if (original(nullptr) != IsWitch(nullptr)) ctx.Fail("nobody");
    if (!gLog.empty()) ctx.Fail("asks for something else: %s", gLog[0].c_str());
    s.Finish(kDeletingDestructor);
    gLog.clear();
}

// ---- The player's choices ---------------------------------------------------------------------------------------------

DIFF_TEST(PickLocation_Command, 0x6e6056)
{
    PickStands stands;
    const auto send = [&](const std::string &what, WindowMessage message, Prepare prepare, bool hasWindow = true) {
        Both<PickScene>(ctx, what, [&](PickScene &s) {
            s.TakeWindows();
            s.Take(Dialog::kGoToLot);
            s.d->mNeighborhood = s.Hood("main").As<cITSNeighborhoodInfo>();
            for (HoodThing *hood : s.hoods) s.hoodList.rows.push_back({U(hood->get()), uint32_t(hood->number)});
            s.hoodList.selected = 0;
            s.hoodList.top = 1;
            s.lotList.rows = {{0, 0}, {U(s.lots[3]->get()), 4}, {U(s.lots[4]->get()), 5}};
            s.d->mLot = s.lots[0]->As<cITSLotInfo>();
            prepare(s);
            WindowMessage copy = message;
            s.CallBool("command", kOnCommand, hasWindow ? s.window.get() : nullptr, &copy);
        });
    };
    const auto message = [](uint32_t what, uint32_t id, int32_t row) {
        return Message(WindowMessage::kCommand, what, id, static_cast<uint32_t>(row));
    };
    const uint32_t kSelected = cTSWinListBox::kNotifySelectionChanged, kClicked = cTSWinListBox::kNotifyLeftClick;
    for (const uint32_t id : {uint32_t(Dialog::kButtonAccept), uint32_t(Dialog::kButtonCancel), 0u, 0xaaabu, 0x3001u}) {
        send("button " + Hex(id), message(Dialog::kCommandButtonClick, id, 0), Nothing);
        send("button without a window " + Hex(id), message(Dialog::kCommandButtonClick, id, 0), Nothing, false);
    }
    send("another command", message(0x1234, Dialog::kLotListBox, 0), Nothing);
    for (const int32_t row : {-1, 0, 1, 2, 3, 50}) {
        for (const char *const where : {"main", "hobby", "witches", "island"}) {
            const auto there = [=](PickScene &s) { s.d->mNeighborhood = s.Hood(where).As<cITSNeighborhoodInfo>(); };
            send("lot row " + N(row) + " of " + where, message(kSelected, Dialog::kLotListBox, row), there);
        }
    }
    send("a lot row of another list", message(kSelected, Dialog::kNeighborhoodListBox, 1), Nothing);
    send("a click on a lot", message(kClicked, Dialog::kLotListBox, 1), Nothing);
    send("a lot row without a list", message(kSelected, Dialog::kLotListBox, 1), [](PickScene &s) { s.d->mLotList = nullptr; });
    for (int32_t row = -1; row < 13; ++row) {
        for (const uint32_t top : {0u, 1u, 4u}) {
            if (row >= 0 && top != 1) continue;
            for (const char *const where : {"main", "hobby", "witches"}) {
                send("neighbourhood row " + N(row) + " below " + N(int32_t(top)) + " after " + where,
                     message(kClicked, Dialog::kNeighborhoodListBox, row), [=](PickScene &s) {
                         s.hoodList.top = top;
                         s.d->mNeighborhood = s.Hood(where).As<cITSNeighborhoodInfo>();
                     });
            }
        }
    }
    send("the first neighbourhood", message(kClicked, Dialog::kNeighborhoodListBox, 1),
         [](PickScene &s) { s.d->mNeighborhood = nullptr; });
    send("the same without a list of lots", message(kClicked, Dialog::kNeighborhoodListBox, 0),
         [](PickScene &s) { s.d->mLotList = nullptr; });
    send("another without a list of lots", message(kClicked, Dialog::kNeighborhoodListBox, 1),
         [](PickScene &s) { s.d->mLotList = nullptr; });
    send("a neighbourhood without a list", message(kClicked, Dialog::kNeighborhoodListBox, 1),
         [](PickScene &s) { s.d->mNeighborhoodList = nullptr; });
    // The click itself (slot 25), which the command above only reaches with its own message.
    for (const uint32_t id : {uint32_t(Dialog::kButtonAccept), uint32_t(Dialog::kButtonCancel), 0x7000u}) {
        Both<PickScene>(ctx, "click " + Hex(id), [&](PickScene &s) {
            s.TakeWindows();
            s.Take(Dialog::kGoToLot);
            WindowMessage click = message(0, id, 0);
            s.CallBool("click", kOnButtonClick, s.window.get(), &click);
            s.CallBool("no window", kOnButtonClick, static_cast<void *>(nullptr), &click);
        });
    }
}

DIFF_TEST(PickLocation_AcceptLocation, 0x6e4f59)
{
    PickStands stands;
    const auto accept = [&](const std::string &what, uint32_t purpose, Prepare prepare) {
        Both<PickScene>(ctx, what + " for " + Hex(purpose), [&](PickScene &s) {
            s.TakeWindows();
            s.Take(purpose);
            s.d->mNeighborhood = s.Hood("main").As<cITSNeighborhoodInfo>();
            s.lotList.rows = {{0, 0}, {U(s.lots[3]->get()), 4}};
            prepare(s);
            s.CallBool("AcceptLocation", kAcceptLocation);
        });
    };
    for (const uint32_t purpose : kPurposes) {
        for (const int lot : {2, 4, 6, -1}) { // for sale, with an owner, an apartment, none
            for (const int tenant : {0, 1, 2}) {
                accept("lot " + N(lot) + " tenant " + N(tenant), purpose, [=](PickScene &s) {
                    if (lot >= 0) s.d->mLot = s.lots[static_cast<size_t>(lot)]->As<cITSLotInfo>();
                    if (tenant > 0) s.tenants[lot + 1] = tenant == 1 ? &s.family : &s.otherFamily;
                });
            }
        }
        for (const char *const where : {"main", "island"}) {
            const auto there = [=](PickScene &s) { s.d->mNeighborhood = s.Hood(where).As<cITSNeighborhoodInfo>(); };
            accept(std::string("no lots of ") + where, purpose, [=](PickScene &s) {
                there(s);
                s.lotList.rows.clear();
            });
            accept(std::string("apartments of ") + where, purpose, [=](PickScene &s) {
                there(s);
                s.lotList.rows = {{0, 0}, {U(s.lots[6]->get()), 7}, {U(s.lots[10]->get()), 11}};
            });
            accept(std::string("the last is no apartment of ") + where, purpose, [=](PickScene &s) {
                there(s);
                s.lotList.rows = {{U(s.lots[6]->get()), 7}, {0, 0}, {U(s.lots[3]->get()), 4}};
            });
        }
        accept("no neighbourhood", purpose, [](PickScene &s) { s.d->mNeighborhood = nullptr; });
        accept("a lot but no neighbourhood", purpose, [](PickScene &s) {
            s.d->mNeighborhood = nullptr;
            s.d->mLot = s.lots[2]->As<cITSLotInfo>();
        });
        accept("no list", purpose, [](PickScene &s) { s.d->mLotList = nullptr; });
        accept("no window", purpose, [](PickScene &s) { s.d->mWindow = nullptr; });
        accept("no target", purpose, [](PickScene &s) { s.d->mTarget = nullptr; });
    }
    accept("an apartment without a family", Dialog::kGoToLot, [](PickScene &s) {
        s.d->mLot = s.lots[6]->As<cITSLotInfo>();
        s.hasFamily = false;
    });
}

// ---- The whole dialog -------------------------------------------------------------------------------------------------

// Worlds and players at random: the dialog is bound, filled, clicked through and accepted.
DIFF_TEST(PickLocation_Played, 0x6e59f6)
{
    PickStands stands;
    int lotsChosen = 0, hoodsChosen = 0, accepted = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        Both<PickScene>(ctx, "played " + std::to_string(seed), [&](PickScene &s) {
            std::mt19937 random(seed);
            const auto chance = [&](uint32_t of) { return random() % of == 0; };
            s.AddWindows();
            s.Take(kPurposes[random() % std::size(kPurposes)]);
            if (chance(4)) s.d->mNeighborId = 0;
            if (chance(3)) s.d->mKindFilter = 1 + random() % 6;
            for (LotThing *lot : s.lots) {
                if (chance(3)) lot->type = random() % 11;
                if (chance(3)) lot->owner = int32_t(random() % 4) + 11;
                if (chance(5)) lot->flags ^= kApartment;
                if (chance(3)) s.tenants[lot->number] = chance(2) ? &s.family : &s.otherFamily;
            }
            for (HoodThing *hood : s.hoods) {
                if (chance(6)) hood->kind = 1 + random() % 7;
                if (chance(6)) hood->flags = random() % 16;
                hood->at = int32_t(random() % 4) - 1;
            }
            s.current = s.hoods[random() % s.hoods.size()];
            s.currentLot = s.lots[random() % s.lots.size()];
            s.runningLot = s.currentLot->number;
            s.lotFlagsLocked = chance(3);
            s.transitionFrom = 1 + int32_t(random() % s.hoods.size());
            s.transitionLot = 1 + int32_t(random() % s.lots.size());
            s.vacationLot = chance(2) ? 13 : 0;
            s.options = random() % 2 * kUniversities | random() % 2 * kHobbyLots;
            s.supernatural = random() & 0xffff;
            s.trees["CT - Has Secret Hobby Membership?"] = chance(2);
            s.trees["Vacation - Is Secret Lot Map in Sim's Inventory?"] = chance(2);
            WindowMessage message = Message(5);
            s.CallBool("take", kOnGenMessage5, s.window.get(), &message);
            for (int i = 0; i < 12; ++i) {
                const bool lot = chance(2);
                ListThing &list = lot ? s.lotList : s.hoodList;
                if (list.rows.empty()) continue;
                const auto row = static_cast<int32_t>(random() % list.rows.size());
                list.selected = row;
                (lot ? lotsChosen : hoodsChosen)++;
                message = Message(WindowMessage::kCommand,
                                  lot ? cTSWinListBox::kNotifySelectionChanged : cTSWinListBox::kNotifyLeftClick,
                                  lot ? Dialog::kLotListBox : Dialog::kNeighborhoodListBox, static_cast<uint32_t>(row));
                s.CallBool("choose", kOnCommand, s.window.get(), &message);
                if (!chance(3)) continue;
                s.d->mState = 1;
                s.CallBool("accept", kAcceptLocation);
                (s.d->mState == 1 ? refused : accepted)++;
            }
            message = Message(6);
            s.CallBool("let go", kOnGenMessage6, s.window.get(), &message);
        });
    }
    fuzz::RequireOccurred(ctx, "lots chosen", lotsChosen);
    fuzz::RequireOccurred(ctx, "neighbourhoods chosen", hoodsChosen);
    fuzz::RequireOccurred(ctx, "accepted", accepted);
    fuzz::RequireOccurred(ctx, "refused", refused);
}

} // namespace pickdlg
