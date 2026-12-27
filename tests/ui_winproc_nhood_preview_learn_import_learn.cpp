// Differential tests for cTSWinProcNeighborhoodLearn (lane 261223zk; src/ui/cTSWinProcNeighborhoodLearn.h).
// tests/ui_sim_dialog_fx.h says how a case runs; tests/ui_winproc_nhood_preview_learn_import_fx.h has the fakes and the
// stand-ins.
//
// The log: calls of getters without an effect are not compared, neither their number nor their order; AddRef and Release
// count as net numbers (in order in the lifetime test).
//
// Narrowings:
//  - Run (0x7d0d45) and Center (0x7d0c7b): the original asks for the main window three times (0x7d0d94, 0x7d0da1, 0x7d0db1;
//    0x7d0cae, 0x7d0cbc, 0x7d0ccc), ours once.
//  - The constructor (0x7d0560): it leaves the height of a row (+0x50) as the block had it (it goes from +0x4c, 0x7d05c7,
//    to the property table at +0x54, 0x7d05ca), ours clears it. The fixture clears it on the original's side.
//  - OnCommand (0x7d11bc): a selection comes from one of the two lists; the original takes any other window's id for a list
//    (0x7d1284), ours for the second list.
// Preconditions (the original reads through these unchecked, at the address given):
//  - DoWinProcMessage (0x7d077c): both lists when Enter is pressed (0x7d07bb, 0x7d07cb).
//  - OnGenMessage5 (0x7d0e53): a tutorial manager when there are interface services (0x7d115f).
//  - OnCommand (0x7d11bc): a play button (0x7d133a) and a window manager (0x7d13c8) when a row is selected.
//  - SetUpListBox (0x7d0804): a list whose rows have a height (0x7d0883).

#include "ui_winproc_nhood_preview_learn_import_fx.h"

#include "ui/cTSWinProcNeighborhoodLearn.h"

