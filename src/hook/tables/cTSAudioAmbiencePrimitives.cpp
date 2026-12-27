// The ambience's primitives (src/audio/cTSAudioAmbienceGlobalPrimitives.h, cTSAudioAmbiencePartitionPrimitives.h): their class
// factories. Every live primitive carries our vtables, so its other members' originals are trapped, not hooked.
#include "audio/cTSAudioAmbienceGlobalPrimitives.h"
#include "audio/cTSAudioAmbiencePartitionPrimitives.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSAudioAmbiencePartitionPrimitiveIsFlora_Create", 0x2349ac, 32, 0x5428a634, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsFlora::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsEmpty_Create", 0x234966, 32, 0x13640262, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsEmpty::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsWater_Create", 0x234b0a, 32, 0x3c3c0237, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsWater::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsOutside_Create", 0x234a7e, 32, 0xa47146d4, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsOutside::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsInside_Create", 0x234a38, 32, 0xa5072eba, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsInside::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsImposter_Create", 0x2349f2, 32, 0xf1363505, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsImposter::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsTombstone_Create", 0x234ac4, 32, 0xabf4e3b2, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsTombstone::Create)},
    {"cTSAudioAmbiencePartitionPrimitiveIsBeach_Create", 0x234920, 32, 0x40d7a20b, reinterpret_cast<void *>(&cTSAudioAmbiencePartitionPrimitiveIsBeach::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveTimeOfDay_Create", 0x235a01, 32, 0x68212119, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveTimeOfDay::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveLightOfDay_Create", 0x2358b7, 32, 0x24fb580d, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveLightOfDay::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveInNeighborhood_Create", 0x23526d, 32, 0xf2ed753a, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveInNeighborhood::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveInLot_Create", 0x235227, 32, 0x66837505, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveInLot::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveInCAS_Create", 0x2351e1, 32, 0xeca5d179, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveInCAS::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsLiveMode_Create", 0x235385, 32, 0x5ea05958, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsLiveMode::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveZoom_Create", 0x235a47, 32, 0x26dde246, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveZoom::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveOutside_Create", 0x235943, 32, 0x62928adc, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveOutside::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused_Create", 0x2356cd, 32, 0xad1be7b7, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSimSpeedPaused::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1_Create", 0x2355fb, 32, 0xc7acb6be, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSimSpeed1::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2_Create", 0x235641, 32, 0xbf9d6af1, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSimSpeed2::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3_Create", 0x235687, 32, 0xe4d15234, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSimSpeed3::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsRainingLight_Create", 0x23556f, 32, 0x3bd87bf7, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsRainingLight::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy_Create", 0x235529, 32, 0x4513a8fb, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsRainingHeavy::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential_Create", 0x2355b5, 32, 0xf5257154, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsRainingTorrential::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsHailingLight_Create", 0x23533f, 32, 0xf33cf2e0, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsHailingLight::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy_Create", 0x2352f9, 32, 0xcbd6b392, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsHailingHeavy::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSnowingLight_Create", 0x235759, 32, 0x0fa506dd, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSnowingLight::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy_Create", 0x235713, 32, 0x2291e258, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSnowingHeavy::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveNoPrecipitation_Create", 0x2358fd, 32, 0xb0955832, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveNoPrecipitation::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsWinter_Create", 0x235871, 32, 0xa2679be7, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsWinter::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSpring_Create", 0x23579f, 32, 0x716ed5d1, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSpring::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsSummer_Create", 0x2357e5, 32, 0xcc76887c, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsSummer::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsFall_Create", 0x2352b3, 32, 0xa0c3c569, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsFall::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsNotWinter_Create", 0x2354e3, 32, 0x23289bec, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsNotWinter::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsNotSpring_Create", 0x235411, 32, 0x7828091c, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsNotSpring::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsNotSummer_Create", 0x235457, 32, 0x6d303675, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsNotSummer::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsNotFall_Create", 0x2353cb, 32, 0xae3ebde2, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsNotFall::Create)},
    {"cTSAudioAmbienceGlobalPrimitivePondFrozen_Create", 0x235975, 32, 0xefdff316, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitivePondFrozen::Create)},
    {"cTSAudioAmbienceGlobalPrimitivePondNotFrozen_Create", 0x2359bb, 32, 0x9094a71d, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitivePondNotFrozen::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD_Create", 0x23582b, 32, 0x74712f19, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsTropicalNHD::Create)},
    {"cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD_Create", 0x23549d, 32, 0xf95e364a, reinterpret_cast<void *>(&cTSAudioAmbienceGlobalPrimitiveIsNotTropicalNHD::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
