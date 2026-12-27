#pragma once
// cTSAudioListener (lane KH): the audio listener service (class 0x6b8d3d09, interface 0x4b8d3d02, service id 0x2ba80390,
// priority 0). 0x120 bytes, /O1 (the module is built for size).
//
// Every tick it places the listener: the active object's cell (the app's slot 26, its slot 39) as a world position, kept
// inside the screen margins (the 0x10cc414..0x10cc420 percentages of the view's size, else the primary point), and moves
// two smoothed points towards their targets (the primary, +0x60, and the secondary, +0x8c; the step 0x98ba40). Then it
// sends the listener event (0x0b8d81d5) to the sound renderer and posts a message of that id. The tuning comes from a
// property-set resource (+0x110). The world update before that (0x211dce, with 0x211ece / 0x21253b, about 4 KB) is the
// original's.
//
// Faces (RTTI order): +0 cITSAudioListener (vtable 0xda8454, 14 slots), +4 cIGZSystemService (0xda8490), +8
// cIGZMessageTarget2 (0xda84c8), +0xc cITSCheatSystem::cCheatCommand (0xda84dc, 12 slots: the "plerp" / "slerp" cheat).
//
// Standalone shape (docs/standalone-shape.md): the factory 0x211065 (the audio COM director registers it for class
// 0x6b8d3d09) is hooked to Create; the constructor 0x210b4d is called only by it, and the vtables are referenced only by the
// constructor and the destructor 0x210d39 (reached only through the deleting destructor 0x210e12 and its +0xc thunk
// 0x210e0a), so every listener carries ours and the slots need no adapters.
#include "audio/cTSAudioResourceManager.h" // AudioRef
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZSystemService.h"
#include "gz/cIGZUnknown.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZCriticalSection.h"
#include "rz/cRZStopwatch.h"
#include "ts/cCheatCommand.h"

#include <cstddef>
#include <cstdint>

class cITSCameraSmoothSims1Controller;

// Owned statics (defined in standalone/owned_statics.cpp for image-free builds).
TS2_OWNED_STATIC(uint32_t, 10cc414); // screen margin left (percent)
TS2_OWNED_STATIC(uint32_t, 10cc418); // screen margin top (percent)
TS2_OWNED_STATIC(uint32_t, 10cc41c); // screen margin right (percent)
TS2_OWNED_STATIC(uint32_t, 10cc420); // screen margin bottom (percent)
TS2_OWNED_STATIC(uint32_t, 10cc428); // "Listener" tuning key lo (XC slot 115)
TS2_OWNED_STATIC(uint32_t, 10cc42c); // "Listener" tuning key hi (XC slot 115)
TS2_OWNED_STATIC(float, 10cc430)[3]; // initial last camera position
TS2_OWNED_STATIC(float, ff394c)[3];  // default forward vector {0, 1, 0}
TS2_OWNED_STATIC(float, ff3958)[3];  // default up vector {0, 0, 1}
TS2_OWNED_STATIC(const char *, ff5f10); // audio log channel ("TSAudio")

// cITSAudioListener (iid 0x4b8d3d02). Slots 3 and 4 are also cIGZSystemService's Init / Shutdown (the +4 face's slots 8 / 9
// are the thunks 0x2113ca / 0x211d9b). The getters copy under the lock; the points are 3 floats.
class cITSAudioListener : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4b8d3d02;
    virtual bool Init() = 0;                                         // 3 (0x2112ee)
    virtual bool Shutdown() = 0;                                     // 4 (0x211d4d)
    virtual void GetFocusPos(float *out) = 0;                        // 5 (0x2111dc): +0x54
    virtual bool GetPrimary(float *out) = 0;                         // 6 (0x211132): the primary point
    virtual bool GetPrimaryAndForward(float *point, float *fwd) = 0; // 7 (0x211183): primary point, +0x3c
    virtual bool GetSecondary(float *out) = 0;                       // 8 (0x211284): the secondary point
    virtual bool GetPoints(float *primary, float *secondary) = 0;    // 9 (0x21121f)
    virtual bool GetCameraPos(float *out) = 0;                       // 10 (0x2110a0): +0x30
    virtual bool GetCameraPosAndForward(float *pos, float *fwd) = 0; // 11 (0x2110e5)
    virtual int32_t GetRoom() = 0;                                   // 12 (0x211425): +0xd8
    virtual uint32_t GetLevel() = 0;                                 // 13 (0x2113e7): +0xdc
};

