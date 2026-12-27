#pragma once
// The HIT sound script's registers (lane 261223c). A script names a register by a number (one byte, up to 0x5a); the players
// keep the values as properties, under the property id the game's table 0x1078628 gives for the number (0xb2d9a8,
// cHitTrackPlayer.size.cpp). Names are tentative: from the uses in cHitTrackPlayer and the sound environment models
// (cHitSem2dDefault 0xb37e0f / 0xb37c29).
#include <cstdint>

namespace hit {

enum RegisterProperty : uint32_t {
    kArgument0 = 0xff141c48,         // 0x00: the four values the track is played with
    kArgument1 = 0xff9250b3,         // 0x01
    kArgument2 = 0xff9ec945,         // 0x02
    kArgument3 = 0xff1885be,         // 0x03
    kArgument4 = 0xff87faa9,         // 0x04
    kVariable1 = 0xff6a6fb6,         // 0x05: the script's own; 0x52 to 0x59 are the high words of 0x05 to 0x0c
    kVariable2 = 0xff66f640,         // 0x06
    kVariable3 = 0xffe0babb,         // 0x07
    kVariable4 = 0xff7fc5ac,         // 0x08
    kVariable5 = 0xfff98957,         // 0x09
    kVariable6 = 0xfff510a1,         // 0x0a
    kVariable7 = 0xff735c5a,         // 0x0b
    kVariable8 = 0xff4da274,         // 0x0c
    kArgumentsType = 0xff4dcd0d,     // 0x10: what the arguments are (hit::ArgumentsType)
    kTrackDataSource = 0xff5f15e1,   // 0x11: the script the player runs
    kPatch = 0xffaec905,             // 0x12: the sound the channel plays; its high word is 0x50
    kPriority = 0xff050a94,          // 0x13
    kVolume = 0xff53dbf3,            // 0x14: the script's volume
    kExternalVolume = 0xff90aac8,    // 0x15: the caller's volume
    kExternalPan = 0xff3ec880,       // 0x16
    kPitch = 0xff099db2,             // 0x17
    kPaused = 0xffb36659,            // 0x18
    kFxType = 0xffa9b525,            // 0x19
    kFxLevel = 0xfff3edf2,           // 0x1a
    kDuckPriority = 0xffae9ddb,      // 0x1b
    kPlayIn3D = 0xffcc156f,          // 0x1c: the channel plays a 3D sound (0xb31e70, 0xb33037); SetPosition clears it (0xb36947)
    // 0x1d: the 3D sound's place is relative to the listener's head (cIGZSnd3D slot 15, 0xb31e70)
    kHeadRelative = 0xffcaa344,
    kMinDistance = 0xffaab623,       // 0x1e
    kMaxDistance = 0xffa6a614,       // 0x1f
    kPositionX = 0xffcc4d2d,         // 0x20
    kPositionY = 0xff4a01d6,         // 0x21
    kPositionZ = 0xff469820,         // 0x22
    // 0x23. This and the next three are copied to the channel (cIHitSem, 0xb37c29), where no code reads them
    kUnidentified23 = 0xffd4dfbd,
    kUnidentified24 = 0xff63002c,    // 0x24
    kUnidentified25 = 0xff706616,    // 0x25
    kUnidentified26 = 0xff7e5922,    // 0x26: a change is handed to the channel as it is (0xb35b0f); see 0x23
    kFadeDestination = 0xff2d16f2,   // 0x27
    kFadeRegister = 0xff47f685,      // 0x28: the register the fade moves
    kFadeSpeed = 0xffd1c82f,         // 0x29: per second
    kFadeOn = 0xff0ad592,            // 0x2a
    kIsPlaying = 0xff245400,         // 0x2c
    kTarget = 0xffc6e666,            // 0x2f: the child whose registers the script writes
    kControlGroup = 0xffb0333d,      // 0x30
    kInterruptible = 0xff303b1b,     // 0x31
    kLooped = 0xfff7b8df,            // 0x33
    kSourceObject = 0xffb4335c,      // 0x34: the game object the sound comes from
    kUnidentified35 = 0xffd7ee4d,    // 0x35: only in the table 0x1078628 and the defaults (0); no code reads it
    kSemitonesDown = 0xff8dcfd8,     // 0x36: the pitch's random range
    kSemitonesUp = 0xff69510b,       // 0x37
    // 0x38: the distance the volume falls from when 0x1e and 0x1f give none (4); its 500-fold is the maximum
    kReferenceDistance = 0xffcc3b29,
    kEnvironmentModel = 0xff891eaa,  // 0x39: the "SEM" (cIHitSem)
    kSubtrack = 0xff59fdd8,          // 0x3a
    kUnidentified3b = 0xff2d7cd1,    // 0x3b: only in the table 0x1078628 and the defaults (0); no code reads it
    kStartDelay = 0xff0246fe,        // 0x3c
    kFadeInTime = 0xffff4e79,        // 0x3d: milliseconds
    kFadeOutTime = 0xff595ffd,       // 0x3e
    kHitList = 0xff3c2160,           // 0x3f; its high word is 0x51
    // 0x40: the source's velocity (cIGZSnd3D slots 6 to 9); a change updates the channel (0xb35b0f)
    kVelocityX = 0xff444c9a,
    kVelocityY = 0xffc20061,    // 0x41
    kVelocityZ = 0xffce9997,    // 0x42
    kUnidentified43 = 0xffc6b36d,    // 0x43
    kUnidentified44 = 0xff40ff96,    // 0x44
    kUnidentified45 = 0xff4c6660,    // 0x45
    kDryLevel = 0xff734343,          // 0x4a: a float, as 0x4b, 0x4e and 0x4f; the sound's effect sends (cIGZSndEaEffects)
    kWetLevel = 0xffd3d39b,          // 0x4b
    kLowPass = 0xffbdb196,           // 0x4c: the cutoff, a word
    kHighPass = 0xffa42951,          // 0x4d: the same
    // 0x4e: a float, the playback rate (cIGZSndEaEffects slot 7, 0xb16657); handed on again with the pitch
    kPlaybackRate = 0xff86fe79,
    kExtent = 0xff0150f2,            // 0x4f: the sound's size, the same in every direction (cIGZSndEa3d)
    kPatchHigh = 0xff0d6bf5,         // 0x50
    kHitListHigh = 0xff99d2d5,       // 0x51
    kVariable1High = 0xadd430c9,     // 0x52
    kVariable2High = 0xcdd430cf,     // 0x53
    kVariable3High = 0xcdd430d2,     // 0x54
    kVariable4High = 0xcdd430d5,     // 0x55
    kVariable5High = 0xcdd430d9,     // 0x56
    kVariable6High = 0xcdd430dc,     // 0x57
    kVariable7High = 0xcdd430df,     // 0x58
    kVariable8High = 0xcdd430e2,     // 0x59

