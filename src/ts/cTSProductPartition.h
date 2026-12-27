#pragma once
// The catalogue's partitions: cTSProductPartition and the walls, half walls, fences and fence arches that derive from it.
// The scripts' parsers (ts/cTSProductPartitionParser.h) build the walls, fences and arches; the catalogue makes a half wall
// for every fence (cTSCatalog::AddHalfWall). RVAs are 1.18.0.187.
//
// The compiler's layout and tables are the original's; as in ts/cTSProduct.h the interfaces are virtual bases, so each
// class has them behind its own members. A slot's RVA is beside its interface's declaration (ts/cITSProductPartition.h).
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSProduct.h"

#include <cstddef>
#include <cstdint>

// 0x164 bytes; vbtable 0xe96438 at +4.
class cTSProductPartition : public cTSProduct32BitGUID, public virtual cITSProductPartition {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe962a8; // 9 slots
    static constexpr uint32_t kRootVTable = 0xe962d0;    // at +0x13c, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe962e0; // at +0x144, cITSProduct
    static constexpr uint32_t kGuidVTable = 0xe96370;    // at +0x150, cITSProduct32BitGUID
    static constexpr uint32_t kPartitionVTable = 0xe96388; // at +0x15c, cITSProductPartition
    static constexpr size_t kRootFace = 0x13c;
    static constexpr size_t kProductFace = 0x144;
    static constexpr size_t kGuidFace = 0x150;
    static constexpr size_t kPartitionFace = 0x15c;
    static constexpr size_t kSize = 0x164;

    cTSProductPartition();           // 0xc1fc65
    ~cTSProductPartition() override; // 0xc1fe4e (the body 0xc1fdcb)

    // ---- The primary table, after cTSProduct32BitGUID's six slots. ----
    virtual void SetDeleteTools(uint32_t tools); // 6 (0xba6920): in place of the ones it has
    virtual uint32_t GetDeleteTools();           // 7 (0x6f6de0)
    using cTSProduct32BitGUID::CopyTo;
    // 8 (0xc1ff57): cTSProduct32BitGUID's copy, then all of cITSProductPartition, read and written through the virtuals.
    virtual void CopyTo(cTSProductPartition *target);

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc202c9
    uint32_t AddRef() override { return cTSProduct32BitGUID::AddRef(); }   // 0xc16d7f
    uint32_t Release() override { return cTSProduct32BitGUID::Release(); } // 0xc16edb

    // 0xc2039f: the key text is then the partition's id, not the product's.
    void SetGuid(uint32_t guid) override;

    // ---- cITSProductPartition. ----
    void SetPartitionId(uint32_t id) override; // the id, and its hexadecimal digits as the key text
    void SetKind(PartitionKind kind) override;
    void SetMayChangeSurface(bool may) override;
    void SetMayAttachObjects(bool may) override;
    void SetMayCutAway(bool may) override;
    void SetRequiresFlatBottom(bool required) override;
    void SetRequiresFlatTop(bool required) override;
    void SetSubmersible(bool submersible) override;
    void SetMayPlaceDiagonally(bool may) override;
    void SetVerticalSpan(VerticalSpan span) override;
    void SetUnidentifiedBits(uint32_t bits) override;
    void SetUnidentifiedNumber(uint32_t number) override;
    void SetBlocksLocomotion(bool blocks) override;
    void SetBlocksPlacement(bool blocks) override;
    void SetBearsLoad(bool bears) override;
    void SetBlocksLight(bool blocks) override;
    void SetHasLightMap(bool has) override;
    void SetRendered(bool rendered) override;
    void SetVariant(uint32_t variant) override;
    void AddDeleteTools(uint32_t tools) override;
    void RemoveDeleteTools(uint32_t tools) override;
    void SetRequiresSupportUnderneath(bool required) override;
    // A plain cTSProductPartition: fences and arches do not have a CreateCopy of their own.
    void CreateCopy(uint32_t iid, void **out) override;
    uint32_t GetPartitionId() override;
    PartitionKind GetKind() override;
    bool MayChangeSurface() override;
    bool MayAttachObjects() override;
    bool MayCutAway() override;
    bool RequiresFlatBottom() override;
    bool RequiresFlatTop() override;
    bool IsSubmersible() override;
    bool MayPlaceDiagonally() override;
    VerticalSpan GetVerticalSpan() override;
    uint32_t GetUnidentifiedBits() override;
    uint32_t GetUnidentifiedNumber() override;
    bool BlocksLocomotion() override;
    bool BlocksPlacement() override;
    bool BearsLoad() override;
    bool BlocksLight() override;
    bool HasLightMap() override;
    bool IsRendered() override;
    uint32_t GetVariant() override;
    bool HasDeleteTools(uint32_t tools) override;
    bool RequiresSupportUnderneath() override;

private:
    friend struct cTSProductPartitionLayout;

