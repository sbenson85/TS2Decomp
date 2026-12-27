#pragma once
// The shared fixture for the tests of the game's modal Sim dialogs (tests/ui_winproc_set_aspiration_dialog.cpp and
// tests/ui_winproc_jewelry_dialog.cpp, lane 261222zzj): counted fakes for the windows and services such a dialog asks, a
// Scene that builds the dialog on one side and enters it, and the comparison of the two sides.
//
// Each case (Both) runs four times: the original's object (its constructor, its vtables) and ours, each entered through the
// vtable slot and again through the function itself (the RVA; our hook's adapter). The calls the dialog makes on itself go
// where that object's vtable points. What the two sides must agree on: the answers, the calls that change something, the
// object's fields afterwards, the net count of every counted object, and no heap block left over.
//
// Getters are not logged, so neither their number nor their order is compared; AddRef and Release are compared as net
// counts (in order only with gLogRefs). Windows keep a live rectangle, so what is read before and after a move differs.

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/GZCOM.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZLegacyControl.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "rz/MiscHelpersA.h"
#include "rz/StaticGetters.h"
#include "rz/TopCallersA.h"
#include "rz/cRZString.h"
#include "ui/GZWinHelpers.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace simdlg {

using cc_test::cfx::Dispatch;
using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;

// ---- Small helpers --------------------------------------------------------------------------------------------------

inline uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
constexpr uint32_t Al(bool value) { return fuzz::DirtyBool(value, 0x57); } // a bool answer: only al means anything
inline void Out(uint32_t address, const void *value) { std::memcpy(reinterpret_cast<void *>(address), &value, 4); }
inline std::string N(int32_t v) { return std::to_string(v); }
inline uint32_t FloatWord(float v)
{
    uint32_t word;
    std::memcpy(&word, &v, 4);
    return word;
}
template <class Fn> const void *Code(Fn fn) { return reinterpret_cast<const void *>(fn); }

inline void Log(const std::string &line)
{
    difftest::NotCounted notCounted;
    gLog.push_back(line);
}
inline const char *Text(uint32_t string) { return reinterpret_cast<const cIGZString *>(string)->ToChar(); }

// Slots with more than the five arguments the shared fakes take.
template <size_t> using Word = uint32_t;
template <int Slot, class Seq> struct Wide;
template <int Slot, size_t... I> struct Wide<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Call(void *self, void *, Word<I>... args)
    {
        const uint32_t words[] = {args...};
        return Dispatch(self, Slot, words);
    }
};

// ---- Fakes ----------------------------------------------------------------------------------------------------------

struct Scene;
inline Scene *gScene = nullptr;
inline bool gLogRefs = false;
std::string Tag(const void *p); // the fake's name
inline std::string Tag(uint32_t p) { return Tag(reinterpret_cast<const void *>(p)); }

// A counted fake: the net count, and the interfaces it answers QueryInterface with.
struct Thing : Fake {
    int net = 0;
    std::map<uint32_t, Thing *> faces;

    explicit Thing(const std::string &name) : Fake(name.c_str())
    {
        Do(0, 2, [this](const uint32_t *a) {
            const auto it = faces.find(a[0]);
            if (it == faces.end()) return Al(false);
            it->second->HandOut(a[1]);
            return Al(true);
        });
        Do(1, 0, [this](const uint32_t *) {
            ++net;
            if (gLogRefs) Log(obj.label + ".AddRef");
            return 2u;
        });
        Do(2, 0, [this](const uint32_t *) {
            --net;
            if (gLogRefs) Log(obj.label + ".Release");
            return 1u;
        });
    }
    Thing(const Thing &) = delete;
    Thing &operator=(const Thing &) = delete;

