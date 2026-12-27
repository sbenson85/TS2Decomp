// Differential tests for cTSWinProcSubNeighborhoodPreview (lane 261223zb; src/ui/cTSWinProcSubNeighborhoodPreview.h): every
// slot of its own on both faces, the constructor, the destructors and its helpers. tests/ui_sim_dialog_fx.h says how a case
// runs. The stand-ins (PreviewStands and the fixture's) are functions of other classes that are ours and tested elsewhere.
//
// Getters without an effect are not logged, and AddRef and Release are compared as net counts (in order only by the lifetime
// test). Bool arguments are 0 or 1. The last release of a script's control set is logged in order, and it tears down the
// windows of the set as cGZLegacyControl does for windows it owns (~cGZLegacyControl, src/gz/cGZLegacyControl.size.cpp): the
// procedure then hears of it (slot 7) and forgets its window, so a set released too early or too late shows.
//
// Narrowings:
//  - Choose (0x7dbabf): the original asks for the main window three times (0x7dbe38, 0x7dbe44, 0x7dbe51), ours once.
//  - OnCommand (0x7dc31d): the original asks for the thumbnail service twice (0x7dc413, 0x7dc44d) and for the window
//    manager twice (0x7dc376, 0x7dc37f), ours once each.
//  - The constructor (0x7db721): it leaves mRowHeight (+0x40) as the block had it (it goes from +0x3c, 0x7db777, to +0x44,
//    0x7db77a), ours clears it. The fixture clears it on the original's side.
// Preconditions (the original reads through these unchecked, at the address given):
//  - DoWinProcMessage (0x7db8ba): a window manager when Enter leaves the text (0x7db8fd).
//  - OnGenMessage5 (0x7dbfc0): a picture control when the default image loads (0x7dc26d).
//  - SetUpListBox (0x7db96a): a list whose rows have a height (0x7db9e9).
//  - OnCommand (0x7dc31d): a neighbourhood manager and a window when a row is selected (0x7dc3ad, 0x7dc4f2).
//  - Choose (0x7dbabf): a script with a control set (0x7dbb18) and the index window (0x7dbb21) when LoadUIScript succeeds.

#include "ui_dialog_previews_fx.h"

#include "simantics/ServiceRefVector.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ui/cTSWinProcSubNeighborhoodPreview.h"

