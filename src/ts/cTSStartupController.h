#pragma once
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSArchiveWriter.h" // cTSArchiveStringMap
#include "ts/cTSConfigDevice.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSStartupController (0x110 bytes; the original's vtable 0xe99bb4, 7 slots): loads the game's systems while the start-up
// screen is up. It is a message target that keeps itself going: the start message makes it post the step message, each
// step runs one state of the state machine and posts the next step message, and the last one posts the message the starter
// asked for, with whether the start-up went through. Sibling of cTSLoadLotController, which loads a lot the same way. /O1.
// Everything is ours: its slots and messages (cTSStartupController.size.cpp), the state machine
// (cTSStartupControllerSteps.size.cpp), the shipped data copied to the user's folder
// (cTSStartupControllerShippedData.size.cpp), staged content (cTSStartupControllerContent.size.cpp) and the embedded
// configuration device (cTSConfigDevice.h). Lanes 261217h / 261217q / 261222ze / 261222zs. RVAs are 1.18.0.187.
//
// Staged content: the Sims Club (sims2_club) downloader left packages in staging directories. At start-up every staged
// package that is new, or newer than the version installed before, is merged into one installed package per kind (objects,
// skins, patterns) and then deleted. uContent.xml, the content log, lists what is installed.
class cTSStartupController : public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kVTable = 0xe99bb4; // the game's
    static const void *OwnVTable();               // ours: the word the constructor stores
    static constexpr uint32_t kMessageTarget2Iid = 0x452294aa;

    static constexpr uint32_t kMsgStart = 0x0cb097e6;
    static constexpr uint32_t kMsgStep = 0xccb098ac;
    // The answer to the request (0x6ca3d06e) the state machine sends and then waits for.
    static constexpr uint32_t kMsgRequestAnswered = 0x4ce93d2d;
    // Sent instead of posting the next message while the game state controller defers load steps; carries that message.
    static constexpr uint32_t kMsgDeferredStep = 0x6da2a629;

    // Start-up flag (the command line's installUserData): only copies the shipped data and opens the content, then ends.
    static constexpr uint32_t kInstallUserDataOnly = 0x8000;

    // The states, in the order a start goes through them; each step runs one and sets the next.
    enum State : int32_t {
        kStateBegin = 0,
        kStateOpenWindow = 2,
        kStateStartInterface = 5,
        kStateSendRequest = 4,
        kStateAwaitAnswer = 6, // of the request; then the cheats
        kStateInstallUserData = 8,
        kStateOpenContent = 9,
        kStateReadShaderOptions = 3,
        kStateCreateSceneManagers = 0xa,
        kStateStartServices = 0xb,
        kStateLoadLotCatalog = 0xc,
        kStateLoadObjectTypes = 0xd,
        kStateLoadObjectDefinitions = 0xe,
        kStateLoadCatalog = 0xf,
        kStateLoadEffects = 0x10,
        kStateCreateObjectModule = 0x11,
        kStateCreateScoreManagers = 0x12,
        kStateCreateSimulator = 0x13,
        kStateCreateCameraEffects = 0x14,
        kStateCreateSceneObjects = 0x15,
        kStateSetUpLights = 0x16,
        kStateAnnounceSceneReady = 0x17,
        kStateCreateRouteManager = 0x18,
        kStateCreateLot = 0x19,
        kStateLoadNeighborhoods = 0x1a,
        kStatePreloadAnimations = 0x1b,
        kStateLoadNeighborhoodAnimation = 0x1c,
        kStateCreateWantSimulator = 0x1d,
        kStateCreateMemorySimulator = 0x1e,
        kStateFinished = 0x1f,

        // Between kStateOpenWindow and kStateStartInterface; nothing in this build enters it (Sims Club content).
        kStateInstallStagedContent = 7,
    };

    cTSStartupController(); // 0xc3d078
    cTSStartupController(const cTSStartupController &) = delete;
    cTSStartupController &operator=(const cTSStartupController &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xc3e271
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x2c1150
    // Slot 3, 0xc3db7c: the start and step messages are handled when they carry both data words and the string.
    bool DoMessage(void *message) override;
    virtual ~cTSStartupController() noexcept;                // slot 4, 0xc3d2f4 (the destructor itself is 0xc3d1d9)
    virtual bool Init();                                     // slot 5, folded 0xc3de9a: listens for mMessageIds
    virtual bool Shutdown();                                 // slot 6, folded 0xc3fcfc: stops listening

    // 0xc4218a: the first state, and the first step message. `startupFlags` steer the state machine, `finishedMessage` is
    // the type of the message to post at the end and `text` goes along with every message up to and including that one.
    void Start(uint32_t startupFlags, uint32_t finishedMessage, const cIGZString *text);
    // 0xc3d316: runs one state, then posts the next step message or, after the last state, the finished message.
    void Step(uint32_t startupFlags, uint32_t finishedMessage, const cIGZString *text);
    // 0xc3fd0a (cTSStartupControllerSteps.size.cpp): one state of the start-up; false when there is no next one.
    bool StepStateMachine(uint32_t startupFlags);

    // The state machine's steps.
    // Inline in 0xc3fd0a (cTSStartupControllerShippedData.size.cpp): copies what the installed products ship for the user's
    // folder (neighbourhoods, caches, thumbnails, collections, lots...) there, once per product; command line switches
    // copy a part again. The setting copiedShippedDataToUserDataFolder remembers the products done.
    static void CopyShippedDataToUserData();
    // The others are in cTSStartupControllerContent.size.cpp.
    // 0xc3d49a: once per installation, when the game runs in UK English, gives every character package of every
    // neighbourhood that has no text of its own for that language the default language's (the US English) name texts. The
    // setting copiedUSToUKEnglishNames remembers that it was done; another language clears it.
    static void __cdecl CopyUSToUKEnglishNames();
    // 0xc3d9df: fills the directory of option `targetOption` from the directories of `sourceOption`. An existing target gets
    // only those of the products in `productMask`, lowest bit first; a missing one gets all of them, last to first. With
    // `clearFirst` the target is deleted beforehand.
    static void __cdecl CopyOptionDirectories(uint32_t targetOption, uint32_t sourceOption, uint32_t productMask,
                                              bool clearFirst);
    void InstallStagedObjects();  // 0xc3e374
    void InstallStagedSkins();    // 0xc3ea24
    void InstallStagedPatterns(); // 0xc3f189
    // 0xc3f885: starts a new content log at mLogPath and leaves mLogWriter inside its targetContent element.
    void OpenContentLog();
    // 0xc3fa67 (its body is 0xc3dea8): reads the content log of the last run into mInstalledVersions.
    void ReadContentLog();
    // 0xc3faaf: the content log's directory, the registry's StagingDir or "<documents>/EA Games/Sims Club/", created and made
    // the text of its option. False when it can't be created.
    static bool __cdecl AddStagingDirectoryOption();

    // +0x00 the vtable pointer
    uint32_t mRefCount = 0;                          // +0x04
    MessageIdSet mMessageIds;                        // +0x08
    int32_t mState = kStateBegin;                    // +0x10 (left unset by the original's constructor; Start clears it)
    cRZAutoRefCount<cITSGlobals> mGlobals;           // +0x14
    cRZAutoRefCount<cIGZUnknown> mEdithObjectModule; // +0x18 cIEdithObjectModule; held while the start-up runs
    bool mRequestAnswered = false;                   // +0x1c (unset in the original; cleared before each request)
    cTSConfigDevice mConfigDevice;                   // +0x20
    cRZString mLogPath;                              // +0x3c the content log, uContent.xml: its path, file and writer
    cRZFile mLogFile;                                // +0x5c
    cRZAutoRefCount<cIGZXmlWriter> mLogWriter;       // +0xf8
    // UNKNOWN: what it holds. The destructor frees it as a vector of 4-byte elements; ReadContentLog empties it and hands it to
    // the log's XML handler (0xc3cf92), which keeps the pointer and never uses it.
    std::vector<uint32_t> mUnidentifiedfc;              // +0xfc
    cTSArchiveStringMap mInstalledVersions;             // +0x108 version by package name, from the content log

private:
    void OpenWindow();
    void UpdateStagedContent();
    void CreateObjectModule();
    struct ContentKind;
    void InstallStagedContent(const ContentKind &kind);
    bool ShouldInstall(const cRZString &packageName, const cRZString &version, bool remembersNewVersion);
};
static_assert(sizeof(cTSStartupController) == 0x110);
static_assert(offsetof(cTSStartupController, mMessageIds) == 0x08);
static_assert(offsetof(cTSStartupController, mState) == 0x10);
static_assert(offsetof(cTSStartupController, mGlobals) == 0x14);
static_assert(offsetof(cTSStartupController, mEdithObjectModule) == 0x18);
static_assert(offsetof(cTSStartupController, mRequestAnswered) == 0x1c);
static_assert(offsetof(cTSStartupController, mConfigDevice) == 0x20);
static_assert(offsetof(cTSStartupController, mLogPath) == 0x3c);
static_assert(offsetof(cTSStartupController, mLogFile) == 0x5c);
static_assert(offsetof(cTSStartupController, mLogWriter) == 0xf8);
static_assert(offsetof(cTSStartupController, mUnidentifiedfc) == 0xfc);
static_assert(offsetof(cTSStartupController, mInstalledVersions) == 0x108);

// The hook's entry: the game's constructor address makes one of ours, so everything it does is ours too.
struct cTSStartupControllerAdapters {
    using Self = cTSStartupController;
    static Self *__fastcall Construct(void *storage, void *);     // 0xc3d078
};

// The compiler's vtable of the class, as a plain symbol.
extern "C" const uint8_t ts2_cTSStartupController_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSStartupController_vftable=??_7cTSStartupController@@6B@")
inline const void *cTSStartupController::OwnVTable() { return &ts2_cTSStartupController_vftable; }
