#pragma once
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "ts/cTSMemoryDefinition.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZUnknownList;
class cITSPerson;

// cITSMemorySimulator (interface id 0x2ce456a1; cITSGlobals::GetMemorySimulator): the Sims' memories as the game shows them.
class cITSMemorySimulator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2ce456a1;

    virtual void Init() = 0;     // slot 3
    virtual void Shutdown() = 0; // slot 4: forgets the loaded definitions
    // slot 5: `out` becomes the person's memories (cITSMemoryInstance), the last record first; those whose object is gone are
    // left out. Whether there is any.
    virtual bool GetMemories(cITSPerson *person, cIGZUnknownList *out) = 0;
    // slot 6: the definition of a memory object, loaded on first use; null for an object that is no memory.
    virtual cITSMemoryDefinition *GetOrLoadDefinition(uint32_t guid) = 0;
};

// cTSMemorySimulator: 0x14 bytes, made by Create 0x4993d0 (class 0x2ce4569d of the cTSSimCOMDirector), the only creation site.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits both vtables. Create hooks directly; the other bodies are
// then reached only through the game's vtables and are trapped ("in_effect": "callers").
class cTSMemorySimulator : public cRZUnknown, public cITSMemorySimulator {
public:
    static constexpr uint32_t kClassId = 0x2ce4569d;
    static constexpr uint32_t kVTable = 0xdcb638;          // the game's primary, 6 slots
    static constexpr uint32_t kSimulatorVTable = 0xdcb654; // the game's at +8, 7 slots
    static constexpr uint32_t kSize = 0x14;

    cTSMemorySimulator() = default;
    ~cTSMemorySimulator() override = default; // deleting destructor 0x499380

    // 0x4993d0 (cdecl): the interface of a new simulator, uncounted; null when the allocation fails.
    static cITSMemorySimulator *Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // 0x4997f0
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSMemorySimulator
    void Init() override {}                                             // slot 3, folded 0x140fe0
    void Shutdown() override;                                           // slot 4, 0x499840
    bool GetMemories(cITSPerson *person, cIGZUnknownList *out) override; // slot 5, 0x499480
    cITSMemoryDefinition *GetOrLoadDefinition(uint32_t guid) override;  // slot 6, 0x499630

private:
    friend struct cTSMemorySimulatorLayout;

    std::map<uint32_t, cRZAutoRefCount<cITSMemoryDefinition>> mDefinitions; // by object id
};

struct cTSMemorySimulatorLayout {
    static_assert(sizeof(cTSMemorySimulator) == cTSMemorySimulator::kSize);
    static_assert(offsetof(cTSMemorySimulator, mDefinitions) == 0x0c);
};
