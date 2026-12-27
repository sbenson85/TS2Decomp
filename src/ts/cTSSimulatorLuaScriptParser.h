#pragma once
#include "gz/cIGZLua5.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "rz/MessageIdSet.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "simantics/TreeFrame.h"
#include "ts/cITSSimulatorScriptParser.h"
#include "ts/cTSObject.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <unordered_map>
#include <vector>

class cIGZMessage2Standard;
class cIGZPersistDBSegment;

namespace nTSSimulatorLua {

// What a running script's functions work on: the user data of the interpreter's main thread. Most of the functions
// (0x55e000..0x575000) are still the original's and read these offsets.
// DEVIATION(init): 0x4ee1db the original leaves `answer`, `arguments` and, for the context that is nobody's, the two counts of a
// new context unset where nothing reads them before they are set; ours start at zero.
struct ScriptContext {
    ScriptContext() = default; // nobody's
    ScriptContext(cITSObject *object, cITSTreeStackElem *frame, const XPrimParam *param);

    bool answer = false;                   // +0x00: SetScriptReturnValue
    bool cacheable = false;                // +0x01: SetCacheable
    uint8_t cachedTemps = 0;               // +0x02: SetCacheableTemps: a bit for each temp to keep with the answer
    std::vector<cRZString> errors;         // +0x04: what the error handler was told
    uint16_t errorCode = 0;                // +0x10: the code a script function failed with; 0 for none
    const char *scriptName = nullptr;      // +0x14
    cRZAutoRefCount<cITSObject> object;    // +0x18
    cRZAutoRefCount<cITSTreeStackElem> frame; // +0x1c
    const XPrimParam *param = nullptr;     // +0x20
    uint32_t localCount = 0;               // +0x24
    uint32_t argumentCount = 0;            // +0x28
    std::array<uint16_t, 3> arguments{};   // +0x2c: the values of the node's operands
};
static_assert(offsetof(ScriptContext, errors) == 0x04);
static_assert(offsetof(ScriptContext, errorCode) == 0x10);
static_assert(offsetof(ScriptContext, object) == 0x18);
static_assert(offsetof(ScriptContext, arguments) == 0x2c);
static_assert(sizeof(ScriptContext) == 0x34);

} // namespace nTSSimulatorLua

// cTSSimulatorLuaScriptParser (class id 0x2f7f3357, 0xc8 bytes): the Lua interpreter of the simulator, and the scripts
// behaviour trees run in it. RVAs are 1.18.0.187; the slots' are in cITSSimulatorScriptParser.h.
//
//   +0x00 cITSSimulatorScriptParser (game vtable 0xdcdd40, 18 slots)    +0x04 cIGZMessageTarget2 (0xdcdd8c, 4 slots)
//   +0x08 cRZUnknown (0xdcdda0, 6 slots)
//
// A script is a chunk of Lua text (a string resource named by a tree node, or a file) kept as the global function of its name.
// While one runs, the back of mContexts says for whom; a tree the script runs can run a script of its own.
class cTSSimulatorLuaScriptParser : public nTSSimulatorLua::cITSSimulatorScriptParser, public cIGZMessageTarget2, public cRZUnknown {
public:
    static constexpr uint32_t kOriginalVTable = 0xdcdd40;
    static constexpr uint32_t kOriginalMessageVTable = 0xdcdd8c;
    static constexpr uint32_t kOriginalUnknownVTable = 0xdcdda0;
    static const void *OwnVTable(); // our vtables (tests)
    static const void *OwnMessageVTable();
    static const void *OwnUnknownVTable();

    static constexpr uint32_t kIidMessageTarget2 = 0x452294aa;

    // The messages it listens to.
    static constexpr uint32_t kMsgLotUnloading = 0xb5;
    static constexpr uint32_t kMsgServicesStarted = 0xcd;
    static constexpr uint32_t kMsgRunScript = 0x6f551baf; // its string is a script; it becomes the error text when that fails
    static constexpr uint32_t kMsgLuaReady = 0x2f70f7b2;  // its object is another interpreter that wants the library
    // Answered as handled without being listened to: a directory watcher's.
    static constexpr uint32_t kMsgFilesChanged = 0x6ae76406;

    cTSSimulatorLuaScriptParser();                    // 0x4ec750
    ~cTSSimulatorLuaScriptParser() noexcept override {} // slot 3 of the cRZUnknown face, the deleting destructor 0x4ed120

    // 0x4eddf0: the COM director's factory: a new object with no reference.
    static cTSSimulatorLuaScriptParser *__cdecl Create();

    // cIGZUnknown, on the three faces.
    bool QueryInterface(uint32_t iid, void **out) override; // 0x4ef120
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSSimulatorScriptParser.
    bool Init() override;
    bool Shutdown() override;
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    uint32_t RunTreeScript(cITSObject *object, cITSTreeStackElem *frame, const XPrimParam *param) override;
    void SetCacheEnabled(bool enabled) override;
    bool IsCacheEnabled() override;
    void ClearCache() override;
    bool LoadScriptFile(const cIGZString &path, bool isGlobal) override;
    void UnidentifiedSlot12() override {}
    bool ReloadScripts() override;
    bool GetLua(uint32_t iid, void **out) override;
    void ListGlobalScriptFiles(nTSSimulatorLua::ScriptPathList &paths) override;
    void ListObjectScriptFiles(nTSSimulatorLua::ScriptPathList &paths) override;
    bool GetScriptPath(const char *name, cIGZString *path) override;