    static constexpr uint32_t kNoId = 0xffffffff;

    uint32_t mPartitionId = kNoId;                   // +0x108
    PartitionKind mKind = PartitionKind::None;       // +0x10c
    bool mMayChangeSurface = true;                   // +0x110
    bool mMayAttachObjects = true;                   // +0x111
    bool mMayCutAway = true;                         // +0x112
    bool mRequiresFlatBottom = true;                 // +0x113
    bool mRequiresFlatTop = true;                    // +0x114
    bool mSubmersible = true;                        // +0x115
    bool mMayPlaceDiagonally = true;                 // +0x116
    VerticalSpan mVerticalSpan = VerticalSpan::None; // +0x118
    uint32_t mUnidentifiedBits = 0xf;                // +0x11c UNKNOWN: slots 10 and 33, only copied (0xc1ff57)
    uint32_t mUnidentifiedNumber = 0;                // +0x120 UNKNOWN: slots 11 and 34, as above
    bool mBlocksLocomotion = true;                   // +0x124
    bool mBlocksPlacement = true;                    // +0x125
    bool mBearsLoad = true;                          // +0x126
    bool mBlocksLight = true;                        // +0x127
    bool mHasLightMap = true;                        // +0x128
    bool mRendered = true;                           // +0x129
    uint32_t mVariant = 0;                           // +0x12c
    uint32_t mDeleteTools = 0;                       // +0x130
    bool mRequiresSupportUnderneath = true;          // +0x134
};

// 0x194 bytes; vbtable 0xe96620 at +4.
class cTSProductWall : public cTSProductPartition, public virtual cITSProductWall {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe96478; // 10 slots
    static constexpr uint32_t kRootVTable = 0xe964a4;    // at +0x160
    static constexpr uint32_t kProductVTable = 0xe964b4; // at +0x168
    static constexpr uint32_t kGuidVTable = 0xe96544;    // at +0x174
    static constexpr uint32_t kPartitionVTable = 0xe9655c; // at +0x180
    static constexpr uint32_t kWallVTable = 0xe96610;    // at +0x18c, cITSProductWall
    static constexpr size_t kSize = 0x194;

    cTSProductWall();           // 0xc204ff
    ~cTSProductWall() override; // 0xc20736 (the body 0xc2067f)

    using cTSProductPartition::CopyTo;
    // Primary slot 9 (0xc2089c): cTSProductPartition's copy, then the default pattern and the thickness.
    virtual void CopyTo(cTSProductWall *target);

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc209e3
    uint32_t AddRef() override { return cTSProductPartition::AddRef(); }   // 0xc2076b
    uint32_t Release() override { return cTSProductPartition::Release(); } // 0xc20a45
    void CreateCopy(uint32_t iid, void **out) override;     // 0xc207ff: a wall

    void SetDefaultPatternName(const char *name) override;
    void SetThickness(WallThickness thickness) override;
    const char *GetDefaultPatternName() override;
    WallThickness GetThickness() override;

private:
    friend struct cTSProductPartitionLayout;

    cRZString mDefaultPatternName;                   // +0x138
    WallThickness mThickness = WallThickness::Unset; // +0x158
};

// 0x1b0 bytes; vbtable 0xe936b0 at +4. All that it answers as a fence is its fence's, and so is its partition id; without
// one those calls go through a null pointer (0xc1783c, 0xc178f0), so SetFence comes first.
class cTSProductHalfWall : public cTSProductWall, public virtual cITSProductHalfWall {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe934cc; // 10 slots
    static constexpr uint32_t kRootVTable = 0xe934f8;    // at +0x164
    static constexpr uint32_t kProductVTable = 0xe93508; // at +0x16c
    static constexpr uint32_t kGuidVTable = 0xe93598;    // at +0x178
    static constexpr uint32_t kPartitionVTable = 0xe935b0; // at +0x184
    static constexpr uint32_t kWallVTable = 0xe93664;    // at +0x190
    static constexpr uint32_t kFenceVTable = 0xe93678;   // at +0x19c, cITSProductFence
    static constexpr uint32_t kHalfWallVTable = 0xe936ac; // at +0x1a8, cITSProductHalfWall
    static constexpr size_t kSize = 0x1b0;

