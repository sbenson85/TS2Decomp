// Differential tests for cTSWinProcNeighborhoodPreview (lane 261223zk; src/ui/cTSWinProcNeighborhoodPreview.h) and for the
// two free functions of src/ui/NeighborhoodPreviewParts.h. tests/ui_sim_dialog_fx.h says how a case runs;
// tests/ui_winproc_nhood_preview_learn_import_fx.h has the fakes and the stand-ins.
//
// The log: calls of getters without an effect are not compared, neither their number nor their order; AddRef and Release
// count as net numbers (in order in the lifetime test).
//
// Narrowings:
//  - Run (0x7cf774) and Center (0x7cf5bd): the original asks for the main window three times (0x7cf7bb, 0x7cf7c9, 0x7cf7d6;
//    0x7cf5ef, 0x7cf5fd, 0x7cf60a), ours once.
//  - ShowNeighborhood (0x7cf944): its answer is not compared: it is always true (0x7cfe36), which Run tests in vain
//    (0x7cf845); ours has none.
//  - ShowNeighborhood (0x7cf944): the title always has a font; without one the original hands ElideText a word it never
//    wrote (0x7cf97f), ours 0.
//  - OnButtonClick (0x7d02c0): the sub-neighbourhood dialog it makes at 0x7d0337 (cTSWinProcSubNeighborhoodPreview,
//    0x7db721) is stood in on both sides.
// Preconditions (the original reads through these unchecked, at the address given):
//  - DoWinProcMessage (0x7cf406): a window manager when Enter leaves the story (0x7cf449).
//  - CommitDescription (0x7cf887): a window manager when there is a story (0x7cf8c6).
//  - OnGenMessage5 (0x7d0043): a picture when the default image loads (0x7d0239).
//  - ShowNeighborhood (0x7cf944): a story (0x7cfb24, 0x7cfb59), and a picture when there are thumbnails (0x7cfbac).

#include "ui_winproc_nhood_preview_learn_import_fx.h"

#include "ui/cTSWinProcNeighborhoodPreview.h"
#include "ui/cTSWinProcSubNeighborhoodPreview.h"

