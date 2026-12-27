// Differential tests for the album upload dialog's window procedure (nTSUI::cTSWinProcAlbumUpload) (lane 261226w; src/ui/).
// The world: tests/ui_album_widgets_fx.h; how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h; the
// factory: tests/ui_album_and_viewfinder_fx.h. The bodies folded with other classes' are run through the vtables.
//
// Narrowings (what the original does that is not compared; the addresses are the instructions):
//  - 0x613302: a dialog script that does not load faults in the original (0x613342 reads the null control set); ours answers
//    false. Checked on ours alone (AlbumUpload_NoScript).
//  - 0x6135ea: the original takes the row after the last name for a name (0x613660 and 0x6136eb: `jbe`) and hands the map's
//    end out as one, whose string was never made; ours hides the row. That row has no windows where the sides are compared;
//    AlbumUpload_RowAfterTheLast checks ours alone.
// Preconditions (the original uses these unchecked): the script's first window (0x613350) and that the script gave it its
// procedure (0x6133a1), the dialog when its rows or its text are asked for (0x61363c, 0x61351b, 0x6132b2), and five ids of
// each kind for the rows (0x61360c, 0x6136ba).

#include "ui_album_and_viewfinder_fx.h"

#include "ui/cTSWinProcAlbumUpload.h"

