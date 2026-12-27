// Hook entry points for destructors of real classes (src/misc/DeletingDestructors.h). Built for size, as the originals are.
#include "misc/DeletingDestructors.h"

#include "rz/cRZHTTPMessage.h"
#include "rz/cRZProcessMemoryInfo.h"
#include "ui/cTSUIMode.h"
#include "ui/cTSWinNotification.h"

#include <new>

cRZHTTPMessage *__fastcall DeletingDestructorAdapters::DeleteHTTPMessage(cRZHTTPMessage *message, void *, uint32_t flags)
{
    cRZHTTPMessageAdapters::Destruct(message, nullptr);
    if (flags & 1) ::operator delete(message, sizeof(cRZHTTPMessage));
    return message;
}

void __fastcall DeletingDestructorAdapters::DestroyProcessMemoryInfo(rz::cRZProcessMemoryInfo *info)
{
    info->rz::cRZProcessMemoryInfo::~cRZProcessMemoryInfo();
}

rz::cRZProcessMemoryInfo *__fastcall DeletingDestructorAdapters::DeleteProcessMemoryInfo(rz::cRZProcessMemoryInfo *info,
                                                                                         void *, uint32_t flags)
{
    info->rz::cRZProcessMemoryInfo::~cRZProcessMemoryInfo();
    if (flags & 1) ::operator delete(info, sizeof(rz::cRZProcessMemoryInfo));
    return info;
}

void __fastcall DeletingDestructorAdapters::DestroyNotificationRamp(cTSNotificationRamp *ramp)
{
    ramp->cTSNotificationRamp::~cTSNotificationRamp();
}

cTSNotificationRamp *__fastcall DeletingDestructorAdapters::DeleteNotificationRamp(cTSNotificationRamp *ramp, void *,
                                                                                   uint32_t flags)
{
    ramp->cTSNotificationRamp::~cTSNotificationRamp();
    if (flags & 1) ::operator delete(ramp, sizeof(cTSNotificationRamp));
    return ramp;
}

cITSUIModeObject *__fastcall DeletingDestructorAdapters::DeleteUIModeObject(cITSUIModeObject *mode, void *, uint32_t flags)
{
    mode->cITSUIModeObject::~cITSUIModeObject();
    if (flags & 1) ::operator delete(mode, sizeof(cITSUIModeObject));
    return mode;
}
