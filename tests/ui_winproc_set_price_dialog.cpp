// Differential tests for cTSWinProcSetPriceDialog (lane 261223zb; src/ui/cTSWinProcSetPriceDialog.h): every slot of its own
// on both faces, the constructor, the destructors, the factory and its helpers. tests/ui_sim_dialog_fx.h says how a case
// runs; the fixture's stand-ins are functions of other classes that are ours and tested elsewhere.
//
// Getters without an effect are not logged, and AddRef and Release are compared as net counts (in order only by the lifetime
// test). Bool arguments are 0 or 1.
//
// Narrowings:
//  - Show (0x6ee979): the original asks for the main window three times (0x6ee9d3, 0x6ee9e0, 0x6ee9ed), ours once.
//  - OnGenMessage5 (0x6eebac): the original asks for the thumbnail service in each branch (0x6eed40), ours before them.
//  - The constructor (0x6eddbe): it leaves mPriceKind (+0x50) as the block had it (it goes from +0x4c, 0x6ede09, to +0x54,
//    0x6ede0f), ours sets it to 1. The fixture sets it on the original's side.
//  - UpdateControls (0x6ee709): the original hands over junk above a flag's low byte (0x6ee71c); compared by the low byte.
// Preconditions (the original reads through these unchecked, at the address given):
//  - AdjustPrice (0x6ee8fe): a text edit (0x6ee950).
//  - ApplyPrice (0x6ee41a): a text edit for a typed price (0x6ee499), and a target (0x6ee55c).
//  - LoadPrice (0x6ee054): a target (0x6ee07b).
//  - SelectPage (0x6ee681): a window (0x6ee692).
//  - UpdateControls (0x6ee709): a window (0x6ee72d).
//  - OnGenMessage5 (0x6eebac): the UI services for a picture (0x6eed40).

#include "ui_dialog_previews_fx.h"

#include "simantics/BconTable.h"
#include "simantics/cTSBehavior.h"
#include "ts/DataTableValue.h"
#include "ts/cTSObject.h"
#include "ui/cTSWinProcSetPriceDialog.h"
#include "ui/cTSWinSceneGraph.h"

namespace set_price_test {

using namespace simdlg;
using Dialog = cTSWinProcSetPriceDialog;
using A = cTSWinProcSetPriceDialogAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSetPriceDialog+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSetPriceDialog+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kQueryInterface{0x6ee626, 0, 0, Code(&A::QueryInterface)};
const Entry kDoWinProcMessage{0x6edf01, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x6ededa, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x6eebac, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnCommand{0x6eef07, 0, 13, Code(&A::OnCommand)};
const Entry kLoadPrice{0x6ee054, 0, 25, Code(&A::LoadPrice)};
const Entry kChoosePage{0x6ee2d7, 0, 26, Code(&A::ChoosePage)};
const Entry kOnButtonClick{0x6eee5a, 0, 27, Code(&A::OnButtonClick)};
const Entry kApplyPrice{0x6ee41a, 0, 28, Code(&A::ApplyPrice)};
const Entry kUpdateControls{0x6ee709, 0, 30, Code(&A::UpdateControls)};
const Entry kLoadWindow{0x6ee2f5, 0, 31, Code(&A::LoadWindow)};
const Entry kSetTarget{0x6ee675, 8, 5, Code(&A::SetTarget)};
const Entry kBind{0x6ee812, 8, 6, Code(&A::Bind)};
const Entry kShow{0x6ee979, 8, 8, Code(&A::Show)};
const Entry kAccept{0x6edef9, 8, 9, Code(&A::MarkClosed)};
const Entry kMarkClosed{0x6edef9, 8, 10, Code(&A::MarkClosed)};
const Entry kGetName{0x6edffa, 8, 11, Code(&A::GetName)};
const Entry kSelectPage{0x6ee681, 0, -1, Code(&A::SelectPage)};
const Entry kSelectLevel{0x6ee7df, 0, -1, Code(&A::SelectLevel)};
const Entry kSetPrice{0x6ee87f, 0, -1, Code(&A::SetPrice)};
const Entry kSetLevelPrice{0x6ee8a6, 0, -1, Code(&A::SetLevelPrice)};
const Entry kAdjustPrice{0x6ee8fe, 0, -1, Code(&A::AdjustPrice)};
const Entry kSetButton{0x6eeabb, 0, -1, Code(&A::SetButton)};
const Entry kUpdateAcceptButton{0x6eeb76, 0, -1, Code(&A::UpdateAcceptButton)};

constexpr uint32_t kSimGuid = 0x4a4d1e;

cRZString *__cdecl StandMoney(int32_t amount)
{
    difftest::NotCounted notCounted;
    static cRZString text;
    text.FromChar(("$" + N(amount)).c_str());
    return &text;
}

struct PriceStands : Stands {
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &StandMoney};
};

std::string Show(const DataTableValue &value)
{
    uint32_t words[2];
    std::memcpy(words, &value, sizeof words);
    return N(int32_t(value.GetKind())) + ":" + Hex(words[1]);
}

struct PriceScene : Scene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    ThumbnailServices ui{*this};
    // fakes: cTSObject (the target and the priced object), cITSObjectSelector, cITSBehavior, BconTable, cITSDataTables,
    // GscObjectTable, cITSObjectHandle
    Thing target{"target"}, priced{"priced"}, info{"info"}, behavior{"behavior"}, constants{"constants"}, tables{"tables"},
        objects{"objects"}, handle{"handle"};
    WindowThing customPage{"customPage", Dialog::kPageWithCustomPrice}, unusedPage{"unusedPage", Dialog::kPageUnused},
        levelsPage{"levelsPage", Dialog::kPageLevelsOnly};
    LabelThing priceText{"priceText", Dialog::kPriceText};
    EditThing priceEdit{"priceEdit", Dialog::kPriceEdit};
    PictureThing frame{"frame", Dialog::kPicture};
    WindowThing accept{"accept", Dialog::kAcceptButton};

