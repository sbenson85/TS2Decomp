// Differential tests for the hook rows of cEdithObjectModule's slots 29 (0x4281f0, FindObject) and 45 (0x4283e0, GetPersons),
// which src/hook/tables/cEdithObjectModule.cpp installs. The bodies have their own tests (ts_object_accessors,
// ts_person_slice6), which call ours directly; these run what the rows install against the original. Slot 42 (0x4281a0,
// FindObjectWithGuid) is here for a case its own test (ts_person_slice8) leaves out: a definition whose objects are all gone,
// with one still standing in the vector's memory.
#include "difftest.h"
#include "hooked_table.h"

#include "simantics/cEdithObjectModule.h"

#include <cstdint>
#include <iterator>
#include <utility>

namespace {

// Storage of a module's size: neither slot reads the vtable.
struct ModuleStorage {
    alignas(cEdithObjectModule) unsigned char bytes[sizeof(cEdithObjectModule)] = {};
    cEdithObjectModule *Get() { return reinterpret_cast<cEdithObjectModule *>(bytes); }
};

template <class Fn> Fn Installed(difftest::Context &ctx, uint32_t rva)
{
    const HookSpec *const hook = hookedtable::HookAt(rva);
    if (!hook) ctx.Fail("no hook row for 0x%x", rva);
    return hook ? reinterpret_cast<Fn>(hook->replacement) : nullptr;
}

DIFF_TEST(EdithObjModuleRows_FindObject, 0x4281f0)
{
    using Find = void *(__thiscall *)(void *, int32_t);
    const auto original = ctx.Original<Find>(0x4281f0);
    const auto ours = Installed<Find>(ctx, 0x4281f0);
    if (!ours) return;
    int objects[3];
    void *entries[] = {&objects[0], nullptr, &objects[1], &objects[2]};
    ModuleStorage storage;
    cEdithObjectModule &module = *storage.Get();
    for (size_t count = 0; count <= std::size(entries); ++count) {
        module.mObjectsBegin = entries;
        module.mObjectsEnd = entries + count;
        for (const int32_t number : {INT32_MIN, -1, 0, 1, 2, 3, 4, 5, INT32_MAX}) {
            ++ctx.cases;
            void *const expected = original(&module, number);
            if (void *const found = ours(&module, number); found != expected)
                return ctx.Fail("%zu entries, number %d: %p, ours %p", count, number, expected, found);
        }
    }
}

DIFF_TEST(EdithObjModuleRows_GetPersons, 0x4283e0)
{
    using Get = void *(__thiscall *)(void *);
    const auto ours = Installed<Get>(ctx, 0x4283e0);
    if (!ours) return;
    ModuleStorage storage;
    ++ctx.cases;
    void *const expected = ctx.Original<Get>(0x4283e0)(storage.Get());
    if (void *const persons = ours(storage.Get()); persons != expected) ctx.Fail("%p, ours %p", expected, persons);
}

// The way from the globals to the objects of a definition, for slot 42.
struct Answering {
    void **vtable;
};
Answering *gDefinitions;
void *gDefinition;
struct {
    void **begin, **end;
} gInstances;
void *__fastcall GetDefinitions(void *) { return gDefinitions; }
void *__fastcall FindDefinition(void *, void *, uint32_t) { return gDefinition; }
void *__fastcall GetInstances(void *, void *, void *) { return &gInstances; }

DIFF_TEST(EdithObjModuleRows_FindObjectWithGuid, 0x4281a0)
{
    using Find = void *(__thiscall *)(void *, uint32_t);
    const auto original = ctx.Original<Find>(0x4281a0);
    const auto ours = Installed<Find>(ctx, 0x4281a0);
    if (!ours) return;
    void *globalsTable[25] = {}, *definitionsTable[15] = {}, *moduleTable[35] = {};
    globalsTable[24] = reinterpret_cast<void *>(&GetDefinitions);
    definitionsTable[14] = reinterpret_cast<void *>(&FindDefinition);
    moduleTable[34] = reinterpret_cast<void *>(&GetInstances);
    Answering globals{globalsTable}, definitions{definitionsTable}, module{moduleTable};
    gDefinitions = &definitions;
    int definition, objects[2];
    void *instances[] = {&objects[0], &objects[1]};
    void **const globalsCell = GameAddress<void *>(0x10cc288); // TSGlobals' cached answer
    void *const formerGlobals = std::exchange(*globalsCell, &globals);
    const char *failure = nullptr;
    for (void *const known : {static_cast<void *>(nullptr), static_cast<void *>(&definition)}) {
        for (size_t count = 0; count <= std::size(instances); ++count) {
            gDefinition = known;
            gInstances = {instances, instances + count};
            ++ctx.cases;
            if (original(&module, 7) != ours(&module, 7)) failure = known ? "a known definition" : "no definition";
        }
    }
    *globalsCell = formerGlobals;
    if (failure) ctx.Fail("differs for %s", failure);
}

} // namespace