    cTSProductHalfWall();           // 0xc170be
    ~cTSProductHalfWall() noexcept override; // 0xc173d2 (the body 0xc172eb)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc175cd
    uint32_t GetPartitionId() override;                     // 0xc178f0

    // cITSProductFence, slots 0 to 11: 0xc1783c 0xc17742 0xc17806 0xc17816 0xc177e0 0xc1778e 0xc1766c 0xc174cd 0xc17597
    // 0xc175a7 0xc17571 0xc1751f.
    void SetRailModelName(const char *name) override;
    void SetDiagRailModelName(const char *name) override;
    void SetPostModelName(const char *name) override;
    void SetPostSpacing(uint32_t tiles) override;
    void SetIgnoredBySunHeight(bool ignored) override;
    void SetDividesRooms(bool divides) override;
    const char *GetRailModelName() override;
    const char *GetDiagRailModelName() override;
    const char *GetPostModelName() override;
    uint32_t GetPostSpacing() override;
    bool IsIgnoredBySunHeight() override;
    bool DividesRooms() override;

    void SetFence(cITSProductFence *fence) override;

private:
    friend struct cTSProductPartitionLayout;

    cRZAutoRefCount<cITSProductFence> mFence; // +0x15c
};

// 0x1d8 bytes; vbtable 0xe92aa8 at +4.
class cTSProductFence : public cTSProductPartition, public virtual cITSProductFence {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe928e4; // 9 slots
    static constexpr uint32_t kRootVTable = 0xe9290c;    // at +0x1a4
    static constexpr uint32_t kProductVTable = 0xe9291c; // at +0x1ac
    static constexpr uint32_t kGuidVTable = 0xe929ac;    // at +0x1b8
    static constexpr uint32_t kPartitionVTable = 0xe929c4; // at +0x1c4
    static constexpr uint32_t kFenceVTable = 0xe92a78;   // at +0x1d0, cITSProductFence
    static constexpr size_t kSize = 0x1d8;

    cTSProductFence();           // 0xc157f4
    ~cTSProductFence() override; // 0xc15ad9 (the body 0xc159fd)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc15ce3
    uint32_t AddRef() override { return cTSProductPartition::AddRef(); }   // 0xc15b06
    uint32_t Release() override { return cTSProductPartition::Release(); } // 0xc15d50

    void SetRailModelName(const char *name) override;
    void SetDiagRailModelName(const char *name) override;
    void SetPostModelName(const char *name) override;
    void SetPostSpacing(uint32_t tiles) override;
    void SetIgnoredBySunHeight(bool ignored) override;
    void SetDividesRooms(bool divides) override;
    const char *GetRailModelName() override;
    const char *GetDiagRailModelName() override;
    const char *GetPostModelName() override;
    uint32_t GetPostSpacing() override;
    bool IsIgnoredBySunHeight() override;
    bool DividesRooms() override;

private:
    friend struct cTSProductPartitionLayout;

    cRZString mRailModelName;         // +0x138
    cRZString mDiagRailModelName;     // +0x158
    cRZString mPostModelName;         // +0x178
    uint32_t mPostSpacing = 1;        // +0x198
    bool mIgnoredBySunHeight = false; // +0x19c
    bool mDividesRooms = false;       // +0x19d
};

// 0x1f0 bytes; vbtable 0xe9735c at +4.
class cTSProductFenceArch : public cTSProductPartition, public virtual cITSProductFenceArch {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe971a8; // 9 slots
    static constexpr uint32_t kRootVTable = 0xe971d0;    // at +0x1bc
    static constexpr uint32_t kProductVTable = 0xe971e0; // at +0x1c4
    static constexpr uint32_t kGuidVTable = 0xe97270;    // at +0x1d0
    static constexpr uint32_t kPartitionVTable = 0xe97288; // at +0x1dc
    static constexpr uint32_t kArchVTable = 0xe9733c;    // at +0x1e8, cITSProductFenceArch
    static constexpr size_t kSize = 0x1f0;

