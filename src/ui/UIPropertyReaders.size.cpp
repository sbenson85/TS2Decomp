#include "ui/UIPropertyReaders.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/cIGZVariant.h"
#include "rz/cRZString.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstring>

// 0x743590
bool __cdecl GetWindowTextProperty(ifaces::cIGZWin *window, uint32_t id, cIGZString &value)
{
    if (!window) return false;
    cRZAutoRefCount<cIGZVariant> property;
    return window->GetProperty(id, property.AsPPVoid()) && property->GetValString(value, 0, ' ');
}

// 0x744ae3
bool GetTextProperty(const cTSUIPropertyTable &table, const char *key, cIGZString &value)
{
    if (!key) return false;
    const auto entry = table.mProperties.find(key);
    if (entry == table.mProperties.end()) return false;
    value = entry->second;
    return true;
}

// 0x744b39
bool GetFlagProperty(const cTSUIPropertyTable &table, const char *key, bool &value)
{
    const char *const text = table.GetText(key);
    if (!text) return false;
    value = _stricmp(text, "true") == 0;
    return true;
}
