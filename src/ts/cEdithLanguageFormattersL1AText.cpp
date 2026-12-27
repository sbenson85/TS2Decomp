#include "ts/cEdithLanguageFormattersL1AText.h"

#include "ifaces/GscObjectDefTable.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/cTSBehavior.h"
#include "ts/cEdithLanguage.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"

#include <cstdarg>

namespace edith {

void NodeText::AppendFormat(const char *format, ...)
{
    cRZString part;
    va_list args;
    va_start(args, format);
    part.SprintfVaList(format, args);
    va_end(args);
    mText.Append(part);
}

void NodeText::NameOperand(uint32_t owner, uint32_t index, cIGZString &name)
{
    mLanguage.DescribeOperand(mObject->GetBehavior(), owner, index, &name, mTreeId, false);
}

void NodeText::AppendEventTree(uint8_t scope, uint16_t treeId)
{
    *this += scope == 0 ? "Private" : scope == 1 ? "SemiGlobal" : "Global";
    *this += " Event Tree: ";
    if (!treeId) {
        *this += "No Event Tree";
        return;
    }
    cRZString name;
    mObject->GetBehavior()->GetTreeName(treeId, &name);
    *this += name;
}

void FindName(uint16_t set, uint32_t value, uint32_t group, cRZString &name) { name.Copy(SetString(set, value, group).Text()); }

void FindPrivateName(uint16_t set, uint32_t value, cITSObjectSelector *object, cRZString &name)
{
    FindName(set, value, object->GetBehavior()->GetPrivateGroup(), name);
}

bool FindSemiGlobalName(uint16_t set, uint32_t value, cITSObjectSelector *object, cRZString &name)
{
    cITSObjectFileRef *const semiGlobals = object->GetFileRef();
    if (!semiGlobals) return false;
    FindName(set, value, semiGlobals->GetGroup(), name);
    return true;
}

void FindAnimationName(ObjectStringSet list, uint32_t animation, cITSObjectSelector *object, cRZString &name)
{
    FindPrivateName(list, animation, object, name);
    if (!name.IsEmpty()) return;
    FindSemiGlobalName(list, animation, object, name);
    if (name.IsEmpty()) name = "???";
    else name.Insert(0, cRZString("S: "));
}

cITSObjectSelector *FindObjectType(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(guid));
}

void AppendObjectType(NodeText &text, uint32_t guid)
{
    if (cITSObjectSelector *const type = FindObjectType(guid)) text += type->GetNameText();
    else text.AppendFormat("unknown[%08lX]", guid);
}

} // namespace edith