    cTSProductFenceArch();           // 0xc22549
    ~cTSProductFenceArch() override; // 0xc22854 (the body 0xc22767)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc22aa2
    uint32_t AddRef() override { return cTSProductPartition::AddRef(); }   // 0xc22884
    uint32_t Release() override { return cTSProductPartition::Release(); } // 0xc22afc

    void SetCenterModelName(const char *name) override;
    void SetEastModelName(const char *name) override;
    void SetWestModelName(const char *name) override;
    void SetArchPostModelName(const char *name) override;
    const char *GetCenterModelName() override;
    const char *GetEastModelName() override;
    const char *GetWestModelName() override;
    const char *GetArchPostModelName() override;

private:
    friend struct cTSProductPartitionLayout;

    cRZString mCenterModelName;   // +0x138
    cRZString mEastModelName;     // +0x158
    cRZString mWestModelName;     // +0x178
    cRZString mArchPostModelName; // +0x198
};

struct cTSProductPartitionLayout {
    using P = cTSProductPartition;
    static_assert(offsetof(P, mPartitionId) == 0x108 && offsetof(P, mKind) == 0x10c && offsetof(P, mMayChangeSurface) == 0x110 &&
                  offsetof(P, mMayAttachObjects) == 0x111 && offsetof(P, mMayCutAway) == 0x112 &&
                  offsetof(P, mRequiresFlatBottom) == 0x113 && offsetof(P, mRequiresFlatTop) == 0x114 &&
                  offsetof(P, mSubmersible) == 0x115 && offsetof(P, mMayPlaceDiagonally) == 0x116);
    static_assert(offsetof(P, mVerticalSpan) == 0x118 && offsetof(P, mUnidentifiedBits) == 0x11c &&
                  offsetof(P, mUnidentifiedNumber) == 0x120 && offsetof(P, mBlocksLocomotion) == 0x124 &&
                  offsetof(P, mBlocksPlacement) == 0x125 && offsetof(P, mBearsLoad) == 0x126 &&
                  offsetof(P, mBlocksLight) == 0x127 && offsetof(P, mHasLightMap) == 0x128 && offsetof(P, mRendered) == 0x129 &&
                  offsetof(P, mVariant) == 0x12c && offsetof(P, mDeleteTools) == 0x130 &&
                  offsetof(P, mRequiresSupportUnderneath) == 0x134);
    static_assert(offsetof(cTSProductWall, mDefaultPatternName) == 0x138 && offsetof(cTSProductWall, mThickness) == 0x158);
    static_assert(offsetof(cTSProductHalfWall, mFence) == 0x15c);
    static_assert(offsetof(cTSProductFence, mRailModelName) == 0x138 && offsetof(cTSProductFence, mDiagRailModelName) == 0x158 &&
                  offsetof(cTSProductFence, mPostModelName) == 0x178 && offsetof(cTSProductFence, mPostSpacing) == 0x198 &&
                  offsetof(cTSProductFence, mIgnoredBySunHeight) == 0x19c && offsetof(cTSProductFence, mDividesRooms) == 0x19d);
    static_assert(offsetof(cTSProductFenceArch, mCenterModelName) == 0x138 && offsetof(cTSProductFenceArch, mEastModelName) == 0x158 &&
                  offsetof(cTSProductFenceArch, mWestModelName) == 0x178 && offsetof(cTSProductFenceArch, mArchPostModelName) == 0x198);
    static_assert(sizeof(P) == P::kSize && sizeof(cTSProductWall) == cTSProductWall::kSize &&
                  sizeof(cTSProductHalfWall) == cTSProductHalfWall::kSize && sizeof(cTSProductFence) == cTSProductFence::kSize &&
                  sizeof(cTSProductFenceArch) == cTSProductFenceArch::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cITSProductPartition_Constructor, AN_cITSProductWall_Constructor, AN_cITSProductFence_Constructor,
    AN_cITSProductHalfWall_Constructor, AN_cITSProductFenceArch_Constructor;
extern "C" const uint8_t AN_cTSProductPartition_Constructor, AN_cTSProductPartition_Destructor;
extern "C" const uint8_t AN_cTSProductWall_Constructor, AN_cTSProductWall_Destructor;
extern "C" const uint8_t AN_cTSProductHalfWall_Constructor, AN_cTSProductHalfWall_Destructor;
extern "C" const uint8_t AN_cTSProductFence_Constructor, AN_cTSProductFence_Destructor;
extern "C" const uint8_t AN_cTSProductFenceArch_Constructor, AN_cTSProductFenceArch_Destructor;
