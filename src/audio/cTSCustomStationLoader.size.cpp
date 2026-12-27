// cTSCustomStationLoader (lane 261224b, src/audio/cTSCustomStationLoader.h).
#include "audio/cTSCustomStationLoader.h"

#include "misc/HexParse.h"
#include "rz/cRZString.h"

#include <cstring>

namespace {
bool Is(const char *name, const char *known) { return std::strcmp(name, known) == 0; }
} // namespace

bool cTSCustomStationLoader::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// The last one destroys it: 0x23a898 (the members in reverse order).
uint32_t cTSCustomStationLoader::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cTSCustomStationLoader::StartElement(const char *name, const char **attributes, uint32_t attributeCount, uint32_t)
{
    using namespace customstations;
    if (Is(name, kStation)) {
        mSongs.clear();
        for (uint32_t i = 0; i < attributeCount; i += 2)
            if (Is(attributes[i], kStationName)) mStationName.Assign(new cRZString(attributes[i + 1]));
    } else if (Is(name, kSong)) {
        uint32_t low = 0, high = 0;
        for (uint32_t i = 0; i < attributeCount; i += 2) {
            if (Is(attributes[i], kSongIdLow)) low = hexparse::ParseHex32(attributes[i + 1]);
            if (Is(attributes[i], kSongIdHigh)) high = hexparse::ParseHex32(attributes[i + 1]);
        }
        if (low != 0 && high != 0) mSongs.push_back(static_cast<uint64_t>(high) << 32 | low);
    }
    return true;
}

// The end of a station: its songs go to the manager's playlist of that name. (The original holds the music manager
// meanwhile, and does not use it.)
bool cTSCustomStationLoader::EndElement(const char *name)
{
    if (!Is(name, customstations::kStation)) return true;
    if (!mManager) return false;
    mManager->AddSounds(mStationName.Get(), &mSongs, false);
    return true;
}
