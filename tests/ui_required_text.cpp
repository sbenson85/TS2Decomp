// Differential tests for the text field that has to be filled in, cTSWinProcRequiredText, with its class factory (0x62743a),
// and for GetWindowKeyProperty (0x743505), which finds the key of its hint. The world: tests/ui_required_controls_fx.h;
// how the sides are run and what is compared: tests/ui_clothing_dialogs_fx.h. The bodies folded with other classes' are run
// through the vtables.
//
// Narrowing (what the original does that is not compared; the address is the instruction): a command (message 3) whose first
// word is the text edit's address, which the original takes for a notice that the text changed (0x6273d3 is reached by a
// fall-through); the first word of a command is a command's id, so ours does not. No case sends one.
// Preconditions (the original reads through these unchecked): the window manager and the timer services (0x6270c2) and the
// edit's window (every method).
//
// The class's private helpers, which nothing names by an RVA:
// testselect: src/ui/cTSWinProcRequiredText.size.cpp
#include "ui_required_controls_fx.h"

#include "gz/cGZPersistResourceManager.h"
#include "ifaces/cIGZVariant.h"
#include "ui/UIQueries.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinTextEdit.h"
#include "ui/cTSWinProcRequiredText.h"

namespace clothing_test {
namespace {

using Field = cTSWinProcRequiredText;
using FA = cTSWinProcRequiredTextAdapters;
using FieldFace = cITSWinProcRequiredText;

const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcRequiredText+0", Field::kOriginalVTable, &Field::OwnVTable},
    {"cTSWinProcRequiredText+8", Field::kOriginalFaceVTable, &Field::OwnFaceVTable},
    {"cTSWinProcRequiredText+c", Field::kOriginalFilterVTable, &Field::OwnFilterVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

const Entry kConstructor{0x626e90, 0, -1, &cTSWinProcRequiredText_Constructor};
const Entry kDeletingDestructor{0x626f91, 0, 5, Code(&FA::DeletingDestructor)};
const Entry kQueryInterface{0x6274f5, 0, 0, Code(&FA::QueryInterface)};
const Entry kDoWinProcMessage{0x6270c2, 0, 3, Code(&FA::DoWinProcMessage)};
const Entry kOnGenMessage5{0x627602, 0, 6, Code(&FA::OnGenMessage5)};
const Entry kOnGenMessage6{0x6277e4, 0, 7, Code(&FA::OnGenMessage6)};
const Entry kSetBlinkTimes{0x627588, 8, 3, Code(&FA::SetBlinkTimes)};
const Entry kShowHint{0x627542, 8, 4, Code(&FA::ShowHint)};
const Entry kGetText{0x62747d, 8, 5, Code(&FA::GetText)};
const Entry kSetText{0x627599, 8, 6, Code(&FA::SetText)};
const Entry kQueryEdit{0x6274a6, 8, 7, Code(&FA::QueryEdit)};
const Entry kHasText{0x6274c6, 8, 8, Code(&FA::HasText)};
const Entry kTakeFocus{0x6275fd, 8, 10, Code(&FA::TakeFocus)};
const Entry kFilterMessage{0x626fb0, 12, 3, Code(&FA::FilterMessage)};

constexpr uint32_t kCaptionKeyProperty = 0x0b31771a;
const cGZPersistResourceKey kCaptionKey{0x53545223, 0x7f, 0x800010, 0x99};

// ---- The scene ------------------------------------------------------------------------------------------------------

// A window's property. fakes: ifaces::cIGZVariant
struct PropertyThing : Thing {
    uint32_t count = 16;
    PropertyThing() : Thing("property")
    {
        using V = ifaces::cIGZVariant;
        Get(&V::GetCount, [this] { return count; });
        Do(SlotOf(&V::GetValVoid), 2, [](const uint32_t *a) {
            Log("property.GetValVoid of " + N(*reinterpret_cast<uint32_t *>(a[1])));
            std::memcpy(reinterpret_cast<void *>(a[0]), &kCaptionKey, sizeof kCaptionKey);
            return Answered<bool>(1);
        });
    }
};

struct FieldScene : Scene<Field> {
    ControlServices services{*this};
    // fakes: cIGZWinTextEdit, cIGZMessageTarget
    Thing edit{"edit"}, listener{"listener"};
    WindowThing editWindow{"editWindow", 1}, unlit{"unlit", 2}, lit{"lit", 3};
    PropertyThing property;
    bool hasProperty = true;
    int32_t textLength = 5;
    uint32_t maxText = 63, maxGlyphs = 21;

    FieldScene(difftest::Context &context, int whichSide, bool directRoute)
        : Scene(context, whichSide, directRoute, kConstructor, kDeletingDestructor)
    {
        const InFake inFake;
        names[Face(8)] = "self+8";
        names[Face(12)] = "self+c";
        for (Thing *t : {&edit, &listener, static_cast<Thing *>(&editWindow), static_cast<Thing *>(&unlit),
                         static_cast<Thing *>(&lit), static_cast<Thing *>(&property)})
            Know(*t);
        window.parts[{1, cIGZWinTextEdit::kIID}] = &edit;
        for (WindowThing *mark : {&unlit, &lit}) {
            window.children[mark->id] = mark;
            services.Extend(*this, *mark);
        }
        services.visible[&lit] = false;

        edit.faces[cIGZWinTextEdit::kIID] = &edit;
        using Edit = cIGZWinTextEdit;
        edit.Get(&Edit::GetWindow, [this] { return U(editWindow.get()); });
        edit.Get(&Edit::GetMaxText, [this] { return maxText; });
        edit.Get(&Edit::GetMaxGlyphs, [this] { return maxGlyphs; });
        edit.Get(&Edit::GetTextLength, [this] { return textLength; });
        edit.Spy(&Edit::SetMaxText, "SetMaxText", [this](const uint32_t *a) { return maxText = a[0]; });
        edit.Spy(&Edit::SetMaxGlyphs, "SetMaxGlyphs", [this](const uint32_t *a) { return maxGlyphs = a[0]; });
        edit.Spy(&Edit::SetFlagBits, "SetFlagBits");
        edit.Spy(&Edit::ScrollToTop, "ScrollToTop");
        edit.Spy(&Edit::SetSelection, "SetSelection");

        editWindow.caption.FromChar("First name");
        editWindow.Do(SlotOf(&Win::SetCaption), 1, [this](const uint32_t *a) {
            const auto &text = *reinterpret_cast<const cIGZString *>(a[0]);
            // The edit tells the field at once that its text changed, and who hears of it may ask HasText.
            Log("editWindow.SetCaption(" + TextOf(text) + ") has text " + N(d->mHasText));
            editWindow.caption.FromChar(std::string(text.ToChar()).c_str());
            return Answered<bool>(1);
        });
        editWindow.Spy(&Win::AddMessageHook, "AddMessageHook");
        editWindow.Spy(&Win::RemoveMessageHook, "RemoveMessageHook");
        editWindow.Do(SlotOf(&Win::GetProperty), 2, [this](const uint32_t *a) {
            if (a[0] != kCaptionKeyProperty) Log("editWindow.GetProperty(" + Hex(a[0]) + ")");
            if (hasProperty) property.HandOut(a[1]);
            return Answered<bool>(hasProperty);
        });
        listener.Do(SlotOf(&cIGZMessageTarget::DoMessage), 1, [](const uint32_t *a) {
            const auto *const words = reinterpret_cast<const uint32_t *>(a[0]);
            Log("listener.DoMessage(" + Hex(words[0]) + "," + Hex(words[1]) + "," + Hex(words[2]) + "," +
                Tag(reinterpret_cast<void *>(words[3])) + ")");
            return Answered<bool>(1);
        });
    }
    // As after OnGenMessage5, with someone listening.
    void Come()
    {
        d->mWindow = window.As<Win>();
        d->mEdit = edit.As<cIGZWinTextEdit>();
        d->mTarget = listener.As<cIGZMessageTarget>();
        d->mMaxText = 63;
        d->mMaxGlyphs = 21;
        const InFake inFake;
        d->mHint.FromChar("a hint");
    }
    void Caption(const char *text)
    {
        const InFake inFake;
        editWindow.caption.FromChar(text);
    }
    std::string Fields() override
    {
        return "focus " + N(d->mTakesFocus) + " text " + N(d->mHasText) + " times " + N(d->mOnTime) + " " + N(d->mOffTime) +
               " last " + N(d->mLastBlink) + " most " + Hex(d->mMaxText) + " " + Hex(d->mMaxGlyphs) + " hint " +
               TextOf(d->mHint) + " properties " + N(d->mProperties.mProperties.size()) + " window " + RefText(d->mWindow) +
               " edit " + RefText(d->mEdit) + " target " + Tag(d->mTarget);
    }
};

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

bool __fastcall StandHas(const cTSUIPropertyTable *, void *, const char *key)
{
    const InFake inFake;
    return gNumbers.count(key) != 0;
}
cTSString *__fastcall StandKeyText(cTSString *self, void *, const cGZPersistResourceKey *key)
{
    Log("text of " + KeyText(key));
    self->ConstructEmpty();
    self->mString.FromChar("a text"); // short: no allocation
    return self;
}
struct FieldStands : Stands {
    shape::StandIn has{0x744a5b, &cTSUIPropertyTable::Has, &StandHas};
    shape::StandIn keyText{
        0x1d0d70, static_cast<cTSString *(cTSString::*)(const cGZPersistResourceKey &)>(&cTSString::Construct),
        &StandKeyText};
};

void RunField(difftest::Context &ctx, const std::string &what, const std::function<void(FieldScene &)> &body)
{
    Both<FieldScene>(ctx, what, body);
}

// ---- The tests ------------------------------------------------------------------------------------------------------

DIFF_TEST(RequiredText_Lifetime, 0x626e90)
{
    FieldStands stands;
    RunField(ctx, "constructed", [](FieldScene &s) {
        s.Dump("new");
        LogTables(s, {{0, Field::kOriginalVTable}, {8, Field::kOriginalFaceVTable}, {12, Field::kOriginalFilterVTable}});
    });
    DestroyedByEither<FieldScene, Field>(ctx, 0x626f0f, &cTSWinProcRequiredText_Destructor, kDeletingDestructor,
                                         [](FieldScene &s) { s.Come(); });
}

DIFF_TEST(RequiredText_Create, 0x62743a)
{
    FieldStands stands;
    CheckFactory(ctx, 0x62743a, &Field::Create, 8,
                 {{0, Field::kOriginalVTable}, {8, Field::kOriginalFaceVTable}, {12, Field::kOriginalFilterVTable}});
}

DIFF_TEST(RequiredText_QueryInterface, 0x6274f5)
{
    FieldStands stands;
    for (const uint32_t iid : {1u, cIGZWinProc::kIid, FieldFace::kIid, cIGZWinMessageFilter::kIid, 0xdeadbeefu})
        RunField(ctx, "iid " + Hex(iid), [iid](FieldScene &s) { AskInterface(s, kQueryInterface, iid, {8, 12}); });
}

DIFF_TEST(RequiredText_Window, 0x627602)
{
    FieldStands stands;
    enum { kWhole, kNoWindow, kNoEdit, kNoProperty, kWrongProperty, kNoTimes, kOneTime, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        RunField(ctx, "variant " + N(variant), [variant](FieldScene &s) {
            {
                const InFake inFake;
                gNumbers.clear();
                if (variant != kNoTimes) gNumbers["kBlinkOnTime"] = 700;
                if (variant != kNoTimes && variant != kOneTime) gNumbers["kBlinkOffTime"] = 300;
                if (variant == kNoEdit) s.window.parts.clear();
            }
            s.hasProperty = variant != kNoProperty;
            if (variant == kWrongProperty) s.property.count = 12;
            WindowMessage message = Message(0);
            s.CallBool("OnGenMessage5", kOnGenMessage5, variant == kNoWindow ? nullptr : s.window.get(), &message);
            s.Dump("up");
            // SetTarget (0x435260) and AsWinProc (0x5bde30).
            cc_test::CallSlot<void>(s.Face(8), 9, s.listener.get());
            Log("procedure " + Tag(cc_test::CallSlot<void *>(s.Face(8), 11)));
            s.Counted([&] { cc_test::CallSlot<void>(&s.d->mProperties, 1, "key", "a value"); }); // SetProperty
            s.Dump("listened to");
            s.CallBool("OnGenMessage6", kOnGenMessage6, s.window.get(), &message);
        });
    }
}

DIFF_TEST(RequiredText_Text, 0x627599)
{
    FieldStands stands;
    for (const bool up : {false, true}) {
        for (const bool hasText : {false, true}) {
            for (const char *shown : {"", "Bella", "a hint"}) {
                RunField(ctx, "window " + N(up) + " text " + N(hasText) + " " + shown, [=](FieldScene &s) {
                    if (up) s.Come();
                    s.Caption(shown);
                    s.d->mHasText = hasText;
                    s.CallBool("HasText", kHasText);
                    cRZString text;
                    text.FromChar("before");
                    s.CallVoid("GetText", kGetText, static_cast<cIGZString *>(&text));
                    Log(TextOf(text));
                    for (const char *next : {"Bella", "bella", "", "", "Bella"}) {
                        text.FromChar(next);
                        s.CallVoid("SetText", kSetText, static_cast<const cIGZString *>(&text));
                        s.Dump("set");
                        s.CallBool("HasText", kHasText);
                    }
                    s.CallVoid("ShowHint", kShowHint);
                    s.CallVoid("SetBlinkTimes", kSetBlinkTimes, 77u, 88u);
                    s.CallVoid("TakeFocus", kTakeFocus);
                });
            }
        }
    }
}

DIFF_TEST(RequiredText_QueryEdit, 0x6274a6)
{
    FieldStands stands;
    for (const bool up : {false, true}) {
        for (const uint32_t iid : {cIGZWinTextEdit::kIID, 0xdeadbeefu}) {
            RunField(ctx, "window " + N(up) + " iid " + Hex(iid), [=](FieldScene &s) {
                if (up) s.Come();
                void *out = &s;
                s.CallBool("QueryEdit", kQueryEdit, iid, &out);
                Log(out == &s ? "untouched" : Tag(out));
            });
        }
    }
}

// The paint message: the mark blinks, and the focus is asked for.
DIFF_TEST(RequiredText_Blink, 0x6270c2)
{
    FieldStands stands;
    struct Marks {
        bool unlit, lit;
    };
    for (const char *shown : {"", "a hint"}) {
        for (const bool hasText : {false, true}) {
            for (const bool focused : {false, true}) {
                for (const Marks &marks : {Marks{true, false}, Marks{false, true}, Marks{true, true}}) {
                    for (const uint32_t last : {0u, 700u, 699u, 300u, 299u}) { // the times are 300 and 700, the time 1000
                        RunField(ctx,
                                 std::string("caption ") + shown + " text " + N(hasText) + " focused " + N(focused) +
                                     " marks " + N(marks.unlit) + N(marks.lit) + " last " + N(last),
                                 [=](FieldScene &s) {
                                     s.Come();
                                     s.Caption(shown);
                                     s.d->mHasText = hasText;
                                     s.d->mOnTime = 700;
                                     s.d->mOffTime = 300;
                                     s.d->mLastBlink = last;
                                     s.services.focus = focused ? &s.editWindow : nullptr;
                                     s.services.visible[&s.unlit] = marks.unlit;
                                     s.services.visible[&s.lit] = marks.lit;
                                     WindowMessage message = Message(cGZWinGen::kPaintMessage);
                                     s.CallBool("paint", kDoWinProcMessage, s.window.get(), &message);
                                     Log("lit " + N(s.services.visible[&s.lit]) + N(s.services.visible[&s.unlit]));
                                 });
                    }
                }
            }
        }
    }
}

DIFF_TEST(RequiredText_BlinkWithout, 0x6270c2)
{
    FieldStands stands;
    enum { kWhole, kNoWindow, kNoEdit, kNoLitMark, kNoUnlitMark, kNoMarks, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        for (const bool takesFocus : {false, true}) {
            RunField(ctx, "variant " + N(variant) + " takes the focus " + N(takesFocus), [=](FieldScene &s) {
                s.Come();
                if (variant == kNoWindow) s.d->mWindow = nullptr;
                if (variant == kNoEdit) s.d->mEdit = nullptr;
                {
                    const InFake inFake;
                    if (variant == kNoLitMark || variant == kNoMarks) s.window.children.erase(3);
                    if (variant == kNoUnlitMark || variant == kNoMarks) s.window.children.erase(2);
                }
                s.d->mTakesFocus = takesFocus;
                s.d->mOnTime = 700;
                s.d->mOffTime = 300;
                s.d->mLastBlink = 10;
                WindowMessage message = Message(cGZWinGen::kPaintMessage);
                s.CallBool("paint", kDoWinProcMessage, s.window.get(), &message);
                s.Dump("once");
                s.services.now += 500;
                s.CallBool("paint", kDoWinProcMessage, s.window.get(), &message);
                s.services.now += 500;
                s.CallBool("paint", kDoWinProcMessage, s.window.get(), &message);
            });
        }
    }
}

// The other messages: the command to itself, the text edit's notices, and those the base class hands to its slots.
DIFF_TEST(RequiredText_DoWinProcMessage, 0x6270c2)
{
    FieldStands stands;
    enum { kWhole, kNoWindow, kNoEdit, kNobodyListens, kVariants };
    for (const uint32_t id : {0u, 3u, uint32_t(cGZWinTextEdit::kNotifyTextChanged), uint32_t(cGZWinTextEdit::kNotifyFocusLost),
                              uint32_t(cGZWinTextEdit::kNotifyFocusGained), cRZWinProc4::kGenMessage5,
                              cRZWinProc4::kGenMessage6, uint32_t(WindowMessage::kKeyDown)}) {
        for (int variant = 0; variant < kVariants; ++variant) {
            for (int first = 0; first < 3; ++first) {
                if (id == 3 && first == 1) continue; // the narrowing
                RunField(ctx, "message " + Hex(id) + " variant " + N(variant) + " first " + N(first), [=](FieldScene &s) {
                    s.Come();
                    if (variant == kNoWindow) s.d->mWindow = nullptr;
                    if (variant == kNoEdit) s.d->mEdit = nullptr;
                    if (variant == kNobodyListens) s.d->mTarget = nullptr;
                    const uint32_t words[] = {0x6d2c773au, U(s.edit.get()), 0x1234u};
                    WindowMessage message = Message(id, words[first], 8, 9);
                    s.CallBool("DoWinProcMessage", kDoWinProcMessage, s.window.get(), &message);
                });
            }
        }
    }
}

// What the filter on the text edit's messages does. It has a window's message before the window.
DIFF_TEST(RequiredText_FilterMessage, 0x626fb0)
{
    FieldStands stands;
    enum { kEdit, kAnotherWindow, kNoWindow, kWindows };
    for (uint32_t id = 0; id <= 0x15; ++id) {
        RunField(ctx, "message " + Hex(id) + " without a window or an edit", [=](FieldScene &s) {
            WindowMessage message = Message(id, 0x20, 8, 9);
            s.CallBool("FilterMessage", kFilterMessage, nullptr, &message);
        });
        for (int where = 0; where < kWindows; ++where) {
            for (const bool hasText : {false, true}) {
                for (const char *shown : {"  a name \t", "Bella", "   "}) {
                    RunField(ctx,
                             "message " + Hex(id) + " window " + N(where) + " text " + N(hasText) + " \"" + shown + "\"",
                             [=](FieldScene &s) {
                                 s.Come();
                                 s.Caption(shown);
                                 s.d->mHasText = hasText;
                                 WindowMessage message = Message(id, 0x20, 8, 9);
                                 void *const window = where == kEdit            ? s.editWindow.get()
                                                      : where == kAnotherWindow ? s.window.get()
                                                                                : nullptr;
                                 s.CallBool("FilterMessage", kFilterMessage, window, &message);
                             });
                }
            }
        }
    }
}

// The property has to be as long as a key.
DIFF_TEST(GetWindowKeyProperty, 0x743505)
{
    enum { kWhole, kNoWindow, kNoProperty, kShort, kLong, kVariants };
    for (int variant = 0; variant < kVariants; ++variant) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            World world(ctx, side, false);
            PropertyThing property;
            world.Know(property);
            property.count = variant == kShort ? 15 : variant == kLong ? 17 : 16;
            world.window.Do(SlotOf(&Win::GetProperty), 2, [&](const uint32_t *a) {
                Log("window.GetProperty(" + Hex(a[0]) + ")");
                if (variant != kNoProperty) property.HandOut(a[1]);
                return Answered<bool>(variant != kNoProperty);
            });
            auto *const window = variant == kNoWindow ? nullptr : world.window.As<Win>();
            cGZPersistResourceKey key{1, 2, 3, 4};
            const bool found = side == 0
                                   ? ctx.Original<bool(__cdecl *)(Win *, uint32_t, void *)>(0x743505)(window, 0x77, &key)
                                   : GetWindowKeyProperty(window, 0x77, &key);
            Log("found " + N(found) + " " + KeyText(&key) + " " + world.CountsText());
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, "variant " + N(variant), logs[0], logs[1]);
    }
}

} // namespace
} // namespace clothing_test
