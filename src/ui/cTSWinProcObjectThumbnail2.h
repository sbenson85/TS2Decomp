#pragma once
#include "ui/ThumbnailImages.h"
#include "ui/cTSWinProcGridThumbnail.h"

// cTSWinProcObjectThumbnail2 (iid 0x92375989, 0x20 bytes, vtable 0xdfce6c, 30 slots; RVAs 1.18.0.187): one cell of a grid
// that shows objects, or persons, by their id: the picture with the name as the tooltip.
//
// A real class. The constructor is hooked to ours for the game's cTSWinProcObjectGrid, which calls the other members
// hooked here too.
class cTSWinProcObjectThumbnail2 : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x92375989;
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xdfce6c;

    static const void *OwnVTable();

    cTSWinProcObjectThumbnail2();                    // 0x781214
    ~cTSWinProcObjectThumbnail2() noexcept override; // 0x78123a (deleting: 0x781245)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7812b8
    uint32_t GetItemId() override { return mItemIndex; }     // slot 25, folded 0x148ba0

    void SetObject(int32_t objectId, uint32_t index, bool refresh); // 0x78140c
    void SetPerson(int32_t personId, uint32_t index, bool refresh); // 0x78142d: by the id of the person's data
    void SetDrawnAnew(bool drawnAnew) { mDrawnAnew = drawnAnew; }   // 0x781402: how the next object's picture is made
    ThumbnailSize GetPictureSize() const;                           // 0x78127d: 0 without a picture

    int32_t mId = 0;                  // +0x14: of the object or the person's data
    uint32_t mItemIndex = 0xffffffff; // +0x18: in the grid's items
    bool mIsObject = true;            // +0x1c
    bool mDrawnAnew = true;           // +0x1d: the object's picture, not the one in the cache

private:
    void Refresh(); // 0x7812e6
};

static_assert(sizeof(cTSWinProcObjectThumbnail2) == cTSWinProcObjectThumbnail2::kSize, "size");
static_assert(offsetof(cTSWinProcObjectThumbnail2, mId) == 0x14, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail2, mItemIndex) == 0x18, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail2, mIsObject) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcObjectThumbnail2, mDrawnAnew) == 0x1d, "layout");

extern "C" const uint8_t cTSWinProcObjectThumbnail2_Constructor; // 0x781214
extern "C" const OwnedVTable ts2_cTSWinProcObjectThumbnail2_vftable;
inline const void *cTSWinProcObjectThumbnail2::OwnVTable() { return &ts2_cTSWinProcObjectThumbnail2_vftable; }
