#pragma once
// The world of the two vacation dialogs (tests/ui_vacation_dialogs.cpp): the windows, list boxes, neighbours, objects and
// services they reach, as fakes that keep state and log what is done to them.
//
// A scenario runs three times, each time in a world of its own: on an object the original built (its own table), on
// ours through our table, and on ours through the image's table with the hook rows in it (tests/hooked_table.h), which
// runs the adapters. The logs of the three must be the same, and every reference must be given back.
//
// Only calls with an effect are logged. The answer of a getter shows in what the code does with it, and how often one is
// asked is not compared (the narrowing in the test file's header).
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "game_allocator.h"
#include "hooked_table.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/GameAllocator.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcGoOnVacationDialog.h"
#include "ui/cTSWinProcSimlessLotValueUI.h"
#include "ui/cTSWinProcVacationBenefitsDialog.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace vacdlg {

inline std::vector<std::string> gLog;
inline bool gLogReleases = false; // for the order in which a destructor or a detach lets go

inline void Log(const std::string &line)
{
    difftest::NotCounted quiet;
    gLog.push_back(line);
}
inline std::string N(int32_t v) { return std::to_string(v); }
inline std::string X(uint32_t v)
{
    char text[16];
    std::snprintf(text, sizeof text, "0x%x", v);
    return text;
}
inline uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
inline const char *Text(uint32_t string) { return reinterpret_cast<const cIGZString *>(string)->ToChar(); }
inline void Put(uint32_t out, const void *value) { std::memcpy(reinterpret_cast<void *>(out), &value, sizeof value); }

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

// ---- a fake object ---------------------------------------------------------------------------------------------------

constexpr int kSlots = 270;
using Handler = std::function<uint32_t(const uint32_t *)>;
struct Win;

struct Obj {
    void **vt;
    void *table[kSlots];
    std::string name;
    std::map<int, Handler> on;
    std::map<uint32_t, Obj *> faces; // what QueryInterface answers
    int refs = 0;
    Win *win = nullptr; // a control's window

    template <int S, class I> struct Entry;
    template <int S, size_t... I> struct Entry<S, std::index_sequence<I...>> {
        template <size_t> using Word = uint32_t;
        static uint32_t __fastcall F(Obj *self, void *, Word<I>... a)
        {
            const uint32_t args[] = {a..., 0};
            return self->on[S](args);
        }
    };
    template <int S> static uint32_t __fastcall Unasked(Obj *self, void *)
    {
        std::fprintf(stderr, "vacdlg: slot %d of %s\n", S, self->name.c_str());
        std::abort();
    }
    template <size_t... S> void Fill(std::index_sequence<S...>)
    {
        ((table[S] = reinterpret_cast<void *>(&Unasked<static_cast<int>(S)>)), ...);
    }

    explicit Obj(const std::string &label) : vt(table), name(label)
    {
        Fill(std::make_index_sequence<kSlots>());
        On<0, 2>([this](const uint32_t *a) { return Query(a[0], a[1]); });
        On<1, 0>([this](const uint32_t *) { return static_cast<uint32_t>(++refs); });
        On<2, 0>([this](const uint32_t *) {
            if (gLogReleases) Log(name + " released");
            return static_cast<uint32_t>(--refs);
        });
    }
    Obj(const Obj &) = delete;
    Obj &operator=(const Obj &) = delete;

    // A handler that returns bool answers as a bool function does: in al, with busy bytes above (fuzz::DirtyBool). Write
    // `return true`, not 1u, for a slot whose declaration in src/ is bool; uint32_t for one that answers in all of eax.
    template <int S, int Arity, class Fn> void On(Fn handler)
    {
        table[S] = reinterpret_cast<void *>(&Entry<S, std::make_index_sequence<Arity>>::F);
        if constexpr (std::is_same_v<std::invoke_result_t<Fn &, const uint32_t *>, bool>) {
            on[S] = [handler = std::move(handler)](const uint32_t *a) mutable { return fuzz::DirtyBool(handler(a), S); };
        } else {
            on[S] = std::move(handler);
        }
    }
    // A slot that answers `value`; read when it is asked. A bool answers in al alone.
    template <int S, int Arity = 0, class T> void Get(T &value)
    {
        On<S, Arity>([&value](const uint32_t *) {
            if constexpr (std::is_same_v<std::remove_cv_t<T>, bool>) return bool(value);
            else return static_cast<uint32_t>(value);
        });
    }
    template <int S, int Arity = 0> void GetObj(Obj *&object)
    {
        On<S, Arity>([&object](const uint32_t *) { return U(object); });
    }
    bool Query(uint32_t iid, uint32_t out)
    {
        const auto found = faces.find(iid);
        if (found == faces.end() || !found->second) {
            Put(out, nullptr);
            return false;
        }
        ++found->second->refs;
        Put(out, found->second);
        return true;
    }
    template <class T> T *As() { return reinterpret_cast<T *>(this); }
};
inline std::string NameOf(uint32_t object) { return object ? reinterpret_cast<Obj *>(object)->name : "null"; }

// ---- windows and controls --------------------------------------------------------------------------------------------

constexpr uint32_t kIidWin = 0x22ba0121, kIidWinGen = 0x5386d516, kIidButton = 0x8810, kIidText = 0x212cdc1f,
                   kIidBitmap = 0xc12cea13, kIidList = 0xac17ce2e, kIidBuffer = 0x20732180;

struct Win : Obj {
    uint32_t id;
    int32_t left = 0, top = 0, width = 100, height = 50;
    int32_t screen[4] = {10, 20, 110, 70};
    uint32_t flags = 0;
    std::vector<Obj *> children;
    Obj *parent = nullptr;
    Obj gen; // its cIGZWinGen face
    void *proc = nullptr;