namespace nhood_preview_test {

using namespace nhooddlg;
using Dialog = cTSWinProcNeighborhoodPreview;
using ButtonOf = Dialog::SubNeighborhoodButton;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodPreview+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNeighborhoodPreview+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDoWinProcMessage{0x7cf406, 0, 3, Slot(&Dialog::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7cf3e7, 0, 5, Code(&DeleteOurs<Dialog>)};
const Entry kOnGenMessage5{0x7d0043, 0, 6, Slot(&Dialog::OnGenMessage5)};
const Entry kOnGenMessage6{0x7d0508, 0, 7, Slot(&Dialog::OnGenMessage6)};
const Entry kOnCommand{0x5d6cc9, 0, 13, Slot(&Dialog::OnCommand)}; // folded: in our table only
const Entry kOnButtonClick{0x7d02c0, 0, 25, Slot(&Dialog::OnButtonClick)};
const Entry kInit{0x7cf4b6, 8, 3, Slot(&Dialog::Init)};
const Entry kRun{0x7cf774, 8, 4, Slot(&Dialog::Run)};
const Entry kSetNeighborhood{0x7cf67f, 8, 5, Slot(&Dialog::SetNeighborhood)};
const Entry kCenter{0x7cf5bd, 8, 8, Slot(&Dialog::Center)};
const Entry kAddButton{0x7cf687, 0, -1, Body(&Dialog::AddButton)};
const Entry kCommitDescription{0x7cf887, 0, -1, Body(&Dialog::CommitDescription)};
const Entry kShowNeighborhood{0x7cf944, 0, -1, Body(&Dialog::ShowNeighborhood)};

struct PreviewScene : HoodScene {
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)

    LabelThing title{"title", Dialog::kTitle};
    EditThing story{"story", Dialog::kDescription};
    PictureThing frame{"frame", Dialog::kPicture};
    PushButton erase{"erase", Dialog::kDeleteButton};
    PushButton downtown{"downtown", 0x301}, shops{"shops", 0x302}, holidays{"holidays", 0x303}, universities{"universities", 0x304};
    HoodThing hood{"hood", 1}, chosenHood{"chosenHood", 2};
    HoodThing *chosen = &chosenHood; // in the sub-neighbourhood dialog

    PreviewScene(difftest::Context &context, int whichSide, bool directRoute) : HoodScene(context, whichSide, directRoute)
    {
        scripts[Dialog::kScript] = &dialogScript;
        Know(hood);
        Know(chosenHood);
        Place(Window(), title, cIGZWinText::kIID);
        Place(Window(), story, cIGZWinTextEdit::kIID);
        Place(Window(), frame, cIGZWinBitmap::kIID);
        for (PushButton *button : {&erase, &downtown, &shops, &holidays, &universities}) Place(Window(), *button, cIGZWinBtn::kIID);
        // The index script's window names each category's button and the kind of neighbourhood it lists.
        index = {{"PreviewBtn_1", "301"}, {"PreviewBtn_Type_1", "2"},   {"PreviewBtn_5", "304"},  {"PreviewBtn_Type_5", "4"},
                 {"PreviewBtn_7", "302"}, {"PreviewBtn_Type_7", "3"},   {"PreviewBtn_10", "303"}, {"PreviewBtn_Type_10", "5"},
                 {"PreviewBtn_31", "999"}, {"PreviewBtn_Type_31", "1"}, {"PreviewBtn_32", "305"}};
        story.text = "typed";
        Build(Dialog::kSize, 0x7cf1ac, cTSWinProcNeighborhoodPreview_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(object);
    }
    std::string Running() override { return "running " + N(d->mRunning); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "fields" + Fields({d->mWindow.Get(), d->mTitle.Get(), d->mDescription.Get(), d->mPicture.Get(),
                                    d->mUnidentified3C.Get(), d->mUnidentified40.Get(), d->mDeleteButton.Get(),
                                    d->mDefaultImage.Get(), d->mNeighborhood.Get()}) +
            " running " + N(d->mRunning) + " buttons " + N(int32_t(d->mButtons.size())));
        for (const auto &[id, button] : d->mButtons) {
            Log("  button " + Hex(id) + ": " + Hex(button.mId) + " " + Hex(button.mKind) + " " + Hex(button.mCategory) + " " +
                Tag(button.mButton.Get()) + " '" + button.mTooltipFormat.ToChar() + "'");
        }
    }

    void TakeWindow() { d->mWindow = Window().As<ifaces::cIGZWin>(); }
    void Show(HoodThing &shown) { d->mNeighborhood = shown.As<cITSNeighborhoodInfo>(); }
    void TakeAll()
    {
        TakeWindow();
        d->mTitle = title.As<cIGZWinText>();
        d->mDescription = story.As<cIGZWinTextEdit>();
        d->mPicture = frame.As<cIGZWinBitmap>();
        d->mUnidentified3C = held.As<cIGZUnknown>();
        d->mUnidentified40 = held.As<cIGZUnknown>();
        d->mDeleteButton = erase.As<cIGZWinBtn>();
        d->mDefaultImage = scaled.As<cIGZLegacyImage>();
        Show(hood);
    }
    void AddButtons()
    {
        Button(downtown, 2, 1);
        Button(shops, 3, 7);
        Button(holidays, 5, 10);
        Button(universities, 4, 5);
    }
    void ClearButtons()
    {
        difftest::AllocationCounter counter;
        d->mButtons.clear();
        blocks += long(counter.Blocks());
    }
    void Button(PushButton &button, uint32_t kind, uint32_t category)
    {
        difftest::AllocationCounter counter;
        ButtonOf &made = d->mButtons[button.window.id];
        made.mId = button.window.id;
        made.mKind = kind;
        made.mCategory = category;
        made.mButton = button.As<cIGZWinBtn>();
        made.mTooltipFormat.FromChar(button.tooltip.c_str());
        blocks += long(counter.Blocks());
    }
};
PreviewScene &NowPreview() { return *static_cast<PreviewScene *>(gScene); }

// fakes: cTSWinProcSubNeighborhoodPreview (0x7c bytes), as far as its caller goes: its count and slot 3 of its face.
struct SubDialog {
    static constexpr size_t kFace = 8;
    static void *__fastcall Construct(void *memory)
    {
        difftest::NotCounted notCounted;
        Log("sub-neighbourhood dialog of " + N(int32_t(_msize(memory))));
        static void *const table[] = {nullptr, Table(&AddRef), Table(&Release), Table(&Choose)};
        auto *const words = static_cast<uint32_t *>(memory);
        words[1] = 0;
        words[2] = U(table);
        return memory;
    }
    template <class Fn> static void *Table(Fn fn) { return reinterpret_cast<void *>(fn); }
    static uint32_t __fastcall AddRef(uint32_t *face, void *) { return ++face[-1]; }
    static uint32_t __fastcall Release(uint32_t *face, void *)
    {
        if (--face[-1] != 0) return face[-1];
        Log("sub-neighbourhood dialog goes");
        ::operator delete(reinterpret_cast<uint8_t *>(face) - kFace);
        return 0;
    }
    static void *__fastcall Choose(uint32_t *face, void *, void *parent, uint32_t kind, int32_t category)
    {
        Log("Choose(" + Tag(parent) + "," + N(int32_t(kind)) + "," + N(category) + ") held " + N(int32_t(face[-1])));
        return NowPreview().chosen == nullptr ? nullptr : NowPreview().chosen->get();
    }
};
struct PreviewStands : HoodStands {
    shape::CodePatch subDialog{0x7db721u, Code(&SubDialog::Construct)};
    shape::CodePatch ourSubDialog{const_cast<uint8_t *>(&cTSWinProcSubNeighborhoodPreview_Constructor),
                                  Code(&SubDialog::Construct)};
};

using Prepare = std::function<void(PreviewScene &)>;
void AsItIs(PreviewScene &) {}

DIFF_TEST(NhoodPreview_Lifetime, 0x7cf1ac)
{
    PreviewStands stands;
    Both<PreviewScene>(ctx, "constructed", [&](PreviewScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
    });
    DestroyedEitherWay<PreviewScene>(ctx, 0x7cf2c0, CodeRef(&DestroyOurs<Dialog>), kDeletingDestructor, [](PreviewScene &s) {
        s.TakeAll();
        s.AddButtons();
    });
}

DIFF_TEST(NhoodPreview_Interfaces, 0x7cf3e7) { SameInterfaces<PreviewScene>(ctx, {0, 8}, Dialog::kIID); }

DIFF_TEST(NhoodPreview_Init, 0x7cf4b6)
{
    SameInit<PreviewScene>(ctx, [](PreviewScene &s, void **out) { return s.Call<bool>(kInit, out); });
}

DIFF_TEST(NhoodPreview_FillWindow, 0x7d0043) // and 0x7d0508
{
    PreviewStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare, bool withWindow = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.Window().get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.Window().get(), &message);
        });
    };
    fill("everything", AsItIs);
    fill("again", [](PreviewScene &s) {
        s.TakeAll();
        s.AddButtons();
    });
    fill("no index script", [](PreviewScene &s) { s.indexLoads = false; });
    fill("no buttons in it", [](PreviewScene &s) { s.index.clear(); });
    fill("every button", [](PreviewScene &s) {
        s.index.clear();
        for (int32_t i = 0; i <= 33; ++i) {
            const uint32_t id = 0x400 + static_cast<uint32_t>(i);
            PushButton &button = s.New<PushButton>("button" + N(i), id);
            s.Know(button.window);
            s.Window().parts[{id, cIGZWinBtn::kIID}] = &button;
            s.index["PreviewBtn_" + N(i)] = Hex(id);
            if (i % 3 != 0) s.index["PreviewBtn_Type_" + N(i)] = N(i % 7);
        }
    });
    fill("no default image", [](PreviewScene &s) { s.defaultImageLoads = false; });
    fill("no story", [](PreviewScene &s) { s.Remove(s.Window(), s.story); });
    fill("no controls", [](PreviewScene &s) {
        s.Window().parts.clear();
        s.defaultImageLoads = false;
    });
    fill("no window", [](PreviewScene &s) { s.TakeAll(); }, false);
}

