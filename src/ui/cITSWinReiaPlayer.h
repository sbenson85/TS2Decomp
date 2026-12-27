#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

struct cGZPersistResourceKey;
namespace ifaces {
class cIGZWin;
}

// The window that plays a Reia movie (cTSWinReiaPlayer, ui/cTSWinReiaPlayer.h; 12 slots).
class cITSWinReiaPlayer : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x6da279a3;
    static constexpr uint32_t kClassId = 0x8da279cb;

    virtual ifaces::cIGZWin *GetWindow() = 0;                    // slot 3
    virtual bool Play(const cGZPersistResourceKey *key) = 0;     // slot 4: loads the movie and starts it
    virtual void PlayData(const void *movie, uint32_t size) = 0; // slot 5: a movie file's contents
    virtual bool GetFrameSize(uint32_t *size) = 0;               // slot 6: width and height
    virtual uint32_t GetFrameCount() = 0;                        // slot 7
    virtual uint32_t GetFrame() = 0;                             // slot 8: the one on the screen
    virtual void PlayUntil(uint32_t frame) = 0;                  // slot 9
    virtual uint32_t GetPlayUntil() = 0;                         // slot 10
    virtual bool IsPlaying() = 0;                                // slot 11: before the last frame it is to play
};
