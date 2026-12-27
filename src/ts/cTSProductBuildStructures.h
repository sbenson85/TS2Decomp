#pragma once
// The catalogue's build structures: awnings, deck foundations (decks, foundations, pools and stages), fireplaces, modular
// stairs and roofs. The scripts' parsers (ts/cTSProductBuildStructuresParser.h) build and fill them in; the build tools and
// the lot's geometry read them. RVAs are 1.18.0.187.
//
// The compiler's layout and tables are the original's; as in ts/cTSProduct.h the interfaces are virtual bases, so each
// class has them behind its own members. A slot's RVA is beside its interface's declaration
// (ts/cITSProductBuildStructures.h).
#include "rz/cRZString.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSProduct.h"

#include <cstddef>
#include <cstdint>

// 0x2b8 bytes; vbtable 0xe97cc8 at +4. Model names keep the case the script gives them.
class cTSProductAwning : public cTSProduct32BitGUID, public virtual cITSProductAwning {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe97b88; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe97ba4;    // at +0x290, cIGZUnknown
    static constexpr uint32_t kProductVTable = 0xe97bb4; // at +0x298, cITSProduct
    static constexpr uint32_t kGuidVTable = 0xe97c44;    // at +0x2a4, cITSProduct32BitGUID
    static constexpr uint32_t kOwnVTable = 0xe97c5c;     // at +0x2b0, cITSProductAwning
    static constexpr size_t kSize = 0x2b8;

    cTSProductAwning();           // 0xc240a4
    ~cTSProductAwning() override; // 0xc24274 (the body 0xc241da)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc2447c

    void SetAwningId(uint32_t id) override;
    void SetQCrossModelName(const char *name) override;
    void SetQExtModelName(const char *name) override;
    void SetQTModelName(const char *name) override;
    void SetQCapModelName(const char *name) override;
    void SetHCrossModelName(const char *name) override;
    void SetHExtModelName(const char *name) override;
    void SetHTModelName(const char *name) override;
    void SetHCapModelName(const char *name) override;
    void SetHCapPoleModelName(const char *name) override;
    void SetHCornerModelName(const char *name) override;
    void SetTileModelName(const char *name) override;
    void SetPoleModelName(const char *name) override;
    uint32_t GetAwningId() override;
    const char *GetQCrossModelName() override;
    const char *GetQExtModelName() override;
    const char *GetQTModelName() override;
    const char *GetQCapModelName() override;
    const char *GetHCrossModelName() override;
    const char *GetHExtModelName() override;
    const char *GetHTModelName() override;
    const char *GetHCapModelName() override;
    const char *GetHCapPoleModelName() override;
    const char *GetHCornerModelName() override;
    const char *GetTileModelName() override;
    const char *GetModelName(AwningPiece piece) override;
    const char *GetPoleModelName() override;

private:
    friend struct cTSProductBuildStructuresLayout;

    static constexpr uint32_t kNoId = 0xffffffff;
    static constexpr size_t kPieceCount = 12;

    cRZString &ModelName(AwningPiece piece) { return mModelNames[static_cast<int32_t>(piece)]; }

    uint32_t mAwningId = kNoId;         // +0x108
    cRZString mModelNames[kPieceCount]; // +0x10c by AwningPiece
};

// 0x1b4 bytes; vbtable 0xe97608 at +4. Names are kept in lower case.
class cTSProductDeckFoundation : public cTSProduct32BitGUID, public virtual cITSProductDeckFoundation {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe974d4; // 7 slots
    static constexpr uint32_t kRootVTable = 0xe974f4;    // at +0x18c
    static constexpr uint32_t kProductVTable = 0xe97504; // at +0x194
    static constexpr uint32_t kGuidVTable = 0xe97594;    // at +0x1a0
    static constexpr uint32_t kOwnVTable = 0xe975ac;     // at +0x1ac, cITSProductDeckFoundation
    static constexpr size_t kSize = 0x1b4;

    cTSProductDeckFoundation();           // 0xc22e99
    ~cTSProductDeckFoundation() override; // 0xc230ad (the body 0xc22fee)

    using cTSProduct32BitGUID::CopyTo;
    // Primary slot 6 (0xc231e6): cTSProduct32BitGUID's copy, then all of cITSProductDeckFoundation, read and written
    // through the virtuals. A support object known by its name is thereby copied with the id of its definition too.
    virtual void CopyTo(cTSProductDeckFoundation *target);

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc23441

    // 0xc23523: the key text is then the deck foundation's id, not the product's.
    void SetGuid(uint32_t guid) override;

