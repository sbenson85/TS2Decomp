#pragma once
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "ts/cTSSimSystem.h"  // ::cITSSimulatorScriptParser, the first slots

#include <cstdint>
#include <vector>

class XPrimParam;
class cIGZString;
class cITSObject;
class cITSTreeStackElem;

namespace nTSSimulatorLua {

using ScriptPathList = std::vector<const char *, GZServiceAllocator<const char *>>;

// cITSSimulatorScriptParser (class id 0x2f7f3357, iid 0x0f7f333d, 18 slots): runs the scripts of the simulator. The slots the
// simulator system drives (3..6) are declared in ts/cTSSimSystem.h; this adds the others, which only behaviour trees and
// debug commands reach. RVAs are cTSSimulatorLuaScriptParser's bodies.
class cITSSimulatorScriptParser : public ::cITSSimulatorScriptParser {
public:
    // Runs the script a behaviour tree's node names, on the frame's object. Returns what the script answered (true unless it
    // says otherwise). A script that fails throws its error code, an int16_t, as every primitive does.
    virtual uint32_t RunTreeScript(cITSObject *object, cITSTreeStackElem *frame, const XPrimParam *param) = 0; // slot 7 (0x4ed790)
    // Whether the answers of scripts that allow it are kept and used again for the same arguments. Off at first.
    virtual void SetCacheEnabled(bool enabled) = 0;                          // slot 8 (0x4ef3c0)
    virtual bool IsCacheEnabled() = 0;                                       // slot 9 (0x4ee060)
    virtual void ClearCache() = 0;                                           // slot 10 (0x4ed390)
    // Loads a script file: a global one runs at once, any other becomes the global function of its name.
    virtual bool LoadScriptFile(const cIGZString &path, bool isGlobal) = 0;  // slot 11 (0x4eeb90)
    virtual void UnidentifiedSlot12() = 0;                                   // slot 12: UNKNOWN: an empty body (0x140fe0)
    // Loads every script of the "ObjectScripts" packages or directories.
    virtual bool ReloadScripts() = 0;                                        // slot 13 (0x4ee3c0)
    virtual bool GetLua(uint32_t iid, void **out) = 0;                       // slot 14 (0x4edf00): the interpreter's QueryInterface
    // Appends the paths of the loaded files. The parser keeps the texts.
    virtual void ListGlobalScriptFiles(ScriptPathList &paths) = 0; // slot 15 (0x4edeb0)
    virtual void ListObjectScriptFiles(ScriptPathList &paths) = 0; // slot 16 (0x4ee010)
    virtual bool GetScriptPath(const char *name, cIGZString *path) = 0;      // slot 17 (0x4edf20): of the file loaded as `name`
};

} // namespace nTSSimulatorLua