namespace clothing_test {
namespace {

using Upload = nTSUI::cTSWinProcAlbumUpload;

const vtpair::Entry kVtPairs[] = {
    {"nTSUI::cTSWinProcAlbumUpload+0", Upload::kOriginalVTable, &Upload::OwnVTable},
    {"nTSUI::cTSWinProcAlbumUpload+8", Upload::kOriginalFaceVTable, &Upload::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr int kFace = 8;
constexpr uint32_t kFirstCaption = 0x5100, kFirstBox = 0x5200; // ids of the tests' rows
constexpr uint32_t kTestRows = Upload::kRowCount + 1; // the last one is not the dialog's: nothing touches it

Entry ProcSlot(uint32_t rva, int slot) { return SlotEntry(rva, 0, slot, Upload::OwnVTable()); }
Entry FaceSlot(uint32_t rva, int slot) { return SlotEntry(rva, kFace, slot, Upload::OwnFaceVTable()); }

const Entry kConstructor{0x6130a2, 0, -1, &nTSUI_cTSWinProcAlbumUpload_Constructor};
const Entry kShowChecks = FaceSlot(0x6135ea, 9);
const Entry kLoadDialog = FaceSlot(0x613302, 4);

bool __fastcall OurButtonClick(Upload *self, void *, Win *window, WindowMessage *message)
{
    return self->OnButtonClick(window, message);
}

// fakes: cIGZWinText
struct TextThing : Thing {
    explicit TextThing(const std::string &name) : Thing(name) { Spy(&cIGZWinText::SetCaption, "SetCaption"); }
};

struct UploadScene : AlbumScene<Upload> {
    UploadScene(difftest::Context &context, int whichSide, bool directRoute)
        : AlbumScene(context, whichSide, directRoute, kConstructor, ProcSlot(0x6131da, 5))
    {
    }
    std::string Fields() override
    {
        std::string text = "window=" + Tag(d->mWindow) + " dialog=" + Tag(d->mDialog) + " page=" + Hex(d->mPage) +
                           " controls=" + RefText(d->mControls) + " first=" + N(d->mFirstRow) + " ids=" +
                           N(int64_t(d->mCaptionIds.size())) + "," + N(int64_t(d->mCheckIds.size())) + " others=" +
                           N(int64_t(d->mUnidentified1c.size())) + "," + RefText(d->mUnidentified28) + "," +
                           N(int64_t(d->mUnidentified44.size())) + " checks:";
        for (const auto &[name, checked] : d->mChecks) text += " " + TextOf(&name) + "=" + N(checked);
        return text;
    }
    void SetChecked(const char *name, bool checked) { CallVoid("SetChecked", FaceSlot(0x6131f9, 6), name, checked); }
    // The dialog's windows for the rows, and `count` names, every other one ticked.
    void SetRows(uint32_t count)
    {
        d->mDialog = window.As<Win>();
        Counted([this] {
            for (uint32_t i = 0; i < kTestRows; ++i) {
                d->mCaptionIds.push_back(kFirstCaption + i);
                d->mCheckIds.push_back(kFirstBox + i);
            }
        });
        for (uint32_t i = 0; i < kTestRows; ++i) {
            NewWindow("caption" + N(i), kFirstCaption + i, window).faces[cIGZWinText::kIID] = &New<TextThing>("text" + N(i));
            NewWindow("box" + N(i), kFirstBox + i, window).faces[cIGZWinBtn::kIID] = &New<ButtonThing>("button" + N(i), i);
        }
        for (uint32_t i = 0; i < count; ++i)
            SetChecked(("name " + N(i) + " that a string has no room for").c_str(), i % 2 == 0);
    }
    void DropWindow(uint32_t id) { window.parts.erase({id, ::cIGZWin::kIid}); }
};

void RunUpload(difftest::Context &ctx, const std::string &what, const std::function<void(UploadScene &)> &body)
{
    RunAlbum<UploadScene>(ctx, what, body);
}

DIFF_TEST(AlbumUpload_Factory, 0x613260)
{
    MadeByFactory(ctx, 0x613260, &Upload::Create, kFace,
                  {{0, Upload::kOriginalVTable}, {kFace, Upload::kOriginalFaceVTable}});
}

DIFF_TEST(AlbumUpload_Lifetime, 0x6130a2)
{
    AlbumStands stands;
    RunUpload(ctx, "constructed", [](UploadScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Upload::kOriginalVTable}, {kFace, Upload::kOriginalFaceVTable}});
        Log("checks at " + Hex(U(cc_test::CallSlot<void *>(s.Face(kFace), 12)) - U(s.object)));
    });
    DestroyedByEither<UploadScene, Upload>(ctx, 0x61315b, &nTSUI_cTSWinProcAlbumUpload_Destructor, ProcSlot(0x6131da, 5),
                                           [](UploadScene &s) {
                                               s.SetRows(3);
                                               s.d->mWindow = s.window.As<Win>();
                                               s.d->mControls = s.controls.As<cIGZScriptableControlSet>();
                                               s.d->mUnidentified28 = s.host.As<cIGZUnknown>();
                                               for (auto *list : {&s.d->mUnidentified1c, &s.d->mUnidentified44}) {
                                                   list->emplace_back(s.cursors.As<cIGZUnknown>());
                                                   list->emplace_back();
                                               }
                                               Log(s.Fields());
                                           });
}

DIFF_TEST(AlbumUpload_QueryInterface, 0x6134c7)
{
    AlbumStands stands;
    for (const uint32_t iid : {1u, uint32_t(cIGZWinProc::kIid), uint32_t(nTSUI::cITSWinProcAlbumUpload::kIid), 0xdeadbeefu})
        RunUpload(ctx, "iid " + Hex(iid), [&](UploadScene &s) {
            AskInterface(s, ProcSlot(0x6134c7, 0), iid, {kFace});
            AskInterface(s, FaceSlot(0x613504, 0), iid, {});
        });
}

DIFF_TEST(AlbumUpload_WindowComesAndGoes, 0x6137a4)
{
    AlbumStands stands;
    const Entry comes = ProcSlot(0x6137a4, 6), goes = ProcSlot(0x6137f6, 7);
    RunUpload(ctx, "window", [&](UploadScene &s) {
        WindowMessage message = Message(0);
        s.CallBool("comes", comes, s.window.get(), &message);
        s.Dump("came");
        Expect(s, Logged("window=window"), "the window is kept");
        s.d->mDialog = s.mainWindow.As<Win>();
        s.d->mControls = s.controls.As<cIGZScriptableControlSet>();
        Log("GetWindow " + Tag(cc_test::CallSlot<void *>(s.Face(kFace), 3)));
        s.CallBool("goes", goes, s.window.get(), &message);
        s.Dump("gone");
        s.CallBool("goes again", goes, s.window.get(), &message);
        s.CallBool("comes, null", comes, static_cast<void *>(nullptr), &message);
    });
}

DIFF_TEST(AlbumUpload_Buttons, 0x6137d8)
{
    AlbumStands stands;
    const Entry click{0x6137b0, 0, -1, Code(&OurButtonClick)};
    for (const uint32_t button : {0x1000u, 0x1001u, 0x1002u, 0x1003u}) {
        for (const uint32_t command : {0x287259f6u, 0x287259f7u, 0u}) {
            RunUpload(ctx, Hex(command) + " of " + Hex(button), [&](UploadScene &s) {
                s.d->mWindow = s.mainWindow.As<Win>();
                s.d->mDialog = s.window.As<Win>();
                WindowMessage message = Message(3, command, button, 0x1001);
                s.CallBool("OnCommand", ProcSlot(0x6137d8, 13), s.oldParent.get(), &message);
                const bool ends = command == 0x287259f6u && (button == 0x1001 || button == 0x1002);
                Expect(s, Logged("EndModal(window," + Hex(button - 0x1001) + ")") == ends, "the two buttons end the dialog");
                s.CallBool("OnButtonClick", click, s.oldParent.get(), &message);
            });
        }
    }
}

// The dialog's script: its controls are handed out and its window told its procedure, as LoadUIScript does.
bool __cdecl StandLoadDialog(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *procedure,
                             cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + Tag(procedure) + "," + N(screenSized) + ")");
    if (!gWorld->scriptHasSet) return false;
    gWorld->controls.HandOut(U(out));
    WindowMessage message{};
    cc_test::CallSlot<bool>(procedure, 6, gWorld->window.get(), &message);
    return true;
}