    void SetKind(DeckKind kind) override;
    void SetDeckFoundationId(uint32_t id) override; // the id, and its decimal digits as the key text
    void SetWallStyleId(uint32_t id) override;
    void SetFloorPatternName(const char *name) override;
    void SetSupportObjectName(const char *name) override;
    void SetSupportObjectGuid(uint32_t guid) override;
    void SetUpperSupportObjectName(const char *name) override;
    void SetUpperSupportObjectGuid(uint32_t guid) override;
    void SetSupportSpacing(int32_t tiles) override;
    void SetSupportLayout(uint32_t layout) override;
    void SetVariant(uint32_t variant) override;
    void CreateCopy(uint32_t iid, void **out) override;
    DeckKind GetKind() override;
    uint32_t GetDeckFoundationId() override;
    uint32_t GetWallStyleId() override;
    const char *GetFloorPatternName() override;
    const char *GetSupportObjectName() override;
    uint32_t GetSupportObjectGuid() override;
    const char *GetUpperSupportObjectName() override;
    uint32_t GetUpperSupportObjectGuid() override;
    int32_t GetSupportSpacing() override;
    uint32_t GetSupportLayout() override;
    uint32_t GetVariant() override;

private:
    friend struct cTSProductBuildStructuresLayout;

    static constexpr uint32_t kNoId = 0xffffffff;

    DeckKind mKind = DeckKind::None;       // +0x108
    uint32_t mDeckFoundationId = kNoId;    // +0x10c
    uint32_t mWallStyleId = kNoId;         // +0x110
    cRZString mFloorPatternName;           // +0x114
    cRZString mSupportObjectName;          // +0x134
    cRZString mUpperSupportObjectName;     // +0x154 for the levels above the ground
    uint32_t mSupportObjectGuid = 0;       // +0x174
    uint32_t mUpperSupportObjectGuid = 0;  // +0x178
    int32_t mSupportSpacing = 0;           // +0x17c
    uint32_t mSupportLayout = 0;           // +0x180
    uint32_t mVariant = 0xffffffff;        // +0x184 which of its two looks (cTSCatalog::LoadDeckFoundations makes both)
};

// 0x1d4 bytes; vbtable 0xe97a20 at +4. A fireplace's id is its product's. Names are kept in lower case.
class cTSProductFireplace : public cTSProduct32BitGUID, public virtual cITSProductFireplace {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe9791c; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe97938;    // at +0x1ac
    static constexpr uint32_t kProductVTable = 0xe97948; // at +0x1b4
    static constexpr uint32_t kGuidVTable = 0xe979d8;    // at +0x1c0
    static constexpr uint32_t kOwnVTable = 0xe979f0;     // at +0x1cc, cITSProductFireplace
    static constexpr size_t kSize = 0x1d4;

    cTSProductFireplace();           // 0xc23c03
    ~cTSProductFireplace() override; // 0xc23e1c (the body 0xc23d3b)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc23ecc

    void SetFireplaceId(uint32_t id) override; // the product's id, and its decimal digits as the key text
    void SetMantleObjectName(const char *name) override;
    void SetChimneyHearthObjectName(const char *name) override;
    void SetChimneyTopObjectName(const char *name) override;
    void SetChimneyTopFPObjectName(const char *name) override;
    void SetChimneyFoundationObjectName(const char *name) override;
    uint32_t GetFireplaceId() override;
    const char *GetMantleObjectName() override;
    const char *GetChimneyHearthObjectName() override;
    const char *GetChimneyTopObjectName() override;
    const char *GetChimneyTopFPObjectName() override;
    const char *GetChimneyFoundationObjectName() override;

private:
    friend struct cTSProductBuildStructuresLayout;

    cRZString mMantleObjectName;            // +0x108
    cRZString mChimneyHearthObjectName;     // +0x128
    cRZString mChimneyTopObjectName;        // +0x148
    cRZString mChimneyTopFPObjectName;      // +0x168
    cRZString mChimneyFoundationObjectName; // +0x188
};

// 0x148 bytes; vbtable 0xe977f0 at +4.
class cTSProductModularStairs : public cTSProduct32BitGUID, public virtual cITSProductModularStairs {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe97714; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe97730;    // at +0x120
    static constexpr uint32_t kProductVTable = 0xe97740; // at +0x128
    static constexpr uint32_t kGuidVTable = 0xe977d0;    // at +0x134
    static constexpr uint32_t kOwnVTable = 0xe977e8;     // at +0x140, cITSProductModularStairs
    static constexpr size_t kSize = 0x148;

    cTSProductModularStairs();           // 0xc2379b
    ~cTSProductModularStairs() override; // 0xc2392c (the body 0xc238a9)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc23a61

    void SetObjectGuid(uint32_t guid, StairPiece piece) override;
    uint32_t GetObjectGuid(StairPiece piece) override;

private:
    friend struct cTSProductBuildStructuresLayout;