    bool hasObjects = true, hasObject = true, hasTables = true, hasBehavior = true, hasConstants = true;
    int32_t kind = 0;
    std::map<uint32_t, uint32_t> arguments{{0, 1}, {1, 1}};
    std::map<int32_t, DataTableValue> shopTable;
    std::vector<int16_t> levels{-50, -30, -10, 0, 25, 50, 75};

    PriceScene(difftest::Context &context, int whichSide, bool directRoute) : Scene(context, whichSide, directRoute)
    {
        for (Thing *t : {&target, &priced, &info, &behavior, &constants, &tables, &objects, &handle,
                         static_cast<Thing *>(&priceText), static_cast<Thing *>(&priceEdit), static_cast<Thing *>(&frame)})
            Know(*t);
        for (WindowThing *w : {&customPage, &unusedPage, &levelsPage, &frame.window, &accept}) Know(*w);
        SetObjects();
        Build(Dialog::kSize, 0x6eddbe, cTSWinProcSetPriceDialog_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mPriceKind = DataTableValue::kInt; // what the original's constructor leaves unset
    }

    void SetObjects()
    {
        shopTable[1].SetInt(150);
        shopTable[2].SetInt(200);
        globals.Answer(26, [this] { return hasObjects ? U(objects.get()) : 0u; });
        objects.Do(29, 1, [this](const uint32_t *a) {
            Log("objects.FindObject(" + N(int32_t(a[0])) + ")");
            return hasObject ? U(priced.get()) : 0u;
        });
        handle.Answer(12, [] { return 0x5555fffeu; }); // -2
        target.Do(19, 1, [this](const uint32_t *a) { return 0x33330000u | arguments[a[0]]; });
        target.Say(20, "SetArgument", "dx");
        priced.Answer(61, [this] { return U(info.get()); });
        priced.Answer(98, [this] { return static_cast<uint32_t>(kind); });
        priced.PutPastTheEnd(307, reinterpret_cast<void *>(&GetDataTables));
        info.Answer(18, [this] { return hasBehavior ? U(behavior.get()) : 0u; });
        info.Answer(28, [] { return kSimGuid; });
        behavior.Do(29, 3, [this](const uint32_t *a) {
            Log("behavior.GetConstants(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (hasConstants) constants.HandOut(a[2]);
            return Al(hasConstants);
        });
        constants.Do(11, 1, [this](const uint32_t *a) {
            if (a[0] >= levels.size()) Log("constants.GetValue(" + N(int32_t(a[0])) + ")");
            return a[0] < levels.size() ? 0x44440000u | static_cast<uint16_t>(levels[a[0]]) : 0x44440000u;
        });
        tables.Do(26, 3, [this](const uint32_t *a) {
            const auto &key = *reinterpret_cast<const DataTableValue *>(a[1]);
            Log("tables.GetValue(" + N(int32_t(a[0])) + "," + Show(key) + ")");
            const auto found = shopTable.find(key.AsInt());
            if (found == shopTable.end()) return Al(false);
            *reinterpret_cast<DataTableValue *>(a[2]) = found->second;
            return Al(true);
        });
        tables.Do(27, 3, [](const uint32_t *a) {
            Log("tables.SetValue(" + N(int32_t(a[0])) + "," + Show(*reinterpret_cast<const DataTableValue *>(a[1])) + "," +
                Show(*reinterpret_cast<const DataTableValue *>(a[2])) + ")");
            return 1u;
        });
    }
    static void *__fastcall GetDataTables(void *)
    {
        auto *scene = static_cast<PriceScene *>(gScene);
        return scene->hasTables ? scene->tables.get() : nullptr;
    }

    std::string Running() override { return "busy=" + N(d->mBusy) + " state=" + N(int32_t(d->mState)); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "window=" + Tag(d->mWindow.Get()) + " page=" + Tag(d->mPage.Get()) + " text=" + Tag(d->mPriceText.Get()) +
            " edit=" + Tag(d->mPriceEdit.Get()) + " target=" + Tag(d->mTarget.Get()) + " object=" + Tag(d->mObject.Get()));
        std::string multipliers;
        for (const float m : d->mMultipliers) multipliers += " " + Hex(FloatWord(m));
        Log(at + "levels" + multipliers);
        Log(at + "busy=" + N(d->mBusy) + " selection=" + N(int32_t(d->mSelection)) + "/" + N(int32_t(d->mLastLevel)) +
            " base=" + N(d->mBasePrice) + " price=" + N(d->mPrice) + " custom=" + N(d->mAllowsCustomPrice) + " stores=" +
            N(d->mStoresPrice) + " kind=" + Hex(d->mPriceKind) + " state=" + Hex(d->mState) + " picture=" +
            Hex(d->mPictureKind));
    }

    // ---- common set-ups

    void TakeWindow()
    {
        KeepFlags(accept, 0);
        window.children[Dialog::kAcceptButton] = &accept;
        d->mWindow = window.As<ifaces::cIGZWin>();
    }
    void TakeText() { d->mPriceText = priceText.As<cIGZWinText>(); }
    void TakeEdit() { d->mPriceEdit = priceEdit.As<cIGZWinTextEdit>(); }
    void TakeObjects()
    {
        d->mTarget = target.As<cITSObject>();
        d->mObject = priced.As<cITSObject>();
    }
    void TakeAll()
    {
        TakeWindow();
        d->mPage = customPage.As<ifaces::cIGZWin>();
        TakeText();
        TakeEdit();
        TakeObjects();
    }
    void AddPages()
    {
        for (WindowThing *page : {&customPage, &unusedPage, &levelsPage}) {
            KeepFlags(*page, page == &unusedPage ? 1 : 0);
            window.children[page->id] = page;
        }
        frame.window.area = {5, 6, 105, 86};
        for (WindowThing *page : {&customPage, &levelsPage}) {
            page->parts[{Dialog::kPriceText, cIGZWinText::kIID}] = &priceText;
            page->parts[{Dialog::kPriceEdit, cIGZWinTextEdit::kIID}] = &priceEdit;
            page->parts[{Dialog::kPicture, cIGZWinBitmap::kIID}] = &frame;
        }
    }
    void AddControl(WindowThing &page, const std::string &name, uint32_t id, bool visible)
    {
        KeepFlags(NewWindow(name, id, page), visible ? 1 : 0);
    }
    ButtonThing &AddButton(WindowThing &page, const std::string &name, uint32_t id, uint32_t type = 3)
    {
        ButtonThing &button = NewButton(name, id);
        KeepType(button, type);
        page.parts[{id, cIGZWinBtn::kIID}] = &button;
        return button;
    }
    void AddLevelControls(WindowThing &page)
    {
        AddControl(page, "price", Dialog::kPriceText, false);
        AddControl(page, "levelControls", Dialog::kLevelControls, true);
        AddControl(page, "customControls", Dialog::kCustomControls, false);
        AddControl(page, "customLabel", Dialog::kCustomLabel, true);
        AddButton(page, "customToggle", Dialog::kCustomToggleButton);
        for (uint32_t level = 0; level <= 8; ++level) {
            const std::string number = N(int32_t(level));
            if (level < 8) AddControl(page, "label" + number, Dialog::kLevelLabels + level, level % 2 == 0);
            AddControl(page, "marker" + number, Dialog::kLevelMarkers + level, level % 3 == 0);
            AddButton(page, "level" + number, Dialog::kLevelButtons + level, 2 + level % 2);
        }
    }
};

using Prepare = std::function<void(PriceScene &)>;

DIFF_TEST(SetPrice_Lifetime, 0x6eddbe)
{
    PriceStands stands;
    Both<PriceScene>(ctx, "constructed", [&](PriceScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
        if (s.d->mPriceKind != DataTableValue::kInt) ctx.Fail("ours leaves the price kind unset");
    });
    DestroyedEitherWay<PriceScene>(ctx, 0x6ede38, cTSWinProcSetPriceDialog_Destructor, kDeletingDestructor,
                                   [](PriceScene &s) { s.TakeAll(); });
    DestroyedEitherWay<PriceScene>(ctx, 0x6ede38, cTSWinProcSetPriceDialog_Destructor, kDeletingDestructor,
                                   [](PriceScene &) {});
}

DIFF_TEST(SetPrice_Create, 0x6edfb7)
{
    PriceStands stands;
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        gLog.clear();
        PriceScene s(ctx, side, false);
        cITSWinProcSetPriceDialog *face =
            side == 0 ? ctx.Original<cITSWinProcSetPriceDialog *(__cdecl *)()>(0x6edfb7)() : Dialog::Create();
        void *made = reinterpret_cast<uint8_t *>(face) - 8;
        Log(N(int32_t(_msize(made))) + " bytes, refs " + N(int32_t(vtpair::WordAt(made, 4))) + " table " +
            N(vtpair::IsTableOf(vtpair::WordAt(made, 8), side == 0 ? vtpair::Side::Original : vtpair::Side::Ours,
                                Dialog::kOriginalFaceVTable)));
        Log("object face +" + N(int32_t(U(face->AsObjectDialog()) - U(made))) + " state " + N(int32_t(face->GetState())));
        cc_test::CallSlot<void *>(made, 5, 1u);
        s.Finish(kDeletingDestructor);
        logs[side] = gLog;
    }
    gLog.clear();
    SameLogs(ctx, "created", logs[0], logs[1]);
}