namespace sub_neighborhood_test {

using namespace simdlg;
using Dialog = cTSWinProcSubNeighborhoodPreview;
using A = cTSWinProcSubNeighborhoodPreviewAdapters;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcSubNeighborhoodPreview+0", Dialog::kOriginalVTable, &Dialog::OwnVTable},
    {"cTSWinProcSubNeighborhoodPreview+8", Dialog::kOriginalFaceVTable, &Dialog::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kDoWinProcMessage{0x7db8ba, 0, 3, Code(&A::DoWinProcMessage)};
const Entry kDeletingDestructor{0x7db89b, 0, 5, Code(&A::DeletingDestructor)};
const Entry kOnGenMessage5{0x7dbfc0, 0, 6, Code(&A::OnGenMessage5)};
const Entry kOnGenMessage6{0x7dc50d, 0, 7, Code(&A::OnGenMessage6)};
const Entry kOnCommand{0x7dc31d, 0, 13, Code(&A::OnCommand)};
const Entry kOnButtonClick{0x7dc2df, 0, 25, Code(&A::OnButtonClick)};
const Entry kChoose{0x7dbabf, 8, 3, Code(&A::Choose)};
const Entry kCommitDescription{0x7dbf9d, 0, -1, Code(&A::CommitDescription)};
const Entry kSetUpListBox{0x7db96a, 0, -1, Code(&A::SetUpListBox)};

// fakes: cITSNeighborhoodInfo
struct HoodThing : Thing {
    cRZString title, story, prefix;
    HoodThing(const std::string &name, int32_t number, uint32_t kind, int32_t category, bool kind567 = false)
        : Thing(name), title(("The " + name).c_str()), story(("Story of " + name).c_str()), prefix((name + "_prefix").c_str())
    {
        Answer(4, [this] { return U(static_cast<cIGZString *>(&title)); });
        Say(5, "SetDescription", "z");
        Answer(6, [this] { return U(static_cast<cIGZString *>(&story)); });
        Answer(8, [this] { return U(static_cast<cIGZString *>(&prefix)); });
        Answer(12, [number] { return static_cast<uint32_t>(number); });
        Answer(18, [kind] { return kind; });
        Answer(22, [category] { return static_cast<uint32_t>(category); });
        Answer(31, [kind567] { return Al(kind567); });
    }
};

struct PreviewScene : ListScene {
    Dialog *d = nullptr; // `object`, for its fields (one layout on both sides)
    static const Entry &DeletingEntry() { return kDeletingDestructor; }

    // fakes: cITSNeighborhoodManager, cIGZBuffer
    Thing hoods{"hoods"}, image{"image"}, scaled{"scaled"};
    WindowThing indexWindow{"indexWindow", Dialog::kIndexWindow}, caption{"caption", Dialog::kTitle};
    const bool indexHasWindow = true;
    ControlSet indexControls{"indexControls", indexWindow, indexHasWindow}; // the index script's; `controls` is the preview's
    ListThing list{"list", Dialog::kList};
    EditThing story{"story", Dialog::kDescription};
    PictureThing frame{"frame", Dialog::kPicture};
    HoodThing parentHood{"parent", 1, 1, 0};
    std::vector<HoodThing *> attached;

    std::map<std::string, std::string> index{{"Script_4_2", "1234abcd"}, {"TitleText_4_2", "33,7,7f96c284"}};
    bool defaultImageLoads = true, hasManager = true, indexLoads = true;
    std::string title = "Choose for %s";
    uint32_t modalAnswer = 1;
    std::function<void()> modal = [] {};

    PreviewScene(difftest::Context &context, int whichSide, bool directRoute) : ListScene(context, whichSide, directRoute)
    {
        for (Thing *t : {&hoods, &image, &scaled, static_cast<Thing *>(&indexControls), static_cast<Thing *>(&list), static_cast<Thing *>(&story),
                         static_cast<Thing *>(&frame), static_cast<Thing *>(&parentHood)})
            Know(*t);
        for (WindowThing *w : {&indexWindow, &caption, &list.window, &frame.window}) Know(*w);
        style["kListBoxBgColorNormal"] = "16,17,18";
        style["kListBoxBgColorHighlited"] = "19,20,21";
        style["kListBoxBgColorDisabled"] = "22,23,24";
        SetServices();
        Build(Dialog::kSize, 0x7db721, cTSWinProcSubNeighborhoodPreview_Constructor, "dialog", {8});
        d = static_cast<Dialog *>(object);
        if (side == 0) d->mRowHeight = 0; // what the original's constructor leaves unset
    }

    void SetServices()
    {
        globals.Answer(8, [this] { return hasManager ? U(hoods.get()) : 0u; });
        hoods.Do(9, 1, [this](const uint32_t *a) {
            Log("hoods.GetById(" + N(int32_t(a[0])) + ")");
            return a[0] < attached.size() ? U(attached[a[0]]->get()) : 0u;
        });
        hoods.Do(12, 2, [this](const uint32_t *a) {
            Log(std::string("hoods.GetNamedList(") + reinterpret_cast<const char *>(a[0]) + ")");
            auto *out = reinterpret_cast<ServiceRefVector *>(a[1]);
            for (HoodThing *hood : attached) out->PushBack(hood->get());
            return Al(!attached.empty());
        });
        winMgr.Do(42, 1, [this](const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ")");
            modal();
            return modalAnswer;
        });
        indexControls.Do(7, 1, [this](const uint32_t *a) {
            Log("indexControls.FindWindowById(" + Hex(a[0]) + ")");
            return U(indexWindow.get());
        });
        oldParent.Do(20, 1, [this](const uint32_t *a) {
            Log("oldParent.RemoveChild(" + Tag(a[0]) + ")");
            window.parent = nullptr;
            return 1u;
        });
    }

    Thing *Image(uint32_t instance) override
    {
        if (Thing *const styled = ListScene::Image(instance)) return styled;
        return instance < 0x11 || instance > 0x13 ? (defaultImageLoads ? &image : nullptr) : nullptr;
    }
    std::string TableText(uint32_t, uint32_t) override { return title; }

    void DumpFields(const std::string &at) override
    {
        Log(at + "window=" + Tag(d->mWindow.Get()) + " list=" + Tag(d->mList.Get()) + " font=" + Tag(d->mFont.Get()) +
            " container=" + Tag(d->mScrollbarContainer.Get()) + " arrows=" + Tag(d->mScrollbarArrows.Get()) + " thumb=" +
            Tag(d->mScrollbarThumb.Get()) + " story=" + Tag(d->mDescription.Get()) + " picture=" + Tag(d->mPicture.Get()) +
            " default=" + Tag(d->mDefaultImage.Get()) + " selected=" + Tag(d->mSelected.Get()));
        std::string colors;
        for (const uint32_t color : d->mColors.mText) colors += " " + Hex(color);
        Log(at + "colors" + colors + " " + Hex(d->mColors.mSelectedRow) + " " + Hex(d->mHighlightedRowColor) + " " +
            Hex(d->mNormalRowColor) + " " + Hex(d->mDisabledRowColor) + " height=" + N(int32_t(d->mRowHeight)) + " properties=" +
            N(int32_t(d->mProperties.mProperties.size())));
    }

    // ---- common set-ups

    void AddWindows()
    {
        window.parts[{Dialog::kDescription, cIGZWinTextEdit::kIID}] = &story;
        window.parts[{Dialog::kPicture, cIGZWinBitmap::kIID}] = &frame;
        window.parts[{Dialog::kList, cITSWinListBox::kIid}] = &list;
        window.children[Dialog::kTitle] = &caption;
        frame.window.area = {5, 6, 105, 86};
    }
    void AddHoods()
    {
        // (number, kind, category, of the three kinds that share a list)
        attached = {&New<HoodThing>("downtown", 0, 3u, 0),         &New<HoodThing>("shops", 1, 4u, 2),
                    &New<HoodThing>("otherShops", 2, 4u, 3),       &New<HoodThing>("island", 3, 5u, 2, true),
                    &New<HoodThing>("mountains", 4, 6u, 2, true),  &New<HoodThing>("moreShops", 5, 4u, 2),
                    &New<HoodThing>("odd", 6, 4u, 2, true)};
    }
    void TakeWindow() { d->mWindow = window.As<ifaces::cIGZWin>(); }
    void TakeStory() { d->mDescription = story.As<cIGZWinTextEdit>(); }
    void Select(HoodThing &hood) { d->mSelected = hood.As<cITSNeighborhoodInfo>(); }
    void TakeImages()
    {
        d->mScrollbarContainer = container.As<cIGZLegacyImage>();
        d->mScrollbarArrows = arrows.As<cIGZLegacyImage>();
        d->mScrollbarThumb = thumb.As<cIGZLegacyImage>();
    }
    void TakeAll()
    {
        TakeWindow();
        TakeStory();
        TakeImages();
        Select(parentHood);
        d->mList = list.As<cITSWinListBox>();
        d->mFont = font.As<cIGZUnknown>();
        d->mPicture = frame.As<cIGZWinBitmap>();
        d->mDefaultImage = scaled.As<cIGZLegacyImage>();
    }
};

PreviewScene &Now() { return *static_cast<PreviewScene *>(gScene); }

// ---- stand-ins

bool __fastcall StandLoadFromWindow(cTSUIPropertyTable *table, void *, cIGZWin *window)
{
    Log("LoadFromWindow(" + Tag(window) + ")");
    Now().FillTable(table, Now().index);
    return true;
}
bool __cdecl StandScaleBuffer(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out,
                              uint8_t zeroTransparent)
{
    difftest::NotCounted notCounted;
    Log("ScaleBuffer(" + Tag(source) + "," + N(width) + "x" + N(height) + "," + Hex(iid) + "," + N(zeroTransparent) + ")");
    Now().scaled.HandOut(U(out));
    return true;
}
bool __cdecl StandLoadPreviewScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *proc,
                                    cIGZScriptableControlSet **out, bool screenSized)
{
    if (instance != Dialog::kIndexScript) return StandLoadUIScript(instance, argument, proc, out, screenSized);
    difftest::NotCounted notCounted;
    Log("LoadUIScript(the index," + Tag(argument) + "," + (proc == nullptr ? "null" : "proc") + "," + N(screenSized) + ")");
    Now().indexControls.HandOut(U(out));
    return Now().indexLoads;
}
struct PreviewStands : ListStands {
    shape::StandIn loadPreviewScript{0xb41b50, &LoadUIScript, &StandLoadPreviewScript};
    shape::StandIn loadFromWindow{0x744e65, &cTSUIPropertyTable::LoadFromWindow, &StandLoadFromWindow};
    shape::StandIn scaleBuffer{0x7444d5, &ui_image::ScaleBuffer, &StandScaleBuffer};
};

