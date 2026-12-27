#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUICommand.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <vector>

// cITSUICommandTarget (iid 0x4c3388eb, 25 slots): interface for a target that owns available UI commands
// and queues pending commands for delayed execution.
class cITSUICommandTarget : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4c3388eb;

    virtual uint32_t GetTargetId() = 0;                                                                     // slot 3
    virtual void SetTargetId(uint32_t targetId) = 0;                                                        // slot 4
    virtual uint32_t GetTargetType() = 0;                                                                   // slot 5
    virtual void SetTargetType(uint32_t targetType) = 0;                                                    // slot 6
    virtual cIGZString *GetName() = 0;                                                                      // slot 7
    virtual void SetName(const cIGZString &name) = 0;                                                       // slot 8
    virtual cIGZString *GetDescription() = 0;                                                               // slot 9
    virtual void SetDescription(const cIGZString &description) = 0;                                         // slot 10
    virtual cITSUICommand *CreateCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                         const cIGZString &name, const cIGZString &description) = 0;        // slot 11
    virtual bool AddCommand(cITSUICommand *command) = 0;                                                    // slot 12
    virtual uint32_t GetCommandCount() = 0;                                                                 // slot 13
    virtual cITSUICommand *GetCommand(uint32_t index) = 0;                                                  // slot 14
    virtual cITSUICommand *FindCommand(const cIGZString &name) = 0;                                         // slot 15
    virtual bool QueueNewCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                 const cIGZString &name, const cIGZString &description,
                                 uint32_t delayTicks) = 0;                                                  // slot 16
    virtual bool QueueCommand(cITSUICommand *command, uint32_t delayTicks) = 0;                             // slot 17
    virtual bool QueueCommandByName(const cIGZString &name, uint32_t delayTicks) = 0;                       // slot 18
    virtual bool QueueCommandByNameWithParams(const cIGZString &name, uint32_t param4,
                                              const cIGZString &stringParam, uint32_t delayTicks) = 0;      // slot 19
    virtual bool QueueCommandByIndexWithParams(uint32_t index, uint32_t param4,
                                               const cIGZString &stringParam, uint32_t delayTicks) = 0;     // slot 20
    virtual bool HasPendingCommandNamed(const cIGZString &name) = 0;                                        // slot 21
    virtual bool HasPendingCommandId(uint32_t commandId) = 0;                                               // slot 22
    virtual uint32_t GetPendingCommandCount() = 0;                                                          // slot 23
    virtual void UpdatePendingCommands() = 0;                                                               // slot 24
};

// cTSUICommandTarget (clsid 0x4c3388f0, 0x68 bytes, /O1): base UI command target.
// Faces (RTTI order): +0 cRZUnknown (game vtable 0xdf5b48, 8 slots), +8 cITSUICommandTarget (game vtable 0xdf5b6c, 25 slots).
// Factory 0x73e335 is registered by cTSUICOMDirector (src/rz/COMDirectorData.cpp).
class cTSUICommandTarget : public cRZUnknown, public cITSUICommandTarget {
public:
    static constexpr uint32_t kClassId = 0x4c3388f0;
    static constexpr uint32_t kSize = 0x68;
    static constexpr uint32_t kOriginalVTable = 0xdf5b48;
    static constexpr uint32_t kOriginalTargetVTable = 0xdf5b6c;

    static const void *OwnVTable();
    static const void *OwnTargetVTable();

    cTSUICommandTarget();           // 0x73e020
    ~cTSUICommandTarget() override; // 0x73e08b (deleting 0x73e0d0)

    cTSUICommandTarget(const cTSUICommandTarget &) = delete;
    cTSUICommandTarget &operator=(const cTSUICommandTarget &) = delete;

    // 0x73e335 (__cdecl): allocates and constructs a cTSUICommandTarget, returning its cITSUICommandTarget face.
    static cITSUICommandTarget *__cdecl Create();

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x73e448 (+8 thunk 0x73e485)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // Own primary-face virtuals (slots 6 and 7)
    virtual bool ProcessCommand(cITSUICommand *command); // slot 6 (0x73e0ef)
    virtual void ExecuteCommand(cITSUICommand *command); // slot 7 (folded 0x300a0)