    // cIGZMessageTarget2.
    bool DoMessage(void *message) override; // 0x4ed3e0

    // 0x4ef180: the interpreter's error handler: adds the message to the errors of the thread's context.
    static void __cdecl RecordError(cIGZLua5Thread *thread, int32_t errorCode, const char *message);

private:
    using ScriptContext = nTSSimulatorLua::ScriptContext;

    struct ScriptFile {
        cRZString path;
        cRZString name;
        bool mUnidentified40 = false; // UNKNOWN: cleared at 0x4ec6f0, never read
        bool isGlobal = false;
        uint32_t fileTime = 0; // when it was written
    };
    static_assert(sizeof(ScriptFile) == 0x48);

    // A script in a string resource.
    struct ResourceScript {
        cRZString text; // for a global script, its name: the function exists already
        cRZString name;
        uint32_t firstUse = 0; // simulator ticks
        bool compiled = false;
    };
    static_assert(sizeof(ResourceScript) == 0x48);

    // An answer of a script, and the object's temps after it.
    struct CacheKey {
        uint32_t group;
        int16_t entry;
        std::array<int16_t, 3> arguments;
        bool operator==(const CacheKey &) const = default;
    };
    struct CachedAnswer {
        uint32_t answer = 0;
        uint8_t temps = 0; // a bit for each one to set again
        std::vector<int16_t> values;
    };
    static_assert(sizeof(CachedAnswer) == 0x14);

    struct StringHash {
        size_t operator()(const cRZString &text) const noexcept;
    };
    struct StringEqual {
        bool operator()(const cRZString &a, const cRZString &b) const noexcept { return a.mString == b.mString; }
    };
    struct ResourceKeyHash {
        size_t operator()(const cGZPersistResourceKey &key) const noexcept { return key.group + key.instance; }
    };
    struct ResourceKeyEqual {
        bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const noexcept
        {
            return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
        }
    };
    struct CacheKeyHash {
        size_t operator()(const CacheKey &key) const noexcept
        {
            return key.group + key.entry + key.arguments[0] + key.arguments[1] + key.arguments[2];
        }
    };
    template <class T> using ByName = std::unordered_map<cRZString, T, StringHash, StringEqual>;

    // UNKNOWN: the objects of mUnidentified10; Shutdown (0x4ef3d0) calls their slot 5 before releasing them.
    class UnidentifiedClient : public cIGZUnknown {
    public:
        virtual void UnidentifiedSlot3() = 0;
        virtual void UnidentifiedSlot4() = 0;
        virtual void UnidentifiedSlot5() = 0;
    };

    ResourceScript &FindResourceScript(uint16_t table, uint16_t entry, uint32_t group, bool isGlobal);
    // The objects' temps come back with a cached answer.
    uint32_t RunCached(const CacheKey &key, ResourceScript &script);

    uint32_t RunScript(const cIGZString &name, const cIGZString &text, bool *compiled); // 0x4ef2e0
    void ThrowOnError(int32_t status);                       // 0x4ed210
    void PushContext(const ScriptContext &context);          // 0x4ef0c0
    void PopContext();                                       // 0x4eedc0
    void UseLastContext(cIGZLua5Thread *thread);
    bool LoadScriptsFromSegment(cIGZPersistDBSegment *segment); // 0x4eee60
    void ResetGCThreshold();                                 // 0x4ede60
    void RunMessageScript(cIGZMessage2Standard *message);
    void ListScriptFiles(nTSSimulatorLua::ScriptPathList &paths, bool global) const;

    // UNKNOWN: +0x10 (nothing in the image adds to it; only Shutdown and the destructor touch it).
    ByName<cRZAutoRefCount<UnidentifiedClient>> mUnidentified10;
    ByName<ScriptFile> mScriptFiles;                                                                                  // +0x30
    std::unordered_map<cGZPersistResourceKey, ResourceScript, ResourceKeyHash, ResourceKeyEqual> mResourceScripts;    // +0x50
    std::unordered_map<CacheKey, CachedAnswer, CacheKeyHash> mCachedAnswers;                                          // +0x70
    bool mUnidentified90 = false; // UNKNOWN: +0x90 and +0x92 are cleared by the constructor and not read by this class
    bool mScriptsLoaded = false;                 // +0x91
    bool mUnidentified92 = false;
    bool mCacheEnabled = false;                  // +0x93
    std::deque<cRZString> mUnidentified94;       // UNKNOWN: +0x94: cleared by Shutdown (0x4ef3d0); nothing in the image adds to it
    ScriptContext *mContext = nullptr;           // +0xa8: the last of mContexts
    std::vector<ScriptContext> mContexts;        // +0xac: the first is nobody's
    MessageIdSet mMessageIds;                    // +0xb8
    cRZAutoRefCount<cIGZLua5> mLua;              // +0xc0
    uint32_t mGCThreshold;                       // +0xc4: kilobytes
};
static_assert(sizeof(cTSSimulatorLuaScriptParser) == 0xc8);
