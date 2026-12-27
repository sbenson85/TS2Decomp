#pragma once
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
} // namespace ifaces

// cITSUICollegeMajorInfo (iid 0x2ea0bd5e, vtable 0xdf3470 at +8, 13 slots): read-only view and loader for a college
// major's metadata, course list, and associated skill bits.
class cITSUICollegeMajorInfo : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ea0bd5e;

    // slot 3, 0x72265b (ret 4): populates id, guid, name, description, and skill bit vector from a major object.
    virtual bool LoadFromObject(ifaces::cTSObject *obj) = 0;
    // slot 4, 0x72236f (ret 4): appends a course (name and icon resource key) read from a course object.
    virtual void AddCourse(ifaces::cTSObject *obj) = 0;
    virtual int32_t GetMajorId() = 0;                                                         // slot 5 (0x147a30)
    virtual uint32_t GetGuid() = 0;                                                           // slot 6 (0x46390)
    virtual const cIGZString *GetName() = 0;                                                  // slot 7 (0x57ea10)
    virtual const cIGZString *GetDescription() = 0;                                           // slot 8 (0x4e42d0)
    virtual uint32_t GetCourseCount() = 0;                                                    // slot 9 (0x7225d1)
    virtual bool GetCourse(uint32_t index, cIGZString *outName, cGZPersistResourceKey *outIconKey) = 0; // slot 10 (0x72258c)
    virtual uint32_t GetSkillCount() = 0;                                                     // slot 11 (0x6bd993)
    virtual bool GetSkill(uint32_t index, uint32_t *outSkill) = 0;                            // slot 12 (0x7225de)
};

// cTSUICollegeMajorInfo (0x6c bytes; RVAs 1.18.0.187): cRZUnknown (+0, vtable 0xdf3454, 6 slots) and
// cITSUICollegeMajorInfo (+8, vtable 0xdf3470, 13 slots). Holds a college major's data populated from game objects.
class cTSUICollegeMajorInfo : public cRZUnknown, public cITSUICollegeMajorInfo {
public:
    static constexpr uint32_t kSize = 0x6c;
    static constexpr uint32_t kOriginalVTable = 0xdf3454;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf3470;
    static constexpr uint32_t kCourseIconType = 0x856ddbac;

    struct CourseEntry {
        cRZString name;
        cGZPersistResourceKey iconKey{};
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSUICollegeMajorInfo();           // 0x7221d0
    ~cTSUICollegeMajorInfo() override; // 0x72229a (deleting: slot 3, 0x722331)

    cTSUICollegeMajorInfo(const cTSUICollegeMajorInfo &) = delete;
    cTSUICollegeMajorInfo &operator=(const cTSUICollegeMajorInfo &) = delete;

    // cRZUnknown overrides.
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x722a3e (face thunk 0x722a7b)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUICollegeMajorInfo overrides.
    bool LoadFromObject(ifaces::cTSObject *obj) override;                                              // 3, 0x72265b
    void AddCourse(ifaces::cTSObject *obj) override;                                                   // 4, 0x72236f
    int32_t GetMajorId() override { return mMajorId; }                                                 // 5, 0x147a30
    uint32_t GetGuid() override { return mGuid; }                                                      // 6, 0x46390
    const cIGZString *GetName() override { return &mName; }                                            // 7, 0x57ea10
    const cIGZString *GetDescription() override { return &mDescription; }                              // 8, 0x4e42d0
    uint32_t GetCourseCount() override { return static_cast<uint32_t>(mCourses.size()); }              // 9, 0x7225d1
    bool GetCourse(uint32_t index, cIGZString *outName, cGZPersistResourceKey *outIconKey) override;   // 10, 0x72258c
    uint32_t GetSkillCount() override { return static_cast<uint32_t>(mSkills.size()); }                // 11, 0x6bd993
    bool GetSkill(uint32_t index, uint32_t *outSkill) override;                                        // 12, 0x7225de

    // DEVIATION(init): 0x7221d0 leaves mMajorId and mGuid uninitialized; zero-init for safety.
    int32_t mMajorId = 0;               // +0x0c (face +0x04)
    uint32_t mGuid = 0;                 // +0x10 (face +0x08)
    cRZString mName;                    // +0x14 (face +0x0c)
    cRZString mDescription;             // +0x34 (face +0x2c)
    std::vector<CourseEntry> mCourses;  // +0x54 (face +0x4c), CRT allocator (0x141405)
    std::vector<uint32_t> mSkills;      // +0x60 (face +0x58), CRT allocator (0x141405)
};

static_assert(sizeof(cTSUICollegeMajorInfo::CourseEntry) == 0x30, "CourseEntry layout");
static_assert(sizeof(cTSUICollegeMajorInfo) == cTSUICollegeMajorInfo::kSize, "cTSUICollegeMajorInfo layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mMajorId) == 0x0c, "layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mGuid) == 0x10, "layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mName) == 0x14, "layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mDescription) == 0x34, "layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mCourses) == 0x54, "layout");
static_assert(offsetof(cTSUICollegeMajorInfo, mSkills) == 0x60, "layout");

extern "C" const OwnedVTable ts2_cTSUICollegeMajorInfo_vftable;
extern "C" const OwnedVTable ts2_cTSUICollegeMajorInfo_face_vftable;
inline const void *cTSUICollegeMajorInfo::OwnVTable() { return &ts2_cTSUICollegeMajorInfo_vftable; }
inline const void *cTSUICollegeMajorInfo::OwnFaceVTable() { return &ts2_cTSUICollegeMajorInfo_face_vftable; }

struct cTSUICollegeMajorInfoAdapters {
    using Self = cTSUICollegeMajorInfo;
    using Face = cITSUICollegeMajorInfo;

    static Self *__fastcall Construct(void *memory, void *);                                                // 0x7221d0
    static void __fastcall Destruct(Self *self, void *);                                                    // 0x72229a
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);                           // 0x722331
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);                   // 0x722a3e
    static bool __fastcall LoadFromObject(Face *face, void *, ifaces::cTSObject *obj);                      // 0x72265b
    static void __fastcall AddCourse(Face *face, void *, ifaces::cTSObject *obj);                           // 0x72236f
    static uint32_t __fastcall GetCourseCount(Face *face, void *);                                          // 0x7225d1
    static bool __fastcall GetCourse(Face *face, void *, uint32_t index, cIGZString *outName,
                                     cGZPersistResourceKey *outIconKey);                                    // 0x72258c
    static bool __fastcall GetSkill(Face *face, void *, uint32_t index, uint32_t *outSkill);                // 0x7225de
};
