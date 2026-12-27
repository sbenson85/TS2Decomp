#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSelfDescribing.h"
#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cTSWeatherInfo: the season and weather of a neighbourhood or of a lot, a resource of the persist system (type 0xb21be28b). The
// globals hold the current one (cITSGlobals::GetWeatherInfo); a lot's is its "extra info" (cTSLotInfo::GetOrCreateExtraInfo).
//
// The field names are the game's own: the Lua binding built by 0x56e280 names an accessor for each (getSeason, getSeasonQuadrant,
// getSeasonDaysStandard, ...), whose body calls the slot here. RVAs are 1.18.0.187; 0x78 bytes.

enum class Season : uint32_t { kSpring = 0, kSummer = 1, kFall = 2, kWinter = 3 };
// What falls (GetPrecipitationType) or lies on the ground (GetAccumulationType).
enum class Precipitation : uint32_t { kNone = 0, kSnow = 1, kRain = 2, kHail = 3 };

// cITSWeatherInfo (interface id 0xd21be2b7). Every setter takes `notify`: whether a change is announced (SendChangeMessage).
// In the original slots 12 to 15 come from a base between this and cIGZPersistResource, cITSPersistResource (0x456b8543);
// they are declared here because our cITSPersistResource.h (cTSPersistContext's view) does not know the name pair yet.
class cITSWeatherInfo : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0xd21be2b7;

    virtual bool GetName(cIGZString &out) = 0;                                        // slot 12: true
    virtual void SetName(const cIGZString &name) = 0;                                 // slot 13
    virtual uint8_t IsDirty() = 0;                                                    // slot 14
    virtual void SetDirty(uint32_t dirty) = 0;                                        // slot 15: the low byte only
    virtual void CopyFrom(cITSWeatherInfo *source, uint8_t notify) = 0;               // slot 16
    virtual uint32_t GetSeason() = 0;                                                 // slot 17
    virtual void SetSeason(uint32_t season, uint8_t notify) = 0;                      // slot 18
    virtual uint32_t GetSeasonQuadrant() = 0;                                         // slot 19
    virtual void SetSeasonQuadrant(uint32_t quadrant, uint8_t notify) = 0;            // slot 20
    virtual uint32_t GetSeasonDaysStandard() = 0;                                     // slot 21
    virtual void SetSeasonDaysStandard(uint32_t days, uint8_t notify) = 0;            // slot 22
    virtual uint32_t GetSeasonDaysAdditional() = 0;                                   // slot 23
    virtual void SetSeasonDaysAdditional(uint32_t days, uint8_t notify) = 0;          // slot 24
    virtual uint32_t GetPrecipitationType() = 0;                                      // slot 25
    virtual void SetPrecipitationType(uint32_t type, uint8_t notify) = 0;             // slot 26
    virtual uint32_t GetPrecipitationIntensity() = 0;                                 // slot 27
    virtual void SetPrecipitationIntensity(uint32_t intensity, uint8_t notify) = 0;   // slot 28
    virtual uint32_t GetAccumulationLevel() = 0;                                      // slot 29
    virtual void SetAccumulationLevel(uint32_t level, uint8_t notify) = 0;            // slot 30
    virtual uint32_t GetAccumulationType() = 0;                                       // slot 31
    virtual void SetAccumulationType(uint32_t type, uint8_t notify) = 0;              // slot 32
    virtual int32_t GetTemperature() = 0;                                             // slot 33
    virtual void SetTemperature(int32_t temperature) = 0;                             // slot 34: never announced
    virtual uint32_t GetSkyClarity() = 0;                                             // slot 35: 1 overcast
    virtual void SetSkyClarity(uint32_t clarity, uint8_t notify) = 0;                 // slot 36
    virtual uint32_t GetPondFrozenState() = 0;                                        // slot 37: 1 frozen
    virtual void SetPondFrozenState(uint32_t state, uint8_t notify) = 0;              // slot 38
    virtual uint8_t GetDaytime() = 0;                                                 // slot 39
    virtual void SetDaytime(uint32_t daytime) = 0;                                    // slot 40: the low byte only
    // slot 41: sends a message of this type with the four words as its data 1 to 4.
    virtual void SendChangeMessage(uint32_t type, uint32_t value, uint32_t oldValue, uint32_t data3, uint32_t data4) = 0;
};

