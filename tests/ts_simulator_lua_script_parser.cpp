// Differential tests for cTSSimulatorLuaScriptParser (src/ts/cTSSimulatorLuaScriptParser.cpp) and the key filter it lists
// packages with (src/gz/cGZPersistResourceKeyFilterByTypes.cpp). How the two sides run: gz_lua5_fixture.h. Each side's parser
// comes from its own factory and is then used through its own vtables; its interpreter is that side's too.
//
// Stood in for on both sides (ts_lua_parser_fixture.h): the services and objects around the parser, the message ids' two
// walks, the loading of string tables, the listing and testing of files (the scripts themselves are real files), the user's
// name. The simulator's script functions (SetScriptReturnValue and the like) are the original's on both sides: what they do to
// our contexts shows that these have the original's layout.
//
// Narrowings: what is not compared, or not run (each is also in the rows' notes, db/status/cTSSimulatorLuaScriptParser.jsonl):
// - 0x4ee120 (Init), 0x4ed3e0 (DoMessage) and 0x4ee3c0 (ReloadScripts): how often the interpreter's precision is set is not
//   compared: RegisterLuaClass and RegisterLibrary ask for the top of the stack where nothing reads it (0xb659d6, 0xb65c83);
// - 0x4ee120 (Init): the numbers of locals and arguments of the first context, which is for no frame, are not compared: the
//   original leaves them unset where it fills in the others (0x4ee1db);
// - 0x4ed790 (RunTreeScript) and 0x4eedc0 (PopContext) are not run before Init: the original uses the interpreter without a
//   test (0x4eede3);
// - 0x4eee60 (LoadScriptsFromSegment): the interpreter's precision after a script that left by a C++ exception is not compared:
//   the call the original catches it from (0x4eefdb) leaves it as the script had it, ours puts it back. No script fails after
//   that one: the interpreter keeps the frame it left (on both sides), and a report's trace gives the frame a line number
//   that differs from run to run;
// - 0x4eee60 (LoadScriptsFromSegment): its answer is not compared: its one caller drops it after the call (0x4ee66d);
// - 0x4ed210 (ThrowOnError) is not run without a context: the original reads its script's name without a test (0x4ed33e).
//
// Functions under test:
//   cTSSimulatorLuaScriptParser: 0x4eddf0 Create, 0x4ec750 constructor, 0x4ed120 deleting destructor, 0x4ef120 QueryInterface,
//   0x4ee120 Init, 0x4ef3d0 Shutdown, 0x4ed790 RunTreeScript, 0x4ef3c0 SetCacheEnabled, 0x4ee060 IsCacheEnabled, 0x4ed390
//   ClearCache, 0x4eeb90 LoadScriptFile, 0x4ee3c0 ReloadScripts, 0x4edf00 GetLua, 0x4edeb0 ListGlobalScriptFiles, 0x4ee010
//   ListObjectScriptFiles, 0x4edf20 GetScriptPath, 0x4ed3e0 DoMessage, 0x4ef180 RecordError, 0x4ef2e0 RunScript, 0x4ed210
//   ThrowOnError, 0x4ef0c0 PushContext, 0x4eedc0 PopContext, 0x4eee60 LoadScriptsFromSegment, 0x4ede60 ResetGCThreshold;
//   cGZPersistResourceKeyFilterByTypes: 0x4ee070 AddType, 0x4d40a0 IsKeyIncluded, 0x4cfbc0 deleting destructor.
// Run inside these, on the original's side by its own code and on ours by what stands for them:
//   0x4ed200 (slot 11, a jump to 0x4eeb90): LoadScriptFile; the adjustors 0x4ed115 (DeletingDestructor), 0x4ef168 and 0x4ef170
//   (Create);
//   0x4ecab0 ScriptContext's copy constructor and the vector's 0x4eb810 and 0x4eb780: Contexts;
//   0x4ec600 and 0x4ed0c0 (ResourceScript) and its map's 0x4ec050 and 0x4efb70: RunTreeScript;
//   0x4ec6f0 (ScriptFile) and its map's 0x4ec270 and 0x4efbe0: LoadScriptFile, ReloadScripts;
//   0x4ebe30, the map of the answers: Cache; 0x4ebc40 and 0x4efac0, the unidentified members: InitShutdown, DeletingDestructor.
#include "ts_lua_parser_fixture.h"