    using Body = std::function<uint32_t(const uint32_t *)>;
    void Do(int slot, int arity, Body body)
    {
        On(slot, arity, [body = std::move(body)](void *, const uint32_t *args) {
            difftest::NotCounted notCounted;
            return body(args);
        });
    }
    template <int Slot, int Arity> void DoWide(Body body)
    {
        Do(Slot, 0, std::move(body));
        obj.table[Slot] = reinterpret_cast<void *>(&Wide<Slot, std::make_index_sequence<Arity>>::Call);
    }
    void Answer(int slot, std::function<uint32_t()> value)
    {
        Do(slot, 0, [value = std::move(value)](const uint32_t *) { return value(); });
    }
    // Logs the call: `kinds` has a letter per argument: x a word, d a number, b a bool, p an object, s a cIGZString, z a
    // C string, h a word's low half. The answer is a bool's "true" unless given (what a void slot leaves is not read).
    void Say(int slot, const char *name, const char *kinds = "", uint32_t answer = Al(true))
    {
        Do(slot, static_cast<int>(std::strlen(kinds)), [this, name, kinds, answer](const uint32_t *a) {
            std::string line = obj.label + "." + name + "(";
            for (int i = 0; kinds[i] != 0; ++i) {
                if (i > 0) line += ",";
                switch (kinds[i]) {
                case 'x': line += Hex(a[i]); break;
                case 'h': line += Hex(a[i] & 0xffff); break;
                case 'd': line += N(static_cast<int32_t>(a[i])); break;
                case 'b': line += (a[i] & 0xff) != 0 ? "true" : "false"; break;
                case 'p': line += Tag(a[i]); break;
                case 's': line += std::string("'") + Text(a[i]) + "'"; break;
                case 'z': line += reinterpret_cast<const char *>(a[i]); break;
                default: std::abort();
                }
            }
            Log(line + ")");
            return answer;
        });
    }
    // A slot past the shared fakes' table: `fn` in a longer copy of it. After every Do of this fake.
    void PutPastTheEnd(size_t slot, void *fn)
    {
        longTable.assign(obj.table.begin(), obj.table.end());
        longTable.resize(slot + 1);
        longTable[slot] = fn;
        obj.vt = longTable.data();
    }
    std::vector<void *> longTable;
    void HandOut(uint32_t address)
    {
        ++net;
        Out(address, get());
    }
    template <class T> T *As() { return static_cast<T *>(get()); }
};

// fakes: ifaces::cIGZWin, with a rectangle that moves.
struct WindowThing : Thing {
    struct Rect {
        int32_t left, top, right, bottom;
    };
    uint32_t id;
    Rect area{10, 20, 311, 220};
    WindowThing *parent = nullptr;
    void *winProc = nullptr;                        // the procedure its host took for it
    bool ownsWinProc = false;                       // a counted reference
    static inline std::vector<WindowThing *> hosts; // the windows with a procedure
    cRZString caption;
    std::map<uint32_t, WindowThing *> children;                   // slots 37 to 39
    std::map<std::pair<uint32_t, uint32_t>, Thing *> parts;       // slot 45 (id, iid): anywhere below
    std::map<std::pair<uint32_t, uint32_t>, Thing *> directParts; // slot 43: its own children

    // As cGZWinGen::SetWinProc: the window keeps its procedure alive until it is torn down, so a procedure that a dialog
    // lets go of before the script's control set is still there for the set's last release. Not counted for the object
    // under test, which the test owns without a count (Tag knows its name).
    void TakeWinProc(void *proc)
    {
        {
            difftest::NotCounted notCounted;
            ownsWinProc = Tag(proc) == "<unknown>";
            hosts.push_back(this);
        }
        if (ownsWinProc) cc_test::CallSlot<uint32_t>(proc, 1);
        winProc = proc;
    }
    void DropWinProc()
    {
        void *const proc = std::exchange(winProc, nullptr);
        {
            difftest::NotCounted notCounted;
            std::erase(hosts, this);
        }
        if (std::exchange(ownsWinProc, false)) cc_test::CallSlot<uint32_t>(proc, 2);
    }
    ~WindowThing() { std::erase(hosts, this); }

    int32_t Width() const { return area.right - area.left; }
    int32_t Height() const { return area.bottom - area.top; }
    void Size(int32_t width, int32_t height)
    {
        area.right = area.left + width;
        area.bottom = area.top + height;
    }

