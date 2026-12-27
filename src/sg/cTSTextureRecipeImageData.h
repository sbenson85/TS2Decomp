#pragma once
// cTSTextureRecipeImageData (lane 261129g; docs/subsystems/scenegraph/ntssg-render-target-texture-manager.md): an image
// that holds a texture recipe rather than pixels to draw (class 0x6aede879 of the common director's COM, record
// "cTSTextureRecipeImageData"): a base level (its size and format; its bytes, which nothing in the image fills) and a
// list of levels, each a size and a block of bytes, handed in by cITSTextureRecipeImageData or read from a stream. The
// cIImageData slots that would draw or change pixels are no-ops, the per-level ones answer the base level, and a pixel
// reads as zero. RVAs 1.18.0.187; all /O2.
//
// Layout (0xe0, operator new):
//   +0x00 the cImageData part (sg/cImageData.h): cIImageData face (vtable 0xeb8978, 41 slots), cSGResource part +0x04
//         (0xeb8a20, 13 slots; the deleting destructor at 12), mFormat +0x30 ... mName +0x48
//   +0x68 the cITSTextureRecipeImageData face (0xeb8a58, 6 slots)
//   +0x6c mBase    RecipeLevel (0x60)
//   +0xcc mLevels  std::vector<RecipeLevel *> (owned)
//   +0xd8 the vtordisp, +0xdc the virtual base cISGResource (0xeb8a74, 25 slots; 19 answers "6ty")
//
// Standalone shape (docs/standalone-shape.md): the director's factory 0xcc42f0 is hooked and is the only constructor
// call (constructor 0xcc3e10, destructor 0xcc4020, deleting destructor 0xcc4120), and the four vtables are referenced by
// those two alone, so every recipe carries our vtables and its own slots are in effect through the factory. The slots it
// shares with cImageData are cImageData's (their hooks stay for the coordinator to retire).
#include "sg/cImageData.h"
#include "sg/cLevelInfo.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The recipe's face (0x6aede884).
class cITSTextureRecipeImageData : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6aede884;

    // 3: the image's resource face (cImageData's slot 4 body, through an adjustor). Not called GetResource: that name
    // would also override cIImageData's slot 5.
    virtual nGZSceneGraph::cISGResource *RecipeResource() = 0;
    // 4: the base level set to width x height in `format` (also the image's format); its bytes emptied.
    virtual void SetBase(int32_t width, int32_t height, uint8_t format) = 0;
    // 5: a new level of width x height in `format`, its bytes a copy of size bytes at data.
    virtual void AddLevel(int32_t width, int32_t height, uint8_t format, const void *data, uint32_t size) = 0;
};

// A recipe level (0x60): the level's size words (a whole cLevelInfo, its own pixels unused) and its bytes. The destructor
// (0xcc3ef0: the bytes, then the level) is the compiler's.
struct RecipeLevel {
    nGZSceneGraph::cLevelInfo level; // +0x00
    std::vector<uint8_t> bytes;      // +0x54
};
static_assert(sizeof(RecipeLevel) == 0x60 && offsetof(RecipeLevel, bytes) == 0x54, "RecipeLevel layout");

class cTSTextureRecipeImageData : public nGZSceneGraph::cImageData, public cITSTextureRecipeImageData {
public:
    static constexpr size_t kSize = 0xe0;
    static constexpr uint32_t kClassId = 0x6aede879; // the director's class id, the QI id and the record's word
    static constexpr uint32_t kVersion = 1;          // GetTypeInfo's version

    cTSTextureRecipeImageData() = default;     // 0xcc3e10 (the cImageData part built with flag 0)
    ~cTSTextureRecipeImageData() override;     // 0xcc4020; deleting 0xcc4120 (the +4 part's slot 12)
    // The director's factory (0xcc42f0, __cdecl): a new recipe, uncounted (the cIImageData face); null on failure.
    static nGZSceneGraph::cIImageData *__cdecl Create();
    // 0xcc4350 (__cdecl, 6 bytes): the recipe's COM class id (kClassId = 0x6aede879).
    static uint32_t __cdecl GetClassId();
    // The tests' way to the constructor: a recipe placed at `memory`.
    static cTSTextureRecipeImageData *__fastcall Construct(void *memory, void *);

    // ---- cIGZUnknown ----
    // 0xcc4420: kClassId gives the object, kIid the recipe face (null for null), both counted (slot 1) without checking
    // `out`; anything else cImageData's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override;  // 0xcc42b0 (jmp to cImageData's)
    uint32_t Release() override; // 0xcc46f0 (jmp to cImageData's)

    // ---- cIImageData slots replaced ----
    uint8_t *LevelDataConst(uint32_t level) override; // 8 (0xcc4400, both): the base level's bytes, whatever the level
    uint8_t *LevelData(uint32_t level) override;      // 9
    void FillOpaque(const float *colour, int32_t level) override;                           // 17: nothing (ret 8)
    void Fill(const float *colour, int32_t level) override;                                 // 18: nothing
    void SetPixelOpaque(int32_t x, int32_t y, const float *colour, int32_t level) override; // 19: nothing (ret 0x10)
    void SetPixel(int32_t x, int32_t y, const float *colour, int32_t level) override;       // 20: nothing
    void SetPixelChannel(int32_t x, int32_t y, float value, int32_t level) override;        // 21: nothing
    int32_t EntryCount() override;                    // 25 (shared_vf_15e510): 1
    int32_t LevelWidth(uint32_t level) override;      // 26 (0xcc4930): the base level's, whatever the level
    int32_t LevelHeight(uint32_t level) override;     // 27 (0xcc4370)
    int32_t LevelPitch(uint32_t level) override;      // 28 (0xcc43c0)
    uint32_t TotalBytes() override;                   // 29 (0xcc42e0): the base level's byte count
    uint32_t LevelCount() override;                   // 31: 0x15e510 (shared_vf_15e510): 1
    float *GetPixel(float *out, int32_t x, int32_t y, int32_t level) override; // 39 (0xcc43d0): {0, 0, 0, 0}

    // ---- cITSTextureRecipeImageData ----
    nGZSceneGraph::cISGResource *RecipeResource() override;                    // 3 (0xcc42d3 -> 0xab0330)
    void SetBase(int32_t width, int32_t height, uint8_t format) override;       // 4: 0xcc47a0 (ret 0xc)
    void AddLevel(int32_t width, int32_t height, uint8_t format, const void *data, uint32_t size) override; // 5: 0xcc4150

    // ---- cIGZPersistSerializableReferent ----
    // 0xcc4490: the record, the resource part, the base level's width, height, format (also the image's) and the level
    // count; then each level's width, height, byte count and bytes. Levels already held are kept.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override; // 0xcc4850: {"cTSTextureRecipeImageData", 0x6aede879, 1}
    // 0xcc4950: as Read takes it, but under cImageData's record (see the body).
    void Write(ifaces::cIGZPersistWriter *writer) override;

    // ---- cISGResource (the virtual base) ----
    const void *GetRecord19() override; // 0xcc43a3 -> 0xcc43b0: "6ty"

    RecipeLevel mBase;                  // +0x6c
    std::vector<RecipeLevel *> mLevels; // +0xcc
};

// The member offsets (a class with a virtual base) are checked by the life test.
static_assert(sizeof(cTSTextureRecipeImageData) == cTSTextureRecipeImageData::kSize, "cTSTextureRecipeImageData size");
