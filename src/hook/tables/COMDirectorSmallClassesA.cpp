// Two small classes of the COM directors (lane 261226i). Their tables are stored by their constructors alone, which run in
// their factories alone: with the factories hooked every object is ours, and every other function in effect through them.
#include "gz/cPropertySetUint32XmlReader.h"
#include "hook/hooks.h"
#include "ts/cTSDataImporterExporter.h"

namespace {

const HookSpec kHooks[] = {
    {"cPropertySetUint32XmlReader_Create", 0xb2a2d5, 32, 0xcea6a3e2, reinterpret_cast<void *>(&cPropertySetUint32XmlReader::Create)},
    {"cTSDataImporterExporter_Create", 0xcd7740, 32, 0x2930c81e, reinterpret_cast<void *>(&cTSDataImporterExporter::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
