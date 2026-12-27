#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcGridThumbnail.h"

#include <cstddef>
#include <cstdint>

class cITSObjectSelector;

// How many of a reagent a spell takes.
struct WitchReagentCount {
    uint32_t mGuid; // of the reagent's object
    int16_t mCount;
};

// cTSWitchReagentThumbnail (0x34 bytes; RVAs 1.18.0.187): one reagent in the witch spellbook's grid: the picture of its
// object, how many the spell takes, and its name as the tooltip.
//   +0x00 cTSWinProcGridThumbnail (the game's vtable 0xdf307c, 31 slots)
class cTSWitchReagentThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0xb50b0d8d; // the class itself
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xdf307c;

    // The windows of the thumbnail's script; the picture and the button are cTSWinProcGridThumbnail's.
    enum Control : uint32_t {
        kFrame = 1, // its image has the shape of the picture
        kPictureWindow = 2,
        kButtonWindow = 3,
        kCountText = 0x2000,
    };

    static const void *OwnVTable();

    cTSWitchReagentThumbnail();                    // 0x71b8c8
    ~cTSWitchReagentThumbnail() noexcept override; // 0x71bcdf (deleting: 0x71bdd6)
    cTSWitchReagentThumbnail(const cTSWitchReagentThumbnail &) = delete;
    cTSWitchReagentThumbnail &operator=(const cTSWitchReagentThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x71c111
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x71cf69: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x71d325: detached
    uint32_t GetItemId() override { return mIndex; }                              // slot 25, folded 0x1457d0

    // Slot 30, 0x71c60c: the grid's reagent `index`. The grid keeps `reagent` for as long as the cell shows it.
    virtual void SetReagent(const WitchReagentCount *reagent, uint32_t index);

    // A window that nothing sets: the ctor makes it null. Without a reagent, 0x71c19d would hide it.
    cRZAutoRefCount<ifaces::cIGZWin> mUnidentified14; // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mReagentPicture;   // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mFrame;            // +0x1c
    cRZAutoRefCount<cIGZBuffer> mMask;                // +0x20: the frame's image
    cRZAutoRefCount<cIGZWinBtn> mReagentButton;       // +0x24
    const WitchReagentCount *mReagent = nullptr;      // +0x28: not counted
    // Always null: only the ctor stores to it. If it were set, 0x71c19d would give the button the reagent's name an
    // extra time.
    void *mUnidentified2c = nullptr;                  // +0x2c
    uint32_t mIndex = 0;                              // +0x30. DEVIATION(init): 0x71b8c8 leaves it unset.

private:
    void Refresh(); // 0x71c19d
    void HidePictures();
    void ShowPicture(cITSObjectSelector *definition);
    void ShowCount();
};
static_assert(sizeof(cTSWitchReagentThumbnail) == cTSWitchReagentThumbnail::kSize, "size");
static_assert(offsetof(cTSWitchReagentThumbnail, mReagentPicture) == 0x18, "layout");
static_assert(offsetof(cTSWitchReagentThumbnail, mReagentButton) == 0x24, "layout");
static_assert(offsetof(cTSWitchReagentThumbnail, mReagent) == 0x28, "layout");
static_assert(offsetof(cTSWitchReagentThumbnail, mIndex) == 0x30, "layout");

extern "C" const uint8_t cTSWitchReagentThumbnail_Constructor; // 0x71b8c8
extern "C" const uint8_t cTSWitchReagentThumbnail_Destructor;  // 0x71bcdf

extern "C" const OwnedVTable ts2_cTSWitchReagentThumbnail_vftable;
inline const void *cTSWitchReagentThumbnail::OwnVTable() { return &ts2_cTSWitchReagentThumbnail_vftable; }
