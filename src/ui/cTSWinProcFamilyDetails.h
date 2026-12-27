#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSNeighbor.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSWinProcThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <vector>

class cITSFamily;

namespace ifaces {
class cIGZWin;
}

// The part of a dialog about a family that shows its members, up to eight of them, and tells about the one picked. RVAs are
// 1.18.0.187.

// cITSWinProcFamilyDetails (iid 0x2d07d7f1, 6 slots): its face (+8).
class cITSWinProcFamilyDetails : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2d07d7f1;

    virtual void SetFamily(cITSFamily *family) = 0;    // slot 3, 0x7b767c: null shows nobody
    virtual void SetSelectedMember(uint32_t index) = 0; // slot 4: kept only; what is shown stays
    virtual ifaces::cIGZWin *GetWindow() = 0;          // slot 5
};

// cTSWinProcFamilyDetails (0x60 bytes): the window procedure of that part.
//   +0x00 cRZWinProc4 (game vtable 0xdffa48, 26 slots)
//   +0x08 cITSWinProcFamilyDetails (0xdffab4, 6 slots)
//
// The dialogs have more than one such window, so the ids of the members' buttons and pictures count from the window's own.
class cTSWinProcFamilyDetails : public cRZWinProc4, public cITSWinProcFamilyDetails {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kOriginalVTable = 0xdffa48;
    static constexpr uint32_t kOriginalFaceVTable = 0xdffab4;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMaxMembers = 8;
    // The first member's button and picture, from the window's id on.
    static constexpr uint32_t kFirstButton = 1;
    static constexpr uint32_t kFirstPicture = 0x11;
    // A window with this id or a higher one is only to look at: its buttons do nothing.
    static constexpr uint32_t kFirstWindowToLookAt = 0xd0100;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcFamilyDetails();                    // 0x7b2816
    ~cTSWinProcFamilyDetails() noexcept override; // 0x7b29f7 (deleting destructor 0x7b2b89)
    cTSWinProcFamilyDetails(const cTSWinProcFamilyDetails &) = delete;
    cTSWinProcFamilyDetails &operator=(const cTSWinProcFamilyDetails &) = delete;

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7b6e92
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7b8621: fills the window
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7b8c2c: lets go of it all
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7b8bec: picks a member

    // cITSWinProcFamilyDetails (+8)
    void SetFamily(cITSFamily *family) override;
    void SetSelectedMember(uint32_t index) override { mSelected = index; } // folded 0x1489e0
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); }        // folded 0x15e550

    void ShowSelectedMember();                           // 0x7b6f9a: the buttons, and all about the member picked
    void UpdateMemberButtons();                          // 0x7b7446
    void ShowLevel(cITSNeighbor *member, int aspiration); // 0x7b77da: the text about the member's aspiration level
    void ShowMembers();                                  // 0x7b79b5: every member's picture and name

    template <class T> using CountedList = std::vector<cRZAutoRefCount<T>>;

    uint32_t mSelected = 0;                              // +0x0c: of mMembers
    CountedList<cITSWinProcThumbnail> mThumbnails;       // +0x10: kMaxMembers of them
    CountedList<cITSNeighbor> mMembers;                  // +0x1c
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;            // +0x28
    cRZAutoRefCount<cITSWinProcFillBar> mAspirationBar;  // +0x2c
    // Unused: only the constructor (0x7b2816) and the destructor (0x7b29f7) touch these.
    CountedList<cIGZUnknown> mUnidentified30[4];         // +0x30

private:
    uint32_t MemberCount() const { return static_cast<uint32_t>(mMembers.size()); }
    void AddThumbnail(uint32_t index);
    void CreateAspirationBar();
    void ShowName(cITSNeighbor *member);
    void ShowAspiration(uint16_t aspiration, bool isHuman);
    void ShowAspirationBar(cITSNeighbor *member, bool isHuman);
};

static_assert(sizeof(cTSWinProcFamilyDetails) == cTSWinProcFamilyDetails::kSize, "size");
static_assert(offsetof(cTSWinProcFamilyDetails, mSelected) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcFamilyDetails, mThumbnails) == 0x10, "layout");
static_assert(offsetof(cTSWinProcFamilyDetails, mMembers) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcFamilyDetails, mWindow) == 0x28, "layout");
static_assert(offsetof(cTSWinProcFamilyDetails, mAspirationBar) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcFamilyDetails, mUnidentified30) == 0x30, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSWinProcFamilyDetails_Constructor; // 0x7b2816
extern "C" const uint8_t cTSWinProcFamilyDetails_Destructor;  // 0x7b29f7

extern "C" const OwnedVTable ts2_cTSWinProcFamilyDetails_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcFamilyDetails_face_vftable;
inline const void *cTSWinProcFamilyDetails::OwnVTable() { return &ts2_cTSWinProcFamilyDetails_vftable; }
inline const void *cTSWinProcFamilyDetails::OwnFaceVTable() { return &ts2_cTSWinProcFamilyDetails_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcFamilyDetails.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcFamilyDetailsAdapters {
    using Self = cTSWinProcFamilyDetails;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetFamily(cITSWinProcFamilyDetails *face, void *, cITSFamily *family);
};