class cTSAudioListener : public cITSAudioListener,
                         public cIGZSystemService,
                         public cIGZMessageTarget2,
                         public cCheatCommand {
public:
    static constexpr uint32_t kSize = 0x120;
    static constexpr uint32_t kServiceId = 0x2ba80390;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    struct Vector3 {
        float x, y, z;
    };
    static_assert(sizeof(Vector3) == 12);

    // A point moved towards its target a step at a time (0x98ba40, `ret 4`: the milliseconds since the last tick).
    struct SmoothedPoint {
        uint32_t mUnidentified00; // +0x00 never written
        int32_t steps;            // +0x04 (tuning "...listenersteps", the cheat's steps)
        float minChangeSq;        // +0x08
        float minChange;          // +0x0c
        Vector3 current;          // +0x10
        Vector3 target;           // +0x1c
        uint8_t placed;           // +0x28 set once the point has had a target
        uint8_t mUnidentified29[3]; // never written
    };
    static_assert(sizeof(SmoothedPoint) == 0x2c);

    cTSAudioListener();                    // 0x210b4d
    ~cTSAudioListener() noexcept override; // 0x210d39; deleting 0x210e12 (+0xc thunk 0x210e0a)
    cTSAudioListener(const cTSAudioListener &) = delete;
    cTSAudioListener &operator=(const cTSAudioListener &) = delete;

    static cTSAudioListener *__cdecl Create(); // 0x211065: new 0x120, the constructor

    // ---- cIGZUnknown (every face) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0x211865; thunks 0x2118a5 / 0x2118ad / 0x2118b5
    uint32_t AddRef() override;                              // 0x210e34; thunks 0x210e42 / 0x210e4a / 0x210e52
    uint32_t Release() override;                             // 0x211c9d; thunks 0x211cc1 / 0x211cc9 / 0x211cd1

    // ---- cITSAudioListener / cIGZSystemService ----
    bool Init() override;
    bool Shutdown() override;
    void GetFocusPos(float *out) override;
    bool GetPrimary(float *out) override;
    bool GetPrimaryAndForward(float *point, float *fwd) override;
    bool GetSecondary(float *out) override;
    bool GetPoints(float *primary, float *secondary) override;
    bool GetCameraPos(float *out) override;
    bool GetCameraPosAndForward(float *pos, float *fwd) override;
    int32_t GetRoom() override;
    uint32_t GetLevel() override;

    // cIGZSystemService (+4): the accessors are folded bodies (0x2112e0, 0x211d30, 0x2112e7, 0x2113e0, 0x211d40; OnIdle
    // the shared 0x148260)
    uint32_t GetServiceID() override { return mServiceId; }
    void SetServiceID(uint32_t id) override { mServiceId = id; }
    int32_t GetServicePriority() override { return mPriority; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool OnTick(uint32_t counter) override; // 0x211469
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return mPriority; } // 0x2112e7 again

    // ---- cIGZMessageTarget2 (+8) ----
    bool DoMessage(void *message) override; // 0x210e60

    // ---- cCheatCommand (+0xc) ----
    void Execute(nGZCommandParser::cIArguments *args) override; // 0x210e9f: the "plerp" / "slerp" cheat
    const char *GetName() override;                             // 0x211463
    const char *GetDescription() override;                      // 0x210e5a

    // ---- members the original calls (non-virtual, __thiscall on the primary face) ----
    void LoadTuning();                                                 // 0x2118bd
    void RequestSnap();                                                // 0x211cd9
    void UpdateWorld();                                                // 0x211dce
    void UpdateWorldFromViewer();                                      // 0x211ece
    void UpdateWorldWithCamera(cITSCameraSmoothSims1Controller *camera); // 0x21253b

    cIGZSystemService *Service() { return this; }
    cIGZMessageTarget2 *MessageTarget() { return this; }

    // +0x00 .. +0x0f: the four faces (+0x10 mParser, +0x14 mRefCount from cCheatCommand)
    volatile int32_t mRefs = 0;       // 0x18
    AudioRef mRenderer;               // 0x1c the sound renderer (service 0x23cecba0, iid 0x106077d2), Init to Shutdown
    cRZCriticalSection mLock;         // 0x20 its slots 1 / 2 lock and unlock
    MessageIdSet mMessageIds;         // 0x28
    Vector3 mCameraPos;               // 0x30 (the event's 0x6d9e30f4)
    Vector3 mForward;                 // 0x3c from ff394c (the event's 0x6bd87da2)
    Vector3 mUp;                      // 0x48 from ff3958 (the event's 0xabd87da5)
    Vector3 mFocusPos;                // 0x54
    SmoothedPoint mPrimary;           // 0x60 (the event's 0x8bd87d9f)
    SmoothedPoint mSecondary;         // 0x8c
    uint8_t mSecondaryPlaced;         // 0xb8 the secondary point started at the first world position
    uint8_t mSnap;                    // 0xb9 RequestSnap
    uint8_t mUnidentifiedBA[6];       // 0xba never written
    cRZStopwatch mTickWatch;          // 0xc0 mode 4
    int32_t mRoom = -1;               // 0xd8
    uint32_t mLevel = 0;              // 0xdc
    float mHeightScale;               // 0xe0 tuning "listenerheightscale" (0.25)
    float mRolloff;                   // 0xe4 tuning "rolloff" (1.8): the renderer's 0x5b30e7b3 face, slot 10
    float mMinHeight;                 // 0xe8 tuning "listenerminheight" (2)
    float mCameraOffset = 0;          // 0xec tuning "listenertocameraoffset" (0)
    uint8_t mDirty = 1;               // 0xf0 set by the load / lot messages
    uint8_t mUnidentifiedF1[3];       // 0xf1 never written
    Vector3 mLastPos;                 // 0xf4 from 10cc430
    float mLastRot[4] = {0, 0, 0, 1}; // 0x100
    AudioRef mTuning;                 // 0x110 the tuning property set (iid 0x4bb0d269)
    uint32_t mServiceId = kServiceId; // 0x114
    int32_t mPriority = 0;            // 0x118 (also the tick priority)
    bool mRunning = false;            // 0x11c (stored only by SetServiceRunning; the constructor zeroes it)
    uint8_t mUnidentified11D[3];      // 0x11d never written
};

