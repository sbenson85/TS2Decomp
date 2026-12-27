// Differential tests for the Lua class "Window" of the UI's scripts (src/ui/cTSLuaWindow.h) and for nTSLua::PushNewObject. How
// the two sides run: gz_lua5_fixture.h.
//
// Each side registers its own class with its own interpreter; from there everything is reached as in the game, from scripts:
// the constructor 0x73cb4e, the methods, and the table of cTSLuaWindow through the instance.
//
// Functions under test:
//   0x73db4a RegisterWindowClass, 0x73cb4e NewWindow, 0xb658b0 PushNewObject, cTSLuaWindow: 0x73d6f0 Init, 0x73df93 Shutdown,
//   0x73d1b6 GetFlag, 0x73df36 SetFlag, 0x73d6dc Hide, 0x73df7d Show, 0x73dd97 Remove, 0x73de56 SetCaption, 0x73cb10 the deleting
//   destructor (body 0x73ca62).
//
// Narrowings:
// - how often the interpreter's precision is set is not compared (as in ts_simulator_lua_registration.cpp: 0xb659c0);
// - 0x73d6f0: without a window manager the original reads through null (0x73d789); not run.
#include "free_recorder.h"
#include "ts_lua_fixture.h"
#include "ts_string_fake.h"
#include "ui_world_fx.h"

#include "gz/cIGZWin.h"
#include "rz/cRZString.h"
#include "ui/cTSLuaWindow.h"

#include <cstring>

namespace {

using namespace luasim;
using cc_test::cfx::Fake;
using nTSUICommand::cTSLuaWindow;

const vtpair::Entry kVtPairs[] = {{"nTSUICommand::cTSLuaWindow", cTSLuaWindow::kOriginalVTable, &cTSLuaWindow::OwnVTable}};
REGISTER_VT_PAIRS(kVtPairs);

using RegisterFn = void(__cdecl *)(lua_State *);
using PushNewObjectFn = int(__cdecl *)(nTSLua::cTSLuaObject *, const char *, lua_State *);

// A window that logs what is done to it. Its answers have dirt above al where the game's are a bool.
struct FakeWindow {
    Fake fake;
    std::string name;
    int count = 0;
    FakeWindow *parent = nullptr;
    FakeWindow *child = nullptr; // what a search by id 0x42 finds
    uint32_t flags = 0;

    explicit FakeWindow(const char *label) : fake(label), name(label)
    {
        fake.On(1, 0, [this](void *, const uint32_t *) { return uint32_t(++count); });
        fake.On(2, 0, [this](void *, const uint32_t *) { return uint32_t(--count); });
        fake.On(11, 0, [this](void *, const uint32_t *) { return Address(parent); });
        fake.On(21, 1, [this](void *, const uint32_t *a) {
            Log("%s: destroy, a child %d", name.c_str(), child && a[0] == Address(child));
            return 0xabcdef01u;
        });
        fake.On(39, 1, [this](void *, const uint32_t *a) {
            Log("%s: child %x", name.c_str(), a[0]);
            return a[0] == 0x42 ? Address(child) : 0u;
        });
        fake.On(82, 1, [this](void *, const uint32_t *a) {
            Log("%s: flag %x?", name.c_str(), a[0]);
            return 0xabcdef00u | uint32_t((flags & a[0]) != 0);
        });
        fake.On(83, 2, [this](void *, const uint32_t *a) {
            Log("%s: flag %x %s", name.c_str(), a[0], uint8_t(a[1]) ? "on" : "off");
            return 0u;
        });
        fake.On(84, 1, [this](void *, const uint32_t *a) {
            Log("%s: visible %u", name.c_str(), a[0]);
            return 0u;
        });
        fake.On(85, 0, [this](void *, const uint32_t *) {
            Log("%s: hide", name.c_str());
            return 0u;
        });
        fake.On(90, 1, [this](void *, const uint32_t *a) {
            Log("%s: caption '%s'", name.c_str(), reinterpret_cast<const cIGZString *>(a[0])->ToChar());
            return 1u;
        });
    }
    static uint32_t Address(FakeWindow *window) { return window ? uint32_t(reinterpret_cast<uintptr_t>(window->fake.get())) : 0; }
    cIGZWin *Get() { return static_cast<cIGZWin *>(fake.get()); }
};

struct Windows {
    FakeWindow main{"main"}, parent{"parent"}, current{"current"}, child{"child"};
    Fake framework{"framework"}, manager{"manager"};
    int managerCount = 0;
    cRZAutoRefCount<cIGZWin> cell; // the command manager's: the user data of its thread
    uiworld::Cells cells;

