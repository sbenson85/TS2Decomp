#pragma once
// cTSSliceImposterCreator (lane 261129n, row LT2 0xb5 lane C; docs/subsystems/scenegraph/ntssg-lot-imposter.md, "LT2
// 0xb5 cluster scout"): the lot imposter manager's +0xb0 member, which cuts a lot into horizontal slices at a set of
// heights and renders each slice's floor level into an image the imposter's slice materials use. Global class (RTTI
// .?AVcTSSliceImposterCreator@@), 0x88 bytes, vtable 0xe85fec with one slot (the deleting destructor 0xb51410).
// RVAs 1.18.0.187. Names of members and fields are ours (tentative unless the status entry says otherwise).
//
// This file holds its layout, construction and destruction, the slice heights (a set of {height, tolerance} kept in
// order with the tolerance as slack, mirrored into a vector of plain heights), the slice bounds, the setters, the slice
// images' getter, the level records' vector pieces and the occupied-tile scan (lane 261129n), and the rendering (lane
// 261130f): RenderLevel draws each floor level into its own image; SetSize cuts the occupied tiles of each level image
// out onto slice pages (texture atlases of the level size, a border of repeated edge texels around each tile) and keeps
// one quad per tile; SetTarget writes those quads into the imposter's mesh builder as two groups per page (the front
// face and the back face), and AddMaterials / AssignMaterials make one material per page and bind it to both groups.
// The free helpers here (ConvertImage, LoadTextureImage, SurfaceToImage) copy images in and out of buffers and textures
// for the lot imposter manager.
//
// Standalone shape (docs/standalone-shape.md): our objects carry our vtable; the manager is the only owner (its
// constructor and destructor build and destroy this member inline through 0xb51100 / 0xb51300), and the deleting
// destructor is hooked at 0xb51410 for any image caller.
#include "gz/cTextureAtlas.h"
#include "rz/cRZString.h"
#include "sg/cImageData.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <memory>
#include <set>
#include <utility>
#include <vector>

class cIGZBuffer;
class cIGZUnknown;
namespace nGZGraphic4 {
class cISurface;
}
namespace nGZSceneGraph {
class cIIndexedMeshBuilder;
class cIShape;
class cIViewerRefNode;
} // namespace nGZSceneGraph

class cTSSliceImposterCreator {
public:
    static constexpr uint32_t kSize = 0x88; // what 0xb51410 frees

    // A slice height with its tolerance (the set's element, 8 bytes).
    struct SliceHeight {
        float mHeight;
        float mTolerance;

        // 0xb510d0 (__thiscall, ret 8, returns this): both stored, then a negative tolerance clamped to 0 (NaN kept).
        SliceHeight(float height, float tolerance);
        // 0xb513e0 (__thiscall, ret 4): below `other` by more than the larger of the two tolerances, so heights within
        // tolerance of each other are equivalent and the set keeps the first one added.
        bool operator<(const SliceHeight &other) const;
        // The plain height (0xb51000 copies the first word of each node into the heights vector).
        operator float() const { return mHeight; }

        // The hook shape of the constructor (this in ecx).
        static SliceHeight *__fastcall Construct(SliceHeight *self, void *, float height, float tolerance);
    };
    static_assert(sizeof(SliceHeight) == 8);

    using SliceSet = std::set<SliceHeight>;

    // The heights in order (std::vector<float>), rebuilt from the set when its size differs.
    class HeightArray : public std::vector<float> {
    public:
        // 0xb50a70 (__thiscall, ret 8): vector::_Assign_counted_range from `count` set nodes starting at `first`
        // (the heights copied by 0xb51000, cTSDelauneyMesh::CopyIndices: its first-word copy serves both sets).
        void AssignCounted(SliceSet::const_iterator first, size_t count);
    };