struct DialogStands : AlbumStands {
    shape::StandIn load{0xb41b50, &LoadUIScript, &StandLoadDialog};
};

DIFF_TEST(AlbumUpload_LoadDialog, 0x613302)
{
    DialogStands stands;
    enum Variant { kPlain, kNoHost, kNoMainWindow, kNoWindowManager, kLarger };
    for (const Variant variant : {kPlain, kNoHost, kNoMainWindow, kNoWindowManager, kLarger}) {
        RunUpload(ctx, "variant " + N(variant), [&](UploadScene &s) {
            if (variant == kNoHost) s.window.faces.erase(cIGZWinProcHost::kIID);
            if (variant == kNoMainWindow) s.hasMainWindow = false;
            if (variant == kNoWindowManager) s.cells.Set(kCellFramework, nullptr);
            if (variant == kLarger) { // than the main window
                s.window.width = 902;
                s.window.height = 604;
            }
            s.CallBool("LoadDialog", kLoadDialog, variant == kLarger ? nullptr : s.oldParent.get());
            s.Dump("loaded");
            if (variant == kPlain) {
                Expect(s, Logged("LoadUIScript(0x6ca51461,oldParent,self,1)") && Logged("host.SetWinProc(self)"), "it loads");
                Expect(s, Logged("window.MoveTo(0xf9,0xc8)"), "it is in the middle");
            }
            if (variant == kLarger) Expect(s, Logged("window.MoveTo(0xffffffcd,0xffffffff)"), "it is in the middle");
            const size_t before = gLog.size();
            s.CallBool("LoadDialog again", kLoadDialog, s.oldParent.get());
            Expect(s, gLog.size() == before + 2, "it is loaded once");
        });
    }
}

DIFF_TEST(AlbumUpload_NoScript, 0x613302)
{
    DialogStands stands;
    gLog.clear();
    UploadScene s(ctx, 1, true);
    s.scriptHasSet = false;
    s.CallBool("LoadDialog", kLoadDialog, s.oldParent.get());
    Expect(s, Logged("LoadDialog = false") && !s.d->mDialog && !Logged("MoveTo"), "no dialog without its script");
    s.Finish();
    Expect(s, Logged("blocks 0/0"), "nothing is left");
    gLog.clear();
    ++ctx.cases;
}

DIFF_TEST(AlbumUpload_Pages, 0x61356d)
{
    AlbumStands stands;
    RunUpload(ctx, "pages", [](UploadScene &s) {
        s.d->mDialog = s.window.As<Win>();
        for (const uint32_t page : {0u, 1u, 1u, 2u, 3u, 4u, 5u, 0u, 0x101u}) {
            s.CallVoid("SetPage", FaceSlot(0x61356d, 5), page);
            s.Dump("page");
        }
        Expect(s, Logged("SetChildFlagNotify(window,0x5000,0x1,0x0)"), "the fourth page is shown");
    });
}

