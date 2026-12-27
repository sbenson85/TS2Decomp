#pragma once
// The UI modes (lane 261220c): what the main toolbar's mode switch (cTSMainToolbar slot 25, 0x621006) builds and deletes as
// the player moves between live, build, buy, the neighbourhood view and the rest. Each mode is an object whose constructor
// sets up the environment the mode wants (the pause counter, the user tool handler's tools, the floor grid, a message to
// the rest of the UI) and whose destructor takes it all down again. Every mode vtable has one slot, the deleting
// destructor, over cITSUIModeObject's (0xde1f84). RVAs are 1.18.0.187.
//
// Standalone shape: every mode constructor is hooked, so objects the switch builds carry our vtables. Album's
// constructor is inline in the switch (`new 8`, the vtable 0xde1f9c, the pause hold), so Album objects keep the game's
// vtable and only its deleting destructor 0x61aaa8 is hooked.
#include "gz/cGZAny.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ui/cTSUserToolHandler.h"

#include <cstddef>
#include <cstdint>

// cITSUIModeObject (0xde1f84): the modes' base. Nothing but the destructor.
class cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1f84;
    virtual ~cITSUIModeObject() = default; // slot 0
};

// 0x61942b (the constructor, 23 bytes) and the destructor the modes inline: the toolbar's pause counter held up for as long
// as the mode lives.
class cTSUIModePauseHold {
public:
    cTSUIModePauseHold();
    ~cTSUIModePauseHold();
};

// 0x620f67 (__cdecl): the build mode's floor display (the grid, the floors' thickness over every level the world has, the
// terrain's collision) switched on or off.
void SetBuildModeDisplay(bool on);

// What Build and Buy keep at +4: the tool class they put on the user tool handler (0 when none).
class cTSUIModeToolHolder : public cITSUIModeObject {
public:
    // 0x62056c (shared by Build's and Buy's destructors): the class taken off every key it was put on, and the
    // handler's tool 0x69518882 on key 0x4000000, then forgotten.
    void ReleaseTool();
    // 0x61b75f: the previous class released, then `toolClass` registered on every key with the views the build and buy
    // modes show, and the tool 0x69518882 on key 0x4000000.
    void SelectTool(uint32_t toolClass, cIGZUnknown *argument);

protected:
    uint32_t mToolClass = 0; // +4
};

// Build (0x619442 / 0x61a29d, vtable 0xde1fa4, 0xc bytes).
class cTSUIModeBuild : public cTSUIModeToolHolder {
public:
    static constexpr uint32_t kVTable = 0xde1fa4;
    static constexpr uint32_t kSize = 0xc;
    cTSUIModeBuild();
    ~cTSUIModeBuild() override;
    // 0x61b61e: the same as SelectTool above, on the keys with Control and Alt too and with the build mode's views.
    void SelectTool(uint32_t toolClass, cIGZUnknown *argument);

private:
    cTSUIModePauseHold mPause; // +8
};

// Buy (0x6194e1 / 0x61a2cb, vtable 0xde1fac, 0xc bytes).
class cTSUIModeBuy : public cTSUIModeToolHolder {
public:
    static constexpr uint32_t kVTable = 0xde1fac;
    static constexpr uint32_t kSize = 0xc;
    cTSUIModeBuy();
    ~cTSUIModeBuy() override;

private:
    cTSUIModePauseHold mPause; // +8
};

// Reward (0x619f86 / 0x61a9f2, vtable 0xde1fb4, 0xc bytes): the buy mode's tools without the 0x5000000 keys.
class cTSUIModeReward : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fb4;
    static constexpr uint32_t kSize = 0xc;
    cTSUIModeReward();
    ~cTSUIModeReward() override;
    // 0x620643 / 0x61b843: the same as the build and buy pair for this mode's keys.
    void ReleaseTool();
    void SelectTool(uint32_t toolClass, cIGZUnknown *argument);

private:
    uint32_t mToolClass = 0;   // +4
    cTSUIModePauseHold mPause; // +8
};

// Options (0x619e26 / 0x61a919, vtable 0xde1fbc, 8 bytes).
class cTSUIModeOptions : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fbc;
    static constexpr uint32_t kSize = 8;
    cTSUIModeOptions();
    ~cTSUIModeOptions() override;

private:
    cTSUIModePauseHold mPause; // +4
};

