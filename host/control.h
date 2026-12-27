#pragma once
#include <cstdint>
#include <string>

// Starts the test-control worker (host/control.cpp): commands appended to <directory>ts2control.txt
// run on the game's main thread.
void StartControl(const std::wstring &directory);
// The message that hands the main thread a command (WM_APP + 0x3a7, posted to the game's window as each command line
// is read, so at a real-time moment; the frame clock leaves it out of its input digest).
constexpr uint32_t kControlMessage = 0x8000 + 0x3a7;

// The x87 control word probe (host/control_x87probe.cpp): with TS2HOST_X87PROBE set, "x87probe: " log lines with the
// control word of the game's threads at start-up, per tick on the main thread, per second on every thread and at the
// entry of a few hooked replacements. StartX87Probe after the hooks are in; X87ProbeOnFrame at each framework tick.
void StartX87Probe(uintptr_t imageBase, uint32_t imageSize);
void X87ProbeOnFrame(uint32_t frame);

// Seed control (host/control_seed.cpp): with TS2HOST_SEED set, clock seeds (-1) passed to the game's
// generators are replaced by a fixed sequence. Call after the hooks are installed.
void StartSeedControl();

// Logs the draw counts (TS2HOST_DRAWS, host/control_seed.cpp) that changed since the last call.
void LogDraws();

// Clock census (host/control_clocks.cpp): the first call starts counting the game's clock reads by
// caller; later calls log the counts that changed since the previous call.
void LogClocks();

// Framework ticks counted so far (host/control.cpp).
uint32_t ControlFrame();

// Frame clock (host/control_frameclock.cpp): with TS2HOST_FRAMECLOCK set, the game's clocks tell time by the framework
// tick. Start it before the image's entry point, after the hooks, traps and fault log; the frame counter reports each
// tick; "frameclock" (control command) logs its state.
void StartFrameClock(uintptr_t imageBase);
void FrameClockOnFrame(uint32_t frame);
void LogFrameClock();

// Device call log (host/control_devlog.cpp): with TS2HOST_DEVLOG set, the image's Direct3DCreate9 import is a wrapper
// that logs the device's calls per frame to <directory>ts2devlog.txt. ConfigureDeviceLog before mapping the image;
// DeviceLogImport is asked by the import resolver; DeviceLogCommand runs the "devlog" control command.
void ConfigureDeviceLog(const std::wstring &directory);
void *DeviceLogImport(const char *dll, const char *function);
void DeviceLogCommand(const char *arguments);
// A line of its own in ts2devlog.txt (the frame clock's per-tick "clk" lines); nothing when the log is off.
void DeviceLogNote(const char *line);

// Window tree (host/control_wintree.cpp, the "wintree" control command): appends the game's window tree under the
// focused window's root to <directory>ts2wintree.txt, headed "wintree <frame> <label>".
void WinTree(const std::wstring &directory, const char *label);
// The game's top window (the root above the focused window, as WinTree starts), or null; and whether a chain of visible
// windows with these ids hangs below it (wintree::VisiblePath). Only reads. Main thread.
void *GameTopWindow();
bool GameWindowPathVisible(void *top, const uint32_t *ids, size_t count);
// Through the game image's or our module's RTTI (only reads, guarded): whether `object` is a window's cIGZWin face;
// its class name ("cGZWinBtn"; "?" if unknown); and the face of the complete object for the base class with this
// decorated name (".?AVcIGZWinBtn@@"), or null when the class has no such non-virtual base.
bool GameIsWindow(const void *object);
std::string GameWindowClass(const void *object);
void *GameFaceOf(void *object, const char *decorated);
// A window's caption (the text the wintree dump shows; empty when it has none). Only reads, guarded.
std::string GameWindowCaption(const void *object);

// The game window's client size (host/control.cpp); false before the window is found.
bool ControlClientSize(int *width, int *height);

// Window commands (host/control_ui.cpp): findwin, clickwin, press, buttons, whenwin, whengone, whenmodal, modal,
// dismiss. UiCommand returns false when the command isn't one of these; UiOnFrame at each framework tick runs the
// waits that are due through `run`.
bool UiCommand(const std::string &command, void (*run)(const std::string &command));
void UiOnFrame(uint32_t frame, void (*run)(const std::string &command));

// Neighbourhood camera commands (host/control_camera.cpp): "camera", "camera set ...", "camera snap", "camera pin",
// "camera unpin". CameraOnFrame at each framework tick re-applies a pin.
bool CameraCommand(const std::string &command);
void CameraOnFrame(uint32_t frame);

// Load-finished states (host/control_loadstate.cpp, host/shared/loadstate.h): "whenstate <menu|hood|lot> <command>"
// runs <command> once that state is reached and loading is over; "state" logs what is observed now. LoadStateOnFrame at
// each framework tick (after the frame count); LoadStateCommand returns false when the command isn't one of these.
// The fast-present option (TS2HOST_PRESENT_EVERY, read by StartLoadState) is applied from LoadStateOnFrame as soon as
// the Direct3D device exists.
void StartLoadState();
void LoadStateOnFrame(uint32_t frame, void (*run)(const std::string &command));
bool LoadStateCommand(const std::string &command);

// System services (host/control_services.cpp, the "services" control command): appends every service the framework
// holds (id, priority, tick/idle, class, each face's vtable and its image slots) to <directory>ts2services.txt, headed
// "services <frame> <label> framework=<class> <vtable>", and logs the summary line.
void Services(const std::wstring &directory, const char *label);

// SimAntics primitive trace (host/control_simtrace.cpp): traces the next `count` primitives into
// <directory>simtrace.txt.
void SimTrace(const std::wstring &directory, uint32_t count);

// Simulator frames: framework ticks in which at least one primitive ran, counted once the counter is
// started (it installs the trace's call-site patches, without tracing). Lot loading runs its stages'
// primitives at ticks that shift by a frame or two between runs; counted in simulator frames they
// line up (host/control_simtrace.cpp, "aftersimframes" in host/control.cpp).
bool StartSimFrameCounter();
uint32_t SimFrames();

// Sampling profiler (host/control_profile.cpp, host/shared/profiler.h; tools/profile.py): with TS2HOST_PROFILE set, a
// sampler thread records the game threads' call stacks every TS2HOST_PROFILE_MS (default 2) into
// ts2profile-<start>-<pid>.txt beside the host (or in TS2HOST_PROFILE_DIR). ProfileImport is asked by the import resolver
// (the image's ExitProcess, so the file is written a last time at exit); StartProfiler before the image's entry point,
// on the main thread; ProfileMark at each "mark" control command and when the control worker finds the game's window
// (a new phase each).
void *ProfileImport(const char *dll, const char *function);
void StartProfiler(uintptr_t imageBase, uint32_t imageSize, const std::wstring &directory);
void ProfileMark(const char *name);
