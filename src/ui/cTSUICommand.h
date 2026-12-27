#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSUICommand (iid 0x0c33b775, 37 slots): interface for a UI automation/scripting command carrying ids,
// parameters, strings, target pointer, tick delay, and child sub-commands.
class cITSUICommand : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x0c33b775;

    virtual uint32_t GetCategoryId() = 0;                                                                   // slot 3
    virtual void SetCategoryId(uint32_t categoryId) = 0;                                                    // slot 4
    virtual uint32_t GetCommandId() = 0;                                                                    // slot 5
    virtual void SetCommandId(uint32_t commandId) = 0;                                                      // slot 6
    virtual cIGZString *GetName() = 0;                                                                      // slot 7
    virtual void SetName(const cIGZString &name) = 0;                                                       // slot 8
    virtual cIGZString *GetDescription() = 0;                                                               // slot 9
    virtual void SetDescription(const cIGZString &description) = 0;                                         // slot 10
    virtual uint32_t GetParam1() = 0;                                                                       // slot 11
    virtual void SetParam1(uint32_t value) = 0;                                                             // slot 12
    virtual uint32_t GetParam2() = 0;                                                                       // slot 13
    virtual void SetParam2(uint32_t value) = 0;                                                             // slot 14
    virtual uint32_t GetParam3() = 0;                                                                       // slot 15
    virtual void SetParam3(uint32_t value) = 0;                                                             // slot 16
    virtual uint32_t GetParam4() = 0;                                                                       // slot 17
    virtual void SetParam4(uint32_t value) = 0;                                                             // slot 18
    virtual uint32_t GetParam5() = 0;                                                                       // slot 19
    virtual void SetParam5(uint32_t value) = 0;                                                             // slot 20
    virtual uint32_t GetParam6() = 0;                                                                       // slot 21
    virtual void SetParam6(uint32_t value) = 0;                                                             // slot 22
    virtual cIGZString *GetStringParam() = 0;                                                               // slot 23
    virtual void SetStringParam(const cIGZString &value) = 0;                                               // slot 24
    virtual void *GetTargetObject() = 0;                                                                    // slot 25
    virtual void SetTargetObject(void *target) = 0;                                                         // slot 26
    virtual cITSUICommand *CreateSubCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                            uint32_t delayTicks, const cIGZString &name,
                                            const cIGZString &description) = 0;                             // slot 27
    virtual void AddSubCommand(cITSUICommand *command) = 0;                                                 // slot 28
    virtual uint32_t GetSubCommandCount() = 0;                                                              // slot 29
    virtual cITSUICommand *GetSubCommand(uint32_t index) = 0;                                               // slot 30
    virtual void SetDelayTicks(uint32_t ticks) = 0;                                                         // slot 31
    virtual uint32_t GetDelayTicks() = 0;                                                                   // slot 32
    virtual bool TickDelay() = 0;                                                                           // slot 33
    virtual void OnBeforeExecute() = 0;                                                                     // slot 34
    virtual void ResetDelay() = 0;                                                                          // slot 35
    virtual bool Clone(uint32_t riid, void **out) = 0;                                                      // slot 36
};

// cTSUICommand (clsid 0x0c33b779, 0xa4 bytes, /O1): concrete UI command.
// Faces (RTTI order): +0 cRZUnknown (game vtable 0xdf58ec, 6 slots), +8 cITSUICommand (game vtable 0xdf5908, 37 slots).
// Factory 0x73c819 is registered by cTSUICOMDirector (src/rz/COMDirectorData.cpp).
class cTSUICommand : public cRZUnknown, public cITSUICommand {
public:
    static constexpr uint32_t kClassId = 0x0c33b779;
    static constexpr uint32_t kSize = 0xa4;
    static constexpr uint32_t kOriginalVTable = 0xdf58ec;
    static constexpr uint32_t kOriginalCommandVTable = 0xdf5908;

    static const void *OwnVTable();
    static const void *OwnCommandVTable();

    cTSUICommand();            // 0x73c49e
    ~cTSUICommand() override;  // 0x73c513 (deleting 0x73c55e)

    cTSUICommand(const cTSUICommand &) = delete;
    cTSUICommand &operator=(const cTSUICommand &) = delete;

    // 0x73c819 (__cdecl): allocates and constructs a cTSUICommand, returning its cITSUICommand face.
    static cITSUICommand *__cdecl Create();

