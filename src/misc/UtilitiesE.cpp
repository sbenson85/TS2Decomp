#include "misc/UtilitiesE.h"

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "sg/cMaterialManager.h"
#include "ifaces/cISceneGraphSystem.h"
#include "ifaces/cISceneGraphSystemPrivate.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cMaterialParser.h"

TS2_OWNED_STATIC(nGZSceneGraph::cIMaterialManager *, 10f8fcc); // cache of 0xae8900 (zero until the first call)
TS2_OWNED_STATIC(nGZSceneGraph::cIMaterialParser *, 10f8fd0);          // cache of 0xae8980 (zero until the first call)

namespace {

constexpr uint32_t kCachedFirstId = 0xe5074b6b; // first parameter of the query (pushed last)
constexpr uint32_t kCachedSecondId = 0x25074b4d;

} // namespace

nTSLua::cTSLuaWrapper::~cTSLuaWrapper() {}

nGZSceneGraph::cIMaterialManager *GetCachedQueriedObject()
{
    nGZSceneGraph::cIMaterialManager *&cache = ts2_rva_10f8fcc;
    if (cache != nullptr) return cache;

    ScopedRef holder{nullptr};
    cIGZFrameWork *service = RZFramework();
    if (service) {
        // The query takes its first identifier as the first parameter: the original pushes the
        // holder, then the second identifier, then the first.
        // ORIGINAL-BUG: 0xae8900: when the query or slot 5 throws, the holder is not released (its reference leaks). The
        // frame has an unwind state, but it does not call ScopedRef::ReleaseObject.
        service->GetSystemService(kCachedFirstId, kCachedSecondId, &holder.mObject);
    }
    // With no service the holder stays null and the call below faults, as the original does.
    cache = static_cast<nGZSceneGraph::cIMaterialManager *>(
        As<ifaces::cISceneGraphSystemPrivate>(holder.mObject)->GetMaterialManager());
    holder.ReleaseObject();
    return cache;
}

nGZSceneGraph::cIMaterialParser *GetMaterialParserCached()
{
    nGZSceneGraph::cIMaterialParser *&cache = ts2_rva_10f8fd0;
    if (cache != nullptr) return cache;

    ScopedRef holder{nullptr};
    cIGZFrameWork *service = RZFramework();
    if (service) {
        // ORIGINAL-BUG: 0xae8980: when the query or slot 11 throws, the holder is not released.
        service->GetSystemService(kCachedFirstId, kCachedSecondId, &holder.mObject);
    }
    // With no service the holder stays null and the call below faults, as the original does.
    cache = static_cast<nGZSceneGraph::cIMaterialParser *>(As<ifaces::cISceneGraphSystem>(holder.mObject)->GetMaterialParser());
    holder.ReleaseObject();
    return cache;
}

bool PostWindowMessage(cIGZWin *window, const cIGZWinMgr::WinMessage *message)
{
    if (window == nullptr) return false;
    cIGZWinMgr *const manager = As<cIGZWinMgr>(window->GetWinMgr());
    if (manager == nullptr) return false;
    manager->PostWinMessageStruct(window, message);
    return true;
}

bool PostWindowMessageWords(cIGZWin *window, uint32_t id, uint32_t a, uint32_t b, uint32_t c)
{
    const cIGZWinMgr::WinMessage message = {id, a, b, c};
    return PostWindowMessage(window, &message);
}