DIFF_TEST(SetPrice_QueryInterface, 0x6ee626)
{
    PriceStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSObjectDialog::kIID, cITSWinProcSetPriceDialog::kIID, 0xdeadbeefu}) {
        Both<PriceScene>(ctx, "iid " + Hex(iid), [&](PriceScene &s) {
            void *out = &s;
            s.CallBool("QueryInterface", kQueryInterface, iid, &out);
            Log(out == &s ? "untouched" : Tag(out));
            s.CallBool("no out", kQueryInterface, iid, static_cast<void **>(nullptr));
            out = &s;
            const bool found = cc_test::CallSlot<bool>(s.Face(8), 0, iid, &out);
            Log("face " + N(found) + (out == &s ? "untouched" : Tag(out)));
            for (const unsigned slot : {1u, 1u, 2u}) Log("refs " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), slot)));
            s.Dump("asked");
            const uint32_t one = 1;
            std::memcpy(static_cast<uint8_t *>(s.object) + 4, &one, 4); // back, for the destructor
        });
    }
}

DIFF_TEST(SetPrice_ObjectDialogFace, 0x6ee675)
{
    PriceStands stands;
    const auto face = [](PriceScene &s) {
        Log("state " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 7)) + " target " +
            Tag(cc_test::CallSlot<void *>(s.Face(8), 12)) + " face " + Tag(cc_test::CallSlot<void *>(s.Face(8), 13)));
    };
    Both<PriceScene>(ctx, "face", [&](PriceScene &s) {
        face(s);
        cc_test::CallSlot<void>(s.Face(8), 3, 7u); // two nops
        cc_test::CallSlot<void>(s.Face(8), 4, 7u);
        cc_test::CallSlot<void>(s.object, 29); // CancelPrice, a nop too
        s.d->mState = 3;
        s.CallVoid("SetTarget", kSetTarget, U(s.target.get()));
        face(s);
        s.CallVoid("Accept", kAccept);
        face(s);
        s.d->mState = 3;
        s.CallVoid("MarkClosed", kMarkClosed);
        face(s);
        s.CallVoid("SetTarget", kSetTarget, 0u);
        face(s);
    });
}

