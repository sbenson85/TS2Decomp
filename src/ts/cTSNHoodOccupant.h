#pragma once
// Neighbourhood decoration occupants (neighbourhood campaign, lane 261216a): the base cTSNHoodOccupant (0x28 bytes,
// vtable 0xdd46c4) and its two model-backed concrete subclasses cTSNHoodFloraOccupant (0x34 bytes, vtables 0xdd4710 /
// 0xdd475c) and cTSNHoodPropOccupant (0x34 bytes, vtables 0xdd4934 / 0xdd4980), plus the two shared product-model
// bounds/height helpers (0x559390, 0x558f80). RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): real C++ classes deriving from their RTTI interfaces with compiler-emitted
// vtables. cTSNHoodOccupantManager::CreateFloraOccupant / CreatePropOccupant construct our C++ classes directly, so no
// live original code creates Flora or Prop with game vtables (their old bodies are in effect through callers and trapped).
// cTSNHoodOccupant's base methods remain hooked at their RVAs because unported Road subclasses still inherit them.
#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"
#include "ts/cITSCatalogProduct.h"

#include <cfloat>
#include <cstddef>
#include <cstdint>

class cIGZString;

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// The neighbourhood-object catalog product face (cTSProductNeighborhoodObject's +348 face, game vtable 0xe93118, 14
// slots; returned by cITSCatalog::FindExtra). Shares the standard product virtual-base layout (cIGZUnknown at vbtable
// entry 1, cIProductMaterial at entry 2, cIProductIdentity<uint32_t> at entry 3).
class cITSProductNeighborhoodObject : public virtual cIGZUnknown,
                                      public virtual cIProductMaterial,
                                      public virtual cIProductIdentity<uint32_t> {
public:
    // nTSCatalogProducts::cITSProductNeighborhoodObject (ts/cITSProductCatalogObjects.h) is the whole interface:
    // slots 0-6 set the kind, the model's name, the flags "allowed in a lot", "removed when a lot is placed" and
    // "allowed on a road", the surface and the height, and slots 7-13 answer them. The neighbourhood's occupants call
    // 6, 8, 9 (GetProductFlag: allowed in a lot) and 13.
    virtual void UnidentifiedNeighborhoodObjectSlot0() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot1() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot2() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot3() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot4() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot5() = 0;
    virtual void SetHeight(float height) = 0;               // slot 6 (0xa103ad)
    virtual void UnidentifiedNeighborhoodObjectSlot7() = 0;
    virtual const cIGZString *GetModelName() = 0;           // slot 8 (0xc16e4f)
    virtual bool GetProductFlag() = 0;                      // slot 9 (0xc16d87: byte at product -0x30)
    virtual void UnidentifiedNeighborhoodObjectSlot10() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot11() = 0;
    virtual void UnidentifiedNeighborhoodObjectSlot12() = 0;
    virtual float GetHeight() = 0;                          // slot 13 (0xa101b1)
};

// Primary interface of all neighbourhood decoration occupants (interface id 0x0bfeb839, 18 slots).
class cITSNHoodOccupant : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0bfeb839;

    virtual uint8_t GetOccupantType() = 0;                                         // slot 3 (1 = flora, 8 = prop)
    virtual uint32_t GetLayer() = 0;                                               // slot 4 (0 = flora, 3 = prop)
    virtual void SetPosition(const float *pos) = 0;                                // slot 5 (0x55a5f0)
    virtual void GetPosition(float *outPos) = 0;                                   // slot 6 (0x5598c0)
    virtual void GetBounds(float *outMin, float *outMax) = 0;                      // slot 7 (0x5597a0) eax-ignored: eax holds spilled outMax from final store; no caller reads it
    virtual void GetTileBounds(int32_t *outBounds) = 0;                            // slot 8 (0x559ac0)
    virtual bool IntersectsBounds(const float *minPt, const float *maxPt) = 0;     // slot 9 (0x559c90)
    virtual void SetSceneNode(nGZSceneGraph::cICompositionTreeNode *node) = 0;     // slot 10 (folded 0x20daf0)
    virtual nGZSceneGraph::cICompositionTreeNode *GetSceneNode() = 0;              // slot 11 (folded 0x149d00)
    virtual cITSProductNeighborhoodObject *GetCatalogResource() = 0;               // slot 12 (0x6c6b0 / 0x1457d0)
    virtual bool GetProductFlag() = 0;                                             // slot 13 (0x144910 / 0x559cd0)
    virtual ~cITSNHoodOccupant() = default;                                        // slot 14 (deleting dtor)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                           // slot 15 (0x55a840 / 0x55a7d0 / 0x55a8e0)
    virtual bool Read(ifaces::cIGZIStream *stream) = 0;                            // slot 16 (0x55a0a0)
    virtual void ComputeBounds(float *outMin, float *outMax) = 0;                  // slot 17 (pure / 0x558da0)
};

