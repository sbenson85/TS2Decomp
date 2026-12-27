#include "ts/cTSMemorySimulator.h"

#include "rz/cRZUnknownList.h"
#include "ts/cTSMemoryInstance.h"
#include "ts/cTSPerson.h"

#include <new>

cITSMemorySimulator *cTSMemorySimulator::Create()
{
    return new (std::nothrow) cTSMemorySimulator;
}

bool cTSMemorySimulator::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSMemorySimulator::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSMemorySimulator *>(this);
    AddRef();
    return true;
}

void cTSMemorySimulator::Shutdown()
{
    mDefinitions.clear();
}

bool cTSMemorySimulator::GetMemories(cITSPerson *person, cIGZUnknownList *out)
{
    if (!person || !out) return false;
    out->Clear();
    MoodEntryVector records;
    person->CopyMoodEntries(&records);
    for (auto record = records.rbegin(); record != records.rend(); ++record) {
        const cRZAutoRefCount<cTSMemoryInstance> memory(new (std::nothrow) cTSMemoryInstance);
        if (!memory || !memory->Init(*record, person)) continue;
        const cRZAutoRefCount<cITSMemoryDefinition> definition(GetOrLoadDefinition(memory->GetMemoryGUID()));
        if (!definition) continue;
        memory->SetDefinition(definition.Get());
        cRZAutoRefCount<cIGZUnknown> item;
        if (memory->QueryInterface(1, item.AsPPVoid())) out->PushBack(item.Get());
    }
    return out->Size() != 0;
}

cITSMemoryDefinition *cTSMemorySimulator::GetOrLoadDefinition(uint32_t guid)
{
    const auto loaded = mDefinitions.find(guid);
    if (loaded != mDefinitions.end()) return loaded->second.Get();
    const cRZAutoRefCount<cTSMemoryDefinition> definition(new (std::nothrow) cTSMemoryDefinition);
    if (!definition || !definition->Load(guid)) return nullptr;
    mDefinitions[guid] = definition.Get();
    return definition.Get();
}
