#pragma once
#include <cstddef>
#include <cstdint>

#include "game/vtable.h"
#include "gz/cIGZBuffer.h" // cGZRect
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "gz/cGZWin.h"

// Intermediate face base so cIGZWinBitmap::IsFlagSet (slot 10, mBitmapFlags) does not override cGZWin::IsFlagSet
// (slot 82, mFlags), which shares the exact same C++ signature.
class cGZWinBMPFaceBase : public cIGZWinBitmap {
public:
    bool IsFlagSet(uint32_t mask) override; // slot 10 (folded 0x9377ae)
};

// cGZWinBMP: a window that displays a bitmap image with optional background fill, 9-slice edge drawing, sub-rectangle
// clipping, alpha parameters, click-through hit testing, and parent message forwarding (RVAs 1.18.0.187). Created by
// cGZWinBMP::Create (0x92f6fd, COM class 0x82fe68c4), cGZWinCtrlMgr::CreateBitmap (0x94bd40), and
// cGZWinCtrlMgr::CreateDefaultControl (0x94af1f); also base class of cTSWinBMP and cTSWinAnimatedBMP.
//
// Faces (RTTI order): cGZWin at +0 (vtable 0xe541a8, 173 slots), cIGZWinBitmap at +0xf8 (vtable 0xe54460, 12 slots).
// Size 0x11c (the deleting destructor frees 0x11c bytes).
class cGZWinBMP : public cGZWin, public cGZWinBMPFaceBase {
public:
    static constexpr uint32_t kVTable = 0xe541a8;     // cGZWin face
    static constexpr uint32_t kFaceVTable = 0xe54460; // cIGZWinBitmap face at +0xf8
    static constexpr uint32_t kSize = 0x11c;
    static constexpr uint32_t kClassId = cIGZWinBitmap::kClassID;

    static constexpr uint32_t kStyleClickThrough = cIGZWinBitmap::kFlagClickThrough;
    static constexpr uint32_t kNotifyMouseDown = 0x68915615;
    static constexpr uint32_t kNotifyMouseUp = 0x28916985;
    static constexpr uint32_t kNotifyMouseMove = 0xc89155e3;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    static cGZWinBMP *__cdecl Create(); // 0x92f6fd: COM class 0x82fe68c4 factory

    cGZWinBMP();                    // 0x93741a
    ~cGZWinBMP() noexcept override; // 0x937470 (deleting: slot 170, 0x937490)
    cGZWinBMP(const cGZWinBMP &) = delete;
    cGZWinBMP &operator=(const cGZWinBMP &) = delete;

    using cGZWin::IsFlagSet;
    using cGZWin::SetFlag;

    // cIGZUnknown, shared by both faces (the compiler emits the +0xf8 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x937837 (thunk 0x937865)
    uint32_t AddRef() override { return cGZWin::AddRef(); }  // 1 (folded 0x15e520; thunk 0x5c51e5)
    uint32_t Release() override { return cGZWin::Release(); } // 2 (0x932619; thunk 0x5c6ab7)

    // cGZWin overrides.
    bool DoMessage(cGZMessage *message) override;                       // 3, 0x9374b2
    bool Activate() override;                                           // 4, 0x9377bb
    bool Teardown() override;                                           // 5, 0x9379de
    bool ContainsScreenPoint(int32_t x, int32_t y) override;            // 77, 0x93780c
    bool Draw() override;                                               // 101, 0x9375f7
    bool OnKeyDown(uint32_t key, uint32_t modifiers) override;          // 151 (folded 0x937545)
    bool OnKeyUp(uint32_t key, uint32_t modifiers) override;            // 152 (folded 0x93755f)
    bool OnMouseDown(int32_t x, int32_t y, uint32_t keys) override;     // 155, 0x937579
    bool OnMouseUp(int32_t x, int32_t y, uint32_t keys) override;       // 157, 0x9375cd
    bool OnMouseMove(int32_t x, int32_t y, uint32_t keys) override;     // 159, 0x9375a3

    // cIGZWinBitmap (face at +0xf8; slot 10 IsFlagSet is provided by cGZWinBMPFaceBase).
    void *GetWindow() override { return static_cast<cGZWin *>(this); }  // 3 (folded 0x5b8509)
    void SetImage(cIGZLegacyImage *image) override;                     // 4, 0x937898
    bool GetImage(uint32_t riid, void **ppv) override;                  // 5, 0x93779e
    void SetAlpha(bool enabled, float alpha) override;                  // 6, 0x937870
    void GetAlpha(bool *enabled, float *alpha) override;                // 7, 0x937789 (eax-ignored: scratch pointer to alpha out-param)
    void SetImageRect(const int32_t *rect) override;                    // 8, 0x9378e6
    void GetImageRect(int32_t *rect) override;                          // 9 (folded 0x5c29ad)
    void SetFlag(uint32_t mask, bool on) override;                      // 11, 0x9379c0

