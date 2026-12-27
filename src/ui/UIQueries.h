#pragma once
// Small questions the user interface asks: of a window's own properties and of the lot's objects. RVAs are
// 1.18.0.187.
#include <cstdint>

class cITSObject;
struct cGZPersistResourceKey;
namespace ifaces {
class cIGZWin;
}

// 0x74360a (__cdecl): the window's true / false property `id` into *value; false, *value left alone, without the window or
// the property.
bool __cdecl GetWindowFlagProperty(ifaces::cIGZWin *window, uint32_t id, bool *value);

// 0x743505 (__cdecl): the same of a property that holds a resource key, such as the key of the window's caption.
bool __cdecl GetWindowKeyProperty(ifaces::cIGZWin *window, uint32_t id, cGZPersistResourceKey *key);

// 0x54aaf0 (__cdecl, no arguments): the lot's first object that is a global simulation object (its definition says so), or
// null. The game keeps trees there that belong to no particular object, such as the tips'.
cITSObject *__cdecl FindGlobalSimulationObject();
