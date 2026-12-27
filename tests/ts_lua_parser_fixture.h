#pragma once
// The world around cTSSimulatorLuaScriptParser (tests/ts_simulator_lua_script_parser*.cpp): what its services answer, the
// object and tree a script runs for, messages, and the parser of the running side. How the two sides run: gz_lua5_fixture.h.
#include "ts_lua_fixture.h"
#include "ts_lua_scripts.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "gz/GZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/DirectoryScan.h"
#include "rz/MessageIdSet.h"
#include "rz/PathFileOps.h"
#include "rz/RZTextConvert.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFile.h"
#include "simantics/SimAnticsParams.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSSimulatorLuaScriptParser.h"
#include "ts/cTSString.h"

#include <compare>
#include <cstdio>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace luaparser {

using namespace luasim;
using Parser = nTSSimulatorLua::cITSSimulatorScriptParser;
using nTSSimulatorLua::ScriptContext;

constexpr uint32_t kGlobalGroup = 0x7fd46cd0;
constexpr uint32_t kSemiGlobalGroup = 0x7f000001;
constexpr uint32_t kPrivateGroup = 0x7f000002;

constexpr uint32_t kTypeNames = 0x2026960b;
constexpr uint32_t kTypeTexts = 0x4d45f8e6;

template <class T> T *At(void *object, unsigned offset) { return reinterpret_cast<T *>(static_cast<char *>(object) + offset); }

// ---- what a script runs for: an object, the frame of its running tree, the tree's owner and its simulation ----

struct Scene {
    struct Part : FakeObject {
        Part() : FakeObject(nullptr) {}
        Scene *scene = nullptr;
    };
    inline Scene();

    Part object, frame, owner, treeSim;
    int32_t resumeState = 0;
    uint8_t argCount = 4, localCount = 9;
    uint32_t privateGroup = kPrivateGroup;
    int16_t temps[8] = {10, 11, 12, -13, 14, 15, 16, 17};

    void LogState() const
    {
        Log("object %d, frame %d, tree %d; resume state %d; temps %d %d %d %d %d %d %d %d", object.count, frame.count, treeSim.count, resumeState,
            temps[0], temps[1], temps[2], temps[3], temps[4], temps[5], temps[6], temps[7]);
    }
};

inline bool __fastcall ObjectQueryInterface(Scene::Part *self, void *, uint32_t iid, void **out)
{
    Log("object.QueryInterface(%x)", iid);
    ++self->scene->treeSim.count;
    *out = &self->scene->treeSim;
    return true;
}
inline int16_t __fastcall ObjectGetTemp(Scene::Part *self, void *, uint32_t index)
{
    Log("object.GetArgument(%u)", index);
    return self->scene->temps[index];
}
inline void __fastcall ObjectSetTemp(Scene::Part *self, void *, uint32_t index, uint32_t value)
{
    Log("object.SetArgument(%u, %d)", index, int16_t(value));
    self->scene->temps[index] = int16_t(value);
}
inline uint16_t __fastcall ReadOperand(Scene::Part *, void *, uint32_t kind, uint32_t id, void *a, void *b, void *c, uint32_t d, uint32_t e)
{
    Log("tree.ReadOperand(%u, %u, %d %d %d %u %u)", kind & 0xff, id & 0xffff, !a, !b, !c, d & 0xff, e & 0xff);
    return uint16_t((kind & 0xff) * 1000 + id);
}
inline int32_t __fastcall GetResumeState(Scene::Part *self, void *) { return self->scene->resumeState; }
inline void __fastcall SetResumeState(Scene::Part *self, void *, int32_t state) { self->scene->resumeState = state; }
inline void *__fastcall GetOwner(Scene::Part *self, void *) { return &self->scene->owner; }
inline uint8_t __fastcall GetArgCount(Scene::Part *self, void *) { return self->scene->argCount; }
inline uint8_t __fastcall GetLocalCount(Scene::Part *self, void *) { return self->scene->localCount; }
inline uint32_t __fastcall GetSemiGlobalGroup(Scene::Part *, void *) { return kSemiGlobalGroup; }
inline uint32_t __fastcall GetPrivateGroup(Scene::Part *self, void *) { return self->scene->privateGroup; }

