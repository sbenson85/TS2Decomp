#pragma once
// cTSUICollegeSupport (0x1c bytes; RVAs 1.18.0.187): the UI service that knows the college majors. It reads them, with
// their courses, from the game's objects at the first question and keeps them by id and by GUID.
//
// Faces (RTTI order):
//   +0   cTSUIService (game vtable 0xdf341c, 7 slots; mRefCount at +4)
//   +8   cITSUICollegeSupport (game vtable 0xdf343c, 5 slots)
//
// Standalone shape: the factory 0x722549 is hooked, so every instance carries our compiler-emitted vtables. The
// constructor, the destructors and the slots are reached through it only, and trapped.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "ui/cITSUICollegeSupport.h"
#include "ui/cTSUICollegeMajorInfo.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cTSUICollegeSupport : public cTSUIService, public cITSUICollegeSupport {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kOriginalVTable = 0xdf341c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf343c;
    static constexpr uint32_t kClassId = 0x4ea0b483;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSUICollegeSupport();                    // 0x72221a
    ~cTSUICollegeSupport() noexcept override; // 0x7222df (deleting: slot 6, 0x722350)

    cTSUICollegeSupport(const cTSUICollegeSupport &) = delete;
    cTSUICollegeSupport &operator=(const cTSUICollegeSupport &) = delete;

    // 0x722549 (cdecl): the COM factory; a new object's +8 face.
    static cITSUICollegeSupport *__cdecl Create();

    // cIGZUnknown, of both faces
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x722a83 (+8 thunk 0x722ac0)
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Shutdown() override; // slot 4, 0x722ac8: forgets the majors

    // cITSUICollegeSupport
    cITSUICollegeMajorInfo *GetMajorById(uint32_t majorId) override; // slot 3, 0x72262f
    cITSUICollegeMajorInfo *GetMajorByGuid(uint32_t guid) override;  // slot 4, 0x722603

private:
    using MajorMap = std::map<uint32_t, cRZAutoRefCount<cITSUICollegeMajorInfo>>;

    // 0x72279b: reads the majors when there are none yet; whether there are any.
    bool EnsureMajorsLoaded();
    void LoadMajors(); // inline in 0x72279b
    // Gives the course to every major its constants name. Inline in 0x72279b.
    void AddCourseToMajors(ifaces::cTSObject *course);

    MajorMap mMajorsById;   // +0x0c
    MajorMap mMajorsByGuid; // +0x14

    static void CheckLayout();
};

extern "C" const OwnedVTable ts2_cTSUICollegeSupport_vftable;
extern "C" const OwnedVTable ts2_cTSUICollegeSupport_face_vftable;
inline const void *cTSUICollegeSupport::OwnVTable() { return &ts2_cTSUICollegeSupport_vftable; }
inline const void *cTSUICollegeSupport::OwnFaceVTable() { return &ts2_cTSUICollegeSupport_face_vftable; }
