#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcBadgePopup (0xd8 bytes; RVAs 1.18.0.187): what a talent badge is for, next to the badge grid.
//   +0x00 cTSWinProcPopup (the game's vtables 0xdfc878, 31 slots, and +0x08 0xdfc8f8, 21 slots)
class cTSWinProcBadgePopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kOriginalVTable = 0xdfc878;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc8f8;
    static constexpr uint32_t kScriptInstance = 0x49065011;

    enum Control : uint32_t { kTitle = 0xa1, kDescription = 0xa2, kPicture = 0xa4 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcBadgePopup();                    // 0x77e361
    ~cTSWinProcBadgePopup() noexcept override; // 0x77e474 (deleting: 0x77e659)

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x70eb5f
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x77e8f5
    // slot 30, 0x77eb52: what to show; the picture, if any, is made to fit the popup's own, and cut to its shape.
    virtual void SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description);

    cRZAutoRefCount<cIGZBuffer> mImage; // +0x90
    cRZAutoRefCount<cIGZBuffer> mMask;  // +0x94: the picture the script puts in the popup
    cRZString mTitle;                   // +0x98
    cRZString mDescription;             // +0xb8
};
static_assert(sizeof(cTSWinProcBadgePopup) == cTSWinProcBadgePopup::kSize, "size");
static_assert(offsetof(cTSWinProcBadgePopup, mImage) == 0x90, "layout");
static_assert(offsetof(cTSWinProcBadgePopup, mMask) == 0x94, "layout");
static_assert(offsetof(cTSWinProcBadgePopup, mTitle) == 0x98, "layout");
static_assert(offsetof(cTSWinProcBadgePopup, mDescription) == 0xb8, "layout");

extern "C" const uint8_t cTSWinProcBadgePopup_Constructor; // 0x77e361
extern "C" const uint8_t cTSWinProcBadgePopup_Destructor;  // 0x77e474

extern "C" const OwnedVTable ts2_cTSWinProcBadgePopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBadgePopup_face_vftable;
inline const void *cTSWinProcBadgePopup::OwnVTable() { return &ts2_cTSWinProcBadgePopup_vftable; }
inline const void *cTSWinProcBadgePopup::OwnFaceVTable() { return &ts2_cTSWinProcBadgePopup_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcBusinessRewardsBadges.cpp): each runs the member qualified.
struct cTSWinProcBadgePopupAdapters {
    using Self = cTSWinProcBadgePopup;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                      const cIGZString *description);
};
