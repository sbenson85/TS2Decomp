// nTSSG::cAnimatable's factory and deleting destructor (lane 261127f; the class's constructor and destructor are ours
// since lane 261127v, sg/cAnimatable.cpp).
#include "sg/cAnimatable.h"

namespace nTSSG {
namespace animatable_faces {

// 0x2705e0 (__cdecl; the COM director's factory for class 0x7d4f2bb8, rz/COMDirectorData.cpp): a new cAnimatable,
// handed out as its cIObject face (word 2 of its virtual bases).
cIObject *__cdecl cAnimatableAdapters::Create() { return cAnimatable::Create(); }

// 0x26be40 (primary 0)
void *__fastcall cAnimatableAdapters::DeletingDestructor(void *object, void *, uint32_t flags)
{
    static_cast<cAnimatable *>(object)->cAnimatable::~cAnimatable();
    if (flags & 1) ::operator delete(object, cAnimatable::kSize);
    return object;
}

} // namespace animatable_faces
} // namespace nTSSG
