#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

class cIGZWinBtn;

// cITSWinProcWriteNovelDialog (iid 0x940e3370): nothing beyond cIGZUnknown.
class cITSWinProcWriteNovelDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x940e3370;
};

// cTSWinProcWriteNovelDialog (0x50 bytes; class id 0x340e3301; RVAs 1.18.0.187): what the novel a Sim writes is about. The
// player puts together five icons and picks one picture of another kind, its genre (our name: only the dialog's layout
// tells them apart); the object the dialog is for gets them as its arguments. Both kinds are shown a page at a time, with
// buttons and a slider to turn the pages.
//   +0x00 cTSWinProcBaseObjectDialog (game vtable 0xdf2b8c, 31 slots; +0x0c cITSObjectDialog 0xdf2c0c, 13 slots)
//   +0x20 cITSWinProcWriteNovelDialog (0xdf2c44, 3 slots)
//   +0x24 cIGZWinMessageFilter (0xdf2c54, 4 slots; QueryInterface does not answer it)
//
// Standalone shape: every instance comes from the COM factory 0x716faf, which is hooked.
class cTSWinProcWriteNovelDialog : public cTSWinProcBaseObjectDialog,
                                   public cITSWinProcWriteNovelDialog,
                                   public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x50;
    static constexpr uint32_t kOriginalVTable = 0xdf2b8c;
    static constexpr uint32_t kOriginalObjectVTable = 0xdf2c0c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf2c44;
    static constexpr uint32_t kOriginalFilterVTable = 0xdf2c54;

    static constexpr uint32_t kScriptInstance = 0x0bb40020;

    static constexpr int32_t kChosenIcons = 5;
    static constexpr int32_t kIconsPerPage = 15; // icons are numbered from 1; 0 is none
    static constexpr int32_t kGenresPerPage = 3; // genres from 0
    static constexpr int32_t kNoGenre = -1;

    enum Control : uint32_t {
        kPreviousIcons = 0x1004,
        kNextIcons = 0x1005,
        kIconHost = 0x1006, // holds the page's icons
        kIconSlider = 0x1008,
        kPreviousGenres = 0x1014,
        kNextGenres = 0x1015,
        kGenreHost = 0x1016,
        kGenreSlider = 0x1018,
        kChosenHost = 0x2001,
        kAcceptButton = 0xa6002,
        kCancelButton = 0xa6003,
        // What the dialog makes itself: a window for each place of a page, and the button in it.
        kGenre = 0xd000,
        kChosenIcon = 0xe000,
        kIcon = 0xf000, // from 1
        kGenreButton = 0x1d000,
        kChosenIconButton = 0x1e000,
        kIconButton = 0x1f000, // from 1
    };

    static const void *OwnVTable();
    static const void *OwnObjectVTable();
    static const void *OwnFaceVTable();
    static const void *OwnFilterVTable();
    static cITSWinProcWriteNovelDialog *__cdecl Create(); // 0x716faf: a new dialog's own face, not counted

    cTSWinProcWriteNovelDialog();                    // 0x716749
    ~cTSWinProcWriteNovelDialog() noexcept override; // 0x71679b (deleting: 0x7167fa)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x717135
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x717911: attached

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x716ff2
    bool OnCommandId(uint32_t id) override;                           // slot 26, 0x716ff8: a button's
    bool OnCommandA() override;       // slot 27, 0x7170d6: gives the target its arguments and closes
    void FillDialog() override;               // slot 30, 0x71711e: makes the pictures before the dialog runs

    // cIGZWinMessageFilter
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x716ef3

    void MakeIcons();       // 0x7175c9: the places of a page of icons, and the first page
    void MakeGenres();      // 0x717415: those of the genres
    void MakeChosenIcons(); // 0x717794: the places of the chosen icons, still empty

    // 0x716a3b and 0x71686c (ret 8): turns `step` pages; there is none before the first. `moveSlider` when it was not the
    // slider that turned them.
    void TurnIconPage(int32_t step, bool moveSlider);
    void TurnGenrePage(int32_t step, bool moveSlider);
    void ShowIcons();       // 0x716e64: those of the page
    void ShowGenres();      // 0x716bb3
    void ShowChosenIcons(); // 0x716eaa
    void OnIconSlider();    // 0x7172a8
    void OnGenreSlider();   // 0x7171ef

    void AddIcon(int32_t icon);                       // 0x716819 (ret 4): nothing when five are chosen
    void RemoveIcon(int32_t place);                   // 0x717192 (ret 4): those after it move up
    void ChooseGenre(int32_t genre, uint32_t button); // 0x717361 (ret 8): from its button on the page

    // 0x716bfd (ret 8): shows a picture (kGenrePictures and up for a genre) in `place`, one of the windows the dialog made;
    // none for 0. A place whose picture is missing is hidden.
    void SetPicture(uint32_t picture, ifaces::cIGZWin *place);

    cRZAutoRefCount<ifaces::cIGZWin> mDialog; // +0x28: the base's window
    int32_t mIconPage = 0;            // +0x2c
    int32_t mGenrePage = 0;           // +0x30
    int32_t mChosenCount = 0;         // +0x34
    int32_t mChosen[kChosenIcons]{};  // +0x38: icons, in the order they are shown
    int32_t mGenre = kNoGenre;        // +0x4c

private:
    ifaces::cIGZWin *Child(uint32_t id) const;
    cRZAutoRefCount<cIGZWinBtn> Button(uint32_t id) const; // null without that child
    void EnableAccept(bool enabled);
    void ShowPageButton(uint32_t button, bool shown);
};
static_assert(sizeof(cTSWinProcWriteNovelDialog) == cTSWinProcWriteNovelDialog::kSize, "size");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mDialog) == 0x28, "layout");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mIconPage) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mGenrePage) == 0x30, "layout");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mChosenCount) == 0x34, "layout");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mChosen) == 0x38, "layout");
static_assert(offsetof(cTSWinProcWriteNovelDialog, mGenre) == 0x4c, "layout");

extern "C" const uint8_t cTSWinProcWriteNovelDialog_Constructor; // 0x716749
extern "C" const uint8_t cTSWinProcWriteNovelDialog_Destructor;  // 0x71679b
extern "C" const OwnedVTable ts2_cTSWinProcWriteNovelDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWriteNovelDialog_object_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWriteNovelDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWriteNovelDialog_filter_vftable;
inline const void *cTSWinProcWriteNovelDialog::OwnVTable() { return &ts2_cTSWinProcWriteNovelDialog_vftable; }
inline const void *cTSWinProcWriteNovelDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcWriteNovelDialog_object_vftable;
}
inline const void *cTSWinProcWriteNovelDialog::OwnFaceVTable() { return &ts2_cTSWinProcWriteNovelDialog_face_vftable; }
inline const void *cTSWinProcWriteNovelDialog::OwnFilterVTable()
{
    return &ts2_cTSWinProcWriteNovelDialog_filter_vftable;
}
