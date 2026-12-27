#include "hook/hooks.h"
#include "rz/RefPack.h"
#include "rz/cRZFastCompression3.h"

namespace {

using A = cRZFastCompression3Adapters;

const HookSpec kHooks[] = {
    {"RefPack_Decompress", 0x9cc369, 32, 0xe0fce543, reinterpret_cast<void *>(&RefPack::Decompress)},
    // Not a function start in Ghidra's analysis (merged into a neighbour), but called directly.
    {"RefPack_GetDecompressedSize", 0x9cca38, 32, 0xa2690065, reinterpret_cast<void *>(&RefPack::GetDecompressedSize)},
    {"RefPack_RecognizeHeader", 0x9cc5c6, 32, 0x0bdc4bfa, reinterpret_cast<void *>(&RefPack::RecognizeHeader)},
    {"RefPack_WriteBigEndian", 0x9cc597, 32, 0xf601d02a, reinterpret_cast<void *>(&RefPack::WriteBigEndian)},
    {"cRZFastCompression3_QueryInterface", 0x9cc2d1, 32, 0x0cb40f0b, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cRZFastCompression3_Release", 0x9cc309, 23, 0x38a4d8e3, reinterpret_cast<void *>(&A::Release)},
    {"cRZFastCompression3_DecompressData", 0x9cc174, 10, 0x71025bd8, reinterpret_cast<void *>(&A::DecompressData)},
    {"cRZFastCompression3_GetMaxLength", 0x9cc2bd, 20, 0x0e402942, reinterpret_cast<void *>(&A::GetMaxLengthRequiredForCompressedData)},
    {"cRZFastCompression3_GetLengthOfCompressedData", 0x9cc229, 10, 0xc06ae85a, reinterpret_cast<void *>(&A::GetLengthOfCompressedData)},
    {"cRZFastCompression3_GetLengthOfDecompressedData", 0x9cc26f, 10, 0x7e37e166, reinterpret_cast<void *>(&A::GetLengthOfDecompressedData)},
    {"cRZFastCompression3_GetCompressionVersionString", 0x9cc1ed, 32, 0x5ce76696, reinterpret_cast<void *>(&A::GetCompressionVersionString)},
    {"cRZFastCompression3_Destruct", 0x9cc0d3, 7, 0xb114ed39, reinterpret_cast<void *>(&A::Destructor)},
    {"cRZFastCompression3_DeletingDestructor", 0x9cc0da, 31, 0x78125c77, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"RefPack_Encode", 0x9cc611, 32, 0x5f74f54e, reinterpret_cast<void *>(&RefPack::Encode)},
    {"RefPack_Compress", 0x9cc54d, 32, 0xc66e81e2, reinterpret_cast<void *>(&RefPack::Compress)},
    {"cRZFastCompression3_CompressData", 0x9cc0f9, 10, 0x7215593e, reinterpret_cast<void *>(&A::CompressData)},
    {"FUN_a09cc320", 0x9cc320, 32, 0x79c81161, MemberAddress(&cRZFastCompression3::HasValidHeader)},
    {"cRZFastCompression3_Construct", 0x9cc0c2, 17, 0xa22aaa92, MemberAddress(&cRZFastCompression3::Construct)},
    {"cRZFastCompression3_Create", 0x9b31c0, 24, 0xb9bc6775, reinterpret_cast<void *>(&cRZFastCompression3::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
