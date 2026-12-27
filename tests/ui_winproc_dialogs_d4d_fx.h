#pragma once
// The world of six modal dialogs that UI scripts build (tests/ui_winproc_dialogs_d4d*.cpp): on top of tests/ui_business_fx.h
// a window manager that keeps what a dialog is closed with, windows that can be walked and resized, sliders, and the window
// procedures that dialogs put in their windows.
//
// None of the classes has hook rows for its slots: the game reaches them only through the factories. A scenario runs on an
// object the original built and on ours; the logs must be the same, and every reference must be given back.
#include "ui_business_fx.h"
#include "vt_pairs.h"

#include "ui/UINameText.h"
#include "ui/cTSWinProcGradientFillBar.h"
#include "ui/cTSWinProcThumbnail.h"

namespace vacdlg {

constexpr uint32_t kFlagShown = 1, kFlagEnabled = 2;

// A window that can be walked, resized and hidden.
struct DialogWin : CaptionWin {
    DialogWin(const std::string &label, uint32_t windowId, const std::string &text = "") : CaptionWin(label, windowId, text)
    {
        flags = kFlagShown | kFlagEnabled;
        On<37, 3>([this](const uint32_t *a) {
            using Visit = bool(__cdecl *)(void *, uint32_t, void *, void *);
            const auto visit = reinterpret_cast<Visit>(a[1]);
            for (Obj *child : children) {
                Win *const window = child->win;
                if (!visit(this, window->id, window, reinterpret_cast<void *>(a[2]))) break;
            }
            return true;
        });
        On<62, 2>([this](const uint32_t *a) {
            width = static_cast<int32_t>(a[0]);
            height = static_cast<int32_t>(a[1]);
            return Log(name + ".SetSize(" + N(width) + "," + N(height) + ")"), 1u;
        });
        On<84, 1>([this](const uint32_t *a) {
            const bool shown = (a[0] & 0xff) != 0;
            flags = shown ? flags | kFlagShown : flags & ~kFlagShown;
            return Log(name + ".SetVisible(" + N(shown) + ")"), 0u;
        });
        On<85, 0>([this](const uint32_t *) {
            flags &= ~kFlagShown;
            return Log(name + ".Hide"), 0u;
        });
    }
};

// A button whose style can be set.
struct StyledButton : Button {
    StyledButton(const std::string &label, uint32_t id) : Button(label, id)
    {
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SetStyle(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return true;
        });
    }
};

// The gradient bar, as a slider.
struct Slider : FillBar {
    int32_t value = 0;
    explicit Slider(const std::string &label) : FillBar(label)
    {
        faces[cTSWinProcGradientFillBar::kIid] = this;
        On<8, 3>([this](const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            Log(name + ".SetValue(" + N(value) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + ")");
            return 0u;
        });
        Note<9, 1>("SetUpperLimit");
        Note<10, 1>("SetLowerLimit");
        Get<15>(value);
    }
};

// ---- window procedures that a dialog makes itself --------------------------------------------------------------------

// Stands for an object of `Size` bytes with the face the dialog keeps at `FaceOffset`, which counts for the whole.
template <size_t Size, size_t FaceOffset, int Slots> struct FakePart {
    uint8_t head[FaceOffset];
    void **face;
    int refs;
    uint32_t mark; // free for the fake
    uint8_t rest[Size - FaceOffset - 12];

    static FakePart &Of(void *self) { return *reinterpret_cast<FakePart *>(static_cast<uint8_t *>(self) - FaceOffset); }
    static uint32_t __fastcall AddRef(void *self) { return static_cast<uint32_t>(++Of(self).refs); }
    static uint32_t __fastcall Release(void *self)
    {
        if (--Of(self).refs > 0) return static_cast<uint32_t>(Of(self).refs);
        Log("part gone");
        ::operator delete(&Of(self));
        return 0;
    }
    static void *Make(void *memory, void **table, uint32_t itsMark = 0)
    {
        auto *const self = static_cast<FakePart *>(memory);
        table[1] = reinterpret_cast<void *>(&AddRef);
        table[2] = reinterpret_cast<void *>(&Release);
        self->face = table;
        self->refs = 0;
        self->mark = itsMark;
        return memory;
    }
};

