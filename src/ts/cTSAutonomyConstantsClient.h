#pragma once
#include "game/owned.h"
#include "ts/cTSNeighborhoodConstants.h"

#include <cstdint>

// Autonomy tuning globals written by cTSAutonomyConstantsClient::Load (0x5230f0).
// The other 13 globals (0x1014400, 0x1014404, 0x101450c..0x1014528, 0x1014530, 0x10dac40, 0x10dac44) are declared in
// simantics/AutonomyHelpers.h, simantics/PrimPerson.h, and simantics/PrimRFindDeleteHelpers.h.
TS2_OWNED_STATIC(float, 101440c);   // meta mood lowest percentage split (0.33f)
TS2_OWNED_STATIC(float, 101452c);   // autonomy ownership bias (0.1f)
TS2_OWNED_STATIC(float, 1014534);   // autonomy bias positive tuning (4.0f)
TS2_OWNED_STATIC(float, 1014538);   // autonomy bias negative tuning (4.0f)
TS2_OWNED_STATIC(float, 101453c);   // autonomy furious falloff start distance (1.0f)
TS2_OWNED_STATIC(float, 1014540);   // autonomy furious falloff end distance (4.0f)
TS2_OWNED_STATIC(float, 1014544);   // autonomy group falloff start distance (1.0f)
TS2_OWNED_STATIC(float, 1014548);   // autonomy group falloff end distance (4.0f)
TS2_OWNED_STATIC(float, 101454c);   // autonomy attraction falloff start distance (1.0f)
TS2_OWNED_STATIC(float, 1014550);   // autonomy attraction falloff end distance (4.0f)
TS2_OWNED_STATIC(float, 1014554);   // autonomy preferred furious interaction tuning (2.0f)
TS2_OWNED_STATIC(float, 1014558);   // autonomy group leader joinable interaction tuning (2.0f)
TS2_OWNED_STATIC(float, 101455c);   // autonomy group member joinable interaction tuning (2.0f)
TS2_OWNED_STATIC(float, 1014560);   // autonomy group member join member tuning (2.0f)
TS2_OWNED_STATIC(float, 1014564);   // autonomy group member join leader tuning (2.0f)
TS2_OWNED_STATIC(float, 1014568);   // autonomy overall furious tuning (1.0f)
TS2_OWNED_STATIC(float, 101456c);   // autonomy overall group tuning (1.0f)
TS2_OWNED_STATIC(float, 1014570);   // autonomy overall attraction tuning (1.0f)
TS2_OWNED_STATIC(int32_t, 1014984); // friendship threshold (25)
TS2_OWNED_STATIC(int32_t, 10dac48); // autonomy deactivate Ownership (0)
TS2_OWNED_STATIC(int32_t, 10dac4c); // autonomy deactivate autonomy bias (0)

// cTSAutonomyConstantsClient (vtable 0xdc2f18, 5 slots, 0xc bytes), the autonomy tuning-constant client built by
// cTSSimSystem (src/ts/cTSSimSystem.cpp) with table id 2. Standalone shape: real C++ subclass of cTSConstantsClient.
class cTSAutonomyConstantsClient : public cTSConstantsClient {
public:
    static constexpr uint32_t kVTable = 0xdc2f18;
    static constexpr uint32_t kObjectSize = 0xc;

    cTSAutonomyConstantsClient();
    // Slot 3, 0x5230f0 (2168 bytes): loads autonomy, environment-score, and routing constants from the float-constants
    // table (id from slot 1, segment from slot 0), updates the globals and SimServiceC / environment-score / route
    // managers, removes deprecated keys, saves if dirty, and sets mFlag (+0xa) to 1.
    void Load() override;
    // Slot 4, 0x417030 (ret 4): restores the vtable, runs the base destructor body and frees the object when flags & 1.
    ~cTSAutonomyConstantsClient() override;

    cTSAutonomyConstantsClient *DeletingDestructor(uint32_t flags);
};
static_assert(sizeof(cTSAutonomyConstantsClient) == cTSAutonomyConstantsClient::kObjectSize);

// Non-virtual hook adapters so RVA hooks never re-dispatch through the slot they replace.
struct cTSAutonomyConstantsClientAdapters {
    static void __fastcall Load(cTSAutonomyConstantsClient *self, void *);
    static cTSAutonomyConstantsClient *__fastcall DeletingDestructor(cTSAutonomyConstantsClient *self, void *, uint32_t flags);
};
