#include "hook/hooks.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
namespace {
using Adapters = cTSResourceFactoryForIGZSerializableAdapters;
const HookSpec kHooks[] = {
// The creator 0x1f6740 is not in db/functions.jsonl: CRC over its first 32 bytes, computed by hand.
{"cTSResourceFactoryForIGZSerializable_Create", 0x1f6740, 32, 0x902ddaeb, reinterpret_cast<void *>(&cTSResourceFactoryForIGZSerializable::Create)},
{"cTSResourceFactoryForIGZSerializable_CreateInstance_1", 0x1f6310, 32, 0x04734fe8, reinterpret_cast<void *>(&Adapters::CreateInstance)},
{"cTSResourceFactoryForIGZSerializable_CreateInstance_2", 0x1f63f0, 29, 0x90207c10, reinterpret_cast<void *>(&Adapters::CreateInstanceByType)},
{"cTSResourceFactoryForIGZSerializable_Read", 0x1f6cf0, 32, 0x6e7abea1, reinterpret_cast<void *>(&Adapters::Read)},
{"cTSResourceFactoryForIGZSerializable_Write", 0x1f6f30, 32, 0x6e7abea1, reinterpret_cast<void *>(&Adapters::Write)},
{"cTSResourceFactoryForIGZSerializable_vf7", 0x1f6180, 32, 0xbdf4743d, reinterpret_cast<void *>(&Adapters::DeletingDestructor)},
{"cTSResourceFactoryForIGZSerializable_vf9", 0x1f63d0, 26, 0x3a1c4d46, reinterpret_cast<void *>(&Adapters::CreateInstanceByType3)},
};
REGISTER_HOOKS(kHooks);
}
