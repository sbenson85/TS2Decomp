#include "hook/hooks.h"
#include "rz/MiscHelpersA.h"

// cRZStd's constructor under a C name (src/rz/MiscHelpersA.cpp).
extern "C" const uint8_t AN_cRZStd_Constructor;
// cTSAudioAmbienceGlobalPrimitiveBase's constructor, destructor and QueryInterface (src/rz/MiscHelpersA*.cpp).
extern "C" const uint8_t AN_cTSAudioAmbienceGlobalPrimitiveBase_Constructor;
extern "C" const uint8_t AN_cTSAudioAmbienceGlobalPrimitiveBase_Destructor;
extern "C" const uint8_t AN_cTSAudioAmbienceGlobalPrimitiveBase_QueryInterface;

namespace {

const HookSpec kHooks[] = {
    {"cRZStd_Construct", 0x1bf920, 32, 0x5166de8a, const_cast<uint8_t *>(&AN_cRZStd_Constructor)},
    {"cTSAudioAmbienceGlobalPrimitiveBase_Destructor", 0x2439f4, 7, 0x72f7b68a, const_cast<uint8_t *>(&AN_cTSAudioAmbienceGlobalPrimitiveBase_Destructor)},
    {"cTSAudioAmbienceGlobalPrimitiveBase_QueryInterface", 0x243a1a, 32, 0xbceca0b9, const_cast<uint8_t *>(&AN_cTSAudioAmbienceGlobalPrimitiveBase_QueryInterface)},
    {"TreeEraser_EraseSubtree", 0x1fc790, 32, 0x59d5e22b, MemberAddress(&TreeEraser::EraseSubtree)},
    {"QueryServiceValue", 0x18de70, 32, 0xeafe3e66, reinterpret_cast<void *>(&QueryServiceValue)},
    {"ServiceCallWithHeld", 0xb41750, 32, 0xff039456, reinterpret_cast<void *>(&ServiceCallWithHeld)},
    {"cTSAudioAmbienceGlobalPrimitiveBase_Constructor", 0x2439de, 22, 0xf19e2b67, const_cast<uint8_t *>(&AN_cTSAudioAmbienceGlobalPrimitiveBase_Constructor)},
    {"FUN_a018def0", 0x18def0, 32, 0x1131bd35, reinterpret_cast<void *>(&LogD3DError)},
};
REGISTER_HOOKS(kHooks);

} // namespace