#include "game/original.h"
#include "gz/cGZPersistResourceKeyFilterByTypes.h"
#include "rz/nGZLog.h"

#include <deque>
#include <unordered_map>

namespace {

using namespace luaparser;

const vtpair::Entry kPairs[] = {
    {"cTSSimulatorLuaScriptParser+0", cTSSimulatorLuaScriptParser::kOriginalVTable, &cTSSimulatorLuaScriptParser::OwnVTable},
    {"cTSSimulatorLuaScriptParser+4", cTSSimulatorLuaScriptParser::kOriginalMessageVTable, &cTSSimulatorLuaScriptParser::OwnMessageVTable},
    {"cTSSimulatorLuaScriptParser+8", cTSSimulatorLuaScriptParser::kOriginalUnknownVTable, &cTSSimulatorLuaScriptParser::OwnUnknownVTable},
    {"cGZPersistResourceKeyFilterByTypes", cGZPersistResourceKeyFilterByTypes::kOriginalVTable, &cGZPersistResourceKeyFilterByTypes::OwnVTable},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the object ----

constexpr std::initializer_list<uint32_t> kTables = {cTSSimulatorLuaScriptParser::kOriginalVTable, cTSSimulatorLuaScriptParser::kOriginalMessageVTable,
                                                     cTSSimulatorLuaScriptParser::kOriginalUnknownVTable};

DIFF_TEST(TSSimulatorLuaScriptParser_Create, 0x4eddf0)
{
    Stage stage(ctx);
    stage.Run("new", [] {
        Parser *const parser = NewParser();
        LogWords(parser, 0xc8, kTables);
        parser->AddRef();
        for (const unsigned face : {0u, 4u, 8u}) {
            LogInterfaces(At<cIGZUnknown>(parser, face), {1, 0x0f7f333d, 0x452294aa, 0x2f7f3357, 0x7a3e566d});
            Log("no out %d", At<cIGZUnknown>(parser, face)->QueryInterface(0x0f7f333d, nullptr));
            LogCountsOf(At<cIGZUnknown>(parser, face));
        }
        Log("cache %d", parser->IsCacheEnabled());
        parser->SetCacheEnabled(true);
        Log("cache %d", parser->IsCacheEnabled());
        parser->SetCacheEnabled(false);
        Log("cache %d", parser->IsCacheEnabled());
        Log("tick %d, idle %d", parser->OnTick(5), parser->OnIdle(5));
        parser->UnidentifiedSlot12();
        parser->ClearCache();
        void *out = &gKeep;
        const bool found = parser->GetLua(cIGZLua5::kIid, &out);
        Log("no Lua %d %d", found, out == &gKeep);
        Log("Release %u", At<cIGZUnknown>(parser, 4)->Release());
    });
}

// ---- the members nothing in the game fills ----

struct TextHash {
    size_t operator()(const cRZString &text) const noexcept { return nGZLog::HashChars(text.ToChar()); }
};
struct TextEqual {
    bool operator()(const cRZString &a, const cRZString &b) const noexcept { return a.mString == b.mString; }
};
void __fastcall ClientSlot5(FakeObject *self, void *) { Log("client slot 5, count %d", self->count); }

struct UnusedMembers {
    UnusedMembers()
    {
        static const SlotTable<8> slots{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {5, shape::CodeOf(&ClientSlot5)}};
        for (FakeObject &client : clients) client.table = slots.slots;
    }
    void Fill(Parser *parser)
    {
        auto &map = *At<std::unordered_map<cRZString, FakeObject *, TextHash, TextEqual>>(parser, 0x10);
        for (FakeObject &client : clients) {
            client.count = 1;
            map.emplace(cRZString(&client == clients ? "one" : "another one with a long name"), &client);
        }
        auto &texts = *At<std::deque<cRZString>>(parser, 0x94);
        for (int i = 0; i < 9; ++i) texts.emplace_back(i % 2 ? "short" : "a text that is longer than sixteen");
    }
    void LogCounts() const { Log("clients %d %d", clients[0].count, clients[1].count); }
    FakeObject clients[2] = {FakeObject(nullptr), FakeObject(nullptr)};
};

DIFF_TEST(TSSimulatorLuaScriptParser_DeletingDestructor, 0x4ed120)
{
    Stage stage(ctx);
    stage.AddFile("scripts/one.objLua", "return 1");
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u}) {
        stage.Run("destroyed", [&] {
            Parser *const parser = NewParser();
            DeleteThrough(At<void>(parser, 8), 3, flags, deletes, parser, 0xc8);
        });
        stage.Run("destroyed while it is used", [&] {
            Parser *const parser = NewParser();
            gServices->messageFace = At<void>(parser, 4);
            parser->AddRef();
            Log("Init %d", parser->Init());
            Log("loads %d", parser->LoadScriptFile(cRZString("scripts/one.objLua"), false));
            UnusedMembers members;
            members.Fill(parser);
            DeleteThrough(At<void>(parser, 8), 3, flags, deletes, parser, 0xc8);
            members.LogCounts();
        });
    }
}

