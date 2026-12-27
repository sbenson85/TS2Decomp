// Differential tests for cTSWinPictureDialog (src/ui/cTSWinPictureDialog.h), cTSWinObjectDialogWrapper
// (src/ui/cTSWinObjectDialogWrapper.h) and ui_text::LongestWordWidth. Each side's object is built by its own constructor
// and called through its own vtables, on every face. Three seeds in four take a cTSWinPictureDialog, the fourth a
// cTSWinObjectDialogWrapper.
//
// Narrowings:
//   0x5c457c (cTSWinPictureDialog's constructor) stores the placement at 0x5c46c8 but never the anchor (+0x18c), and
//     without a control manager it leaves at 0x5c46ed, before its stores of +0x1a0 (0x5c496f) and +0x19c (0x5c497c).
//     The anchor is copied in by SetPlacement (0x5c6bd4) before any placement reads it, LayoutAndPlace clears +0x1a0
//     (0x5c5e23) and nothing reads +0x19c, so ours clears them and the test does the same on both sides after the
//     constructor.
//   0x5c453c (cTSWinObjectDialogWrapper's constructor) returns after its last store, the wrapper face's vtable at
//     0x5c456f, without having set the object dialog (+0x1ac). Its callers set that at once through slot 5: the same.
//   0x5c6c08 (SetTitle) only runs with a control manager: the original reads its table unchecked at 0x5c6c45.
//   0x5c5790 (Layout) only runs with the message's font there: the original reads its table unchecked at 0x5c58e1.
//   0x5c51fb (SetMessage) only runs with the message's control there: the original reads its table unchecked at 0x5c51fe.
#include "ui/cGZWinTextEdit.h" // before the headers that bring in the Windows FindText macro

#include "free_recorder.h"
#include "ts/cTSString.h"
#include "ui_win_picture_dialog_fx.h"

using namespace picdlg;

namespace {

const vtpair::Entry kPairs[] = {
    {"cTSWinPictureDialog", cTSWinPictureDialog::kOriginalVTable, &cTSWinPictureDialog::OwnVTable},
    {"cTSWinPictureDialog_dialog", cTSWinPictureDialog::kOriginalDialogVTable, &cTSWinPictureDialog::OwnDialogVTable},
    {"cTSWinPictureDialog_msgbox", cTSWinPictureDialog::kOriginalMsgBoxVTable, &cTSWinPictureDialog::OwnMsgBoxVTable},
    {"cTSWinObjectDialogWrapper", cTSWinObjectDialogWrapper::kOriginalVTable, &cTSWinObjectDialogWrapper::OwnVTable},
    {"cTSWinObjectDialogWrapper_dialog", cTSWinObjectDialogWrapper::kOriginalDialogVTable,
     &cTSWinObjectDialogWrapper::OwnDialogVTable},
    {"cTSWinObjectDialogWrapper_msgbox", cTSWinObjectDialogWrapper::kOriginalMsgBoxVTable,
     &cTSWinObjectDialogWrapper::OwnMsgBoxVTable},
    {"cTSWinObjectDialogWrapper_wrapper", cTSWinObjectDialogWrapper::kOriginalWrapperVTable,
     &cTSWinObjectDialogWrapper::OwnWrapperVTable},
};
REGISTER_VT_PAIRS(kPairs);

using MsgBox = cGZWinMsgBox;

const char *const kTexts[] = {
    "",
    "Yes",
    "a word",
    "Two lines\nof text, the second longer",
    "The quick brown fox jumps over the lazy dog, and then it does so again because once was not enough.",
    "A very long message. It goes on for several sentences, so that it has to wrap at every width the dialog tries, and "
    "so that beside a picture it is a good deal taller than the picture is. Incomprehensibilities are its longest word. "
    "It ends here, after one more sentence that says nothing at all about anything in particular.",
};
const cIGZString *Text(cRZString &storage, uint32_t which)
{
    storage = kTexts[which % std::size(kTexts)];
    return &storage;
}

const uint32_t kButtonIds[] = {
    2, 3, 4, MsgBox::kButtonAbort, MsgBox::kButtonCancel, MsgBox::kButtonIgnore, MsgBox::kButtonNo, MsgBox::kButtonOK,
    MsgBox::kButtonRetry, MsgBox::kButtonYes, 0x11223344, 0,
};

// The dialog's slots by name (the cITSWinPictureDialog face).
void AddButton(const Object &o, const char *label, uint32_t id)
{
    const cRZString text(label);
    Call<void>(o.Dialog(), 5, static_cast<const cIGZString *>(&text), id);
}
void SetTitle(const Object &o, uint32_t which)
{
    cRZString text;
    Call<void>(o.Dialog(), 17, Text(text, which));
}
void SetMessage(const Object &o, uint32_t which)
{
    cRZString text;
    Call<void>(o.Dialog(), 10, Text(text, which));
}
void SetPicture(const Object &o, std::mt19937 &rng)
{
    const cGZRect source{Pick(rng, 0, 9), Pick(rng, 0, 9), Pick(rng, 20, 300), Pick(rng, 12, 260)};
    Call<void>(o.Dialog(), 12, static_cast<void *>(&gPicture), &source);
}
void AddTextEdit(const Object &o, uint32_t which, uint32_t id)
{
    cRZString text;
    Call<void>(o.Dialog(), 8, Text(text, which), id);
}

// Buttons, a title, a message, a picture and a text edit, each or not.
void Furnish(const Object &o, std::mt19937 &rng)
{
    static const char *const kLabels[] = {"One", "Another", "A third button", "4", "Fifth"};
    const uint32_t buttons = rng() % 6;
    for (uint32_t i = 0; i < buttons; ++i) AddButton(o, kLabels[i], kButtonIds[(rng() % 4) * 3 + i % 3]);
    if (rng() % 3) SetTitle(o, rng());
    if (rng() % 8) SetMessage(o, rng());
    if (rng() % 2) SetPicture(o, rng);
    if (rng() % 3 == 0) AddTextEdit(o, rng(), 0x77);
    if (rng() % 3 == 0) Call<void>(o.Dialog(), 7, uint32_t(0x99));
}

} // namespace

