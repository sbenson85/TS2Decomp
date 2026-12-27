#include "cas/AgeBits.h"
#include "hook/hooks.h"

namespace {

// The CAS age-bit helper (src/cas/AgeBits.*, lane 261126f).
const HookSpec kHooks[] = {
    {"AgeIndexBit", 0x267350, 32, 0x85e74a2a, reinterpret_cast<void *>(&AgeIndexBit)},
    {"AgeFlagsToCode", 0xb5b660, 32, 0xf6e95bf9, reinterpret_cast<void *>(&AgeFlagsToCode)},
    {"GenderFlagsToCode", 0x701be0, 9, 0xbda8dfeb, reinterpret_cast<void *>(&GenderFlagsToCode)},
    {"SpeciesFlagsToCode", 0xb5b700, 32, 0x7463aba3, reinterpret_cast<void *>(&SpeciesFlagsToCode)},
};
REGISTER_HOOKS(kHooks);

} // namespace
