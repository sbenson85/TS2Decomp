#include "ts/cTSSimulatorLuaScriptParser.h"

#include "app/AppInit.h"
#include "app/ReportFinish.h"
#include "gz/cGZPersistResourceKeyFilterByTypes.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZLua5Thread.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/RZTextConvert.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/nGZLog.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/TreeSim.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ts/cTSLuaBinding.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSSimulatorLuaCommands.h"
#include "ts/cTSString.h"

#include <cstring>

#undef LoadString // <windows.h> (app/ReportFinish.h) renames cIGZLua5Thread's

namespace {

constexpr uint32_t kClsidLua5 = 0x4b2811aa;
constexpr uint32_t kIidTreeSim = 0x3ac12b12;
constexpr uint32_t kIidString = 0x089b7dc8;

constexpr uint32_t kTypeStringTable = 0x2026960b;    // of the names of the scripts
constexpr uint32_t kTypeScriptTable = 0x4d45f8e6;    // the same table and entry with the script's text
constexpr uint32_t kTypeGlobalLuaScript = 0x9012468a; // run when it is loaded
constexpr uint32_t kTypeObjectLuaScript = 0x9012468b; // kept as a function

constexpr uint32_t kGlobalGroup = 0x7fd46cd0; // of the resources every object shares

constexpr uint32_t kOptionScriptDirectories = 0x2f46701b;
constexpr char kScriptPackage[] = "ObjectScripts";

constexpr uint32_t kMinimumGCThreshold = 0x400;
constexpr int16_t kErrorScriptFailed = 0x9b; // when the script gave no code of its own
constexpr uint32_t kCachedTempCount = 8;

// The operands of a "run script" node.
#pragma pack(push, 1)
struct RunScriptOperands {
    enum Flags : uint16_t { kGlobalScript = 1, kPrivateGroup = 2, kSemiGlobalGroup = 4, kHasArguments = 8 };
    struct Argument {
        uint8_t kind;
        uint16_t id;
    };

    uint16_t table;
    uint16_t entry;
    uint16_t flags;
    Argument arguments[3];
};
#pragma pack(pop)
static_assert(sizeof(RunScriptOperands) == 15);

RunScriptOperands OperandsOf(const XPrimParam *param)
{
    RunScriptOperands operands;
    std::memcpy(&operands, param->mData, sizeof operands);
    return operands;
}

uint32_t ScriptGroup(const RunScriptOperands &operands, cITSTreeStackElem *frame)
{
    auto *const owner = static_cast<cITSBehavior *>(frame->GetOwner());
    if (operands.flags & RunScriptOperands::kPrivateGroup) return owner->GetPrivateGroup();
    if (operands.flags & RunScriptOperands::kSemiGlobalGroup) return owner->GetSemiGlobalGroup();
    return kGlobalGroup;
}

// A text of a string table, loaded.
class TableText {
public:
    TableText(uint16_t table, uint16_t entry, uint32_t group, uint32_t type) { mText.Construct(table, entry, group, 1, type); }
    ~TableText() { mText.Destruct(); }
    TableText(const TableText &) = delete;
    TableText &operator=(const TableText &) = delete;
    const cRZString &Get() const { return mText.mString; }

private:
    cTSString mText;
};

cITSSimSystem *SimSystem()
{
    return static_cast<cITSSimSystem *>(GetCachedSingletonC());
}

cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

constexpr int32_t kNoArguments = 0;
constexpr int32_t kNoResults = 0;
constexpr int32_t kNoErrorFunction = 0;

// The function on the top of the stack becomes the global `name`, and stays on the stack.
void NameFunction(cIGZLua5Thread *thread, const char *name)
{
    thread->PushString(name);
    thread->PushValue(-2);
    thread->RawSet(LUA_GLOBALSINDEX);
}

const char *ErrorFormat(int32_t errorCode)
{
    switch (errorCode) {
    case LUA_ERRRUN: return "Run-time:\n%s";
    case LUA_ERRFILE: return "File-related:\n%s";
    case LUA_ERRSYNTAX: return "Syntax:\n%s";
    case LUA_ERRMEM: return "Allocation:\n%s";
    case LUA_ERRMEM + 1: return "Unknown:\n%s"; // LUA_ERRERR: the error function failed
    default: return nullptr;
    }
}

} // namespace