DIFF_TEST(NhoodPreview_AddButton, 0x7cf687)
{
    PreviewStands stands;
    const auto add = [&](const std::string &what, const Prepare &prepare, uint32_t id = 0x302) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeWindow();
            prepare(s);
            s.CallBool("AddButton", kAddButton, id, 9u, 3u);
            s.CallBool("AddButton", kAddButton, 0x301u, 8u, 6u);
        });
    };
    add("a button", AsItIs);
    add("one it has", [](PreviewScene &s) { s.AddButtons(); });
    add("a long tooltip", [](PreviewScene &s) { s.shops.tooltip = "a tooltip that is longer than the string's own room"; });
    add("no such button", AsItIs, 0x305);
    add("no window", [](PreviewScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(NhoodPreview_ButtonCopy, 0x7cf3ab) // and 0x7cf274
{
    PreviewStands stands;
    for (const bool same : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            PreviewScene s(ctx, side, true);
            {
                alignas(ButtonOf) uint8_t memory[2][sizeof(ButtonOf)];
                auto *const from = new (memory[0]) ButtonOf, *const to = new (memory[1]) ButtonOf;
                from->mId = 0x11, from->mKind = 0x22, from->mCategory = 0x33;
                from->mButton = s.shops.As<cIGZWinBtn>();
                from->mTooltipFormat.FromChar("a tooltip that is longer than the string's own room");
                to->mButton = s.downtown.As<cIGZWinBtn>();
                to->mTooltipFormat.FromChar("another");
                ButtonOf *const source = same ? to : from;
                gLogRefs = true;
                ButtonOf *const result =
                    side == 0 ? ctx.Original<ButtonOf *(__thiscall *)(ButtonOf *, const ButtonOf *)>(0x7cf3ab)(to, source)
                              : &(*to = *source);
                gLogRefs = false;
                Log("itself " + N(result == to) + " " + Hex(to->mId) + " " + Hex(to->mKind) + " " + Hex(to->mCategory) + " " +
                    Tag(to->mButton.Get()) + " '" + to->mTooltipFormat.ToChar() + "' " + s.Counts());
                for (ButtonOf *button : {from, to}) {
                    if (side == 0) {
                        ctx.Original<void(__thiscall *)(ButtonOf *)>(0x7cf274)(button);
                    } else {
                        button->~SubNeighborhoodButton();
                    }
                }
                Log("gone " + s.Counts());
            }
            s.Finish(kDeletingDestructor);
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, same ? "onto itself" : "a copy", logs[0], logs[1]);
    }
}

DIFF_TEST(NhoodPreview_Keys, 0x7cf406)
{
    PreviewStands stands;
    const auto send = [&](const std::string &what, const WindowMessage &message, bool withWindow = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            WindowMessage copy = message;
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, withWindow ? s.Window().get() : nullptr, &copy);
        });
    };
    constexpr uint32_t kEditKey = 0x9b1552d5;
    for (const uint32_t key : {0x1bu, 0xdu, 0x1cu, 0xcu, 0u}) {
        send("key " + Hex(key), Message(WindowMessage::kKeyChar, key, 5, 6));
        send("key " + Hex(key) + " in the story", Message(kEditKey, 4, key, 6));
        send("key " + Hex(key) + " down", Message(WindowMessage::kKeyDown, key, 5, 6));
    }
    send("Enter without a window", Message(WindowMessage::kKeyChar, 0xd), false);
    send("a command", Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, Dialog::kCancelButton));
}

