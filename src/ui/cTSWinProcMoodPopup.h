#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cIGZWinText;

// cITSWinProcMoodPopup (iid 0x8dfd25f9): the +0x90 face, by which a live panel knows the callout.
class cITSWinProcMoodPopup : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8dfd25f9;

    virtual cITSWinProcPopup *AsPopup() = 0; // slot 3, folded 0x5d723b (never hooked)
};

// cTSWinProcMoodPopup (0xa8 bytes; RVAs 1.18.0.187): the callout over the mood bar, two texts below each other. The
// texts are the script's own, so all it does is fit the window to them.
//   +0x00 cTSWinProcPopup (the game's vtable 0xdf829c, 30 slots; +0x08 0xdf8318)
//   +0x90 cITSWinProcMoodPopup (0xdf8370, 4 slots)
//
// A real class. Its constructor is hooked for the game's two panels that make one, so nothing reaches the game's tables.
class cTSWinProcMoodPopup : public cTSWinProcPopup, public cITSWinProcMoodPopup {
public:
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kDefaultScript = 0x49064908;
    static constexpr uint32_t kOriginalVTable = 0xdf829c;
    static constexpr uint32_t kOriginalPopupVTable = 0xdf8318;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8370;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    enum Control : uint32_t {
        kHeaderText = 0xa2,
        kDescriptionFrame = 0xa3, // behind the description, as large
        kDescriptionText = 0xa4,
    };

    explicit cTSWinProcMoodPopup(uint32_t scriptInstance); // 0x759962
    ~cTSWinProcMoodPopup() noexcept override;              // 0x759af7 (deleting: 0x759bfb)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75c3b8
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75d28a: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x759c61
    void OnBeforeShow() override;                                                 // slot 26, 0x75c173: fitted to the texts

    cITSWinProcPopup *AsPopup() override { return this; }

    // DEVIATION(init): 0x759962 leaves the margin unset, and 0x75d28a does for a script without its texts.
    int32_t mBottomMargin = 0;                    // +0x94: below the last text
    uint32_t mScriptInstance;                     // +0x98: 0 for kDefaultScript
    cRZAutoRefCount<cIGZWinText> mHeader;         // +0x9c
    cRZAutoRefCount<cIGZWinText> mDescription;    // +0xa0
    cRZAutoRefCount<cIGZWin> mDescriptionFrame;   // +0xa4
};
static_assert(sizeof(cTSWinProcMoodPopup) == cTSWinProcMoodPopup::kSize, "size");
static_assert(offsetof(cTSWinProcMoodPopup, mBottomMargin) == 0x94, "layout");
static_assert(offsetof(cTSWinProcMoodPopup, mScriptInstance) == 0x98, "layout");
static_assert(offsetof(cTSWinProcMoodPopup, mHeader) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcMoodPopup, mDescriptionFrame) == 0xa4, "layout");

extern "C" const uint8_t cTSWinProcMoodPopup_Constructor; // 0x759962
extern "C" const uint8_t cTSWinProcMoodPopup_Destructor;  // 0x759af7

extern "C" const OwnedVTable ts2_cTSWinProcMoodPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMoodPopup_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMoodPopup_own_vftable;
inline const void *cTSWinProcMoodPopup::OwnVTable() { return &ts2_cTSWinProcMoodPopup_vftable; }
inline const void *cTSWinProcMoodPopup::OwnPopupVTable() { return &ts2_cTSWinProcMoodPopup_popup_vftable; }
inline const void *cTSWinProcMoodPopup::OwnFaceVTable() { return &ts2_cTSWinProcMoodPopup_own_vftable; }
