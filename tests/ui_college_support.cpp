// Differential tests for cTSUICollegeSupport (src/ui/cTSUICollegeSupport.*, standalone shape): factory 0x722549,
// constructor 0x72221a, destructor 0x7222df (deleting 0x722350), QueryInterface 0x722a83 (+8 thunk 0x722ac0), Shutdown
// 0x722ac8, GetMajorById 0x72262f, GetMajorByGuid 0x722603 and their helper 0x72279b.
//
// A scenario is written once and played on an object of the game's factory and on one of ours, both through their own
// vtables; the fakes' logs, with what the scenario writes into them, have to be equal. The majors are real
// cTSUICollegeMajorInfo objects of each side.
// fakes: cITSGlobals, cIEdithObjectModule, cTSObject, TokenObjectInfo, cITSBehavior, cITSBehaviorConstants
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ts_win_cheat_console_fakes.h"
#include "ui/cTSUICollegeSupport.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <list>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;
using fuzz::DirtyBool;

const vtpair::Entry kVtPairs[] = {
    {"cTSUICollegeSupport", cTSUICollegeSupport::kOriginalVTable, &cTSUICollegeSupport::OwnVTable},
    {"cTSUICollegeSupport_8", cTSUICollegeSupport::kOriginalFaceVTable, &cTSUICollegeSupport::OwnFaceVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

constexpr uint32_t kRvaCreate = 0x722549, kRvaCtor = 0x72221a, kRvaDtor = 0x7222df, kRvaDeletingDtor = 0x722350;

constexpr uint16_t kMajor = 0x61, kCourse = 0x20;

uint32_t U(const void *p) { return shape::P(p); }

// A data object of the game: a major, a course or something else.
struct DataObject {
    std::string name;
    uint16_t category = 0;
    bool hasInfo = true;
    uint32_t guid = 0;
    int16_t majorId = 0, skills = 0;
    bool hasConstants = true, hasFile = true;
    int16_t majorsOfCourse = 0;
    std::shared_ptr<uiworld::RefState> constantsRefs;
    Fake object{"object"}, info{"info"}, file{"file"}, behavior{"behavior"}, constants{"constants"};

    DataObject()
    {
        object.On(13, 1, [this](void *, const uint32_t *a) {
            Log(name + ".GetAttribute(" + Hex(a[0]) + ")");
            return 0xabcd0000u | category; // the answer is a 16-bit word
        });
        object.On(17, 1, [this](void *, const uint32_t *a) {
            return a[0] == 0 ? uint32_t(int32_t(majorId)) : a[0] == 3 ? uint32_t(int32_t(skills)) : 0u;
        });
        object.On(61, 0, [this](void *, const uint32_t *) { return hasInfo ? U(info.get()) : 0u; });
        object.On(89, 0, [this](void *, const uint32_t *) { return U(behavior.get()); });
        info.On(28, 0, [this](void *, const uint32_t *) { return guid; });
        info.On(49, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(name.c_str());
            return 0u;
        });
        info.On(53, 1, [this](void *, const uint32_t *a) {
            reinterpret_cast<cIGZString *>(a[0])->FromChar(("about " + name).c_str());
            return 0u;
        });
        info.On(67, 0, [this](void *, const uint32_t *) { return hasFile ? U(file.get()) : 0u; });
        file.On(11, 0, [this](void *, const uint32_t *) { return guid ^ 0x5000; });
        behavior.On(29, 3, [this](void *, const uint32_t *a) {
            Log(name + ".GetConstants(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            if (!hasConstants) return DirtyBool(false, a[0]);
            constantsRefs->Bump();
            cc_test::StoreOutPtr(a[2], constants.get());
            return DirtyBool(true, a[0]);
        });
        constantsRefs = uiworld::CountRefs(constants);
        constants.On(11, 1, [this](void *, const uint32_t *a) {
            Log(name + ".GetConstant(" + Hex(a[0]) + ")");
            return 0x7fff0000u | static_cast<uint16_t>(majorsOfCourse);
        });
    }
};

struct World {
    svcfx::AllocatorScope allocator;
    uiworld::Cells cells;
    Fake framework{"framework"}, globals{"globals"}, module{"module"};
    bool haveGlobals = true, haveModule = true;
    std::vector<std::unique_ptr<DataObject>> data;
    std::list<void *> list; // as the module's: a head node and a count

    explicit World(difftest::Context &ctx) : cells(ctx)
    {
        framework.On(uiworld::slot::kFrameworkGetSystemService, 3, [](void *, const uint32_t *a) {
            cc_test::StoreOutPtr(a[2], nullptr);
            return 0u;
        });
        globals.On(uiworld::slot::kGlobalsGetObjectTable, 0, [this](void *, const uint32_t *) {
            Log("globals.GetObjectTable");
            return haveModule ? U(module.get()) : 0u;
        });
        module.On(31, 0, [this](void *, const uint32_t *) {
            Log("module.GetObjectList");
            static_assert(sizeof(list) == 8, "as the game's");
            return U(&list);
        });
        cells.Set(uiworld::kCellFramework, framework.get());
    }

    void Reset()
    {
        cells.Set(uiworld::kCellGlobals, haveGlobals ? globals.get() : nullptr);
        for (auto &d : data) d->constantsRefs->Reset();
        gLog.clear();
    }

    DataObject &Add(uint16_t category, const std::string &name)
    {
        data.push_back(std::make_unique<DataObject>());
        data.back()->category = category;
        data.back()->name = name;
        list.push_back(data.back()->object.get());
        return *data.back();
    }
    DataObject &AddMajor(int16_t id, uint32_t guid, const std::string &name)
    {
        DataObject &major = Add(kMajor, name);
        major.majorId = id;
        major.guid = guid;
        return major;
    }
    DataObject &AddCourse(uint16_t majors, const std::string &name)
    {
        DataObject &course = Add(kCourse, name);
        course.majorsOfCourse = static_cast<int16_t>(majors);
        return course;
    }
};

cTSUIService *Service(cITSUICollegeSupport *support)
{
    return reinterpret_cast<cTSUIService *>(reinterpret_cast<uint8_t *>(support) - 8);
}

void LogMajor(const char *asked, uint32_t key, cITSUICollegeMajorInfo *major)
{
    if (!major) {
        Log(std::string(asked) + Hex(key) + ": none");
        return;
    }
    std::string line = std::string(asked) + Hex(key) + ": " + std::to_string(major->GetMajorId()) + " " + Hex(major->GetGuid()) +
                       " " + major->GetName()->ToChar() + " (" + major->GetDescription()->ToChar() + ")";
    for (uint32_t i = 0; i < major->GetCourseCount(); ++i) {
        cRZString name;
        cGZPersistResourceKey icon{};
        major->GetCourse(i, &name, &icon);
        line += std::string(" +") + name.ToChar() + "/" + Hex(icon.group);
    }
    Log(line);
}

struct Counts {
    uint64_t majors = 0, courses = 0, none = 0;
};

// Asks for every id and GUID there may be.
Counts AskAll(cITSUICollegeSupport *support)
{
    Counts counts;
    for (int32_t id = -1; id <= 13; ++id) {
        cITSUICollegeMajorInfo *const major = support->GetMajorById(static_cast<uint32_t>(id));
        LogMajor("id ", static_cast<uint32_t>(id), major);
        if (!major) ++counts.none;
        else ++counts.majors, counts.courses += major->GetCourseCount();
    }
    for (uint32_t guid = 0x100; guid < 0x108; ++guid) LogMajor("guid ", guid, support->GetMajorByGuid(guid));
    return counts;
}

// Plays the scenario on both sides: equal logs, and each side leaves no memory behind.
template <class Scenario> void Compare(difftest::Context &ctx, World &world, const char *what, uint32_t seed, Scenario scenario)
{
    const auto play = [&](bool original) {
        world.Reset();
        cITSUICollegeSupport *const support =
            original ? ctx.Original<cITSUICollegeSupport *(__cdecl *)()>(kRvaCreate)() : cTSUICollegeSupport::Create();
        support->AddRef();
        scenario(support);
        Log("released: " + std::to_string(support->Release()));
    };
    std::vector<std::string> logs[2];
    for (const int side : {0, 1}) {
        play(side == 0);
        logs[side] = gLog;
        for (const auto &d : world.data)
            if (!d->constantsRefs->Balanced()) ctx.Fail("%s seed %u side %d: constants' references", what, seed, side);
        std::vector<std::string>().swap(gLog); // the log's memory is not the object's
        difftest::AllocationCounter heap;
        play(side == 0);
        std::vector<std::string>().swap(gLog);
        heap.Stop();
        if (heap.Blocks() != 0) ctx.Fail("%s seed %u side %d: %lld blocks left", what, seed, side, heap.Blocks());
    }
    ++ctx.cases;
    if (logs[0] == logs[1]) return;
    size_t i = 0;
    while (i < logs[0].size() && i < logs[1].size() && logs[0][i] == logs[1][i]) ++i;
    ctx.Fail("%s seed %u line %zu: original '%s', ours '%s'", what, seed, i, i < logs[0].size() ? logs[0][i].c_str() : "(end)",
             i < logs[1].size() ? logs[1][i].c_str() : "(end)");
}

} // namespace

DIFF_TEST(CollegeSupport_Interfaces, 0x722a83)
{
    World world(ctx);
    Compare(ctx, world, "interfaces", 0, [&](cITSUICollegeSupport *support) {
        cTSUIService *const service = Service(support);
        for (const uint32_t iid : {0u, 1u, cITSUIService::kIid, cITSUICollegeSupport::kIid, 0xdeadbeefu}) {
            for (cIGZUnknown *const face : {static_cast<cIGZUnknown *>(service), static_cast<cIGZUnknown *>(support)}) {
                void *out = nullptr;
                const bool known = face->QueryInterface(iid, &out);
                Log("QueryInterface " + Hex(iid) + ": " + std::to_string(known) + " " +
                    (out ? std::to_string(static_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(service)) : "null"));
                if (known) Log("Release: " + std::to_string(support->Release()));
                Log("no answer wanted: " + std::to_string(face->QueryInterface(iid, nullptr)));
            }
        }
        Log("AddRef: " + std::to_string(service->AddRef()) + " " + std::to_string(support->AddRef()));
        Log("Release: " + std::to_string(service->Release()) + " " + std::to_string(support->Release()));
        Log("Init, OnTick: " + std::to_string(service->Init()) + " " + std::to_string(service->OnTick(5)));
    });
}

DIFF_TEST(CollegeSupport_Majors, 0x72279b)
{
    World world(ctx);
    world.AddMajor(1, 0x101, "Art");
    world.AddMajor(11, 0x102, "Undeclared").skills = 0x7f;
    world.AddMajor(3, 0x103, "Drama");
    world.AddMajor(3, 0x104, "Drama again"); // the later one has the id, both have their GUID
    world.AddMajor(4, 0x104, "Economics");   // and the later one has the GUID
    world.AddMajor(12, 0x105, "no bit for it");
    world.AddMajor(5, 0x106, "no information").hasInfo = false;
    world.Add(0x21, "something else");
    world.list.push_back(nullptr);
    world.AddCourse(0xffff, "for all");
    world.AddCourse(0x0001, "for the first");
    world.AddCourse(0x0400, "for the last");
    world.AddCourse(0x0800, "for the one after");
    world.AddCourse(0, "for none");
    world.AddCourse(0xffff, "without constants").hasConstants = false;
    world.AddCourse(0xffff, "without a file").hasFile = false;

    Counts counts;
    Compare(ctx, world, "majors", 0, [&](cITSUICollegeSupport *support) {
        counts = AskAll(support);
        Log("Shutdown: " + std::to_string(Service(support)->Shutdown()));
        world.list.reverse(); // and everything is read again
        AskAll(support);
        world.list.reverse();
        // Kept until the next Shutdown, whatever the game's objects are then.
        world.haveModule = false;
        AskAll(support);
        world.haveModule = true;
        // A major the game no longer has is gone after Shutdown, by its GUID too.
        Service(support)->Shutdown();
        const auto all = world.list;
        world.list.pop_front();
        AskAll(support);
        world.list = all;
    });
    fuzz::RequireOccurred(ctx, "majors", counts.majors, 5);
    fuzz::RequireOccurred(ctx, "their courses", counts.courses, 10);
}

DIFF_TEST(CollegeSupport_NothingToRead, 0x72279b)
{
    World world(ctx);
    world.AddCourse(0xffff, "a course alone");
    const auto ask = [](cITSUICollegeSupport *support) {
        LogMajor("id ", 1, support->GetMajorById(1));
        LogMajor("guid ", 0x101, support->GetMajorByGuid(0x101));
        LogMajor("id ", 1, support->GetMajorById(1)); // tries again each time
    };
    Compare(ctx, world, "no majors", 0, ask);
    world.AddMajor(1, 0x101, "Art");
    world.haveModule = false;
    Compare(ctx, world, "no object module", 0, ask);
    world.haveGlobals = false;
    Compare(ctx, world, "no globals", 0, ask);
}

DIFF_TEST(CollegeSupport_Fuzz, 0x72279b)
{
    uint64_t majors = 0, courses = 0, none = 0;
    for (const uint32_t seed : fuzz::Seeds(150)) {
        std::mt19937 rng(seed);
        const auto chance = [&](uint32_t percent) { return rng() % 100 < percent; };
        World world(ctx);
        for (uint32_t i = 0, count = rng() % 16; i < count; ++i) {
            const std::string name = "data " + std::to_string(i);
            if (chance(5)) {
                world.list.push_back(nullptr);
            } else if (chance(50)) {
                DataObject &major = world.AddMajor(static_cast<int16_t>(int32_t(rng() % 15) - 1), 0x100 + rng() % 8, name);
                major.skills = static_cast<int16_t>(rng());
                major.hasInfo = !chance(10);
            } else if (chance(80)) {
                DataObject &course = world.AddCourse(static_cast<uint16_t>(rng()), name);
                course.hasConstants = !chance(15);
                course.hasInfo = !chance(10);
                course.hasFile = !chance(10);
                course.guid = rng() % 0x100;
            } else {
                world.Add(static_cast<uint16_t>(rng() % 0x80), name);
            }
        }
        Compare(ctx, world, "fuzz", seed, [&](cITSUICollegeSupport *support) {
            const Counts counts = AskAll(support);
            majors += counts.majors;
            courses += counts.courses;
            none += counts.none;
        });
    }
    fuzz::RequireOccurred(ctx, "a major found", majors, 500);
    fuzz::RequireOccurred(ctx, "a major's course", courses, 500);
    fuzz::RequireOccurred(ctx, "a major not found", none, 500);
}

// Every constructor with every destructor, with majors in the maps: the memory and the references are the same kinds.
DIFF_TEST(CollegeSupport_AcrossSides, 0x7222df)
{
    World world(ctx);
    for (int16_t id = 1; id <= 11; ++id) world.AddMajor(id, 0x100u + uint32_t(id), "major");
    world.AddCourse(0x7ff, "course");
    for (const bool originalBuilds : {true, false}) {
        for (const bool originalDestroys : {true, false}) {
            world.Reset();
            std::vector<std::string>().swap(gLog);
            alignas(8) uint8_t memory[cTSUICollegeSupport::kSize];
            std::memset(memory, 0xcd, sizeof(memory));
            difftest::AllocationCounter heap;
            auto *const support = reinterpret_cast<cTSUICollegeSupport *>(memory);
            if (originalBuilds) ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(memory);
            else ::new (memory) cTSUICollegeSupport;
            const bool found = static_cast<cITSUICollegeSupport *>(support)->GetMajorById(7) != nullptr;
            if (originalDestroys) ctx.Original<void(__thiscall *)(void *)>(kRvaDtor)(memory);
            else support->cTSUICollegeSupport::~cTSUICollegeSupport();
            std::vector<std::string>().swap(gLog);
            heap.Stop();
            ++ctx.cases;
            if (!found || heap.Blocks() != 0)
                ctx.Fail("built by %s, destroyed by %s: found %d, %lld blocks left", originalBuilds ? "the game" : "us",
                         originalDestroys ? "the game" : "us", found, heap.Blocks());
        }
    }
}

DIFF_TEST(CollegeSupport_DeletingDestructor, 0x722350)
{
    World world(ctx);
    shape::DeleteRecorder deletes;
    for (const uint32_t flags : {0u, 1u}) {
        for (const bool original : {true, false}) {
            auto *const memory = static_cast<uint8_t *>(::operator new(cTSUICollegeSupport::kSize));
            void *returned;
            if (original) {
                ctx.Original<void *(__thiscall *)(void *)>(kRvaCtor)(memory);
                deletes.Begin();
                returned = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(kRvaDeletingDtor)(memory, flags);
            } else {
                ::new (memory) cTSUICollegeSupport;
                deletes.Begin();
                returned = cc_test::CallSlot<void *>(memory, 6, flags);
            }
            deletes.End();
            ++ctx.cases;
            // The maps' head nodes, then the object itself.
            if (returned != memory || deletes.Count() != 2 + int(flags) ||
                (flags && !deletes.Is(2, memory, cTSUICollegeSupport::kSize)))
                ctx.Fail("%s, flags %u: %d deletes", original ? "original" : "ours", flags, deletes.Count());
            deletes.Release();
            if (!flags) ::operator delete(memory);
        }
    }
}