    // Without a register number.
    kOwnSound = 0xff6f9546,          // the id the player itself was made for, and its high word
    kOwnSoundHigh = 0x0dd2d861,
    kExtentWidth = 0xecd9b31c,       // the sound's size in each direction, floats (cIGZSndEa3d)
    kExtentHeight = 0xecd9b31f,
    kExtentScaled = 0xecd9b322,
    kPitchScale = 0xff3071b9,        // a float: the channel's pitch is multiplied by it (0xb32f6d)
};

// The registers the interpreter and the player call by number.
enum RegisterNumber : uint32_t {
    kRegArgument1 = 0x01,
    kRegVariable1 = 0x05,
    kRegVariable8 = 0x0c,
    kRegPatch = 0x12,
    kRegPriority = 0x13,
    kRegVolume = 0x14,
    kRegExternalVolume = 0x15,
    kRegExternalPan = 0x16,
    kRegPitch = 0x17,
    kRegPaused = 0x18,
    kRegFxType = 0x19,
    kRegFxLevel = 0x1a,
    kRegDuckPriority = 0x1b,
    kRegPlayIn3D = 0x1c,
    kRegHeadRelative = 0x1d, // 0xb37cfe copies it to the channel with 0x23 to 0x26
    kRegMinDistance = 0x1e,
    kRegMaxDistance = 0x1f,
    kRegPositionX = 0x20,
    kRegPositionY = 0x21,
    kRegPositionZ = 0x22,
    kRegUnidentified23 = 0x23,
    kRegUnidentified24 = 0x24,
    kRegUnidentified25 = 0x25,
    kRegUnidentified26 = 0x26,
    kRegFadeOn = 0x2a,
    kRegLooped = 0x33,
    kRegReferenceDistance = 0x38,
    kRegHitList = 0x3f,
    kRegVelocityX = 0x40,
    kRegVelocityY = 0x41,
    kRegVelocityZ = 0x42,
    // No property has this number in the table, so cIGZSnd slot 28, which reads it, always gives 0
    kRegUnidentified49 = 0x49,
    kRegPatchHigh = 0x50,
    kRegHitListHigh = 0x51,
    kRegVariable1High = 0x52,
    kRegisterCount = 0x5a,
};

// How PlayWithArguments spreads its four arguments over the registers.
enum ArgumentsType : uint32_t {
    kVolumePan = 1,
    kObject = 2,
    kObjectVolumePan = 3,
    kPosition = 4,
    kObjectPosition = 5,
};

} // namespace hit
