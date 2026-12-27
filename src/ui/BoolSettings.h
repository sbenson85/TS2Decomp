#pragma once
// The user interface's reads of the game's true / false settings.
#include "gz/cGZAny.h"
#include "gz/cIGZPropertySet.h"
#include "rz/ServiceGetters.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService

// The setting `name` into *value; false, *value left alone, when there is no settings service or no such setting.
inline bool ReadBoolSetting(const char *name, bool *value)
{
    ScopedRef service;
    AcquireSettingsService(&service);
    bool found = false;
    if (auto *const settings = static_cast<cIGZPropertySetString *>(service.mObject)) {
        gz::AnyBoolean setting(*value);
        const GZServiceString key(name);
        found = settings->GetPropertyValue(&key, &setting);
        if (found) *value = setting.mValue != 0;
    }
    service.ReleaseObject();
    return found;
}
