#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

// What the popups and the panels of the rewards and the badges do alike with a picture. The game has these inlined, so
// they have no RVA of their own.
namespace popup_picture {

enum class Resize { kStretch, kCrop };

// Replaces `image` with a copy of `width` x `height`: stretched, or cropped to keep its proportions.
void ResizeImage(cRZAutoRefCount<cIGZBuffer> &image, uint32_t width, uint32_t height, Resize how);

// Makes `image` the size of `mask` (stretched when it is larger, cropped when it is smaller) and cuts it to its shape.
void FitToMask(cRZAutoRefCount<cIGZBuffer> &image, cIGZBuffer *mask);

} // namespace popup_picture

// cTSWinProcBusinessRewardPopup (0xd8 bytes; RVAs 1.18.0.187): what a business reward is, next to its button.
//   +0x00 cTSWinProcPopup (the game's vtables 0xdfc608, 31 slots, and +0x08 0xdfc688, 21 slots)
class cTSWinProcBusinessRewardPopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kOriginalVTable = 0xdfc608;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc688;
    static constexpr uint32_t kScriptInstance = 0xabba4022;

    enum Control : uint32_t { kPicture = 0x1001, kTitle = 0x2001, kDescription = 0x2003 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcBusinessRewardPopup();                    // 0x77c65e
    ~cTSWinProcBusinessRewardPopup() noexcept override; // 0x77c7a1 (deleting: 0x77c924)

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x70eb5f
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x70d571
    // slot 30, 0x77da19: what to show; the picture is made to fit the popup's own, and cut to its shape.
    virtual void SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description);

    cRZAutoRefCount<cIGZBuffer> mImage; // +0x90
    cRZAutoRefCount<cIGZBuffer> mMask;  // +0x94: the picture the script puts in the popup
    cRZString mTitle;                   // +0x98
    cRZString mDescription;             // +0xb8
};
static_assert(sizeof(cTSWinProcBusinessRewardPopup) == cTSWinProcBusinessRewardPopup::kSize, "size");
static_assert(offsetof(cTSWinProcBusinessRewardPopup, mImage) == 0x90, "layout");
static_assert(offsetof(cTSWinProcBusinessRewardPopup, mMask) == 0x94, "layout");
static_assert(offsetof(cTSWinProcBusinessRewardPopup, mTitle) == 0x98, "layout");
static_assert(offsetof(cTSWinProcBusinessRewardPopup, mDescription) == 0xb8, "layout");

extern "C" const uint8_t cTSWinProcBusinessRewardPopup_Constructor; // 0x77c65e
extern "C" const uint8_t cTSWinProcBusinessRewardPopup_Destructor;  // 0x77c7a1

extern "C" const OwnedVTable ts2_cTSWinProcBusinessRewardPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcBusinessRewardPopup_face_vftable;
inline const void *cTSWinProcBusinessRewardPopup::OwnVTable() { return &ts2_cTSWinProcBusinessRewardPopup_vftable; }
inline const void *cTSWinProcBusinessRewardPopup::OwnFaceVTable()
{
    return &ts2_cTSWinProcBusinessRewardPopup_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcBusinessRewardsBadges.cpp): each runs the member qualified.
struct cTSWinProcBusinessRewardPopupAdapters {
    using Self = cTSWinProcBusinessRewardPopup;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                      const cIGZString *description);
};
