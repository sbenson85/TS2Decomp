// cGZPersistSurveyorWriter (COM class 0xbb194c78, vtable 0xe60e84).
// Folded cross-family slots (0x148fb0 AddRef, 0x300a0 Nop4, 0x1b9a50 Nop8, 0x9bf780 WriteObjectRef, 0x6c6b0 GetGroup,
// 0x145770 GetOwner, 0x806c60 GetObjectCount, 0x808d30 GetObject, 0x44c3b0 GetResourceCount) are implemented natively
// in cGZPersistSurveyorWriter's compiler-emitted vtable and never hooked here.
#include "gz/cGZPersistSurveyorWriter.h"
#include "hook/hooks.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZPersistSurveyorWriter_Create", 0x9b3170, 24, 0xc189dac0,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::Create)},
    {"cGZPersistSurveyorWriter_Construct", 0x9bf180, 32, 0x852ef26f,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::Construct)},
    {"cGZPersistSurveyorWriter_DeletingDestruct", 0x9bf310, 32, 0xacd64953,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::DeletingDestruct)},
    {"cGZPersistSurveyorWriter_QueryInterface", 0x9bf640, 32, 0x4ed21a24,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::QueryInterface)},
    {"cGZPersistSurveyorWriter_Release", 0x9bf670, 24, 0x862712d3,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::Release)},
    {"cGZPersistSurveyorWriter_WriteRoot", 0x9bf7c0, 32, 0xb669d111,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::WriteRoot)},
    {"cGZPersistSurveyorWriter_WriteSerialized", 0x9bf690, 22, 0x3c073a13,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::WriteSerialized)},
    {"cGZPersistSurveyorWriter_WriteFlaggedObject", 0x9bf6b0, 32, 0x3be53848,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::WriteFlaggedObject)},
    {"cGZPersistSurveyorWriter_GetCurrent", 0x9bf5b0, 32, 0xabf065c6,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::GetCurrent)},
    {"cGZPersistSurveyorWriter_Clear", 0x9bf410, 32, 0x01b36ec4,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::Clear)},
    {"cGZPersistSurveyorWriter_GetObjectIndex", 0x9bf560, 32, 0xdc1e6ae7,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::GetObjectIndex)},
    {"cGZPersistSurveyorWriter_GetResource", 0x9bf500, 13, 0xe5e551ef,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::GetResource)},
    {"cGZPersistSurveyorWriter_GetResourceIndex", 0x9bf510, 32, 0x08331b16,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::GetResourceIndex)},
    {"cGZPersistSurveyorWriter_AddObject", 0x9bf370, 32, 0x8da3cc5e,
     reinterpret_cast<void *>(&cGZPersistSurveyorWriterAdapters::AddObject)},
};

REGISTER_HOOKS(kHooks);

} // namespace
