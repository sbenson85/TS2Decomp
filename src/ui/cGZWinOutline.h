#pragma once
#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

#include "game/owned.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "ui/cIGZWinOutline.h"
#include "gz/cGZWin.h"

// Disambiguates cIGZWinOutline::SetStyle / GetStyle (+0 slots 3, 4) from cGZWin::SetStyle / GetStyle (+4 slots 81, 80,
// which have different signatures and store mStyle) without adding vtable slots or bytes to the +0 face.
class cGZWinOutlineFace : public cIGZWinOutline {
public:
    void SetStyle(uint32_t bits) override; // slot 3 (folded 0x9517b4)
    uint32_t GetStyle() override;          // slot 4 (folded 0x255140)
};

// cGZWinOutline: a bevelled rectangle or arbitrary polygon outline window with optional solid fill (RVAs 1.18.0.187).
//
// Faces (RTTI order): cIGZWinOutline at +0 (vtable 0xe58760, 19 slots), cGZWin at +4 (vtable 0xe587b0, 173 slots).
// Size 0x130 (COM factory 0x92f6d9 allocates 0x130 and returns the +4 cGZWin face; deleting destructor 0x95f4c3 frees
// 0x130).
class cGZWinOutline : public cGZWinOutlineFace, public cGZWin {
public:
    static constexpr uint32_t kFaceVTable = 0xe58760; // cIGZWinOutline face (+0)
    static constexpr uint32_t kVTable = 0xe587b0;     // cGZWin face (+4)
    static constexpr uint32_t kSize = 0x130;
    static const void *OwnFaceVTable();
    static const void *OwnVTable();

    // Control manager named colour IDs loaded by the constructor (0x95f372).
    static constexpr uint32_t kDefaultDarkColorId = 0xa8963fad;
    static constexpr uint32_t kDefaultLightColorId = 0x08963faf;
    static constexpr uint32_t kDefaultBackgroundColorId = 0x68963f6f;

    // 0x92f6d9: COM class factory for cIGZWinOutline::kClassID (0x4303e5b6); returns the +4 cGZWin face.
    static cGZWin *__cdecl Create();

    cGZWinOutline();                    // 0x95f372
    ~cGZWinOutline() noexcept override; // 0x95f482 (deleting: +4 slot 170, 0x95f4c3, thunk 0x95f4bb)
    cGZWinOutline(const cGZWinOutline &) = delete;
    cGZWinOutline &operator=(const cGZWinOutline &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +4 adjustor thunks).
    using cGZWin::Self;
    bool QueryInterface(uint32_t riid, void **ppv) override;  // slot 0, 0x95fb0b (+4 thunk 0x95fb2d)
    uint32_t AddRef() override { return cGZWin::AddRef(); }   // slot 1 (folded 0x15e520; thunks 0x5cbe80/0x5cbe88)
    uint32_t Release() override { return cGZWin::Release(); } // slot 2 (0x932619; thunks 0x5cce00/0x5cce08)

    // cIGZWinOutline (+0).
    void SetOutlineStyle(uint32_t bits) { mOutlineStyle = bits; } // slot 3 (folded 0x9517b4)
    uint32_t GetOutlineStyle() const { return mOutlineStyle; }    // slot 4 (folded 0x255140)
    void SetColor(uint32_t index, uint8_t red, uint8_t green, uint8_t blue) override;    // slot 5, 0x95fbdf
    void GetColor(uint32_t index, uint8_t *red, uint8_t *green, uint8_t *blue) override; // slot 6, 0x95f9b6
    // Slots 7 and 8 share bodies with cGZWin slots 116 and 119 via compiler-emitted adjustor thunks.
    uint32_t GetNativeBackgroundColor() override { return cGZWin::GetNativeBackgroundColor(); } // slot 7 (thunk 0x95fa51)
    void SetNativeBackgroundColor(uint32_t native) override { cGZWin::SetNativeBackgroundColor(native); } // slot 8 (thunk 0x95fc91)
    void SetNativeDarkColor(uint32_t native) override;  // slot 9, 0x95fc53
    uint32_t GetNativeDarkColor() override;             // slot 10, 0x95fa23
    uint32_t GetNativeLightColor() override;            // slot 11, 0x95fa59
    void SetNativeLightColor(uint32_t native) override; // slot 12, 0x95fca1
    bool SetNodes(uint32_t count, const int32_t *pairs, bool fitToNodes, bool shrink) override; // slot 13, 0x95fcdf
    void FitToNodes(bool shrink) override;              // slot 14, 0x95fb35
    void GetNodeBounds(cGZRect *bounds) override;       // slot 15 (folded 0x6abfc7)
    uint32_t GetNodeCount() override;                   // slot 16, 0x95fa87
    bool GetNodes(int32_t *pairs) override;             // slot 17, 0x95fa9b
    cIGZWin *GetWindow() override { return static_cast<cGZWin *>(this); } // slot 18 (folded 0x1c04e0)

