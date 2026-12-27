#pragma once
// What the sound caches and creators of lane 261225zr share.
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/ServiceGetters.h"

using ResourceManagerRef = cRZAutoRefCount<cIGZPersistResourceManager>;

// The persist resource manager, counted, or null without a framework (0x20db69).
inline ResourceManagerRef QueryResourceManager()
{
    ResourceManagerRef resources;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kPersistResourceManagerService, kPersistResourceManagerIid, resources.AsPPVoid());
    return resources;
}
