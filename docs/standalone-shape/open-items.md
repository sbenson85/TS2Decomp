# Open items of the standalone shape

Part of `docs/standalone-shape.md`. Unsettled shared infrastructure in the standalone shape:

- **Single-implementer interfaces:** interfaces implemented by only one class stay in that class's header until a
  second implementer promotes them to a shared header (`src/gz/cIGZ*.h`, `src/ts/cITS*.h`, `src/sg/cI*.h`; see
  `db/interface-slots.jsonl`). Longer term, `tools/ifacegen.py` could emit implementable interfaces inheriting
  `cIGZUnknown` so callers and implementers share one definition.
- **`cIGZPersistResourceFactory` past slot 6:** implementers disagree past slot 6 (deleting destructor vs. `GetRefCount`
  vs. 3-arg `CreateInstance`); the shared header declares slots 0–6 and each implementer adds its own.
- **Shared auto-ref helper:** `cRZAutoRefCount` is now hoisted to `src/gz/cRZAutoRefCount.h` (some older headers still
  include `cTSFamilyRelationshipArray.h` for it), alongside `src/rz/RZAutoRef.h`. Consolidate when touching callers.
- **Shared adapter helper:** no shared macro/template yet in `src/game/`; shape classes currently write small
  `__fastcall` adapter structs by hand.
- **Creators missing from `db/missed-functions.jsonl`:** `0x1f6740` (`cTSResourceFactoryForIGZSerializable::Create`),
  `0x1eba40` (`cTSResourceFactoryStringSet::Create`), and `0x49e1e0` (`cTSFamilyHistory` creator, already hooked and
  `verified`) still trigger "not a function start" notes in `status.py`.
- **Remaining inline-constructed legacy sites:** game-built string property sets (`0x1bec45` + `0xd9f718`) stay on
  slot adapters until their owning functions convert.
