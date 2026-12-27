#include "ui/cTSTutorialParser.h"

#include "gz/CommandParser.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSPersistSystem.h"

#include <new>

namespace {

constexpr uint32_t kStrTableType = 0x53545223; // 'STR#'
constexpr uint32_t kImageResourceType = 0x856ddbac;

class cTextResourceCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9a83
    {
        const char *const *pos = args->PositionalExactly(2);
        const uint32_t instance = mState->EvalUint(pos[1]);
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        if (!parser->LoadStringSet(pos[0], instance)) {
            throw nGZCommandParser::cError("Failed to set text resource");
        }
    }
    const char *GetName() override { return "TextResource"; } // 0x7c9e9a
};

class cNewEpisodeCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c99e0
    {
        const char *const *pos = args->PositionalExactly(1);
        const uint32_t id = mState->EvalUint(pos[0]);
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        if (!parser->CreateNewEpisode()) {
            throw nGZCommandParser::cError("Failed to create new episode");
        }
        if (cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode()) {
            episode->SetId(id);
        }
    }
    const char *GetName() override { return "Episode"; } // 0x7c9e8e
};

class cEpisodeTitleCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9867
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        const uint32_t index = parser->EvalUint(pos[0]);
        cRZString text;
        if (!parser->GetString(index, text.AsInterface())) {
            throw nGZCommandParser::cError("Failed to set episode title");
        }
        episode->SetTitle(*text.AsInterface());
    }
    const char *GetName() override { return "TitleTextIndex"; } // 0x7c9e7c
};

class cEpisodeThumbnailCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9762
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(2);
        const uint32_t group = StringKeyParser::ParseNumber(pos[0]);
        const uint32_t instance = StringKeyParser::ParseNumber(pos[1]);
        cRZAutoRefCount<cIGZPersistResourceManager> persist;
        QueryServiceInto<kPersistResourceManagerService, kPersistResourceManagerIid>(persist.AsPPVoid());
        if (!persist) {
            return;
        }
        const cGZPersistResourceKey key{kImageResourceType, group, instance, 0};
        cRZAutoRefCount<cIGZPersistBufferResource> resource;
        if (static_cast<uint8_t>(persist->GetResource(key, cIGZPersistBufferResource::kIid, resource.AsPPVoid(), 0, 0)) == 0) {
            return;
        }
        cRZAutoRefCount<cIGZBuffer> buffer;
        if (!resource->QueryBuffer(cIGZBuffer::kIid, buffer.AsPPVoid())) {
            throw nGZCommandParser::cError("Failed to load episode thumbnail");
        }
        episode->SetThumbnail(buffer.Get());
    }
    const char *GetName() override { return "ThumbnailResource"; } // 0x7c9e76
};

class cEpisodeDescriptionCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9675
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        const uint32_t index = parser->EvalUint(pos[0]);
        cRZString text;
        if (!parser->GetString(index, text.AsInterface())) {
            throw nGZCommandParser::cError("Failed to set episode description");
        }
        episode->SetDescription(*text.AsInterface());
    }
    const char *GetName() override { return "DescriptionTextIndex"; } // 0x7c9e6a
};

class cEpisodeGroupCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9720
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        const uint32_t group = parser->EvalUint(pos[0]);
        episode->SetEpisodeGroup(group);
    }
    const char *GetName() override { return "EpisodeGroup"; } // 0x7c9e70
};

class cNeighborhoodPrefixCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9979
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        cRZString prefix(pos[0]);
        episode->SetNeighborhoodPrefix(*prefix.AsInterface());
    }
    const char *GetName() override { return "NeighborhoodPrefix"; } // 0x7c9e88
};

class cLotNameCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9912
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        cRZString lotName(pos[0]);
        episode->SetLotName(*lotName.AsInterface());
    }
    const char *GetName() override { return "LotName"; } // 0x7c9e82
};

class cRewardObjectCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *args) override // 0x7c9a53
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode();
        if (!episode) {
            return;
        }
        const char *const *pos = args->PositionalExactly(1);
        episode->SetRewardObjectGuid(StringKeyParser::ParseNumber(pos[0]));
    }
    const char *GetName() override { return "RewardObjectGUID"; } // 0x7c9e94
};

class cAutoMoveInFamilyCommand : public gzcmd::cCommandT {
public:
    void Execute(nGZCommandParser::cIArguments *) override // 0x7c965d
    {
        auto *const parser = static_cast<cTSTutorialParser *>(mState);
        if (cITSTutorialEpisodeInfo *episode = parser->GetCurrentEpisode()) {
            episode->SetAutoMoveInFamily(true);
        }
    }
    const char *GetName() override { return "AutoMoveInFamily"; } // 0x7c9e64
};

} // namespace

// ---- cTSTutorialEpisodeInfo -------------------------------------------------------------------------

cTSTutorialEpisodeInfo::cTSTutorialEpisodeInfo() {} // 0x7dab22

cTSTutorialEpisodeInfo::~cTSTutorialEpisodeInfo() noexcept {} // 0x7daba0 (deleting dtor 0x7dac19)