// The constructors 0x5c457c and 0x5c453c with every service missing or refusing in turn, QueryInterface through every
// face's slot 0 (0x5c6a21 and its thunks 0x5c6a76 and 0x5c6a81; 0x5c69c8 and 0x5c6a0b, 0x5c6a16 and 0x5c6a00), the
// counting slots (the wrapper face's thunks 0x5c51b7 and 0x5c6a91), GetWindow (0x5b8509 and its thunks 0x5c5203 and
// 0x5c520b), and the destructors 0x5c4a8b and 0x5c4a27 with the references the constructor took.
DIFF_TEST(PictureDialog_Lifecycle, 0x5c457c)
{
    Check(
        ctx, "PictureDialog_Lifecycle", 128,
        [](uint32_t seed, std::mt19937 &) {
            const uint32_t how = seed / 4;
            gScript.hasControls = how % 8 != 1;
            gScript.failControls = how % 8 == 2 ? 1 : how % 8 == 3 ? 2 : how % 8 == 4 ? 3 : 0;
            gScript.hasTarget = how % 8 != 5;
            gScript.targetTakesWindow = how % 8 != 6;
        },
        [](const Object &o, uint32_t seed, std::mt19937 &) {
            Dump(o);
            const uint32_t iids[] = {1u,         0x22ba0121u, 0xe98b2f57u, cITSWinPictureDialog::kIID, cIGZWinMsgBox::kIID,
                                     0x2797f007, 0x99887766u};
            void *const faces[] = {o.Main(), o.Dialog(), o.MsgBox(), o.wrapper ? o.Wrapper() : o.Main()};
            for (void *face : faces) {
                for (uint32_t iid : iids) {
                    void *out = nullptr;
                    const bool answered = Call<bool>(face, 0, iid, &out);
                    Note("QueryInterface", {iid, uint32_t(answered), drawfx::Ptr(out), o.dialog->mRefCount});
                }
                for (uint32_t iid : {cITSWinPictureDialog::kIID, cIGZWinMsgBox::kIID, cITSWinObjectDialogWrapper::kIID}) {
                    if (!o.wrapper && iid == cITSWinObjectDialogWrapper::kIID) continue;
                    Note("no out pointer", uint32_t(Call<bool>(face, 0, iid, static_cast<void **>(nullptr))));
                }
                Note("AddRef", Call<uint32_t>(face, 1));
                Note("Release", Call<uint32_t>(face, 2));
                if (face != o.Main()) Note("GetWindow", drawfx::Ptr(Call<void *>(face, 3)));
            }
            if (o.wrapper) Call<bool>(o.Wrapper(), 5, static_cast<void *>(&gObjectDialog));
            // Destroyed open: the wrapper's destructor closes the dialog, the picture dialog's leaves that to cGZWin's.
            if (seed % 8 < 4 && o.dialog->mMessage) {
                Call<bool>(o.Main(), 4);
                Note("opened", o.dialog->mFlags);
            }
        });
}

