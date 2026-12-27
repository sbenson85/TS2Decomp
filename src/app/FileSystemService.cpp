#include "app/FileSystemService.h"

#include "gz/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h"

ScopedRef *ScopedRef::AcquireFileSystemRef()
{
    mObject = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(cGZFileSystem::kServiceId, cIGZFileSystem::kIid, &mObject);
    return this;
}

cIGZFileSystem *__cdecl CachedFileSystem()
{
    if (!ts2_rva_10f51c4) {
        ScopedRef service;
        service.AcquireFileSystemRef();
        ts2_rva_10f51c4 = static_cast<cIGZFileSystem *>(service.mObject);
        service.ReleaseObject();
    }
    return ts2_rva_10f51c4;
}