nTSSimulatorLua::ScriptContext::ScriptContext(cITSObject *object, cITSTreeStackElem *frame, const XPrimParam *param)
    : object(object), frame(frame), param(param), localCount(frame->GetLocalCount()), argumentCount(frame->GetArgCount())
{
}

size_t cTSSimulatorLuaScriptParser::StringHash::operator()(const cRZString &text) const noexcept
{
    return nGZLog::HashChars(text.ToChar());
}

cTSSimulatorLuaScriptParser::cTSSimulatorLuaScriptParser() : mGCThreshold(kMinimumGCThreshold)
{
    mMessageIds.insert({kMsgServicesStarted, kMsgLotUnloading, kMsgRunScript, kMsgLuaReady});
}

const void *cTSSimulatorLuaScriptParser::OwnVTable()
{
    const cTSSimulatorLuaScriptParser parser;
    const void *const face = static_cast<const cITSSimulatorScriptParser *>(&parser);
    return *static_cast<const void *const *>(face);
}

const void *cTSSimulatorLuaScriptParser::OwnMessageVTable()
{
    const cTSSimulatorLuaScriptParser parser;
    const void *const face = static_cast<const cIGZMessageTarget2 *>(&parser);
    return *static_cast<const void *const *>(face);
}

const void *cTSSimulatorLuaScriptParser::OwnUnknownVTable()
{
    const cTSSimulatorLuaScriptParser parser;
    const void *const face = static_cast<const cRZUnknown *>(&parser);
    return *static_cast<const void *const *>(face);
}

cTSSimulatorLuaScriptParser *__cdecl cTSSimulatorLuaScriptParser::Create()
{
    return new cTSSimulatorLuaScriptParser;
}

bool cTSSimulatorLuaScriptParser::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cITSSimulatorScriptParser::kIid)
        *out = static_cast<cITSSimulatorScriptParser *>(this);
    else if (iid == kIidMessageTarget2)
        *out = static_cast<cIGZMessageTarget2 *>(this);
    else
        return false;
    AddRef();
    return true;
}

bool cTSSimulatorLuaScriptParser::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    GZCOM()->GetClassObject(kClsidLua5, cIGZLua5::kIid, mLua.AsPPVoid());
    if (!mLua) return false;

    PushContext(ScriptContext());
    mLua->SetErrorHandler(&RecordError, true);
    mLua->Open(cIGZLua5::kOpenString | cIGZLua5::kOpenMath | cIGZLua5::kOpenDebug | cIGZLua5::kOpenTable);
    mLua->SetGCThreshold(kMinimumGCThreshold);

    cIGZLua5Thread *thread = mLua->GetMainThread();
    const appbase::cRZVersion version;
    cRZString user;
    if (version.GetLoginName(&user, nullptr)) {
        thread->PushString("kCurrentUser");
        thread->PushString(user.ToChar());
        thread->RawSet(LUA_GLOBALSINDEX);
    }
    thread->PushString("kReleaseBuild");
    thread->PushBoolean(true);
    thread->RawSet(LUA_GLOBALSINDEX);

    nTSLua::LuaUnregister(thread, "debug", LUA_GLOBALSINDEX);
    nTSSimulatorLua::RegisterSimulatorLibrary(thread);
    nTSSimulatorLua::RegisterLuaCommands(thread);
    return true;
}