// The factories 0x5c62be and 0x5c627b: a block of the class's size, the face the class's callers ask for, and the last
// Release destroying it (slot 170: 0x5c4bf6, 0x5c4bd4).
DIFF_TEST(PictureDialog_Create, 0x5c62be)
{
    World world;
    for (uint32_t seed = 0; seed < 16; ++seed) {
        const bool wrapper = seed % 2 != 0;
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] { Build(seed); },
                [&] {
                    PlaceCells();
                    difftest::AllocationCounter blocks;
                    void *face;
                    if (side == 0) {
                        face = ctx.Original<void *(__cdecl *)()>(wrapper ? 0x5c627b : 0x5c62be)();
                    } else {
                        face = wrapper ? static_cast<void *>(cTSWinObjectDialogWrapper::Create())
                                       : static_cast<void *>(cTSWinPictureDialog::Create());
                    }
                    void *const window = static_cast<uint8_t *>(face) - (wrapper ? 0x1a8 : 0xf8);
                    Note("size", uint32_t(HeapSize(GetProcessHeap(), 0, window)));
                    Note("AddRef", Call<uint32_t>(face, 1));
                    Note("window", uint32_t(Call<void *>(face, 3) == window));
                    const Object object{static_cast<cTSWinPictureDialog *>(window), side == 1, wrapper};
                    SettleUnset(object);
                    Dump(object);
                    Note("Release", Call<uint32_t>(face, 2));
                    Note("blocks left", uint32_t(blocks.Blocks()));
                    NoteRefs();
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "PictureDialog_Create", seed, errors)) break;
    }
}