    // Non-virtual helpers.
    bool IsBitmapFlagSet(uint32_t mask) const { return (mBitmapFlags & mask) != 0; }
    void ClampImageRectToBounds(const int32_t *bounds); // 0x937942

    // Fields past cGZWin (+0xf8 is cGZWinBMPFaceBase's vptr).
    cIGZLegacyImage *mImage;  // +0xfc counted bitmap image
    bool mAlphaEnabled;       // +0x100 alpha blending enabled flag
    float mAlpha;             // +0x104 alpha value (default 0.5f)
    cGZRect mImageRect;       // +0x108 source rectangle within mImage
    uint32_t mBitmapFlags;    // +0x118 cIGZWinBitmap::kFlag* bits (default 0x12)
};

extern "C" const OwnedVTable ts2_cGZWinBMP_vftable;
extern "C" const OwnedVTable ts2_cGZWinBMP_face_vftable;
inline const void *cGZWinBMP::OwnVTable() { return &ts2_cGZWinBMP_vftable; }
inline const void *cGZWinBMP::OwnFaceVTable() { return &ts2_cGZWinBMP_face_vftable; }

// The constructor under a C name for test stand-ins over callers that construct cGZWinBMP with `new`.
extern "C" const uint8_t cGZWinBMP_Constructor;

static_assert(sizeof(cGZWinBMP) == 0x11c, "cGZWinBMP size");
static_assert(offsetof(cGZWinBMP, mImage) == 0xfc, "cGZWinBMP::mImage");
static_assert(offsetof(cGZWinBMP, mAlphaEnabled) == 0x100, "cGZWinBMP::mAlphaEnabled");
static_assert(offsetof(cGZWinBMP, mAlpha) == 0x104, "cGZWinBMP::mAlpha");
static_assert(offsetof(cGZWinBMP, mImageRect) == 0x108, "cGZWinBMP::mImageRect");
static_assert(offsetof(cGZWinBMP, mBitmapFlags) == 0x118, "cGZWinBMP::mBitmapFlags");

// Hook adapters for cGZWinBMP (src/hook/tables/cGZWinBMP.cpp), needed because unreplaced subclasses
// (cTSWinBMP, cTSWinAnimatedBMP) still invoke cGZWinBMP's ctor/dtor and inherit its virtual slots.
struct cGZWinBMPAdapters {
    static cGZWinBMP *__fastcall Construct(void *memory, void *edx);
    static void __fastcall Destruct(cGZWinBMP *self, void *edx);
    static cGZWinBMP *__fastcall DeletingDestructor(cGZWinBMP *self, void *edx, uint32_t flags);
    static bool __fastcall QueryInterface(cGZWinBMP *self, void *edx, uint32_t riid, void **ppv);
    static bool __fastcall DoMessage(cGZWinBMP *self, void *edx, cGZMessage *message);
    static bool __fastcall Activate(cGZWinBMP *self, void *edx);
    static bool __fastcall Teardown(cGZWinBMP *self, void *edx);
    static bool __fastcall ContainsScreenPoint(cGZWinBMP *self, void *edx, int32_t x, int32_t y);
    static bool __fastcall Draw(cGZWinBMP *self, void *edx);
    static bool __fastcall OnMouseDown(cGZWinBMP *self, void *edx, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseUp(cGZWinBMP *self, void *edx, int32_t x, int32_t y, uint32_t keys);
    static bool __fastcall OnMouseMove(cGZWinBMP *self, void *edx, int32_t x, int32_t y, uint32_t keys);
    static void __fastcall ClampImageRectToBounds(cGZWinBMP *self, void *edx, const int32_t *bounds);
    static void __fastcall SetImage(cGZWinBMPFaceBase *face, void *edx, cIGZLegacyImage *image);
    static bool __fastcall GetImage(cGZWinBMPFaceBase *face, void *edx, uint32_t riid, void **ppv);
    static void __fastcall SetAlpha(cGZWinBMPFaceBase *face, void *edx, bool enabled, float alpha);
    static void __fastcall GetAlpha(cGZWinBMPFaceBase *face, void *edx, bool *enabled, float *alpha); // 0x937789 (eax-ignored: scratch pointer to alpha out-param)
    static void __fastcall SetImageRect(cGZWinBMPFaceBase *face, void *edx, const int32_t *rect);
    static void __fastcall SetFlag(cGZWinBMPFaceBase *face, void *edx, uint32_t mask, bool on);
};
