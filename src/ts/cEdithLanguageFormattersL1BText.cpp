#include "ts/cEdithLanguageFormattersL1BText.h"

#include "rz/Singleton_20ddfb.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguage.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ifaces/GscObjectDefTable.h"

#include <cstdarg>

namespace edith {

NodeDescription::NodeDescription(cEdithLanguage &language, cITSObjectSelector *object, const cIGZString &out, uint32_t treeId)
    : mLanguage(language), mObject(object), mTreeId(treeId), mText(out)
{
}

NodeDescription &NodeDescription::operator<<(const char *words)
{
    mText += words;
    return *this;
}

NodeDescription &NodeDescription::operator<<(const cRZString &words)
{
    mText.Append(words);
    return *this;
}

NodeDescription &NodeDescription::Format(const char *format, ...)
{
    cRZString words;
    va_list args;
    va_start(args, format);
    words.SprintfVaList(format, args);
    va_end(args);
    return *this << words;
}

NodeDescription &NodeDescription::Value(StringSet set, uint32_t value)
{
    AppendValueName(mText, set, value);
    return *this;
}

NodeDescription &NodeDescription::Variable(uint32_t owner, uint16_t index)
{
    mLanguage.DescribeOperand(mObject->GetBehavior(), owner, index, &mText, mTreeId, false);
    return *this;
}

NodeDescription &NodeDescription::PackedVariable(const XPrimParam &param, uint32_t offset)
{
    return Variable(param.Byte(offset), param.Word(offset + 1));
}

NodeDescription &NodeDescription::EventTree(uint8_t scope, uint16_t eventTreeId)
{
    *this << (scope == 0 ? "Private" : scope == 1 ? "SemiGlobal" : "Global") << " Event Tree: ";
    if (!eventTreeId) return *this << "No Event Tree";
    cRZString name;
    mObject->GetBehavior()->GetTreeName(eventTreeId, &name);
    return *this << name;
}

NodeDescription &NodeDescription::Definition(uint32_t guid)
{
    auto *const definition = static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
    if (!definition) return Format("unknown[%08lX]", static_cast<unsigned long>(guid));
    return *this << definition->GetNameText();
}

uint32_t NodeDescription::FindSetGroup(SetHolder holder) const
{
    constexpr uint32_t kGlobalObjects = 0x7fd46cd0;
    switch (holder) {
    case SetHolder::kGlobal: return kGlobalObjects;
    case SetHolder::kSemiGlobal: {
        cITSObjectFileRef *const semiGlobals = mObject->GetFileRef();
        return semiGlobals ? semiGlobals->GetGroup() : 0;
    }
    default: return mObject->GetBehavior()->GetPrivateGroup();
    }
}

} // namespace edith
