#pragma once
// cTSCustomStationLoader (lane 261224b): the expat content handler that reads "customstation.xml" into the custom playlist
// manager. RVAs are 1.18.0.187.
//
//   <CustomStations> <Station Name="..."> <Songs> <Song ID1="0x..." ID2="0x..."/> ... </Songs> </Station> ... </CustomStations>
//
// 0x1c bytes, vtable 0xdaccf4 (12 slots). Built only by cTSAudioCustomPlaylistManager::LoadStations.
#include "audio/cTSAudioCustomPlaylistManager.h"
#include "gz/cIGZExpatXmlParser.h"

// The file's element and attribute names.
namespace customstations {
inline constexpr char kStations[] = "CustomStations";
inline constexpr char kStation[] = "Station";
inline constexpr char kStationName[] = "Name";
inline constexpr char kSongs[] = "Songs";
inline constexpr char kSong[] = "Song";
inline constexpr char kSongIdLow[] = "ID1"; // the words of the song's id, "0x" and eight digits
inline constexpr char kSongIdHigh[] = "ID2";
} // namespace customstations

class cTSCustomStationLoader : public cIGZExpatContentHandler {
public:
    static constexpr uint32_t kVTable = 0xdaccf4;
    static constexpr uint32_t kIid = 0x4b6b9c9b; // cIGZExpatContentHandler

    explicit cTSCustomStationLoader(cITSAudioCustomPlaylistManager *manager) : mManager(manager) {} // inline in 0x23ae14

    bool QueryInterface(uint32_t riid, void **out) override; // 0x23adf0
    uint32_t AddRef() override { return ++mRefCount; }       // folded 0x148fb0
    uint32_t Release() override;                             // 0x23b049
    // attributeCount counts words (a name and a value each).
    bool StartElement(const char *name, const char **attributes, uint32_t attributeCount,
                      uint32_t specifiedAttributeCount) override; // 0x23ab7a: always true
    bool EndElement(const char *name) override;                   // 0x23aac3: false without a manager
    // slots 5-11: everything else is accepted (shared bodies returning true)
    bool CharacterData(const char *, uint32_t) override { return true; }
    bool StartCdataSection() override { return true; }
    bool EndCdataSection() override { return true; }
    bool UnidentifiedSlot8(uint32_t, uint32_t) override { return true; }
    bool UnidentifiedSlot9(uint32_t) override { return true; }
    bool InternalParsedEntityDecl(const char *, const char *) override { return true; }
    bool NotationDecl(const char *, const char *, const char *, const char *) override { return true; }

    // DEVIATION(init): <0x23ae14> the original does not write the count, which starts as what the memory held.
    int32_t mRefCount = 0;                                   // +0x04
    cRZAutoRefCount<cIGZString> mStationName;                // +0x08
    cITSAudioCustomPlaylistManager::SoundIdVector mSongs;    // +0x0c the station's, so far
    cRZAutoRefCount<cITSAudioCustomPlaylistManager> mManager; // +0x18
};
static_assert(sizeof(cTSCustomStationLoader) == 0x1c, "what its deleting destructor frees");
static_assert(offsetof(cTSCustomStationLoader, mStationName) == 0x08);
static_assert(offsetof(cTSCustomStationLoader, mSongs) == 0x0c);
static_assert(offsetof(cTSCustomStationLoader, mManager) == 0x18);