    Win(const std::string &label, uint32_t windowId) : Obj(label), id(windowId), gen(label + ".gen")
    {
        win = this;
        faces[kIidWin] = this;
        faces[kIidWinGen] = &gen;
        gen.On<7, 1>([this](const uint32_t *a) {
            Log(name + ".SetWinProc");
            proc = reinterpret_cast<void *>(a[0]);
            return CallSlot<bool>(proc, 6, this, nullptr); // the procedure is told of its window
        });
        On<5, 0>([this](const uint32_t *) {
            Log(name + ".Teardown");
            if (proc) CallSlot<bool>(std::exchange(proc, nullptr), 7, this, nullptr);
            return true;
        });
        On<11, 0>([this](const uint32_t *) { return U(parent); });
        On<19, 1>([this](const uint32_t *a) {
            Log(name + ".InsertChild(" + NameOf(a[0]) + ")");
            difftest::NotCounted quiet;
            children.push_back(reinterpret_cast<Obj *>(a[0]));
            return true;
        });
        On<20, 1>([this](const uint32_t *a) {
            Log(name + ".RemoveChild(" + NameOf(a[0]) + ")");
            return true;
        });
        On<23, 0>([this](const uint32_t *) {
            Log(name + ".DestroyChildren");
            children.clear();
            return true;
        });
        On<28, 0>([this](const uint32_t *) {
            Log(name + ".BringToFront");
            return true;
        });
        On<38, 1>([this](const uint32_t *a) { return U(WindowOf(Find(a[0], false))); });
        On<39, 1>([this](const uint32_t *a) { return U(WindowOf(Find(a[0], true))); });
        On<43, 3>([this](const uint32_t *a) { return ChildFace(Find(a[0], false), a[1], a[2]); });
        On<45, 3>([this](const uint32_t *a) { return ChildFace(Find(a[0], true), a[1], a[2]); });
        Get<49>(width);
        Get<50>(height);
        Get<51>(left);
        Get<52>(top);
        On<53, 0>([this](const uint32_t *) { return static_cast<uint32_t>(left + width); });
        On<54, 0>([this](const uint32_t *) { return static_cast<uint32_t>(top + height); });
        On<59, 0>([this](const uint32_t *) { return U(screen); });
        On<61, 1>([this](const uint32_t *a) {
            height = static_cast<int32_t>(a[0]);
            Log(name + ".SetHeight(" + N(height) + ")");
            return 0u;
        });
        On<66, 2>([this](const uint32_t *a) {
            left = static_cast<int32_t>(a[0]);
            top = static_cast<int32_t>(a[1]);
            Log(name + ".MoveTo(" + N(left) + "," + N(top) + ")");
            return 0u;
        });
        On<67, 2>([this](const uint32_t *a) {
            Log(name + ".MoveBy(" + N(static_cast<int32_t>(a[0])) + "," + N(static_cast<int32_t>(a[1])) + ")");
            return 0u;
        });
        Get<78>(id);
        On<79, 1>([this](const uint32_t *a) {
            id = a[0];
            Log(name + ".SetID(" + X(id) + ")");
            return 0u;
        });
        On<82, 1>([this](const uint32_t *a) { return (flags & a[0]) != 0; });
        On<83, 2>([this](const uint32_t *a) {
            const bool set = (a[1] & 0xff) != 0;
            flags = set ? flags | a[0] : flags & ~a[0];
            Log(name + ".SetFlag(" + X(a[0]) + "," + N(set) + ")");
            return 1u;
        });
        On<84, 1>([this](const uint32_t *a) {
            Log(name + ".SetVisible(" + N(a[0] & 0xff) + ")");
            return 0u;
        });
        On<85, 0>([this](const uint32_t *) {
            Log(name + ".Hide");
            return 0u;
        });
        On<86, 0>([this](const uint32_t *) { return (flags & 1) != 0; });
        On<90, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            return 1u;
        });
        On<105, 0>([this](const uint32_t *) {
            Log(name + ".Invalidate");
            return 1u;
        });
        On<129, 1>([this](const uint32_t *a) {
            Log(name + ".AddMessageHook(" + (a[0] ? "hook" : "null") + ")");
            return true;
        });
    }
    Obj *Find(uint32_t wanted, bool deep) const
    {
        for (Obj *child : children) {
            if (child->win->id == wanted) return child;
            if (Obj *const below = deep ? child->win->Find(wanted, true) : nullptr) return below;
        }
        return nullptr;
    }
    static Win *WindowOf(Obj *child) { return child ? child->win : nullptr; }
    static bool ChildFace(Obj *child, uint32_t iid, uint32_t out)
    {
        if (child) return child->Query(iid, out);
        Put(out, nullptr);
        return false;
    }
};

// A control: its own face, and a window with its id.
struct Control : Obj {
    Win window;
    Control(const std::string &label, uint32_t id, uint32_t iid) : Obj(label), window(label + ".win", id)
    {
        win = &window;
        faces[iid] = this;
        faces[kIidWin] = &window;
        window.faces[iid] = this;
        On<3, 0>([this](const uint32_t *) { return U(&window); });
    }
};

struct Button : Control {
    bool isOn = false;
    Button(const std::string &label, uint32_t id) : Control(label, id, kIidButton)
    {
        On<6, 0>([this](const uint32_t *) { return Set(true); });
        On<7, 0>([this](const uint32_t *) { return Set(false); });
        Get<8>(isOn);
        On<9, 1>([this](const uint32_t *a) { return Set((a[0] & 0xff) != 0); });
        On<35, 1>([this](const uint32_t *a) {
            Log(name + ".SetTooltip(" + Text(a[0]) + ")");
            return true;
        });
        On<37, 0>([this](const uint32_t *) {
            Log(name + ".ClearTooltip");
            return true;
        });
    }
    bool Set(bool value)
    {
        isOn = value;
        Log(name + (value ? ".SetOn" : ".SetOff"));
        return true;
    }
};

struct TextControl : Control {
    int32_t bottomAfterSizing = 0;
    TextControl(const std::string &label, uint32_t id) : Control(label, id, kIidText)
    {
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetCaption(" + Text(a[0]) + ")");
            return true;
        });
        On<5, 2>([this](const uint32_t *a) {
            Log(name + ".SizeToText(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + ")");
            window.height = bottomAfterSizing - window.top;
            return true;
        });
    }
};