Scene::Scene()
{
    static const SlotTable<400> objectSlots{{0, shape::CodeOf(&ObjectQueryInterface)}, {1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)},
                                            {19, shape::CodeOf(&ObjectGetTemp)}, {20, shape::CodeOf(&ObjectSetTemp)}};
    static const SlotTable<60> frameSlots{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {18, shape::CodeOf(&GetResumeState)},
                                          {19, shape::CodeOf(&SetResumeState)}, {20, shape::CodeOf(&GetOwner)}, {26, shape::CodeOf(&GetArgCount)},
                                          {27, shape::CodeOf(&GetLocalCount)}};
    static const SlotTable<60> ownerSlots{{10, shape::CodeOf(&GetSemiGlobalGroup)}, {11, shape::CodeOf(&GetPrivateGroup)}};
    static const SlotTable<30> treeSlots{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {7, shape::CodeOf(&ReadOperand)}};
    object.table = objectSlots.slots;
    frame.table = frameSlots.slots;
    owner.table = ownerSlots.slots;
    treeSim.table = treeSlots.slots;
    for (Part *part : {&object, &frame, &owner, &treeSim}) part->scene = this;
}

// ---- a message, which is its own cIGZMessage2Standard ----

struct Message : FakeObject {
    explicit Message(uint32_t type) : FakeObject(Table()), type(type) {}
    ~Message()
    {
        if (string) string->Release();
    }
    Message(const Message &) = delete;
    Message &operator=(const Message &) = delete;
    inline static void *const *Table();

    // The text, which this holds.
    void Set(const cIGZString *text)
    {
        cIGZString *const added = const_cast<cIGZString *>(text);
        added->AddRef();
        if (string) string->Release();
        string = added;
    }

    uint32_t type;
    bool standard = true;
    cIGZString *string = nullptr;
    cIGZUnknown *unknown = nullptr;
    bool saysUnknown = true;
};
inline bool __fastcall MessageQueryInterface(Message *self, void *, uint32_t iid, void **out)
{
    Log("message.QueryInterface(%x)", iid);
    if (!self->standard) return false;
    ++self->count;
    *out = self;
    return true;
}
inline uint32_t __fastcall MessageGetType(Message *self, void *) { return self->type; }
inline void __fastcall MessageSetData1(Message *, void *, uint32_t value) { Log("message.SetData1(%u)", value); }
inline bool __fastcall MessageGetString(Message *self, void *, uint32_t iid, void **out)
{
    Log("message.GetString(%x)", iid);
    return self->string && self->string->QueryInterface(iid, out);
}
inline void __fastcall MessageSetString(Message *self, void *, const cIGZString *text)
{
    Log("message.SetString(%s)", text->ToChar());
    self->Set(text);
}
inline bool __fastcall MessageHasUnknown(Message *self, void *) { return self->unknown && self->saysUnknown; }
inline cIGZUnknown *__fastcall MessageGetUnknown(Message *self, void *) { return self->unknown; }
void *const *Message::Table()
{
    static const SlotTable<37> slots{{0, shape::CodeOf(&MessageQueryInterface)}, {1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)},
                                     {4, shape::CodeOf(&MessageGetType)}, {11, shape::CodeOf(&MessageSetData1)}, {29, shape::CodeOf(&MessageGetString)},
                                     {30, shape::CodeOf(&MessageSetString)}, {31, shape::CodeOf(&MessageHasUnknown)}, {32, shape::CodeOf(&MessageGetUnknown)}};
    return slots.slots;
}

// ---- the services ----

struct TextKey {
    uint32_t type, group;
    uint16_t table, entry;
    auto operator<=>(const TextKey &) const = default;
};