using Prepare = std::function<void(PreviewScene &)>;

DIFF_TEST(SubNeighborhood_Lifetime, 0x7db721)
{
    PreviewStands stands;
    Both<PreviewScene>(ctx, "constructed", [&](PreviewScene &s) {
        s.Dump("new");
        const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
        Log("tables " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, 0), side, Dialog::kOriginalVTable)) +
            N(vtpair::IsTableOf(vtpair::WordAt(s.object, 8), side, Dialog::kOriginalFaceVTable)));
        if (s.d->mRowHeight != 0) ctx.Fail("ours leaves the row height unset");
        s.AddProperties(s.d->mProperties);
    });
    DestroyedEitherWay<PreviewScene>(ctx, 0x7db7a5, cTSWinProcSubNeighborhoodPreview_Destructor, kDeletingDestructor,
                                     [](PreviewScene &s) {
                                         s.TakeAll();
                                         s.AddProperties(s.d->mProperties);
                                     });
}

DIFF_TEST(SubNeighborhood_Faces, 0x7db89b)
{
    PreviewStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, cITSWinProcSubNeighborhoodPreview::kIID, 0xdeadbeefu}) {
        Both<PreviewScene>(ctx, "iid " + Hex(iid), [&](PreviewScene &s) {
            for (const int face : {0, 8}) {
                void *out = &s;
                const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
                Log("found " + N(found) + (out == &s ? "untouched" : Tag(out)));
                Log("no out " + N(cc_test::CallSlot<bool>(s.Face(face), 0, iid, static_cast<void **>(nullptr))));
                for (const unsigned slot : {1u, 1u, 2u})
                    Log("refs " + Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)));
            }
            const uint32_t one = 1;
            std::memcpy(static_cast<uint8_t *>(s.object) + 4, &one, 4); // back, for the destructor
        });
    }
}