struct Buffer : Obj {
    uint32_t width, height;
    Buffer(const std::string &label, uint32_t w, uint32_t h) : Obj(label), width(w), height(h)
    {
        faces[kIidBuffer] = this;
        Get<9>(width);
        Get<10>(height);
    }
};

struct Bitmap : Control {
    Obj *image = nullptr;
    Bitmap(const std::string &label, uint32_t id) : Control(label, id, kIidBitmap)
    {
        On<4, 1>([this](const uint32_t *a) {
            Log(name + ".SetImage(" + NameOf(a[0]) + ")");
            return 0u;
        });
        On<5, 2>([this](const uint32_t *a) {
            if (image) return image->Query(a[0], a[1]);
            Put(a[1], nullptr);
            return false;
        });
    }
};

struct ListBox : Control {
    struct Row {
        uint32_t key, data;
    };
    std::vector<Row> rows;
    int32_t selected = -1;
    uint32_t top = 3, rowHeight = 0;

    ListBox(const std::string &label, uint32_t id) : Control(label, id, kIidList)
    {
        window.width = 210;
        window.height = 205;
        On<4, 1>([this](const uint32_t *a) { return Note("SetVisibleRowCount", a, 1); });
        On<5, 1>([this](const uint32_t *a) {
            rowHeight = a[0];
            return Note("SetRowHeight", a, 1);
        });
        On<6, 1>([this](const uint32_t *a) {
            Log(name + ".SetFont(" + NameOf(a[0]) + ")");
            return true;
        });
        On<7, 1>([this](const uint32_t *a) {
            Log(name + ".SetTransparentBackground(" + N(a[0] & 0xff) + ")");
            return true;
        });
        Get<12>(rowHeight);
        On<13, 1>([this](const uint32_t *a) { return Note("AddColumn", a, 1); });
        On<19, 0>([this](const uint32_t *) { return static_cast<uint32_t>(rows.size()); });
        On<22, 4>([this](const uint32_t *a) {
            // A row's data is an address when it is not null.
            Log(name + ".AddTextRow('" + Text(a[0]) + "'," + NameOf(a[1]) + "," + (a[2] ? "data" : "0") + "," +
                N(static_cast<int32_t>(a[3])) + ")");
            difftest::NotCounted quiet;
            rows.push_back({a[3], a[2]});
            return true;
        });
        On<23, 4>([this](const uint32_t *a) {
            Log(name + ".AddImageCell(" + N(static_cast<int32_t>(a[0])) + "," + NameOf(a[1]) + "," + N(a[2]) + "," +
                N(a[3] & 0xff) + ")");
            return true;
        });
        On<24, 5>([this](const uint32_t *a) {
            const auto *colors = reinterpret_cast<const uint32_t *>(a[2]);
            Log(name + ".AddTextCell(" + N(static_cast<int32_t>(a[0])) + ",'" + Text(a[1]) + "'," + X(colors[0]) + "," +
                X(colors[1]) + "," + X(colors[2]) + "," + X(colors[3]) + "," + NameOf(a[3]) + "," + N(a[4]) + ")");
            return true;
        });
        On<25, 4>([this](const uint32_t *a) {
            Log(name + ".AddTextCell(" + N(static_cast<int32_t>(a[0])) + ",'" + Text(a[1]) + "'," + NameOf(a[2]) + "," +
                N(a[3]) + ")");
            return true;
        });
        On<26, 1>([this](const uint32_t *a) {
            Log(name + ".ClearRows(" + N(a[0] & 0xff) + ")");
            rows.clear();
            selected = -1;
            return true;
        });
        On<34, 3>([this](const uint32_t *a) {
            if (a[0] >= rows.size() || a[1] != 0) std::abort(); // no such cell: the fixture is wrong
            std::memcpy(reinterpret_cast<void *>(a[2]), &rows[a[0]].data, 4);
            return true;
        });
        On<41, 4>([this](const uint32_t *a) {
            selected = static_cast<int32_t>(a[0]);
            if (selected >= static_cast<int32_t>(rows.size())) selected = -1;
            Log(name + ".SelectRow(" + N(static_cast<int32_t>(a[0])) + "," + N(a[1] & 0xff) + "," + N(a[2] & 0xff) + "," +
                N(a[3] & 0xff) + ")");
            return true;
        });
        Get<43>(selected);
        On<44, 0>([this](const uint32_t *) { return selected < 0 ? 0xffffffffu : rows[static_cast<size_t>(selected)].key; });
        On<48, 2>([this](const uint32_t *a) {
            Log(name + ".SetSelectedBgColor(" + X(a[0]) + "," + N(a[1] & 0xff) + ")");
            return 0u;
        });
        On<52, 6>([this](const uint32_t *a) {
            Log(name + ".SetScrollbar(" + N(a[0] & 0xff) + "," + N(a[1] & 0xff) + "," + NameOf(a[2]) + "," + NameOf(a[3]) +
                "," + NameOf(a[4]) + "," + N(static_cast<int32_t>(a[5])) + ")");
            return 0u;
        });
        On<57, 1>([this](const uint32_t *a) { return Note("ScrollToRow", a, 1); });
        Get<59>(top);
    }
    bool Note(const char *what, const uint32_t *a, int count)
    {
        std::string line = name + "." + what + "(";
        for (int i = 0; i < count; ++i) line += (i ? "," : "") + N(static_cast<int32_t>(a[i]));
        Log(line + ")");
        return true;
    }
};

// ---- the neighbourhood and the lot -----------------------------------------------------------------------------------

using ObjectIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

// An object on the lot, or the target or stack object of a dialog.
struct SimObject : Obj {
    static constexpr uint32_t kIidPerson = 0x5a69d3d5;
    std::unique_ptr<ObjectIds> ids; // its first id list
    Obj attributes, person;
    Obj *attributeTable = nullptr;
    uint32_t attribute2a = 0;
    uint32_t inventoryId = 0x10021; // person data 0x1f; the caller takes the low half
    // What a script run on this object answers: (name, first argument).
    std::function<bool(const std::string &, int16_t)> script = [](const std::string &, int16_t) { return false; };

