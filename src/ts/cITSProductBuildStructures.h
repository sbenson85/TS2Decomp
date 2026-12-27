#pragma once
// The interfaces of the catalogue's build structures: awnings, deck foundations, fireplaces, modular stairs and roofs. RVAs
// are 1.18.0.187; the ones beside a slot are the bodies of the class that has the state (ts/cTSProductBuildStructures.h).
// Every interface is a virtual base of what derives from it.
#include "ts/cITSProduct.h"

#include <cstdint>

// The pieces an awning is put together from, one model each. A tile's piece follows from the tiles around it
// (sg/AwningTileQueries.h, whose AwningKind has the same numbers): "H" pieces lie along an edge, "Q" pieces cover a quarter.
enum class AwningPiece : int32_t {
    Tile = 0,
    HCross = 1,
    QCross = 2,
    QExt = 3,
    QT = 4,
    QCap = 5,
    HExt = 6,
    HT = 7,
    HCorner = 8,
    HCap = 9,
    HCapPole = 10,
    Pole = 11,
};

// cITSProductAwning (27 slots of its own).
class cITSProductAwning : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x5036a9c9;

    // 0xc2406f (ret 4, the most-derived flag): out of line, as every interface's here.
    cITSProductAwning();

    virtual void SetAwningId(uint32_t id) = 0;                    // 0  (0xc246b2)
    virtual void SetQCrossModelName(const char *name) = 0;        // 1  (0xc24586)
    virtual void SetQExtModelName(const char *name) = 0;          // 2  (0xc24599)
    virtual void SetQTModelName(const char *name) = 0;            // 3  (0xc245ac)
    virtual void SetQCapModelName(const char *name) = 0;          // 4  (0xc24573)
    virtual void SetHCrossModelName(const char *name) = 0;        // 5  (0xc2452a)
    virtual void SetHExtModelName(const char *name) = 0;          // 6  (0xc2453d)
    virtual void SetHTModelName(const char *name) = 0;            // 7  (0xc24550)
    virtual void SetHCapModelName(const char *name) = 0;          // 8  (0xc244f4)
    virtual void SetHCapPoleModelName(const char *name) = 0;      // 9  (0xc24507)
    virtual void SetHCornerModelName(const char *name) = 0;       // 10 (0xc24517)
    virtual void SetTileModelName(const char *name) = 0;          // 11 (0xc245bf)
    virtual void SetPoleModelName(const char *name) = 0;          // 12 (0xc24563)
    virtual uint32_t GetAwningId() = 0;                           // 13 (0x284eb0)
    virtual const char *GetQCrossModelName() = 0;                 // 14 (0xc24334)
    virtual const char *GetQExtModelName() = 0;                   // 15 (0xc24347)
    virtual const char *GetQTModelName() = 0;                     // 16 (0xc2435a)
    virtual const char *GetQCapModelName() = 0;                   // 17 (0xc24321)
    virtual const char *GetHCrossModelName() = 0;                 // 18 (0xc242bf)
    virtual const char *GetHExtModelName() = 0;                   // 19 (0xc242d2)
    virtual const char *GetHTModelName() = 0;                     // 20 (0xc23eab)
    virtual const char *GetHCapModelName() = 0;                   // 21 (0xc23e6c)
    virtual const char *GetHCapPoleModelName() = 0;               // 22 (0xc23e7f)
    virtual const char *GetHCornerModelName() = 0;                // 23 (0xc23e59)
    virtual const char *GetTileModelName() = 0;                   // 24 (0xc2436d)
    virtual const char *GetModelName(AwningPiece piece) = 0;      // 25 (0xc242e5): null when the script names none
    virtual const char *GetPoleModelName() = 0;                   // 26 (0xc15215)
};

// What a deck foundation product is, which is the script command that made it.
enum class DeckKind : uint32_t {
    None = 0,
    Deck = 1,
    Foundation = 2,
    Pool = 3,
    Stage = 4,
};

// Where a deck stands on its support objects, one bit each (the script's supportLayout).
namespace SupportLayout {
constexpr uint32_t kFloodFill = 1;
constexpr uint32_t kEdgeFill = 2;
constexpr uint32_t kCorners = 4;
} // namespace SupportLayout

