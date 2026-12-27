#pragma once
// Stand-ins for the services these tests' classes ask for, on top of golden_sim's ModelWorld. Each answers only what
// the code under test asks; every other slot throws.
#include "tests/sim/model_world.h"
#include "tests/sim/stream_bytes.h"

#include "ifaces/GscObjectDefTableStub.h"
#include "ifaces/cITSPersonStub.h"

#include <array>
#include <map>

namespace golden {

// A stand-in of the interface that `Stub` is for.
template <template <class> class Stub, class Derived> class Refusing : public Stub<Derived> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        Unexpected((std::string(iface) + "::" + slot).c_str());
    }
};

// A Sim: its person data words, life stage and species group. The reference counts stay with the test.
class Person final : public Refusing<ifaces::cITSPersonStub, Person> {
public:
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint16_t GetPersonData(uint32_t index, uint32_t) override { return mData.at(index); }
    uint8_t IsHuman() override { return mHuman; }
    uint32_t GetLifeStage() override { return mStage; }

    void Set(uint32_t index, int value) { mData.at(index) = static_cast<uint16_t>(value); }

    std::array<uint16_t, 0x100> mData{};
    uint8_t mHuman = 1;
    uint32_t mStage = 0;
};

// The objects' definitions by GUID; none it was not given.
class DefTable final : public Refusing<ifaces::GscObjectDefTableStub, DefTable> {
public:
    void *FindRecord(uint32_t guid) override
    {
        const auto found = mRecords.find(guid);
        return found == mRecords.end() ? nullptr : found->second;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    std::map<uint32_t, void *> mRecords;
};

// A value that a test puts in a global and takes back out.
template <class T> class Swapped {
public:
    Swapped(T &place, T value) : mPlace(place), mOld(place) { mPlace = value; }
    ~Swapped() { mPlace = mOld; }
    Swapped(const Swapped &) = delete;
    Swapped &operator=(const Swapped &) = delete;

private:
    T &mPlace;
    T mOld;
};

} // namespace golden