DIFF_TEST(AlbumUpload_Checks, 0x6131f9)
{
    AlbumStands stands;
    const Entry isChecked = FaceSlot(0x613430, 7);
    RunUpload(ctx, "names", [&](UploadScene &s) {
        s.CallBool("IsChecked, none", isChecked, "one");
        const struct {
            const char *name;
            bool checked;
        } set[] = {{"one", true},  {"two", false}, {"", true}, {"One", true}, {"a name that a string has no room for", true},
                   {"one", false}, {"two", true}};
        for (const auto &one : set) s.SetChecked(one.name, one.checked);
        s.Dump("set");
        Expect(s, Logged("checks: =1 One=1 a name that a string has no room for=1 one=0 two=1"), "the names are in order");
        for (const char *name : {"one", "two", "", "One", "ONE", "a name that a string has no room for", "a name", "zzz"})
            s.CallBool(name, isChecked, name);
        s.Dump("asked"); // asking adds none
        for (int i = 0; i < 2; ++i) {
            s.CallVoid("ClearChecks", FaceSlot(0x613258, 8));
            s.Dump("cleared");
        }
        s.SetChecked("again", true);
        s.CallBool("again", isChecked, "again");
    });
}

DIFF_TEST(AlbumUpload_Rows, 0x6135ea)
{
    AlbumStands stands;
    for (const uint32_t count : {0u, 1u, 3u, 5u, 8u}) {
        for (const uint32_t first : {0u, 1u, 3u, 6u}) {
            RunUpload(ctx, N(count) + " names from " + N(first), [&](UploadScene &s) {
                s.SetRows(count);
                s.d->mFirstRow = first;
                const uint32_t afterLast = count - first; // narrowed: 0x613660, 0x6136eb
                s.DropWindow(kFirstCaption + afterLast);
                s.DropWindow(kFirstBox + afterLast);
                s.CallVoid("ShowChecks", kShowChecks);
                s.Dump("shown");
                if (count == 8 && first == 1) {
                    Expect(s, Logged("text0.SetCaption(\"name 1 that a string has no room for\")") &&
                                  Logged("text4.SetCaption(\"name 5 that") && Logged("button0.SetOff") &&
                                  Logged("button1.SetOn") && Logged("box4.SetVisible(0x1)") && !Logged("caption5."),
                           "the rows have the names from the first");
                }
                if (count == 1 && first == 0)
                    Expect(s, Logged("caption2.Hide") && Logged("box4.Hide"), "the others are hidden");
            });
        }
    }
    RunUpload(ctx, "missing windows", [&](UploadScene &s) {
        s.SetRows(8);
        s.DropWindow(kFirstCaption);
        s.DropWindow(kFirstBox + 1);
        s.window.parts.at({kFirstCaption + 2, ::cIGZWin::kIid})->faces.erase(cIGZWinText::kIID);
        s.window.parts.at({kFirstBox + 2, ::cIGZWin::kIid})->faces.erase(cIGZWinBtn::kIID);
        s.CallVoid("ShowChecks", kShowChecks);
        Expect(s, Logged("caption2.SetVisible") && !Logged("text2.") && !Logged("caption0.") && Logged("button0.SetOn"),
               "the rows do without");
    });
}

DIFF_TEST(AlbumUpload_RowAfterTheLast, 0x6135ea)
{
    AlbumStands stands;
    gLog.clear();
    UploadScene s(ctx, 1, true);
    s.SetRows(2);
    s.CallVoid("ShowChecks", kShowChecks);
    Expect(s, Logged("caption1.SetVisible(0x1)") && Logged("caption2.Hide") && Logged("box2.Hide") &&
                  !Logged("text2.SetCaption"),
           "the row after the last name is hidden");
    s.Finish();
    Expect(s, Logged("blocks 0/0"), "nothing is left");
    gLog.clear();
    ++ctx.cases;
}

DIFF_TEST(AlbumUpload_Text, 0x61350c)
{
    AlbumStands stands;
    for (const bool hasField : {true, false}) {
        RunUpload(ctx, hasField ? "field" : "no field", [&](UploadScene &s) {
            s.d->mDialog = s.window.As<Win>();
            EditThing &field = s.New<EditThing>("field", 0x3001);
            if (hasField) s.window.parts[{0x3001, cIGZWinTextEdit::kIID}] = &field;
            const cRZString text("typed");
            cRZString out("before");
            s.CallVoid("SetText", FaceSlot(0x61350c, 10), static_cast<const cIGZString *>(&text));
            s.CallVoid("GetText", FaceSlot(0x6132a3, 11), static_cast<cIGZString *>(&out));
            Log("text " + TextOf(&out));
            Expect(s, Logged(hasField ? "text typed" : "text before"), "the field's text");
            if (hasField) Expect(s, Logged("field.SetText(\"typed\",0x0)"), "nobody is notified");
        });
    }
}

} // namespace
} // namespace clothing_test
