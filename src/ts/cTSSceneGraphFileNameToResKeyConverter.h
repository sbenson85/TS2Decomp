#pragma once
#include "gz/cIGZFileNameToResKeyConverter.h"

#include <cstdint>

// cTSSceneGraphFileNameToResKeyConverter (8 bytes, game vtable 0xda6e70, ctor 0x1f5f80, lane 261213n):
// converts between loose scene-graph file names and resource keys for directory-files segments (type 3 in
// cTSPersistSystem::SetUpSegment).
class cTSSceneGraphFileNameToResKeyConverter : public cIGZFileNameToResKeyConverter {
public:
    static constexpr uint32_t kVTable = 0xda6e70;

    cTSSceneGraphFileNameToResKeyConverter() noexcept : mRefCount(0) {} // 0x1f5f80
    virtual ~cTSSceneGraphFileNameToResKeyConverter() = default;         // slot 6, 0x1f61b0

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x1f6ba0
    uint32_t AddRef() override;                              // slot 1, shared 0x148fb0
    uint32_t Release() override;                             // slot 2, shared 0x1f6db0
    bool IsResourceFileName(const cIGZString *name, cIGZUnknown *segment) override; // slot 3, shared 0x1f6b00
    bool KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key,
                         cIGZUnknown *segment) override; // slot 4, 0x1f65d0
    bool FileNameFromKey(const cGZPersistResourceKey *key, cIGZString *out, cIGZString *extension,
                         cIGZUnknown *segment) override; // slot 5, 0x1f61f0

    uint32_t mRefCount; // +4
};
static_assert(sizeof(cTSSceneGraphFileNameToResKeyConverter) == 8,
              "cTSSceneGraphFileNameToResKeyConverter layout: vtable + refcount");

struct cTSSceneGraphFileNameToResKeyConverterAdapters {
    static cTSSceneGraphFileNameToResKeyConverter *__fastcall Construct(void *memory, void *);
    static bool __fastcall QueryInterface(cTSSceneGraphFileNameToResKeyConverter *self, void *, uint32_t riid,
                                          void **out);
    static bool __fastcall KeyFromFileName(cTSSceneGraphFileNameToResKeyConverter *self, void *,
                                           const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment);
    static bool __fastcall FileNameFromKey(cTSSceneGraphFileNameToResKeyConverter *self, void *,
                                           const cGZPersistResourceKey *key, cIGZString *out, cIGZString *extension,
                                           cIGZUnknown *segment);
    static cTSSceneGraphFileNameToResKeyConverter *__fastcall DeletingDestructor(
        cTSSceneGraphFileNameToResKeyConverter *self, void *, uint32_t flags);
};