// (0x4ebc40 and 0x4efac0 clear mUnidentified10 and mUnidentified94: a std::list's nodes and a std::deque.)
bool cTSSimulatorLuaScriptParser::Shutdown()
{
    mContexts.clear();
    mScriptFiles.clear();
    if (mLua) {
        mLua->Close();
        mLua = nullptr;
    }
    for (auto &[name, client] : mUnidentified10) client->UnidentifiedSlot5();
    mUnidentified10.clear();
    mResourceScripts.clear();
    mUnidentified94.clear();
    mCachedAnswers.clear();
    mMessageIds.RemoveNotifications(this, nullptr);
    return true;
}

void cTSSimulatorLuaScriptParser::SetCacheEnabled(bool enabled)
{
    mCacheEnabled = enabled;
}

bool cTSSimulatorLuaScriptParser::IsCacheEnabled()
{
    return mCacheEnabled;
}

void cTSSimulatorLuaScriptParser::ClearCache()
{
    mCachedAnswers.clear();
}

bool cTSSimulatorLuaScriptParser::GetLua(uint32_t iid, void **out)
{
    return mLua ? mLua->QueryInterface(iid, out) : false;
}

// ---- running scripts ----

// The script of a node, looked up once. (mResourceScripts grows through 0x4ec050, the game's ResourceScript being built at
// 0x4ec600 and assigned at 0x4ed0c0, and is cleared at 0x4efb70: std::unordered_map.)
cTSSimulatorLuaScriptParser::ResourceScript &cTSSimulatorLuaScriptParser::FindResourceScript(uint16_t table, uint16_t entry,
                                                                                             uint32_t group, bool isGlobal)
{
    const uint32_t now = uint32_t(static_cast<cITSSimulator *>(TSGlobals()->GetSimulator())->GetSimulationTicks());
    const cGZPersistResourceKey key{isGlobal ? kTypeStringTable : kTypeScriptTable, group, uint32_t(table) << 16 | entry, 0};
    const auto known = mResourceScripts.find(key);
    if (known != mResourceScripts.end()) return known->second;

    const TableText name(table, entry, group, kTypeStringTable);
    if (isGlobal) return mResourceScripts.emplace(key, ResourceScript{name.Get(), name.Get(), now, true}).first->second;
    // Scripts of different groups may have the same name.
    cRZString uniqueName;
    uniqueName.Sprintf("%s_0x%08x", name.Get().ToChar(), group);
    const TableText text(table, entry, group, kTypeScriptTable);
    return mResourceScripts.emplace(key, ResourceScript{text.Get(), uniqueName, now, false}).first->second;
}

uint32_t cTSSimulatorLuaScriptParser::RunTreeScript(cITSObject *object, cITSTreeStackElem *frame, const XPrimParam *param)
{
    const RunScriptOperands operands = OperandsOf(param);
    const uint32_t group = ScriptGroup(operands, frame);
    ResourceScript &script = FindResourceScript(operands.table, operands.entry, group,
                                                (operands.flags & RunScriptOperands::kGlobalScript) != 0);
    frame->SetResumeState(frame->GetResumeState() + 1);

    PushContext(ScriptContext(object, frame, param));

    if (operands.flags & RunScriptOperands::kHasArguments) {
        cRZAutoRefCount<cITSTreeSim> treeSim;
        object->QueryInterface(kIidTreeSim, treeSim.AsPPVoid());
        std::array<uint16_t, 3> values;
        for (size_t i = 0; i < values.size(); ++i) {
            const RunScriptOperands::Argument &argument = operands.arguments[i];
            values[i] = treeSim->ReadOperand(argument.kind, argument.id, nullptr, nullptr, nullptr, 0, 0);
        }
        mContext->arguments = values;
    }

    CacheKey key{group, int16_t(operands.entry), {}};
    for (size_t i = 0; i < key.arguments.size(); ++i) key.arguments[i] = int16_t(mContext->arguments[i]);
    try {
        const uint32_t answer = RunCached(key, script);
        PopContext();
        return answer;
    } catch (int16_t) {
        PopContext();
        throw;
    }
}