namespace nhood_learn_test {

using namespace nhooddlg;
using Dialog = cTSWinProcNeighborhoodLearn;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcNeighborhoodLearn+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcNeighborhoodLearn+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDoWinProcMessage{0x7d077c, 0, 3, Slot(&Dialog::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7d075a, 0, 5, Code(&DeleteOurs<Dialog>)};
const Entry kOnGenMessage5{0x7d0e53, 0, 6, Slot(&Dialog::OnGenMessage5)};
const Entry kOnGenMessage6{0x7d1419, 0, 7, Slot(&Dialog::OnGenMessage6)};
const Entry kOnCommand{0x7d11bc, 0, 13, Slot(&Dialog::OnCommand)};
const Entry kOnButtonClick{0x7d118b, 0, 25, Slot(&Dialog::OnButtonClick)};
const Entry kSetUpListBox{0x7d0804, 0, 26, Slot(&Dialog::SetUpListBox)};
const Entry kInit{0x7d0959, 8, 3, Slot(&Dialog::Init)};
const Entry kRun{0x7d0d45, 8, 4, Slot(&Dialog::Run)};
const Entry kCenter{0x7d0c7b, 8, 7, Slot(&Dialog::Center)};
const Entry kFillLists{0x7d0a1b, 0, -1, Body(&Dialog::FillLists)};

struct LearnScene : HoodScene {
    static const Entry &DeletingEntry() { return kDeletingDestructor; }
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)

    PushButton play{"play", Dialog::kPlayButton};
    EditThing text{"text", Dialog::kDescription};
    PictureThing frame{"frame", Dialog::kPicture};
    ListThing first{"first", Dialog::kFirstList}, second{"second", Dialog::kSecondList};
    // cITSTutorialEpisodeInfo::GetEpisodeGroup: 1 and 2 are the two lists'.
    EpisodeThing one{"one", 1, &picture}, two{"two", 2, &picture}, three{"three", 1, nullptr}, four{"four", 3, &picture},
        five{"five", 0, &picture}, six{"six", 2, &picture};

    LearnScene(difftest::Context &context, int whichSide, bool directRoute) : HoodScene(context, whichSide, directRoute)
    {
        scripts[Dialog::kScript] = &dialogScript;
        for (EpisodeThing *episode : {&one, &two, &three, &four, &five, &six}) Know(*episode);
        episodes = {&one, &two, nullptr, &three, &four, &five, &six};
        Place(Window(), play, cIGZWinBtn::kIID);
        Place(Window(), text, cIGZWinTextEdit::kIID);
        Place(Window(), frame, cIGZWinBitmap::kIID);
        Place(Window(), first, cITSWinListBox::kIid);
        Place(Window(), second, cITSWinListBox::kIid);
        second.window.area = {1, 2, 91, 65};
        text.text = "what was there";
        Build(Dialog::kSize, 0x7d0560, cTSWinProcNeighborhoodLearn_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mListStyle.mRowHeight = 0; // what the original's constructor leaves unset
    }
    std::string Running() override { return "running " + N(d->mRunning); }
    void DumpFields(const std::string &at) override
    {
        Log(at + "fields" +
            Fields({d->mWindow.Get(), d->mPlayButton.Get(), d->mFirstList.Get(), d->mSecondList.Get(), d->mEpisodes.Get(),
                    d->mPicture.Get(), d->mDescription.Get(), d->mSelected.Get()}) +
            " running " + N(d->mRunning) + " " + Hex(d->mUnidentifiedA0) + " properties " +
            N(int32_t(d->mProperties.mProperties.size())));
        Log(at + "style" + Fields(d->mListParts, d->mListStyle));
        for (const auto *rows : {&d->mFirstEpisodes, &d->mSecondEpisodes}) {
            std::string line = at + "rows";
            for (const auto &episode : *rows) line += " " + Tag(episode.Get());
            Log(line);
        }
    }

    void TakeWindow() { d->mWindow = Window().As<ifaces::cIGZWin>(); }
    void TakeAll()
    {
        TakeWindow();
        d->mPlayButton = play.As<cIGZWinBtn>();
        d->mFirstList = first.As<cITSWinListBox>();
        d->mSecondList = second.As<cITSWinListBox>();
        d->mEpisodes = tutorials.As<cITSTutorialEpisodes>();
        d->mPicture = frame.As<cIGZWinBitmap>();
        d->mDescription = text.As<cIGZWinTextEdit>();
        d->mSelected = four.As<cITSTutorialEpisodeInfo>();
        Fill(d->mListParts, d->mListStyle);
    }
    void AddRows()
    {
        difftest::AllocationCounter counter;
        for (EpisodeThing *episode : {&one, &three}) d->mFirstEpisodes.emplace_back(episode->As<cITSTutorialEpisodeInfo>());
        for (EpisodeThing *episode : {&two, &six}) d->mSecondEpisodes.emplace_back(episode->As<cITSTutorialEpisodeInfo>());
        d->mSecondEpisodes.emplace_back(nullptr);
        blocks += long(counter.Blocks());
    }
};

using Prepare = std::function<void(LearnScene &)>;
void AsItIs(LearnScene &) {}

DIFF_TEST(NhoodLearn_Lifetime, 0x7d0560)
{
    HoodStands stands;
    Both<LearnScene>(ctx, "constructed", [&](LearnScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
        if (s.d->mListStyle.mRowHeight != 0) ctx.Fail("ours leaves the row height unset");
        s.AddProperties(s.d->mProperties);
    });
    DestroyedEitherWay<LearnScene>(ctx, 0x7d061f, CodeRef(&DestroyOurs<Dialog>), kDeletingDestructor, [](LearnScene &s) {
        s.TakeAll();
        s.AddRows();
        s.AddProperties(s.d->mProperties);
    });
}

DIFF_TEST(NhoodLearn_Interfaces, 0x7d0c36) { SameInterfaces<LearnScene>(ctx, {0, 8}, cITSWinProcNeighborhoodLearn::kIID); }

DIFF_TEST(NhoodLearn_Init, 0x7d0959)
{
    SameInit<LearnScene>(ctx, [](LearnScene &s, void **out) { return s.Call<bool>(kInit, out); });
}

DIFF_TEST(NhoodLearn_FillWindow, 0x7d0e53) // and 0x7d1419
{
    HoodStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare, bool withWindow = true) {
        Both<LearnScene>(ctx, what, [&](LearnScene &s) {
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.Window().get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.Window().get(), &message);
        });
    };
    fill("everything", AsItIs);
    fill("again", [](LearnScene &s) {
        s.TakeAll();
        s.AddRows();
    });
    fill("no properties", [](LearnScene &s) { s.hasStyle = false; });
    fill("only the font property", [](LearnScene &s) { s.style = {{"kListBoxFont", "f1"}}; });
    fill("no such font", [](LearnScene &s) { s.fontFound = false; });
    fill("no font service", [](LearnScene &s) { s.services.erase({kFontServiceId, kFontServiceIid}); });
    fill("no images", [](LearnScene &s) { s.imagesLoad = false; });
    fill("no first list", [](LearnScene &s) { s.Remove(s.Window(), s.first); });
    fill("no second list", [](LearnScene &s) { s.Remove(s.Window(), s.second); });
    fill("no controls", [](LearnScene &s) { s.Window().parts.clear(); });
    fill("no interface services", [](LearnScene &s) {
        s.cells.Set(kCellUIServices, 0u);
        s.services.erase({kUIServiceId, cITSUIServiceManager::kIid});
    });
    fill("no window", [](LearnScene &s) { s.TakeAll(); }, false);
}