struct Services {
    bool lua = true; // the COM director makes interpreters
    bool userKnown = true;
    int32_t ticks = 77;
    std::map<TextKey, std::string> texts;
    std::vector<std::string> directories;                     // the option's
    std::map<std::string, std::vector<std::string>> listings; // by directory and pattern
    std::map<std::string, std::string> files;                 // by the game's path, the file on disk
    std::unique_ptr<cRZString> report;                        // the simulator system's text
    void *messageFace = nullptr;                              // of the parser under test

    // A script of table 1; without a text it is the name of a function.
    void AddScript(uint32_t group, uint16_t entry, const char *name, const char *text)
    {
        texts[{kTypeNames, group, 1, entry}] = name;
        if (text) texts[{kTypeTexts, group, 1, entry}] = text;
    }
};
inline Services *gServices = nullptr;

struct ParserCom : Com {
    uint32_t GetClassObject(uint32_t classId, uint32_t iid, void **out) override
    {
        if (classId != 0x4b2811aa) return Com::GetClassObject(classId, iid, out);
        Log("com.GetClassObject(%x, %x)", classId, iid);
        return gServices->lua && OfSide<Factory>(0xc76d30, &cGZLua5::Create)(iid, out);
    }
};

inline int32_t __fastcall SimulatorTicks(FakeObject *, void *) { return gServices->ticks; }
inline void *__fastcall GlobalsSimulator(FakeObject *, void *)
{
    static const SlotTable<60> slots{{18, shape::CodeOf(&SimulatorTicks)}};
    static FakeObject simulator(slots.slots);
    return &simulator;
}
inline cITSGlobals *__cdecl StandGlobals()
{
    static const SlotTable<80> slots{{3, shape::CodeOf(&GlobalsSimulator)}};
    static FakeObject globals(slots.slots);
    return globals.As<cITSGlobals>();
}
inline cRZString *__fastcall SystemGetReport(FakeObject *, void *) { return gServices->report.get(); }
inline void *__fastcall SystemSetReport(FakeObject *, void *, const cIGZString *text)
{
    const difftest::NotCounted quiet;
    Log("report: %s", text->ToChar());
    gServices->report = std::make_unique<cRZString>(text->ToChar());
    return nullptr;
}
inline void *__cdecl StandSimSystem()
{
    static const SlotTable<80> slots{{27, shape::CodeOf(&SystemGetReport)}, {29, shape::CodeOf(&SystemSetReport)}};
    static FakeObject system(slots.slots);
    return &system;
}

inline void LogMessageIds(const char *what, const MessageIdSet *ids, void *target, void *server)
{
    const difftest::NotCounted quiet;
    std::string text;
    for (const uint32_t id : *ids) text += " " + std::to_string(id);
    Log("%s%s, by its message face %d, no server %d", what, text.c_str(), target == gServices->messageFace, !server);
}
inline void __fastcall StandAdd(MessageIdSet *self, void *, void *target, void *server) { LogMessageIds("listened to", self, target, server); }
inline void __fastcall StandRemove(MessageIdSet *self, void *, void *target, void *server) { LogMessageIds("ignored", self, target, server); }

inline cTSString *__fastcall StandLoadText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t flags, uint32_t type)
{
    self->ConstructEmpty();
    const TextKey key{type, group, uint16_t(table), uint16_t(entry)};
    const auto text = gServices->texts.find(key);
    Log("text %x %x %x %x, flags %u: %s", type, group, key.table, key.entry, flags & 0xff, text == gServices->texts.end() ? "none" : "known");
    if (text != gServices->texts.end()) self->mString.FromChar(text->second.c_str());
    return self;
}

