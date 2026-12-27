#pragma once
#include "gz/cIGZWinText.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSWinProcPhoneBookDialog.h"

class cITSObjectSelector;

// cITSWinProcPhoneBookServices (iid 0x2c16c5b9, 4 slots): the class's own face at +0x124.
class cITSWinProcPhoneBookServices : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2c16c5b9;

    virtual cITSWinProcPhoneBookDialog *AsPhoneBookDialog() = 0; // slot 3
};

// cTSWinProcPhoneBookServices (0x13c bytes; RVAs 1.18.0.187): the phone book from which the player picks a service. The
// stack object's first id list has the ids of the objects that stand for the services; accepting leaves the picked one's.
//   +0x000 cTSWinProcPhoneBookDialog (vtables 0xdee328 with 39 slots, 0xdee3c8, 0xdee3dc)
//   +0x124 cITSWinProcPhoneBookServices (0xdee414, 4 slots)
class cTSWinProcPhoneBookServices : public cTSWinProcPhoneBookDialog, public cITSWinProcPhoneBookServices {
public:
    static constexpr uint32_t kSize = 0x13c;
    static constexpr uint32_t kOriginalVTable = 0xdee328;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee3c8;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdee3dc;
    static constexpr uint32_t kOriginalServicesVTable = 0xdee414;

    static constexpr uint32_t kDialogScript = 0x8c159243;

    enum Control : uint32_t {
        kInstructionText = 0x1000,
        kNameText = 0x2000,
        kPicture = 0x3001,
        kList = 0x4000,
    };

    // The dialog's own texts (kTextTable).
    enum Text : uint16_t {
        kInstructionDefaultText = 9,
        kNameFormatText = 16, // the picked service's name
    };

    static constexpr uint32_t kNameColumn = 1; // of the list; its cells' data is the service's selector

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnServicesVTable();

    cTSWinProcPhoneBookServices();                    // 0x6df30c
    ~cTSWinProcPhoneBookServices() noexcept override; // 0x6df380 (deleting: 0x6df42f)

    // 0x6df5c1 (__cdecl, class 0xcc16c63a): a new dialog's +0x124 face.
    static cITSWinProcPhoneBookServices *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6df771
    uint32_t AddRef() override { return cTSWinProcPhoneBookDialog::AddRef(); }
    uint32_t Release() override { return cTSWinProcPhoneBookDialog::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x6df7d7
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x6df90f
    bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 25, 0x6df90a: the base's
    bool AcceptChoice() override;                                                 // slot 26, 0x6df64b
    bool OnBeforeModal() override;                                                // slot 28, 0x6df6a7
    virtual void ListServices();                                                  // slot 38, 0x6df512

    cITSWinProcPhoneBookDialog *AsPhoneBookDialog() override { return this; } // folded 0x6df598

    // 0x6df451: a new last row with the service's catalogue name.
    void AddService(cITSObjectSelector *selector, uint32_t key);
    void ClearServices();      // 0x6df5aa
    uint32_t GetSelectedKey(); // 0x6df60a: the selected row's; 0 for none

    cRZAutoRefCount<cITSWinListBox> mList;      // +0x128: the row keys are the services' ids
    cRZAutoRefCount<cIGZWinText> mInstruction;  // +0x12c
    cRZAutoRefCount<cIGZWinText> mName;         // +0x130
    cRZAutoRefCount<cIGZWinBitmap> mPicture;    // +0x134
    cRZAutoRefCount<cIGZBuffer> mPictureMask;   // +0x138: the picture's own image

private:
    void ShowName(uint32_t row);
    void ShowPicture(uint32_t row);
    cRZAutoRefCount<cIGZBuffer> LoadServicePicture(cITSObjectSelector *selector);
};

static_assert(sizeof(cTSWinProcPhoneBookServices) == cTSWinProcPhoneBookServices::kSize, "size");
static_assert(offsetof(cTSWinProcPhoneBookServices, mList) == 0x128, "layout");
static_assert(offsetof(cTSWinProcPhoneBookServices, mPictureMask) == 0x138, "layout");

// cITSWinProcPhoneServices (iid 0xd0ae6831, 4 slots): the class's own face at +0x13c.
class cITSWinProcPhoneServices : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xd0ae6831;

    virtual cITSWinProcPhoneBookDialog *AsPhoneBookDialog() = 0; // slot 3
};