DIFF_TEST(NhoodPreview_Buttons, 0x7d02c0) // and 0x5d6cc9 in our table
{
    PreviewStands stands;
    const auto click = [&](const std::string &what, uint32_t button, const Prepare &prepare, bool withWindow = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            s.AddButtons();
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, button);
            void *const window = withWindow ? s.Window().get() : nullptr;
            s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
            s.CallBool("OnCommand", kOnCommand, window, &message);
            message.param1 ^= 1;
            s.CallBool("another command", kOnCommand, window, &message);
        });
    };
    for (const uint32_t button : {0xb0u, 0xb1u, 0xb2u, 0xb3u, 0xb4u, 0x300u, 0x301u, 0x302u, 0x303u, 0x304u, 0x305u}) {
        click("button " + Hex(button), button, AsItIs);
        click("button " + Hex(button) + " without a window", button, AsItIs, false);
    }
    click("none chosen", 0x302, [](PreviewScene &s) { s.chosen = nullptr; });
    for (const uint32_t answer : {0u, 1u, 2u, 3u, 6u, 7u}) {
        for (const uint32_t kind : {1u, 2u}) {
            click("delete kind " + N(int32_t(kind)) + ", answered " + N(int32_t(answer)), Dialog::kDeleteButton,
                  [&](PreviewScene &s) {
                      s.hood.kind = kind;
                      s.dialogAnswer = answer;
                  });
        }
    }
    click("delete without a toolbar", Dialog::kDeleteButton, [](PreviewScene &s) { s.cells.Set(kCellToolbar, 0u); });
}

