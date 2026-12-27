#pragma once
#include "gz/cIGZLua5Thread.h"
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZLua5DebugServer;

// cIGZLua5 (iid 0x6b2811a6, 19 slots): a Lua interpreter, its threads and its error handler. Implemented by cGZLua5 (class id
// 0x4b2811aa), which is also the interpreter's main thread; RVAs are its bodies'.
//
// src/ui/cTSUICommandManager.h still declares partial views under these names (its own needs only); include one or the other.
class cIGZLua5 : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6b2811a6;

    // Open's flags: the libraries besides the base one.
    enum OpenFlags : uint32_t {
        kOpenIo = 0x02,
        kOpenString = 0x04,
        kOpenMath = 0x08,
        kOpenDebug = 0x10,
        kOpenTable = 0x20,
        kOpenLua4Compatibility = 0x40,
    };

    // CreateThread's flags. A script writes the first three as the letters of coroutine.create's second argument.
    enum ThreadFlags : uint32_t {
        kKeepWhenFinished = 0x1,       // "L": not destroyed when its function returns
        kOwnedByCreator = 0x10,        // "P": destroyed with the thread that created it, and by no other
        kResumableByCreatorOnly = 0x100, // "R"
    };

    virtual cIGZLua5Thread *GetMainThread() = 0;                                  // slot 3 (0xc774c0)
    virtual bool Open(uint32_t flags) = 0;                                        // slot 4 (0xc78b10)
    virtual bool Close() = 0;                                                     // slot 5 (0xc77690)
    // The function on the main thread's stack becomes a new thread's. Returns its id, or -1; `out` gets it counted.
    virtual int32_t CreateThread(cIGZLua5Thread **out, uint32_t flags, uint32_t classId) = 0; // slot 6 (0xc77800)
    virtual bool DestroyThread(int32_t threadId) = 0;                             // slot 7 (0xc778d0)
    // The arguments are on the main thread's stack; the results are left there and counted in `resultCount`, or dropped
    // when it is null.
    virtual bool ResumeThread(int32_t threadId, int32_t argumentCount, int32_t *resultCount) = 0; // slot 8 (0xc79430)
    virtual cIGZLua5Thread *GetThread(int32_t threadId) = 0;                      // slot 9 (0xc77e90)
    virtual int32_t GetGCCount() = 0;                                             // slot 10 (0xc77ba0): kilobytes
    virtual int32_t GetGCThreshold() = 0;                                         // slot 11 (0xc77be0)
    virtual void SetGCThreshold(int32_t kilobytes) = 0;                           // slot 12 (0xc79590)
    virtual void SetErrorHandler(GZLua5ErrorHandler handler, bool useDefaultForNull) = 0; // slot 13 (0xc79520)
    virtual GZLua5ErrorHandler GetErrorHandler() = 0;                             // slot 14 (0x1674c0)
    virtual bool StartDebugging(uint32_t options, const char *serverLibrary) = 0; // slot 15 (0xc77fb0)
    virtual bool StopDebugging() = 0;                                             // slot 16 (0xc79810)
    virtual cIGZLua5DebugServer *GetDebugServer() = 0;                            // slot 17 (0x46390)
    virtual void BreakIntoDebugger() = 0;                                         // slot 18 (0xc78b00)
};
