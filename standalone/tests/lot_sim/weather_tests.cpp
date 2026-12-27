// Weather and seasons: what a neighbourhood or lot keeps of them, the messages a change sends, and its record.
#include "areas.h"
#include "fakes.h"

#include "ifaces/cIGZMessageServer2Stub.h"
#include "rz/RZMessageServer.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cTSWeatherInfo.h"

#include <string>
#include <vector>

namespace golden {
namespace {

struct Sent {
    uint32_t type, value, old;
};

class Messages final : public Refusing<ifaces::cIGZMessageServer2Stub, Messages> {
public:
    bool MessageSend(void *message) override
    {
        auto *const each = static_cast<cRZMessage2Standard *>(message);
        mSent.push_back({each->GetType(), each->GetData1(), each->GetData2()});
        return true;
    }
    std::vector<Sent> mSent;
};

// No tuning object is installed, so a season has its default length.
struct World {
    World()
        : server(ts2_rva_10f519c, static_cast<void *>(&messages))
    {
        world.Globals().SetObjectDefTable(&definitions);
    }
    DefTable definitions;
    Messages messages;
    ModelWorld world;
    Swapped<void *> server;
};

std::string All(cTSWeatherInfo &w)
{
    std::string s;
    for (const int v : {int(w.GetSeason()), int(w.GetSeasonQuadrant()), int(w.GetSeasonDaysStandard()),
                        int(w.GetSeasonDaysAdditional()), int(w.GetPrecipitationType()),
                        int(w.GetPrecipitationIntensity()), int(w.GetAccumulationLevel()),
                        int(w.GetAccumulationType()), int(w.GetTemperature()), int(w.GetSkyClarity()),
                        int(w.GetPondFrozenState())})
        s += std::to_string(v) + " ";
    return s;
}

void Winter(cTSWeatherInfo &w, uint8_t notify)
{
    w.SetSeason(3, notify);
    w.SetSeasonQuadrant(2, notify);
    w.SetSeasonDaysStandard(7, notify);
    w.SetSeasonDaysAdditional(2, notify);
    w.SetPrecipitationType(1, notify);
    w.SetPrecipitationIntensity(60, notify);
    w.SetAccumulationLevel(2, notify);
    w.SetAccumulationType(1, notify);
    w.SetTemperature(-15);
    w.SetSkyClarity(1, notify);
    w.SetPondFrozenState(1, notify);
    w.SetDaytime(1);
}

constexpr char kWinter[] = "3 2 7 2 1 60 2 1 -15 1 1 ";

void StartsInSummer(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create());
    t.Equal("a dry summer of the default length", All(*weather), "1 0 5 0 0 0 0 0 0 0 0 ");
    t.Equal("unsaved", weather->IsDirty(), 1);
    t.Equal("no daytime yet", weather->GetDaytime(), 0);
}

void ChangesAreAnnounced(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create());
    weather->SetDirty(0);
    weather->SetSeason(1, 1);
    t.Equal("the same season is no change", w.messages.mSent.size(), size_t{0});
    t.Equal("and saved still", weather->IsDirty(), 0);
    Winter(*weather, 1);
    t.Equal("one message a field", w.messages.mSent.size(), size_t{10});
    if (w.messages.mSent.size() != 10) return;
    t.Equal("the season's message", w.messages.mSent[0].type, uint32_t{cTSWeatherInfo::kSeasonChanged});
    t.Equal("new value", w.messages.mSent[0].value, 3u);
    t.Equal("old value", w.messages.mSent[0].old, 1u);
    t.Equal("the last", w.messages.mSent[9].type, uint32_t{cTSWeatherInfo::kPondFrozenStateChanged});
    t.Equal("changed", weather->IsDirty(), 1);
    weather->SetDirty(0);
    weather->SetTemperature(30);
    t.Equal("temperature is never announced", w.messages.mSent.size(), size_t{10});
    t.Equal("but is a change", weather->IsDirty(), 1);
    weather->SetDirty(0);
    weather->SetDaytime(0);
    t.Equal("daytime is not saved", weather->IsDirty(), 0);
}

void QuietChanges(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create());
    Winter(*weather, 0);
    t.Equal("applied", All(*weather), kWinter);
    t.Equal("no message", w.messages.mSent.size(), size_t{0});
}

void CopiedFrom(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> source = Hold(cTSWeatherInfo::Create()), copy = Hold(cTSWeatherInfo::Create());
    Winter(*source, 0);
    copy->CopyFrom(source.get(), 1);
    t.Equal("the weather", All(*copy), kWinter);
    t.Equal("the daytime", copy->GetDaytime(), 1);
    t.Equal("announced", w.messages.mSent.size(), size_t{9 + 1});
}