DIFF_TEST(SubNeighborhood_FillWindow, 0x7dbfc0)
{
    PreviewStands stands;
    const auto fill = [&](const std::string &what, Prepare prepare, bool withWindow = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.AddWindows();
            prepare(s);
            WindowMessage message = Message(5);
            s.CallBool("OnGenMessage5", kOnGenMessage5, withWindow ? s.window.get() : nullptr, &message);
            s.Dump("filled");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    };
    fill("everything", [](PreviewScene &) {});
    fill("again", [](PreviewScene &s) { s.TakeAll(); });
    fill("no properties", [](PreviewScene &s) { s.hasStyle = false; });
    fill("only the font property", [](PreviewScene &s) { s.style = {{"kListBoxFont", "f1"}}; });
    fill("no such font", [](PreviewScene &s) { s.fontFound = false; });
    fill("no font service", [](PreviewScene &s) { s.services.erase({kFontServiceId, kFontServiceIid}); });
    fill("no images", [](PreviewScene &s) { s.imagesLoad = false; });
    fill("no default image", [](PreviewScene &s) { s.defaultImageLoads = false; });
    fill("no list", [](PreviewScene &s) { s.window.parts.erase({Dialog::kList, cITSWinListBox::kIid}); });
    fill("no controls", [](PreviewScene &s) {
        s.window.parts.clear();
        s.defaultImageLoads = false;
    });
    fill("no window", [](PreviewScene &s) { s.TakeAll(); }, false);
}

