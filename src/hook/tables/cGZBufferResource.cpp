#include "hook/hooks.h"
#include "gz/cGZBufferResource.h"
#include "gz/cGZBufferResourceFactory.h"
#include "gz/cGZDBRecordBitmapRes.h"

namespace {

using ResAdapters = cGZBufferResourceAdapters;
using FactoryAdapters = cGZBufferResourceFactoryAdapters;
using BitmapResAdapters = cGZDBRecordBitmapResAdapters;

const HookSpec kHooks[] = {
    // cGZBufferResource
    {"cGZBufferResource_QueryInterface", 0x9c38b0, 32, 0x8b358770, reinterpret_cast<void *>(&ResAdapters::QueryInterface)},
    {"cGZBufferResource_vf12", 0x9c1df0, 32, 0xe1d43391, reinterpret_cast<void *>(&ResAdapters::DeletingDestructor)},
    {"cGZBufferResource_vf28_4", 0x9c1f50, 30, 0xbfc131e9, reinterpret_cast<void *>(&ResAdapters::GetBuffer)},
    {"cGZBufferResource_vf28_6", 0x9c3030, 32, 0xdbec8501, reinterpret_cast<void *>(&ResAdapters::Read)},
    {"cGZBufferResource_vf28_7", 0x9c3af0, 32, 0x82497041, reinterpret_cast<void *>(&ResAdapters::Write)},
    {"cGZBufferResource_ReadBmp", 0x9c3dd0, 32, 0xfd1b0ff0, reinterpret_cast<void *>(&ResAdapters::ReadBmp)},
    {"cGZBufferResource_ReadCompressed", 0x9c3fa0, 32, 0x0e75ccfa, reinterpret_cast<void *>(&ResAdapters::ReadCompressed)},
    {"cGZBufferResource_WriteBmp", 0x9c4140, 32, 0x374ccd31, reinterpret_cast<void *>(&ResAdapters::WriteBmp)},
    {"cGZBufferResource_WriteCompressed", 0x9c4310, 32, 0xb173b078, reinterpret_cast<void *>(&ResAdapters::WriteCompressed)},
    {"cGZBufferResource_DecodeBmpPixels", 0x9c44d0, 32, 0x61c8f8ad, reinterpret_cast<void *>(&ResAdapters::DecodeBmpPixels)},
    {"CompressBuffer", 0x9b6670, 32, 0xf82461b4, reinterpret_cast<void *>(&CompressBuffer)},
    {"DecompressBuffer", 0x9b6860, 32, 0x9c8a23e9, reinterpret_cast<void *>(&DecompressBuffer)},
    {"ConvertBufferColorFormat", 0x9cdec0, 32, 0x3a60f040, reinterpret_cast<void *>(&ConvertBufferColorFormat)},

    // cGZBufferResourceFactory
    {"cGZBufferResourceFactory_Construct", 0x9c1c70, 32, 0x51334f9d, reinterpret_cast<void *>(&FactoryAdapters::Construct)},
    {"cGZBufferResourceFactory_QueryInterface", 0x9c3920, 32, 0xbd130d6b, reinterpret_cast<void *>(&FactoryAdapters::QueryInterface)},
    {"cGZBufferResourceFactory_vf7", 0x9c1e40, 32, 0x595a55a7, reinterpret_cast<void *>(&FactoryAdapters::DeletingDestructor)},
    {"cGZBufferResourceFactory_vf9", 0x9c1e90, 32, 0x6c1c094b, reinterpret_cast<void *>(&FactoryAdapters::CreateResource)},
    {"cGZBufferResourceFactory_vf10", 0x9c3c90, 32, 0x9d332764, reinterpret_cast<void *>(&FactoryAdapters::ReadRecord)},
    {"cGZBufferResourceFactory_vf11", 0x9c3cf0, 32, 0x15395e6a, reinterpret_cast<void *>(&FactoryAdapters::WriteRecord)},
    {"cGZBufferResourceFactory_vf16_3", 0x9c2100, 32, 0xb8b8b6d0, reinterpret_cast<void *>(&FactoryAdapters::ReadBufferFromFile)},
    {"cGZBufferResourceFactory_vf16_4", 0x9c3960, 32, 0x81df3ab1, reinterpret_cast<void *>(&FactoryAdapters::WriteBufferToFile)},
    {"cGZBufferResourceFactory_vf16_5", 0x9c2b20, 32, 0x23bf7e97, reinterpret_cast<void *>(&FactoryAdapters::ReadBufferFromBitmapResource)},
    {"cGZBufferResourceFactory_vf16_6", 0x9c2610, 32, 0xc3ec1c84, reinterpret_cast<void *>(&FactoryAdapters::ReadBufferFromModuleBitmapResource)},
    {"cGZBufferResourceFactory_vf16_7", 0x9c33e0, 32, 0xff9efb05, reinterpret_cast<void *>(&FactoryAdapters::ReadBufferFromRecord)},
    {"cGZBufferResourceFactory_vf16_8", 0x9c3b60, 32, 0x0684537e, reinterpret_cast<void *>(&FactoryAdapters::WriteBufferToRecord)},
    {"cGZBufferResourceFactory_vf16_9", 0x9c3d90, 18, 0x2dcbb0dd, reinterpret_cast<void *>(&FactoryAdapters::SetColorType)},
    {"cGZBufferResourceFactory_vf16_10", 0x9c3820, 32, 0xe21a32c5, reinterpret_cast<void *>(&FactoryAdapters::PushWriteFormat)},
    {"cGZBufferResourceFactory_vf16_11", 0x9c3800, 29, 0x07a9bdda, reinterpret_cast<void *>(&FactoryAdapters::PopWriteFormat)},
    {"cGZBufferResourceFactory_vf16_12", 0x9c2010, 32, 0x15aad569, reinterpret_cast<void *>(&FactoryAdapters::GetWriteFormat)},

    // cGZDBRecordBitmapRes
    {"cGZDBRecordBitmapRes_Destruct", 0x9c1d60, 32, 0xf3e042b6, reinterpret_cast<void *>(&BitmapResAdapters::Destruct)},
    {"cGZDBRecordBitmapRes_DeletingDestructor", 0x9c1e70, 32, 0xd91cdbd2, reinterpret_cast<void *>(&BitmapResAdapters::DeletingDestructor)},
    {"cGZDBRecordBitmapRes_GetFieldVoid", 0x9c1f90, 32, 0x3dbbb640, reinterpret_cast<void *>(&BitmapResAdapters::GetFieldVoid)},
    {"cGZDBRecordBitmapRes_GetSize", 0x9c1fe0, 13, 0x4977685c, reinterpret_cast<void *>(&BitmapResAdapters::GetSize)},
    {"cGZDBRecordBitmapRes_vf62", 0x9c2040, 32, 0xc1ca3c2a, reinterpret_cast<void *>(&BitmapResAdapters::OpenBitmapResource)},
    {"cGZDBRecordBitmapRes_vf63", 0x9c1ff0, 19, 0x643dd120, reinterpret_cast<void *>(&BitmapResAdapters::GetDataSize)},
    {"cGZDBRecordBitmapRes_vf64", 0x9c3db0, 23, 0xc0cf0885, reinterpret_cast<void *>(&BitmapResAdapters::AdvancePosition)},
    {"cGZBufferResourceFactory_Create", 0x9b3410, 24, 0xd196cba7, reinterpret_cast<void *>(&cGZBufferResourceFactory::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
