#pragma once
// Shared by tests/ts_product_pattern_terrain.cpp and tests/ts_product_pattern_terrain_parsers.cpp: the products known by a name
// (ts/cTSProductPatternTerrain.h) as either side builds them, and readable dumps of their members. The ways of working are those
// of tests/ts_product_partition.h.
#include "ts_product_partition.h"

#include "ts/cTSProductPatternTerrain.h"

namespace namefx {

using namespace prodfx;
using nTSCatalogProducts::cITSProductTerrainPaint;
using partfx::Code;
using partfx::DumpFaces;
using partfx::kUnknownIid;
using partfx::MembersAt;

// A type of its own, so that the functions below are the better match beside those partfx has for its products.
struct ProductClass : partfx::ProductClass {};

// The virtual bases end the object: cIGZUnknown's table, then a vtordisp word, a table and a virtual base table pointer each.
template <class T>
ProductClass Describe(const char *name, uint32_t constructor, uint32_t destructor, const uint8_t *ourConstructor,
                      const uint8_t *ourDestructor, uint32_t iid)
{
    constexpr size_t kLast = T::kSize - 8;
    return {{name,
             constructor,
             destructor,
             ourConstructor,
             ourDestructor,
             T::kSize,
             T::kPrimaryVTable,
             {{kUnknownIid, kLast - 0x20, T::kRootVTable, 0},
              {cITSProduct::kIid, kLast - 0x18, T::kProductVTable, 2},
              {cITSProductStringID::kIid, kLast - 0xc, T::kStringIdVTable, 3},
              {iid, kLast, T::kOwnVTable, 4}}}};
}

inline const ProductClass kStringId{{"cTSProductStringID",
                                     0xc1f3e4,
                                     0xc1f4ce,
                                     &AN_cTSProductStringID_Constructor,
                                     &AN_cTSProductStringID_Destructor,
                                     cTSProductStringID::kSize,
                                     cTSProductStringID::kPrimaryVTable,
                                     {{kUnknownIid, 0x144, cTSProductStringID::kRootVTable, 0},
                                      {cITSProduct::kIid, 0x14c, cTSProductStringID::kProductVTable, 2},
                                      {cITSProductStringID::kIid, 0x158, cTSProductStringID::kStringIdVTable, 3}}}};
inline const ProductClass kPattern =
    Describe<cTSProductPattern>("cTSProductPattern", 0xc14c5e, 0xc14d90, &AN_cTSProductPattern_Constructor,
                                &AN_cTSProductPattern_Destructor, cITSProductPattern::kIid);
inline const ProductClass kPaint =
    Describe<cTSProductTerrainPaint>("cTSProductTerrainPaint", 0xc1607d, 0xc16199, &AN_cTSProductTerrainPaint_Constructor,
                                     &AN_cTSProductTerrainPaint_Destructor, cITSProductTerrainPaint::kIid);
inline const ProductClass kBrush =
    Describe<cTSProductTerrainSculptBrush>("cTSProductTerrainSculptBrush", 0xc20cd5, 0xc20e00, &AN_cTSProductTerrainSculptBrush_Constructor,
                                           &AN_cTSProductTerrainSculptBrush_Destructor, cITSProductTerrainSculptBrush::kIid);

// A brush's profile texture, which the original's constructor leaves as the memory was, made the 0 ours starts with.
constexpr size_t kProfileTexture = 0x140;
inline void SettleProfileTexture(const ProductClass &c, void *object)
{
    if (&c == &kBrush) std::memset(static_cast<uint8_t *>(object) + kProfileTexture, 0, 4);
}

// A new object of the class on junk memory, as the most derived, with no reference yet. The original's brush is given the profile
// texture ours starts with, after a look that its constructor did leave it (0xc20cd5: the word is not written between 0xc20d50
// and 0xc20de0).
inline cTSProductStringID *Build(difftest::Context &ctx, const ProductClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    if (&c == &kBrush && side == vtpair::Side::Original) {
        if (vtpair::WordAt(memory, kProfileTexture) != 0xc9c9c9c9) ctx.Fail("the original's constructor did write the profile texture");
        SettleProfileTexture(c, memory);
    }
    return static_cast<cTSProductStringID *>(memory);
}

// The object an interface QueryInterface answered belongs to.
inline cTSProductStringID *ObjectOf(const ProductClass &c, uint32_t iid, void *interfacePointer)
{
    for (const partfx::Face &face : c.faces) {
        if (face.iid == iid) return reinterpret_cast<cTSProductStringID *>(static_cast<uint8_t *>(interfacePointer) - face.offset);
    }
    return nullptr;
}

// ---- dumps ----

// The members after cTSProduct's as they lie in memory, whichever side built them.
struct StringIdMembers {
    cRZString id, defaultId;
    uint8_t hasDefault, pad[3];
};
struct PatternMembers {
    uint32_t type;
    cRZString material, surface;
    uint32_t routingCost; // the float's bits, as the others here
    cRZString fileName;
};
struct PaintMembers {
    cRZString soundSuffix;
    uint32_t brushWidth;
    uint8_t flags;
};
struct BrushMembers {
    uint32_t profileTexture;
    cRZString operation, cursor;
    uint32_t width, strength;
};
constexpr size_t kIdMembers = 0xfc, kOwnMembers = 0x140;
static_assert(sizeof(StringIdMembers) == kOwnMembers - kIdMembers && offsetof(PatternMembers, routingCost) == 0x44 &&
              offsetof(PaintMembers, flags) == 0x24 && offsetof(BrushMembers, width) == 0x44);

inline void DumpMembers(Log &log, const ProductClass &c, const void *object)
{
    DumpProductMembers(log, object);
    const auto &ids = MembersAt<StringIdMembers>(object, kIdMembers);
    log.push_back("id " + TextOf(ids.id) + " default " + TextOf(ids.defaultId) + Format(" has %u", ids.hasDefault));
    if (&c == &kPattern) {
        const auto &pattern = MembersAt<PatternMembers>(object, kOwnMembers);
        log.push_back(Format("type %x cost %x ", pattern.type, pattern.routingCost) + TextOf(pattern.material) + TextOf(pattern.surface) +
                      TextOf(pattern.fileName));
    } else if (&c == &kPaint) {
        const auto &paint = MembersAt<PaintMembers>(object, kOwnMembers);
        log.push_back(Format("width %x flags %x ", paint.brushWidth, paint.flags) + TextOf(paint.soundSuffix));
    } else if (&c == &kBrush) {
        const auto &brush = MembersAt<BrushMembers>(object, kOwnMembers);
        log.push_back(Format("texture %x width %x strength %x ", brush.profileTexture, brush.width, brush.strength) + TextOf(brush.operation) +
                      TextOf(brush.cursor));
    }
}

} // namespace namefx