// The setters and getters of every face, and the slots the classes answer without looking at anything:
//   the window       SetPlacement 0x5c6bbe, slot 178 0x5c6d38, CancelTimeout 0x5c630d, SetAreaRect 0x5c6acd,
//                    SetArea 0x5c6af5
//   the dialog       SetTextValidator 0x5c51a1, SetMessage 0x5c51fb, SetDialogArea 0x5c6b4c, SetPicture 0x5c6b7d,
//                    SetWholePicture 0x5c6b57, SetKeyForButton 0x5c6b9d, SetTimeout 0x5c6bf7
//   the wrapper      GetPictureDialog 0x5c5216, ClearObjectDialog 0x5c5295
DIFF_TEST(PictureDialog_Properties, 0x5c6bbe)
{
    Check(ctx, "PictureDialog_Properties", 160, NoScript, [](const Object &o, uint32_t seed, std::mt19937 &rng) {
        const cGZRect anchor{int32_t(rng()), int32_t(rng()), int32_t(rng()), int32_t(rng())};
        for (uint32_t placement : {uint32_t(rng() % 5), 1u, 2u, uint32_t(rng())}) {
            Call<void>(o.Main(), 177, placement, rng() % 2 ? &anchor : nullptr);
            Note("placement", o.dialog->mPlacement);
        }
        Call<void>(o.Main(), 178, std::bit_cast<float>(0x3f000000u + (rng() >> 9)));
        Call<void>(o.Main(), 176, uint32_t(rng()), uint32_t(rng()));
        Note("mouse down", Call<bool>(o.Main(), 155, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())));
        Note("mouse up", Call<bool>(o.Main(), 157, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())));
        Call<void>(o.Main(), 174);

        Call<void>(o.Dialog(), 9, seed % 3 ? &Validate : nullptr, uint32_t(rng()));
        Call<void>(o.Dialog(), 16, uint32_t(rng()), uint32_t(rng()));
        for (int i = 0; i < 3; ++i) Call<void>(o.Dialog(), 14, uint32_t(rng()), rng() % 3 ? uint32_t(rng() % 30) : 0x1bu);
        Call<void>(o.Dialog(), 15, uint32_t(rng() << 8 | rng() % 2));
        if (rng() % 2) SetPicture(o, rng);
        if (rng() % 2) Call<void>(o.Dialog(), 13, static_cast<void *>(&gPicture));
        SetMessage(o, rng());

        Call<void>(o.MsgBox(), 6); // an empty body on both sides (0x140fe0): it answers nothing
        Call<void>(o.MsgBox(), 7, uint32_t(rng()), uint32_t(rng()), uint32_t(rng()));
        Call<void>(o.MsgBox(), 8, uint32_t(rng()));
        if (rng() % 2) SetTitle(o, rng());
        Note("caption label", drawfx::Ptr(Call<void *>(o.MsgBox(), 11)));
        Note("message label", drawfx::Ptr(Call<void *>(o.MsgBox(), 12)));

        // The areas: only a different one is passed on to the window.
        const int32_t area[4] = {Pick(rng, 0, 90), Pick(rng, 0, 90), Pick(rng, 100, 300), Pick(rng, 100, 300)};
        for (int i = 0; i < 6; ++i) {
            int32_t next[4];
            std::memcpy(next, area, sizeof(next));
            if (i % 2) ++next[rng() % 4];
            o.dialog->mScreenArea[0] = 0x5555; // written again when the window takes the area
            if (i < 2) {
                Call<void>(o.Main(), 63, &next[0]);
            } else if (i < 4) {
                Call<void>(o.Main(), 64, next[0], next[1], next[2], next[3]);
            } else {
                Call<void>(o.Dialog(), 11, &next[0]);
            }
            NoteRect("area", o.dialog->mArea);
            Note("moved", {uint32_t(o.dialog->mScreenArea[0]), o.dialog->mFlags});
            o.dialog->mScreenArea[0] = 0x5555;
            std::memcpy(next, o.dialog->mArea, sizeof(next));
            Call<void>(o.Main(), 63, &next[0]);
            Note("not moved", uint32_t(o.dialog->mScreenArea[0]));
            Call<void>(o.Main(), 64, next[0], next[1], next[2], next[3]);
            Note("not moved", uint32_t(o.dialog->mScreenArea[0]));
        }
        if (o.wrapper) {
            Note("GetPictureDialog", drawfx::Ptr(Call<void *>(o.Wrapper(), 4)));
            Note("SetObjectDialog", Call<bool>(o.Wrapper(), 5, static_cast<void *>(&gObjectDialog)));
            Dump(o);
            if (seed & 4) Call<void>(o.Wrapper(), 6);
        }
    });
}

// The controls: 0x5c4c18, 0x5c4e6b, 0x5c4e5a, 0x5c4fda, 0x5c6c08, with the control manager, the control, the image, the
// font, the command target and the insertion each there or not, and more of each than the dialog takes. Then what the
// getters find: GetTextEdit 0x5c665e, GetEditText 0x5c6667, GetFirstButton 0x5c6562 and GetLastButton 0x5c64d7.
DIFF_TEST(PictureDialog_AddControls, 0x5c4c18)
{
    Check(
        ctx, "PictureDialog_AddControls", 400,
        [](uint32_t seed, std::mt19937 &rng) {
            gScript.failControls = rng() % 3 == 0 ? rng() & 0xfc : 0; // the constructor's two are there
            gScript.failInsert = rng() % 3 == 0 ? rng() & 0xfc : 0;
            gScript.hasImage = rng() % 4 != 0;
            gScript.hasFont = rng() % 3 != 0;
            gScript.hasTarget = seed % 5 != 0;
        },
        [](const Object &o, uint32_t, std::mt19937 &rng) {
            const bool controls = rng() % 6 != 0;
            if (!controls) gCells->Set(kCellControls, 0u);
            for (int i = 0; i < 9; ++i) {
                const uint32_t id = kButtonIds[rng() % std::size(kButtonIds)];
                switch (rng() % 5) {
                case 0:
                case 1: AddButton(o, kTexts[rng() % 4], id); break;
                case 2: Call<void>(o.Dialog(), 6, id, uint32_t(rng() | 0x80000000u)); break;
                case 3: AddTextEdit(o, rng(), id); break;
                case 4:
                    if (rng() % 2) Call<void>(o.Dialog(), 7, id);
                    else if (controls) SetTitle(o, rng());
                    break;
                }
            }
            for (uint32_t id : {0x53018147u, uint32_t(rng())}) {
                Note("GetTextEdit", drawfx::Ptr(Call<void *>(o.Main(), 175, id)));
                cRZString text("before");
                Note("GetEditText", Call<bool>(o.Dialog(), 4, id, static_cast<cIGZString *>(&text)));
                Note("text", {text.Strlen(), uint32_t(uint8_t(text.ToChar()[0]))});
            }
            Note("first button", drawfx::Ptr(Call<void *>(o.MsgBox(), 9)));
            Note("last button", drawfx::Ptr(Call<void *>(o.MsgBox(), 10)));
        });
}