    explicit Windows(difftest::Context &ctx) : cells(ctx)
    {
        current.parent = &parent;
        current.child = &child;
        parent.child = &current;
        child.parent = &current;
        framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [this](void *, const uint32_t *a) {
            if (a[0] != uiworld::kWinMgrService || a[1] != uiworld::kWinMgrIid) return 0u;
            ++managerCount;
            void *const found = manager.get();
            std::memcpy(reinterpret_cast<void *>(a[2]), &found, sizeof found);
            return 1u;
        });
        manager.On(2, 0, [this](void *, const uint32_t *) { return uint32_t(--managerCount); });
        manager.On(uiworld::slot::kWinMgrGetMainWindow, 0, [this](void *, const uint32_t *) { return FakeWindow::Address(&main); });
        cells.Set(uiworld::kCellFramework, framework.get());
    }
    void LogCounts(const char *when) const
    {
        Log("%s: main %d, parent %d, current %d, child %d, manager %d", when, main.count, parent.count, current.count, child.count, managerCount);
    }
};

// Leaves the precision each call ran at out of the comparison (narrowed: the top of the file).
struct PrecisionNotCompared {
    ~PrecisionNotCompared()
    {
        const difftest::NotCounted quiet;
        std::erase_if(gLog, [](const std::string &line) { return line.rfind("precision ", 0) == 0; });
    }
};

// An interpreter with the class, whose current window is windows.current.
struct WindowScripts : Interpreter {
    explicit WindowScripts(Windows &itsWindows) : windows(itsWindows)
    {
        windows.cell = windows.current.Get();
        main->SetUserData(&windows.cell);
        OfSide<RegisterFn>(0x73db4a, &nTSUICommand::RegisterWindowClass)(L);
        Stack("registered");
    }
    ~WindowScripts()
    {
        lua5->Close();
        windows.cell = nullptr;
        windows.LogCounts("closed");
    }
    void Collect()
    {
        lua5->SetGCThreshold(0);
        lua5->SetGCThreshold(100000);
        windows.LogCounts("collected");
    }
    // The object of the instance in the global `name`.
    nTSLua::cTSLuaObject *Object(const char *name)
    {
        main->GetGlobal(name);
        auto *const object = *static_cast<nTSLua::cTSLuaObject **>(main->ToUserData(-1));
        main->Pop(1);
        return object;
    }
    Windows &windows;
};

DIFF_TEST(UI_LuaWindow_New, 0x73d6f0) // and 0x73db4a, 0x73cb4e, 0x73df93, 0x73cb10
{
    World world(ctx);
    Windows windows(ctx);
    Compare(world, "new windows", [&](World &) {
        const PrecisionNotCompared narrowed;
        WindowScripts lua(windows);
        for (const char *arguments : {"", "'mainWindow'", "'currentWindow'", "'parentWindow'", "'MainWindow'", "'ParentWindow'", "'mainWindow '", "'main'", "''", "0x42",
                                      "66", "'66'", "nil", "true", "{}", "'parentWindow', 'mainWindow'", "nil, 'mainWindow'"}) {
            const std::string script = std::string("window = Window.new(") + arguments + ") log(type(window)) window:hide()";
            lua.Run(script.c_str());
            windows.LogCounts(arguments);
            lua.Run("window = nil");
            lua.Collect();
        }
        windows.current.parent = nullptr;
        lua.Run("window = Window.new('parentWindow') window:hide()"); // no parent: the current one
        windows.current.parent = &windows.parent;
        lua.Run("other = Window.new('mainWindow') log(other == window, getmetatable(window) == Window, tostring(window) == '')");
        lua.Run("log(type(Window.getFlag), type(Window.setFlag), type(Window.hide), type(Window.show), type(Window.remove), type(Window.setCaption))");
        LogWords(lua.Object("other"), 8, {cTSLuaWindow::kOriginalVTable});
        LogCountsOf(lua.Object("other"));
    });
    // Lua calls a number a string, so 0x73d7f8 never runs in the game; here the thread says otherwise.
    Compare(world, "a window by its id", [&](World &) {
        const PrecisionNotCompared narrowed;
        WindowScripts lua(windows);
        void **table;
        std::memcpy(&table, lua.main, sizeof table);
        static void *numbersAreNoStrings[100];
        std::memcpy(numbersAreNoStrings, table, sizeof numbersAreNoStrings);
        bool(__fastcall *const isString)(cIGZLua5Thread *, void *, int32_t) =
            [](cIGZLua5Thread *thread, void *, int32_t index) { return thread->Type(index) == LUA_TSTRING; };
        numbersAreNoStrings[27] = shape::CodeOf(isString);
        void **const changed = numbersAreNoStrings;
        std::memcpy(static_cast<void *>(lua.main), &changed, sizeof changed);
        for (const char *arguments : {"66", "67", "nil", "'mainWindow'", "{}"}) {
            const std::string script = std::string("window = Window.new(") + arguments + ") window:hide()";
            lua.Run(script.c_str());
        }
        std::memcpy(static_cast<void *>(lua.main), &table, sizeof table);
    });
}