// Secondary interface of cTSNHoodFloraOccupant (+0x28, interface id 0x4bd0e45b, 11 slots).
class cITSNHoodFloraOccupant : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4bd0e45b;

    virtual cITSNHoodOccupant *AsOccupant() = 0;                             // slot 3 (0x558d80)
    virtual void SetProduct(cITSProductNeighborhoodObject *product) = 0;     // slot 4 (0x55a590)
    virtual bool GetModelName(cIGZString *outName) = 0;                      // slot 5 (0x5597e0)
    virtual void SetRotation(float degrees) = 0;                             // slot 6 (0x55a770)
    virtual float GetRotation() = 0;                                         // slot 7 (0x559920)
    virtual float GetHeight() = 0;                                           // slot 8 (0x559840)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                     // slot 9 (thunk 0x55a82d -> 0x55a7d0)
    virtual bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) = 0; // slot 10 (0x559f50)
};

// Secondary interface of cTSNHoodPropOccupant (+0x28, interface id 0x2c0c10c8, 11 slots).
class cITSNHoodPropOccupant : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2c0c10c8;

    virtual cITSNHoodOccupant *AsOccupant() = 0;                             // slot 3 (0x558d80)
    virtual void SetProduct(cITSProductNeighborhoodObject *product) = 0;     // slot 4 (0x55a590)
    virtual bool GetModelName(cIGZString *outName) = 0;                      // slot 5 (0x5597e0)
    virtual void SetRotation(float degrees) = 0;                             // slot 6 (0x55a770)
    virtual float GetRotation() = 0;                                         // slot 7 (0x559920)
    virtual float GetHeight() = 0;                                           // slot 8 (0x559840)
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                     // slot 9 (thunk 0x55a938 -> 0x55a8e0)
    virtual bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) = 0; // slot 10 (0x55a120)
};

// 0x559390 (__cdecl): loads `product`'s CRES resource (appending "_cres" if absent, retrying with product's material
// resource group on miss), locates its first shape-reference node, transforms its bounding box by `position` and a Z
// rotation of `rotationDegrees` degrees, and stores the 6-float AABB into `*outBox`. Returns true on success.
__declspec(noinline) bool __cdecl ComputeProductTransformedBounds(cITSProductNeighborhoodObject *product,
                                                                  nGZSceneGraph::cBoundBox *outBox,
                                                                  const float *position,
                                                                  float rotationDegrees);

// 0x558f80 (__cdecl): loads `product`'s CRES resource as above, queries the shape-reference node's untransformed
// bounding box, and stores `maxZ - minZ` into `*outHeight`. Returns true on success.
__declspec(noinline) bool __cdecl ComputeProductHeight(cITSProductNeighborhoodObject *product, float *outHeight);

// Base neighbourhood occupant (0x28 bytes, game vtable 0xdd46c4).
class cTSNHoodOccupant : public cITSNHoodOccupant {
public:
    static constexpr uint32_t kVTable = 0xdd46c4;
    static constexpr uint32_t kVersion = 2;

    cTSNHoodOccupant();
    ~cTSNHoodOccupant() override; // 0x558ae0 (non-deleting), 0x558bf0 (deleting, slot 14)