// The message box, with a caption (0x5c529a) and without (0x5c5742): every style, with junk in the style's high word, and
// each label asked of its string table.
namespace {
cTSString *__fastcall StandTableText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
{
    Note("string table", {table & 0xffff, entry & 0xffff, group, type});
    self->ConstructEmpty();
    char text[32];
    std::snprintf(text, sizeof(text), "%u of %u", entry & 0xffff, table & 0xffff);
    self->mString = text;
    return self;
}
} // namespace
DIFF_TEST(PictureDialog_MessageBox, 0x5c529a)
{
    shape::StandIn tableText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &StandTableText};
    Check(ctx, "PictureDialog_MessageBox", 180, NoScript, [](const Object &o, uint32_t seed, std::mt19937 &rng) {
        const uint32_t style = (rng() << 16) | (seed % 10 == 9 ? 0x8000u + rng() % 0x100 : seed % 10);
        cRZString text, caption;
        Text(text, rng());
        Text(caption, rng());
        if (seed % 3) {
            Note("InitTextAndCaption", Call<bool>(o.MsgBox(), 5, static_cast<const cIGZString *>(&text),
                                                  static_cast<const cIGZString *>(&caption), style));
        } else {
            Note("InitText", Call<bool>(o.MsgBox(), 4, static_cast<const cIGZString *>(&text), style));
        }
        Note("first button", drawfx::Ptr(Call<void *>(o.MsgBox(), 9)));
        Note("last button", drawfx::Ptr(Call<void *>(o.MsgBox(), 10)));
        for (uint32_t key : {0xdu, 0x1bu}) Note("key", Call<bool>(o.Main(), 151, key, 0u));
    });
}