DIFF_TEST(SetPrice_GetName, 0x6edffa)
{
    PriceStands stands;
    SameName<PriceScene>(ctx, kGetName, 0x10ddaa4, 0x10ddac4);
}

DIFF_TEST(SetPrice_Bind, 0x6ee812)
{
    PriceStands stands;
    const auto bind = [&](const std::string &what, uint8_t flags, Prepare prepare, bool withHandle = true) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            uint8_t parameters[16];
            std::memset(parameters, 0xff, sizeof parameters);
            parameters[0xb] = flags;
            s.d->mTarget = s.target.As<cITSObject>();
            s.d->mState = 3;
            prepare(s);
            s.CallVoid("Bind", kBind, withHandle ? s.handle.get() : nullptr, static_cast<const void *>(parameters));
        });
    };
    for (const uint8_t flags : {uint8_t(0), uint8_t(0x0a), uint8_t(0xf1), uint8_t(0xff)}) {
        bind("flags " + N(flags), flags, [](PriceScene &) {});
    }
    bind("no target", 0x0a, [](PriceScene &s) { s.d->mTarget = nullptr; });
    bind("no handle", 0x0a, [](PriceScene &) {}, false);
    bind("no object table", 0x0a, [](PriceScene &s) { s.hasObjects = false; });
    bind("no object", 0x0a, [](PriceScene &s) { s.hasObject = false; });
    bind("another object before", 0x0a, [](PriceScene &s) { s.d->mObject = s.target.As<cITSObject>(); });
    bind("no globals", 0x0a, [](PriceScene &s) {
        s.cells.Set(kCellGlobals, 0u);
        s.framework.Do(5, 3, [](const uint32_t *) { return Al(false); });
    });
}