    bool QueryInterface(uint32_t riid, void **out) override;                     // slot 0, 0x559dd0
    uint32_t AddRef() override;                                                  // slot 1, folded 0x146a40
    uint32_t Release() override;                                                 // slot 2, 0x55a530
    void SetPosition(const float *pos) override;                                 // slot 5, 0x55a5f0
    void GetPosition(float *outPos) override;                                    // slot 6, 0x5598c0
    void GetBounds(float *outMin, float *outMax) override;                       // slot 7, 0x5597a0
    void GetTileBounds(int32_t *outBounds) override;                             // slot 8, 0x559ac0
    bool IntersectsBounds(const float *minPt, const float *maxPt) override;      // slot 9, 0x559c90
    void SetSceneNode(nGZSceneGraph::cICompositionTreeNode *node) override;      // slot 10, folded 0x20daf0
    nGZSceneGraph::cICompositionTreeNode *GetSceneNode() override;               // slot 11, folded 0x149d00
    cITSProductNeighborhoodObject *GetCatalogResource() override;                // slot 12, folded 0x6c6b0
    bool GetProductFlag() override;                                              // slot 13, folded 0x144910
    bool Write(ifaces::cIGZOStream *stream) override;                            // slot 15, 0x55a840
    bool Read(ifaces::cIGZIStream *stream) override;                             // slot 16, 0x55a0a0

    void InvalidateBounds()
    {
        mBoundsMin[0] = FLT_MAX;
        mBoundsMax[0] = -FLT_MAX;
    }

    float mPosition[3] = {0.0f, 0.0f, 0.0f};                             // +0x04
    uint32_t mRefCount = 0;                                              // +0x10
    nGZSceneGraph::cICompositionTreeNode *mSceneNode = nullptr;          // +0x14
    // ORIGINAL-BUG: 0x558890 / 0x558910 leave mBoundsMin[1] (+0x1c) and mBoundsMax[1] (+0x24) uninitialised while
    // mBoundsMax[0] < mBoundsMin[0] marks bounds invalid, and cTSNHoodOccupant::Write (0x55a840) persists them as-is;
    // our constructor zero-initialises both.
    float mBoundsMin[2] = {FLT_MAX, 0.0f};                               // +0x18
    float mBoundsMax[2] = {-FLT_MAX, 0.0f};                              // +0x20
};

static_assert(sizeof(cTSNHoodOccupant) == 0x28, "cTSNHoodOccupant size");
static_assert(offsetof(cTSNHoodOccupant, mPosition) == 0x04);
static_assert(offsetof(cTSNHoodOccupant, mRefCount) == 0x10);
static_assert(offsetof(cTSNHoodOccupant, mSceneNode) == 0x14);
static_assert(offsetof(cTSNHoodOccupant, mBoundsMin) == 0x18);
static_assert(offsetof(cTSNHoodOccupant, mBoundsMax) == 0x20);

// Shared base for the two product-backed occupant subclasses (cTSNHoodFloraOccupant and cTSNHoodPropOccupant), which
// share identical layout (+0x2c rotation, +0x30 product) and identical bodies for slots +0/{12,13,17} and +0x28/{3..8}.
template <class Face>
class cTSNHoodModelOccupantBase : public cTSNHoodOccupant, public Face {
public:
    cTSNHoodModelOccupantBase() = default;
    ~cTSNHoodModelOccupantBase() override
    {
        if (mProduct) mProduct->Release();
    }

    uint32_t AddRef() override { return cTSNHoodOccupant::AddRef(); }
    uint32_t Release() override { return cTSNHoodOccupant::Release(); }

    // +0 overrides differing from cTSNHoodOccupant's defaults
    cITSProductNeighborhoodObject *GetCatalogResource() override { return mProduct; }              // slot 12 (0x1457d0)
    bool GetProductFlag() override { return mProduct ? mProduct->GetProductFlag() : true; }        // slot 13 (0x559cd0)
    void ComputeBounds(float *outMin, float *outMax) override;                                     // slot 17 (0x558da0)

    // +0x28 shared face methods
    cITSNHoodOccupant *AsOccupant() override { return static_cast<cTSNHoodOccupant *>(this); }     // slot 3 (0x558d80)
    void SetProduct(cITSProductNeighborhoodObject *product) override;                              // slot 4 (0x55a590)
    bool GetModelName(cIGZString *outName) override;                                               // slot 5 (0x5597e0)
    void SetRotation(float degrees) override;                                                      // slot 6 (0x55a770)
    float GetRotation() override { return mRotation; }                                             // slot 7 (0x559920)
    float GetHeight() override;                                                                    // slot 8 (0x559840)

    using cTSNHoodOccupant::Read;

    float mRotation = 0.0f;                              // +0x2c (degrees)
    cITSProductNeighborhoodObject *mProduct = nullptr;   // +0x30 (counted)
};

