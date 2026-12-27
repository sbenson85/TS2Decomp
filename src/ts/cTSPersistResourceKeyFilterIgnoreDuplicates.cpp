#include "ts/cTSPersistResourceKeyFilterIgnoreDuplicates.h"

#include <cstring>

// 0x1e1ff0
bool cTSPersistResourceKeyFilterIgnoreDuplicates::IsKeyIncluded(const uint32_t *keyWords)
{
    cGZPersistResourceKey key;
    std::memcpy(&key, keyWords, sizeof(key));
    if (mSeen.find(key) != mSeen.end()) return false;
    bool included;
    if (mMatchType) {
        included = key.type == mType && (!mMatchGroup || key.group == mGroup);
    } else if (mMatchGroup) {
        included = key.group == mGroup;
    } else {
        return false;
    }
    if (included) mSeen.insert(key);
    return included;
}
