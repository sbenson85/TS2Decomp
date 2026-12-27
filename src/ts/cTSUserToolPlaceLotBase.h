#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "ts/cTSNHoodUserToolBase.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// LotPlopTunables globals owned by cTSUserToolPlaceLotBase (see standalone/owned_statics.cpp).
TS2_OWNED_STATIC(bool, 10deef0);  // .bss: false — LotPlopTunables loaded flag (0x7aa103 / 0x7ac206)
TS2_OWNED_STATIC(float, 1049aa8); // .data: 0.5f — tan(MaxLotSlope * 3.14f / 180.0f) (0x7ac206)
TS2_OWNED_STATIC(float, 1049aac); // .data: 3.0f — HighlightOffsetAboveTerrain (0x7ac206)

class cITSNeighborhood;
class cITSNHoodTerrain;

// Vector of counted occupant references allocated through GZServiceAllocator (0x22589e / 0x4a7490).
using PlaceLotRefVector = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;
static_assert(sizeof(PlaceLotRefVector) == 0x0c, "PlaceLotRefVector size");

// Preview state subobject embedded in cTSUserToolPlaceLotBase at +0xac (0x30 bytes; ctor 0x7aa18f, dtor 0x7aa27e).
struct PlaceLotPreview {
    PlaceLotPreview();  // 0x7aa18f
    ~PlaceLotPreview(); // 0x7aa27e

    int32_t mRect[4];                  // +0x00 (uninitialized in ctor)
    bool mValid;                       // +0x10 (false in ctor)
    int32_t mOrientation;              // +0x14 (-1 in ctor)
    uint8_t mDrawEdges;                // +0x18 (uninitialized in ctor)
    bool mModelAddedToScene;           // +0x19 (false in ctor)
    cIGZUnknown *mLotHighlight;        // +0x1c (counted)
    cIGZUnknown *mEdgeHighlights[4];   // +0x20 (counted array, destroyed [3]..[0])
};
static_assert(offsetof(PlaceLotPreview, mRect) == 0x00, "PlaceLotPreview mRect offset");
static_assert(offsetof(PlaceLotPreview, mValid) == 0x10, "PlaceLotPreview mValid offset");
static_assert(offsetof(PlaceLotPreview, mOrientation) == 0x14, "PlaceLotPreview mOrientation offset");
static_assert(offsetof(PlaceLotPreview, mDrawEdges) == 0x18, "PlaceLotPreview mDrawEdges offset");
static_assert(offsetof(PlaceLotPreview, mModelAddedToScene) == 0x19, "PlaceLotPreview mModelAddedToScene offset");
static_assert(offsetof(PlaceLotPreview, mLotHighlight) == 0x1c, "PlaceLotPreview mLotHighlight offset");
static_assert(offsetof(PlaceLotPreview, mEdgeHighlights) == 0x20, "PlaceLotPreview mEdgeHighlights offset");
static_assert(sizeof(PlaceLotPreview) == 0x30, "PlaceLotPreview size");

