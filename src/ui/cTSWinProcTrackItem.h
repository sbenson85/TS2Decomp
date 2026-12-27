#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZWin;
}

class cIGZWinBtn;

// A song of a radio station, as the song list keeps it and hands it to its rows.
struct cTSTrackInfo {
    cTSTrackInfo() = default;
    cTSTrackInfo(const cTSTrackInfo &) = default;           // 0x779b99
    cTSTrackInfo &operator=(const cTSTrackInfo &other);     // 0x779d9f

    cRZString mName;               // +0x00 (0x20 B)
    uint64_t mTrackGuid = 0;       // +0x20
    uint32_t mCategoryId = 0;      // +0x28
    uint32_t mUnidentified2c = 0;  // +0x2c
    uint64_t mStationGuid = 0;     // +0x30
    bool mEnabled = false;         // +0x38
    bool mUnidentified39 = false;  // +0x39
};
static_assert(sizeof(cTSTrackInfo) == 0x40, "cTSTrackInfo size");
static_assert(offsetof(cTSTrackInfo, mTrackGuid) == 0x20, "layout");
static_assert(offsetof(cTSTrackInfo, mCategoryId) == 0x28, "layout");
static_assert(offsetof(cTSTrackInfo, mStationGuid) == 0x30, "layout");
static_assert(offsetof(cTSTrackInfo, mEnabled) == 0x38, "layout");

// cITSWinProcTrackItem (iid 0x8cc4766e, 14 slots): face at +8 of cTSWinProcTrackItem (game vtable 0xdfc300).
class cITSWinProcTrackItem : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8cc4766e;

    virtual void Hide() = 0;                                                        // slot 3 (folded 0x761dd3)
    virtual void Show() = 0;                                                        // slot 4 (folded 0x76264c)
    virtual void SetSelected(bool selected, bool updatePreview) = 0;                // slot 5, 0x77a6b4
    virtual void SetHighlighted(bool highlighted) = 0;                              // slot 6, 0x77a680
    virtual bool SetTrackInfo(const cTSTrackInfo *info, uint32_t index, bool hidePlay) = 0; // slot 7, 0x77a7ee
    virtual void *GetWindow() = 0;                                                  // slot 8 (folded 0x147a30)
    virtual void SetIndex(uint32_t index) = 0;                                      // slot 9 (folded 0x239740)
    virtual uint32_t GetIndex() = 0;                                                // slot 10 (folded 0x238f10)
    virtual void HideControls() = 0;                                                // slot 11, 0x77a1ca
    virtual uint32_t GetSlotId() = 0;                                               // slot 12 (folded 0x231570)
    virtual bool IsSelected() = 0;                                                  // slot 13, 0x77a211
};

// cTSWinProcTrackItem (0x98 bytes; RVAs 1.18.0.187): single audio track row inside cTSWinProcSongTrack.
//   +0x00 cRZWinProc4 (game vtable 0xdfc298, 25 slots)
//   +0x08 cITSWinProcTrackItem (game vtable 0xdfc300, 14 slots)
//
// Standalone shape: constructor, destructor, and own slot bodies are hooked to ours; cTSWinProcSongTrack::CreateCell
// (0x779fbd) makes them. Folded bodies (0x674378 vf7, 0x761dd3 vf8_3,
// 0x76264c vf8_4, 0x147a30 vf8_8, 0x239740 vf8_9, 0x238f10 vf8_10, 0x231570 vf8_12) are overridden without hooking.
class cTSWinProcTrackItem : public cRZWinProc4, public cITSWinProcTrackItem {
public:
    static constexpr uint32_t kSize = 0x98;
    static constexpr uint32_t kOriginalVTable = 0xdfc298;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfc300;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandTrackToggled = 0x2cc4761f; // posted: param2 1 for on, param3 the row's slot id
    static constexpr uint32_t kCommandPlayTrack = 0x6ced9114;    // sent: param2 and param3 the track's id
    static constexpr uint32_t kCommandStopTrack = 0x0d12745b;    // sent: param2 the sound
    static constexpr uint32_t kCommandHoverEnter = 0x1000;
    static constexpr uint32_t kCommandHoverExit = 0x2000;

    static constexpr uint32_t kControlEnabledBox = 1;
    static constexpr uint32_t kControlPlayButton = 2;
    static constexpr uint32_t kControlStopButton = 3;
    static constexpr uint32_t kControlNameButton = 4;
    static constexpr uint32_t kControlHighlightImage = 5;
    static constexpr uint32_t kControlSelectedImage = 6;
    static constexpr uint32_t kControlBgWin = 7;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcTrackItem();                    // 0x779b21
    ~cTSWinProcTrackItem() noexcept override; // 0x779ccd (deleting dtor 0x779e09)

    cTSWinProcTrackItem(const cTSWinProcTrackItem &) = delete;
    cTSWinProcTrackItem &operator=(const cTSWinProcTrackItem &) = delete;

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x77a3ff (+8 thunk 0x77a43c)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x77acd3
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7 (folded 0x674378)
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x77b207