// Neighborhood (0x619c09 / 0x61a796, vtable 0xde1fc4, 8 bytes; the constructor serves two switch cases).
class cTSUIModeNeighborhood : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fc4;
    static constexpr uint32_t kSize = 8;
    cTSUIModeNeighborhood();
    ~cTSUIModeNeighborhood() override;

private:
    cTSUIModePauseHold mPause; // +4
};

// Album (0x61a27c, vtable 0xde1f9c, 8 bytes): no constructor of its own (the switch builds it inline).
class cTSUIModeAlbum : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1f9c;
    static constexpr uint32_t kSize = 8;
    cTSUIModeAlbum() = default;
    ~cTSUIModeAlbum() override = default;

private:
    cTSUIModePauseHold mPause; // +4
};

// Painting (0x619ee4 / 0x61a962, vtable 0xde1fd4, 4 bytes): tells the rest of the UI it is on and off.
class cTSUIModePainting : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fd4;
    static constexpr uint32_t kSize = 4;
    cTSUIModePainting();
    ~cTSUIModePainting() override;
};

// CAS (0x6195a1 / 0x61a2f9, vtable 0xde1f94, 8 bytes): hosts the sim editor window inside the main window.
class cTSUIModeCAS : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1f94;
    static constexpr uint32_t kSize = 8;
    cTSUIModeCAS();
    ~cTSUIModeCAS() override;

private:
    friend struct cTSUIModeLayout;
    cIGZUnknown *mSimEditor = nullptr; // +4 (cTSUISimEditor, class 0x6bb9232a / iid 0x4bb92320)
};

// Live (0x619a89 / 0x61a67f, vtable 0xde1f8c, 4 bytes): registers live-mode tools, switches to the "Live" camera and
// enables the action queue.
class cTSUIModeLive : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1f8c;
    static constexpr uint32_t kSize = 4;
    cTSUIModeLive();
    ~cTSUIModeLive() override;
};

// None (0x619c9d / 0x61a817, vtable 0xde1fdc, 0x10 bytes): hides UI notifications, objects and live PIP while active.
class cTSUIModeNone : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fdc;
    static constexpr uint32_t kSize = 0x10;
    cTSUIModeNone();
    ~cTSUIModeNone() override;

private:
    friend struct cTSUIModeLayout;
    bool mSavedObjectsHidden = false; // +4
    gz::AnyBoolean mSavedLivePIP{0};  // +8
};

// Cinematic (0x619778 / 0x61a3d9, vtable 0xde1fcc, 0x34 bytes): switches to the "Animated" camera, hides UI/objects,
// disables live PIP, forces game speed 2 unpaused and hides the cursor, restoring them on exit.
class cTSUIModeCinematic : public cITSUIModeObject {
public:
    static constexpr uint32_t kVTable = 0xde1fcc;
    static constexpr uint32_t kSize = 0x34;
    cTSUIModeCinematic();
    ~cTSUIModeCinematic() override;

private:
    friend struct cTSUIModeLayout;
    cRZString mSavedCameraName;       // +4
    int32_t mSavedSpeed = 0;          // +0x24
    bool mSavedPaused = false;        // +0x28
    bool mSavedObjectsHidden = false; // +0x29
    gz::AnyBoolean mSavedLivePIP{0};  // +0x2c
};

struct cTSUIModeLayout {
    static cIGZUnknown *SimEditor(const cTSUIModeCAS &mode) { return mode.mSimEditor; }
    static bool ObjectsHidden(const cTSUIModeNone &mode) { return mode.mSavedObjectsHidden; }
    static const gz::AnyBoolean &LivePIP(const cTSUIModeNone &mode) { return mode.mSavedLivePIP; }
    static const cRZString &CameraName(const cTSUIModeCinematic &mode) { return mode.mSavedCameraName; }
    static int32_t Speed(const cTSUIModeCinematic &mode) { return mode.mSavedSpeed; }
    static bool Paused(const cTSUIModeCinematic &mode) { return mode.mSavedPaused; }
    static bool ObjectsHidden(const cTSUIModeCinematic &mode) { return mode.mSavedObjectsHidden; }
    static const gz::AnyBoolean &LivePIP(const cTSUIModeCinematic &mode) { return mode.mSavedLivePIP; }