    // cITSUICommandTarget
    uint32_t GetTargetId() override { return mTargetId; }                                                   // slot 3 (folded 0x147a30)
    void SetTargetId(uint32_t targetId) override { mTargetId = targetId; }                                  // slot 4 (folded 0x1489e0)
    uint32_t GetTargetType() override { return mTargetType; }                                               // slot 5 (folded 0x46390)
    void SetTargetType(uint32_t targetType) override { mTargetType = targetType; }                          // slot 6 (folded 0x14a260)
    cIGZString *GetName() override { return &mName; }                                                       // slot 7 (folded 0x57ea10)
    void SetName(const cIGZString &name) override;                                                          // slot 8 (0x73e5ad)
    cIGZString *GetDescription() override { return &mDescription; }                                         // slot 9 (folded 0x4e42d0)
    void SetDescription(const cIGZString &description) override;                                            // slot 10 (0x73c904)
    cITSUICommand *CreateCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                 const cIGZString &name, const cIGZString &description) override;           // slot 11 (0x73e48d)
    bool AddCommand(cITSUICommand *command) override;                                                       // slot 12 (0x73e546)
    uint32_t GetCommandCount() override { return static_cast<uint32_t>(mCommands.size()); }                 // slot 13 (folded 0x73e3d1)
    cITSUICommand *GetCommand(uint32_t index) override;                                                     // slot 14 (0x73e378)
    cITSUICommand *FindCommand(const cIGZString &name) override;                                            // slot 15 (0x73e395)
    bool QueueNewCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                         const cIGZString &name, const cIGZString &description,
                         uint32_t delayTicks) override;                                                     // slot 16 (0x73e130)
    bool QueueCommand(cITSUICommand *command, uint32_t delayTicks) override;                                // slot 17 (0x73e1e3)
    bool QueueCommandByName(const cIGZString &name, uint32_t delayTicks) override;                          // slot 18 (0x73e2d3)
    bool QueueCommandByNameWithParams(const cIGZString &name, uint32_t param4,
                                      const cIGZString &stringParam, uint32_t delayTicks) override;         // slot 19 (0x73e295)
    bool QueueCommandByIndexWithParams(uint32_t index, uint32_t param4,
                                       const cIGZString &stringParam, uint32_t delayTicks) override;        // slot 20 (0x73e2f7)
    bool HasPendingCommandNamed(const cIGZString &name) override;                                           // slot 21 (0x73e3db)
    bool HasPendingCommandId(uint32_t commandId) override;                                                  // slot 22 (0x73e417)
    uint32_t GetPendingCommandCount() override { return static_cast<uint32_t>(mPendingCommands.size()); }   // slot 23 (folded 0x229b60)
    void UpdatePendingCommands() override;                                                                  // slot 24 (0x73e5b5)

    uint32_t mTargetId = 0;                                         // +0x0c (face +0x04)
    uint32_t mTargetType = 0;                                       // +0x10 (face +0x08)
    cRZString mName;                                                // +0x14 (face +0x0c)
    cRZString mDescription;                                         // +0x34 (face +0x2c)
    std::vector<cRZAutoRefCount<cITSUICommand>> mCommands;          // +0x54 (face +0x4c)
    std::list<cRZAutoRefCount<cITSUICommand>> mPendingCommands;     // +0x60 (face +0x58)
};

static_assert(sizeof(cTSUICommandTarget) == cTSUICommandTarget::kSize, "cTSUICommandTarget size");
static_assert(offsetof(cTSUICommandTarget, mTargetId) == 0x0c, "cTSUICommandTarget::mTargetId offset");
static_assert(offsetof(cTSUICommandTarget, mName) == 0x14, "cTSUICommandTarget::mName offset");
static_assert(offsetof(cTSUICommandTarget, mDescription) == 0x34, "cTSUICommandTarget::mDescription offset");
static_assert(offsetof(cTSUICommandTarget, mCommands) == 0x54, "cTSUICommandTarget::mCommands offset");
static_assert(offsetof(cTSUICommandTarget, mPendingCommands) == 0x60, "cTSUICommandTarget::mPendingCommands offset");

extern "C" const OwnedVTable ts2_cTSUICommandTarget_vftable;
extern "C" const OwnedVTable ts2_cTSUICommandTarget_target_vftable;
inline const void *cTSUICommandTarget::OwnVTable() { return &ts2_cTSUICommandTarget_vftable; }
inline const void *cTSUICommandTarget::OwnTargetVTable() { return &ts2_cTSUICommandTarget_target_vftable; }
