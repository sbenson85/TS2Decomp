#pragma once
// What the game's own code does with the graphic system's current device, on top of the getters of gz/GraphicServices.h.
// RVAs are 1.18.0.187.

namespace nGZGraphic4 {

// 0x18b080 (__cdecl): switches the game between a window with a caption and one without that covers the screen; the main
// window procedure does it for the player's command. The current device moves to the monitor the window is on now, and
// always goes back to the desktop's display mode. False without a device that is ready, or when the device refuses the new
// settings; it then gets its old ones back.
bool __cdecl ToggleWindowCaption();

} // namespace nGZGraphic4