    // One occupied tile of a level as SetSize places it (36 bytes, copied whole): the tile's corners in the lot's plane
    // (y mirrored about the middle of the bounds: origin y + extent y less y), its rectangle on its slice page and the
    // page (-1 when no page had room; SetTarget skips those).
    struct Quad {
        float mX0, mY0; // +0x00 the first corner
        float mX1, mY1; // +0x08 the opposite corner
        float mU0, mV0; // +0x10 the page rectangle's first corner (0..1, inside the border)
        float mU1, mV1; // +0x18 its opposite corner
        int32_t mPage;  // +0x20
    };
    static_assert(sizeof(Quad) == 36 && offsetof(Quad, mPage) == 0x20);

    // One floor level's record (24 bytes; SetSize 0xb52300 makes them): the occupied tiles (FindOccupiedTiles'
    // pairs) and its quads.
    struct LevelRecord {
        std::vector<std::pair<int32_t, int32_t>> mTiles; // +0x00
        std::vector<Quad> mQuads;                        // +0x0c

        LevelRecord() = default;
        // 0xb51240 (__thiscall, ret 0xc, returns this): no tiles; takes over the quads passed by value.
        explicit LevelRecord(std::vector<Quad> quads) : mTiles(), mQuads(std::move(quads)) {}

        // The hook shape of the constructor (this in ecx, the vector by value on the stack).
        static LevelRecord *__fastcall Construct(LevelRecord *self, void *, std::vector<Quad> quads);
    };
    static_assert(sizeof(LevelRecord) == 24);

    // The level records (std::vector<LevelRecord>).
    class LevelArray : public std::vector<LevelRecord> {
    public:
        // 0xb50df0 (__thiscall, ret 8): vector::_Resize_reallocate<_Value_init_tag>: a new block of the geometric
        // growth (at least `newSize`), the new tail value-constructed, the old records moved over, destroyed and
        // freed. Its callers reach it only when `newSize` exceeds the capacity.
        void ResizeReallocate(size_t newSize, const void *valueInitTag);
    };

    // 0xb50c10 (__cdecl): std::_Destroy_range over level records (each record's quads, then its tiles).
    static void __cdecl DestroyRange(LevelRecord *first, LevelRecord *last, std::allocator<LevelRecord> &allocator);
    // 0xb51070 (__cdecl): std::_Uninitialized_value_construct_n: `count` empty records from `first`; returns the end.
    static LevelRecord *__cdecl ValueConstructN(LevelRecord *first, size_t count,
                                                std::allocator<LevelRecord> &allocator);

    // The slice pages' packers (std::vector<nGZGraphic4::cTextureAtlas>; the lot imposter manager's wall atlases are
    // the same instantiation, so its PlaceSlice and ClearAtlases reach the same three pieces).
    class AtlasArray : public std::vector<nGZGraphic4::cTextureAtlas> {
    public:
        // 0x3625f0 (__thiscall, ret 8): vector::_Resize_reallocate<_Value_init_tag> (reached only past the capacity).
        void ResizeReallocate(size_t newSize, const void *valueInitTag);
    };
    // 0x3621a0 (__cdecl): std::_Destroy_range over atlases.
    static void __cdecl DestroyAtlasRange(nGZGraphic4::cTextureAtlas *first, nGZGraphic4::cTextureAtlas *last,
                                          std::allocator<nGZGraphic4::cTextureAtlas> &allocator);
    // 0x362840 (__cdecl): std::_Uninitialized_value_construct_n: `count` empty atlases from `first`; returns the end.
    static nGZGraphic4::cTextureAtlas *__cdecl ValueConstructAtlasN(nGZGraphic4::cTextureAtlas *first, size_t count,
                                                                    std::allocator<nGZGraphic4::cTextureAtlas> &allocator);

    // SetSize's slice pages (a 0x18-byte local): square atlases of mPageSize texels, each placement grown by mBorder
    // on every side, at most mMaxPages pages (0: no limit; SetSize gives 0).
    struct PagePool {
        AtlasArray mPages;       // +0x00
        int32_t mPageSize;       // +0x0c
        int32_t mBorder;         // +0x10
        uint32_t mMaxPages;      // +0x14