    WindowThing(const std::string &name, uint32_t windowId) : Thing(name), id(windowId)
    {
        // As cGZWinGen::Teardown: the procedure is told and let go (counted: what it frees then is the class's).
        On(5, 0, [this](void *, const uint32_t *) {
            Log(obj.label + ".Teardown()");
            if (winProc != nullptr) {
                WindowMessage message{};
                message.id = 6;
                cc_test::CallSlot<bool>(winProc, 7, get(), &message);
                DropWinProc();
            }
            return Al(true);
        });
        Answer(11, [this] { return parent ? U(parent->get()) : 0u; });
        Say(20, "RemoveChild", "p");
        Do(37, 3, [this](const uint32_t *a) {
            Log(obj.label + ".VisitChildren(" + Hex(a[0]) + ")");
            const auto visit = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, uint32_t)>(a[1]);
            for (const auto &child : children) {
                if (!visit(get(), child.first, child.second->get(), a[2])) Log("the visitor stops");
            }
            return Al(true);
        });
        Do(38, 1, [this](const uint32_t *a) { return Child(a[0]); });
        Do(39, 1, [this](const uint32_t *a) { return Child(a[0]); });
        Do(43, 3, [this](const uint32_t *a) { return Part(directParts, a); });
        Do(45, 3, [this](const uint32_t *a) { return Part(parts, a); });
        Answer(49, [this] { return static_cast<uint32_t>(Width()); });
        Answer(50, [this] { return static_cast<uint32_t>(Height()); });
        Answer(51, [this] { return static_cast<uint32_t>(area.left); });
        Answer(52, [this] { return static_cast<uint32_t>(area.top); });
        Answer(53, [this] { return static_cast<uint32_t>(area.right); });
        Answer(54, [this] { return static_cast<uint32_t>(area.bottom); });
        Answer(56, [this] { return U(&area); });
        Do(61, 1, [this](const uint32_t *a) {
            Size(Width(), int32_t(a[0]));
            return Said("SetHeight", N(int32_t(a[0])));
        });
        Do(62, 2, [this](const uint32_t *a) {
            Size(int32_t(a[0]), int32_t(a[1]));
            return Said("SetSize", N(int32_t(a[0])) + "," + N(int32_t(a[1])));
        });
        Do(63, 1, [this](const uint32_t *a) {
            std::memcpy(&area, reinterpret_cast<void *>(a[0]), sizeof area);
            return Said("SetAreaRect", N(area.left) + "," + N(area.top) + "," + N(area.right) + "," + N(area.bottom));
        });
        Do(66, 2, [this](const uint32_t *a) {
            const int32_t width = Width(), height = Height();
            area.left = int32_t(a[0]);
            area.top = int32_t(a[1]);
            Size(width, height);
            return Said("MoveTo", N(area.left) + "," + N(area.top));
        });
        Do(76, 3, [this](const uint32_t *a) {
            auto *x = reinterpret_cast<int32_t *>(a[1]), *y = reinterpret_cast<int32_t *>(a[2]);
            Said("ConvertPointTo", Tag(a[0]) + "," + N(*x) + "," + N(*y));
            *x += 7;
            *y += 11;
            return Al(true);
        });
        Answer(78, [this] { return id; });
        Say(83, "SetFlag", "xb");
        Say(84, "SetVisible", "x");
        Say(85, "Hide");
        Answer(89, [this] { return U(static_cast<cIGZString *>(&caption)); });
        Say(90, "SetCaption", "s");
        Say(99, "SetUserData", "p");
        Say(105, "Invalidate");
    }
    uint32_t Child(uint32_t childId) const
    {
        const auto it = children.find(childId);
        return it == children.end() ? 0u : U(it->second->get());
    }
    uint32_t Said(const char *what, const std::string &args)
    {
        Log(obj.label + "." + what + "(" + args + ")");
        return 1u;
    }
    static uint32_t Part(const std::map<std::pair<uint32_t, uint32_t>, Thing *> &from, const uint32_t *a)
    {
        const auto it = from.find({a[0], a[1]});
        if (it == from.end()) return Al(false);
        it->second->HandOut(a[2]);
        return Al(true);
    }
};

// A UI script's control set, which owns the window it built unless it is told otherwise: the last release takes the window out
// of its parent and tears it down, as ~cGZLegacyControl does. A dialog that lets go of the set too early, or that forgets
// SetOwnsWindows, loses its window here as it would in the game (lane 261223zb).
// fakes: cIGZScriptableControlSet
struct ControlSet : Thing {
    WindowThing &window;
    const bool &hasWindow;
    bool ownsWindow = true;

