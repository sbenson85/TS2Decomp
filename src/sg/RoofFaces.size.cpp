// The scene graph system's cached getters of the roofs' callees (lane 261116i, row LT3e2; src/sg/RoofFaces.h). Size
// profile (both originals are /O1).
#include "sg/RoofFaces.h"

#include "game/game.h"
#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h" // ScopedRef
#include "sg/SgSystemService.h"  // SgSystemRef
#include "ifaces/cITSSGSystem.h"

namespace nTSSG {

void *GetCachedSgSystem()
{
    void **cell = &ts2_rva_10cc29c;
    if (*cell == nullptr) {
        SgSystemRef held;
        *cell = held.Acquire()->mObject;
        // The original's local is released by 0x1cbd79 (ScopedRef::ReleaseObject, exceptions propagate).
        held.ReleaseObject();
    }
    return *cell;
}

void *GetCachedLevelService()
{
    void **cell = &ts2_rva_10cc2b4;
    if (*cell == nullptr) // receiver: nTSSG::cTSSGSystem; its scene manager is the level service
        *cell = As<ifaces::cITSSGSystem>(GetCachedSgSystem())->GetSceneManager();
    return *cell;
}

} // namespace nTSSG
