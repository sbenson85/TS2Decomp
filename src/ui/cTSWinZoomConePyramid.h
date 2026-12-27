#pragma once
#include "gz/cGZWin.h"

#include <cstddef>
#include <cstdint>

// cTSWinZoomConePyramid (0x114 bytes; RVAs 1.18.0.187): cGZWin (+0, vtable 0xdffae4, 173 slots; deleting dtor at
// slot 170). Draws a rounded rectangle projected from an apex point as a filled triangle fan/hull with a soft mitered
// edge glow using the window's draw context and tag color.
class cTSWinZoomConePyramid : public cGZWin {
public:
    static constexpr uint32_t kIid = 0x8df00260;
    static constexpr uint32_t kSize = 0x114;
    static constexpr uint32_t kOriginalVTable = 0xdffae4;

    static const void *OwnVTable();

    cTSWinZoomConePyramid();           // 0x7b29ae
    ~cTSWinZoomConePyramid() override; // 0x7b2b7e (deleting: slot 170, 0x7b2bca)

    cTSWinZoomConePyramid(const cTSWinZoomConePyramid &) = delete;
    cTSWinZoomConePyramid &operator=(const cTSWinZoomConePyramid &) = delete;

    // cGZWin overrides.
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x7b6f3b
    bool Draw() override;                                    // slot 101, 0x7b5d76

    float mApexX = 0.0f;        // +0x0f8
    float mApexY = 0.0f;        // +0x0fc
    float mRectLeft = 0.0f;     // +0x100
    float mRectTop = 0.0f;      // +0x104
    float mRectRight = 0.0f;    // +0x108
    float mRectBottom = 0.0f;   // +0x10c
    float mCornerRadius = 0.0f; // +0x110
};

static_assert(sizeof(cTSWinZoomConePyramid) == cTSWinZoomConePyramid::kSize, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mApexX) == 0x0f8, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mApexY) == 0x0fc, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mRectLeft) == 0x100, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mRectTop) == 0x104, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mRectRight) == 0x108, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mRectBottom) == 0x10c, "layout");
static_assert(offsetof(cTSWinZoomConePyramid, mCornerRadius) == 0x110, "layout");

extern "C" const OwnedVTable ts2_cTSWinZoomConePyramid_vftable;
inline const void *cTSWinZoomConePyramid::OwnVTable() { return &ts2_cTSWinZoomConePyramid_vftable; }

struct cTSWinZoomConePyramidAdapters {
    using Self = cTSWinZoomConePyramid;

    static Self *__fastcall Construct(void *memory, void *);                              // 0x7b29ae
    static void __fastcall Destruct(Self *self, void *);                                  // 0x7b2b7e
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);         // 0x7b2bca
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out); // 0x7b6f3b
    static bool __fastcall Draw(Self *self, void *);                                      // 0x7b5d76
};