DIFF_TEST(SetPrice_LoadPrice, 0x6ee054)
{
    PriceStands stands;
    const auto load = [&](const std::string &what, Prepare prepare) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.TakeWindow();
            s.TakeObjects();
            prepare(s);
            s.CallVoid("LoadPrice", kLoadPrice);
        });
    };
    // Prices of all levels, of none, and near one.
    for (const int32_t price : {100, 140, 180, 200, 250, 300, 350, 0, 99, 101, 351, -100}) {
        for (const uint32_t custom : {0u, 1u, 2u}) {
            load("price " + N(price) + " custom " + N(int32_t(custom)), [&](PriceScene &s) {
                s.shopTable[1].SetInt(price);
                s.arguments = {{0, custom}, {1, custom == 1 ? 0u : 1u}};
            });
        }
    }
    load("arguments that are not flags", [](PriceScene &s) { s.arguments = {{0, 2}, {1, 2}}; });
    load("no level, after another", [](PriceScene &s) {
        s.shopTable[1].SetInt(99);
        s.arguments = {{0, 0}, {1, 1}};
        s.d->mLastLevel = 2;
    });
    // Halves go to the even neighbour.
    for (const int32_t base : {1, 3, 5, 7, 9, -3, 100001}) {
        load("base " + N(base), [&](PriceScene &s) {
            s.shopTable[2].SetInt(base);
            s.arguments[0] = 0;
            s.levels = {50, -50, 150, 50, -50, -50, -50};
        });
    }
    load("a level twice", [](PriceScene &s) {
        s.shopTable[1].SetInt(200);
        s.levels = {25, 0, 0, 0, 0, 0, 0};
    });
    load("a float price", [](PriceScene &s) { s.shopTable[1].SetFloat(149.6f); });
    load("an unsigned price", [](PriceScene &s) {
        s.shopTable[1].SetUint(250);
        s.shopTable[2].SetFloat(200.4f);
    });
    load("no price", [](PriceScene &s) {
        s.shopTable.erase(1);
        s.d->mPrice = 100;
    });
    load("no base price", [](PriceScene &s) {
        s.shopTable.erase(2);
        s.d->mBasePrice = 100;
    });
    load("no constants", [](PriceScene &s) { s.hasConstants = false; });
    load("no behaviour", [](PriceScene &s) { s.hasBehavior = false; });
    load("no tables", [](PriceScene &s) {
        s.hasTables = false;
        s.d->mSelection = 2;
        s.arguments = {{0, 0}, {1, 0}};
    });
    load("no object", [](PriceScene &s) {
        s.d->mObject = nullptr;
        s.arguments = {{0, 0}, {1, 0}};
    });
    load("no window", [](PriceScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(SetPrice_ApplyPrice, 0x6ee41a)
{
    PriceStands stands;
    const auto apply = [&](const std::string &what, Prepare prepare) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.TakeAll();
            s.d->mPrice = 1234567;
            s.priceEdit.text = "54321";
            prepare(s);
            s.CallVoid("ApplyPrice", kApplyPrice);
        });
    };
    for (const uint32_t kind : {0u, 1u, 2u, 3u}) {
        for (const uint32_t selection : {3u, 8u}) {
            apply("kind " + N(int32_t(kind)) + " selection " + N(int32_t(selection)), [&](PriceScene &s) {
                s.d->mPriceKind = kind;
                s.d->mSelection = selection;
            });
        }
    }
    for (const char *text : {"", "12", "-20001", "999999999", "abc"}) {
        apply(std::string("typed ") + text, [&](PriceScene &s) {
            s.d->mSelection = 8;
            s.priceEdit.text = text;
        });
    }
    for (const uint32_t selection : {1u, 4u, 7u}) {
        apply("the constant of " + N(int32_t(selection)), [&](PriceScene &s) {
            s.d->mStoresPrice = false;
            s.d->mSelection = selection;
        });
    }
    apply("no constants", [](PriceScene &s) {
        s.d->mStoresPrice = false;
        s.hasConstants = false;
    });
    apply("no behaviour", [](PriceScene &s) {
        s.d->mStoresPrice = false;
        s.hasBehavior = false;
    });
    apply("no tables", [](PriceScene &s) { s.hasTables = false; });
    apply("no object", [](PriceScene &s) { s.d->mObject = nullptr; });
}

