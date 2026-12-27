#pragma once
#include <cstdint>

class cITSUIModeObject;
class cRZHTTPMessage;
class cTSNotificationRamp;
namespace rz {
class cRZProcessMemoryInfo;
}

// Hook entry points (__thiscall, RVAs 1.18.0.187) for the destructors of real classes whose own files hook other members
// but not these. The compiler's own destructors serve our objects; an entry is reached only by an object the game's code
// destroys. A deleting destructor (slot 0, ret 4) runs the class's destructor, frees sizeof(class) with the sized operator
// delete when bit 0 of the flags is set, and returns the object.
struct DeletingDestructorAdapters {
    static cRZHTTPMessage *__fastcall DeleteHTTPMessage(cRZHTTPMessage *message, void *edx, uint32_t flags); // 0x98da4f

    static void __fastcall DestroyProcessMemoryInfo(rz::cRZProcessMemoryInfo *info); // 0x1bab4e
    static rz::cRZProcessMemoryInfo *__fastcall DeleteProcessMemoryInfo(rz::cRZProcessMemoryInfo *info, void *edx,
                                                                        uint32_t flags); // 0x1babf3

    static void __fastcall DestroyNotificationRamp(cTSNotificationRamp *ramp); // 0x7d86ef
    static cTSNotificationRamp *__fastcall DeleteNotificationRamp(cTSNotificationRamp *ramp, void *edx,
                                                                  uint32_t flags); // 0x7d86f6

    static cITSUIModeObject *__fastcall DeleteUIModeObject(cITSUIModeObject *mode, void *edx, uint32_t flags); // 0x61aa47
};
