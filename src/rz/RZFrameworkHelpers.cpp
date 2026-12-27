#include "rz/RZFrameworkHelpers.h"

#include "game/game.h"
#include "gz/cIGZUnknown.h"

RZUnknownSlot *RZUnknownSlot::Assign(void *object)
{
    void *old = mObject;
    if (object != old) {
        if (object) static_cast<cIGZUnknown *>(object)->AddRef();
        mObject = object;
        if (old) static_cast<cIGZUnknown *>(old)->Release();
    }
    return this;
}

bool RZUnknownQueryInterface::QueryInterfaceUnknown(uint32_t riid, void **ppv)
{
    if (riid != 1) return false;
    *ppv = this;
    reinterpret_cast<cIGZUnknown *>(this)->AddRef(); // this is the object's cIGZUnknown face
    return true;
}

RZStringSlot *RZStringSlot::Assign(const std::string &other)
{
    mString = other;
    return this;
}

uint32_t RZEnclosedFields::GetDwordMinus12() const
{
    return *reinterpret_cast<const uint32_t *>(reinterpret_cast<const char *>(this) - 12);
}

uint8_t RZEnclosedFields::GetByteMinus8() const
{
    return *(reinterpret_cast<const uint8_t *>(this) - 8);
}
