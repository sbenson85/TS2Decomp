#pragma once
// The properties of a HIT track's definition (cHitPropertySetTrackResource), by the ids the property set holds them under.
// Names are tentative, from what the track player does with the value of each (cHitTrackPlayer, 0xb35b0f and 0xb33a1b).
#include <cstdint>

namespace hittrack {

enum Property : uint32_t {
    kParentTrack = 0xff4c97be,       // the definition that answers for what this one lacks: its instance, 0 for none
    kParentTrackHigh = 0xffff3067,   // and the other half of its id
    kName = 0xff1cdf6a,
    kOwnSound = 0xff6f9546,          // the resource's own instance
    kPatch = 0xffaec905,             // the sound the track plays
    kTrackDataSource = 0xff5f15e1,   // the script it runs
    kArgumentsType = 0xff4dcd0d,     // what the arguments of a start are
    kPriority = 0xff050a94,
    kControlGroup = 0xffb0333d,      // cHitControlGroup's id
    // The script's register 0x25, in definitions of version 1 and later (0xb2fe9b). The music player sets it to 1 (0x23996e)
    // and the environment models copy it to the channel (0xb37c29); no code reads it there (the image searched for the number).
    kUnidentified25 = 0xff706616,
    kPositional = 0xffcc156f,        // nonzero: the default environment model is the 3D one
    kReferenceDistance = 0xffcc3b29, // the distance the volume falls from when the sound gives none (hit::kReferenceDistance)
    kEnvironmentModel = 0xff891eaa,  // the "SEM": kSem2dDefault, kSem3dDefault or another
    kDuckPriority = 0xffae9ddb,
    kLooped = 0xfff7b8df,
    kExternalVolume = 0xff90aac8,
    kHitList = 0xff3c2160,
    // This and kUnidentified3b, the script's registers 0x35 and 0x3b, are read from a definition and written back in
    // hexadecimal (0xb30ec2, 0xb30f4e), so they are ids. No player or model reads them (the image searched for the numbers).
    kUnidentified35 = 0xffd7ee4d,
    kSubtrack = 0xff59fdd8,
    kUnidentified3b = 0xff2d7cd1,
    kStartDelay = 0xff0246fe,
    kFadeInTime = 0xffff4e79,        // milliseconds
    kFadeOutTime = 0xff595ffd,
    kSemitonesDown = 0xff8dcfd8,     // the pitch's random range
    kSemitonesUp = 0xff69510b,
    kPitch = 0xff099db2,
    kVolume = 0xff53dbf3,
    kExternalPan = 0xff3ec880,
    kFadeRegister = 0xff47f685,
    kHeadRelative = 0xffcaa344,      // a 3D sound's place is relative to the listener's head (hit::kHeadRelative)
    kInterruptible = 0xff303b1b,
};

// The two environment models cHitMan makes itself (cHitSem2dDefault, cHitSem3dDefault).
constexpr uint32_t kSem2dDefault = 0x7dcded2d;
constexpr uint32_t kSem3dDefault = 0x7dcded3d;

} // namespace hittrack
