// nTSSG::cTSSGSystem: slots 84 and 85, importing a SimCity 4 city file (lane JD). See src/sg/cTSSGSystem.h.
#include "sg/cTSSGSystem.h"
#include "sg/cSC4Importer.h"

#include "sg/SGLocalString.h"
#include "ts/nTSSGNHoodOccupantManager.h"

#include <cstdint>

namespace {

bool OpenPath(nTSSG::cSC4Importer *reader, const char *path)
{
    nTSSG::SGLocalString name(path);
    return reader->Open(name.value.AsInterface(), 0);
}

} // namespace

namespace nTSSG {

void cTSSGSystem::LoadDataFile(const char *path)
{
    cSC4Importer reader;
    if (!OpenPath(&reader, path)) return;
    if (auto *occupants = static_cast<cINHoodOccupantManager *>(GetNHoodOccupants())) occupants->ClearDirty();
    reader.AcquireNeighborhoodRefs();
    reader.LoadTerrain();
    SC4NetworkTileList roads;
    reader.LoadNetworkTiles(&roads);
    reader.PlaceRoads(&roads);
    SC4ModelNetworkTileList modelRoads;
    reader.LoadModelNetworkTiles(&modelRoads);
    reader.PlaceModelRoads(&modelRoads);
    reader.LoadFlora();
}

int32_t cTSSGSystem::CheckDataFile(const char *path)
{
    cSC4Importer reader;
    if (!OpenPath(&reader, path)) return 2;
    return reader.IsCurrent() ? -1 : 1;
}

} // namespace nTSSG
