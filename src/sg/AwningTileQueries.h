#pragma once
// Shared awning types (the lot imposter, the awning geometry node, and the manager).
#include "game/vtable.h"
#include "world/WorldLotQueries.h"

#include <cstdint>

namespace nTSWorld {
struct WorldTile;
class cIWorldDB;
} // namespace nTSWorld

namespace nTSSG {

// The catalog's awning as FindAwningByKey answers it: the product's cITSProductAwning face (RTTI 0x10c6310; the
// cTSProductAwning subobject at +0x2b0, 27 slots). Only the two slots used are declared.
class cITSProductAwning : public vtable_detail::Pad<25> {
public:
    // 25 (0xc242dd, ret 4): the model name of shape kind `kind`, null when that name is empty.
    virtual const char *GetModelName(int32_t kind) = 0;
    // 26 (vtordisp thunk 0xc1520d): the pole model name.
    virtual const char *GetPoleModelName() = 0;
};

constexpr float kHalfPi = 1.5707964f; // 0xda20ec: an awning's turns count in these (two turns each)

// Awning shape kinds (the first answer of AwningKindAndTurns).
enum AwningKind : int32_t {
    kAwningWithPoles5 = 5,
    kAwningWithPoles8 = 8,
    kAwningEdged = 9,
    kAwningEdgedWithPoles = 10, // an edged awning whose tile has pole points
    kAwningPole = 11,
};

// A tile's pole points (12-byte LayerVertex points) in an allocator-service vector.
using EdgePoints = worldlot::LayerVertexVector;

} // namespace nTSSG
