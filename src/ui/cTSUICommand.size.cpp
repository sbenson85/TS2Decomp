#include "ui/cTSUICommand.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUICommand_vftable=??_7cTSUICommand@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUICommand_cmd_vftable=??_7cTSUICommand@@6BcITSUICommand@@@")

// 0x73c49e.
cTSUICommand::cTSUICommand() = default;

// 0x73c513 (deleting 0x73c55e).
cTSUICommand::~cTSUICommand() = default;

// 0x73c819.
cITSUICommand *__cdecl cTSUICommand::Create()
{
    return new cTSUICommand();
}

// 0x73c8aa.
bool cTSUICommand::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUICommand::kIID) {
        *out = static_cast<cITSUICommand *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

// 0x73c904 (folded across unrelated classes with cTSUICommandTarget::SetDescription; verified through our vtables, never hooked, docs/verification.md).
void cTSUICommand::SetName(const cIGZString &name)
{
    mName = name;
}

// 0x73c8ef.
void cTSUICommand::SetDescription(const cIGZString &description)
{
    mDescription = description;
}

// 0x73c90c.
void cTSUICommand::SetStringParam(const cIGZString &value)
{
    mStringParam = value;
}

// 0x73c580.
cITSUICommand *cTSUICommand::CreateSubCommand(uint32_t commandId, uint32_t param1, void *targetObject,
                                              uint32_t delayTicks, const cIGZString &name,
                                              const cIGZString &description)
{
    cRZAutoRefCount<cITSUICommand> sub;
    cIGZCOM *com = GZCOM();
    if (static_cast<uint8_t>(com->GetClassObject(kClassId, cITSUICommand::kIID, sub.AsPPVoid())) != 0) {
        sub->SetCommandId(commandId);
        sub->SetParam1(param1);
        sub->SetTargetObject(targetObject);
        sub->SetName(name);
        sub->SetDescription(description);
        sub->SetDelayTicks(delayTicks);
        mSubCommands.push_back(sub);
        return sub.Get();
    }
    return nullptr;
}

// 0x73c65f.
void cTSUICommand::AddSubCommand(cITSUICommand *command)
{
    if (command != nullptr) {
        cRZAutoRefCount<cITSUICommand> ref(command);
        mSubCommands.push_back(ref);
    }
}

// 0x73c882.
uint32_t cTSUICommand::GetSubCommandCount()
{
    return static_cast<uint32_t>(mSubCommands.size());
}

// 0x73c85f.
cITSUICommand *cTSUICommand::GetSubCommand(uint32_t index)
{
    if (index < mSubCommands.size()) return mSubCommands[index].Get();
    return nullptr;
}

// 0x73c8f7.
void cTSUICommand::SetDelayTicks(uint32_t ticks)
{
    mDelayTicks = ticks;
    mRemainingDelayTicks = ticks;
}

// 0x73c892.
bool cTSUICommand::TickDelay()
{
    if (mRemainingDelayTicks != 0) --mRemainingDelayTicks;
    return mRemainingDelayTicks == 0;
}

// 0x73c8a3.
void cTSUICommand::ResetDelay()
{
    mRemainingDelayTicks = mDelayTicks;
}

// 0x73c6c3.
bool cTSUICommand::Clone(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    cRZAutoRefCount<cITSUICommand> copy(new cTSUICommand());
    // Mirrors 0x73c6c3's null check after MSVC6 operator new.
    if (!copy) return false;

    copy->SetCategoryId(mCategoryId);
    copy->SetCommandId(mCommandId);
    copy->SetName(mName);
    copy->SetDescription(mDescription);
    copy->SetParam1(mParam1);
    copy->SetParam2(mParam2);
    copy->SetParam3(mParam3);
    copy->SetParam4(mParam4);
    copy->SetParam5(mParam5);
    copy->SetParam6(mParam6);
    copy->SetStringParam(mStringParam);
    copy->SetDelayTicks(mDelayTicks);
    copy->SetTargetObject(mTargetObject);

    for (size_t i = 0; i < mSubCommands.size(); ++i) {
        copy->AddSubCommand(mSubCommands[i].Get());
    }
    return copy->QueryInterface(riid, out);
}