    static_assert(offsetof(cTSUIModeCAS, mSimEditor) == 4, "cTSUIModeCAS::mSimEditor");
    static_assert(offsetof(cTSUIModeNone, mSavedObjectsHidden) == 4, "cTSUIModeNone::mSavedObjectsHidden");
    static_assert(offsetof(cTSUIModeNone, mSavedLivePIP) == 8, "cTSUIModeNone::mSavedLivePIP");
    static_assert(offsetof(cTSUIModeCinematic, mSavedCameraName) == 4, "cTSUIModeCinematic::mSavedCameraName");
    static_assert(offsetof(cTSUIModeCinematic, mSavedSpeed) == 0x24, "cTSUIModeCinematic::mSavedSpeed");
    static_assert(offsetof(cTSUIModeCinematic, mSavedPaused) == 0x28, "cTSUIModeCinematic::mSavedPaused");
    static_assert(offsetof(cTSUIModeCinematic, mSavedObjectsHidden) == 0x29, "cTSUIModeCinematic::mSavedObjectsHidden");
    static_assert(offsetof(cTSUIModeCinematic, mSavedLivePIP) == 0x2c, "cTSUIModeCinematic::mSavedLivePIP");
};

static_assert(sizeof(cITSUIModeObject) == 4 && sizeof(cTSUIModePainting) == cTSUIModePainting::kSize, "layout");
static_assert(sizeof(cTSUIModeBuild) == cTSUIModeBuild::kSize && sizeof(cTSUIModeBuy) == cTSUIModeBuy::kSize &&
                  sizeof(cTSUIModeReward) == cTSUIModeReward::kSize,
              "layout: the size the switch allocates");
static_assert(sizeof(cTSUIModeOptions) == 8 && sizeof(cTSUIModeNeighborhood) == 8 && sizeof(cTSUIModeAlbum) == 8,
              "layout");
static_assert(sizeof(cTSUIModeCAS) == cTSUIModeCAS::kSize, "cTSUIModeCAS size");
static_assert(sizeof(cTSUIModeLive) == cTSUIModeLive::kSize, "cTSUIModeLive size");
static_assert(sizeof(cTSUIModeNone) == cTSUIModeNone::kSize, "cTSUIModeNone size");
static_assert(sizeof(cTSUIModeCinematic) == cTSUIModeCinematic::kSize, "cTSUIModeCinematic size");

// The hook adapters (__fastcall, the original's `this` in ecx).
struct cTSUIModeAdapters {
    static cTSUIModePauseHold *__fastcall ConstructPauseHold(void *memory);
    static void __cdecl SetBuildModeDisplay(bool on);
    static cTSUIModeBuild *__fastcall ConstructBuild(void *memory);
    static cTSUIModeBuy *__fastcall ConstructBuy(void *memory);
    static cTSUIModeReward *__fastcall ConstructReward(void *memory);
    static cTSUIModeOptions *__fastcall ConstructOptions(void *memory);
    static cTSUIModeNeighborhood *__fastcall ConstructNeighborhood(void *memory);
    static cTSUIModePainting *__fastcall ConstructPainting(void *memory);
    static cTSUIModeCAS *__fastcall ConstructCAS(void *memory);
    static cTSUIModeLive *__fastcall ConstructLive(void *memory);
    static cTSUIModeNone *__fastcall ConstructNone(void *memory);
    static cTSUIModeCinematic *__fastcall ConstructCinematic(void *memory);
    static void __fastcall ReleaseTool(cTSUIModeToolHolder *mode);
    static void __fastcall SelectTool(cTSUIModeToolHolder *mode, void *edx, uint32_t toolClass, cIGZUnknown *argument);
    static void __fastcall SelectBuildTool(cTSUIModeBuild *mode, void *edx, uint32_t toolClass, cIGZUnknown *argument);
    static void __fastcall ReleaseRewardTool(cTSUIModeReward *mode);
    static void __fastcall SelectRewardTool(cTSUIModeReward *mode, void *edx, uint32_t toolClass, cIGZUnknown *argument);
    // 0x61aaa8: Album's deleting destructor (Album objects carry the game's vtable).
    static cTSUIModeAlbum *__fastcall DeleteAlbum(cTSUIModeAlbum *mode, void *edx, uint32_t flags);
};

// Our vtables as link-time constants (cTSUIMode.size.cpp, /alternatename): a test names them without building an object.
struct OwnedVTable;
extern "C" const OwnedVTable ts2_cITSUIModeObject_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeBuild_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeBuy_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeReward_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeOptions_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeNeighborhood_vftable;
extern "C" const OwnedVTable ts2_cTSUIModePainting_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeCAS_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeLive_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeNone_vftable;
extern "C" const OwnedVTable ts2_cTSUIModeCinematic_vftable;