bool cTSTutorialEpisodeInfo::QueryInterface(uint32_t riid, void **out) // 0x7dac3b
{
    if (!out) {
        return false;
    }
    if (riid == cITSTutorialEpisodeInfo::kIid) {
        *out = static_cast<cITSTutorialEpisodeInfo *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

uint32_t cTSTutorialEpisodeInfo::AddRef() { return cRZUnknown::AddRef(); }
uint32_t cTSTutorialEpisodeInfo::Release() { return cRZUnknown::Release(); }

void cTSTutorialEpisodeInfo::SetUnidentified90(uint32_t value) { mUnidentified98 = value; }
void cTSTutorialEpisodeInfo::SetTitle(const cIGZString &title) { mTitle.Copy(title); }
void cTSTutorialEpisodeInfo::SetDescription(const cIGZString &text) { mDescription.Copy(text); }
void cTSTutorialEpisodeInfo::SetNeighborhoodPrefix(const cIGZString &s) { mNeighborhoodPrefix.Copy(s); }
void cTSTutorialEpisodeInfo::SetLotName(const cIGZString &name) { mLotName.Copy(name); }
void cTSTutorialEpisodeInfo::SetThumbnail(cIGZBuffer *buffer) { mThumbnail = buffer; }
void cTSTutorialEpisodeInfo::SetRewardObjectGuid(uint32_t guid) { mRewardObjectGuid = guid; }
void cTSTutorialEpisodeInfo::SetAutoMoveInFamily(bool autoMoveIn) { mAutoMoveInFamily = autoMoveIn; }
void cTSTutorialEpisodeInfo::SetEpisodeGroup(uint32_t group) { mEpisodeGroup = group; }
void cTSTutorialEpisodeInfo::SetId(uint32_t id) { mId = id; }

uint32_t cTSTutorialEpisodeInfo::GetUnidentified90() { return mUnidentified98; }
cIGZString *cTSTutorialEpisodeInfo::GetTitle() { return mTitle.AsInterface(); }
cIGZString *cTSTutorialEpisodeInfo::GetDescription() { return mDescription.AsInterface(); }
cIGZString *cTSTutorialEpisodeInfo::GetNeighborhoodPrefix() { return mNeighborhoodPrefix.AsInterface(); }
cIGZString *cTSTutorialEpisodeInfo::GetLotName() { return mLotName.AsInterface(); }
cIGZBuffer *cTSTutorialEpisodeInfo::GetThumbnail() { return mThumbnail.Get(); }
uint32_t cTSTutorialEpisodeInfo::GetRewardObjectGuid() { return mRewardObjectGuid; }
bool cTSTutorialEpisodeInfo::GetAutoMoveInFamily() { return mAutoMoveInFamily; }
uint32_t cTSTutorialEpisodeInfo::GetEpisodeGroup() { return mEpisodeGroup; }
uint32_t cTSTutorialEpisodeInfo::GetId() { return mId; }

// ---- cTSTutorialParser ------------------------------------------------------------------------------

cTSTutorialParser::cTSTutorialParser() {} // 0x7c93b0

cTSTutorialParser::~cTSTutorialParser() noexcept // 0x7c9475 (deleting dtor 0x7c9525)
{
    cBaseParser::Shutdown();
}

uint32_t cTSTutorialParser::GetEpisodeCount() // 0x7c9b14
{
    return static_cast<uint32_t>(mEpisodes.size());
}

cITSTutorialEpisodeInfo *cTSTutorialParser::GetEpisodeAt(uint32_t index) // 0x7c9af1
{
    if (index < mEpisodes.size()) {
        return mEpisodes[index].Get();
    }
    return nullptr;
}

cITSTutorialEpisodeInfo *cTSTutorialParser::GetCurrentEpisode() // 0x7c9b24
{
    if (!mEpisodes.empty()) {
        return mEpisodes.back().Get();
    }
    return nullptr;
}

bool cTSTutorialParser::CreateNewEpisode() // 0x7c9547
{
    cRZAutoRefCount<cITSTutorialEpisodeInfo> episode(new (std::nothrow) cTSTutorialEpisodeInfo());
    if (!episode) {
        return false;
    }
    mEpisodes.push_back(episode);
    return true;
}

bool cTSTutorialParser::LoadStringSet(const char *path, uint32_t instance) // 0x7c9fdf
{
    auto *const persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    if (!persist) {
        return false;
    }
    const uint32_t group = persist->GetGroupIdForPathChars(path);
    mStringSet = nullptr;
    const uint32_t key[4]{kStrTableType, group, instance, 0};
    return static_cast<uint8_t>(persist->GetResource(key, cITSStringSet::kIid, mStringSet.AsPPVoid(), 0, 0)) != 0;
}

bool cTSTutorialParser::GetString(uint32_t index, cIGZString *out) // 0x7c9b44
{
    if (!mStringSet) {
        return false;
    }
    return mStringSet->GetStringInto(out, index, -1);
}

bool cTSTutorialParser::Initialise(uint8_t caseSensitive) // 0x7c9b64 -> 0x7c9b6c
{
    if (!cBaseParser::Initialise(caseSensitive)) {
        return false;
    }
    RegisterCommand(new cTextResourceCommand());
    RegisterCommand(new cNewEpisodeCommand());
    RegisterCommand(new cEpisodeTitleCommand());
    RegisterCommand(new cEpisodeThumbnailCommand());
    RegisterCommand(new cEpisodeDescriptionCommand());
    RegisterCommand(new cEpisodeGroupCommand());
    RegisterCommand(new cNeighborhoodPrefixCommand());
    RegisterCommand(new cLotNameCommand());
    RegisterCommand(new cRewardObjectCommand());
    RegisterCommand(new cAutoMoveInFamilyCommand());
    return true;
}

void cTSTutorialParser::Reset() // 0x7c95f2 -> 0x7c95fa
{
    cBaseParser::Reset();
    mEpisodes.clear();
    mStringSet = nullptr;
}

// ---- Adapters ---------------------------------------------------------------------------------------

cTSTutorialParser *__fastcall cTSTutorialParserAdapters::Construct(void *memory, void *, uint32_t mostDerived)
{
    (void)mostDerived;
    return ::new (memory) cTSTutorialParser();
}
