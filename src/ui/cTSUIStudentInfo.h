#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZUnknownBase.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// A row of the dialog that sends Sims to college (cTSWinProcSendSimsToCollege). RVAs are 1.18.0.187.

// cITSUIStudentInfo (iid 0xaeb96203, 18 slots): a Sim who can go.
class cITSUIStudentInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xaeb96203;

    virtual uint32_t GetPersonDataId() = 0;                       // slot 3, folded 0x22fca0
    virtual int32_t GetNeighborId() = 0;                          // slot 4, folded 0x254bb0
    virtual const cIGZString *GetFirstName() = 0;                 // slot 5, folded 0x18ea60
    virtual const cIGZString *GetLastName() = 0;                  // slot 6, folded 0x2441e0
    virtual const cIGZString *GetFullName() = 0;                  // slot 7, folded 0x474200
    virtual bool IsTownie() = 0;                                  // slot 8, folded 0x1fc030
    virtual int32_t GetScholarship() = 0;                         // slot 9, folded 0x255730: what the Sim brings along
    virtual void SetPersonDataId(uint32_t id) = 0;                // slot 10, folded 0x3bdbc0
    virtual void SetNeighborId(int32_t id) = 0;                   // slot 11, folded 0x209e20
    virtual cIGZString &SetFirstName(const cIGZString &name) = 0; // slot 12, folded 0x6f741a
    virtual cIGZString &SetLastName(const cIGZString &name) = 0;  // slot 13, folded 0x7bedde
    virtual cIGZString &SetFullName(const cIGZString &name) = 0;  // slot 14, folded 0x7bedd6
    virtual void SetIsTownie(bool isTownie) = 0;                  // slot 15, folded 0x1fc0f0
    virtual void SetScholarship(int32_t amount) = 0;              // slot 16, folded 0x435260
    virtual int8_t Compare(cITSUIStudentInfo *other) = 0;         // slot 17, folded 0x7be33f: by last name, then first name
};

// cTSUIStudentInfo (0x7c bytes): the row.
//   +0x00 cRZUnknown (game vtable 0xe005c8, 6 slots)
//   +0x08 cITSUIStudentInfo (0xe005e4, 18 slots)
class cTSUIStudentInfo : public rz::cRZUnknown, public cITSUIStudentInfo {
public:
    static constexpr uint32_t kSize = 0x7c;
    static constexpr uint32_t kOriginalVTable = 0xe005c8;
    static constexpr uint32_t kOriginalFaceVTable = 0xe005e4;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSUIStudentInfo();                    // 0x7bdc5d
    ~cTSUIStudentInfo() noexcept override; // 0x7bdde2 (deleting destructor 0x7bdf3a)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bed44
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUIStudentInfo (+8)
    uint32_t GetPersonDataId() override { return mPersonDataId; }
    int32_t GetNeighborId() override { return mNeighborId; }
    const cIGZString *GetFirstName() override { return &mFirstName; }
    const cIGZString *GetLastName() override { return &mLastName; }
    const cIGZString *GetFullName() override { return &mFullName; }
    bool IsTownie() override { return mIsTownie; }
    int32_t GetScholarship() override { return mScholarship; }
    void SetPersonDataId(uint32_t id) override { mPersonDataId = id; }
    void SetNeighborId(int32_t id) override { mNeighborId = id; }
    cIGZString &SetFirstName(const cIGZString &name) override { return mFirstName = name; }
    cIGZString &SetLastName(const cIGZString &name) override { return mLastName = name; }
    cIGZString &SetFullName(const cIGZString &name) override { return mFullName = name; }
    void SetIsTownie(bool isTownie) override { mIsTownie = isTownie; }
    void SetScholarship(int32_t amount) override { mScholarship = amount; }
    int8_t Compare(cITSUIStudentInfo *other) override;

    cRZString mFirstName;       // +0x0c
    cRZString mLastName;        // +0x2c
    cRZString mFullName;        // +0x4c
    uint32_t mPersonDataId = 0; // +0x6c
    int32_t mNeighborId = 0;    // +0x70
    int32_t mScholarship = 0;   // +0x74
    bool mIsTownie = false;     // +0x78
};
static_assert(sizeof(cTSUIStudentInfo) == cTSUIStudentInfo::kSize, "size");
static_assert(offsetof(cTSUIStudentInfo, mFirstName) == 0x0c, "layout");
static_assert(offsetof(cTSUIStudentInfo, mLastName) == 0x2c, "layout");
static_assert(offsetof(cTSUIStudentInfo, mFullName) == 0x4c, "layout");
static_assert(offsetof(cTSUIStudentInfo, mPersonDataId) == 0x6c, "layout");
static_assert(offsetof(cTSUIStudentInfo, mNeighborId) == 0x70, "layout");
static_assert(offsetof(cTSUIStudentInfo, mScholarship) == 0x74, "layout");
static_assert(offsetof(cTSUIStudentInfo, mIsTownie) == 0x78, "layout");

// The compiler's symbols under plain names, for the hooks and the tests.
extern "C" const uint8_t cTSUIStudentInfo_Constructor; // 0x7bdc5d
extern "C" const uint8_t cTSUIStudentInfo_Destructor;  // 0x7bdde2

extern "C" const OwnedVTable ts2_cTSUIStudentInfo_vftable;
extern "C" const OwnedVTable ts2_cTSUIStudentInfo_face_vftable;
inline const void *cTSUIStudentInfo::OwnVTable() { return &ts2_cTSUIStudentInfo_vftable; }
inline const void *cTSUIStudentInfo::OwnFaceVTable() { return &ts2_cTSUIStudentInfo_face_vftable; }

// The game's RVAs (src/hook/tables/cTSWinProcDialogManagerDialogsA.cpp): each runs the member qualified.
struct cTSUIStudentInfoAdapters {
    using Self = cTSUIStudentInfo;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