DIFF_TEST(SetPrice_FillWindow, 0x6eebac)
{
    PriceStands stands;
    const auto fill = [&](const std::string &what, Prepare prepare, bool withWindow = true) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.AddPages();
            s.TakeObjects();
            s.d->mPrice = 175;
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.window.get() : nullptr, &message);
            s.Dump("filled");
            Log("closed " + N(cc_test::CallSlot<bool>(s.object, 7, s.window.get(), &message)));
        });
    };
    for (const int32_t kind : {0, 2}) {
        for (const uint32_t picture : {0u, 5u, 6u}) {
            for (const bool found : {true, false}) {
                fill("kind " + N(kind) + " picture " + N(int32_t(picture)) + (found ? "" : " missing"), [&](PriceScene &s) {
                    s.kind = kind;
                    s.d->mPictureKind = picture;
                    s.ui.found = found;
                });
            }
        }
    }
    fill("levels only", [](PriceScene &s) { s.d->mAllowsCustomPrice = false; });
    fill("no pages", [](PriceScene &s) { s.window.children.clear(); });
    fill("an empty page", [](PriceScene &s) { s.customPage.parts.clear(); });
    fill("another page's controls before", [](PriceScene &s) {
        s.customPage.parts.clear();
        s.TakeText();
        s.TakeEdit();
    });
    fill("nothing priced", [](PriceScene &s) { s.d->mObject = nullptr; });
    fill("no window", [](PriceScene &s) { s.TakeWindow(); }, false);
}

DIFF_TEST(SetPrice_TypedText, 0x6edf01)
{
    PriceStands stands;
    for (const char *text : {"", "0", "7", "1200", "12a", "-5", "1/2", "1:2", " 5", "0099"}) {
        Both<PriceScene>(ctx, std::string("typed '") + text + "'", [&](PriceScene &s) {
            s.TakeAll();
            s.d->mPrice = 33;
            s.priceEdit.text = text;
            WindowMessage message = Message(Dialog::kMessageTextChanged, U(s.priceEdit.get()), 7, 8);
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
        });
    }
    Both<PriceScene>(ctx, "other messages", [&](PriceScene &s) {
        s.TakeAll();
        s.priceEdit.text = "44";
        WindowMessage message = Message(Dialog::kMessageTextChanged, U(s.priceText.get()));
        s.CallBool("another edit", kDoWinProcMessage, s.window.get(), &message);
        message = Message(Dialog::kMessageTextChanged + 1, U(s.priceEdit.get()));
        s.CallBool("another message", kDoWinProcMessage, s.window.get(), &message);
        message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kRaiseButton);
        s.CallBool("a command", kDoWinProcMessage, s.window.get(), &message);
    });
}

