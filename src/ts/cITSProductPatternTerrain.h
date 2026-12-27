#pragma once
// The interfaces of the catalogue's products known by a name: floor and wall patterns, terrain paints and the brushes that
// sculpt terrain. RVAs are 1.18.0.187; the ones beside a slot are the bodies of the class that has the state
// (ts/cTSProductPatternTerrain.h). Every interface is a virtual base of what derives from it.
#include "ts/cITSProduct.h"

#include <cstdint>

// cITSProductStringID (5 slots of its own): a product known by a name, and optionally the name of the product to use where
// this one is not installed. The counterpart of cITSProduct32BitGUID.
class cITSProductStringID : public virtual cITSProduct {
public:
    static constexpr uint32_t kIid = 0x0ce2cfdd;

    // 0xc14c37 (ret 4, the most-derived flag): out of line, as every interface's here.
    cITSProductStringID();

    virtual void SetStringId(const char *id) = 0;        // 0 (0xc1f7a7)
    virtual void SetDefaultStringId(const char *id) = 0; // 1 (0xc1f801)
    virtual const char *GetStringId() = 0;               // 2 (0xc1f691)
    virtual const char *GetDefaultStringId() = 0;        // 3 (0xc1f6cd)
    virtual bool HasDefaultStringId() = 0;               // 4 (0x9e6df0)
};

// What a pattern covers.
enum class PatternType : uint32_t {
    None = 0,
    Floor = 1,
    Wall = 2,
};

// cITSProductPattern (12 slots of its own).
class cITSProductPattern : public virtual cITSProductStringID {
public:
    static constexpr uint32_t kIid = 0xe9da450e;

    cITSProductPattern(); // 0xc14c02

    virtual void SetPatternType(PatternType type) = 0;     // 0  (0x9d70f0)
    virtual void SetPatternName(const char *name) = 0;     // 1  (0xc15146)
    virtual void SetMaterialName(const char *name) = 0;    // 2  (0xc15115)
    virtual void SetSurfaceType(const char *type) = 0;     // 3  (0xc151d7)
    virtual void SetRoutingCost(float cost) = 0;           // 4  (0x33f6c0)
    virtual void SetPatternFileName(const char *name) = 0; // 5  (0xc151a7): a packaged pattern's "filename" property
    virtual PatternType GetPatternType() = 0;              // 6  (0x9d6c20)
    virtual const char *GetPatternName() = 0;              // 7  (0xc14fc6)
    virtual const char *GetMaterialName() = 0;             // 8  (0xc14fb3)
    virtual const char *GetSurfaceType() = 0;              // 9  (0xc15233)
    virtual float GetRoutingCost() = 0;                    // 10 (0xa27ce0)
    virtual const char *GetPatternFileName() = 0;          // 11 (0xc15215): what the catalogue sorts patterns by
};

// What there is to know about a terrain paint, one bit each.
namespace TerrainPaintFlag {
constexpr uint8_t kWildSurfaceType = 1;
constexpr uint8_t kHasSoundSuffix = 2;
} // namespace TerrainPaintFlag

// In a namespace of its own because ts/cITSCatalogProduct.h has a partial view of this interface under the same name, which
// the terrain and the build tools still use: one program cannot have both as ::cITSProductTerrainPaint.
namespace nTSCatalogProducts {

// cITSProductTerrainPaint (8 slots of its own).
class cITSProductTerrainPaint : public virtual cITSProductStringID {
public:
    static constexpr uint32_t kIid = 0x8b8d69b7;

    cITSProductTerrainPaint(); // 0xc16048

    virtual void SetName(const char *name) = 0;          // 0 (0xc16452)
    virtual void SetSoundSuffix(const char *suffix) = 0; // 1 (0xc164c4)
    virtual void SetBrushWidth(float width) = 0;         // 2 (0x9e1740)
    virtual void SetFlags(uint8_t flags) = 0;            // 3 (0xc16486): adds them to the ones set
    virtual const char *GetName() = 0;                   // 4 (0xc16332)
    virtual const char *GetSoundSuffix() = 0;            // 5 (0xc164f5): null without kHasSoundSuffix
    virtual float GetBrushWidth() = 0;                   // 6 (0x9e1780)
    virtual bool TestFlags(uint8_t mask) = 0;            // 7 (0xc162f1): any of them
};

} // namespace nTSCatalogProducts

// cITSProductTerrainSculptBrush (12 slots of its own).
class cITSProductTerrainSculptBrush : public virtual cITSProductStringID {
public:
    static constexpr uint32_t kIid = 0x8b968389;

    cITSProductTerrainSculptBrush(); // 0xc20ca0

    virtual void SetName(const char *name) = 0;          // 0  (0xc21121)
    virtual void SetProfileTextureId(uint32_t id) = 0;   // 1  (0x9ee960)
    virtual void SetOperationName(const char *name) = 0; // 2  (0xc2114d)
    virtual void SetCursorName(const char *name) = 0;    // 3  (0xc164c4)
    virtual void SetWidth(float width) = 0;              // 4  (0x9e1740)
    virtual void SetStrength(float strength) = 0;        // 5  (0xa103c0)
    virtual const char *GetName() = 0;                   // 6  (0xc20fc2)
    virtual uint32_t GetProfileTextureId() = 0;          // 7  (0x9edf30)
    virtual const char *GetOperationName() = 0;          // 8  (0xc20fef)
    virtual const char *GetCursorName() = 0;             // 9  (0xc1f39c)
    virtual float GetWidth() = 0;                        // 10 (0x9e1780)
    virtual float GetStrength() = 0;                     // 11 (0xa101c0)
};