    explicit SimObject(const std::string &label) : Obj(label), attributes(label + ".attributes"), person(label + ".person")
    {
        attributes.On<3, 1>([this](const uint32_t *a) { return a[0] == 0x2a ? attribute2a : 0x77u; });
        person.On<10, 2>([this](const uint32_t *a) { return a[0] == 0x1f && a[1] == 1 ? inventoryId : 0u; });
        On<20, 2>([this](const uint32_t *a) {
            Log(name + ".SetArgument(" + N(a[0]) + "," + N(static_cast<int32_t>(a[1])) + ")");
            return 0u;
        });
        GetObj<64>(attributeTable);
        On<241, 7>([this](const uint32_t *a) {
            int16_t args[4];
            std::memcpy(args, reinterpret_cast<const void *>(a[3]), sizeof args);
            const std::string script_ = reinterpret_cast<const char *>(a[2]);
            const bool answer = script(script_, args[0]);
            Log(name + ".Run(" + NameOf(a[0]) + "," + N(a[1]) + "," + script_ + ",[" + N(args[0]) + "," + N(args[1]) + "," +
                N(args[2]) + "," + N(args[3]) + "]," + N(a[4]) + "," + N(a[5]) + "," + N(a[6] & 0xff) + ")->" + N(answer));
            return answer;
        });
        On<262, 5>([this](const uint32_t *a) {
            auto *const text = reinterpret_cast<cIGZString *>(a[0]);
            Log(name + ".Expand(" + std::string(text->ToChar()) + "," + N(static_cast<int32_t>(a[1])) + "," + NameOf(a[2]) +
                "," + N(a[3]) + "," + N(a[4]) + ")");
            return 0u;
        });
        On<265, 1>([this](const uint32_t *a) { return a[0] == 0 ? U(ids.get()) : 0u; });
    }
    void SetIds(std::initializer_list<int16_t> list) { ids = std::make_unique<ObjectIds>(list); }
    std::string IdsText() const
    {
        std::string text = "ids:";
        if (ids)
            for (int16_t id : *ids) text += " " + N(id);
        return text;
    }
};

struct Neighbor : Obj {
    uint32_t id, personDataId;
    std::string first, last;
    Obj names;
    Neighbor(int16_t neighborId, uint32_t personData, std::string firstName, std::string lastName)
        : Obj("neighbor" + N(neighborId)), id(static_cast<uint16_t>(neighborId)), personDataId(personData),
          first(std::move(firstName)), last(std::move(lastName)), names(name + ".names")
    {
        Get<8>(id);
        On<10, 0>([this](const uint32_t *) { return U(&names); });
        Get<15>(personDataId);
        On<40, 1>([this](const uint32_t *a) { return Hand(a[0], first + "-" + last); });
        names.On<49, 1>([this](const uint32_t *a) { return Hand(a[0], first); });
        names.On<51, 1>([this](const uint32_t *a) { return Hand(a[0], last); });
    }
    static uint32_t Hand(uint32_t out, const std::string &text)
    {
        reinterpret_cast<cIGZString *>(out)->Copy(cRZString(text));
        return 1;
    }
};

struct Family : Obj {
    std::vector<uint32_t> members;
    uint32_t homeLot;
    Family(const std::string &label, std::vector<uint32_t> list, uint32_t lot)
        : Obj(label), members(std::move(list)), homeLot(lot)
    {
        On<29, 1>([this](const uint32_t *a) {
            for (uint32_t member : members)
                if (member == a[0]) return true;
            return false;
        });
        Get<42>(homeLot);
    }
};

// One Sim the visitor knows (iid 0x37f2931f).
struct KnownSim : Obj {
    uint32_t personDataId = 0;
    int32_t scoreA = 0, scoreB = 0, sortValue = 0;
    bool friend11 = false, enemy = false, friend14 = false, love = false, crush = false;
    explicit KnownSim(uint32_t id) : Obj("known" + N(static_cast<int32_t>(id))), personDataId(id)
    {
        faces[0x37f2931f] = this;
        Get<5>(personDataId);
        Get<9>(scoreA);
        Get<10>(scoreB);
        Get<11>(friend11);
        Get<13>(enemy);
        Get<14>(friend14);
        Get<16>(love);
        Get<21>(crush);
        Get<31>(sortValue);
    }
};

// ---- the world -------------------------------------------------------------------------------------------------------

struct World;
inline World *gWorld = nullptr;

// What a map has for `key`, without adding to it (a node would count as a leak of the code under test).
template <class Key, class Value, class Asked> Value Find(const std::map<Key, Value> &map, Asked key)
{
    const auto found = map.find(static_cast<Key>(key));
    return found != map.end() ? found->second : Value{};
}

constexpr uint32_t kTripGroup = 0x7fa7dc7c, kBenefitGroup = 0x11110001, kSourceGroup = 0x22220001,
                   kObjectFileGroup = 0x22220002, kGlobalsGroup = 0x22220003;

struct World {
    uiworld::Cells cells;
    Obj framework{"framework"}, winMgr{"winMgr"}, toolbar{"toolbar"}, globals{"globals"}, neighborhood{"neighborhood"},
        families{"families"}, neighbors{"neighbors"}, bridge{"bridge"}, definitions{"definitions"}, objects{"objects"},
        resources{"resources"}, languages{"languages"}, language{"language"}, persist{"persist"}, dayNames{"dayNames"},
        simulator{"simulator"}, controls{"controls"}, uiServices{"uiServices"}, thumbnails{"thumbnails"},
        messageServer{"messageServer"}, frame{"frame"}, frameOwner{"frameOwner"}, lot{"lot"};
    Obj *winMgrService = &winMgr, *mainWindow = &main, *toolbarObj = &toolbar, *neighborhoodObj = &neighborhood,
        *familiesObj = &families, *neighborsObj = &neighbors, *bridgeObj = &bridge, *definitionsObj = &definitions,
        *objectsObj = &objects, *lotObj = &lot, *controlsService = &controls;
    Win main{"main", 0};
    SimObject target{"target"}, stackObject{"stackObject"}, controller{"controller"}, other{"other"};
    std::vector<Obj *> lotObjects;
    std::map<std::pair<uint32_t, uint32_t>, cRZString> strings; // by group and (table << 16 | entry)
    std::map<std::string, std::string> properties;              // what the dialog's property child holds
    std::set<uint32_t> missingImages;                           // resource instances StandLoadUIImage fails to load
    bool haveProperties = true;
    int32_t today = 2;
    bool dayNamesThere = true;
    uint32_t dialogAnswer = 0; // the message box's
    std::function<void()> modal = [] {};
    std::function<void()> duringInput = [] {}; // while the window manager handles an input event
    bool scriptsLoad = true;                   // LoadUIScript finds its scripts
    bool scriptsReport = true;                 // and says so
    cRZString lotName{"Lot Name"};