// cITSProductDeckFoundation (23 slots of its own): decks, foundations, pools and stages.
class cITSProductDeckFoundation : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x2acd1426;

    cITSProductDeckFoundation(); // 0xc22e64

    virtual void SetKind(DeckKind kind) = 0;                          // 0  (0x2b6cc0)
    virtual void SetDeckFoundationId(uint32_t id) = 0;                // 1  (0xc23603)
    virtual void SetWallStyleId(uint32_t id) = 0;                     // 2  (0x9d7190)
    virtual void SetFloorPatternName(const char *name) = 0;           // 3  (0xc15f2f)
    virtual void SetSupportObjectName(const char *name) = 0;          // 4  (0xc15e2d)
    virtual void SetSupportObjectGuid(uint32_t guid) = 0;             // 5  (0xa231f0)
    virtual void SetUpperSupportObjectName(const char *name) = 0;     // 6  (0xc15ef1)
    virtual void SetUpperSupportObjectGuid(uint32_t guid) = 0;        // 7  (0x9f3220)
    virtual void SetSupportSpacing(int32_t tiles) = 0;                // 8  (0x9d97d0)
    virtual void SetSupportLayout(uint32_t layout) = 0;               // 9  (0xa232a0)
    virtual void SetVariant(uint32_t variant) = 0;                    // 10 (0x2f4740)
    // 11 (0xc23149): interface `iid` of a new product that is a copy of this one.
    virtual void CreateCopy(uint32_t iid, void **out) = 0;
    virtual DeckKind GetKind() = 0;                                   // 12 (0x2b67b0)
    virtual uint32_t GetDeckFoundationId() = 0;                       // 13 (0x2b6330)
    virtual uint32_t GetWallStyleId() = 0;                            // 14 (0x2b6310)
    virtual const char *GetFloorPatternName() = 0;                    // 15 (0xc15d45)
    virtual const char *GetSupportObjectName() = 0;                   // 16 (0xc15bec)
    // 17 (0xc236b0) and 19 (0xc23708): the id set, or else the one of the object definition with the name set. 0 for none.
    virtual uint32_t GetSupportObjectGuid() = 0;
    virtual const char *GetUpperSupportObjectName() = 0;              // 18 (0xc15cb7)
    virtual uint32_t GetUpperSupportObjectGuid() = 0;                 // 19
    virtual int32_t GetSupportSpacing() = 0;                          // 20 (0x262980)
    virtual uint32_t GetSupportLayout() = 0;                          // 21 (0x2629a0)
    virtual uint32_t GetVariant() = 0;                                // 22 (0x2b6360)
};

// cITSProductFireplace (12 slots of its own): the objects a fireplace and its chimney are put together from.
class cITSProductFireplace : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x4b5f3733;

    cITSProductFireplace(); // 0xc23bce

    virtual void SetFireplaceId(uint32_t id) = 0;                        // 0  (0xc23ff1)
    virtual void SetMantleObjectName(const char *name) = 0;              // 1  (0xc23fbe)
    virtual void SetChimneyHearthObjectName(const char *name) = 0;       // 2  (0xc23f44)
    virtual void SetChimneyTopObjectName(const char *name) = 0;          // 3  (0xc23f69)
    virtual void SetChimneyTopFPObjectName(const char *name) = 0;        // 4  (0xc23f8e)
    virtual void SetChimneyFoundationObjectName(const char *name) = 0;   // 5  (0xc151a7)
    virtual uint32_t GetFireplaceId() = 0;                               // 6  (0xc14fc6)
    virtual const char *GetMantleObjectName() = 0;                       // 7  (0xc23eab)
    virtual const char *GetChimneyHearthObjectName() = 0;                // 8  (0xc23e59)
    virtual const char *GetChimneyTopObjectName() = 0;                   // 9  (0xc23e6c)
    virtual const char *GetChimneyTopFPObjectName() = 0;                 // 10 (0xc23e7f)
    virtual const char *GetChimneyFoundationObjectName() = 0;            // 11 (0xc15215)
};

// The objects a flight of modular stairs is put together from.
enum class StairPiece : uint32_t {
    Landing = 0,
    Placeholder = 1,
    Step = 2,
    TopStep = 3,
    BottomStep = 4,
};
constexpr uint32_t kStairPieceCount = 5;

// cITSProductModularStairs (2 slots of its own).
class cITSProductModularStairs : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x2b394006;

    cITSProductModularStairs(); // 0xc23766

    virtual void SetObjectGuid(uint32_t guid, StairPiece piece) = 0; // 0 (0xc23b57): nothing for a piece there is not
    virtual uint32_t GetObjectGuid(StairPiece piece) = 0;            // 1 (0xc23a21): 0 for a piece there is not
};

// cITSProductRoof (8 slots of its own).
class cITSProductRoof : public virtual cITSProduct32BitGUID {
public:
    static constexpr uint32_t kIid = 0x8b79864b;

    cITSProductRoof(); // 0xc24705

    virtual void SetRoofId(uint32_t id) = 0;                       // 0 (0xc24b73)
    virtual void SetDefaultRoofPatternName(const char *name) = 0;  // 1 (0xc151d7)
    virtual void SetRoofFloorPatternName(const char *name) = 0;    // 2 (0xc16a73)
    virtual void SetSlope(float slope) = 0;                        // 3 (0xc24b36): rise over run, kept within (0, 3]
    virtual uint32_t GetRoofId() = 0;                              // 4 (0xc24c1a)
    virtual const char *GetDefaultRoofPatternName() = 0;           // 5 (0xc15233)
    virtual const char *GetRoofFloorPatternName() = 0;             // 6 (0xc16955)
    virtual float GetSlope() = 0;                                  // 7 (0xa101c0)
};
