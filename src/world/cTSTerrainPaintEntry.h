#pragma once
#include "game/owned.h"
#include "world/cTSPatternBase.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSTerrainPaintEntry (interface id 0x4dcadb79, 7 slots): what a terrain paint adds to a pattern entry.
class cITSTerrainPaintEntry : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4dcadb79;

    virtual cITSPatternEntryBase *GetPatternEntry() = 0; // slot 3: the entry's pattern face, no reference added
    virtual const char *GetTextureName() = 0;            // slot 4
    virtual const char *GetSoundSuffix() = 0;            // slot 5
    virtual uint32_t GetBrushWidth() = 0;                // slot 6
};

// cTSTerrainPaintEntry: a terrain paint of the pattern catalogue, 0xb0 bytes; vtables 0xeb511c (+0) and 0xeb5190 (the
// terrain paint face, +0x78). RVAs are 1.18.0.187. "Folded" as in cTSPatternBase.h.
class cTSTerrainPaintEntry : public cTSPatternBase, public cITSTerrainPaintEntry {
public:
    static constexpr uint32_t kVTable = 0xeb511c;
    static constexpr uint32_t kPaintFaceVTable = 0xeb5190;
    static const void *OwnVTable();
    static const void *OwnPaintFaceVTable();

    cTSTerrainPaintEntry();           // 0xc9fd20
    ~cTSTerrainPaintEntry() override; // 0xca0460; slot 25, deleting destructor 0xca0660

    // Both faces (the second's entries are the compiler's thunks: 0xca3161, and the folded 0xca0aef and 0xca4605)
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0xca3130
    uint32_t AddRef() override { return cTSPatternBase::AddRef(); }   // slot 1, folded 0x146a50
    uint32_t Release() override { return cTSPatternBase::Release(); } // slot 2, 0xca4600: a jump to the base's

    // cITSPatternEntryBase
    void SaveToPropertySet(cIGZPropertySetString *set) override;                         // slot 23, 0xca2680
    void LoadFromPropertySet(cIGZPropertySetString *set, cIGZUnknown *segment) override; // slot 24, 0xca4480
    void CopyFrom(cITSPatternEntryBase *other) override;                                 // slot 26, 0xca11e0

    // cITSTerrainPaintEntry
    cITSPatternEntryBase *GetPatternEntry() override { return this; }      // slot 3, folded 0x2b6ed0
    const char *GetTextureName() override { return mTextureName.c_str(); } // slot 4, folded 0xb7b760
    const char *GetSoundSuffix() override { return mSoundSuffix.c_str(); } // slot 5, 0xca1430, folded with the other entries'
    uint32_t GetBrushWidth() override { return mBrushWidth; }              // slot 6, folded 0x147800

    // Null is taken as no text, as SetName takes it; the original's two setters need a text.
    void SetTextureName(const char *name) { mTextureName = name ? name : ""; }       // 0xca48d0
    void SetSoundSuffix(const char *suffix) { mSoundSuffix = suffix ? suffix : ""; } // folded 0xbd4190
    void SetBrushWidth(uint32_t width) { mBrushWidth = width; }                      // folded 0x4820e0

private:
    friend struct cTSTerrainPaintEntryLayout;

    std::string mTextureName;
    std::string mSoundSuffix;
    uint32_t mBrushWidth = 3;
};

struct cTSTerrainPaintEntryLayout {
    static_assert(sizeof(cTSTerrainPaintEntry) == 0xb0);
    static_assert(offsetof(cTSTerrainPaintEntry, mTextureName) == 0x7c);
    static_assert(offsetof(cTSTerrainPaintEntry, mSoundSuffix) == 0x94);
    static_assert(offsetof(cTSTerrainPaintEntry, mBrushWidth) == 0xac);
};

extern "C" const OwnedVTable ts2_cTSTerrainPaintEntry_vftable;
extern "C" const OwnedVTable ts2_cTSTerrainPaintEntry_paint_vftable;
inline const void *cTSTerrainPaintEntry::OwnVTable() { return &ts2_cTSTerrainPaintEntry_vftable; }
inline const void *cTSTerrainPaintEntry::OwnPaintFaceVTable() { return &ts2_cTSTerrainPaintEntry_paint_vftable; }

// RVA hook entry points (src/hook/tables/cTSTerrainPaintEntry.cpp).
struct cTSTerrainPaintEntryAdapters {
    using Self = cTSTerrainPaintEntry;

    static Self *__fastcall Constructor(void *memory);
    static void __fastcall Destructor(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static void __fastcall SaveToPropertySet(Self *self, void *, cIGZPropertySetString *set);
    static void __fastcall LoadFromPropertySet(Self *self, void *, cIGZPropertySetString *set, cIGZUnknown *segment);
    static void __fastcall CopyFrom(Self *self, void *, cITSPatternEntryBase *other);
    static void __fastcall SetTextureName(Self *self, void *, const char *name);
    static const char *__fastcall GetSoundSuffix(cITSTerrainPaintEntry *face);
};