// Presses: 0x5c6368 (keys), 0x5c634b and 0x5c6318 (commands), 0x5c5228, the timeout's callback 0x5c70b3; and 0x5c5d8a,
// 0x5c63b1.
DIFF_TEST(PictureDialog_Messages, 0x5c5228)
{
    Check(ctx, "PictureDialog_Messages", 320, NoScript, [](const Object &o, uint32_t seed, std::mt19937 &rng) {
        AddButton(o, "A", MsgBox::kButtonOK);
        if (rng() % 2) AddButton(o, "B", MsgBox::kButtonCancel);
        if (rng() % 2) AddButton(o, "C", 0x31);
        if (rng() % 3) AddTextEdit(o, 1, 0x77);
        if (rng() % 3) Call<void>(o.Dialog(), 9, &Validate, rng() % 3 ? MsgBox::kButtonOK : 0x1234u);
        Call<void>(o.Dialog(), 14, 0x31u, 0x20u);
        Call<void>(o.Dialog(), 14, 0x555u, 0x21u); // no such button
        Call<void>(o.Dialog(), 16, 0x31u, 700u);
        o.dialog->mParent = reinterpret_cast<ifaces::cIGZWin *>(seed % 3 ? &gMain : &gOther);
        if (o.wrapper && seed & 4) Call<bool>(o.Wrapper(), 5, static_cast<void *>(&gObjectDialog));
        o.dialog->mPressCount = rng() % 4 ? 0 : rng() % 3 ? 1 : 0xffffffffu;

        for (int i = 0; i < 6; ++i) {
            static const uint32_t kKeys[] = {0xd, 0x1b, 0x20, 0x21, 0x22};
            switch (rng() % 5) {
            case 0:
                Note("key", Call<bool>(o.Main(), 151, kKeys[rng() % 5], rng() % 4 ? 0u : uint32_t(rng())));
                break;
            case 1:
                Note("command", Call<bool>(o.Main(), 165, rng() % 4 ? MsgBox::kCommandButtonClick : uint32_t(rng()),
                                           rng() % 2 ? MsgBox::kButtonOK : 0x31u));
                break;
            case 2: Note("press", Call<bool>(o.Main(), 179, rng() % 2 ? MsgBox::kButtonCancel : 0x31u)); break;
            case 3: {
                WindowMessage message{};
                message.id = rng() % 4 ? cGZWinTextEdit::kNotifyTextChanged : uint32_t(WindowMessage::kCommand);
                message.param1 = int32_t(MsgBox::kCommandButtonClick);
                message.param2 = int32_t(MsgBox::kButtonOK);
                Note("message", Call<bool>(o.Main(), 3, &message));
                break;
            }
            case 4:
                Note("focus", Call<bool>(o.Main(), 153, rng() % 2 ? static_cast<void *>(&gOther) : nullptr));
                break;
            }
            Note("presses", o.dialog->mPressCount);
        }
        const auto onTimeout = o.ours ? &cTSWinPictureDialogAdapters::OnTimeout
                                      : reinterpret_cast<void(__cdecl *)(void *)>(GameAddress<void>(0x5c70b3));
        onTimeout(o.dialog);
        onTimeout(nullptr);
        o.dialog->mParent = nullptr;
    });
}

// The measuring helpers on their own: 0x5c701b and 0x5c6e51, then 0x5c63ed, which measures the title for the picture's
// place.
DIFF_TEST(PictureDialog_Measure, 0x5c6e51)
{
    using SizeFn = bool(__thiscall *)(void *, int32_t *);
    const auto measureTitle = ctx.Original<SizeFn>(0x5c701b);
    const auto layoutButtons = ctx.Original<SizeFn>(0x5c6e51);
    Check(
        ctx, "PictureDialog_Measure", 500,
        [](uint32_t seed, std::mt19937 &rng) {
            // Widths about the least width (0x52 with the padding of 0x10) and about 0x14 from each other.
            const int32_t base = seed % 3 ? Pick(rng, 0x30, 0x60) : Pick(rng, 0x42, 0x90);
            for (int32_t &width : gScript.textWidth) {
                width = base + (seed % 2 ? 0x14 * Pick(rng, 0, 3) + Pick(rng, -1, 1) : Pick(rng, 0, 0x50));
            }
            for (int32_t &height : gScript.textHeight) height = Pick(rng, 5, 40);
        },
        [&](const Object &o, uint32_t seed, std::mt19937 &rng) {
            for (uint32_t i = 0; i < seed % 7; ++i) {
                AddButton(o, "Label", 0x100 + i);
                Control &button = gControl[gScript.created - 1];
                button.win.value[kWidth] = uint32_t(button.textWidth);
                button.win.value[kHeight] = uint32_t(button.textHeight);
            }
            if (rng() % 3) SetTitle(o, rng());
            int32_t size[4] = {-1, -2, -3, -4};
            Note("LayoutButtons", o.ours ? cTSWinPictureDialogAdapters::LayoutButtons(o.dialog, nullptr, size)
                                         : layoutButtons(o.dialog, size));
            NoteRect("buttons", size);
            Note("MeasureTitle", o.ours ? cTSWinPictureDialogAdapters::MeasureTitle(o.dialog, nullptr, size)
                                        : measureTitle(o.dialog, size));
            NoteRect("title", size);

            o.dialog->mDrawContext = reinterpret_cast<cIGZDrawContext *>(&gDraw);
            for (int32_t &v : o.dialog->mLocalArea) v = Pick(rng, 0, 500);
            if (rng() % 2) SetPicture(o, rng);
            if (rng() % 2) {
                ++gBackground.refs;
                o.dialog->mBackground = reinterpret_cast<cIGZBuffer *>(&gBackground);
            }
            Note("Draw", Call<bool>(o.Main(), 101));
            o.dialog->mDrawContext = nullptr;
        });
}