struct FakeThumbnail : FakePart<cTSWinProcThumbnail::kSize, 8, 13> {
    static Obj &Procedure()
    {
        static Obj procedure("thumbnail.proc");
        return procedure;
    }
    static uint32_t __fastcall AsWinProc(void *) { return U(&Procedure()); }
    static bool __fastcall SetObjectInfo(void *, void *, void *info)
    {
        Log("thumbnail.SetObjectInfo(" + NameOf(U(info)) + ")");
        return true;
    }
    static void *__fastcall Construct(void *memory)
    {
        static void *table[13] = {nullptr, nullptr, nullptr, reinterpret_cast<void *>(&AsWinProc), nullptr, nullptr, nullptr,
                                  reinterpret_cast<void *>(&SetObjectInfo)};
        difftest::NotCounted quiet;
        Procedure().On<6, 2>([](const uint32_t *) { return true; });
        Procedure().On<7, 2>([](const uint32_t *) { return true; });
        return Make(memory, table);
    }
};
static_assert(sizeof(FakeThumbnail) == cTSWinProcThumbnail::kSize, "size");

inline const cRZString *__cdecl StandJoinFullName(const cRZString *first, const cRZString *last)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = first->mString + "+" + last->mString;
    return &text;
}

struct DialogStands : BusinessStands {
    shape::StandIn thumbnail{0x75e6d8, const_cast<uint8_t *>(&cTSWinProcThumbnail_Constructor), &FakeThumbnail::Construct};
    shape::StandIn fullName{0x743aef, &ui_text::JoinFullName, &StandJoinFullName};
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct DialogWorld : BusinessWorld {
    uint32_t closedWith = 0x77; // what the last dialog was closed with
    Obj cursors{"cursors"}, cas{"cas"}, languageManager{"languageManager"}, formatter{"formatter"};
    Obj *focus = nullptr;
    int32_t cursorX = 0, cursorY = 0;
    bool isIdle = false;
    int32_t funds = 1000;
    std::map<int32_t, uint32_t> locals; // of the frame the dialog primitive runs in
    uint32_t localCount = 0;
    std::function<void(void *)> posted = [](void *) {};

    explicit DialogWorld(difftest::Context &ctx) : BusinessWorld(ctx)
    {
        winMgr.On<7, 3>([this](const uint32_t *a) {
            closedWith = a[2];
            Log("winMgr.SendInputEvent(" + X(a[0]) + "," + NameOf(a[1]) + "," + N(static_cast<int32_t>(a[2])) + ")");
            return true;
        });
        winMgr.On<33, 0>([this](const uint32_t *) { return U(&cursors); });
        winMgr.On<34, 2>([this](const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(a[0]), &cursorX, 4);
            std::memcpy(reinterpret_cast<void *>(a[1]), &cursorY, 4);
            return true;
        });
        winMgr.GetObj<37>(focus);
        winMgr.On<38, 1>([this](const uint32_t *a) {
            focus = reinterpret_cast<Obj *>(a[0]);
            Log("winMgr.SetFocus(" + NameOf(a[0]) + ")");
            return true;
        });
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modal();
            return closedWith;
        });
        cursors.On<12, 1>([](const uint32_t *a) { return Log("cursors.PushAutoCursor(" + N(a[0]) + ")"), true; });
        cursors.On<13, 0>([](const uint32_t *) { return Log("cursors.PopAutoCursor"), true; });
        cas.Get<11>(isIdle);
        cells.Set(0x10cc8ec, &cas);
        cells.Set(0x10f519c, &messageServer);
        const Handler otherServices = framework.on[5];
        framework.On<5, 3>([this, otherServices](const uint32_t *a) {
            if (a[0] != 0x441e5070 || a[1] != 0x54b7d5) return (otherServices(a) & 0xff) != 0;
            ++languageManager.refs;
            Put(a[2], &languageManager);
            return true;
        });
        languageManager.On<38, 1>([this](const uint32_t *) { return U(&formatter); });
        formatter.On<18, 3>([](const uint32_t *a) { // a 64-bit number, as StandFormatInteger writes one
            const bool isWide = static_cast<int32_t>(a[1]) != static_cast<int32_t>(a[0]) >> 31;
            reinterpret_cast<cIGZString *>(a[2])->Copy(*StandFormatInteger(static_cast<int32_t>(a[0])));
            if (isWide) Log("a wide number");
            return true;
        });
        messageServer.On<4, 2>([this](const uint32_t *a) {
            void *const message = reinterpret_cast<void *>(a[0]);
            Log("messages.Post(" + X(CallSlot<uint32_t>(message, 4)) + "," + N(a[1] & 0xff) + ")");
            posted(message);
            return true;
        });
        for (int slot = 0; slot < 2; ++slot) {
            const char *const what = slot == 0 ? "messages.Add(" : "messages.Remove(";
            const auto note = [what](const uint32_t *a) { return Log(what + X(a[1]) + ")"), true; };
            if (slot == 0) messageServer.On<5, 2>(note);
            else messageServer.On<6, 2>(note);
        }
        globals.On<3, 0>([this](const uint32_t *) { return U(&simulator); });
        simulator.Get<29>(funds);
        frame.On<27, 0>([this](const uint32_t *) { return 0x7e570000u | localCount; });
        frame.On<31, 1>([this](const uint32_t *a) {
            return 0x7e570000u | (vacdlg::Find(locals, static_cast<int32_t>(a[0])) & 0xffff);
        });
        classes[cITSWinProcFillBar::kClassId] = [this] { return &Make<Slider>("slider" + N(barCount++)); };
        for (const Obj *object : {&cursors, &cas, &languageManager}) watched.push_back(object);
    }
    Slider *MadeSlider(int index)
    {
        const std::string label = "slider" + N(index);
        for (const auto &object : made)
            if (object->name == label) return static_cast<Slider *>(object.get());
        return nullptr;
    }
};

