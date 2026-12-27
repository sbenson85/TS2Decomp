#include "sg/cPagodaGableRoof.h"

namespace nTSSG {

static_assert(sizeof(cPagodaGableRoof) == 0x64);

cPagodaGableRoof::cPagodaGableRoof(uint32_t id, const nTSWorld::tRoofCorner &first,
                                   const nTSWorld::tRoofCorner &second, uint8_t)
    : cGableRoof(id, first, second, 1, 0x11) {}

cPagodaGableRoof::~cPagodaGableRoof() { ClearParts(); }

} // namespace nTSSG
