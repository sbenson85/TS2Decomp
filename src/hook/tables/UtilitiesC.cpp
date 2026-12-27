#include "compgeom/SeparatingAxes.h" // Matrix3x3
#include "hook/hooks.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZRefCount.h"

namespace {

const HookSpec kHooks[] = {
    {"UtilObjectA_Construct", 0x1b9035, 13, 0x1562031f, reinterpret_cast<void *>(&cRZRefCountAdapters::Construct)},
    {"ServiceQueryHolder_QueryWithIdsA", 0x20dbd8, 32, 0xfadcc797, MemberAddress(&ServiceQueryHolder::QueryWithIdsA)},
    {"ServiceQueryHolder_QueryWithIdsB", 0x2365e3, 32, 0xfc184caa, MemberAddress(&ServiceQueryHolder::QueryWithIdsB)},
    {"ServiceQueryHolder_QueryWithIdsC", 0x20dbb3, 32, 0xd667a43d, MemberAddress(&ServiceQueryHolder::QueryWithIdsC)},
    {"GetCachedServiceObjectC", 0x2366b8, 32, 0xf7efa354, reinterpret_cast<void *>(&GetCachedServiceObjectC)},
    {"GetCachedServiceObjectD", 0x9c5bd6, 32, 0xc166b03a, reinterpret_cast<void *>(&GetCachedServiceObjectD)},
    {"KeyMapSlot5Walker_CallSlot5ForEachKey", 0x1c0458, 32, 0xd762e70f, MemberAddress(&MessageIdSet::AddNotifications)},
    {"AffineTransform3_TransformPoint", 0x19c820, 32, 0xebeec6be, MemberAddress(&AffineTransform3::TransformPoint)},
    {"AffineTransform3_SetRotationAndScale", 0x19d130, 32, 0x1a373d93, MemberAddress(&AffineTransform3::SetRotationAndScale)},
    {"Matrix3x3_MakeScale", 0x1a5810, 32, 0x47206000, reinterpret_cast<void *>(&nGZCompGeom::Matrix3x3::MakeScale)},
    {"AffineTransform3_SetScale", 0x19d1f0, 32, 0x678f6597, MemberAddress(&AffineTransform3::SetScale)},
};
REGISTER_HOOKS(kHooks);

} // namespace