    uint32_t mObjectGuids[kStairPieceCount] = {}; // +0x108 by StairPiece
};

// 0x178 bytes; vbtable 0xe97ee4 at +4. A roof's id is its product's. Names are kept in lower case.
class cTSProductRoof : public cTSProduct32BitGUID, public virtual cITSProductRoof {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe97df0; // 6 slots
    static constexpr uint32_t kRootVTable = 0xe97e0c;    // at +0x150
    static constexpr uint32_t kProductVTable = 0xe97e1c; // at +0x158
    static constexpr uint32_t kGuidVTable = 0xe97eac;    // at +0x164
    static constexpr uint32_t kOwnVTable = 0xe97ec4;     // at +0x170, cITSProductRoof
    static constexpr size_t kSize = 0x178;

    cTSProductRoof();           // 0xc2473a
    ~cTSProductRoof() override; // 0xc24909 (the body 0xc2485b)

    bool QueryInterface(uint32_t iid, void **out) override; // 0xc24a14

    void SetRoofId(uint32_t id) override; // as cTSProductFireplace::SetFireplaceId
    void SetDefaultRoofPatternName(const char *name) override;
    void SetRoofFloorPatternName(const char *name) override;
    void SetSlope(float slope) override;
    uint32_t GetRoofId() override;
    const char *GetDefaultRoofPatternName() override;
    const char *GetRoofFloorPatternName() override;
    float GetSlope() override;

private:
    friend struct cTSProductBuildStructuresLayout;

    static constexpr float kDefaultSlope = 1.7320508f; // 60 degrees

    cRZString mDefaultRoofPatternName; // +0x108
    cRZString mRoofFloorPatternName;   // +0x128
    float mSlope = kDefaultSlope;      // +0x148
};

struct cTSProductBuildStructuresLayout {
    using Awning = cTSProductAwning;
    using Deck = cTSProductDeckFoundation;
    using Fireplace = cTSProductFireplace;
    using Roof = cTSProductRoof;
    static_assert(offsetof(Awning, mAwningId) == 0x108 && offsetof(Awning, mModelNames) == 0x10c);
    static_assert(offsetof(Deck, mKind) == 0x108 && offsetof(Deck, mDeckFoundationId) == 0x10c &&
                  offsetof(Deck, mWallStyleId) == 0x110 && offsetof(Deck, mFloorPatternName) == 0x114 &&
                  offsetof(Deck, mSupportObjectName) == 0x134 && offsetof(Deck, mUpperSupportObjectName) == 0x154 &&
                  offsetof(Deck, mSupportObjectGuid) == 0x174 && offsetof(Deck, mUpperSupportObjectGuid) == 0x178 &&
                  offsetof(Deck, mSupportSpacing) == 0x17c && offsetof(Deck, mSupportLayout) == 0x180 &&
                  offsetof(Deck, mVariant) == 0x184);
    static_assert(offsetof(Fireplace, mMantleObjectName) == 0x108 && offsetof(Fireplace, mChimneyHearthObjectName) == 0x128 &&
                  offsetof(Fireplace, mChimneyTopObjectName) == 0x148 && offsetof(Fireplace, mChimneyTopFPObjectName) == 0x168 &&
                  offsetof(Fireplace, mChimneyFoundationObjectName) == 0x188);
    static_assert(offsetof(cTSProductModularStairs, mObjectGuids) == 0x108);
    static_assert(offsetof(Roof, mDefaultRoofPatternName) == 0x108 && offsetof(Roof, mRoofFloorPatternName) == 0x128 &&
                  offsetof(Roof, mSlope) == 0x148);
    static_assert(sizeof(Awning) == Awning::kSize && sizeof(Deck) == Deck::kSize && sizeof(Fireplace) == Fireplace::kSize &&
                  sizeof(cTSProductModularStairs) == cTSProductModularStairs::kSize && sizeof(Roof) == Roof::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cITSProductAwning_Constructor, AN_cITSProductDeckFoundation_Constructor,
    AN_cITSProductFireplace_Constructor, AN_cITSProductModularStairs_Constructor, AN_cITSProductRoof_Constructor;
extern "C" const uint8_t AN_cTSProductAwning_Constructor, AN_cTSProductAwning_Destructor;
extern "C" const uint8_t AN_cTSProductDeckFoundation_Constructor, AN_cTSProductDeckFoundation_Destructor;
extern "C" const uint8_t AN_cTSProductFireplace_Constructor, AN_cTSProductFireplace_Destructor;
extern "C" const uint8_t AN_cTSProductModularStairs_Constructor, AN_cTSProductModularStairs_Destructor;
extern "C" const uint8_t AN_cTSProductRoof_Constructor, AN_cTSProductRoof_Destructor;