class cTSWeatherInfo : public cITSWeatherInfo,        // +0
                       public cIGZSerializable,       // +4
                       public cIGZSelfDescribing,     // +8
                       public cRZUnknown {            // +0xc
public:
    // The game's vtables (the tests relate ours to them).
    static constexpr uint32_t kVTable = 0xdce268;
    static constexpr uint32_t kSerialVTable = 0xdce314;
    static constexpr uint32_t kDescribeVTable = 0xdce330;
    static constexpr uint32_t kUnknownVTable = 0xdce348;
    static constexpr uint32_t kClassId = 0xb21be28b;
    static constexpr uint32_t kVersion = 3;
    static constexpr uint32_t kSize = 0x78;

    // What a change is announced with: data 1 the new value, data 2 the old one.
    enum ChangeMessage : uint32_t {
        kSeasonChanged = 0xb23b7d66,
        kSeasonQuadrantChanged = 0x1248d9c4,
        kSeasonDaysStandardChanged = 0x524924b7,
        kSeasonDaysAdditionalChanged = 0x524924bb,
        kPrecipitationTypeChanged = 0x122ced69,
        kPrecipitationIntensityChanged = 0x322ced70,
        kAccumulationLevelChanged = 0x522ced95,
        kAccumulationTypeChanged = 0xb23b7d6f,
        kSkyClarityChanged = 0xd23b7d7c,
        kPondFrozenStateChanged = 0x925df53f,
    };

    cTSWeatherInfo();                // inline in Create, the only place the game builds one
    ~cTSWeatherInfo() override;      // inline in the deleting destructor 0x4f43b0 (slot 3 of the +0xc face, thunk 0x4f439c)
    static cTSWeatherInfo *Create(); // 0x4f4570 (cdecl), the class factory

    // cIGZUnknown. QueryInterface's other faces are the compiler's adjustor thunks, as in the original (0x4f47aa, 0x4f47b2,
    // 0x4f47ba). AddRef and Release settle the two bases' declarations by calling cRZUnknown's.
    bool QueryInterface(uint32_t riid, void **out) override; // 0x4f4720
    uint32_t AddRef() override;                              // 0x4f4440 (to 0x148fb0)
    uint32_t Release() override;                             // 0x4f4960 (to 0x1b94e9)

    // cIGZPersistResource
    cGZPersistResourceKey GetKey() override;                // folded 0x49e6e0
    bool SetKey(const cGZPersistResourceKey &key) override; // folded 0x4a0dc0
    uint32_t GetType() override;                            // folded 0x149d00
    uint32_t GetGroup() override;                           // folded 0x148ba0
    uint32_t GetInstance() override;                        // folded 0x147d00
    bool SetType(uint32_t type) override;                   // folded 0x47d410
    bool SetGroup(uint32_t group) override;                 // folded 0x1f5270
    bool SetInstance(uint32_t instance) override;           // folded 0x1f5240
    uint32_t GetRefCount() override;                        // 0x4f4710 (to 0x147a30)

    // cITSPersistResource's part
    bool GetName(cIGZString &out) override;        // 0x4f46f0
    void SetName(const cIGZString &name) override; // 0x4f4ad0
    uint8_t IsDirty() override;                    // folded 0x2296b0
    void SetDirty(uint32_t dirty) override;        // folded 0x229f40

    // cITSWeatherInfo
    void CopyFrom(cITSWeatherInfo *source, uint8_t notify) override;              // 0x4f4470
    uint32_t GetSeason() override;                                                // folded 0x145520
    void SetSeason(uint32_t season, uint8_t notify) override;                     // 0x4f4bd0
    uint32_t GetSeasonQuadrant() override;                                        // folded 0x169f60
    void SetSeasonQuadrant(uint32_t quadrant, uint8_t notify) override;           // 0x4f4c90
    uint32_t GetSeasonDaysStandard() override;                                    // folded 0x1e0950
    void SetSeasonDaysStandard(uint32_t days, uint8_t notify) override;           // 0x4f4c50
    uint32_t GetSeasonDaysAdditional() override;                                  // folded 0x16e970
    void SetSeasonDaysAdditional(uint32_t days, uint8_t notify) override;         // 0x4f4c10
    uint32_t GetPrecipitationType() override;                                     // folded 0x1dff70
    void SetPrecipitationType(uint32_t type, uint8_t notify) override;            // 0x4f4b90
    uint32_t GetPrecipitationIntensity() override;                                // folded 0x229b60
    void SetPrecipitationIntensity(uint32_t intensity, uint8_t notify) override;  // 0x4f4b50
    uint32_t GetAccumulationLevel() override;                                     // folded 0x230120
    void SetAccumulationLevel(uint32_t level, uint8_t notify) override;           // 0x4f4a40
    uint32_t GetAccumulationType() override;                                      // folded 0x22fca0
    void SetAccumulationType(uint32_t type, uint8_t notify) override;             // 0x4f4a80
    int32_t GetTemperature() override;                                            // folded 0x254bb0
    void SetTemperature(int32_t temperature) override;                            // 0x4f4d10
    uint32_t GetSkyClarity() override;                                            // folded 0x255730
    void SetSkyClarity(uint32_t clarity, uint8_t notify) override;                // 0x4f4cd0
    uint32_t GetPondFrozenState() override;                                       // folded 0x1d3db0
    void SetPondFrozenState(uint32_t state, uint8_t notify) override;             // 0x4f4b10
    uint8_t GetDaytime() override;                                                // 0x4f4460
    void SetDaytime(uint32_t daytime) override;                                   // 0x4f4ac0
    void SendChangeMessage(uint32_t type, uint32_t value, uint32_t oldValue, uint32_t data3, uint32_t data4) override; // 0x4f4980

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // 0x4f4d30
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x4f47d0: versions 0 (nothing stored: the defaults) to 3
    uint32_t GetGZCLSID() override;                   // 0x4f46e0

    // cIGZSelfDescribing
    bool Describe(void *target) override;     // 0x4f4706, a thunk to GetName's body: the target is a string
    bool DescribeMore(void *target) override; // folded 0x18a7a0

private:
    friend struct cTSWeatherInfoLayout;

    void ResetToDefaults();
    void Change(uint32_t &field, uint32_t value, uint8_t notify, ChangeMessage message);

    // +0x00 to +0x10: the four vtable pointers and cRZUnknown's count
    cGZPersistResourceKey mKey{};         // +0x14
    cRZString mName{"WeatherInfo"};       // +0x24
    uint8_t mDirty = 1;                   // +0x44 unsaved changes
    uint32_t mSeason;                     // +0x48 a Season
    uint32_t mSeasonQuadrant;             // +0x4c which quarter of the neighbourhood's year
    uint32_t mSeasonDaysStandard;         // +0x50 the season's length in days
    uint32_t mSeasonDaysAdditional;       // +0x54 days added to it
    uint32_t mPrecipitationType;          // +0x58 a Precipitation
    uint32_t mPrecipitationIntensity;     // +0x5c
    uint32_t mAccumulationLevel;          // +0x60 2 is deep
    uint32_t mAccumulationType;           // +0x64 a Precipitation
    int32_t mTemperature;                 // +0x68
    uint32_t mSkyClarity;                 // +0x6c 1 overcast
    uint32_t mPondFrozenState;            // +0x70 1 frozen
    uint8_t mDaytime = 0;                 // +0x74 not saved
};
static_assert(sizeof(cTSWeatherInfo) == cTSWeatherInfo::kSize, "cTSWeatherInfo size");

struct cTSWeatherInfoLayout {
    static_assert(offsetof(cTSWeatherInfo, mRefCount) == 0x10);
    static_assert(offsetof(cTSWeatherInfo, mKey) == 0x14);
    static_assert(offsetof(cTSWeatherInfo, mName) == 0x24);
    static_assert(offsetof(cTSWeatherInfo, mDirty) == 0x44);
    static_assert(offsetof(cTSWeatherInfo, mSeason) == 0x48);
    static_assert(offsetof(cTSWeatherInfo, mPrecipitationType) == 0x58);
    static_assert(offsetof(cTSWeatherInfo, mTemperature) == 0x68);
    static_assert(offsetof(cTSWeatherInfo, mDaytime) == 0x74);
};
