#pragma once
#include "gz/cIGZFrameWork.h"
#include "ts/cITSGlobals.h"

#include <cstdint>

class cITSRouteManager;

// The framework getter, the TS globals singleton (0x20ddfb) and the code they use. The framework is held in game global
// 0x10c9378 (getter 0x1427b5, reached through the thunk at 0x14323f); the globals are asked of it through its
// GetSystemService (slot 5) with the cTSGlobals service id and the cITSGlobals iid. RVAs are 1.18.0.187.

// 0x1427b5 (__cdecl, no arguments): the framework, game global 0x10c9378 (the static cCTGFramework WinMain builds;
// src/gz/cIGZFrameWork.h). Null before it is built.
cIGZFrameWork *RZFramework();

// The local reference in 0x20ddfb. It has no destructor: 0x1cbd79 releases it explicitly.
struct ScopedRef {
    void *mObject;

    // 0x20dc91 (__thiscall): sets mObject to null, then asks the framework for the TS globals through
    // GetSystemService (slot 5; identifiers 0x7a3e667d, 0x7a3e566d, output mObject). Returns this.
    ScopedRef *AcquireFromService();

    // 0x20dcb6 (__thiscall, no arguments, ret 0): as AcquireFromService with identifiers 0xe92db716 / 0x292db38c
    // (rz/StaticGetters2.cpp). Returns this.
    ScopedRef *AcquireServiceRefB();

    // 0x20dd00 (__thiscall, no arguments, ret 0): the same with identifiers 0xdae3783f / 0xdae3783e. Returns this.
    ScopedRef *AcquireServiceRefC();

    // 0x20dd25 (__thiscall, no arguments, ret 0): the same with identifiers 0x1835d96f / 0x6834ba24 (the painting
    // service, cTSUIPaintingService::kServiceId). Returns this.
    ScopedRef *AcquirePaintingServiceRef();

    // 0x20dd4a (__thiscall, no arguments, ret 0): the same with identifiers 0x0bd09b0b / 0xebd09b07 (the UI service
    // manager, cITSUIServiceManager). Returns this.
    ScopedRef *AcquireUIServiceManagerRef();

    // 0x20dc6c (__thiscall, no arguments, ret 0): as AcquireFromService with identifiers 0xe5074b6b / 0x25074b4d (the
    // scene graph system, nGZSceneGraph::cISceneGraphSystem). Returns this.
    ScopedRef *AcquireSceneGraphSystemRef();

    // 0x20db44 (__thiscall, no arguments, ret 0): as AcquireFromService with identifiers 0x441e5070 / 0x54b7d5
    // (cIGZLanguageManager). Returns this.
    ScopedRef *AcquireLanguageManagerRef();

    // 0x20dafa (__thiscall, no arguments, ret 0): as AcquireFromService with identifiers 0x2073215d / 0xe0203660 (the
    // file system, cIGZFileSystem; app/FileSystemService.cpp), but null when there is no framework.
    ScopedRef *AcquireFileSystemRef();

    // 0x1cbd79 (__thiscall): if mObject is non-null, calls its Release (slot 2). Exceptions from
    // Release propagate. mObject is not cleared.
    void ReleaseObject();
};

static_assert(sizeof(ScopedRef) == 4, "ScopedRef layout");

// 0x20ddfb (__cdecl, no arguments): the TS globals (cTSGlobals, src/ts/cITSGlobals.h), cached in game global 0x10cc288.
// When the cache is null, the object is acquired from the framework (service id 0x7a3e667d, cITSGlobals iid 0x7a3e566d),
// stored there, and the local reference is released (the stored pointer is not kept alive by it).
cITSGlobals *TSGlobals();

// 0x20dee0 (__cdecl, no arguments): the TS globals' route manager, cached in game global 0x10cc2b8 once there is one.
cITSRouteManager *CachedRouteManager();

// 0x20ddbf (__cdecl, no arguments): the TS globals' catalog (cITSGlobals::GetCatalog, slot 16), cached in game global
// 0x10cc2d4 once non-null.
__declspec(noinline) cITSCatalog *__cdecl GetCachedCatalog();