inline bool __cdecl StandOptions(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Log("options %x, %u %u %d", id, a, b, mask);
    for (const std::string &directory : gServices->directories) static_cast<GZStringList *>(list)->emplace_back(directory.c_str());
    return true;
}
inline bool __fastcall StandList(DirectoryScan *self, void *, const cRZString *directory, dscan::PathList *out, bool includeTop)
{
    const std::string key = std::string(directory->ToChar()) + "/" + self->mPattern.ToChar();
    Log("files of '%s' in '%s', %d", key.c_str(), self->mDirectory.ToChar(), includeTop);
    const auto listing = gServices->listings.find(key);
    if (listing == gServices->listings.end()) return true;
    for (const std::string &path : listing->second) out->emplace_back(cRZString(path.c_str()));
    return true;
}
inline bool __cdecl StandPathExists(const cIGZString &path)
{
    const difftest::NotCounted quiet;
    const bool exists = gServices->files.count(path.ToChar()) != 0;
    Log("exists '%s': %d", path.ToChar(), exists);
    return exists;
}
inline uint32_t __cdecl StandFileTime(const cIGZString *path, int32_t which)
{
    Log("time %d of '%s'", which, path->ToChar());
    return 1234;
}
inline bool __cdecl StandSystemPath(const cIGZString &path, cIGZString &out, int32_t encoding)
{
    Log("system path of '%s', %d", path.ToChar(), encoding);
    out.FromChar(gServices->files.at(path.ToChar()).c_str());
    return true;
}
inline uint32_t __cdecl StandModulePath(cIGZString *path)
{
    path->FromChar("game.exe");
    return 1;
}
inline bool __fastcall StandLoginName(const appbase::cRZVersion *, void *, cRZString *out, const cRZString *fallback)
{
    Log("login name, fallback %d", fallback != nullptr);
    if (gServices->userKnown) out->FromChar("somebody");
    return gServices->userKnown;
}

// Everything of a test: the Lua world, the package, the services, the files.
struct Stage {
    explicit Stage(difftest::Context &ctx) : world(ctx), resources(ctx)
    {
        gServices = &services;
        gCom = &com;
    }
    ~Stage()
    {
        gServices = nullptr;
        for (const auto &[path, file] : services.files) std::remove(file.c_str());
    }
    Stage(const Stage &) = delete;
    Stage &operator=(const Stage &) = delete;

    void AddFile(const char *path, const char *text)
    {
        const std::wstring &folder = difftest::SandboxDir();
        const std::string file = std::string(folder.begin(), folder.end()) + "/script" + std::to_string(services.files.size()) + ".lua";
        std::FILE *const out = std::fopen(file.c_str(), "wb");
        std::fputs(text, out);
        std::fclose(out);
        if (services.files.empty()) {
            // The image's C library keeps a block for its first open file: not in a side's run.
            const difftest::NotCounted quiet;
            Interpreter other;
            other.main->LoadFile(file.c_str());
        }
        services.files[path] = file;
    }
    // Runs a scenario on both sides (Compare). How often the precision is set is not compared (narrowed: the tests' headers);
    // what it is at the end is.
    template <class Scenario> void Run(const char *label, Scenario &&scenario)
    {
        Compare(world, label, [&](World &) {
            {
                const difftest::NotCounted quiet;
                services.report = std::make_unique<cRZString>("no report");
                resources.Begin();
            }
            scenario();
            const difftest::NotCounted quiet;
            std::erase_if(gLog, [](const std::string &line) { return line.rfind("precision ", 0) == 0; });
            Log("%zu blocks of the allocator service left", castest::LoggedAllocator::live.size());
            services.report.reset();
        });
    }

    World world;
    ParserCom com;
    ScriptResources resources;
    Services services;
    shape::StandIn globals{0x20ddfbu, &TSGlobals, &StandGlobals};
    shape::StandIn simSystem{0x20df6fu, &GetCachedSingletonC, &StandSimSystem};
    shape::StandIn add{0x1c0458u, &MessageIdSet::AddNotifications, &StandAdd};
    shape::StandIn remove{0x1c081eu, &MessageIdSet::RemoveNotifications, &StandRemove};
    shape::StandIn loadText{0x1d0df0u,
                            static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint8_t, uint32_t)>(&cTSString::Construct),
                            &StandLoadText};
    shape::StandIn options{0x1d0c60u, &appinit::GetAppOptionList, &StandOptions};
    shape::StandIn list{0x1c5bcbu, &DirectoryScan::ListFilesBelow, &StandList};
    shape::StandIn pathExists{0x1c1242u, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn fileTime{0x1c2068u, &PathFileTime, &StandFileTime};
    shape::StandIn systemPath{0x1b025du, &RZText::ConvertStringToString, &StandSystemPath};
    shape::StandIn modulePath{0x1b139fu, &GetModulePath, &StandModulePath};
    shape::StandIn loginName{0x1c9c93u, &appbase::cRZVersion::GetLoginName, &StandLoginName};
};

