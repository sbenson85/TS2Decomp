#pragma once
// cTSUIAcceleratorManager (0x14 bytes, vtables 0xdf360c and 0xdf362c): the TS UI service that holds the key accelerator
// tables the game's windows have asked for, and turns window messages into game messages through them. RVAs are
// 1.18.0.187.
//   +0   cTSUIService (vtable 0xdf360c: QueryInterface 0x724562, the service's slots, deleting destructor 0x7242f2)
//   +8   cITSUIAcceleratorManager (vtable 0xdf362c, iid 0xeca00997, 9 slots)
//   +0xc the tables, newest first, each with a flag: does a table that does not translate a message let the next one try
//
// Standalone shape: the factory 0x724342 (`new 0x14`, the constructor 0x72428d) is hooked, so every manager carries our
// vtables; the constructor (called only by the factory), the destructor 0x7242d2 and every slot are trapped under that
// hook (the factory is also what the UI COM director's data lists, which is replaced through callers).
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "ui/cRZWinKeyAccelerator.h"

#include <cstddef>
#include <cstdint>
#include <list>

// The accelerator manager's interface (iid 0xeca00997, the UI service manager's service 6).
class cITSUIAcceleratorManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xeca00997;

    // slot 3, 0x724385 (ret 8): the free function LoadAcceleratorResource (0x74376f) for the resource.
    virtual bool LoadAcceleratorResource(uint32_t resourceId, void **table) = 0;
    // slot 4, 0x72452c (ret 8): a counted table, tried before every one added earlier; the flag lets the tables after it
    // try too when it translates nothing. A null table is ignored.
    virtual void AddAccelerator(cIGZWinKeyAccelerator *accelerator, bool continueOnMiss) = 0;
    // slot 5, 0x724397 (ret 4): the first entry of the table is released and removed; nothing when it is not held.
    virtual void RemoveAccelerator(cIGZWinKeyAccelerator *accelerator) = 0;
    // slot 6, 0x724311 (ret 0xc): the target asks the message server for each of the message types.
    virtual void AddNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count) = 0;
    // slot 7, 0x7245a7 (ret 0xc): the same, taking them away.
    virtual void RemoveNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count) = 0;
    // slot 8, 0x7243cc (ret 4): the tables in turn translate the window message; the first that does has its game
    // message sent (wrapping the window message it came from), and the answer is true. False when none does.
    virtual bool TranslateWindowMessage(const WindowMessage *message) = 0;
};

class cTSUIAcceleratorManager : public cTSUIService, public cITSUIAcceleratorManager {
public:
    static constexpr uint32_t kPrimaryVTable = 0xdf360c;
    static constexpr uint32_t kInterfaceVTable = 0xdf362c;
    static constexpr uint32_t kObjectSize = 0x14;

    // A held table (counted) and its flag. The game's list holds these as 8-byte blobs.
    struct Entry {
        cIGZWinKeyAccelerator *mAccelerator;
        bool mContinueOnMiss;
    };

    cTSUIAcceleratorManager() = default; // 0x72428d
    ~cTSUIAcceleratorManager() override = default; // 0x7242d2; the deleting destructor is slot 6, 0x7242f2

    // slot 0 of both faces (0x724562, the +8 thunk 0x72459f): the interface face for iid 0xeca00997, else cTSUIService's.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cITSUIService: Init and the tick answer true (the service's); Shutdown (0x7245d8) lets every held table go.
    bool Shutdown() override;

    bool LoadAcceleratorResource(uint32_t resourceId, void **table) override;
    void AddAccelerator(cIGZWinKeyAccelerator *accelerator, bool continueOnMiss) override;
    void RemoveAccelerator(cIGZWinKeyAccelerator *accelerator) override;
    void AddNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count) override;
    void RemoveNotifications(cIGZMessageTarget2 *target, const uint32_t *types, int32_t count) override;
    bool TranslateWindowMessage(const WindowMessage *message) override;

    std::list<Entry> mAccelerators; // +0xc
};
static_assert(sizeof(std::list<cTSUIAcceleratorManager::Entry>) == 8, "the game's list: head and count");
static_assert(sizeof(cTSUIAcceleratorManager) == cTSUIAcceleratorManager::kObjectSize, "layout: the size the factory allocates");
static_assert(offsetof(cTSUIAcceleratorManager, mRefCount) == 4, "layout");
static_assert(offsetof(cTSUIAcceleratorManager, mAccelerators) == 0xc, "layout");

// The RVA hook's entry point: the factory (0x724342, __cdecl, no arguments) makes the manager and answers its +8 face, the interface
// (null when the allocation fails).
struct cTSUIAcceleratorManagerAdapters {
    static cITSUIAcceleratorManager *__cdecl Create();
};
