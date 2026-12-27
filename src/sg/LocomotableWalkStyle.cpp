// nTSSG::cLocomotable's walk styles and route points (lane 261127o): see sg/LocomotableWalkStyle.h.
#include "sg/LocomotableWalkStyle.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"
#include "sg/AnimatablePlaybackCommon.h"
#include "sg/SgSystemService.h"
#include "sg/cAnimResourceConst.h"
#include "sg/cChoreoHandlerLoco.h"
#include "sg/cIChoreoQueue.h"
#include "sg/cILocomotable.h"
#include "sg/cLocoSet.h"
#include "sg/cObject.h"
#include "simantics/SimGeometry.h"
#include "ts/cTSString.h"
#include "world/PathPlannerPath.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <cstdlib>
#include <cstring>
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"

namespace nTSSG {
namespace {

using namespace playback;
using nGZSceneDBAnim::ChoreoFace;
using nGZSceneDBAnim::cIAnimResource;
using nGZSceneDBAnim::cIChoreoHandlerLoco;
using nGZSceneDBAnim::cIChoreoQueue;
using nGZSceneDBAnim::cILocoSet;
using nGZSceneDBAnim::cLocoSet;
using Self = cLocomotableMembers;

// ParseWalkStyle's separators and markers (image strings 0xdb1d68.., "turn" 0xdb1d74, "step" 0xdb1d7c, "pose" 0xdb1d90).
constexpr char kItemDelimiter[] = ",", kFallbackOpen[] = "(", kFallbackClose[] = ")", kScaleMark[] = "@";
constexpr char kTurn[] = "turn", kStep[] = "step", kStepInPlace[] = "stepinplace", kPose[] = "pose";
constexpr char kAnimSuffix[] = "_anim";                                                    // 0xdb142c
constexpr char kTurnFormat[] = "%s%s-%1d%s", kGenderFormat[] = "%s%s%s%s", kPlainFormat[] = "%s%s%s";
constexpr char kNoScalePrefix = 'p'; // a prefix starting with it reads no scale (and LoadWalkStyles' gait suffix)
constexpr int32_t kTurnAngleStep = 45, kTurnAngles = 5;
constexpr float kNoScale = 1.0f; // 0xd9c698
constexpr uint32_t kTimeCycleKind = 100;

// The person data (cITSPerson slot 10, (index, flag)): 0xba its species.
constexpr int kPersonDataSlot = 10;
constexpr uint32_t kPersonSpecies = 0xba;

// LoadWalkStyles' categories and its string table (0x84 in group 0x7fd46cd0, type 0x2026960b).
constexpr uint32_t kCategoryCount = 12;
constexpr uint16_t kStyleTable = 0x84;
constexpr uint32_t kStyleGroup = 0x7fd46cd0;
constexpr int32_t kStylesPerGait = 3, kGaitsPerSpecies = 2;

// 0x287520's 16.16 scale (0xdb1df4).
constexpr float kFixedOne = 65536.0f;

// A string local built empty, or from text when given (the image's construct-then-assign).
void AssignIfGiven(cRZString &s, const char *text)
{
    if (text) s.mString.assign(text);
}

// The part of `s` before `delimiter` (removed from it with the delimiter) to `into`.
void SplitInto(cRZString &into, cRZString &s, const char *delimiter)
{
    Unconstructed<cRZString> part;
    reinterpret_cast<cRZIniStringHelpers *>(&s)->SplitOff(&part.mValue, delimiter);
    into.mString = part.mValue.mString;
    part.mValue.Destruct();
}

bool Has(const cRZString &s, const char *text) { return s.Find(text, 0, true) != -1; }

// The animation name for one lookup.
void FormatName(cRZString &out, bool turn, bool withGender, const cRZString &prefix, const cRZString &gender,
                const cRZString &name, int32_t angle)
{
    if (turn)
        out.Sprintf(kTurnFormat, prefix.ToChar(), name.ToChar(), angle, kAnimSuffix);
    else if (withGender)
        out.Sprintf(kGenderFormat, prefix.ToChar(), gender.ToChar(), name.ToChar(), kAnimSuffix);
    else
        out.Sprintf(kPlainFormat, prefix.ToChar(), name.ToChar(), kAnimSuffix);
}

bool FindResource(void *system, const cRZString &name, FaceRef &res)
{
    return As<ifaces::cITSSGSystem>(system)->FindAnimation(const_cast<char *>(name.ToChar()), res.Out(), 0);
}

// A found resource is usable unless its kind is 0, or it is a time-based cycle whose time is not above 0.
bool Usable(cIAnimResource *resource)
{
    if (resource->Kind() == 0) return false;
    if (resource->Kind() == kTimeCycleKind && !(resource->Time() > 0.0f)) return false;
    return true;
}

} // namespace

// 0x27dc00
void __cdecl cLocomotableWalkStyleBodies::ParseWalkStyle(void *system, cILocoSet *sink, const char *spec,
                                                         const char *prefix, const char *gender, const char *age,
                                                         const char *suffix, cRZStringVector *names)
{
    cRZString prefixText, genderText, ageText;
    AssignIfGiven(prefixText, prefix);
    AssignIfGiven(genderText, gender);
    AssignIfGiven(ageText, age);
    cRZString item, name, animName;
    cRZString list(spec);
    reinterpret_cast<cRZStringHelpers *>(&list)->LowerCase();

    cRZString &P = prefixText, &G = genderText, &A = ageText;
    cRZString &L = list, &I = item, &N = name, &out = animName;
    while (L.Strlen()) {
        if (!Has(L, kItemDelimiter)) {
            I.mString.assign(L.ToChar());
            L.mString.assign("");
        } else {
            SplitInto(I, L, kItemDelimiter);
        }
        if (!Has(I, kFallbackOpen)) {
            N.mString.assign(I.ToChar());
            I.mString.assign("");
        } else {
            SplitInto(N, I, kFallbackOpen);
        }

        for (int attempt = 0; attempt < 2; ++attempt) {
            bool found = false;
            const int32_t close = N.Find(kFallbackClose, 0, true);
            if (close != -1) {
                Unconstructed<cRZString> left;
                Sub(N).Left(&left.mValue, static_cast<uint32_t>(close));
                N.mString = left.mValue.mString;
                left.mValue.Destruct();
            }
            float scale = kNoScale;
            if (Has(N, kScaleMark)) {
                cRZString rest(N.ToChar());
                SplitInto(N, rest, kScaleMark);
                if (P.ToChar()[0] != kNoScalePrefix) scale = static_cast<float>(std::atof(rest.ToChar()));
            }
            reinterpret_cast<cRZIniStringHelpers *>(&N)->TrimBoth();
            if (!N.Strlen()) continue; // nothing to look up; the fallback is not taken

            cRZString prefixed(P.ToChar()), aged(A.ToChar());
            if (std::strlen(suffix) && !Has(N, suffix)) {
                prefixed.mString.append(suffix);
                aged.mString.append(suffix);
            }
            bool turn, withGender;
            if (Has(N, kTurn) || (Has(N, kStep) && !Has(N, kStepInPlace))) {
                turn = true;
                withGender = false;
            } else {
                turn = false;
                withGender = !Has(N, kPose) && !Has(N, kStepInPlace);
            }

            const int32_t passes = turn ? kTurnAngles : 1;
            for (int32_t pass = 0; pass < passes; ++pass) {
                const int32_t angle = pass * kTurnAngleStep;
                FormatName(out, turn, withGender, prefixed, G, N, angle);
                FaceRef res;
                FindResource(system, out, res);
                if (!res.p && A.Strlen()) {
                    FormatName(out, turn, withGender, aged, G, N, angle);
                    FindResource(system, out, res);
                }
                if (res.p && Usable(static_cast<cIAnimResource *>(res.p))) {
                    found = true;
                    if (names) names->PushBackAny(out);
                    if (sink) sink->Add(res.p, scale);
                }
            }
            if (found) break;
            N.mString = I.mString; // the fallback next
        }
    }
}

// 0x27ec20
uint8_t __fastcall cLocomotableWalkStyleBodies::LoadWalkStyles(Self *self, void *, uint8_t allCategories)
{
    self->mAnimatable.Object()->GetOwner(); // asked and not used
    FaceRef handler;
    if (!allCategories) {
        FaceRef queue;
        if (!self->mAnimatable.Object()->FindExtension(kIidAnimated, &queue.p, nullptr)) return 0;
        if (!static_cast<cIChoreoQueue *>(queue.p)->FindHandler(cIChoreoHandlerLoco::kIid, handler.Out(), 0)) return 0;
        static_cast<cIChoreoHandlerLoco *>(handler.p)->EntryCount(); // asked and not used
    }
    auto *const loco = static_cast<cIChoreoHandlerLoco *>(handler.p);

    static const char *const kFixedParts[kCategoryCount][3] = {
        {"e-", "female-", "a-"}, {"e-", "male-", "a-"}, {"a-", "female-", nullptr}, {"a-", "male-", nullptr},
        {"t-", "female-", "a-"}, {"t-", "male-", "a-"}, {"c-", nullptr, nullptr},     {"p-", nullptr, nullptr},
        {"d-", nullptr, nullptr}, {"w-", nullptr, nullptr}, {"f-", nullptr, nullptr},  {"k-", nullptr, nullptr},
    };
    const uint32_t last = allCategories ? kCategoryCount : 0;
    for (uint32_t category = allCategories; category <= last; ++category) {
        cRZString prefix, gender, age;
        if (category == 0) {
            self->mAnimatable.Primary()->AnimNameParts(prefix.AsInterface(), gender.AsInterface(),
                                                       age.AsInterface());
        } else {
            const char *const *parts = kFixedParts[category - 1];
            AssignIfGiven(prefix, parts[0]);
            AssignIfGiven(gender, parts[1]);
            AssignIfGiven(age, parts[2]);
        }

        PlainRef person;
        int32_t species = 0;
        if (reinterpret_cast<cIEdithObjectAggregate *>(self->Face(1))->QueryEdithObject(kIidSimObject, &person.p))
            species = static_cast<int16_t>(As<ifaces::cITSPerson>(person.p)->GetPersonData(kPersonSpecies, 1u));
        if (species == 1 || species == 2 || species == 3) species = 1;
        const int32_t base = species * (kStylesPerGait * kGaitsPerSpecies);

        cRZString gait;
        for (int32_t k = 0; k < kGaitsPerSpecies; ++k) {
            // The raw buffer's first byte: '\0' for an empty prefix.
            if (prefix.mString.data()[0] == kNoScalePrefix) gait.mString.assign(k ? "run" : "walk");
            FaceRef set;
            cIGZCOM *const framework = GZCOM(); // fetched first, then the holder emptied
            framework->GetClassObject(cLocoSet::kClassId, cILocoSet::kIid, set.Out());
            auto *const loco_set = static_cast<cILocoSet *>(set.p);
            if (!allCategories) {
                loco_set->SetId(k);
                loco->PushEntry(static_cast<ChoreoFace *>(set.p));
                loco->SetLocoSet(loco_set);
            }
            for (int32_t j = 0; j < kStylesPerGait; ++j) {
                Unconstructed<cTSString> loaded;
                cTSString *const specs = loaded.mValue.Construct(
                    kStyleTable, static_cast<uint16_t>(base + k * kStylesPerGait + j + 1), kStyleGroup, 1,
                    cTSString::kStringTableType);
                if (specs->mString.mString.size())
                    ParseWalkStyle(GetCachedStateService(), loco_set, specs->mString.ToChar(), prefix.ToChar(),
                                   gender.ToChar(), age.ToChar(), gait.ToChar(), nullptr);
                loaded.mValue.Destruct();
            }
        }
    }
    return 1;
}

// 0x2875c0
uint8_t *__cdecl cLocomotableWalkStyleBodies::RoutePointAt(uint32_t index, nPathPlanner::cIPath *routeA,
                                                       nPathPlanner::cIPath *routeB, int32_t baseB)
{
    if (routeA && index < routeA->PointCount()) return reinterpret_cast<uint8_t *>(routeA->PointAt(index));
    return reinterpret_cast<uint8_t *>(routeB->PointAt(baseB + static_cast<int32_t>(index)));
}

// 0x287520
float *__cdecl cLocomotableWalkStyleBodies::RoutePointPosition(float *out, uint32_t index, void *routeA, void *routeB,
                                                               int32_t baseB, int32_t *outLevel, uint32_t *outWord40,
                                                               int32_t *outShort)
{
    const uint8_t *const point = RoutePointAt(index, static_cast<nPathPlanner::cIPath *>(routeA),
                                              static_cast<nPathPlanner::cIPath *>(routeB), baseB);
    std::memcpy(outWord40, point + 0x40, 4);
    int16_t pointShort;
    std::memcpy(&pointShort, point + 0x44, 2);
    *outShort = pointShort;
    float xy[2];
    std::memcpy(xy, point, sizeof xy);
    // The fixed pair holds the second float first.
    const int32_t fixed[2] = {static_cast<int32_t>(xy[1] * kFixedOne), static_cast<int32_t>(xy[0] * kFixedOne)};
    int32_t level;
    std::memcpy(&level, point + 8, 4);
    ++level;
    *outLevel = level;
    float position[3];
    simgeom::PositionToFloats(position, fixed, level);
    worldmath::WithGroundHeight(out, position);
    out[2] = worldheights::SurfaceHeightAt(position);
    return out;
}

} // namespace nTSSG