    // Everything made along the way (images, panels, neighbours), counted with the rest at the end.
    // Obj cannot have a virtual destructor because its fake COM vtable pointer sits at +0, so erase the concrete deleter.
    std::vector<std::unique_ptr<Obj, void (*)(Obj *)>> made;
    template <class T, class... A> T &Make(A &&...a)
    {
        difftest::NotCounted quiet;
        std::unique_ptr<Obj, void (*)(Obj *)> object(new T(std::forward<A>(a)...),
                                                     [](Obj *p) { delete static_cast<T *>(p); });
        T &kept = *static_cast<T *>(object.get());
        made.push_back(std::move(object));
        return kept;
    }

    std::map<int32_t, Obj *> neighborById;
    std::map<int32_t, Obj *> familyById;
    std::vector<KnownSim *> known;
    std::map<uint32_t, bool> missingFonts;
    std::vector<const Obj *> watched; // objects of a derived world, counted at the end as well
    std::map<uint32_t, Obj *> records; // object definitions by packed id
    uint32_t portraitWidth = 0;        // 0: no portraits
    std::function<Obj *(uint32_t index)> picture = [](uint32_t) { return nullptr; };
    std::map<uint32_t, Win *> scripts; // the first window of each UI script; the panels' is made each time
    std::function<Win *()> makePanel;
    cITSInventory *inventory = nullptr;