        // 0xb515f0 (__thiscall, ret 0x14): a width x height rectangle (plus the border) on the first page with room,
        // else on a new page when the limit allows (a new page that cannot hold it is kept). `page` gets its index
        // and `uv0` / `uv1` its corners inside the border over the page size, and true; or `page` -1 and false.
        bool Place(int32_t width, int32_t height, uint32_t *page, float *uv0, float *uv1);
    };
    static_assert(sizeof(PagePool) == 0x18);

    // 0xb51970 (__cdecl): the part of `source`'s level 0 from `sourceUv0` (0..1 of its size, rounded down) copied to
    // `target`'s level 0 over the texels of `targetUv0` .. `targetUv1` (rounded outwards), with `border` texels more
    // on every side repeating the edge texels of the copied part. 32-bit texels; `sourceUv1` is not read (the copy
    // is as big as the target rectangle).
    static void __cdecl Compose(nGZSceneGraph::cIImageData *source, const float *sourceUv0, const float *sourceUv1,
                                nGZSceneGraph::cIImageData *target, const float *targetUv0, const float *targetUv1,
                                int32_t border);

    // 0xb51100: the name "imposter", level size 0x100, no images or heights, tolerance and half-gap limit 0.5; the
    // origin and extent are left unset.
    cTSSliceImposterCreator();
    cTSSliceImposterCreator(const cTSSliceImposterCreator &) = delete;
    cTSSliceImposterCreator &operator=(const cTSSliceImposterCreator &) = delete;
    // 0xb51300 (slot 0's body, deleting destructor 0xb51410): the members in reverse order.
    virtual ~cTSSliceImposterCreator();

    // 0xb518a0: drops what the last generation made: both image vectors released (storage kept), the heights and the
    // set emptied.
    __declspec(noinline) void Release();
    // 0xb518d0: the heights vector, then the set, emptied.
    __declspec(noinline) void ClearSliceHeights();
    // 0xb51440 (ret 4): `height` added with the current tolerance (nothing when within tolerance of one already there).
    __declspec(noinline) void AddSliceHeight(float height);
    // 0xb51550 (ret 0xc): `a` and `b` added, then from the lower of them up to (not including) the higher in steps
    // of |step| when that is above 0.
    __declspec(noinline) void AddSliceHeightRange(float a, float b, float step);

    // 0xb52b10: whether the heights vector holds one entry per slice.
    bool HeightsInSync() const;
    // 0xb518f0: the heights vector rebuilt from the set unless already in sync.
    void SyncHeights();
    // The level count: one level per slice height (the set's size; the folded getter 0x230120).
    uint32_t LevelCount() const { return static_cast<uint32_t>(mSlices.size()); }
    // 0xb517a0: the heights synced and one level image slot made per slice (the counted-pointer vector's resize,
    // the game's 0x2b5710).
    __declspec(noinline) void PrepareLevels();

    // 0xb52a80 (ret 4): slice `index`'s height (unchecked).
    float GetSliceHeight(int32_t index) const;
    // 0xb52a10 (ret 4): slice `index`'s lower bound: its height less half the gap to the slice below, at most the
    // half-gap limit (the limit alone for the first slice). The bounds come back unrounded: the original leaves the
    // height -/+ the margin on the x87 stack (double precision at the game's default mode) and its caller RenderLevel
    // goes on with it before storing, so they return double.
    double SliceBottom(int32_t index) const;
    // 0xb52a90 (ret 4): slice `index`'s upper bound: its height plus half the gap to the slice above, at most the
    // half-gap limit (the limit alone for the last slice).
    double SliceTop(int32_t index) const;

    // 0xb52d20 (ret 4): the name set through the string's slot 4 (FromChar).
    __declspec(noinline) void SetName(const char *name);
    // 0xb52d00 / 0xb52ce0 (ret 4): the origin / extent pairs copied (the manager gives (0, 0) and (64, 64)).
    __declspec(noinline) void SetOrigin(const float *xy);
    __declspec(noinline) void SetExtent(const float *xy);
    // The level texture size (the folded setter 0x2109b0, inlined by the manager).
    void SetLevelSize(uint32_t size) { mLevelSize = size; }

