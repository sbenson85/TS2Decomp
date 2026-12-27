#include "hook/hooks.h"
#include "simantics/cEdithObjectIterator.h"

namespace {

const HookSpec kHooks[] = {
    {"cEdithObjectIterator_ConstructFromObject", 0xc0bcef, 32, 0x56258621, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::ConstructFromObject)},
    {"cEdithObjectIterator_ConstructFromTile", 0xc0bd34, 32, 0x0db3194c, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::ConstructFromTile)},
    {"cEdithObjectIterator_Destruct", 0xc0bd79, 32, 0xf21e0d27, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::Destruct)},
    {"EdithTilePos_Equals", 0xc0bdcf, 32, 0xa2a51608, MemberAddress(&EdithTilePos::operator==)},
    {"cEdithObjectIterator_QueryInterface", 0xc0c079, 32, 0x794df066, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::QueryInterface)},
    {"cEdithObjectIterator_InitFromIterator", 0xc0bf94, 32, 0xe2dcecde, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::InitFromIterator)},
    {"cEdithObjectIterator_InitFromTile", 0xc0c026, 32, 0x91f8d351, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::InitFromTile)},
    {"cEdithObjectIterator_InitFromObject", 0xc0bfd9, 32, 0xdca63e50, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::InitFromObject)},
    {"cEdithObjectIterator_Equals", 0xc0bdf2, 32, 0x1701539b, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::Equals)},
    {"cEdithObjectIterator_Advance", 0xc0be42, 32, 0x078dd11a, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::Advance)},
    {"cEdithObjectIterator_DeletingDestructor", 0xc0bf75, 31, 0xfdcc37e3, reinterpret_cast<void *>(&cEdithObjectIteratorAdapters::DeletingDestructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
