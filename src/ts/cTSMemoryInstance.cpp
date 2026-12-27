#include "ts/cTSMemoryInstance.h"

#include "game/vtable.h"
#include "rz/Singleton_20ddfb.h"
#include "simantics/TokenFinder.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectFolder.h"

namespace {

constexpr uint32_t kPersonDataAspiration = 0x2e; // the person's aspiration; MoodEntry::mMask is compared with it
constexpr int32_t kAttributeGender = 0x41;
constexpr uint16_t kFemale = 1;
constexpr int32_t kNotFound = -1;

cITSObjectFolder *ObjectFolder()
{
    return As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
}

cITSObjectSelector *FindObject(uint32_t guid)
{
    return static_cast<cITSObjectSelector *>(ObjectFolder()->FindObject(guid));
}

} // namespace

cTSMemoryInstance::cTSMemoryInstance() = default;

cTSMemoryInstance::~cTSMemoryInstance() noexcept = default;

bool cTSMemoryInstance::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSMemoryInstance::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSMemoryInstance *>(this);
    AddRef();
    return true;
}

bool cTSMemoryInstance::Init(const MoodEntry &record, cITSPerson *person)
{
    mMemoryGUID = record.mUnidentified00;
    mSubjectGUID = record.mUnidentified04;
    mAspiration = record.mMask;
    mScore = record.mScore;
    mBonus = record.mBonus;
    mUnidentified24 = record.mUnidentified14;
    switch (record.mUnidentified08) {
    case kUnidentifiedKind4:
    case kUnidentifiedKind5:
    case kUnidentifiedKind6:
        mKind = record.mUnidentified08;
        mKindUpTo2 = false;
        break;
    case kUnidentifiedKind1:
    case kUnidentifiedKind2:
        mKind = record.mUnidentified08;
        mKindUpTo2 = true;
        break;
    default:
        mKind = kUnidentifiedKind0;
        mKindUpTo2 = true;
        break;
    }
    mKindFrom4 = !mKindUpTo2;

    mPerson = person;
    mMatchesPersonData = mPerson && mAspiration != 0 &&
                         static_cast<int32_t>(mAspiration) ==
                             static_cast<int16_t>(mPerson->GetPersonData(kPersonDataAspiration, 1));
    if (TSGlobals() && ObjectFolder()) {
        mMemoryObject = FindObject(mMemoryGUID);
        mSubject = FindObject(mSubjectGUID);
    }
    return true;
}

void cTSMemoryInstance::SetDefinition(cITSMemoryDefinition *definition)
{
    mDefinition = definition;
    if (!mDefinition) return;
    static_cast<cIGZString &>(mName) = *mDefinition->GetName(false);
    static_cast<cIGZString &>(mDescription) = *mDefinition->GetDescription(false);
    if (mSubject && mSubject->IsPortalType()) {
        if (auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager())) {
            const uint32_t subject = static_cast<uint32_t>(mSubject->GetGUID());
            if (auto *const neighbor = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(subject))) {
                const bool female = neighbor->GetAttribute(kAttributeGender) == kFemale;
                static_cast<cIGZString &>(mName) = *mDefinition->GetName(female);
                static_cast<cIGZString &>(mDescription) = *mDefinition->GetDescription(female);
            }
        }
    }
    ExpandText(mName);
    ExpandText(mDescription);
}

void cTSMemoryInstance::ExpandText(cRZString &text) const
{
    // Each search starts one character after the last replacement began, so a token at the very start of an inserted text is
    // left alone and one further in is expanded.
    int32_t length = 0;
    if (mSubject) {
        for (int32_t at = 0; (at = FindToken(text.mString, "$Subject", at, &length, nullptr, nullptr)) != kNotFound; ++at) {
            cRZString name;
            mSubject->CopyCatalogName(&name);
            text.mString.replace(at, length, name.ToChar());
        }
    }
    if (mMemoryObject && mMemoryObject->GetBehavior()) {
        int32_t table = 0, index = 0;
        for (int32_t at = 0; (at = FindToken(text.mString, "$Constant", at, &length, &table, &index)) != kNotFound; ++at) {
            cRZAutoRefCount<cITSBehaviorConstants> constants;
            const uint32_t found = mMemoryObject->GetBehavior()->GetConstants(static_cast<uint32_t>(table),
                                                                             cITSBehaviorConstants::kIid, constants.AsPPVoid());
            if (static_cast<uint8_t>(found) && index >= 0 && index < static_cast<int32_t>(constants->GetCount())) {
                cRZString number;
                number.Sprintf("%d", constants->GetConstant(index));
                text.mString.replace(at, length, number.ToChar());
            }
        }
    }
}
