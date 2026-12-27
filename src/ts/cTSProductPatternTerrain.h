#pragma once
// The catalogue's products known by a name: floor and wall patterns, terrain paints and terrain sculpting brushes, and the
// base class they share. The scripts' parsers (ts/cTSProductPatternTerrainParser.h) build and fill them in; for patterns that
// come in packages the catalogue does. RVAs are 1.18.0.187.
//
// The compiler's layout and tables are the original's; as in ts/cTSProduct.h the interfaces are virtual bases, so each
// class has them behind its own members. A slot's RVA is beside its interface's declaration
// (ts/cITSProductPatternTerrain.h).
#include "rz/cRZString.h"
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSProduct.h"

#include <cstddef>
#include <cstdint>

// 0x160 bytes; vbtable 0xe96180 at +4. The counterpart of cTSProduct32BitGUID. Ids are kept in lower case; the key text is
// the id as it was given.
class cTSProductStringID : public cTSProduct, public virtual cITSProductStringID {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe960b0;  // 6 slots
    static constexpr uint32_t kRootVTable = 0xe960cc;     // at +0x144, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe960dc;  // at +0x14c, cITSProduct
    static constexpr uint32_t kStringIdVTable = 0xe9616c; // at +0x158, cITSProductStringID
    static constexpr size_t kSize = 0x160;

    cTSProductStringID();           // 0xc1f3e4
    ~cTSProductStringID() override; // 0xc1f55f (the body 0xc1f4ce)

    using cTSProduct::CopyTo;
    // Primary slot 5 (0xc1f5de): cTSProduct's copy, then the id, and the default id when there is one.
    virtual void CopyTo(cTSProductStringID *target);

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc1f6dd

    void SetStringId(const char *id) override;
    void SetDefaultStringId(const char *id) override;
    const char *GetStringId() override;
    const char *GetDefaultStringId() override;
    bool HasDefaultStringId() override;

private:
    friend struct cTSProductPatternTerrainLayout;

    cRZString mStringId;              // +0xfc
    cRZString mDefaultStringId;       // +0x11c
    bool mHasDefaultStringId = false; // +0x13c
};

// 0x1d4 bytes; vbtable 0xe92348 at +4. A pattern's name is its product's id. Names are kept in lower case.
class cTSProductPattern : public cTSProductStringID, public virtual cITSProductPattern {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe92244;  // 6 slots
    static constexpr uint32_t kRootVTable = 0xe92260;     // at +0x1ac
    static constexpr uint32_t kProductVTable = 0xe92270;  // at +0x1b4
    static constexpr uint32_t kStringIdVTable = 0xe92300; // at +0x1c0
    static constexpr uint32_t kOwnVTable = 0xe92318;      // at +0x1cc, cITSProductPattern
    static constexpr size_t kSize = 0x1d4;

    // 0xc14f1b: a new pattern, for the game's class factory (class 0x2ac90e94).
    static cIGZUnknown *__cdecl Create();

    cTSProductPattern();           // 0xc14c5e
    ~cTSProductPattern() override; // 0xc14e4f (the body 0xc14d90)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc1500c

    void SetPatternType(PatternType type) override;
    void SetPatternName(const char *name) override;
    void SetMaterialName(const char *name) override; // the material's name becomes the key text too
    void SetSurfaceType(const char *type) override;
    void SetRoutingCost(float cost) override;
    void SetPatternFileName(const char *name) override;
    PatternType GetPatternType() override;
    const char *GetPatternName() override;
    const char *GetMaterialName() override;
    const char *GetSurfaceType() override;
    float GetRoutingCost() override;
    const char *GetPatternFileName() override;

private:
    friend struct cTSProductPatternTerrainLayout;

    PatternType mPatternType = PatternType::None; // +0x140
    cRZString mMaterialName;                      // +0x144
    cRZString mSurfaceType;                       // +0x164
    float mRoutingCost = 1.0f;                    // +0x184
    cRZString mPatternFileName;                   // +0x188
};

// 0x194 bytes; vbtable 0xe92cd0 at +4. A paint's name is its product's id.
class cTSProductTerrainPaint : public cTSProductStringID, public virtual nTSCatalogProducts::cITSProductTerrainPaint {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe92bdc;  // 6 slots
    static constexpr uint32_t kRootVTable = 0xe92bf8;     // at +0x16c
    static constexpr uint32_t kProductVTable = 0xe92c08;  // at +0x174
    static constexpr uint32_t kStringIdVTable = 0xe92c98; // at +0x180
    static constexpr uint32_t kOwnVTable = 0xe92cb0;      // at +0x18c, cITSProductTerrainPaint
    static constexpr size_t kSize = 0x194;