// Neighbourhood flora occupant (0x34 bytes, game vtables 0xdd4710 +0 / 0xdd475c +0x28).
class cTSNHoodFloraOccupant : public cTSNHoodModelOccupantBase<cITSNHoodFloraOccupant> {
public:
    static constexpr uint32_t kVTable = 0xdd4710;
    static constexpr uint32_t kFaceVTable = 0xdd475c;
    static constexpr uint8_t kOccupantType = 1;
    static constexpr uint32_t kLayer = 0;
    static constexpr uint8_t kVersion = 8;

    cTSNHoodFloraOccupant();            // 0x558890
    ~cTSNHoodFloraOccupant() override;  // 0x558b70 (slot 14)

    bool QueryInterface(uint32_t riid, void **out) override;                     // slot 0, 0x559d70 (thunk 0x559db9)
    uint8_t GetOccupantType() override { return kOccupantType; }                 // slot 3, folded 0x144910
    uint32_t GetLayer() override { return kLayer; }                              // slot 4, folded 0x6c6b0
    bool Write(ifaces::cIGZOStream *stream) override;                            // slot 15 / +0x28 slot 9, 0x55a7d0 (thunk 0x55a82d)
    bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) override;        // +0x28 slot 10, 0x559f50

    using cTSNHoodOccupant::Read;
};

static_assert(sizeof(cTSNHoodFloraOccupant) == 0x34, "cTSNHoodFloraOccupant size");
static_assert(offsetof(cTSNHoodFloraOccupant, mRotation) == 0x2c);
static_assert(offsetof(cTSNHoodFloraOccupant, mProduct) == 0x30);

// Neighbourhood prop occupant (0x34 bytes, game vtables 0xdd4934 +0 / 0xdd4980 +0x28).
class cTSNHoodPropOccupant : public cTSNHoodModelOccupantBase<cITSNHoodPropOccupant> {
public:
    static constexpr uint32_t kVTable = 0xdd4934;
    static constexpr uint32_t kFaceVTable = 0xdd4980;
    static constexpr uint8_t kOccupantType = 8;
    static constexpr uint32_t kLayer = 3;
    static constexpr uint8_t kVersion = 8;

    cTSNHoodPropOccupant();            // 0x558910
    ~cTSNHoodPropOccupant() override;  // 0x558c20 (slot 14)

    bool QueryInterface(uint32_t riid, void **out) override;                     // slot 0, 0x559e00 (thunk 0x559e49)
    uint8_t GetOccupantType() override { return kOccupantType; }                 // slot 3, 0x559c50
    uint32_t GetLayer() override { return kLayer; }                              // slot 4, folded 0x18c4d0
    bool Write(ifaces::cIGZOStream *stream) override;                            // slot 15 / +0x28 slot 9, 0x55a8e0 (thunk 0x55a938)
    bool Read(ifaces::cIGZIStream *stream, uint32_t subVersion) override;        // +0x28 slot 10, 0x55a120

    using cTSNHoodOccupant::Read;
};

static_assert(sizeof(cTSNHoodPropOccupant) == 0x34, "cTSNHoodPropOccupant size");
static_assert(offsetof(cTSNHoodPropOccupant, mRotation) == 0x2c);
static_assert(offsetof(cTSNHoodPropOccupant, mProduct) == 0x30);

// Hook adapters for cTSNHoodOccupant's base RVAs (still referenced by unported Road subclasses' vtables and calls).
struct cTSNHoodOccupantAdapters {
    using Self = cTSNHoodOccupant;
    static void __fastcall Destruct(Self *self, void *);                                               // 0x558ae0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x558bf0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);              // 0x559dd0
    static uint32_t __fastcall Release(Self *self, void *);                                            // 0x55a530
    static void __fastcall SetPosition(Self *self, void *, const float *pos);                          // 0x55a5f0
    static void __fastcall GetPosition(Self *self, void *, float *outPos);                             // 0x5598c0
    static void __fastcall GetBounds(Self *self, void *, float *outMin, float *outMax);                // 0x5597a0 eax-ignored: eax holds spilled outMax from final store; no caller reads it
    static void __fastcall GetTileBounds(Self *self, void *, int32_t *outBounds);                      // 0x559ac0
    static bool __fastcall IntersectsBounds(Self *self, void *, const float *minPt, const float *maxPt); // 0x559c90
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);                     // 0x55a840
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);                      // 0x55a0a0
};