    ControlSet(const std::string &name, WindowThing &built, const bool &hasBuilt) : Thing(name), window(built), hasWindow(hasBuilt)
    {
        On(2, 0, [this, release = obj.handlers[2]](void *self, const uint32_t *a) {
            const uint32_t answer = release(self, a);
            if (net > 0) return answer;
            Log(obj.label + " released for good");
            if (hasWindow && ownsWindow) {
                if (window.parent != nullptr) cc_test::CallSlot<bool>(window.parent->get(), 20, window.get());
                cc_test::CallSlot<bool>(window.get(), 5);
            }
            return 0u;
        });
        Do(8, 1, [this](const uint32_t *a) {
            if (a[0] != 0) Log(obj.label + ".GetWindowAt(" + Hex(a[0]) + ")");
            return hasWindow ? U(window.get()) : 0u;
        });
        Do(9, 1, [this](const uint32_t *a) {
            ownsWindow = (a[0] & 0xff) != 0;
            Log(obj.label + ".SetOwnsWindows(" + (ownsWindow ? "true" : "false") + ")");
            return 1u;
        });
    }
};

// fakes: cIGZWinBtn
struct ButtonThing : Thing {
    WindowThing window;
    ButtonThing(const std::string &name, uint32_t id) : Thing(name), window(name + ".win", id)
    {
        Answer(3, [this] { return U(window.get()); });
        Say(6, "SetOn");
        Say(7, "SetOff");
        Say(9, "SetOnState", "x");
        Say(35, "SetTooltip", "s");
    }
};

// ---- The scene ------------------------------------------------------------------------------------------------------

// An entry of the class: its RVA, where it sits (face 0, 8 or 0xc, slot; slot -1 for a function that is not virtual) and
// the function our hook jumps to.
struct Entry {
    uint32_t rva;
    int face;
    int slot;
    const void *ours;
};

constexpr uint32_t kCellFramework = 0x10c9378, kCellGlobals = 0x10cc288, kCellToolbar = 0x10cc28c,
                   kCellMessageServer = 0x10f519c;

struct Scene {
    difftest::Context &ctx;
    const int side; // 0 the original, 1 ours
    const bool direct;
    uiworld::Cells cells;
    std::map<const void *, std::string> names;
    std::vector<Thing *> all;
    std::vector<std::unique_ptr<Thing>> owned;
    long blocks = 0; // heap blocks the class took and did not give back
    void *object = nullptr;

    // fakes: cIGZFrameWork, cIGZWinMgr, cITSGlobals, cITSMainToolbar, cIGZMessageServer2, cIGZCOM
    Thing framework{"framework"}, winMgr{"winMgr"}, globals{"globals"}, toolbar{"toolbar"}, messages{"messages"}, com{"com"};
    std::map<std::pair<uint32_t, uint32_t>, Thing *> services; // what GetSystemService finds
    // The window and its script. fakes: cIGZScriptableControlSet, cIGZWinProcHost
    WindowThing mainWindow{"mainWindow", 0}, window{"window", 0x99}, oldParent{"oldParent", 0};
    Thing host{"host"};
    bool scriptLoads = true, scriptHasSet = true, scriptHasWindow = true, hostAnswer = true, hasMainWindow = true;
    ControlSet controls{"controls", window, scriptHasWindow};

