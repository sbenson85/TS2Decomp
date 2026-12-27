#pragma once
// The sound manager's requests as the renderer carries them (cTSAudioSoundManager.cpp posts and dispatches them,
// cTSAudioSoundManagerRequests.cpp reads their arguments): the event ids, the property keys, and the class's log lines.
#include "audio/cTSAudioListener.h" // the audio log channel
#include "rz/cRZStd.h"

#include <cstdint>

namespace sound_manager {

enum AudioRequest : uint32_t {
    kStopSoundRequest = 0x6a451908,
    // HandleEvent (0x219430) treats 2 as kStopSoundRequest. Nothing sends it (src/, tests/ and standalone/ searched for events
    // made with it; only the tests do)
    kStopSoundRequest2 = 2,
    kPlaySoundRequest = 0xea451903,
    kStartSoundRequest = 0x6bb5418a,
    kStopPlaybackRequest = 0xcbb78f7a,
    kStopSoundsForObjectRequest = 0x2dcae8ef,
    kStopSoundsPlayingRequest = 0x8dfe7c03,
    kStopAllSoundsRequest = 0xcaa44ca7,
    kPauseSoundRequest = 0x6c0fd27e,
    kPauseCategoriesRequest = 0xac0fd2a2,
    kCreateSoundOfClassRequest = 0x4bb54186,
    kCreateSoundWithDefinitionRequest = 0xec7153c5,
    kRemoveSoundRequest = 0x6bb54195,
    kSetPlaylistRequest = 0x0d96318d,
    kSetDataSourceRequest = 0x0d963193,
    kSetPositionRequest = 0xca45190f,
    kSetDirectionRequest = 0x8c3f9e0e,
    kPlaceSoundRequest = 0xec773209,
    kSetRoomRequest = 0x0c77381f,
    kSetVolumeRequest = 0x4a451915,
    kSetPitchScaleRequest = 0xcc488a33,
    kSetDistancesRequest = 0xcc488a38,
    kSetLowPassLevelRequest = 0xac5a4651,
    kSetHighPassLevelRequest = 0xac5a4657,
    kSetObjectLowPassLevelRequest = 0x2c5b9799,
    kSetObjectHighPassLevelRequest = 0x2c5b979e,
    kSetUint32PropertyRequest = 0x6c2b8ce3,
    kSetFloatPropertyRequest = 0x8c2b8cfa,
    kSetSoundObjectRequest = 0xeedbcdc7,
    kGetDurationRequest = 0x8bdf1f98,
    kGetEmitterRequest = 0x4e66585c,
    kIsSoundPlayingRequest = 0xec150cf5,
    kIsInstancePlayingRequest = 0x4e710074,
    kFadeMasterVolumeRequest = 0x2a5b69c0,
    kFadeCategoryVolumeRequest = 0xad9f9fee,
    kSetCategoryVolumeRequest = 0x8bc77093,
    kEnableCategoryRequest = 0x2cbf1a22,
    kSetPerformanceLevelRequest = 0x2cbf1a2b,
    kIgnoreGameSpeedRequest = 0x0d7c4339,
    kSetLotLoadedRequest = 0x8d238daa,
    kSetLevelsRequest = 0xed1e3aca,
    kSetConfigPropertyRequest = 0xedc86cf8,
    kRegisterNameRequest = 0x2d41d87e,
    kUpdateSoundsRequest = 0xabb5419e,
    // As kUpdateSoundsRequest (HandleEvent 0x219430, the only code in the image with the number); nothing sends it (src/,
    // tests/ and standalone/ searched for it: only the tests do)
    kUpdateSoundsRequest2 = 0x4a8c52c8,
    kGameActiveRequest = 0x6a95cba2,
    kMoveListenerRequest = 0x0b8d81d5, // from cTSAudioListener
    kFinalEvent = 0xccdde023,          // Shutdown waits for it
};

// What the manager tells the renderer's listeners (cIGZSndSys::PostEvent) and the message server about its sounds.
enum AudioNotice : uint32_t {
    kSoundStartedNotice = 0x6bb66494,
    kSoundStoppedNotice = 0x0bb6649b,
    kOutputChangedNotice = 0x6ebaf256, // comes back to HandleEvent too
    kSoundPlaysMessage = 0xcc773dd7,   // a 3D sound starts (the flag 1) or stops (0): cTSAudioTSObjectUpdateDemon
    kSoundObjectMessage = 0xaedbce8b,
};

enum AudioRequestKey : uint32_t {
    kSoundIdLowKey = 0x0bd63077,
    kSoundIdHighKey = 0xedd18e72,
    kInstanceKey = 0x6bd63081,
    kObjectKey = 0xac5b5b4f,
    kCategoryKey = 0x8bd63087,
    kCategoriesKey = 0x6d03f57a, // a bit each
    kFlagKey = 0x8bd63096,
    kFinishedKey = 0x2d0d0fac,
    kOutKey = 0x0bd63091, // the address the answer goes to
    kClassKey = 0xabd6308b,
    kInterfaceKey = 0x2bd6308e,
    kVolumeKey = 0x0bd63084,
    kFadeSecondsKey = 0x8bd63940,
    kPropertyKeyKey = 0x8c2b9401,
    kPropertyValueKey = 0xac2b940c,
    kPitchScaleKey = 0xec488a52,
    kMinDistanceKey = 0xec488a56,
    kMaxDistanceKey = 0x8c488fef,
    kFilterLevelKey = 0x8c5a463d,
    kPositionKey = 0x6bd63530,
    kDirectionKey = 0x8c3f9e02,
    kRoomKey = 0x0c683d79,
    kLevelKey = 0x0c683d7d,
    kPlaceRoomKey = 0x2d7eae6e,
    kPlaceLevelKey = 0xcd7eb01b,
    kOnListenerLevelKey = 0xed7ea743,
    kPerformanceLevelKey = 0xacbf1a9f,
    kConfigPropertyKey = 0xedc89abd,
    kNameKey = 0x2d41d97a,
    kShownLevelKey = 0x0d1e3ae8,
    kLastLevelKey = 0xcd1e509f,
    kListenerPointKey = 0x8bd87d9f,
    kListenerTopKey = 0x6bd87da2,
    kListenerFrontKey = 0xabd87da5,
    kListenerSecondaryPointKey = 0x6d9e30f4,
};

// A log line: cRZStd(8, source file, line), then its Report through the table, as the original calls it.
constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\TS\\TSAudioD\\source\\TSAudioSoundManager.cpp";
template <class... A> void LogTo(const char *channel, uint32_t line, int32_t level, const char *format, A... args)
{
    cRZStd log(8, kSourceFile, line);
    cRZStd *const report = &log;
    report->Report(channel, level, format, args...);
}
template <class... A> void Log(uint32_t line, int32_t level, const char *format, A... args)
{
    LogTo(ts2_rva_ff5f10, line, level, format, args...);
}

} // namespace sound_manager
