#include "gz/cGZPersistResourceKeyFilterByTypes.h"

const void *cGZPersistResourceKeyFilterByTypes::OwnVTable()
{
    const cGZPersistResourceKeyFilterByTypes filter{};
    const void *const face = &filter;
    return *static_cast<const void *const *>(face);
}

void cGZPersistResourceKeyFilterByTypes::AddType(const uint32_t &type)
{
    mTypes.insert(type);
}

bool cGZPersistResourceKeyFilterByTypes::IsKeyIncluded(const uint32_t *key)
{
    return mTypes.find(key[0]) != mTypes.end();
}