    Scene(difftest::Context &context, int whichSide, bool directRoute)
        : ctx(context), side(whichSide), direct(directRoute), cells(context)
    {
        gScene = this;
        for (Thing *t : {&framework, &winMgr, &globals, &toolbar, &messages, &com, static_cast<Thing *>(&mainWindow),
                         static_cast<Thing *>(&window), static_cast<Thing *>(&oldParent), static_cast<Thing *>(&controls), &host}) {
            Know(*t);
        }
        services[{0xa417445e, 0x5a4}] = &winMgr;
        framework.Do(5, 3, [this](const uint32_t *a) {
            const auto it = services.find({a[0], a[1]});
            if (it == services.end()) return Al(false);
            it->second->HandOut(a[2]);
            return Al(true);
        });
        winMgr.Answer(3, [this] { return hasMainWindow ? U(mainWindow.get()) : 0u; });
        winMgr.Do(42, 1, [this](const uint32_t *a) {
            Log("winMgr.DoModal(" + Tag(a[0]) + ") " + Running());
            return 1u;
        });
        toolbar.Say(18, "PushPause");
        toolbar.Say(19, "PopPause");
        mainWindow.area = {0, 0, 800, 601};
        window.faces[cIGZWinProcHost::kIID] = &host;
        // The window tells its new procedure that it is there (counted: what the procedure allocates is the class's).
        host.On(7, 1, [this](void *, const uint32_t *a) {
            {
                difftest::NotCounted notCounted;
                Log("host.SetWinProc(" + Tag(a[0]) + ")");
            }
            if (hostAnswer) window.TakeWinProc(reinterpret_cast<void *>(a[0]));
            WindowMessage message{};
            cc_test::CallSlot<bool>(reinterpret_cast<void *>(a[0]), 6, window.get(), &message);
            return Al(hostAnswer);
        });
        cells.Set(kCellFramework, framework.get());
        cells.Set(kCellGlobals, globals.get());
        cells.Set(kCellToolbar, toolbar.get());
        cells.Set(kCellMessageServer, messages.get());
    }
    virtual ~Scene() { gScene = nullptr; }
    virtual std::string Running() { return ""; }     // the dialog's state while it runs modally
    virtual void DumpFields(const std::string &at) = 0;

    void Know(Thing &thing)
    {
        names[thing.get()] = thing.obj.label;
        all.push_back(&thing);
    }
    template <class T, class... Args> T &New(Args &&...args)
    {
        auto thing = std::make_unique<T>(std::forward<Args>(args)...);
        T &made = *thing;
        Know(made);
        owned.push_back(std::move(thing));
        return made;
    }
    WindowThing &NewWindow(const std::string &name, uint32_t id, WindowThing &parent)
    {
        WindowThing &made = New<WindowThing>(name, id);
        parent.children[id] = &made;
        parent.parts[{id, ::cIGZWin::kIid}] = &made;
        parent.directParts[{id, ::cIGZWin::kIid}] = &made;
        made.parent = &parent;
        return made;
    }
    ButtonThing &NewButton(const std::string &name, uint32_t id)
    {
        ButtonThing &made = New<ButtonThing>(name, id);
        Know(made.window);
        return made;
    }

    void Build(uint32_t size, uint32_t constructor, const uint8_t &ourConstructor, const char *name,
               std::initializer_list<int> faces)
    {
        void *memory = ::operator new(size);
        std::memset(memory, 0xa7, size);
        const auto construct = side == 0 ? ctx.Original<void *(__thiscall *)(void *)>(constructor)
                                         : reinterpret_cast<void *(__thiscall *)(void *)>(
                                               const_cast<uint8_t *>(&ourConstructor));
        difftest::AllocationCounter counter;
        object = construct(memory);
        blocks += long(counter.Blocks());
        names[object] = name;
        for (const int face : faces) names[Face(face)] = std::string(name) + "+" + N(face);
    }
    void *Face(int offset) const { return static_cast<uint8_t *>(object) + offset; }

    // Calls the entry on this side, through the vtable or directly.
    template <class R, class... Args> R Call(const Entry &entry, Args... args)
    {
        using Fn = R(__thiscall *)(void *, Args...);
        Fn fn;
        void *self = Face(entry.face);
        if (!direct && entry.slot >= 0) {
            fn = reinterpret_cast<Fn>((*static_cast<void ***>(self))[entry.slot]);
        } else if (side == 0) {
            fn = ctx.Original<Fn>(entry.rva);
        } else {
            fn = reinterpret_cast<Fn>(const_cast<void *>(entry.ours));
        }
        difftest::AllocationCounter counter;
        if constexpr (std::is_void_v<R>) {
            fn(self, args...);
            blocks += long(counter.Blocks());
        } else {
            R result = fn(self, args...);
            blocks += long(counter.Blocks());
            return result;
        }
    }
    template <class... Args> void CallBool(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        const bool result = Call<bool>(entry, args...);
        Log(std::string(what) + " = " + (result ? "true" : "false"));
    }
    template <class... Args> void CallVoid(const char *what, const Entry &entry, Args... args)
    {
        Log(std::string(what) + " begins");
        Call<void>(entry, args...);
        Log(std::string(what) + " done");
    }