// (mCachedAnswers grows through 0x4ebe30: std::unordered_map.)
uint32_t cTSSimulatorLuaScriptParser::RunCached(const CacheKey &key, ResourceScript &script)
{
    if (mCacheEnabled) {
        const auto cached = mCachedAnswers.find(key);
        if (cached != mCachedAnswers.end()) {
            const CachedAnswer &known = cached->second;
            cITSObject *object = mContext->object.Get();
            for (uint32_t i = 0; i < kCachedTempCount; ++i)
                if (known.temps & 1u << i) object->SetArgument(i, uint16_t(known.values[i]));
            return known.answer;
        }
    }

    const uint32_t answer = RunScript(script.name, script.text, &script.compiled);
    if (mCacheEnabled && mContext->cacheable) {
        CachedAnswer &kept = mCachedAnswers[key];
        kept.answer = answer;
        kept.temps = mContext->cachedTemps;
        if (kept.temps) {
            cITSObject *object = mContext->object.Get();
            kept.values.resize(kCachedTempCount);
            for (uint32_t i = 0; i < kCachedTempCount; ++i) kept.values[i] = object->GetArgument(i);
        }
    }
    return answer;
}

uint32_t cTSSimulatorLuaScriptParser::RunScript(const cIGZString &name, const cIGZString &text, bool *compiled)
{
    if (!mLua) return 0;
    cIGZLua5Thread *thread = mLua->GetMainThread();
    const char *scriptName = name.ToChar();
    mContext->answer = true;
    mContext->scriptName = scriptName;
    if (!*compiled) {
        ThrowOnError(thread->LoadString(text.ToChar()));
        NameFunction(thread, scriptName);
        *compiled = true;
    } else {
        thread->PushString(scriptName);
        thread->GetTable(LUA_GLOBALSINDEX);
    }
    ThrowOnError(thread->PCall(kNoArguments, kNoResults, kNoErrorFunction, true));
    return mContext->answer;
}

void cTSSimulatorLuaScriptParser::ThrowOnError(int32_t status)
{
    if (status == LUA_OK) return;

    cRZString errors;
    int16_t code = kErrorScriptFailed;
    if (mContext) {
        for (const cRZString &error : mContext->errors) {
            errors.Append(error);
            errors.Append("\n\n", 2);
        }
        mContext->errors.clear();
        if (mContext->errorCode != 0) {
            code = int16_t(mContext->errorCode);
            mContext->errorCode = 0;
        }
    }
    // ORIGINAL-BUG: a missing context is tested for above and not here (0x4ed33e)
    const char *scriptName = mContext->scriptName;
    cRZString report;
    report.Sprintf("Problem executing script (%s): %s\n", scriptName ? scriptName : "unknown", errors.ToChar());
    SimSystem()->SetStringD4(&report);
    throw code;
}

void __cdecl cTSSimulatorLuaScriptParser::RecordError(cIGZLua5Thread *thread, int32_t errorCode, const char *message)
{
    auto *const context = static_cast<ScriptContext *>(thread->GetUserData());
    cRZString error;
    if (const char *format = ErrorFormat(errorCode)) error.Sprintf(format, message);
    context->errors.push_back(error);
}

// (mContexts grows through 0x4eb810, copies contexts at 0x4ecab0 and destroys them at 0x4eb780: std::vector.)
void cTSSimulatorLuaScriptParser::PushContext(const ScriptContext &context)
{
    cIGZLua5Thread *thread = mLua->GetMainThread();
    mContexts.push_back(context);
    UseLastContext(thread);
}

void cTSSimulatorLuaScriptParser::PopContext()
{
    cIGZLua5Thread *thread = mLua->GetMainThread();
    mContexts.pop_back();
    UseLastContext(thread);
}

void cTSSimulatorLuaScriptParser::UseLastContext(cIGZLua5Thread *thread)
{
    mContext = &mContexts.back();
    thread->SetUserData(mContext);
}

// ---- loading scripts ----

