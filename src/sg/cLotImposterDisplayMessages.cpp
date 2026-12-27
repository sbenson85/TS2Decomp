// cLotImposterDisplay's message handler (the cIGZMessageTarget2 face at +0xc, slot 3): row LT2c4c.
// Clean-room: written from the behaviour observed in the binary and checked by tests/sg_lot_imposter_display_messages.cpp.
#include "sg/cLotImposterDisplay.h"

#include "game/vtable.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "ts/cTSLotInfo.h"       // cITSLotInfo
#include "ifaces/cITSWeatherInfo.h"

#include <cstdint>

namespace nTSSG {
namespace {

constexpr uint32_t kLotSourceIid = 0x089b7dc8; // what the lot-added message also answers (its string face)

// The messages the display registers for (kMessageIds), and the settings service's (0x6fbda451).
enum : uint32_t {
    kRefreshAll = 0xa4,
    kRefreshOne = 0xa6,
    kAdded = 0xae,
    kRemoved = 0xaf,
    kKeepRect = 0xb1,
    kCleared = 0xb9,
    kTurned = 0x4c4cccec,
    kOutline = 0x52001524,
    kViewChanged = 0x522ced95,
    kMoved = 0x6c363981,
    kOutline2 = 0x6ce2f90b,
    kFadeSetting = 0x6fbda451,
    kReload = 0xb23b7d66,
    kReloadIf = 0xb23b7d6f,
};

// ORIGINAL-BUG: the weather info is called through without a null check (as the original does).
// The weather (the globals' slot 33): in winter (season 3) with snow falling (precipitation kind 1) the 2D lots reload.
ifaces::cITSWeatherInfo *Weather() { return As<ifaces::cITSWeatherInfo>(TSGlobals()->GetWeatherInfo()); }

bool SnowingInWinter(ifaces::cITSWeatherInfo *weather, bool orOne)
{
    return weather->GetSeason() == 3 && (weather->GetPrecipitationKind() == 1 || orOne);
}

} // namespace

bool cLotImposterDisplay::MessageFace::DoMessage(cIGZUnknown *message)
{
    if (!message) return false;
    cLotImposterDisplay *const self = Owner();
    fx::CountedRef<cIGZUnknown> data;
    void *raw = nullptr;
    const bool found = message->QueryInterface(cIGZMessage2Standard::kIid, &raw);
    data.Adopt(static_cast<cIGZUnknown *>(raw)); // whatever the callee wrote is released at the end, found or not
    if (!found) return false;
    cIGZMessage2Standard *const q = static_cast<cIGZMessage2Standard *>(data.Get());
    switch (q->GetType()) {
    case kAdded:
        if (self->mNeighborhood.Get()) {
            void *const lot = self->mNeighborhood.Get()->GetLot(static_cast<int32_t>(q->GetData1()));
            fx::CountedRef<cIGZUnknown> source;
            void *rawSource = nullptr;
            const bool gotSource = q->GetString(kLotSourceIid, &rawSource);
            source.Adopt(static_cast<cIGZUnknown *>(rawSource));
            if (gotSource) self->AddLot(static_cast<cIGZUnknown *>(lot));
        }
        return true;
    case kRefreshOne: {
        // ORIGINAL-BUG: neither mNeighborhood nor the lot it gives is checked.
        int32_t key = static_cast<int32_t>(q->GetData1());
        cITSLotInfo *const lot = static_cast<cITSLotInfo *>(self->mNeighborhood.Get()->GetLot(key));
        if (lot->GetLotType() == 9) key = lot->GetLotId();
        const auto it = self->mLots.find(key);
        if (it != self->mLots.end()) self->RefreshLot(&it->second);
        return true;
    }
    case kRefreshAll:
        if (self->m3d)
            for (auto &lot : self->mLots)
                if (lot.second.refs[5].Get()) self->RefreshLot(&lot.second);
        return true;
    case kRemoved:
        if (self->mNeighborhood.Get()) self->RemoveLot(static_cast<int32_t>(q->GetData1()));
        return true;
    case kKeepRect:
        if (self->mNeighborhood.Get()) {
            const auto it = self->mLots.find(static_cast<int32_t>(q->GetData1()));
            if (it != self->mLots.end()) {
                // ORIGINAL-BUG: refs[0] (the lot info) is not checked.
                static_cast<cITSLotInfo *>(it->second.refs[0].Get())->GetInnerBounds(it->second.mKeptRect);
                it->second.mRectKept = 1;
            }
        }
        return true;
    case kCleared:
        self->Clear();
        return true;
    case kTurned: {
        const bool shown = q->GetData3() != 0;
        const int32_t turn = static_cast<int32_t>(q->GetData2());
        self->TurnLot(static_cast<int32_t>(q->GetData1()), turn, shown);
        return true;
    }
    case kOutline:
        if (self->mInitialised) {
            const int32_t mode = static_cast<int32_t>(q->GetData1());
            self->SetOutlineMode(mode, q->HasData2() ? q->GetData2() : 0u);
        }
        return true;
    case kOutline2:
        if (self->mInitialised) {
            const int32_t mode = static_cast<int32_t>(q->GetData1());
            const int32_t limit = q->HasData2() ? static_cast<int32_t>(q->GetData2()) : 0;
            const uint32_t extra = q->HasData3() ? q->GetData3() : 0u;
            self->SetOutlineMode2(mode, limit, extra);
        }
        return true;
    case kMoved: {
        const bool shown = q->GetData4() != 0;
        const int32_t y = static_cast<int32_t>(q->GetData3());
        const int32_t x = static_cast<int32_t>(q->GetData2());
        self->MoveLot(static_cast<int32_t>(q->GetData1()), x, y, shown);
        return true;
    }
    case kViewChanged:
        if (SnowingInWinter(Weather(), false)) self->Reload2D();
        return true;
    case kFadeSetting:
        if (q->HasData2()) {
            if (const auto *const value = static_cast<const int32_t *>(q->GetVoid2())) {
                const uint32_t distance = static_cast<uint32_t>(value[1]);
                self->mFadeDistanceSquared = static_cast<int32_t>(distance * distance);
                if (!self->mFadeDistanceSquared)
                    for (auto &lot : self->mLots)
                        if (lot.second.refs[3].Get()) ShapeColor(0, 0.0f, &lot.second);
            }
        }
        return true;
    case kReload:
        self->Reload2D();
        return true;
    case kReloadIf: {
        ifaces::cITSWeatherInfo *const weather = Weather();
        const int32_t mode = static_cast<int32_t>(q->GetData2());
        if (SnowingInWinter(weather, mode == 1)) self->Reload2D();
        return true;
    }
    default:
        return false;
    }
}

} // namespace nTSSG