    explicit World(difftest::Context &ctx) : cells(ctx)
    {
        gWorld = this;
        framework.On<5, 3>([this](const uint32_t *a) {
            Obj *service = nullptr;
            if (a[0] == 0xa417445e && a[1] == 0x5a4) service = winMgrService;
            if (a[0] == 0x0bd09b0b && a[1] == 0xebd09b07) service = &uiServices;
            if (a[0] == 0xc2c2eb0f && a[1] == 0x22c2eb1f) service = controlsService;
            if (service) ++service->refs;
            Put(a[2], service);
            return service != nullptr;
        });
        winMgr.GetObj<3>(mainWindow);
        winMgr.On<7, 3>([this](const uint32_t *a) {
            Log("winMgr.SendInputEvent(" + X(a[0]) + "," + NameOf(a[1]) + "," + N(static_cast<int32_t>(a[2])) + ")");
            duringInput();
            return true;
        });
        winMgr.On<42, 1>([this](const uint32_t *a) {
            Log("winMgr.DoModal(" + NameOf(a[0]) + ")");
            modal();
            return 1u;
        });
        main.width = 1024;
        main.height = 767;
        int32_t *const screen = main.screen;
        screen[0] = 0, screen[1] = 0, screen[2] = 1024, screen[3] = 767;
        toolbar.On<18, 0>([](const uint32_t *) { return Log("toolbar.PushPause"), 0u; });
        toolbar.On<19, 0>([](const uint32_t *) { return Log("toolbar.PopPause"), 0u; });
        toolbar.On<82, 5>([this](const uint32_t *a) {
            Log("toolbar.ShowDialog(" + std::string(Text(a[0])) + "," + Text(a[1]) + "," + N(a[2]) + "," + N(a[3]) + "," +
                NameOf(a[4]) + ")");
            return dialogAnswer;
        });
        globals.GetObj<6>(neighborhoodObj);
        globals.GetObj<9>(familiesObj);
        globals.GetObj<10>(neighborsObj);
        globals.GetObj<15>(bridgeObj);
        globals.GetObj<24>(definitionsObj);
        globals.GetObj<26>(objectsObj);
        neighborhood.On<39, 1>([this](const uint32_t *a) { return a[0] == 0x21 ? U(inventory) : 0u; });
        neighborhood.On<57, 1>([this](const uint32_t *a) { return a[0] == 7 ? U(lotObj) : 0u; });
        lot.On<20, 0>([this](const uint32_t *) { return U(&lotName); });
        families.On<11, 1>([this](const uint32_t *a) { return U(Find(familyById, a[0])); });
        families.On<19, 1>([this](const uint32_t *a) {
            auto &ids = *reinterpret_cast<ObjectIds *>(a[0]);
            for (const auto &family : familyById) ids.push_back(static_cast<int16_t>(family.first));
            return 0u;
        });
        neighbors.On<16, 2>([this](const uint32_t *a) {
            return (a[1] & 0xff) == 1 ? U(Find(neighborById, a[0])) : 0u;
        });
        bridge.On<12, 2>([this](const uint32_t *a) {
            Log("bridge.ListKnownSims(" + NameOf(a[0]) + ")");
            for (KnownSim *sim : known) CallSlot<bool>(reinterpret_cast<void *>(a[1]), 9, sim);
            return 0u;
        });
        globalsFile.Get<11>(globalsFileGroup);
        definitions.On<6, 0>([this](const uint32_t *) { return U(&globalsFile); });
        definitions.On<14, 1>([this](const uint32_t *a) { return U(Find(records, a[0])); });
        objects.On<29, 1>([this](const uint32_t *a) { return a[0] == 0xfffffffbu ? U(&stackObject) : 0u; });
        objects.On<33, 0>([this](const uint32_t *) { return U(&lotObjects); });
        resources.On<3, 5>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            const auto found = strings.find({key[1], key[2]});
            if (found == strings.end()) {
                Log("no text " + X(key[1]) + "/" + X(key[2]));
                Put(a[2], nullptr);
                return false;
            }
            found->second.AddRef();
            Put(a[2], &found->second);
            return true;
        });
        languages.On<38, 1>([this](const uint32_t *) { return U(&language); });
        language.On<22, 3>([](const uint32_t *a) {
            if ((a[2] & 0xff) != 0) Log("Compare with case");
            return static_cast<uint32_t>(std::strcmp(Text(a[0]), Text(a[1])));
        });
        language.On<28, 3>([](const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[2])->Copy(cRZString(std::string(Text(a[1])) + "," + Text(a[0])));
            return 1u;
        });
        persist.On<5, 5>([this](const uint32_t *a) {
            const auto *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("persist.Get(" + X(key[0]) + "," + X(key[1]) + "," + X(key[2]) + "," + X(key[3]) + "," + X(a[1]) + "," +
                N(a[3]) + "," + N(a[4]) + ")");
            Put(a[2], dayNamesThere ? &dayNames : nullptr);
            if (dayNamesThere) ++dayNames.refs;
            return dayNamesThere;
        });
        dayNames.On<6, 2>([this](const uint32_t *a) {
            if (static_cast<int32_t>(a[1]) != -1) Log("day name in language " + N(static_cast<int32_t>(a[1])));
            difftest::NotCounted quiet;
            return U(&dayTexts.try_emplace(a[0], cRZString("day" + N(static_cast<int32_t>(a[0])))).first->second);
        });
        simulator.On<15, 1>([this](const uint32_t *a) { return a[0] == 0x22 ? static_cast<uint32_t>(today) : 0x55u; });
        controls.On<5, 1>([this](const uint32_t *a) {
            Log("controls.GetFont(" + X(a[0]) + ")");
            return missingFonts.count(a[0]) ? 0u : U(&Make<Obj>("font" + X(a[0])));
        });
        static Obj *thumbnailsObj;
        thumbnailsObj = &thumbnails;
        uiServices.GetObj<4>(thumbnailsObj);
        thumbnails.On<11, 7>([this](const uint32_t *a) {
            Log("portrait(" + X(a[0]) + "," + N(a[1]) + "," + N(a[2]) + "," + N(a[5] & 0xff) + "," + N(a[6] & 0xff) + ")");
            if (!portraitWidth) return Put(a[4], nullptr), false;
            return Make<Buffer>("portrait" + X(a[0]), portraitWidth, portraitWidth).Query(a[3], a[4]);
        });
        thumbnails.On<62, 4>([this](const uint32_t *a) {
            Log("picture(" + NameOf(a[0]) + "," + N(static_cast<int32_t>(a[3])) + ")");
            Obj *const found = picture(a[3]);
            if (!found) return Put(a[2], nullptr), false;
            return found->Query(a[1], a[2]);
        });
        messageServer.On<5, 2>([](const uint32_t *) { return Log("messages.Add"), true; });
        messageServer.On<6, 2>([](const uint32_t *) { return Log("messages.Remove"), true; });

        for (SimObject *object : {&target, &stackObject}) object->faces[SimObject::kIidPerson] = &object->person;
        for (SimObject *object : {&controller, &other}) object->attributeTable = &object->attributes;
        controller.attribute2a = 1;
        lotObjects = {nullptr, &stackObject, &other, &controller};

        // The tree frame: object -5 in a behaviour whose owner is definition 0x4000.
        frame.On<12, 0>([](const uint32_t *) { return 0x7777fffbu; });
        frame.On<20, 0>([this](const uint32_t *) { return U(&frameOwner); });
        frameOwner.On<38, 0>([](const uint32_t *) { return 0x4000u; });
        AddRecord(0x4000, "dialogOwner", kSourceGroup);

        cells.Set(0x10c9378, &framework);
        cells.Set(0x10cc288, &globals);
        cells.Set(0x10cc28c, toolbarObj);
        cells.Set(0x10cc2a0, &uiServices);
        cells.Set(0x10cc2ac, &simulator);
        cells.Set(0x10f5198, &messageServer);
        cells.Set(0x10f519c, nullptr); // GetCachedMessageServer (0x9c5a89)
        cells.Set(0x10f51a8, &resources);
        cells.Set(0x10f51ac, &winMgr);
        cells.Set(0x10cc2e4, &winMgr); // GetCachedWinMgr (0x20e087)
        cells.Set(0x10f51b4, nullptr); // no sound system
        cells.Set(0x10f51c8, &languages);
        cells.Set(0x10faf6c, &persist);
        gLog.clear();
    }
    ~World() { gWorld = nullptr; }

    void Text_(uint32_t group, uint16_t table, uint16_t entry, const std::string &text)
    {
        cRZString &kept = strings.try_emplace({group, static_cast<uint32_t>(table) << 16 | entry}).first->second;
        kept.mString = text;
        kept.mRefCount = 1000; // never freed by its users
    }
    struct Record : Obj {
        Obj behavior, constants, source, objectFile;
        uint32_t group, sourceGroup, objectFileGroup = kObjectFileGroup;
        Obj *sourceObj = &source, *objectFileObj = &objectFile;
        std::map<int32_t, int16_t> values;
        Record(const std::string &label, uint32_t itsGroup)
            : Obj(label), behavior(label + ".behavior"), constants(label + ".constants"), source(label + ".source"),
              objectFile(label + ".objectFile"), group(itsGroup), sourceGroup(itsGroup)
        {
            On<18, 0>([this](const uint32_t *) { return U(&behavior); });
            Get<66>(group);
            GetObj<67>(sourceObj);
            GetObj<70>(objectFileObj);
            source.Get<11>(sourceGroup);
            objectFile.Get<11>(objectFileGroup);
            constants.faces[0x5b267c89] = &constants;
            behavior.On<29, 3>([this](const uint32_t *a) {
                Log(name + ".GetConstants(" + X(a[0]) + ")");
                return constants.Query(a[1], a[2]);
            });
            // Only ax is the answer.
            constants.On<11, 1>([this](const uint32_t *a) {
                return 0x5a5a0000u | static_cast<uint16_t>(Find(values, a[0]));
            });
        }
    };
    Record &AddRecord(uint32_t id, const std::string &label, uint32_t group)
    {
        Record &record = Make<Record>(label, group);
        records[id] = &record;
        return record;
    }
    Neighbor &AddNeighbor(int16_t id, uint32_t personDataId, const std::string &first, const std::string &last)
    {
        Neighbor &neighbor = Make<Neighbor>(id, personDataId, first, last);
        neighborById[id] = &neighbor;
        return neighbor;
    }
    KnownSim &AddKnown(uint32_t personDataId)
    {
        KnownSim &sim = Make<KnownSim>(personDataId);
        known.push_back(&sim);
        return sim;
    }

    // Every object still counted, by name: none after a dialog and its popup are gone.
    void LogReferences()
    {
        const auto check = [](const Obj &object) {
            if (object.refs != 0) Log(object.name + " still has " + N(object.refs));
        };
        for (const Obj *object : {&framework, &winMgr, &toolbar, &globals, &uiServices, &thumbnails, &controls, &dayNames,
                                  &persist, &target.person, &stackObject.person})
            check(*object);
        for (const auto &object : made) check(*object);
        for (const Obj *object : watched) check(*object);
    }

    Obj globalsFile{"globalsFile"};
    uint32_t globalsFileGroup = kGlobalsGroup;
    std::map<uint32_t, cRZString> dayTexts;
};

