# nTSSG::cTSRenderTargetTextureManager and cTSTextureRecipeImageData (SG-RTT)

Lane 261129g (2026-11-29). Both classes are whole, in the standalone shape (docs/standalone-shape.md): the director's
factory is each class's only hook and every other body is in effect through the objects it makes.

## nTSSG::cTSRenderTargetTextureManager

src/sg/cTSRenderTargetTextureManager.h. A packer of small render targets into shared pages: each page (RttPage, 0x34)
is a render target from the common director (class 0x2b96cc2b), registered with the texture manager as "RTTM_<n>",
and a cTextureAtlas tree of regions. Allocate takes the first page whose format fits (any-format pages, the same
format, or a smaller fixed format when both are fixed) with room, else makes a new page (kept even when the region does
not fit it). Free, GetTextureId, GetUvRect and GetRegionRect look the page up by index and need it in use; the region
is never checked against the tree. GetUvRect divides the top by the width and the right by the height
(`// ORIGINAL-BUG:`; square pages hide it).

- Factory 0xcbf380 (hooked), constructor 0xcbec40, destructor 0xcbee00, deleting destructor 0xcbee30 (slot 10).
- Faces: cITSRenderTargetTextureManager +0 (0xeb8324, 11 slots; iid 0xed0e458a) and cIGZMessageTarget2 +4 (0xeb8354).
- Init registers the debug cheat `rttManager` (cTSRenderTargetTextureManagerDebugCheat, 0xa0, 0xeb837c, option
  `-listPages`); Shutdown removes it by name and drops the pages. The registry's add 0xb39640 is cTSSGSystemHelpers'; its counterpart, remove by name
  (UnregisterCheatIfTestingEnabled 0xb397b0, called only here), is in the manager's file. Both do nothing unless the
  property testingCheatsEnabled is on.
- Tests: tests/sg_rtt_manager_life.cpp (whole lives on both sides; fake director, texture manager, render targets and
  parser), tests/sg_rtt_manager_slots.cpp, tests/sg_rtt_unregister_cheat.cpp.

## cTSTextureRecipeImageData

src/sg/cTSTextureRecipeImageData.h. A cImageData that holds a recipe (a base level and a list of levels, each a size
and bytes) instead of pixels; the drawing slots are no-ops, the per-level ones answer the base level, a pixel reads
zero. Its own face cITSTextureRecipeImageData (0x6aede884) has SetBase and AddLevel. Write writes cImageData's record,
not the one GetTypeInfo answers (a qualified call in the original). Slot 19 of the resource face answers "6ty" (the
string is an owned static, standalone/owned_statics.cpp).

- Factory 0xcc42f0 (hooked), constructor 0xcc3e10, destructor 0xcc4020, deleting destructor 0xcc4120 (the +4 face's
  slot 12, through 0xcc4115), RecipeLevel's destructor 0xcc3ef0.
- Tests: tests/sg_texture_recipe_life.cpp, tests/sg_texture_recipe_slots.cpp. The life test registers the object as
  a drawfx range: cSGResource's Read hands the resource manager its segment word's address, a heap pointer the legacy
  normaliser does not know otherwise.

## Left

- The 16 vtordisp thunks of the recipe's resource face (db/status/VtordispThunks.jsonl) stay in that group.
- The shared bodies the classes override (0x15e510, 0x15e520, 0x23d140, 0x1b9a50, 0x16a930, 0xbc6650) are not hooked;
  0x16a930, 0x15e520, 0x23d140 and 0x23d155 have no status row anywhere.
- Partial views of the manager elsewhere (cProjectiveTextureLight.h, cBlurredRenderTarget.cpp, cTSCommonSystem) can now
  use src/sg/cTSRenderTargetTextureManager.h.
