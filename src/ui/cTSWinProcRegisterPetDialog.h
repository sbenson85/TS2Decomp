#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcBaseObjectDialog.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcRegisterPetDialog (iid 0x11a66bf9): nothing beyond cIGZUnknown.
class cITSWinProcRegisterPetDialog : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x11a66bf9;
};

// cTSWinProcRegisterPetDialog (0x54 bytes; RVAs 1.18.0.187): registers a pet's looks as a breed under the name the
// player types, for a price.
//   +0x00 cTSWinProcBaseObjectDialog (vtable 0xdf0d4c, 31 slots; +0x0c cITSObjectDialog 0xdf0dcc, 13 slots)
//   +0x20 cITSWinProcRegisterPetDialog (vtable 0xdf0e04, 3 slots)
class cTSWinProcRegisterPetDialog : public cTSWinProcBaseObjectDialog, public cITSWinProcRegisterPetDialog {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kOriginalVTable = 0xdf0d4c;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdf0dcc;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf0e04;

    static constexpr uint32_t kScriptInstance = 0xfeeda013;

    enum Control : uint32_t {
        kNameEdit = 0x101aa,
        kPriceText = 0x555500aa, // its caption is the format the price goes in
    };

    // The arguments of the object the dialog is for.
    enum Argument : int16_t { kPetArgument = 0, kPriceArgument = 1 };

    static const void *OwnVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnFaceVTable();
    static cITSWinProcRegisterPetDialog *__cdecl Create(); // 0x6fcdc2: a new dialog's +0x20 face, not counted

    cTSWinProcRegisterPetDialog();                    // 0x6fcc51
    ~cTSWinProcRegisterPetDialog() noexcept override; // 0x6fcca9 (deleting: 0x6fcd23)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6fcf34
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    // slot 3, 0x6fcd42: accepting needs a name.
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override;
    // slot 6, 0x6fd09f: false without the price and the name in the window.
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;

    // cTSWinProcBaseDialog
    uint32_t GetScriptInstance() override { return kScriptInstance; } // slot 25, 0x6fce05
    bool OnCommandA() override;               // slot 27, 0x6fce0b: false, and the dialog stays, when it was not saved
    void FillDialog() override;               // slot 30, 0x6fceb9: shows the price before the dialog runs

    // cITSObjectDialog
    void Bind(cITSObjectHandle *object, const void *parameters) override; // slot 6, 0x6fd060

    bool SaveBreed(const cIGZString &name); // 0x6fcf81

    cRZAutoRefCount<ifaces::cIGZWin> mPriceText; // +0x24
    cRZAutoRefCount<ifaces::cIGZWin> mNameEdit;  // +0x28
    cRZString mPriceFormat;                      // +0x2c
    int32_t mPet = 0;                            // +0x4c: its neighbour id
    int32_t mPrice = 0;                          // +0x50

private:
    cRZString TypedName() const;
};
static_assert(sizeof(cTSWinProcRegisterPetDialog) == cTSWinProcRegisterPetDialog::kSize, "size");
static_assert(offsetof(cTSWinProcRegisterPetDialog, mPriceText) == 0x24, "layout");
static_assert(offsetof(cTSWinProcRegisterPetDialog, mNameEdit) == 0x28, "layout");
static_assert(offsetof(cTSWinProcRegisterPetDialog, mPriceFormat) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcRegisterPetDialog, mPet) == 0x4c, "layout");
static_assert(offsetof(cTSWinProcRegisterPetDialog, mPrice) == 0x50, "layout");

extern "C" const uint8_t cTSWinProcRegisterPetDialog_Constructor; // 0x6fcc51
extern "C" const uint8_t cTSWinProcRegisterPetDialog_Destructor;  // 0x6fcca9
extern "C" const OwnedVTable ts2_cTSWinProcRegisterPetDialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRegisterPetDialog_objectdialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRegisterPetDialog_face_vftable;
inline const void *cTSWinProcRegisterPetDialog::OwnVTable() { return &ts2_cTSWinProcRegisterPetDialog_vftable; }
inline const void *cTSWinProcRegisterPetDialog::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcRegisterPetDialog_objectdialog_vftable;
}
inline const void *cTSWinProcRegisterPetDialog::OwnFaceVTable()
{
    return &ts2_cTSWinProcRegisterPetDialog_face_vftable;
}

struct cTSWinProcRegisterPetDialogAdapters {
    using Self = cTSWinProcRegisterPetDialog;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static bool __fastcall OnCommandA(Self *self);
    static void __fastcall FillDialog(Self *self);
    static void __fastcall Bind(cITSObjectDialog *face, void *, cITSObjectHandle *object, const void *parameters);
    static bool __fastcall SaveBreed(Self *self, void *, const cIGZString *name);
};