DIFF_TEST(UI_LuaWindow_Methods, 0x73de56) // and 0x73d1b6, 0x73df36, 0x73d6dc, 0x73df7d, 0x73dd97
{
    World world(ctx);
    tsfake::ManagerFixture texts(ctx);
    Windows windows(ctx);
    Compare(world, "methods", [&](World &) {
        const PrecisionNotCompared narrowed;
        texts.Reset(tsfake::Mode::Present);
        tsfake::gRecording = false; // the log below has them
        tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
            Log("resource %x %x %x %x, flags %d", ask.type, ask.group, ask.instance, ask.keyWord3, ask.loadFlags);
            text = "a text from a resource, too long for the string's own buffer";
            return ask.group != 0x99;
        };
        WindowScripts lua(windows);
        lua.Run("window = Window.new()");
        for (const uint32_t flags : {0u, 4u, 0xfffffffbu}) {
            windows.current.flags = flags;
            lua.Run("log(window:getFlag(4)) log(window:getFlag(0)) log(window:getFlag(2147483647))");
        }
        lua.Run("log(window:setFlag(4, true)) window:setFlag(8, false) window:setFlag(16) window:setFlag(32, 0) window:setFlag(1, nil)");
        lua.Run("log(window:hide()) log(window:show())");
        lua.Run("log(window:remove())");
        for (const char *text : {"plain", "", "a caption that is too long for the string's own buffer", "0x1,0x2,0x30004", "0x1,0x99,0x30004", "1,2,3",
                                 "0xffffffff,0xfffffffe,0xfffffffd", "0x0,0x2,0x3", "0x1,0x0,0x3", "0x1,0x2,0x0", "0x1,0x2", "0x1, 0x2, 0x3", "0x5,0x6,0x7 and more"}) {
            const std::string script = std::string("log(window:setCaption(\"") + text + "\"))";
            lua.Run(script.c_str());
        }
        lua.Run("window:setCaption(12)");
        windows.current.parent = nullptr;
        lua.Run("log(window:remove())");
        windows.current.parent = &windows.parent;
        // Shut down, the instance has no window, and its methods do nothing.
        Log("shut down %d", lua.Object("window")->Shutdown(lua.L));
        windows.LogCounts("shut down");
        lua.Run("log(window:getFlag(4), window:setFlag(4, true), window:hide(), window:show(), window:remove(), window:setCaption('text'))");
        lua.Run("log(window:setFlag(4, true)) log(window:hide()) log(window:show()) log(window:remove()) log(window:setCaption('text'))");
        tsfake::gAnswerer = nullptr;
    });
}

DIFF_TEST(UI_LuaWindow_Destroyed, 0x73cb10) // and 0x73ca62
{
    World world(ctx);
    Windows windows(ctx);
    Compare(world, "destroyed", [&](World &) {
        const PrecisionNotCompared narrowed;
        shape::DeleteRecorder deletes;
        for (const uint32_t flags : {0u, 1u, 2u, 3u}) {
            WindowScripts lua(windows);
            lua.Run("window = Window.new('mainWindow')");
            nTSLua::cTSLuaObject *const object = lua.Object("window");
            object->AddRef(); // what Lua gives up is not the last one
            lua.Run("window = nil");
            lua.Collect();
            object->Init(lua.L); // the collection took its window
            windows.LogCounts("held");
            DeleteThrough(object, 3, flags, deletes, object, sizeof(cTSLuaWindow));
            windows.LogCounts("destroyed");
        }
    });
}

// An object that is no window.
struct Thing : nTSLua::cTSLuaObject {
    int *alive;
    explicit Thing(int *itsAlive) : alive(itsAlive) { ++*alive; }
    ~Thing() override { --*alive; }
    bool Init(lua_State *state) override
    {
        const difftest::NotCounted quiet;
        Log("Init %s, count %u", StackOf(state).c_str(), mRefCount);
        return false; // nobody asks
    }
    bool Shutdown(lua_State *) override
    {
        Log("Shutdown, count %u", mRefCount);
        return true;
    }
};
int gAlive = 0;
int __cdecl NewThing(lua_State *state)
{
    const int results = OfSide<PushNewObjectFn>(0xb658b0, &nTSLua::PushNewObject)(new Thing(&gAlive), "Things", state);
    const difftest::NotCounted quiet;
    Log("%d results, %s", results, StackOf(state).c_str());
    return results;
}

DIFF_TEST(TSLua_PushNewObject, 0xb658b0)
{
    World world(ctx);
    Compare(world, "a new object", [&](World &) {
        const PrecisionNotCompared narrowed;
        gAlive = 0;
        {
            Interpreter lua;
            static const nTSLua::ClassMember kMembers[] = {{"seven", 7u}};
            nTSLua::RegisterLuaClass(lua.L, &NewThing, "Things", kMembers);
            lua.Run("thing = Things.new() log(thing.seven)");
            lua.Run("other = Things.new(1, 'two', nil, {}) log(other.seven, other == thing, getmetatable(other) == Things)");
            LogCountsOf(*static_cast<nTSLua::cTSLuaObject **>((lua.main->GetGlobal("other"), lua.main->ToUserData(-1))));
            lua.main->SetTop(0);
            Log("alive %d", gAlive);
            lua.Run("thing = nil");
            lua.lua5->SetGCThreshold(0);
            Log("alive %d", gAlive);
            lua.lua5->Close();
        }
        Log("alive %d", gAlive);
    });
}

} // namespace
