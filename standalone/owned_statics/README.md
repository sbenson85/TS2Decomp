# Owned statics, one file per group

`standalone/owned_statics/<group>.cpp` gives the image-free programs the owned statics and vtable aliases of one group,
like `standalone/owned_statics.cpp` does for the older ones. CMake links every `.cpp` here into all of the programs
(`OWNED_STATICS_EXTRA` in `CMakeLists.txt`), so parallel lanes add a file each instead of all editing the shared one.

```cpp
// Owned statics of cFooManager (standalone/owned_statics/README.md).
#include "ts/cFooManager.h"

TS2_OWNED_STATIC(void *, 10f1234){}; // the cached persist system (data RVA)
#pragma comment(linker, "/alternatename:_ts2_rva_e81234=??_7cFooManager@@6B@") // the class's vtable (rdata RVA)
```

What a file may hold (`tools/guard.py` checks it):
- `#include` lines, comments, `TS2_OWNED_STATIC(...)` definitions and `/alternatename:_ts2_rva_<hex>=...` aliases,
  nothing else. Files sit directly in this folder; subfolders are not linked.
- Only RVAs your own changed `src/` files own.
- Each RVA once across this folder, `owned_statics.cpp`, `owned_graphics.cpp` and the programs' own `.cpp` files: a
  second definition breaks the link. `0x10faf74` (the skin catalogue) is defined by `hood_load.cpp`, `lot_tick.cpp` and
  `boot_check.cpp` themselves, so it must not be defined here.

What still goes in `owned_statics.cpp`: an entry of `ts2_own_vtables[]` (it forces a class's vtable to be emitted when no
linked code constructs one) and the aliases beside it. That needs `--paths` from the coordinator only if the edit is more
than a definition or an alias.

Check a file with `tools/py -I tools/ownedcheck.py` (against the image) and `tools/py -I tools/noimage_gates.py`.
