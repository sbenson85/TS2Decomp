#pragma once
#include "gz/cGZLua5Thread.h"
#include "gz/cGZLua5ThreadTable.h"
#include "gz/cIGZLua5.h"
#include "gz/cIGZLua5DebugServer.h"
#include "gz/cRZAutoRefCount.h"

#include <cstddef>
#include <cstdint>

namespace nGZLua5 {

// 0xc79e10: the error handler a cGZLua5 starts with. It writes a report of the error for nobody: the shipped game builds the
// text and drops it.
void __cdecl DefaultErrorHandler(cIGZLua5Thread *thread, int32_t errorCode, const char *message);

// 0xc87e80, 0xc87ea0: the C heap as Lua's allocation functions, which are also told the block's size. The library we link calls
// realloc and free itself, so only the debug server is given these.
void *__cdecl Reallocate(void *block, size_t oldSize, size_t newSize);
void __cdecl Free(void *block, size_t oldSize);

} // namespace nGZLua5

// cGZLua5 (class id 0x4b2811aa, 0x64 bytes): a Lua interpreter that is also its main thread's object. RVAs are 1.18.0.187; the
// slots' are in cIGZLua5.h.
//
//   +0x00 cIGZLua5 (game vtable 0xea080c, 19 slots)    +0x04 the vbptr (vbtable 0xea0a08)
//   +0x08 .. +0x40 the members below                   +0x44 the vtordisp
//   +0x48 cGZLua5Thread, the virtual base (vtable 0xea085c, 6 slots) and its cIGZLua5Thread face at +0x50 (0xea0878, 100 slots)
//
// A closed interpreter is counted by its clients only. An open one also counts itself (its thread's mLua5, the thread table's,
// and its state's count of the thread object), so it lives until Close whatever they release.
class cGZLua5 : public cIGZLua5, public virtual cGZLua5Thread {
public:
    static constexpr uint32_t kClsid = 0x4b2811aa;
    static constexpr uint32_t kOriginalVTable = 0xea080c;
    static constexpr uint32_t kOriginalUnknownVTable = 0xea085c;
    static constexpr uint32_t kOriginalThreadVTable = 0xea0878;
    static const void *OwnVTable(); // our vtables (tests)
    static const void *OwnUnknownVTable();
    static const void *OwnThreadVTable();

    cGZLua5();           // 0xc771c0
    ~cGZLua5() noexcept override; // the virtual base's slot 3, the deleting destructor 0xc772b0

    // 0xc76d30: the COM director's factory. A new object queried for `iid`.
    static bool __cdecl Create(uint32_t iid, void **out);

    // cIGZUnknown, on the three faces.
    bool QueryInterface(uint32_t iid, void **out) override; // 0xc79050
    uint32_t AddRef() override;                             // 0xc774a0
    uint32_t Release() override;                            // 0xc79370

    // cIGZLua5.
    cIGZLua5Thread *GetMainThread() override;
    bool Open(uint32_t flags) override;
    bool Close() override;
    int32_t CreateThread(cIGZLua5Thread **out, uint32_t flags, uint32_t classId) override;
    bool DestroyThread(int32_t threadId) override;
    bool ResumeThread(int32_t threadId, int32_t argumentCount, int32_t *resultCount) override;
    cIGZLua5Thread *GetThread(int32_t threadId) override;
    int32_t GetGCCount() override;
    int32_t GetGCThreshold() override;
    void SetGCThreshold(int32_t kilobytes) override;
    void SetErrorHandler(GZLua5ErrorHandler handler, bool useDefaultForNull) override;
    GZLua5ErrorHandler GetErrorHandler() override;
    bool StartDebugging(uint32_t options, const char *serverLibrary) override;
    bool StopDebugging() override;
    cIGZLua5DebugServer *GetDebugServer() override;
    void BreakIntoDebugger() override;

    cGZLua5ThreadTable &GetThreadTable() { return mThreadTable; }

private:
    cRZAutoRefCount<cIGZLua5DebugServer> mDebugServer;                 // +0x08
    cGZLua5ThreadTable mThreadTable;                                   // +0x0c
    GZLua5ErrorHandler mErrorHandler = nGZLua5::DefaultErrorHandler;   // +0x40
};
static_assert(sizeof(cGZLua5) == 0x64);