// (0x4efbe0 clears mScriptFiles: std::unordered_map.)
bool cTSSimulatorLuaScriptParser::ReloadScripts()
{
    mScriptFiles.clear();
    cITSPersistSystem *persist = PersistSystem();
    GZStringList directories;
    appinit::GetAppOptionList(kOptionScriptDirectories, &directories, 1, 0, -1);

    for (const GZString &option : directories) {
        cRZString directory(option.c_str());
        cRZString package(kScriptPackage);
        if (!persist->HasSegmentForFile(&directory, &package, 0)) continue;
        cRZAutoRefCount<cIGZPersistDBSegment> segment;
        persist->OpenSegmentFromValues(cIGZPersistDBSegment::kIID, segment.AsPPVoid(), 2, directory.ToChar(), kScriptPackage, 1, 1);
        if (segment) LoadScriptsFromSegment(segment.Get());
        ResetGCThreshold();
        return false; // ORIGINAL-BUG: whatever the package loaded (0x4ee66d drops LoadScriptsFromSegment's answer)
    }

    const cRZString nowhere;
    const cRZString globalPattern("*.globalObjLua");
    const cRZString objectPattern("*.objLua");
    DirectoryScan globalScan(&nowhere, false, false, false);
    globalScan.SetPattern(&globalPattern, false);
    DirectoryScan objectScan(&nowhere, false, false, false);
    objectScan.SetPattern(&objectPattern, false);
    dscan::PathList globalFiles;
    dscan::PathList objectFiles;
    for (const GZString &option : directories) {
        const cRZString directory(option.c_str());
        globalScan.ListFilesBelow(&directory, &globalFiles, true);
        objectScan.ListFilesBelow(&directory, &objectFiles, true);
    }
    bool loaded = false;
    for (const dscan::Path &file : globalFiles) loaded |= LoadScriptFile(file.s, true);
    for (const dscan::Path &file : objectFiles) loaded |= LoadScriptFile(file.s, false);
    ResetGCThreshold();
    return loaded;
}

// (The game builds its ScriptFile at 0x4ec6f0; mScriptFiles grows through 0x4ec270: std::unordered_map.)
bool cTSSimulatorLuaScriptParser::LoadScriptFile(const cIGZString &path, bool isGlobal)
{
    if (!cRZFile::PathExists(path)) return false;
    ScriptFile file;
    file.path = path;
    cRZFileName::SplitInto(&file.path, nullptr, nullptr, &file.name, nullptr);
    file.isGlobal = isGlobal;
    if (mScriptFiles.find(file.name) == mScriptFiles.end()) {
        file.fileTime = PathFileTime(&file.path, 2);
        mScriptFiles.emplace(file.name, file);
    }
    if (!mLua) return false;

    cIGZLua5Thread *thread = mLua->GetMainThread();
    cRZString systemPath;
    RZText::ConvertStringToString(path, systemPath, -1);
    int32_t error;
    if (isGlobal) {
        error = thread->DoFile(systemPath.ToChar());
    } else {
        error = thread->LoadFile(systemPath.ToChar());
        if (error == LUA_OK) NameFunction(thread, file.name.ToChar());
    }
    thread->SetTop(0);
    return error == LUA_OK;
}

bool cTSSimulatorLuaScriptParser::LoadScriptsFromSegment(cIGZPersistDBSegment *segment)
{
    cIGZLua5Thread *thread = mLua->GetMainThread();
    const cRZAutoRefCount<cGZPersistResourceKeyFilterByTypes> scriptTypes(new cGZPersistResourceKeyFilterByTypes);
    scriptTypes->AddType(kTypeObjectLuaScript);
    scriptTypes->AddType(kTypeGlobalLuaScript);
    cIGZPersistResourceKeyList keys;
    const uint32_t count = segment->GetResourceKeyList(&keys, scriptTypes.Get());
    bool loaded = true;
    for (uint32_t i = 0; i < count; ++i) {
        cRZString name("<Unknown>");
        if (!nTSLua::LoadScriptResource(keys[i], segment, thread, &name)) continue;
        if (keys[i].type == kTypeGlobalLuaScript) {
            try {
                thread->PCall(kNoArguments, kNoResults, kNoErrorFunction, true);
            } catch (...) {
                loaded = false;
            }
        } else {
            NameFunction(thread, name.ToChar());
        }
    }
    return loaded;
}