DIFF_TEST(NhoodLearn_SetUpListBox, 0x7d0804)
{
    HoodStands stands;
    const auto setUp = [&](const std::string &what, const Prepare &prepare, uint32_t id = Dialog::kFirstList,
                           uint32_t iid = cITSWinListBox::kIid) {
        Both<LearnScene>(ctx, what, [&](LearnScene &s) {
            s.TakeAll();
            prepare(s);
            void *out = nullptr;
            s.CallBool("SetUpListBox", kSetUpListBox, id, iid, &out);
            Log("out " + Tag(out));
        });
    };
    setUp("the first", AsItIs);
    setUp("the second", AsItIs, Dialog::kSecondList);
    setUp("no arrows", [](LearnScene &s) { s.d->mListParts.mScrollbarArrows = nullptr; });
    setUp("no container", [](LearnScene &s) { s.d->mListParts.mScrollbarContainer = nullptr; });
    setUp("no thumb", [](LearnScene &s) { s.d->mListParts.mScrollbarThumb = nullptr; });
    setUp("not that high", [](LearnScene &s) {
        s.first.rowHeight = 53;
        s.first.window.area.bottom = 6;
    });
    setUp("another id", AsItIs, 0x4001);
    setUp("another interface", AsItIs, Dialog::kFirstList, 0x1111);
    setUp("no window", [](LearnScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(NhoodLearn_Keys, 0x7d077c)
{
    HoodStands stands;
    for (const uint32_t key : {0x1bu, 0xdu, 0x1cu, 0xcu, 0u}) {
        for (const uint32_t id : {uint32_t(WindowMessage::kKeyChar), uint32_t(WindowMessage::kKeyDown)}) {
            for (const int selected : {0, 1, 2, 3}) {
                Both<LearnScene>(ctx, "key " + Hex(key) + " of " + Hex(id) + " selected " + N(selected), [&](LearnScene &s) {
                    s.TakeAll();
                    if (selected & 1) s.first.selected = 0;
                    if (selected & 2) s.second.selected = 1;
                    WindowMessage message = Message(id, key, 5, 6);
                    s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.Window().get(), &message);
                });
            }
        }
    }
    Both<LearnScene>(ctx, "Enter without a window", [&](LearnScene &s) {
        s.TakeAll();
        s.first.selected = 0;
        WindowMessage message = Message(WindowMessage::kKeyChar, 0xd);
        s.CallBool("DoWinProcMessage", kDoWinProcMessage, static_cast<void *>(nullptr), &message);
        message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, Dialog::kCancelButton);
        s.CallBool("a command", kDoWinProcMessage, s.Window().get(), &message);
    });
}

DIFF_TEST(NhoodLearn_Buttons, 0x7d118b)
{
    HoodStands stands;
    for (const uint32_t button : {0xc1u, 0xc2u, 0xc3u, 0xc4u}) {
        for (const bool withWindow : {true, false}) {
            Both<LearnScene>(ctx, "button " + Hex(button) + (withWindow ? "" : " no window"), [&](LearnScene &s) {
                s.TakeAll();
                WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandButtonClick, button);
                void *const window = withWindow ? s.Window().get() : nullptr;
                s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
                s.CallBool("OnCommand", kOnCommand, window, &message);
                message.param1 ^= 1;
                s.CallBool("another command", kOnCommand, window, &message);
            });
        }
    }
}