DIFF_TEST(TSSimulatorLuaScriptParser_InitShutdown, 0x4ee120)
{
    Stage stage(ctx);
    for (const bool known : {true, false}) {
        stage.services.userKnown = known;
        stage.Run(known ? "Init" : "Init, an unknown user", [] {
            ParserUnderTest under;
            under.Stack();
            under.Do("log(kCurrentUser, kReleaseBuild, debug, type(string), type(math), type(table), io, os, loadlib, coroutine)");
            under.Do("log(type(ObjectError), type(SetScriptReturnValue), type(SetCacheable), type(GetPrimitiveParameter)) context()");
            Log("handler %s", CodeName(reinterpret_cast<const void *>(under.lua->GetErrorHandler()),
                                       {{0x4ef180, reinterpret_cast<const void *>(&cTSSimulatorLuaScriptParser::RecordError)}})
                                  .c_str());
            void *out = &gKeep;
            const bool found = under.parser->GetLua(7, &out);
            Log("GetLua(7) %d %d", found, out == &gKeep);
        });
    }
    stage.Run("twice", [] {
        ParserUnderTest under;
        UnusedMembers members;
        members.Fill(under.parser);
        Log("Shutdown %d", under.parser->Shutdown());
        members.LogCounts();
        under.Init();
        under.Do("log(kReleaseBuild)");
    });
    stage.services.lua = false;
    stage.Run("no interpreter", [] {
        ParserUnderTest under;
        Message message(cTSSimulatorLuaScriptParser::kMsgRunScript);
        message.Set(new cRZString("log(1)"));
        under.Send(message);
        Message unloading(cTSSimulatorLuaScriptParser::kMsgLotUnloading);
        under.Send(unloading);
    });
}

// ---- scripts of behaviour trees ----

struct Operands {
    struct Argument {
        uint8_t kind;
        uint16_t id;
    };
    uint16_t table, entry;
    int flags;
    Argument arguments[3] = {};
};

struct Node {
    explicit Node(const Operands &operands)
    {
        // Packed: three words, then a byte and a word for each argument.
        uint8_t *at = param.mData;
        const auto put = [&at](const auto &value) {
            std::memcpy(at, &value, sizeof value);
            at += sizeof value;
        };
        put(operands.table);
        put(operands.entry);
        put(uint16_t(operands.flags));
        for (const Operands::Argument &argument : operands.arguments) {
            put(argument.kind);
            put(argument.id);
        }
    }
    XPrimParam param;
};

void RunNode(Parser *parser, Scene &scene, const Operands &operands)
{
    const Node node(operands);
    try {
        const uint32_t answer = parser->RunTreeScript(scene.object.As<cITSObject>(), scene.frame.As<cITSTreeStackElem>(), &node.param);
        Log("answers %u", answer);
    } catch (int16_t code) {
        Log("throws %d", code);
    }
    scene.LogState();
}

enum { kGlobalScript = 1, kPrivate = 2, kSemiGlobal = 4, kArguments = 8 };