    // cGZWin overrides (+4).
    bool DoMessage(cGZMessage *message) override;                                     // slot 3, 0x95f65d
    void SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom) override;  // slot 64, 0x95fbb3
    bool Draw() override;                                                             // slot 101, 0x95f6b6

    // Non-virtual helpers.
    void BuildScanlines(); // 0x95f4e5: populates mScanlines with sorted polygon edge X intersections per scanline
    void ClearScanlines(); // 0x95f69f: clears mScanlines and resets mScanlinesBuilt

    // Fields past cIGZWinOutline (+0) and cGZWin (+4..+0xfb).
    uint32_t mOutlineStyle;                         // +0xfc kStyle* bitmask (default kStyleFlat)
    uint32_t mDarkColor;                            // +0x100 opaque 0xffrrggbb (index 1)
    uint32_t mLightColor;                           // +0x104 opaque 0xffrrggbb (index 2)
    int32_t mNodeCount;                             // +0x108 number of vertices in mNodes
    cGZPoint *mNodes;                               // +0x10c heap array of mNodeCount vertices (rotated to top-left first)
    bool mScanlinesBuilt;                           // +0x110 true once mScanlines is built for the current nodes/area
    cGZRect mNodeBounds;                            // +0x114 bounding box of mNodes (minX, minY, maxX, maxY)
    std::vector<std::list<int32_t>> mScanlines;     // +0x124 sorted X edge intersections per local scanline Y
};

static_assert(offsetof(cGZWinOutline, mOutlineStyle) == 0xfc, "cGZWinOutline::mOutlineStyle");
static_assert(offsetof(cGZWinOutline, mDarkColor) == 0x100, "cGZWinOutline::mDarkColor");
static_assert(offsetof(cGZWinOutline, mLightColor) == 0x104, "cGZWinOutline::mLightColor");
static_assert(offsetof(cGZWinOutline, mNodeCount) == 0x108, "cGZWinOutline::mNodeCount");
static_assert(offsetof(cGZWinOutline, mNodes) == 0x10c, "cGZWinOutline::mNodes");
static_assert(offsetof(cGZWinOutline, mScanlinesBuilt) == 0x110, "cGZWinOutline::mScanlinesBuilt");
static_assert(offsetof(cGZWinOutline, mNodeBounds) == 0x114, "cGZWinOutline::mNodeBounds");
static_assert(offsetof(cGZWinOutline, mScanlines) == 0x124, "cGZWinOutline::mScanlines");
static_assert(sizeof(cGZWinOutline) == cGZWinOutline::kSize, "cGZWinOutline is 0x130 bytes");

extern "C" const OwnedVTable ts2_cGZWinOutline_face_vftable;
extern "C" const OwnedVTable ts2_cGZWinOutline_vftable;
inline const void *cGZWinOutline::OwnFaceVTable() { return &ts2_cGZWinOutline_face_vftable; }
inline const void *cGZWinOutline::OwnVTable() { return &ts2_cGZWinOutline_vftable; }