template <class T, class Place, class Scenario>
void CompareDialog(difftest::Context &ctx, const std::string &what, const std::string &expected,
                   const std::function<void(Place &)> &tweak, Scenario scenario)
{
    CompareBoth<T, Place>(ctx, what, expected, tweak, scenario);
}

// Has `look` run at every call of a slot, before what the slot does: for what a dialog has set by then.
template <unsigned Slot, unsigned Args> void Watch(Obj &object, std::function<void()> look)
{
    difftest::NotCounted quiet; // it stays until the world goes
    const Handler handler = object.on[Slot];
    object.On<Slot, Args>([handler, look](const uint32_t *a) { return look(), handler(a); });
}

// What every dialog of a script does when a part of the game it is shown with is missing.
template <class Place> std::vector<Variant<Place>> MissingParts()
{
    return {
        {"as it is", [](Place &) {}},
        {"without a parent", [](Place &w) { w.dialog.parent = nullptr; }},
        {"without its script", [](Place &w) { w.scriptsLoad = false; }},
        {"with a script that says no", [](Place &w) { w.scriptsReport = false; }},
        {"without a window in the script", [](Place &w) { w.scripts.clear(); }},
        {"without a window procedure host", [](Place &w) { w.dialog.faces.erase(kIidWinGen); }},
        {"without a toolbar", [](Place &w) { w.cells.Set(0x10cc28c, nullptr); }},
        {"without a main window", [](Place &w) { w.mainWindow = nullptr; }},
    };
}

} // namespace vacdlg