DIFF_TEST(NhoodPreview_CommitDescription, 0x7cf887)
{
    PreviewStands stands;
    const auto commit = [&](const std::string &what, const Prepare &prepare) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            prepare(s);
            s.CallVoid("CommitDescription", kCommitDescription);
        });
    };
    commit("typed", AsItIs);
    commit("typed there", [](PreviewScene &s) { s.focus = U(s.story.window.get()); });
    commit("typed elsewhere", [](PreviewScene &s) { s.focus = U(s.title.window.get()); });
    commit("nothing typed", [](PreviewScene &s) { s.story.text.clear(); });
    commit("no story", [](PreviewScene &s) { s.d->mDescription = nullptr; });
}

DIFF_TEST(NhoodPreview_ShowNeighborhood, 0x7cf944)
{
    PreviewStands stands;
    const auto show = [&](const std::string &what, const Prepare &prepare) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            s.AddButtons();
            s.counts = {{{2, 1}, 1}, {{4, 5}, 0}, {{7, 10}, 2}, {{2, -1}, 3}};
            prepare(s);
            s.CallVoid("ShowNeighborhood", kShowNeighborhood);
        });
    };
    show("a neighbourhood", AsItIs);
    show("no title", [](PreviewScene &s) { s.d->mTitle = nullptr; });
    show("no delete button", [](PreviewScene &s) { s.d->mDeleteButton = nullptr; });
    show("no story in it", [](PreviewScene &s) { s.hood.story.FromChar(""); });
    show("no picture of it", [](PreviewScene &s) { s.thumbnailFound = false; });
    show("no picture at all", [](PreviewScene &s) {
        s.thumbnailFound = false;
        s.d->mDefaultImage = nullptr;
    });
    show("no thumbnails", [](PreviewScene &s) { s.hasThumbnails = false; });
    show("no interface services", [](PreviewScene &s) {
        s.cells.Set(kCellUIServices, 0u);
        s.services.erase({kUIServiceId, cITSUIServiceManager::kIid});
    });
    show("a lot is open", [](PreviewScene &s) { s.mode = 0xbea28c2; });
    show("no options", [](PreviewScene &s) { s.optionMask = 0; });
    for (const uint32_t category : {1u, 5u, 7u, 10u})
        show("only option " + N(int32_t(category)), [&](PreviewScene &s) { s.optionMask = 1u << category; });
    show("no tooltips", [](PreviewScene &s) {
        for (auto &[id, button] : s.d->mButtons) button.mTooltipFormat.FromChar("");
    });
    show("no buttons", [](PreviewScene &s) { s.ClearButtons(); });
    for (const uint32_t kind : {5u, 6u, 7u, 8u}) {
        show("a holiday of kind " + N(int32_t(kind)), [&](PreviewScene &s) { s.counts = {{{kind, 10}, 1}}; });
        show("a shop of kind " + N(int32_t(kind)), [&](PreviewScene &s) {
            s.ClearButtons();
            s.Button(s.shops, 5, 9);
            s.counts = {{{kind, 9}, 1}};
        });
    }
    show("no neighbourhood manager", [](PreviewScene &s) { s.hasHoodManager = false; });
    for (const int32_t universities : {0, 1, 2}) {
        for (const uint32_t mode : {0x1234u, 0xbea28c2u}) {
            show("one of " + N(universities) + " universities in " + Hex(mode), [&](PreviewScene &s) {
                s.hood.kind = 2;
                s.counts = {{{2, -1}, universities}};
                s.mode = mode;
            });
        }
    }
    show("a sub-neighbourhood", [](PreviewScene &s) { s.hood.kind = 3; });
}

