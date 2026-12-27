#include "world/WorldSupportChange.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZMessageServer.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "world/WorldMessageData.h"
#include "world/WorldTileMath.h"
#include "world/cWorldDB.h"

namespace nTSWorld {

namespace {

constexpr uint32_t kMsgSupportAdded = 0x6c7063af;
constexpr uint32_t kMsgSupportRemoved = 0x2c706877;
constexpr uint8_t kAllSegments = 0xf;
constexpr int32_t kNoObject = -1;

cIWorldDB *WorldDB() { return static_cast<cIWorldDB *>(GetWorldDB()); }

} // namespace

void __stdcall PostObjectSupportChange(ifaces::cTSObject *supporter, const WorldPoint *position, bool added)
{
    if (!supporter || !supporter->IsKind5Object()) return;
    if (!WorldDB()->IsInWorldPoint(position)) return;

    // ORIGINAL-BUG (0x5416a0): the original allocates with RZMemory::Malloc and skips the constructor when that returns null,
    // but calls SetType on the null message all the same. Ours does not reproduce it: plain new throws when memory runs out.
    const cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(added ? kMsgSupportAdded : kMsgSupportRemoved);

    worldmath::TileQuadrant tile;
    worldmath::PositionToTileQuadrant(&tile, reinterpret_cast<const float *>(position));
    const int32_t objectId = added ? kNoObject : static_cast<int16_t>(supporter->GetObjectId());
    const cRZAutoRefCount<cSupportChanged> change(new cSupportChanged(added, cSupportChanged::kObject, tile.x, tile.y,
                                                                      tile.level + 1, kAllSegments, objectId));
    message->SetIGZUnknown(change.Get());
    As<ifaces::cIGZMessageServer>(GetCachedMessageServer())->MessageSend(message.Get());
}

} // namespace nTSWorld
