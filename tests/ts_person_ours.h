// The bodies under test of a person and of its cITSPerson face, called directly.
//
// Many cases plant a fake or the game's own vtable in a raw buffer. Our methods are virtual, so a call through a
// cTSPersonITS * or cTSPerson * would go to that table: to a recorder, or, worse, to the original the case compares with.
// These two types add nothing but `final`, which makes every call through them name our body;
// TSPersonVtable_OursIsCalledDirectly (tests/ts_person_ctor_dtor.cpp) holds the compiler to it. Also defines the
// test-only MotiveCurveSetsLoaded and RawPointer helpers.
#pragma once
#include "ts/cTSMotives.h"
#include "ts/cTSPerson.h"

struct OurFace final : cTSPersonITS {};
struct OurPerson final : cTSPerson {
    using cTSPerson::cTSPerson;
};
static_assert(sizeof(OurFace) == sizeof(cTSPersonITS) && sizeof(OurPerson) == sizeof(cTSPerson));

inline OurFace &Ours(cTSPersonITS &face) { return static_cast<OurFace &>(face); }
inline OurPerson &Ours(cTSPerson &person) { return static_cast<OurPerson &>(person); }

// The motives' curve sets taken as loaded for a test that only makes motives: the first cTSMotives would load them all from
// the string tables.
class MotiveCurveSetsLoaded {
public:
    MotiveCurveSetsLoaded() { cTSMotives::CurveSetsInitialized() = 1; }
    ~MotiveCurveSetsLoaded() { cTSMotives::CurveSetsInitialized() = mSaved; }
    MotiveCurveSetsLoaded(const MotiveCurveSetsLoaded &) = delete;
    MotiveCurveSetsLoaded &operator=(const MotiveCurveSetsLoaded &) = delete;

private:
    const uint8_t mSaved = cTSMotives::CurveSetsInitialized();
};

// The pointer in a counted field, for a fixture that plants, moves or reads one without a count.
template <class T> T *&RawPointer(cRZAutoRefCount<T> &field)
{
    static_assert(sizeof(field) == sizeof(T *));
    return reinterpret_cast<T *&>(field);
}