// Collects now, then not before twice the memory left is in use, and never for less than a megabyte more.
void cTSSimulatorLuaScriptParser::ResetGCThreshold()
{
    mLua->SetGCThreshold(0);
    mGCThreshold = uint32_t(mLua->GetGCThreshold());
    if (mGCThreshold < kMinimumGCThreshold) mGCThreshold += kMinimumGCThreshold;
    mLua->SetGCThreshold(int32_t(mGCThreshold));
}

void cTSSimulatorLuaScriptParser::ListGlobalScriptFiles(nTSSimulatorLua::ScriptPathList &paths)
{
    ListScriptFiles(paths, true);
}

void cTSSimulatorLuaScriptParser::ListObjectScriptFiles(nTSSimulatorLua::ScriptPathList &paths)
{
    ListScriptFiles(paths, false);
}

void cTSSimulatorLuaScriptParser::ListScriptFiles(nTSSimulatorLua::ScriptPathList &paths, bool global) const
{
    for (const auto &[name, file] : mScriptFiles)
        if (file.isGlobal == global) paths.push_back(file.path.ToChar());
}

bool cTSSimulatorLuaScriptParser::GetScriptPath(const char *name, cIGZString *path)
{
    if (!name) return false;
    const auto found = mScriptFiles.find(cRZString(name));
    if (found == mScriptFiles.end()) return false;
    *path = found->second.path;
    return true;
}

// ---- messages ----

bool cTSSimulatorLuaScriptParser::DoMessage(void *received)
{
    auto *const message = static_cast<cIGZMessage2 *>(received);
    const uint32_t type = message->GetType();
    cRZAutoRefCount<cIGZMessage2Standard> standard;
    if (!message->QueryInterface(cIGZMessage2Standard::kIid, standard.AsPPVoid())) return false;

    switch (type) {
    case kMsgServicesStarted:
        ReloadScripts();
        mScriptsLoaded = true;
        return true;
    case kMsgLotUnloading:
        // The trees that ran the scripts are gone with the lot.
        if (mLua) {
            cIGZLua5Thread *thread = mLua->GetMainThread();
            while (mContexts.size() > 1) mContexts.pop_back();
            UseLastContext(thread);
            ResetGCThreshold();
        }
        return true;
    case kMsgLuaReady:
        if (standard->HasIGZUnknown()) {
            cRZAutoRefCount<cIGZLua5> lua;
            if (standard->GetIGZUnknown()->QueryInterface(cIGZLua5::kIid, lua.AsPPVoid()) && lua) {
                cIGZLua5Thread *thread = lua->GetMainThread();
                nTSLua::LuaUnregister(thread, "debug", LUA_GLOBALSINDEX);
                nTSSimulatorLua::RegisterSimulatorLibrary(thread);
            }
        }
        return true;
    case kMsgRunScript: RunMessageScript(standard.Get()); return true;
    case kMsgFilesChanged: return true;
    default: return false;
    }
}

void cTSSimulatorLuaScriptParser::RunMessageScript(cIGZMessage2Standard *message)
{
    cRZAutoRefCount<cIGZString> script;
    try {
        if (!message->GetString(kIidString, script.AsPPVoid())) return;
        bool compiled = false;
        RunScript(cRZString("kRunScript"), *script.Get(), &compiled);
    } catch (int16_t) {
        const cRZString error(*SimSystem()->GetStringD4());
        cRZString report;
        report.Sprintf("Problem parsing script command: %s \n%s", script->ToChar(), error.ToChar());
        message->SetString(new cRZString(report));
        message->SetData1(0);
    }
}
