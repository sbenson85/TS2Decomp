#include "cas/CollectionNames.h"

#include "cas/cTSBinCatalogParts.h" // PersistSystemUncached
#include "ts/cTSStringSet.h"

namespace nTSCASCore {

namespace {
constexpr int32_t kCurrentLanguage = -1;
}

bool __cdecl GetCollectionName(cITSBinInfo *collection, cIGZString *name)
{
    if (!collection) return false;
    cRZAutoRefCount<cITSStringSet> strings;
    // GetResource answers in one byte.
    const bool found = static_cast<uint8_t>(bincat::PersistSystemUncached()->GetResource(
        &collection->GetStringSetKey().type, cITSStringSet::kIid, strings.AsPPVoid(), 0, 0));
    return found && strings->GetStringInto(name, collection->GetStringIndex() + 1u, kCurrentLanguage);
}

} // namespace nTSCASCore
