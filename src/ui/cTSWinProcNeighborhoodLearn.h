#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSTutorialParser.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cIGZScriptableControlSet;
class cIGZWinBitmap;
class cIGZWinBtn;
class cIGZWinTextEdit;
class cITSWinListBox;

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodLearn (iid 0x8d9a3516, 8 slots), which the neighbourhood chooser uses.
class cITSWinProcNeighborhoodLearn : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8d9a3516;
    enum Choice : uint32_t { kCancelled = 0, kPlay = 1 };

    // slot 3: loads the dialog's window; the script's controls go to *controls.
    virtual bool Init(cIGZScriptableControlSet **controls) = 0;
    virtual uint32_t Run() = 0;                        // slot 4: a Choice
    virtual cITSTutorialEpisodeInfo *GetEpisode() = 0; // slot 5: the selected one
    virtual ifaces::cIGZWin *GetWindow() = 0;          // slot 6
    virtual void Center() = 0;                         // slot 7: again, in the middle of the screen
};

// The first slots of the tutorial manager (cTSTutorialManager, face +8; ifaces/cITSTutorialManager.h has later ones): the
// episodes it finds.
class cITSTutorialEpisodes : public cIGZUnknown {
public:
    virtual void Load() = 0;                                           // slot 3
    virtual uint32_t GetCount() = 0;                                   // slot 4
    virtual cITSTutorialEpisodeInfo *GetEpisode(uint32_t index) = 0;   // slot 5
};

// The dialog that lists the tutorials, in two lists by their group, with the picture and the text of the selected one.
// RVAs are 1.18.0.187.
//   +0x00 cRZWinProc4 (game vtable 0xe0258c, 27 slots)
//   +0x08 cITSWinProcNeighborhoodLearn (game vtable 0xe025fc, 8 slots)
class cTSWinProcNeighborhoodLearn : public cRZWinProc4, public cITSWinProcNeighborhoodLearn {
public:
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xe0258c;
    static constexpr uint32_t kOriginalFaceVTable = 0xe025fc;

    static constexpr uint32_t kScript = 0x49001022;

    // The controls of the script.
    static constexpr uint32_t kPlayButton = 0xc2;
    static constexpr uint32_t kCancelButton = 0xc3;
    static constexpr uint32_t kPicture = 0x3001;
    static constexpr uint32_t kDescription = 0x3002;
    static constexpr uint32_t kFirstList = 0x4000;
    static constexpr uint32_t kSecondList = 0x5000;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodLearn();                    // 0x7d0560
    ~cTSWinProcNeighborhoodLearn() noexcept override; // 0x7d061f (deleting destructor 0x7d075a)
    cTSWinProcNeighborhoodLearn(const cTSWinProcNeighborhoodLearn &) = delete;
    cTSWinProcNeighborhoodLearn &operator=(const cTSWinProcNeighborhoodLearn &) = delete;

    // cIGZUnknown, on both faces
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7d0c36
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x7d077c: Escape cancels, Enter plays the selected one.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d0e53: finds the controls
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d1419: lets go of them
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7d11bc
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x7d118b
    virtual bool SetUpListBox(uint32_t id, uint32_t iid, void **out); // slot 26, 0x7d0804: hands out `iid` of the list

    // cITSWinProcNeighborhoodLearn (face +8)
    bool Init(cIGZScriptableControlSet **controls) override;                   // slot 3, 0x7d0959
    uint32_t Run() override;                                                   // slot 4, 0x7d0d45
    cITSTutorialEpisodeInfo *GetEpisode() override { return mSelected.Get(); } // slot 5 (folded 0x24bde0)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }            // slot 6 (folded 0x147a30)
    void Center() override;                                                    // slot 7, 0x7d0c7b

    void FillLists(); // 0x7d0a1b

    using EpisodeList = std::vector<cRZAutoRefCount<cITSTutorialEpisodeInfo>>;

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mPlayButton;            // +0x10
    bool mRunning = false;                              // +0x14
    cRZAutoRefCount<cITSWinListBox> mFirstList;         // +0x18
    cRZAutoRefCount<cITSWinListBox> mSecondList;        // +0x1c
    nhood_preview::ListParts mListParts;                // +0x20
    nhood_preview::ListStyle mListStyle;                // +0x30
    cTSUIPropertyTable mProperties;                     // +0x54
    EpisodeList mFirstEpisodes;                         // +0x78 the rows of the first list
    EpisodeList mSecondEpisodes;                        // +0x84
    cRZAutoRefCount<cITSTutorialEpisodes> mEpisodes;    // +0x90 all of them
    cRZAutoRefCount<cIGZWinBitmap> mPicture;            // +0x94
    cRZAutoRefCount<cIGZWinTextEdit> mDescription;      // +0x98
    cRZAutoRefCount<cITSTutorialEpisodeInfo> mSelected; // +0x9c
    uint32_t mUnidentifiedA0 = 0;                       // +0xa0: unused: only the constructor writes it

private:
    void AddEpisode(cITSWinListBox *list, EpisodeList &rows, cITSTutorialEpisodeInfo *episode);
    void ClearDetails();
    void ShowSelected();
};

static_assert(sizeof(cTSWinProcNeighborhoodLearn) == cTSWinProcNeighborhoodLearn::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodLearn, mWindow) == 0x0c &&
                  offsetof(cTSWinProcNeighborhoodLearn, mRunning) == 0x14 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mFirstList) == 0x18 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mListParts) == 0x20 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mListStyle) == 0x30 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mProperties) == 0x54 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mFirstEpisodes) == 0x78 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mSecondEpisodes) == 0x84 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mEpisodes) == 0x90 &&
                  offsetof(cTSWinProcNeighborhoodLearn, mSelected) == 0x9c &&
                  offsetof(cTSWinProcNeighborhoodLearn, mUnidentifiedA0) == 0xa0,
              "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodLearn_Constructor; // 0x7d0560

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodLearn_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodLearn_face_vftable;
inline const void *cTSWinProcNeighborhoodLearn::OwnVTable() { return &ts2_cTSWinProcNeighborhoodLearn_vftable; }
inline const void *cTSWinProcNeighborhoodLearn::OwnFaceVTable() { return &ts2_cTSWinProcNeighborhoodLearn_face_vftable; }
