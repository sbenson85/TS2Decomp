// cTSAudioCustomPlaylistManager (lane 261224b, src/audio/cTSAudioCustomPlaylistManager.h): the custom stations and their file.
#include "audio/cTSAudioCustomPlaylistManager.h"

#include "app/AppInit.h" // GetAppOptionText
#include "audio/cTSCustomStationLoader.h"
#include "gz/cGZXmlWriter.h"
#include "gz/cIGZExpatXmlParser.h"
#include "rz/PathFileOps.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZFile.h"
#include "rz/cRZString.h"

#include <vector>

namespace {

constexpr uint32_t kUserMusicFolderOption = 0xeceb26f2;
constexpr uint32_t kExpatParserClass = 0x6b6b01d1;
constexpr uint32_t kXmlFileWriterClass = 0x0c7e8d17;
constexpr uint32_t kWritable = 2; // PathSetAttributes

// cRZFile::Open's arguments.
enum : uint32_t { kRead = 1, kWrite = 2 };
enum : uint32_t { kCreateAlways = 1, kOpenExisting = 2 };
constexpr uint32_t kShareRead = 1;

cRZString StationFilePath()
{
    cRZString path;
    appinit::GetAppOptionText(kUserMusicFolderOption, &path, 1, 0, -1);
    path += "customstation.xml";
    return path;
}

bool HasName(const CustomPlaylist &entry, const cIGZString *name) { return name->IsEqual(entry.name->ToChar(), 0xffffffffu, true); }

} // namespace

cTSAudioCustomPlaylistManager::cTSAudioCustomPlaylistManager() { LoadStations(); }

// ORIGINAL-BUG: 0x23adc1 hands itself out uncounted for its own interface (counted for cIGZUnknown). Nothing asks for it.
bool cTSAudioCustomPlaylistManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1) {
        *out = this;
        AddRef();
        return true;
    }
    if (riid != cITSAudioCustomPlaylistManager::kIid) return false;
    *out = this;
    return true;
}

// The last one destroys it: 0x23a88a (which frees no entry, see RemovePlaylist).
uint32_t cTSAudioCustomPlaylistManager::Release()
{
    const uint32_t left = --mRefCount;
    if (left == 0) delete this;
    return left;
}

cITSAudioSoundPlaylist *cTSAudioCustomPlaylistManager::FindPlaylist(const cIGZString *name)
{
    for (const CustomPlaylist *entry : mPlaylists)
        if (HasName(*entry, name)) return entry->playlist.Get();
    return nullptr;
}

bool cTSAudioCustomPlaylistManager::AddSounds(cIGZString *name, const SoundIdVector *ids, bool clearFirst)
{
    const cRZAutoRefCount<cITSAudioSoundPlaylist> playlist(FindOrCreatePlaylist(name, clearFirst));
    if (!playlist) return false;
    for (const uint64_t id : *ids) playlist->Add(id);
    return true;
}

// A new playlist loops, and is shuffled once.
cITSAudioSoundPlaylist *cTSAudioCustomPlaylistManager::FindOrCreatePlaylist(cIGZString *name, bool clearFirst)
{
    if (cITSAudioSoundPlaylist *const found = FindPlaylist(name)) {
        if (clearFirst) found->Clear();
        return found;
    }
    cITSAudioSoundPlaylist *const playlist = new cTSAudioSoundPlaylist;
    playlist->SetFlags(cITSAudioSoundPlaylist::kLoop);
    playlist->ClearFlags(cITSAudioSoundPlaylist::kShuffleOnReset);
    playlist->Init();
    playlist->Clear();
    auto *const entry = new CustomPlaylist;
    entry->playlist.Assign(playlist);
    entry->name.Assign(name);
    mPlaylists.push_back(entry);
    return playlist;
}

// ORIGINAL-BUG: 0x23aa34 forgets the entry without freeing it (nor does the manager's destructor free any): the playlist and
// its name stay for good.
bool cTSAudioCustomPlaylistManager::RemovePlaylist(const cIGZString *name)
{
    for (auto entry = mPlaylists.begin(); entry != mPlaylists.end(); ++entry) {
        if (!HasName(**entry, name)) continue;
        mPlaylists.erase(entry);
        return true;
    }
    return false;
}

void cTSAudioCustomPlaylistManager::LoadStations()
{
    const cRZString path = StationFilePath();
    cRZAutoRefCount<cIGZExpatXmlParser> parser;
    GZCOM()->GetClassObject(kExpatParserClass, cIGZExpatXmlParser::kIid, parser.AsPPVoid());
    if (!parser) return;
    // ORIGINAL-BUG: 0x23ae14 counts the parser, the loader and this manager once more than it gives back, so none of the
    // three is ever freed.
    parser->AddRef();

    cRZFile file(path);
    if (!file.Open(kRead, kOpenExisting, kShareRead)) return;
    auto *const loader = new cTSCustomStationLoader(this);
    loader->AddRef();
    AddRef();
    parser->SetContentHandler(loader);

    const uint32_t length = file.Length();
    std::vector<char> text(length);
    if (file.Read(text.data(), length)) parser->Parse(text.data(), length, true);
    parser.Assign(nullptr);
    file.Close();
}

bool cTSAudioCustomPlaylistManager::SaveStations()
{
    const cRZString path = StationFilePath();
    cRZAutoRefCount<cIGZXmlFileWriter> writer;
    GZCOM()->GetClassObject(kXmlFileWriterClass, cIGZXmlFileWriter::kIid, writer.AsPPVoid());
    if (!writer) return false;

    if (cRZFile::PathExists(path)) {
        PathSetAttributes(&path, kWritable, true);
        PathDelete(&path);
    }
    cRZFile file(path);
    if (!file.Open(kWrite, kCreateAlways, kShareRead)) return false;
    writer->SetStream(&file, true);

    cRZAutoRefCount<cIGZXmlWriter> xml;
    writer->QueryInterface(cIGZXmlWriter::kIid, xml.AsPPVoid());
    xml->StartDocument();
    xml->StartElement(customstations::kStations);
    for (const CustomPlaylist *entry : mPlaylists) {
        const cRZAutoRefCount<cIGZString> name(entry->name);
        const cITSAudioSoundPlaylist::SoundIdList &sounds = *entry->playlist->GetSoundIds();
        if (sounds.empty()) continue;
        xml->StartElement(customstations::kStation);
        xml->Attribute(customstations::kStationName, name->ToChar());
        xml->StartElement(customstations::kSongs);
        for (const uint64_t id : sounds) {
            cRZString word;
            xml->StartElement(customstations::kSong);
            word.Sprintf("0x%08lx", static_cast<uint32_t>(id));
            xml->Attribute(customstations::kSongIdLow, word.ToChar());
            word.Sprintf("0x%08lx", static_cast<uint32_t>(id >> 32));
            xml->Attribute(customstations::kSongIdHigh, word.ToChar());
            xml->EndElement(customstations::kSong);
        }
        xml->EndElement(customstations::kSongs);
        xml->EndElement(customstations::kStation);
    }
    xml->EndElement(customstations::kStations);
    file.Close();
    return true;
}
