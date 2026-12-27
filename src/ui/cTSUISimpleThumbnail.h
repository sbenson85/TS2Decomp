#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/ThumbnailImages.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZUnknown;
class cIGZWinBitmap;
namespace ifaces {
class cIGZWin;
}

// cTSUISimpleThumbnail (0xc bytes, vtable 0xe013c8 with the deleting destructor only; RVAs 1.18.0.187): a picture control
// that shows one item, cut to the shape of a second picture of the same script. Hidden without an item.
class cTSUISimpleThumbnail {
public:
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kOriginalVTable = 0xe013c8;

    static const void *OwnVTable();

    cTSUISimpleThumbnail();          // 0x7c5c7a
    virtual ~cTSUISimpleThumbnail(); // 0x7c5ca4 (deleting: 0x7c5cfa)
    cTSUISimpleThumbnail(const cTSUISimpleThumbnail &) = delete;
    cTSUISimpleThumbnail &operator=(const cTSUISimpleThumbnail &) = delete;

    // 0x7c5d6d: the child controls of `window`, the picture and the one whose image is the mask (0 for none).
    void Attach(ifaces::cIGZWin *window, uint32_t pictureId, uint32_t maskId);
    void SetItem(cIGZUnknown *item);   // 0x7c5e59: as GetItemImage has it (ui/ItemImages.h); null for none
    void SetImage(cIGZBuffer *image);  // 0x7c5e0d: `image` itself is cut to the mask
    int32_t GetWidth() const;          // 0x7c5d54: the picture's, 0 without one
    int32_t GetHeight() const;         // 0x7c5d19
    ThumbnailSize GetSize() const;     // 0x7c5d32

    cRZAutoRefCount<cIGZWinBitmap> mPicture; // +0x04
    cRZAutoRefCount<cIGZBuffer> mMask;       // +0x08
};
static_assert(sizeof(cTSUISimpleThumbnail) == cTSUISimpleThumbnail::kSize, "size");
static_assert(offsetof(cTSUISimpleThumbnail, mPicture) == 0x04, "layout");
static_assert(offsetof(cTSUISimpleThumbnail, mMask) == 0x08, "layout");

extern "C" const uint8_t cTSUISimpleThumbnail_Constructor; // 0x7c5c7a
extern "C" const uint8_t cTSUISimpleThumbnail_Destructor;  // 0x7c5ca4
extern "C" const OwnedVTable ts2_cTSUISimpleThumbnail_vftable;
inline const void *cTSUISimpleThumbnail::OwnVTable() { return &ts2_cTSUISimpleThumbnail_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member.
struct cTSUISimpleThumbnailAdapters {
    using Self = cTSUISimpleThumbnail;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t pictureId, uint32_t maskId);
    static void __fastcall SetItem(Self *self, void *, cIGZUnknown *item);
    static void __fastcall SetImage(Self *self, void *, cIGZBuffer *image);
    static int32_t __fastcall GetWidth(Self *self);
    static int32_t __fastcall GetHeight(Self *self);
    static ThumbnailSize *__fastcall GetSize(Self *self, void *, ThumbnailSize *size);
};