DIFF_TEST(TSSimulatorLuaScriptParser_RunTreeScript, 0x4ed790)
{
    Stage stage(ctx);
    Services &services = stage.services;
    services.AddScript(kGlobalGroup, 1, "Shared", "log('shared') context()");
    services.AddScript(kSemiGlobalGroup, 1, "Shared", "log('semi-global') context() SetScriptReturnValue(false)");
    services.AddScript(kPrivateGroup, 1, "Shared", "log('private') count = (count or 0) + 1 log(count) SetScriptReturnValue(count > 1)");
    services.AddScript(kPrivateGroup, 2, "defined", nullptr);
    services.AddScript(kPrivateGroup, 3, "undefined", nullptr);
    services.AddScript(kPrivateGroup, 4, "broken", "this is not Lua");
    services.AddScript(kPrivateGroup, 5, "wrong", "log('before') nothing.at = all");
    services.AddScript(kPrivateGroup, 6, "fails", "failWith(77)");
    services.AddScript(kPrivateGroup, 7, "negative", "failWith(65535)");
    services.AddScript(kPrivateGroup, 8, "object error", "ObjectError('the object says so')");
    services.AddScript(kPrivateGroup, 9, "reads", "log(GetPrimitiveParameter(0), GetPrimitiveParameter(1), GetPrimitiveParameter(2))");
    services.AddScript(kPrivateGroup, 10, "replaces itself", "log('first') context() _G['replaces itself_0x7f000002'] = function() log('replaced') end");
    services.AddScript(0x12ab, 1, "Shared", "log('short group') context()");
    services.AddScript(kPrivateGroup, 0xfffe, "far", "context()");
    services.texts[{kTypeNames, kPrivateGroup, 0x8001, 1}] = "farther";
    services.texts[{kTypeTexts, kPrivateGroup, 0x8001, 1}] = "log('table')";

    stage.Run("groups", [] {
        ParserUnderTest under;
        Scene scene;
        for (const int flags : {0, +kPrivate, +kSemiGlobal, kPrivate | kSemiGlobal, 0xf0, +kSemiGlobal}) RunNode(under.parser, scene, {1, 1, flags});
        under.Do("log(type(Shared_0x7fd46cd0), type(Shared_0x7f000001), type(Shared_0x7f000002), Shared) context()");
        RunNode(under.parser, scene, {1, 0xfffe, kPrivate});
        RunNode(under.parser, scene, {0x8001, 1, kPrivate});
        RunNode(under.parser, scene, {1, 99, kPrivate}); // no such text: an empty script
        scene.privateGroup = 0x12ab;
        RunNode(under.parser, scene, {1, 1, kPrivate});
        under.Do("log(type(Shared_0x000012ab), type(Shared_0x12ab))");
        under.Stack();
    });
    stage.Run("global scripts", [] {
        ParserUnderTest under;
        Scene scene;
        under.Do("function defined() log('defined') context() SetScriptReturnValue(false) end");
        RunNode(under.parser, scene, {1, 2, kPrivate | kGlobalScript});
        under.Do("log(type(defined))");
        under.Do("function defined() log('defined again') end");
        RunNode(under.parser, scene, {1, 2, kPrivate | kGlobalScript});
        RunNode(under.parser, scene, {1, 3, kPrivate | kGlobalScript});
        RunNode(under.parser, scene, {1, 3, kPrivate | kGlobalScript});
        under.Stack();
    });
    stage.Run("failures", [] {
        ParserUnderTest under;
        Scene scene;
        for (const uint16_t entry : {4, 5, 6, 7, 8, 5}) RunNode(under.parser, scene, {1, entry, kPrivate});
        RunNode(under.parser, scene, {1, 4, kPrivate}); // compiled again
        under.Do("context()");
        under.Stack();
    });
    stage.Run("compiled once", [] {
        ParserUnderTest under;
        Scene scene;
        for (int i = 0; i < 2; ++i) RunNode(under.parser, scene, {1, 10, kPrivate});
        // Another interpreter does not have the function yet.
        under.parser->Shutdown();
        under.Init();
        for (int i = 0; i < 2; ++i) RunNode(under.parser, scene, {1, 10, kPrivate});
        under.Stack();
    });
    stage.Run("arguments", [] {
        ParserUnderTest under;
        Scene scene;
        RunNode(under.parser, scene, {1, 9, kArguments | kPrivate, {{1, 2}, {3, 0x8004}, {255, 6}}});
        RunNode(under.parser, scene, {1, 1, 0, {{1, 2}, {3, 4}, {5, 6}}});
    });
}