DIFF_TEST(SubNeighborhood_SetUpListBox, 0x7db96a)
{
    PreviewStands stands;
    const auto setUp = [&](const std::string &what, Prepare prepare, uint32_t id = Dialog::kList,
                           uint32_t iid = cITSWinListBox::kIid) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeWindow();
            s.AddWindows();
            s.TakeImages();
            s.d->mFont = s.font.As<cIGZUnknown>();
            s.d->mRowHeight = 19;
            s.d->mColors.mSelectedRow = 0xff010203;
            s.d->mHighlightedRowColor = 0xff040506;
            s.d->mNormalRowColor = 0xff070809;
            s.d->mDisabledRowColor = 0xff0a0b0c;
            prepare(s);
            void *out = nullptr;
            s.CallBool("SetUpListBox", kSetUpListBox, id, iid, &out);
            Log("out " + Tag(out));
        });
    };
    setUp("a list", [](PreviewScene &) {});
    setUp("no arrows", [](PreviewScene &s) { s.d->mScrollbarArrows = nullptr; });
    setUp("no container", [](PreviewScene &s) { s.d->mScrollbarContainer = nullptr; });
    setUp("no thumb", [](PreviewScene &s) { s.d->mScrollbarThumb = nullptr; });
    setUp("not that high", [](PreviewScene &s) {
        s.list.rowHeight = 53;
        s.list.window.area.bottom = 6;
    });
    setUp("another id", [](PreviewScene &) {}, 0x2008);
    setUp("another interface", [](PreviewScene &) {}, Dialog::kList, 0x1111);
    setUp("no window", [](PreviewScene &s) { s.d->mWindow = nullptr; });
}

DIFF_TEST(SubNeighborhood_Keys, 0x7db8ba)
{
    PreviewStands stands;
    const auto send = [&](const std::string &what, WindowMessage message, bool withWindow = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            s.story.text = "typed";
            WindowMessage copy = message;
            s.CallBool("DoWinProcMessage", kDoWinProcMessage, withWindow ? s.window.get() : nullptr, &copy);
        });
    };
    for (const uint32_t key : {0x1bu, 0xdu, 0x1cu, 0u}) {
        send("key " + Hex(key), Message(WindowMessage::kKeyChar, key, 5, 6));
        send("key " + Hex(key) + " in the text", Message(Dialog::kMessageEditKey, 4, key, 6));
        send("key " + Hex(key) + " down", Message(WindowMessage::kKeyDown, key, 5, 6));
    }
    send("Enter without a window", Message(WindowMessage::kKeyChar, 0xd), false);
    send("a command", Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, Dialog::kCancelButton));
}

