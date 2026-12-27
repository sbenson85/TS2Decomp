// cTSUICollegeSupport (src/ui/cTSUICollegeSupport.h). Built /O1 as the game's.
#include "ui/cTSUICollegeSupport.h"

#include "game/vtable.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/cEdithObjectModule.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"

#include <list>

#pragma comment(linker, "/alternatename:_ts2_cTSUICollegeSupport_vftable=??_7cTSUICollegeSupport@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICollegeSupport_face_vftable=??_7cTSUICollegeSupport@@6BcITSUICollegeSupport@@@")

namespace {

// The object attribute that says what a data object describes.
constexpr uint32_t kCategoryAttribute = 0x3b;
constexpr uint16_t kMajorCategory = 0x61;
constexpr uint16_t kCourseCategory = 0x20;

// A course's constants: one of them has a bit for each major the course is for, the lowest for major 1.
constexpr uint32_t kCourseConstants = 0x1056;
constexpr int32_t kMajorsConstant = 2;
constexpr uint32_t kMajorCount = 11;

using ObjectList = std::list<ifaces::cTSObject *, GZServiceAllocator<ifaces::cTSObject *>>;

} // namespace

void cTSUICollegeSupport::CheckLayout()
{
    static_assert(sizeof(cTSUICollegeSupport) == kSize, "layout");
    static_assert(offsetof(cTSUICollegeSupport, mMajorsById) == 0xc, "layout");
    static_assert(offsetof(cTSUICollegeSupport, mMajorsByGuid) == 0x14, "layout");
}

cTSUICollegeSupport::cTSUICollegeSupport() = default;

cTSUICollegeSupport::~cTSUICollegeSupport() noexcept = default;

cITSUICollegeSupport *__cdecl cTSUICollegeSupport::Create() { return new cTSUICollegeSupport; }

bool cTSUICollegeSupport::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUICollegeSupport::kIid) {
        *out = static_cast<cITSUICollegeSupport *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, out);
}

bool cTSUICollegeSupport::Shutdown()
{
    mMajorsById.clear();
    mMajorsByGuid.clear();
    return true;
}

cITSUICollegeMajorInfo *cTSUICollegeSupport::GetMajorById(uint32_t majorId)
{
    if (!EnsureMajorsLoaded()) return nullptr;
    const auto found = mMajorsById.find(majorId);
    return found != mMajorsById.end() ? found->second.Get() : nullptr;
}

cITSUICollegeMajorInfo *cTSUICollegeSupport::GetMajorByGuid(uint32_t guid)
{
    if (!EnsureMajorsLoaded()) return nullptr;
    const auto found = mMajorsByGuid.find(guid);
    return found != mMajorsByGuid.end() ? found->second.Get() : nullptr;
}

bool cTSUICollegeSupport::EnsureMajorsLoaded()
{
    if (mMajorsById.empty() || mMajorsByGuid.empty()) LoadMajors();
    return !mMajorsById.empty() && !mMajorsByGuid.empty();
}

void cTSUICollegeSupport::LoadMajors()
{
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return;
    auto *const objects = As<cIEdithObjectModule>(globals->GetObjectTable());
    if (!objects) return;

    ObjectList majors;
    ObjectList courses;
    for (ifaces::cTSObject *const object : *objects->GetObjectList()) {
        if (!object) continue;
        if (object->GetAttribute(kCategoryAttribute) == kMajorCategory)
            majors.push_back(object);
        else if (object->GetAttribute(kCategoryAttribute) == kCourseCategory)
            courses.push_back(object);
    }

    for (ifaces::cTSObject *const object : majors) {
        const cRZAutoRefCount<cITSUICollegeMajorInfo> major(new cTSUICollegeMajorInfo);
        if (!major->LoadFromObject(object)) continue;
        mMajorsById[static_cast<uint32_t>(major->GetMajorId())] = major;
        mMajorsByGuid[major->GetGuid()] = major;
    }
    for (ifaces::cTSObject *const course : courses) AddCourseToMajors(course);
}

void cTSUICollegeSupport::AddCourseToMajors(ifaces::cTSObject *course)
{
    cRZAutoRefCount<cITSBehaviorConstants> constants;
    auto *const behavior = As<cITSBehavior>(course->GetTreeOwner());
    if (!static_cast<uint8_t>(behavior->GetConstants(kCourseConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid())))
        return;
    const int32_t majors = constants->GetConstant(kMajorsConstant);
    for (uint32_t majorId = 1; majorId <= kMajorCount; ++majorId) {
        if (!(majors & (1 << (majorId - 1)))) continue;
        const auto found = mMajorsById.find(majorId);
        if (found != mMajorsById.end()) found->second->AddCourse(course);
    }
}