// cTSUserToolPlaceLotBase (vtable 0xdfeca8, 44 slots, 0xe8 bytes): base class for neighbourhood lot placement tools.
class cTSUserToolPlaceLotBase : public cTSNHoodUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xdfeca8; // 44 slots

    cTSUserToolPlaceLotBase();           // 0x7aa103
    ~cTSUserToolPlaceLotBase() override; // 0x7aa1dd (deleting dtor slot 16: 0x7aa2cd)

    // Overridden cITSUserTool / cTSNHoodUserToolBase slots
    bool Init(uint32_t a1) override;       // 4: 0x7ab479
    bool Shutdown() override;              // 5: 0x7ac8a2
    bool UnidentifiedSlot14() override;    // 14: 0x7aaeb5

    // cTSUserToolPlaceLotBase own virtuals (slots 38..43)
    virtual bool AlignLotEdges(const int32_t *rect, bool skipFlatten);                              // 38: 0x7ab070 (ret 8)
    virtual void CollectEdgeOccupants(const int32_t *rect, int32_t edge, PlaceLotRefVector *outVec); // 39: 0x7ab440 (ret 0xc)
    virtual void MergeOccupants(const PlaceLotRefVector *src, PlaceLotRefVector *dst);              // 40: 0x7abcb8 (ret 8)
    virtual bool FindCompatibleEdgeHeight(const PlaceLotRefVector *items, float *outHeight,
                                          bool useInitial);                                         // 41: 0x7aacbe (ret 0xc)
    virtual void SetOccupantRectHeights(const PlaceLotRefVector *items, float height);              // 42: 0x7ab309 (ret 8)
    virtual void AddUniqueOccupant(cIGZUnknown *item, PlaceLotRefVector *outVec);                   // 43: 0x7aa5d7 (ret 8)

    // Private / helper functions
    static void __cdecl LoadLotPlopTunables();                                                     // 0x7ac206
    static void __stdcall PostNeighborhoodMessage(uint32_t msgType, uint32_t data1,
                                                  uint32_t data2, uint32_t data3);                 // 0x79a97c
    static void __stdcall ComputeEdgeRect(int32_t edge, const int32_t *inRect, int32_t *outRect);  // 0x7ab38c
    void ClearPreviewScene();                                                                      // 0x7ac554
    void AlignSurroundingEdgeOccupants(const int32_t *rect, int32_t skipEdge, float targetHeight); // 0x7aaf1b
    void SnapTerrainRectHeights(const int32_t *rect);                                              // 0x7ac705

    cITSNeighborhood *mPlaceNeighborhood; // +0x78 (counted)
    cITSNHoodTerrain *mPlaceTerrain;      // +0x7c (counted)
    bool mEdgeEnabled[4];                 // +0x80
    float mEdgeHeights[4];                // +0x84
    bool mPlaceLotInitialized;            // +0x94
    bool mCancelled;                 // +0x95 (CancelTool was called; slot 14, 0x7aaeb5, answers it)
    int32_t mPlaceMaxTileX;               // +0x98
    int32_t mPlaceMaxTileY;               // +0x9c
    int32_t mPlaceWidth;                  // +0xa0
    int32_t mPlaceHeight;                 // +0xa4
    float mPlaceTerrainCellSize;          // +0xa8
    union {
        PlaceLotPreview mPreview;         // +0xac (0x30 bytes; manual lifetime for exact 0x7aa1dd release order)
    };
    cIGZUnknown *mOccupantMgr;            // +0xdc (counted)
    cIGZUnknown *mTerrainFx;              // +0xe0 (counted)
    cIGZUnknown *mLotPreviewNode;         // +0xe4 (counted)
};
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceNeighborhood) == 0x78, "mPlaceNeighborhood offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceTerrain) == 0x7c, "mPlaceTerrain offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mEdgeEnabled) == 0x80, "mEdgeEnabled offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mEdgeHeights) == 0x84, "mEdgeHeights offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceLotInitialized) == 0x94, "mPlaceLotInitialized offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mCancelled) == 0x95, "mCancelled offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceMaxTileX) == 0x98, "mPlaceMaxTileX offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceMaxTileY) == 0x9c, "mPlaceMaxTileY offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceWidth) == 0xa0, "mPlaceWidth offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceHeight) == 0xa4, "mPlaceHeight offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPlaceTerrainCellSize) == 0xa8, "mPlaceTerrainCellSize offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mPreview) == 0xac, "mPreview offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mOccupantMgr) == 0xdc, "mOccupantMgr offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mTerrainFx) == 0xe0, "mTerrainFx offset");
static_assert(offsetof(cTSUserToolPlaceLotBase, mLotPreviewNode) == 0xe4, "mLotPreviewNode offset");
static_assert(sizeof(cTSUserToolPlaceLotBase) == 0xe8, "cTSUserToolPlaceLotBase size");

struct cTSUserToolPlaceLotBaseAdapters {
    static PlaceLotPreview *__fastcall PreviewConstruct(PlaceLotPreview *self, void *);
    static void __fastcall PreviewDestruct(PlaceLotPreview *self, void *);
    static cTSUserToolPlaceLotBase *__fastcall Construct(cTSUserToolPlaceLotBase *self, void *);
    static void __fastcall Destruct(cTSUserToolPlaceLotBase *self, void *);
    static cTSUserToolPlaceLotBase *__fastcall DeletingDestructor(cTSUserToolPlaceLotBase *self, void *,
                                                                  uint32_t flags);
    static bool __fastcall Init(cTSUserToolPlaceLotBase *self, void *, uint32_t a1);
    static bool __fastcall Shutdown(cTSUserToolPlaceLotBase *self, void *);
    static bool __fastcall UnidentifiedSlot14(cTSUserToolPlaceLotBase *self, void *);
    static bool __fastcall AlignLotEdges(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                         bool skipFlatten);
    static void __fastcall CollectEdgeOccupants(cTSUserToolPlaceLotBase *self, void *, const int32_t *rect,
                                                int32_t edge, PlaceLotRefVector *outVec);
    static void __fastcall MergeOccupants(cTSUserToolPlaceLotBase *self, void *, const PlaceLotRefVector *src,
                                          PlaceLotRefVector *dst);
    static bool __fastcall FindCompatibleEdgeHeight(cTSUserToolPlaceLotBase *self, void *,
                                                    const PlaceLotRefVector *items, float *outHeight, bool useInitial);
    static void __fastcall SetOccupantRectHeights(cTSUserToolPlaceLotBase *self, void *, const PlaceLotRefVector *items,
                                                  float height);
    static void __fastcall AddUniqueOccupant(cTSUserToolPlaceLotBase *self, void *, cIGZUnknown *item,
                                             PlaceLotRefVector *outVec);
    static void __fastcall PostNeighborhoodMessage(cTSUserToolPlaceLotBase *self, void *, uint32_t msgType,
                                                   uint32_t data1, uint32_t data2, uint32_t data3);
    static void __fastcall ClearPreviewScene(cTSUserToolPlaceLotBase *self, void *);
};
