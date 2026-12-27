// The HIT audio resources (lane 261223o): the constructors the game called. Everything else of the classes runs through our vtables.
#include "audio/cHitFileNameToResKeyConverter.h"
#include "audio/cHitPropertySetResource.h"
#include "audio/cHitPropertySetTrackResource.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cHitPropertySetResource_Construct", 0xb2ceab, 32, 0x9c96477b,
     reinterpret_cast<void *>(&cHitPropertySetResourceAdapters::Construct)},
    {"cHitPropertySetTrackResource_Construct", 0xb2ced5, 32, 0xf0b746eb,
     reinterpret_cast<void *>(&cHitPropertySetTrackResourceAdapters::Construct)},
    {"cHitFileNameToResKeyConverter_Construct", 0xb2a7f6, 13, 0x868419fc,
     reinterpret_cast<void *>(&cHitFileNameToResKeyConverterAdapters::Construct)},
};
REGISTER_HOOKS(kHooks);

} // namespace
