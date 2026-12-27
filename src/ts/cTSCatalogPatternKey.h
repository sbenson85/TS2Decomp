#pragma once
class cTSCatalog;
struct cGZPersistResourceKey;

// What fills cTSCatalog from files and packages (ts/cTSCatalogLoad.cpp calls them). RVAs are 1.18.0.187.
namespace tscatalog {

// 0xc13038 (__cdecl): the resource parser (one of the cTSProduct*Parser classes) reads the script file at `path`. An
// exception of the game's ends the reading and goes no further; what was read until then stays.
void __cdecl ReadCatalogFile(void *parser, const char *path);

// 0xc130db (__cdecl): the pattern catalogue's entry (world/cITSPatternEntryBase.h) with this key becomes a product of the
// catalogue: a floor or wall pattern, a roof pattern, a neighbourhood decoration, a terrain paint, a fence or a half wall.
// Nothing for an entry that is not there, or whose texts are not.
void __cdecl AddPatternEntryProduct(const cGZPersistResourceKey *key, cTSCatalog *catalog);

} // namespace tscatalog