DIFF_TEST(TSSimulatorLuaScriptParser_Cache, 0x4ed390)
{
    Stage stage(ctx);
    Services &services = stage.services;
    services.AddScript(kPrivateGroup, 1, "plain", "log('plain') SetScriptReturnValue(false)");
    services.AddScript(kPrivateGroup, 2, "kept", "log('kept') SetCacheable(true) SetScriptReturnValue(false)");
    services.AddScript(kPrivateGroup, 3, "with temps", "log('with temps') SetCacheable(true) SetCacheableTemps(0, 3, 7)");
    services.AddScript(kPrivateGroup, 4, "taken back", "log('taken back') SetCacheable(true) SetCacheable(false)");
    services.AddScript(kPrivateGroup, 5, "fails", "log('fails') SetCacheable(true) failWith(3)");
    services.AddScript(kSemiGlobalGroup, 2, "kept", "log('kept elsewhere') SetCacheable(true)");
    services.texts[{kTypeNames, kPrivateGroup, 2, 2}] = "another table";
    services.texts[{kTypeTexts, kPrivateGroup, 2, 2}] = "log('another table') SetCacheable(true)";
    const auto runAll = [](Parser *parser, Scene &scene) {
        for (uint16_t entry = 1; entry <= 5; ++entry) RunNode(parser, scene, {1, entry, kPrivate});
        RunNode(parser, scene, {1, 2, kSemiGlobal});
    };
    stage.Run("cache", [&] {
        ParserUnderTest under;
        Scene scene;
        runAll(under.parser, scene); // off
        under.parser->SetCacheEnabled(true);
        runAll(under.parser, scene);
        for (int16_t &temp : scene.temps) temp = int16_t(temp + 100);
        runAll(under.parser, scene); // the kept answers and temps
        // The key has the arguments' values, and not the table.
        for (const uint16_t last : {1, 2, 0xffff, 1}) RunNode(under.parser, scene, {1, 2, kPrivate | kArguments, {{0, 5}, {0, 6}, {0, last}}});
        RunNode(under.parser, scene, {1, 2, kPrivate | kArguments, {{0, 6}, {0, 5}, {0, 1}}}); // the same sum
        RunNode(under.parser, scene, {2, 2, kPrivate});
        under.parser->ClearCache();
        runAll(under.parser, scene);
        under.parser->SetCacheEnabled(false);
        runAll(under.parser, scene);
        under.parser->SetCacheEnabled(true);
        runAll(under.parser, scene); // what was kept before
    });
}

// ---- a script that runs scripts ----

ParserUnderTest *gNested = nullptr;
Scene *gNestedScene = nullptr;
int __cdecl RunAnother(lua_State *state)
{
    const uint16_t entry = uint16_t(lua_tonumber(state, 1));
    RunNode(gNested->parser, *gNestedScene, {1, entry, kPrivate});
    return 0;
}

DIFF_TEST(TSSimulatorLuaScriptParser_Contexts, 0x4ef0c0)
{
    Stage stage(ctx);
    Services &services = stage.services;
    services.AddScript(kPrivateGroup, 1, "outer", "context() runAnother(2) context() runAnother(3) context() SetScriptReturnValue(false)");
    services.AddScript(kPrivateGroup, 2, "inner", "context() runAnother(4) context()");
    services.AddScript(kPrivateGroup, 3, "failing", "failWith(9)");
    services.AddScript(kPrivateGroup, 4, "innermost", "context()");
    stage.Run("nested", [] {
        ParserUnderTest under;
        Scene scene, other;
        other.localCount = 1;
        gNested = &under;
        gNestedScene = &other;
        under.thread->Register(&RunAnother, "runAnother");
        RunNode(under.parser, scene, {1, 1, kPrivate});
        other.LogState();
        under.Do("context()");
        gNested = nullptr;
        gNestedScene = nullptr;
    });
    stage.Run("the lot goes away", [] {
        ParserUnderTest under;
        Scene scene;
        auto &contexts = *At<std::vector<ScriptContext>>(under.parser, 0xac);
        {
            ScriptContext context;
            context.object = scene.object.As<cITSObject>();
            context.frame = scene.frame.As<cITSTreeStackElem>();
            context.errors.push_back(cRZString("an error with a text longer than sixteen"));
            contexts.push_back(context);
            contexts.push_back(context);
        }
        scene.LogState();
        Message unloading(cTSSimulatorLuaScriptParser::kMsgLotUnloading);
        for (int i = 0; i < 2; ++i) {
            under.Send(unloading);
            scene.LogState();
            Log("%zu contexts, the last is used %d %d", contexts.size(), under.thread->GetUserData() == &contexts.back(),
                *At<ScriptContext *>(under.parser, 0xa8) == &contexts.back());
            under.Do("context()");
        }
        under.Stack();
    });
}

