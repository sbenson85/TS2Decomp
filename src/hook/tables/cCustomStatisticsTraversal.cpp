#include "hook/hooks.h"
#include "sg/cCustomStatisticsTraversal.h"

namespace {

using A = nTSSG::cCustomStatisticsTraversalAdapters;

const HookSpec kHooks[] = {
    {"nTSCommon_cCustomStatisticsTraversal_Create", 0xcc4b30, 32, 0xd8f4c872, reinterpret_cast<void *>(&nTSCommon::cCustomStatisticsTraversal::Create)},
    {"nTSSG_cCustomStatisticsTraversal_Create", 0x2b5990, 32, 0xbbdca832, reinterpret_cast<void *>(&nTSSG::cCustomStatisticsTraversal::Create)},
    {"nTSSG_cCustomStatisticsTraversal_Construct", 0x2b5880, 32, 0xa89c172d, reinterpret_cast<void *>(&A::Construct)},
    {"nTSSG_cCustomStatisticsTraversal_QueryInterface", 0x2b5aa0, 32, 0x9a62680d, reinterpret_cast<void *>(&A::QueryInterface)},
    {"nTSSG_cCustomStatisticsTraversal_Release", 0x2b5ae0, 24, 0xd216c07a, reinterpret_cast<void *>(&A::Release)},
    {"nTSSG_cCustomStatisticsTraversal_vf8", 0x2b5d60, 32, 0x3e3cbace, reinterpret_cast<void *>(&A::VisitShapeRef)},
    {"nTSSG_cCustomStatisticsTraversal_vf9", 0x2b5b20, 32, 0xa5184eac, reinterpret_cast<void *>(&A::VisitLightRef)},
    {"nTSSG_cCustomStatisticsTraversal_vf16", 0x2b5b50, 32, 0xc0a1947d, reinterpret_cast<void *>(&A::VisitObject)},
    {"nTSSG_cCustomStatisticsTraversal_vf17", 0x2b5c80, 32, 0xc0a1947d, reinterpret_cast<void *>(&A::VisitPerson)},
    {"nTSSG_cCustomStatisticsTraversal_vf18", 0x2b59c0, 32, 0x7476e831, reinterpret_cast<void *>(&A::Count)},
    {"nTSSG_cCustomStatisticsTraversal_vf33", 0x2b5970, 32, 0xa3326cc4, reinterpret_cast<void *>(&A::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
