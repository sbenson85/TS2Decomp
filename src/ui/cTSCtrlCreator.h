#pragma once
#include <cstdint>

#include "game/owned.h"
#include "gz/cGZWinCtrlMgr.h" // cIGZWinCtrlMgr
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"

class cIGZWin;

// The face of a window-control creator (cIGZWinCtrlCreator in gz/cGZWinCtrlMgr.h names the same interface for the manager's
// side; this declaration carries the signatures the Sims 2 creator itself has). iid 0xa2ed067f. Slot 3 answers the creator's
// class id, 4 / 5 come when the manager adds / removes the creator, 6 makes a control, 7..9 are unused by the game's callers.
class cIGZCtrlCreator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xa2ed067f;

    virtual uint32_t GetClassId() = 0;                                                  // 3
    virtual bool OnAdd() = 0;                                                           // 4
    virtual bool OnRemove() = 0;                                                        // 5
    virtual bool CreateControl(uint32_t type, uint32_t iid, void **out) = 0;            // 6
    // Does nothing.
    virtual bool UnidentifiedSlot7(uint32_t a, uint32_t b) = 0;                         // 7 (folded 0x1474b0): false
    virtual const char *GetName() = 0;                                                  // 8 (folded 0x3a5990): the empty text
    virtual const char *GetNameOf(uint32_t type) = 0;                                   // 9: the empty text
};

// The creator's own face at +0 (iid 0x2786ddc5, vtable 0xde8374): the three IUnknown slots; the deleting destructor follows.
class cITSCtrlCreator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2786ddc5;
};

// cTSCtrlCreator: the control creator the Sims 2 UI registers with the window manager's control manager (COM class
// 0x6786ddc5, made by the factory 0x679077 of the UI COM director). It makes the game's own window controls (buttons,
// text edits, list boxes, ...) by asking the control manager for its default control of the same type, and gives the
// generic window the game's colours. RVAs are 1.18.0.187.
// Faces (RTTI order): cITSCtrlCreator at +0 (vtable 0xde8374, 4 slots with the deleting destructor), cIGZCtrlCreator at +4
// (vtable 0xde8388, 10 slots). Size 0x10.
class cTSCtrlCreator : public cITSCtrlCreator, public cIGZCtrlCreator {
public:
    static constexpr uint32_t kClassId = 0x6786ddc5;
    static constexpr uint32_t kSize = 0x10;

    // The control types (the `type` of CreateControl) this creator answers.
    static constexpr uint32_t kTypeText = 0x88963e15;
    static constexpr uint32_t kTypeListBox = 0x28963e36;
    static constexpr uint32_t kTypeGenericWindow = 0x88963e39;

    static const void *OwnVTable();     // +0 (0xde8374)
    static const void *OwnFaceVTable(); // +4 (0xde8388)

    static cITSCtrlCreator *__cdecl Create(); // 0x679077: the COM factory

    cTSCtrlCreator();                    // 0x678fca
    virtual ~cTSCtrlCreator() noexcept; // 0x678fee (deleting: 0x679034)
    cTSCtrlCreator(const cTSCtrlCreator &) = delete;
    cTSCtrlCreator &operator=(const cTSCtrlCreator &) = delete;

    // cIGZUnknown, shared by both faces (the compiler emits the +4 adjustor thunks).
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x6791cb
    uint32_t AddRef() override { return ++mRefCount; }       // 1 (folded 0x145260)
    uint32_t Release() override;                             // 2, 0x67922c

    // cIGZCtrlCreator (face at +4).
    uint32_t GetClassId() override { return kClassId; }                     // 3, 0x6790a9
    bool OnAdd() override;                                                  // 4, 0x6790af
    bool OnRemove() override;                                               // 5, 0x6791be
    bool CreateControl(uint32_t type, uint32_t iid, void **out) override;   // 6, 0x679053
    bool UnidentifiedSlot7(uint32_t, uint32_t) override { return false; }   // 7 (folded 0x1474b0)
    const char *GetName() override;                                         // 8 (folded 0x3a5990)
    const char *GetNameOf(uint32_t type) override;                          // 9, 0x67906f

    // Non-virtual helpers.
    bool Dispatch(uint32_t type, uint32_t iid, void **out);                 // 0x679450
    bool MakeDefault(uint32_t type, uint32_t iid, void **out);        // 0x679249 (made as interface 0x8810)
    bool MakeDefaultAsUnknown(uint32_t type, uint32_t iid, void **out); // 0x6795db (made as interface 1)
    bool MakeDefaultAs(uint32_t type, uint32_t makeIid, uint32_t iid, void **out);
    bool MakeListBox(uint32_t type, uint32_t iid, void **out);              // 0x6792b3
    bool MakeGenericWindow(uint32_t type, uint32_t iid, void **out);        // 0x679333
    bool SetBackgroundFromColor(cIGZWin *window, uint32_t colorId);         // 0x67968a
    static bool __stdcall SetSystemColor(cIGZWinCtrlMgr *manager, uint32_t colorId, int sysColorIndex); // 0x679642

private:
    uint32_t mRefCount;                        // +8
    cRZAutoRefCount<cIGZWinCtrlMgr> mWinMgr;   // +0xC the control manager, held from OnAdd to OnRemove
};
static_assert(sizeof(cTSCtrlCreator) == cTSCtrlCreator::kSize);

extern "C" const OwnedVTable ts2_cTSCtrlCreator_vftable;
extern "C" const OwnedVTable ts2_cTSCtrlCreator_face_vftable;
inline const void *cTSCtrlCreator::OwnVTable() { return &ts2_cTSCtrlCreator_vftable; }
inline const void *cTSCtrlCreator::OwnFaceVTable() { return &ts2_cTSCtrlCreator_face_vftable; }