DIFF_TEST(TSSimulatorLuaScriptParser_RecordError, 0x4ef180)
{
    Stage stage(ctx);
    stage.Run("error codes", [] {
        ParserUnderTest under;
        const auto record = OfSide<GZLua5ErrorHandler>(0x4ef180, &cTSSimulatorLuaScriptParser::RecordError);
        for (const int32_t code : {1, 2, 3, 4, 5, 0, 6, -1}) record(under.thread, code, "the message of an error");
        under.Do("context()");
    });
}

// ---- files ----

void LogFiles(Parser *parser)
{
    nTSSimulatorLua::ScriptPathList paths;
    parser->ListGlobalScriptFiles(paths);
    for (const char *path : paths) Log("global file %s", path);
    paths.clear();
    parser->ListObjectScriptFiles(paths);
    for (const char *path : paths) Log("object file %s", path);
    cRZString path("before");
    for (const char *name : {"first", "second", "a script with a long name", "missing", "", static_cast<const char *>(nullptr)}) {
        path.FromChar("before");
        const bool found = parser->GetScriptPath(name, &path);
        Log("path of '%s': %d %s", name ? name : "(null)", found, path.ToChar());
    }
}

void AddFiles(Stage &stage)
{
    stage.AddFile("c:/scripts/first.globalObjLua", "log('first runs') loadedFirst = true return 5");
    stage.AddFile("c:/scripts/second.objLua", "log('second runs')");
    stage.AddFile("c:/other/second.objLua", "log('the other second')");
    stage.AddFile("c:/scripts/a script with a long name.objLua", "log('long')");
    stage.AddFile("c:/scripts/broken.objLua", "this is not Lua");
    stage.AddFile("c:/scripts/broken.globalObjLua", "neither is this");
    stage.AddFile("c:/scripts/wrong.globalObjLua", "log('starts') nothing.at = all");
}

DIFF_TEST(TSSimulatorLuaScriptParser_LoadScriptFile, 0x4eeb90)
{
    Stage stage(ctx);
    AddFiles(stage);
    const auto load = [](ParserUnderTest &under, const char *path, bool isGlobal) {
        const bool loaded = under.parser->LoadScriptFile(cRZString(path), isGlobal);
        Log("LoadScriptFile(%s, %d) %d", path, isGlobal, loaded);
        if (under.thread) under.Stack();
    };
    // The texts of the errors have the files' names on disk.
    stage.Run("files", [&] {
        ParserUnderTest under;
        load(under, "c:/scripts/first.globalObjLua", true);
        load(under, "c:/scripts/second.objLua", false);
        load(under, "c:/scripts/a script with a long name.objLua", false);
        LogFiles(under.parser);
        under.Do("log(type(first), type(second), loadedFirst) second()");
        load(under, "c:/other/second.objLua", false); // the function changes, the path known does not
        under.Do("second()");
        load(under, "c:/scripts/broken.objLua", false);
        load(under, "c:/scripts/broken.globalObjLua", true);
        load(under, "c:/scripts/wrong.globalObjLua", true);
        load(under, "c:/scripts/missing.objLua", false);
        load(under, "", false);
        under.Do("log(type(broken)) context()");
        LogFiles(under.parser);
    });
    stage.Run("files without an interpreter", [&] {
        ParserUnderTest under(false);
        load(under, "c:/scripts/second.objLua", false);
        load(under, "c:/scripts/missing.objLua", false);
        LogFiles(under.parser);
    });
}