    cTSProductTerrainPaint();           // 0xc1607d
    ~cTSProductTerrainPaint() override; // 0xc16233 (the body 0xc16199)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc16367

    void SetName(const char *name) override;
    void SetSoundSuffix(const char *suffix) override;
    void SetBrushWidth(float width) override;
    void SetFlags(uint8_t flags) override;
    const char *GetName() override;
    const char *GetSoundSuffix() override;
    float GetBrushWidth() override;
    bool TestFlags(uint8_t mask) override;

private:
    friend struct cTSProductPatternTerrainLayout;

    cRZString mSoundSuffix;    // +0x140
    float mBrushWidth = 0.5f;  // +0x160
    uint8_t mFlags = 0;        // +0x164 TerrainPaintFlag
};

// 0x1b8 bytes; vbtable 0xe96868 at +4. A brush's name is its product's id.
class cTSProductTerrainSculptBrush : public cTSProductStringID, public virtual cITSProductTerrainSculptBrush {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe96764;  // 6 slots
    static constexpr uint32_t kRootVTable = 0xe96780;     // at +0x190
    static constexpr uint32_t kProductVTable = 0xe96790;  // at +0x198
    static constexpr uint32_t kStringIdVTable = 0xe96820; // at +0x1a4
    static constexpr uint32_t kOwnVTable = 0xe96838;      // at +0x1b0, cITSProductTerrainSculptBrush
    static constexpr size_t kSize = 0x1b8;

    cTSProductTerrainSculptBrush();           // 0xc20cd5
    ~cTSProductTerrainSculptBrush() override; // 0xc20eae (the body 0xc20e00)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc21018

    void SetName(const char *name) override;
    void SetProfileTextureId(uint32_t id) override;
    void SetOperationName(const char *name) override;
    void SetCursorName(const char *name) override;
    void SetWidth(float width) override;
    void SetStrength(float strength) override;
    const char *GetName() override;
    uint32_t GetProfileTextureId() override;
    const char *GetOperationName() override;
    const char *GetCursorName() override;
    float GetWidth() override;
    float GetStrength() override;

private:
    friend struct cTSProductPatternTerrainLayout;

    // DEVIATION(init): 0xc20cd5 leaves the id as the memory was; a script without a profileTextureID gets 0 here.
    uint32_t mProfileTextureId = 0; // +0x140
    cRZString mOperationName;       // +0x144
    cRZString mCursorName;          // +0x164
    float mWidth = 0.5f;            // +0x184
    float mStrength = 1.0f;         // +0x188
};

struct cTSProductPatternTerrainLayout {
    using StringID = cTSProductStringID;
    using Pattern = cTSProductPattern;
    using Paint = cTSProductTerrainPaint;
    using Brush = cTSProductTerrainSculptBrush;
    static_assert(offsetof(StringID, mStringId) == 0xfc && offsetof(StringID, mDefaultStringId) == 0x11c &&
                  offsetof(StringID, mHasDefaultStringId) == 0x13c);
    static_assert(offsetof(Pattern, mPatternType) == 0x140 && offsetof(Pattern, mMaterialName) == 0x144 &&
                  offsetof(Pattern, mSurfaceType) == 0x164 && offsetof(Pattern, mRoutingCost) == 0x184 &&
                  offsetof(Pattern, mPatternFileName) == 0x188);
    static_assert(offsetof(Paint, mSoundSuffix) == 0x140 && offsetof(Paint, mBrushWidth) == 0x160 &&
                  offsetof(Paint, mFlags) == 0x164);
    static_assert(offsetof(Brush, mProfileTextureId) == 0x140 && offsetof(Brush, mOperationName) == 0x144 &&
                  offsetof(Brush, mCursorName) == 0x164 && offsetof(Brush, mWidth) == 0x184 &&
                  offsetof(Brush, mStrength) == 0x188);
    static_assert(sizeof(StringID) == StringID::kSize && sizeof(Pattern) == Pattern::kSize && sizeof(Paint) == Paint::kSize &&
                  sizeof(Brush) == Brush::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cITSProductStringID_Constructor, AN_cITSProductPattern_Constructor,
    AN_cITSProductTerrainPaint_Constructor, AN_cITSProductTerrainSculptBrush_Constructor;
extern "C" const uint8_t AN_cTSProductStringID_Constructor, AN_cTSProductStringID_Destructor;
extern "C" const uint8_t AN_cTSProductPattern_Constructor, AN_cTSProductPattern_Destructor;
extern "C" const uint8_t AN_cTSProductTerrainPaint_Constructor, AN_cTSProductTerrainPaint_Destructor;
extern "C" const uint8_t AN_cTSProductTerrainSculptBrush_Constructor, AN_cTSProductTerrainSculptBrush_Destructor;
