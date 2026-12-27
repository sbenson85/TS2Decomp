#include "ts/cTSMemoryDefinition.h"

#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"

namespace {

// OBJD fields (cEdithObjectDefinition's index order).
constexpr uint32_t kFieldType = 9;
constexpr uint32_t kFieldCatalogStringsId = 0x29;
constexpr int32_t kTypeMemory = 0xf;

constexpr uint32_t kCatalogResourceClass = 0xfb7e1e6c;
constexpr uint32_t kThumbnailType = 0x856ddbac;
constexpr uint32_t kThumbnailInstance = 1;

// Gives each of a pair of texts the other's when it has none of its own.
void FillFromEachOther(cRZString &male, cRZString &female)
{
    if (male.Strlen() == 0) male.mString = female.mString;
    if (female.Strlen() == 0) female.mString = male.mString;
}

} // namespace

cTSMemoryDefinition::cTSMemoryDefinition() = default;

cTSMemoryDefinition::~cTSMemoryDefinition() = default;

bool cTSMemoryDefinition::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != cITSMemoryDefinition::kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSMemoryDefinition *>(this);
    AddRef();
    return true;
}

cIGZString *cTSMemoryDefinition::GetName(bool female)
{
    return female ? &mFemaleName : &mMaleName;
}

cIGZString *cTSMemoryDefinition::GetDescription(bool female)
{
    return female ? &mFemaleDescription : &mMaleDescription;
}

bool cTSMemoryDefinition::Load(uint32_t guid)
{
    if (!TSGlobals()) return false;
    auto *const folder = As<cITSObjectFolder>(TSGlobals()->GetObjectDefTable());
    if (!folder) return false;
    const cRZAutoRefCount<cITSObjectSelector> selector(static_cast<cITSObjectSelector *>(folder->FindObject(guid)));
    if (!selector || !selector->GetDefinition()) return false;
    if (selector->GetDefinition()->GetField(kFieldType) != kTypeMemory) return false;

    mAspirationFlags = selector->GetDefinition()->GetField(0x20);
    mIsGood = selector->GetDefinition()->GetField(0x21) == 0;
    mIsBad = selector->GetDefinition()->GetField(0x21) == 1;
    selector->CopyCatalogName(&mCatalogName);
    selector->CopyCatalogText(&mCatalogText);

    cITSObjectFileRef *const file = selector->GetSourceFileRef();
    if (!file) return false;
    mThumbnailKey = {kThumbnailType, file->GetGroup(), kThumbnailInstance, 0};

    // The texts for a female subject are the string set after the male one's.
    const uint32_t maleStrings = static_cast<uint16_t>(selector->GetDefinition()->GetField(kFieldCatalogStringsId));
    cRZAutoRefCount<cITSCatalogResource> texts;
    if (static_cast<uint8_t>(
            GZCOM()->GetClassObject(kCatalogResourceClass, cITSCatalogResource::kIid, texts.AsPPVoid()))) {
        if (texts->Init(file, maleStrings, true) == 0) {
            texts->CopyName(&mMaleName);
            texts->CopyDescription(&mMaleDescription);
        }
        if (texts->Init(file, maleStrings + 1, true) == 0) {
            texts->CopyName(&mFemaleName);
            texts->CopyDescription(&mFemaleDescription);
        }
        FillFromEachOther(mMaleName, mFemaleName);
        FillFromEachOther(mMaleDescription, mFemaleDescription);
    }
    return true;
}
