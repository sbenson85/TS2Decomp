#include "audio/cTSAudioAmbienceNames.h"

#include "rz/cRZIniFile.h" // TrimBoth
#include "rz/cTSIniFile.h" // cRZStringTokenizer

// 0x222468.
std::vector<cRZString> audioambience::SplitNames(const cIGZString &list)
{
    std::vector<cRZString> names;
    cRZString rest(list);
    cRZString name;
    while (reinterpret_cast<cRZStringTokenizer *>(&rest)->NextToken(',', &name)) {
        rzini::TrimBoth(name);
        names.push_back(name);
    }
    return names;
}
