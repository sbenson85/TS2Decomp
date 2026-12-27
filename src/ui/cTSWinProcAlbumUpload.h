#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZScriptableControlSet;
namespace ifaces {
class cIGZWin;
}

namespace nTSUI {

// The dialog that uploads an album. The COM object makes its window procedure (kClassId), but nothing in 1.18.0.187 asks for
// one, so the names of what it does are this project's, from what the bodies do to the dialog's windows. RVAs are
// 1.18.0.187.
struct AlbumUploadNameLess {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};
using AlbumUploadChecks = std::map<cRZString, bool, AlbumUploadNameLess>; // a row's caption, and whether it is ticked

// cITSWinProcAlbumUpload (iid 0xaca8eaba, 13 slots).
class cITSWinProcAlbumUpload : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xaca8eaba;

    virtual ifaces::cIGZWin *GetWindow() = 0;                 // slot 3 (folded 0x46390): the dialog, once loaded
    virtual bool LoadDialog(cIGZUnknown *scriptArg) = 0;      // slot 4, 0x613302: in the middle of the main window
    virtual void SetPage(uint32_t page) = 0;                  // slot 5, 0x61356d: 1 to 4; shows that page only
    virtual void SetChecked(const char *name, bool checked) = 0; // slot 6, 0x6131f9: adds the name if it is new
    virtual bool IsChecked(const char *name) = 0;             // slot 7, 0x613430: false for a name it does not have
    virtual void ClearChecks() = 0;                           // slot 8, 0x613258
    virtual void ShowChecks() = 0;                            // slot 9, 0x6135ea: puts the names in the rows
    virtual void SetText(const cIGZString *text) = 0;         // slot 10, 0x61350c: of page 2's text field
    virtual void GetText(cIGZString *text) = 0;               // slot 11, 0x6132a3
    virtual AlbumUploadChecks *GetChecks() = 0;               // slot 12 (folded 0x225280)
};

// cTSWinProcAlbumUpload (0x5c bytes):
//   +0x00 cRZWinProc4 (game vtable 0xde16ac, 25 slots)
//   +0x08 cITSWinProcAlbumUpload (game vtable 0xde1714, 13 slots)
class cTSWinProcAlbumUpload : public cRZWinProc4, public cITSWinProcAlbumUpload {
public:
    static constexpr uint32_t kClassId = 0xcca8eabe;
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kOriginalVTable = 0xde16ac;
    static constexpr uint32_t kOriginalFaceVTable = 0xde1714;
    static constexpr uint32_t kRowCount = 5; // rows of the dialog's list
    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    // 0x613260: a new one, not counted; the COM object's factory for kClassId.
    static cITSWinProcAlbumUpload *__cdecl Create();

    cTSWinProcAlbumUpload();                    // 0x6130a2
    ~cTSWinProcAlbumUpload() noexcept override; // 0x61315b (slot 5, the deleting destructor 0x6131da)
    cTSWinProcAlbumUpload(const cTSWinProcAlbumUpload &) = delete;
    cTSWinProcAlbumUpload &operator=(const cTSWinProcAlbumUpload &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6134c7
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6137a4: it gets its window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6137f6: the window goes
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6137d8

    // cITSWinProcAlbumUpload (+8)
    ifaces::cIGZWin *GetWindow() override { return mDialog; }
    bool LoadDialog(cIGZUnknown *scriptArg) override;
    void SetPage(uint32_t page) override;
    void SetChecked(const char *name, bool checked) override;
    bool IsChecked(const char *name) override;
    void ClearChecks() override { mChecks.clear(); }
    void ShowChecks() override;
    void SetText(const cIGZString *text) override;
    void GetText(cIGZString *text) override;
    AlbumUploadChecks *GetChecks() override { return &mChecks; }

    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // 0x6137b0: ends the dialog

    ifaces::cIGZWin *mWindow = nullptr; // +0x0c: whose procedure this is; not counted
    ifaces::cIGZWin *mDialog = nullptr; // +0x10: the script's first window (the same one); not counted
    uint32_t mPage = 0;                 // +0x14
    cRZAutoRefCount<cIGZScriptableControlSet> mControls; // +0x18: the script's
    // +0x1c, +0x28 and +0x44 are unused: 0x6130a2 and 0x61315b make and free them (counted references and lists of
    // them), and no other function of the class touches them.
    std::vector<cRZAutoRefCount<cIGZUnknown>> mUnidentified1c; // +0x1c
    cRZAutoRefCount<cIGZUnknown> mUnidentified28;              // +0x28
    // The windows of the rows, top to bottom. Nothing in the class fills these two or sets mFirstRow: ShowChecks only reads.
    std::vector<uint32_t> mCaptionIds;                         // +0x2c: the texts
    std::vector<uint32_t> mCheckIds;                           // +0x38: the buttons
    std::vector<cRZAutoRefCount<cIGZUnknown>> mUnidentified44; // +0x44
    AlbumUploadChecks mChecks;                                 // +0x50
    uint32_t mFirstRow = 0;                                    // +0x58: which of the names is in the top row
};

static_assert(sizeof(cTSWinProcAlbumUpload) == cTSWinProcAlbumUpload::kSize, "size");
static_assert(offsetof(cTSWinProcAlbumUpload, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mPage) == 0x14, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mControls) == 0x18, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mUnidentified28) == 0x28, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mCaptionIds) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mCheckIds) == 0x38, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mChecks) == 0x50, "layout");
static_assert(offsetof(cTSWinProcAlbumUpload, mFirstRow) == 0x58, "layout");

} // namespace nTSUI

extern "C" const uint8_t nTSUI_cTSWinProcAlbumUpload_Constructor; // 0x6130a2
extern "C" const uint8_t nTSUI_cTSWinProcAlbumUpload_Destructor;  // 0x61315b
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcAlbumUpload_vftable;
extern "C" const OwnedVTable ts2_nTSUI_cTSWinProcAlbumUpload_face_vftable;
inline const void *nTSUI::cTSWinProcAlbumUpload::OwnVTable() { return &ts2_nTSUI_cTSWinProcAlbumUpload_vftable; }
inline const void *nTSUI::cTSWinProcAlbumUpload::OwnFaceVTable()
{
    return &ts2_nTSUI_cTSWinProcAlbumUpload_face_vftable;
}