DIFF_TEST(NhoodPreview_Run, 0x7cf774)
{
    PreviewStands stands;
    const auto run = [&](const std::string &what, const Prepare &prepare) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            s.AddButtons();
            s.modalAnswer = 0x1234;
            prepare(s);
            Log("Run = " + Hex(s.Call<uint32_t>(kRun)));
        });
    };
    run("runs", AsItIs);
    run("moved", [](PreviewScene &s) { s.Window().Size(200, 101); });
    run("inside itself", [](PreviewScene &s) {
        s.modal = [&s] {
            s.modal = [] {};
            Log("inside = " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)));
            Log("then running " + N(s.d->mRunning));
        };
    });
    run("no window", [](PreviewScene &s) { s.d->mWindow = nullptr; });
    run("no window manager", [](PreviewScene &s) { s.NoWindowManager(); });
    run("no main window", [](PreviewScene &s) { s.hasMainWindow = false; });
}

DIFF_TEST(NhoodPreview_Center, 0x7cf5bd)
{
    SameCenter<PreviewScene>(ctx, kCenter, [](PreviewScene &s, bool running) { s.d->mRunning = running; });
}

DIFF_TEST(NhoodPreview_Accessors, 0x7cf67f)
{
    PreviewStands stands;
    for (const bool filled : {false, true}) {
        Both<PreviewScene>(ctx, "accessors " + N(filled), [&](PreviewScene &s) {
            if (filled) s.TakeAll();
            const auto ask = [&s] {
                Log("neighbourhood " + Tag(cc_test::CallSlot<void *>(s.Face(8), 6)) + " window " +
                    Tag(cc_test::CallSlot<void *>(s.Face(8), 7)));
            };
            ask();
            s.CallVoid("SetNeighborhood", kSetNeighborhood, s.chosenHood.get());
            ask();
            s.CallVoid("SetNeighborhood", kSetNeighborhood, s.chosenHood.get());
            s.CallVoid("SetNeighborhood", kSetNeighborhood, static_cast<void *>(nullptr));
            ask();
        });
    }
}

DIFF_TEST(NhoodPreviewParts_ChildCaption, 0x935140) // and 0x935174
{
    PreviewStands stands;
    for (const uint32_t id : {Dialog::kTitle, 0x2004u}) {
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            std::vector<std::string> logs[2];
            for (const int side : {0, 1}) {
                gLog.clear();
                PreviewScene s(ctx, side, true);
                s.title.window.caption.FromChar("a caption that is longer than the string's own room");
                s.title.window.flags = flags;
                auto *const window = s.Window().As<ifaces::cIGZWin>();
                cRZString text("before");
                using Caption = bool(__cdecl *)(ifaces::cIGZWin *, uint32_t, cIGZString *);
                using Enabled = bool(__cdecl *)(ifaces::cIGZWin *, uint32_t);
                const auto caption = side == 0 ? ctx.Original<Caption>(0x935140) : &nhood_preview::GetChildCaption;
                const auto enabled = side == 0 ? ctx.Original<Enabled>(0x935174) : &nhood_preview::IsChildEnabled;
                const bool found = caption(window, id, &text);
                Log("caption " + N(found) + " '" + text.ToChar() + "'");
                Log("enabled " + N(enabled(window, id)));
                s.Finish(kDeletingDestructor);
                logs[side] = gLog;
            }
            gLog.clear();
            SameLogs(ctx, "child " + Hex(id) + " flags " + Hex(flags), logs[0], logs[1]);
        }
    }
}

} // namespace nhood_preview_test
