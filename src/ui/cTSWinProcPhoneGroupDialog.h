#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "ui/cTSWinProcManageGroups.h"

#include <cstddef>
#include <cstdint>

// The dialog's own face (+0x11c, iid 0x0f99fa37, 4 slots).
class cITSWinProcPhoneGroupDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0f99fa37;
    static constexpr uint32_t kClassId = 0x0f99fa42;

    virtual cITSObjectDialog *AsObjectDialog() = 0; // slot 3
};

// cTSWinProcPhoneGroupDialog (0x124 bytes; RVAs 1.18.0.187): the Manage Groups dialog as it opens on the phone, where the
// player picks a group to call. Its members are shown with their pictures. Accepting it puts their neighbour ids in the
// stack object's first array and the group's id in the caller's first argument.
//   +0x000 cTSWinProcManageGroups (game vtable 0xdeee80, 35 slots; +0x08 0xdeef10, +0x0c 0xdeef24)
//   +0x11c cITSWinProcPhoneGroupDialog (0xdeef5c, 4 slots)
//
// Standalone shape: every instance comes from the COM factory 0x6eaae5, which is hooked.
class cTSWinProcPhoneGroupDialog : public cTSWinProcManageGroups, public cITSWinProcPhoneGroupDialog {
public:
    static constexpr uint32_t kSize = 0x124;
    static constexpr uint32_t kOriginalVTable = 0xdeee80;
    static constexpr uint32_t kOriginalFaceVTable = 0xdeef10; // cITSWinProcManageGroups
    static constexpr uint32_t kOriginalObjectVTable = 0xdeef24;
    static constexpr uint32_t kOriginalPhoneVTable = 0xdeef5c;

    static constexpr uint32_t kPhoneScript = 0xcafe0056;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectVTable();
    static const void *OwnPhoneVTable();
    static cITSWinProcPhoneGroupDialog *__cdecl Create(); // 0x6eaae5: a new dialog's own face, not counted

    cTSWinProcPhoneGroupDialog();                    // 0x6ea878
    ~cTSWinProcPhoneGroupDialog() noexcept override; // 0x6ea8c4 (deleting: 0x6ea8e7)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6eacf8
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cTSWinProcManageGroups, and cITSWinProcPhoneGroupDialog's slot 3
    cITSObjectDialog *AsObjectDialog() override { return this; } // slot 27 (folded 0x6e70ed)
    bool AcceptGroups() override;                                // slot 29, 0x6eac1e: closes with 1
    void SaveGroups() override {}                                // slot 31 (folded): nothing can be changed here
    void SetUpMemberList() override;                             // slot 32, 0x6eab2e: the picture, the icon and the name
    bool AddMemberRow(uint32_t personDataId) override;           // slot 33, 0x6ea909
    void UpdateCapacityText() override;                          // slot 34, 0x6eadb0: hides it

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6ead5e: and the stack object

    cTSObject *mStackObject = nullptr; // +0x120, not counted
};
static_assert(sizeof(cTSWinProcPhoneGroupDialog) == cTSWinProcPhoneGroupDialog::kSize, "size");
static_assert(offsetof(cTSWinProcPhoneGroupDialog, mStackObject) == 0x120, "layout");

extern "C" const uint8_t cTSWinProcPhoneGroupDialog_Constructor; // 0x6ea878
extern "C" const uint8_t cTSWinProcPhoneGroupDialog_Destructor;  // 0x6ea8c4
extern "C" const OwnedVTable ts2_cTSWinProcPhoneGroupDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneGroupDialog_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneGroupDialog_object_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneGroupDialog_phone_vftable;
inline const void *cTSWinProcPhoneGroupDialog::OwnVTable() { return &ts2_cTSWinProcPhoneGroupDialog_vftable; }
inline const void *cTSWinProcPhoneGroupDialog::OwnFaceVTable() { return &ts2_cTSWinProcPhoneGroupDialog_face_vftable; }
inline const void *cTSWinProcPhoneGroupDialog::OwnObjectVTable()
{
    return &ts2_cTSWinProcPhoneGroupDialog_object_vftable;
}
inline const void *cTSWinProcPhoneGroupDialog::OwnPhoneVTable() { return &ts2_cTSWinProcPhoneGroupDialog_phone_vftable; }
