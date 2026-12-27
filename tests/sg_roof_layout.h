#pragma once

#include "hook/SGRoofCode.h"
#include "vt_pairs.h"
#include "difftest.h"
#include "sg/cDiagonalGableRoof.h"
#include "sg/cPagodaGableRoof.h"
#include "sg/cHalfGableRoof.h"
#include "sg/cHippedRoof.h"
#include "sg/cRoundRoof.h"
#include "sg/SquareSnowRoofTypes.h"

namespace sgroof {

struct Table { uint32_t offset, rva; };

template <class Roof> struct Layout;

#define SG_ROOF(name, primary, type, object, size)                                                                    \
    template <> struct Layout<nTSSG::name> {                                                                           \
        static constexpr Table tables[] = {{0, primary}, {0x14, type}, {0x1c, object}};                                 \
    };
#include "sg_roof_tables.inc"
#undef SG_ROOF

template <class Roof> void CheckTables(difftest::Context &ctx, uint8_t *block, int side)
{
    static_assert(sizeof(Roof) == Roof::kSize);
    static_assert(offsetof(Roof, mMeshBuilder) == 8 && offsetof(Roof, mShape) == 12 && offsetof(Roof, mGeometryNode) == 16);
    static_assert(offsetof(Roof, mRoofId) == 0x20 && offsetof(Roof, mHeights) == 0x54);
    Roof *roof = reinterpret_cast<Roof *>(block);
    if (static_cast<nTSSG::cBaseSGRoof *>(roof) != static_cast<void *>(block) ||
        static_cast<nTSWorld::cBaseRoofType *>(roof) != static_cast<void *>(block + 0x14) ||
        static_cast<nTSWorld::tRoofObject *>(roof) != static_cast<void *>(block + 0x1c))
        ctx.Fail("roof base offsets for %x", Roof::kVTable);
    const auto expected = side ? vtpair::Side::Ours : vtpair::Side::Original;
    for (const Table &pair : Layout<Roof>::tables) {
        uint32_t word;
        std::memcpy(&word, block + pair.offset, 4);
        if (!vtpair::IsTableOf(word, expected, pair.rva))
            ctx.Fail("roof table %x +%x: got %x, side %d", Roof::kVTable, pair.offset, word, side);
    }
}

} // namespace sgroof
