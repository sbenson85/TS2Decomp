#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "misc/ClassesRound4.h" // cTSUIService

#include <cstddef>
#include <cstdint>
#include <list>
#include <string>
#include <unordered_map>

// The UI script's resource factory (iid 0x8aa22237; the UI script service asks its context for it): images by resource
// key as transient buffers loaded on first use, and string resources. RVAs are 1.18.0.187.
class cIGZUIScriptServiceResourceFactory : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8aa22237;

    // slot 3: the buffer for the image at `key`, counted. Null when no segment holds the key.
    virtual cIGZBuffer *GetBuffer(const cGZPersistResourceKey *key) = 0;
    // slot 4: the string resource at `key` copied into `destination` (a private copy of the resource); false when missing.
    virtual bool GetString(const cGZPersistResourceKey *key, cIGZString *destination) = 0;
    // slot 5: the string resource at `key`, counted. Null when missing.
    virtual cIGZString *GetStringResource(const cGZPersistResourceKey *key) = 0;
};

// cTSUIBitmapManager (0x34 bytes, vtables 0xdf367c and 0xdf369c): the TS UI service that is the UI script's resource
// factory. It keeps one transient buffer per image key it has been asked for, each with a cTSUIScriptDelayedBufferLoader as
// its target (the image is read when the buffer is first realised), and lets a buffer go once nothing else holds it.
//
// Standalone shape: the factory 0x724926 is hooked, so every manager carries our vtables; its constructor 0x7246ce
// (called only by the hooked factory), the destructor 0x724789 and all the slots (the deleting destructor 0x724812,
// QueryInterface 0x724d07, Init 0x724c6c, Shutdown 0x725078, the tick 0x724cb3, and the factory face's thunks and
// 0x72495e / 0x724bf6 / 0x724bcc) are trapped under the factory hook.
//   +0  cTSUIService (vtable 0xdf367c, 7 slots; the count at +4)
//   +8  cIGZUIScriptServiceResourceFactory (vtable 0xdf369c, 6 slots)
class cTSUIBitmapManager : public cTSUIService, public cIGZUIScriptServiceResourceFactory {
public:
    static constexpr uint32_t kPrimaryVTable = 0xdf367c;
    static constexpr uint32_t kFactoryVTable = 0xdf369c;
    static constexpr uint32_t kObjectSize = 0x34;

    // The buffers handed out: the image key and its transient buffer (counted by the list).
    struct Entry {
        cGZPersistResourceKey mKey;
        cIGZTransientBuffer *mBuffer;
    };

    cTSUIBitmapManager();           // 0x7246ce
    ~cTSUIBitmapManager() override; // 0x724789; deleting destructor slot 6, 0x724812

    // slot 0 of both faces (0x724d07, the +8 thunk 0x724d44): the factory face for iid 0x8aa22237, else cTSUIService's.
    bool QueryInterface(uint32_t riid, void **out) override;
    // slots 1 and 2 of both faces: the service's count (the +8 thunks 0x146a55 and 0x60baf7).
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService
    bool Init() override;                        // slot 3, 0x724c6c: the script service's context is this factory
    bool Shutdown() override;                    // slot 4, 0x725078: the buffers let go, the context cleared
    bool OnTick(uint32_t tick) override;       // slot 5, 0x724cb3: every tenth tick, the buffers nobody else holds go

    // cIGZUIScriptServiceResourceFactory
    cIGZBuffer *GetBuffer(const cGZPersistResourceKey *key) override;                // slot 3, 0x72495e
    bool GetString(const cGZPersistResourceKey *key, cIGZString *destination) override; // slot 4, 0x724bf6
    cIGZString *GetStringResource(const cGZPersistResourceKey *key) override;        // slot 5, 0x724bcc

    std::list<Entry> mBuffers; // +0x0c
    // Unused: 0x7246ce builds this map of strings and 0x724789 tidies it; nothing in the class reads or writes it.
    std::unordered_map<std::string, std::string> mUnknownStrings; // +0x14
};
static_assert(sizeof(std::list<cTSUIBitmapManager::Entry>) == 8, "the game's list: head and count");
static_assert(sizeof(cTSUIBitmapManager::Entry) == 0x14, "a list node's payload: 20 bytes");
static_assert(sizeof(std::unordered_map<std::string, std::string>) == 0x20, "the game's hash map: 0x20 bytes");
static_assert(sizeof(cTSUIBitmapManager) == cTSUIBitmapManager::kObjectSize, "layout: the size the factory allocates");
static_assert(offsetof(cTSUIBitmapManager, mRefCount) == 4, "layout");
static_assert(offsetof(cTSUIBitmapManager, mBuffers) == 0xc, "layout");
static_assert(offsetof(cTSUIBitmapManager, mUnknownStrings) == 0x14, "layout");
static_assert(sizeof(cTSUIService) == 8, "layout");

// The RVA hook's entry point: the factory (0x724926, __cdecl, no arguments) makes the manager and answers its +0 face
// (null when the allocation fails).
struct cTSUIBitmapManagerAdapters {
    static cTSUIBitmapManager *__cdecl Create();
};
