#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcLTARewardPopup (0xd8 bytes; RVAs 1.18.0.187): what a lifetime aspiration benefit is, next to its button. The
// game's twin of cTSWinProcBusinessRewardPopup, down to the script.
//   +0x00 cTSWinProcPopup (the game's vtables 0xdfd324, 31 slots, and +0x08 0xdfd3a4, 21 slots)
class cTSWinProcLTARewardPopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0xd8;
    static constexpr uint32_t kOriginalVTable = 0xdfd324;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd3a4;
    static constexpr uint32_t kScriptInstance = 0xabba4022;

    enum Control : uint32_t { kPicture = 0x1001, kTitle = 0x2001, kDescription = 0x2003 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcLTARewardPopup();                    // 0x786029
    ~cTSWinProcLTARewardPopup() noexcept override; // 0x78617e (deleting: 0x786343)

    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, folded 0x70eb5f
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x70d571
    // slot 30, 0x787a7a: what to show; the picture is made to fit the popup's own, and cut to its shape. Without one the
    // popup keeps the last.
    virtual void SetContent(cIGZBuffer *image, const cIGZString *title, const cIGZString *description);

    cRZAutoRefCount<cIGZBuffer> mImage; // +0x90
    cRZAutoRefCount<cIGZBuffer> mMask;  // +0x94: the picture the script puts in the popup
    cRZString mTitle;                   // +0x98
    cRZString mDescription;             // +0xb8
};
static_assert(sizeof(cTSWinProcLTARewardPopup) == cTSWinProcLTARewardPopup::kSize, "size");
static_assert(offsetof(cTSWinProcLTARewardPopup, mImage) == 0x90, "layout");
static_assert(offsetof(cTSWinProcLTARewardPopup, mMask) == 0x94, "layout");
static_assert(offsetof(cTSWinProcLTARewardPopup, mTitle) == 0x98, "layout");
static_assert(offsetof(cTSWinProcLTARewardPopup, mDescription) == 0xb8, "layout");

extern "C" const uint8_t cTSWinProcLTARewardPopup_Constructor; // 0x786029
extern "C" const uint8_t cTSWinProcLTARewardPopup_Destructor;  // 0x78617e

extern "C" const OwnedVTable ts2_cTSWinProcLTARewardPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLTARewardPopup_face_vftable;
inline const void *cTSWinProcLTARewardPopup::OwnVTable() { return &ts2_cTSWinProcLTARewardPopup_vftable; }
inline const void *cTSWinProcLTARewardPopup::OwnFaceVTable() { return &ts2_cTSWinProcLTARewardPopup_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcLTARewards.cpp): each runs the member qualified.
struct cTSWinProcLTARewardPopupAdapters {
    using Self = cTSWinProcLTARewardPopup;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall SetContent(Self *self, void *, cIGZBuffer *image, const cIGZString *title,
                                      const cIGZString *description);
};