    // The slice images: the count (the folded 0xb52a00, signed) and 0xb52950 (ret 4): the image at `index` when
    // 0 <= index < count (counted and released again around the read, as a counted temporary), else null.
    int32_t ImageCount() const { return static_cast<int32_t>(mSliceImages.size()); }
    __declspec(noinline) nGZSceneGraph::cIImageData *Image(int32_t index);

    // 0xb52810 (__cdecl): the `tiles` x `tiles` tiles of `image`'s level 0 (a `size` x `size` 32-bit image; nothing
    // unless its pitch is size * 4) that hold any nonzero pixel, appended to `out` (cleared first) as (column, row) in
    // row-major order. `tiles` must not be 0 (the division traps).
    static void __cdecl FindOccupiedTiles(nGZSceneGraph::cIImageData *image, int32_t size, int32_t tiles,
                                          std::vector<std::pair<int32_t, int32_t>> *out);

    // 0xb517c0 (ret 0xc): level `index` drawn by `camera` (an orthographic view of the 64 x 64 lot, square on
    // the lot's middle) looking down from `height`, clipped to the slice's bounds, into the level's image (made
    // the first time, mLevelSize square); returns that image. The camera renders into the image through its own
    // target (the manager points it there first).
    nGZSceneGraph::cIImageData *RenderLevel(uint32_t index, nGZSceneGraph::cIViewerRefNode *camera, float height);
    // 0xb52300 (ret 4): the level images cut into `tiles` x `tiles` tiles; each occupied one copied onto a slice
    // page (pages made as needed, mLevelSize square, cleared to 0) with mBorder texels of its edge repeated round
    // it, and its quad kept. mPageCount becomes the number of pages.
    void SetSize(uint32_t tiles);
    // 0xb51ed0 (ret 4): the quads written into `builder` (reset first, finished last): per placed quad of each
    // level, a group "slicepage0_<page>" of four corners at the level's height, then per such quad in reverse
    // order a group "slicepage1_<page>" over the same corners wound the other way.
    void SetTarget(nGZSceneGraph::cIIndexedMeshBuilder *builder);
    // 0xb51c40 (ret 4): one ImposterDualPackedSliceMaterial "<name>SlicePage<page>Material" per page appended
    // to `materials` (its page, and the smoothing / alpha threshold properties when set).
    void AddMaterials(std::vector<fx::CountedRef<cIGZUnknown>> *materials);
    // 0xb52b20 (ret 4): each page's material bound on `shape` to both of the page's groups.
    void AssignMaterials(nGZSceneGraph::cIShape *shape);

    // 0xb52d30 (__cdecl): `image`'s level `level` copied into `buffer` (re-initialised in the buffer's own colour
    // type when its size differs). False for a missing image or buffer, a level past the count, a buffer that
    // will not lock, and (the original's inverted test) whenever the buffer had to be re-initialised.
    static bool __cdecl ConvertImage(nGZSceneGraph::cIImageData *image, uint32_t level, cIGZBuffer *buffer);
    // 0xb52e30 (__cdecl): the texture named `name` (the texture manager's), face 0, level 0, read into `image`
    // through SurfaceToImage. False when there is no such texture or surface.
    static bool __cdecl LoadTextureImage(const char *name, nGZSceneGraph::cIImageData *image, bool flip);
    // 0xb52f40 (__cdecl): `surface` copied into a staging surface, converted into a surface of `image`'s level 0
    // size and pixel format, and its rows copied into `image`'s level 0 (bottom row first when `flip`). False
    // when a surface cannot be made or the copy into staging fails.
    static bool __cdecl SurfaceToImage(nGZGraphic4::cISurface *surface, nGZSceneGraph::cIImageData *image, bool flip);