DIFF_TEST(NhoodLearn_SelectRow, 0x7d11bc)
{
    HoodStands stands;
    const auto select = [&](const std::string &what, const Prepare &prepare) {
        for (const uint32_t list : {Dialog::kFirstList, Dialog::kSecondList}) {
            for (const int32_t row : {-1, 0, 1, 2}) {
                if (list == Dialog::kFirstList && row == 2) continue; // it has two rows
                Both<LearnScene>(ctx, what + ", row " + N(row) + " of " + Hex(list), [&](LearnScene &s) {
                    s.TakeAll();
                    s.AddRows();
                    s.first.selected = list == Dialog::kFirstList ? row : 1;
                    s.second.selected = list == Dialog::kFirstList ? 1 : row;
                    prepare(s);
                    WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandRowSelected, list);
                    s.CallBool("OnCommand", kOnCommand, s.Window().get(), &message);
                });
            }
        }
    };
    select("selected", AsItIs);
    select("no text", [](LearnScene &s) { s.d->mDescription = nullptr; });
    select("no picture", [](LearnScene &s) { s.d->mPicture = nullptr; });
    select("no first list", [](LearnScene &s) { s.d->mFirstList = nullptr; });
    select("no second list", [](LearnScene &s) { s.d->mSecondList = nullptr; });
    Both<LearnScene>(ctx, "no row and no play button", [&](LearnScene &s) {
        s.TakeAll();
        s.d->mPlayButton = nullptr;
        WindowMessage message = Message(WindowMessage::kCommand, nhood_preview::kCommandRowSelected, Dialog::kFirstList);
        s.CallBool("OnCommand", kOnCommand, s.Window().get(), &message);
    });
}

DIFF_TEST(NhoodLearn_FillLists, 0x7d0a1b)
{
    HoodStands stands;
    const auto fill = [&](const std::string &what, const Prepare &prepare) {
        Both<LearnScene>(ctx, what, [&](LearnScene &s) {
            s.TakeAll();
            s.AddRows();
            prepare(s);
            s.CallVoid("FillLists", kFillLists);
        });
    };
    fill("the tutorials", AsItIs);
    fill("none", [](LearnScene &s) { s.episodes.clear(); });
    fill("many", [](LearnScene &s) {
        for (int i = 0; i < 30; ++i) s.episodes.push_back(i % 3 == 0 ? &s.two : i % 3 == 1 ? &s.one : &s.four);
    });
    fill("no first list", [](LearnScene &s) { s.d->mFirstList = nullptr; });
    fill("no second list", [](LearnScene &s) { s.d->mSecondList = nullptr; });
    fill("no tutorial manager", [](LearnScene &s) { s.d->mEpisodes = nullptr; });
}

DIFF_TEST(NhoodLearn_Run, 0x7d0d45)
{
    HoodStands stands;
    const auto run = [&](const std::string &what, const Prepare &prepare) {
        Both<LearnScene>(ctx, what, [&](LearnScene &s) {
            s.TakeAll();
            s.modalAnswer = 0x1234;
            prepare(s);
            Log("Run = " + Hex(s.Call<uint32_t>(kRun)));
        });
    };
    run("runs", AsItIs);
    run("moved", [](LearnScene &s) { s.Window().Size(200, 101); });
    run("inside itself", [](LearnScene &s) {
        s.modal = [&s] {
            s.modal = [] {};
            Log("inside = " + Hex(cc_test::CallSlot<uint32_t>(s.Face(8), 4)));
            Log("then running " + N(s.d->mRunning));
        };
    });
    run("no window", [](LearnScene &s) { s.d->mWindow = nullptr; });
    run("no window manager", [](LearnScene &s) { s.NoWindowManager(); });
    run("no main window", [](LearnScene &s) { s.hasMainWindow = false; });
}

DIFF_TEST(NhoodLearn_Center, 0x7d0c7b)
{
    SameCenter<LearnScene>(ctx, kCenter, [](LearnScene &s, bool running) { s.d->mRunning = running; });
    HoodStands stands;
    for (const bool filled : {false, true}) {
        Both<LearnScene>(ctx, "accessors " + N(filled), [&](LearnScene &s) {
            if (filled) s.TakeAll();
            Log("episode " + Tag(cc_test::CallSlot<void *>(s.Face(8), 5)) + " window " +
                Tag(cc_test::CallSlot<void *>(s.Face(8), 6)));
        });
    }
}

} // namespace nhood_learn_test