DIFF_TEST(TSSimulatorLuaScriptParser_ReloadScripts, 0x4ee3c0)
{
    Stage stage(ctx);
    AddFiles(stage);
    Services &services = stage.services;
    const auto reloadTimes = [](int times) {
        ParserUnderTest under;
        for (int i = 0; i < times; ++i) {
            const bool loaded = under.parser->ReloadScripts();
            Log("ReloadScripts %d", loaded);
            LogFiles(under.parser);
        }
        under.Do("log(type(first), type(second), type(inPackage), type(afterwards), loadedFirst, loadedPackage) context()");
        under.Stack();
    };
    const auto reload = [&] { reloadTimes(2); };
    stage.Run("no directory", reload);
    services.directories = {"c:/scripts", "c:/a directory with a longer name"};
    stage.Run("empty directories", reload);
    services.listings["c:/scripts/*.objLua"] = {"c:/scripts/second.objLua", "c:/scripts/broken.objLua"};
    stage.Run("object scripts", reload);
    services.listings["c:/scripts/*.globalObjLua"] = {"c:/scripts/broken.globalObjLua"};
    services.listings["c:/a directory with a longer name/*.globalObjLua"] = {"c:/scripts/first.globalObjLua"};
    stage.Run("both kinds", reload);
    services.listings.clear();
    services.listings["c:/scripts/*.objLua"] = {"c:/scripts/broken.objLua"};
    stage.Run("only broken ones", reload);

    // From a package.
    ScriptResources &package = stage.resources;
    package.Add({0x9012468a, 1, 2, 0}, "runs", "log('runs') loadedPackage = true");
    package.Add({0x9012468b, 1, 3, 0}, "inPackage", "log('in the package')");
    package.Add({0x9012468c, 1, 4, 0}, "another type", "log('never')");
    package.Add({0x9012468b, 1, 5, 0}, "brokenInPackage", "this is not Lua");
    package.Add({0x9012468a, 1, 6, 0}, "fails", "nothing.at = all");
    package.Add({0x2026960b, 1, 7, 0}, "a name", "log('never')");
    package.Add({0x9012468b, 1, 8, 0}, "afterwards", "log('afterwards')");
    package.Add({0x9012468b, 1, 9, 0}, "no stream", "log('never')");
    package.streamless = 9;
    package.packageDirectory = "c:/a directory with a longer name";
    const auto packaged = [&] {
        reload();
        package.LogOpen();
    };
    stage.Run("package", packaged);
    package.packageOpens = false;
    stage.Run("a package that does not open", packaged);
    package.packageOpens = true;

    // Afterwards there is more to collect: the threshold follows the memory in use.
    stage.Run("threshold", [&] {
        ParserUnderTest under;
        under.Do("big = {} for i = 1, 60000 do big[i] = 'text ' .. i end");
        under.parser->ReloadScripts();
        const int32_t threshold = under.lua->GetGCThreshold();
        Log("as much as is used %d", threshold == *At<int32_t>(under.parser, 0xc4) && threshold > 0x400);
        under.Do("big = nil");
        under.parser->ReloadScripts();
        Log("threshold %d", under.lua->GetGCThreshold() == *At<int32_t>(under.parser, 0xc4));
    });

    // Narrowed (the top of the file): the precision after a script that leaves by an exception, and scripts that fail after it.
    package.Add({0x9012468a, 1, 10, 0}, "throws", "log('throws') throwOut()");
    package.Add({0x9012468a, 1, 11, 0}, "after", "log('and on')");
    stage.Run("a script that throws", [&] {
        reloadTimes(1);
        package.LogOpen();
        gPrecision = 0;
    });
}

// ---- messages ----