// ---- stand-ins for the callees with tests of their own ---------------------------------------------------------------

inline bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *arg, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                      bool screenSized)
{
    Log("LoadUIScript(" + X(instance) + "," + (arg ? "arg" : "null") + "," + (proc ? "proc" : "null") + "," +
        (out ? "out" : "null") + "," + N(screenSized) + ")");
    if (out) *out = nullptr;
    if (!gWorld->scriptsLoad) return false;
    Win *window = Find(gWorld->scripts, instance);
    if (!window && gWorld->makePanel) window = gWorld->makePanel();
    if (proc && window) {
        window->proc = proc;
        CallSlot<bool>(proc, 6, window, nullptr);
    }
    if (out) {
        difftest::NotCounted quiet;
        Obj &set = gWorld->Make<Obj>("scriptSet");
        set.On<8, 1>([window](const uint32_t *a) { return a[0] == 0 ? U(window) : 0u; });
        set.On<9, 1>([](const uint32_t *a) { return Log("scriptSet.SetOwnsWindows(" + N(a[0] & 0xff) + ")"), 0u; });
        ++set.refs;
        *out = set.As<cIGZScriptableControlSet>();
    }
    return gWorld->scriptsReport;
}
inline bool __cdecl StandLoadUIImage(uint32_t instance, uint32_t iid, void **out, uint32_t group)
{
    Log("LoadUIImage(" + X(instance) + "," + X(group) + ")");
    if (gWorld->missingImages.count(instance)) {
        if (out) *out = nullptr;
        return false;
    }
    return gWorld->Make<Buffer>("image" + X(instance), 16, 16).Query(iid, U(out)) != 0;
}
inline bool __cdecl StandScale(cIGZBuffer *source, int32_t width, int32_t height, uint32_t iid, void **out, uint32_t mode)
{
    const std::string name = "scaled(" + NameOf(U(source)) + "," + N(width) + "," + N(height) + "," + N(mode) + ")";
    return gWorld->Make<Buffer>(name, width, height).Query(iid, U(out)) != 0;
}
inline bool __cdecl StandFit(cIGZBuffer *source, uint32_t width, uint32_t height, uint32_t iid, void **out)
{
    const std::string name = "fitted(" + NameOf(U(source)) + "," + N(width) + "," + N(height) + ")";
    return gWorld->Make<Buffer>(name, width, height).Query(iid, U(out)) != 0;
}
inline bool __cdecl StandCopy(cIGZBuffer *source, uint32_t iid, void **out)
{
    auto *const from = reinterpret_cast<Buffer *>(source);
    return gWorld->Make<Buffer>("copy(" + from->name + ")", from->width, from->height).Query(iid, U(out)) != 0;
}
inline bool __cdecl StandMask(cIGZBuffer *mask, cIGZBuffer *target)
{
    Log("ApplyAlphaMask(" + NameOf(U(mask)) + "," + NameOf(U(target)) + ")");
    return true;
}
inline cRZString *__cdecl StandFormatInteger(int32_t value)
{
    difftest::NotCounted quiet;
    static cRZString text;
    text.mString = "#" + N(value);
    return &text;
}
inline bool __fastcall StandLoadProperties(cTSUIPropertyTable *table, void *, cIGZWin *window, uint32_t id)
{
    Log("LoadProperties(" + NameOf(U(window)) + "," + X(id) + ")");
    if (!gWorld->haveProperties) return false;
    for (const auto &property : gWorld->properties)
        CallSlot<void>(table, 1, property.first.c_str(), property.second.c_str());
    return true;
}

// The COM for the real inventory of the benefits dialog: it makes inventory tokens.
inline cIGZCOM *__cdecl StandTokenCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        if (a[0] != cTSInventoryToken::kClassId) std::abort();
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->AddRef();
        Put(a[2], token);
        return 1u;
    });
    return com.As<cIGZCOM>();
}

