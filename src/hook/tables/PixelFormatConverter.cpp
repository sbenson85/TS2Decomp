#include "gz/PixelFormatConverter.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"gzpixel_BuildConverter", 0x9cea90, 32, 0xb341b4bb, MemberAddress(&gzpixel::PixelFormatConverter::Build)},
    {"gzpixel_CountTrailingZeros", 0x9cf2f0, 25, 0x0fd00966, reinterpret_cast<void *>(&gzpixel::CountTrailingZeros)},
    {"gzpixel_AssignFormat", 0x9cd6a0, 32, 0x5764d3b3, MemberAddress(&gzpixel::PixelFormatDesc::Assign)},
    {"gzpixel_ConvertRows", 0x9cd890, 32, 0xb5a47d90, MemberAddress(&gzpixel::PixelFormatConverter::Convert)},
};
REGISTER_HOOKS(kHooks);

} // namespace
