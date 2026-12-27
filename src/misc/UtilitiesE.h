#pragma once
#include "gz/cGZWinMgrW32.h" // cIGZWinMgr::WinMessage

#include <cstdint>

#include "rz/cRZRefCount.h"

class cIGZWin;
namespace nGZSceneGraph {
class cIMaterialManager;
class cIMaterialParser;
} // namespace nGZSceneGraph

// Helpers of the UtilitiesE group. RVAs are 1.18.0.187.

namespace nTSLua {

// The common base of the Lua-visible wrappers (vtable 0xe88584; 0xb65870 is its deleting wrapper). It adds no members
// to cRZUnknown that its destructor touches.
class cTSLuaWrapper : public cRZUnknown {
public:
    // 0xb65860: the vtable, then cRZUnknown's destructor (0x1b9096).
    ~cTSLuaWrapper() override;
};
static_assert(sizeof(cTSLuaWrapper) == sizeof(cRZUnknown), "cTSLuaWrapper layout");

} // namespace nTSLua

struct cTSLuaWrapperAdapters {
    static void __fastcall Destruct(nTSLua::cTSLuaWrapper *self, void *) { self->nTSLua::cTSLuaWrapper::~cTSLuaWrapper(); }
};

// 0xae8900 (__cdecl): the scene graph system's material manager, cached in game global 0x10f8fcc. When the cache is
// null, the framework (RZFramework) is asked for the system service {0xe5074b6b, 0x25074b4d}, which gives the manager.
// With no framework the original dereferences a null holder; so does this.
nGZSceneGraph::cIMaterialManager *GetCachedQueriedObject();
// 0xae8980: the same query, cached in 0x10f8fd0, giving the system's material parser (also the expression-function
// registry).
nGZSceneGraph::cIMaterialParser *GetMaterialParserCached();

// 0xb6dfb0 (__cdecl): posts *message to window through its window manager. False when there is no window or the window
// has no manager. The original sets only al.
bool PostWindowMessage(cIGZWin *window, const cIGZWinMgr::WinMessage *message);

// 0xb6dfe0 (__cdecl): PostWindowMessage with the message's four words as arguments.
bool PostWindowMessageWords(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c);
