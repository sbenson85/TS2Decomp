#pragma once
#include "cas/cTSBinInfo.h"
#include "gz/cIGZBuffer.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCollectionThumbnail (0x24 bytes, vtable 0xe02920, 30 slots; RVAs 1.18.0.187): one collection in the grid of
// cTSWinProcCollectionsCatalog. Its window has a button for each kind of collection, and shows the one for its own.
//
// A real class. Its constructor and SetCollection are hooked: cTSWinProcCollectionsGrid, still the game's, uses both.
class cTSWinProcCollectionThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0xecacf578; // the class itself
    static constexpr uint32_t kSize = 0x24;
    static constexpr uint32_t kOriginalVTable = 0xe02920;

    enum Button : uint32_t {
        kLotButton = 1, // for lots of every kind, or none in particular
        kCommunityLotButton = 0xa1,
        kObjectButton = 0xb1,
    };

    static const void *OwnVTable();

    cTSWinProcCollectionThumbnail();                    // 0x7d40d9
    ~cTSWinProcCollectionThumbnail() noexcept override; // 0x7d4117 (deleting: 0x7d4174)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7d419d
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d43d1: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d44e1: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7d4495

    uint32_t GetItemId() override { return mIndex; }      // slot 25, folded 0x147d00
    uint32_t GetButtonId() override { return mButtonId; } // slot 29, folded 0x15e550

    void SetCollection(nTSCASCore::cITSBinInfo *collection, uint32_t index); // 0x7d4392: null hides the thumbnail
    void Clear() { SetCollection(nullptr, UINT32_MAX); }                     // 0x7d4193
    void SetEnabled(bool enabled);                                           // folded 0x6d1d0a

    cRZAutoRefCount<cIGZBuffer> mPictureImage;            // +0x14: in the size of the picture's window
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mCollection; // +0x18
    uint32_t mIndex = UINT32_MAX;                         // +0x1c: of the collection in the catalog
    uint32_t mButtonId = kLotButton;                      // +0x20

private:
    void Refresh(); // 0x7d41cb
    void ShowPicture();
};
static_assert(sizeof(cTSWinProcCollectionThumbnail) == cTSWinProcCollectionThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcCollectionThumbnail, mPictureImage) == 0x14, "layout");
static_assert(offsetof(cTSWinProcCollectionThumbnail, mButtonId) == 0x20, "layout");

extern "C" const uint8_t cTSWinProcCollectionThumbnail_Constructor; // 0x7d40d9
extern "C" const uint8_t cTSWinProcCollectionThumbnail_Destructor;  // 0x7d4117
extern "C" const OwnedVTable ts2_cTSWinProcCollectionThumbnail_vftable;
inline const void *cTSWinProcCollectionThumbnail::OwnVTable() { return &ts2_cTSWinProcCollectionThumbnail_vftable; }
