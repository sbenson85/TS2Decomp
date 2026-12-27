#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSWinProcThumbnail.h"

#include <cstddef>
#include <cstdint>

// cTSWinProcCASSimChooserHead (0x34 bytes, class id 0x6d00efdf; RVAs are 1.18.0.187): a Sim of the family in
// Create-a-Sim's row. A Sim has a picture on a button, and a click opens a menu: edit or delete the Sim. The row's first
// place may have no Sim: its button is a plus, and the menu makes a new Sim. What is chosen goes as a command to the
// parent of the window (cTSWinProcCASSimChooser hands it on to the editor).
//   +0x00 cRZWinProc4 (game vtable 0xde0f10, 26 slots)
//   +0x08 cITSWinProcCASSimChooserHead (game vtable 0xde0f7c, 8 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xde0fa0, 4 slots)
class cTSWinProcCASSimChooserHead : public cRZWinProc4, public cITSWinProcCASSimChooserHead, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kClassId = 0x6d00efdf;
    static constexpr uint32_t kOriginalVTable = 0xde0f10;
    static constexpr uint32_t kOriginalFaceVTable = 0xde0f7c;
    static constexpr uint32_t kOriginalMessageVTable = 0xde0fa0;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMessageVTable();

    // The commands sent to the parent window: param2 the Sim's GUID (0 without a Sim), param3 the parent's id.
    static constexpr uint32_t kCommandEditSim = 0x6d937a61;
    static constexpr uint32_t kCommandDeleteSim = 0xede6b8b7;
    static constexpr uint32_t kCommandNewSim = 0xcde6b89e;
    static constexpr uint32_t kCommandNewDog = 0xf101c909;
    static constexpr uint32_t kCommandNewCat = 0xf101c911;
    static constexpr uint32_t kCommandMakeBaby = 0xede6b8bc;

    // Sent when a head opens its menu, so that the others close theirs: data1 the Sim's object id and data3 its
    // neighbour id (0 without a Sim), data2 1.
    static constexpr uint32_t kMsgHeadPicked = 0x93;

    // A family has at most this many humans and this many pets.
    static constexpr uint32_t kMaxHumans = 8;
    static constexpr uint32_t kMaxPets = 6;

    cTSWinProcCASSimChooserHead();                         // 0x6068f5
    ~cTSWinProcCASSimChooserHead() noexcept override;      // 0x606a8f (deleting destructor 0x606b46)
    cTSWinProcCASSimChooserHead(const cTSWinProcCASSimChooserHead &) = delete;
    cTSWinProcCASSimChooserHead &operator=(const cTSWinProcCASSimChooserHead &) = delete;

    static cITSWinProcCASSimChooserHead *__cdecl Create(); // 0x606cd2: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x606dde
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x607b89
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x60822e
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13 (folded 0x5d6cc9)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);  // slot 25, 0x607c84

    // cITSWinProcCASSimChooserHead (+0x08)
    void SetSim(cITSPerson *person) override;                   // slot 3, 0x60754b
    cITSPerson *GetSim() override { return mPerson.Get(); }     // slot 4 (folded 0x147d00)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 5 (folded 0x15e550)
    void SetSelected(bool selected) override;                   // slot 6, 0x60796c
    void ShowMenu(bool show) override;                          // slot 7, 0x6079ec

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x606b65

    MessageIdSet mMessageIds;                        // +0x10
    uint32_t mGuid = 0;                              // +0x18: the Sim's. DEVIATION(init): 0x6068f5 leaves it unset
    bool mSelected = false;                          // +0x1c
    cRZAutoRefCount<cITSWinProcThumbnail> mThumbnail; // +0x20
    cRZAutoRefCount<cITSPerson> mPerson;             // +0x24
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;        // +0x28
    cRZAutoRefCount<cIGZWinBtn> mButton;             // +0x2c
    cRZAutoRefCount<cITSUIBridge> mBridge;           // +0x30

private:
    void SetTooltips(cITSObjectSelector *info);
    void SetTooltip(uint32_t buttonId, const cRZString &text);
    void ChooseEditButton();
    void OfferNewSims();
    void AnnouncePicked();
    void SendCommand(ifaces::cIGZWin *window, uint32_t command);
};

static_assert(sizeof(cTSWinProcCASSimChooserHead) == cTSWinProcCASSimChooserHead::kSize, "size");
static_assert(offsetof(cTSWinProcCASSimChooserHead, mMessageIds) == 0x10 &&
                  offsetof(cTSWinProcCASSimChooserHead, mGuid) == 0x18 &&
                  offsetof(cTSWinProcCASSimChooserHead, mSelected) == 0x1c &&
                  offsetof(cTSWinProcCASSimChooserHead, mThumbnail) == 0x20 &&
                  offsetof(cTSWinProcCASSimChooserHead, mPerson) == 0x24 &&
                  offsetof(cTSWinProcCASSimChooserHead, mWindow) == 0x28 &&
                  offsetof(cTSWinProcCASSimChooserHead, mButton) == 0x2c &&
                  offsetof(cTSWinProcCASSimChooserHead, mBridge) == 0x30,
              "layout");

extern "C" const uint8_t cTSWinProcCASSimChooserHead_Constructor; // 0x6068f5
extern "C" const uint8_t cTSWinProcCASSimChooserHead_Destructor;  // 0x606a8f
extern "C" const OwnedVTable ts2_cTSWinProcCASSimChooserHead_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCASSimChooserHead_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcCASSimChooserHead_msg_vftable;
inline const void *cTSWinProcCASSimChooserHead::OwnVTable() { return &ts2_cTSWinProcCASSimChooserHead_vftable; }
inline const void *cTSWinProcCASSimChooserHead::OwnFaceVTable() { return &ts2_cTSWinProcCASSimChooserHead_face_vftable; }
inline const void *cTSWinProcCASSimChooserHead::OwnMessageVTable() { return &ts2_cTSWinProcCASSimChooserHead_msg_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcCASSimChooser.cpp).
struct cTSWinProcCASSimChooserHeadAdapters {
    using Self = cTSWinProcCASSimChooserHead;
    using Face = cITSWinProcCASSimChooserHead;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall SetSim(Face *face, void *, cITSPerson *person);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static void __fastcall ShowMenu(Face *face, void *, bool show);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