    // A cRZString member built and destroyed by hand, as the original's inlined code does.
    struct Name {
        union {
            cRZString s;
        };
        Name() { s.Construct(); }
        explicit Name(const char *text) { s.Construct(text); }
        Name(const Name &) = delete;
        Name &operator=(const Name &) = delete;
        ~Name() { s.Destruct(); }
    };
    static_assert(sizeof(Name) == 0x20);

    // The counted image vectors (std::vector of counted pointers; the game's resize is 0x2b5710, its destroy
    // 0x14c060).
    using ImageVector = std::vector<fx::CountedRef<nGZSceneGraph::cIImageData>>;

    // vtable +0x00
    Name mName{"imposter"};       // +0x04 the materials' name prefix
    uint32_t mLevelSize = 0x100;  // +0x24 the level and page texture size
    ImageVector mLevelImages;     // +0x28 one image per level (RenderLevel's)
    ImageVector mSliceImages;     // +0x34 the slice pages (SetSize's)
    float mOrigin[2];             // +0x40 (unset until SetOrigin)
    float mExtent[2];             // +0x48 (unset until SetExtent)
    HeightArray mHeights;         // +0x50
    SliceSet mSlices;             // +0x5c (its size at +0x60)
    int32_t mBorder = 1;          // +0x64 the texels repeated round each tile on its page
    float mTolerance = 0.5f;      // +0x68 the tolerance new heights get
    float mMaxHalfGap = 0.5f;     // +0x6c the half-gap limit of SliceBottom / SliceTop
    bool mSmooth = false;         // +0x70 the materials' "slicesSmooth" (nothing in the game sets it)
    float mAlphaThreshold = 0.0f; // +0x74 the materials' alpha mask threshold when above 0 (nothing sets it)
    LevelArray mLevels;           // +0x78
    uint32_t mPageCount = 0;      // +0x84 the slice pages SetSize made
};

struct cTSSliceImposterCreatorLayout {
    static_assert(offsetof(cTSSliceImposterCreator, mName) == 0x04);
    static_assert(offsetof(cTSSliceImposterCreator, mLevelSize) == 0x24);
    static_assert(offsetof(cTSSliceImposterCreator, mLevelImages) == 0x28);
    static_assert(offsetof(cTSSliceImposterCreator, mSliceImages) == 0x34);
    static_assert(offsetof(cTSSliceImposterCreator, mOrigin) == 0x40);
    static_assert(offsetof(cTSSliceImposterCreator, mExtent) == 0x48);
    static_assert(offsetof(cTSSliceImposterCreator, mHeights) == 0x50);
    static_assert(offsetof(cTSSliceImposterCreator, mSlices) == 0x5c);
    static_assert(offsetof(cTSSliceImposterCreator, mBorder) == 0x64);
    static_assert(offsetof(cTSSliceImposterCreator, mTolerance) == 0x68);
    static_assert(offsetof(cTSSliceImposterCreator, mMaxHalfGap) == 0x6c);
    static_assert(offsetof(cTSSliceImposterCreator, mSmooth) == 0x70);
    static_assert(offsetof(cTSSliceImposterCreator, mAlphaThreshold) == 0x74);
    static_assert(offsetof(cTSSliceImposterCreator, mLevels) == 0x78);
    static_assert(offsetof(cTSSliceImposterCreator, mPageCount) == 0x84);
    static_assert(sizeof(cTSSliceImposterCreator::ImageVector) == 0xc);
    static_assert(sizeof(cTSSliceImposterCreator) == cTSSliceImposterCreator::kSize, "layout: the size 0xb51410 frees");
};

// The hook shapes of the constructor, destructor and deleting destructor (this in ecx).
struct cTSSliceImposterCreatorAdapters {
    static cTSSliceImposterCreator *__fastcall Construct(cTSSliceImposterCreator *memory, void *);
    static void __fastcall Destruct(cTSSliceImposterCreator *self, void *);
    static cTSSliceImposterCreator *__fastcall DeletingDestructor(cTSSliceImposterCreator *self, void *, uint32_t flags);
};