// ---- the parser of the running side ----

inline Parser *NewParser()
{
    using CreateFn = cTSSimulatorLuaScriptParser *(__cdecl *)();
    return OfSide<CreateFn>(0x4eddf0, &cTSSimulatorLuaScriptParser::Create)();
}

// context(): logs the context a script runs in, as its functions find it.
inline int __cdecl LogContext(lua_State *state)
{
    const difftest::NotCounted quiet;
    const auto &context = *static_cast<ScriptContext *>(nGZLua5::ThreadOf(state)->GetUserData());
    Log("context: temps %x, %zu errors, error %d, script %s, object %d, frame %d, param %d", context.cachedTemps, context.errors.size(),
        context.errorCode, context.scriptName ? context.scriptName : "none", context.object.Get() != nullptr, context.frame.Get() != nullptr,
        context.param != nullptr);
    // Narrowed (the tests' headers): the counts of the context that is nobody's.
    if (context.frame) Log("  %u locals, %u arguments", context.localCount, context.argumentCount);
    for (const cRZString &error : context.errors) Log("  %s", error.ToChar());
    return 0;
}
// failWith(code): the script function fails with a code of its own.
inline int __cdecl FailWith(lua_State *state)
{
    cIGZLua5Thread *const thread = nGZLua5::ThreadOf(state);
    static_cast<ScriptContext *>(thread->GetUserData())->errorCode = uint16_t(lua_tonumber(state, 1));
    thread->Error("failed on purpose");
    return 0;
}

// throwOut(): leaves the script by a C++ exception, as a script that runs a failing tree script does.
inline int __cdecl ThrowOut(lua_State *) { throw int16_t(5); }

struct ParserUnderTest {
    explicit ParserUnderTest(bool init = true)
    {
        parser = NewParser();
        gServices->messageFace = At<void>(parser, 4);
        parser->AddRef();
        if (init) Init();
    }
    ~ParserUnderTest()
    {
        Log("Shutdown %d", parser->Shutdown());
        Log("Release %u", parser->Release());
    }
    ParserUnderTest(const ParserUnderTest &) = delete;
    ParserUnderTest &operator=(const ParserUnderTest &) = delete;

    void Init()
    {
        Log("Init %d", parser->Init());
        void *found = nullptr;
        if (!parser->GetLua(cIGZLua5::kIid, &found)) return;
        lua = static_cast<cIGZLua5 *>(found);
        lua->Release(); // the parser holds it
        thread = lua->GetMainThread();
        thread->Register(&LogArguments, "log");
        thread->Register(&LogContext, "context");
        thread->Register(&FailWith, "failWith");
        thread->Register(&ThrowOut, "throwOut");
    }
    void Do(const char *script)
    {
        const int32_t error = thread->DoString(script);
        Log("DoString %d %s", error, StackOf(thread->GetLuaState()).c_str());
        thread->SetTop(0);
    }
    void Send(Message &message)
    {
        const bool done = At<cIGZMessageTarget2>(parser, 4)->DoMessage(&message);
        Log("message %x: %d, count %d", message.type, done, message.count);
    }
    void Stack() { Log("stack %s, threshold %d", StackOf(thread->GetLuaState()).c_str(), lua->GetGCThreshold()); }

    Parser *parser;
    cIGZLua5 *lua = nullptr;
    cIGZLua5Thread *thread = nullptr;
};

} // namespace luaparser