DIFF_TEST(SubNeighborhood_Buttons, 0x7dc2df)
{
    PreviewStands stands;
    for (const uint32_t button : {0xc1u, 0xc2u, 0xc3u, 0xc4u}) {
        for (const bool withWindow : {true, false}) {
            Both<PreviewScene>(ctx, "button " + Hex(button) + (withWindow ? "" : " no window"), [&](PreviewScene &s) {
                s.TakeAll();
                s.story.text = "typed";
                WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandButtonClick, button);
                void *const window = withWindow ? s.window.get() : nullptr;
                s.CallBool("OnButtonClick", kOnButtonClick, window, &message);
                s.CallBool("OnCommand", kOnCommand, window, &message);
                message.param1 ^= 1;
                s.CallBool("another command", kOnCommand, window, &message);
            });
        }
    }
}

DIFF_TEST(SubNeighborhood_CommitDescription, 0x7dbf9d)
{
    PreviewStands stands;
    for (const int missing : {0, 1, 2}) {
        Both<PreviewScene>(ctx, "without " + N(missing), [&](PreviewScene &s) {
            s.story.text = "typed";
            if (missing != 1) s.TakeStory();
            if (missing != 2) s.Select(s.parentHood);
            s.CallVoid("CommitDescription", kCommitDescription);
        });
    }
}

DIFF_TEST(SubNeighborhood_SelectRow, 0x7dc31d)
{
    PreviewStands stands;
    const auto select = [&](const std::string &what, Prepare prepare, uint32_t control = Dialog::kList) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.TakeAll();
            s.frame.window.area = {5, 6, 105, 86};
            s.AddHoods();
            s.list.SetKeys({4, 2, 0, 17});
            s.list.selected = 1;
            prepare(s);
            WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandRowSelected, control);
            s.CallBool("OnCommand", kOnCommand, s.window.get(), &message);
        });
    };
    select("a row", [](PreviewScene &) {});
    select("the first row", [](PreviewScene &s) { s.list.selected = 0; });
    select("no picture of it", [](PreviewScene &s) { s.ui.found = false; });
    select("no row", [](PreviewScene &s) { s.list.selected = -1; });
    select("no such row", [](PreviewScene &s) { s.list.keyThere = false; });
    select("no such neighbourhood", [](PreviewScene &s) { s.list.selected = 3; });
    select("no picture control", [](PreviewScene &s) { s.d->mPicture = nullptr; });
    select("no text", [](PreviewScene &s) { s.d->mDescription = nullptr; });
    select("no thumbnails", [](PreviewScene &s) { s.ui.hasThumbnails = false; });
    select("no interface services", [](PreviewScene &s) {
        s.cells.Set(kCellUIServices, 0u);
        s.services.clear();
    });
    select("no window manager", [](PreviewScene &s) {
        s.cells.Set(kCellWinMgr, 0u);
        s.services.erase({0xa417445e, 0x5a4});
    });
    select("no list", [](PreviewScene &s) { s.d->mList = nullptr; });
    select("another list", [](PreviewScene &) {}, 0x2008);
}

