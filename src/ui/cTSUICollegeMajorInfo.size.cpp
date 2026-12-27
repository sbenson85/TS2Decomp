// cTSUICollegeMajorInfo (src/ui/cTSUICollegeMajorInfo.h). Built /O1 as the game's.
#include "ui/cTSUICollegeMajorInfo.h"

#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cTSObject.h"
#include "ts/cTSObjectFileRef.h"

#include <new>

#pragma comment(linker, "/alternatename:_ts2_cTSUICollegeMajorInfo_vftable=??_7cTSUICollegeMajorInfo@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICollegeMajorInfo_face_vftable=??_7cTSUICollegeMajorInfo@@6BcITSUICollegeMajorInfo@@@")

cTSUICollegeMajorInfo::cTSUICollegeMajorInfo() = default;

cTSUICollegeMajorInfo::~cTSUICollegeMajorInfo() = default;

bool cTSUICollegeMajorInfo::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cITSUICollegeMajorInfo::kIid) {
        *out = static_cast<cITSUICollegeMajorInfo *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

bool cTSUICollegeMajorInfo::LoadFromObject(ifaces::cTSObject *obj)
{
    if (!obj || !obj->GetObjectInfo()) return false;

    mMajorId = static_cast<int32_t>(obj->GetOwner2Word(0));
    mGuid = obj->GetObjectInfo()->GetDataId();
    obj->GetObjectInfo()->GetNameInto(&mName);
    obj->GetObjectInfo()->GetDescriptionInto(&mDescription);

    const uint16_t skillMask = static_cast<uint16_t>(obj->GetOwner2Word(3));
    constexpr uint32_t kSkillBitOrder[] = {0x40, 0x01, 0x04, 0x02, 0x20, 0x08, 0x10};
    for (uint32_t bit : kSkillBitOrder) {
        if ((skillMask & bit) != 0) {
            mSkills.push_back(bit);
        }
    }
    return true;
}

void cTSUICollegeMajorInfo::AddCourse(ifaces::cTSObject *obj)
{
    if (!obj || !obj->GetObjectInfo()) return;

    CourseEntry entry;
    obj->GetObjectInfo()->GetNameInto(&entry.name);
    if (auto *fileRef = static_cast<cITSObjectFileRef *>(obj->GetObjectInfo()->GetFileRef())) {
        entry.iconKey.type = kCourseIconType;
        entry.iconKey.group = fileRef->GetGroup();
        entry.iconKey.instance = 1;
        entry.iconKey.resource = 0;
    }
    mCourses.push_back(entry);
}

bool cTSUICollegeMajorInfo::GetCourse(uint32_t index, cIGZString *outName, cGZPersistResourceKey *outIconKey)
{
    if (index >= mCourses.size()) return false;
    const CourseEntry &entry = mCourses[index];
    outName->operator=(entry.name);
    *outIconKey = entry.iconKey;
    return true;
}

bool cTSUICollegeMajorInfo::GetSkill(uint32_t index, uint32_t *outSkill)
{
    if (index >= mSkills.size()) return false;
    *outSkill = mSkills[index];
    return true;
}

cTSUICollegeMajorInfo *__fastcall cTSUICollegeMajorInfoAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSUICollegeMajorInfo();
}

void __fastcall cTSUICollegeMajorInfoAdapters::Destruct(Self *self, void *)
{
    self->cTSUICollegeMajorInfo::~cTSUICollegeMajorInfo();
}

cTSUICollegeMajorInfo *__fastcall cTSUICollegeMajorInfoAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cTSUICollegeMajorInfo::~cTSUICollegeMajorInfo();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSUICollegeMajorInfoAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    [[msvc::forceinline_calls]] return self->cTSUICollegeMajorInfo::QueryInterface(riid, out);
}

bool __fastcall cTSUICollegeMajorInfoAdapters::LoadFromObject(Face *face, void *, ifaces::cTSObject *obj)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUICollegeMajorInfo::LoadFromObject(obj);
}

void __fastcall cTSUICollegeMajorInfoAdapters::AddCourse(Face *face, void *, ifaces::cTSObject *obj)
{
    [[msvc::forceinline_calls]] static_cast<Self *>(face)->cTSUICollegeMajorInfo::AddCourse(obj);
}

uint32_t __fastcall cTSUICollegeMajorInfoAdapters::GetCourseCount(Face *face, void *)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUICollegeMajorInfo::GetCourseCount();
}

bool __fastcall cTSUICollegeMajorInfoAdapters::GetCourse(Face *face, void *, uint32_t index, cIGZString *outName,
                                                          cGZPersistResourceKey *outIconKey)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUICollegeMajorInfo::GetCourse(
        index, outName, outIconKey);
}

bool __fastcall cTSUICollegeMajorInfoAdapters::GetSkill(Face *face, void *, uint32_t index, uint32_t *outSkill)
{
    [[msvc::forceinline_calls]] return static_cast<Self *>(face)->cTSUICollegeMajorInfo::GetSkill(index, outSkill);
}
