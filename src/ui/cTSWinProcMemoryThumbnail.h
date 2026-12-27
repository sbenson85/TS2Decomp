#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

class cITSMemoryDefinition;
class cITSMemoryInstance;

// cITSWinProcMemoryThumbnail (iid 0xec703b8f, 8 slots): the +8 face, through which the memories panel fills its cells.
class cITSWinProcMemoryThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xec703b8f;

    virtual void SetMemory(cITSMemoryInstance *memory) = 0; // slot 3: null to show nothing
    virtual void SetSelected(bool selected) = 0;            // slot 4
    virtual void SetIndex(uint32_t index) = 0;              // slot 5: the memory's place in the panel's list
    virtual uint32_t GetIndex() = 0;                        // slot 6
    virtual cIGZWin *GetWindow() = 0;                       // slot 7
};

// cTSWinProcMemoryThumbnail (0x20 bytes; RVAs 1.18.0.187): one memory in the grid of cTSWinProcPanelMemories: its picture
// on the background of its kind, and a button with its name as the tooltip. A click tells the window above.
//   +0x00 cRZWinProc4 (the game's vtable 0xdfd5a4, 25 slots)
//   +0x08 cITSWinProcMemoryThumbnail (0xdfd60c, 8 slots)
class cTSWinProcMemoryThumbnail : public cRZWinProc4, public cITSWinProcMemoryThumbnail {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr uint32_t kOriginalVTable = 0xdfd5a4;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfd60c;

    // The first parameter of the command a click posts to the parent window; the second is the index.
    static constexpr uint32_t kMemoryClicked = 0x0bd78a8b;

    enum Control : uint32_t {
        // The two backgrounds: red for the kinds from 4 on, green for those up to 2 (cITSMemoryInstance::IsKindUpTo2
        // picks one).
        kOtherKindMark = 0xa,
        kKindUpTo2Mark = 0xb,
        kPicture = 0xc,
        kButton = 0xd,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcMemoryThumbnail();                    // 0x7880df
    ~cTSWinProcMemoryThumbnail() noexcept override; // 0x788242 (deleting: 0x788355)
    cTSWinProcMemoryThumbnail(const cTSWinProcMemoryThumbnail &) = delete;
    cTSWinProcMemoryThumbnail &operator=(const cTSWinProcMemoryThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x788d49
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x789311: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x78952d: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x789428

    // cITSWinProcMemoryThumbnail
    void SetMemory(cITSMemoryInstance *memory) override;        // slot 3, 0x788e1c
    void SetSelected(bool selected) override;                   // slot 4, 0x788fca
    void SetIndex(uint32_t index) override { mIndex = index; }  // slot 5 (folded 0x1489e0)
    uint32_t GetIndex() override { return mIndex; }             // slot 6 (folded 0x147a30)
    cIGZWin *GetWindow() override { return mWindow.Get(); }     // slot 7 (folded 0x46390)

    uint32_t mIndex = 0;                       // +0x0c  DEVIATION(init): 0x7880df leaves it unset
    cRZAutoRefCount<cIGZWin> mWindow;          // +0x10
    cRZAutoRefCount<cIGZWinBtn> mButton;       // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mPicture;   // +0x18
    cRZAutoRefCount<cIGZBuffer> mPictureMask;  // +0x1c: the image the script gives the picture; memories are cut to it

private:
    void ShowPicture(cITSMemoryDefinition *definition);
};
static_assert(sizeof(cTSWinProcMemoryThumbnail) == cTSWinProcMemoryThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcMemoryThumbnail, mIndex) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcMemoryThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcMemoryThumbnail, mButton) == 0x14, "layout");
static_assert(offsetof(cTSWinProcMemoryThumbnail, mPicture) == 0x18, "layout");
static_assert(offsetof(cTSWinProcMemoryThumbnail, mPictureMask) == 0x1c, "layout");

extern "C" const uint8_t cTSWinProcMemoryThumbnail_Constructor; // 0x7880df
extern "C" const uint8_t cTSWinProcMemoryThumbnail_Destructor;  // 0x788242

extern "C" const OwnedVTable ts2_cTSWinProcMemoryThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMemoryThumbnail_face_vftable;
inline const void *cTSWinProcMemoryThumbnail::OwnVTable() { return &ts2_cTSWinProcMemoryThumbnail_vftable; }
inline const void *cTSWinProcMemoryThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcMemoryThumbnail_face_vftable; }