    // cIGZUnknown (both faces; +8 uses compiler adjustor thunks)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x73c8aa (+8 thunk 0x73c8e7)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    // cITSUICommand
    uint32_t GetCategoryId() override { return mCategoryId; }                                               // slot 3 (folded 0x147a30)
    void SetCategoryId(uint32_t categoryId) override { mCategoryId = categoryId; }                          // slot 4 (folded 0x1489e0)
    uint32_t GetCommandId() override { return mCommandId; }                                                 // slot 5 (folded 0x46390)
    void SetCommandId(uint32_t commandId) override { mCommandId = commandId; }                              // slot 6 (folded 0x14a260)
    cIGZString *GetName() override { return &mName; }                                                       // slot 7 (folded 0x4e42d0)
    void SetName(const cIGZString &name) override;                                                          // slot 8 (0x73c904)
    cIGZString *GetDescription() override { return &mDescription; }                                         // slot 9 (folded 0x1d3f80)
    void SetDescription(const cIGZString &description) override;                                            // slot 10 (0x73c8ef)
    uint32_t GetParam1() override { return mParam1; }                                                       // slot 11 (folded 0x145770)
    void SetParam1(uint32_t value) override { mParam1 = value; }                                            // slot 12 (folded 0x149c60)
    uint32_t GetParam2() override { return mParam2; }                                                       // slot 13 (folded 0x149cf0)
    void SetParam2(uint32_t value) override { mParam2 = value; }                                            // slot 14 (folded 0x1eeb80)
    uint32_t GetParam3() override { return mParam3; }                                                       // slot 15 (folded 0x149d00)
    void SetParam3(uint32_t value) override { mParam3 = value; }                                            // slot 16 (folded 0x20daf0)
    uint32_t GetParam4() override { return mParam4; }                                                       // slot 17 (folded 0x148ba0)
    void SetParam4(uint32_t value) override { mParam4 = value; }                                            // slot 18 (folded 0x47fc80)
    uint32_t GetParam5() override { return mParam5; }                                                       // slot 19 (folded 0x147d00)
    void SetParam5(uint32_t value) override { mParam5 = value; }                                            // slot 20 (folded 0x229f50)
    uint32_t GetParam6() override { return mParam6; }                                                       // slot 21 (folded 0x15e550)
    void SetParam6(uint32_t value) override { mParam6 = value; }                                            // slot 22 (folded 0x458280)
    cIGZString *GetStringParam() override { return &mStringParam; }                                         // slot 23 (folded 0x237d60)
    void SetStringParam(const cIGZString &value) override;                                                  // slot 24 (0x73c90c)
    void *GetTargetObject() override { return mTargetObject; }                                              // slot 25 (folded 0x22fa70)
    void SetTargetObject(void *target) override { mTargetObject = target; }                                 // slot 26 (folded 0x230b00)
    cITSUICommand *CreateSubCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                    uint32_t delayTicks, const cIGZString &name,
                                    const cIGZString &description) override;                                // slot 27 (0x73c580)
    void AddSubCommand(cITSUICommand *command) override;                                                    // slot 28 (0x73c65f)
    uint32_t GetSubCommandCount() override;                                                                 // slot 29 (0x73c882)
    cITSUICommand *GetSubCommand(uint32_t index) override;                                                  // slot 30 (0x73c85f)
    void SetDelayTicks(uint32_t ticks) override;                                                            // slot 31 (0x73c8f7)
    uint32_t GetDelayTicks() override { return mDelayTicks; }                                               // slot 32 (folded 0x15e970)
    bool TickDelay() override;                                                                              // slot 33 (0x73c892)
    void OnBeforeExecute() override {}                                                                      // slot 34 (folded 0x140fe0)
    void ResetDelay() override;                                                                             // slot 35 (0x73c8a3)
    bool Clone(uint32_t riid, void **out) override;                                                         // slot 36 (0x73c6c3)

    uint32_t mCategoryId = 0;                                   // +0x0c (face +0x04)
    uint32_t mCommandId = 0;                                    // +0x10 (face +0x08)
    uint32_t mParam1 = 0;                                       // +0x14 (face +0x0c)
    uint32_t mParam2 = 0;                                       // +0x18 (face +0x10)
    uint32_t mParam3 = 0;                                       // +0x1c (face +0x14)
    uint32_t mParam4 = 0;                                       // +0x20 (face +0x18)
    uint32_t mParam5 = 0;                                       // +0x24 (face +0x1c)
    uint32_t mParam6 = 0;                                       // +0x28 (face +0x20)
    uint32_t mDelayTicks = 0;                                   // +0x2c (face +0x24)
    uint32_t mRemainingDelayTicks = 0;                          // +0x30 (face +0x28; left uninitialised by 0x73c49e, zeroed here to avoid UB; test skips +0x30)
    cRZString mName;                                            // +0x34 (face +0x2c)
    cRZString mDescription;                                     // +0x54 (face +0x4c)
    cRZString mStringParam;                                     // +0x74 (face +0x6c)
    void *mTargetObject = nullptr;                              // +0x94 (face +0x8c; untyped target: cIGZWin *, cIGZWinTextEdit *, etc.)
    std::vector<cRZAutoRefCount<cITSUICommand>> mSubCommands;   // +0x98 (face +0x90)
};

static_assert(sizeof(cTSUICommand) == cTSUICommand::kSize, "cTSUICommand size");
static_assert(offsetof(cTSUICommand, mCategoryId) == 0x0c, "cTSUICommand::mCategoryId offset");
static_assert(offsetof(cTSUICommand, mDelayTicks) == 0x2c, "cTSUICommand::mDelayTicks offset");
static_assert(offsetof(cTSUICommand, mRemainingDelayTicks) == 0x30, "cTSUICommand::mRemainingDelayTicks offset");
static_assert(offsetof(cTSUICommand, mName) == 0x34, "cTSUICommand::mName offset");
static_assert(offsetof(cTSUICommand, mDescription) == 0x54, "cTSUICommand::mDescription offset");
static_assert(offsetof(cTSUICommand, mStringParam) == 0x74, "cTSUICommand::mStringParam offset");
static_assert(offsetof(cTSUICommand, mTargetObject) == 0x94, "cTSUICommand::mTargetObject offset");
static_assert(offsetof(cTSUICommand, mSubCommands) == 0x98, "cTSUICommand::mSubCommands offset");

extern "C" const OwnedVTable ts2_cTSUICommand_vftable;
extern "C" const OwnedVTable ts2_cTSUICommand_cmd_vftable;
inline const void *cTSUICommand::OwnVTable() { return &ts2_cTSUICommand_vftable; }
inline const void *cTSUICommand::OwnCommandVTable() { return &ts2_cTSUICommand_cmd_vftable; }
