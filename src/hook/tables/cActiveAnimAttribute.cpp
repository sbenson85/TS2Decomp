#include "hook/hooks.h"
#include "sg/cActiveAnimAttribute.h"

namespace {

using nGZSceneDBAnim::cActiveAnimAttribute;
using nGZSceneDBAnim::cActiveAnimAttributeAdapters;

// cActiveAnimAttribute (lane 261121e, row AN-6b; a real class since lane 261122i). The constructor is the compiler's (named
// by /alternatename in src/sg/cActiveAnimAttribute.cpp); the face bodies run after the image's vtordisp thunks. 0x9f6f40 is
// the face's slot 0 body both classes' vtables share (only those two reference it; the same layout, so one adapter).
const HookSpec kHooks[] = {
    {"cActiveAnimAttribute_Construct", 0x9febe0, 32, 0x541b7218,
     const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cActiveAnimAttribute_Constructor)},
    {"cActiveAnimAttribute_Destruct", 0x9fef20, 32, 0xecb4a362, reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::Destruct)},
    {"cActiveAnimAttribute_DeletingDestructor", 0x9ff090, 32, 0xd6e6763e,
     reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::DeletingDestructor)},
    {"cActiveAnimAttribute_Factory", 0x9ff0b0, 32, 0xe9ee0aa1, reinterpret_cast<void *>(&cActiveAnimAttribute::Create)},
    {"cActiveAnimAttribute_FindOutlet", 0x9ff870, 32, 0x642d21a1,
     reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::FindOutlet)},
    {"cActiveAnimAttribute_MakeChannel", 0x9ff590, 32, 0xd06d55d0,
     reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::MakeChannel)},
    {"cActiveAnimAttributeFace_Update", 0x9ff130, 32, 0x379600a3, reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::Update)},
    {"cActiveAnimAttributeUnknown_QueryInterface", 0x9ff540, 32, 0x3b5c53df,
     reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::QueryInterface)},
    {"cActiveAnimDataFace_UpdateRequest", 0x9f6f40, 21, 0x2d306c83,
     reinterpret_cast<void *>(&cActiveAnimAttributeAdapters::Advance)},
};
REGISTER_HOOKS(kHooks);

} // namespace
