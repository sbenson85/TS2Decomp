#include "hook/hooks.h"
#include "ts/cTSAutonomyConstantsClient.h"
#include "ts/cTSNeighborhoodConstants.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSNeighborhoodConstants_vf3", 0x47a630, 32, 0x7aaf8c3f, reinterpret_cast<void *>(&cTSNeighborhoodConstantsAdapters::Load)},
    {"cTSNeighborhoodConstants_vf4", 0x417060, 32, 0x57bbaa0b, reinterpret_cast<void *>(&cTSNeighborhoodConstantsAdapters::DeletingDestructor)},
    {"cTSNeighborhoodConstants_vf5", 0x474100, 32, 0x9f233d9e, reinterpret_cast<void *>(&cTSNeighborhoodConstantsAdapters::GetFloat)},
    {"cTSNeighborhoodConstants_vf6", 0x4740a0, 32, 0x294488b2, reinterpret_cast<void *>(&cTSNeighborhoodConstantsAdapters::GetValue)},
    {"cTSConstantsClient_vf0", 0x4df3d0, 19, 0xc7a2cb02, reinterpret_cast<void *>(&cTSConstantsClientAdapters::GetSegment)},
    {"cTSAutonomyConstantsClient_vf3", 0x5230f0, 32, 0xaf30bdbf, reinterpret_cast<void *>(&cTSAutonomyConstantsClientAdapters::Load)},
    {"cTSAutonomyConstantsClient_vf4", 0x417030, 32, 0xbb6c0a4b, reinterpret_cast<void *>(&cTSAutonomyConstantsClientAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