    std::string Counts() const
    {
        std::string counts;
        for (const Thing *thing : all)
            if (thing->net != 0) counts += thing->obj.label + ":" + N(thing->net) + " ";
        return counts;
    }
    void Dump(const char *when)
    {
        const std::string at = std::string(when) + ": ";
        Log(at + "refs=" + N(int32_t(vtpair::WordAt(object, 4))));
        DumpFields(at);
        Log(at + "counts " + Counts());
    }
    // The fields and counts, then the deleting destructor (flag 1), the counts again and the heap.
    void Finish(const Entry &deletingDestructor)
    {
        Dump("end");
        // The game would not destroy a procedure that a window still has.
        for (WindowThing *const window : std::vector(WindowThing::hosts))
            if (!window->ownsWinProc) window->DropWinProc();
        names.erase(object);
        Call<void *>(deletingDestructor, 1u);
        ++blocks; // the object's own block, which the test allocated outside the counter
        object = nullptr;
        Log("destroyed: counts " + Counts() + "blocks " + N(int32_t(blocks)));
    }
    // Properties in the dialog's table (both dialogs' tests put them in through the same member).
    void AddProperties(cTSUIPropertyTable &table)
    {
        difftest::AllocationCounter counter;
        table.mProperties["a property with a long name"].FromChar("and a value longer than sixteen");
        table.mProperties["b"].FromChar("1");
        blocks += long(counter.Blocks());
    }
};

inline std::string Tag(const void *p)
{
    if (p == nullptr) return "null";
    const auto it = gScene->names.find(p);
    return it == gScene->names.end() ? "<unknown>" : it->second;
}

// ---- Stand-ins ------------------------------------------------------------------------------------------------------

inline cIGZCOM *StandGZCOM() { return gScene->com.As<cIGZCOM>(); }
inline bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *proc,
                                      cIGZScriptableControlSet **out, bool screenSized)
{
    difftest::NotCounted notCounted;
    Log("LoadUIScript(" + Hex(instance) + "," + Tag(argument) + "," + (proc == nullptr ? "null" : "proc") + "," +
        N(screenSized) + ")");
    if (gScene->scriptHasSet) gScene->controls.HandOut(U(out));
    return gScene->scriptLoads;
}
inline void StandServiceCallWithHeld(const void *window, uint32_t result)
{
    difftest::NotCounted notCounted;
    Log("EndModal(" + Tag(window) + "," + Hex(result) + ")");
}
inline void __cdecl StandEnableOnlyInRange(void *window, uint32_t first, uint32_t count, uint32_t selected)
{
    difftest::NotCounted notCounted;
    Log("EnableOnlyInRange(" + Tag(window) + "," + Hex(first) + "," + Hex(count) + "," + Hex(selected) + ")");
}

inline void *__cdecl GameNew(size_t size) { return ::operator new(size); }
inline void __cdecl GameDelete(void *block, size_t) { ::operator delete(block); }
inline int __cdecl GameAtexit(void(__cdecl *)()) { return 0; }

// The functions of other classes that every such dialog calls; ours and tested elsewhere.
struct Stands {
    svcfx::AllocatorScope allocator;
    shape::CodePatch newPatch{0x824632u, Code(&GameNew)}, deletePatch{0x824624u, Code(&GameDelete)},
        atexitPatch{0x824cbeu, Code(&GameAtexit)};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadUIScript};
    shape::StandIn endModal{0xb41750, &ServiceCallWithHeld, &StandServiceCallWithHeld};
    shape::StandIn onlyInRange{0x9350d2, &GZWinEnableOnlyInRange, &StandEnableOnlyInRange};
};

// ---- Running both sides ---------------------------------------------------------------------------------------------

inline void SameLogs(difftest::Context &ctx, const std::string &what, const std::vector<std::string> &original,
                     const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < original.size() || i < ours.size(); ++i) {
        const char *a = i < original.size() ? original[i].c_str() : "(nothing)";
        const char *b = i < ours.size() ? ours[i].c_str() : "(nothing)";
        if (std::strcmp(a, b) != 0) {
            ctx.Fail("%s: line %zu\n  original: %s\n  ours:     %s\n  after:    %s", what.c_str(), i, a, b,
                     i > 0 ? original[i - 1].c_str() : "(start)");
            return;
        }
    }
}