DIFF_TEST(SetPrice_IsAllDigits, 0x6ee3e5)
{
    const auto original = ctx.Original<bool(__cdecl *)(const cRZString *)>(0x6ee3e5);
    for (int c = 1; c < 256; ++c) {
        for (const char *around : {"", "5"}) {
            const cRZString text((std::string(around) + static_cast<char>(c) + around).c_str());
            ++ctx.cases;
            if (original(&text) != Dialog::IsAllDigits(text)) ctx.Fail("digits: character %d differs", c);
        }
    }
    const cRZString empty;
    ++ctx.cases;
    if (original(&empty) != Dialog::IsAllDigits(empty)) ctx.Fail("digits: the empty text differs");
}

DIFF_TEST(SetPrice_Commands, 0x6eee5a)
{
    PriceStands stands;
    const auto click = [&](const std::string &what, uint32_t button, Prepare prepare, bool withWindow = true) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.TakeAll();
            s.d->mBasePrice = 100;
            s.d->mPrice = 100;
            s.d->mMultipliers[2] = 0.5f;
            s.AddLevelControls(s.customPage);
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, button);
            void *const window = withWindow ? s.window.get() : nullptr;
            s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
            s.CallBool("OnCommand", kOnCommand, window, &message);
            message.param1 ^= 1;
            s.CallBool("another command", kOnCommand, window, &message);
        });
    };
    for (const uint32_t button :
         {0xa0009u, 0xa000au, 0xa000bu, 0xaa050u, 0xaa051u, 0xaa052u, 0xaa053u, 0xacb50200u, 0xacb50201u, 0xacb50208u,
          0xacb50209u, 0xa0fffu, 0xa1000u, 0xa1001u, 0xa1003u, 0xa1007u, 0xa1008u, 0xa1009u, 0u}) {
        click("button " + Hex(button), button, [](PriceScene &) {});
    }
    click("back to a level", Dialog::kCustomToggleButton, [](PriceScene &s) {
        s.d->mSelection = 8;
        s.d->mLastLevel = 6;
    });
    click("never below nothing", Dialog::kLowerButton, [](PriceScene &s) { s.d->mPrice = 1; });
    click("no window", Dialog::kAcceptButton, [](PriceScene &) {}, false);
}

DIFF_TEST(SetPrice_Controls, 0x6ee709)
{
    PriceStands stands;
    for (uint32_t selection = 1; selection <= 8; ++selection) {
        for (const bool custom : {true, false}) {
            Both<PriceScene>(ctx, "selection " + N(int32_t(selection)) + (custom ? " custom" : ""), [&](PriceScene &s) {
                s.TakeAll();
                s.AddLevelControls(s.customPage);
                s.d->mSelection = selection;
                s.d->mAllowsCustomPrice = custom;
                s.CallVoid("UpdateControls", kUpdateControls);
                s.CallVoid("again", kUpdateControls);
            });
        }
    }
}

DIFF_TEST(SetPrice_Pages, 0x6ee681)
{
    PriceStands stands;
    for (const bool custom : {true, false}) {
        Both<PriceScene>(ctx, custom ? "page with a price" : "page without", [&](PriceScene &s) {
            s.TakeWindow();
            s.AddPages();
            s.d->mAllowsCustomPrice = custom;
            s.CallVoid("ChoosePage", kChoosePage);
        });
    }
    for (const uint32_t page : {0xa0000u, 0xb0000u, 0xc0000u, 0xd0000u}) {
        Both<PriceScene>(ctx, "page " + Hex(page), [&](PriceScene &s) {
            s.TakeWindow();
            s.AddPages();
            s.d->mPage = s.customPage.As<ifaces::cIGZWin>();
            s.CallVoid("SelectPage", kSelectPage, page);
        });
    }
}