void ThroughItsRecord(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create()), loaded = Hold(cTSWeatherInfo::Create());
    Winter(*weather, 0);
    cRZString name("Synthetic lot");
    weather->SetName(name);
    const Bytes bytes = Saved(*weather);
    loaded->SetDaytime(1);
    if (!t.True("Read", Load(*loaded, bytes))) return;
    t.Equal("the weather", All(*loaded), kWinter);
    cRZString back;
    loaded->GetName(back);
    t.Equal("the name", std::string(back.ToChar()), "Synthetic lot");
    t.Equal("saved", loaded->IsDirty(), 0);
    t.Equal("no daytime", loaded->GetDaytime(), 0);
    t.True("the same record again", Saved(*loaded) == bytes);
    t.Equal("the class", weather->GetGZCLSID(), 0xb21be28bu);
}

void OlderRecords(Test &t)
{
    World w;
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create());
    Winter(*weather, 0);
    // Version 1: no name and no pond.
    t.Equal("version 1", Load(*weather, Words({1, 2, 3, 4, 5, 2, 7, 8, 9, 10, 1})), true);
    t.Equal("the pond thaws", All(*weather), "2 3 4 5 2 7 8 9 10 1 0 ");
    t.Equal("version 2", Load(*weather, Words({2, 0, 1, 6, 0, 0, 0, 0, 0, 0xfffffffb, 0, 1})), true);
    t.Equal("with a pond", All(*weather), "0 1 6 0 0 0 0 0 -5 0 1 ");
    t.Equal("version 0", Load(*weather, Words({0})), true);
    t.Equal("the defaults", All(*weather), "1 0 5 0 0 0 0 0 0 0 0 ");
}

// Weeks of days, saved and loaded in the middle: both go on the same.
void SeasonsOverManyDays(Test &t)
{
    World w;
    const auto day = [](cTSWeatherInfo &weather, int &inSeason, int today) {
        const uint32_t length = weather.GetSeasonDaysStandard() + weather.GetSeasonDaysAdditional();
        if (static_cast<uint32_t>(++inSeason) > length) {
            inSeason = 1;
            const uint32_t season = (weather.GetSeason() + 1) % 4;
            weather.SetSeason(season, 1);
            weather.SetSeasonQuadrant((weather.GetSeasonQuadrant() + 1) % 4, 1);
            weather.SetSeasonDaysAdditional(season == 3 ? 2 : 0, 1);
        }
        const bool winter = weather.GetSeason() == 3;
        weather.SetTemperature(winter ? -5 - today % 3 : 15 + today % 7);
        weather.SetPrecipitationType(today % 4 == 0 ? (winter ? 1u : 2u) : 0u, 1);
        uint32_t level = weather.GetAccumulationLevel();
        if (weather.GetPrecipitationType() == 1) level = level < 2 ? level + 1 : 2;
        else if (!winter && level != 0) --level;
        weather.SetAccumulationLevel(level, 1);
        weather.SetPondFrozenState(winter ? 1 : 0, 1);
    };
    const Counted<cTSWeatherInfo> weather = Hold(cTSWeatherInfo::Create()), loaded = Hold(cTSWeatherInfo::Create());
    int inSeason = 0;
    for (int today = 0; today < 15; ++today) day(*weather, inSeason, today);
    t.Equal("half way, in winter", All(*weather), "3 2 5 2 0 0 1 0 -7 0 1 ");
    t.True("Read", Load(*loaded, Saved(*weather)));
    int inLoaded = inSeason;
    w.messages.mSent.clear();
    for (int today = 15; today < 44; ++today) day(*weather, inSeason, today);
    const size_t first = w.messages.mSent.size();
    for (int today = 15; today < 44; ++today) day(*loaded, inLoaded, today);
    t.Equal("the same after both", All(*loaded), All(*weather));
    t.Equal("and as many messages", w.messages.mSent.size() - first, first);
    t.Equal("at the end, in spring", All(*weather), "0 3 5 0 0 0 0 0 16 0 0 ");
    t.Equal("messages", first, size_t{37});
}

} // namespace

Area WeatherTests()
{
    return {"weather and seasons",
            {{"a new neighbourhood's weather", &StartsInSummer},
             {"changes and their messages", &ChangesAreAnnounced},
             {"changes without messages", &QuietChanges},
             {"weather copied", &CopiedFrom},
             {"weather through its record", &ThroughItsRecord},
             {"older weather records", &OlderRecords},
             {"seasons over many days, with a save", &SeasonsOverManyDays}}};
}

} // namespace golden