// `S` is the test's scene; its kDeletingDestructor entry ends every case.
template <class S, class Body> void Both(difftest::Context &ctx, const std::string &what, Body body)
{
    for (const bool direct : {false, true}) {
        std::vector<std::string> logs[2];
        for (const int side : {0, 1}) {
            gLog.clear();
            S scene(ctx, side, direct);
            body(scene);
            scene.Finish(S::DeletingEntry());
            logs[side] = gLog;
        }
        gLog.clear();
        SameLogs(ctx, what + (direct ? " (direct)" : " (slot)"), logs[0], logs[1]);
        // The blocks are compared by the logs; ours must also be none.
        if (logs[1].empty() || logs[1].back().find("blocks 0") == std::string::npos)
            ctx.Fail("%s: ours leaks: %s", what.c_str(), logs[1].empty() ? "" : logs[1].back().c_str());
    }
}

// A filled object destroyed by the destructor (`how` 0) or the deleting one with flags 0 (1) or 1 (2), of the side that
// built it or of the other: the releases in order.
template <class S, class Fill>
void DestroyedEitherWay(difftest::Context &ctx, uint32_t destructor, const uint8_t &ourDestructor, const Entry &deleting,
                        Fill fill)
{
    for (const int how : {0, 1, 2}) {
        std::vector<std::string> logs[4];
        for (int combination = 0; combination < 4; ++combination) {
            gLog.clear();
            S s(ctx, combination & 1, true);
            fill(s);
            const bool byOriginal = (combination & 2) == 0;
            void *object = s.object;
            gLogRefs = true;
            if (how == 0) {
                const auto destroy =
                    byOriginal ? ctx.Original<void(__thiscall *)(void *)>(destructor)
                               : reinterpret_cast<void(__thiscall *)(void *)>(const_cast<uint8_t *>(&ourDestructor));
                destroy(object);
                ::operator delete(object);
            } else {
                const uint32_t flags = how == 1 ? 0u : 1u;
                using Fn = void *(__thiscall *)(void *, uint32_t);
                const Fn destroy = byOriginal ? ctx.Original<Fn>(deleting.rva)
                                              : reinterpret_cast<Fn>(const_cast<void *>(deleting.ours));
                Log(destroy(object, flags) == object ? "returns this" : "returns something else");
                if (flags == 0) ::operator delete(object);
            }
            gLogRefs = false;
            Log("counts " + s.Counts());
            logs[combination] = gLog;
        }
        gLog.clear();
        for (int combination = 1; combination < 4; ++combination)
            SameLogs(ctx, "destroyed " + N(how) + "/" + N(combination), logs[0], logs[combination]);
    }
}

// Runs GetName twice with the function's static and its guard put back afterwards (never destroyed: its text is the empty
// one inside it).
template <class S>
void SameName(difftest::Context &ctx, const Entry &getName, uint32_t objectRva, uint32_t guardRva)
{
    uint8_t *object = ctx.image.At<uint8_t>(objectRva);
    uint8_t *guard = ctx.image.At<uint8_t>(guardRva);
    uint8_t savedObject[0x20], savedGuard[4];
    std::memcpy(savedObject, object, sizeof savedObject);
    std::memcpy(savedGuard, guard, sizeof savedGuard);
    Both<S>(ctx, "name", [&](S &s) {
        cRZString *first = s.template Call<cRZString *>(getName);
        cRZString *second = s.template Call<cRZString *>(getName);
        Log("same " + N(first == second) + " text '" + first->ToChar() + "'");
    });
    std::memcpy(object, savedObject, sizeof savedObject);
    std::memcpy(guard, savedGuard, sizeof savedGuard);
}

inline WindowMessage Message(uint32_t id, uint32_t param1 = 0, uint32_t param2 = 0, uint32_t param3 = 0)
{
    WindowMessage message{};
    message.id = id;
    message.param1 = param1;
    message.param2 = param2;
    message.param3 = param3;
    return message;
}

} // namespace simdlg