// cTSWinProcPhoneServices (0x140 bytes; RVAs 1.18.0.187): the same dialog for services that need not have an object on the
// lot. The id list has the 32-bit ids of their object definitions, each as two words, the low one first.
//   +0x000 cTSWinProcPhoneBookServices (vtables 0xdee870 with 39 slots, 0xdee910, 0xdee924, 0xdee95c)
//   +0x13c cITSWinProcPhoneServices (0xdee970, 4 slots)
class cTSWinProcPhoneServices : public cTSWinProcPhoneBookServices, public cITSWinProcPhoneServices {
public:
    static constexpr uint32_t kSize = 0x140;
    static constexpr uint32_t kOriginalVTable = 0xdee870;
    static constexpr uint32_t kOriginalFaceVTable = 0xdee910;
    static constexpr uint32_t kOriginalObjectDialogVTable = 0xdee924;
    static constexpr uint32_t kOriginalServicesVTable = 0xdee95c;
    static constexpr uint32_t kOriginalPhoneServicesVTable = 0xdee970;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnObjectDialogVTable();
    static const void *OwnServicesVTable();
    static const void *OwnPhoneServicesVTable();

    cTSWinProcPhoneServices();                    // 0x6e2882
    ~cTSWinProcPhoneServices() noexcept override; // 0x6e28c6 (deleting: 0x6e28f3)

    // 0x6e29c1 (__cdecl, class 0xf0ae6837): a new dialog's +0x13c face.
    static cITSWinProcPhoneServices *__cdecl Create();

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6e2a76
    uint32_t AddRef() override { return cTSWinProcPhoneBookServices::AddRef(); }
    uint32_t Release() override { return cTSWinProcPhoneBookServices::Release(); }

    bool AcceptChoice() override; // slot 26, 0x6e2a0a
    void ListServices() override; // slot 38, 0x6e2915

    cITSWinProcPhoneBookDialog *AsPhoneBookDialog() override { return this; } // folded 0x6df598
};

static_assert(sizeof(cTSWinProcPhoneServices) == cTSWinProcPhoneServices::kSize, "size");

extern "C" const uint8_t cTSWinProcPhoneBookServices_Constructor; // 0x6df30c
extern "C" const uint8_t cTSWinProcPhoneBookServices_Destructor;  // 0x6df380
extern "C" const uint8_t cTSWinProcPhoneServices_Constructor;     // 0x6e2882
extern "C" const uint8_t cTSWinProcPhoneServices_Destructor;      // 0x6e28c6

extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookServices_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookServices_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookServices_object_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneBookServices_services_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneServices_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneServices_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneServices_object_dialog_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneServices_services_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPhoneServices_phone_services_vftable;
inline const void *cTSWinProcPhoneBookServices::OwnVTable() { return &ts2_cTSWinProcPhoneBookServices_vftable; }
inline const void *cTSWinProcPhoneBookServices::OwnFaceVTable()
{
    return &ts2_cTSWinProcPhoneBookServices_face_vftable;
}
inline const void *cTSWinProcPhoneBookServices::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPhoneBookServices_object_dialog_vftable;
}
inline const void *cTSWinProcPhoneBookServices::OwnServicesVTable()
{
    return &ts2_cTSWinProcPhoneBookServices_services_vftable;
}
inline const void *cTSWinProcPhoneServices::OwnVTable() { return &ts2_cTSWinProcPhoneServices_vftable; }
inline const void *cTSWinProcPhoneServices::OwnFaceVTable() { return &ts2_cTSWinProcPhoneServices_face_vftable; }
inline const void *cTSWinProcPhoneServices::OwnObjectDialogVTable()
{
    return &ts2_cTSWinProcPhoneServices_object_dialog_vftable;
}
inline const void *cTSWinProcPhoneServices::OwnServicesVTable()
{
    return &ts2_cTSWinProcPhoneServices_services_vftable;
}
inline const void *cTSWinProcPhoneServices::OwnPhoneServicesVTable()
{
    return &ts2_cTSWinProcPhoneServices_phone_services_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPhoneBookDialog.cpp).
struct cTSWinProcPhoneBookServicesAdapters {
    using Self = cTSWinProcPhoneBookServices;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall AcceptChoice(Self *self);
    static bool __fastcall OnBeforeModal(Self *self);
    static void __fastcall ListServices(Self *self);
};

struct cTSWinProcPhoneServicesAdapters {
    using Self = cTSWinProcPhoneServices;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall AcceptChoice(Self *self);
    static void __fastcall ListServices(Self *self);
};