DIFF_TEST(TSSimulatorLuaScriptParser_DoMessage, 0x4ed3e0)
{
    Stage stage(ctx);
    AddFiles(stage);
    stage.services.directories = {"c:/scripts"};
    stage.services.listings["c:/scripts/*.objLua"] = {"c:/scripts/second.objLua"};
    const uint32_t types[] = {0xcd, 0xb5, 0x2f70f7b2, 0x6ae76406, 0x6f551baf, 0, 0xb4, 0xb6, 0xcc, 0xce, 0x2f70f7b1, 0x2f70f7b3, 0x6f551bb0, ~0u};
    stage.Run("types", [&] {
        for (const bool standard : {false, true}) {
            ParserUnderTest under;
            for (const uint32_t type : types) {
                Message message(type);
                message.standard = standard;
                under.Send(message);
                Log("loaded %d", *At<bool>(under.parser, 0x91));
            }
            LogFiles(under.parser);
        }
    });
    stage.Run("run a script", [] {
        ParserUnderTest under;
        for (const char *script : {"log('a message') context() SetScriptReturnValue(false)", "", "log(type(kRunScript)) nothing.at = all", "not Lua",
                                   "failWith(12)", "log('and on') context()"}) {
            Message message(cTSSimulatorLuaScriptParser::kMsgRunScript);
            message.Set(new cRZString(script));
            under.Send(message);
            Log("string %s", message.string->ToChar());
        }
        under.Stack();
    });
    stage.Run("another interpreter", [] {
        ParserUnderTest under;
        Interpreter other(0x7e);
        for (const bool says : {false, true}) {
            Message message(cTSSimulatorLuaScriptParser::kMsgLuaReady);
            message.unknown = other.lua5;
            message.saysUnknown = says;
            under.Send(message);
            other.Run("log(type(debug), type(string), type(SetScriptReturnValue), type(nTextSim))");
            other.Stack("stack");
            LogCountsOf(other.lua5);
        }
        Message message(cTSSimulatorLuaScriptParser::kMsgLuaReady);
        message.unknown = under.parser; // not an interpreter
        under.Send(message);
    });
}

// ---- the key filter ----

// The original's filter is the one LoadScriptsFromSegment makes: held by this segment's listing.
cIGZPersistResourceKeyFilter *gFilter = nullptr;
uint32_t __fastcall KeepFilter(FakeObject *, void *, cIGZPersistResourceKeyList *, cIGZPersistResourceKeyFilter *filter)
{
    filter->AddRef();
    gFilter = filter;
    return 0;
}

void AddTypeOfSide(cIGZPersistResourceKeyFilter *filter, const uint32_t &type)
{
    using AddTypeFn = void(__thiscall *)(cIGZPersistResourceKeyFilter *, const uint32_t &);
    if (gSide == Side::Original)
        OriginalFunction<AddTypeFn, 0x4ee070>()(filter, type);
    else
        static_cast<cGZPersistResourceKeyFilterByTypes *>(filter)->AddType(type);
}

DIFF_TEST(GZPersistResourceKeyFilterByTypes, 0x4d40a0)
{
    Stage stage(ctx);
    static const SlotTable<60> slots{{1, shape::CodeOf(&FakeAddRef)}, {2, shape::CodeOf(&FakeRelease)}, {19, shape::CodeOf(&KeepFilter)}};
    FakeObject segment(slots.slots);
    shape::DeleteRecorder deletes;
    stage.services.directories = {"c:/scripts"};
    stage.resources.packageDirectory = "c:/scripts";
    stage.resources.segmentInstead = &segment;
    const auto make = [] {
        ParserUnderTest under;
        under.parser->ReloadScripts();
    };
    stage.Run("filter", [&] {
        make();
        LogWords(gFilter, 0x10, {cGZPersistResourceKeyFilterByTypes::kOriginalVTable});
        for (const uint32_t type : {0x9012468au, 0x9012468bu, 0x90124689u, 0x9012468cu, 0u, ~0u}) {
            const uint32_t key[4] = {type, 0x9012468a, 0x9012468b, 0};
            Log("%x: %d", type, gFilter->IsKeyIncluded(key));
        }
        for (const uint32_t added : {7u, 0x9012468bu, 0u, 7u, ~0u}) {
            AddTypeOfSide(gFilter, added);
            for (const uint32_t type : {6u, 7u, 8u, 0u, ~0u, 0x9012468bu}) {
                const uint32_t key[4] = {type, 7, 7, 7};
                Log("%x added, %x: %d", added, type, gFilter->IsKeyIncluded(key));
            }
            LogWords(gFilter, 0x10, {cGZPersistResourceKeyFilterByTypes::kOriginalVTable});
        }
        LogInterfaces(gFilter, {1, 0x9012468a});
        LogCountsOf(gFilter);
        Log("Release %u", gFilter->Release());
    });
    for (const uint32_t flags : {0u, 1u}) {
        stage.Run("filter destroyed", [&] {
            make();
            DeleteThrough(gFilter, 4, flags, deletes, gFilter, 0x10);
        });
    }
}

} // namespace