    // cITSWinProcTrackItem overrides (face +8)
    void Hide() override;                                                        // slot 3 (folded 0x761dd3)
    void Show() override;                                                        // slot 4 (folded 0x76264c)
    void SetSelected(bool selected, bool updatePreview) override;                // slot 5, 0x77a6b4
    void SetHighlighted(bool highlighted) override;                              // slot 6, 0x77a680
    bool SetTrackInfo(const cTSTrackInfo *info, uint32_t index, bool hidePlay) override; // slot 7, 0x77a7ee
    void *GetWindow() override { return mWindow.Get(); }                         // slot 8 (folded 0x147a30)
    void SetIndex(uint32_t index) override { mIndex = index; }                   // slot 9 (folded 0x239740)
    uint32_t GetIndex() override { return mIndex; }                              // slot 10 (folded 0x238f10)
    void HideControls() override;                                                // slot 11, 0x77a1ca
    uint32_t GetSlotId() override { return mSlotId; }                            // slot 12 (folded 0x231570)
    bool IsSelected() override { return mSelected; }                             // slot 13, 0x77a211

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;       // +0x0c
    cRZAutoRefCount<cIGZWinBitmap> mSelectedImage;  // +0x10 (child 6): shown while the row is selected
    cRZAutoRefCount<cIGZWinBitmap> mHighlightImage; // +0x14 (child 5): shown while the mouse is over the row
    cRZAutoRefCount<cIGZWinBtn> mEnabledBox;        // +0x18 (child 1)
    cRZAutoRefCount<cIGZWinBtn> mPlayButton;        // +0x1c (child 2)
    cRZAutoRefCount<cIGZWinBtn> mStopButton;        // +0x20 (child 3): in the play button's place while it plays
    cRZAutoRefCount<cIGZWinBtn> mNameButton;        // +0x24 (child 4)
    // DEVIATION(init): 0x779b21 only calls cRZString::cRZString() at +0x28; scalar fields +0x48..+0x61 are uninitialized.
    cTSTrackInfo mTrackInfo;                   // +0x28 (0x40 B)
    cRZString mDisplayName;                    // +0x68 (0x20 B)
    uint8_t mEnabledFlag = 1;                  // +0x88 (ctor stores word 1 at +0x88)
    bool mSelected = false;                    // +0x89
    // DEVIATION(init): 0x779b21 leaves mHighlighted (+0x8a) uninitialized.
    bool mHighlighted = false;                 // +0x8a
    uint32_t mIndex = 0;                       // +0x8c
    uint32_t mSlotId = 0xffffffffu;            // +0x90
    // Unused trailing dword at +0x94 (the object is 0x98 bytes): neither ctor 0x779b21 nor a method reads or writes it.
    // DEVIATION(init): 0x779b21 leaves +0x94 uninitialized; initialized to 0 here.
    uint32_t mUnidentified94 = 0;              // +0x94

private:
    friend struct cTSWinProcTrackItemAdapters;

    bool OnButtonClick(const WindowMessage *message); // 0x77af37
    void PostTrackToggled(bool enabled);
    void SendToPreviewWindow(uint32_t command, uint32_t param2, uint32_t param3);
    void ShowPlaying(bool playing);
    void RefreshLabelCaption(bool useFullWidth);
};

static_assert(sizeof(cTSWinProcTrackItem) == cTSWinProcTrackItem::kSize, "cTSWinProcTrackItem size");
static_assert(offsetof(cTSWinProcTrackItem, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mSelectedImage) == 0x10, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mHighlightImage) == 0x14, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mEnabledBox) == 0x18, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mPlayButton) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mStopButton) == 0x20, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mNameButton) == 0x24, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mTrackInfo) == 0x28, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mDisplayName) == 0x68, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mEnabledFlag) == 0x88, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mSelected) == 0x89, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mHighlighted) == 0x8a, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mIndex) == 0x8c, "layout");
static_assert(offsetof(cTSWinProcTrackItem, mSlotId) == 0x90, "layout");

struct cTSTrackInfoAdapters {
    static cTSTrackInfo *__fastcall CopyConstruct(cTSTrackInfo *self, void *, const cTSTrackInfo &other); // 0x779b99
    static cTSTrackInfo *__fastcall Assign(cTSTrackInfo *self, void *, const cTSTrackInfo &other);        // 0x779d9f
};

extern "C" const uint8_t cTSWinProcTrackItem_Constructor; // 0x779b21
extern "C" const uint8_t cTSWinProcTrackItem_Destructor;  // 0x779ccd

extern "C" const OwnedVTable ts2_cTSWinProcTrackItem_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcTrackItem_face_vftable;
inline const void *cTSWinProcTrackItem::OwnVTable() { return &ts2_cTSWinProcTrackItem_vftable; }
inline const void *cTSWinProcTrackItem::OwnFaceVTable() { return &ts2_cTSWinProcTrackItem_face_vftable; }

struct cTSWinProcTrackItemAdapters {
    using Self = cTSWinProcTrackItem;
    using Face = cITSWinProcTrackItem;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                   // 0x77a3ff
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                         // 0x779e09
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                           // 0x77acd3
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);  // 0x77b207
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                           // 0x77af37
    static void __fastcall SetSelected(Face *face, void *, bool selected, bool updatePreview);              // 0x77a6b4
    static void __fastcall SetHighlighted(Face *face, void *, bool highlighted);                            // 0x77a680
    static bool __fastcall SetTrackInfo(Face *face, void *, const cTSTrackInfo *info, uint32_t index,
                                        bool hidePlay);                                                     // 0x77a7ee
    static void __fastcall HideControls(Face *face);                                                        // 0x77a1ca
    static bool __fastcall IsSelected(Face *face);                                                          // 0x77a211
};
