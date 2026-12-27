#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSMemoryInstance.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWinBitmap;

// cITSWinProcMemoryDescription (iid 0xeca11119, 5 slots): the callout about one memory of the selected Sim.
class cITSWinProcMemoryDescription : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeca11119;

    virtual cITSWinProcPopup *AsPopup() = 0;                // slot 3
    virtual void SetMemory(cITSMemoryInstance *memory) = 0; // slot 4: shown from the next Show on
};

// cTSWinProcMemoryDescription (0xa8 bytes; RVAs 1.18.0.187): the callout beside the memories panel: the memory's name, whom
// or what it is about in a picture (with the full name of a Sim), and its description. The callout is as high as the
// texts need, and never lower than the script has it.
//
// Faces: cTSWinProcPopup (the game's vtables 0xdfd648, and 0xdfd6c4 at +8) and cITSWinProcMemoryDescription (0xdfd71c at
// +0x90).
class cTSWinProcMemoryDescription : public cTSWinProcPopup, public cITSWinProcMemoryDescription {
public:
    static constexpr uint32_t kSize = 0xa8;
    static constexpr uint32_t kOriginalVTable = 0xdfd648;
    static constexpr uint32_t kOriginalPopupVTable = 0xdfd6c4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd71c;

    static constexpr uint32_t kScript = 0x4906500c;

    enum Control : uint32_t {
        kTitle = 0xa1,
        kSubjectName = 0xa2,
        kDescription = 0xa3,
        kPicture = 0xa4, // in the frame
        kPictureFrame = 0xa5,
    };

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcMemoryDescription();                    // 0x788087
    ~cTSWinProcMemoryDescription() noexcept override; // 0x7881dc (deleting: 0x788333)
    cTSWinProcMemoryDescription(const cTSWinProcMemoryDescription &) = delete;
    cTSWinProcMemoryDescription &operator=(const cTSWinProcMemoryDescription &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x788cf6
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4 and cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7892a2: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x78950a: detached
    uint32_t GetScriptInstance() override { return kScript; }                     // slot 25, 0x7884da
    void OnBeforeShow() override;                                                 // slot 26, 0x7887ab
    void OnBeforeHide() override { mMemory = nullptr; }                           // slot 27 (folded 0x780674)

    // cITSWinProcMemoryDescription
    cITSWinProcPopup *AsPopup() override { return this; }                          // slot 3 (folded 0x5d723b)
    void SetMemory(cITSMemoryInstance *memory) override { mMemory = memory; }      // slot 4 (folded 0x662308)

    cRZAutoRefCount<cIGZBuffer> mPictureMask;    // +0x94: the image the script gives the picture; subjects are cut to it
    cRZAutoRefCount<cITSMemoryInstance> mMemory; // +0x98
    // As the script has them. DEVIATION(init): 0x788087 leaves them unset.
    uint32_t mLeastHeight = 0;   // +0x9c: the window's
    uint32_t mFrameTop = 0;      // +0xa0
    uint32_t mBelowFrame = 0;    // +0xa4: the room between the frame and the bottom of the window

private:
    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    // Each puts its part below `y`, and answers where the next one goes.
    int32_t ShowSubjectName(cITSObjectSelector *subject, int32_t y);
    int32_t ShowDescription(int32_t y);
    void ShowSubjectPicture(cITSObjectSelector *subject, cIGZWin *frame);
};
static_assert(sizeof(cTSWinProcMemoryDescription) == cTSWinProcMemoryDescription::kSize, "size");
static_assert(offsetof(cTSWinProcMemoryDescription, mPictureMask) == 0x94, "layout");
static_assert(offsetof(cTSWinProcMemoryDescription, mMemory) == 0x98, "layout");
static_assert(offsetof(cTSWinProcMemoryDescription, mLeastHeight) == 0x9c, "layout");
static_assert(offsetof(cTSWinProcMemoryDescription, mFrameTop) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcMemoryDescription, mBelowFrame) == 0xa4, "layout");

extern "C" const uint8_t cTSWinProcMemoryDescription_Constructor; // 0x788087
extern "C" const uint8_t cTSWinProcMemoryDescription_Destructor;  // 0x7881dc

extern "C" const OwnedVTable ts2_cTSWinProcMemoryDescription_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMemoryDescription_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMemoryDescription_face_vftable;
inline const void *cTSWinProcMemoryDescription::OwnVTable() { return &ts2_cTSWinProcMemoryDescription_vftable; }
inline const void *cTSWinProcMemoryDescription::OwnPopupVTable()
{
    return &ts2_cTSWinProcMemoryDescription_popup_vftable;
}
inline const void *cTSWinProcMemoryDescription::OwnFaceVTable() { return &ts2_cTSWinProcMemoryDescription_face_vftable; }