static_assert(sizeof(cTSAudioListener) == cTSAudioListener::kSize, "cTSAudioListener size");
static_assert(offsetof(cTSAudioListener, mParser) == 0x10, "mParser");
static_assert(offsetof(cTSAudioListener, mRefs) == 0x18, "mRefs");
static_assert(offsetof(cTSAudioListener, mRenderer) == 0x1c, "mRenderer");
static_assert(offsetof(cTSAudioListener, mLock) == 0x20, "mLock");
static_assert(offsetof(cTSAudioListener, mMessageIds) == 0x28, "mMessageIds");
static_assert(offsetof(cTSAudioListener, mCameraPos) == 0x30, "mCameraPos");
static_assert(offsetof(cTSAudioListener, mFocusPos) == 0x54, "mFocusPos");
static_assert(offsetof(cTSAudioListener, mPrimary) == 0x60, "mPrimary");
static_assert(offsetof(cTSAudioListener, mSecondary) == 0x8c, "mSecondary");
static_assert(offsetof(cTSAudioListener, mSecondaryPlaced) == 0xb8, "mSecondaryPlaced");
static_assert(offsetof(cTSAudioListener, mTickWatch) == 0xc0, "mTickWatch");
static_assert(offsetof(cTSAudioListener, mRoom) == 0xd8, "mRoom");
static_assert(offsetof(cTSAudioListener, mLevel) == 0xdc, "mLevel");
static_assert(offsetof(cTSAudioListener, mHeightScale) == 0xe0, "mHeightScale");
static_assert(offsetof(cTSAudioListener, mDirty) == 0xf0, "mDirty");
static_assert(offsetof(cTSAudioListener, mLastPos) == 0xf4, "mLastPos");
static_assert(offsetof(cTSAudioListener, mLastRot) == 0x100, "mLastRot");
static_assert(offsetof(cTSAudioListener, mTuning) == 0x110, "mTuning");
static_assert(offsetof(cTSAudioListener, mServiceId) == 0x114, "mServiceId");
static_assert(offsetof(cTSAudioListener, mRunning) == 0x11c, "mRunning");

// The hooks' entry points.
struct cTSAudioListenerAdapters {
    static cTSAudioListener *__fastcall Construct(void *memory, void *edx); // 0x210b4d (tests; not hooked)
};