// Layout, 0x5c5790: titles, messages, pictures, buttons and text edits of every size, with the message breaking beside
// the picture and going on below it.
DIFF_TEST(PictureDialog_Layout, 0x5c5790)
{
    const auto layout = ctx.Original<void(__thiscall *)(void *)>(0x5c5790);
    uint32_t overflows = 0, plain = 0;
    Check(
        ctx, "PictureDialog_Layout", 1200,
        [](uint32_t seed, std::mt19937 &rng) {
            gScript.breakChars = seed % 4 == 0 ? Pick(rng, 1, 90) : 0;
            if (seed % 5 == 0) gScript.charWidth = Pick(rng, 1, 3);
            if (seed % 7 == 0) gScript.messageFont = rng();
            if (seed % 6 == 0) {
                for (int32_t &height : gScript.textHeight) height = Pick(rng, 60, 130);
            }
        },
        [&](const Object &o, uint32_t, std::mt19937 &rng) {
            Furnish(o, rng);
            if (o.ours) {
                cTSWinPictureDialogAdapters::Layout(o.dialog, nullptr);
            } else {
                layout(o.dialog);
            }
            for (unsigned i = 0; i < gScript.created; ++i) Note("caption", gControl[i].caption.Strlen());
            ++(gControl[1].caption.Strlen() ? overflows : plain);
        });
    if (!overflows || !plain) ctx.Fail("layouts with the message going on below: %u, without: %u", overflows, plain);
}

// LayoutAndPlace, 0x5c5e1a: anchors all over and past the main window, near its edges and on its middle lines.
DIFF_TEST(PictureDialog_Placement, 0x5c5e1a)
{
    Check(ctx, "PictureDialog_Placement", 1600, NoScript, [](const Object &o, uint32_t seed, std::mt19937 &rng) {
        SetMessage(o, rng() % 3);
        if (rng() % 2) SetTitle(o, rng() % 4);
        if (rng() % 2) AddButton(o, "Label", 5);
        const int32_t *const main = gScript.mainArea;
        const int32_t width = main[2] - main[0], height = main[3] - main[1];
        cGZRect anchor;
        switch (rng() % 4) {
        case 0: // small, anywhere
            anchor.left = main[0] + Pick(rng, -60, width);
            anchor.top = main[1] + Pick(rng, -60, height);
            anchor.right = anchor.left + Pick(rng, 0, 150);
            anchor.bottom = anchor.top + Pick(rng, 0, 150);
            break;
        case 1: // tall enough to leave no room above or below
            anchor = {main[0] + Pick(rng, 0, width), Pick(rng, 0, height / 3), 0, main[3] - Pick(rng, 0, height / 3)};
            anchor.right = anchor.left + Pick(rng, 1, 300);
            break;
        case 2: { // about the middle, the same on both sides of it or a pixel off
            const int32_t x = (main[0] + main[2]) / 2, y = (main[1] + main[3]) / 2;
            const int32_t w = Pick(rng, 1, 90), h = Pick(rng, 1, 90);
            anchor = {x - w + Pick(rng, 0, 1), y - h + Pick(rng, 0, 1), x + w, y + h};
            break;
        }
        default: // outside the main window
            anchor = {main[2] + 5, main[3] + 5, main[2] + 50, main[3] + 40};
            if (rng() % 2) anchor = {-50, -40, -5, -1};
            break;
        }
        Call<void>(o.Main(), 177, uint32_t(seed % 8 == 0 ? 3 : seed % 8 == 1 ? 0 : 1 + rng() % 2), &anchor);
        Call<void>(o.Dialog(), 15, uint32_t(rng() % 2));
        o.dialog->mFlags |= rng() % 2 ? 0x1000 : 0;
        o.dialog->mPressCount = rng() % 3;
        Call<void>(o.Main(), 173);
        NoteRect("placed", o.dialog->mArea);

        // The dialog just fits above the anchor, just does not, and the same below: its own height is known now.
        const int32_t tall = o.dialog->mArea[3] - o.dialog->mArea[1];
        const int32_t slack = Pick(rng, -2, 2);
        cGZRect tight{anchor.left, tall + 10 + slack, anchor.right, tall + 40};
        if (seed & 1) {
            tight.top = Pick(rng, 0, tall + 9);
            tight.bottom = main[3] - 10 - tall + slack;
        }
        if (seed & 2) { // the same room on either side
            tight.top = Pick(rng, 5, tall);
            tight.bottom = main[3] - tight.top + slack;
        }
        Call<void>(o.Main(), 177, 2u, &tight);
        Call<void>(o.Main(), 173);
    });
}