inline void *__cdecl GameNew(size_t bytes) { return ::operator new(bytes); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline int __cdecl NoAtexit(void (*)()) { return 0; }

struct Stands {
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    shape::CodePatch gameAtexit{0x824cbe, shape::CodeOf(&NoAtexit)};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandTokenCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn loadImage{0x743877, &ui_image::LoadUIImageResource, &StandLoadUIImage};
    shape::StandIn scale{0x7444d5, &ui_image::ScaleBuffer, &StandScale};
    shape::StandIn fit{0x74206a, &ui_image::FitBuffer, &StandFit};
    shape::StandIn copy{0x7422fc, &ui_image::CopyBuffer, &StandCopy};
    shape::StandIn mask{0x741d03, &ui_image::ApplyAlphaMask, &StandMask};
    shape::StandIn formatInteger{0x743d7e, &FormatIntegerLocalized, &StandFormatInteger};
    shape::StandIn properties{0x744e87, &cTSUIPropertyTable::LoadFromChild, &StandLoadProperties};
    svcfx::AllocatorScope allocator;
};

// ---- the three routes ------------------------------------------------------------------------------------------------

enum class Route { kOriginal, kOurs, kHooked };
constexpr Route kRoutes[] = {Route::kOriginal, Route::kOurs, Route::kHooked};
inline const char *RouteName(Route route)
{
    return route == Route::kOriginal ? "original" : route == Route::kOurs ? "ours" : "hooked";
}

struct FaceTable {
    uint32_t offset, rva;
    size_t slots;
};
struct ClassFacts {
    size_t size;
    uint32_t constructor, destructor;
    std::vector<FaceTable> faces;
};
inline const ClassFacts kTrip{0x154, 0x706bfe, 0x706d37, {{0, 0xdf1b10, 46}, {8, 0xdf1bcc, 4}, {0xc, 0xdf1be0, 13}}};
inline const ClassFacts kBenefits{
    0xa4, 0x70c862, 0x70c9a6, {{0, 0xdf1f60, 42}, {8, 0xdf200c, 13}, {0xc, 0xdf2044, 4}, {0x10, 0xdf2058, 4}}};
inline const ClassFacts kPopup{0xd8, 0x70c92e, 0x70cae5, {{0, 0xdf206c, 31}, {8, 0xdf20ec, 21}}};

template <class T> const ClassFacts &FactsOf();
template <> inline const ClassFacts &FactsOf<cTSWinProcGoOnVacationDialog>() { return kTrip; }
template <> inline const ClassFacts &FactsOf<cTSWinProcVacationBenefitsDialog>() { return kBenefits; }
template <> inline const ClassFacts &FactsOf<cTSWinProcVacationBenefitsPopup>() { return kPopup; }

// An object of the class on one of the routes. Its fields are read through our class: the layouts are the same.
template <class T> class Subject {
public:
    Subject(difftest::Context &ctx, Route itsRoute) : route(itsRoute), mCtx(ctx)
    {
        const ClassFacts &facts = FactsOf<T>();
        std::memset(mMemory, 0, sizeof mMemory);
        if (route == Route::kOriginal) {
            ctx.Original<void *(__thiscall *)(void *)>(facts.constructor)(mMemory);
            return;
        }
        ::new (static_cast<void *>(mMemory)) T;
        if (route != Route::kHooked) return;
        for (const FaceTable &face : facts.faces) {
            difftest::NotCounted quiet;
            mTables.push_back(std::make_unique<hookedtable::HookedTable>(face.rva, face.slots));
            const uint32_t word = mTables.back()->Word();
            std::memcpy(mMemory + face.offset, &word, sizeof word);
        }
    }
    Subject(const Subject &) = delete;
    Subject &operator=(const Subject &) = delete;
    ~Subject()
    {
        if (route == Route::kOriginal) {
            mCtx.Original<void(__thiscall *)(void *)>(FactsOf<T>().destructor)(mMemory);
        } else {
            get()->~T();
        }
        difftest::NotCounted quiet;
        std::vector<std::unique_ptr<hookedtable::HookedTable>>().swap(mTables);
    }
    T *get() { return reinterpret_cast<T *>(mMemory); }
    T *operator->() { return get(); }
    template <class R, class... A> R Call(unsigned slot, A... a) { return CallSlot<R>(mMemory, slot, a...); }
    template <class R, class... A> R CallFace(uint32_t offset, unsigned slot, A... a)
    {
        return CallSlot<R>(mMemory + offset, slot, a...);
    }

    const Route route;

private:
    difftest::Context &mCtx;
    alignas(8) uint8_t mMemory[sizeof(T)];
    std::vector<std::unique_ptr<hookedtable::HookedTable>> mTables;
};

inline bool SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
                     const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const std::string a = i < original.size() ? original[i] : "(end)", b = i < ours.size() ? ours[i] : "(end)";
        if (a == b) continue;
        ctx.Fail("%s, line %zu after '%s':\n  original %s\n  ours     %s", what.c_str(), i,
                 i ? original[i - 1].c_str() : "", a.c_str(), b.c_str());
        return false;
    }
    return true;
}

// Runs `scenario(subject, world)` on every route, after `build(world)`, and compares the logs. The original's log must
// hold `expected`, so a scenario that does nothing fails. `routes` starts with the original; a class whose slots have no
// hook rows is left without Route::kHooked.
template <class T, class Place = World, class Build, class Scenario>
void Compare(difftest::Context &ctx, const std::string &what, const std::string &expected, Build build, Scenario scenario,
             std::initializer_list<Route> routes = {Route::kOriginal, Route::kOurs, Route::kHooked})
{
    std::vector<std::string> original;
    for (Route route : routes) {
        Place world(ctx);
        build(world);
        gLog.clear();
        int64_t blocks;
        {
            difftest::AllocationCounter counter;
            {
                Subject<T> subject(ctx, route);
                scenario(subject, world);
            }
            blocks = counter.Blocks();
        }
        world.LogReferences();
        if (route == Route::kOriginal) {
            original = gLog;
            bool found = false;
            for (const std::string &line : original) found = found || line.find(expected) != std::string::npos;
            ++ctx.cases;
            if (!found) ctx.Fail("%s: the original's log has no '%s'", what.c_str(), expected.c_str());
        } else {
            ++ctx.cases;
            if (blocks != 0) ctx.Fail("%s (%s): %d blocks left", what.c_str(), RouteName(route), static_cast<int>(blocks));
            SameLogs(ctx, what + " (" + RouteName(route) + ")", original, gLog);
        }
    }
}

} // namespace vacdlg