DIFF_TEST(SetPrice_SetButton, 0x6eeabb)
{
    PriceStands stands;
    for (const bool on : {true, false}) {
        Both<PriceScene>(ctx, on ? "button on" : "button off", [&](PriceScene &s) {
            s.CallVoid("no windows", kSetButton, 5u, on);
            s.d->mPage = s.customPage.As<ifaces::cIGZWin>();
            s.AddButton(s.customPage, "onPage", 5, 3);
            s.AddButton(s.customPage, "plain", 6, 1);
            s.AddButton(s.window, "onWindow", 7, 2);
            s.CallVoid("no window", kSetButton, 5u, on);
            s.TakeWindow();
            for (const uint32_t id : {5u, 6u, 7u, 8u}) s.CallVoid("SetButton", kSetButton, id, on);
            s.d->mPage = nullptr;
            s.CallVoid("no page", kSetButton, 7u, on);
        });
    }
}

DIFF_TEST(SetPrice_Prices, 0x6ee7df)
{
    PriceStands stands;
    for (const bool open : {false, true}) {
        for (const bool custom : {false, true}) {
            Both<PriceScene>(ctx, std::string(open ? "open" : "closed") + (custom ? " custom" : ""), [&](PriceScene &s) {
                if (open) s.TakeWindow();
                if (open) s.TakeText();
                s.TakeEdit();
                s.d->mPage = s.customPage.As<ifaces::cIGZWin>();
                s.d->mAllowsCustomPrice = custom;
                for (int i = 0; i < 7; ++i) s.d->mMultipliers[i] = 0.25f * static_cast<float>(i);
                s.d->mBasePrice = 1001;
                for (const int32_t price : {5, 0, 1, -1, 700}) {
                    s.CallVoid("SetPrice", kSetPrice, price);
                    s.Dump("set");
                }
                for (const uint32_t level : {1u, 2u, 3u, 7u}) {
                    s.CallVoid("SetLevelPrice", kSetLevelPrice, level);
                    s.Dump("level");
                }
                for (const int32_t delta : {1, -1, 0, -1000000, -1, 3}) {
                    s.CallVoid("AdjustPrice", kAdjustPrice, delta);
                    s.Dump("adjusted");
                }
                for (const uint32_t level : {0u, 1u, 4u, 7u, 8u, 9u, 0xffffffffu}) {
                    s.CallBool("SelectLevel", kSelectLevel, level);
                    s.Dump("selected");
                }
                s.d->mPrice = 0;
                s.CallVoid("UpdateAcceptButton", kUpdateAcceptButton);
                s.d->mPrice = 1;
                s.CallVoid("UpdateAcceptButton", kUpdateAcceptButton);
            });
        }
    }
}

DIFF_TEST(SetPrice_LoadWindow, 0x6ee2f5)
{
    PriceStands stands;
    const auto load = [&](const char *what, Prepare prepare) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.AddPages();
            prepare(s);
            s.CallBool("LoadWindow", kLoadWindow);
        });
    };
    load("loaded", [](PriceScene &) {});
    load("in another window", [](PriceScene &s) { s.window.parent = &s.oldParent; });
    load("already there", [](PriceScene &s) { s.TakeWindow(); });
    load("no script", [](PriceScene &s) { s.scriptLoads = false; });
    load("no script and no set", [](PriceScene &s) { s.scriptLoads = s.scriptHasSet = false; });
    load("no set", [](PriceScene &s) { s.scriptHasSet = false; });
    load("no window in it", [](PriceScene &s) { s.scriptHasWindow = false; });
    load("no host", [](PriceScene &s) { s.window.faces.clear(); });
    load("refused", [](PriceScene &s) { s.hostAnswer = false; });
}

DIFF_TEST(SetPrice_Show, 0x6ee979)
{
    PriceStands stands;
    const auto show = [&](const char *what, Prepare prepare) {
        Both<PriceScene>(ctx, what, [&](PriceScene &s) {
            s.AddPages();
            prepare(s);
            s.CallBool("Show", kShow);
        });
    };
    show("shown", [](PriceScene &) {});
    show("already loaded", [](PriceScene &s) { s.TakeWindow(); });
    show("bigger than the main window", [](PriceScene &s) { s.window.area = {3, 4, 1000, 906}; });
    show("no main window", [](PriceScene &s) { s.hasMainWindow = false; });
    show("no toolbar", [](PriceScene &s) { s.cells.Set(kCellToolbar, 0u); });
    show("no window manager", [](PriceScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    show("no window", [](PriceScene &s) { s.scriptHasWindow = false; });
    show("while it runs, without a window", [](PriceScene &s) { s.d->mBusy = true; });
    show("while it runs, with a window", [](PriceScene &s) {
        s.TakeWindow();
        s.d->mBusy = true;
    });
}

} // namespace set_price_test