// Activate 0x5c6694 and Teardown 0x5c6d49: opened and closed twice, each service there or not.
DIFF_TEST(PictureDialog_ActivateTeardown, 0x5c6694)
{
    Check(
        ctx, "PictureDialog_ActivateTeardown", 480,
        [](uint32_t seed, std::mt19937 &rng) {
            gScript.hasImage = rng() % 4 != 0;
            gScript.hasServices = rng() % 4 != 0;
            gScript.hasCommands = rng() % 4 != 0;
            gScript.hasTarget = seed % 5 != 0;
        },
        [](const Object &o, uint32_t seed, std::mt19937 &rng) {
            static const uint32_t kIds[] = {0x8c3512b2, 0x8c3512b6, 0xec360e31, 0x1234, 0xffffffff};
            Furnish(o, rng);
            Call<void>(o.Main(), 79, kIds[rng() % std::size(kIds)]);
            if (rng() % 2) Call<void>(o.Dialog(), 9, &Validate, 2u);
            Call<void>(o.Dialog(), 16, rng() % 3 ? uint32_t(0x31) : 0u, rng() % 3 ? uint32_t(rng() % 5000) : 0u);
            Call<void>(o.Dialog(), 15, uint32_t(rng() % 2));
            if (rng() % 2) {
                o.dialog->mFlags |= 0x1000;
                const cGZRect anchor{100, 150, 240, 260};
                Call<void>(o.Main(), 177, uint32_t(rng() % 3), &anchor);
            }
            Note("closed", Call<bool>(o.Main(), 5));
            if (seed % 6 == 1) gCells->Set(kCellControls, 0u); // the layout has its fonts from another cell
            Note("Activate", Call<bool>(o.Main(), 4));
            Dump(o);
            Note("again", Call<bool>(o.Main(), 4));
            if (gTimerCallback) {
                Note("timer data", drawfx::Ptr(gTimerData));
                gTimerCallback(gTimerData);
            }
            if (seed % 4) {
                if (rng() % 2) gCells->Set(kCellServices, 0u);
                Note("Teardown", Call<bool>(o.Main(), 5));
                Dump(o);
                Note("again", Call<bool>(o.Main(), 5));
            }
        });
}

// 0x7432c8: words of every length between spaces of every kind and bytes past ASCII; without the font 0.
DIFF_TEST(UiText_LongestWordWidth, 0x7432c8)
{
    using Fn = uint32_t(__cdecl *)(const cIGZString *, uint32_t);
    World world;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        drawfx::Log logs[2];
        std::vector<std::string> errors;
        for (int side = 0; side < 2; ++side) {
            auto out = drawfx::Side(
                [&] {
                    Build(seed);
                    gScript.hasFont = seed % 16 != 0;
                },
                [&] {
                    PlaceCells();
                    std::mt19937 rng(seed * 6311u + 19);
                    std::string text;
                    const uint32_t length = seed < 4 ? seed : rng() % 60;
                    for (uint32_t i = 0; i < length; ++i) {
                        const uint32_t kind = rng() % 12;
                        text += char(kind == 0   ? 0x80 + rng() % 0x80
                                     : kind == 1 ? 1 + rng() % 0x20
                                     : kind == 2 ? " \t\n\v\f\r\x7f\x80"[rng() % 8]
                                                 : 0x21 + rng() % 0x5f);
                    }
                    const cRZString string(text.c_str());
                    const uint32_t font = rng();
                    Note("width", side == 0 ? ctx.Original<Fn>(0x7432c8)(&string, font)
                                            : ui_text::LongestWordWidth(&string, font));
                });
            logs[side] = std::move(out.first);
            for (std::string &e : out.second) errors.push_back(std::move(e));
        }
        if (!drawfx::Same(ctx, logs[0], logs[1], "UiText_LongestWordWidth", seed, errors)) break;
    }
}
