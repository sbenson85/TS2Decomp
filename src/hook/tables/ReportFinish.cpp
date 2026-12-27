#include "app/ReportFinish.h"
#include "hook/hooks.h"

namespace {

using namespace appbase;

const HookSpec kHooks[] = {
    {"ReportFinish_WriteCallStack", 0x1bc29e, 32, 0x144e3638, MemberAddress(&ExceptionReporterObject::WriteCallStack)},
    {"cRZVersion_ConstructFromPath", 0x1c98ab, 32, 0xca0e0941, reinterpret_cast<void *>(&cRZVersionAdapters::ConstructFromPath)},
    {"cRZVersion_Construct", 0x1c98d6, 32, 0x0f18513c, reinterpret_cast<void *>(&cRZVersionAdapters::Construct)},
    {"cRZVersion_Destruct", 0x1c9901, 32, 0x417c923c, reinterpret_cast<void *>(&cRZVersionAdapters::Destruct)},
    {"cRZVersion_DeletingDestructor", 0x1c992d, 31, 0xa72b5c37, reinterpret_cast<void *>(&cRZVersionAdapters::DeletingDestructor)},
    {"cRZVersion_Load", 0x1c9da3, 32, 0xf721e063, MemberAddress(&cRZVersion::Load)},
    {"cRZVersion_GetPath", 0x1c9b58, 21, 0xddf38013, MemberAddress(&cRZVersion::GetPath)},
    {"cRZVersion_GetHostName", 0x1c99d2, 32, 0x2a4f053f, MemberAddress(&cRZVersion::GetHostName)},
    {"cRZVersion_GetDescription", 0x1c9ad1, 32, 0x7402fb91, MemberAddress(&cRZVersion::GetDescription)},
    {"cRZVersion_GetFileVersion", 0x1c9b6d, 32, 0xa7afffe5, MemberAddress(&cRZVersion::GetFileVersion)},
    {"cRZVersion_GetDebugVersion", 0x1c9a4a, 32, 0x72ace485, MemberAddress(&cRZVersion::GetDebugVersion)},
    {"cRZVersion_GetSystemVersion", 0x1c9c6b, 32, 0x707eb237, MemberAddress(&cRZVersion::GetSystemVersion)},
    {"cRZVersion_GetMemory", 0x1c9c01, 32, 0xbf0f7f26, MemberAddress(&cRZVersion::GetMemory)},
    {"ReportFinish_VerifyWindowsVersion", 0x1c9d0b, 32, 0xa86a68cb, reinterpret_cast<void *>(&VerifyWindowsVersion)},
    {"ReportFinish_SetSystemMemoryOverride", 0x1c9e49, 19, 0x374a031a, reinterpret_cast<void *>(&SetSystemMemoryOverride)},
    {"ReportFinish_WriteSystemInfo", 0x1bb94c, 32, 0x0c69f17a, reinterpret_cast<void *>(&WriteSystemInfo)},
    {"cRZVersion_GetProcessorVendor", 0x1c9951, 32, 0x93887769, MemberAddress(&cRZVersion::GetProcessorVendor)},
    {"cRZVersion_GetProcessorSpeed", 0x1c99ad, 32, 0x695be048, MemberAddress(&cRZVersion::GetProcessorSpeed)},
    {"cRZVersion_GetProcessorSignature", 0x1c9bf4, 13, 0xb2aeb348, MemberAddress(&cRZVersion::GetProcessorSignature)},
    {"cRZVersion_GetLoginName", 0x1c9c93, 32, 0x2a4f053f, MemberAddress(&cRZVersion::GetLoginName)},
    {"Processor_HasCpuid", 0x1ca1e0, 32, 0xca0844e5, reinterpret_cast<void *>(&processor::HasCpuid)},
    {"Processor_DivisionKeepsZeroFlag", 0x1c9fa0, 32, 0x690345d3, reinterpret_cast<void *>(&processor::DivisionKeepsZeroFlag)},
    {"Processor_FamilyFromAlignmentFlag", 0x1c9e60, 32, 0x45b842c4, reinterpret_cast<void *>(&processor::FamilyFromAlignmentFlag)},
    {"Processor_FamilyFromCpuid", 0x1c9eb0, 32, 0x45dca43c, reinterpret_cast<void *>(&processor::FamilyFromCpuid)},
    {"Processor_Family", 0x1ca0c0, 32, 0x33bff2a2, reinterpret_cast<void *>(&processor::ProcessorFamily)},
    {"Processor_Features", 0x1c9fe0, 32, 0xd31e0912, reinterpret_cast<void *>(&processor::ProcessorFeatures)},
    {"Processor_Signature", 0x1ca130, 32, 0x3d16b8fd, reinterpret_cast<void *>(&processor::ProcessorSignature)},
    {"Processor_Vendor", 0x1ca210, 32, 0x5f02396d, reinterpret_cast<void *>(&processor::ProcessorVendor)},
    {"Processor_MeasureWithTimeStampCounter", 0x1cb3b0, 32, 0xa59c4e1b, reinterpret_cast<void *>(&processor::MeasureWithTimeStampCounter)},
    {"Processor_MeasureWithBitScans", 0x1cb270, 32, 0x78f89ebd, reinterpret_cast<void *>(&processor::MeasureWithBitScans)},
    {"Processor_MeasureClockSpeed", 0x1cb640, 32, 0x02fab7fb, reinterpret_cast<void *>(&processor::MeasureClockSpeed)},
};
REGISTER_HOOKS(kHooks);

} // namespace
