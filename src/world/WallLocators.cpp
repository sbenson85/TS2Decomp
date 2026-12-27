// The wall locators' speed-built helper (src/world/WallLocators.h).
#include "world/WallLocators.h"

namespace nTSRoofModule {

bool tArea::Contains(const float (&point)[2]) const
{
    return !(left > point[0]) && !(top > point[1]) && !(point[0] > right) && !(point[1] > bottom);
}

} // namespace nTSRoofModule