DIFF_TEST(SubNeighborhood_Choose, 0x7dbabf)
{
    PreviewStands stands;
    const auto choose = [&](const std::string &what, uint32_t kind, int32_t category, Prepare prepare,
                            bool withParent = true) {
        Both<PreviewScene>(ctx, what, [&](PreviewScene &s) {
            s.AddWindows();
            s.AddHoods();
            s.index["Script_" + N(int32_t(kind)) + "_" + N(category)] = "1234abcd";
            s.modal = [&s] {
                s.list.selected = s.list.rows.empty() ? -1 : 0;
                WindowMessage message = Message(WindowMessage::kCommand, Dialog::kCommandRowSelected, Dialog::kList);
                cc_test::CallSlot<bool>(s.object, 13, s.window.get(), &message);
            };
            prepare(s);
            Log("Choose = " + Tag(s.Call<void *>(kChoose, withParent ? s.parentHood.get() : nullptr, kind, category)));
        });
    };
    for (uint32_t kind = 2; kind <= 8; ++kind) {
        choose("kind " + N(int32_t(kind)), kind, 2, [](PreviewScene &) {});
    }
    choose("another category", 4, 3, [](PreviewScene &) {});
    choose("a category without any", 4, 9, [](PreviewScene &) {});
    choose("refused", 4, 2, [](PreviewScene &s) { s.modalAnswer = 0; });
    choose("no parent", 4, 2, [](PreviewScene &) {}, false);
    choose("in another window", 4, 2, [](PreviewScene &s) { s.window.parent = &s.oldParent; });
    choose("no index", 4, 2, [](PreviewScene &s) { s.indexLoads = false; });
    choose("no script of that kind", 4, 2, [](PreviewScene &s) { s.index.clear(); });
    choose("no preview script", 4, 2, [](PreviewScene &s) { s.scriptLoads = false; });
    choose("no window in it", 4, 2, [](PreviewScene &s) { s.scriptHasWindow = false; });
    choose("no host", 4, 2, [](PreviewScene &s) { s.window.faces.clear(); });
    choose("the host refuses", 4, 2, [](PreviewScene &s) { s.hostAnswer = false; });
    choose("no list", 4, 2, [](PreviewScene &s) { s.window.parts.erase({Dialog::kList, cITSWinListBox::kIid}); });
    choose("no neighbourhoods", 4, 2, [](PreviewScene &s) { s.attached.clear(); });
    choose("no neighbourhood manager", 4, 2, [](PreviewScene &s) {
        s.hasManager = false;
        s.modal = [] {};
    });
    choose("no globals", 4, 2, [](PreviewScene &s) {
        s.cells.Set(kCellGlobals, 0u);
        s.modal = [] {};
    });
    choose("no title", 4, 2, [](PreviewScene &s) { s.title.clear(); });
    choose("no title text", 4, 2, [](PreviewScene &s) { s.index.erase("TitleText_4_2"); });
    choose("no window manager", 4, 2, [](PreviewScene &s) { s.services.erase({0xa417445e, 0x5a4}); });
    choose("no main window", 4, 2, [](PreviewScene &s) { s.hasMainWindow = false; });
    choose("already open", 4, 2, [](PreviewScene &s) { s.TakeAll(); });
    choose("the window goes nowhere", 4, 2, [](PreviewScene &s) {
        s.host.Do(7, 1, [](const uint32_t *) { return Al(true); });
    });
}

DIFF_TEST(SubNeighborhood_TextReference, 0x744d24)
{
    PreviewStands stands;
    for (const char *text : {"33,7,7f96c284", "65537,-1,0xCAFE", "", "5", "5,6", ",,", "a,b,c", "1,2,3,4", " 8, 9, 1f"}) {
        for (const char *key : {"key", "nokey"}) {
            std::string answers[2];
            for (const int side : {0, 1}) {
                cTSUIPropertyTable table; // the original reads it as its own
                table.SetProperty("key", text);
                uint16_t words[4] = {0x5555, 0x6666, 0x7777, 0x8888};
                uint32_t group = 0x99999999;
                bool found = false;
                difftest::AllocationCounter counter;
                if (side == 0) {
                    found = ctx.Original<bool(__thiscall *)(cTSUIPropertyTable *, const char *, uint16_t *, uint16_t *,
                                                            uint32_t *)>(0x744d24)(&table, key, &words[0], &words[2], &group);
                } else {
                    found = A::GetTextReference(&table, nullptr, key, &words[0], &words[2], &group);
                }
                const long blocks = long(counter.Blocks());
                answers[side] = N(found) + " " + Hex(words[0]) + " " + Hex(words[1]) + " " + Hex(words[2]) + " " +
                                Hex(words[3]) + " " + Hex(group) + " blocks " + N(int32_t(blocks));
            }
            ++ctx.cases;
            if (answers[0] != answers[1])
                ctx.Fail("'%s' by %s: original %s, ours %s", text, key, answers[0].c_str(), answers[1].c_str());
        }
    }
}

} // namespace sub_neighborhood_test
