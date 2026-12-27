#include "ui/cTSUICommandTarget.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICommandTarget_vftable=??_7cTSUICommandTarget@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommandTarget_target_vftable=??_7cTSUICommandTarget@@6BcITSUICommandTarget@@@")
#pragma comment(linker, "/alternatename:_cTSUICommandTarget_Destructor=??1cTSUICommandTarget@@UAE@XZ")

// 0x73e020.
cTSUICommandTarget::cTSUICommandTarget() = default;

// 0x73e08b (deleting 0x73e0d0).
cTSUICommandTarget::~cTSUICommandTarget() = default;

// 0x73e335.
cITSUICommandTarget *__cdecl cTSUICommandTarget::Create()
{
    return new cTSUICommandTarget();
}

// 0x73e448.
bool cTSUICommandTarget::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUICommandTarget::kIID) {
        *out = static_cast<cITSUICommandTarget *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

// 0x73e0ef.
bool cTSUICommandTarget::ProcessCommand(cITSUICommand *command)
{
    if (command != nullptr && command->TickDelay()) {
        command->OnBeforeExecute();
        ExecuteCommand(command);
        command->ResetDelay();
        return true;
    }
    return false;
}

// 0x300a0 (folded Nop4).
void cTSUICommandTarget::ExecuteCommand(cITSUICommand *) {}

// 0x73e5ad.
void cTSUICommandTarget::SetName(const cIGZString &name)
{
    mName = name;
}

// 0x73c904 (folded across unrelated classes with cTSUICommand::SetName; verified through our vtables, never hooked, docs/verification.md).
void cTSUICommandTarget::SetDescription(const cIGZString &description)
{
    mDescription = description;
}

// 0x73e48d.
cITSUICommand *cTSUICommandTarget::CreateCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                                 const cIGZString &name, const cIGZString &description)
{
    cRZAutoRefCount<cITSUICommand> cmd;
    cIGZCOM *com = GZCOM();
    if (static_cast<uint8_t>(com->GetClassObject(cTSUICommand::kClassId, cITSUICommand::kIID, cmd.AsPPVoid())) != 0) {
        cmd->SetCommandId(commandId);
        cmd->SetParam1(param1);
        cmd->SetTargetObject(targetObject);
        cmd->SetName(name);
        cmd->SetDescription(description);
        if (AddCommand(cmd.Get())) return cmd.Get();
    }
    return nullptr;
}

// 0x73e546.
bool cTSUICommandTarget::AddCommand(cITSUICommand *command)
{
    if (command == nullptr) return false;
    cRZAutoRefCount<cITSUICommand> ref(command);
    mCommands.push_back(ref);
    return true;
}

// 0x73e378.
cITSUICommand *cTSUICommandTarget::GetCommand(uint32_t index)
{
    if (index < mCommands.size()) return mCommands[index].Get();
    return nullptr;
}

// 0x73e395.
cITSUICommand *cTSUICommandTarget::FindCommand(const cIGZString &name)
{
    for (const auto &entry : mCommands) {
        cITSUICommand *cmd = entry.Get();
        if (cmd != nullptr && cmd->GetName()->IsEqual(name, false)) return cmd;
    }
    return nullptr;
}

// 0x73e130.
bool cTSUICommandTarget::QueueNewCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                         const cIGZString &name, const cIGZString &description,
                                         uint32_t delayTicks)
{
    bool ok = false;
    cRZAutoRefCount<cITSUICommand> cmd;
    cIGZCOM *com = GZCOM();
    if (static_cast<uint8_t>(com->GetClassObject(cTSUICommand::kClassId, cITSUICommand::kIID, cmd.AsPPVoid())) != 0) {
        cmd->SetCommandId(commandId);
        cmd->SetParam1(param1);
        cmd->SetTargetObject(targetObject);
        cmd->SetName(name);
        cmd->SetDescription(description);
        ok = QueueCommand(cmd.Get(), delayTicks);
    }
    return ok;
}

// 0x73e1e3.
bool cTSUICommandTarget::QueueCommand(cITSUICommand *command, uint32_t delayTicks)
{
    if (command == nullptr) return false;
    command->SetDelayTicks(delayTicks);
    {
        cRZAutoRefCount<cITSUICommand> ref(command);
        mPendingCommands.push_back(ref);
    }
    for (uint32_t i = 0; i < command->GetSubCommandCount(); ++i) {
        cITSUICommand *sub = command->GetSubCommand(i);
        if (sub != nullptr) {
            QueueCommand(sub, sub->GetDelayTicks());
        }
    }
    return true;
}

// 0x73e2d3.
bool cTSUICommandTarget::QueueCommandByName(const cIGZString &name, uint32_t delayTicks)
{
    cITSUICommand *cmd = FindCommand(name);
    if (cmd == nullptr) return false;
    return QueueCommand(cmd, delayTicks);
}

// 0x73e295.
bool cTSUICommandTarget::QueueCommandByNameWithParams(const cIGZString &name, uint32_t param4,
                                                      const cIGZString &stringParam, uint32_t delayTicks)
{
    cITSUICommand *cmd = FindCommand(name);
    if (cmd == nullptr) return false;
    cmd->SetParam4(param4);
    cmd->SetStringParam(stringParam);
    return QueueCommand(cmd, delayTicks);
}

// 0x73e2f7.
bool cTSUICommandTarget::QueueCommandByIndexWithParams(uint32_t index, uint32_t param4,
                                                       const cIGZString &stringParam, uint32_t delayTicks)
{
    cITSUICommand *cmd = GetCommand(index);
    if (cmd == nullptr) return false;
    cmd->SetParam4(param4);
    cmd->SetStringParam(stringParam);
    return QueueCommand(cmd, delayTicks);
}

// 0x73e3db.
bool cTSUICommandTarget::HasPendingCommandNamed(const cIGZString &name)
{
    for (const auto &entry : mPendingCommands) {
        cITSUICommand *cmd = entry.Get();
        if (cmd != nullptr && cmd->GetName()->IsEqual(name, false)) return true;
    }
    return false;
}

// 0x73e417.
bool cTSUICommandTarget::HasPendingCommandId(uint32_t commandId)
{
    for (const auto &entry : mPendingCommands) {
        cITSUICommand *cmd = entry.Get();
        if (cmd != nullptr && cmd->GetCommandId() == commandId) return true;
    }
    return false;
}

// 0x73e5b5.
void cTSUICommandTarget::UpdatePendingCommands()
{
    if (!mPendingCommands.empty()) {
        cRZAutoRefCount<cITSUICommand> front(mPendingCommands.front().Get());
        if (ProcessCommand(front.Get())) {
            mPendingCommands.pop_front();
        }
    }
}
